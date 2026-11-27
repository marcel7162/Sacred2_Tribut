#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARSettlementTypes.h"
#include "ARNPCSchedule.h"
#include "ARSettlementGenerator.generated.h"

class UInstancedStaticMeshComponent;
class AARProceduralBuilding;
class AARScheduleAnchor;
class AARVillagerCharacter;
class UBillboardComponent;

/**
 * Generates a complete, inhabited village on the terrain below it:
 * roads (following terrain), market square with well and stalls, buildings with interiors,
 * fences and yard props, schedule anchors and villagers with role-based daily routines.
 *
 * Editor workflow: place on the landscape, set Seed/size, click "Generate" in the details
 * panel; the result is saved with the level (World Partition: one external package per actor).
 * bGenerateOnBeginPlay builds at runtime instead (quick tests on blank maps).
 */
UCLASS()
class ARSETTLEMENT_API AARSettlementGenerator : public AActor
{
	GENERATED_BODY()

public:
	AARSettlementGenerator();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	FText SettlementName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	FARSettlementParams Params;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	bool bSpawnVillagers = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	bool bGenerateOnBeginPlay = false;

	/** Villager class (Blueprint subclasses with art can be assigned). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Settlement")
	TSubclassOf<AARVillagerCharacter> VillagerClass;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "AR|Settlement")
	void Generate();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "AR|Settlement")
	void Clear();

	const FARSettlementPlan& GetPlan() const { return LastPlan; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "AR|Settlement") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "AR|Settlement") TObjectPtr<UInstancedStaticMeshComponent> RoadISM;
	UPROPERTY(VisibleAnywhere, Category = "AR|Settlement") TObjectPtr<UInstancedStaticMeshComponent> PavingISM;
	UPROPERTY(VisibleAnywhere, Category = "AR|Settlement") TObjectPtr<UInstancedStaticMeshComponent> WoodISM;
	UPROPERTY(VisibleAnywhere, Category = "AR|Settlement") TObjectPtr<UInstancedStaticMeshComponent> ClothISM;
#if WITH_EDITORONLY_DATA
	UPROPERTY() TObjectPtr<UBillboardComponent> Sprite;
#endif

	UPROPERTY(VisibleInstanceOnly, Category = "AR|Settlement")
	TArray<TObjectPtr<AActor>> SpawnedActors;

	UPROPERTY(VisibleInstanceOnly, Category = "AR|Settlement")
	FARSettlementPlan LastPlan;

private:
	bool SampleHeight(const FVector2D& Location, float& OutHeight) const;
	void BuildRoads();
	void BuildMarket();
	void BuildYard(const FARBuildingLot& Lot, FRandomStream& Rng);
	AARScheduleAnchor* SpawnAnchor(const FVector& Location, const FRotator& Rotation, float WanderRadius, bool bInterior);
	void SpawnVillagers(const TArray<AARProceduralBuilding*>& Buildings, const TArray<FARBuildingLot>& Lots,
		const TMap<FName, AARScheduleAnchor*>& Shared, FRandomStream& Rng);
	FText MakeName(FRandomStream& Rng) const;
	void CheckDiscovery();

	FTimerHandle DiscoveryTimer;
	bool bDiscovered = false;
};
