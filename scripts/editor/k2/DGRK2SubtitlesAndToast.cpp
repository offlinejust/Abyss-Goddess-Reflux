#include "DGRK2SubtitlesAndToast.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "FSDGameUserSettings.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

// ============================================================================
// 1. W_DGR_SubtitlesOverlay (28 DRG <-> 15 DGR locales + 3-line stack)
// ============================================================================
UWidgetBlueprint* BuildSubtitlesOverlay(FString& OutErr) {
    UDataTable* LocBarFemmeDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Bar_Femme.DT_DGR_Loc_Bar_Femme"), OutErr);
    if (!LocBarFemmeDT) { OutErr = TEXT("DT_DGR_Loc_Bar_Femme not found"); return nullptr; }

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SubtitlesOverlay"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_SubtitlesOverlay"); return nullptr; }

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = RootCanvas;

    UBorder* Container = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SubtitleContainer"));
    Container->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        Container->SetBrushFromTexture(DlgBoxTex);
        Container->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.90f));
    } else {
        Container->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.082f, 0.88f));
    }
    Container->SetPadding(FMargin(14.0f, 6.0f));
    Container->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* BorderSlot = RootCanvas->AddChildToCanvas(Container)) {
        BorderSlot->SetAnchors(FAnchors(0.5f, 0.75f, 0.5f, 0.75f));
        BorderSlot->SetAlignment(FVector2D(0.5f, 1.0f));
        BorderSlot->SetAutoSize(true);
        BorderSlot->SetPosition(FVector2D(0.0f, 0.0f));
    }

    USizeBox* SubSizeBox = WBP->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SubtitleSizeBox"));
    SubSizeBox->bIsVariable = true; SubSizeBox->SetMinDesiredWidth(580.0f); SubSizeBox->SetMaxDesiredWidth(860.0f);
    Container->SetContent(SubSizeBox);

    UVerticalBox* Stack = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SubtitleStack"));
    Stack->bIsVariable = true; SubSizeBox->SetContent(Stack);

    for (const TCHAR* Name : { TEXT("Line0Text"), TEXT("Line1Text"), TEXT("Line2Text") }) {
        UTextBlock* TB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.94f, 0.88f, 1.0f)));
        TB->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
        TB->SetJustification(ETextJustify::Center);
        TB->SetAutoWrapText(true);
        TB->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* VSlot = Stack->AddChildToVerticalBox(TB)) {
            VSlot->SetPadding(FMargin(0.0f, 2.0f)); VSlot->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    FK2Diag Diag;
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT   = FK2Emitter::PinString();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType NameT  = FK2Emitter::PinName();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();

    FK2Emitter::AddVariable(WBP, TEXT("Line0ExpireTime"),    FloatT, { TEXT("0.0") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("Line1ExpireTime"),    FloatT, { TEXT("0.0") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("Line2ExpireTime"),    FloatT, { TEXT("0.0") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastDisplayedText"),  StrT,   { TEXT("") },    Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastResolvedLocale"), StrT,   { TEXT("en") },  Diag);
    FK2Emitter::AddVariable(WBP, TEXT("DisplayedLineCount"), IntT,   { TEXT("0") },   Diag);

    // ResolveDGRLocale(InCulture) -> LocaleColumn
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ResolveDGRLocale"), Diag, {
            FK2ParamSpec::In(TEXT("InCulture"), StrT),
            FK2ParamSpec::Out(TEXT("LocaleColumn"), StrT),
        });
        F.Set(TEXT("LocaleColumn"), F.Str(TEXT("en")));
        struct FMapE { const TCHAR* C; const TCHAR* Col; };
        const FMapE Maps[] = {
            { TEXT("en"), TEXT("en") }, { TEXT("en-drg"), TEXT("en") }, { TEXT("ja"), TEXT("ja") },
            { TEXT("ko"), TEXT("ko") }, { TEXT("ru"), TEXT("ru") }, { TEXT("fr"), TEXT("fr") },
            { TEXT("de"), TEXT("de") }, { TEXT("es-ES"), TEXT("es") }, { TEXT("es"), TEXT("es") },
            { TEXT("es-419"), TEXT("es_419") }, { TEXT("it"), TEXT("it") }, { TEXT("pt-BR"), TEXT("pt_br") },
            { TEXT("pl"), TEXT("pl") }, { TEXT("tr"), TEXT("tr") }, { TEXT("zh-CN"), TEXT("zh_hans") },
            { TEXT("zh-Hans"), TEXT("zh_hans") }, { TEXT("zh-TW"), TEXT("zh_hant") },
            { TEXT("zh-Hant"), TEXT("zh_hant") }, { TEXT("th"), TEXT("th") },
        };
        for (const FMapE& M : Maps) {
            FK2Val Eq = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { F.Param(TEXT("InCulture")), F.Str(M.C) });
            F.If(Eq, [&] { F.Set(TEXT("LocaleColumn"), F.Str(M.Col)); F.Return(); });
        }
        F.End();
    }

    // GetLocalizedBarFemmeText(RowName, CultureOverride) -> LocalizedText
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("GetLocalizedBarFemmeText"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"), NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("LocalizedText"), StrT),
        });
        F.DeclareLocal(TEXT("Cult"), StrT);
        F.IfElse(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("CultureOverride")) }) > F.Int(0), [&] {
            F.Set(TEXT("Cult"), F.Param(TEXT("CultureOverride")));
        }, [&] {
            F.Set(TEXT("Cult"), F.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture")));
        });
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Var(TEXT("Cult"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        F.Set(TEXT("LastResolvedLocale"), Col);
        F.TryRow(LocBarFemmeDT, F.Param(TEXT("RowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("LocalizedText"), Row.Field(TEXT("en")));
            for (const TCHAR* C : { TEXT("ru"), TEXT("ja"), TEXT("zh_hans"), TEXT("zh_hant"), TEXT("ko"),
                                    TEXT("fr"), TEXT("de"), TEXT("pl"), TEXT("pt_br"), TEXT("es"),
                                    TEXT("es_419"), TEXT("it"), TEXT("tr"), TEXT("th") }) {
                FK2Val Eq = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Col, F.Str(C) });
                F.If(Eq, [&] { F.Set(TEXT("LocalizedText"), Row.Field(C)); F.Return(); });
            }
        });
        F.End();
    }

    UEnum* VisEnum = StaticEnum<ESlateVisibility>();

    // AddSubtitleLine(InSpeaker, InText, InDuration)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("AddSubtitleLine"), Diag, {
            FK2ParamSpec::In(TEXT("InSpeaker"), StrT),
            FK2ParamSpec::In(TEXT("InText"), StrT),
            FK2ParamSpec::In(TEXT("InDuration"), FloatT),
        });
        FK2Val US = F.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        F.If(US.IsValidObj(), [&] {
            FK2Val ShowS = F.CallOn(US, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"));
            FK2Val NonEmpty = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("InText")) }) > F.Int(0);
            F.If(F.BoolAnd(ShowS, NonEmpty), [&] {
                FK2Val Formatted = F.Param(TEXT("InSpeaker")) + F.Str(TEXT(": ")) + F.Param(TEXT("InText"));
                FK2Val FormattedT = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Formatted });
                FK2Val L0 = F.Var(TEXT("Line0Text")), L1 = F.Var(TEXT("Line1Text")), L2 = F.Var(TEXT("Line2Text"));
                F.CallOn(L2, UTextBlock::StaticClass(), TEXT("SetText"), { F.CallOn(L1, UTextBlock::StaticClass(), TEXT("GetText")) });
                F.Set(TEXT("Line2ExpireTime"), F.Var(TEXT("Line1ExpireTime")));
                F.CallOn(L2, UWidget::StaticClass(), TEXT("SetVisibility"), { F.CallOn(L1, UWidget::StaticClass(), TEXT("GetVisibility")) });
                F.CallOn(L1, UTextBlock::StaticClass(), TEXT("SetText"), { F.CallOn(L0, UTextBlock::StaticClass(), TEXT("GetText")) });
                F.Set(TEXT("Line1ExpireTime"), F.Var(TEXT("Line0ExpireTime")));
                F.CallOn(L1, UWidget::StaticClass(), TEXT("SetVisibility"), { F.CallOn(L0, UWidget::StaticClass(), TEXT("GetVisibility")) });
                F.CallOn(L0, UTextBlock::StaticClass(), TEXT("SetText"), { FormattedT });
                FK2Val Now = F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
                FK2Val SafeD = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { F.Param(TEXT("InDuration")), F.Float(1.5f) });
                F.Set(TEXT("Line0ExpireTime"), Now + SafeD);
                F.CallOn(L0, UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
                F.CallOn(F.Var(TEXT("SubtitleContainer")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
                F.Set(TEXT("LastDisplayedText"), Formatted);
                F.Set(TEXT("DisplayedLineCount"), F.Var(TEXT("DisplayedLineCount")) + F.Int(1));
            });
        });
        F.End();
    }

    // RefreshExpiredLines()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshExpiredLines"), Diag);
        F.DeclareLocal(TEXT("AnyVis"), BoolT); F.Set(TEXT("AnyVis"), F.Bool(false));
        FK2Val Now = F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
        struct FLinePair { const TCHAR* TVar; const TCHAR* EVar; };
        for (const FLinePair& LP : { FLinePair{ TEXT("Line0Text"), TEXT("Line0ExpireTime") },
                                     FLinePair{ TEXT("Line1Text"), TEXT("Line1ExpireTime") },
                                     FLinePair{ TEXT("Line2Text"), TEXT("Line2ExpireTime") } }) {
            F.IfElse(F.Var(LP.EVar) > Now, [&] {
                F.Set(TEXT("AnyVis"), F.Bool(true));
            }, [&] {
                F.CallOn(F.Var(LP.TVar), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
            });
        }
        F.If(!F.Var(TEXT("AnyVis")), [&] {
            F.CallOn(F.Var(TEXT("SubtitleContainer")), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.End();
    }

    // ClearSubtitles()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ClearSubtitles"), Diag);
        for (const TCHAR* EV : { TEXT("Line0ExpireTime"), TEXT("Line1ExpireTime"), TEXT("Line2ExpireTime") })
            F.Set(EV, F.Float(0.0f));
        for (const TCHAR* WV : { TEXT("Line0Text"), TEXT("Line1Text"), TEXT("Line2Text"), TEXT("SubtitleContainer") })
            F.CallOn(F.Var(WV), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        F.End();
    }

    // Construct: load native font & start 0.1s RefreshExpiredLines timer
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        FK2Val FontObj = Ev.LoadAsset(Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
        Ev.If(FontObj.IsValidObj(), [&] {
            FK2Val FInfo = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), {
                { TEXT("FontObject"), FontObj },
                { TEXT("Size"),       Ev.Int(18) },
            });
            for (const TCHAR* TV : { TEXT("Line0Text"), TEXT("Line1Text"), TEXT("Line2Text") })
                Ev.CallOn(Ev.Var(TV), UTextBlock::StaticClass(), TEXT("SetFont"), { FK2Arg::Named(TEXT("InFontInfo"), FInfo) });
        });
        Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
            FK2Arg::Named(TEXT("Object"),       Ev.Self()),
            FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("RefreshExpiredLines"))),
            FK2Arg::Named(TEXT("Time"),         Ev.Float(0.1f)),
            FK2Arg::Named(TEXT("bLooping"),     Ev.Bool(true)),
        });
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

