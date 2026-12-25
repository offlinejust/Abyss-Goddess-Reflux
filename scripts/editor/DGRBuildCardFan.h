#pragma once

#include "DGRBlueprintBuilder.h"

#include "AssetRegistryModule.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FirstPersonStaticMeshComponent.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace DGRCardFan {

// Exact UE4 bone-local transform of CardFanRoot inside Dwarf_ArmLHand (verified 1e-5 against
// work/left-card-prerender/left-hand-cards.blend + 1P_Dwarf_Rig_Skeleton & 3P_Dwarf_Rig_Skeleton):
//   In CardFanRoot local space (/Engine/BasicShapes/Plane UV orientation):
//     +X = viewer's RIGHT (+U, left -> right of card)
//     +Y = viewer's DOWN  (+V, top -> bottom of card)
//     +Z = FRONT normal   (towards viewer/camera)
inline const TCHAR* HandBoneNameStr() { return TEXT("Dwarf_ArmLHand"); }
inline const TCHAR* FanRootRelLocStr() { return TEXT("16.4976,5.3237,-0.9073"); }
inline const TCHAR* FanRootRelRotStr() { return TEXT("-63.6276,96.9556,18.8357"); }

// Unlit Masked two-sided card mesh material with REAL depth test (bDisableDepthTest = false)
// so 1P thumb physically occludes the lower front of the fan and the 4 fingers sit behind the cards,
// and 3P spectators see the exact 3D fan inside the seated dwarf's left hand.
inline UMaterialInterface* BuildCardMeshMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_CardMesh");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_CardMesh"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("M_DGR_CardMesh"))) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_CardMesh"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_CardMesh"); return nullptr; }
    Mat->BlendMode = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;
    Mat->bDisableDepthTest = false;
    Mat->OpacityMaskClipValue = 0.35f;

    auto* CardTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    CardTex->ParameterName = FName(TEXT("CardTex"));
    CardTex->SamplerType = SAMPLERTYPE_Color;
    if (UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"))) {
        CardTex->Texture = DefTex;
    }
    Mat->Expressions.Add(CardTex);

    auto* TintParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
    TintParam->ParameterName = FName(TEXT("TintColor"));
    TintParam->DefaultValue = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);
    Mat->Expressions.Add(TintParam);

    auto* MulCol = NewObject<UMaterialExpressionMultiply>(Mat);
    MulCol->A.Connect(0, CardTex);
    MulCol->B.Connect(0, TintParam);
    Mat->Expressions.Add(MulCol);

    Mat->EmissiveColor.Connect(0, MulCol);
    Mat->OpacityMask.Connect(4, CardTex);

    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_CardMesh");
        return nullptr;
    }
    return Mat;
}

