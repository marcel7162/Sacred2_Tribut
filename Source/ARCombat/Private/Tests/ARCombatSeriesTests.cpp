#include "Misc/AutomationTest.h"
#include "ARAttackTypes.h"
#include "ARSkillDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARCombatSeriesMathTest, "AncientRealms.Combat.SeriesMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARCombatSeriesMathTest::RunTest(const FString& Parameters)
{
	TArray<FARAttackStep> Steps;
	Steps.SetNum(3);
	Steps[0].Cooldown = 2.f; Steps[0].ManaCost = 0.f;  Steps[0].StaminaCost = 15.f; Steps[0].BaseDamage = 100.f;
	Steps[1].Cooldown = 4.f; Steps[1].ManaCost = 10.f; Steps[1].StaminaCost = 0.f;  Steps[1].BaseDamage = 100.f;
	Steps[2].Cooldown = 6.f; Steps[2].ManaCost = 20.f; Steps[2].StaminaCost = 5.f;  Steps[2].BaseDamage = 100.f;

	TestEqual(TEXT("Cooldown sum"), FARCombatSeriesMath::TotalCooldown(Steps), 12.f);
	TestEqual(TEXT("Cooldown factor"), FARCombatSeriesMath::TotalCooldown(Steps, 0.5f), 6.f);
	TestEqual(TEXT("Mana sum"), FARCombatSeriesMath::TotalManaCost(Steps), 30.f);
	TestEqual(TEXT("Stamina sum"), FARCombatSeriesMath::TotalStaminaCost(Steps), 20.f);

	FARCombatSeriesMath::ApplyChainBonus(Steps);
	TestEqual(TEXT("First step unchanged"), Steps[0].BaseDamage, 100.f);
	TestEqual(TEXT("Third step bonus"), Steps[2].BaseDamage, 100.f * (1.f + 2.f * FARCombatSeriesMath::ChainDamageBonusPerStep), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARSkillRankTest, "AncientRealms.Combat.SkillRank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARSkillRankTest::RunTest(const FString& Parameters)
{
	UARSkillDefinition* Skill = NewObject<UARSkillDefinition>();
	Skill->Step.BaseDamage = 50.f;
	Skill->Step.Cooldown = 10.f;
	Skill->Step.ManaCost = 10.f;
	Skill->DamagePerRank = 0.1f;
	Skill->CooldownReductionPerRank = 0.05f;
	Skill->CostIncreasePerRank = 0.1f;
	Skill->MaxRank = 50;

	const FARAttackStep Rank1 = Skill->GetStepForRank(1);
	TestEqual(TEXT("Rank 1 damage"), Rank1.BaseDamage, 50.f);

	const FARAttackStep Rank11 = Skill->GetStepForRank(11);
	TestEqual(TEXT("Rank 11 damage"), Rank11.BaseDamage, 100.f, 0.01f);
	TestEqual(TEXT("Rank 11 cooldown"), Rank11.Cooldown, 5.f, 0.01f);
	TestEqual(TEXT("Rank 11 mana"), Rank11.ManaCost, 20.f, 0.01f);

	const FARAttackStep Rank50 = Skill->GetStepForRank(50);
	TestEqual(TEXT("Cooldown floor"), Rank50.Cooldown, 3.f, 0.01f);
	return true;
}

#endif
