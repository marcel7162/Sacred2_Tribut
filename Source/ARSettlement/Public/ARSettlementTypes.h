#pragma once

#include "CoreMinimal.h"
#include "ARSettlementTypes.generated.h"

UENUM(BlueprintType)
enum class EARBuildingType : uint8
{
	House,
	Farmhouse,
	Smithy,
	Inn,
	Shop,
	Chapel,
	Barn,
	Storehouse,
	Watchtower,
	Well
};

/** Size and shape defaults per building type (cm). X = depth (door side faces +X), Y = width. */
struct ARSETTLEMENT_API FARBuildingArchetype
{
	FVector2D Footprint = FVector2D(700.f, 900.f);
	FVector2D FootprintJitter = FVector2D(100.f, 150.f);
	int32 MinFloors = 1;
	int32 MaxFloors = 1;
	float FloorHeight = 320.f;
	bool bHasRoof = true;
	bool bHasDoor = true;
	/** Number of inhabitants spawned by the settlement generator. */
	int32 MinResidents = 0;
	int32 MaxResidents = 0;

	static const FARBuildingArchetype& Get(EARBuildingType Type);
};

/** One planned building. */
USTRUCT(BlueprintType)
struct ARSETTLEMENT_API FARBuildingLot
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") EARBuildingType Type = EARBuildingType::House;
	/** World XY of the footprint center. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") FVector2D Center = FVector2D::ZeroVector;
	/** Yaw in degrees; the front (door) faces local +X. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") float Yaw = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") FVector2D Footprint = FVector2D(700.f, 900.f);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") int32 Floors = 1;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") int32 Seed = 0;
	/** Lowest / highest terrain height under the footprint (filled by the planner's sampler). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") float GroundMin = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") float GroundMax = 0.f;

	/** The four footprint corners in world XY (counter-clockwise). */
	void GetCorners(FVector2D OutCorners[4], float Margin = 0.f) const;
};

USTRUCT(BlueprintType)
struct ARSETTLEMENT_API FARSettlementParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement") int32 Seed = 1337;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement", meta = (ClampMin = "3", ClampMax = "60")) int32 BuildingCount = 14;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement", meta = (ClampMin = "2000")) float Radius = 12000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement", meta = (ClampMin = "500")) float MarketRadius = 1100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement", meta = (ClampMin = "2", ClampMax = "6")) int32 RoadCount = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement", meta = (ClampMin = "200")) float RoadWidth = 420.f;
	/** Max terrain height difference under a footprint before the lot is rejected (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement") float MaxFootprintStep = 160.f;
	/** Minimum free space between buildings (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement") float BuildingGap = 250.f;
	/** Buildings that must exist (placed first, closest to the market). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	TArray<EARBuildingType> RequiredBuildings = { EARBuildingType::Inn, EARBuildingType::Smithy, EARBuildingType::Shop,
		EARBuildingType::Chapel, EARBuildingType::Watchtower };
};

USTRUCT(BlueprintType)
struct ARSETTLEMENT_API FARRoad
{
	GENERATED_BODY()

	/** World XY polyline from the market outwards. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement")
	TArray<FVector2D> Points;
};

USTRUCT(BlueprintType)
struct ARSETTLEMENT_API FARSettlementPlan
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") FVector2D MarketCenter = FVector2D::ZeroVector;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") TArray<FARRoad> Roads;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") TArray<FARBuildingLot> Lots;
	/** Market place lot index of the well, or INDEX_NONE. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AR|Settlement") int32 WellLot = INDEX_NONE;
};
