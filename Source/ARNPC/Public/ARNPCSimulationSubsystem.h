#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ARNPCSimulationSubsystem.generated.h"

class UARNPCScheduleComponent;

/**
 * Scales NPC cost with distance to the player ("simulation LOD"). Every UpdateInterval the
 * registered NPCs are bucketed into Full / Reduced / Dormant, with hysteresis to avoid flicker.
 * Hundreds of villagers cost a few distance checks per second; only nearby ones path-find.
 */
UCLASS()
class ARNPC_API UARNPCSimulationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	void Register(UARNPCScheduleComponent* Component);
	void Unregister(UARNPCScheduleComponent* Component);

	int32 GetNumRegistered() const { return Components.Num(); }

	/** Within this distance NPCs are fully simulated (cm). */
	float FullDistance = 6000.f;
	/** Within this distance NPCs are visible but simplified (cm). */
	float ReducedDistance = 16000.f;
	float UpdateInterval = 0.5f;

private:
	void UpdateLevels();

	TArray<TWeakObjectPtr<UARNPCScheduleComponent>> Components;
	FTimerHandle UpdateTimer;
};
