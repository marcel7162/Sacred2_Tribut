#include "ARDodgeAbility.h"
#include "ARGameplayTags.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UARDodgeAbility::UARDodgeAbility()
{
	SetAssetTags(FGameplayTagContainer(ARTags::Ability_Dodge));
	ActivationOwnedTags.AddTag(ARTags::State_Dodging);
	ActivationOwnedTags.AddTag(ARTags::State_Invulnerable);
	CancelAbilitiesWithTag.AddTag(ARTags::Ability_Attack_Basic);
	CancelAbilitiesWithTag.AddTag(ARTags::Ability_Series);
	CancelAbilitiesWithTag.AddTag(ARTags::Ability_Block);

	StaminaCost = 25.f;
	CooldownDuration = 0.5f;
	CooldownTags.AddTag(ARTags::Cooldown_Dodge);
}

void UARDodgeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (!Character || Character->GetCharacterMovement()->IsFalling() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FVector Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -Character->GetActorForwardVector().GetSafeNormal2D();
	}

	if (Montage)
	{
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, 1.f, NAME_None, true)->ReadyForActivation();
	}

	UAbilityTask_ApplyRootMotionConstantForce* Task = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dodge"), Direction, Distance / DodgeDuration, DodgeDuration, false, nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 200.f, true);
	Task->OnFinish.AddDynamic(this, &ThisClass::HandleDodgeFinished);
	Task->ReadyForActivation();
}

void UARDodgeAbility::HandleDodgeFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
