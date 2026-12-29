using UnrealBuildTool;

public class HORIZONEditorTarget : TargetRules
{
	public HORIZONEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("HORIZON");
	}
}
