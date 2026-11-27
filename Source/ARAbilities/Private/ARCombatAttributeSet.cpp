#include "ARCombatAttributeSet.h"

UARCombatAttributeSet::UARCombatAttributeSet()
{
	InitStrength(10.f);
	InitDexterity(10.f);
	InitIntelligence(10.f);
	InitEndurance(10.f);
	InitWillpower(10.f);
	InitArmor(0.f);
	InitCriticalChance(0.05f);
	InitCriticalMultiplier(1.5f);
	InitBlockReduction(0.6f);
	InitResistFire(0.f);
	InitResistFrost(0.f);
	InitResistLightning(0.f);
	InitResistPoison(0.f);
}

void UARCombatAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetCriticalChanceAttribute() || Attribute == GetBlockReductionAttribute()
		|| Attribute == GetResistFireAttribute() || Attribute == GetResistFrostAttribute()
		|| Attribute == GetResistLightningAttribute() || Attribute == GetResistPoisonAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
	}
	else if (Attribute == GetCriticalMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UARCombatAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UARCombatAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}
