#include "Misc/AutomationTest.h"
#include "ARDamageModel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARDamageModelTest, "AncientRealms.Abilities.DamageModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARDamageModelTest::RunTest(const FString& Parameters)
{
	FARDamageInput Base;
	Base.BaseDamage = 100.f;
	Base.CritRoll = 0.99f;

	// Plain physical hit, no stats, no armor.
	TestEqual(TEXT("Unmodified"), FARDamageModel::Compute(Base).Amount, 100.f);

	// Strength scaling: 50 STR => +50%.
	FARDamageInput Str = Base; Str.ScalingStat = 50.f;
	TestEqual(TEXT("Stat scaling"), FARDamageModel::Compute(Str).Amount, 150.f);

	// Armor equal to half value mitigates 50%.
	FARDamageInput Armored = Base; Armored.TargetArmor = FARDamageModel::ArmorHalfValue;
	TestEqual(TEXT("Armor half value"), FARDamageModel::Compute(Armored).Amount, 50.f);

	// Crit applies multiplier and flags the result.
	FARDamageInput Crit = Base; Crit.CriticalChance = 0.5f; Crit.CritRoll = 0.1f; Crit.CriticalMultiplier = 2.f;
	const FARDamageResult CritResult = FARDamageModel::Compute(Crit);
	TestTrue(TEXT("Crit flagged"), CritResult.bCritical);
	TestEqual(TEXT("Crit amount"), CritResult.Amount, 200.f);

	// Elemental resistance is capped.
	FARDamageInput Fire = Base; Fire.bPhysical = false; Fire.TargetResistance = 1.f;
	TestEqual(TEXT("Resistance cap"), FARDamageModel::Compute(Fire).Amount, 100.f * (1.f - FARDamageModel::MaxResistance));

	// Armor does not affect elemental damage.
	FARDamageInput FireArmor = Fire; FireArmor.TargetResistance = 0.f; FireArmor.TargetArmor = 1000.f;
	TestEqual(TEXT("Armor ignored for elements"), FARDamageModel::Compute(FireArmor).Amount, 100.f);

	// Frontal block.
	FARDamageInput Block = Base; Block.bTargetBlockingFrontal = true; Block.TargetBlockReduction = 0.6f;
	TestEqual(TEXT("Block"), FARDamageModel::Compute(Block).Amount, 40.f, 0.001f);

	// Invulnerability (dodge i-frames).
	FARDamageInput Invuln = Base; Invuln.bTargetInvulnerable = true;
	TestEqual(TEXT("Invulnerable"), FARDamageModel::Compute(Invuln).Amount, 0.f);

	return true;
}

#endif
