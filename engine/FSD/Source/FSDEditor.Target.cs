// Build the editor authoring module in the stock script namespace.
using UnrealBuildTool;

public class FSDEditorTarget : TargetRules
{
    // Only the cooked Blueprint runs in the game.
    public FSDEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V2;
        ExtraModuleNames.Add("FSD");
    }
}
