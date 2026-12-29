using UnrealBuildTool;

public class HORIZONTarget : TargetRules
{
	public HORIZONTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("HORIZON");
	}
}
