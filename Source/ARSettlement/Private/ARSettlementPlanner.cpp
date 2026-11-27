#include "ARSettlementPlanner.h"
#include "Math/RandomStream.h"

const FARBuildingArchetype& FARBuildingArchetype::Get(EARBuildingType Type)
{
	static const TMap<EARBuildingType, FARBuildingArchetype> Table = []()
	{
		TMap<EARBuildingType, FARBuildingArchetype> T;
		auto Make = [](FVector2D Size, FVector2D Jitter, int32 MinF, int32 MaxF, float Height, int32 MinRes, int32 MaxRes, bool bRoof = true, bool bDoor = true)
		{
			FARBuildingArchetype A;
			A.Footprint = Size; A.FootprintJitter = Jitter; A.MinFloors = MinF; A.MaxFloors = MaxF; A.FloorHeight = Height;
			A.MinResidents = MinRes; A.MaxResidents = MaxRes; A.bHasRoof = bRoof; A.bHasDoor = bDoor;
			return A;
		};
		T.Add(EARBuildingType::House,      Make({ 700.f,  900.f }, { 120.f, 200.f }, 1, 2, 320.f, 1, 3));
		T.Add(EARBuildingType::Farmhouse,  Make({ 800.f, 1200.f }, { 100.f, 200.f }, 1, 1, 330.f, 2, 3));
		T.Add(EARBuildingType::Smithy,     Make({ 800.f,  950.f }, {  80.f, 120.f }, 1, 1, 380.f, 1, 1));
		T.Add(EARBuildingType::Inn,        Make({1100.f, 1500.f }, { 100.f, 150.f }, 2, 2, 340.f, 1, 2));
		T.Add(EARBuildingType::Shop,       Make({ 750.f,  850.f }, {  80.f, 120.f }, 2, 2, 320.f, 1, 1));
		T.Add(EARBuildingType::Chapel,     Make({1000.f, 1700.f }, {  60.f, 120.f }, 1, 1, 650.f, 1, 1));
		T.Add(EARBuildingType::Barn,       Make({1000.f, 1400.f }, { 120.f, 200.f }, 1, 1, 520.f, 0, 0));
		T.Add(EARBuildingType::Storehouse, Make({ 600.f,  800.f }, {  60.f, 100.f }, 1, 1, 330.f, 0, 0));
		T.Add(EARBuildingType::Watchtower, Make({ 500.f,  500.f }, {   0.f,   0.f }, 3, 3, 380.f, 2, 2));
		T.Add(EARBuildingType::Well,       Make({ 300.f,  300.f }, {   0.f,   0.f }, 1, 1, 250.f, 0, 0, true, false));
		return T;
	}();
	return Table.FindChecked(Type);
}

void FARBuildingLot::GetCorners(FVector2D OutCorners[4], float Margin) const
{
	const float Rad = FMath::DegreesToRadians(Yaw);
	const FVector2D X(FMath::Cos(Rad), FMath::Sin(Rad));
	const FVector2D Y(-X.Y, X.X);
	const FVector2D H = Footprint * 0.5f + FVector2D(Margin, Margin);
	OutCorners[0] = Center + X * H.X + Y * H.Y;
	OutCorners[1] = Center - X * H.X + Y * H.Y;
	OutCorners[2] = Center - X * H.X - Y * H.Y;
	OutCorners[3] = Center + X * H.X - Y * H.Y;
}

