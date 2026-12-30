#include "DGRK2ScannerScreen.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetComponent.h"
#include "Engine/SCS_Node.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ActorFunctionLibrary.h"
#include "FirstPersonStaticMeshComponent.h"
#include "FirstPersonWidgetComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Character.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "PlayerCharacter.h"
#include "PlayerCharacterID.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

UWidgetBlueprint* BuildScannerScreenWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("BuildScannerScreenWidget: missing LocBP");
        return nullptr;
    }

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScannerScreen"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScannerScreen"); return nullptr; }

    Infra::FDGRTheme Theme = Infra::FDGRTheme::LoadDefault();
    Infra::FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);

    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::HitTestInvisible);

    // Vanilla DRG LaserPointer holographic screen (500x300): bright cyan bezel + deep blue holographic CRT + top header bar
    UBorder* OuterFrame = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScannerOuterFrame"));
    OuterFrame->SetBrushColor(FLinearColor(0.06f, 0.72f, 0.96f, 1.0f));
    OuterFrame->SetPadding(FMargin(5.0f));
    if (UCanvasPanelSlot* OS = Root->AddChildToCanvas(OuterFrame)) {
        OS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        OS->SetOffsets(FMargin(0.0f));
    }

    UBorder* InnerBg = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScannerInnerBg"));
    InnerBg->SetBrushColor(FLinearColor(0.012f, 0.055f, 0.105f, 0.96f));
    InnerBg->SetPadding(FMargin(0.0f));
    OuterFrame->SetContent(InnerBg);

    UVerticalBox* ScreenVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ScannerScreenVBox"));
    InnerBg->SetContent(ScreenVBox);

    UBorder* HeaderBar = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScannerHeaderBar"));
    HeaderBar->SetBrushColor(FLinearColor(0.05f, 0.30f, 0.45f, 0.95f));
    HeaderBar->SetPadding(FMargin(10.0f, 4.0f));
    UTextBlock* TxtHeader = UI.AddTextBlock(TEXT("TxtScanHeader"), TEXT("LASER POINTER // SCAN"), 18, FLinearColor(0.75f, 0.97f, 1.0f, 1.0f), true);
    TxtHeader->SetJustification(ETextJustify::Center);
    HeaderBar->SetContent(TxtHeader);
    if (UVerticalBoxSlot* HS = ScreenVBox->AddChildToVerticalBox(HeaderBar)) {
        HS->SetHorizontalAlignment(HAlign_Fill);
    }

    UCanvasPanel* ContentCanvas = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ScannerContentCanvas"));
    if (UVerticalBoxSlot* CCS = ScreenVBox->AddChildToVerticalBox(ContentCanvas)) {
        CCS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        CCS->SetHorizontalAlignment(HAlign_Fill);
        CCS->SetVerticalAlignment(VAlign_Fill);
        CCS->SetPadding(FMargin(8.0f, 6.0f));
    }

    // Scan-in-progress indicator (visible when Count <= 0)
    UTextBlock* TxtUnknown = UI.AddTextBlock(TEXT("TxtScanUnknown"), TEXT("?"), 110, FLinearColor(0.45f, 0.95f, 1.0f, 1.0f), true);
    TxtUnknown->SetJustification(ETextJustify::Center);
    if (UCanvasPanelSlot* US = ContentCanvas->AddChildToCanvas(TxtUnknown)) {
        US->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
        US->SetAlignment(FVector2D(0.5f, 0.5f));
        US->SetOffsets(FMargin(0.0f));
        US->SetAutoSize(true);
    }

    // Revealed horizontal layout (1, 2, or 3 equal-width columns left-to-right with thin cyan dividers)
    UHorizontalBox* BoxRevealed = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoxRevealed"));
    BoxRevealed->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* BS = ContentCanvas->AddChildToCanvas(BoxRevealed)) {
        BS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        BS->SetOffsets(FMargin(0.0f));
    }

    for (int32 i = 0; i < 3; ++i) {
        if (i > 0) {
            UBorder* Div = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("ScanDiv%d"), i));
            Div->SetBrushColor(FLinearColor(0.14f, 0.72f, 0.95f, 0.55f));
            Div->SetVisibility(ESlateVisibility::Collapsed);
            USizeBox* DivBox = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("ScanDivBox%d"), i));
            DivBox->SetWidthOverride(3.0f);
            DivBox->SetContent(Div);
            DivBox->SetVisibility(ESlateVisibility::Collapsed);
            if (UHorizontalBoxSlot* DS = BoxRevealed->AddChildToHorizontalBox(DivBox)) {
                DS->SetPadding(FMargin(4.0f, 14.0f));
                DS->SetVerticalAlignment(VAlign_Fill);
            }
        }

        UVerticalBox* Col = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("ScanCol%d"), i));
        Col->SetVisibility(ESlateVisibility::Collapsed);
        if (UHorizontalBoxSlot* CS = BoxRevealed->AddChildToHorizontalBox(Col)) {
            CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            CS->SetHorizontalAlignment(HAlign_Center);
            CS->SetVerticalAlignment(VAlign_Center);
            CS->SetPadding(FMargin(4.0f, 2.0f));
        }

        UImage* Img = UI.AddImage(*FString::Printf(TEXT("ImgScanBeer%d"), i), FVector2D(120.0f, 120.0f));
        if (UVerticalBoxSlot* IS = Col->AddChildToVerticalBox(Img)) {
            IS->SetHorizontalAlignment(HAlign_Center);
            IS->SetVerticalAlignment(VAlign_Center);
            IS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
        }

        UTextBlock* Alc = UI.AddTextBlock(*FString::Printf(TEXT("TxtScanAlc%d"), i), TEXT("+0"), 42, FLinearColor::White, true);
        Alc->SetJustification(ETextJustify::Center);
        if (UVerticalBoxSlot* AS = Col->AddChildToVerticalBox(Alc)) {
            AS->SetHorizontalAlignment(HAlign_Center);
            AS->SetVerticalAlignment(VAlign_Center);
        }
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    UClass* LocClass = LocBP->GeneratedClass;

    // Event Construct: apply DGR digit font to "?" and all 3 alcohol readouts
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Infra::EmitConstructFonts(Ev, {
            { TEXT("TxtScanUnknown"), 110, 3 },
            { TEXT("TxtScanAlc0"),     42, 2 },
            { TEXT("TxtScanAlc1"),     42, 2 },
            { TEXT("TxtScanAlc2"),     42, 2 },
        }, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        Ev.End();
    }

    // SetScannerState(Count, Drink0, Alc0, Drink1, Alc1, Drink2, Alc2)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetScannerState"), Diag, {
            FK2ParamSpec::In(TEXT("Count"),  IntT),
            FK2ParamSpec::In(TEXT("Drink0"), IntT),
            FK2ParamSpec::In(TEXT("Alc0"),   IntT),
            FK2ParamSpec::In(TEXT("Drink1"), IntT),
            FK2ParamSpec::In(TEXT("Alc1"),   IntT),
            FK2ParamSpec::In(TEXT("Drink2"), IntT),
            FK2ParamSpec::In(TEXT("Alc2"),   IntT),
        });
        FK2Val Cnt = F.Param(TEXT("Count"));
        Infra::SetWidgetVisibilityIf(F, TEXT("TxtScanUnknown"), Cnt <= 0, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
        Infra::SetWidgetVisibilityIf(F, TEXT("BoxRevealed"),    Cnt > 0,  ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
        Infra::SetWidgetVisibilityIf(F, TEXT("ScanDivBox1"),    Cnt >= 2, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
        Infra::SetWidgetVisibilityIf(F, TEXT("ScanDiv1"),       Cnt >= 2, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
        Infra::SetWidgetVisibilityIf(F, TEXT("ScanDivBox2"),    Cnt >= 3, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
        Infra::SetWidgetVisibilityIf(F, TEXT("ScanDiv2"),       Cnt >= 3, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);

        const TCHAR* DrinkParams[3] = { TEXT("Drink0"), TEXT("Drink1"), TEXT("Drink2") };
        const TCHAR* AlcParams[3]   = { TEXT("Alc0"),   TEXT("Alc1"),   TEXT("Alc2")   };
        for (int32 i = 0; i < 3; ++i) {
            const FName ColN(*FString::Printf(TEXT("ScanCol%d"), i));
            const FName ImgN(*FString::Printf(TEXT("ImgScanBeer%d"), i));
            const FName AlcN(*FString::Printf(TEXT("TxtScanAlc%d"), i));
            FK2Val ShowCol = (Cnt > i);
            Infra::SetWidgetVisibilityIf(F, ColN, ShowCol, ESlateVisibility::HitTestInvisible, ESlateVisibility::Collapsed);
            F.If(ShowCol, [&] {
                FK2Val DID = F.Param(DrinkParams[i]);
                FK2Val Alc = F.Param(AlcParams[i]);
                FK2Val IconPath;
                F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                    FK2Arg::Named(TEXT("DrinkID"),         DID),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(IconPath, TEXT("IconPath")),
                });
                Infra::SetImageFromPath(F, ImgN, IconPath, false);
                FK2Val Prefix = K2Ops::SelectString(F, Alc >= 0, F.Str(TEXT("+")), F.Str(TEXT("")));
                Infra::SetTextBlockString(F, AlcN, Prefix + K2Ops::IntToString(F, Alc));
                const FEdGraphPinType ColT = FK2Emitter::PinStruct(TBaseStructure<FLinearColor>::Get());
                FK2Val ColC = F.Select(Alc >= 20, ColT,
                    [&] { return K2Ops::MakeLinearColor(F, 1.00f, 0.30f, 0.42f, 1.0f); },
                    [&] { return F.Select(Alc >= 8, ColT,
                        [&] { return K2Ops::MakeLinearColor(F, 1.00f, 0.85f, 0.36f, 1.0f); },
                        [&] { return K2Ops::MakeLinearColor(F, 0.55f, 1.00f, 0.82f, 1.0f); }); });
                Infra::SetTextColor(F, AlcN, ColC);
            });
        }
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

void AddShotGlassV12SCSAndVars(UBlueprint* BP, UWidgetBlueprint* ScannerWBP, USkeletalMesh* ShotMesh, FK2Diag& Diag) {
    if (!BP || !BP->SimpleConstructionScript) return;
    USCS_Node* RootNode = BP->SimpleConstructionScript->FindSCSNode(TEXT("Root"));
    USCS_Node* FPSkelNode = BP->SimpleConstructionScript->FindSCSNode(TEXT("FPSkelPropMesh"));
    USCS_Node* TPSkelNode = BP->SimpleConstructionScript->FindSCSNode(TEXT("TPSkelPropMesh"));

    auto InitScannerWC = [&](const TCHAR* Name, USCS_Node* Parent, bool bFP) {
        UClass* WCClass = bFP ? UFirstPersonWidgetComponent::StaticClass() : UWidgetComponent::StaticClass();
        USCS_Node* N = DGRBP::AddSCSComponent(BP, WCClass, Name, Parent ? Parent : RootNode);
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(N->ComponentTemplate)) {
            if (ScannerWBP && ScannerWBP->GeneratedClass) {
                WC->SetWidgetClass(TSubclassOf<UUserWidget>(ScannerWBP->GeneratedClass.Get()));
            }
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetDrawSize(FVector2D(500.0f, 300.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetTwoSided(true);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetGenerateOverlapEvents(false);
            WC->SetCastShadow(false);
            WC->SetOnlyOwnerSee(bFP);
            WC->SetOwnerNoSee(!bFP);
            // Exact vanilla DRG WPN_LaserPointer FirstPersonWidget_GEN_VARIABLE transform
            WC->SetRelativeLocation(FVector(0.0001f, -10.1926f, 22.1394f));
            WC->SetRelativeRotation(FRotator(11.9698f, -89.9991f, 0.0002f));
            WC->SetRelativeScale3D(FVector(0.02f, 0.02f, 0.02f));
            WC->SetVisibility(false, true);
        }
    };
    InitScannerWC(TEXT("FPScannerWidget"), FPSkelNode, true);
    InitScannerWC(TEXT("TPScannerWidget"), TPSkelNode, false);

    // v1.3.0 Engineer LaserPointer straight cyan laser beam attached to scanner body (rotates strictly with hand!)
    UStaticMesh* CylSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UMaterialInterface* LaserMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ScannerLaser.M_DGR_ScannerLaser"));
    auto InitLaser = [&](const TCHAR* Name, USCS_Node* Parent, bool bFP) {
        UClass* CompCls = bFP ? UFirstPersonStaticMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass();
        USCS_Node* N = DGRBP::AddSCSComponent(BP, CompCls, Name, Parent ? Parent : RootNode);
        if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(N->ComponentTemplate)) {
            if (CylSM) C->SetStaticMesh(CylSM);
            if (LaserMat) C->SetMaterial(0, LaserMat);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCastShadow(false);
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetRelativeLocation(FVector(0.0f, 76.0f, 11.0f));
            C->SetRelativeRotation(FRotator(0.0f, 0.0f, 90.0f));
            C->SetRelativeScale3D(FVector(0.008f, 0.008f, 1.45f));
            C->SetVisibility(false, true);
        }
    };
    InitLaser(TEXT("FPSkelLaser"), FPSkelNode, true);
    InitLaser(TEXT("TPSkelLaser"), TPSkelNode, false);

    USCS_Node* FlyN = DGRBP::AddSCSComponent(BP, USkeletalMeshComponent::StaticClass(), TEXT("FlyShotMesh"), RootNode);
    if (USkeletalMeshComponent* C = Cast<USkeletalMeshComponent>(FlyN->ComponentTemplate)) {
        if (ShotMesh) C->SetSkeletalMesh(ShotMesh);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetSimulatePhysics(false);
        C->SetCastShadow(false);
        C->SetVisibility(false, true);
    }

    auto AddV = [&](FName N, const FEdGraphPinType& T, const TCHAR* Def = TEXT("")) {
        FK2VarSpec S; S.DefaultValue = Def;
        FK2Emitter::AddVariable(BP, N, T, S, Diag);
    };
    AddV(TEXT("bScoutGlassFlying"), FK2Emitter::PinBool(),   TEXT("false"));
    AddV(TEXT("ScoutFlyElapsed"),   FK2Emitter::PinFloat(),  TEXT("0.0"));
    AddV(TEXT("ScoutFlyStart"),     FK2Emitter::PinStruct(TBaseStructure<FVector>::Get()), TEXT(""));
}

void EmitShotGlassV12Functions(UBlueprint* BP, UWidgetBlueprint* ScannerWBP, FK2Diag& Diag) {
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();
    UClass* ScanWCls = (ScannerWBP && ScannerWBP->GeneratedClass) ? ScannerWBP->GeneratedClass : UUserWidget::StaticClass();

    // SetScannerScreenState(Count, Drink0, Alc0, Drink1, Alc1, Drink2, Alc2) — NetMulticast so all MP clients see live scanner screen
    constexpr uint32 kNetMulticastRel = FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable;
    {
        FK2Builder F = FK2Builder::BeginCustomEvent(BP, TEXT("SetScannerScreenState"), Diag, {
            FK2ParamSpec::In(TEXT("Count"),  IntT),
            FK2ParamSpec::In(TEXT("Drink0"), IntT), FK2ParamSpec::In(TEXT("Alc0"), IntT),
            FK2ParamSpec::In(TEXT("Drink1"), IntT), FK2ParamSpec::In(TEXT("Alc1"), IntT),
            FK2ParamSpec::In(TEXT("Drink2"), IntT), FK2ParamSpec::In(TEXT("Alc2"), IntT),
        }, kNetMulticastRel);
        for (const TCHAR* WCN : { TEXT("FPScannerWidget"), TEXT("TPScannerWidget") }) {
            FK2Val WC = F.Var(WCN);
            F.If(WC.IsValidObj(), [&] {
                FK2Val UW = F.CallOn(WC, UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
                F.TryCast(UW, ScanWCls, [&](const FK2Val& SW) {
                    F.CallOn(SW, ScanWCls, TEXT("SetScannerState"), {
                        FK2Arg::Named(TEXT("Count"),  F.Param(TEXT("Count"))),
                        FK2Arg::Named(TEXT("Drink0"), F.Param(TEXT("Drink0"))),
                        FK2Arg::Named(TEXT("Alc0"),   F.Param(TEXT("Alc0"))),
                        FK2Arg::Named(TEXT("Drink1"), F.Param(TEXT("Drink1"))),
                        FK2Arg::Named(TEXT("Alc1"),   F.Param(TEXT("Alc1"))),
                        FK2Arg::Named(TEXT("Drink2"), F.Param(TEXT("Drink2"))),
                        FK2Arg::Named(TEXT("Alc2"),   F.Param(TEXT("Alc2"))),
                    });
                });
            });
        }
        F.End();
    }

    // StartScoutGlassFlight(SlotIdx) — NetMulticast: launches FlyShotMesh from tray slot 0/1/2 toward dwarf's left hand
    {
        FK2Builder F = FK2Builder::BeginCustomEvent(BP, TEXT("StartScoutGlassFlight"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIdx"), IntT),
        }, kNetMulticastRel);
        FK2Val SIdx = F.Param(TEXT("SlotIdx"));
        // BP_DGR_BarCounter has Yaw = -180 deg, so Slot 0 (+24 local) -> -24 world X, Slot 2 (-24 local) -> +24 world X
        FK2Val OffX = K2Ops::SelectFloat(F, SIdx == 0, F.Float(-24.0f),
                      K2Ops::SelectFloat(F, SIdx == 2, F.Float(24.0f), F.Float(0.0f)));
        FK2Val StartLoc = K2Ops::MakeVector(F, F.Float(2312.6f) + OffX, F.Float(-693.6f), F.Float(-599.7f));
        F.Set(TEXT("ScoutFlyStart"),     StartLoc);
        F.Set(TEXT("ScoutFlyElapsed"),   F.Float(0.0f));
        F.Set(TEXT("bScoutGlassFlying"), true);
        FK2Val FM = F.Var(TEXT("FlyShotMesh"));
        F.If(FM.IsValidObj(), [&] {
            // v1.3.0: Roll=180 matches upright SK_DGR_ShotGlass orientation in hands (fixes upside-down flying shot!)
            F.CallOn(FM, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocationAndRotation"), {
                FK2Arg::Named(TEXT("NewLocation"), StartLoc),
                FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, F.Float(0.0f), F.Float(0.0f), F.Float(180.0f))),
                FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
            });
            K2Ops::SetComponentVisibility(F, FM, F.Bool(true));
        });
        F.End();
    }

    // StopScoutGlassFlight() — guarantees flying shot glass is hidden strictly before left-hand catch/drink
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopScoutGlassFlight"), Diag);
        F.Set(TEXT("bScoutGlassFlying"), false);
        F.If(F.Var(TEXT("FlyShotMesh")).IsValidObj(), [&] {
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlyShotMesh")), F.Bool(false));
        });
        F.End();
    }

    // TickScoutGlassFlight(DeltaSeconds) — smooth 0.28s arc from tray glass to left hand
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TickScoutGlassFlight"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        F.If(F.Var(TEXT("bScoutGlassFlying")), [&] {
            F.Set(TEXT("ScoutFlyElapsed"), F.Var(TEXT("ScoutFlyElapsed")) + F.Param(TEXT("DeltaSeconds")));
            FK2Val T = K2Ops::ClampFloat(F, F.Var(TEXT("ScoutFlyElapsed")) / F.Float(0.28f), F.Float(0.0f), F.Float(1.0f));
            FK2Val Ch = F.Var(TEXT("AttachedCharacter"));
            F.IfElse(F.BoolAnd(T < 1.0f, Ch.IsValidObj()), [&] {
                FK2Val TPM = F.ExtGet(Ch, ACharacter::StaticClass(), TEXT("Mesh"));
                F.If(TPM.IsValidObj(), [&] {
                    FK2Val EndLoc = F.CallOn(TPM, USceneComponent::StaticClass(), TEXT("GetSocketLocation"), {
                        FK2Arg::Named(TEXT("InSocketName"), F.Var(TEXT("SocketNameL"))),
                    });
                    FK2Val BaseLoc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("VLerp"), {
                        FK2Arg::Named(TEXT("A"),     F.Var(TEXT("ScoutFlyStart"))),
                        FK2Arg::Named(TEXT("B"),     EndLoc),
                        FK2Arg::Named(TEXT("Alpha"), T),
                    });
                    FK2Val ArcZ = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Sin"), { T * 3.14159265f }) * 10.0f;
                    FK2Val Pos  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), {
                        BaseLoc, K2Ops::MakeVector(F, F.Float(0.0f), F.Float(0.0f), ArcZ),
                    });
                    F.CallOn(F.Var(TEXT("FlyShotMesh")), USceneComponent::StaticClass(), TEXT("K2_SetWorldLocation"), {
                        FK2Arg::Named(TEXT("NewLocation"), Pos),
                        FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                        FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                    });
                });
            }, [&] {
                F.Set(TEXT("bScoutGlassFlying"), false);
                K2Ops::SetComponentVisibility(F, F.Var(TEXT("FlyShotMesh")), F.Bool(false));
            });
        });
        F.End();
    }
}

