using UnrealBuildTool;

public class ARNPC : ModuleRules
{
	public ARNPC(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "AIModule", "NavigationSystem", "ARCore", "ARWorld" });
	}
}
