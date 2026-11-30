
using System.IO;
using UnrealBuildTool;

public class MachineBuilder : ModuleRules
{
    public MachineBuilder(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "InputCore",
                "EnhancedInput"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "Json",
                "PhysicsCore",
                "ProceduralMeshComponent"
            }
        );

        // Internal module headers.
        PrivateIncludePaths.Add(ModuleDirectory);

        PrivateIncludePaths.Add(
            Path.Combine(ModuleDirectory, "Data")
        );
    }
}
