#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AREnemyArchetype.generated.h"

class UARAbilitySet;
class UBehaviorTree;
class USkeletalMesh;
class UAnimInstance;
class UStaticMesh;

/**
 * Complete data definition of an enemy type. New enemies are created by authoring a new
 * archetype (attributes + abilities + perception + tactics); no new C++ is required.
 */
UCLASS(BlueprintType)
class ARAI_API UAREnemyArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	/** Category tag (Enemy.Animal.Wolf, Enemy.Humanoid.Bandit...). Used by loot and quests later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FGameplayTag EnemyTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	uint8 TeamId = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1"))
	int32 Level = 1;

	/** Experience granted on kill (consumed by the progression system, Phase 5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "0"))
	int32 ExperienceReward = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UARAbilitySet> AbilitySet;

	/** Asset tag of the ability the AI uses to attack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	FGameplayTag AttackAbilityTag;

	/** Distance at which the AI starts attacking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "50"))
	float AttackRange = 200.f;

	/** > 0 for ranged enemies: they back off when the target is closer than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
	float PreferredMinDistance = 0.f;

	/** Health fraction below which the enemy tries to flee (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float FleeHealthFraction = 0.f;

	/** Chance to dodge when the target starts an attack nearby. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float DodgeChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	bool bCallsReinforcements = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
	float ReinforcementRadius = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "100"))
	float SightRadius = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "100"))
	float LoseSightRadius = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "10", ClampMax = "180"))
	float PeripheralVisionHalfAngle = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0"))
	float HearingRange = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "50"))
	float RunSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "50"))
	float WalkSpeed = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0"))
	float PatrolRadius = 900.f;

	/** Optional authored tree. When empty the standard tree is generated from this archetype. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSubclassOf<UAnimInstance> AnimClass;

	/** Weapon mesh in hand (empty for animals). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UStaticMesh> Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FLinearColor GrayboxColor = FLinearColor(0.7f, 0.15f, 0.1f);

	/** Uniform actor scale (wolves smaller, trolls larger). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0.2"))
	float Scale = 1.f;

	/** Seconds before the corpse is removed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0"))
	float CorpseLifetime = 20.f;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
