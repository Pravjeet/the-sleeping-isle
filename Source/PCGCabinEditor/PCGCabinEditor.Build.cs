using UnrealBuildTool;

public class PCGCabinEditor : ModuleRules
{
	public PCGCabinEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "UnrealEd", "Landscape", "Foliage", "PCGCabin"
		});
		// MetaHuman Creator: scripted import/assembly of the story characters
		PrivateDependencyModuleNames.AddRange(new string[] {
			"MetaHumanCharacter", "MetaHumanCharacterEditor", "MetaHumanCharacterPalette",
			"MetaHumanSDKEditor", "MetaHumanSDKRuntime", "EditorScriptingUtilities",
			"MeshDescription", "StaticMeshDescription", "AssetRegistry", "MeshMergeUtilities"
		});
	}
}
