using UnrealBuildTool;

public class AncientRealmsEditorTarget : TargetRules
{
	public AncientRealmsEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[]
		{
			"AncientRealms", "ARCore", "ARAbilities", "ARCombat", "ARInteraction",
			"ARCharacter", "ARAI", "ARWorld", "ARNPC", "ARSettlement"
		});
	}
}
