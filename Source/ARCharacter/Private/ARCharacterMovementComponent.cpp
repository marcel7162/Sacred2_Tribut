#include "ARCharacterMovementComponent.h"
#include "ARVitalAttributeSet.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Character.h"

UARCharacterMovementComponent::UARCharacterMovementComponent()
{
	MaxWalkSpeed = RunSpeed;
	MaxAcceleration = 2400.f;
	BrakingDecelerationWalking = 2000.f;
	GroundFriction = 8.f;
	JumpZVelocity = 520.f;
	AirControl = 0.3f;
	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 640.f, 0.f);
	NavAgentProps.bCanCrouch = false;
	SetWalkableFloorAngle(46.f);
}

UAbilitySystemComponent* UARCharacterMovementComponent::GetASC() const
{
	if (!CachedASC.IsValid())
	{
		CachedASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	}
	return CachedASC.Get();
}

bool UARCharacterMovementComponent::HasStaminaForSprint(bool bAlreadySprinting) const
{
	const UAbilitySystemComponent* ASC = GetASC();
	const UARVitalAttributeSet* Vitals = ASC ? ASC->GetSet<UARVitalAttributeSet>() : nullptr;
	if (!Vitals)
	{
		return true;
	}
	return Vitals->GetStamina() > (bAlreadySprinting ? 0.5f : MinStaminaToSprint);
}

void UARCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	UAbilitySystemComponent* ASC = GetASC();
	const bool bBlocking = ASC && ASC->HasMatchingGameplayTag(ARTags::State_Blocking);
	const bool bMoving = Velocity.SizeSquared2D() > FMath::Square(50.f) && !GetCurrentAcceleration().IsNearlyZero();
	const bool bWasSprinting = CurrentGait == EARGait::Sprint;

	EARGait NewGait = bWantsToWalk ? EARGait::Walk : EARGait::Run;
	if (bWantsToSprint && bMoving && !bBlocking && IsMovingOnGround() && HasStaminaForSprint(bWasSprinting))
	{
		NewGait = EARGait::Sprint;
	}

	if (NewGait != CurrentGait)
	{
		CurrentGait = NewGait;
		if (ASC)
		{
			ASC->SetLooseGameplayTagCount(ARTags::State_Sprinting, NewGait == EARGait::Sprint ? 1 : 0);
		}
	}
}

float UARCharacterMovementComponent::GetMaxSpeed() const
{
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		return Super::GetMaxSpeed();
	}

	float Speed = RunSpeed;
	switch (CurrentGait)
	{
	case EARGait::Walk: Speed = WalkSpeed; break;
	case EARGait::Run: Speed = RunSpeed; break;
	case EARGait::Sprint: Speed = SprintSpeed; break;
	}

	if (const UAbilitySystemComponent* ASC = GetASC())
	{
		if (ASC->HasMatchingGameplayTag(ARTags::State_Blocking))
		{
			Speed = FMath::Min(Speed, BlockingSpeed);
		}
		else if (ASC->HasMatchingGameplayTag(ARTags::State_Attacking))
		{
			Speed = FMath::Min(Speed, AttackingSpeed);
		}
		if (ASC->HasMatchingGameplayTag(ARTags::State_Dead) || ASC->HasMatchingGameplayTag(ARTags::State_Stunned))
		{
			return 0.f;
		}
	}

	// Backpedalling / strafing when the character does not turn into the movement direction.
	if (!bOrientRotationToMovement && CharacterOwner)
	{
		const FVector Accel = GetCurrentAcceleration().GetSafeNormal2D();
		const float Forwardness = FVector::DotProduct(Accel, CharacterOwner->GetActorForwardVector());
		if (Forwardness < -0.2f)
		{
			Speed *= BackwardSpeedMultiplier;
		}
		else if (Forwardness < 0.5f)
		{
			Speed *= FMath::Lerp(BackwardSpeedMultiplier, 1.f, 0.6f);
		}
	}
	return Speed;
}