// Adds 1P (UFirstPersonStaticMeshComponent, EnabledFPFOV=true, bOnlyOwnerSee=true) and
// 3P (UStaticMeshComponent, bOwnerNoSee=true) left-hand card fan SCS components + variables
// onto ITM_DGR_ShotGlass_Item.
inline bool AddHandCardFanSCS(UBlueprint* BP, USCS_Node* RootNode, FString& OutErr) {
    UStaticMesh* PlaneSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    if (!PlaneSM) return false;
    UMaterialInterface* CardMat = BuildCardMeshMaterial(OutErr);
    if (!CardMat) return false;

    USCS_Node* FPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("FPCardFanRoot"), RootNode);
    USCS_Node* TPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("TPCardFanRoot"), RootNode);

    for (int32 i = 0; i < 10; ++i) {
        USCS_Node* FPNode = DGRBP::AddSCSComponent(
            BP, UFirstPersonStaticMeshComponent::StaticClass(),
            *FString::Printf(TEXT("FPCard%d"), i), FPRootNode);
        if (UFirstPersonStaticMeshComponent* FP = Cast<UFirstPersonStaticMeshComponent>(FPNode->ComponentTemplate)) {
            if (FBoolProperty* PFP = FindFProperty<FBoolProperty>(UFirstPersonStaticMeshComponent::StaticClass(), TEXT("EnabledFPFOV"))) {
                PFP->SetPropertyValue_InContainer(FP, true);
            }
            FP->SetStaticMesh(PlaneSM);
            FP->SetMaterial(0, CardMat);
            FP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            FP->SetGenerateOverlapEvents(false);
            FP->SetSimulatePhysics(false);
            FP->SetCastShadow(false);
            FP->bCastDynamicShadow = false;
            FP->SetOnlyOwnerSee(true);
            FP->SetOwnerNoSee(false);
            FP->SetRelativeScale3D(FVector(0.0692f, 0.1230f, 1.0f));
            FP->SetVisibility(false, true);
        }

        USCS_Node* TPNode = DGRBP::AddSCSComponent(
            BP, UStaticMeshComponent::StaticClass(),
            *FString::Printf(TEXT("TPCard%d"), i), TPRootNode);
        if (UStaticMeshComponent* TP = Cast<UStaticMeshComponent>(TPNode->ComponentTemplate)) {
            TP->SetStaticMesh(PlaneSM);
            TP->SetMaterial(0, CardMat);
            TP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            TP->SetGenerateOverlapEvents(false);
            TP->SetSimulatePhysics(false);
            TP->SetCastShadow(false);
            TP->bCastDynamicShadow = false;
            TP->SetOnlyOwnerSee(false);
            TP->SetOwnerNoSee(true);
            TP->SetRelativeScale3D(FVector(0.0692f, 0.1230f, 1.0f));
            TP->SetVisibility(false, true);
        }
    }

    DGRBP::AddVariable(BP, TEXT("CardBoneNameL"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), HandBoneNameStr());
    DGRBP::AddVariable(BP, TEXT("FanHandCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("FanBattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("FanHasSeated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LocalHoveredCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("LocalSelectedCardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("DiscardMarkedMask"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("CardFanRevealAlpha"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("bCardFanForceHidden"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("CardLaunchIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"));
    DGRBP::AddVariable(BP, TEXT("CardLaunchTimer"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("FanCardCanUse"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("FanCardSealed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("FanCanAffordCardCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    for (int32 i = 0; i < 10; ++i) {
        DGRBP::AddVariable(BP, *FString::Printf(TEXT("CardPopAlpha%d"), i), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddVariable(BP, *FString::Printf(TEXT("FPCardMID%d"), i), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
        DGRBP::AddVariable(BP, *FString::Printf(TEXT("TPCardMID%d"), i), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
    }
    return true;
}

// Wires attachment of FPCardFanRoot & TPCardFanRoot to Dwarf_ArmLHand (true branch) and detach/hide (false branch)
// inside ITM_DGR_ShotGlass_Item::SyncAttachmentAndVisibility.
inline void WireHandCardFanAttach(UEdGraph* G,
                                  UEdGraphPin* FPMeshPin, UEdGraphPin* TPMeshPin, UEdGraphPin* RootPin,
                                  UEdGraphNode*& CurTrue, UEdGraphNode*& CurFalse, int32 BaseX) {
    UK2Node_VariableGet* GetFPR = DGRBP::AddVarGet(G, TEXT("FPCardFanRoot"), BaseX, -180);
    UK2Node_VariableGet* GetTPR = DGRBP::AddVarGet(G, TEXT("TPCardFanRoot"), BaseX, -120);
    UK2Node_VariableGet* GetBone = DGRBP::AddVarGet(G, TEXT("CardBoneNameL"), BaseX, -60);

    auto WireAtt = [&](UEdGraphPin* CompPin, UEdGraphPin* ParentPin, UEdGraphPin* SockPin, int32 AX, int32 AY, UEdGraphNode* Prev) -> UEdGraphNode* {
        UK2Node_CallFunction* Att = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), AX, AY);
        DGRBP::Connect(CompPin, Att->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ParentPin, Att->FindPin(TEXT("Parent")));
        if (SockPin) DGRBP::Connect(SockPin, Att->FindPin(TEXT("SocketName")));
        Att->FindPin(TEXT("LocationRule"))->DefaultValue = TEXT("SnapToTarget");
        Att->FindPin(TEXT("RotationRule"))->DefaultValue = TEXT("SnapToTarget");
        Att->FindPin(TEXT("ScaleRule"))->DefaultValue = TEXT("SnapToTarget");
        Att->FindPin(TEXT("bWeldSimulatedBodies"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Prev, Att);
        return Att;
    };
    auto WireFanXform = [&](UEdGraphPin* CompPin, int32 AX, UEdGraphNode* Prev) -> UEdGraphNode* {
        UK2Node_CallFunction* XF = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), AX, -60);
        DGRBP::Connect(CompPin, XF->FindPin(UEdGraphSchema_K2::PN_Self));
        XF->FindPin(TEXT("NewLocation"))->DefaultValue = FanRootRelLocStr();
        XF->FindPin(TEXT("NewRotation"))->DefaultValue = FanRootRelRotStr();
        XF->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        XF->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(Prev, XF);
        return XF;
    };

    CurTrue = WireAtt(GetFPR->FindPin(TEXT("FPCardFanRoot")), FPMeshPin, GetBone->FindPin(TEXT("CardBoneNameL")), BaseX + 240, -60, CurTrue);
    CurTrue = WireAtt(GetTPR->FindPin(TEXT("TPCardFanRoot")), TPMeshPin, GetBone->FindPin(TEXT("CardBoneNameL")), BaseX + 540, -60, CurTrue);
    CurTrue = WireFanXform(GetFPR->FindPin(TEXT("FPCardFanRoot")), BaseX + 840, CurTrue);
    CurTrue = WireFanXform(GetTPR->FindPin(TEXT("TPCardFanRoot")), BaseX + 1140, CurTrue);

    // False branch: detach back to Root, hide all cards & reset reveal alpha
    CurFalse = WireAtt(GetFPR->FindPin(TEXT("FPCardFanRoot")), RootPin, nullptr, BaseX + 240, 420, CurFalse);
    CurFalse = WireAtt(GetTPR->FindPin(TEXT("TPCardFanRoot")), RootPin, nullptr, BaseX + 540, 420, CurFalse);
    for (const TCHAR* RN : { TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
        UK2Node_CallFunction* HV = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), BaseX + 840, 420);
        DGRBP::Connect(DGRBP::AddVarGet(G, RN, BaseX + 760, 500)->FindPin(RN), HV->FindPin(UEdGraphSchema_K2::PN_Self));
        HV->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
        HV->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CurFalse, HV);
        CurFalse = HV;
    }
    UK2Node_VariableSet* RstA = DGRBP::AddVarSet(G, TEXT("CardFanRevealAlpha"), BaseX + 1140, 420);
    RstA->FindPin(TEXT("CardFanRevealAlpha"))->DefaultValue = TEXT("0.0");
    DGRBP::Exec(CurFalse, RstA);
    CurFalse = RstA;
}

// Adds RefreshHandCards, UpdateCardFanVisuals, SetCardDiscardMask, TriggerCardLaunch, SetCardFanForceHidden
// functions onto ITM_DGR_ShotGlass_Item.
inline bool AddHandCardFanFunctions(UBlueprint* BP, UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("AddHandCardFanFunctions: null LocBP");
        return false;
    }
    UClass* LocCls = LocBP->GeneratedClass;

    // 1. SetCardDiscardMask(Mask: int32)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetCardDiscardMask"), Entry);
        UEdGraphPin* PMask = Entry->CreateUserDefinedPin(TEXT("Mask"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_VariableSet* SetM = DGRBP::AddVarSet(G, TEXT("DiscardMarkedMask"), 220, 0);
        DGRBP::Connect(PMask, SetM->FindPin(TEXT("DiscardMarkedMask")));
        DGRBP::Exec(Entry, SetM);
    }

    // 2. TriggerCardLaunch(CardIdx: int32)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TriggerCardLaunch"), Entry);
        UEdGraphPin* PIdx = Entry->CreateUserDefinedPin(TEXT("CardIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_VariableSet* SetI = DGRBP::AddVarSet(G, TEXT("CardLaunchIdx"), 220, 0);
        DGRBP::Connect(PIdx, SetI->FindPin(TEXT("CardLaunchIdx")));
        UK2Node_VariableSet* SetT = DGRBP::AddVarSet(G, TEXT("CardLaunchTimer"), 460, 0);
        SetT->FindPin(TEXT("CardLaunchTimer"))->DefaultValue = TEXT("0.28");
        DGRBP::Exec(Entry, SetI);
        DGRBP::Exec(SetI, SetT);
    }

    // 3. SetCardFanForceHidden(bHidden: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetCardFanForceHidden"), Entry);
        UEdGraphPin* PHid = Entry->CreateUserDefinedPin(TEXT("bHidden"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UK2Node_VariableSet* SetFH = DGRBP::AddVarSet(G, TEXT("bCardFanForceHidden"), 220, 0);
        DGRBP::Connect(PHid, SetFH->FindPin(TEXT("bCardFanForceHidden")));
        DGRBP::Exec(Entry, SetFH);
    }

    // 4. RefreshHandCards(Cards: TArray<int32>, Ranks: TArray<int32>, BattlePhase: int32, bHasSeated: bool)
    //    Called from BP_DGR_GameManager::OnRep_RepDiegeticScreenRevision on ALL clients (host, seated, 3P spectators!)
    //    AND from W_DGR_PlayerHUD::RefreshFromBattleState.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("RefreshHandCards"), Entry);
        UEdGraphPin* PCards = Entry->CreateUserDefinedPin(TEXT("Cards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PRanks = Entry->CreateUserDefinedPin(TEXT("Ranks"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PPhase = Entry->CreateUserDefinedPin(TEXT("BattlePhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSeat  = Entry->CreateUserDefinedPin(TEXT("bHasSeated"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_CallArrayFunction* LenC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 180, 140);
        DGRBP::Connect(PCards, LenC->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* LenR = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 180, 200);
        DGRBP::Connect(PRanks, LenR->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* MinCR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 340, 160);
        DGRBP::Connect(LenC->GetReturnValuePin(), MinCR->FindPin(TEXT("A")));
        DGRBP::Connect(LenR->GetReturnValuePin(), MinCR->FindPin(TEXT("B")));
        UK2Node_CallFunction* Clp10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 480, 160);
        DGRBP::Connect(MinCR->GetReturnValuePin(), Clp10->FindPin(TEXT("A")));
        Clp10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");

        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("FanHandCount"), 240, 0);
        DGRBP::Connect(Clp10->GetReturnValuePin(), SetCnt->FindPin(TEXT("FanHandCount")));
        UK2Node_VariableSet* SetPh = DGRBP::AddVarSet(G, TEXT("FanBattlePhase"), 440, 0);
        DGRBP::Connect(PPhase, SetPh->FindPin(TEXT("FanBattlePhase")));
        UK2Node_VariableSet* SetSt = DGRBP::AddVarSet(G, TEXT("FanHasSeated"), 640, 0);
        DGRBP::Connect(PSeat, SetSt->FindPin(TEXT("FanHasSeated")));
        DGRBP::Exec(Entry, SetCnt);
        DGRBP::Exec(SetCnt, SetPh);
        DGRBP::Exec(SetPh, SetSt);

        UEdGraphNode* Prev = SetSt;
        FName PPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CY = 360 + i * 380;
            const FString FPN = FString::Printf(TEXT("FPCard%d"), i);
            const FString TPN = FString::Printf(TEXT("TPCard%d"), i);
            const FString FPMN = FString::Printf(TEXT("FPCardMID%d"), i);
            const FString TPMN = FString::Printf(TEXT("TPCardMID%d"), i);

            UK2Node_CallFunction* Less = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 180, CY + 120);
            Less->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(Clp10->GetReturnValuePin(), Less->FindPin(TEXT("B")));
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, 360, CY);
            DGRBP::Exec(Prev, Br, PPin);
            DGRBP::Connect(Less->GetReturnValuePin(), Br->GetConditionPin());

            // Else: hide both FP & TP card meshes immediately
            UK2Node_CallFunction* HideFP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 580, CY + 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, *FPN, 440, CY + 200)->FindPin(*FPN), HideFP->FindPin(UEdGraphSchema_K2::PN_Self));
            HideFP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
            UK2Node_CallFunction* HideTP = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 840, CY + 140);
            DGRBP::Connect(DGRBP::AddVarGet(G, *TPN, 700, CY + 200)->FindPin(*TPN), HideTP->FindPin(UEdGraphSchema_K2::PN_Self));
            HideTP->FindPin(TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Br, HideFP, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(HideFP, HideTP);

            // True: look up IconPath via BPFL_DGR_Localization::GetSkillCardDisplayInfo(Cards[i], Ranks[i], "")
            UK2Node_CallArrayFunction* GC = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 560, CY - 120);
            DGRBP::Connect(PCards, GC->FindPin(TEXT("TargetArray"))); GC->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallArrayFunction* GR = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 560, CY - 50);
            DGRBP::Connect(PRanks, GR->FindPin(TEXT("TargetArray"))); GR->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallFunction* Info = DGRBP::AddCall(G, LocCls, TEXT("GetSkillCardDisplayInfo"), 760, CY - 60);
            DGRBP::Connect(GC->FindPin(TEXT("Item")), Info->FindPin(TEXT("SkillID")));
            DGRBP::Connect(GR->FindPin(TEXT("Item")), Info->FindPin(TEXT("Rank")));
            Info->FindPin(TEXT("CultureOverride"))->DefaultValue = TEXT("");
            DGRBP::Exec(Br, Info, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* MkSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 1020, CY + 60);
            DGRBP::Connect(Info->FindPin(TEXT("IconPath")), MkSoft->FindPin(TEXT("PathString")));
            UK2Node_CallFunction* ToRef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 1220, CY + 60);
            DGRBP::Connect(MkSoft->GetReturnValuePin(), ToRef->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* LoadT = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 1440, CY - 60);
            DGRBP::Connect(ToRef->GetReturnValuePin(), LoadT->FindPin(TEXT("Asset")));
            DGRBP::Exec(Info, LoadT);
            UK2Node_DynamicCast* CastT = DGRBP::AddCast(G, UTexture2D::StaticClass(), 1700, CY - 60);
            DGRBP::Connect(LoadT->GetReturnValuePin(), CastT->GetCastSourcePin());
            DGRBP::Exec(LoadT, CastT);

            // Ensure MID exists on FP & TP and bind CardTex
            auto WireApplyTex = [&](const FString& CompN, const FString& MidN, int32 MX, UEdGraphNode* InP) -> UEdGraphNode* {
                UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, *MidN, MX, CY + 80);
                UK2Node_CallFunction* ValM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), MX + 140, CY + 80);
                DGRBP::Connect(GetM->FindPin(*MidN), ValM->FindPin(TEXT("Object")));
                UK2Node_IfThenElse* BrM = DGRBP::AddBranch(G, MX + 160, CY - 60);
                DGRBP::Exec(InP, BrM);
                DGRBP::Connect(ValM->GetReturnValuePin(), BrM->GetConditionPin());

                UK2Node_CallFunction* CreateM = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), MX + 360, CY + 40);
                DGRBP::Connect(DGRBP::AddVarGet(G, *CompN, MX + 240, CY + 140)->FindPin(*CompN), CreateM->FindPin(UEdGraphSchema_K2::PN_Self));
                CreateM->FindPin(TEXT("ElementIndex"))->DefaultValue = TEXT("0");
                UK2Node_VariableSet* StoreM = DGRBP::AddVarSet(G, *MidN, MX + 640, CY + 40);
                DGRBP::Connect(CreateM->GetReturnValuePin(), StoreM->FindPin(*MidN));
                DGRBP::Exec(BrM, CreateM, UEdGraphSchema_K2::PN_Else);
                DGRBP::Exec(CreateM, StoreM);

                UK2Node_CallFunction* SetTex = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), MX + 880, CY - 60);
                DGRBP::Connect(DGRBP::AddVarGet(G, *MidN, MX + 760, CY - 140)->FindPin(*MidN), SetTex->FindPin(UEdGraphSchema_K2::PN_Self));
                SetTex->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("CardTex");
                DGRBP::Connect(CastT->GetCastResultPin(), SetTex->FindPin(TEXT("Value")));
                DGRBP::Exec(BrM, SetTex, UEdGraphSchema_K2::PN_Then);
                DGRBP::Exec(StoreM, SetTex);
                return SetTex;
            };

            UEdGraphNode* AftFP = WireApplyTex(FPN, FPMN, 1940, CastT);
            UEdGraphNode* AftTP = WireApplyTex(TPN, TPMN, 3080, AftFP);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, 4240, CY);
            DGRBP::Exec(AftTP, Merge);
            DGRBP::Exec(CastT, Merge, UEdGraphSchema_K2::PN_CastFailed);
            DGRBP::Exec(HideTP, Merge);
            Prev = Merge;
            PPin = TEXT("then_0");
        }
    }

    // 5. UpdateCardFanHighlights(CanUse, Sealed, bCanAffordCost, HoveredIdx, SelectedIdx)
    //    Updates local hover/select/usability state and tints FPCardMID0..9 (dimmed when unusable/unaffordable, warm glow when hovered/selected, crimson when discard-marked).
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UpdateCardFanHighlights"), Entry);
        UEdGraphPin* PCanU   = Entry->CreateUserDefinedPin(TEXT("CanUse"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PSeal   = Entry->CreateUserDefinedPin(TEXT("Sealed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean, nullptr, EPinContainerType::Array), EGPD_Output);
        UEdGraphPin* PCanAff = Entry->CreateUserDefinedPin(TEXT("bCanAffordCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* PHov    = Entry->CreateUserDefinedPin(TEXT("HoveredIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PSel    = Entry->CreateUserDefinedPin(TEXT("SelectedIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableSet* SetCU = DGRBP::AddVarSet(G, TEXT("FanCardCanUse"), 200, 0);
        DGRBP::Connect(PCanU, SetCU->FindPin(TEXT("FanCardCanUse")));
        UK2Node_VariableSet* SetSd = DGRBP::AddVarSet(G, TEXT("FanCardSealed"), 420, 0);
        DGRBP::Connect(PSeal, SetSd->FindPin(TEXT("FanCardSealed")));
        UK2Node_VariableSet* SetAf = DGRBP::AddVarSet(G, TEXT("FanCanAffordCardCost"), 640, 0);
        DGRBP::Connect(PCanAff, SetAf->FindPin(TEXT("FanCanAffordCardCost")));
        UK2Node_VariableSet* SetH  = DGRBP::AddVarSet(G, TEXT("LocalHoveredCardIdx"), 860, 0);
        DGRBP::Connect(PHov, SetH->FindPin(TEXT("LocalHoveredCardIdx")));
        UK2Node_VariableSet* SetS  = DGRBP::AddVarSet(G, TEXT("LocalSelectedCardIdx"), 1080, 0);
        DGRBP::Connect(PSel, SetS->FindPin(TEXT("LocalSelectedCardIdx")));
        DGRBP::Exec(Entry, SetCU); DGRBP::Exec(SetCU, SetSd); DGRBP::Exec(SetSd, SetAf);
        DGRBP::Exec(SetAf, SetH);  DGRBP::Exec(SetH, SetS);

        // Apply TintColor to FPCardMID0..9
        UEdGraphNode* Prev = SetS;
        FName PPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 10; ++i) {
            const int32 CX = 1320 + i * 760;
            const FString FPMN = FString::Printf(TEXT("FPCardMID%d"), i);
            UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, *FPMN, CX, 140);
            UK2Node_CallFunction* ValM = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), CX + 140, 140);
            DGRBP::Connect(GetM->FindPin(*FPMN), ValM->FindPin(TEXT("Object")));
            UK2Node_CallFunction* InH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, 200);
            InH->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("FanHandCount"), CX - 120, 200)->FindPin(TEXT("FanHandCount")), InH->FindPin(TEXT("B")));
            UK2Node_CallFunction* Ok = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 260, 160);
            DGRBP::Connect(ValM->GetReturnValuePin(), Ok->FindPin(TEXT("A")));
            DGRBP::Connect(InH->GetReturnValuePin(), Ok->FindPin(TEXT("B")));
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, CX + 340, 0);
            DGRBP::Exec(Prev, Br, PPin);
            DGRBP::Connect(Ok->GetReturnValuePin(), Br->GetConditionPin());

            // Check usability: i < len(CanUse) && CanUse[i] && !(i < len(Sealed) && Sealed[i]) && bCanAffordCost
            UK2Node_CallArrayFunction* LenCU = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CX + 160, 300);
            DGRBP::Connect(PCanU, LenCU->FindPin(TEXT("TargetArray")));
            UK2Node_CallFunction* HasCU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX + 280, 300);
            HasCU->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(LenCU->GetReturnValuePin(), HasCU->FindPin(TEXT("B")));
            UK2Node_CallArrayFunction* GetCU = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CX + 280, 360);
            DGRBP::Connect(PCanU, GetCU->FindPin(TEXT("TargetArray"))); GetCU->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);

            UK2Node_CallArrayFunction* LenSd = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CX + 160, 440);
            DGRBP::Connect(PSeal, LenSd->FindPin(TEXT("TargetArray")));
            UK2Node_CallFunction* HasSd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX + 280, 440);
            HasSd->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
            DGRBP::Connect(LenSd->GetReturnValuePin(), HasSd->FindPin(TEXT("B")));
            UK2Node_CallArrayFunction* GetSd = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CX + 280, 500);
            DGRBP::Connect(PSeal, GetSd->FindPin(TEXT("TargetArray"))); GetSd->FindPin(TEXT("Index"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* IsSd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 400, 460);
            DGRBP::Connect(HasSd->GetReturnValuePin(), IsSd->FindPin(TEXT("A")));
            DGRBP::Connect(GetSd->FindPin(TEXT("Item")), IsSd->FindPin(TEXT("B")));
            UK2Node_CallFunction* NotSd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), CX + 500, 460);
            DGRBP::Connect(IsSd->GetReturnValuePin(), NotSd->FindPin(TEXT("A")));

            UK2Node_CallFunction* OkCU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 400, 340);
            DGRBP::Connect(HasCU->GetReturnValuePin(), OkCU->FindPin(TEXT("A")));
            DGRBP::Connect(GetCU->FindPin(TEXT("Item")), OkCU->FindPin(TEXT("B")));
            UK2Node_CallFunction* En1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 520, 360);
            DGRBP::Connect(OkCU->GetReturnValuePin(), En1->FindPin(TEXT("A")));
            DGRBP::Connect(NotSd->GetReturnValuePin(), En1->FindPin(TEXT("B")));
            UK2Node_CallFunction* EnAll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), CX + 620, 360);
            DGRBP::Connect(En1->GetReturnValuePin(), EnAll->FindPin(TEXT("A")));
            DGRBP::Connect(PCanAff, EnAll->FindPin(TEXT("B")));

            UK2Node_CallFunction* IsH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX + 360, 580);
            DGRBP::Connect(PHov, IsH->FindPin(TEXT("A"))); IsH->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* IsS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX + 360, 640);
            DGRBP::Connect(PSel, IsS->FindPin(TEXT("A"))); IsS->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
            UK2Node_CallFunction* MBit = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), CX + 360, 700);
            DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("DiscardMarkedMask"), CX + 220, 700)->FindPin(TEXT("DiscardMarkedMask")), MBit->FindPin(TEXT("A")));
            MBit->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(1 << i);
            UK2Node_CallFunction* IsM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), CX + 480, 700);
            DGRBP::Connect(MBit->GetReturnValuePin(), IsM->FindPin(TEXT("A"))); IsM->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

            // SelectColor hierarchy: DiscardMarked > Selected > Hovered > Enabled(White) > Disabled(Dim)
            auto SelCol = [&](UEdGraphPin* Cond, const TCHAR* ColA, UEdGraphPin* PinB, const TCHAR* ColB, int32 OY) {
                UK2Node_CallFunction* SC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), CX + 580, OY);
                DGRBP::Connect(Cond, SC->FindPin(TEXT("bPickA")));
                SC->FindPin(TEXT("A"))->DefaultValue = ColA;
                if (PinB) DGRBP::Connect(PinB, SC->FindPin(TEXT("B")));
                else SC->FindPin(TEXT("B"))->DefaultValue = ColB;
                return SC->GetReturnValuePin();
            };
            UEdGraphPin* CBase = SelCol(EnAll->GetReturnValuePin(), TEXT("(R=1.0,G=1.0,B=1.0,A=1.0)"), nullptr, TEXT("(R=0.42,G=0.42,B=0.48,A=1.0)"), 540);
            UEdGraphPin* CHov  = SelCol(IsH->GetReturnValuePin(),   TEXT("(R=1.18,G=1.15,B=1.06,A=1.0)"), CBase, nullptr, 600);
            UEdGraphPin* CSel  = SelCol(IsS->GetReturnValuePin(),   TEXT("(R=1.30,G=1.14,B=0.72,A=1.0)"), CHov,  nullptr, 660);
            UEdGraphPin* CFin  = SelCol(IsM->GetReturnValuePin(),   TEXT("(R=1.30,G=0.42,B=0.48,A=1.0)"), CSel,  nullptr, 720);

            UK2Node_CallFunction* SetTint = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetVectorParameterValue"), CX + 520, -60);
            DGRBP::Connect(GetM->FindPin(*FPMN), SetTint->FindPin(UEdGraphSchema_K2::PN_Self));
            SetTint->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("TintColor");
            DGRBP::Connect(CFin, SetTint->FindPin(TEXT("Value")));
            DGRBP::Exec(Br, SetTint, UEdGraphSchema_K2::PN_Then);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, CX + 700, 0);
            DGRBP::Exec(SetTint, Merge);
            DGRBP::Exec(Br, Merge, UEdGraphSchema_K2::PN_Else);
            Prev = Merge;
            PPin = TEXT("then_0");
        }
    }

    return true;
}

