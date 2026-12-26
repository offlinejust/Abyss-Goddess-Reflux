#pragma once

#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Widget.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WindowManager.h"
#include "WindowWidget.h"

namespace DGRK2 {

// Adds onto BP_DGR_PlayerBridge:
//   - Server_SetSoulInspectHandState(GestureId) -> GM->Server_HandleSoulInspectHandState
//   - EnsureToastWidgetReady() -> lazy-creates & attaches W_DGR_LevelUpToast on local client
//   - Client_NotifySoulAbsorbed(SoulRowName) -> queues soul absorbed toast on W_DGR_LevelUpToast
//   - Client_NotifySoulsEjected(SoulCount) -> queues Femme ejected souls toast on W_DGR_LevelUpToast
//   - RefreshEscapeStatsPanel() -> updates W_DGR_EscapeStatsPanel with personal DGR dwarf stats
//   - TryInjectOrRefreshEscapeStats() -> shows W_DGR_EscapeStatsPanel overlay while MENU_EscapeMenu is open, collapses when closed
//   - OnRep_* handlers for pending souls, alcohol max, active/pending/buff soul CSVs, and card ranks
inline bool AddPlayerBridgeSoulAndEscapeHooks(
    UBlueprint* BridgeBP, UClass* GMClass, UClass* EscapeStatsClass,
    UClass* ToastClass, UClass* SoulCatalogClass, FString& OutErr) {
    if (!BridgeBP || !GMClass || !EscapeStatsClass || !ToastClass || !SoulCatalogClass) {
        OutErr = TEXT("Null dependency in AddPlayerBridgeSoulAndEscapeHooks");
        return false;
    }

    FK2Diag Diag;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType NameT = FK2Emitter::PinName();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();

    FK2VarSpec Plain;
    FK2Emitter::AddVariable(BridgeBP, TEXT("InjectedEscapeStatsPanel"),
                            FK2Emitter::PinObject(EscapeStatsClass), Plain, Diag);

    // 1. Server_SetSoulInspectHandState(GestureId: FName)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BridgeBP, TEXT("Server_SetSoulInspectHandState"), Diag,
            { FK2ParamSpec::In(TEXT("GestureId"), NameT) },
            FUNC_Net | FUNC_NetServer | FUNC_NetReliable);
        FK2Val GMA = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) });
        Ev.TryCast(GMA, GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleSoulInspectHandState"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("GestureId"),   Ev.Param(TEXT("GestureId"))),
            });
        });
        Ev.End();
    }

    // 2. EnsureToastWidgetReady() -> bool
    {
        FK2Builder F = FK2Builder::BeginFunction(BridgeBP, TEXT("EnsureToastWidgetReady"), Diag, {}, &BoolT);
        F.DeclareLocal(TEXT("Ok"), BoolT);
        F.Set(TEXT("Ok"), F.Bool(false));
        FK2Val Own = F.Call(AActor::StaticClass(), TEXT("GetOwner"));
        F.TryCast(Own, APlayerController::StaticClass(), [&](const FK2Val& PC) {
            FK2Val IsLoc = F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController"));
            F.If(IsLoc, [&] {
                F.If(!F.Var(TEXT("LevelUpToastWidget")).IsValidObj(), [&] {
                    FK2Val W = F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), {
                        FK2Arg::Named(TEXT("WidgetType"),   F.Cls(ToastClass)),
                        FK2Arg::Named(TEXT("OwningPlayer"), PC),
                    });
                    F.TryCast(W, ToastClass, [&](const FK2Val& TW) {
                        F.Set(TEXT("LevelUpToastWidget"), TW);
                    });
                });
                F.If(F.Var(TEXT("LevelUpToastWidget")).IsValidObj(), [&] {
                    FK2Val InVP = F.CallOn(F.Var(TEXT("LevelUpToastWidget")), UUserWidget::StaticClass(), TEXT("IsInViewport"));
                    F.If(!InVP, [&] {
                        F.CallOn(F.Var(TEXT("LevelUpToastWidget")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                                 { FK2Arg::Named(TEXT("ZOrder"), F.Int(100000)) });
                    });
                    F.Set(TEXT("Ok"), F.Bool(true));
                });
            });
        });
        F.Return(F.Var(TEXT("Ok")));
        F.End();
    }

    // 3. Client_NotifySoulAbsorbed(SoulRowName: FName)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BridgeBP, TEXT("Client_NotifySoulAbsorbed"), Diag,
            { FK2ParamSpec::In(TEXT("SoulRowName"), NameT) },
            FUNC_Net | FUNC_NetClient | FUNC_NetReliable);
        FK2Val Ready = Ev.SelfCall(TEXT("EnsureToastWidgetReady"));
        Ev.If(Ready, [&] {
            FK2Val SName, ShortEff, AbsSuf;
            Ev.Call(SoulCatalogClass, TEXT("GetSoulDisplayStrings"), {
                FK2Arg::Named(TEXT("SoulRowName"), Ev.Param(TEXT("SoulRowName"))),
                FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(SName, TEXT("SoulName")),
            });
            Ev.Call(SoulCatalogClass, TEXT("GetSoulShortEffectText"), {
                FK2Arg::Named(TEXT("SoulRowName"), Ev.Param(TEXT("SoulRowName"))),
                FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(ShortEff, TEXT("ShortEffect")),
            });
            Ev.Call(SoulCatalogClass, TEXT("GetSoulUIStrings"), {
                FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(AbsSuf, TEXT("SoulAbsorbedSuffix")),
            });
            Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                FK2Arg::Named(TEXT("Header"),   SName + AbsSuf),
                FK2Arg::Named(TEXT("Line1"),    ShortEff),
                FK2Arg::Named(TEXT("Line2"),    Ev.Str(TEXT(""))),
                FK2Arg::Named(TEXT("Line3"),    Ev.Str(TEXT(""))),
                FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("soul"))),
            });
        });
        Ev.End();
    }

    // 4. Client_NotifySoulsEjected(SoulCount: int32)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BridgeBP, TEXT("Client_NotifySoulsEjected"), Diag,
            { FK2ParamSpec::In(TEXT("SoulCount"), IntT) },
            FUNC_Net | FUNC_NetClient | FUNC_NetReliable);
        Ev.If(Ev.Param(TEXT("SoulCount")) > Ev.Int(0), [&] {
            FK2Val Ready = Ev.SelfCall(TEXT("EnsureToastWidgetReady"));
            Ev.If(Ready, [&] {
                FK2Val EjPref, EjSub;
                Ev.Call(SoulCatalogClass, TEXT("GetSoulUIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                    FK2Arg::Out(EjPref, TEXT("SoulsEjectedPrefix")),
                    FK2Arg::Out(EjSub,  TEXT("SoulsEjectedSub")),
                });
                FK2Val CntS = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Ev.Param(TEXT("SoulCount")) });
                Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                    FK2Arg::Named(TEXT("Header"),   EjPref + CntS),
                    FK2Arg::Named(TEXT("Line1"),    EjSub),
                    FK2Arg::Named(TEXT("Line2"),    Ev.Str(TEXT(""))),
                    FK2Arg::Named(TEXT("Line3"),    Ev.Str(TEXT(""))),
                    FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("eject"))),
                });
            });
        });
        Ev.End();
    }

    // 5. RefreshEscapeStatsPanel()
    {
        FK2Builder F = FK2Builder::BeginFunction(BridgeBP, TEXT("RefreshEscapeStatsPanel"), Diag);
        F.If(F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
            FK2Val GMA = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { F.Cls(GMClass) });
            F.TryCast(GMA, GMClass, [&](const FK2Val& GM) {
                F.DeclareLocal(TEXT("RoundCsv"), StrT);
                F.Set(TEXT("RoundCsv"), F.Var(TEXT("RepActiveBuffRowsCsv")));
                F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Var(TEXT("RepPendingSoulRowsCsv")) }) > F.Int(0), [&] {
                    F.IfElse(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Var(TEXT("RoundCsv")) }) > F.Int(0), [&] {
                        F.Set(TEXT("RoundCsv"), F.Var(TEXT("RoundCsv")) + F.Str(TEXT(",")) + F.Var(TEXT("RepPendingSoulRowsCsv")));
                    }, [&] {
                        F.Set(TEXT("RoundCsv"), F.Var(TEXT("RepPendingSoulRowsCsv")));
                    });
                });
                F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), EscapeStatsClass, TEXT("RefreshStatsData"), {
                    FK2Arg::Named(TEXT("CurrentLevel"),   F.ExtGet(GM, GMClass, TEXT("CurrentLevel"))),
                    FK2Arg::Named(TEXT("CurrentRound"),   F.ExtGet(GM, GMClass, TEXT("CurrentRound"))),
                    FK2Arg::Named(TEXT("bHardMode"),      F.ExtGet(GM, GMClass, TEXT("bHardMode"))),
                    FK2Arg::Named(TEXT("bPaidEntry"),     F.Var(TEXT("bHasPaidEntry"))),
                    FK2Arg::Named(TEXT("HellCoins"),      F.Var(TEXT("HellCoins"))),
                    FK2Arg::Named(TEXT("LiverXP"),        F.Var(TEXT("RepLiverXP"))),
                    FK2Arg::Named(TEXT("AlcoholMax"),     F.Var(TEXT("RepAlcoholMax"))),
                    FK2Arg::Named(TEXT("AlcPenalty"),     F.Var(TEXT("RepAlcPenalty"))),
                    FK2Arg::Named(TEXT("CurrentLP"),      F.Var(TEXT("RepCurrentLP"))),
                    FK2Arg::Named(TEXT("ActiveSoulsCsv"), F.Var(TEXT("RepActiveSoulRowsCsv"))),
                    FK2Arg::Named(TEXT("RoundBuffsCsv"),  F.Var(TEXT("RoundCsv"))),
                    FK2Arg::Named(TEXT("CardRanksCsv"),   F.Var(TEXT("RepCardRanksCsv"))),
                });
            });
        });
        F.End();
    }

    // 6. TryInjectOrRefreshEscapeStats(): shows W_DGR_EscapeStatsPanel above MENU_EscapeMenu (ZOrder 90000) and collapses on close
    {
        FK2Builder F = FK2Builder::BeginFunction(BridgeBP, TEXT("TryInjectOrRefreshEscapeStats"), Diag);
        F.DeclareLocal(TEXT("bIsEscOpen"), BoolT);
        F.Set(TEXT("bIsEscOpen"), F.Bool(false));

        FK2Val WM = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WM.IsValidObj(), [&] {
            FK2Val Win = F.CallOn(WM, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"));
            F.If(Win.IsValidObj(), [&] {
                FK2Val ClsObj = F.Call(UGameplayStatics::StaticClass(), TEXT("GetObjectClass"), { Win });
                FK2Val ClsName = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetClassDisplayName"), { ClsObj });
                FK2Val IsEsc = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), {
                    FK2Arg::Named(TEXT("SearchIn"),  ClsName),
                    FK2Arg::Named(TEXT("Substring"), F.Str(TEXT("EscapeMenu"))),
                    FK2Arg::Named(TEXT("bUseCase"),  F.Bool(false)),
                });
                F.If(IsEsc, [&] { F.Set(TEXT("bIsEscOpen"), F.Bool(true)); });
            });
        });

        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        F.IfElse(F.Var(TEXT("bIsEscOpen")), [&] {
            F.If(!F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
                FK2Val Own = F.Call(AActor::StaticClass(), TEXT("GetOwner"));
                F.TryCast(Own, APlayerController::StaticClass(), [&](const FK2Val& PC) {
                    FK2Val IsLoc = F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController"));
                    F.If(IsLoc, [&] {
                        FK2Val W = F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("Create"), {
                            FK2Arg::Named(TEXT("WidgetType"),   F.Cls(EscapeStatsClass)),
                            FK2Arg::Named(TEXT("OwningPlayer"), PC),
                        });
                        F.TryCast(W, EscapeStatsClass, [&](const FK2Val& EW) {
                            F.Set(TEXT("InjectedEscapeStatsPanel"), EW);
                        });
                    });
                });
            });
            F.If(F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
                FK2Val InVP = F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), UUserWidget::StaticClass(), TEXT("IsInViewport"));
                F.If(!InVP, [&] {
                    F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                             { FK2Arg::Named(TEXT("ZOrder"), F.Int(90000)) });
                });
                F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), UWidget::StaticClass(), TEXT("SetVisibility"),
                         { F.Enum(VisEnum, (int64)ESlateVisibility::SelfHitTestInvisible) });
                F.SelfCall(TEXT("RefreshEscapeStatsPanel"));
            });
        }, [&] {
            F.If(F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), UWidget::StaticClass(), TEXT("SetVisibility"),
                         { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                F.ExtSet(F.Var(TEXT("InjectedEscapeStatsPanel")), EscapeStatsClass, TEXT("bDrawerOpen"), F.Bool(false));
                FK2Val Drw = F.ExtGet(F.Var(TEXT("InjectedEscapeStatsPanel")), EscapeStatsClass, TEXT("StatsDrawer"));
                F.If(Drw.IsValidObj(), [&] {
                    F.CallOn(Drw, UWidget::StaticClass(), TEXT("SetVisibility"),
                             { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                });
            });
        });
        F.End();
    }

    // 7. OnRep handlers for newly replicated soul/stats fields
    {
        FK2Builder R = FK2Builder::BeginOnRep(BridgeBP, TEXT("RepPendingSoulsCount"), Diag);
        R.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        R.SelfCall(TEXT("RefreshEscapeStatsPanel"));
        R.End();
    }
    for (const TCHAR* RepVar : {
        TEXT("RepAlcoholMax"), TEXT("RepActiveSoulRowsCsv"),
        TEXT("RepPendingSoulRowsCsv"), TEXT("RepActiveBuffRowsCsv"), TEXT("RepCardRanksCsv")
    }) {
        FK2Builder R = FK2Builder::BeginOnRep(BridgeBP, RepVar, Diag);
        R.SelfCall(TEXT("RefreshEscapeStatsPanel"));
        R.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
