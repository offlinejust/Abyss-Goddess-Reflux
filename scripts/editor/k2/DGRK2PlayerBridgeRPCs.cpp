#include "DGRK2PlayerBridgeInternal.h"
#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "FSDGameInstance.h"
#include "FSDSaveGame.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {
namespace {

constexpr uint32 kNetClientRel = FUNC_Net | FUNC_NetClient | FUNC_NetReliable;
constexpr uint32 kNetServerRel = FUNC_Net | FUNC_NetServer | FUNC_NetReliable;

void AddSimpleServerRpc(UBlueprint* BP, UClass* GMClass, FK2Diag& Diag, const TCHAR* RpcName, const TCHAR* GMFn) {
    FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, RpcName, Diag, {}, kNetServerRel);
    FK2Val GMA = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) });
    Ev.TryCast(GMA, GMClass, [&](const FK2Val& GM) {
        Ev.CallOn(GM, GMClass, GMFn, { FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))) });
    }, [&] {
        Ev.Print(Ev.Str(FString::Printf(TEXT("[DGR ERROR] %s: BP_DGR_GameManager not found"), RpcName)), false);
    });
    Ev.End();
}

} // namespace

bool AddPlayerBridgeRPCsAndOnReps(
    UBlueprint* BP, UClass* GMClass, UClass* SoulRepClass,
    UClass* ToastClass, UClass* SoulCatalogClass, FK2Diag& Diag) {
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);

    // --- All Server RPCs ---
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_RequestStartOrContinueGame"), Diag,
                                                     { FK2ParamSpec::In(TEXT("bRequestedHardMode"), BoolT) }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleStartOrContinueRequest"), {
                FK2Arg::Named(TEXT("RequesterPS"),        Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("bRequestedHardMode"), Ev.Param(TEXT("bRequestedHardMode"))),
            });
        });
        Ev.End();
    }
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_RequestCashOut"),       TEXT("Server_HandleCashOutRequest"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_ActivateIronWill"),     TEXT("Server_HandleActivateIronWill"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_Surrender"),            TEXT("Server_HandleSurrender"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_StopGame"),             TEXT("Server_HandleStopGame"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_PlayBoard"),            TEXT("Server_HandlePlayBoard"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_ProceedToSelectGlass"), TEXT("Server_HandleProceedToSelectGlass"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_RerollBoard"),          TEXT("Server_HandleRerollBoard"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_StandUp"),              TEXT("Server_HandleStandUp"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_AcceptSuggestedRule"),  TEXT("Server_HandleAcceptSuggestedRule"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_RerollSuggestedRule"),  TEXT("Server_HandleRerollSuggestedRule"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_DrawRestartRound"),     TEXT("Server_HandleDrawRestartRound"));
    AddSimpleServerRpc(BP, GMClass, Diag, TEXT("Server_DrawContinueLater"),    TEXT("Server_HandleDrawContinueLater"));
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_ConfirmEntryPaid"), Diag, {}, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleConfirmEntryPaid"), { FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))) });
        }, [&] {
            Ev.SelfCall(TEXT("Client_CancelEntryPayment"), { FK2Arg::Named(TEXT("Reason"), Ev.Str(TEXT("Менеджер игры недоступен — оплата входа возвращена"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_StopCoinFlip"), Diag, { FK2ParamSpec::In(TEXT("ClientStopPhase"), IntT) }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleStopCoinFlip"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("ClientStopPhase"), Ev.Param(TEXT("ClientStopPhase"))),
            });
        }, [&] { Ev.Print(Ev.Str(TEXT("[DGR ERROR] Server_StopCoinFlip: BP_DGR_GameManager not found")), false); });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_SetChoiceHandState"), Diag, { FK2ParamSpec::In(TEXT("ChoiceGestureId"), NameT) }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleSetChoiceHandState"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("ChoiceGestureId"), Ev.Param(TEXT("ChoiceGestureId"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_SetSoulInspectHandState"), Diag, { FK2ParamSpec::In(TEXT("GestureId"), NameT) }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleSoulInspectHandState"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("GestureId"), Ev.Param(TEXT("GestureId"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_UseTrickCard"), Diag, {
            FK2ParamSpec::In(TEXT("HandIndex"), IntT), FK2ParamSpec::In(TEXT("TargetGlassIdx"), IntT),
        }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleUseTrickCard"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("HandIndex"), Ev.Param(TEXT("HandIndex"))),
                FK2Arg::Named(TEXT("TargetGlassIdx"), Ev.Param(TEXT("TargetGlassIdx"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DiscardCards"), Diag, { FK2ParamSpec::In(TEXT("DiscardIndices"), IntArrT) }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDiscardCards"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("DiscardIndices"), Ev.Param(TEXT("DiscardIndices"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_SelectGlass"), Diag, {
            FK2ParamSpec::In(TEXT("GlassIdx0"), IntT), FK2ParamSpec::In(TEXT("GlassIdx1"), IntT),
        }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleSelectGlass"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("GlassIdx0"), Ev.Param(TEXT("GlassIdx0"))),
                FK2Arg::Named(TEXT("GlassIdx1"), Ev.Param(TEXT("GlassIdx1"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_SetHoveredGlass"), Diag, {
            FK2ParamSpec::In(TEXT("HoveredIdx"), IntT), FK2ParamSpec::In(TEXT("Selected0Idx"), IntT),
        }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleSetHoveredGlass"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("HoveredIdx"), Ev.Param(TEXT("HoveredIdx"))),
                FK2Arg::Named(TEXT("Selected0Idx"), Ev.Param(TEXT("Selected0Idx"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_ReplaceSoulSlot"), Diag, {
            FK2ParamSpec::In(TEXT("SpotIndex"), IntT), FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), IntT),
            FK2ParamSpec::In(TEXT("ExpectedSoulRow"), NameT),
        }, kNetServerRel);
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) }), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleReplaceSoulSlot"), {
                FK2Arg::Named(TEXT("RequesterPS"),      Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("SpotIndex"),        Ev.Param(TEXT("SpotIndex"))),
                FK2Arg::Named(TEXT("ReplaceSlotIndex"), Ev.Param(TEXT("ReplaceSlotIndex"))),
                FK2Arg::Named(TEXT("ExpectedSoulRow"),  Ev.Param(TEXT("ExpectedSoulRow"))),
            });
        });
        Ev.End();
    }

    // --- Client RPCs: Soul Replace Modal, Economy (SaveGame), Toasts ---
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_OpenSoulReplaceModal"), Diag, {}, kNetClientRel);
        Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                Ev.If(!Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
                    Ev.TryCast(Ev.CreateWidget(SoulRepClass, PC), SoulRepClass, [&](const FK2Val& W) {
                        Ev.Set(TEXT("SoulReplaceHUDWidget"), W);
                        Ev.ExtSet(W, SoulRepClass, TEXT("OwningBridge"), Ev.Self());
                        Ev.CallOn(W, UUserWidget::StaticClass(), TEXT("AddToViewport"), { FK2Arg::Named(TEXT("ZOrder"), Ev.Int(60)) });
                    });
                });
                Ev.If(Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
                    Ev.CallOn(Ev.Var(TEXT("SoulReplaceHUDWidget")), SoulRepClass, TEXT("OpenReplaceModal"), {
                        FK2Arg::Named(TEXT("SpotIndex"),       Ev.Param(TEXT("SpotIndex"))),
                        FK2Arg::Named(TEXT("IncomingSoulRow"), Ev.Param(TEXT("IncomingSoulRow"))),
                        FK2Arg::Named(TEXT("IncomingPrice"),   Ev.Param(TEXT("IncomingPrice"))),
                        FK2Arg::Named(TEXT("PlayerCoins"),     Ev.Param(TEXT("PlayerCoins"))),
                        FK2Arg::Named(TEXT("bNeedsReplace"),   Ev.Param(TEXT("bNeedsReplace"))),
                        FK2Arg::Named(TEXT("CurrentRows"),     Ev.Param(TEXT("CurrentSoulRows"))),
                    });
                    Ev.SelfCall(TEXT("Server_SetSoulInspectHandState"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceIdle_Both"))) });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_CloseSoulReplaceModal"), Diag, {}, kNetClientRel);
        Ev.If(Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
            Ev.CallOn(Ev.Var(TEXT("SoulReplaceHUDWidget")), SoulRepClass, TEXT("CloseReplaceModal"));
            Ev.SelfCall(TEXT("Server_SetSoulInspectHandState"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("None"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_GrantCreditsPayout"), Diag, {}, kNetClientRel);
        auto OnFail = [&] {
            Ev.Print(Ev.Str(TEXT("[DGR ERROR] Client_GrantCreditsPayout failed: invalid FSDGameInstance/SaveGame or CreditsPayout<=0")), false);
            Ev.SelfCall(TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), Ev.Str(TEXT("Ошибка начисления кредитов"))) });
        };
        Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameInstance")), UFSDGameInstance::StaticClass(), [&](const FK2Val& GI) {
            FK2Val SG = Ev.ExtGet(GI, UFSDGameInstance::StaticClass(), TEXT("SaveGame"));
            Ev.IfAnd({ [&] { return SG.IsValidObj(); }, [&] { return Ev.Param(TEXT("CreditsPayout")) > Ev.Int(0); } }, [&] {
                Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("AddCredits"), { FK2Arg::Named(TEXT("amount"), Ev.Param(TEXT("CreditsPayout"))) });
                Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"));
                Ev.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
            }, OnFail);
        }, OnFail);
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_RequestEntryPayment"), Diag, {}, kNetClientRel);
        Ev.If(Ev.BoolAnd(!Ev.Var(TEXT("bHasPaidEntry")), !Ev.Var(TEXT("bEntryPaymentPending"))), [&] {
            Ev.Set(TEXT("bEntryPaymentPending"), Ev.Bool(true));
            auto OnNoSG = [&] {
                Ev.Set(TEXT("bEntryPaymentPending"), Ev.Bool(false));
                Ev.Set(TEXT("LastPendingEntryCost"), Ev.Int(0));
                Ev.Print(Ev.Str(TEXT("[DGR ERROR] Client_RequestEntryPayment failed: invalid FSDGameInstance or SaveGame")), false);
                Ev.SelfCall(TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), Ev.Str(TEXT("Ошибка оплаты входа (SaveGame недоступен)"))) });
            };
            Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameInstance")), UFSDGameInstance::StaticClass(), [&](const FK2Val& GI) {
                FK2Val SG = Ev.ExtGet(GI, UFSDGameInstance::StaticClass(), TEXT("SaveGame"));
                Ev.IfElse(SG.IsValidObj(), [&] {
                    FK2Val Cost = Ev.Param(TEXT("EntryCost"));
                    Ev.IfElse(Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("TryDeductCredits"), { FK2Arg::Named(TEXT("amount"), Cost) }), [&] {
                        Ev.Set(TEXT("LastPendingEntryCost"), Cost);
                        Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"));
                        Ev.SelfCall(TEXT("Server_ConfirmEntryPaid"));
                    }, [&] {
                        Ev.Set(TEXT("bEntryPaymentPending"), Ev.Bool(false));
                        Ev.Set(TEXT("LastPendingEntryCost"), Ev.Int(0));
                        FK2Val CS = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Cost });
                        Ev.SelfCall(TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), Ev.Str(TEXT("Недостаточно кредитов (нужно ")) + CS + Ev.Str(TEXT(")"))) });
                    });
                }, OnNoSG);
            }, OnNoSG);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_CancelEntryPayment"), Diag, {}, kNetClientRel);
        Ev.Set(TEXT("bEntryPaymentPending"), Ev.Bool(false));
        Ev.If(Ev.Var(TEXT("LastPendingEntryCost")) > Ev.Int(0), [&] {
            auto OnErr = [&] { Ev.Print(Ev.Str(TEXT("[DGR ERROR] Client_CancelEntryPayment: failed to refund credits (invalid SaveGame)")), false); };
            Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameInstance")), UFSDGameInstance::StaticClass(), [&](const FK2Val& GI) {
                FK2Val SG = Ev.ExtGet(GI, UFSDGameInstance::StaticClass(), TEXT("SaveGame"));
                Ev.IfElse(SG.IsValidObj(), [&] {
                    Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("AddCredits"), { FK2Arg::Named(TEXT("amount"), Ev.Var(TEXT("LastPendingEntryCost"))) });
                    Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"));
                }, OnErr);
            }, OnErr);
            Ev.Set(TEXT("LastPendingEntryCost"), Ev.Int(0));
        });
        Ev.SelfCall(TEXT("Client_ShowBarMenuNotice"), { FK2Arg::Named(TEXT("Notice"), Ev.Param(TEXT("Reason"))) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifyLiverLevelUp"), Diag, {}, kNetClientRel);
        Ev.Set(TEXT("LastNotifiedLiverLevel"), Ev.Param(TEXT("NewLevel")));
        Ev.If(Ev.SelfCall(TEXT("EnsureToastWidgetReady")), [&] {
            Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("ShowLevelUpToast"), {
                FK2Arg::Named(TEXT("OldLevel"),   Ev.Param(TEXT("OldLevel"))),   FK2Arg::Named(TEXT("NewLevel"),   Ev.Param(TEXT("NewLevel"))),
                FK2Arg::Named(TEXT("OldAlcMax"),  Ev.Param(TEXT("OldAlcMax"))),  FK2Arg::Named(TEXT("NewAlcMax"),  Ev.Param(TEXT("NewAlcMax"))),
                FK2Arg::Named(TEXT("OldHandLim"), Ev.Param(TEXT("OldHandLim"))), FK2Arg::Named(TEXT("NewHandLim"), Ev.Param(TEXT("NewHandLim"))),
                FK2Arg::Named(TEXT("OldTricks"),  Ev.Param(TEXT("OldTricks"))),  FK2Arg::Named(TEXT("NewTricks"),  Ev.Param(TEXT("NewTricks"))),
                FK2Arg::Named(TEXT("OldLP"),      Ev.Param(TEXT("OldLP"))),      FK2Arg::Named(TEXT("NewLP"),      Ev.Param(TEXT("NewLP"))),
                FK2Arg::Named(TEXT("OldSoulCap"), Ev.Param(TEXT("OldSoulCap"))), FK2Arg::Named(TEXT("NewSoulCap"), Ev.Param(TEXT("NewSoulCap"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifySoulAbsorbed"), Diag, {}, kNetClientRel);
        Ev.If(Ev.SelfCall(TEXT("EnsureToastWidgetReady")), [&] {
            FK2Val SName, ShortEff, AbsSuf;
            Ev.Call(SoulCatalogClass, TEXT("GetSoulDisplayStrings"), {
                FK2Arg::Named(TEXT("SoulRowName"), Ev.Param(TEXT("SoulRowName"))), FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(SName, TEXT("SoulName")),
            });
            Ev.Call(SoulCatalogClass, TEXT("GetSoulShortEffectText"), {
                FK2Arg::Named(TEXT("SoulRowName"), Ev.Param(TEXT("SoulRowName"))), FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                FK2Arg::Out(ShortEff, TEXT("ShortEffect")),
            });
            Ev.Call(SoulCatalogClass, TEXT("GetSoulUIStrings"), {
                FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))), FK2Arg::Out(AbsSuf, TEXT("SoulAbsorbedSuffix")),
            });
            Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                FK2Arg::Named(TEXT("Header"), SName + AbsSuf), FK2Arg::Named(TEXT("Line1"), ShortEff),
                FK2Arg::Named(TEXT("Line2"), Ev.Str(TEXT(""))), FK2Arg::Named(TEXT("Line3"), Ev.Str(TEXT(""))),
                FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("soul"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifySoulsEjected"), Diag, {}, kNetClientRel);
        Ev.If(Ev.Param(TEXT("SoulCount")) > Ev.Int(0), [&] {
            Ev.If(Ev.SelfCall(TEXT("EnsureToastWidgetReady")), [&] {
                FK2Val EjPref, EjSub;
                Ev.Call(SoulCatalogClass, TEXT("GetSoulUIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                    FK2Arg::Out(EjPref, TEXT("SoulsEjectedPrefix")), FK2Arg::Out(EjSub, TEXT("SoulsEjectedSub")),
                });
                FK2Val CntS = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Ev.Param(TEXT("SoulCount")) });
                Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                    FK2Arg::Named(TEXT("Header"), EjPref + CntS), FK2Arg::Named(TEXT("Line1"), EjSub),
                    FK2Arg::Named(TEXT("Line2"), Ev.Str(TEXT(""))), FK2Arg::Named(TEXT("Line3"), Ev.Str(TEXT(""))),
                    FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("eject"))),
                });
            });
        });
        Ev.End();
    }

    // --- All OnRep handlers ---
    { FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("RepCombatHudRevision"), Diag); R.SelfCall(TEXT("RefreshLocalCombatHUD")); R.End(); }
    for (const TCHAR* V : { TEXT("bRepCanActivateIronWill"), TEXT("RepCurrentLP"), TEXT("bRepCanSurrender") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, V, Diag); R.SelfCall(TEXT("RefreshLocalSession7HUDs")); R.End();
    }
    for (const TCHAR* V : { TEXT("HellCoins"), TEXT("bParticipatedInWonRound"), TEXT("RepLiverXP"), TEXT("RepAlcPenalty"), TEXT("RepSoulsCount") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, V, Diag); R.SelfCall(TEXT("Client_RefreshBarMenuPanel")); R.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("bHasPaidEntry"), Diag);
        R.Set(TEXT("bEntryPaymentPending"), R.Bool(false));
        R.Set(TEXT("LastPendingEntryCost"), R.Int(0));
        R.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        R.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("RepPendingSoulsCount"), Diag);
        R.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        R.SelfCall(TEXT("RefreshEscapeStatsPanel"));
        R.End();
    }
    for (const TCHAR* V : { TEXT("RepAlcoholMax"), TEXT("RepActiveSoulRowsCsv"), TEXT("RepPendingSoulRowsCsv"), TEXT("RepActiveBuffRowsCsv"), TEXT("RepCardRanksCsv") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, V, Diag); R.SelfCall(TEXT("RefreshEscapeStatsPanel")); R.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
