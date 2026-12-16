using UnrealBuildTool;

public class PCGCabinTarget : TargetRules
{
	public PCGCabinTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.Add("PCGCabin");
	}
}
