#pragma once

#include "CoreMinimal.h"
#include "GenericTeamAgentInterface.h"

/** Fixed team ids used with FGenericTeamId / IGenericTeamAgentInterface. */
namespace ARTeams
{
	inline constexpr uint8 Player = 0;
	inline constexpr uint8 Monsters = 1;
	inline constexpr uint8 Villagers = 2;
	inline constexpr uint8 Bandits = 3;

	/**
	 * Project attitude rules:
	 *  - same team            -> Friendly
	 *  - Villagers vs anyone   -> Neutral (they flee, they don't fight)
	 *  - Monsters vs Bandits   -> Neutral (both prey on the player, not on each other)
	 *  - everything else       -> Hostile
	 *  - NoTeam                -> Neutral
	 */
	ARCORE_API ETeamAttitude::Type SolveAttitude(FGenericTeamId A, FGenericTeamId B);

	/** Installs SolveAttitude as the global FGenericTeamId solver (done at module startup). */
	ARCORE_API void InstallAttitudeSolver();
}
