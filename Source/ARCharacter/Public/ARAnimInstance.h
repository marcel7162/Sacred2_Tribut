#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "ARAnimInstance.generated.h"

/**
 * Native base for character Animation Blueprints: exposes locomotion values for blend spaces
 * and state flags for the state machine (Idle/Locomotion/Jump/Fall, Block, Dead).
 */
UCLASS()
class ARCHARACTER_API UARAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") float GroundSpeed = 0.f;
	/** Movement direction relative to facing, in degrees [-180, 180] (for strafe blend spaces). */
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") float Direction = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") bool bIsFalling = false;
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") bool bIsSprinting = false;
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") bool bIsBlocking = false;
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") bool bIsDead = false;
	UPROPERTY(BlueprintReadOnly, Category = "AR|Anim") bool bShouldMove = false;
};
