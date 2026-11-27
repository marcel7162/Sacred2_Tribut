using UnrealBuildTool;

public class ARAI : ModuleRules
{
	public ARAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "AIModule", "GameplayTasks", "NavigationSystem", "ARCore", "ARAbilities", "ARCombat", "ARCharacter" });
	}
}
