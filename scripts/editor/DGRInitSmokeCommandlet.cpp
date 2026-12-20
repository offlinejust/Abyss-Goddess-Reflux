#include "DGRInitSmokeCommandlet.h"
#include "DGRBlueprintBuilder.h"

#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "FindInBlueprintManager.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

UDGRInitSmokeCommandlet::UDGRInitSmokeCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRInitSmokeCommandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();

    const FString PackageName = TEXT("/Game/DGR_Mod/InitSpacerig");
    const FString AssetName = TEXT("InitSpacerig");

    UPackage* Package = CreatePackage(*PackageName);
    if (!Package) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: Failed to create package %s"), *PackageName);
        return 1;
    }

    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(
        AActor::StaticClass(),
        Package,
        FName(*AssetName),
        BPTYPE_Normal,
        UBlueprint::StaticClass(),
        UBlueprintGeneratedClass::StaticClass()
    );
    if (!Blueprint) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: Failed to create Blueprint %s"), *AssetName);
        return 1;
    }

    FString SmokeErr;
    UEdGraph* EventGraph = DGRBP::RequireEventGraph(Blueprint, SmokeErr);
    if (!EventGraph) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: %s"), *SmokeErr);
        return 1;
    }

    UK2Node_Event* BeginPlayNode = nullptr;
    for (UEdGraphNode* Node : EventGraph->Nodes) {
        if (UK2Node_Event* Ev = Cast<UK2Node_Event>(Node)) {
            if (Ev->EventReference.GetMemberName() == FName(TEXT("ReceiveBeginPlay"))) {
                BeginPlayNode = Ev;
                break;
            }
        }
    }

    if (!BeginPlayNode) {
        BeginPlayNode = NewObject<UK2Node_Event>(EventGraph);
        BeginPlayNode->EventReference.SetExternalMember(FName(TEXT("ReceiveBeginPlay")), AActor::StaticClass());
        BeginPlayNode->bOverrideFunction = true;
        EventGraph->AddNode(BeginPlayNode, false, false);
        BeginPlayNode->CreateNewGuid();
        BeginPlayNode->PostPlacedNewNode();
        BeginPlayNode->AllocateDefaultPins();
        BeginPlayNode->NodePosX = 0;
        BeginPlayNode->NodePosY = 0;
    } else {
        BeginPlayNode->SetEnabledState(ENodeEnabledState::Enabled, false);
    }

    UFunction* PrintStringFunc = UKismetSystemLibrary::StaticClass()->FindFunctionByName(FName(TEXT("PrintString")));
    if (!PrintStringFunc) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: UKismetSystemLibrary::PrintString not found"));
        return 1;
    }

    UK2Node_CallFunction* PrintNode = NewObject<UK2Node_CallFunction>(EventGraph);
    PrintNode->SetFromFunction(PrintStringFunc);
    EventGraph->AddNode(PrintNode, false, false);
    PrintNode->CreateNewGuid();
    PrintNode->PostPlacedNewNode();
    PrintNode->AllocateDefaultPins();
    PrintNode->NodePosX = 320;
    PrintNode->NodePosY = 0;

    if (UEdGraphPin* InStringPin = PrintNode->FindPin(TEXT("InString"))) {
        InStringPin->DefaultValue = TEXT("[DGR_MOD] InitSpacerig_C spawned in SpaceRig!");
    }
    if (UEdGraphPin* PrintToScreenPin = PrintNode->FindPin(TEXT("bPrintToScreen"))) {
        PrintToScreenPin->DefaultValue = TEXT("true");
    }
    if (UEdGraphPin* PrintToLogPin = PrintNode->FindPin(TEXT("bPrintToLog"))) {
        PrintToLogPin->DefaultValue = TEXT("true");
    }
    if (UEdGraphPin* DurationPin = PrintNode->FindPin(TEXT("Duration"))) {
        DurationPin->DefaultValue = TEXT("8.0");
    }

    const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();
    if (!Schema->TryCreateConnection(BeginPlayNode->FindPin(UEdGraphSchema_K2::PN_Then), PrintNode->FindPin(UEdGraphSchema_K2::PN_Execute))) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: Failed to wire ReceiveBeginPlay -> PrintString"));
        return 1;
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

    FCompilerResultsLog Results;
    FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Results);
    if (Results.NumErrors != 0 || Blueprint->Status != BS_UpToDate) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: Compilation failed errors=%d warnings=%d status=%d"),
            Results.NumErrors, Results.NumWarnings, static_cast<int32>(Blueprint->Status));
        return 1;
    }

    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Package, Blueprint, RF_Public | RF_Standalone, *Filename, GError,
            nullptr, false, true, SAVE_NoError)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: SavePackage failed for %s"), *Filename);
        return 1;
    }

    UE_LOG(LogTemp, Display, TEXT("DGR_INIT_SMOKE_PASS: saved=%s class=%s errors=%d warnings=%d"),
        *Filename, *Blueprint->GeneratedClass->GetPathName(), Results.NumErrors, Results.NumWarnings);
    return 0;
}
