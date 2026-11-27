#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "ARAIBehaviorLibrary.generated.h"

class UBehaviorTree;
class UBlackboardData;
class UAREnemyArchetype;

/**
 * Builds (and caches per archetype) the standard enemy behavior tree from C++ nodes:
 *
 *  Selector  [Service: Combat State]
 *   |- Sequence "Flee"         [bShouldFlee]   FindLocation(Away) -> MoveTo(MoveLocation)
 *   |- Sequence "Combat"       [TargetActor]   CallReinforcements -> Selector
 *   |      |- Sequence "Keep distance" [bTooClose]      FindLocation(Away) -> MoveTo
 *   |      |- Sequence "Attack"        [bInAttackRange] ActivateAbility -> Wait
 *   |      '- MoveTo(TargetActor)
 *   |- Sequence "Investigate"  [NoiseLocation] FindLocation(FromNoise) -> MoveTo -> Wait
 *   '- Sequence "Patrol"                       FindLocation(Home) -> MoveTo -> Wait
 *
 * Designers can replace it per archetype with an authored Behavior Tree asset using the same
 * nodes and keys (see ARAIBlackboardKeys.h).
 */
UCLASS()
class ARAI_API UARAIBehaviorLibrary : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UBehaviorTree* GetDefaultTree(const UAREnemyArchetype& Archetype);

	/** Blackboard containing all keys from ARBlackboardKeys. */
	UBlackboardData* GetDefaultBlackboard();

private:
	UBehaviorTree* BuildTree(const UAREnemyArchetype& Archetype);

	UPROPERTY()
	TObjectPtr<UBlackboardData> Blackboard;

	/** Strong references to every generated tree (GC). */
	UPROPERTY()
	TArray<TObjectPtr<UBehaviorTree>> OwnedTrees;

	TMap<FObjectKey, TWeakObjectPtr<UBehaviorTree>> TreesByArchetype;
};
