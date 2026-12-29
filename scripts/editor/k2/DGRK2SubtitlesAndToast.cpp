#include "DGRK2SubtitlesAndToast.h"

#include "DGRBlueprintBuilder.h"
#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "FSDGameUserSettings.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "PlayerCharacter.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

// ============================================================================
// 1. W_DGR_LevelUpToast (top-right FIFO non-overlapping toast queue + fade/slide)
// ============================================================================
UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("BuildLevelUpToastWidget: LocBP missing");
        return nullptr;
    }
    UClass* LocClass = LocBP->GeneratedClass;

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_LevelUpToast"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) {
        OutErr = TEXT("Failed to create UWidgetBlueprint W_DGR_LevelUpToast");
        return nullptr;
    }

    const FDGRTheme Theme = FDGRTheme::LoadDefault();
    FWidgetTreeBuilder UI(WBP->WidgetTree, Theme);
    UCanvasPanel* RootCanvas = UI.MakeRootCanvas();

    UVerticalBox* Stack = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ToastStack"));
    Stack->bIsVariable = true;
    Stack->SetVisibility(ESlateVisibility::HitTestInvisible);
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Stack)) {
        Slot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
        Slot->SetAlignment(FVector2D(1.0f, 0.0f));
        Slot->SetPosition(FVector2D(-36.0f, 160.0f));
        Slot->SetAutoSize(true);
    }

    const TArray<FName> LineVars = {
        TEXT("Line0"), TEXT("Line1"), TEXT("Line2"),
        TEXT("Line3"), TEXT("Line4"), TEXT("Line5"),
    };
    const FLinearColor CreamColor(0.96f, 0.94f, 0.88f, 1.0f);
    for (int32 i = 0; i < LineVars.Num(); ++i) {
        UTextBlock* TB = UI.AddTextBlock(LineVars[i], TEXT(""), i == 0 ? 30 : 24, i == 0 ? Theme.Gold : CreamColor, true);
        TB->SetJustification(ETextJustify::Right);
        TB->SetVisibility(ESlateVisibility::Collapsed);
        if (UVerticalBoxSlot* VS = Stack->AddChildToVerticalBox(TB)) {
            VS->SetPadding(FMargin(0.0f, 2.0f));
            VS->SetHorizontalAlignment(HAlign_Right);
        }
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);

    FK2Diag Diag;
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType StrArrT = FK2Emitter::PinArray(StrT);

    FK2Emitter::AddVariable(WBP, TEXT("bToastActive"),        BoolT,   { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("ElapsedTime"),         FloatT,  { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("ActiveLineCount"),     IntT,    { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("TotalDuration"),       FloatT,  { TEXT("4.5") },   Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LastToastLevel"),      IntT,    { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(WBP, TEXT("QueuedToastPayloads"), StrArrT, {},                Diag);

    // HideAllLines()
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HideAllLines"), Diag);
        for (const FName& LV : LineVars) {
            SetWidgetVisibility(F, LV, ESlateVisibility::Collapsed);
        }
        F.End();
    }

    // ApplyLineText(Index, Text)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("ApplyLineText"), Diag, {
            FK2ParamSpec::In(TEXT("Index"), IntT),
            FK2ParamSpec::In(TEXT("Text"),  StrT),
        });
        FK2Val Slide0 = MakeVector2D(F, 28.0f, 0.0f);
        for (int32 i = 0; i < LineVars.Num(); ++i) {
            F.If(F.Param(TEXT("Index")) == i, [&] {
                SetTextBlockString(F, LineVars[i], F.Param(TEXT("Text")));
                SetWidgetVisibility(F, LineVars[i], ESlateVisibility::HitTestInvisible);
                FK2Val L = F.Var(LineVars[i]);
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
        FK2Val Parts = ParseIntoArray(F, F.Param(TEXT("Payload")), TEXT("\t"), false);
        F.SelfCall(TEXT("HideAllLines"));
        F.Local(TEXT("Cnt"), F.Int(0));

        for (int32 i = 0; i < 6; ++i) {
            F.If(F.ArrLen(Parts) > i, [&] {
                FK2Val Txt = F.ArrGet(Parts, i);
                F.If(StringLength(F, Txt) > 0, [&] {
                    F.SelfCall(TEXT("ApplyLineText"), {
                        FK2Arg::Named(TEXT("Index"), F.Var(TEXT("Cnt"))),
                        FK2Arg::Named(TEXT("Text"),  Txt),
                    });
                    F.Set(TEXT("Cnt"), F.Var(TEXT("Cnt")) + 1);
                });
            });
        }

        F.If(F.Var(TEXT("Cnt")) > 0, [&] {
            FK2Val CntM1 = IntToFloat(F, MaxInt(F, F.Var(TEXT("Cnt")) - 1, F.Int(0)));
            F.Set(TEXT("ActiveLineCount"), F.Var(TEXT("Cnt")));
            F.Set(TEXT("TotalDuration"),   F.Float(5.60f) + CntM1 * 0.26f);
            F.Set(TEXT("ElapsedTime"),     0.0f);
            F.Set(TEXT("bToastActive"),    true);

            F.If(F.ArrLen(Parts) > 6, [&] {
                FK2Val Tag = F.ArrGet(Parts, 6);
                F.If(Tag == TEXT("levelup"), [&] {
                    PlaySound2DByPath(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LevelUp.SW_DGR_LevelUp")), 0.45f);
                });
                F.If(Tag == TEXT("soul"), [&] {
                    PlaySound2DByPath(F, F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Gain.SW_DGR_Soul_Gain")), 0.35f);
                });
            });
        });
        F.End();
    }

    // Queue management
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnqueueEncodedToast"), Diag, {
            FK2ParamSpec::In(TEXT("Payload"), StrT),
        });
        F.IfElse(F.Var(TEXT("bToastActive")), [&] {
            F.ArrAdd(F.Var(TEXT("QueuedToastPayloads")), F.Param(TEXT("Payload")));
        }, [&] {
            F.SelfCall(TEXT("PlayToastPayload"), { FK2Arg::Named(TEXT("Payload"), F.Param(TEXT("Payload"))) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("EnqueueCustomToast"), Diag, {
            FK2ParamSpec::In(TEXT("Header"), StrT),
            FK2ParamSpec::In(TEXT("Line1"), StrT),
            FK2ParamSpec::In(TEXT("Line2"), StrT),
            FK2ParamSpec::In(TEXT("Line3"), StrT),
            FK2ParamSpec::In(TEXT("SoundTag"), StrT),
        });
        FK2Val Enc = F.Param(TEXT("Header")) + TEXT("\t") + F.Param(TEXT("Line1")) + TEXT("\t")
                   + F.Param(TEXT("Line2")) + TEXT("\t") + F.Param(TEXT("Line3")) + TEXT("\t\t\t")
                   + F.Param(TEXT("SoundTag"));
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Enc) });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("TryDequeueNextToast"), Diag);
        F.Local(TEXT("Next"), StrT);
        F.If(F.ArrLen(F.Var(TEXT("QueuedToastPayloads"))) > 0, [&] {
            F.Set(TEXT("Next"), F.ArrGet(F.Var(TEXT("QueuedToastPayloads")), 0));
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
            FK2Arg::Out(HdrPref, TEXT("HeaderPrefix")),
            FK2Arg::Out(LblAlc,  TEXT("AlcMaxLabel")),
            FK2Arg::Out(LblHnd,  TEXT("HandLimitLabel")),
            FK2Arg::Out(LblTrk,  TEXT("TricksLabel")),
            FK2Arg::Out(LblLP,   TEXT("IronWillLabel")),
            FK2Arg::Out(LblSC,   TEXT("SoulCapLabel")),
        });

        auto StatLine = [&](const FK2Val& Lbl, const FK2Val& OldV, const FK2Val& NewV) {
            return SelectString(F, NewV > OldV,
                Lbl + IntToString(F, OldV) + TEXT(" -> ") + IntToString(F, NewV),
                F.Str(TEXT("")));
        };

        FK2Val Payload = (HdrPref + IntToString(F, F.Param(TEXT("OldLevel"))) + TEXT(" -> ") + IntToString(F, F.Param(TEXT("NewLevel"))))
            + TEXT("\t") + StatLine(LblAlc, F.Param(TEXT("OldAlcMax")),  F.Param(TEXT("NewAlcMax")))
            + TEXT("\t") + StatLine(LblHnd, F.Param(TEXT("OldHandLim")), F.Param(TEXT("NewHandLim")))
            + TEXT("\t") + StatLine(LblTrk, F.Param(TEXT("OldTricks")),  F.Param(TEXT("NewTricks")))
            + TEXT("\t") + StatLine(LblLP,  F.Param(TEXT("OldLP")),      F.Param(TEXT("NewLP")))
            + TEXT("\t") + StatLine(LblSC,  F.Param(TEXT("OldSoulCap")), F.Param(TEXT("NewSoulCap")))
            + TEXT("\tlevelup");
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Payload) });
        F.End();
    }

    // EventGraph: Construct & Tick
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        EmitConstructFonts(Ev, {
            { TEXT("Line0"), 30, 3 }, { TEXT("Line1"), 24, 2 }, { TEXT("Line2"), 24, 2 },
            { TEXT("Line3"), 24, 2 }, { TEXT("Line4"), 24, 2 }, { TEXT("Line5"), 24, 2 },
        }, TEXT("/Game/DGR_Mod/UI/Fonts/F_DGR_Digits.F_DGR_Digits"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Ev.If(Ev.Var(TEXT("bToastActive")), [&] {
            Ev.Set(TEXT("ElapsedTime"), Ev.Var(TEXT("ElapsedTime")) + Ev.Param(TEXT("InDeltaTime")));
            FK2Val El = Ev.Var(TEXT("ElapsedTime"));
            Ev.IfElse(El >= Ev.Var(TEXT("TotalDuration")), [&] {
                Ev.Set(TEXT("bToastActive"), false);
                Ev.SelfCall(TEXT("HideAllLines"));
                Ev.SelfCall(TEXT("TryDequeueNextToast"));
            }, [&] {
                FK2Val AC = Ev.Var(TEXT("ActiveLineCount"));
                FK2Val OutBase = IntToFloat(Ev, AC - 1) * 0.14f + 5.15f;
                for (int32 i = 0; i < LineVars.Num(); ++i) {
                    Ev.If(Ev.Int(i) < AC, [&] {
                        FK2Val TIn = ClampFloat(Ev, (El - (i * 0.14f)) / 0.35f, Ev.Float(0.0f), Ev.Float(1.0f));
                        FK2Val Inv = Ev.Float(1.0f) - TIn;
                        FK2Val EIn = Ev.Float(1.0f) - (Inv * Inv * Inv);
                        FK2Val TOut = ClampFloat(Ev, (El - (OutBase + (i * 0.12f))) / 0.40f, Ev.Float(0.0f), Ev.Float(1.0f));
                        FK2Val EOut = TOut * TOut;
                        FK2Val Alpha = EIn * (Ev.Float(1.0f) - EOut);
                        FK2Val OffX = (Ev.Float(1.0f) - EIn) * 28.0f + EOut * 20.0f;
                        FK2Val L = Ev.Var(LineVars[i]);
                        Ev.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderOpacity"), { Alpha });
                        Ev.CallOn(L, UWidget::StaticClass(), TEXT("SetRenderTranslation"), { MakeVector2D(Ev, OffX, Ev.Float(0.0f)) });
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

// ============================================================================
// 2. Native DRG Subtitle Routing on BP_DGR_GameManager
// ============================================================================
bool AddNativeSubtitleHelpers(
    UBlueprint* GMBP, UWidgetBlueprint* PlayerHUDWBP,
    UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
    FString& OutErr) {
    if (!GMBP || !PlayerHUDWBP || !PlayerHUDWBP->GeneratedClass ||
        !HUDSubtitlesStub || !HUDSubtitlesStub->GeneratedClass ||
        !UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Missing GMBP, PlayerHUDWBP, or vanilla HUD_Subtitles/UI_Subtitle stubs");
        return false;
    }

    UClass* PHUDClass   = PlayerHUDWBP->GeneratedClass;
    UClass* HUDSubClass = HUDSubtitlesStub->GeneratedClass;
    UClass* UISubClass  = UISubtitleStub->GeneratedClass;

    FK2Diag Diag;
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType FltT = FK2Emitter::PinFloat();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();

    FK2Emitter::AddVariable(GMBP, TEXT("LastNativeSubtitleSpeaker"),   StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastNativeSubtitleText"),      StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("NativeSubtitleDispatchCount"), IntT, { TEXT("0") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubSpeaker"),       StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubText"),          StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubEndTime"),       FltT, { TEXT("0.0") }, Diag);

    auto GetWidgets = [](FK2Builder& F, UClass* WidgetClass) {
        FK2Val Found;
        F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
            FK2Arg::Named(TEXT("WidgetClass"),  F.Cls(WidgetClass)),
            FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
            FK2Arg::Out(Found, TEXT("FoundWidgets")),
        });
        return Found;
    };

    // 1. DispatchNativeFemmeSubtitle(InSpeaker, InText, InDuration)
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("DispatchNativeFemmeSubtitle"), Diag, {
            FK2ParamSpec::In(TEXT("InSpeaker"),  StrT),
            FK2ParamSpec::In(TEXT("InText"),     StrT),
            FK2ParamSpec::In(TEXT("InDuration"), FltT),
        });
        FK2Val US = F.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        F.If(US.IsValidObj(), [&] {
            FK2Val ShowS = F.CallOn(US, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"));
            F.If(F.BoolAnd(ShowS, StringLength(F, F.Param(TEXT("InText"))) > 0), [&] {
                FK2Val TxtT  = StringToText(F, F.Param(TEXT("InText")));
                FK2Val SafeD = FMax(F, F.Param(TEXT("InDuration")), F.Float(1.5f));
                FK2Val UpSpk = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), { F.Param(TEXT("InSpeaker")) });
                FK2Val SpkT  = StringToText(F, UpSpk);

                F.Set(TEXT("ActiveFemmeSubSpeaker"), UpSpk);
                F.Set(TEXT("ActiveFemmeSubText"),    F.Param(TEXT("InText")));
                F.Set(TEXT("ActiveFemmeSubEndTime"), GetGameTimeSeconds(F) + SafeD);

                FK2Val Pawn = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), { F.Int(0) });
                F.TryCast(Pawn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                    F.Local(TEXT("bDispatchedRound"), F.Bool(false));

                    auto PushToSubWidget = [&](const FK2Val& SubW, bool bMarkRound) {
                        F.If(SubW.IsValidObj(), [&] {
                            F.CallOn(SubW, UISubClass, TEXT("ShoutStart"), {
                                FK2Arg::Named(TEXT("InSender"),   Ch),
                                FK2Arg::Named(TEXT("InText"),     TxtT),
                                FK2Arg::Named(TEXT("InDuration"), SafeD),
                            });
                            FK2Val SenderTB = F.ExtGet(SubW, UISubClass, TEXT("SubtitleSender"));
                            F.If(SenderTB.IsValidObj(), [&] {
                                F.CallOn(SenderTB, UTextBlock::StaticClass(), TEXT("SetText"), { SpkT });
                            });
                            if (bMarkRound) F.Set(TEXT("bDispatchedRound"), true);
                            F.Set(TEXT("LastNativeSubtitleSpeaker"), UpSpk);
                            F.Set(TEXT("LastNativeSubtitleText"),    F.Param(TEXT("InText")));
                            F.Set(TEXT("NativeSubtitleDispatchCount"), F.Var(TEXT("NativeSubtitleDispatchCount")) + 1);
                        });
                    };

                    // Pass A: active & visible W_DGR_PlayerHUD -> FemmeNativeSubtitle
                    F.ForEach(GetWidgets(F, PHUDClass), [&](const FK2Val&, const FK2Val& Item) {
                        F.TryCast(Item, PHUDClass, [&](const FK2Val& PH) {
                            FK2Val Active = F.BoolAnd(
                                F.CallOn(PH, UUserWidget::StaticClass(), TEXT("IsInViewport")),
                                F.CallOn(PH, UWidget::StaticClass(), TEXT("IsVisible")));
                            F.If(Active, [&] {
                                PushToSubWidget(F.ExtGet(PH, PHUDClass, TEXT("FemmeNativeSubtitle")), true);
                            });
                        });
                    });

                    // Pass B: outside round -> Space Rig HUD_Subtitles::SubtitleShout
                    F.If(!F.Var(TEXT("bDispatchedRound")), [&] {
                        F.ForEach(GetWidgets(F, HUDSubClass), [&](const FK2Val&, const FK2Val& Item) {
                            F.TryCast(Item, HUDSubClass, [&](const FK2Val& HUD) {
                                PushToSubWidget(F.ExtGet(HUD, HUDSubClass, TEXT("SubtitleShout")), false);
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 2. ResumeActiveFemmeSubtitle() & 3. ScheduleResumeFemmeSubtitle()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ResumeActiveFemmeSubtitle"), Diag);
        FK2Val Rem = F.Var(TEXT("ActiveFemmeSubEndTime")) - GetGameTimeSeconds(F);
        F.If(F.BoolAnd(Rem > 0.15f, StringLength(F, F.Var(TEXT("ActiveFemmeSubText"))) > 0), [&] {
            F.SelfCall(TEXT("DispatchNativeFemmeSubtitle"), {
                FK2Arg::Named(TEXT("InSpeaker"),  F.Var(TEXT("ActiveFemmeSubSpeaker"))),
                FK2Arg::Named(TEXT("InText"),     F.Var(TEXT("ActiveFemmeSubText"))),
                FK2Arg::Named(TEXT("InDuration"), Rem),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ScheduleResumeFemmeSubtitle"), Diag);
        FK2Val Rem = F.Var(TEXT("ActiveFemmeSubEndTime")) - GetGameTimeSeconds(F);
        F.If(Rem > 0.15f, [&] {
            SetSelfTimer(F, TEXT("ResumeActiveFemmeSubtitle"), F.Float(0.10f), false);
        });
        F.End();
    }

    // 4. ClearNativeFemmeSubtitle() — never collapses round vanilla dwarf subtitles
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearNativeFemmeSubtitle"), Diag);
        F.Set(TEXT("ActiveFemmeSubEndTime"), 0.0f);
        F.Set(TEXT("ActiveFemmeSubText"),    TEXT(""));
        F.Local(TEXT("bRoundHudActive"), F.Bool(false));

        F.ForEach(GetWidgets(F, PHUDClass), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, PHUDClass, [&](const FK2Val& W) {
                FK2Val Active = F.BoolAnd(
                    F.CallOn(W, UUserWidget::StaticClass(), TEXT("IsInViewport")),
                    F.CallOn(W, UWidget::StaticClass(), TEXT("IsVisible")));
                F.If(Active, [&] { F.Set(TEXT("bRoundHudActive"), true); });
                FK2Val Sub = F.ExtGet(W, PHUDClass, TEXT("FemmeNativeSubtitle"));
                F.If(Sub.IsValidObj(), [&] {
                    F.CallOn(Sub, UWidget::StaticClass(), TEXT("SetVisibility"), {
                        F.Enum(VisEnum, static_cast<int64>(ESlateVisibility::Collapsed)),
                    });
                });
            });
        });

        F.If(!F.Var(TEXT("bRoundHudActive")), [&] {
            F.ForEach(GetWidgets(F, HUDSubClass), [&](const FK2Val&, const FK2Val& Item) {
                F.TryCast(Item, HUDSubClass, [&](const FK2Val& W) {
                    FK2Val Sub = F.ExtGet(W, HUDSubClass, TEXT("SubtitleShout"));
                    F.If(Sub.IsValidObj(), [&] {
                        F.CallOn(Sub, UWidget::StaticClass(), TEXT("SetVisibility"), {
                            F.Enum(VisEnum, static_cast<int64>(ESlateVisibility::Collapsed)),
                        });
                    });
                });
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRK2
