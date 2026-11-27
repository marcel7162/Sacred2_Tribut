#include "ARAttackTypes.h"

float FARCombatSeriesMath::TotalCooldown(TConstArrayView<FARAttackStep> Steps, float Factor)
{
	float Sum = 0.f;
	for (const FARAttackStep& Step : Steps)
	{
		Sum += Step.Cooldown;
	}
	return Sum * FMath::Max(0.f, Factor);
}

float FARCombatSeriesMath::TotalManaCost(TConstArrayView<FARAttackStep> Steps)
{
	float Sum = 0.f;
	for (const FARAttackStep& Step : Steps)
	{
		Sum += Step.ManaCost;
	}
	return Sum;
}

float FARCombatSeriesMath::TotalStaminaCost(TConstArrayView<FARAttackStep> Steps)
{
	float Sum = 0.f;
	for (const FARAttackStep& Step : Steps)
	{
		Sum += Step.StaminaCost;
	}
	return Sum;
}

void FARCombatSeriesMath::ApplyChainBonus(TArray<FARAttackStep>& Steps)
{
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		const float Multiplier = 1.f + ChainDamageBonusPerStep * Index;
		Steps[Index].BaseDamage *= Multiplier;
		Steps[Index].StatusDamagePerSecond *= Multiplier;
	}
}
