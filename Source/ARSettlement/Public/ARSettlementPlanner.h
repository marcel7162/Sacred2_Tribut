#pragma once

#include "CoreMinimal.h"
#include "ARSettlementTypes.h"

/**
 * Pure layout algorithm for organic villages (no actors, no world access -> unit testable).
 *  1. A market square at the center.
 *  2. Roads leave the market in irregular directions and bend with the terrain
 *     (each step picks the flattest of several headings).
 *  3. Important buildings claim lots around the market and road starts; houses, farms and
 *     barns fill the roadsides outwards, alternating sides, with irregular setbacks and slight
 *     rotation so no two villages look alike.
 * Lots are rejected when they overlap buildings, roads or the market, or sit on steep ground.
 */
class ARSETTLEMENT_API FARSettlementPlanner
{
public:
	/** Returns terrain height at world XY; false when there is no ground (e.g. water). */
	using FHeightSampler = TFunction<bool(const FVector2D& Location, float& OutHeight)>;

	static FARSettlementPlan Plan(const FARSettlementParams& Params, const FVector2D& Center, const FHeightSampler& Sampler);

	/** Separating-axis overlap test of two lots including a margin. */
	static bool LotsOverlap(const FARBuildingLot& A, const FARBuildingLot& B, float Margin);

	/** Shortest distance from P to a polyline. */
	static float DistanceToPolyline(const FVector2D& P, const TArray<FVector2D>& Line);
};
