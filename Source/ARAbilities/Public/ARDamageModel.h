#pragma once

#include "CoreMinimal.h"

/**
 * Pure damage formula, independent of GAS so it can be unit tested and tuned in isolation.
 * UARDamageExecution gathers the inputs from attributes / tags and forwards them here.
 */
struct ARABILITIES_API FARDamageInput
{
	/** Unmitigated base damage of this damage type (from the attack definition). */
	float BaseDamage = 0.f;
	/** True for Damage.Physical, false for elemental types. */
	bool bPhysical = true;

	/** Attacker stat used for scaling: Strength for physical, Intelligence for elemental. */
	float ScalingStat = 0.f;
	float CriticalChance = 0.f;
	float CriticalMultiplier = 1.5f;

	/** Target armor (physical only). */
	float TargetArmor = 0.f;
	/** Target resistance for this element in [0, 1] (elemental only). */
	float TargetResistance = 0.f;

	bool bTargetBlockingFrontal = false;
	float TargetBlockReduction = 0.f;
	bool bTargetInvulnerable = false;

	/** Uniform random number in [0, 1) used for the crit roll (injected for determinism). */
	float CritRoll = 1.f;
};

struct ARABILITIES_API FARDamageResult
{
	float Amount = 0.f;
	bool bCritical = false;
};

struct ARABILITIES_API FARDamageModel
{
	/** Armor needed to mitigate 50% of physical damage. */
	static constexpr float ArmorHalfValue = 200.f;
	/** Resistances never reduce more than this fraction. */
	static constexpr float MaxResistance = 0.75f;
	/** Each stat point adds this fraction of base damage. */
	static constexpr float StatScalingPerPoint = 0.01f;

	static FARDamageResult Compute(const FARDamageInput& In);

	/** Physical mitigation fraction for a given armor value, in [0, 1). */
	static float ArmorMitigation(float Armor);
};
