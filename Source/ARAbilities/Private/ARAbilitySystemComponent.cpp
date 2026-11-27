#include "ARAbilitySystemComponent.h"
#include "ARVitalAttributeSet.h"
#include "ARGameplayTags.h"
#include "Engine/World.h"
#include "TimerManager.h"

UARAbilitySystemComponent::UARAbilitySystemComponent()
{
	// Single-player: no replication cost. Mode kept explicit for a later multiplayer pass.
	SetIsReplicatedByDefault(false);
}

void UARAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			continue;
		}

		Spec.InputPressed = true;
		if (Spec.IsActive())
		{
			// Lets combo abilities buffer the next step.
			AbilitySpecInputPressed(Spec);
		}
		else
		{
			TryActivateAbility(Spec.Handle);
		}
	}
}

void UARAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			Spec.InputPressed = false;
			if (Spec.IsActive())
			{
				AbilitySpecInputReleased(Spec);
			}
		}
	}
}

bool UARAbilitySystemComponent::TryActivateAbilityByTag(const FGameplayTag& AbilityTag)
{
	return TryActivateAbilitiesByTag(FGameplayTagContainer(AbilityTag), true);
}

bool UARAbilitySystemComponent::GetCooldownRemaining(const FGameplayTagContainer& CooldownTags, float& OutRemaining, float& OutDuration) const
{
	OutRemaining = 0.f;
	OutDuration = 0.f;
	if (CooldownTags.IsEmpty())
	{
		return false;
	}

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);
	const TArray<TPair<float, float>> Times = GetActiveEffectsTimeRemainingAndDuration(Query);
	for (const TPair<float, float>& Entry : Times)
	{
		if (Entry.Key > OutRemaining)
		{
			OutRemaining = Entry.Key;
			OutDuration = Entry.Value;
		}
	}
	return OutRemaining > 0.f;
}

void UARAbilitySystemComponent::StartVitalRegeneration()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RegenTimer, this, &ThisClass::RegenStep, RegenInterval, true);
	}
}

void UARAbilitySystemComponent::StopVitalRegeneration()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RegenTimer);
	}
}

void UARAbilitySystemComponent::NotifyStaminaSpent()
{
	if (const UWorld* World = GetWorld())
	{
		LastStaminaSpendTime = World->GetTimeSeconds();
	}
}

void UARAbilitySystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVitalRegeneration();
	Super::EndPlay(EndPlayReason);
}

void UARAbilitySystemComponent::RegenStep()
{
	const UARVitalAttributeSet* Vitals = GetSet<UARVitalAttributeSet>();
	const UWorld* World = GetWorld();
	if (!Vitals || !World || HasMatchingGameplayTag(ARTags::State_Dead))
	{
		return;
	}

	const float Dt = RegenInterval;

	if (Vitals->GetHealth() < Vitals->GetMaxHealth() && Vitals->GetHealthRegen() > 0.f)
	{
		ApplyModToAttribute(UARVitalAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, Vitals->GetHealthRegen() * Dt);
	}
	if (Vitals->GetMana() < Vitals->GetMaxMana() && Vitals->GetManaRegen() > 0.f)
	{
		ApplyModToAttribute(UARVitalAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, Vitals->GetManaRegen() * Dt);
	}

	if (HasMatchingGameplayTag(ARTags::State_Sprinting))
	{
		ApplyModToAttribute(UARVitalAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, -SprintStaminaDrainPerSecond * Dt);
		NotifyStaminaSpent();
	}
	else if (World->GetTimeSeconds() - LastStaminaSpendTime >= StaminaRegenDelay
		&& !HasMatchingGameplayTag(ARTags::State_Blocking)
		&& Vitals->GetStamina() < Vitals->GetMaxStamina())
	{
		ApplyModToAttribute(UARVitalAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, Vitals->GetStaminaRegen() * Dt);
	}
}
