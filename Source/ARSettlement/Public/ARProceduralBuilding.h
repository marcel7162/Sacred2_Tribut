#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARSettlementTypes.h"
#include "ARProceduralBuilding.generated.h"

class UInstancedStaticMeshComponent;
class UChildActorComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Enterable medieval building assembled from instanced boxes in OnConstruction:
 * stone plinth (absorbs terrain slope), timber-framed plastered walls with real door and
 * window openings, floors, stairs, gabled roof with overhang, chimney and role-specific
 * furniture inside (forge and anvil, bar and tables, altar and pews ...).
 * Deterministic per Seed, so the same lot always produces the same house.
 * It is a high-quality blockout: art meshes replace the box pieces later via the material and
 * mesh slots, while proportions, collision and navigation are already final.
 */
UCLASS()
class ARSETTLEMENT_API AARProceduralBuilding : public AActor
{
	GENERATED_BODY()

public:
	AARProceduralBuilding();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building")
	EARBuildingType Type = EARBuildingType::House;

	/** X = depth (front/door side faces +X), Y = width, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building")
	FVector2D Footprint = FVector2D(700.f, 900.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building", meta = (ClampMin = "1", ClampMax = "4"))
	int32 Floors = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building", meta = (ClampMin = "220"))
	float FloorHeight = 320.f;

	/** How far the stone plinth reaches below the actor origin (to bridge sloped ground). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building", meta = (ClampMin = "0"))
	float FoundationDepth = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building")
	int32 Seed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building")
	bool bFurnish = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look", meta = (ClampMin = "20", ClampMax = "60"))
	float RoofPitch = 42.f;

	/** Graybox fallback when the textured project materials are not imported. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	/** 0 = clay tiles, 1 = thatch, 2 = slate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look", meta = (ClampMin = "0", ClampMax = "2"))
	int32 RoofStyle = 0;

	/** Textured, world-aligned surface materials (created by Tools/Unreal/ar_import_assets.py). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> PlasterMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> TimberMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> TileRoofMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> ThatchRoofMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> StoneMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Materials") TSoftObjectPtr<UMaterialInterface> WoodMaterial;

	/** Color palette (applied through the base material's "Color" parameter). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look") FLinearColor PlasterColor = FLinearColor(0.78f, 0.72f, 0.6f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look") FLinearColor TimberColor = FLinearColor(0.16f, 0.1f, 0.06f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look") FLinearColor RoofColor = FLinearColor(0.35f, 0.14f, 0.09f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look") FLinearColor StoneColor = FLinearColor(0.38f, 0.37f, 0.35f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Building|Look") FLinearColor WoodColor = FLinearColor(0.42f, 0.28f, 0.16f);

	/** Applies type defaults (floor height, furniture) and a seeded palette variation. */
	void ConfigureFromLot(const FARBuildingLot& Lot);

	/** World locations NPC routines use. */
	FVector GetDoorOutsideLocation() const;
	FVector GetSleepLocation() const;
	FVector GetWorkLocation() const;
	FRotator GetWorkRotation() const;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UInstancedStaticMeshComponent> Plaster;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UInstancedStaticMeshComponent> Timber;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UInstancedStaticMeshComponent> Roof;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UInstancedStaticMeshComponent> Stone;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UInstancedStaticMeshComponent> Wood;
	UPROPERTY(VisibleAnywhere, Category = "AR|Building") TObjectPtr<UChildActorComponent> Door;

private:
	struct FOpening { float Start; float End; float Bottom; float Top; };

	void Build();
	void BuildWell();
	void BuildWall(UInstancedStaticMeshComponent* ISM, const FVector& Start, const FVector& Dir, float Length,
		float Z0, float Height, float Thickness, TArray<FOpening> Openings);
	void BuildTimberFrame(const FVector& Start, const FVector& Dir, float Length, float Z0, float Height, const TArray<FOpening>& Openings, FRandomStream& Rng);
	void BuildRoof(float WallTop, FRandomStream& Rng);
	void BuildStairs(float Z0, float Height);
	void Furnish(FRandomStream& Rng);
	void ApplySurface(UInstancedStaticMeshComponent* ISM, const TSoftObjectPtr<UMaterialInterface>& Textured, const FLinearColor& Color, const FLinearColor& ReferenceColor);

	/** Adds a box with the given center/size (cm) and rotation in actor space. */
	static void Box(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator);

	float FloorLevel() const { return 30.f; }
	/** Horizontal depth per stair step so the stair fits the building depth. */
	float GetStairRun(int32 Steps) const { return FMath::Clamp((Footprint.X - 2.f * WallThickness() - 120.f) / FMath::Max(1, Steps), 20.f, 28.f); }
	float WallThickness() const { return 24.f; }

	FVector SleepLocal = FVector::ZeroVector;
	FVector WorkLocal = FVector::ZeroVector;
	float WorkYaw = 0.f;
};
