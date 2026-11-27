#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "ARRegionDefinition.h"
#include "ARWeatherSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FARWeatherChanged, FGameplayTag, NewWeather, float, TransitionSeconds);

/**
 * Weather simulation: which weather is active, for how long, and transitions between states.
 * Only weather allowed by the player's current region can be rolled (no snow in warm lands).
 * Presentation (fog, clouds, precipitation) is done by AARSkyController.
 */
UCLASS()
class ARWORLD_API UARWeatherSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "AR|Weather")
	FGameplayTag GetCurrentWeather() const { return Current; }

	UFUNCTION(BlueprintPure, Category = "AR|Weather")
	FGameplayTag GetPreviousWeather() const { return Previous; }

	/** 0 = fully previous weather, 1 = fully current weather. */
	UFUNCTION(BlueprintPure, Category = "AR|Weather")
	float GetTransitionAlpha() const;

	UFUNCTION(BlueprintCallable, Category = "AR|Weather")
	void ForceWeather(FGameplayTag Weather, float TransitionSeconds = 20.f);

	UPROPERTY(BlueprintAssignable, Category = "AR|Weather")
	FARWeatherChanged OnWeatherChanged;

	/** Game hours a weather state lasts (random in range). */
	UPROPERTY(EditAnywhere, Category = "AR|Weather")
	FVector2D DurationHours = FVector2D(2.f, 6.f);

	UPROPERTY(EditAnywhere, Category = "AR|Weather")
	float TransitionSeconds = 45.f;

	/** Picks an entry by weight. Roll in [0, 1). Returns an empty tag for an empty table. */
	static FGameplayTag PickWeighted(const TArray<FARWeatherChance>& Table, float Roll);

private:
	UFUNCTION()
	void HandleTimeStep(float Hour);

	UFUNCTION()
	void HandleRegionChanged(const UARRegionDefinition* Region);

	void RollNext(float InTransitionSeconds);
	bool IsAllowed(const FGameplayTag& Weather) const;

	FGameplayTag Current;
	FGameplayTag Previous;
	double TransitionStart = 0.0;
	float TransitionLength = 1.f;
	float HoursRemaining = 4.f;
	float LastHour = -1.f;
	TArray<FARWeatherChance> ActiveTable;
};
