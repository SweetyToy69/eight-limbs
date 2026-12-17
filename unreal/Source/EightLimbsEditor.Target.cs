using UnrealBuildTool;

public class EightLimbsEditorTarget : TargetRules
{
	public EightLimbsEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("EightLimbs");
	}
}