void EmitSeatControllerClassHelpers(UBlueprint* BP, FK2Diag& Diag) {
    const FEdGraphPinType NameT  = FK2Emitter::PinName();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType CharT  = FK2Emitter::PinObject(APlayerCharacter::StaticClass());

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveClassGesture"), Diag, {
            FK2ParamSpec::In(TEXT("BaseGesture"), NameT),
            FK2ParamSpec::In(TEXT("TargetChar"),  CharT),
            FK2ParamSpec::Out(TEXT("EffectiveGesture"), NameT),
        });
        F.Local(TEXT("L_Out"), F.Param(TEXT("BaseGesture")));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        FK2Val BG = F.Param(TEXT("BaseGesture"));
        FK2Val IsChk0 = (BG == F.Name(TEXT("Check_0")));
        FK2Val IsChk1 = (BG == F.Name(TEXT("Check_1")));
        FK2Val IsChk2 = (BG == F.Name(TEXT("Check_2")));
        FK2Val AnyChk = F.BoolOr(F.BoolOr(BG == F.Name(TEXT("Check")), IsChk0), F.BoolOr(IsChk1, IsChk2));
        F.If(AnyChk, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Check"))); });
        FK2Val IsCh0 = (BG == F.Name(TEXT("Cheers_0")));
        FK2Val IsCh1 = (BG == F.Name(TEXT("Cheers_1")));
        FK2Val IsCh2 = (BG == F.Name(TEXT("Cheers_2")));
        FK2Val AnyCh = F.BoolOr(F.BoolOr(BG == F.Name(TEXT("Cheers")), IsCh0), F.BoolOr(IsCh1, IsCh2));
        F.If(AnyCh, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Cheers"))); });
        F.If(Ch.IsValidObj(), [&] {
            FK2Val CID = F.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), {
                FK2Arg::Named(TEXT("Character"), Ch),
            });
            F.If(CID.IsValidObj(), [&] {
                FK2Val AID = F.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID"));
                F.If(F.BoolAnd(AnyChk, K2Ops::StringContains(F, AID, F.Str(TEXT("Driller")))), [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Driller"))); });
                F.If(F.BoolAnd(AnyChk, K2Ops::StringContains(F, AID, F.Str(TEXT("Engineer")))), [&] {
                    F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Engineer_C")));
                    F.If(IsChk0, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Engineer_L"))); });
                    F.If(IsChk2, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Engineer_R"))); });
                });
                F.If(F.BoolAnd(AnyCh, K2Ops::StringContains(F, AID, F.Str(TEXT("Scout")))), [&] {
                    F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Scout_C")));
                    F.If(IsCh0, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Scout_L"))); });
                    F.If(IsCh2, [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Scout_R"))); });
                });
                F.If(F.BoolAnd(BG == F.Name(TEXT("Breakthrough")), K2Ops::StringContains(F, AID, F.Str(TEXT("Gunner")))), [&] { F.Set(TEXT("L_Out"), F.Name(TEXT("Class_Gunner"))); });
            });
        });
        F.Set(TEXT("EffectiveGesture"), F.Var(TEXT("L_Out")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetBreakthroughStrikeDelay"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::Out(TEXT("DelaySeconds"), FloatT),
        });
        F.Local(TEXT("L_Delay"), F.Float(1.15f));
        FK2Val Ch = F.Param(TEXT("TargetChar"));
        F.If(Ch.IsValidObj(), [&] {
            FK2Val CID = F.Call(UActorFunctionLibrary::StaticClass(), TEXT("GetCharacterIDFromCharacter"), {
                FK2Arg::Named(TEXT("Character"), Ch),
            });
            F.If(CID.IsValidObj(), [&] {
                F.If(K2Ops::StringContains(F, F.ExtGet(CID, UPlayerCharacterID::StaticClass(), TEXT("AnalyticsID")), F.Str(TEXT("Gunner"))), [&] {
                    F.Set(TEXT("L_Delay"), F.Float(1.80f));
                });
            });
        });
        F.Set(TEXT("DelaySeconds"), F.Var(TEXT("L_Delay")));
        F.End();
    }
}

void EmitScoutCableAimV13(FK2Builder& F, const FK2Val& PropId) {
    FK2Val IsScout = F.BoolOr(F.BoolOr(PropId == F.Name(TEXT("Class_Scout")),   PropId == F.Name(TEXT("Class_Scout_L"))),
                              F.BoolOr(PropId == F.Name(TEXT("Class_Scout_C")), PropId == F.Name(TEXT("Class_Scout_R"))));
    F.If(IsScout, [&] {
        FK2Val CabMat = F.LoadAsset(F.Str(TEXT("/Game/WeaponsNTools/GrapplingGun/Materials/M_Grapplinggun_Cable.M_Grapplinggun_Cable")), UMaterialInterface::StaticClass());
        FK2Val OffX   = K2Ops::SelectFloat(F, PropId == F.Name(TEXT("Class_Scout_L")), F.Float(-24.0f),
                        K2Ops::SelectFloat(F, PropId == F.Name(TEXT("Class_Scout_R")), F.Float(24.0f), F.Float(0.0f)));
        FK2Val Target = K2Ops::MakeVector(F, F.Float(2312.6f) + OffX, F.Float(-693.6f), F.Float(-599.7f));
        for (int32 k = 0; k < 2; ++k) {
            FK2Val Cab = F.Var(k == 0 ? TEXT("FPSkelCable") : TEXT("TPSkelCable"));
            FK2Val Par = F.Var(k == 0 ? TEXT("FPSkelPropMesh") : TEXT("TPSkelPropMesh"));
            F.If(CabMat.IsValidObj(), [&] {
                F.CallOn(Cab, UPrimitiveComponent::StaticClass(), TEXT("SetMaterial"), { F.Int(0), CabMat });
            });
            FK2Val Start = F.CallOn(Par, USceneComponent::StaticClass(), TEXT("GetSocketLocation"), {
                FK2Arg::Named(TEXT("InSocketName"), F.Name(TEXT("Muzzle"))),
            });
            FK2Val Mid = (Start + Target) * 0.5f;
            FK2Val Dist = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), {
                FK2Arg::Named(TEXT("v1"), Start), FK2Arg::Named(TEXT("v2"), Target),
            });
            FK2Val Look = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), {
                FK2Arg::Named(TEXT("Start"), Start), FK2Arg::Named(TEXT("Target"), Target),
            });
            FK2Val Rot = K2Ops::MakeRotator(F, Look.Field(TEXT("Pitch")) - 90.0f, Look.Field(TEXT("Yaw")), Look.Field(TEXT("Roll")));
            F.CallOn(Cab, USceneComponent::StaticClass(), TEXT("K2_SetWorldLocationAndRotation"), {
                FK2Arg::Named(TEXT("NewLocation"), Mid),
                FK2Arg::Named(TEXT("NewRotation"), Rot),
                FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
            });
            F.CallOn(Cab, USceneComponent::StaticClass(), TEXT("SetWorldScale3D"), {
                FK2Arg::Named(TEXT("NewScale"), K2Ops::MakeVector(F, F.Float(0.022f), F.Float(0.022f), K2Ops::FMax(F, Dist / 100.0f, F.Float(0.10f)))),
            });
            K2Ops::SetComponentVisibility(F, Cab, F.Bool(true));
        }
    });
}

} // namespace DGRK2