// ============================================================================
// 2. W_DGR_LevelUpToast (top-right FIFO non-overlapping toast queue + fade/slide)
// ============================================================================
UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) { OutErr = TEXT("BuildLevelUpToastWidget: LocBP missing"); return nullptr; }
    UClass* LocClass = LocBP->GeneratedClass;

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_LevelUpToast"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_LevelUpToast"); return nullptr; }

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WBP->WidgetTree->RootWidget = RootCanvas;

    UVerticalBox* Stack = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ToastStack"));
    Stack->bIsVariable = true; Stack->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Stack)) {
        Slot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
        Slot->SetAlignment(FVector2D(1.0f, 0.0f));
        Slot->SetPosition(FVector2D(-36.0f, 160.0f));
        Slot->SetAutoSize(true);
    }

    const TArray<FName> LineVars = { TEXT("Line0"), TEXT("Line1"), TEXT("Line2"), TEXT("Line3"), TEXT("Line4"), TEXT("Line5") };
    const FLinearColor GoldColor(1.0f, 0.85f, 0.36f, 1.0f);
    const FLinearColor CreamColor(0.96f, 0.94f, 0.88f, 1.0f);
    for (int32 i = 0; i < LineVars.Num(); ++i) {
        UTextBlock* TB = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LineVars[i]);
        TB->bIsVariable = true;
        TB->SetColorAndOpacity(FSlateColor(i == 0 ? GoldColor : CreamColor));
        TB->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.90f));
        TB->SetJustification(ETextJustify::Right);
        FSlateFontInfo DF = TB->Font; DF.Size = (i == 0) ? 30 : 24; TB->SetFont(DF);
        TB->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* VS = Stack->AddChildToVerticalBox(TB)) {
            VS->SetPadding(FMargin(0.0f, 2.0f)); VS->SetHorizontalAlignment(HAlign_Right);
        }
    }

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType StrArrT = FK2Emitter::PinArray(StrT);
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();

    FK2Emitter::AddVariable(WBP, TEXT("bToastActive"),        BoolT,   { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("ElapsedTime"),         FloatT,  { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("ActiveLineCount"),     IntT,    { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("TotalDuration"),       FloatT,  { TEXT("4.5") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastToastLevel"),      IntT,    { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("QueuedToastPayloads"), StrArrT, Plain,             Diag);

    // HideAllLines()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HideAllLines"), Diag);
        for (const FName& LV : LineVars)
            F.CallOn(F.Var(LV), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        F.End();
    }

    // ApplyLineText(Index, Text)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ApplyLineText"), Diag, {
            FK2ParamSpec::In(TEXT("Index"), IntT),
            FK2ParamSpec::In(TEXT("Text"),  StrT),
        });
        FK2Val AsTxt = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Param(TEXT("Text")) });
        FK2Val Slide0 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), { F.Float(28.0f), F.Float(0.0f) });
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            F.If(F.Param(TEXT("Index")) == F.Int(i), [&] {
                FK2Val L = F.Var(LineVars[i]);
                F.CallOn(L, UTextBlock::StaticClass(), TEXT("SetText"), { AsTxt });
                F.CallOn(L, UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::HitTestInvisible) });
                F.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderOpacity"), { F.Float(0.0f) });
                F.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderTranslation"), { Slide0 });
                F.Return();
            });
        }
        F.End();
    }

    // PlayToastPayload(Payload)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("PlayToastPayload"), Diag, {
            FK2ParamSpec::In(TEXT("Payload"), StrT),
        });
        FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                              { F.Param(TEXT("Payload")), F.Str(TEXT("\t")), F.Bool(false) });
        F.SelfCall(TEXT("HideAllLines"));
        F.DeclareLocal(TEXT("Cnt"), IntT); F.Set(TEXT("Cnt"), F.Int(0));
        for (int32 i = 0; i < 6; ++i) {
            F.If(F.ArrLen(Parts) > F.Int(i), [&] {
                FK2Val Txt = F.ArrGet(Parts, F.Int(i));
                F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Txt }) > F.Int(0), [&] {
                    F.SelfCall(TEXT("ApplyLineText"), {
                        FK2Arg::Named(TEXT("Index"), F.Var(TEXT("Cnt"))),
                        FK2Arg::Named(TEXT("Text"),  Txt),
                    });
                    F.Set(TEXT("Cnt"), F.Var(TEXT("Cnt")) + F.Int(1));
                });
            });
        }
        F.If(F.Var(TEXT("Cnt")) > F.Int(0), [&] {
            FK2Val CntM1 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"),
                                  { F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Var(TEXT("Cnt")) - F.Int(1), F.Int(0) }) });
            F.Set(TEXT("ActiveLineCount"), F.Var(TEXT("Cnt")));
            F.Set(TEXT("TotalDuration"),   F.Float(5.60f) + CntM1 * F.Float(0.26f));
            F.Set(TEXT("ElapsedTime"),     F.Float(0.0f));
            F.Set(TEXT("bToastActive"),    F.Bool(true));
            F.If(F.ArrLen(Parts) > F.Int(6), [&] {
                FK2Val Tag = F.ArrGet(Parts, F.Int(6));
                F.If(Tag == F.Str(TEXT("levelup")), [&] {
                    FK2Val S = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LevelUp.SW_DGR_LevelUp")), USoundBase::StaticClass());
                    F.If(S.IsValidObj(), [&] {
                        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"),
                               { FK2Arg::Named(TEXT("Sound"), S), FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.45f)) });
                    });
                });
                F.If(Tag == F.Str(TEXT("soul")), [&] {
                    FK2Val S = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Gain.SW_DGR_Soul_Gain")), USoundBase::StaticClass());
                    F.If(S.IsValidObj(), [&] {
                        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"),
                               { FK2Arg::Named(TEXT("Sound"), S), FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.35f)) });
                    });
                });
            });
        });
        F.End();
    }

    // EnqueueEncodedToast, EnqueueCustomToast, TryDequeueNextToast
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnqueueEncodedToast"), Diag, { FK2ParamSpec::In(TEXT("Payload"), StrT) });
        F.IfElse(F.Var(TEXT("bToastActive")), [&] {
            F.ArrAdd(F.Var(TEXT("QueuedToastPayloads")), F.Param(TEXT("Payload")));
        }, [&] {
            F.SelfCall(TEXT("PlayToastPayload"), { FK2Arg::Named(TEXT("Payload"), F.Param(TEXT("Payload"))) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnqueueCustomToast"), Diag, {
            FK2ParamSpec::In(TEXT("Header"), StrT), FK2ParamSpec::In(TEXT("Line1"), StrT),
            FK2ParamSpec::In(TEXT("Line2"), StrT),  FK2ParamSpec::In(TEXT("Line3"), StrT),
            FK2ParamSpec::In(TEXT("SoundTag"), StrT),
        });
        FK2Val Sep = F.Str(TEXT("\t"));
        FK2Val Enc = F.Param(TEXT("Header")) + Sep + F.Param(TEXT("Line1")) + Sep +
                     F.Param(TEXT("Line2")) + Sep + F.Param(TEXT("Line3")) + Sep +
                     F.Str(TEXT("")) + Sep + F.Str(TEXT("")) + Sep + F.Param(TEXT("SoundTag"));
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Enc) });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("TryDequeueNextToast"), Diag);
        F.DeclareLocal(TEXT("Next"), StrT);
        F.If(F.ArrLen(F.Var(TEXT("QueuedToastPayloads"))) > F.Int(0), [&] {
            F.Set(TEXT("Next"), F.ArrGet(F.Var(TEXT("QueuedToastPayloads")), F.Int(0)));
            F.ArrRemoveAt(F.Var(TEXT("QueuedToastPayloads")), F.Int(0));
            F.SelfCall(TEXT("PlayToastPayload"), { FK2Arg::Named(TEXT("Payload"), F.Var(TEXT("Next"))) });
        });
        F.End();
    }

    // ShowLevelUpToast(12 int params)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ShowLevelUpToast"), Diag, {
            FK2ParamSpec::In(TEXT("OldLevel"), IntT),   FK2ParamSpec::In(TEXT("NewLevel"), IntT),
            FK2ParamSpec::In(TEXT("OldAlcMax"), IntT),  FK2ParamSpec::In(TEXT("NewAlcMax"), IntT),
            FK2ParamSpec::In(TEXT("OldHandLim"), IntT), FK2ParamSpec::In(TEXT("NewHandLim"), IntT),
            FK2ParamSpec::In(TEXT("OldTricks"), IntT),  FK2ParamSpec::In(TEXT("NewTricks"), IntT),
            FK2ParamSpec::In(TEXT("OldLP"), IntT),      FK2ParamSpec::In(TEXT("NewLP"), IntT),
            FK2ParamSpec::In(TEXT("OldSoulCap"), IntT), FK2ParamSpec::In(TEXT("NewSoulCap"), IntT),
        });
        F.Set(TEXT("LastToastLevel"), F.Param(TEXT("NewLevel")));
        FK2Val Cult = F.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentLanguage"));
        FK2Val HdrPref, LblAlc, LblHnd, LblTrk, LblLP, LblSC;
        F.Call(LocClass, TEXT("GetLevelUpToastStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), Cult),
            FK2Arg::Out(HdrPref, TEXT("HeaderPrefix")), FK2Arg::Out(LblAlc, TEXT("AlcMaxLabel")),
            FK2Arg::Out(LblHnd, TEXT("HandLimitLabel")), FK2Arg::Out(LblTrk, TEXT("TricksLabel")),
            FK2Arg::Out(LblLP, TEXT("IronWillLabel")),  FK2Arg::Out(LblSC, TEXT("SoulCapLabel")),
        });
        auto I2S = [&](const FK2Val& V) { return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V }); };
        auto StatLine = [&](const FK2Val& Lbl, const FK2Val& OldV, const FK2Val& NewV) {
            return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), Lbl + I2S(OldV) + F.Str(TEXT(" → ")) + I2S(NewV)),
                FK2Arg::Named(TEXT("B"), F.Str(TEXT(""))),
                FK2Arg::Named(TEXT("bPickA"), NewV > OldV),
            });
        };
        FK2Val Sep = F.Str(TEXT("\t"));
        FK2Val Payload = (HdrPref + I2S(F.Param(TEXT("OldLevel"))) + F.Str(TEXT(" → ")) + I2S(F.Param(TEXT("NewLevel")))) + Sep
            + StatLine(LblAlc, F.Param(TEXT("OldAlcMax")),  F.Param(TEXT("NewAlcMax")))  + Sep
            + StatLine(LblHnd, F.Param(TEXT("OldHandLim")), F.Param(TEXT("NewHandLim"))) + Sep
            + StatLine(LblTrk, F.Param(TEXT("OldTricks")),  F.Param(TEXT("NewTricks")))  + Sep
            + StatLine(LblLP,  F.Param(TEXT("OldLP")),      F.Param(TEXT("NewLP")))      + Sep
            + StatLine(LblSC,  F.Param(TEXT("OldSoulCap")), F.Param(TEXT("NewSoulCap"))) + Sep
            + F.Str(TEXT("levelup"));
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Payload) });
        F.End();
    }

    // EventGraph: Construct (Acumin_Pro_Condensed font) & Tick (smooth fade/slide)
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        FK2Val FontObj = Ev.LoadAsset(Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
        Ev.If(FontObj.IsValidObj(), [&] {
            FK2Val HdrF = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), { { TEXT("FontObject"), FontObj }, { TEXT("Size"), Ev.Int(30) } });
            FK2Val RowF = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), { { TEXT("FontObject"), FontObj }, { TEXT("Size"), Ev.Int(24) } });
            for (int32 i = 0; i < LineVars.Num(); ++i)
                Ev.CallOn(Ev.Var(LineVars[i]), UTextBlock::StaticClass(), TEXT("SetFont"),
                          { FK2Arg::Named(TEXT("InFontInfo"), i == 0 ? HdrF : RowF) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Ev.If(Ev.Var(TEXT("bToastActive")), [&] {
            Ev.Set(TEXT("ElapsedTime"), Ev.Var(TEXT("ElapsedTime")) + Ev.Param(TEXT("InDeltaTime")));
            FK2Val El = Ev.Var(TEXT("ElapsedTime"));
            Ev.IfElse(El >= Ev.Var(TEXT("TotalDuration")), [&] {
                Ev.Set(TEXT("bToastActive"), Ev.Bool(false));
                Ev.SelfCall(TEXT("HideAllLines"));
                Ev.SelfCall(TEXT("TryDequeueNextToast"));
            }, [&] {
                FK2Val AC = Ev.Var(TEXT("ActiveLineCount"));
                FK2Val Cm1F = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { AC - Ev.Int(1) });
                FK2Val OutBase = Cm1F * Ev.Float(0.14f) + Ev.Float(5.15f);
                for (int32 i = 0; i < LineVars.Num(); ++i) {
                    Ev.If(Ev.Int(i) < AC, [&] {
                        FK2Val TIn = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"),
                                             { (El - Ev.Float(i * 0.14f)) / Ev.Float(0.35f), Ev.Float(0.0f), Ev.Float(1.0f) });
                        FK2Val Inv = Ev.Float(1.0f) - TIn;
                        FK2Val EIn = Ev.Float(1.0f) - (Inv * Inv * Inv);
                        FK2Val TOut = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"),
                                              { (El - (OutBase + Ev.Float(i * 0.12f))) / Ev.Float(0.40f), Ev.Float(0.0f), Ev.Float(1.0f) });
                        FK2Val EOut = TOut * TOut;
                        FK2Val Alpha = EIn * (Ev.Float(1.0f) - EOut);
                        FK2Val OffX = (Ev.Float(1.0f) - EIn) * Ev.Float(28.0f) + EOut * Ev.Float(20.0f);
                        FK2Val Tr = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), { OffX, Ev.Float(0.0f) });
                        FK2Val L = Ev.Var(LineVars[i]);
                        Ev.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderOpacity"), { Alpha });
                        Ev.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderTranslation"), { Tr });
                    });
                }
            });
        });
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

} // namespace DGRK2
