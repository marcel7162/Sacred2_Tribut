using UnrealBuildTool;

public class AncientRealms : ModuleRules
{
	public AncientRealms(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "ARCore", "ARAbilities", "ARCombat", "ARCharacter", "ARInteraction", "ARWorld" });
	}
}
