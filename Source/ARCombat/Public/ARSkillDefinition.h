#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ARAttackTypes.h"
#include "ARSkillDefinition.generated.h"

class UTexture2D;

/**
 * A learnable combat skill ("Kampfkunst"). Skills are the building blocks players slot into
 * combat series. Upgrading a skill's rank scales its step data.
 */
UCLASS(BlueprintType)
class ARCOMBAT_API UARSkillDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	TObjectPtr<UTexture2D> Icon;

	/** Character level needed to learn the skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "1"))
	int32 RequiredLevel = 1;

	/** Classes allowed to learn it (empty = all). Class tags arrive with the class system in Phase 5. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FGameplayTagContainer AllowedClasses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FARAttackStep Step;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranks", meta = (ClampMin = "1"))
	int32 MaxRank = 20;

	/** Additional damage fraction per rank above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranks", meta = (ClampMin = "0"))
	float DamagePerRank = 0.08f;

	/** Cooldown reduction fraction per rank above 1 (floored at 30% of base). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranks", meta = (ClampMin = "0"))
	float CooldownReductionPerRank = 0.02f;

	/** Additional cost fraction per rank above 1 (stronger skills cost more, Sacred-style). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranks", meta = (ClampMin = "0"))
	float CostIncreasePerRank = 0.04f;

	/** Step data for a given rank. */
	FARAttackStep GetStepForRank(int32 Rank) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
