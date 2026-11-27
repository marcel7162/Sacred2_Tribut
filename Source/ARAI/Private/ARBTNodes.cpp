#include "ARBTNodes.h"
#include "AREnemyAIController.h"
#include "AREnemyArchetype.h"
#include "ARAIBlackboardKeys.h"
#include "ARAbilitySystemComponent.h"
#include "ARCombatAlertReceiver.h"
#include "ARCombatLibrary.h"
#include "ARGameplayTags.h"
#include "ARVitalAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"
#include "AISystem.h"

namespace
{
	AAREnemyAIController* GetEnemyController(UBehaviorTreeComponent& OwnerComp)
	{
		return Cast<AAREnemyAIController>(OwnerComp.GetAIOwner());
	}

	UARAbilitySystemComponent* GetPawnASC(const APawn* Pawn)
	{
		return Cast<UARAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn));
	}
}

// --- Combat state service -------------------------------------------------------------------

UARBTService_CombatState::UARBTService_CombatState()
{
	NodeName = TEXT("AR Combat State");
	Interval = 0.25f;
	RandomDeviation = 0.05f;
	bNotifyTick = true;
}

void UARBTService_CombatState::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	AAREnemyAIController* Controller = GetEnemyController(OwnerComp);
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const UAREnemyArchetype* Type = Controller ? Controller->GetArchetype() : nullptr;
	if (!Pawn || !BB || !Type)
	{
		return;
	}

	AActor* Target = Controller->GetTarget();
	if (Target && (!UARCombatLibrary::IsAlive(Target) || FVector::Dist(Target->GetActorLocation(), Pawn->GetActorLocation()) > Type->LoseSightRadius * 1.25f))
	{
		Controller->SetTarget(nullptr);
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
		Target = nullptr;
	}

	if (!Target)
	{
		BB->SetValueAsBool(ARBlackboardKeys::InAttackRange, false);
		BB->SetValueAsBool(ARBlackboardKeys::TooClose, false);
		BB->SetValueAsBool(ARBlackboardKeys::ShouldFlee, false);
		return;
	}

	Controller->SetFocus(Target, EAIFocusPriority::Gameplay);
	const float Distance = FVector::Dist2D(Target->GetActorLocation(), Pawn->GetActorLocation());
	BB->SetValueAsBool(ARBlackboardKeys::InAttackRange, Distance <= Type->AttackRange);
	BB->SetValueAsBool(ARBlackboardKeys::TooClose, Type->PreferredMinDistance > 0.f && Distance < Type->PreferredMinDistance);

	// Flee at low health, but only once per FleeCooldown.
	UARAbilitySystemComponent* ASC = GetPawnASC(Pawn);
	const UARVitalAttributeSet* Vitals = ASC ? ASC->GetSet<UARVitalAttributeSet>() : nullptr;
	const double Now = Pawn->GetWorld()->GetTimeSeconds();
	const bool bWasFleeing = BB->GetValueAsBool(ARBlackboardKeys::ShouldFlee);
	bool bFlee = false;
	if (Vitals && Type->FleeHealthFraction > 0.f && Vitals->GetMaxHealth() > 0.f)
	{
		const float Fraction = Vitals->GetHealth() / Vitals->GetMaxHealth();
		bFlee = Fraction < Type->FleeHealthFraction && (bWasFleeing || Now >= Controller->FleeCooldownUntil);
		if (bWasFleeing && Distance > Type->SightRadius)
		{
			// Escaped: recover a bit before re-engaging.
			bFlee = false;
		}
	}
	if (bWasFleeing && !bFlee)
	{
		Controller->FleeCooldownUntil = Now + FleeCooldown;
	}
	BB->SetValueAsBool(ARBlackboardKeys::ShouldFlee, bFlee);

	// Reactive dodge when the target is swinging at us.
	if (ASC && Type->DodgeChance > 0.f && Distance < 350.f)
	{
		const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
		if (TargetASC && TargetASC->HasMatchingGameplayTag(ARTags::State_Attacking) && FMath::FRand() < Type->DodgeChance * Interval)
		{
			ASC->TryActivateAbilityByTag(ARTags::Ability_Dodge);
		}
	}
}

// --- Activate ability -----------------------------------------------------------------------

UARBTTask_ActivateAbility::UARBTTask_ActivateAbility()
{
	NodeName = TEXT("AR Activate Ability");
	bNotifyTick = true;
}

uint16 UARBTTask_ActivateAbility::GetInstanceMemorySize() const
{
	return sizeof(FTaskMemory);
}

EBTNodeResult::Type UARBTTask_ActivateAbility::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FTaskMemory* Memory = CastInstanceNodeMemory<FTaskMemory>(NodeMemory);
	*Memory = FTaskMemory();

	AAREnemyAIController* Controller = GetEnemyController(OwnerComp);
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UARAbilitySystemComponent* ASC = GetPawnASC(Pawn);
	if (!ASC)
	{
		return EBTNodeResult::Failed;
	}

	FGameplayTag Tag = AbilityTag;
	if (!Tag.IsValid() && Controller->GetArchetype())
	{
		Tag = Controller->GetArchetype()->AttackAbilityTag;
	}
	if (!Tag.IsValid() || !ASC->TryActivateAbilityByTag(Tag))
	{
		return EBTNodeResult::Failed;
	}
	Memory->bStarted = true;
	return EBTNodeResult::InProgress;
}

void UARBTTask_ActivateAbility::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FTaskMemory* Memory = CastInstanceNodeMemory<FTaskMemory>(NodeMemory);
	Memory->Elapsed += DeltaSeconds;

	const AAIController* Controller = OwnerComp.GetAIOwner();
	const UARAbilitySystemComponent* ASC = GetPawnASC(Controller ? Controller->GetPawn() : nullptr);
	const bool bStillAttacking = ASC && ASC->HasMatchingGameplayTag(ARTags::State_Attacking);
	if (!bStillAttacking || Memory->Elapsed >= Timeout)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

