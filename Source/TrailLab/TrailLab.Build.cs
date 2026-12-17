using UnrealBuildTool;

public class TrailLab : ModuleRules
{
    public TrailLab(ReadOnlyTargetRules target) : base(target)
    {
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "OpenFootpaths" });
    }
}
