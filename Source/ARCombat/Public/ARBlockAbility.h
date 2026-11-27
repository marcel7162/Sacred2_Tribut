#pragma once

#include "CoreMinimal.h"
#include "ARGameplayAbility.h"
#include "ARBlockAbility.generated.h"

/**
 * Hold to block. While active the owner has State.Blocking: frontal damage is reduced by the
 * BlockReduction attribute (see FARDamageModel), knockback is ignored, and the character
 * strafes at walking speed (handled by UARCharacterMovementComponent).
 */
UCLASS()
class ARCOMBAT_API UARBlockAbility : public UARGameplayAbility
{
	GENERATED_BODY()

public:
	UARBlockAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "AR|Block")
	TObjectPtr<UAnimMontage> LoopMontage;
};
