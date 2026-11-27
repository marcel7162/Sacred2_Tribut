#include "ARProjectile.h"
#include "ARCombatLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"

AARProjectile::AARProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(18.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetNotifyRigidBodyCollision(true);
	RootComponent = Collision;

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetRelativeScale3D(FVector(0.3f));
	Visual->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Visual->SetStaticMesh(SphereMesh.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = 2200.f;
	Movement->MaxSpeed = 2200.f;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bAutoActivate = false;
}

void AARProjectile::BeginPlay()
{
	Super::BeginPlay();
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleOverlap);
	Collision->OnComponentHit.AddDynamic(this, &ThisClass::HandleHit);
	SetLifeSpan(MaxLifetime);
}

void AARProjectile::InitProjectile(UAbilitySystemComponent* InSourceASC, const FARAttackStep& InStep, const FVector& Direction)
{
	SourceASC = InSourceASC;
	Step = InStep;

	if (AActor* Avatar = InSourceASC ? InSourceASC->GetAvatarActor() : nullptr)
	{
		Collision->IgnoreActorWhenMoving(Avatar, true);
	}

	Movement->InitialSpeed = Step.ProjectileSpeed;
	Movement->MaxSpeed = Step.ProjectileSpeed;
	Movement->Velocity = Direction.GetSafeNormal() * Step.ProjectileSpeed;
	Movement->Activate(true);
}

void AARProjectile::HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AActor* Avatar = SourceASC.IsValid() ? SourceASC->GetAvatarActor() : nullptr;
	if (OtherActor && OtherActor != Avatar && UARCombatLibrary::IsHostile(Avatar, OtherActor) && UARCombatLibrary::IsAlive(OtherActor))
	{
		Impact(OtherActor, GetActorLocation());
	}
}

void AARProjectile::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	Impact(nullptr, Hit.ImpactPoint);
}

void AARProjectile::Impact(AActor* DirectTarget, const FVector& Location)
{
	if (bImpacted)
	{
		return;
	}
	bImpacted = true;

	UAbilitySystemComponent* ASC = SourceASC.Get();
	AActor* Avatar = ASC ? ASC->GetAvatarActor() : nullptr;
	if (ASC && Avatar)
	{
		TArray<AActor*> Targets;
		if (Step.Radius > 0.f)
		{
			UARCombatLibrary::CollectTargets(Avatar, Location, FVector::ForwardVector, Step.Radius, 360.f, Targets);
		}
		if (DirectTarget)
		{
			Targets.AddUnique(DirectTarget);
		}
		for (AActor* Target : Targets)
		{
			UARCombatLibrary::ApplyStepToTarget(ASC, Target, Step, this, Location);
		}
		UARCombatLibrary::ReportCombatNoise(Avatar, Location, Step.NoiseLoudness);
	}

	if (Step.ImpactEffect && Step.Radius > 0.f)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Step.ImpactEffect, Location);
	}

	Destroy();
}
