#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "ARGameplayAbility.generated.h"

class UARAbilitySystemComponent;

UENUM(BlueprintType)
enum class EARAbilityActivationPolicy : uint8
{
	/** Activates once when the bound input is pressed. */
	OnInputTriggered,
	/** Active while the input is held; ends on release (Block, channelled spells). */
	WhileInputActive,
	/** Activates automatically when granted (passives). */
	OnGranted
};

/**
 * Base for all project abilities.
 * Costs and cooldowns are plain data on the ability (or computed by subclasses), which keeps
 * Sacred-style combat series – whose cost and cooldown depend on their composed skills – simple.
 */
UCLASS(Abstract)
class ARABILITIES_API UARGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UARGameplayAbility();

	EARAbilityActivationPolicy GetActivationPolicy() const { return ActivationPolicy; }

	/** Cost actually charged on activation. Subclasses may compute it dynamically. */
	virtual float GetManaCost() const { return ManaCost; }
	virtual float GetStaminaCost() const { return StaminaCost; }
	/** Cooldown duration in seconds. <= 0 means no cooldown. */
	virtual float GetCooldownDuration() const { return CooldownDuration; }

	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

protected:
	UARAbilitySystemComponent* GetARAbilitySystemComponent() const;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Activation")
	EARAbilityActivationPolicy ActivationPolicy = EARAbilityActivationPolicy::OnInputTriggered;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Cost", meta = (ClampMin = "0"))
	float ManaCost = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Cost", meta = (ClampMin = "0"))
	float StaminaCost = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "AR|Cooldown", meta = (ClampMin = "0"))
	float CooldownDuration = 0.f;

	/** Tags granted for the cooldown's duration. Checked by CheckCooldown. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Cooldown")
	FGameplayTagContainer CooldownTags;
};
