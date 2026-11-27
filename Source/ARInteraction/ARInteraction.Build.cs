using UnrealBuildTool;

public class ARInteraction : ModuleRules
{
	public ARInteraction(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "ARCore" });
	}
}
