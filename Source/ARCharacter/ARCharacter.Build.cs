using UnrealBuildTool;

public class ARCharacter : ModuleRules
{
	public ARCharacter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "AIModule", "EnhancedInput", "InputCore", "ARCore", "ARAbilities", "ARCombat", "ARInteraction" });
		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks", "MotionWarping", "AnimGraphRuntime" });
	}
}
