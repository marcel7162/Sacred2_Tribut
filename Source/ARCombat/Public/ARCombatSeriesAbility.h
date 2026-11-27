#pragma once

#include "CoreMinimal.h"
#include "ARAttackAbilityBase.h"
#include "ARCombatSeriesAbility.generated.h"

class UARCombatSeriesComponent;

/**
 * Executes one combat series slot. Slot index = spec InputID, data source = spec SourceObject
 * (the owner's UARCombatSeriesComponent). Cost and cooldown are the sums of the composed skills.
 */
UCLASS()
class ARCOMBAT_API UARCombatSeriesAbility : public UARAttackAbilityBase
{
	GENERATED_BODY()

public:
	UARCombatSeriesAbility();

	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual float GetManaCost() const override;
	virtual float GetStaminaCost() const override;
	virtual float GetCooldownDuration() const override;

	int32 GetSlotIndex() const { return SlotIndex; }

private:
	TWeakObjectPtr<UARCombatSeriesComponent> SeriesComponent;
	int32 SlotIndex = INDEX_NONE;
};
