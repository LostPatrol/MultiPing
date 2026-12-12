// Link the editor modules used to author the local ping history and badges.
using UnrealBuildTool;

public class FSD : ModuleRules
{
    // Build only the authoring commandlet and its reflected declarations.
    public FSD(ReadOnlyTargetRules target) : base(target)
    {
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph", "KismetCompiler",
            "AssetRegistry", "UMG", "UMGEditor", "Slate", "SlateCore", "InputCore"
        });
    }
}
