#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "ARAttributeMacros.h"
#include "ARVitalAttributeSet.generated.h"

DECLARE_MULTICAST_DELEGATE_FourParams(FARDamageTakenEvent, AActor* /*Instigator*/, AActor* /*Causer*/, float /*Amount*/, bool /*bCritical*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FAROutOfHealthEvent, AActor* /*Instigator*/);

/**
 * Health, mana and stamina pools plus their regeneration rates.
 * Damage enters through the meta attributes IncomingDamage / IncomingCriticalDamage, which are
 * written exclusively by UARDamageExecution and converted to health loss here.
 */
UCLASS()
class ARABILITIES_API UARVitalAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UARVitalAttributeSet();

	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData Health;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, Health);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData MaxHealth;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, MaxHealth);
	/** Health per second. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData HealthRegen;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, HealthRegen);

	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData Mana;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, Mana);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData MaxMana;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, MaxMana);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData ManaRegen;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, ManaRegen);

	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData Stamina;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, Stamina);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData MaxStamina;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, MaxStamina);
	UPROPERTY(BlueprintReadOnly, Category = "AR|Vitals") FGameplayAttributeData StaminaRegen;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, StaminaRegen);

	/** Meta attribute: final (mitigated) damage of a normal hit. Not persistent. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Meta") FGameplayAttributeData IncomingDamage;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, IncomingDamage);
	/** Meta attribute: final (mitigated) damage of a critical hit. Not persistent. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Meta") FGameplayAttributeData IncomingCriticalDamage;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, IncomingCriticalDamage);
	/** Meta attribute: healing amount. Not persistent. */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Meta") FGameplayAttributeData IncomingHealing;
	AR_ATTRIBUTE_ACCESSORS(UARVitalAttributeSet, IncomingHealing);

	/** Fired after health was reduced by a damage execution. */
	FARDamageTakenEvent OnDamageTaken;
	/** Fired exactly once when health reaches zero. */
	FAROutOfHealthEvent OnOutOfHealth;

	bool IsOutOfHealth() const { return bOutOfHealth; }

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
	void ApplyDamage(float Amount, bool bCritical, const struct FGameplayEffectModCallbackData& Data);

	bool bOutOfHealth = false;
};
