#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARScheduleAnchor.generated.h"

/**
 * A place NPC routines refer to: a workbench, a bed, a market stall, a patrol route.
 * Patrol anchors use PatrolPoints (local space); others pick spots within WanderRadius.
 */
UCLASS()
class ARNPC_API AARScheduleAnchor : public AActor
{
	GENERATED_BODY()

public:
	AARScheduleAnchor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Anchor", meta = (ClampMin = "0"))
	float WanderRadius = 250.f;

	/** Local-space waypoints for patrols and walks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Anchor", meta = (MakeEditWidget = true))
	TArray<FVector> PatrolPoints;

	/** Anchor lies inside a building (NPCs with bHideAtAnchor vanish here). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Anchor")
	bool bInterior = false;

	/** World location of waypoint Index (wraps). Falls back to the actor location. */
	FVector GetPatrolPoint(int32 Index) const;

	int32 GetNumPatrolPoints() const { return PatrolPoints.Num(); }
};
