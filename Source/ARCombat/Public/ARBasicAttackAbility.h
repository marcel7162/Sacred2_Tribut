#pragma once

#include "CoreMinimal.h"
#include "ARAttackAbilityBase.h"
#include "ARBasicAttackAbility.generated.h"

class UARAttackSetDefinition;

/**
 * Basic attack combo. Pressing attack again during a swing buffers the next swing; pressing
 * shortly after a combo ended continues it. Steps come from the spec's UARAttackSetDefinition
 * source object (weapon / creature specific) or, if absent, from DefaultAttackSet.
 */
UCLASS()
class ARCOMBAT_API UARBasicAttackAbility : public UARAttackAbilityBase
{
	GENERATED_BODY()

public:
	UARBasicAttackAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual float GetStaminaCost() const override;

protected:
	virtual bool ShouldContinueAfterStep(int32 FinishedIndex) override;
	virtual void OnStepsFinished() override;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Attack")
	TObjectPtr<UARAttackSetDefinition> DefaultAttackSet;

private:
	const UARAttackSetDefinition* ResolveAttackSet(const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilitySpecHandle Handle) const;

	bool bNextQueued = false;
	int32 LastFinishedIndex = INDEX_NONE;
	double LastFinishedTime = -1000.0;
	int32 PendingStaminaStep = 0;
	TWeakObjectPtr<const UARAttackSetDefinition> ActiveSet;
};
