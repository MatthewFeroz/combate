using System.IO;
using UnrealBuildTool;

public class FightClub : ModuleRules
{
    public FightClub(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        FPSemantics = FPSemanticsMode.Precise;
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ApplicationCore", "AudioMixer", "ProceduralMeshComponent", "AnimationCore", "RigLogicModule", "HairStrandsCore", "Sockets", "HTTP", "Json" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("GeometryCore");
        if (Target.Platform == UnrealTargetPlatform.Mac && !Target.bBuildEditor) PrivateDependencyModuleNames.Add("SlateCore");
        string ProjectRoot = Path.GetFullPath(Path.Combine(ModuleDirectory, "../.."));
        string Generated = Path.Combine(ProjectRoot, "Intermediate", "FightClub");
        if (!File.Exists(Path.Combine(Generated, "support_mesh.h")))
            throw new BuildException("Run python3 unreal/launch.py --prepare first to generate the fighter support data.");
        PrivateIncludePaths.Add(Generated);
        PrivateIncludePaths.Add(Path.Combine(ProjectRoot, "..", "engine"));
    }
}
