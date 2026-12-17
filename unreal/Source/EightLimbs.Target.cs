using UnrealBuildTool;

public class EightLimbsTarget : TargetRules
{
	public EightLimbsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("EightLimbs");
	}
}
