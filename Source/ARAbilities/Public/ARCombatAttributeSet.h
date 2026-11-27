#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "ARAttributeMacros.h"
#include "ARCombatAttributeSet.generated.h"

/**
 * Primary RPG attributes and derived combat values.
 *  - Strength     : scales physical damage
 *  - Dexterity    : scales critical chance (via progression effects, Phase 5)
 *  - Intelligence : scales elemental/magic damage
 *  - Endurance    : feeds MaxHealth / MaxStamina (Phase 5)
 *  - Willpower    : feeds MaxMana and resistances (Phase 5)
 * Resistances are fractions in [0, 1], capped in the damage model.
 */
UCLASS()
class ARABILITIES_API UARCombatAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UARCombatAttributeSet();

	UPROPERTY(BlueprintReadOnly, Category = "AR|Primary") FGameplayAttributeData Strength;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Strength);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Primary") FGameplayAttributeData Dexterity;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Dexterity);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Primary") FGameplayAttributeData Intelligence;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Intelligence);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Primary") FGameplayAttributeData Endurance;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Endurance);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Primary") FGameplayAttributeData Willpower;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Willpower);

	UPROPERTY(BlueprintReadOnly, Category = "AR|Combat") FGameplayAttributeData Armor;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, Armor);
	/** Chance in [0, 1]. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Combat") FGameplayAttributeData CriticalChance;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, CriticalChance);
	/** Damage multiplier on critical hits (>= 1). */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Combat") FGameplayAttributeData CriticalMultiplier;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, CriticalMultiplier);
	/** Fraction of frontal damage absorbed while blocking, [0, 1]. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Combat") FGameplayAttributeData BlockReduction;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, BlockReduction);

	UPROPERTY(BlueprintReadOnly, Category = "AR|Resistance") FGameplayAttributeData ResistFire;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, ResistFire);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Resistance") FGameplayAttributeData ResistFrost;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, ResistFrost);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Resistance") FGameplayAttributeData ResistLightning;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, ResistLightning);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Resistance") FGameplayAttributeData ResistPoison;
	AR_ATTRIBUTE_ACCESSORS(UARCombatAttributeSet, ResistPoison);

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
