#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AREnemyDefaults.generated.h"

class UAREnemyArchetype;

/**
 * Built-in enemy archetypes so the first region can be populated before content assets exist:
 *  - Bandit : humanoid melee fighter, flees at low health, calls reinforcements
 *  - Wolf   : fast pack animal, weak alone, always alerts the pack
 */
UCLASS()
class ARAI_API UAREnemyDefaults : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UAREnemyArchetype* GetBandit() const { return Bandit; }
	UAREnemyArchetype* GetWolf() const { return Wolf; }

	static UAREnemyDefaults* Get(const UObject* WorldContext);

private:
	UPROPERTY() TObjectPtr<UAREnemyArchetype> Bandit;
	UPROPERTY() TObjectPtr<UAREnemyArchetype> Wolf;
};
