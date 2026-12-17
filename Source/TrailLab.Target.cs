using UnrealBuildTool;

public class TrailLabTarget : TargetRules
{
    public TrailLabTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TrailLab");
        if (target.Platform == UnrealTargetPlatform.Win64)
        {
            WindowsPlatform.PdbAlternatePath = "%_PDB%";
        }
    }
}
