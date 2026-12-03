using UnrealBuildTool;

public class Scaleborn : ModuleRules
{
	public Scaleborn(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Niagara" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AnimationCore", "AnimGraphRuntime", "ChaosCloth", "ClothingSystemRuntimeCommon", "ClothingSystemRuntimeInterface", "GameplayTags", "Json", "Landscape", "UMG", "Slate", "SlateCore",
			"AdvancedInteractionSystem", "AdvancedInventorySystem", "CometforgeNPC", "DynamicRope", "RadialWeaponWheel",
			"SolidCompassSystem", "VolumetricSuperStormRuntime", "CustomizableObject", "PhysicsCore" });

		bool bFootstepKitAvailable = Target.Platform == UnrealTargetPlatform.Win64;
		PrivateDefinitions.Add("WITH_SCALEBORN_FOOTSTEP_LITE=" + (bFootstepKitAvailable ? "1" : "0"));
		if (bFootstepKitAvailable)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "FootstepKitLite", "ScalebornFootstepBridge" });
			if (Target.Configuration == UnrealTargetConfiguration.Development)
			{
				PrivateDependencyModuleNames.AddRange(new string[] { "GeometryCore", "GeometryFramework" });
				PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI" });
			}
		}
	}
}
