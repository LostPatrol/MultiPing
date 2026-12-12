// Build the self-contained mission observer and world-space ping indicators.
#include "MultiPingAuthor.h"
#include "StockPingTypes.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetRegistryState.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/TextBlock.h"
#include "Brushes/SlateColorBrush.h"
#include "EdGraphSchema_K2.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "KismetCompiler.h"
#include "Misc/PackageName.h"
#include "WidgetBlueprint.h"
#include "Fonts/SlateFontInfo.h"
#include <initializer_list>

#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// Native mission initializer used by MINT.
constexpr TCHAR InitPath[] = TEXT("/Game/MultiPing/InitCave");
// Each observed point owns one local widget.
constexpr TCHAR ViewPath[] = TEXT("/Game/MultiPing/WBP_Ping");

#include "PingGraph.inl"

// Register an editor asset before handing the project to Cook.
void Save(UObject* Asset, const TCHAR* Path)
{
    FAssetRegistryModule::AssetCreated(Asset);
    auto Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    checkf(UPackage::SavePackage(Asset->GetOutermost(), Asset, RF_Public | RF_Standalone, *Filename),
           TEXT("Could not save %s"), Path);
}

// Declare only fields needed by the running Blueprint.
void Member(UBlueprint* BP, const TCHAR* Name, FEdGraphPinType Type, const TCHAR* Default = TEXT(""))
{
    check(FBlueprintEditorUtils::AddMemberVariable(BP, Name, Type, Default));
}

// Keep the actual point attached to a moving actor, including rotation.
Pin* RelativePoint(FPingGraph& G, Pin* Actor, Pin* Point, bool ToWorld)
{
    auto* Transform = G.Value(AActor::StaticClass(), TEXT("GetTransform"), {}, Actor);
    return G.Value(Math::StaticClass(), ToWorld ? TEXT("TransformLocation") : TEXT("InverseTransformLocation"),
                   {{TEXT("T"), Transform}, {TEXT("Location"), Point}});
}

// Resolve the viewing player on this process.
Pin* Viewer(FPingGraph& G)
{
    return G.Value(Gameplay::StaticClass(), TEXT("GetPlayerController"), {{TEXT("PlayerIndex"), TEXT("0")}});
}

#include "PingSpheres.inl"
#include "PingView.inl"
#include "PingHistory.inl"

// Retain only the two authored packages in the cooked registry.
bool Registry(const FString& Input, const FString& Output)
{
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Input));
    FAssetRegistryState Data;
    if (!Reader || !Data.Load(*Reader)) return false;
    TSet<FName> Packages{FName(InitPath), FName(ViewPath)};
    FAssetRegistrySerializationOptions Options;
    Options.bSerializeAssetRegistry = true;
    Options.bSerializePackageData = true;
    Data.PruneAssetData(Packages, {}, Options);
    for (auto Path : Packages)
        if (!Data.GetAssetsByPackageName(Path).Num()) return false;
    TUniquePtr<FArchive> Writer(IFileManager::Get().CreateFileWriter(*Output));
    return Writer && Data.Save(*Writer, Options);
}
}

// Generate gameplay assets or prune the cooker registry for the selected package.
int32 UMultiPingAuthorCommandlet::Main(const FString& Params)
{
    FString Input, Output, Variant;
    if (FParse::Value(*Params, TEXT("RegistryInput="), Input) &&
        FParse::Value(*Params, TEXT("RegistryOutput="), Output))
        return Registry(Input, Output) ? 0 : 1;
    int32 Capacity = 3;
    int32 Lifetime = 20;
    FParse::Value(*Params, TEXT("Capacity="), Capacity);
    FParse::Value(*Params, TEXT("Lifetime="), Lifetime);
    FParse::Value(*Params, TEXT("Variant="), Variant);
    MakeHistory(MakeView(), Capacity, Lifetime, Variant == TEXT("Host"));
    UE_LOG(LogTemp, Display, TEXT("MULTIPING_GENERATED %s %d points, %d s"), *Variant, Capacity, Lifetime);
    return 0;
}
