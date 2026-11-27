#include "ARAnimInstance.h"
#include "ARGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KismetAnimationLibrary.h"

void UARAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character)
	{
		return;
	}

	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const FVector Velocity = Character->GetVelocity();
	GroundSpeed = Velocity.Size2D();
	bIsFalling = Move && Move->IsFalling();
	bShouldMove = GroundSpeed > 3.f && Move && !Move->GetCurrentAcceleration().IsNearlyZero();
	Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, Character->GetActorRotation());

	if (const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character))
	{
		bIsSprinting = ASC->HasMatchingGameplayTag(ARTags::State_Sprinting);
		bIsBlocking = ASC->HasMatchingGameplayTag(ARTags::State_Blocking);
		bIsDead = ASC->HasMatchingGameplayTag(ARTags::State_Dead);
	}
}
