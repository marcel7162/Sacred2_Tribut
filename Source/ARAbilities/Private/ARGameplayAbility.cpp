#include "ARGameplayAbility.h"
#include "ARAbilitySystemComponent.h"
#include "ARGameplayEffects.h"
#include "ARVitalAttributeSet.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"

UARGameplayAbility::UARGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	ActivationBlockedTags.AddTag(ARTags::State_Dead);
	ActivationBlockedTags.AddTag(ARTags::State_Stunned);
}

UARAbilitySystemComponent* UARGameplayAbility::GetARAbilitySystemComponent() const
{
	return Cast<UARAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
}

const FGameplayTagContainer* UARGameplayAbility::GetCooldownTags() const
{
	return CooldownTags.IsEmpty() ? nullptr : &CooldownTags;
}

void UARGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const float Duration = GetCooldownDuration();
	const FGameplayTagContainer* Tags = GetCooldownTags();
	if (Duration <= 0.f || !Tags)
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, UARCooldownEffect::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->DynamicGrantedTags.AppendTags(*Tags);
		SpecHandle.Data->SetSetByCallerMagnitude(ARTags::Data_Cooldown, Duration);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

bool UARGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UARVitalAttributeSet* Vitals = ASC ? ASC->GetSet<UARVitalAttributeSet>() : nullptr;
	if (!Vitals)
	{
		return GetManaCost() <= 0.f && GetStaminaCost() <= 0.f;
	}

	// Stamina actions are allowed while any stamina is left (forgiving action-RPG feel; the pool
	// is clamped at zero), whereas mana must be fully available.
	const bool bManaOk = Vitals->GetMana() >= GetManaCost();
	const bool bStaminaOk = GetStaminaCost() <= 0.f || Vitals->GetStamina() > 1.f;
	return bManaOk && bStaminaOk;
}

void UARGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		return;
	}

	if (const float Mana = GetManaCost(); Mana > 0.f)
	{
		ASC->ApplyModToAttribute(UARVitalAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, -Mana);
	}
	if (const float Stamina = GetStaminaCost(); Stamina > 0.f)
	{
		ASC->ApplyModToAttribute(UARVitalAttributeSet::GetStaminaAttribute(), EGameplayModOp::Additive, -Stamina);
		if (UARAbilitySystemComponent* ARASC = Cast<UARAbilitySystemComponent>(ASC))
		{
			ARASC->NotifyStaminaSpent();
		}
	}
}

void UARGameplayAbility::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);

	if (ActivationPolicy == EARAbilityActivationPolicy::OnGranted && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->TryActivateAbility(Spec.Handle);
	}
}

void UARGameplayAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	if (ActivationPolicy == EARAbilityActivationPolicy::WhileInputActive && IsActive())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}
