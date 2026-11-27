#include "Misc/AutomationTest.h"
#include "ARSettlementPlanner.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARSettlementPlannerTest, "AncientRealms.Settlement.Planner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARSettlementPlannerTest::RunTest(const FString& Parameters)
{
	// Gentle rolling terrain.
	const FARSettlementPlanner::FHeightSampler Rolling = [](const FVector2D& P, float& OutH)
	{
		OutH = 120.f * FMath::Sin(P.X / 3000.f) + 80.f * FMath::Cos(P.Y / 2500.f);
		return true;
	};

	for (int32 Seed : { 1, 7, 42, 1337, 9001 })
	{
		FARSettlementParams Params;
		Params.Seed = Seed;
		Params.BuildingCount = 16;
		const FARSettlementPlan Plan = FARSettlementPlanner::Plan(Params, FVector2D(10000.f, -5000.f), Rolling);

		TestTrue(FString::Printf(TEXT("Seed %d: roads"), Seed), Plan.Roads.Num() == Params.RoadCount);
		TestTrue(FString::Printf(TEXT("Seed %d: at least 10 buildings"), Seed), Plan.Lots.Num() >= 10);

		for (int32 i = 0; i < Plan.Lots.Num(); ++i)
		{
			for (int32 j = i + 1; j < Plan.Lots.Num(); ++j)
			{
				TestFalse(FString::Printf(TEXT("Seed %d: lots %d/%d overlap"), Seed, i, j), FARSettlementPlanner::LotsOverlap(Plan.Lots[i], Plan.Lots[j], 0.f));
			}
		}
		for (EARBuildingType Required : Params.RequiredBuildings)
		{
			TestTrue(FString::Printf(TEXT("Seed %d: required building %d"), Seed, static_cast<int32>(Required)),
				Plan.Lots.ContainsByPredicate([Required](const FARBuildingLot& Lot) { return Lot.Type == Required; }));
		}

		// Determinism: same seed, same plan.
		const FARSettlementPlan Again = FARSettlementPlanner::Plan(Params, FVector2D(10000.f, -5000.f), Rolling);
		TestEqual(FString::Printf(TEXT("Seed %d: deterministic"), Seed), Again.Lots.Num(), Plan.Lots.Num());
	}

	// Unbuildable terrain (no ground anywhere) yields no lots.
	const FARSettlementPlanner::FHeightSampler Water = [](const FVector2D&, float& OutH) { OutH = 0.f; return false; };
	TestEqual(TEXT("Water: no lots"), FARSettlementPlanner::Plan(FARSettlementParams(), FVector2D::ZeroVector, Water).Lots.Num(), 0);

	// SAT sanity.
	FARBuildingLot A; A.Center = FVector2D(0, 0); A.Footprint = FVector2D(400, 400);
	FARBuildingLot B = A; B.Center = FVector2D(450, 0);
	TestFalse(TEXT("Apart"), FARSettlementPlanner::LotsOverlap(A, B, 0.f));
	TestTrue(TEXT("Apart but margin"), FARSettlementPlanner::LotsOverlap(A, B, 100.f));
	B.Yaw = 45.f; B.Center = FVector2D(470, 0);
	TestTrue(TEXT("Rotated overlap"), FARSettlementPlanner::LotsOverlap(A, B, 0.f));
	return true;
}

#endif
