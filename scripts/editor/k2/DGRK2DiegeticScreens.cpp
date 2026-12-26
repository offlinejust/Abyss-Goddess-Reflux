#include "DGRK2DiegeticScreens.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"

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
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Styling/SlateColor.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {
namespace {

UTextBlock* MkScreenText(UWidgetTree* T, FName Name, const TCHAR* Def, int32 Size, FLinearColor Color, UFont* NativeFont) {
    UTextBlock* TB = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    TB->bIsVariable = true;
    TB->SetText(FText::FromString(Def));
    FSlateFontInfo FI = TB->Font;
    if (NativeFont) FI.FontObject = NativeFont;
    FI.Size = Size;
    TB->SetFont(FI);
    TB->SetColorAndOpacity(FSlateColor(Color));
    TB->SetShadowOffset(FVector2D(2.0f, 2.0f));
    TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
    return TB;
}

FK2Val I2S(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
}
FK2Val SelStr(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val SelInt(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val SelCol(FK2Builder& F, const FK2Val& C, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), C),
    });
}
FK2Val MkCol(FK2Builder& F, float R, float G, float B, float A = 1.0f) {
    return F.MakeStruct(TBaseStructure<FLinearColor>::Get(), {
        { TEXT("R"), F.Float(R) }, { TEXT("G"), F.Float(G) }, { TEXT("B"), F.Float(B) }, { TEXT("A"), F.Float(A) },
    });
}
void SetTB(FK2Builder& F, FName Var, const FK2Val& StrVal) {
    F.CallOn(F.Var(Var), UTextBlock::StaticClass(), TEXT("SetText"),
             { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { StrVal }) });
}
void SetBarPct(FK2Builder& F, FName Var, const FK2Val& CurI, const FK2Val& MaxI) {
    FK2Val CF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { CurI });
    FK2Val MF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"),
                       { F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { MaxI, F.Int(1) }) });
    FK2Val Pct = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { CF / MF, F.Float(0.0f), F.Float(1.0f) });
    F.CallOn(F.Var(Var), UProgressBar::StaticClass(), TEXT("SetPercent"), { Pct });
}
void SetImgPath(FK2Builder& F, FName ImgVar, const FK2Val& PathStr) {
    F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { PathStr }) > F.Int(0), [&] {
        FK2Val Tex = F.LoadAsset(PathStr, UTexture2D::StaticClass());
        F.If(Tex.IsValidObj(), [&] {
            F.CallOn(F.Var(ImgVar), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                FK2Arg::Named(TEXT("Texture"), Tex), FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
            });
        });
    });
}
struct FFontSpec { const TCHAR* Name; int32 Size; };
void ApplyConstructFonts(FK2Builder& Ev, const TArray<FFontSpec>& Specs) {
    FK2Val FontObj = Ev.LoadAsset(Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
    Ev.If(FontObj.IsValidObj(), [&] {
        for (const FFontSpec& Sp : Specs) {
            FK2Val FI = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), { { TEXT("FontObject"), FontObj }, { TEXT("Size"), Ev.Int(Sp.Size) } });
            Ev.CallOn(Ev.Var(Sp.Name), UTextBlock::StaticClass(), TEXT("SetFont"), { FK2Arg::Named(TEXT("InFontInfo"), FI) });
        }
    });
}
void MarkAllVars(UWidgetTree* T) {
    TArray<UWidget*> All; T->GetAllWidgets(All);
    for (UWidget* W : All) if (W) W->bIsVariable = true;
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

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;
    UBorder* Outer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f)); Outer->SetPadding(FMargin(8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) { S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0)); }
    UBorder* Inner = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.058f, 1.0f)); Inner->SetPadding(FMargin(16.0f, 18.0f));
    Outer->SetContent(Inner);
    UVerticalBox* VB = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    Inner->SetContent(VB);
    auto AddV = [&](UWidget* W, float Pad = 14.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) { S->SetPadding(FMargin(0, 0, 0, Pad)); S->SetHorizontalAlignment(H); }
    };

    AddV(MkScreenText(T, TEXT("TxtLeftHeader"), TEXT("1 - 1"), 52, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f), NativeFont), 18.0f, HAlign_Center);
    AddV(MkScreenText(T, TEXT("TxtFamAlcohol"), TEXT("0 / 6"), 84, FLinearColor(1.0f, 0.92f, 0.98f, 1.0f), NativeFont), 12.0f, HAlign_Center);
    USizeBox* AlcSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FamAlcBarSize")); AlcSB->SetHeightOverride(48.0f);
    UProgressBar* BarFam = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarFamAlcohol"));
    BarFam->SetFillColorAndOpacity(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f)); AlcSB->SetContent(BarFam);
    AddV(AlcSB, 24.0f);

    UTextBlock* TxtTricks = MkScreenText(T, TEXT("TxtActiveTricks"), TEXT(""), 34, FLinearColor(1.0f, 0.84f, 0.50f, 1.0f), NativeFont);
    TxtTricks->SetAutoWrapText(true); TxtTricks->SetJustification(ETextJustify::Center); TxtTricks->SetVisibility(ESlateVisibility::Collapsed);
    AddV(TxtTricks, 18.0f, HAlign_Fill);

    UBorder* CoinBox = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxCoinIndicator"));
    CoinBox->SetBrushColor(FLinearColor(0.11f, 0.095f, 0.115f, 1.0f)); CoinBox->SetPadding(FMargin(14.0f, 10.0f)); CoinBox->SetVisibility(ESlateVisibility::Collapsed);
    UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CoinRow"));
    UImage* ImgCoin = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCoinFace")); ImgCoin->SetBrushSize(FVector2D(104.0f, 104.0f));
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(ImgCoin)) { HS->SetPadding(FMargin(0, 0, 16, 0)); HS->SetVerticalAlignment(VAlign_Center); }
    if (UHorizontalBoxSlot* HS = CoinRow->AddChildToHorizontalBox(MkScreenText(T, TEXT("TxtCoinStatus"), TEXT("HEAVEN"), 52, FLinearColor(1.0f, 0.92f, 0.45f, 1.0f), NativeFont))) HS->SetVerticalAlignment(VAlign_Center);
    CoinBox->SetContent(CoinRow); AddV(CoinBox, 0.0f, HAlign_Center);
    MarkAllVars(T);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), BoolT = FK2Emitter::PinBool(), StrT = FK2Emitter::PinString();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    UClass* LocClass = LocBP->GeneratedClass;

    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"),         IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bLastCoinIsHell"),      BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bCoinFaceInitialized"), BoolT, { TEXT("false") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        ApplyConstructFonts(Ev, { { TEXT("TxtLeftHeader"), 52 }, { TEXT("TxtFamAlcohol"), 84 }, { TEXT("TxtActiveTricks"), 34 }, { TEXT("TxtCoinStatus"), 52 } });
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
            FK2Arg::Out(HellL, TEXT("HellLabel")), FK2Arg::Out(HeavL, TEXT("HeavenLabel")),
        });
        SetTB(F, TEXT("TxtLeftHeader"), I2S(F, F.Param(TEXT("Level"))) + F.Str(TEXT(" - ")) + I2S(F, F.Param(TEXT("Round"))) +
                                        SelStr(F, F.Param(TEXT("bHardMode")), F.Str(TEXT(" [H]")), F.Str(TEXT(""))));
        SetTB(F, TEXT("TxtFamAlcohol"), I2S(F, F.Param(TEXT("FamAlcohol"))) + F.Str(TEXT(" / ")) + I2S(F, F.Param(TEXT("FamAlcoholMax"))));
        SetBarPct(F, TEXT("BarFamAlcohol"), F.Param(TEXT("FamAlcohol")), F.Param(TEXT("FamAlcoholMax")));

        F.DeclareLocal(TEXT("Tricks"), StrT); F.Set(TEXT("Tricks"), F.Str(TEXT("")));
        F.If(F.Param(TEXT("TrickA")) > F.Int(0), [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickA"))), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), Nm);
        });
        F.If(F.Param(TEXT("TrickB")) > F.Int(0), [&] {
            FK2Val Nm;
            F.Call(LocClass, TEXT("GetFamTrickDisplayInfo"), {
                FK2Arg::Named(TEXT("TrickID"), F.Param(TEXT("TrickB"))), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")),
            });
            F.Set(TEXT("Tricks"), F.Var(TEXT("Tricks")) + F.Str(TEXT(" + ")) + Nm);
        });
        SetTB(F, TEXT("TxtActiveTricks"), F.Var(TEXT("Tricks")));
        F.IfElse(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Var(TEXT("Tricks")) }) > F.Int(0), [&] {
            F.CallOn(F.Var(TEXT("TxtActiveTricks")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::SelfHitTestInvisible) });
        }, [&] {
            F.CallOn(F.Var(TEXT("TxtActiveTricks")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });

        F.IfElse(F.BoolOr(F.Param(TEXT("bCoinActive")), F.Param(TEXT("BattlePhase")) == F.Int(4)), [&] {
            F.CallOn(F.Var(TEXT("BoxCoinIndicator")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::SelfHitTestInvisible) });
            FK2Val IsHell = F.BoolAnd(F.Param(TEXT("CoinPhase")) >= F.Int(6), F.Param(TEXT("CoinPhase")) <= F.Int(14));
            SetTB(F, TEXT("TxtCoinStatus"), SelStr(F, IsHell, HellL, HeavL));
            F.If(F.BoolOr(IsHell != F.Var(TEXT("bLastCoinIsHell")), !F.Var(TEXT("bCoinFaceInitialized"))), [&] {
                F.Set(TEXT("bLastCoinIsHell"), IsHell);
                F.Set(TEXT("bCoinFaceInitialized"), F.Bool(true));
                SetImgPath(F, TEXT("ImgCoinFace"), SelStr(F, IsHell,
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEB.T_COINFLIP_I_TYPEB")),
                    F.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"))));
            });
        }, [&] {
            F.CallOn(F.Var(TEXT("BoxCoinIndicator")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + F.Int(1));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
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

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    UTexture2D* CoinTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));

    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas")); T->RootWidget = Root;
    UBorder* Outer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterFrame"));
    Outer->SetBrushColor(FLinearColor(0.20f, 0.78f, 0.98f, 1.0f)); Outer->SetPadding(FMargin(8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) { S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0)); }
    UBorder* Inner = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InnerPanel"));
    Inner->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.058f, 1.0f)); Inner->SetPadding(FMargin(16.0f));
    Outer->SetContent(Inner);
    UVerticalBox* VB = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox")); Inner->SetContent(VB);
    auto AddV = [&](UWidget* W, float Pad = 12.0f, EHorizontalAlignment H = HAlign_Fill) {
        if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W)) { S->SetPadding(FMargin(0, 0, 0, Pad)); S->SetHorizontalAlignment(H); }
    };

    AddV(MkScreenText(T, TEXT("TxtPlayerHeader"),  TEXT("—"),      44, FLinearColor(0.48f, 0.92f, 1.0f, 1.0f), NativeFont), 8.0f, HAlign_Center);
    AddV(MkScreenText(T, TEXT("TxtPlayerAlcohol"), TEXT("0 / 15"), 84, FLinearColor(0.96f, 0.99f, 1.0f, 1.0f), NativeFont), 8.0f, HAlign_Center);
    USizeBox* AlcSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PlAlcBarSize")); AlcSB->SetHeightOverride(48.0f);
    UProgressBar* BarPl = T->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BarPlayerAlcohol"));
    BarPl->SetFillColorAndOpacity(FLinearColor(0.22f, 0.82f, 0.98f, 1.0f)); AlcSB->SetContent(BarPl); AddV(AlcSB, 16.0f);

    UHorizontalBox* MetaRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowMetaStats"));
    USizeBox* CoinSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinIcon"));
    CoinSB->SetWidthOverride(108.0f); CoinSB->SetHeightOverride(108.0f); CoinSB->Clipping = EWidgetClipping::ClipToBounds;
    UImage* ImgCoinIcon = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCoinIcon"));
    ImgCoinIcon->SetBrushSize(FVector2D(108.0f, 108.0f)); ImgCoinIcon->RenderTransformPivot = FVector2D(0.5f, 0.5f); ImgCoinIcon->RenderTransform.Scale = FVector2D(1.90f, 1.90f);
    if (CoinTex) ImgCoinIcon->SetBrushFromTexture(CoinTex, false);
    CoinSB->SetContent(ImgCoinIcon);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(CoinSB)) { HS->SetPadding(FMargin(0, 0, 10, 0)); HS->SetVerticalAlignment(VAlign_Center); }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(MkScreenText(T, TEXT("TxtHellCoins"), TEXT("0"), 80, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f), NativeFont))) { HS->SetPadding(FMargin(0, 0, 20, 0)); HS->SetVerticalAlignment(VAlign_Center); }
    USizeBox* IwSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxIronWillIcon")); IwSB->SetWidthOverride(108.0f); IwSB->SetHeightOverride(108.0f);
    UImage* ImgIW = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgIronWillIcon")); ImgIW->SetBrushSize(FVector2D(108.0f, 108.0f)); ImgIW->SetColorAndOpacity(FLinearColor(0.24f, 0.80f, 1.0f, 1.0f));
    IwSB->SetContent(ImgIW);
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(IwSB)) { HS->SetPadding(FMargin(0, 0, 10, 0)); HS->SetVerticalAlignment(VAlign_Center); }
    if (UHorizontalBoxSlot* HS = MetaRow->AddChildToHorizontalBox(MkScreenText(T, TEXT("TxtCurrentLP"), TEXT("0"), 80, FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), NativeFont))) HS->SetVerticalAlignment(VAlign_Center);
    AddV(MetaRow, 10.0f, HAlign_Center);

    for (int32 r = 0; r < 2; ++r) {
        UHorizontalBox* Row = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("RowCards%d"), r));
        for (int32 c = 0; c < 3; ++c) {
            const int32 idx = r * 3 + c;
            UBorder* SlotB = T->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("SlotCard%d"), idx));
            SlotB->SetBrushColor(FLinearColor(0.10f, 0.088f, 0.105f, 1.0f)); SlotB->SetPadding(FMargin(6.0f, 4.0f)); SlotB->SetVisibility(ESlateVisibility::Collapsed);
            UVerticalBox* CV = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("CardV%d"), idx));
            UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("ImgCard%d"), idx)); Img->SetBrushSize(FVector2D(96.0f, 112.0f));
            CV->AddChildToVerticalBox(Img);
            UTextBlock* Rk = MkScreenText(T, *FString::Printf(TEXT("TxtCardRank%d"), idx), TEXT("R1"), 26, FLinearColor(1.0f, 0.92f, 0.65f, 1.0f), NativeFont);
            if (UVerticalBoxSlot* RS = CV->AddChildToVerticalBox(Rk)) RS->SetHorizontalAlignment(HAlign_Center);
            SlotB->SetContent(CV);
            if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(SlotB)) HS->SetPadding(FMargin(8.0f, 4.0f));
        }
        AddV(Row, 6.0f, HAlign_Center);
    }
    MarkAllVars(T);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), BoolT = FK2Emitter::PinBool(), StrT = FK2Emitter::PinString(), IntArrT = FK2Emitter::PinArray(IntT);
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"), IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        ApplyConstructFonts(Ev, {
            { TEXT("TxtPlayerHeader"), 44 }, { TEXT("TxtPlayerAlcohol"), 84 }, { TEXT("TxtHellCoins"), 80 }, { TEXT("TxtCurrentLP"), 80 },
            { TEXT("TxtCardRank0"), 26 }, { TEXT("TxtCardRank1"), 26 }, { TEXT("TxtCardRank2"), 26 },
            { TEXT("TxtCardRank3"), 26 }, { TEXT("TxtCardRank4"), 26 }, { TEXT("TxtCardRank5"), 26 },
        });
        SetImgPath(Ev, TEXT("ImgCoinIcon"),     Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        SetImgPath(Ev, TEXT("ImgIronWillIcon"), Ev.Str(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks/Icon_Iron_Will.Icon_Iron_Will")));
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
            for (const TCHAR* WN : { TEXT("TxtPlayerHeader"), TEXT("TxtPlayerAlcohol"), TEXT("PlAlcBarSize"), TEXT("RowMetaStats"), TEXT("RowCards0"), TEXT("RowCards1") })
                F.CallOn(F.Var(WN), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)V) });
        };
        F.IfElse(F.Param(TEXT("bHasSeatedPlayer")), [&] {
            SetAllVis(ESlateVisibility::SelfHitTestInvisible);
            SetTB(F, TEXT("TxtPlayerHeader"),  F.Param(TEXT("PlayerName")));
            SetTB(F, TEXT("TxtPlayerAlcohol"), I2S(F, F.Param(TEXT("PlayerAlcohol"))) + F.Str(TEXT(" / ")) + I2S(F, F.Param(TEXT("PlayerAlcoholMax"))));
            SetBarPct(F, TEXT("BarPlayerAlcohol"), F.Param(TEXT("PlayerAlcohol")), F.Param(TEXT("PlayerAlcoholMax")));
            SetTB(F, TEXT("TxtHellCoins"), I2S(F, F.Param(TEXT("HellCoins"))));
            SetTB(F, TEXT("TxtCurrentLP"), I2S(F, F.Param(TEXT("CurrentLP"))));

            FK2Val Cards = F.Param(TEXT("HandCards")), Ranks = F.Param(TEXT("HandRanks"));
            for (int32 i = 0; i < 6; ++i) {
                const FName SlotN(*FString::Printf(TEXT("SlotCard%d"), i));
                const FName ImgN (*FString::Printf(TEXT("ImgCard%d"), i));
                const FName RkN  (*FString::Printf(TEXT("TxtCardRank%d"), i));
                F.IfElse(F.ArrLen(Cards) > F.Int(i), [&] {
                    F.CallOn(F.Var(SlotN), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::SelfHitTestInvisible) });
                    FK2Val CID = F.ArrGet(Cards, F.Int(i));
                    FK2Val SafeRk = F.Select(F.ArrLen(Ranks) > F.Int(i), IntT, [&] { return F.ArrGet(Ranks, F.Int(i)); }, [&] { return F.Int(1); });
                    FK2Val IconP;
                    F.Call(LocClass, TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"), CID), FK2Arg::Named(TEXT("Rank"), SafeRk),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))), FK2Arg::Out(IconP, TEXT("IconPath")),
                    });
                    SetTB(F, RkN, F.Str(TEXT("R")) + I2S(F, SafeRk));
                    SetImgPath(F, ImgN, IconP);
                }, [&] {
                    F.CallOn(F.Var(SlotN), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                });
            }
        }, [&] {
            SetAllVis(ESlateVisibility::Collapsed);
        });
        F.Set(TEXT("RefreshCount"), F.Var(TEXT("RefreshCount")) + F.Int(1));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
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

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas")); T->RootWidget = Root;
    UBorder* Plate = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BadgePlate"));
    Plate->SetBrushColor(FLinearColor(0.02f, 0.01f, 0.04f, 0.78f)); Plate->SetPadding(FMargin(12.0f, 8.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Plate)) { S->SetAnchors(FAnchors(0.5f, 0.5f)); S->SetAlignment(FVector2D(0.5f, 0.5f)); S->SetAutoSize(true); }
    UVerticalBox* VB = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BadgeVBox")); Plate->SetContent(VB);
    UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgDrink")); Img->SetBrushSize(FVector2D(148.0f, 148.0f));
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(Img)) S->SetHorizontalAlignment(HAlign_Center);
    if (UVerticalBoxSlot* S = VB->AddChildToVerticalBox(MkScreenText(T, TEXT("TxtAlcohol"), TEXT("+1"), 62, FLinearColor(1.0f, 0.94f, 0.45f, 1.0f), NativeFont))) S->SetHorizontalAlignment(HAlign_Center);
    MarkAllVars(T);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), BoolT = FK2Emitter::PinBool(), StrT = FK2Emitter::PinString();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    UClass* LocClass = LocBP->GeneratedClass;
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkName"), StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDrinkID"),   IntT, { TEXT("0") }, Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        ApplyConstructFonts(Ev, { { TEXT("TxtAlcohol"), 62 } });
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshGlassBadge"), Diag, {
            FK2ParamSpec::In(TEXT("bVisible"), BoolT), FK2ParamSpec::In(TEXT("DrinkID"), IntT), FK2ParamSpec::In(TEXT("RuleAlcoholMult"), IntT),
        });
        F.IfElse(F.Param(TEXT("bVisible")), [&] {
            F.CallOn(F.Var(TEXT("BadgePlate")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
            FK2Val Nm, IconP, BaseAlc;
            F.Call(LocClass, TEXT("GetDrinkDisplayInfo"), {
                FK2Arg::Named(TEXT("DrinkID"), F.Param(TEXT("DrinkID"))), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(Nm, TEXT("Name")), FK2Arg::Out(IconP, TEXT("IconPath")), FK2Arg::Out(BaseAlc, TEXT("Alcohol")),
            });
            F.Set(TEXT("LastDrinkName"), Nm);
            F.Set(TEXT("LastDrinkID"), F.Param(TEXT("DrinkID")));
            FK2Val Mult = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("RuleAlcoholMult")), F.Int(1) });
            FK2Val Alc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { BaseAlc * Mult, F.Int(-99), F.Int(99) });
            FK2Val AlcS = SelStr(F, F.Param(TEXT("DrinkID")) == F.Int(120), F.Str(TEXT("X")),
                                 SelStr(F, Alc >= F.Int(0), F.Str(TEXT("+")) + I2S(F, Alc), I2S(F, Alc)));
            SetTB(F, TEXT("TxtAlcohol"), AlcS);
            SetImgPath(F, TEXT("ImgDrink"), IconP);
        }, [&] {
            F.CallOn(F.Var(TEXT("BadgePlate")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 4. W_DGR_Card3D
// ============================================================================
UWidgetBlueprint* BuildCard3DWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP) { OutErr = TEXT("Null LocBP in BuildCard3DWidget"); return nullptr; }
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_Card3D"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_Card3D"); return nullptr; }

    UWidgetTree* T = WBP->WidgetTree;
    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas")); T->RootWidget = Root;

    UBorder* Outer = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BorderOuterFrame"));
    Outer->SetBrushColor(FLinearColor::White); Outer->SetPadding(FMargin(2.0f));
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Outer)) { S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0)); }
    UImage* ImgArt = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCardArt")); ImgArt->SetBrushSize(FVector2D(225.0f, 400.0f));
    Outer->SetContent(ImgArt);
    for (const FName N : { FName(TEXT("TxtCardRank")), FName(TEXT("TxtCardName")) }) {
        UTextBlock* TB = MkScreenText(T, N, TEXT(""), 22, FLinearColor::White, NativeFont);
        TB->SetVisibility(ESlateVisibility::Collapsed); Root->AddChildToCanvas(TB);
    }

    UBorder* Veil = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BorderLockedVeil"));
    Veil->SetBrushColor(FLinearColor(0.02f, 0.01f, 0.04f, 0.62f)); Veil->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* VS = Root->AddChildToCanvas(Veil)) { VS->SetAnchors(FAnchors(0, 0, 1, 1)); VS->SetOffsets(FMargin(4.0f)); }

    UBorder* CoinCostBorder = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BorderCoinCost"));
    CoinCostBorder->SetBrushColor(FLinearColor(0.06f, 0.04f, 0.10f, 0.92f)); CoinCostBorder->SetPadding(FMargin(10.0f, 4.0f)); CoinCostBorder->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* CS = Root->AddChildToCanvas(CoinCostBorder)) { CS->SetAnchors(FAnchors(0.5f, 0.0f)); CS->SetAlignment(FVector2D(0.5f, 0.0f)); CS->SetPosition(FVector2D(0.0f, 14.0f)); CS->SetAutoSize(true); }
    UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HBoxCoinCost")); CoinCostBorder->SetContent(CoinRow);
    USizeBox* CoinSB = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoxCoinCostIcon")); CoinSB->SetWidthOverride(30.0f); CoinSB->SetHeightOverride(30.0f);
    UImage* ImgCoinCost = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgCoinCostIcon")); ImgCoinCost->SetBrushSize(FVector2D(30.0f, 30.0f)); CoinSB->SetContent(ImgCoinCost);
    if (UHorizontalBoxSlot* S = CoinRow->AddChildToHorizontalBox(CoinSB)) { S->SetPadding(FMargin(0, 0, 6, 0)); S->SetVerticalAlignment(VAlign_Center); }
    if (UHorizontalBoxSlot* S = CoinRow->AddChildToHorizontalBox(MkScreenText(T, TEXT("TxtCoinCost"), TEXT("0"), 28, FLinearColor(1.0f, 0.86f, 0.24f, 1.0f), NativeFont))) S->SetVerticalAlignment(VAlign_Center);
    MarkAllVars(T);

    FK2Diag Diag;
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), BoolT = FK2Emitter::PinBool(), StrT = FK2Emitter::PinString();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();
    FK2Emitter::AddVariable(WBP, TEXT("RefreshCount"),   IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bDiscardMarked"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("CardCoinCost"),   IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bCanAffordCost"), BoolT, { TEXT("true") },  Diag);

    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        ApplyConstructFonts(Ev, { { TEXT("TxtCardRank"), 26 }, { TEXT("TxtCardName"), 22 }, { TEXT("TxtCoinCost"), 28 } });
        SetImgPath(Ev, TEXT("ImgCoinCostIcon"), Ev.Str(TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA")));
        Ev.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetCardCoinCost"), Diag, {
            FK2ParamSpec::In(TEXT("InCost"), IntT), FK2ParamSpec::In(TEXT("bInCanAfford"), BoolT),
        });
        F.Set(TEXT("CardCoinCost"),   F.Param(TEXT("InCost")));
        F.Set(TEXT("bCanAffordCost"), F.Param(TEXT("bInCanAfford")));
        SetTB(F, TEXT("TxtCoinCost"), I2S(F, F.Param(TEXT("InCost"))));
        FK2Val Picked = SelCol(F, F.Param(TEXT("bInCanAfford")), MkCol(F, 1.00f, 0.86f, 0.24f), MkCol(F, 1.00f, 0.26f, 0.26f));
        FK2Val SCol = F.MakeStruct(FSlateColor::StaticStruct(), { { TEXT("SpecifiedColor"), Picked } });
        F.CallOn(F.Var(TEXT("TxtCoinCost")), UTextBlock::StaticClass(), TEXT("SetColorAndOpacity"), { FK2Arg::Named(TEXT("InColorAndOpacity"), SCol) });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetCardHighlight"), Diag, {
            FK2ParamSpec::In(TEXT("bEnabled"), BoolT), FK2ParamSpec::In(TEXT("bHovered"), BoolT), FK2ParamSpec::In(TEXT("bSelected"), BoolT),
        });
        F.IfElse(!F.Param(TEXT("bEnabled")), [&] {
            F.CallOn(F.Var(TEXT("BorderLockedVeil")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
        }, [&] {
            F.CallOn(F.Var(TEXT("BorderLockedVeil")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        FK2Val Col = SelCol(F, F.Var(TEXT("bDiscardMarked")), MkCol(F, 0.95f, 0.14f, 0.18f),
                            SelCol(F, F.Param(TEXT("bSelected")), MkCol(F, 1.00f, 0.42f, 0.06f),
                                   SelCol(F, F.Param(TEXT("bHovered")), MkCol(F, 1.00f, 0.82f, 0.20f), MkCol(F, 0.0f, 0.0f, 0.0f, 0.0f))));
        F.CallOn(F.Var(TEXT("BorderOuterFrame")), UBorder::StaticClass(), TEXT("SetBrushColor"), { Col });
        F.IfElse(F.BoolAnd(F.Param(TEXT("bHovered")), F.Var(TEXT("CardCoinCost")) > F.Int(0)), [&] {
            F.CallOn(F.Var(TEXT("BorderCoinCost")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
        }, [&] {
            F.CallOn(F.Var(TEXT("BorderCoinCost")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetCardDiscardMarked"), Diag, { FK2ParamSpec::In(TEXT("bMarked"), BoolT) });
        F.Set(TEXT("bDiscardMarked"), F.Param(TEXT("bMarked")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetCardVisualData"), Diag, {
            FK2ParamSpec::In(TEXT("InName"), StrT),      FK2ParamSpec::In(TEXT("InRank"), IntT),
            FK2ParamSpec::In(TEXT("InIconPath"), StrT),  FK2ParamSpec::In(TEXT("bInEnabled"), BoolT),
            FK2ParamSpec::In(TEXT("bInHovered"), BoolT), FK2ParamSpec::In(TEXT("bInSelected"), BoolT),
            FK2ParamSpec::In(TEXT("InCoinCost"), IntT),  FK2ParamSpec::In(TEXT("bInCanAfford"), BoolT),
        });
        SetTB(F, TEXT("TxtCardName"), F.Param(TEXT("InName")));
        SetTB(F, TEXT("TxtCardRank"), F.Str(TEXT("R")) + I2S(F, F.Param(TEXT("InRank"))));
        F.SelfCall(TEXT("SetCardCoinCost"), {
            FK2Arg::Named(TEXT("InCost"), F.Param(TEXT("InCoinCost"))), FK2Arg::Named(TEXT("bInCanAfford"), F.Param(TEXT("bInCanAfford"))),
        });
        F.SelfCall(TEXT("SetCardHighlight"), {
            FK2Arg::Named(TEXT("bEnabled"), F.Param(TEXT("bInEnabled"))), FK2Arg::Named(TEXT("bHovered"), F.Param(TEXT("bInHovered"))),
            FK2Arg::Named(TEXT("bSelected"), F.Param(TEXT("bInSelected"))),
        });
        SetImgPath(F, TEXT("ImgCardArt"), F.Param(TEXT("InIconPath")));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 5. Replicated diegetic screen state on BP_DGR_GameManager
// ============================================================================
void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType StrT = FK2Emitter::PinString(), BoolT = FK2Emitter::PinBool(), IntT = FK2Emitter::PinInt(), IntArrT = FK2Emitter::PinArray(IntT);
    auto AddR = [&](const TCHAR* Name, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = true; S.bRepNotify = bRepN;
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
    const FEdGraphPinType IntT = FK2Emitter::PinInt(), IntArrT = FK2Emitter::PinArray(IntT);

    {
        FK2Builder R = FK2Builder::BeginOnRep(GMBP, TEXT("RepDiegeticScreenRevision"), Diag);
        FK2Val BC = R.Var(TEXT("BarCounter")), Cr = R.Var(TEXT("BattleCore"));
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
            FK2Val SC = F.Var(TEXT("SeatController")), Cr = F.Var(TEXT("BattleCore"));
            auto ClearSeated = [&] {
                F.Set(TEXT("bRepHasSeatedPlayer"), F.Bool(false));
                F.Set(TEXT("RepActivePlayerName"), F.Str(TEXT("")));
                F.ArrClear(F.Var(TEXT("RepActiveHandCards")));
                F.ArrClear(F.Var(TEXT("RepActiveHandRanks")));
            };
            F.IfAnd({ [&] { return F.Var(TEXT("bRoundActive")); }, [&] { return SC.IsValidObj(); }, [&] { return Cr.IsValidObj(); } }, [&] {
                FK2Val SPS = F.ExtGet(SC, SeatClass, TEXT("SeatedPlayerState"));
                F.IfElse(SPS.IsValidObj(), [&] {
                    F.Set(TEXT("bRepHasSeatedPlayer"), F.Bool(true));
                    F.Set(TEXT("RepActivePlayerName"), F.CallOn(SPS, APlayerState::StaticClass(), TEXT("GetPlayerName")));
                    FK2Val Key; F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), SPS, Key);
                    FK2Val Coins; F.SelfCall(TEXT("GetPlayerCoins"),     { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Coins, TEXT("Coins")) });
                    FK2Val LP;    F.SelfCall(TEXT("GetPlayerCurrentLP"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(LP, TEXT("CurrentLP")) });
                    FK2Val Souls; FK2Val HasS = F.MapTryGet(F.Var(TEXT("PlayerActiveSoulsCountByKey")), Key, Souls);
                    F.Set(TEXT("RepActivePlayerCoins"),      Coins);
                    F.Set(TEXT("RepActivePlayerLP"),         LP);
                    F.Set(TEXT("RepActivePlayerSoulsCount"), SelInt(F, HasS, Souls, F.Int(0)));
                    F.Set(TEXT("RepActivePlayerAlcohol"),    F.ExtGet(Cr, CoreClass, TEXT("PlayerCurrentAlcohol")));
                    FK2Val EffM; F.CallOn(Cr, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(EffM, TEXT("MaxAlc")) });
                    F.Set(TEXT("RepActivePlayerAlcoholMax"), EffM);
                    FK2Val Cards; F.SelfCall(TEXT("GetPlayerHandArrays"), { FK2Arg::Named(TEXT("PlayerKey"), Key), FK2Arg::Out(Cards, TEXT("Cards")) });
                    F.DeclareLocal(TEXT("Ranks"), IntArrT); F.ArrClear(F.Var(TEXT("Ranks")));
                    F.ForEach(Cards, [&](const FK2Val&, const FK2Val& CID) {
                        FK2Val Rk; F.CallOn(Cr, CoreClass, TEXT("GetSkillRank"), { FK2Arg::Named(TEXT("SkillID"), CID), FK2Arg::Out(Rk, TEXT("Rank")) });
                        F.ArrAdd(F.Var(TEXT("Ranks")), Rk + F.Int(1));
                    });
                    F.Set(TEXT("RepActiveHandCards"), Cards);
                    F.Set(TEXT("RepActiveHandRanks"), F.Var(TEXT("Ranks")));
                }, ClearSeated);
            }, ClearSeated);

            FK2Val Coin = F.Var(TEXT("CoinFlipActor"));
            F.IfElse(Coin.IsValidObj(), [&] {
                FK2Val CP; F.CallOn(Coin, CoinClass, TEXT("GetCurrentPhase"), { FK2Arg::Out(CP, TEXT("Phase")) });
                F.Set(TEXT("bRepCoinActive"), F.ExtGet(Coin, CoinClass, TEXT("bCoinActive")));
                F.Set(TEXT("RepCoinPhase"),   CP);
            }, [&] {
                F.Set(TEXT("bRepCoinActive"), F.Bool(false));
            });
            F.Set(TEXT("RepDiegeticScreenRevision"), F.Var(TEXT("RepDiegeticScreenRevision")) + F.Int(1));
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return true;
}

} // namespace DGRK2
