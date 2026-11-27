#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ARRegionDefinition.h"
#include "ARRegionVolume.generated.h"

class UBoxComponent;

/**
 * Marks the extent of a region. Uses a box for cheap overlap tests; place several (overlapping)
 * volumes to approximate irregular borders. Either reference a region asset or fill the inline
 * fields, which create an equivalent transient definition at runtime.
 */
UCLASS()
class ARWORLD_API AARRegionVolume : public AActor
{
	GENERATED_BODY()

public:
	AARRegionVolume();

	const UARRegionDefinition* GetRegion() const;

	/** Higher priority wins where volumes overlap (e.g. a swamp inside a forest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Region")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Region")
	TObjectPtr<UARRegionDefinition> Definition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Region|Inline", meta = (EditCondition = "Definition == nullptr"))
	FText InlineName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Region|Inline", meta = (EditCondition = "Definition == nullptr", Categories = "Region"))
	FGameplayTag InlineTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Region|Inline", meta = (EditCondition = "Definition == nullptr"))
	EARClimate InlineClimate = EARClimate::Temperate;

	/** Half size in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Region")
	FVector Extent = FVector(100000.f, 100000.f, 100000.f);

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	UPROPERTY(VisibleAnywhere, Category = "AR|Region")
	TObjectPtr<UBoxComponent> Bounds;

private:
	bool IsPlayerPawn(const AActor* Actor) const;

	UPROPERTY(Transient)
	TObjectPtr<UARRegionDefinition> RuntimeDefinition;
};
