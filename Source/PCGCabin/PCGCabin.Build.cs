using UnrealBuildTool;

public class PCGCabin : ModuleRules
{
	public PCGCabin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"AIModule", "NavigationSystem", "Json", "JsonUtilities", "Water",
			"Slate", "SlateCore", "RenderCore"
		});
	}
}
