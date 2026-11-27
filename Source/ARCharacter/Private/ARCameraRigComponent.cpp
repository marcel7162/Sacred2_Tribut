#include "ARCameraRigComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

UARCameraRigComponent::UARCameraRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UARCameraRigComponent::Initialize(USpringArmComponent* InArm, UCameraComponent* InCamera)
{
	Arm = InArm;
	Camera = InCamera;
	DesiredArmLength = DefaultArmLength;
	if (InArm)
	{
		InArm->TargetArmLength = DefaultArmLength;
		InArm->SocketOffset = ExplorationSocketOffset;
	}
}

void UARCameraRigComponent::BeginPlay()
{
	Super::BeginPlay();
	// Occlusion only matters when geometry squeezes the arm; 10 Hz is plenty.
	GetWorld()->GetTimerManager().SetTimer(OcclusionTimer, this, &ThisClass::CheckOcclusion, 0.1f, true);
}

void UARCameraRigComponent::AddZoomInput(float Value)
{
	if (FMath::IsNearlyZero(Value))
	{
		return;
	}
	DesiredArmLength = FMath::Clamp(DesiredArmLength - Value * ZoomStep, MinArmLength, MaxArmLength);
	SetComponentTickEnabled(true);
}

void UARCameraRigComponent::SetCombatFraming(bool bInCombat)
{
	if (bCombat != bInCombat)
	{
		bCombat = bInCombat;
		SetComponentTickEnabled(true);
	}
}

void UARCameraRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	USpringArmComponent* SpringArm = Arm.Get();
	if (!SpringArm)
	{
		SetComponentTickEnabled(false);
		return;
	}

	const float TargetLength = FMath::Min(DesiredArmLength + (bCombat ? CombatArmBonus : 0.f), MaxArmLength + CombatArmBonus);
	const FVector TargetOffset = bCombat ? CombatSocketOffset : ExplorationSocketOffset;

	SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, TargetLength, DeltaTime, ZoomInterpSpeed);
	SpringArm->SocketOffset = FMath::VInterpTo(SpringArm->SocketOffset, TargetOffset, DeltaTime, ZoomInterpSpeed * 0.5f);

	if (FMath::IsNearlyEqual(SpringArm->TargetArmLength, TargetLength, 0.5f) && SpringArm->SocketOffset.Equals(TargetOffset, 0.5f))
	{
		SpringArm->TargetArmLength = TargetLength;
		SpringArm->SocketOffset = TargetOffset;
		SetComponentTickEnabled(false);
	}
}

void UARCameraRigComponent::CheckOcclusion()
{
	UpdateOwnerVisibility();
}

void UARCameraRigComponent::UpdateOwnerVisibility()
{
	const UCameraComponent* Cam = Camera.Get();
	const USpringArmComponent* SpringArm = Arm.Get();
	AActor* Owner = GetOwner();
	if (!Cam || !SpringArm || !Owner)
	{
		return;
	}

	const float Distance = FVector::Dist(Cam->GetComponentLocation(), SpringArm->GetComponentLocation());
	const bool bShouldHide = Distance < HideOwnerDistance;
	if (bShouldHide != bOwnerHidden)
	{
		bOwnerHidden = bShouldHide;
		TArray<UPrimitiveComponent*> Primitives;
		Owner->GetComponents(Primitives);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			Primitive->SetOwnerNoSee(bShouldHide);
		}
	}
}
