#include "ARInteractionComponent.h"
#include "ARInteractable.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

UARInteractionComponent::UARInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UARInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetTimerManager().SetTimer(ScanTimer, this, &ThisClass::Scan, ScanInterval, true, FMath::FRand() * ScanInterval);
}

void UARInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	Super::EndPlay(EndPlayReason);
}

FVector UARInteractionComponent::GetViewDirection() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && Pawn->GetController())
	{
		return Pawn->GetController()->GetControlRotation().Vector().GetSafeNormal2D();
	}
	return GetOwner()->GetActorForwardVector().GetSafeNormal2D();
}

void UARInteractionComponent::Scan()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	const FVector Origin = Owner->GetActorLocation();
	const FVector View = GetViewDirection();
	const float HalfCos = FMath::Cos(FMath::DegreesToRadians(InteractionAngle * 0.5f));

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ARInteractionScan), false, Owner);
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(InteractionRange), Params);

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || Candidate == Owner || !Candidate->Implements<UARInteractable>())
		{
			continue;
		}
		if (!IARInteractable::Execute_CanInteract(Candidate, Owner))
		{
			continue;
		}

		const FVector Location = IARInteractable::Execute_GetInteractionLocation(Candidate);
		const FVector To = Location - Origin;
		const float Distance = To.Size();
		if (Distance > InteractionRange + 50.f)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(View, To.GetSafeNormal2D());
		if (Distance > 80.f && Dot < HalfCos)
		{
			continue;
		}

		const float Score = Distance * (2.f - Dot);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}

	if (Best != FocusedActor.Get())
	{
		FocusedActor = Best;
		OnFocusChanged.Broadcast(Best);
	}
}

bool UARInteractionComponent::Interact()
{
	AActor* Target = FocusedActor.Get();
	if (!Target || !Target->Implements<UARInteractable>() || !IARInteractable::Execute_CanInteract(Target, GetOwner()))
	{
		return false;
	}
	IARInteractable::Execute_Interact(Target, GetOwner());
	Scan();
	return true;
}

FText UARInteractionComponent::GetFocusedPrompt() const
{
	AActor* Target = FocusedActor.Get();
	return (Target && Target->Implements<UARInteractable>()) ? IARInteractable::Execute_GetInteractionPrompt(Target) : FText::GetEmpty();
}
