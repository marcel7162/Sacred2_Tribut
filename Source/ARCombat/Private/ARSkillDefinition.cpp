#include "ARSkillDefinition.h"

FARAttackStep UARSkillDefinition::GetStepForRank(int32 Rank) const
{
	const int32 Extra = FMath::Clamp(Rank, 1, FMath::Max(1, MaxRank)) - 1;

	FARAttackStep Result = Step;
	const float DamageScale = 1.f + DamagePerRank * Extra;
	Result.BaseDamage *= DamageScale;
	Result.StatusDamagePerSecond *= DamageScale;
	Result.Cooldown *= FMath::Max(0.3f, 1.f - CooldownReductionPerRank * Extra);
	const float CostScale = 1.f + CostIncreasePerRank * Extra;
	Result.ManaCost *= CostScale;
	Result.StaminaCost *= CostScale;
	return Result;
}

FPrimaryAssetId UARSkillDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ARSkill"), GetFName());
}
