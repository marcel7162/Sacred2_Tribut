#include "ARTeams.h"

namespace ARTeams
{
	ETeamAttitude::Type SolveAttitude(FGenericTeamId A, FGenericTeamId B)
	{
		if (A == FGenericTeamId::NoTeam || B == FGenericTeamId::NoTeam)
		{
			return ETeamAttitude::Neutral;
		}
		if (A == B)
		{
			return ETeamAttitude::Friendly;
		}
		if (A.GetId() == Villagers || B.GetId() == Villagers)
		{
			return ETeamAttitude::Neutral;
		}
		const bool bMonsterBandit = (A.GetId() == Monsters && B.GetId() == Bandits) || (A.GetId() == Bandits && B.GetId() == Monsters);
		return bMonsterBandit ? ETeamAttitude::Neutral : ETeamAttitude::Hostile;
	}

	void InstallAttitudeSolver()
	{
		FGenericTeamId::SetAttitudeSolver([](FGenericTeamId A, FGenericTeamId B) { return SolveAttitude(A, B); });
	}
}
