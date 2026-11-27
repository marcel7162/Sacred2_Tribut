#include "AREnemySpawner.h"
#include "AREnemyCharacter.h"
#include "AREnemyArchetype.h"
#include "AREnemyDefaults.h"
#include "AREnemyAIController.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AAREnemySpawner::AAREnemySpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(RootComponent);
	}
#endif
}

void AAREnemySpawner::BeginPlay()
{
	Super::BeginPlay();
	AliveCount = GroupSize;
	GetWorld()->GetTimerManager().SetTimer(CheckTimer, this, &ThisClass::Check, CheckInterval, true, FMath::FRand() * CheckInterval);
}

void AAREnemySpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(CheckTimer);
	Super::EndPlay(EndPlayReason);
}

UAREnemyArchetype* AAREnemySpawner::ResolveArchetype() const
{
	if (Archetype)
	{
		return Archetype;
	}
	const UAREnemyDefaults* Defaults = UAREnemyDefaults::Get(this);
	if (!Defaults)
	{
		return nullptr;
	}
	return bUseDefaultWolf ? Defaults->GetWolf() : Defaults->GetBandit();
}

bool AAREnemySpawner::IsAnyMemberInCombat() const
{
	for (const AAREnemyCharacter* Member : Members)
	{
		const AAREnemyAIController* AI = Member ? Cast<AAREnemyAIController>(Member->GetController()) : nullptr;
		if (AI && AI->GetTarget())
		{
			return true;
		}
	}
	return false;
}

void AAREnemySpawner::Check()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float Distance = FVector::Dist(Player->GetActorLocation(), GetActorLocation());
	const bool bNear = Distance < ActivationDistance;
	const bool bFar = Distance > ActivationDistance * 1.2f; // hysteresis

	if (bFar && AliveCount < GroupSize && Now >= NextRespawnTime)
	{
		AliveCount = GroupSize;
	}

	if (bNear && Members.IsEmpty() && AliveCount > 0)
	{
		SpawnGroup();
	}
	else if (bFar && !Members.IsEmpty() && !IsAnyMemberInCombat())
	{
		DespawnGroup();
	}
}

void AAREnemySpawner::SpawnGroup()
{
	UAREnemyArchetype* Type = ResolveArchetype();
	UWorld* World = GetWorld();
	if (!Type || !World)
	{
		return;
	}

	for (int32 Index = 0; Index < AliveCount; ++Index)
	{
		const float Angle = (2.f * PI * Index) / FMath::Max(1, AliveCount) + FMath::FRandRange(-0.4f, 0.4f);
		const float Dist = SpawnRadius * FMath::Sqrt(FMath::FRandRange(0.1f, 1.f));
		FVector Location = GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Dist;

		FHitResult Ground;
		if (World->LineTraceSingleByChannel(Ground, Location + FVector(0, 0, 2000.f), Location - FVector(0, 0, 4000.f), ECC_WorldStatic))
		{
			Location = Ground.ImpactPoint + FVector(0, 0, 100.f);
		}

		const FTransform Transform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location);
		AAREnemyCharacter* Enemy = World->SpawnActorDeferred<AAREnemyCharacter>(AAREnemyCharacter::StaticClass(), Transform,
			this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Enemy)
		{
			continue;
		}
		Enemy->SetArchetype(Type);
		Enemy->FinishSpawning(Transform);
		Enemy->OnDeath.AddDynamic(this, &ThisClass::HandleMemberDeath);
		Members.Add(Enemy);
	}
}

void AAREnemySpawner::DespawnGroup()
{
	for (AAREnemyCharacter* Member : Members)
	{
		if (IsValid(Member))
		{
			Member->OnDeath.RemoveAll(this);
			Member->Destroy();
		}
	}
	Members.Reset();
}

void AAREnemySpawner::HandleMemberDeath(AARCharacterBase* Character, AActor* Killer)
{
	Members.Remove(Cast<AAREnemyCharacter>(Character));
	AliveCount = FMath::Max(0, AliveCount - 1);
	NextRespawnTime = GetWorld()->GetTimeSeconds() + RespawnDelay;
}
