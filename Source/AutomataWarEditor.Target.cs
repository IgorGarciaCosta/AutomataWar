using UnrealBuildTool;
using System.Collections.Generic;

public class AutomataWarEditorTarget : TargetRules
{
    public AutomataWarEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        bForceIncludeTestsFolder = true;
        ExtraModuleNames.AddRange(new[] { "AutomataWar", "AutomataWarEditor" });
    }
}
