#include "ARCombatSeriesComponent.h"
#include "ARCombatSeriesAbility.h"
#include "ARSkillDefinition.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"

UARCombatSeriesComponent::UARCombatSeriesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Series.SetNum(ARTags::MaxCombatSeriesSlots);
}

void UARCombatSeriesComponent::LearnSkill(UARSkillDefinition* Skill, int32 Rank)
{
	if (!Skill)
	{
		return;
	}
	for (FARSkillRank& Entry : KnownSkills)
	{
		if (Entry.Skill == Skill)
		{
			Entry.Rank = FMath::Clamp(FMath::Max(Entry.Rank, Rank), 1, Skill->MaxRank);
			return;
		}
	}
	FARSkillRank& NewEntry = KnownSkills.AddDefaulted_GetRef();
	NewEntry.Skill = Skill;
	NewEntry.Rank = FMath::Clamp(Rank, 1, Skill->MaxRank);
}

bool UARCombatSeriesComponent::KnowsSkill(const UARSkillDefinition* Skill) const
{
	return GetSkillRank(Skill) > 0;
}

int32 UARCombatSeriesComponent::GetSkillRank(const UARSkillDefinition* Skill) const
{
	for (const FARSkillRank& Entry : KnownSkills)
	{
		if (Entry.Skill == Skill)
		{
			return Entry.Rank;
		}
	}
	return 0;
}

bool UARCombatSeriesComponent::AssignSkill(int32 SeriesIndex, int32 StepIndex, UARSkillDefinition* Skill)
{
	if (!Series.IsValidIndex(SeriesIndex) || !Skill || !KnowsSkill(Skill))
	{
		return false;
	}
	TArray<TObjectPtr<UARSkillDefinition>>& Skills = Series[SeriesIndex].Skills;
	if (StepIndex < 0 || StepIndex > Skills.Num() || StepIndex >= MaxSkillsPerSeries)
	{
		return false;
	}
	if (StepIndex == Skills.Num())
	{
		Skills.Add(Skill);
	}
	else
	{
		Skills[StepIndex] = Skill;
	}
	OnSeriesChanged.Broadcast(SeriesIndex);
	return true;
}

void UARCombatSeriesComponent::ClearSeries(int32 SeriesIndex)
{
	if (Series.IsValidIndex(SeriesIndex))
	{
		Series[SeriesIndex].Skills.Reset();
		OnSeriesChanged.Broadcast(SeriesIndex);
	}
}

void UARCombatSeriesComponent::SetSeriesName(int32 SeriesIndex, const FText& Name)
{
	if (Series.IsValidIndex(SeriesIndex))
	{
		Series[SeriesIndex].Name = Name;
		OnSeriesChanged.Broadcast(SeriesIndex);
	}
}

const FARCombatSeries& UARCombatSeriesComponent::GetSeries(int32 SeriesIndex) const
{
	static const FARCombatSeries Empty;
	return Series.IsValidIndex(SeriesIndex) ? Series[SeriesIndex] : Empty;
}

TArray<FARAttackStep> UARCombatSeriesComponent::GetResolvedSteps(int32 SeriesIndex) const
{
	TArray<FARAttackStep> Steps;
	if (!Series.IsValidIndex(SeriesIndex))
	{
		return Steps;
	}
	for (const TObjectPtr<UARSkillDefinition>& Skill : Series[SeriesIndex].Skills)
	{
		if (Skill && Steps.Num() < MaxSkillsPerSeries)
		{
			Steps.Add(Skill->GetStepForRank(FMath::Max(1, GetSkillRank(Skill))));
		}
	}
	FARCombatSeriesMath::ApplyChainBonus(Steps);
	return Steps;
}

float UARCombatSeriesComponent::GetSeriesCooldown(int32 SeriesIndex) const
{
	return FARCombatSeriesMath::TotalCooldown(GetResolvedSteps(SeriesIndex), CooldownFactor);
}

void UARCombatSeriesComponent::GetSeriesCost(int32 SeriesIndex, float& OutMana, float& OutStamina) const
{
	const TArray<FARAttackStep> Steps = GetResolvedSteps(SeriesIndex);
	OutMana = FARCombatSeriesMath::TotalManaCost(Steps);
	OutStamina = FARCombatSeriesMath::TotalStaminaCost(Steps);
}

void UARCombatSeriesComponent::GrantSeriesAbilities(UAbilitySystemComponent* ASC)
{
	if (!ASC || GrantedTo == ASC)
	{
		return;
	}
	GrantedHandles.RevokeFrom(GrantedTo.Get());
	GrantedTo = ASC;

	for (int32 Slot = 0; Slot < FMath::Min(Series.Num(), ARTags::MaxCombatSeriesSlots); ++Slot)
	{
		FGameplayAbilitySpec Spec(UARCombatSeriesAbility::StaticClass(), 1, Slot, this);
		Spec.GetDynamicSpecSourceTags().AddTag(ARTags::GetSeriesInputTag(Slot));
		GrantedHandles.Abilities.Add(ASC->GiveAbility(Spec));
	}
}