// Wires the exact in-hand polar \/ card fan animation (for BOTH 1P FPCard0..9 and 3P TPCard0..9)
// inside ITM_DGR_ShotGlass_Item::ReceiveTick.
// Coordinates inside FPCardFanRoot / TPCardFanRoot (attached to Dwarf_ArmLHand):
//   +X = viewer's RIGHT, +Y = viewer's DOWN, +Z = FRONT normal (toward camera)
//   Card size: 6.92 x 12.30 cm (BasicShapes/Plane scale 0.0692 x 0.1230), FanRadius = 14.194 cm, StepDeg = 13.0 / 8.5
inline bool WireHandCardFanTick(UEdGraph* EG, int32 BaseY, FString& OutErr) {
    auto FBin = [&](const TCHAR* Fn, UEdGraphPin* A, const TCHAR* DefA, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), Fn, OX, OY);
        if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = DefA;
        if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
        return N->GetReturnValuePin();
    };
    auto BAnd = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), OX, OY);
        DGRBP::Connect(A, N->FindPin(TEXT("A")));
        DGRBP::Connect(B, N->FindPin(TEXT("B")));
        return N->GetReturnValuePin();
    };

    UK2Node_Event* TickEv = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, BaseY);
    UEdGraphPin* DeltaPin = TickEv->FindPin(TEXT("DeltaSeconds"));

    // ShowFan = IsValid(AttachedCharacter) && FanHasSeated && (FanBattlePhase == 3) && (FanHandCount > 0) && !bCardFanForceHidden
    UK2Node_CallFunction* ValChar = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, BaseY + 140);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("AttachedCharacter"), 40, BaseY + 140)->FindPin(TEXT("AttachedCharacter")), ValChar->FindPin(TEXT("Object")));
    UK2Node_CallFunction* IsP3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 200, BaseY + 220);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanBattlePhase"), 40, BaseY + 220)->FindPin(TEXT("FanBattlePhase")), IsP3->FindPin(TEXT("A")));
    IsP3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
    UK2Node_CallFunction* HasCards = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 200, BaseY + 280);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), 40, BaseY + 280)->FindPin(TEXT("FanHandCount")), HasCards->FindPin(TEXT("A")));
    HasCards->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* NotHide = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 200, BaseY + 340);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bCardFanForceHidden"), 40, BaseY + 340)->FindPin(TEXT("bCardFanForceHidden")), NotHide->FindPin(TEXT("A")));

    UEdGraphPin* C1 = BAnd(ValChar->GetReturnValuePin(), DGRBP::AddVarGet(EG, TEXT("FanHasSeated"), 40, BaseY + 180)->FindPin(TEXT("FanHasSeated")), 380, BaseY + 160);
    UEdGraphPin* C2 = BAnd(IsP3->GetReturnValuePin(), HasCards->GetReturnValuePin(), 380, BaseY + 240);
    UEdGraphPin* ShowFan = BAnd(BAnd(C1, C2, 520, BaseY + 200), NotHide->GetReturnValuePin(), 660, BaseY + 240);

    // Fast asymmetric enter (14.0) / exit (24.0) interpolation
    UK2Node_CallFunction* FanTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 800, BaseY + 200);
    DGRBP::Connect(ShowFan, FanTgt->FindPin(TEXT("bPickA")));
    FanTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
    FanTgt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
    UK2Node_CallFunction* FanSpd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 800, BaseY + 280);
    DGRBP::Connect(ShowFan, FanSpd->FindPin(TEXT("bPickA")));
    FanSpd->FindPin(TEXT("A"))->DefaultValue = TEXT("14.0");
    FanSpd->FindPin(TEXT("B"))->DefaultValue = TEXT("24.0");

    UK2Node_CallFunction* FanInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), 980, BaseY + 140);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardFanRevealAlpha"), 800, BaseY + 140)->FindPin(TEXT("CardFanRevealAlpha")), FanInt->FindPin(TEXT("Current")));
    DGRBP::Connect(FanTgt->GetReturnValuePin(), FanInt->FindPin(TEXT("Target")));
    DGRBP::Connect(DeltaPin, FanInt->FindPin(TEXT("DeltaTime")));
    DGRBP::Connect(FanSpd->GetReturnValuePin(), FanInt->FindPin(TEXT("InterpSpeed")));

    UK2Node_VariableSet* SetFanA = DGRBP::AddVarSet(EG, TEXT("CardFanRevealAlpha"), 300, BaseY);
    DGRBP::Connect(FanInt->GetReturnValuePin(), SetFanA->FindPin(TEXT("CardFanRevealAlpha")));
    if (!DGRBP::RequireExec(TickEv, SetFanA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("HandFan_SetAlpha"))) return false;

    // Tick CardLaunchTimer
    UK2Node_CallFunction* ClampLT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 620, BaseY - 120);
    DGRBP::Connect(FBin(TEXT("Subtract_FloatFloat"), DGRBP::AddVarGet(EG, TEXT("CardLaunchTimer"), 420, BaseY - 120)->FindPin(TEXT("CardLaunchTimer")), nullptr, DeltaPin, nullptr, 520, BaseY - 120), ClampLT->FindPin(TEXT("A")));
    ClampLT->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
    UK2Node_VariableSet* SetLT = DGRBP::AddVarSet(EG, TEXT("CardLaunchTimer"), 580, BaseY);
    DGRBP::Connect(ClampLT->GetReturnValuePin(), SetLT->FindPin(TEXT("CardLaunchTimer")));
    if (!DGRBP::RequireExec(SetFanA, SetLT, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("HandFan_SetLT"))) return false;

    // Ensure FPCardFanRoot & TPCardFanRoot visibility matches RevealAlpha > 0.04
    UK2Node_CallFunction* AnyRevVis = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 960, BaseY - 120);
    DGRBP::Connect(FanInt->GetReturnValuePin(), AnyRevVis->FindPin(TEXT("A")));
    AnyRevVis->FindPin(TEXT("B"))->DefaultValue = TEXT("0.04");
    UK2Node_CallFunction* SetFPRVis = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 840, BaseY);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FPCardFanRoot"), 740, BaseY - 80)->FindPin(TEXT("FPCardFanRoot")), SetFPRVis->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(AnyRevVis->GetReturnValuePin(), SetFPRVis->FindPin(TEXT("bNewVisibility")));
    SetFPRVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
    UK2Node_CallFunction* SetTPRVis = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), 1100, BaseY);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("TPCardFanRoot"), 1000, BaseY - 80)->FindPin(TEXT("TPCardFanRoot")), SetTPRVis->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(AnyRevVis->GetReturnValuePin(), SetTPRVis->FindPin(TEXT("bNewVisibility")));
    SetTPRVis->FindPin(TEXT("bPropagateToChildren"))->DefaultValue = TEXT("false");
    DGRBP::Exec(SetLT, SetFPRVis);
    DGRBP::Exec(SetFPRVis, SetTPRVis);
    UEdGraphNode* CurAnim = SetTPRVis;

    // Two-stage enter/exit staging: LiftAlpha (0..0.45) slides from wrist (+Y=14cm, -Z=2cm), SpreadAlpha (0.40..1.00) fans out
    UK2Node_CallFunction* LiftClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1240, BaseY + 180);
    DGRBP::Connect(FBin(TEXT("Divide_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.45"), 1120, BaseY + 180), LiftClp->FindPin(TEXT("Value")));
    LiftClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    LiftClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UEdGraphPin* LiftEase = FBin(TEXT("Multiply_FloatFloat"), LiftClp->GetReturnValuePin(), nullptr,
        FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), LiftClp->GetReturnValuePin(), nullptr, 1340, BaseY + 200), nullptr, 1460, BaseY + 180);
    UEdGraphPin* InvLift = FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), LiftEase, nullptr, 1580, BaseY + 180);

    UK2Node_CallFunction* SprClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1240, BaseY + 280);
    DGRBP::Connect(FBin(TEXT("Divide_FloatFloat"),
        FBin(TEXT("Subtract_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.40"), 1080, BaseY + 280), nullptr,
        nullptr, TEXT("0.60"), 1160, BaseY + 280), SprClp->FindPin(TEXT("Value")));
    SprClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    SprClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UEdGraphPin* SpreadEase = FBin(TEXT("Multiply_FloatFloat"), SprClp->GetReturnValuePin(), nullptr,
        FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), SprClp->GetReturnValuePin(), nullptr, 1340, BaseY + 300), nullptr, 1460, BaseY + 280);

    UEdGraphPin* YHide = FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("14.0"), 1720, BaseY + 180);
    UEdGraphPin* ZHide = FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("-2.0"), 1720, BaseY + 230);
    UEdGraphPin* HideScl = FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"),
        FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("0.25"), 1720, BaseY + 280), nullptr, 1840, BaseY + 280);

    UK2Node_CallFunction* LaunchAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 800, BaseY - 120);
    DGRBP::Connect(ClampLT->GetReturnValuePin(), LaunchAct->FindPin(TEXT("A")));
    LaunchAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

    UK2Node_CallFunction* NMinus1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 1240, BaseY + 380);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), 1100, BaseY + 380)->FindPin(TEXT("FanHandCount")), NMinus1->FindPin(TEXT("A")));
    NMinus1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* NMinus1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1360, BaseY + 380);
    DGRBP::Connect(NMinus1->GetReturnValuePin(), NMinus1F->FindPin(TEXT("InInt")));
    UEdGraphPin* HalfCnt = FBin(TEXT("Multiply_FloatFloat"), NMinus1F->GetReturnValuePin(), nullptr, nullptr, TEXT("0.5"), 1480, BaseY + 380);

    UK2Node_CallFunction* TightFan = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1240, BaseY + 450);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), 1100, BaseY + 450)->FindPin(TEXT("FanHandCount")), TightFan->FindPin(TEXT("A")));
    TightFan->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
    UK2Node_CallFunction* StepDegN = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1400, BaseY + 450);
    DGRBP::Connect(TightFan->GetReturnValuePin(), StepDegN->FindPin(TEXT("bPickA")));
    StepDegN->FindPin(TEXT("A"))->DefaultValue = TEXT("8.5");
    StepDegN->FindPin(TEXT("B"))->DefaultValue = TEXT("13.0");

    // Per-card polar \/ fan transform applied identically to FPCard{i} and TPCard{i}
    for (int32 i = 0; i < 10; ++i) {
        const int32 CX = 2000 + i * 1160;
        const FString FPN  = FString::Printf(TEXT("FPCard%d"), i);
        const FString TPN  = FString::Printf(TEXT("TPCard%d"), i);
        const FString PopN = FString::Printf(TEXT("CardPopAlpha%d"), i);

        UK2Node_CallFunction* InHand = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, BaseY + 180);
        InHand->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), CX - 120, BaseY + 180)->FindPin(TEXT("FanHandCount")), InHand->FindPin(TEXT("B")));
        UEdGraphPin* CVis = BAnd(InHand->GetReturnValuePin(), AnyRevVis->GetReturnValuePin(), CX + 130, BaseY + 180);

        UK2Node_CallFunction* IsSel = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, BaseY + 240);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalSelectedCardIdx"), CX - 120, BaseY + 240)->FindPin(TEXT("LocalSelectedCardIdx")), IsSel->FindPin(TEXT("A")));
        IsSel->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UK2Node_CallFunction* IsHov = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, BaseY + 300);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredCardIdx"), CX - 120, BaseY + 300)->FindPin(TEXT("LocalHoveredCardIdx")), IsHov->FindPin(TEXT("A")));
        IsHov->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UK2Node_CallFunction* EqL = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, BaseY + 360);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardLaunchIdx"), CX - 120, BaseY + 360)->FindPin(TEXT("CardLaunchIdx")), EqL->FindPin(TEXT("A")));
        EqL->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UEdGraphPin* IsLaunched = BAnd(LaunchAct->GetReturnValuePin(), EqL->GetReturnValuePin(), CX + 140, BaseY + 360);

        UK2Node_CallFunction* MaskAnd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), CX, BaseY + 420);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("DiscardMarkedMask"), CX - 120, BaseY + 420)->FindPin(TEXT("DiscardMarkedMask")), MaskAnd->FindPin(TEXT("A")));
        MaskAnd->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(1 << i);
        UK2Node_CallFunction* IsMarked = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), CX + 140, BaseY + 420);
        DGRBP::Connect(MaskAnd->GetReturnValuePin(), IsMarked->FindPin(TEXT("A")));
        IsMarked->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* IsSelOrM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), CX + 140, BaseY + 240);
        DGRBP::Connect(IsSel->GetReturnValuePin(), IsSelOrM->FindPin(TEXT("A")));
        DGRBP::Connect(IsMarked->GetReturnValuePin(), IsSelOrM->FindPin(TEXT("B")));

        UK2Node_CallFunction* PopH = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 140, BaseY + 300);
        DGRBP::Connect(IsHov->GetReturnValuePin(), PopH->FindPin(TEXT("bPickA")));
        PopH->FindPin(TEXT("A"))->DefaultValue = TEXT("0.60"); PopH->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* PopSM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, BaseY + 260);
        DGRBP::Connect(IsSelOrM->GetReturnValuePin(), PopSM->FindPin(TEXT("bPickA")));
        PopSM->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(PopH->GetReturnValuePin(), PopSM->FindPin(TEXT("B")));
        UK2Node_CallFunction* PopTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, BaseY + 340);
        DGRBP::Connect(IsLaunched, PopTgt->FindPin(TEXT("bPickA")));
        PopTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("2.40");
        DGRBP::Connect(PopSM->GetReturnValuePin(), PopTgt->FindPin(TEXT("B")));

        UK2Node_CallFunction* PopInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), CX + 260, BaseY + 140);
        DGRBP::Connect(DGRBP::AddVarGet(EG, *PopN, CX + 120, BaseY + 120)->FindPin(*PopN), PopInt->FindPin(TEXT("Current")));
        DGRBP::Connect(PopTgt->GetReturnValuePin(), PopInt->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, PopInt->FindPin(TEXT("DeltaTime")));
        PopInt->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("16.0");
        UK2Node_VariableSet* SetPop = DGRBP::AddVarSet(EG, *PopN, CX + 80, BaseY);
        DGRBP::Connect(PopInt->GetReturnValuePin(), SetPop->FindPin(*PopN));
        DGRBP::Exec(CurAnim, SetPop);

        UK2Node_CallFunction* PopClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), CX + 380, BaseY + 140);
        DGRBP::Connect(PopInt->GetReturnValuePin(), PopClp->FindPin(TEXT("Value")));
        PopClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        PopClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        // Polar \/ fan math inside FPCardFanRoot / TPCardFanRoot (+X=Right, +Y=Down, +Z=Front):
        //   ThetaDeg = (i - (N-1)*0.5) * StepDeg * SpreadEase
        //   Slide    = PopAlpha * 3.0 cm  (slides UP along card's local -Y axis!)
        //   X = (14.194 + Slide) * sin(ThetaDeg)
        //   Y = 14.194 * (1 - cos(ThetaDeg)) - Slide * cos(ThetaDeg) + YHide
        //   Z = i * 0.08 + PopClp * 0.45 + ZHide
        //   Yaw = ThetaDeg * (1 - PopClp * 0.50)
        UEdGraphPin* Off = FBin(TEXT("Subtract_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i)), HalfCnt, nullptr, CX + 380, BaseY + 260);
        UEdGraphPin* ThetaDeg = FBin(TEXT("Multiply_FloatFloat"),
            FBin(TEXT("Multiply_FloatFloat"), Off, nullptr, StepDegN->GetReturnValuePin(), nullptr, CX + 500, BaseY + 260), nullptr,
            SpreadEase, nullptr, CX + 620, BaseY + 260);
        UK2Node_CallFunction* SinT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("DegSin"), CX + 500, BaseY + 340);
        DGRBP::Connect(ThetaDeg, SinT->FindPin(TEXT("A")));
        UK2Node_CallFunction* CosT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("DegCos"), CX + 500, BaseY + 400);
        DGRBP::Connect(ThetaDeg, CosT->FindPin(TEXT("A")));

        UEdGraphPin* Slide = FBin(TEXT("Multiply_FloatFloat"), PopInt->GetReturnValuePin(), nullptr, nullptr, TEXT("3.0"), CX + 500, BaseY + 460);
        UEdGraphPin* RPlusSlide = FBin(TEXT("Add_FloatFloat"), nullptr, TEXT("14.194"), Slide, nullptr, CX + 620, BaseY + 340);
        UEdGraphPin* CXLoc = FBin(TEXT("Multiply_FloatFloat"), RPlusSlide, nullptr, SinT->GetReturnValuePin(), nullptr, CX + 740, BaseY + 340);

        UEdGraphPin* OneMinusCos = FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), CosT->GetReturnValuePin(), nullptr, CX + 620, BaseY + 400);
        UEdGraphPin* YArc = FBin(TEXT("Multiply_FloatFloat"), nullptr, TEXT("14.194"), OneMinusCos, nullptr, CX + 740, BaseY + 400);
        UEdGraphPin* YSlide = FBin(TEXT("Multiply_FloatFloat"), Slide, nullptr, CosT->GetReturnValuePin(), nullptr, CX + 740, BaseY + 460);
        UEdGraphPin* CYLoc = FBin(TEXT("Add_FloatFloat"),
            FBin(TEXT("Subtract_FloatFloat"), YArc, nullptr, YSlide, nullptr, CX + 860, BaseY + 420), nullptr,
            YHide, nullptr, CX + 980, BaseY + 420);

        UEdGraphPin* CZLoc = FBin(TEXT("Add_FloatFloat"),
            FBin(TEXT("Add_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i) * 0.08f),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.45"), CX + 620, BaseY + 520), nullptr, CX + 740, BaseY + 520),
            nullptr, ZHide, nullptr, CX + 860, BaseY + 520);

        UK2Node_CallFunction* MkLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 860, BaseY + 260);
        DGRBP::Connect(CXLoc, MkLoc->FindPin(TEXT("X")));
        DGRBP::Connect(CYLoc, MkLoc->FindPin(TEXT("Y")));
        DGRBP::Connect(CZLoc, MkLoc->FindPin(TEXT("Z")));

        UEdGraphPin* YawDeg = FBin(TEXT("Multiply_FloatFloat"), ThetaDeg, nullptr,
            FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.50"), CX + 620, BaseY + 580), nullptr, CX + 740, BaseY + 580),
            nullptr, CX + 860, BaseY + 580);
        UK2Node_CallFunction* MkRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), CX + 980, BaseY + 580);
        DGRBP::Connect(YawDeg, MkRot->FindPin(TEXT("Yaw")));

        UEdGraphPin* SclMult = FBin(TEXT("Multiply_FloatFloat"),
            FBin(TEXT("Add_FloatFloat"), nullptr, TEXT("1.0"),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.16"), CX + 620, BaseY + 640), nullptr, CX + 740, BaseY + 640),
            nullptr, HideScl, nullptr, CX + 860, BaseY + 640);
        UK2Node_CallFunction* MkScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 980, BaseY + 640);
        DGRBP::Connect(FBin(TEXT("Multiply_FloatFloat"), SclMult, nullptr, nullptr, TEXT("0.0692"), CX + 880, BaseY + 700), MkScl->FindPin(TEXT("X")));
        DGRBP::Connect(FBin(TEXT("Multiply_FloatFloat"), SclMult, nullptr, nullptr, TEXT("0.1230"), CX + 880, BaseY + 750), MkScl->FindPin(TEXT("Y")));
        MkScl->FindPin(TEXT("Z"))->DefaultValue = TEXT("1.0");

        // Apply Loc, Rot, Scale, Visibility to BOTH FPCard{i} and TPCard{i}
        auto WireApplyCard = [&](const FString& CompN, int32 OX, UEdGraphNode* Prev) -> UEdGraphNode* {
            UK2Node_VariableGet* GetC = DGRBP::AddVarGet(EG, *CompN, OX - 40, BaseY - 100);
            UK2Node_CallFunction* SetX = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), OX, BaseY);
            DGRBP::Connect(GetC->FindPin(*CompN), SetX->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkLoc->GetReturnValuePin(), SetX->FindPin(TEXT("NewLocation")));
            DGRBP::Connect(MkRot->GetReturnValuePin(), SetX->FindPin(TEXT("NewRotation")));
            UK2Node_CallFunction* SetS = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), OX + 220, BaseY);
            DGRBP::Connect(GetC->FindPin(*CompN), SetS->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(MkScl->GetReturnValuePin(), SetS->FindPin(TEXT("NewScale3D")));
            UK2Node_CallFunction* SetV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), OX + 400, BaseY);
            DGRBP::Connect(GetC->FindPin(*CompN), SetV->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CVis, SetV->FindPin(TEXT("bNewVisibility")));
            DGRBP::Exec(Prev, SetX);
            DGRBP::Exec(SetX, SetS);
            DGRBP::Exec(SetS, SetV);
            return SetV;
        };

        UEdGraphNode* AftFP = WireApplyCard(FPN, CX + 280, SetPop);
        CurAnim = WireApplyCard(TPN, CX + 760, AftFP);
    }
    return true;
}

} // namespace DGRCardFan
