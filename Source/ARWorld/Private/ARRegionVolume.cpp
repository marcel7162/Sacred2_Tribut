#include "ARRegionVolume.h"
#include "ARRegionSubsystem.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

AARRegionVolume::AARRegionVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Bounds->SetGenerateOverlapEvents(true);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->ShapeColor = FColor(80, 200, 120);
	RootComponent = Bounds;
}

void AARRegionVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Bounds->SetBoxExtent(Extent);
}

void AARRegionVolume::BeginPlay()
{
	Super::BeginPlay();

	if (!Definition)
	{
		RuntimeDefinition = NewObject<UARRegionDefinition>(this);
		RuntimeDefinition->DisplayName = InlineName;
		RuntimeDefinition->RegionTag = InlineTag;
		RuntimeDefinition->Climate = InlineClimate;
	}

	Bounds->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);
	Bounds->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleEndOverlap);

	// Player may already stand inside at start.
	TArray<AActor*> Overlapping;
	Bounds->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (IsPlayerPawn(Actor))
		{
			GetWorld()->GetSubsystem<UARRegionSubsystem>()->NotifyEntered(this);
		}
	}
}

const UARRegionDefinition* AARRegionVolume::GetRegion() const
{
	return Definition ? Definition.Get() : RuntimeDefinition.Get();
}

bool AARRegionVolume::IsPlayerPawn(const AActor* Actor) const
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && Pawn->IsPlayerControlled();
}

void AARRegionVolume::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsPlayerPawn(OtherActor))
	{
		GetWorld()->GetSubsystem<UARRegionSubsystem>()->NotifyEntered(this);
	}
}

void AARRegionVolume::HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (IsPlayerPawn(OtherActor))
	{
		GetWorld()->GetSubsystem<UARRegionSubsystem>()->NotifyLeft(this);
	}
}
