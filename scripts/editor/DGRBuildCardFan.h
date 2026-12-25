#pragma once

#include "DGRBlueprintBuilder.h"

#include "AssetRegistryModule.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace DGRCardFan {

// Unlit Translucent two-sided WidgetComponent material with bDisableDepthTest=true so cards held
// in the dwarf's 1P right palm NEVER clip behind or through the fingers/thumb at any FOV or depth scale,
// while sorting cleanly among themselves via TranslucentSortPriority (hovered/selected always on top).
inline UMaterialInterface* BuildCard3DMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_Card3D");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_Card3D"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("M_DGR_Card3D"))) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_Card3D"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_Card3D"); return nullptr; }
    Mat->BlendMode = BLEND_Translucent;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;
    Mat->bDisableDepthTest = true;

    auto* SlateTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    SlateTex->ParameterName = FName(TEXT("SlateUI"));
    SlateTex->SamplerType = SAMPLERTYPE_Color;
    if (UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"))) {
        SlateTex->Texture = DefTex;
    }
    Mat->Expressions.Add(SlateTex);

    Mat->EmissiveColor.Connect(0, SlateTex);
    Mat->Opacity.Connect(4, SlateTex);

    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_Card3D");
        return nullptr;
    }
    return Mat;
}

// Wires the projection-exact LEFT-PALM 3D card fan animation inside BP_DGR_BarCounter::ReceiveTick,
// calibrated verbatim to work/left-card-prerender/placement.json & finish.py (1P_LeftHand_Cards_Pose):
//   - Left palm screen anchor: u = 0.1853, v = 0.7231 @ D = 36.29 cm (exact fan_root_matrix_world projection).
//   - FullScreenH_World: exact world height of viewport at D = 36.29 cm measured by deprojecting dv = 0.10.
//   - Orientation: MakeRotFromXZ(-CamForward, CamUp) -> cards parallel to camera plane (matching finish.py normal=(0,1,0)):
//       +X_root = -CamForward (facing viewer dead-on)
//       +Y_root = -CamRight   (viewer's LEFT), -Y_root = +CamRight (viewer's RIGHT)
//       +Z_root = +CamUp      (camera UP),     -Z_root = -CamUp    (camera DOWN)
//   - Idle card height = 0.312 * FullScreenH_World, FanRadius = 0.36 * FullScreenH_World, StepDeg = 13.0 (<=5) / 8.5 (>5).
//   - Fan sign: Roll = -ThetaDeg creates the exact \/ fan in left palm (Card_04 rightmost on top via +i*0.08cm & SortPrio).
//   - Enter/Exit motion: pulls predominantly TOWARD THE DWARF's chest/left wrist (+X_root = +26cm, +Y = +4cm, -Z = -13cm).
inline UEdGraphNode* WireCardFanTick(UEdGraph* EG, UEdGraphPin* DeltaPin, UEdGraphPin* ClampShPin,
                                     UEdGraphPin* SideBPin, UEdGraphNode* PrevAnim, int32 FXB, FString& OutErr) {
    auto WireExec = [&](UEdGraphNode* From, UEdGraphNode* To, FName OutPin = UEdGraphSchema_K2::PN_Then) -> bool {
        return DGRBP::RequireExec(From, To, OutErr, OutPin, TEXT("WireCardFanTick"));
    };
    auto WireIfImpure = [&](UEdGraphNode*& Cur, FName& CurPin, UEdGraphNode* MaybeImpure) -> bool {
        if (MaybeImpure && MaybeImpure->FindPin(UEdGraphSchema_K2::PN_Execute) != nullptr) {
            if (!WireExec(Cur, MaybeImpure, CurPin)) return false;
            Cur = MaybeImpure;
            CurPin = UEdGraphSchema_K2::PN_Then;
        }
        return true;
    };
    auto FBin = [&](const TCHAR* Fn, UEdGraphPin* A, const TCHAR* DefA, UEdGraphPin* B, const TCHAR* DefB, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), Fn, OX, OY);
        if (A) DGRBP::Connect(A, N->FindPin(TEXT("A"))); else N->FindPin(TEXT("A"))->DefaultValue = DefA;
        if (B) DGRBP::Connect(B, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefB;
        return N->GetReturnValuePin();
    };
    auto VecMulF = [&](UEdGraphPin* V, UEdGraphPin* F, const TCHAR* DefF, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_VectorFloat"), OX, OY);
        DGRBP::Connect(V, N->FindPin(TEXT("A")));
        if (F) DGRBP::Connect(F, N->FindPin(TEXT("B"))); else N->FindPin(TEXT("B"))->DefaultValue = DefF;
        return N->GetReturnValuePin();
    };
    auto VecAdd = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), OX, OY);
        DGRBP::Connect(A, N->FindPin(TEXT("A")));
        DGRBP::Connect(B, N->FindPin(TEXT("B")));
        return N->GetReturnValuePin();
    };

    // --- 1. Anchor CardFanRoot at exact DeprojectScreenPositionToWorld(0.758 * W, 0.725 * H) @ D=38cm ---
    UK2Node_CallFunction* GetPC = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), FXB, 140);
    GetPC->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* ValPC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), FXB + 140, 140);
    DGRBP::Connect(GetPC->GetReturnValuePin(), ValPC->FindPin(TEXT("Object")));
    UK2Node_IfThenElse* BrPC = DGRBP::AddBranch(EG, FXB + 40, 360);
    if (!WireExec(PrevAnim, BrPC)) return nullptr;
    DGRBP::Connect(ValPC->GetReturnValuePin(), BrPC->GetConditionPin());

    UK2Node_VariableGet* GetCamMgr = DGRBP::AddVarGet(EG, TEXT("PlayerCameraManager"), FXB + 160, 210, APlayerController::StaticClass());
    DGRBP::Connect(GetPC->GetReturnValuePin(), GetCamMgr->FindPin(UEdGraphSchema_K2::PN_Self));
    UK2Node_CallFunction* ValCam = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), FXB + 320, 210);
    DGRBP::Connect(GetCamMgr->FindPin(TEXT("PlayerCameraManager")), ValCam->FindPin(TEXT("Object")));

    UK2Node_IfThenElse* BrCam = DGRBP::AddBranch(EG, FXB + 200, 360);
    if (!WireExec(BrPC, BrCam, UEdGraphSchema_K2::PN_Then)) return nullptr;
    DGRBP::Connect(ValCam->GetReturnValuePin(), BrCam->GetConditionPin());

    // Note: GetViewportSize and DeprojectScreenPositionToWorld are const (Pure) in UE4.27 (no Execute/Then pins)!
    // WireIfImpure handles both Pure and Impure safely, and RequireExec enforces an unbroken execution chain.
    UEdGraphNode* AnchorCur = BrCam;
    FName AnchorPin = UEdGraphSchema_K2::PN_Then;

    UK2Node_CallFunction* GetVP = DGRBP::AddCall(EG, APlayerController::StaticClass(), TEXT("GetViewportSize"), FXB + 360, 280);
    DGRBP::Connect(GetPC->GetReturnValuePin(), GetVP->FindPin(UEdGraphSchema_K2::PN_Self));
    if (!WireIfImpure(AnchorCur, AnchorPin, GetVP)) return nullptr;

    UK2Node_CallFunction* VpOkX = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB + 420, 160);
    DGRBP::Connect(GetVP->FindPin(TEXT("SizeX")), VpOkX->FindPin(TEXT("A")));
    VpOkX->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* VpOkY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB + 420, 210);
    DGRBP::Connect(GetVP->FindPin(TEXT("SizeY")), VpOkY->FindPin(TEXT("A")));
    VpOkY->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* VpOk = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 560, 180);
    DGRBP::Connect(VpOkX->GetReturnValuePin(), VpOk->FindPin(TEXT("A")));
    DGRBP::Connect(VpOkY->GetReturnValuePin(), VpOk->FindPin(TEXT("B")));
    UK2Node_IfThenElse* BrVP = DGRBP::AddBranch(EG, FXB + 580, 280);
    if (!WireExec(AnchorCur, BrVP, AnchorPin)) return nullptr;
    DGRBP::Connect(VpOk->GetReturnValuePin(), BrVP->GetConditionPin());

    UK2Node_CallFunction* VwF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), FXB + 520, -40);
    DGRBP::Connect(GetVP->FindPin(TEXT("SizeX")), VwF->FindPin(TEXT("InInt")));
    UK2Node_CallFunction* VhF = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), FXB + 520, 20);
    DGRBP::Connect(GetVP->FindPin(TEXT("SizeY")), VhF->FindPin(TEXT("InInt")));

    // Deproject exact left-palm fan center from placement.json (u=0.1853, v=0.7231) and ruler 10% higher (v=0.6231)
    UEdGraphPin* PalmSX = FBin(TEXT("Multiply_FloatFloat"), VwF->GetReturnValuePin(), nullptr, nullptr, TEXT("0.1853"), FXB + 660, -40);
    UEdGraphPin* PalmSY = FBin(TEXT("Multiply_FloatFloat"), VhF->GetReturnValuePin(), nullptr, nullptr, TEXT("0.7231"), FXB + 660, 20);
    UEdGraphPin* TopSY  = FBin(TEXT("Multiply_FloatFloat"), VhF->GetReturnValuePin(), nullptr, nullptr, TEXT("0.6231"), FXB + 660, 80);

    AnchorCur = BrVP;
    AnchorPin = UEdGraphSchema_K2::PN_Then;

    UK2Node_CallFunction* DepPalm = DGRBP::AddCall(EG, APlayerController::StaticClass(), TEXT("DeprojectScreenPositionToWorld"), FXB + 740, 260);
    DGRBP::Connect(GetPC->GetReturnValuePin(), DepPalm->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(PalmSX, DepPalm->FindPin(TEXT("ScreenX")));
    DGRBP::Connect(PalmSY, DepPalm->FindPin(TEXT("ScreenY")));
    if (!WireIfImpure(AnchorCur, AnchorPin, DepPalm)) return nullptr;

    UK2Node_CallFunction* DepTop = DGRBP::AddCall(EG, APlayerController::StaticClass(), TEXT("DeprojectScreenPositionToWorld"), FXB + 980, 260);
    DGRBP::Connect(GetPC->GetReturnValuePin(), DepTop->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(PalmSX, DepTop->FindPin(TEXT("ScreenX")));
    DGRBP::Connect(TopSY, DepTop->FindPin(TEXT("ScreenY")));
    if (!WireIfImpure(AnchorCur, AnchorPin, DepTop)) return nullptr;

    UK2Node_CallFunction* BothDep = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), FXB + 1140, 180);
    DGRBP::Connect(DepPalm->GetReturnValuePin(), BothDep->FindPin(TEXT("A")));
    DGRBP::Connect(DepTop->GetReturnValuePin(), BothDep->FindPin(TEXT("B")));
    UK2Node_IfThenElse* BrDep = DGRBP::AddBranch(EG, FXB + 1200, 260);
    if (!WireExec(AnchorCur, BrDep, AnchorPin)) return nullptr;
    DGRBP::Connect(BothDep->GetReturnValuePin(), BrDep->GetConditionPin());

    // PalmWorldLoc = WorldLocation + WorldDirection * 36.29 (matches placement.json depth from camera)
    UEdGraphPin* PalmWorldLoc = VecAdd(
        DepPalm->FindPin(TEXT("WorldLocation")),
        VecMulF(DepPalm->FindPin(TEXT("WorldDirection")), nullptr, TEXT("36.29"), FXB + 920, -40),
        FXB + 1080, -40);
    UEdGraphPin* TopWorldLoc = VecAdd(
        DepTop->FindPin(TEXT("WorldLocation")),
        VecMulF(DepTop->FindPin(TEXT("WorldDirection")), nullptr, TEXT("36.29"), FXB + 920, 40),
        FXB + 1080, 40);

    // FullScreenH = Dist(PalmWorldLoc, TopWorldLoc) * 10.0 (exact world height of viewport at D = 36.29cm)
    UK2Node_CallFunction* Dist10 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), FXB + 1240, 0);
    DGRBP::Connect(PalmWorldLoc, Dist10->FindPin(TEXT("v1")));
    DGRBP::Connect(TopWorldLoc, Dist10->FindPin(TEXT("v2")));
    UEdGraphPin* FullScreenH = FBin(TEXT("Multiply_FloatFloat"), Dist10->GetReturnValuePin(), nullptr, nullptr, TEXT("10.0"), FXB + 1380, 0);

    // Parallel to camera plane: +X_root = -CamFwd, +Z_root = +CamUp (matches finish.py normal=(0,1,0) verbatim!)
    UK2Node_CallFunction* CamRotN = DGRBP::AddCall(EG, APlayerCameraManager::StaticClass(), TEXT("GetCameraRotation"), FXB + 1140, -140);
    DGRBP::Connect(GetCamMgr->FindPin(TEXT("PlayerCameraManager")), CamRotN->FindPin(UEdGraphSchema_K2::PN_Self));
    UK2Node_CallFunction* CamFwdN = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GetForwardVector"), FXB + 1280, -180);
    DGRBP::Connect(CamRotN->GetReturnValuePin(), CamFwdN->FindPin(TEXT("InRot")));
    UK2Node_CallFunction* CamUpN = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("GetUpVector"), FXB + 1280, -100);
    DGRBP::Connect(CamRotN->GetReturnValuePin(), CamUpN->FindPin(TEXT("InRot")));
    UEdGraphPin* NegCamFwd = VecMulF(CamFwdN->GetReturnValuePin(), nullptr, TEXT("-1.0"), FXB + 1400, -180);
    UK2Node_CallFunction* LookAtCam = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotFromXZ"), FXB + 1540, -140);
    DGRBP::Connect(NegCamFwd, LookAtCam->FindPin(TEXT("X")));
    DGRBP::Connect(CamUpN->GetReturnValuePin(), LookAtCam->FindPin(TEXT("Z")));

    UK2Node_VariableGet* GetRoot = DGRBP::AddVarGet(EG, TEXT("CardFanRoot"), FXB + 1320, 160);
    UK2Node_CallFunction* SetRootX = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocationAndRotation"), FXB + 1420, 260);
    DGRBP::Connect(GetRoot->FindPin(TEXT("CardFanRoot")), SetRootX->FindPin(UEdGraphSchema_K2::PN_Self));
    DGRBP::Connect(PalmWorldLoc, SetRootX->FindPin(TEXT("NewLocation")));
    DGRBP::Connect(LookAtCam->GetReturnValuePin(), SetRootX->FindPin(TEXT("NewRotation")));
    if (!WireExec(BrDep, SetRootX, UEdGraphSchema_K2::PN_Then)) return nullptr;

    UK2Node_VariableSet* SetUnit = DGRBP::AddVarSet(EG, TEXT("CardFanScaleUnit"), FXB + 1700, 260);
    DGRBP::Connect(FullScreenH, SetUnit->FindPin(TEXT("CardFanScaleUnit")));
    if (!WireExec(SetRootX, SetUnit)) return nullptr;
    UK2Node_VariableSet* SetPickR = DGRBP::AddVarSet(EG, TEXT("CardFanPickRadius"), FXB + 1940, 260);
    DGRBP::Connect(FBin(TEXT("Multiply_FloatFloat"), FullScreenH, nullptr, nullptr, TEXT("0.155"), FXB + 1780, 120), SetPickR->FindPin(TEXT("CardFanPickRadius")));
    if (!WireExec(SetUnit, SetPickR)) return nullptr;

    UK2Node_ExecutionSequence* AfterCam = DGRBP::AddSequence(EG, 1, FXB + 2160, 360);
    if (!WireExec(SetPickR, AfterCam)) return nullptr;
    if (!WireExec(BrDep, AfterCam, UEdGraphSchema_K2::PN_Else)) return nullptr;
    if (!WireExec(BrVP, AfterCam, UEdGraphSchema_K2::PN_Else)) return nullptr;
    if (!WireExec(BrCam, AfterCam, UEdGraphSchema_K2::PN_Else)) return nullptr;
    if (!WireExec(BrPC, AfterCam, UEdGraphSchema_K2::PN_Else)) return nullptr;

    // UnitPin = FullScreenH_World (fallback CDO default 40.0 in headless tests without viewport)
    UEdGraphPin* UnitPin = DGRBP::AddVarGet(EG, TEXT("CardFanScaleUnit"), FXB + 2200, 480)->FindPin(TEXT("CardFanScaleUnit"));

    // --- 2. Compute ShowFan (respecting bCardFanForceHidden so deck retracts BEFORE finger-snap!) ---
    UK2Node_CallFunction* IsP3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), FXB + 2200, 560);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanBattlePhase"), FXB + 2060, 560)->FindPin(TEXT("FanBattlePhase")), IsP3->FindPin(TEXT("A")));
    IsP3->FindPin(TEXT("B"))->DefaultValue = TEXT("3");
    UK2Node_CallFunction* HasCards = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB + 2200, 620);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB + 2060, 620)->FindPin(TEXT("FanHandCount")), HasCards->FindPin(TEXT("A")));
    HasCards->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
    UK2Node_CallFunction* ShufDone = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), FXB + 2200, 680);
    DGRBP::Connect(ClampShPin, ShufDone->FindPin(TEXT("A")));
    ShufDone->FindPin(TEXT("B"))->DefaultValue = TEXT("0.22");
    UK2Node_CallFunction* NotForceHide = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), FXB + 2200, 740);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("bCardFanForceHidden"), FXB + 2040, 740)->FindPin(TEXT("bCardFanForceHidden")), NotForceHide->FindPin(TEXT("A")));

    auto BAnd = [&](UEdGraphPin* A, UEdGraphPin* B, int32 OX, int32 OY) {
        UK2Node_CallFunction* N = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), OX, OY);
        DGRBP::Connect(A, N->FindPin(TEXT("A")));
        DGRBP::Connect(B, N->FindPin(TEXT("B")));
        return N->GetReturnValuePin();
    };
    UEdGraphPin* F1 = BAnd(SideBPin, DGRBP::AddVarGet(EG, TEXT("FanHasSeated"), FXB + 2200, 500)->FindPin(TEXT("FanHasSeated")), FXB + 2360, 540);
    UEdGraphPin* F2 = BAnd(IsP3->GetReturnValuePin(), HasCards->GetReturnValuePin(), FXB + 2360, 610);
    UEdGraphPin* F3 = BAnd(ShufDone->GetReturnValuePin(), NotForceHide->GetReturnValuePin(), FXB + 2360, 700);
    UEdGraphPin* ShowFan = BAnd(BAnd(F1, F2, FXB + 2480, 580), F3, FXB + 2600, 640);

    // Fast asymmetric enter (14.0) / exit (24.0) interpolation so exit completes before hand snap!
    UK2Node_CallFunction* FanTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), FXB + 2720, 620);
    DGRBP::Connect(ShowFan, FanTgt->FindPin(TEXT("bPickA")));
    FanTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
    FanTgt->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
    UK2Node_CallFunction* FanSpd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), FXB + 2720, 700);
    DGRBP::Connect(ShowFan, FanSpd->FindPin(TEXT("bPickA")));
    FanSpd->FindPin(TEXT("A"))->DefaultValue = TEXT("14.0");
    FanSpd->FindPin(TEXT("B"))->DefaultValue = TEXT("24.0");

    UK2Node_CallFunction* FanInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), FXB + 2860, 480);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardFanRevealAlpha"), FXB + 2700, 480)->FindPin(TEXT("CardFanRevealAlpha")), FanInt->FindPin(TEXT("Current")));
    DGRBP::Connect(FanTgt->GetReturnValuePin(), FanInt->FindPin(TEXT("Target")));
    DGRBP::Connect(DeltaPin, FanInt->FindPin(TEXT("DeltaTime")));
    DGRBP::Connect(FanSpd->GetReturnValuePin(), FanInt->FindPin(TEXT("InterpSpeed")));
    UK2Node_VariableSet* SetFanA = DGRBP::AddVarSet(EG, TEXT("CardFanRevealAlpha"), FXB + 2460, 360);
    DGRBP::Connect(FanInt->GetReturnValuePin(), SetFanA->FindPin(TEXT("CardFanRevealAlpha")));
    DGRBP::Exec(AfterCam, SetFanA, TEXT("then_0"));

    // Tick CardLaunchTimer
    UK2Node_CallFunction* ClampLT = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FMax"), FXB + 2740, 260);
    DGRBP::Connect(FBin(TEXT("Subtract_FloatFloat"), DGRBP::AddVarGet(EG, TEXT("CardLaunchTimer"), FXB + 2560, 260)->FindPin(TEXT("CardLaunchTimer")), nullptr, DeltaPin, nullptr, FXB + 2640, 260), ClampLT->FindPin(TEXT("A")));
    ClampLT->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
    UK2Node_VariableSet* SetLT = DGRBP::AddVarSet(EG, TEXT("CardLaunchTimer"), FXB + 2720, 360);
    DGRBP::Connect(ClampLT->GetReturnValuePin(), SetLT->FindPin(TEXT("CardLaunchTimer")));
    DGRBP::Exec(SetFanA, SetLT);
    UEdGraphNode* CurAnim = SetLT;

    // Two-stage deck enter/exit staging:
    //   LiftAlpha   (0.00 -> 0.45): stack zips forward FROM dwarf (+X=34cm) into palm (+X=0cm)
    //   SpreadAlpha (0.40 -> 1.00): stack fans open into \/ fan; exit reverses (fold -> pull straight TOWARD dwarf!)
    UK2Node_CallFunction* LiftClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), FXB + 3040, 560);
    DGRBP::Connect(FBin(TEXT("Divide_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.45"), FXB + 2920, 560), LiftClp->FindPin(TEXT("Value")));
    LiftClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    LiftClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UEdGraphPin* LiftEase = FBin(TEXT("Multiply_FloatFloat"), LiftClp->GetReturnValuePin(), nullptr,
        FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), LiftClp->GetReturnValuePin(), nullptr, FXB + 3140, 580), nullptr, FXB + 3260, 560);
    UEdGraphPin* InvLift = FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"), LiftEase, nullptr, FXB + 3380, 560);

    UK2Node_CallFunction* SprClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), FXB + 3040, 660);
    DGRBP::Connect(FBin(TEXT("Divide_FloatFloat"),
        FBin(TEXT("Subtract_FloatFloat"), FanInt->GetReturnValuePin(), nullptr, nullptr, TEXT("0.40"), FXB + 2880, 660), nullptr,
        nullptr, TEXT("0.60"), FXB + 2960, 660), SprClp->FindPin(TEXT("Value")));
    SprClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
    SprClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
    UEdGraphPin* SpreadEase = FBin(TEXT("Multiply_FloatFloat"), SprClp->GetReturnValuePin(), nullptr,
        FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("2.0"), SprClp->GetReturnValuePin(), nullptr, FXB + 3140, 680), nullptr, FXB + 3260, 660);

    // Precompute shared fan constants (exact screen-height fraction via UnitPin = FullScreenH_World):
    //   Card height idle = 0.312 * FullScreenH -> BaseScale = 0.312 / 400 = 0.00078 * UnitPin (2.0x taller than snap.11!)
    //   FanRadius = 0.36 * FullScreenH
    //   Retract vector: +X = +26.0 cm (TOWARD THE DWARF's chest), +Y = +4.0 cm (toward left wrist), -Z = -13.0 cm (toward chest/bottom)
    UEdGraphPin* FanRadius = FBin(TEXT("Multiply_FloatFloat"), UnitPin, nullptr, nullptr, TEXT("0.36"), FXB + 3040, 760);
    UEdGraphPin* BaseScale = FBin(TEXT("Multiply_FloatFloat"), UnitPin, nullptr, nullptr, TEXT("0.00078"), FXB + 3040, 820);
    UEdGraphPin* XHide = FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("26.0"), FXB + 3380, 720);
    UEdGraphPin* YHide = FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("4.0"), FXB + 3380, 770);
    UEdGraphPin* ZHide = FBin(TEXT("Multiply_FloatFloat"), InvLift, nullptr, nullptr, TEXT("-13.0"), FXB + 3380, 820);

    UK2Node_CallFunction* LaunchAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), FXB + 2920, 260);
    DGRBP::Connect(ClampLT->GetReturnValuePin(), LaunchAct->FindPin(TEXT("A")));
    LaunchAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

    UK2Node_CallFunction* NMinus1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), FXB + 3040, 880);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB + 2900, 880)->FindPin(TEXT("FanHandCount")), NMinus1->FindPin(TEXT("A")));
    NMinus1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_CallFunction* NMinus1F = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), FXB + 3160, 880);
    DGRBP::Connect(NMinus1->GetReturnValuePin(), NMinus1F->FindPin(TEXT("InInt")));
    UEdGraphPin* HalfCnt = FBin(TEXT("Multiply_FloatFloat"), NMinus1F->GetReturnValuePin(), nullptr, nullptr, TEXT("0.5"), FXB + 3280, 880);

    UK2Node_CallFunction* TightFan = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), FXB + 3040, 950);
    DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), FXB + 2900, 950)->FindPin(TEXT("FanHandCount")), TightFan->FindPin(TEXT("A")));
    TightFan->FindPin(TEXT("B"))->DefaultValue = TEXT("5");
    UK2Node_CallFunction* StepDegNode = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), FXB + 3200, 950);
    DGRBP::Connect(TightFan->GetReturnValuePin(), StepDegNode->FindPin(TEXT("bPickA")));
    StepDegNode->FindPin(TEXT("A"))->DefaultValue = TEXT("8.5");
    StepDegNode->FindPin(TEXT("B"))->DefaultValue = TEXT("13.0");

    // --- 3. Per-card polar \/ fan transform + slide-out + dynamic TranslucentSortPriority ---
    for (int32 i = 0; i < 10; ++i) {
        const int32 CX = FXB + 3540 + i * 980;
        const FString CFN = FString::Printf(TEXT("CardFan%d"), i);
        const FString PopN = FString::Printf(TEXT("CardPopAlpha%d"), i);

        UK2Node_CallFunction* InHand = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), CX, 560);
        InHand->FindPin(TEXT("A"))->DefaultValue = FString::FromInt(i);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("FanHandCount"), CX - 140, 560)->FindPin(TEXT("FanHandCount")), InHand->FindPin(TEXT("B")));
        UK2Node_CallFunction* RevVis = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), CX, 620);
        DGRBP::Connect(FanInt->GetReturnValuePin(), RevVis->FindPin(TEXT("A")));
        RevVis->FindPin(TEXT("B"))->DefaultValue = TEXT("0.04");
        UEdGraphPin* CVis = BAnd(InHand->GetReturnValuePin(), RevVis->GetReturnValuePin(), CX + 130, 590);

        UK2Node_CallFunction* IsSel = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 680);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalSelectedCardIdx"), CX - 140, 680)->FindPin(TEXT("LocalSelectedCardIdx")), IsSel->FindPin(TEXT("A")));
        IsSel->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UK2Node_CallFunction* IsHov = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 740);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("LocalHoveredCardIdx"), CX - 140, 740)->FindPin(TEXT("LocalHoveredCardIdx")), IsHov->FindPin(TEXT("A")));
        IsHov->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UK2Node_CallFunction* EqLaunch = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), CX, 860);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("CardLaunchIdx"), CX - 140, 860)->FindPin(TEXT("CardLaunchIdx")), EqLaunch->FindPin(TEXT("A")));
        EqLaunch->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(i);
        UEdGraphPin* IsLaunched = BAnd(LaunchAct->GetReturnValuePin(), EqLaunch->GetReturnValuePin(), CX + 140, 860);

        UK2Node_CallFunction* TickMaskAnd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), CX, 800);
        DGRBP::Connect(DGRBP::AddVarGet(EG, TEXT("DiscardMarkedMask"), CX - 140, 800)->FindPin(TEXT("DiscardMarkedMask")), TickMaskAnd->FindPin(TEXT("A")));
        TickMaskAnd->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(1 << i);
        UK2Node_CallFunction* IsMarked = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), CX + 140, 800);
        DGRBP::Connect(TickMaskAnd->GetReturnValuePin(), IsMarked->FindPin(TEXT("A")));
        IsMarked->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* IsSelOrMarked = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), CX + 140, 680);
        DGRBP::Connect(IsSel->GetReturnValuePin(), IsSelOrMarked->FindPin(TEXT("A")));
        DGRBP::Connect(IsMarked->GetReturnValuePin(), IsSelOrMarked->FindPin(TEXT("B")));

        UK2Node_CallFunction* AnyFocus1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), CX + 260, 620);
        DGRBP::Connect(IsHov->GetReturnValuePin(), AnyFocus1->FindPin(TEXT("A")));
        DGRBP::Connect(IsSelOrMarked->GetReturnValuePin(), AnyFocus1->FindPin(TEXT("B")));
        UK2Node_CallFunction* AnyFocus = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), CX + 380, 620);
        DGRBP::Connect(AnyFocus1->GetReturnValuePin(), AnyFocus->FindPin(TEXT("A")));
        DGRBP::Connect(IsLaunched, AnyFocus->FindPin(TEXT("B")));

        UK2Node_CallFunction* PopH = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 140, 740);
        DGRBP::Connect(IsHov->GetReturnValuePin(), PopH->FindPin(TEXT("bPickA")));
        PopH->FindPin(TEXT("A"))->DefaultValue = TEXT("0.60"); PopH->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* PopSM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, 700);
        DGRBP::Connect(IsSelOrMarked->GetReturnValuePin(), PopSM->FindPin(TEXT("bPickA")));
        PopSM->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(PopH->GetReturnValuePin(), PopSM->FindPin(TEXT("B")));
        UK2Node_CallFunction* PopTgt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 260, 760);
        DGRBP::Connect(IsLaunched, PopTgt->FindPin(TEXT("bPickA")));
        PopTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("1.50");
        DGRBP::Connect(PopSM->GetReturnValuePin(), PopTgt->FindPin(TEXT("B")));

        UK2Node_CallFunction* PopInt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), CX + 160, 480);
        DGRBP::Connect(DGRBP::AddVarGet(EG, *PopN, CX + 20, 480)->FindPin(*PopN), PopInt->FindPin(TEXT("Current")));
        DGRBP::Connect(PopTgt->GetReturnValuePin(), PopInt->FindPin(TEXT("Target")));
        DGRBP::Connect(DeltaPin, PopInt->FindPin(TEXT("DeltaTime")));
        PopInt->FindPin(TEXT("InterpSpeed"))->DefaultValue = TEXT("16.0");
        UK2Node_VariableSet* SetPop = DGRBP::AddVarSet(EG, *PopN, CX + 120, 360);
        DGRBP::Connect(PopInt->GetReturnValuePin(), SetPop->FindPin(*PopN));
        DGRBP::Exec(CurAnim, SetPop);

        UK2Node_CallFunction* PopClp = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), CX + 380, 1180);
        DGRBP::Connect(PopInt->GetReturnValuePin(), PopClp->FindPin(TEXT("Value")));
        PopClp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        PopClp->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        // Polar \/ fan math:
        //   Off      = i - (N - 1) * 0.5   (leftmost card < 0, rightmost card > 0)
        //   ThetaDeg = Off * StepDeg * SpreadEase
        //   Y_fan    = -FanRadius * sin(ThetaDeg)   (+Y = viewer's LEFT, -Y = viewer's RIGHT)
        //   Z_fan    =  FanRadius * (cos(ThetaDeg) - 1)
        //   Roll     = -ThetaDeg * (1 - PopClp * 0.65)  (left card Roll > 0 = top LEFT; right card Roll < 0 = top RIGHT -> TRUE \/ FAN!)
        UEdGraphPin* Off = FBin(TEXT("Subtract_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i)), HalfCnt, nullptr, CX + 360, 820);
        UEdGraphPin* ThetaDeg = FBin(TEXT("Multiply_FloatFloat"),
            FBin(TEXT("Multiply_FloatFloat"), Off, nullptr, StepDegNode->GetReturnValuePin(), nullptr, CX + 480, 820), nullptr,
            SpreadEase, nullptr, CX + 580, 820);
        UK2Node_CallFunction* SinTN = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("DegSin"), CX + 480, 900);
        DGRBP::Connect(ThetaDeg, SinTN->FindPin(TEXT("A")));
        UK2Node_CallFunction* CosTN = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("DegCos"), CX + 480, 960);
        DGRBP::Connect(ThetaDeg, CosTN->FindPin(TEXT("A")));

        UEdGraphPin* SlideAmt = FBin(TEXT("Multiply_FloatFloat"),
            FBin(TEXT("Multiply_FloatFloat"), PopInt->GetReturnValuePin(), nullptr, UnitPin, nullptr, CX + 480, 1020), nullptr,
            nullptr, TEXT("0.11"), CX + 580, 1020);
        UEdGraphPin* MarkLift = [&]() {
            UK2Node_CallFunction* ML = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), CX + 580, 1080);
            DGRBP::Connect(IsMarked->GetReturnValuePin(), ML->FindPin(TEXT("bPickA")));
            DGRBP::Connect(FBin(TEXT("Multiply_FloatFloat"), UnitPin, nullptr, nullptr, TEXT("0.08"), CX + 460, 1080), ML->FindPin(TEXT("A")));
            ML->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            return ML->GetReturnValuePin();
        }();

        // X_local (+X = STRAIGHT TOWARD DWARF/CAMERA): small depth stagger + focus pop + XHide (+34cm toward dwarf!)
        UEdGraphPin* CXLoc = FBin(TEXT("Add_FloatFloat"),
            FBin(TEXT("Add_FloatFloat"), nullptr, *FString::SanitizeFloat(float(i) * 0.08f),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, FBin(TEXT("Multiply_FloatFloat"), UnitPin, nullptr, nullptr, TEXT("0.04"), CX + 480, 1130), nullptr, CX + 580, 1130),
                nullptr, CX + 680, 1130), nullptr,
            XHide, nullptr, CX + 780, 1130);

        // Y_local (+Y = viewer LEFT): -FanRadius*sin(Theta) - SlideAmt*sin(Theta) + YHide
        UEdGraphPin* RadPlusSlide = FBin(TEXT("Add_FloatFloat"), FanRadius, nullptr, SlideAmt, nullptr, CX + 660, 900);
        UEdGraphPin* CYLoc = FBin(TEXT("Add_FloatFloat"),
            FBin(TEXT("Multiply_FloatFloat"),
                FBin(TEXT("Multiply_FloatFloat"), RadPlusSlide, nullptr, SinTN->GetReturnValuePin(), nullptr, CX + 760, 900), nullptr,
                nullptr, TEXT("-1.0"), CX + 840, 900), nullptr,
            YHide, nullptr, CX + 900, 900);

        // Z_local (+Z = camera UP): FanRadius*(cos(Theta)-1) + SlideAmt*cos(Theta) + MarkLift + ZHide
        UEdGraphPin* ZFan = FBin(TEXT("Multiply_FloatFloat"), FanRadius, nullptr,
            FBin(TEXT("Subtract_FloatFloat"), CosTN->GetReturnValuePin(), nullptr, nullptr, TEXT("1.0"), CX + 620, 960), nullptr, CX + 720, 960);
        UEdGraphPin* ZPop = FBin(TEXT("Multiply_FloatFloat"), SlideAmt, nullptr, CosTN->GetReturnValuePin(), nullptr, CX + 720, 1020);
        UEdGraphPin* CZLoc = FBin(TEXT("Add_FloatFloat"),
            FBin(TEXT("Add_FloatFloat"), FBin(TEXT("Add_FloatFloat"), ZFan, nullptr, ZPop, nullptr, CX + 800, 980), nullptr, MarkLift, nullptr, CX + 860, 1000), nullptr,
            ZHide, nullptr, CX + 900, 1040);

        // Roll = -ThetaDeg * (1 - PopClp * 0.65); Pitch = 0, Yaw = 0 (faces camera dead-on!)
        UEdGraphPin* CRoll = FBin(TEXT("Multiply_FloatFloat"),
            FBin(TEXT("Multiply_FloatFloat"), ThetaDeg, nullptr, nullptr, TEXT("-1.0"), CX + 660, 820), nullptr,
            FBin(TEXT("Subtract_FloatFloat"), nullptr, TEXT("1.0"),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.65"), CX + 580, 1180), nullptr, CX + 680, 1180), nullptr, CX + 780, 820);

        // Scale = BaseScale * (1 + PopClp * 0.22)
        UEdGraphPin* CScl = FBin(TEXT("Multiply_FloatFloat"), BaseScale, nullptr,
            FBin(TEXT("Add_FloatFloat"), nullptr, TEXT("1.0"),
                FBin(TEXT("Multiply_FloatFloat"), PopClp->GetReturnValuePin(), nullptr, nullptr, TEXT("0.22"), CX + 640, 1240), nullptr, CX + 740, 1240), nullptr, CX + 840, 1240);

        UK2Node_CallFunction* MkCLoc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 620, 480);
        DGRBP::Connect(CXLoc, MkCLoc->FindPin(TEXT("X")));
        DGRBP::Connect(CYLoc, MkCLoc->FindPin(TEXT("Y")));
        DGRBP::Connect(CZLoc, MkCLoc->FindPin(TEXT("Z")));
        UK2Node_CallFunction* MkCRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), CX + 620, 560);
        DGRBP::Connect(CRoll, MkCRot->FindPin(TEXT("Roll")));
        MkCRot->FindPin(TEXT("Pitch"))->DefaultValue = TEXT("0.0");
        MkCRot->FindPin(TEXT("Yaw"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* MkCScl = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), CX + 620, 640);
        DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("X")));
        DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("Y")));
        DGRBP::Connect(CScl, MkCScl->FindPin(TEXT("Z")));

        // Dynamic TranslucentSortPriority: hovered/selected/launched = 40, else 10 + i (clean right-over-left overlap)
        UK2Node_CallFunction* SortPrio = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), CX + 620, 720);
        DGRBP::Connect(AnyFocus->GetReturnValuePin(), SortPrio->FindPin(TEXT("bPickA")));
        SortPrio->FindPin(TEXT("A"))->DefaultValue = TEXT("40");
        SortPrio->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(10 + i);

        UK2Node_VariableGet* GetCF = DGRBP::AddVarGet(EG, *CFN, CX + 280, 260);
        UK2Node_CallFunction* SetCV = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetVisibility"), CX + 300, 360);
        DGRBP::Connect(GetCF->FindPin(*CFN), SetCV->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CVis, SetCV->FindPin(TEXT("bNewVisibility")));
        DGRBP::Exec(SetPop, SetCV);

        UK2Node_CallFunction* SetCX = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), CX + 480, 360);
        DGRBP::Connect(GetCF->FindPin(*CFN), SetCX->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkCLoc->GetReturnValuePin(), SetCX->FindPin(TEXT("NewLocation")));
        DGRBP::Connect(MkCRot->GetReturnValuePin(), SetCX->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(SetCV, SetCX);

        UK2Node_CallFunction* SetCS = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), CX + 680, 360);
        DGRBP::Connect(GetCF->FindPin(*CFN), SetCS->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkCScl->GetReturnValuePin(), SetCS->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(SetCX, SetCS);

        UK2Node_CallFunction* SetSP = DGRBP::AddCall(EG, UPrimitiveComponent::StaticClass(), TEXT("SetTranslucentSortPriority"), CX + 840, 360);
        DGRBP::Connect(GetCF->FindPin(*CFN), SetSP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SortPrio->GetReturnValuePin(), SetSP->FindPin(TEXT("NewTranslucentSortPriority")));
        DGRBP::Exec(SetCS, SetSP);

        CurAnim = SetSP;
    }

    return CurAnim;
}

} // namespace DGRCardFan
