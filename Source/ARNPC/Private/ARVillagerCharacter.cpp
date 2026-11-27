#include "ARVillagerCharacter.h"
#include "ARNPCScheduleComponent.h"
#include "ARTimeOfDaySubsystem.h"
#include "ARMessageSubsystem.h"
#include "ARTeams.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ARVillager"

AARVillagerCharacter::AARVillagerCharacter()
{
	PrimaryActorTick.bCanEverTick = false;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 160.f;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->bUseRVOAvoidance = true;
	bUseControllerRotationYaw = false;

	Schedule = CreateDefaultSubobject<UARNPCScheduleComponent>(TEXT("Schedule"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	GrayboxBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxBody"));
	GrayboxBody->SetupAttachment(GetCapsuleComponent());
	GrayboxBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxBody->SetRelativeLocation(FVector(0.f, 0.f, -22.f));
	GrayboxBody->SetRelativeScale3D(FVector(0.62f, 0.5f, 1.4f));
	GrayboxHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxHead"));
	GrayboxHead->SetupAttachment(GetCapsuleComponent());
	GrayboxHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxHead->SetRelativeLocation(FVector(12.f, 0.f, 66.f));
	GrayboxHead->SetRelativeScale3D(FVector(0.34f));
	if (Cylinder.Succeeded()) GrayboxBody->SetStaticMesh(Cylinder.Object);
	if (Sphere.Succeeded()) GrayboxHead->SetStaticMesh(Sphere.Object);
}

void AARVillagerCharacter::InitVillager(EARNPCRole InRole, const FText& InName)
{
	Schedule->Role = InRole;
	DisplayName = InName;
}

void AARVillagerCharacter::BeginPlay()
{
	Super::BeginPlay();

	const bool bHasMesh = GetMesh()->GetSkeletalMeshAsset() != nullptr;
	GrayboxBody->SetVisibility(!bHasMesh);
	GrayboxHead->SetVisibility(!bHasMesh);
	if (!bHasMesh)
	{
		if (UMaterialInstanceDynamic* MID = GrayboxBody->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), GetRoleColor());
		}
	}
}

FGenericTeamId AARVillagerCharacter::GetGenericTeamId() const
{
	return FGenericTeamId(ARTeams::Villagers);
}

FLinearColor AARVillagerCharacter::GetRoleColor() const
{
	switch (Schedule->Role)
	{
	case EARNPCRole::Smith: return FLinearColor(0.25f, 0.22f, 0.2f);
	case EARNPCRole::Merchant: return FLinearColor(0.6f, 0.45f, 0.1f);
	case EARNPCRole::Innkeeper: return FLinearColor(0.5f, 0.25f, 0.15f);
	case EARNPCRole::Farmer: return FLinearColor(0.45f, 0.5f, 0.2f);
	case EARNPCRole::Guard: return FLinearColor(0.5f, 0.5f, 0.55f);
	case EARNPCRole::Priest: return FLinearColor(0.85f, 0.85f, 0.8f);
	case EARNPCRole::Traveler: return FLinearColor(0.3f, 0.35f, 0.45f);
	default: return FLinearColor(0.55f, 0.5f, 0.42f);
	}
}

TArray<FText> AARVillagerCharacter::GetDefaultBarks() const
{
	switch (Schedule->Role)
	{
	case EARNPCRole::Smith:
		return { LOCTEXT("Smith1", "Gutes Eisen braucht Geduld und ein heißes Feuer."), LOCTEXT("Smith2", "Wenn deine Klinge stumpf wird, komm zu mir.") };
	case EARNPCRole::Merchant:
		return { LOCTEXT("Merchant1", "Feinste Waren aus dem ganzen Land!"), LOCTEXT("Merchant2", "Die Straßen sind unsicher geworden. Das treibt die Preise.") };
	case EARNPCRole::Innkeeper:
		return { LOCTEXT("Inn1", "Ein warmes Bett und ein kühles Bier – mehr braucht man nicht."), LOCTEXT("Inn2", "Reisende erzählen von Wölfen im alten Wald.") };
	case EARNPCRole::Farmer:
		return { LOCTEXT("Farmer1", "Wenn es nur endlich regnen würde..."), LOCTEXT("Farmer2", "Die Wegelagerer haben mir schon wieder ein Schaf gestohlen.") };
	case EARNPCRole::Guard:
		return { LOCTEXT("Guard1", "Halte dich aus Ärger heraus, Fremder."), LOCTEXT("Guard2", "Nach Einbruch der Dunkelheit bleiben die Tore geschlossen.") };
	case EARNPCRole::Priest:
		return { LOCTEXT("Priest1", "Möge das Licht deinen Weg erhellen."), LOCTEXT("Priest2", "Die alten Ruinen im Norden sind kein Ort für Lebende.") };
	default:
		return { LOCTEXT("Villager1", "Schöner Tag heute, nicht wahr?"), LOCTEXT("Villager2", "Hast du schon den Markt besucht?"), LOCTEXT("Villager3", "Man sagt, in den Bergen hause ein Drache.") };
	}
}

bool AARVillagerCharacter::CanInteract_Implementation(AActor* InstigatorActor) const
{
	return InstigatorActor && !IsHidden() && !Schedule->IsInside();
}

void AARVillagerCharacter::Interact_Implementation(AActor* InstigatorActor)
{
	if (InstigatorActor)
	{
		const FVector ToPlayer = (InstigatorActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		SetActorRotation(ToPlayer.Rotation());
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
		}
	}

	const TArray<FText> Lines = Barks.IsEmpty() ? GetDefaultBarks() : Barks;
	if (Lines.IsEmpty())
	{
		return;
	}

	FText Line = Lines[NextBark % Lines.Num()];
	++NextBark;

	// Time-aware greeting at night.
	if (const UARTimeOfDaySubsystem* Time = GetWorld()->GetSubsystem<UARTimeOfDaySubsystem>())
	{
		if (Time->GetPhase() == EARDayPhase::Night && NextBark == 1)
		{
			Line = LOCTEXT("NightGreeting", "So spät noch unterwegs? Pass auf dich auf.");
		}
	}

	if (UARMessageSubsystem* Messages = UARMessageSubsystem::Get(this))
	{
		Messages->PostMessage(DisplayName, Line, 5.f);
	}
}

FText AARVillagerCharacter::GetInteractionPrompt_Implementation() const
{
	return FText::Format(LOCTEXT("TalkTo", "Mit {0} sprechen"), DisplayName.IsEmpty() ? LOCTEXT("Someone", "Bewohner") : DisplayName);
}

#undef LOCTEXT_NAMESPACE
