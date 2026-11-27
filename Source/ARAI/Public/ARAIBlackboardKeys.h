#pragma once

#include "CoreMinimal.h"

/** Blackboard key names shared by the enemy behavior tree, its nodes and the controller. */
namespace ARBlackboardKeys
{
	inline const FName TargetActor(TEXT("TargetActor"));
	inline const FName HomeLocation(TEXT("HomeLocation"));
	inline const FName MoveLocation(TEXT("MoveLocation"));
	inline const FName NoiseLocation(TEXT("NoiseLocation"));
	inline const FName ShouldFlee(TEXT("bShouldFlee"));
	inline const FName InAttackRange(TEXT("bInAttackRange"));
	inline const FName TooClose(TEXT("bTooClose"));
}
