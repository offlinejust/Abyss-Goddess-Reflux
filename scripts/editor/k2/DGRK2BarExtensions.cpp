#include "DGRK2BarExtensions.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet/KismetInputLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Actor.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

namespace {

static const TCHAR* kDigitFont = TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits");

} // namespace

// ============================================================================
// 1. W_DGR_DrinkCardInfo — shown organically beside/under beer description in UI_Bar_OrderMenu
// ============================================================================
UWidgetBlueprint* BuildDrinkCardInfoWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildDrinkCardInfoWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_DrinkCardInfo"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_DrinkCardInfo"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);

    USizeBox* RootSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("RootSizeBox"));
    RootSB->SetWidthOverride(460.0f);
    RootSB->SetMaxDesiredWidth(460.0f);
    RootSB->SetVisibility(ESlateVisibility::Visible);
    UI.Tree->RootWidget = RootSB;

    UBorder* PadWrap = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterPadBorder"));
    PadWrap->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
    PadWrap->SetPadding(FMargin(0.0f));
    RootSB->SetContent(PadWrap);

    UBorder* Frame = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CardInfoFrame"));
    if (Theme.DialogueBox) {
        Frame->SetBrushFromTexture(Theme.DialogueBox);
        Frame->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        Frame->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.080f, 0.94f));
    }
    Frame->SetPadding(FMargin(18.0f, 14.0f));
    PadWrap->SetContent(Frame);

    UVerticalBox* VB = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CardInfoVBox"));
    Frame->SetContent(VB);

    UHorizontalBox* TopRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderRow"));
    if (UHorizontalBoxSlot* HS = TopRow->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtDGRHeader"), TEXT("В РУЛЕТКЕ AGR"), 14, Theme.AccentPink, true))) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* AlcTB = UI.AddTextBlock(TEXT("TxtDGRAlcohol"), TEXT("+1"), 14, Theme.Gold, true);
    AlcTB->SetAutoWrapText(false);
    if (UHorizontalBoxSlot* HS = TopRow->AddChildToHorizontalBox(AlcTB)) {
        HS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
        HS->SetHorizontalAlignment(HAlign_Right);
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(TopRow)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    UHorizontalBox* BodyRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BodyRow"));
    UImage* CardImg = UI.AddImage(TEXT("ImgCardIcon"), FVector2D(56.0f, 70.0f));
    if (UHorizontalBoxSlot* HS = BodyRow->AddChildToHorizontalBox(CardImg)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Top);
    }
    UVerticalBox* TxtCol = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TxtCol"));
    FFloatProperty* WrapAtProp = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"));
    UTextBlock* NameTB = UI.AddTextBlock(TEXT("TxtCardName"), TEXT(""), 14, Theme.Gold, true);
    NameTB->SetAutoWrapText(true);
    if (WrapAtProp) WrapAtProp->SetPropertyValue_InContainer(NameTB, 340.0f);
    TxtCol->AddChildToVerticalBox(NameTB);
    UTextBlock* StatusTB = UI.AddTextBlock(TEXT("TxtCardUnlockStatus"), TEXT(""), 12, FLinearColor(0.42f, 0.95f, 0.56f, 1.0f), true);
    StatusTB->SetAutoWrapText(true);
    if (WrapAtProp) WrapAtProp->SetPropertyValue_InContainer(StatusTB, 340.0f);
    if (UVerticalBoxSlot* SS = TxtCol->AddChildToVerticalBox(StatusTB)) {
        SS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
    }
    UTextBlock* DescTB = UI.AddTextBlock(TEXT("TxtCardDesc"), TEXT(""), 11, Theme.White);
    DescTB->SetAutoWrapText(true);
    if (WrapAtProp) WrapAtProp->SetPropertyValue_InContainer(DescTB, 340.0f);
    if (UVerticalBoxSlot* DS = TxtCol->AddChildToVerticalBox(DescTB)) {
        DS->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
    }
    if (UHorizontalBoxSlot* HS = BodyRow->AddChildToHorizontalBox(TxtCol)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(BodyRow)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    UClass* LocClass = LocBP->GeneratedClass;

    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkAsset"),  StrT,  { TEXT("__init__") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bShowingCard"),    BoolT, { TEXT("false") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkID"),     IntT,  { TEXT("0") },        Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bCardHovered"),    BoolT, { TEXT("false") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CompactDescText"), StrT,  { TEXT("") },         Diag);
    FK2Emitter::AddVariable(WBP, TEXT("FullDescText"),    StrT,  { TEXT("") },         Diag);

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ApplyHoverDescState"), Diag);
        SetTextBlockString(F, TEXT("TxtCardDesc"),
            SelectString(F, F.Var(TEXT("bCardHovered")), F.Var(TEXT("FullDescText")), F.Var(TEXT("CompactDescText"))));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("OnMouseEnter"), Diag);
        Ev.Set(TEXT("bCardHovered"), true);
        Ev.SelfCall(TEXT("ApplyHoverDescState"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("OnMouseLeave"), Diag);
        Ev.Set(TEXT("bCardHovered"), false);
        Ev.SelfCall(TEXT("ApplyHoverDescState"));
        Ev.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, {
            { TEXT("TxtDGRHeader"), 14 }, { TEXT("TxtCardUnlockStatus"), 12 }, { TEXT("TxtCardDesc"), 11 },
        });
        EmitConstructFonts(Ev, { { TEXT("TxtDGRAlcohol"), 14 }, { TEXT("TxtCardName"), 14 } }, kDigitFont);
        Ev.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
            Ev.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
        });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshFromDrinkAsset"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkAssetName"),    StrT),
            FK2ParamSpec::In(TEXT("UnlockedDrinksCsv"), StrT),
            FK2ParamSpec::In(TEXT("CardRanksCsv"),      StrT),
        });
        FK2Val InName = F.Param(TEXT("DrinkAssetName"));
        FK2Val UnlCsv = F.Param(TEXT("UnlockedDrinksCsv"));
        FK2Val RnkCsv = F.Param(TEXT("CardRanksCsv"));
        FK2Val CacheK = InName + TEXT("|") + UnlCsv + TEXT("|") + RnkCsv;
        F.If(CacheK != F.Var(TEXT("LastDrinkAsset")), [&] {
            F.Set(TEXT("LastDrinkAsset"), CacheK);
            FK2Val IsDGR, DID, AlcT, SpecSID, CName, CDesc, CIcon;
            F.Call(LocClass, TEXT("GetBarDrinkCardMapping"), {
                FK2Arg::Named(TEXT("DrinkAssetName"),  InName),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(IsDGR,   TEXT("bIsDGRDrink")),
                FK2Arg::Out(DID,     TEXT("DrinkID")),
                FK2Arg::Out(AlcT,    TEXT("AlcoholText")),
                FK2Arg::Out(SpecSID, TEXT("SpecialSkillID")),
                FK2Arg::Out(CName,   TEXT("CardName")),
                FK2Arg::Out(CDesc,   TEXT("CardDesc")),
                FK2Arg::Out(CIcon,   TEXT("CardIconPath")),
            });
            F.Set(TEXT("bShowingCard"), IsDGR);
            F.Set(TEXT("LastDrinkID"),  DID);
            F.IfElse(IsDGR, [&] {
                FK2Val Hdr, AlcPref;
                F.Call(LocClass, TEXT("GetV11UIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(Hdr,     TEXT("DrinkCardHeader")),
                    FK2Arg::Out(AlcPref, TEXT("DrinkCardAlcPrefix")),
                });
                FK2Val LocCol;
                F.Call(LocClass, TEXT("ResolveDGRLocale"), {
                    FK2Arg::Named(TEXT("InCulture"), F.Str(TEXT(""))),
                    FK2Arg::Out(LocCol, TEXT("LocaleColumn")),
                });
                FK2Val IsRu = StringEqualsIgnoreCase(F, LocCol, F.Str(TEXT("ru")));
                FK2Val RankParts = ParseIntoArray(F, RnkCsv, TEXT(","));
                FK2Val UnlWrap   = F.Str(TEXT(",")) + UnlCsv + TEXT(",");

                F.Local(TEXT("L_StatusTxt"),  F.Str(TEXT("")));
                F.Local(TEXT("L_CompactOut"), CDesc);
                F.Local(TEXT("L_DescOut"),    CDesc);
                F.Local(TEXT("L_Unlocked"),   F.Bool(true));
                FK2Val HoverHint = SelectString(F, IsRu, F.Str(TEXT("\n[Наведите для всех рангов]")), F.Str(TEXT("\n[Hover for all ranks]")));

                F.IfElse(SpecSID > 0, [&] {
                    FK2Val Needle = F.Str(TEXT(",")) + IntToString(F, DID) + TEXT(",");
                    FK2Val bUnl   = StringContains(F, UnlWrap, Needle);
                    F.Set(TEXT("L_Unlocked"), bUnl);
                    F.Local(TEXT("L_RkTok"), F.Str(TEXT("R1")));
                    F.Local(TEXT("L_RkInt"), F.Int(1));
                    FK2Val ArrI = SpecSID - 1;
                    F.If(ArrI < F.ArrLen(RankParts), [&] {
                        FK2Val Tok = F.ArrGet(RankParts, ArrI);
                        F.If(StringLength(F, Tok) > 0, [&] {
                            F.Set(TEXT("L_RkTok"), Tok);
                            F.If(StringContains(F, Tok, F.Str(TEXT("2"))), [&] { F.Set(TEXT("L_RkInt"), F.Int(2)); });
                            F.If(StringContains(F, Tok, F.Str(TEXT("3"))), [&] { F.Set(TEXT("L_RkInt"), F.Int(3)); });
                            F.If(StringContains(F, Tok, F.Str(TEXT("4"))), [&] { F.Set(TEXT("L_RkInt"), F.Int(4)); });
                        });
                    });
                    // Build per-level R1..R4 breakdown (expanded on hover) and single active-rank summary (compact default)
                    F.Local(TEXT("L_AllRanks"), F.Str(TEXT("")));
                    for (int32 r = 1; r <= 4; ++r) {
                        FK2Val RDesc;
                        F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                            FK2Arg::Named(TEXT("SkillID"),         SpecSID),
                            FK2Arg::Named(TEXT("Rank"),            F.Int(r)),
                            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                            FK2Arg::Out(RDesc, TEXT("Desc")),
                        });
                        FK2Val IsCur = F.BoolAnd(bUnl, F.Var(TEXT("L_RkInt")) == r);
                        FK2Val Mark  = SelectString(F, IsCur, F.Str(TEXT("> ")), F.Str(TEXT("  ")));
                        FK2Val Line  = Mark + F.Str(*FString::Printf(TEXT("R%d: "), r)) + RDesc;
                        F.Set(TEXT("L_AllRanks"), r == 1 ? Line : (F.Var(TEXT("L_AllRanks")) + TEXT("\n") + Line));
                        F.If(F.BoolOr(IsCur, F.BoolAnd(!bUnl, F.Int(r) == 1)), [&] {
                            F.Set(TEXT("L_CompactOut"), F.Str(*FString::Printf(TEXT("R%d: "), r)) + RDesc + HoverHint);
                        });
                    }
                    F.Set(TEXT("L_DescOut"), F.Var(TEXT("L_AllRanks")));
                    F.IfElse(bUnl, [&] {
                        F.Set(TEXT("L_StatusTxt"), SelectString(F, IsRu, F.Str(TEXT("ОТКРЫТА | Уровень: ")), F.Str(TEXT("UNLOCKED | Rank: "))) + F.Var(TEXT("L_RkTok")));
                    }, [&] {
                        F.Set(TEXT("L_StatusTxt"), SelectString(F, IsRu, F.Str(TEXT("ЗАКРЫТА | откройте душой греха")), F.Str(TEXT("LOCKED | unlock via Sin Soul"))));
                    });
                }, [&] {
                    F.Local(TEXT("L_BaseRk"), F.Str(TEXT("R1")));
                    F.If(F.ArrLen(RankParts) >= 1, [&] {
                        FK2Val Tok0 = F.ArrGet(RankParts, 0);
                        F.If(StringLength(F, Tok0) > 0, [&] { F.Set(TEXT("L_BaseRk"), Tok0); });
                    });
                    F.Set(TEXT("L_StatusTxt"), SelectString(F, IsRu, F.Str(TEXT("ОТКРЫТА | Уровень: ")), F.Str(TEXT("UNLOCKED | Rank: "))) + F.Var(TEXT("L_BaseRk")));
                    F.Set(TEXT("L_CompactOut"), CDesc + HoverHint);
                    // Show R1..R4 breakdown for all 3 base cards on hover (1=Check 70%, 2=TwoHands 20%, 3=CoolOff 10%)
                    static const TCHAR* kBasePct[3] = { TEXT(" (70%)"), TEXT(" (20%)"), TEXT(" (10%)") };
                    F.Local(TEXT("L_BaseAll"), F.Str(TEXT("")));
                    F.Local(TEXT("L_BRk"),     F.Int(1));
                    for (int32 bSid = 1; bSid <= 3; ++bSid) {
                        FK2Val BName;
                        F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                            FK2Arg::Named(TEXT("SkillID"),         F.Int(bSid)),
                            FK2Arg::Named(TEXT("Rank"),            F.Int(1)),
                            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                            FK2Arg::Out(BName, TEXT("Name")),
                        });
                        F.Set(TEXT("L_BRk"), F.Int(1));
                        F.If(F.Int(bSid - 1) < F.ArrLen(RankParts), [&] {
                            FK2Val Tok = F.ArrGet(RankParts, bSid - 1);
                            F.If(StringContains(F, Tok, F.Str(TEXT("2"))), [&] { F.Set(TEXT("L_BRk"), F.Int(2)); });
                            F.If(StringContains(F, Tok, F.Str(TEXT("3"))), [&] { F.Set(TEXT("L_BRk"), F.Int(3)); });
                            F.If(StringContains(F, Tok, F.Str(TEXT("4"))), [&] { F.Set(TEXT("L_BRk"), F.Int(4)); });
                        });
                        FK2Val HdrL = F.Str(bSid == 1 ? TEXT("[") : TEXT("\n[")) + BName + kBasePct[bSid - 1] + TEXT("]");
                        F.Set(TEXT("L_BaseAll"), F.Var(TEXT("L_BaseAll")) + HdrL);
                        for (int32 r = 1; r <= 4; ++r) {
                            FK2Val RDesc;
                            F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                                FK2Arg::Named(TEXT("SkillID"),         F.Int(bSid)),
                                FK2Arg::Named(TEXT("Rank"),            F.Int(r)),
                                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                                FK2Arg::Out(RDesc, TEXT("Desc")),
                            });
                            FK2Val Mark = SelectString(F, F.Var(TEXT("L_BRk")) == r, F.Str(TEXT("> ")), F.Str(TEXT("  ")));
                            F.Set(TEXT("L_BaseAll"), F.Var(TEXT("L_BaseAll")) + TEXT("\n") + Mark + F.Str(*FString::Printf(TEXT("R%d: "), r)) + RDesc);
                        }
                    }
                    F.Set(TEXT("L_DescOut"), F.Var(TEXT("L_BaseAll")));
                });

                F.Set(TEXT("CompactDescText"), F.Var(TEXT("L_CompactOut")));
                F.Set(TEXT("FullDescText"),    F.Var(TEXT("L_DescOut")));
                SetTextBlockString(F, TEXT("TxtDGRHeader"),        Hdr);
                SetTextBlockString(F, TEXT("TxtDGRAlcohol"),       AlcPref + AlcT);
                SetTextBlockString(F, TEXT("TxtCardName"),         CName);
                SetTextBlockString(F, TEXT("TxtCardUnlockStatus"), F.Var(TEXT("L_StatusTxt")));
                SetTextColor(F, TEXT("TxtCardUnlockStatus"),
                    F.Select(F.Var(TEXT("L_Unlocked")), FK2Emitter::PinStruct(TBaseStructure<FLinearColor>::Get()),
                        [&] { return MakeLinearColor(F, 0.42f, 0.95f, 0.56f, 1.0f); },
                        [&] { return MakeLinearColor(F, 1.00f, 0.36f, 0.42f, 1.0f); }));
                F.SelfCall(TEXT("ApplyHoverDescState"));
                SetImageFromPath(F, TEXT("ImgCardIcon"),           CIcon);
                F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                    F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Visible)),
                });
            }, [&] {
                F.Set(TEXT("bCardHovered"), false);
                F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                    F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
                });
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 2. W_DGR_TopBarHellCoins — injected into Space Rig ITM_TopBar_Resources::ParentBox
// ============================================================================
UWidgetBlueprint* BuildTopBarHellCoinsWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildTopBarHellCoinsWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_TopBarHellCoins"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_TopBarHellCoins"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));

    UTexture2D* ObiTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_MessageObi.T_DGR_UI_MessageObi"));
    UBorder* Plate = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TopBarCoinBorder"));
    if (ObiTex) {
        Plate->SetBrushFromTexture(ObiTex);
        Plate->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.94f));
        Plate->SetPadding(FMargin(14.0f, 4.0f));
    } else {
        Plate->SetBrushColor(FLinearColor(0.06f, 0.045f, 0.08f, 0.72f));
        Plate->SetPadding(FMargin(8.0f, 3.0f));
    }
    UI.Tree->RootWidget = Plate;

    UHorizontalBox* Row = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    Plate->SetContent(Row);

    USizeBox* IconSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("IconSizeBox"));
    IconSB->SetWidthOverride(26.0f);
    IconSB->SetHeightOverride(26.0f);
    IconSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* CoinImg = UI.AddImage(TEXT("ImgTopBarCoin"), FVector2D(26.0f, 26.0f), CoinTex);
    CoinImg->RenderTransformPivot = FVector2D(0.5f, 0.5f);
    CoinImg->RenderTransform.Scale = FVector2D(1.75f, 1.75f);
    IconSB->SetContent(CoinImg);
    if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(IconSB)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* ValTB = UI.AddTextBlock(TEXT("TxtCoinsValue"), TEXT("0"), 20, Theme.Gold, true);
    if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(ValTB)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    UClass* LocClass = LocBP->GeneratedClass;
    // Use DisplayedCoins (not HellCoins) to respect check_dgr_integrity.py SSOT guard
    FK2Emitter::AddVariable(WBP, TEXT("DisplayedCoins"), IntT, { TEXT("-1") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, { { TEXT("TxtCoinsValue"), 20 } }, kDigitFont);
        SetImageFromPath(Ev, TEXT("ImgTopBarCoin"), Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        FK2Val TipStr;
        Ev.Call(LocClass, TEXT("GetV11UIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
            FK2Arg::Out(TipStr, TEXT("TopBarCoinsTooltip")),
        });
        Ev.CallOn(Ev.Var(TEXT("TopBarCoinBorder")), UWidget::StaticClass(), TEXT("SetToolTipText"), {
            FK2Arg::Named(TEXT("InToolTipText"), StringToText(Ev, TipStr)),
        });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshCoins"), Diag, {
            FK2ParamSpec::In(TEXT("InCoins"), IntT),
        });
        F.If(F.Param(TEXT("InCoins")) != F.Var(TEXT("DisplayedCoins")), [&] {
            F.Set(TEXT("DisplayedCoins"), F.Param(TEXT("InCoins")));
            SetTextBlockString(F, TEXT("TxtCoinsValue"), IntToString(F, F.Param(TEXT("InCoins"))));
            FK2Val TipStr;
            F.Call(LocClass, TEXT("GetV11UIStrings"), {
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(TipStr, TEXT("TopBarCoinsTooltip")),
            });
            F.CallOn(F.Var(TEXT("TopBarCoinBorder")), UWidget::StaticClass(), TEXT("SetToolTipText"), {
                FK2Arg::Named(TEXT("InToolTipText"), StringToText(F, TipStr)),
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

// ============================================================================
// 3. W_DGR_InfoDrawer — hidden by default, toggled via '?' button in BarMenu & Combat HUD
// ============================================================================
UWidgetBlueprint* BuildInfoDrawerWidget(UBlueprint* LocBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!LocBP || !BridgeBP) { OutErr = TEXT("Null LocBP or BridgeBP in BuildInfoDrawerWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_InfoDrawer"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_InfoDrawer"); return nullptr; }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* Root = UI.MakeRootCanvas(TEXT("RootCanvas"), ESlateVisibility::SelfHitTestInvisible);

    // Dim backdrop button (click outside panel closes drawer; visible 0.62 alpha scrim via brush tint)
    UButton* BgClose = UI.Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BtnBackdropClose"));
    BgClose->bIsVariable = true;
    BgClose->IsFocusable = false;
    BgClose->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle ScrimStyle;
        FSlateBrush ScrimBrush;
        ScrimBrush.DrawAs = ESlateBrushDrawType::Image;
        ScrimBrush.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));
        ScrimStyle.Normal = ScrimBrush;
        ScrimStyle.Hovered = ScrimBrush;
        ScrimStyle.Pressed = ScrimBrush;
        ScrimStyle.Disabled = ScrimBrush;
        ScrimStyle.NormalPadding = FMargin(0.0f);
        ScrimStyle.PressedPadding = FMargin(0.0f);
        BgClose->SetStyle(ScrimStyle);
    }
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(BgClose)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }

    UBorder* Panel = UI.AddCanvasBorder(Root, TEXT("DrawerPanel"),
        FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FMargin(0.0f), FVector2D(0.5f, 0.5f),
        FLinearColor(0.055f, 0.048f, 0.075f, 0.97f), true, FMargin(22.0f, 16.0f), true);

    USizeBox* PanelSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DrawerSizeBox"));
    PanelSB->SetWidthOverride(740.0f);
    PanelSB->SetMaxDesiredHeight(700.0f);
    Panel->SetContent(PanelSB);

    UVerticalBox* MainV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DrawerMainVBox"));
    PanelSB->SetContent(MainV);

    UHorizontalBox* Header = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DrawerHeaderRow"));
    UTexture2D* HelpTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon"));
    UImage* HelpImg = UI.AddImage(TEXT("ImgHelpIcon"), FVector2D(32.0f, 32.0f), HelpTex);
    if (UHorizontalBoxSlot* HS = Header->AddChildToHorizontalBox(HelpImg)) {
        HS->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UHorizontalBoxSlot* HS = Header->AddChildToHorizontalBox(UI.AddTextBlock(TEXT("TxtDrawerTitle"), TEXT("СПРАВКА И ПРАВИЛА AGR"), 20, Theme.Gold, true))) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetVerticalAlignment(VAlign_Center);
    }
    UButton* CloseBtn = UI.AddStandardButton(TEXT("BtnCloseDrawer"), TEXT("TxtCloseDrawer"), TEXT("Закрыть [ESC]"), 14, FMargin(12.0f, 5.0f));
    CloseBtn->IsFocusable = false;
    if (UHorizontalBoxSlot* HS = Header->AddChildToHorizontalBox(CloseBtn)) {
        HS->SetVerticalAlignment(VAlign_Center);
    }
    if (UVerticalBoxSlot* VS = MainV->AddChildToVerticalBox(Header)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    UScrollBox* Scroll = UI.Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("HelpScrollBox"));
    if (UVerticalBoxSlot* VS = MainV->AddChildToVerticalBox(Scroll)) {
        VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    // 6 adapted DGR Help topics (HELP_000/010/020/030/040/060 — intentionally excludes non-existent HELP_050) + Space Rig Reset topic
    static const int32 kTopicCount = 7;
    for (int32 i = 0; i < kTopicCount; ++i) {
        UBorder* Card = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("HelpSection%d"), i));
        Card->SetBrushColor(i == 6 ? FLinearColor(0.14f, 0.08f, 0.05f, 0.90f) : FLinearColor(0.085f, 0.075f, 0.11f, 0.88f));
        Card->SetPadding(FMargin(12.0f, 8.0f));
        UVerticalBox* SecV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("HelpSecV%d"), i));
        UTextBlock* TTB = UI.AddTextBlock(*FString::Printf(TEXT("TxtHelpTitle%d"), i), TEXT(""), 15, i == 6 ? Theme.Gold : Theme.AccentPink, true);
        TTB->SetAutoWrapText(true);
        SecV->AddChildToVerticalBox(TTB);
        UTextBlock* BTB = UI.AddTextBlock(*FString::Printf(TEXT("TxtHelpBody%d"), i), TEXT(""), 13, Theme.White);
        BTB->SetAutoWrapText(true);
        if (UVerticalBoxSlot* BS = SecV->AddChildToVerticalBox(BTB)) {
            BS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
        }
        Card->SetContent(SecV);
        Scroll->AddChild(Card);
    }

    UI.MarkAllVariables();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    UClass* LocClass    = LocBP->GeneratedClass;
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"), FK2Emitter::PinObject(AActor::StaticClass()), {}, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bDrawerOpen"),  BoolT, { TEXT("false") }, Diag);

    // RefreshHelpContent()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshHelpContent"), Diag);
        FK2Val DTitle, DClose, RTitle, RBody;
        F.Call(LocClass, TEXT("GetV11UIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(DTitle, TEXT("HelpDrawerTitle")),
            FK2Arg::Out(DClose, TEXT("HelpCloseLabel")),
            FK2Arg::Out(RTitle, TEXT("HelpResetSectionTitle")),
            FK2Arg::Out(RBody,  TEXT("HelpResetSectionBody")),
        });
        SetTextBlockString(F, TEXT("TxtDrawerTitle"), DTitle);
        SetTextBlockString(F, TEXT("TxtCloseDrawer"), DClose);

        static const TCHAR* HelpIds[6] = {
            TEXT("HELP_000"), TEXT("HELP_010"), TEXT("HELP_020"),
            TEXT("HELP_030"), TEXT("HELP_040"), TEXT("HELP_060"),
        };
        for (int32 i = 0; i < 6; ++i) {
            FK2Val TTxt, BTxt;
            F.Call(LocClass, TEXT("GetLocalizedRowFromTable"), {
                FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Help"))),
                FK2Arg::Named(TEXT("RowName"),         F.Name(*FString::Printf(TEXT("%s_TITLE"), HelpIds[i]))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(TTxt, TEXT("LocalizedText")),
            });
            F.Call(LocClass, TEXT("GetLocalizedRowFromTable"), {
                FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Help"))),
                FK2Arg::Named(TEXT("RowName"),         F.Name(*FString::Printf(TEXT("%s_TEXT"), HelpIds[i]))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(BTxt, TEXT("LocalizedText")),
            });
            SetTextBlockString(F, *FString::Printf(TEXT("TxtHelpTitle%d"), i), TTxt);
            SetTextBlockString(F, *FString::Printf(TEXT("TxtHelpBody%d"),  i), BTxt);
        }
        SetTextBlockString(F, TEXT("TxtHelpTitle6"), RTitle);
        SetTextBlockString(F, TEXT("TxtHelpBody6"),  RBody);
        F.End();
    }

    // SetDrawerOpen(bOpen)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetDrawerOpen"), Diag, {
            FK2ParamSpec::In(TEXT("bOpen"), BoolT),
        });
        F.Set(TEXT("bDrawerOpen"), F.Param(TEXT("bOpen")));
        F.IfElse(F.Param(TEXT("bOpen")), [&] {
            F.SelfCall(TEXT("RefreshHelpContent"));
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::SelfHitTestInvisible)),
            });
        }, [&] {
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
                F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
            });
        });
        F.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleCloseClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("CloseHelpDrawer"));
        }, [&] {
            Ev.SelfCall(TEXT("SetDrawerOpen"), { FK2Arg::Named(TEXT("bOpen"), Ev.Bool(false)) });
        });
        Ev.End();
    }
    // Override OnKeyDown: ESC closes drawer cleanly (works inside both Bar Menu and Combat HUD) and blocks key leaks
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(WBP, UUserWidget::StaticClass(), TEXT("OnKeyDown"), Diag);
        F.If(F.Var(TEXT("bDrawerOpen")), [&] {
            FK2Val KeyVal = F.Call(UKismetInputLibrary::StaticClass(), TEXT("GetKey"), {
                FK2Arg::Named(TEXT("Input"), F.Param(TEXT("InKeyEvent"))),
            });
            FK2Val IsEsc = F.Call(UKismetInputLibrary::StaticClass(), TEXT("EqualEqual_KeyKey"), { KeyVal, F.Key(TEXT("Escape")) });
            F.If(IsEsc, [&] {
                F.SelfCall(TEXT("HandleCloseClicked"));
            });
            F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Handled")));
        });
        F.Return(F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Unhandled")));
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("BtnCloseDrawer")),   UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleCloseClicked"));
        Ev.BindDelegate(Ev.Var(TEXT("BtnBackdropClose")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleCloseClicked"));
        TArray<FWidgetFontSpec> TitleFonts = { { TEXT("TxtDrawerTitle"), 20, 2 }, { TEXT("TxtCloseDrawer"), 14, 1 } };
        TArray<FWidgetFontSpec> BodyFonts;
        static const TCHAR* TNames[7] = { TEXT("TxtHelpTitle0"), TEXT("TxtHelpTitle1"), TEXT("TxtHelpTitle2"), TEXT("TxtHelpTitle3"), TEXT("TxtHelpTitle4"), TEXT("TxtHelpTitle5"), TEXT("TxtHelpTitle6") };
        static const TCHAR* BNames[7] = { TEXT("TxtHelpBody0"),  TEXT("TxtHelpBody1"),  TEXT("TxtHelpBody2"),  TEXT("TxtHelpBody3"),  TEXT("TxtHelpBody4"),  TEXT("TxtHelpBody5"),  TEXT("TxtHelpBody6")  };
        for (int32 i = 0; i < 7; ++i) {
            TitleFonts.Add({ TNames[i], 15, 1 });
            BodyFonts.Add({ BNames[i], 13, 0 });
        }
        EmitConstructFonts(Ev, TitleFonts, kDigitFont);
        EmitConstructFonts(Ev, BodyFonts);
        SetImageFromPath(Ev, TEXT("ImgHelpIcon"), Ev.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_HelpIcon.T_DGR_HelpIcon")));
        Ev.Call(UWidget::StaticClass(), TEXT("SetVisibility"), {
            Ev.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(ESlateVisibility::Collapsed)),
        });
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    if (UUserWidget* CDO = Cast<UUserWidget>(WBP->GeneratedClass->GetDefaultObject())) {
        CDO->bIsFocusable = true;
    }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr) ? WBP : nullptr;
}

} // namespace DGRK2
