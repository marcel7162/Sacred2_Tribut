using UnrealBuildTool;

public class ARCombat : ModuleRules
{
	public ARCombat(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayTasks", "GameplayAbilities", "AIModule", "Niagara", "ARCore", "ARAbilities" });
		PrivateDependencyModuleNames.AddRange(new string[] { "MotionWarping" });
	}
}