// --- Find location --------------------------------------------------------------------------

UARBTTask_FindLocation::UARBTTask_FindLocation()
{
	NodeName = TEXT("AR Find Location");
}

EBTNodeResult::Type UARBTTask_FindLocation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAREnemyAIController* Controller = GetEnemyController(OwnerComp);
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UNavigationSystemV1* Nav = Pawn ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(Pawn->GetWorld()) : nullptr;
	const UAREnemyArchetype* Type = Controller ? Controller->GetArchetype() : nullptr;
	if (!Pawn || !BB || !Nav)
	{
		return EBTNodeResult::Failed;
	}

	FNavLocation Result;
	if (Query == EARLocationQuery::RandomAroundHome)
	{
		const float Radius = Distance > 0.f ? Distance : (Type ? Type->PatrolRadius : 800.f);
		const FVector Home = BB->GetValueAsVector(ARBlackboardKeys::HomeLocation);
		if (!Nav->GetRandomReachablePointInRadius(Home, Radius, Result))
		{
			return EBTNodeResult::Failed;
		}
	}
	else if (Query == EARLocationQuery::FromNoise)
	{
		const FVector Noise = BB->GetValueAsVector(ARBlackboardKeys::NoiseLocation);
		BB->ClearValue(ARBlackboardKeys::NoiseLocation);
		if (!FAISystem::IsValidLocation(Noise) || !Nav->ProjectPointToNavigation(Noise, Result, FVector(400.f, 400.f, 600.f)))
		{
			return EBTNodeResult::Failed;
		}
	}
	else
	{
		const AActor* Target = Controller->GetTarget();
		if (!Target)
		{
			return EBTNodeResult::Failed;
		}
		const float Away = Distance > 0.f ? Distance : (Type ? FMath::Max(Type->PreferredMinDistance, 400.f) : 600.f);
		FVector Dir = (Pawn->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = -Pawn->GetActorForwardVector();
		}
		// Try a fan of directions so walls do not trap the enemy.
		bool bFound = false;
		for (const float Yaw : { 0.f, 35.f, -35.f, 70.f, -70.f, 110.f, -110.f })
		{
			const FVector Candidate = Pawn->GetActorLocation() + Dir.RotateAngleAxis(Yaw, FVector::UpVector) * Away;
			if (Nav->ProjectPointToNavigation(Candidate, Result, FVector(300.f, 300.f, 500.f)))
			{
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			return EBTNodeResult::Failed;
		}
	}

	BB->SetValueAsVector(ARBlackboardKeys::MoveLocation, Result.Location);
	return EBTNodeResult::Succeeded;
}

// --- Call reinforcements --------------------------------------------------------------------

UARBTTask_CallReinforcements::UARBTTask_CallReinforcements()
{
	NodeName = TEXT("AR Call Reinforcements");
}

EBTNodeResult::Type UARBTTask_CallReinforcements::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAREnemyAIController* Controller = GetEnemyController(OwnerComp);
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const UAREnemyArchetype* Type = Controller ? Controller->GetArchetype() : nullptr;
	AActor* Target = Controller ? Controller->GetTarget() : nullptr;
	if (!Pawn || !Type || !Target)
	{
		return EBTNodeResult::Failed;
	}
	if (Controller->bReinforcementsCalled || !Type->bCallsReinforcements)
	{
		return EBTNodeResult::Succeeded;
	}
	Controller->bReinforcementsCalled = true;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ARReinforcements), false, Pawn);
	Pawn->GetWorld()->OverlapMultiByObjectType(Overlaps, Pawn->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Type->ReinforcementRadius), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		APawn* Ally = Cast<APawn>(Overlap.GetActor());
		if (!Ally || FGenericTeamId::GetAttitude(Pawn, Ally) != ETeamAttitude::Friendly)
		{
			continue;
		}
		if (IARCombatAlertReceiver* Receiver = Cast<IARCombatAlertReceiver>(Ally->GetController()))
		{
			Receiver->ReceiveCombatAlert(Target, Target->GetActorLocation());
		}
	}
	return EBTNodeResult::Succeeded;
}

// --- Clear key ------------------------------------------------------------------------------

UARBTTask_ClearKey::UARBTTask_ClearKey()
{
	NodeName = TEXT("AR Clear Key");
}

EBTNodeResult::Type UARBTTask_ClearKey::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
	{
		BB->ClearValue(KeyName);
		return EBTNodeResult::Succeeded;
	}
	return EBTNodeResult::Failed;
}

// --- Configured engine nodes ----------------------------------------------------------------

void UARBTTask_MoveToConfigured::Configure(FName Key, float InAcceptableRadius, bool bTrackMovingGoal)
{
	BlackboardKey.SelectedKeyName = Key;
	AcceptableRadius = InAcceptableRadius;
	bObserveBlackboardValue = bTrackMovingGoal;
	NodeName = FString::Printf(TEXT("Move To %s"), *Key.ToString());
}

void UARBTTask_WaitConfigured::Configure(float Seconds, float InRandomDeviation)
{
	WaitTime = Seconds;
	RandomDeviation = InRandomDeviation;
}

void UARBTDecorator_KeySet::Configure(FName Key, EBTFlowAbortMode::Type AbortMode)
{
	BlackboardKey.SelectedKeyName = Key;
	BasicOperation = EBasicKeyOperation::Set;
	NotifyObserver = EBTBlackboardRestart::ResultChange;
	FlowAbortMode = AbortMode;
	NodeName = FString::Printf(TEXT("%s is set"), *Key.ToString());
}
