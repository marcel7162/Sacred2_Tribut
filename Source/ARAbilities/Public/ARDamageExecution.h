#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "ARDamageExecution.generated.h"

/**
 * Converts SetByCaller base damage (keyed by Damage.* type tags) into mitigated damage on the
 * target's IncomingDamage / IncomingCriticalDamage meta attribute.
 * All damage types of a spec are summed; a single crit roll applies to the whole hit.
 */
UCLASS()
class ARABILITIES_API UARDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UARDamageExecution();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

	/** Minimum dot product between target forward and direction to attacker for a block to count. */
	static constexpr float BlockFacingDot = 0.25f;
};
