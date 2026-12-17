using UnrealBuildTool;

public class TrailLabEditorTarget : TargetRules
{
    public TrailLabEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TrailLab");
    }
}
