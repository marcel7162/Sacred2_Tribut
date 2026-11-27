#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Tasks/BTTask_MoveTo.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "GameplayTagContainer.h"
#include "ARBTNodes.generated.h"

/**
 * Keeps the combat blackboard keys up to date (target validity, ranges, flee state) and
 * triggers reactive dodges. Runs at a low interval on the tree root.
 */
UCLASS()
class ARAI_API UARBTService_CombatState : public UBTService
{
	GENERATED_BODY()

public:
	UARBTService_CombatState();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** Seconds the enemy refuses to flee again after fleeing once. */
	UPROPERTY(EditAnywhere, Category = "AR")
	float FleeCooldown = 10.f;
};

/** Activates an ability by asset tag and waits for it to end (or a timeout). */
UCLASS()
class ARAI_API UARBTTask_ActivateAbility : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UARBTTask_ActivateAbility();

	/** Empty = use the archetype's AttackAbilityTag. */
	UPROPERTY(EditAnywhere, Category = "AR")
	FGameplayTag AbilityTag;

	UPROPERTY(EditAnywhere, Category = "AR")
	float Timeout = 4.f;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual uint16 GetInstanceMemorySize() const override;

private:
	struct FTaskMemory { float Elapsed = 0.f; bool bStarted = false; };
};

UENUM()
enum class EARLocationQuery : uint8
{
	/** Random reachable point around HomeLocation within Distance. */
	RandomAroundHome,
	/** Reachable point Distance away from TargetActor (flee / keep distance). */
	AwayFromTarget,
	/** NoiseLocation projected to the navmesh; consumes (clears) NoiseLocation. */
	FromNoise
};

/** Writes a navigable location into MoveLocation. */
UCLASS()
class ARAI_API UARBTTask_FindLocation : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UARBTTask_FindLocation();

	UPROPERTY(EditAnywhere, Category = "AR")
	EARLocationQuery Query = EARLocationQuery::RandomAroundHome;

	/** <= 0: use the archetype's PatrolRadius / PreferredMinDistance. */
	UPROPERTY(EditAnywhere, Category = "AR")
	float Distance = 0.f;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

/** Alerts allied enemies around the pawn about the current target (once per engagement). */
UCLASS()
class ARAI_API UARBTTask_CallReinforcements : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UARBTTask_CallReinforcements();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

/** Clears a blackboard key (e.g. NoiseLocation after investigating). */
UCLASS()
class ARAI_API UARBTTask_ClearKey : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UARBTTask_ClearKey();

	UPROPERTY(EditAnywhere, Category = "AR")
	FName KeyName;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};

// ---------------------------------------------------------------------------------------------
// Engine nodes with a programmatic configuration entry point, used by the runtime tree builder.
// In authored trees the stock engine nodes are used directly.
// ---------------------------------------------------------------------------------------------

UCLASS(HideDropdown)
class ARAI_API UARBTTask_MoveToConfigured : public UBTTask_MoveTo
{
	GENERATED_BODY()
public:
	void Configure(FName Key, float InAcceptableRadius, bool bTrackMovingGoal);
};

UCLASS(HideDropdown)
class ARAI_API UARBTTask_WaitConfigured : public UBTTask_Wait
{
	GENERATED_BODY()
public:
	void Configure(float Seconds, float RandomDeviation);
};

UCLASS(HideDropdown)
class ARAI_API UARBTDecorator_KeySet : public UBTDecorator_Blackboard
{
	GENERATED_BODY()
public:
	/** Passes when the key is set (objects/vectors) or true (bools). */
	void Configure(FName Key, EBTFlowAbortMode::Type AbortMode);
};
