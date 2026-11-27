using UnrealBuildTool;

public class ARWorld : ModuleRules
{
	public ARWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "Niagara", "ARCore" });
	}
}
