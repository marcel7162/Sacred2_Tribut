#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AREnemySpawner.generated.h"

class UAREnemyArchetype;
class AAREnemyCharacter;
class UBillboardComponent;

/**
 * Spawns a group (camp, wolf pack) of one archetype around itself.
 * Groups only exist while the player is near (ActivationDistance); far away they are despawned
 * and their survivor count remembered, so the open world never simulates distant enemies.
 * Killed members respawn after RespawnDelay once the player has left the area.
 */
UCLASS()
class ARAI_API AAREnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AAREnemySpawner();

	/** Empty = built-in default (Bandit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner")
	TObjectPtr<UAREnemyArchetype> Archetype;

	/** Use the built-in wolf archetype when Archetype is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner")
	bool bUseDefaultWolf = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner", meta = (ClampMin = "1", ClampMax = "20"))
	int32 GroupSize = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner", meta = (ClampMin = "0"))
	float SpawnRadius = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner", meta = (ClampMin = "500"))
	float ActivationDistance = 9000.f;

	/** Seconds until dead members are replaced (only while the player is away). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner", meta = (ClampMin = "0"))
	float RespawnDelay = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AR|Spawner", meta = (ClampMin = "0.2"))
	float CheckInterval = 1.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleMemberDeath(class AARCharacterBase* Character, AActor* Killer);

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif

private:
	void Check();
	void SpawnGroup();
	void DespawnGroup();
	UAREnemyArchetype* ResolveArchetype() const;
	bool IsAnyMemberInCombat() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AAREnemyCharacter>> Members;

	int32 AliveCount = -1;
	double NextRespawnTime = 0.0;
	FTimerHandle CheckTimer;
};
