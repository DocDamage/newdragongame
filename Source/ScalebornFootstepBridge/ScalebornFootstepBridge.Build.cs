using UnrealBuildTool;

public class ScalebornFootstepBridge : ModuleRules
{
	public ScalebornFootstepBridge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Engine", "FootstepKitLite" });
	}
}
