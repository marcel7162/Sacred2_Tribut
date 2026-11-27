#include "ARAbilitySet.h"
#include "ARGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "ARLog.h"

void FARGrantedAbilitySetHandles::RevokeFrom(UAbilitySystemComponent* ASC)
{
	if (!ASC)
	{
		return;
	}
	for (const FGameplayAbilitySpecHandle& Handle : Abilities)
	{
		ASC->ClearAbility(Handle);
	}
	for (const FActiveGameplayEffectHandle& Handle : Effects)
	{
		ASC->RemoveActiveGameplayEffect(Handle);
	}
	Abilities.Reset();
	Effects.Reset();
}

void UARAbilitySet::GiveToAbilitySystem(UAbilitySystemComponent* ASC, FARGrantedAbilitySetHandles* OutHandles) const
{
	if (!ASC)
	{
		return;
	}

	for (const FARAttributeInit& Init : Attributes)
	{
		if (Init.Attribute.IsValid() && ASC->HasAttributeSetForAttribute(Init.Attribute))
		{
			ASC->SetNumericAttributeBase(Init.Attribute, Init.Value);
		}
		else
		{
			UE_LOG(LogAR, Warning, TEXT("AbilitySet %s: attribute %s not present on %s"), *GetName(),
				*Init.Attribute.GetName(), *GetNameSafe(ASC->GetOwner()));
		}
	}

	for (const FARAbilityGrant& Grant : Abilities)
	{
		if (!Grant.Ability)
		{
			continue;
		}
		FGameplayAbilitySpec Spec(Grant.Ability, Grant.Level, INDEX_NONE, Grant.SourceObject.Get());
		if (Grant.InputTag.IsValid())
		{
			Spec.GetDynamicSpecSourceTags().AddTag(Grant.InputTag);
		}
		const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(Spec);
		if (OutHandles)
		{
			OutHandles->Abilities.Add(Handle);
		}
	}

	for (const TSubclassOf<UGameplayEffect>& EffectClass : Effects)
	{
		if (!EffectClass)
		{
			continue;
		}
		const FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
		const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectToSelf(EffectClass.GetDefaultObject(), 1.f, Context);
		if (OutHandles)
		{
			OutHandles->Effects.Add(Handle);
		}
	}
}
