#include "ARDoor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ARDoor"

AARDoor::AARDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Leaf->SetMobility(EComponentMobility::Movable);
	// The navmesh passes through doors; NPCs open them physically via NPCTrigger.
	Leaf->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Leaf->SetStaticMesh(Cube.Object);
	}

	NPCTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("NPCTrigger"));
	NPCTrigger->SetupAttachment(Root);
	NPCTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	NPCTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	NPCTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	NPCTrigger->SetCanEverAffectNavigation(false);
}

void AARDoor::BeginPlay()
{
	Super::BeginPlay();
	NPCTrigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleTriggerBegin);
	NPCTrigger->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleTriggerEnd);
}

bool AARDoor::IsNPC(const AActor* Actor) const
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && !Pawn->IsPlayerControlled();
}

void AARDoor::HandleTriggerBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bAutoOpenForNPCs || bLocked || !IsNPC(OtherActor))
	{
		return;
	}
	++NPCsInTrigger;
	GetWorldTimerManager().ClearTimer(CloseTimer);
	if (!IsOpen())
	{
		bOpenedByNPC = true;
		SetOpen(true, OtherActor);
	}
}

void AARDoor::HandleTriggerEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!IsNPC(OtherActor))
	{
		return;
	}
	NPCsInTrigger = FMath::Max(0, NPCsInTrigger - 1);
	if (NPCsInTrigger == 0 && bOpenedByNPC)
	{
		GetWorldTimerManager().SetTimer(CloseTimer, this, &ThisClass::CloseIfClear, 1.5f, false);
	}
}

void AARDoor::CloseIfClear()
{
	if (NPCsInTrigger == 0 && bOpenedByNPC)
	{
		bOpenedByNPC = false;
		SetOpen(false);
	}
}

void AARDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Pivot at the hinge: leaf extends along +Y from the hinge, bottom at Z = 0.
	Hinge->SetRelativeLocation(FVector(0.f, -DoorSize.X * 0.5f, 0.f));
	Leaf->SetRelativeLocation(FVector(0.f, DoorSize.X * 0.5f, DoorSize.Z * 0.5f));
	Leaf->SetRelativeScale3D(FVector(DoorSize.Y, DoorSize.X, DoorSize.Z) / 100.f);
	NPCTrigger->SetBoxExtent(FVector(170.f, DoorSize.X * 0.5f + 20.f, DoorSize.Z * 0.5f));
	NPCTrigger->SetRelativeLocation(FVector(0.f, 0.f, DoorSize.Z * 0.5f));
}

void AARDoor::SetOpen(bool bOpen, AActor* FromActor)
{
	if (!bOpen)
	{
		TargetYaw = 0.f;
	}
	else
	{
		// Open away from the actor: compare which side of the door plane it stands on.
		float Sign = 1.f;
		if (FromActor)
		{
			const FVector Local = GetActorTransform().InverseTransformPosition(FromActor->GetActorLocation());
			Sign = Local.X >= 0.f ? -1.f : 1.f;
		}
		TargetYaw = OpenAngle * Sign;
	}
	SetActorTickEnabled(!FMath::IsNearlyEqual(CurrentYaw, TargetYaw));
}

void AARDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CurrentYaw = FMath::FInterpConstantTo(CurrentYaw, TargetYaw, DeltaSeconds, SwingSpeed);
	Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	if (FMath::IsNearlyEqual(CurrentYaw, TargetYaw, 0.1f))
	{
		SetActorTickEnabled(false);
	}
}

bool AARDoor::CanInteract_Implementation(AActor* InstigatorActor) const
{
	return InstigatorActor != nullptr;
}

void AARDoor::Interact_Implementation(AActor* InstigatorActor)
{
	if (bLocked && !IsOpen())
	{
		return;
	}
	bOpenedByNPC = false;
	SetOpen(!IsOpen(), InstigatorActor);
}

FText AARDoor::GetInteractionPrompt_Implementation() const
{
	if (bLocked && !IsOpen())
	{
		return LOCTEXT("Locked", "Verschlossen");
	}
	return IsOpen() ? LOCTEXT("Close", "Tür schließen") : LOCTEXT("Open", "Tür öffnen");
}

FVector AARDoor::GetInteractionLocation_Implementation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, DoorSize.Z * 0.5f);
}

#undef LOCTEXT_NAMESPACE
