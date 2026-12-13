using UnrealBuildTool;

public class SoccerProjectExporter : ModuleRules
{
    public SoccerProjectExporter(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "AssetRegistry",
            "Slate", "SlateCore", "LevelEditor", "UnrealEd", "Json", "PhysicsCore"
        });
    }
}
