#include "Misc/AutomationTest.h"
#include "ARTeams.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FARTeamsTest, "AncientRealms.Core.TeamAttitude",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FARTeamsTest::RunTest(const FString& Parameters)
{
	using namespace ARTeams;
	TestTrue(TEXT("Player vs Monster"), SolveAttitude(FGenericTeamId(Player), FGenericTeamId(Monsters)) == ETeamAttitude::Hostile);
	TestTrue(TEXT("Player vs Bandit"), SolveAttitude(FGenericTeamId(Player), FGenericTeamId(Bandits)) == ETeamAttitude::Hostile);
	TestTrue(TEXT("Monster vs Monster"), SolveAttitude(FGenericTeamId(Monsters), FGenericTeamId(Monsters)) == ETeamAttitude::Friendly);
	TestTrue(TEXT("Villager vs Monster"), SolveAttitude(FGenericTeamId(Villagers), FGenericTeamId(Monsters)) == ETeamAttitude::Neutral);
	TestTrue(TEXT("Monster vs Bandit"), SolveAttitude(FGenericTeamId(Monsters), FGenericTeamId(Bandits)) == ETeamAttitude::Neutral);
	TestTrue(TEXT("NoTeam"), SolveAttitude(FGenericTeamId::NoTeam, FGenericTeamId(Player)) == ETeamAttitude::Neutral);
	return true;
}

#endif
