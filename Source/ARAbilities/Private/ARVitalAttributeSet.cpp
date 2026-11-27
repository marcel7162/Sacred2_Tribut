#include "ARVitalAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "AbilitySystemComponent.h"

UARVitalAttributeSet::UARVitalAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitHealthRegen(1.f);
	InitMana(50.f);
	InitMaxMana(50.f);
	InitManaRegen(2.f);
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitStaminaRegen(18.f);
	InitIncomingDamage(0.f);
	InitIncomingCriticalDamage(0.f);
	InitIncomingHealing(0.f);
}

void UARVitalAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMana());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
	else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxManaAttribute() || Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
}

void UARVitalAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UARVitalAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UARVitalAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// Keep current pools inside their (possibly lowered) maximum.
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}
	if (Attribute == GetMaxHealthAttribute() && GetHealth() > NewValue)
	{
		ASC->ApplyModToAttribute(GetHealthAttribute(), EGameplayModOp::Override, NewValue);
	}
	else if (Attribute == GetMaxManaAttribute() && GetMana() > NewValue)
	{
		ASC->ApplyModToAttribute(GetManaAttribute(), EGameplayModOp::Override, NewValue);
	}
	else if (Attribute == GetMaxStaminaAttribute() && GetStamina() > NewValue)
	{
		ASC->ApplyModToAttribute(GetStaminaAttribute(), EGameplayModOp::Override, NewValue);
	}

	if (bOutOfHealth && Attribute == GetHealthAttribute() && NewValue > 0.f)
	{
		// Resurrection / respawn healed us.
		bOutOfHealth = false;
	}
}

void UARVitalAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	const FGameplayAttribute& Attribute = Data.EvaluatedData.Attribute;
	if (Attribute == GetIncomingDamageAttribute())
	{
		const float Amount = GetIncomingDamage();
		SetIncomingDamage(0.f);
		ApplyDamage(Amount, false, Data);
	}
	else if (Attribute == GetIncomingCriticalDamageAttribute())
	{
		const float Amount = GetIncomingCriticalDamage();
		SetIncomingCriticalDamage(0.f);
		ApplyDamage(Amount, true, Data);
	}
	else if (Attribute == GetIncomingHealingAttribute())
	{
		const float Amount = GetIncomingHealing();
		SetIncomingHealing(0.f);
		if (Amount > 0.f && !bOutOfHealth)
		{
			SetHealth(FMath::Clamp(GetHealth() + Amount, 0.f, GetMaxHealth()));
		}
	}
	else if (Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
}

void UARVitalAttributeSet::ApplyDamage(float Amount, bool bCritical, const FGameplayEffectModCallbackData& Data)
{
	if (Amount <= 0.f || bOutOfHealth)
	{
		return;
	}

	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
	AActor* InstigatorActor = Context.GetOriginalInstigator();
	AActor* Causer = Context.GetEffectCauser();

	SetHealth(FMath::Clamp(GetHealth() - Amount, 0.f, GetMaxHealth()));
	OnDamageTaken.Broadcast(InstigatorActor, Causer, Amount, bCritical);

	if (GetHealth() <= 0.f)
	{
		bOutOfHealth = true;
		OnOutOfHealth.Broadcast(InstigatorActor);
	}
}
