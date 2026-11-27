#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ARGameMode.generated.h"

class AARCharacterBase;

/** Default game mode: spawns the player character and respawns it after death. */
UCLASS()
class ANCIENTREALMS_API AARGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AARGameMode();

	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Seconds between the player's death and the respawn. */
	UPROPERTY(EditDefaultsOnly, Category = "AR|Game")
	float RespawnDelay = 5.f;

private:
	UFUNCTION()
	void HandlePlayerDeath(AARCharacterBase* Character, AActor* Killer);

	void RespawnPlayer(TWeakObjectPtr<AController> Controller, TWeakObjectPtr<AARCharacterBase> OldPawn);
};
