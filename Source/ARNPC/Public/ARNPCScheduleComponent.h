#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ARNPCSchedule.h"
#include "Navigation/PathFollowingComponent.h"
#include "ARNPCScheduleComponent.generated.h"

class AARScheduleAnchor;
class UARNPCSchedule;
class AAIController;

UENUM(BlueprintType)
enum class EARSimulationLevel : uint8
{
	/** Near the player: navmesh movement, animation, interaction. */
	Full,
	/** Mid distance: visible, but jumps to activity locations instead of walking. */
	Reduced,
	/** Far away: hidden and frozen; only the schedule state advances. */
	Dormant
};

/**
 * Drives an NPC's daily routine from the time-of-day clock (event-driven, no tick).
 * The NPC simulation subsystem lowers the fidelity of distant NPCs via SetSimulationLevel.
 */
UCLASS(ClassGroup = (AR), meta = (BlueprintSpawnableComponent))
class ARNPC_API UARNPCScheduleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UARNPCScheduleComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Schedule")
	TObjectPtr<UARNPCSchedule> Schedule;

	/** Used when Schedule is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Schedule")
	EARNPCRole Role = EARNPCRole::Villager;

	/** Anchor per slot name ("Home", "Work", ...). Filled by the settlement generator or by hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Schedule")
	TMap<FName, TObjectPtr<AARScheduleAnchor>> Anchors;

	UFUNCTION(BlueprintPure, Category = "AR|Schedule")
	FGameplayTag GetCurrentActivity() const;

	UFUNCTION(BlueprintPure, Category = "AR|Schedule")
	bool IsInside() const { return bInside; }

	void SetSimulationLevel(EARSimulationLevel NewLevel);
	EARSimulationLevel GetSimulationLevel() const { return Level; }

	/** Re-evaluates the routine immediately (e.g. after time skips). */
	void Refresh();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleTimeStep(float Hour);

	UFUNCTION()
	void HandleMoveCompleted(FAIRequestID RequestID, EPathFollowingResult::Type Result);

	void StartEntry(int32 Index);
	void GoToNextPoint();
	void Arrive();
	void SetInside(bool bNewInside);
	FVector PickDestination();
	AARScheduleAnchor* ResolveAnchor(FName Slot) const;
	AAIController* GetAIController() const;
	void ApplyLevel();

	TArray<FARScheduleEntry> Entries;
	int32 CurrentIndex = INDEX_NONE;
	int32 PatrolIndex = 0;
	bool bInside = false;
	bool bTravelling = false;
	FVector SpawnLocation = FVector::ZeroVector;
	EARSimulationLevel Level = EARSimulationLevel::Full;
	FTimerHandle IdleTimer;
};
