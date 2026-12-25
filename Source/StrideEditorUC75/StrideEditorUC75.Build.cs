using UnrealBuildTool;

public class StrideEditorUC75 : ModuleRules
{
    public StrideEditorUC75(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "..", "ThirdPersonCpp"));
        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "AnimGraph", "BlueprintGraph", "ThirdPersonCpp"
        });
        PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "KismetCompiler" });
    }
}
