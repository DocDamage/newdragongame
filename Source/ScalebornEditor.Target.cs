using UnrealBuildTool;

public class ScalebornEditorTarget : TargetRules
{
	public ScalebornEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Scaleborn");
	}
}