bool FARSettlementPlanner::LotsOverlap(const FARBuildingLot& A, const FARBuildingLot& B, float Margin)
{
	FVector2D CA[4], CB[4];
	A.GetCorners(CA, Margin * 0.5f);
	B.GetCorners(CB, Margin * 0.5f);

	auto Separated = [](const FVector2D* P, const FVector2D* Q, const FVector2D& Axis)
	{
		float MinP = TNumericLimits<float>::Max(), MaxP = -TNumericLimits<float>::Max();
		float MinQ = MinP, MaxQ = MaxP;
		for (int32 i = 0; i < 4; ++i)
		{
			const float DP = FVector2D::DotProduct(P[i], Axis);
			const float DQ = FVector2D::DotProduct(Q[i], Axis);
			MinP = FMath::Min(MinP, DP); MaxP = FMath::Max(MaxP, DP);
			MinQ = FMath::Min(MinQ, DQ); MaxQ = FMath::Max(MaxQ, DQ);
		}
		return MaxP < MinQ || MaxQ < MinP;
	};

	const FVector2D Axes[4] = {
		(CA[0] - CA[1]).GetSafeNormal(), (CA[0] - CA[3]).GetSafeNormal(),
		(CB[0] - CB[1]).GetSafeNormal(), (CB[0] - CB[3]).GetSafeNormal() };
	for (const FVector2D& Axis : Axes)
	{
		if (Separated(CA, CB, Axis))
		{
			return false;
		}
	}
	return true;
}

float FARSettlementPlanner::DistanceToPolyline(const FVector2D& P, const TArray<FVector2D>& Line)
{
	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i + 1 < Line.Num(); ++i)
	{
		const FVector2D A = Line[i];
		const FVector2D AB = Line[i + 1] - A;
		const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1.f), 0.f, 1.f);
		Best = FMath::Min(Best, FVector2D::Distance(P, A + AB * T));
	}
	return Line.Num() == 1 ? FVector2D::Distance(P, Line[0]) : Best;
}

namespace
{
	struct FPlannerContext
	{
		const FARSettlementParams& Params;
		const FARSettlementPlanner::FHeightSampler& Sampler;
		FVector2D Center;
		FRandomStream Rng;
		FARSettlementPlan Plan;

		float Height(const FVector2D& P, bool& bOk) const
		{
			float H = 0.f;
			bOk = !Sampler || Sampler(P, H);
			return H;
		}

		FARBuildingLot MakeLot(EARBuildingType Type)
		{
			const FARBuildingArchetype& A = FARBuildingArchetype::Get(Type);
			FARBuildingLot Lot;
			Lot.Type = Type;
			Lot.Footprint = A.Footprint + FVector2D(Rng.FRandRange(-1.f, 1.f) * A.FootprintJitter.X, Rng.FRandRange(-1.f, 1.f) * A.FootprintJitter.Y);
			Lot.Floors = Rng.RandRange(A.MinFloors, A.MaxFloors);
			Lot.Seed = Rng.RandHelper(1 << 30);
			return Lot;
		}

		bool Validate(FARBuildingLot& Lot, bool bAllowInMarket = false)
		{
			if (FVector2D::Distance(Lot.Center, Center) + Lot.Footprint.GetMax() * 0.5f > Params.Radius)
			{
				return false;
			}

			FVector2D Corners[4];
			Lot.GetCorners(Corners);
			if (!bAllowInMarket)
			{
				for (const FVector2D& C : Corners)
				{
					if (FVector2D::Distance(C, Plan.MarketCenter) < Params.MarketRadius)
					{
						return false;
					}
				}
			}

			// Roads must stay free.
			FVector2D Padded[4];
			Lot.GetCorners(Padded, 60.f);
			for (const FARRoad& Road : Plan.Roads)
			{
				const float Clearance = Params.RoadWidth * 0.5f + 40.f;
				if (FARSettlementPlanner::DistanceToPolyline(Lot.Center, Road.Points) < Clearance + Lot.Footprint.GetMin() * 0.5f)
				{
					return false;
				}
				for (const FVector2D& C : Padded)
				{
					if (FARSettlementPlanner::DistanceToPolyline(C, Road.Points) < Clearance)
					{
						return false;
					}
				}
			}

			for (const FARBuildingLot& Other : Plan.Lots)
			{
				if (FARSettlementPlanner::LotsOverlap(Lot, Other, Params.BuildingGap))
				{
					return false;
				}
			}

			// Terrain: all corners + center must have ground and be roughly level.
			float MinH = TNumericLimits<float>::Max(), MaxH = -TNumericLimits<float>::Max();
			for (int32 i = 0; i < 5; ++i)
			{
				const FVector2D P = i < 4 ? Corners[i] : Lot.Center;
				bool bOk = true;
				const float H = Height(P, bOk);
				if (!bOk)
				{
					return false;
				}
				MinH = FMath::Min(MinH, H);
				MaxH = FMath::Max(MaxH, H);
			}
			if (MaxH - MinH > Params.MaxFootprintStep)
			{
				return false;
			}
			Lot.GroundMin = MinH;
			Lot.GroundMax = MaxH;
			return true;
		}

