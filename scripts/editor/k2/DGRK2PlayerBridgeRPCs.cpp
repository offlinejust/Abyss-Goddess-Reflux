#include "DGRK2PlayerBridgeInternal.h"
#include "DGRK2DevCheats.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "ActorFunctionLibrary.h"
#include "Blueprint/UserWidget.h"
#include "CharacterSettings.h"
#include "ClaimableRewardEntry.h"
#include "ClaimableRewardView.h"
#include "ClaimableRewardViewWidget.h"
#include "Components/Widget.h"
#include "FSDGameInstance.h"
#include "FSDSaveGame.h"
#include "GameData.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "PlayerCharacter.h"
#include "PlayerCharacterID.h"
#include "Reward.h"
#include "VanityItem.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"
#include "WindowWidget.h"
#include "infra/DGRVanillaStubs.h"

namespace DGRK2 {
namespace {

constexpr uint32 kNetClientRel = FUNC_Net | FUNC_NetClient | FUNC_NetReliable;
constexpr uint32 kNetServerRel = FUNC_Net | FUNC_NetServer | FUNC_NetReliable;

} // namespace

bool AddPlayerBridgeRPCsAndOnReps(
    UBlueprint* BP, UClass* GMClass, UClass* SoulRepClass,
    UClass* ToastClass, UClass* SoulCatalogClass, UClass* PHUDClass, FK2Diag& Diag) {
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType IntArrT = FK2Emitter::PinArray(IntT);

    // Table-driven Server RPC helper — first arg is always TEXT("Server_...") for check_dgr_integrity.py
    auto AddServerRpc = [&](const TCHAR* RpcName, const TCHAR* GMFn,
                            const TArray<FK2ParamSpec>& ExtraParams = {},
                            bool bLogMissing = false,
                            TFunction<void(FK2Builder&)> OnMissing = nullptr) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, RpcName, Diag, ExtraParams, kNetServerRel);
        auto OnFound = [&](const FK2Val& GM) {
            TArray<FK2Arg> Args;
            Args.Add(FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))));
            for (const FK2ParamSpec& P : ExtraParams) {
                Args.Add(FK2Arg::Named(P.Name, Ev.Param(P.Name)));
            }
            Ev.CallOn(GM, GMClass, GMFn, Args);
        };
        if (OnMissing) {
            Ev.TryCast(K2Ops::GetActorOfClass(Ev, GMClass), GMClass, OnFound, [&] { OnMissing(Ev); });
        } else if (bLogMissing) {
            Ev.TryCast(K2Ops::GetActorOfClass(Ev, GMClass), GMClass, OnFound, [&] {
                Ev.Print(Ev.Str(FString::Printf(TEXT("[DGR ERROR] %s: BP_DGR_GameManager not found"), RpcName)), false);
            });
        } else {
            Ev.TryCast(K2Ops::GetActorOfClass(Ev, GMClass), GMClass, OnFound);
        }
        Ev.End();
    };

    // --- All Server RPCs ---
    AddServerRpc(TEXT("Server_RequestStartOrContinueGame"), TEXT("Server_HandleStartOrContinueRequest"), { FK2ParamSpec::In(TEXT("bRequestedHardMode"), BoolT) });
    AddServerRpc(TEXT("Server_RequestCashOut"),             TEXT("Server_HandleCashOutRequest"),         {}, true);
    AddServerRpc(TEXT("Server_ActivateIronWill"),           TEXT("Server_HandleActivateIronWill"),       {}, true);
    AddServerRpc(TEXT("Server_Surrender"),                  TEXT("Server_HandleSurrender"),              {}, true);
    AddServerRpc(TEXT("Server_StopGame"),                   TEXT("Server_HandleStopGame"),               {}, true);
    AddServerRpc(TEXT("Server_PlayBoard"),                  TEXT("Server_HandlePlayBoard"),              {}, true);
    AddServerRpc(TEXT("Server_ProceedToSelectGlass"),       TEXT("Server_HandleProceedToSelectGlass"),   {}, true);
    AddServerRpc(TEXT("Server_RerollBoard"),                TEXT("Server_HandleRerollBoard"),            {}, true);
    AddServerRpc(TEXT("Server_StandUp"),                    TEXT("Server_HandleStandUp"),                {}, true);
    AddServerRpc(TEXT("Server_AcceptSuggestedRule"),        TEXT("Server_HandleAcceptSuggestedRule"),    {}, true);
    AddServerRpc(TEXT("Server_RerollSuggestedRule"),        TEXT("Server_HandleRerollSuggestedRule"),    {}, true);
    AddServerRpc(TEXT("Server_DrawRestartRound"),           TEXT("Server_HandleDrawRestartRound"),       {}, true);
    AddServerRpc(TEXT("Server_DrawContinueLater"),          TEXT("Server_HandleDrawContinueLater"),      {}, true);
    AddServerRpc(TEXT("Server_ConfirmEntryPaid"),           TEXT("Server_HandleConfirmEntryPaid"),       {}, false, [](FK2Builder& Ev) {
        Ev.SelfCall(TEXT("Client_CancelEntryPayment"), {
            FK2Arg::Named(TEXT("Reason"), Ev.Str(TEXT("Менеджер игры недоступен — оплата входа возвращена"))),
        });
    });
    AddServerRpc(TEXT("Server_StopCoinFlip"),               TEXT("Server_HandleStopCoinFlip"),           { FK2ParamSpec::In(TEXT("ClientStopPhase"), IntT) }, true);
    AddServerRpc(TEXT("Server_SetChoiceHandState"),         TEXT("Server_HandleSetChoiceHandState"),     { FK2ParamSpec::In(TEXT("ChoiceGestureId"), NameT) });
    AddServerRpc(TEXT("Server_SetSoulInspectHandState"),    TEXT("Server_HandleSoulInspectHandState"),   { FK2ParamSpec::In(TEXT("GestureId"), NameT) });
    AddServerRpc(TEXT("Server_SetSoulInteractLock"),        TEXT("Server_HandleSoulInteractLock"),       { FK2ParamSpec::In(TEXT("bLocked"), BoolT) });
    AddServerRpc(TEXT("Server_UseTrickCard"),               TEXT("Server_HandleUseTrickCard"),           { FK2ParamSpec::In(TEXT("HandIndex"), IntT), FK2ParamSpec::In(TEXT("TargetGlassIdx"), IntT) });
    AddServerRpc(TEXT("Server_DiscardCards"),               TEXT("Server_HandleDiscardCards"),           { FK2ParamSpec::In(TEXT("DiscardIndices"), IntArrT) });
    AddServerRpc(TEXT("Server_SelectGlass"),                TEXT("Server_HandleSelectGlass"),            { FK2ParamSpec::In(TEXT("GlassIdx0"), IntT), FK2ParamSpec::In(TEXT("GlassIdx1"), IntT) });
    AddServerRpc(TEXT("Server_SetHoveredGlass"),            TEXT("Server_HandleSetHoveredGlass"),        { FK2ParamSpec::In(TEXT("HoveredIdx"), IntT), FK2ParamSpec::In(TEXT("Selected0Idx"), IntT) });
    AddServerRpc(TEXT("Server_ReplaceSoulSlot"),            TEXT("Server_HandleReplaceSoulSlot"),        {
        FK2ParamSpec::In(TEXT("SpotIndex"), IntT), FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), IntT), FK2ParamSpec::In(TEXT("ExpectedSoulRow"), NameT),
    });
    AddDevCheatRPCsOnBridge(BP, GMClass, Diag);

    // --- Client RPCs: Soul Replace Modal, Economy (SaveGame), Toasts ---
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_OpenSoulReplaceModal"), Diag, {}, kNetClientRel);
        Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                FK2Val WM = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
                Ev.IfElse(WM.IsValidObj(), [&] {
                    FK2Val W = Ev.Var(TEXT("SoulReplaceHUDWidget"));
                    FK2Val Already = Ev.Select(W.IsValidObj(), BoolT,
                                               [&] { return Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), { W }); },
                                               [&] { return Ev.Bool(false); });
                    Ev.If(!Already, [&] {
                        FK2Val Opened = Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("OpenWindowFromClass"), {
                            FK2Arg::Named(TEXT("WindowClass"), Ev.Cls(SoulRepClass)),
                            FK2Arg::Named(TEXT("ZOrder"),      Ev.Int(60)),
                            FK2Arg::Named(TEXT("ShowCursor"),  Ev.Bool(true)),
                        });
                        Ev.TryCast(Opened, SoulRepClass, [&](const FK2Val& SW) {
                            Ev.Set(TEXT("SoulReplaceHUDWidget"), SW);
                            Ev.ExtSet(SW, SoulRepClass, TEXT("OwningBridge"), Ev.Self());
                        });
                    });
                    Ev.If(Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
                        Ev.If(!Ev.CallOn(Ev.Var(TEXT("SoulReplaceHUDWidget")), UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                            Ev.CallOn(Ev.Var(TEXT("SoulReplaceHUDWidget")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                                      { FK2Arg::Named(TEXT("ZOrder"), Ev.Int(60)) });
                        });
                    });
                }, [&] {
                    Ev.If(!Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
                        Ev.TryCast(Ev.CreateWidget(SoulRepClass, PC), SoulRepClass, [&](const FK2Val& W) {
                            Ev.Set(TEXT("SoulReplaceHUDWidget"), W);
                            Ev.ExtSet(W, SoulRepClass, TEXT("OwningBridge"), Ev.Self());
                            Ev.CallOn(W, UUserWidget::StaticClass(), TEXT("AddToViewport"), { FK2Arg::Named(TEXT("ZOrder"), Ev.Int(60)) });
                        });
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
                    Ev.CallOn(Ev.Var(TEXT("SoulReplaceHUDWidget")), UWidget::StaticClass(), TEXT("SetKeyboardFocus"));
                    Ev.SelfCall(TEXT("Server_SetSoulInteractLock"),     { FK2Arg::Named(TEXT("bLocked"), Ev.Bool(true)) });
                    Ev.SelfCall(TEXT("Server_SetSoulInspectHandState"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceIdle_Both"))) });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_CloseSoulReplaceModal"), Diag, {}, kNetClientRel);
        FK2Val SW = Ev.Var(TEXT("SoulReplaceHUDWidget"));
        Ev.If(SW.IsValidObj(), [&] {
            FK2Val bActive = Ev.BoolOr(
                Ev.ExtGet(SW, SoulRepClass, TEXT("bModalVisible")),
                Ev.ExtGet(SW, SoulRepClass, TEXT("bAbsorbAnimPlaying")));
            Ev.If(bActive, [&] {
                Ev.CallOn(SW, SoulRepClass, TEXT("CloseReplaceModal"));
                Ev.SelfCall(TEXT("Server_SetSoulInspectHandState"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("None"))) });
            });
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
            Ev.IfAnd({ [&] { return SG.IsValidObj(); }, [&] { return Ev.Param(TEXT("CreditsPayout")) > 0; } }, [&] {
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
            Ev.Set(TEXT("bEntryPaymentPending"), true);
            auto OnNoSG = [&] {
                Ev.Set(TEXT("bEntryPaymentPending"), false);
                Ev.Set(TEXT("LastPendingEntryCost"), 0);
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
                        Ev.Set(TEXT("bEntryPaymentPending"), false);
                        Ev.Set(TEXT("LastPendingEntryCost"), 0);
                        Ev.SelfCall(TEXT("Client_ShowBarMenuNotice"), {
                            FK2Arg::Named(TEXT("Notice"), Ev.Str(TEXT("Недостаточно кредитов (нужно ")) + K2Ops::IntToString(Ev, Cost) + TEXT(")")),
                        });
                    });
                }, OnNoSG);
            }, OnNoSG);
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_CancelEntryPayment"), Diag, {}, kNetClientRel);
        Ev.Set(TEXT("bEntryPaymentPending"), false);
        Ev.If(Ev.Var(TEXT("LastPendingEntryCost")) > 0, [&] {
            auto OnErr = [&] { Ev.Print(Ev.Str(TEXT("[DGR ERROR] Client_CancelEntryPayment: failed to refund credits (invalid SaveGame)")), false); };
            Ev.TryCast(Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameInstance")), UFSDGameInstance::StaticClass(), [&](const FK2Val& GI) {
                FK2Val SG = Ev.ExtGet(GI, UFSDGameInstance::StaticClass(), TEXT("SaveGame"));
                Ev.IfElse(SG.IsValidObj(), [&] {
                    Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("AddCredits"), { FK2Arg::Named(TEXT("amount"), Ev.Var(TEXT("LastPendingEntryCost"))) });
                    Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"));
                }, OnErr);
            }, OnErr);
            Ev.Set(TEXT("LastPendingEntryCost"), 0);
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
        // Ensure SoulReplaceHUDWidget exists & is in viewport even for free-slot story soul absorption (no replace modal opened)
        Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                Ev.If(!Ev.Var(TEXT("SoulReplaceHUDWidget")).IsValidObj(), [&] {
                    Ev.TryCast(Ev.CreateWidget(SoulRepClass, PC), SoulRepClass, [&](const FK2Val& W) {
                        Ev.Set(TEXT("SoulReplaceHUDWidget"), W);
                        Ev.ExtSet(W, SoulRepClass, TEXT("OwningBridge"), Ev.Self());
                    });
                });
                FK2Val SRW = Ev.Var(TEXT("SoulReplaceHUDWidget"));
                Ev.If(SRW.IsValidObj(), [&] {
                    Ev.If(!Ev.CallOn(SRW, UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                        Ev.CallOn(SRW, UUserWidget::StaticClass(), TEXT("AddToViewport"), { FK2Arg::Named(TEXT("ZOrder"), Ev.Int(90)) });
                    });
                    Ev.CallOn(SRW, SoulRepClass, TEXT("StartFlashbackMist"), {
                        FK2Arg::Named(TEXT("SoulRowName"), Ev.Param(TEXT("SoulRowName"))),
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifySoulsEjected"), Diag, {}, kNetClientRel);
        Ev.If(Ev.Param(TEXT("SoulCount")) > 0, [&] {
            Ev.If(Ev.SelfCall(TEXT("EnsureToastWidgetReady")), [&] {
                FK2Val EjPref, EjSub;
                Ev.Call(SoulCatalogClass, TEXT("GetSoulUIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), Ev.Str(TEXT(""))),
                    FK2Arg::Out(EjPref, TEXT("SoulsEjectedPrefix")), FK2Arg::Out(EjSub, TEXT("SoulsEjectedSub")),
                });
                Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                    FK2Arg::Named(TEXT("Header"), EjPref + K2Ops::IntToString(Ev, Ev.Param(TEXT("SoulCount")))),
                    FK2Arg::Named(TEXT("Line1"), EjSub),
                    FK2Arg::Named(TEXT("Line2"), Ev.Str(TEXT(""))), FK2Arg::Named(TEXT("Line3"), Ev.Str(TEXT(""))),
                    FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("eject"))),
                });
            });
        });
        Ev.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_PlayPukeyKissVideo"), Diag, {}, kNetClientRel);
        Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                FK2Val PW = Ev.Var(TEXT("PlayerHUDWidget"));
                Ev.If(PW.IsValidObj(), [&] {
                    Ev.CallOn(PW, PHUDClass, TEXT("PlayPukeyKissVideo"));
                });
            });
        });
        Ev.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_GrantBorisMaskReward"), Diag, {}, kNetClientRel);
        Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                FK2Val Boris = Ev.LoadAsset(Ev.Str(TEXT("/Game/DGR_Mod/Data/Vanity/VAN_DGR_Headwear_Boris.VAN_DGR_Headwear_Boris")), UVanityItem::StaticClass());
                FK2Val GD    = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameData"));
                Ev.IfAnd({ [&] { return Boris.IsValidObj(); }, [&] { return GD.IsValidObj(); } }, [&] {
                    FK2Val CS = Ev.ExtGet(GD, UGameData::StaticClass(), TEXT("CharacterSettings"));
                    Ev.If(CS.IsValidObj(), [&] {
                        FK2Val IDs = Ev.ExtGet(CS, UCharacterSettings::StaticClass(), TEXT("PlayerCharacterIDs"));
                        Ev.Local(TEXT("L_Granted"), Ev.Bool(false));
                        Ev.ForEach(IDs, [&](const FK2Val&, const FK2Val& CID) {
                            Ev.If(CID.IsValidObj(), [&] {
                                FK2Val Owned = Ev.CallOn(Boris, UVanityItem::StaticClass(), TEXT("IsOwned"), {
                                    FK2Arg::Named(TEXT("WorldContextObject"), Ev.Self()),
                                    FK2Arg::Named(TEXT("characterID"), CID),
                                });
                                Ev.If(!Owned, [&] {
                                    Ev.CallOn(Boris, UVanityItem::StaticClass(), TEXT("GiftItem"), {
                                        FK2Arg::Named(TEXT("WorldContextObject"), Ev.Self()),
                                        FK2Arg::Named(TEXT("characterID"), CID),
                                    });
                                    Ev.Set(TEXT("L_Granted"), true);
                                });
                            });
                        });
                        Ev.If(Ev.Var(TEXT("L_Granted")), [&] {
                            FK2Val SG = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDSaveGame"), {
                                FK2Arg::Named(TEXT("WorldContextObject"), Ev.Self()),
                            });
                            Ev.If(SG.IsValidObj(), [&] {
                                Ev.CallOn(SG, UFSDSaveGame::StaticClass(), TEXT("SaveToDisk"));
                            });
                            K2Ops::SetSelfTimer(Ev, TEXT("OpenDeferredBorisRewardPopup"), Ev.Float(0.85f));
                        });
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FString StubErr;
        UWidgetBlueprint* WndClaimStub = DGRStubs::GetOrCreateWNDClaimableRewardsStub(StubErr);
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("OpenDeferredBorisRewardPopup"), Diag);
        FK2Val Cult = Ev.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture"));
        FK2Val IsRu = K2Ops::StringContains(Ev, Cult, Ev.Str(TEXT("ru")));
        FK2Val TitleStr = K2Ops::SelectString(Ev, IsRu, Ev.Str(UTF8_TO_TCHAR(u8"Борис")), Ev.Str(TEXT("Boris")));
        FK2Val DescStr  = K2Ops::SelectString(Ev, IsRu,
            Ev.Str(UTF8_TO_TCHAR(
                u8"Отдел разработок понятия не имеет, откуда в каталоге взялась эта маска президентского калибра, "
                u8"но печень её прототипа заставила медотсек переписать все нормы по алкоголю. "
                u8"Предупреждение: наводит ужас на барменов и вызывает внезапные порывы дирижировать музыкальным автоматом.")),
            Ev.Str(TEXT(
                "R&D has no idea how this presidential-caliber mask ended up in the catalog, "
                "though its namesake's liver forced Medbay to rewrite every intoxication chart. "
                "Warning: terrifies bartenders and may trigger sudden urges to conduct the jukebox.")));
        FK2Val ClaimBtnStr = K2Ops::SelectString(Ev, IsRu, Ev.Str(UTF8_TO_TCHAR(u8"ЗАБРАТЬ")), Ev.Str(TEXT("CLAIM")));

        if (WndClaimStub && WndClaimStub->GeneratedClass) {
            UClass* WndClaimCls = WndClaimStub->GeneratedClass;
            Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
                Ev.If(Ev.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                    FK2Val WM = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"), {
                        FK2Arg::Named(TEXT("WorldContextObject"), Ev.Self()),
                    });
                    FK2Val WndW = Ev.CreateWidget(WndClaimCls, PC);
                    Ev.IfAnd({ [&] { return WM.IsValidObj(); }, [&] { return WndW.IsValidObj(); } }, [&] {
                        Ev.DeclareLocal(TEXT("L_Rews"), FK2Emitter::PinArray(FK2Emitter::PinObject(UReward::StaticClass())));
                        Ev.ArrClear(Ev.Var(TEXT("L_Rews")));
                        FK2Val BorisRew = Ev.LoadAsset(Ev.Str(TEXT("/Game/DGR_Mod/Data/Vanity/REW_DGR_Headwear_Boris.REW_DGR_Headwear_Boris")), UReward::StaticClass());
                        Ev.If(BorisRew.IsValidObj(), [&] {
                            Ev.ArrAdd(Ev.Var(TEXT("L_Rews")), BorisRew);
                        });
                        FK2Val Entry = Ev.MakeStruct(FClaimableRewardEntry::StaticStruct(), {
                            { TEXT("Title"),   K2Ops::StringToText(Ev, TitleStr) },
                            { TEXT("Text"),    K2Ops::StringToText(Ev, DescStr) },
                            { TEXT("Rewards"), Ev.Var(TEXT("L_Rews")) },
                        });
                        Ev.DeclareLocal(TEXT("L_Entries"), FK2Emitter::PinArray(FK2Emitter::PinStruct(FClaimableRewardEntry::StaticStruct())));
                        Ev.ArrClear(Ev.Var(TEXT("L_Entries")));
                        Ev.ArrAdd(Ev.Var(TEXT("L_Entries")), Entry);
                        FK2Val ViewData = Ev.MakeStruct(FClaimableRewardView::StaticStruct(), {
                            { TEXT("MoveInRewardsDelay"), Ev.Float(0.20f) },
                            { TEXT("RewardDisplays"),     Ev.Var(TEXT("L_Entries")) },
                            { TEXT("ClaimButtonText"),    K2Ops::StringToText(Ev, ClaimBtnStr) },
                        });
                        Ev.ExtSet(WndW, WndClaimCls, TEXT("Data"), ViewData);
                        Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("OpenWindow"), {
                            FK2Arg::Named(TEXT("Window"),     WndW),
                            FK2Arg::Named(TEXT("PlayAudio"),  Ev.Bool(true)),
                            FK2Arg::Named(TEXT("ShowCursor"), Ev.Bool(true)),
                        });
                    });
                });
            });
        }
        Ev.If(Ev.SelfCall(TEXT("EnsureToastWidgetReady")), [&] {
            Ev.CallOn(Ev.Var(TEXT("LevelUpToastWidget")), ToastClass, TEXT("EnqueueCustomToast"), {
                FK2Arg::Named(TEXT("Header"), TitleStr),
                FK2Arg::Named(TEXT("Line1"),  K2Ops::SelectString(Ev, IsRu, Ev.Str(UTF8_TO_TCHAR(u8"Шлем добавлен в гардероб! (Победа в 4-3)")), Ev.Str(TEXT("Headwear added to Wardrobe! (Round 4-3 Victory)")))),
                FK2Arg::Named(TEXT("Line2"),  Ev.Str(TEXT(""))),
                FK2Arg::Named(TEXT("Line3"),  Ev.Str(TEXT(""))),
                FK2Arg::Named(TEXT("SoundTag"), Ev.Str(TEXT("levelup"))),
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
        R.Set(TEXT("bEntryPaymentPending"), false);
        R.Set(TEXT("LastPendingEntryCost"), 0);
        R.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        R.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("RepPendingSoulsCount"), Diag);
        R.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        R.SelfCall(TEXT("RefreshEscapeStatsPanel"));
        R.End();
    }
    for (const TCHAR* V : { TEXT("RepAlcoholMax"), TEXT("RepActiveSoulRowsCsv"), TEXT("RepPendingSoulRowsCsv"), TEXT("RepActiveBuffRowsCsv"), TEXT("RepCardRanksCsv"), TEXT("RepUnlockedDrinkIDsCsv") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, V, Diag); R.SelfCall(TEXT("RefreshEscapeStatsPanel")); R.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
