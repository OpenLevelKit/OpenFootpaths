using UnrealBuildTool;

public class OpenFootpaths : ModuleRules
{
    public OpenFootpaths(ReadOnlyTargetRules target) : base(target)
    {
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI", "Landscape" });
    }
}
