using UnrealBuildTool;

public class AncientRealmsTarget : TargetRules
{
	public AncientRealmsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[]
		{
			"AncientRealms", "ARCore", "ARAbilities", "ARCombat", "ARInteraction",
			"ARCharacter", "ARAI", "ARWorld", "ARNPC", "ARSettlement"
		});
	}
}
