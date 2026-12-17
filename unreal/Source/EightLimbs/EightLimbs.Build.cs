using UnrealBuildTool;

public class EightLimbs : ModuleRules
{
	public EightLimbs(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore",
			"AnimationCore", "ProceduralMeshComponent",
			"Slate", "SlateCore", "ApplicationCore"
		});
	}
}