		void BuildRoads()
		{
			const int32 Count = Params.RoadCount;
			const float BaseAngle = Rng.FRandRange(0.f, 360.f);
			const float Step = 600.f;
			for (int32 r = 0; r < Count; ++r)
			{
				FARRoad& Road = Plan.Roads.AddDefaulted_GetRef();
				float Heading = BaseAngle + r * (360.f / Count) + Rng.FRandRange(-25.f, 25.f);
				const float InitialHeading = Heading;
				FVector2D P = Plan.MarketCenter;
				Road.Points.Add(P);

				bool bDummy = true;
				float CurrentH = Height(P, bDummy);
				const int32 MaxSteps = FMath::CeilToInt(Params.Radius * 1.3f / Step);
				for (int32 s = 0; s < MaxSteps; ++s)
				{
					// Evaluate a few headings; prefer flat ground and gentle curves.
					float BestCost = TNumericLimits<float>::Max();
					float BestHeading = Heading;
					FVector2D BestPoint = P;
					float BestH = CurrentH;
					for (const float Delta : { -24.f, -12.f, 0.f, 12.f, 24.f })
					{
						const float H = Heading + Delta + Rng.FRandRange(-4.f, 4.f);
						const float Rad = FMath::DegreesToRadians(H);
						const FVector2D Q = P + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Step;
						bool bOk = true;
						const float QH = Height(Q, bOk);
						if (!bOk)
						{
							continue;
						}
						const float Slope = FMath::Abs(QH - CurrentH) / Step;
						const float Drift = FMath::Abs(FMath::FindDeltaAngleDegrees(InitialHeading, H)) / 90.f;
						const float Cost = Slope * 6.f + FMath::Abs(Delta) / 60.f + Drift * Drift;
						if (Cost < BestCost)
						{
							BestCost = Cost;
							BestHeading = H;
							BestPoint = Q;
							BestH = QH;
						}
					}
					if (BestCost == TNumericLimits<float>::Max())
					{
						break; // water or cliff ahead
					}
					Heading = BestHeading;
					P = BestPoint;
					CurrentH = BestH;
					Road.Points.Add(P);
					if (FVector2D::Distance(P, Center) > Params.Radius * 1.2f)
					{
						break;
					}
				}
			}
		}

		/** Tries to place Type facing the road at distance Along on Road; returns true on success. */
		bool TryRoadside(EARBuildingType Type, const FARRoad& Road, float Along, int32 Side)
		{
			// Walk the polyline to the requested distance.
			float Remaining = Along;
			for (int32 i = 0; i + 1 < Road.Points.Num(); ++i)
			{
				const FVector2D A = Road.Points[i];
				const FVector2D B = Road.Points[i + 1];
				const float Len = FVector2D::Distance(A, B);
				if (Remaining > Len)
				{
					Remaining -= Len;
					continue;
				}
				const FVector2D Dir = (B - A).GetSafeNormal();
				const FVector2D Normal = FVector2D(-Dir.Y, Dir.X) * static_cast<float>(Side);
				const FVector2D OnRoad = A + Dir * Remaining;

				for (int32 Attempt = 0; Attempt < 3; ++Attempt)
				{
					FARBuildingLot Lot = MakeLot(Type);
					const float Setback = Rng.FRandRange(120.f, 450.f) + Attempt * 200.f;
					Lot.Center = OnRoad + Normal * (Params.RoadWidth * 0.5f + Setback + Lot.Footprint.X * 0.5f);
					// Front (+X) faces the road: local +X = -Normal.
					Lot.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Normal.Y, -Normal.X)) + Rng.FRandRange(-8.f, 8.f);
					if (Validate(Lot))
					{
						Plan.Lots.Add(Lot);
						return true;
					}
				}
				return false;
			}
			return false;
		}

		/** Places Type on the ring around the market, facing its center. */
		bool TryMarketRing(EARBuildingType Type)
		{
			for (int32 Attempt = 0; Attempt < 24; ++Attempt)
			{
				FARBuildingLot Lot = MakeLot(Type);
				const float Angle = Rng.FRandRange(0.f, 2.f * PI);
				const float Dist = Params.MarketRadius + Lot.Footprint.X * 0.5f + Rng.FRandRange(80.f, 350.f);
				Lot.Center = Plan.MarketCenter + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Dist;
				Lot.Yaw = FMath::RadiansToDegrees(Angle + PI) + Rng.FRandRange(-6.f, 6.f);
				if (Validate(Lot))
				{
					Plan.Lots.Add(Lot);
					return true;
				}
			}
			return false;
		}

		bool TryAnyRoadside(EARBuildingType Type, float MinAlong, float MaxAlong)
		{
			for (int32 Attempt = 0; Attempt < 40; ++Attempt)
			{
				const FARRoad& Road = Plan.Roads[Rng.RandRange(0, Plan.Roads.Num() - 1)];
				const float Along = Rng.FRandRange(MinAlong, MaxAlong);
				if (TryRoadside(Type, Road, Along, Rng.FRand() < 0.5f ? -1 : 1))
				{
					return true;
				}
			}
			return false;
		}
	};
}

