#pragma once

#include "CoreMinimal.h"
#include "ARGameplayAbility.h"
#include "ARDodgeAbility.generated.h"

/**
 * Quick evasive dash in the movement input direction (backwards without input).
 * Grants State.Invulnerable for its duration and cancels running attacks (dodge-cancel).
 */
UCLASS()
class ARCOMBAT_API UARDodgeAbility : public UARGameplayAbility
{
	GENERATED_BODY()

public:
	UARDodgeAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "AR|Dodge", meta = (ClampMin = "50"))
	float Distance = 450.f;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Dodge", meta = (ClampMin = "0.05"))
	float DodgeDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Dodge")
	TObjectPtr<UAnimMontage> Montage;

private:
	UFUNCTION()
	void HandleDodgeFinished();
};
