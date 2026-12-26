#include "DGRK2NativeSubtitles.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "FSDGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "PlayerCharacter.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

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
    const FEdGraphPinType StrT   = FK2Emitter::PinString();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType FltT   = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();

    FK2Emitter::AddVariable(GMBP, TEXT("LastNativeSubtitleSpeaker"),   StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("LastNativeSubtitleText"),      StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("NativeSubtitleDispatchCount"), IntT, { TEXT("0") }, Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubSpeaker"),       StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubText"),          StrT, { TEXT("") },  Diag);
    FK2Emitter::AddVariable(GMBP, TEXT("ActiveFemmeSubEndTime"),       FltT, { TEXT("0.0") }, Diag);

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
            FK2Val NonEmpty = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("InText")) }) > F.Int(0);
            F.If(F.BoolAnd(ShowS, NonEmpty), [&] {
                FK2Val TxtT  = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Param(TEXT("InText")) });
                FK2Val SafeD = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { F.Param(TEXT("InDuration")), F.Float(1.5f) });
                FK2Val UpSpk = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), { F.Param(TEXT("InSpeaker")) });
                FK2Val SpkT  = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { UpSpk });
                FK2Val EndT  = F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")) + SafeD;

                F.Set(TEXT("ActiveFemmeSubSpeaker"), UpSpk);
                F.Set(TEXT("ActiveFemmeSubText"),    F.Param(TEXT("InText")));
                F.Set(TEXT("ActiveFemmeSubEndTime"), EndT);

                FK2Val Pawn = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), { F.Int(0) });
                F.TryCast(Pawn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                    F.DeclareLocal(TEXT("bDispatchedRound"), BoolT);
                    F.Set(TEXT("bDispatchedRound"), F.Bool(false));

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
                            if (bMarkRound) F.Set(TEXT("bDispatchedRound"), F.Bool(true));
                            F.Set(TEXT("LastNativeSubtitleSpeaker"), UpSpk);
                            F.Set(TEXT("LastNativeSubtitleText"),    F.Param(TEXT("InText")));
                            F.Set(TEXT("NativeSubtitleDispatchCount"), F.Var(TEXT("NativeSubtitleDispatchCount")) + F.Int(1));
                        });
                    };

                    // Pass A: active & visible W_DGR_PlayerHUD -> FemmeNativeSubtitle
                    FK2Val PHUDs;
                    F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                        FK2Arg::Named(TEXT("WidgetClass"),  F.Cls(PHUDClass)),
                        FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
                        FK2Arg::Out(PHUDs, TEXT("FoundWidgets")),
                    });
                    F.ForEach(PHUDs, [&](const FK2Val&, const FK2Val& Item) {
                        F.TryCast(Item, PHUDClass, [&](const FK2Val& PH) {
                            FK2Val Active = F.BoolAnd(F.CallOn(PH, UUserWidget::StaticClass(), TEXT("IsInViewport")),
                                                      F.CallOn(PH, UWidget::StaticClass(), TEXT("IsVisible")));
                            F.If(Active, [&] {
                                PushToSubWidget(F.ExtGet(PH, PHUDClass, TEXT("FemmeNativeSubtitle")), true);
                            });
                        });
                    });

                    // Pass B: outside round -> Space Rig HUD_Subtitles::SubtitleShout
                    F.If(!F.Var(TEXT("bDispatchedRound")), [&] {
                        FK2Val HUDs;
                        F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                            FK2Arg::Named(TEXT("WidgetClass"),  F.Cls(HUDSubClass)),
                            FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
                            FK2Arg::Out(HUDs, TEXT("FoundWidgets")),
                        });
                        F.ForEach(HUDs, [&](const FK2Val&, const FK2Val& Item) {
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

    // 2. ResumeActiveFemmeSubtitle()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ResumeActiveFemmeSubtitle"), Diag);
        FK2Val Rem = F.Var(TEXT("ActiveFemmeSubEndTime")) - F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
        FK2Val HasTxt = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Var(TEXT("ActiveFemmeSubText")) }) > F.Int(0);
        F.If(F.BoolAnd(Rem > F.Float(0.15f), HasTxt), [&] {
            F.SelfCall(TEXT("DispatchNativeFemmeSubtitle"), {
                FK2Arg::Named(TEXT("InSpeaker"),  F.Var(TEXT("ActiveFemmeSubSpeaker"))),
                FK2Arg::Named(TEXT("InText"),     F.Var(TEXT("ActiveFemmeSubText"))),
                FK2Arg::Named(TEXT("InDuration"), Rem),
            });
        });
        F.End();
    }

    // 3. ScheduleResumeFemmeSubtitle()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ScheduleResumeFemmeSubtitle"), Diag);
        FK2Val Rem = F.Var(TEXT("ActiveFemmeSubEndTime")) - F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
        F.If(Rem > F.Float(0.15f), [&] {
            F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
                FK2Arg::Named(TEXT("Object"),       F.Self()),
                FK2Arg::Named(TEXT("FunctionName"), F.Str(TEXT("ResumeActiveFemmeSubtitle"))),
                FK2Arg::Named(TEXT("Time"),         F.Float(0.10f)),
                FK2Arg::Named(TEXT("bLooping"),     F.Bool(false)),
            });
        });
        F.End();
    }

    // 4. ClearNativeFemmeSubtitle()
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("ClearNativeFemmeSubtitle"), Diag);
        F.Set(TEXT("ActiveFemmeSubEndTime"), F.Float(0.0f));
        F.Set(TEXT("ActiveFemmeSubText"),    F.Str(TEXT("")));
        auto CollapseAll = [&](UClass* WCls, const TCHAR* PropName) {
            FK2Val Found;
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                FK2Arg::Named(TEXT("WidgetClass"),  F.Cls(WCls)),
                FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
                FK2Arg::Out(Found, TEXT("FoundWidgets")),
            });
            F.ForEach(Found, [&](const FK2Val&, const FK2Val& Item) {
                F.TryCast(Item, WCls, [&](const FK2Val& W) {
                    FK2Val Sub = F.ExtGet(W, WCls, PropName);
                    F.If(Sub.IsValidObj(), [&] {
                        F.CallOn(Sub, UWidget::StaticClass(), TEXT("SetVisibility"),
                                 { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                    });
                });
            });
        };
        CollapseAll(PHUDClass,   TEXT("FemmeNativeSubtitle"));
        CollapseAll(HUDSubClass, TEXT("SubtitleShout"));
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRK2
