#include "ARNPCScheduleComponent.h"
#include "ARNPCSimulationSubsystem.h"
#include "ARScheduleAnchor.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARGameplayTags.h"
#include "AIController.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

UARNPCScheduleComponent::UARNPCScheduleComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UARNPCScheduleComponent::BeginPlay()
{
	Super::BeginPlay();

	SpawnLocation = GetOwner()->GetActorLocation();
	Entries = Schedule && !Schedule->Entries.IsEmpty() ? Schedule->Entries : UARNPCSchedule::DefaultEntriesForRole(Role);

	if (UARTimeOfDaySubsystem* Time = GetWorld()->GetSubsystem<UARTimeOfDaySubsystem>())
	{
		Time->OnTimeStep.AddDynamic(this, &ThisClass::HandleTimeStep);
	}
	if (UARNPCSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UARNPCSimulationSubsystem>())
	{
		Simulation->Register(this);
	}
	// Small random delay so a whole village does not path-find in the same frame.
	FTimerHandle StartTimer;
	GetWorld()->GetTimerManager().SetTimer(StartTimer, this, &ThisClass::Refresh, FMath::FRandRange(0.1f, 1.5f), false);
}

void UARNPCScheduleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(IdleTimer);
		if (UARTimeOfDaySubsystem* Time = World->GetSubsystem<UARTimeOfDaySubsystem>())
		{
			Time->OnTimeStep.RemoveAll(this);
		}
		if (UARNPCSimulationSubsystem* Simulation = World->GetSubsystem<UARNPCSimulationSubsystem>())
		{
			Simulation->Unregister(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

AAIController* UARNPCScheduleComponent::GetAIController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
}

FGameplayTag UARNPCScheduleComponent::GetCurrentActivity() const
{
	return Entries.IsValidIndex(CurrentIndex) ? Entries[CurrentIndex].Activity : FGameplayTag();
}

void UARNPCScheduleComponent::Refresh()
{
	const UARTimeOfDaySubsystem* Time = GetWorld()->GetSubsystem<UARTimeOfDaySubsystem>();
	const int32 Index = UARNPCSchedule::ResolveEntryIndex(Entries, Time ? Time->GetHour() : 12.f);
	if (Index != CurrentIndex)
	{
		StartEntry(Index);
	}
}

void UARNPCScheduleComponent::HandleTimeStep(float Hour)
{
	const int32 Index = UARNPCSchedule::ResolveEntryIndex(Entries, Hour);
	if (Index != CurrentIndex)
	{
		StartEntry(Index);
	}
}

AARScheduleAnchor* UARNPCScheduleComponent::ResolveAnchor(FName Slot) const
{
	if (const TObjectPtr<AARScheduleAnchor>* Found = Anchors.Find(Slot))
	{
		if (IsValid(*Found))
		{
			return *Found;
		}
	}
	// Sensible fallbacks keep incomplete setups working.
	for (const FName Fallback : { FName(TEXT("Market")), FName(TEXT("Home")) })
	{
		if (const TObjectPtr<AARScheduleAnchor>* Found = Anchors.Find(Fallback))
		{
			if (IsValid(*Found))
			{
				return *Found;
			}
		}
	}
	return nullptr;
}

void UARNPCScheduleComponent::StartEntry(int32 Index)
{
	CurrentIndex = Index;
	PatrolIndex = 0;
	GetWorld()->GetTimerManager().ClearTimer(IdleTimer);
	SetInside(false);
	GoToNextPoint();
}

FVector UARNPCScheduleComponent::PickDestination()
{
	const FARScheduleEntry* Entry = Entries.IsValidIndex(CurrentIndex) ? &Entries[CurrentIndex] : nullptr;
	const AARScheduleAnchor* Anchor = Entry ? ResolveAnchor(Entry->AnchorSlot) : nullptr;
	const FVector Center = Anchor ? Anchor->GetActorLocation() : SpawnLocation;

	if (Anchor && Anchor->GetNumPatrolPoints() > 0)
	{
		return Anchor->GetPatrolPoint(PatrolIndex++);
	}

	const bool bRoams = Entry && (Entry->Activity == ARTags::Activity_Wander || Entry->Activity == ARTags::Activity_Socialize
		|| Entry->Activity == ARTags::Activity_Patrol);
	const float Radius = Anchor ? Anchor->WanderRadius : 600.f;
	if (bRoams || !Anchor)
	{
		if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation Result;
			if (Nav->GetRandomReachablePointInRadius(Center, Radius, Result))
			{
				return Result.Location;
			}
		}
	}
	return Center;
}

