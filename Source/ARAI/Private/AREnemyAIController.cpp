#include "AREnemyAIController.h"
#include "AREnemyArchetype.h"
#include "AREnemyCharacter.h"
#include "ARAIBehaviorLibrary.h"
#include "ARAIBlackboardKeys.h"
#include "ARCombatLibrary.h"
#include "ARGameplayTags.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Engine/World.h"

AAREnemyAIController::AAREnemyAIController()
{
	Perception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	SetPerceptionComponent(*Perception);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = false;
	SightConfig->SetMaxAge(6.f);
	Perception->ConfigureSense(*SightConfig);

	HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
	HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
	HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;
	HearingConfig->SetMaxAge(4.f);
	Perception->ConfigureSense(*HearingConfig);

	Perception->SetDominantSense(UAISense_Sight::StaticClass());
	bStartAILogicOnPossess = true;
}

ETeamAttitude::Type AAREnemyAIController::GetTeamAttitudeTowards(const AActor& Other) const
{
	const IGenericTeamAgentInterface* OwnTeam = Cast<IGenericTeamAgentInterface>(GetPawn());
	if (!OwnTeam)
	{
		return ETeamAttitude::Neutral;
	}
	return FGenericTeamId::GetAttitude(OwnTeam->GetGenericTeamId(), FGenericTeamId::GetTeamIdentifier(&Other));
}

void AAREnemyAIController::ConfigurePerception(const UAREnemyArchetype& Type)
{
	SightConfig->SightRadius = Type.SightRadius;
	SightConfig->LoseSightRadius = FMath::Max(Type.LoseSightRadius, Type.SightRadius + 100.f);
	SightConfig->PeripheralVisionAngleDegrees = Type.PeripheralVisionHalfAngle;
	HearingConfig->HearingRange = Type.HearingRange;
	Perception->ConfigureSense(*SightConfig);
	Perception->ConfigureSense(*HearingConfig);
	Perception->RequestStimuliListenerUpdate();
}

void AAREnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Team must come from the pawn so perception affiliation works.
	if (const IGenericTeamAgentInterface* PawnTeam = Cast<IGenericTeamAgentInterface>(InPawn))
	{
		SetGenericTeamId(PawnTeam->GetGenericTeamId());
	}

	AAREnemyCharacter* Enemy = Cast<AAREnemyCharacter>(InPawn);
	UAREnemyArchetype* Type = Enemy ? Enemy->GetArchetype() : nullptr;
	Archetype = Type;
	if (!Type)
	{
		return;
	}

	ConfigurePerception(*Type);
	Perception->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &ThisClass::HandleTargetPerceptionUpdated);
	Enemy->OnDeath.AddUniqueDynamic(this, &ThisClass::HandlePawnDeath);

	UBehaviorTree* Tree = Type->BehaviorTree;
	if (!Tree)
	{
		if (UARAIBehaviorLibrary* Library = GetWorld()->GetSubsystem<UARAIBehaviorLibrary>())
		{
			Tree = Library->GetDefaultTree(*Type);
		}
	}
	if (Tree)
	{
		UBlackboardComponent* BB = nullptr;
		if (Tree->BlackboardAsset && UseBlackboard(Tree->BlackboardAsset, BB))
		{
			BB->SetValueAsVector(ARBlackboardKeys::HomeLocation, InPawn->GetActorLocation());
		}
		RunBehaviorTree(Tree);
	}
}

void AAREnemyAIController::OnUnPossess()
{
	Perception->OnTargetPerceptionUpdated.RemoveAll(this);
	Super::OnUnPossess();
}

void AAREnemyAIController::SetTarget(AActor* NewTarget)
{
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		if (NewTarget)
		{
			BB->SetValueAsObject(ARBlackboardKeys::TargetActor, NewTarget);
			BB->ClearValue(ARBlackboardKeys::NoiseLocation);
		}
		else
		{
			BB->ClearValue(ARBlackboardKeys::TargetActor);
			bReinforcementsCalled = false;
		}
	}
}

AActor* AAREnemyAIController::GetTarget() const
{
	const UBlackboardComponent* BB = GetBlackboardComponent();
	return BB ? Cast<AActor>(BB->GetValueAsObject(ARBlackboardKeys::TargetActor)) : nullptr;
}

void AAREnemyAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	APawn* OwnPawn = GetPawn();
	UBlackboardComponent* BB = GetBlackboardComponent();
	if (!OwnPawn || !BB || !UARCombatLibrary::IsAlive(OwnPawn))
	{
		return;
	}

	const FAISenseID SightID = UAISense::GetSenseID<UAISense_Sight>();
	const FAISenseID HearingID = UAISense::GetSenseID<UAISense_Hearing>();

	if (Stimulus.Type == SightID)
	{
		if (Stimulus.WasSuccessfullySensed() && UARCombatLibrary::IsHostile(OwnPawn, Actor) && UARCombatLibrary::IsAlive(Actor))
		{
			if (!GetTarget())
			{
				SetTarget(Actor);
			}
		}
		// Losing sight is handled by the combat-state service (it checks LoseSightRadius/age).
	}
	else if (Stimulus.Type == HearingID && Stimulus.WasSuccessfullySensed() && !GetTarget())
	{
		// Investigate noises from hostiles directly; ally combat noises also lure the pack.
		BB->SetValueAsVector(ARBlackboardKeys::NoiseLocation, Stimulus.StimulusLocation);
	}
}

void AAREnemyAIController::ReceiveCombatAlert(AActor* Threat, const FVector& ThreatLocation)
{
	APawn* OwnPawn = GetPawn();
	if (!OwnPawn || !UARCombatLibrary::IsAlive(OwnPawn) || GetTarget())
	{
		return;
	}
	if (Threat && UARCombatLibrary::IsHostile(OwnPawn, Threat))
	{
		SetTarget(Threat);
		bReinforcementsCalled = true; // do not chain-call across the whole map
	}
	else if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsVector(ARBlackboardKeys::NoiseLocation, ThreatLocation);
	}
}

void AAREnemyAIController::HandlePawnDeath(AARCharacterBase* Character, AActor* Killer)
{
	if (UBrainComponent* Brain = GetBrainComponent())
	{
		Brain->StopLogic(TEXT("Dead"));
	}
	ClearFocus(EAIFocusPriority::Gameplay);
	StopMovement();
}
