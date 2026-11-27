#include "ARBlockAbility.h"
#include "ARGameplayTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"

UARBlockAbility::UARBlockAbility()
{
	ActivationPolicy = EARAbilityActivationPolicy::WhileInputActive;
	SetAssetTags(FGameplayTagContainer(ARTags::Ability_Block));
	ActivationOwnedTags.AddTag(ARTags::State_Blocking);
	ActivationBlockedTags.AddTag(ARTags::State_Dodging);
	CancelAbilitiesWithTag.AddTag(ARTags::Ability_Attack_Basic);
}

void UARBlockAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (LoopMontage)
	{
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, LoopMontage, 1.f, NAME_None, true)->ReadyForActivation();
	}
	// Remains active until the input is released (UARGameplayAbility::InputReleased).
}