void UARNPCScheduleComponent::GoToNextPoint()
{
	const FVector Destination = PickDestination();
	AAIController* AI = GetAIController();

	if (Level != EARSimulationLevel::Full || !AI)
	{
		// Reduced fidelity: no path finding, just be there.
		FVector Target = Destination;
		if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation Projected;
			if (Nav->ProjectPointToNavigation(Destination, Projected, FVector(200.f, 200.f, 400.f)))
			{
				Target = Projected.Location + FVector(0.f, 0.f, 95.f);
			}
		}
		GetOwner()->TeleportTo(Target, GetOwner()->GetActorRotation(), false, true);
		bTravelling = false;
		Arrive();
		return;
	}

	AI->ReceiveMoveCompleted.AddUniqueDynamic(this, &ThisClass::HandleMoveCompleted);

	bTravelling = true;
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Destination, 60.f, true, true, true, true);
	if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
	{
		bTravelling = false;
		Arrive();
	}
	else if (Result == EPathFollowingRequestResult::Failed)
	{
		bTravelling = false;
		GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &ThisClass::GoToNextPoint, FMath::FRandRange(3.f, 6.f), false);
	}
}

void UARNPCScheduleComponent::HandleMoveCompleted(FAIRequestID RequestID, EPathFollowingResult::Type Result)
{
	if (!bTravelling)
	{
		return;
	}
	bTravelling = false;
	if (Result == EPathFollowingResult::Success)
	{
		Arrive();
	}
	else
	{
		GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &ThisClass::GoToNextPoint, FMath::FRandRange(2.f, 5.f), false);
	}
}

void UARNPCScheduleComponent::Arrive()
{
	const FARScheduleEntry* Entry = Entries.IsValidIndex(CurrentIndex) ? &Entries[CurrentIndex] : nullptr;
	if (!Entry)
	{
		return;
	}

	const AARScheduleAnchor* Anchor = ResolveAnchor(Entry->AnchorSlot);
	if (Entry->bHideAtAnchor)
	{
		SetInside(true);
		return;
	}

	if (Anchor && Anchor->GetNumPatrolPoints() == 0 && Entry->Activity != ARTags::Activity_Wander)
	{
		// Stationary activity: face the work place like a person would.
		GetOwner()->SetActorRotation(FRotator(0.f, Anchor->GetActorRotation().Yaw, 0.f));
	}

	if (Level != EARSimulationLevel::Full)
	{
		// Simplified NPCs stay put; roaming resumes when the player comes close.
		return;
	}

	const bool bMovesOn = Entry->Activity == ARTags::Activity_Wander || Entry->Activity == ARTags::Activity_Patrol
		|| Entry->Activity == ARTags::Activity_Socialize || Entry->Activity == ARTags::Activity_Trade;
	const float Wait = bMovesOn ? FMath::FRandRange(6.f, 18.f) : FMath::FRandRange(25.f, 50.f);
	GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &ThisClass::GoToNextPoint, Wait, false);
}

void UARNPCScheduleComponent::SetInside(bool bNewInside)
{
	if (bInside == bNewInside)
	{
		return;
	}
	bInside = bNewInside;
	ApplyLevel();
}

void UARNPCScheduleComponent::SetSimulationLevel(EARSimulationLevel NewLevel)
{
	if (Level == NewLevel)
	{
		return;
	}
	const EARSimulationLevel Old = Level;
	Level = NewLevel;
	ApplyLevel();

	if (NewLevel != EARSimulationLevel::Full && bTravelling)
	{
		// Finish the current trip instantly instead of walking off-screen.
		if (AAIController* AI = GetAIController())
		{
			AI->StopMovement();
		}
		bTravelling = false;
		GoToNextPoint();
	}
	else if (NewLevel == EARSimulationLevel::Full && Old != EARSimulationLevel::Full && !bInside)
	{
		GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &ThisClass::GoToNextPoint, FMath::FRandRange(0.5f, 3.f), false);
	}
}

void UARNPCScheduleComponent::ApplyLevel()
{
	AActor* Owner = GetOwner();
	ACharacter* Character = Cast<ACharacter>(Owner);
	const bool bVisible = !bInside && Level != EARSimulationLevel::Dormant;
	const bool bAnimate = bVisible && Level == EARSimulationLevel::Full;

	Owner->SetActorHiddenInGame(!bVisible);
	Owner->SetActorEnableCollision(bVisible);
	if (Character)
	{
		Character->GetCharacterMovement()->SetComponentTickEnabled(bAnimate);
		Character->GetMesh()->SetComponentTickEnabled(bAnimate);
		Character->GetMesh()->bPauseAnims = !bAnimate;
	}
}
