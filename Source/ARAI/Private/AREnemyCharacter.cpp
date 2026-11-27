#include "AREnemyCharacter.h"
#include "AREnemyArchetype.h"
#include "AREnemyAIController.h"
#include "AREnemyDefaults.h"
#include "ARCharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

AAREnemyCharacter::AAREnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AIControllerClass = AAREnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->bUseControllerDesiredRotation = false;
	Move->RotationRate = FRotator(0.f, 480.f, 0.f);
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 300.f;
}

UAREnemyArchetype* AAREnemyCharacter::GetArchetype() const
{
	if (Archetype)
	{
		return Archetype;
	}
	const UAREnemyDefaults* Defaults = UAREnemyDefaults::Get(this);
	return Defaults ? Defaults->GetBandit() : nullptr;
}

void AAREnemyCharacter::PreInitializeComponents()
{
	Super::PreInitializeComponents();

	// Presentation must be settled before components register.
	if (const UAREnemyArchetype* Type = Archetype.Get())
	{
		if (Type->Mesh)
		{
			GetMesh()->SetSkeletalMeshAsset(Type->Mesh);
			GetMesh()->SetAnimInstanceClass(Type->AnimClass);
		}
	}
}

void AAREnemyCharacter::BeginPlay()
{
	if (UAREnemyArchetype* Type = GetArchetype())
	{
		Archetype = Type;
		TeamId = FGenericTeamId(Type->TeamId);
		GrayboxColor = Type->GrayboxColor;
		CorpseLifetime = Type->CorpseLifetime;
		WeaponAsset = Type->Weapon;
		SetActorScale3D(FVector(Type->Scale));

		if (UARCharacterMovementComponent* Move = Cast<UARCharacterMovementComponent>(GetCharacterMovement()))
		{
			Move->RunSpeed = Type->RunSpeed;
			Move->WalkSpeed = Type->WalkSpeed;
			Move->SprintSpeed = Type->RunSpeed * 1.2f;
		}
	}
	Super::BeginPlay();
}

UARAbilitySet* AAREnemyCharacter::ResolveDefaultAbilitySet() const
{
	const UAREnemyArchetype* Type = GetArchetype();
	return Type ? Type->AbilitySet.Get() : nullptr;
}
