#include "ARCombatSeriesAbility.h"
#include "ARCombatSeriesComponent.h"
#include "ARGameplayTags.h"

UARCombatSeriesAbility::UARCombatSeriesAbility()
{
	SetAssetTags(FGameplayTagContainer(ARTags::Ability_Series));
}

void UARCombatSeriesAbility::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	SlotIndex = Spec.InputID;
	SeriesComponent = Cast<UARCombatSeriesComponent>(Spec.SourceObject.Get());

	CooldownTags.Reset();
	const FGameplayTag CooldownTag = ARTags::GetSeriesCooldownTag(SlotIndex);
	if (CooldownTag.IsValid())
	{
		CooldownTags.AddTag(CooldownTag);
	}

	Super::OnGiveAbility(ActorInfo, Spec);
}

bool UARCombatSeriesAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UARCombatSeriesComponent* Component = SeriesComponent.Get();
	return Component && !Component->GetSeries(SlotIndex).Skills.IsEmpty()
		&& Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UARCombatSeriesAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	RunSteps(SeriesComponent.IsValid() ? SeriesComponent->GetResolvedSteps(SlotIndex) : TArray<FARAttackStep>());
}

float UARCombatSeriesAbility::GetManaCost() const
{
	float Mana = 0.f, Stamina = 0.f;
	if (SeriesComponent.IsValid())
	{
		SeriesComponent->GetSeriesCost(SlotIndex, Mana, Stamina);
	}
	return Mana;
}

float UARCombatSeriesAbility::GetStaminaCost() const
{
	float Mana = 0.f, Stamina = 0.f;
	if (SeriesComponent.IsValid())
	{
		SeriesComponent->GetSeriesCost(SlotIndex, Mana, Stamina);
	}
	return Stamina;
}

float UARCombatSeriesAbility::GetCooldownDuration() const
{
	return SeriesComponent.IsValid() ? SeriesComponent->GetSeriesCooldown(SlotIndex) : 0.f;
}
