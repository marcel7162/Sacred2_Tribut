#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ARCharacterMovementComponent.generated.h"

UENUM(BlueprintType)
enum class EARGait : uint8
{
	Walk,
	Run,
	Sprint
};

/**
 * Gait-based movement (walk / run / sprint), slower backpedalling and blocking speed.
 * Sprinting is gated by stamina and mirrored into the State.Sprinting tag, which the ASC uses
 * to drain stamina. All logic runs inside the movement update, so no extra tick is needed.
 */
UCLASS()
class ARCHARACTER_API UARCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UARCharacterMovementComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement") float WalkSpeed = 220.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement") float RunSpeed = 480.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement") float SprintSpeed = 720.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement") float BlockingSpeed = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement") float AttackingSpeed = 120.f;

	/** Speed multiplier when moving against the facing direction (strafe / combat stance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement", meta = (ClampMin = "0.1", ClampMax = "1"))
	float BackwardSpeedMultiplier = 0.65f;

	/** Minimum stamina to start sprinting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Movement")
	float MinStaminaToSprint = 10.f;

	UFUNCTION(BlueprintCallable, Category = "AR|Movement")
	void SetWantsToSprint(bool bWants) { bWantsToSprint = bWants; }

	UFUNCTION(BlueprintCallable, Category = "AR|Movement")
	void SetWantsToWalk(bool bWants) { bWantsToWalk = bWants; }

	UFUNCTION(BlueprintPure, Category = "AR|Movement")
	EARGait GetGait() const { return CurrentGait; }

	virtual float GetMaxSpeed() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

private:
	class UAbilitySystemComponent* GetASC() const;
	bool HasStaminaForSprint(bool bAlreadySprinting) const;

	bool bWantsToSprint = false;
	bool bWantsToWalk = false;
	EARGait CurrentGait = EARGait::Run;
	mutable TWeakObjectPtr<class UAbilitySystemComponent> CachedASC;
};
