#include "ARDamageModel.h"

float FARDamageModel::ArmorMitigation(float Armor)
{
	const float SafeArmor = FMath::Max(0.f, Armor);
	return SafeArmor / (SafeArmor + ArmorHalfValue);
}

FARDamageResult FARDamageModel::Compute(const FARDamageInput& In)
{
	FARDamageResult Result;
	if (In.bTargetInvulnerable || In.BaseDamage <= 0.f)
	{
		return Result;
	}

	float Damage = In.BaseDamage * (1.f + FMath::Max(0.f, In.ScalingStat) * StatScalingPerPoint);

	if (In.CritRoll < FMath::Clamp(In.CriticalChance, 0.f, 1.f))
	{
		Result.bCritical = true;
		Damage *= FMath::Max(1.f, In.CriticalMultiplier);
	}

	if (In.bPhysical)
	{
		Damage *= 1.f - ArmorMitigation(In.TargetArmor);
	}
	else
	{
		Damage *= 1.f - FMath::Clamp(In.TargetResistance, 0.f, MaxResistance);
	}

	if (In.bTargetBlockingFrontal)
	{
		Damage *= 1.f - FMath::Clamp(In.TargetBlockReduction, 0.f, 1.f);
	}

	Result.Amount = FMath::Max(0.f, Damage);
	return Result;
}
