#include "ARScheduleAnchor.h"
#include "Components/SceneComponent.h"
#include "Components/BillboardComponent.h"

AARScheduleAnchor::AARScheduleAnchor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite")))
	{
		Sprite->SetupAttachment(RootComponent);
	}
#endif
}

FVector AARScheduleAnchor::GetPatrolPoint(int32 Index) const
{
	if (PatrolPoints.IsEmpty())
	{
		return GetActorLocation();
	}
	const int32 Wrapped = ((Index % PatrolPoints.Num()) + PatrolPoints.Num()) % PatrolPoints.Num();
	return GetActorTransform().TransformPosition(PatrolPoints[Wrapped]);
}
