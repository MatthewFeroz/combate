using System.IO;
using UnrealBuildTool;

public class Combate : ModuleRules
{
    public Combate(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        FPSemantics = FPSemanticsMode.Precise;
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ApplicationCore", "AudioMixer", "ProceduralMeshComponent", "AnimationCore", "RigLogicModule", "HairStrandsCore" });
        string ProjectRoot = Path.GetFullPath(Path.Combine(ModuleDirectory, "../.."));
        PrivateIncludePaths.Add(Path.Combine(ProjectRoot, "..", "engine"));
    }
}
