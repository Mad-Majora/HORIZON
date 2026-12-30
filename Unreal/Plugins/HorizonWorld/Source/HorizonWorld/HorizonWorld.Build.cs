using System.IO;
using UnrealBuildTool;

public class HorizonWorld : ModuleRules
{
	public HorizonWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		// The simulation core is plain C++20 with its own small helpers in each
		// file, so its files must be compiled one by one and without Unreal's macros.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppStandard = CppStandardVersion.Cpp20;

		string Simulation = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../../../Simulation"));
		PublicIncludePaths.Add(Path.Combine(Simulation, "include"));
		PrivateIncludePaths.Add(Path.Combine(Simulation, "src"));

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "PhysicsCore" });
	}
}
