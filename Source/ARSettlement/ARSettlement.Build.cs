using UnrealBuildTool;

public class ARSettlement : ModuleRules
{
	public ARSettlement(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "ARCore", "ARInteraction", "ARNPC" });
	}
}