FARSettlementPlan FARSettlementPlanner::Plan(const FARSettlementParams& Params, const FVector2D& Center, const FHeightSampler& Sampler)
{
	FPlannerContext Ctx{ Params, Sampler, Center, FRandomStream(Params.Seed), FARSettlementPlan() };
	Ctx.Plan.MarketCenter = Center;
	Ctx.BuildRoads();

	// Well in the market square, slightly off-center.
	{
		FARBuildingLot Well = Ctx.MakeLot(EARBuildingType::Well);
		Well.Center = Center + FVector2D(Ctx.Rng.FRandRange(-1.f, 1.f), Ctx.Rng.FRandRange(-1.f, 1.f)) * Params.MarketRadius * 0.25f;
		Well.Yaw = Ctx.Rng.FRandRange(0.f, 90.f);
		if (Ctx.Validate(Well, true))
		{
			Ctx.Plan.WellLot = Ctx.Plan.Lots.Add(Well);
		}
	}

	// Important buildings: market ring first, then the first part of the roads.
	for (const EARBuildingType Type : Params.RequiredBuildings)
	{
		if (Ctx.Plan.Lots.Num() >= Params.BuildingCount)
		{
			break;
		}
		const bool bOutskirts = Type == EARBuildingType::Watchtower;
		if (bOutskirts)
		{
			Ctx.TryAnyRoadside(Type, Params.Radius * 0.55f, Params.Radius * 0.9f);
		}
		else if (!Ctx.TryMarketRing(Type))
		{
			Ctx.TryAnyRoadside(Type, Params.MarketRadius, Params.Radius * 0.5f);
		}
	}

	// Fill: houses near the center, farms and barns further out, occasional storehouse.
	int32 Guard = 0;
	while (Ctx.Plan.Lots.Num() < Params.BuildingCount && Guard++ < Params.BuildingCount * 12)
	{
		const float T = Ctx.Rng.FRand();
		EARBuildingType Type = EARBuildingType::House;
		float MinAlong = Params.MarketRadius;
		float MaxAlong = Params.Radius * 0.6f;
		if (T > 0.85f)
		{
			Type = EARBuildingType::Storehouse;
		}
		else if (T > 0.7f)
		{
			Type = EARBuildingType::Barn;
			MinAlong = Params.Radius * 0.5f;
			MaxAlong = Params.Radius;
		}
		else if (T > 0.5f)
		{
			Type = EARBuildingType::Farmhouse;
			MinAlong = Params.Radius * 0.45f;
			MaxAlong = Params.Radius;
		}
		Ctx.TryAnyRoadside(Type, MinAlong, MaxAlong);
	}

	return Ctx.Plan;
}
