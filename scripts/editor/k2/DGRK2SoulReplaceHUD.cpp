#include "DGRK2SoulReplaceHUD.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRMaterialBuilder.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

UMaterial* GetOrCreateSoulSpriteUIMaterial(FString& OutErr) {
    const FString FullPath = TEXT("/Game/DGR_Mod/UI/M_DGR_SoulSprite_UI.M_DGR_SoulSprite_UI");
    if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *FullPath)) {
        if (Existing->MaterialDomain == MD_UI) return Existing;
    }

    FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/UI"), TEXT("M_DGR_SoulSprite_UI"), OutErr, true)) {
        return nullptr;
    }
    MB.Mat->MaterialDomain = MD_UI;
    MB.Mat->BlendMode = BLEND_Translucent;

    FSubUVSamplerResult Sub = MB.BuildSubUVSampler(TEXT("SubUVTex"), 0.006f);
    Sub.ColsParam->DefaultValue = 5.0f;
    Sub.RowsParam->DefaultValue = 5.0f;
    if (UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_GHOST_A.T_DGR_SubUV_PF_GHOST_A"))) {
        Sub.TextureSample->Texture = DefTex;
    }
    MB.Mat->EmissiveColor.Connect(0, Sub.TextureSample);
    MB.Mat->Opacity.Connect(4, Sub.TextureSample);
    return Cast<UMaterial>(MB.FinalizeAndSave(OutErr));
}

} // namespace

UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass || !BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP or BattleMathBP in BuildSoulReplaceHUDSkeleton");
        return nullptr;
    }

    UMaterial* SoulUIMat = GetOrCreateSoulSpriteUIMaterial(OutErr);
    if (!SoulUIMat) return nullptr;

    UTexture2D* ObiNormL = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiNormR = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* CoinTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));

    FK2Diag Diag;
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SoulReplaceHUD"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create W_DGR_SoulReplaceHUD");
        return nullptr;
    }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);

    // Transparent full-screen container (no dark backdrop covering DRG world or 3D hands)
    UCanvasPanel* ModalOverlay = UI.Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ModalOverlay"));
    ModalOverlay->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(ModalOverlay)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }

    // 1. Floating animated Soul Ghost sprite
    UImage* ImgSoulGhost = UI.AddImage(TEXT("ImgSoulGhost"), FVector2D(360.0f, 360.0f));
    ImgSoulGhost->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* GS = ModalOverlay->AddChildToCanvas(ImgSoulGhost)) {
        GS->SetAnchors(FAnchors(0.5f, 0.42f, 0.5f, 0.42f));
        GS->SetAlignment(FVector2D(0.5f, 0.5f));
        GS->SetOffsets(FMargin(0.0f, 0.0f, 360.0f, 360.0f));
    }

    // 2. Bottom-center DGR Dialogue Box
    UBorder* DialogueBox = UI.AddCanvasBorder(ModalOverlay, TEXT("DialogueBox"),
        FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(0.0f, -190.0f, 760.0f, 148.0f),
        FVector2D(0.5f, 1.0f), FLinearColor(0.03f, 0.02f, 0.05f, 0.84f), false, FMargin(28.0f, 16.0f), false);
    UVerticalBox* DiagVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogueVBox"));
    DialogueBox->SetContent(DiagVBox);

    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtTitle"), TEXT("SOUL"), 24, FLinearColor(1.0f, 0.82f, 0.32f, 1.0f), true))) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    UTextBlock* TxtSoulDesc = UI.AddTextBlock(TEXT("TxtSoulDesc"), TEXT(""), 17, FLinearColor(0.95f, 0.94f, 0.98f, 1.0f), true);
    TxtSoulDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(TxtSoulDesc)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Compact Quick-Effect Info Card
    UBorder* QuickCard = UI.AddCanvasBorder(ModalOverlay, TEXT("QuickEffectCard"),
        FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FMargin(396.0f, -190.0f, 340.0f, 148.0f),
        FVector2D(0.0f, 1.0f), FLinearColor(0.05f, 0.04f, 0.09f, 0.88f), false, FMargin(18.0f, 14.0f), false);
    UVerticalBox* QuickVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuickVBox"));
    QuickCard->SetContent(QuickVBox);

    UTextBlock* TxtShortEffect = UI.AddTextBlock(TEXT("TxtShortEffect"), TEXT(""), 19, FLinearColor(0.55f, 1.0f, 0.72f, 1.0f), true);
    TxtShortEffect->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtShortEffect)) VS->SetPadding(FMargin(0, 0, 0, 8));
    UTextBlock* TxtIncoming = UI.AddTextBlock(TEXT("TxtIncomingSoul"), TEXT(""), 15, FLinearColor(0.82f, 0.86f, 0.94f, 1.0f), true);
    TxtIncoming->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtIncoming)) VS->SetPadding(FMargin(0, 0, 0, 6));
    QuickVBox->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtCoinsInfo"), TEXT(""), 15, FLinearColor(1.0f, 0.88f, 0.42f, 1.0f), true));

    // 4. DGR Hand Choice Obi Banners (Left = Refuse; Right = Absorb + coin price)
    auto MakeHandObi = [&](bool bLeft, const TCHAR* RootN, const TCHAR* ImgN, const TCHAR* TxtN, const TCHAR* BtnN, UTexture2D* NormTex) {
        UOverlay* Box = UI.Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), RootN);
        if (UCanvasPanelSlot* S = ModalOverlay->AddChildToCanvas(Box)) {
            S->SetAnchors(bLeft ? FAnchors(0.0f, 1.0f, 0.0f, 1.0f) : FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
            S->SetAlignment(bLeft ? FVector2D(0.0f, 1.0f) : FVector2D(1.0f, 1.0f));
            S->SetOffsets(FMargin(bLeft ? 90.0f : -90.0f, -18.0f, 440.0f, 148.0f));
        }
        UImage* Img = UI.AddImage(ImgN, FVector2D(430.0f, 98.0f), NormTex);
        Img->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UOverlaySlot* OS = Box->AddChildToOverlay(Img)) {
            OS->SetHorizontalAlignment(HAlign_Center);
            OS->SetVerticalAlignment(VAlign_Center);
        }

        UVerticalBox* Cnt = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), bLeft ? TEXT("LeftObiCnt") : TEXT("RightObiCnt"));
        Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        Cnt->RenderTransform.Angle = bLeft ? 4.0f : -4.0f;
        if (UOverlaySlot* CS = Box->AddChildToOverlay(Cnt)) {
            CS->SetHorizontalAlignment(HAlign_Center);
            CS->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* TB = UI.AddTextBlock(TxtN, bLeft ? TEXT("Refuse") : TEXT("Absorb"), 26, Theme.White, true);
        TB->SetJustification(ETextJustify::Center);
        if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(TB)) TS->SetHorizontalAlignment(HAlign_Center);

        if (!bLeft) {
            UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoxAbsorbCoin"));
            if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) {
                CRS->SetHorizontalAlignment(HAlign_Center);
                CRS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
            }
            if (UHorizontalBoxSlot* IS = CoinRow->AddChildToHorizontalBox(UI.AddImage(TEXT("ImgAbsorbCoin"), FVector2D(30.0f, 30.0f), CoinTex))) {
                IS->SetVerticalAlignment(VAlign_Center);
            }
            if (UHorizontalBoxSlot* PS = CoinRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtAbsorbPrice"), TEXT("50"), 22, FLinearColor(1.0f, 0.86f, 0.42f, 1.0f), true))) {
                PS->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
                PS->SetVerticalAlignment(VAlign_Center);
            }
        }

        UButton* Btn = UI.AddInvisibleButton(BtnN);
        if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) {
            BS->SetHorizontalAlignment(HAlign_Fill);
            BS->SetVerticalAlignment(VAlign_Fill);
        }
    };
    MakeHandObi(true,  TEXT("BoxHandLeft"),  TEXT("ImgObiLeft"),  TEXT("TxtCancel"),        TEXT("BtnCancel"),        ObiNormL);
    MakeHandObi(false, TEXT("BoxHandRight"), TEXT("ImgObiRight"), TEXT("TxtConfirmAbsorb"), TEXT("BtnConfirmAbsorb"), ObiNormR);

    // 5. SoulCap Replacement Slot Panel
    UBorder* RepPanel = UI.AddCanvasBorder(ModalOverlay, TEXT("ReplaceSlotsPanel"),
        FAnchors(1.0f, 0.5f, 1.0f, 0.5f), FMargin(-42.0f, -40.0f, 430.0f, 360.0f),
        FVector2D(1.0f, 0.5f), FLinearColor(0.05f, 0.04f, 0.09f, 0.90f), false, FMargin(16.0f, 12.0f), false);
    RepPanel->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* RepVBox = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ReplaceVBox"));
    RepPanel->SetContent(RepVBox);
    if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtReplaceHeader"), TEXT("SELECT SLOT TO REPLACE"), 18, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f), true))) {
        VS->SetPadding(FMargin(0, 0, 0, 8));
    }
    for (int32 i = 0; i < 7; ++i) {
        UButton* Btn = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnSlot%d"), i));
        Btn->SetBackgroundColor(FLinearColor(0.14f, 0.11f, 0.20f, 0.95f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        Btn->SetContent(UI.AddTextBlock(*FString::Printf(TEXT("TxtSlot%d"), i), TEXT("Slot"), 16, FLinearColor(0.95f, 0.96f, 1.0f, 1.0f), true));
        if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(Btn)) {
            VS->SetPadding(FMargin(0, 0, 0, 6));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    UI.MarkAllVariables();

    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"),     FK2Emitter::PinObject(AActor::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("PendingSpotIndex"), FK2Emitter::PinInt(),   { TEXT("-1") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("PendingSoulRow"),   FK2Emitter::PinName(),  { TEXT("") },      Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CurrentSlotCount"), FK2Emitter::PinInt(),   { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CurrentSoulRows"),  FK2Emitter::PinArray(FK2Emitter::PinName()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bModalVisible"),    FK2Emitter::PinBool(),  { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostAnimTime"),    FK2Emitter::PinFloat(), { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostFrames"),      FK2Emitter::PinInt(),   { TEXT("24") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostFPS"),         FK2Emitter::PinFloat(), { TEXT("24.0") },  Diag);
    FK2Emitter::AddVariable(WBP, TEXT("GhostMID"),         FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), {}, Diag);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UClass* MathClass    = BattleMathBP->GeneratedClass;

    // 1. OpenReplaceModal(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("OpenReplaceModal"), Diag, {
            FK2ParamSpec::In(TEXT("SpotIndex"),       FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("IncomingSoulRow"), FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("IncomingPrice"),   FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("PlayerCoins"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bNeedsReplace"),   FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("CurrentRows"),     FK2Emitter::PinArray(FK2Emitter::PinName())),
        });
        F.Set(TEXT("PendingSpotIndex"), F.Param(TEXT("SpotIndex")));
        F.Set(TEXT("PendingSoulRow"),   F.Param(TEXT("IncomingSoulRow")));
        F.Set(TEXT("CurrentSoulRows"),  F.Param(TEXT("CurrentRows")));
        F.Set(TEXT("CurrentSlotCount"), F.ArrLen(F.Param(TEXT("CurrentRows"))));
        F.Set(TEXT("GhostAnimTime"),    0.0f);
        F.Set(TEXT("bModalVisible"),    true);

        // Load animated Ghost SubUV sprite into GhostMID
        F.If(!F.Var(TEXT("GhostMID")).IsValidObj(), [&] {
            FK2Val NewM = F.Call(UKismetMaterialLibrary::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                FK2Arg::Named(TEXT("Parent"), F.Obj(SoulUIMat, UMaterialInterface::StaticClass())),
            });
            F.Set(TEXT("GhostMID"), NewM);
        });
        FK2Val bSpOk, IconId;
        F.Call(CatalogClass, TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Out(bSpOk,  TEXT("bFound")),
            FK2Arg::Out(IconId, TEXT("IconFlipbookID")),
        });
        F.If(bSpOk, [&] {
            FK2Val FbOk, AtlasPath, Cols, Rows, Frames, Fps;
            F.Call(MathClass, TEXT("GetFlipbookMetadata"), {
                FK2Arg::Named(TEXT("FlipbookRowName"), StringToName(F, IconId)),
                FK2Arg::Out(FbOk, TEXT("bFound")),       FK2Arg::Out(AtlasPath, TEXT("AtlasTexture")),
                FK2Arg::Out(Cols, TEXT("Cols")),         FK2Arg::Out(Rows, TEXT("Rows")),
                FK2Arg::Out(Frames, TEXT("FrameCount")), FK2Arg::Out(Fps, TEXT("FPS")),
            });
            F.IfAnd({ [&] { return FbOk; }, [&] { return F.Var(TEXT("GhostMID")).IsValidObj(); } }, [&] {
                F.Set(TEXT("GhostFrames"), Frames);
                F.Set(TEXT("GhostFPS"),    Fps);
                FK2Val Tex = F.LoadAsset(AtlasPath, UTexture2D::StaticClass());
                F.If(Tex.IsValidObj(), [&] { SetMIDTexture(F, F.Var(TEXT("GhostMID")), TEXT("SubUVTex"), Tex); });
                SetMIDScalar(F, F.Var(TEXT("GhostMID")), TEXT("Cols"), IntToFloat(F, Cols));
                SetMIDScalar(F, F.Var(TEXT("GhostMID")), TEXT("Rows"), IntToFloat(F, Rows));
                F.CallOn(F.Var(TEXT("ImgSoulGhost")), UImage::StaticClass(), TEXT("SetBrushFromMaterial"), { F.Var(TEXT("GhostMID")) });
            });
        });

        FK2Val LocRepTitle, LocRefuse, LocAbsorb, LocFree, LocNoCoins, LocBalPref, LocNoSlot, LocSlotsPref;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(LocRepTitle,  TEXT("ReplaceModalTitle")),
            FK2Arg::Out(LocRefuse,    TEXT("RefuseLabel")),
            FK2Arg::Out(LocAbsorb,    TEXT("AbsorbShortLabel")),
            FK2Arg::Out(LocFree,      TEXT("FreeShortLabel")),
            FK2Arg::Out(LocNoCoins,   TEXT("NotEnoughCoinsLabel")),
            FK2Arg::Out(LocBalPref,   TEXT("CoinsBalancePrefix")),
            FK2Arg::Out(LocNoSlot,    TEXT("NoSlotLabel")),
            FK2Arg::Out(LocSlotsPref, TEXT("SlotsPrefix")),
        });
        FK2Val IncName, IncMain, IncSub, ShortEff, bIsPassive;
        F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(IncName, TEXT("SoulName")),
            FK2Arg::Out(IncMain, TEXT("DescMain")),
            FK2Arg::Out(IncSub,  TEXT("DescSub")),
        });
        F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(ShortEff,   TEXT("ShortEffect")),
            FK2Arg::Out(bIsPassive, TEXT("bIsPassiveSlot")),
        });

        SetTextBlockString(F, TEXT("TxtTitle"),        IncName);
        SetTextBlockString(F, TEXT("TxtSoulDesc"),     IncMain);
        SetTextBlockString(F, TEXT("TxtShortEffect"),  ShortEff);
        SetTextBlockString(F, TEXT("TxtIncomingSoul"), IncSub);

        FK2Val SlotNote = SelectString(F, bIsPassive, LocSlotsPref + IntToString(F, F.Var(TEXT("CurrentSlotCount"))), LocNoSlot);
        SetTextBlockString(F, TEXT("TxtCoinsInfo"), LocBalPref + IntToString(F, F.Param(TEXT("PlayerCoins"))) + TEXT("  |  ") + SlotNote);
        SetTextBlockString(F, TEXT("TxtCancel"),        LocRefuse);
        SetTextBlockString(F, TEXT("TxtReplaceHeader"), LocRepTitle);

        FK2Val CanAfford = F.Param(TEXT("PlayerCoins")) >= F.Param(TEXT("IncomingPrice"));
        if (ObiNormL) F.CallOn(F.Var(TEXT("ImgObiLeft")),  UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormL, UTexture2D::StaticClass()), F.Bool(false) });
        if (ObiNormR) F.CallOn(F.Var(TEXT("ImgObiRight")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormR, UTexture2D::StaticClass()), F.Bool(false) });

        F.IfElse(F.Param(TEXT("bNeedsReplace")), [&] {
            SetWidgetVisibility(F, TEXT("BoxHandRight"),      ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("ReplaceSlotsPanel"), ESlateVisibility::Visible);
            for (int32 i = 0; i < 7; ++i) {
                const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
                const FName TxtN(*FString::Printf(TEXT("TxtSlot%d"), i));
                F.IfElse(F.Int(i) < F.Var(TEXT("CurrentSlotCount")), [&] {
                    SetWidgetVisibility(F, BtnN, ESlateVisibility::Visible);
                    SetWidgetEnabled(F, BtnN, CanAfford);
                    FK2Val RowN = F.ArrGet(F.Param(TEXT("CurrentRows")), i);
                    FK2Val SName, SShort;
                    F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SName, TEXT("SoulName")),
                    });
                    F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SShort, TEXT("ShortEffect")),
                    });
                    SetTextBlockString(F, TxtN, F.Str(FString::Printf(TEXT("[%d] "), i + 1)) + SName + TEXT(" — ") + SShort);
                }, [&] {
                    SetWidgetVisibility(F, BtnN, ESlateVisibility::Collapsed);
                });
            }
        }, [&] {
            SetWidgetVisibility(F, TEXT("ReplaceSlotsPanel"), ESlateVisibility::Collapsed);
            SetWidgetVisibility(F, TEXT("BoxHandRight"),      ESlateVisibility::Visible);
            SetWidgetEnabled(F, TEXT("BtnConfirmAbsorb"), CanAfford);
            SetTextBlockString(F, TEXT("TxtConfirmAbsorb"), SelectString(F, CanAfford, LocAbsorb, LocNoCoins));
            SetTextBlockString(F, TEXT("TxtAbsorbPrice"), SelectString(F, F.Param(TEXT("IncomingPrice")) > 0,
                IntToString(F, F.Param(TEXT("IncomingPrice"))), LocFree));
        });

        SetWidgetVisibility(F, TEXT("ModalOverlay"), ESlateVisibility::Visible);
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.If(PC.IsValidObj(), [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(true));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), {
                FK2Arg::Named(TEXT("PlayerController"), PC),
                FK2Arg::Named(TEXT("InWidgetToFocus"), F.Self()),
            });
        });
        F.End();
    }

    // 2. CloseReplaceModal() stub (replaced in FinalizeSoulReplaceHUD)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), -1);
        F.Set(TEXT("PendingSoulRow"),   FName(NAME_None));
        F.Set(TEXT("bModalVisible"),    false);
        SetWidgetVisibility(F, TEXT("ModalOverlay"), ESlateVisibility::Collapsed);
        F.End();
    }

    // 3. Tick: animate Ghost SubUV sprite
    {
        FK2Builder Tk = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Tk.IfAnd({
            [&] { return Tk.Var(TEXT("bModalVisible")); },
            [&] { return Tk.Var(TEXT("GhostMID")).IsValidObj(); },
        }, [&] {
            Tk.Set(TEXT("GhostAnimTime"), Tk.Var(TEXT("GhostAnimTime")) + Tk.Param(TEXT("InDeltaTime")));
            FK2Val MaxF = MaxInt(Tk, Tk.Var(TEXT("GhostFrames")), Tk.Int(1));
            FK2Val Fr = FloorFloat(Tk, Tk.Var(TEXT("GhostAnimTime")) * Tk.Var(TEXT("GhostFPS"))) % MaxF;
            SetMIDScalar(Tk, Tk.Var(TEXT("GhostMID")), TEXT("FrameIndex"), IntToFloat(Tk, Fr));
        });
        Tk.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return WBP;
}

bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeSoulReplaceHUD");
        return false;
    }

    UTexture2D* ObiNormL = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiFocL  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L"));
    UTexture2D* ObiNormR = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* ObiFocR  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R"));

    FK2Diag Diag;
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SendInspectHand"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), FK2Emitter::PinName()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            if (BridgeClass->FindFunctionByName(TEXT("Server_SetSoulInspectHandState"))) {
                F.CallOn(Br, BridgeClass, TEXT("Server_SetSoulInspectHandState"), {
                    FK2Arg::Named(TEXT("GestureId"), F.Param(TEXT("GestureId"))),
                });
            }
        });
        F.End();
    }

    // 1. CloseReplaceModal() with cursor/input-mode guard
    {
        if (UEdGraph* OldClose = FK2Emitter::FindFunctionGraphByName(WBP, TEXT("CloseReplaceModal"))) {
            FBlueprintEditorUtils::RemoveGraph(WBP, OldClose);
        }
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), -1);
        F.Set(TEXT("PendingSoulRow"),   FName(NAME_None));
        F.Set(TEXT("bModalVisible"),    false);
        SetWidgetVisibility(F, TEXT("ModalOverlay"), ESlateVisibility::Collapsed);

        F.Local(TEXT("bKeepCursor"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            F.IfOr({
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("RepIsSeatedAtCounter")); },
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("bWasSession7HudCursorActive")); },
            }, [&] { F.Set(TEXT("bKeepCursor"), true); });
        });
        FK2Val WinMgr = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WinMgr.IsValidObj(), [&] {
            F.If(F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen")), [&] {
                F.Set(TEXT("bKeepCursor"), true);
            });
        });
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.IfAnd({ [&] { return !F.Var(TEXT("bKeepCursor")); }, [&] { return PC.IsValidObj(); } }, [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"), {
                FK2Arg::Named(TEXT("PlayerController"), PC),
            });
        });
        F.End();
    }

    // 2. HandleSlotClicked(SlotIndex)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleSlotClicked"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIndex"), FK2Emitter::PinInt()),
        });
        F.Local(TEXT("Spot"), F.Var(TEXT("PendingSpotIndex")));
        F.Local(TEXT("Row"),  F.Var(TEXT("PendingSoulRow")));
        F.SelfCall(TEXT("CloseReplaceModal"));
        F.If(F.Var(TEXT("Spot")) >= 0, [&] {
            F.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("PraySoul"))) });
            F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
                if (BridgeClass->FindFunctionByName(TEXT("Server_ReplaceSoulSlot"))) {
                    F.CallOn(Br, BridgeClass, TEXT("Server_ReplaceSoulSlot"), {
                        FK2Arg::Named(TEXT("SpotIndex"), F.Var(TEXT("Spot"))),
                        FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("SlotIndex"))),
                        FK2Arg::Named(TEXT("ExpectedSoulRow"), F.Var(TEXT("Row"))),
                    });
                }
            });
        });
        F.End();
    }

    // 3. Obi hover/unhover & click events
    auto EmitHoverEv = [&](const TCHAR* EvName, const TCHAR* ImgVar, UTexture2D* Tex, const TCHAR* Gesture, bool bGuardVis) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        if (Tex) {
            Ev.CallOn(Ev.Var(ImgVar), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                Ev.Obj(Tex, UTexture2D::StaticClass()), Ev.Bool(false),
            });
        }
        auto Send = [&] { Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(Gesture)) }); };
        if (bGuardVis) Ev.If(Ev.Var(TEXT("bModalVisible")), Send);
        else Send();
        Ev.End();
    };
    EmitHoverEv(TEXT("OnLeftHovered"),    TEXT("ImgObiLeft"),  ObiFocL,  TEXT("ChoiceHover_L"),   false);
    EmitHoverEv(TEXT("OnLeftUnhovered"),  TEXT("ImgObiLeft"),  ObiNormL, TEXT("ChoiceIdle_Both"), true);
    EmitHoverEv(TEXT("OnRightHovered"),   TEXT("ImgObiRight"), ObiFocR,  TEXT("ChoiceHover_R"),   false);
    EmitHoverEv(TEXT("OnRightUnhovered"), TEXT("ImgObiRight"), ObiNormR, TEXT("ChoiceIdle_Both"), true);

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnConfirmAbsorbClicked"), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(-1)) });
        Ev.End();
    }
    for (int32 i = 0; i < 7; ++i) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, *FString::Printf(TEXT("OnSlotBtnClicked%d"), i), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(i)) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnCancelClicked"), Diag);
        Ev.SelfCall(TEXT("CloseReplaceModal"));
        Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceNo_L"))) });
        Ev.End();
    }
    {
        FK2Builder C = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnCancelClicked"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnLeftHovered"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnLeftUnhovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnConfirmAbsorbClicked"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnRightHovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnRightUnhovered"));
        for (int32 i = 0; i < 7; ++i) {
            C.BindDelegate(C.Var(*FString::Printf(TEXT("BtnSlot%d"), i)), UButton::StaticClass(), TEXT("OnClicked"),
                           *FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
        }
        C.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
