#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ARRegionSubsystem.generated.h"

class UARRegionDefinition;
class AARRegionVolume;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FARRegionChanged, const UARRegionDefinition*, NewRegion);

/**
 * Tracks which region the player is in. Region volumes may overlap (smooth borders); the most
 * recently entered volume with the highest priority wins.
 */
UCLASS()
class ARWORLD_API UARRegionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void NotifyEntered(AARRegionVolume* Volume);
	void NotifyLeft(AARRegionVolume* Volume);

	UFUNCTION(BlueprintPure, Category = "AR|Region")
	const UARRegionDefinition* GetActiveRegion() const { return ActiveRegion.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "AR|Region")
	FARRegionChanged OnRegionChanged;

private:
	void Reevaluate();

	TArray<TWeakObjectPtr<AARRegionVolume>> Stack;
	TWeakObjectPtr<const UARRegionDefinition> ActiveRegion;
};
