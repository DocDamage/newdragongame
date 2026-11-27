using UnrealBuildTool;

public class ScalebornTools : ModuleRules
{
	public ScalebornTools(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"UnrealEd",
			"ClothingSystemRuntimeCommon",
			"ClothingSystemRuntimeInterface",
			"ClothingSystemEditorInterface",
			"ClothingSystemEditor",
			"ChaosCloth",
		});
	}
}
