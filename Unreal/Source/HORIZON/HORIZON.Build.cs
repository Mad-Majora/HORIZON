using UnrealBuildTool;

public class HORIZON : ModuleRules
{
	public HORIZON(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "HorizonWorld" });
	}
}
