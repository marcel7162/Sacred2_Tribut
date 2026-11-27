#include "ARNPCSimulationSubsystem.h"
#include "ARNPCScheduleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void UARNPCSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	InWorld.GetTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateLevels, UpdateInterval, true);
}

void UARNPCSimulationSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}
	Components.Reset();
	Super::Deinitialize();
}

void UARNPCSimulationSubsystem::Register(UARNPCScheduleComponent* Component)
{
	Components.AddUnique(Component);
}

void UARNPCSimulationSubsystem::Unregister(UARNPCScheduleComponent* Component)
{
	Components.Remove(Component);
}

void UARNPCSimulationSubsystem::UpdateLevels()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const FVector PlayerLocation = Player->GetActorLocation();
	constexpr float Hysteresis = 1.1f;

	Components.RemoveAll([](const TWeakObjectPtr<UARNPCScheduleComponent>& Entry) { return !Entry.IsValid(); });
	for (const TWeakObjectPtr<UARNPCScheduleComponent>& Entry : Components)
	{
		UARNPCScheduleComponent* Component = Entry.Get();
		const float DistSq = FVector::DistSquared(Component->GetOwner()->GetActorLocation(), PlayerLocation);
		const EARSimulationLevel Current = Component->GetSimulationLevel();

		// Leaving a level requires going a bit further than entering it.
		const float FullLimit = FullDistance * (Current == EARSimulationLevel::Full ? Hysteresis : 1.f);
		const float ReducedLimit = ReducedDistance * (Current != EARSimulationLevel::Dormant ? Hysteresis : 1.f);

		EARSimulationLevel Target = EARSimulationLevel::Dormant;
		if (DistSq < FMath::Square(FullLimit))
		{
			Target = EARSimulationLevel::Full;
		}
		else if (DistSq < FMath::Square(ReducedLimit))
		{
			Target = EARSimulationLevel::Reduced;
		}
		Component->SetSimulationLevel(Target);
	}
}
