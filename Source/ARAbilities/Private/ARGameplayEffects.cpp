#include "ARGameplayEffects.h"
#include "ARDamageExecution.h"
#include "ARGameplayTags.h"

namespace
{
	FGameplayEffectModifierMagnitude MakeSetByCallerMagnitude(const FGameplayTag& DataTag)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;
		return FGameplayEffectModifierMagnitude(SetByCaller);
	}
}

UARDamageEffect::UARDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UARDamageExecution::StaticClass();
	Executions.Add(Execution);
}

UARDamageOverTimeEffect::UARDamageOverTimeEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = MakeSetByCallerMagnitude(ARTags::Data_Duration);
	Period = FScalableFloat(1.f);
	bExecutePeriodicEffectOnApplication = false;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UARDamageExecution::StaticClass();
	Executions.Add(Execution);
}

UARCooldownEffect::UARCooldownEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = MakeSetByCallerMagnitude(ARTags::Data_Cooldown);
}
