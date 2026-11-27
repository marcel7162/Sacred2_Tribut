#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "ARRegionDefinition.generated.h"

class USoundBase;

UENUM(BlueprintType)
enum class EARClimate : uint8
{
	Temperate,
	Forest,
	Alpine,
	Swamp,
	Arctic
};

USTRUCT(BlueprintType)
struct FARWeatherChance
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Weather", meta = (Categories = "Weather"))
	FGameplayTag Weather;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AR|Weather", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/** Identity, climate and ambience of a world region (Die grünen Lande, Der alte Wald, ...). */
UCLASS(BlueprintType)
class ARWORLD_API UARRegionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region", meta = (Categories = "Region"))
	FGameplayTag RegionTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region")
	EARClimate Climate = EARClimate::Temperate;

	/** Weather table. Empty = derived from Climate (see GetWeatherTable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	TArray<FARWeatherChance> Weather;

	/** Ambience and music hooks for the audio system (Phase 8). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> DayAmbience;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> NightAmbience;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ExplorationMusic;

	/** Weather table actually used (authored or climate default). */
	TArray<FARWeatherChance> GetWeatherTable() const;

	static TArray<FARWeatherChance> DefaultWeatherForClimate(EARClimate Climate);

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
