#pragma once

#include "CoreMinimal.h"
#include "ARGameplayAbility.h"
#include "ARAttackTypes.h"
#include "ARAttackAbilityBase.generated.h"

/**
 * Executes a sequence of FARAttackSteps with data-driven timing:
 *   start -> (face target, motion-warp target, montage, cast FX) -> HitTime -> hit -> Duration -> next
 * Subclasses decide which steps run (combo chain, combat series...).
 */
UCLASS(Abstract)
class ARCOMBAT_API UARAttackAbilityBase : public UARGameplayAbility
{
	GENERATED_BODY()

public:
	UARAttackAbilityBase();

	/** Name of the motion warping target set for attack montages with a Motion Warping notify. */
	static const FName WarpTargetName;

protected:
	/** Starts executing Steps from StartIndex. Ends the ability via OnStepsFinished when done. */
	void RunSteps(const TArray<FARAttackStep>& InSteps, int32 StartIndex = 0);

	/** Called after each step finished; return false to stop the sequence early. */
	virtual bool ShouldContinueAfterStep(int32 FinishedIndex) { return true; }

	/** Default: ends the ability. */
	virtual void OnStepsFinished();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	int32 GetCurrentStepIndex() const { return CurrentStep; }

	/** Range for the soft-lock target search when a step starts. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Attack")
	float SoftLockRange = 900.f;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Attack")
	float SoftLockAngle = 140.f;

private:
	void StartStep(int32 Index);
	void ExecuteHit();

	UFUNCTION()
	void HandleHitTime();

	UFUNCTION()
	void HandleStepEnd();

	TArray<FARAttackStep> Steps;
	int32 CurrentStep = INDEX_NONE;
	TWeakObjectPtr<AActor> LockedTarget;
};
