#include "DGRK2DiegeticScreens.h"

#include "DGRBlueprintBuilder.h"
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
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

UVerticalBox* BuildFramedScreenShell(FWidgetTreeBuilder& UI, const FLinearColor& FrameColor, const FMargin& InnerPad) {
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);
    UBorder* Outer = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FrameColor);
    Outer->SetPadding(FMargin(8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) {
        S->SetAnchors(FAnchors(0, 0, 1, 1));
        S->SetOffsets(FMargin(0));
    }
    UBorder* Inner = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(UI.Theme.DarkPanel);
    Inner->SetPadding(InnerPad);
    Outer->SetContent(Inner);
    UVerticalBox* VB = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    Inner->SetContent(VB);
    return VB;
}

} // namespace

// ============================================================================
// 1. W_DGR_ScreenLeft
// ============================================================================
UWidgetBlueprint* BuildScreenLeftWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenLeftWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenLeft"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenLeft"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UVerticalBox* VB = BuildFramedScreenShell(UI, Theme.AccentPink, FMargin(16.0f, 18.0f));

    auto AddV = [&](UWidget* W, float Pad = 14.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0, 0, 0, Pad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddV(UI.AddTextBlock(TEXT("TxtLeftHeader"), TEXT("1 - 1"), 52, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f), true), 18.0f, HAlign_Center);
    AddV(UI.AddTextBlock(TEXT("TxtFamAlcohol"), TEXT("0 / 6"), 84, FLinearColor(1.0f, 0.92f, 0.98f, 1.0f), true), 12.0f, HAlign_Center);

    USizeBox* AlcSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FamAlcBarSize"));
    AlcSB->SetHeightOverride(48.0f);
    UProgressBar* BarFam = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamAlcohol"));
    BarFam->SetFillColorAndOpacity(Theme.AccentPink);
    AlcSB->SetContent(BarFam);
    AddV(AlcSB, 24.0f);

    UTextBlock* TxtTricks = UI.AddTextBlock(TEXT("TxtActiveTricks"), TEXT(""), 34, FLinearColor(1.0f, 0.84f, 0.50f, 1.0f), true);
    TxtTricks->SetAutoWrapText(true);
    TxtTricks->SetJustification(ETextJustify::Center);
    TxtTricks->SetVisibility(ESlateVisibility::Collapsed);
    AddV(TxtTricks, 18.0f, HAlign_Fill);

    UBorder* CoinBox = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinIndicator"));
    CoinBox->SetBrushColor(FLinearColor(0.11f, 0.095f, 0.115f, 1.0f));
    CoinBox->SetPadding(FMargin(14.0f, 10.0f));
    CoinBox->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBox* CoinRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    UImage* ImgCoin = UI.AddImage(TEXT("ImgCoinFace"), FVector2D(104.0f, 104.0f));
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(ImgCoin)) {
        HS->SetPadding(FMargin(0, 0, 16, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* TxtCoin = UI.AddTextBlock(TEXT("TxtCoinStatus"), TEXT("HEAVEN"), 52, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), true);
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(TxtCoin)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    CoinBox->SetContent(CoinRow);
    AddV(CoinBox, 0.0f, HAlign_Center);

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    UClass* LocClass = LocBP->GeneratedClass;

    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"),         IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bLastCoinIsHell"),      BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bCoinFaceInitialized"), BoolT, { TEXT("false") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, {
            { TEXT("TxtLeftHeader"), 52 }, { TEXT("TxtFamAlcohol"), 84 },
            { TEXT("TxtActiveTricks"), 34 }, { TEXT("TxtCoinStatus"), 52 },
        });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshLeftScreen"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),         FK2ParamSpec::In(TEXT("Round"), IntT),
            FK2ParamSpec::In(TEXT("bHardMode"), BoolT),    FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT), FK2ParamSpec::In(TEXT("FamRuleGauge"), IntT),
            FK2ParamSpec::In(TEXT("TrickA"), IntT),        FK2ParamSpec::In(TEXT("TrickB"), IntT),
            FK2ParamSpec::In(TEXT("BattlePhase"), IntT),   FK2ParamSpec::In(TEXT("CoinPhase"), IntT),
            FK2ParamSpec::In(TEXT("bCoinActive"), BoolT),
        });
        FK2Val HellL, HeavL;
        F.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(HellL, TEXT("HellLabel")),
            FK2Arg::Out(HeavL, TEXT("HeavenLabel")),
        });
        FK2Val HeaderStr = IntToString(F, F.Param(TEXT("Level"))) + TEXT(" - ") + IntToString(F, F.Param(TEXT("Round")))
                         + SelectString(F, F.Param(TEXT("bHardMode")), F.Str(TEXT(" [H]")), F.Str(TEXT("")));
        SetTextBlockString(F, TEXT("TxtLeftHeader"), HeaderStr);
        SetTextBlockString(F, TEXT("TxtFamAlcohol"),
            IntToString(F, F.Param(TEXT("FamAlcohol"))) + TEXT(" / ") + IntToString(F, F.Param(TEXT("FamAlcoholMax"))));
        SetProgressBarPercent(F, TEXT("BarFamAlcohol"), F.Param(TEXT("FamAlcohol")), F.Param(TEXT("FamAlcoholMax")));

        F.Local(TEXT("Tricks"), F.Str(TEXT("")));
        F.If(F.Param(TEXT("TrickA")) > 0, [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickA"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), Nm);
        });
        F.If(F.Param(TEXT("TrickB")) > 0, [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickB"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), F.Var(TEXT("Tricks")) + TEXT(" + ") + Nm);
        });
        SetTextBlockString(F, TEXT("TxtActiveTricks"), F.Var(TEXT("Tricks")));
        SetWidgetVisibilityIf(F, TEXT("TxtActiveTricks"), StringLength(F, F.Var(TEXT("Tricks"))) > 0);

        F.IfElse(F.BoolOr(F.Param(TEXT("bCoinActive")), F.Param(TEXT("BattlePhase")) == 4), [&] {
            SetWidgetVisibility(F, TEXT("BoxCoinIndicator"), ESlateVisibility::SelfHitTestInvisible);
            FK2Val IsHell = F.BoolAnd(F.Param(TEXT("CoinPhase")) >= 6, F.Param(TEXT("CoinPhase")) <= 14);
            SetTextBlockString(F, TEXT("TxtCoinStatus"), SelectString(F, IsHell, HellL, HeavL));
            F.If(F.BoolOr(IsHell != F.Var(TEXT("bLastCoinIsHell")), !F.Var(TEXT("bCoinFaceInitialized"))), [&] {
                F.Set(TEXT("bLastCoinIsHell"), IsHell);
                F.Set(TEXT("bCoinFaceInitialized"), true);
                SetImageFromPath(F, TEXT("ImgCoinFace"), SelectString(F, IsHell,
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEB.T_COINFLIP_I_TYPEB")),
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"))));
            });
        }, [&] {
            SetWidgetVisibility(F, TEXT("BoxCoinIndicator"), ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 2. W_DGR_ScreenRight
// ============================================================================
UWidgetBlueprint* BuildScreenRightWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildScreenRightWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_ScreenRight"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_ScreenRight"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));
    UVerticalBox* VB = BuildFramedScreenShell(UI, FLinearColor(0.20f, 0.78f, 0.98f, 1.0f), FMargin(16.0f));

    auto AddV = [&](UWidget* W, float Pad = 12.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) {
            S->SetPadding(FMargin(0, 0, 0, Pad));
            S->SetHorizontalAlignment(H);
        }
    };

    AddV(UI.AddTextBlock(TEXT("TxtPlayerHeader"),  TEXT("—"),      44, FLinearColor(0.48f, 0.92f, 1.0f, 1.0f), true), 8.0f, HAlign_Center);
    AddV(UI.AddTextBlock(TEXT("TxtPlayerAlcohol"), TEXT("0 / 15"), 84, FLinearColor(0.96f, 0.99f, 1.0f, 1.0f), true), 8.0f, HAlign_Center);

    USizeBox* AlcSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PlAlcBarSize"));
    AlcSB->SetHeightOverride(48.0f);
    UProgressBar* BarPl = UI.Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarPlayerAlcohol"));
    BarPl->SetFillColorAndOpacity(FLinearColor(0.22f, 0.82f, 0.98f, 1.0f));
    AlcSB->SetContent(BarPl);
    AddV(AlcSB, 16.0f);

    UHorizontalBox* MetaRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowMetaStats"));
    USizeBox* CoinSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinIcon"));
    CoinSB->SetWidthOverride(108.0f);
    CoinSB->SetHeightOverride(108.0f);
    CoinSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* ImgCoinIcon = UI.AddImage(TEXT("ImgCoinIcon"), FVector2D(108.0f, 108.0f), CoinTex);
    ImgCoinIcon->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    ImgCoinIcon->RenderTransform.Scale = FVector2D(1.90f, 1.90f);
    CoinSB->SetContent(ImgCoinIcon);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(CoinSB)) {
        HS->SetPadding(FMargin(0, 0, 10, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtHellCoins"), TEXT("0"), 80, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f), true))) {
        HS->SetPadding(FMargin(0, 0, 20, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    USizeBox* IwSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxIronWillIcon"));
    IwSB->SetWidthOverride(108.0f);
    IwSB->SetHeightOverride(108.0f);
    UImage* ImgIW = UI.AddImage(TEXT("ImgIronWillIcon"), FVector2D(108.0f, 108.0f));
    ImgIW->SetColorAndOpacity(FLinearColor(0.24f, 0.80f, 1.0f, 1.0f));
    IwSB->SetContent(ImgIW);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(IwSB)) {
        HS->SetPadding(FMargin(0, 0, 10, 0));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtCurrentLP"), TEXT("0"), 80, FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), true))) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    AddV(MetaRow, 10.0f, HAlign_Center);

    for (int32 r = 0; r < 2; ++r) {
        UHorizontalBox* Row = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowCards%d"), r));
        for (int32 c = 0; c < 3; ++c) {
            const int32 idx = r * 3 + c;
            UBorder* SlotB = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("SlotCard%d"), idx));
            SlotB->SetBrushColor(FLinearColor(0.10f, 0.088f, 0.105f, 1.0f));
            SlotB->SetPadding(FMargin(6.0f, 4.0f));
            SlotB->SetVisibility(ESlateVisibility::Collapsed);
            UVerticalBox* CV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardV%d"), idx));
            CV->AddChildToVerticalBox(UI.AddImage(*FString::Printf(TEXT("ImgCard%d"), idx), FVector2D(96.0f, 112.0f)));
            UTextBlock* Rk = UI.AddTextBlock(*FString::Printf(TEXT("TxtCardRank%d"), idx), TEXT("R1"), 26, FLinearColor(1.0f, 0.92f, 0.65f, 1.0f), true);
            if (UVerticalBoxSlot* RS = CV->AddChildToVerticalBox(Rk)) RS->SetHorizontalAlignment(HAlign_Center);
            SlotB->SetContent(CV);
            if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(SlotB)) HS->SetPadding(FMargin(8.0f, 4.0f));
        }
        AddV(Row, 6.0f, HAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"), IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, {
            { TEXT("TxtPlayerHeader"), 44 }, { TEXT("TxtPlayerAlcohol"), 84 },
            { TEXT("TxtHellCoins"), 80 }, { TEXT("TxtCurrentLP"), 80 },
            { TEXT("TxtCardRank0"), 26 }, { TEXT("TxtCardRank1"), 26 }, { TEXT("TxtCardRank2"), 26 },
            { TEXT("TxtCardRank3"), 26 }, { TEXT("TxtCardRank4"), 26 }, { TEXT("TxtCardRank5"), 26 },
        });
        SetImageFromPath(Ev, TEXT("ImgCoinIcon"),     Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        SetImageFromPath(Ev, TEXT("ImgIronWillIcon"), Ev.Str(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks/Icon_Iron_Will.Icon_Iron_Will")));
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshRightScreen"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerName"), StrT),       FK2ParamSpec::In(TEXT("bHasSeatedPlayer"), BoolT),
            FK2ParamSpec::In(TEXT("PlayerAlcohol"), IntT),    FK2ParamSpec::In(TEXT("PlayerAlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("HellCoins"), IntT),        FK2ParamSpec::In(TEXT("CurrentLP"), IntT),
            FK2ParamSpec::In(TEXT("ActiveSoulsCount"), IntT), FK2ParamSpec::In(TEXT("HandCards"), IntArrT),
            FK2ParamSpec::In(TEXT("HandRanks"), IntArrT),
        });
        auto SetAllVis = [&](ESlateVisibility V) {
            for (const TCHAR* WN : { TEXT("TxtPlayerHeader"), TEXT("TxtPlayerAlcohol"), TEXT("PlAlcBarSize"),
                                     TEXT("RowMetaStats"), TEXT("RowCards0"), TEXT("RowCards1") }) {
                SetWidgetVisibility(F, WN, V);
            }
        };
        F.IfElse(F.Param(TEXT("bHasSeatedPlayer")), [&] {
            SetAllVis(ESlateVisibility::SelfHitTestInvisible);
            SetTextBlockString(F, TEXT("TxtPlayerHeader"),  F.Param(TEXT("PlayerName")));
            SetTextBlockString(F, TEXT("TxtPlayerAlcohol"),
                IntToString(F, F.Param(TEXT("PlayerAlcohol"))) + TEXT(" / ") + IntToString(F, F.Param(TEXT("PlayerAlcoholMax"))));
            SetProgressBarPercent(F, TEXT("BarPlayerAlcohol"), F.Param(TEXT("PlayerAlcohol")), F.Param(TEXT("PlayerAlcoholMax")));
            SetTextBlockString(F, TEXT("TxtHellCoins"), IntToString(F, F.Param(TEXT("HellCoins"))));
            SetTextBlockString(F, TEXT("TxtCurrentLP"), IntToString(F, F.Param(TEXT("CurrentLP"))));

            FK2Val Cards = F.Param(TEXT("HandCards"));
            FK2Val Ranks = F.Param(TEXT("HandRanks"));
            for (int32 i = 0; i < 6; ++i) {
                const FName SlotN(*FString::Printf(TEXT("SlotCard%d"), i));
                const FName ImgN (*FString::Printf(TEXT("ImgCard%d"), i));
                const FName RkN  (*FString::Printf(TEXT("TxtCardRank%d"), i));
                F.IfElse(F.ArrLen(Cards) > i, [&] {
                    SetWidgetVisibility(F, SlotN, ESlateVisibility::SelfHitTestInvisible);
                    FK2Val CID = F.ArrGet(Cards, i);
                    FK2Val SafeRk = F.Select(F.ArrLen(Ranks) > i, IntT, [&] { return F.ArrGet(Ranks, i); }, [&] { return F.Int(1); });
                    FK2Val IconP;
                    F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"), CID),
                        FK2Arg::Named(TEXT("Rank"), SafeRk),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(IconP, TEXT("IconPath")),
                    });
                    SetTextBlockString(F, RkN, F.Str(TEXT("R")) + IntToString(F, SafeRk));
                    SetImageFromPath(F, ImgN, IconP);
                }, [&] {
                    SetWidgetVisibility(F, SlotN, ESlateVisibility::Collapsed);
                });
            }
        }, [&] {
            SetAllVis(ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + 1);
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 3. W_DGR_GlassBadge
// ============================================================================
UWidgetBlueprint* BuildGlassBadgeWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildGlassBadgeWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_GlassBadge"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_GlassBadge"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::Visible);
    UBorder* Plate = UI.AddCanvasBorder(Root, TEXT("BadgePlate"), FAnchors(0.5f, 0.5f), FMargin(0.0f),
        FVector2D(0.5f, 0.5f), FLinearColor(0.02f, 0.01f, 0.04f, 0.78f), false, FMargin(12.0f, 8.0f), true);
    UVerticalBox* VB = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BadgeVBox"));
    Plate->SetContent(VB);
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(UI.AddImage(TEXT("ImgDrink"), FVector2D(148.0f, 148.0f)))) {
        S->SetHorizontalAlignment(HAlign_Center);
    }
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(UI.AddTextBlock(TEXT("TxtAlcohol"), TEXT("+1"), 62, FLinearColor(1.0f, 0.94f, 0.45f, 1.0f), true))) {
        S->SetHorizontalAlignment(HAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkName"), StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkID"),   IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, { { TEXT("TxtAlcohol"), 62 } });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshGlassBadge"), Diag, {
            FK2ParamSpec::In(TEXT("bVisible"), BoolT),
            FK2ParamSpec::In(TEXT("DrinkID"), IntT),
            FK2ParamSpec::In(TEXT("RuleAlcoholMult"), IntT),
        });
        F.IfElse(F.Param(TEXT("bVisible")), [&] {
            SetWidgetVisibility(F, TEXT("BadgePlate"), ESlateVisibility::HitTestInvisible);
            FK2Val Nm, IconP, BaseAlc;
            F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                FK2Arg::Named(TEXT("DrinkID"), F.Param(TEXT("DrinkID"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
                FK2Arg::Out(IconP, TEXT("IconPath")),
                FK2Arg::Out(BaseAlc, TEXT("Alcohol")),
            });
            F.Set(TEXT("LastDrinkName"), Nm);
            F.Set(TEXT("LastDrinkID"), F.Param(TEXT("DrinkID")));
            FK2Val Mult = MaxInt(F, F.Param(TEXT("RuleAlcoholMult")), F.Int(1));
            FK2Val Alc = ClampInt(F, BaseAlc * Mult, F.Int(-99), F.Int(99));
            FK2Val AlcS = SelectString(F, F.Param(TEXT("DrinkID")) == 120, F.Str(TEXT("X")),
                SelectString(F, Alc >= 0, F.Str(TEXT("+")) + IntToString(F, Alc), IntToString(F, Alc)));
            SetTextBlockString(F, TEXT("TxtAlcohol"), AlcS);
            SetImageFromPath(F, TEXT("ImgDrink"), IconP);
        }, [&] {
            SetWidgetVisibility(F, TEXT("BadgePlate"), ESlateVisibility::Collapsed);
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 4. Replicated diegetic screen state on BP_DGR_GameManager
// ============================================================================
void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);
    auto AddR = [&](const TCHAR* Name, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRepN = false) {
        FK2VarSpec S;
        S.DefaultValue = Def;
        S.bReplicated = true;
        S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(GMBP, Name, T, S, Diag);
    };
    AddR(TEXT("RepActivePlayerName"),       StrT);
    AddR(TEXT("bRepHasSeatedPlayer"),       BoolT, TEXT("false"));
    AddR(TEXT("RepActivePlayerAlcohol"),    IntT,  TEXT("0"));
    AddR(TEXT("RepActivePlayerAlcoholMax"), IntT,  TEXT("15"));
    AddR(TEXT("RepActivePlayerCoins"),      IntT,  TEXT("0"));
    AddR(TEXT("RepActivePlayerLP"),         IntT,  TEXT("0"));
    AddR(TEXT("RepActivePlayerSoulsCount"), IntT,  TEXT("0"));
    AddR(TEXT("RepActiveHandCards"),        IntArrT);
    AddR(TEXT("RepActiveHandRanks"),        IntArrT);
    AddR(TEXT("bRepCoinActive"),            BoolT, TEXT("false"));
    AddR(TEXT("RepCoinPhase"),              IntT,  TEXT("0"));
    AddR(TEXT("RepDiegeticScreenRevision"), IntT,  TEXT("0"), true);
    FK2Builder::BeginFunction(GMBP, TEXT("SyncDiegeticScreenState"), Diag).End();
}

bool FinalizeDiegeticSyncOnGM(
    UBlueprint* GMBP, UBlueprint* CounterBP, UBlueprint* SeatCtrlBP,
    UBlueprint* ShotGlassBP, UBlueprint* CoreBP, UBlueprint* CoinBP, FString& OutErr) {
    UClass* CounterClass = CounterBP->GeneratedClass;
    UClass* SeatClass    = SeatCtrlBP->GeneratedClass;
    UClass* ShotClass    = ShotGlassBP->GeneratedClass;
    UClass* CoreClass    = CoreBP->GeneratedClass;
    UClass* CoinClass    = CoinBP->GeneratedClass;

    FK2Diag Diag;
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(FK2Emitter::PinInt());

    {
        FK2Builder R = FK2Builder::BeginOnRep(GMBP, TEXT("RepDiegeticScreenRevision"), Diag);
        FK2Val BC = R.Var(TEXT("BarCounter"));
        FK2Val Cr = R.Var(TEXT("BattleCore"));
        R.IfAnd({ [&] { return BC.IsValidObj(); }, [&] { return Cr.IsValidObj(); } }, [&] {
            R.CallOn(BC, CounterClass, TEXT("RefreshDiegeticScreens"), {
                FK2Arg::Named(TEXT("Level"),            R.ExtGet(Cr, CoreClass, TEXT("CurrentLevel"))),
                FK2Arg::Named(TEXT("Round"),            R.ExtGet(Cr, CoreClass, TEXT("CurrentRound"))),
                FK2Arg::Named(TEXT("bHardMode"),        R.ExtGet(Cr, CoreClass, TEXT("bHardMode"))),
                FK2Arg::Named(TEXT("FamAlcohol"),       R.ExtGet(Cr, CoreClass, TEXT("FamCurrentAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"),    R.ExtGet(Cr, CoreClass, TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("FamRuleGauge"),     R.ExtGet(Cr, CoreClass, TEXT("FamRuleGauge"))),
                FK2Arg::Named(TEXT("TrickA"),           R.ExtGet(Cr, CoreClass, TEXT("ActiveFamTrickA"))),
                FK2Arg::Named(TEXT("TrickB"),           R.ExtGet(Cr, CoreClass, TEXT("ActiveFamTrickB"))),
                FK2Arg::Named(TEXT("BattlePhase"),      R.ExtGet(Cr, CoreClass, TEXT("BattlePhase"))),
                FK2Arg::Named(TEXT("CoinPhase"),        R.Var(TEXT("RepCoinPhase"))),
                FK2Arg::Named(TEXT("bCoinActive"),      R.Var(TEXT("bRepCoinActive"))),
                FK2Arg::Named(TEXT("PlayerName"),       R.Var(TEXT("RepActivePlayerName"))),
                FK2Arg::Named(TEXT("bHasSeatedPlayer"), R.Var(TEXT("bRepHasSeatedPlayer"))),
                FK2Arg::Named(TEXT("PlayerAlcohol"),    R.Var(TEXT("RepActivePlayerAlcohol"))),
                FK2Arg::Named(TEXT("PlayerAlcoholMax"), R.Var(TEXT("RepActivePlayerAlcoholMax"))),
                FK2Arg::Named(TEXT("HellCoins"),        R.Var(TEXT("RepActivePlayerCoins"))),
                FK2Arg::Named(TEXT("CurrentLP"),        R.Var(TEXT("RepActivePlayerLP"))),
                FK2Arg::Named(TEXT("ActiveSoulsCount"), R.Var(TEXT("RepActivePlayerSoulsCount"))),
                FK2Arg::Named(TEXT("HandCards"),        R.Var(TEXT("RepActiveHandCards"))),
                FK2Arg::Named(TEXT("HandRanks"),        R.Var(TEXT("RepActiveHandRanks"))),
                FK2Arg::Named(TEXT("BoardDrinkIDs"),    R.ExtGet(Cr, CoreClass, TEXT("BoardDrinkIDs"))),
                FK2Arg::Named(TEXT("BoardGlassOpened"), R.ExtGet(Cr, CoreClass, TEXT("BoardGlassOpened"))),
                FK2Arg::Named(TEXT("BoardGlassBroken"), R.ExtGet(Cr, CoreClass, TEXT("BoardGlassBroken"))),
            });
            FK2Val Seat = R.Var(TEXT("SeatController"));
            R.If(Seat.IsValidObj(), [&] {
                FK2Val Shot = R.ExtGet(Seat, SeatClass, TEXT("ShotGlassItem"));
                R.If(Shot.IsValidObj(), [&] {
                    R.CallOn(Shot, ShotClass, TEXT("RefreshHandCards"), {
                        FK2Arg::Named(TEXT("Cards"),       R.Var(TEXT("RepActiveHandCards"))),
                        FK2Arg::Named(TEXT("Ranks"),       R.Var(TEXT("RepActiveHandRanks"))),
                        FK2Arg::Named(TEXT("BattlePhase"), R.ExtGet(Cr, CoreClass, TEXT("BattlePhase"))),
                        FK2Arg::Named(TEXT("bHasSeated"),  R.Var(TEXT("bRepHasSeatedPlayer"))),
                    });
                });
            });
        });
        R.End();
    }

    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncDiegeticScreenState"), Diag);
        F.If(F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val SC = F.Var(TEXT("SeatController"));
            FK2Val Cr = F.Var(TEXT("BattleCore"));
            auto ClearSeated = [&] {
                F.Set(TEXT("bRepHasSeatedPlayer"), false);
                F.Set(TEXT("RepActivePlayerName"), TEXT(""));
                F.ArrClear(F.Var(TEXT("RepActiveHandCards")));
                F.ArrClear(F.Var(TEXT("RepActiveHandRanks")));
            };
            F.IfAnd({ [&] { return F.Var(TEXT("bRoundActive")); }, [&] { return SC.IsValidObj(); }, [&] { return Cr.IsValidObj(); } }, [&] {
                FK2Val SPS = F.ExtGet(SC, SeatClass, TEXT("SeatedPlayerState"));
                F.IfElse(SPS.IsValidObj(), [&] {
                    F.Set(TEXT("bRepHasSeatedPlayer"), true);
                    F.Set(TEXT("RepActivePlayerName"), F.CallOn(SPS, APlayerState::StaticClass(), TEXT("GetPlayerName")));
                    FK2Val Key;
                    F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), SPS, Key);
                    FK2Val Coins;
                    F.SelfCall(TEXT("GetPlayerCoins"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Coins, TEXT("Coins")) });
                    FK2Val LP;
                    F.SelfCall(TEXT("GetPlayerCurrentLP"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(LP, TEXT("CurrentLP")) });
                    FK2Val Souls;
                    FK2Val HasS = F.MapTryGet(F.Var(TEXT("PlayerActiveSoulsCountByKey")), Key, Souls);
                    F.Set(TEXT("RepActivePlayerCoins"),      Coins);
                    F.Set(TEXT("RepActivePlayerLP"),         LP);
                    F.Set(TEXT("RepActivePlayerSoulsCount"), SelectInt(F, HasS, Souls, F.Int(0)));
                    F.Set(TEXT("RepActivePlayerAlcohol"),    F.ExtGet(Cr, CoreClass, TEXT("PlayerCurrentAlcohol")));
                    FK2Val EffM;
                    F.CallOn(Cr, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                    F.Set(TEXT("RepActivePlayerAlcoholMax"), EffM);
                    FK2Val Cards;
                    F.SelfCall(TEXT("GetPlayerHandArrays"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Cards, TEXT("Cards")) });
                    F.Local(TEXT("Ranks"), IntArrT);
                    F.ArrClear(F.Var(TEXT("Ranks")));
                    F.ForEach(Cards, [&](const FK2Val&, const FK2Val& CID) {
                        FK2Val Rk;
                        F.CallOn(Cr, CoreClass, TEXT("GetSkillRank"), {
                            FK2Arg::Named(TEXT("SkillID"), CID),
                            FK2Arg::Out(Rk, TEXT("Rank")),
                        });
                        F.ArrAdd(F.Var(TEXT("Ranks")), Rk + 1);
                    });
                    F.Set(TEXT("RepActiveHandCards"), Cards);
                    F.Set(TEXT("RepActiveHandRanks"), F.Var(TEXT("Ranks")));
                }, ClearSeated);
            }, ClearSeated);

            FK2Val Coin = F.Var(TEXT("CoinFlipActor"));
            F.IfElse(Coin.IsValidObj(), [&] {
                FK2Val CP;
                F.CallOn(Coin, CoinClass, TEXT("GetCurrentPhase"), { FK2Arg::Out(CP, TEXT("Phase")) });
                F.Set(TEXT("bRepCoinActive"), F.ExtGet(Coin, CoinClass, TEXT("bCoinActive")));
                F.Set(TEXT("RepCoinPhase"),   CP);
            }, [&] {
                F.Set(TEXT("bRepCoinActive"), false);
            });
            F.Set(TEXT("RepDiegeticScreenRevision"), F.Var(TEXT("RepDiegeticScreenRevision")) + 1);
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
