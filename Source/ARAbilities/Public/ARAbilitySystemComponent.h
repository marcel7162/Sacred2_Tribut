#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "ARAbilitySystemComponent.generated.h"

/**
 * Project ASC.
 *  - Routes input tags to abilities (abilities carry their input tag in the spec's dynamic tags).
 *  - Runs resource regeneration / sprint drain on a low-frequency timer instead of ticking.
 * Single-player first: resource ticks use ApplyModToAttribute directly (no prediction needed).
 */
UCLASS(ClassGroup = (AR), meta = (BlueprintSpawnableComponent))
class ARABILITIES_API UARAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UARAbilitySystemComponent();

	/** Activate / forward press to every ability bound to InputTag. */
	void AbilityInputTagPressed(const FGameplayTag& InputTag);
	/** Forward release to active abilities bound to InputTag (ends hold abilities like Block). */
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/** Try to activate the first ability whose asset tags match AbilityTag. Used by AI. */
	bool TryActivateAbilityByTag(const FGameplayTag& AbilityTag);

	/** Remaining time and total duration of the longest active effect granting any of the tags. */
	bool GetCooldownRemaining(const FGameplayTagContainer& CooldownTags, float& OutRemaining, float& OutDuration) const;

	/** Starts the regeneration timer. Called by the owning character once attributes are initialized. */
	void StartVitalRegeneration();
	void StopVitalRegeneration();

	/** Seconds between regeneration steps. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Regeneration", meta = (ClampMin = "0.05"))
	float RegenInterval = 0.2f;

	/** Stamina per second drained while State.Sprinting is present. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Regeneration")
	float SprintStaminaDrainPerSecond = 15.f;

	/** Seconds after the last stamina spend before stamina starts regenerating. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Regeneration")
	float StaminaRegenDelay = 1.0f;

	/** Notifies regen that stamina was spent (abilities, sprint) to apply the regen delay. */
	void NotifyStaminaSpent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RegenStep();

	FTimerHandle RegenTimer;
	double LastStaminaSpendTime = -1000.0;
};
