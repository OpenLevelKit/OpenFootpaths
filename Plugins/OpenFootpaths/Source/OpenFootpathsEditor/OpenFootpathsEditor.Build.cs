using UnrealBuildTool;

public class OpenFootpathsEditor : ModuleRules
{
    public OpenFootpathsEditor(ReadOnlyTargetRules target) : base(target)
    {
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "EditorSubsystem",
            "ToolsetCore", "ToolsetRegistry", "ToolsetRegistryEditor", "OpenFootpaths",
            "Slate", "SlateCore", "ToolMenus"
        });
    }
}
