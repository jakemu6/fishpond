// Editor-only module: AnimGraph editor nodes for the Fishpond runtime animation nodes.

using UnrealBuildTool;

public class FishpondEditor : ModuleRules
{
	public FishpondEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Fishpond" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AnimGraph", "AnimGraphRuntime", "BlueprintGraph", "UnrealEd" });
	}
}
