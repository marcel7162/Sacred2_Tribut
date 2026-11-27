#include "ARCharacterBase.h"
#include "ARCharacterMovementComponent.h"
#include "ARAbilitySystemComponent.h"
#include "ARVitalAttributeSet.h"
#include "ARCombatAttributeSet.h"
#include "ARGameplayTags.h"
#include "ARLog.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MotionWarpingComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"

AARCharacterBase::AARCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UARCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;

	AbilitySystem = CreateDefaultSubobject<UARAbilitySystemComponent>(TEXT("AbilitySystem"));
	VitalAttributes = CreateDefaultSubobject<UARVitalAttributeSet>(TEXT("VitalAttributes"));
	CombatAttributes = CreateDefaultSubobject<UARCombatAttributeSet>(TEXT("CombatAttributes"));
	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);

	// Mesh faces +X in Unreal convention; typical skeletal assets need -90 yaw.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, -90.f, 0.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	GrayboxBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxBody"));
	GrayboxBody->SetupAttachment(GetCapsuleComponent());
	GrayboxBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxBody->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	GrayboxBody->SetRelativeScale3D(FVector(0.7f, 0.55f, 1.45f));
	GrayboxBody->SetCanEverAffectNavigation(false);

	GrayboxHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxHead"));
	GrayboxHead->SetupAttachment(GetCapsuleComponent());
	GrayboxHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxHead->SetRelativeLocation(FVector(14.f, 0.f, 70.f));
	GrayboxHead->SetRelativeScale3D(FVector(0.38f));
	GrayboxHead->SetCanEverAffectNavigation(false);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(GetCapsuleComponent());
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCanEverAffectNavigation(false);

	if (Cylinder.Succeeded())
	{
		GrayboxBody->SetStaticMesh(Cylinder.Object);
	}
	if (Sphere.Succeeded())
	{
		GrayboxHead->SetStaticMesh(Sphere.Object);
	}
}

UAbilitySystemComponent* AARCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void AARCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	UpdateGrayboxVisibility();
	SetGrayboxColor(GrayboxColor);
	AttachWeapon();

	AbilitySystem->InitAbilityActorInfo(this, this);

	OutOfHealthHandle = VitalAttributes->OnOutOfHealth.AddUObject(this, &ThisClass::HandleOutOfHealth);
	DamageHandle = VitalAttributes->OnDamageTaken.AddUObject(this, &ThisClass::HandleDamageTaken);

	UARAbilitySet* SetToGrant = AbilitySet ? AbilitySet.Get() : ResolveDefaultAbilitySet();
	if (SetToGrant)
	{
		SetAbilitySet(SetToGrant);
	}
	else
	{
		UE_LOG(LogAR, Warning, TEXT("%s has no ability set; it can move but not fight."), *GetName());
	}

	AbilitySystem->StartVitalRegeneration();
}

void AARCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (VitalAttributes)
	{
		VitalAttributes->OnOutOfHealth.Remove(OutOfHealthHandle);
		VitalAttributes->OnDamageTaken.Remove(DamageHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AARCharacterBase::SetAbilitySet(UARAbilitySet* NewSet)
{
	GrantedSet.RevokeFrom(AbilitySystem);
	AbilitySet = NewSet;
	if (NewSet)
	{
		NewSet->GiveToAbilitySystem(AbilitySystem, &GrantedSet);
	}
}

bool AARCharacterBase::IsAlive() const
{
	return AbilitySystem && !AbilitySystem->HasMatchingGameplayTag(ARTags::State_Dead);
}

float AARCharacterBase::GetHealthFraction() const
{
	return VitalAttributes && VitalAttributes->GetMaxHealth() > 0.f ? VitalAttributes->GetHealth() / VitalAttributes->GetMaxHealth() : 0.f;
}

void AARCharacterBase::HandleDamageTaken(AActor* InstigatorActor, AActor* Causer, float Amount, bool bCritical)
{
	UE_LOG(LogAR, Verbose, TEXT("%s took %.1f%s damage from %s"), *GetName(), Amount, bCritical ? TEXT(" critical") : TEXT(""), *GetNameSafe(InstigatorActor));
}

void AARCharacterBase::HandleOutOfHealth(AActor* Killer)
{
	if (!IsAlive())
	{
		return;
	}

	AbilitySystem->CancelAllAbilities();
	AbilitySystem->SetLooseGameplayTagCount(ARTags::State_Dead, 1);
	AbilitySystem->SetLooseGameplayTagCount(ARTags::State_Sprinting, 0);

	FGameplayEventData Payload;
	Payload.Instigator = Killer;
	Payload.Target = this;
	AbilitySystem->HandleGameplayEvent(ARTags::Event_Death, &Payload);

	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	if (GetMesh()->GetSkeletalMeshAsset() && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}
	else
	{
		// Graybox: topple over.
		GrayboxBody->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		GrayboxBody->SetRelativeLocation(FVector(0.f, 0.f, -70.f));
		GrayboxHead->SetRelativeLocation(FVector(95.f, 0.f, -70.f));
	}

	if (CorpseLifetime > 0.f)
	{
		SetLifeSpan(CorpseLifetime);
	}

	OnDeath.Broadcast(this, Killer);
}

void AARCharacterBase::Revive()
{
	if (IsAlive())
	{
		return;
	}
	AbilitySystem->SetLooseGameplayTagCount(ARTags::State_Dead, 0);
	AbilitySystem->SetNumericAttributeBase(UARVitalAttributeSet::GetHealthAttribute(), VitalAttributes->GetMaxHealth());
	AbilitySystem->SetNumericAttributeBase(UARVitalAttributeSet::GetManaAttribute(), VitalAttributes->GetMaxMana());
	AbilitySystem->SetNumericAttributeBase(UARVitalAttributeSet::GetStaminaAttribute(), VitalAttributes->GetMaxStamina());

	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	GrayboxBody->SetRelativeRotation(FRotator::ZeroRotator);
	GrayboxBody->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	GrayboxHead->SetRelativeLocation(FVector(14.f, 0.f, 70.f));
}

void AARCharacterBase::UpdateGrayboxVisibility()
{
	const bool bHasMesh = GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
	GrayboxBody->SetVisibility(!bHasMesh);
	GrayboxHead->SetVisibility(!bHasMesh);
}

void AARCharacterBase::AttachWeapon()
{
	UStaticMesh* Weapon = nullptr;
	if (!WeaponAsset.IsNull())
	{
		const FString Package = WeaponAsset.ToSoftObjectPath().GetLongPackageName();
		if (WeaponAsset.IsValid() || FPackageName::DoesPackageExist(Package))
		{
			Weapon = WeaponAsset.LoadSynchronous();
		}
	}
	WeaponMesh->SetStaticMesh(Weapon);
	WeaponMesh->SetVisibility(Weapon != nullptr);
	if (!Weapon)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	if (Body->GetSkeletalMeshAsset() && Body->DoesSocketExist(WeaponSocket))
	{
		WeaponMesh->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocket);
	}
	else
	{
		// Graybox: held in the right hand, blade angled forward.
		WeaponMesh->SetRelativeLocationAndRotation(FVector(18.f, 34.f, -5.f), FRotator(-55.f, 0.f, 0.f));
	}
}

void AARCharacterBase::SetGrayboxColor(const FLinearColor& Color)
{
	GrayboxColor = Color;
	for (UStaticMeshComponent* Part : { GrayboxBody.Get(), GrayboxHead.Get() })
	{
		if (Part && Part->GetStaticMesh())
		{
			if (UMaterialInstanceDynamic* MID = Part->CreateDynamicMaterialInstance(0))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
			}
		}
	}
}
