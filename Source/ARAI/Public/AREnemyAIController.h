#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "ARCombatAlertReceiver.h"
#include "Perception/AIPerceptionTypes.h"
#include "AREnemyAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class UAREnemyArchetype;

/**
 * Enemy brain: perception (sight + hearing) feeds the blackboard, the behavior tree decides.
 * Reinforcement calls from allies arrive through IARCombatAlertReceiver.
 */
UCLASS()
class ARAI_API AAREnemyAIController : public AAIController, public IARCombatAlertReceiver
{
	GENERATED_BODY()

public:
	AAREnemyAIController();

	virtual void ReceiveCombatAlert(AActor* Threat, const FVector& ThreatLocation) override;
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

	UAREnemyArchetype* GetArchetype() const { return Archetype.Get(); }

	/** Sets the combat target and records the time (used for lose-target logic). */
	void SetTarget(AActor* NewTarget);
	AActor* GetTarget() const;

	/** True once reinforcements were requested for the current engagement. */
	bool bReinforcementsCalled = false;

	/** World time until which fleeing is suppressed (enemies fight again after a flee). */
	double FleeCooldownUntil = 0.0;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	UFUNCTION()
	void HandlePawnDeath(class AARCharacterBase* Character, AActor* Killer);

	UPROPERTY(VisibleAnywhere, Category = "AR|AI")
	TObjectPtr<UAIPerceptionComponent> Perception;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Hearing> HearingConfig;

private:
	void ConfigurePerception(const UAREnemyArchetype& Type);

	TWeakObjectPtr<UAREnemyArchetype> Archetype;
};
