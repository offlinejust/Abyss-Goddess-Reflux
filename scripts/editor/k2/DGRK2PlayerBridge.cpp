#include "DGRK2PlayerBridge.h"
#include "DGRK2PlayerBridgeInternal.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRAssetInfra.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/Widget.h"
#include "EHUDVisibilityReason.h"
#include "FSDHUD.h"
#include "FSDMainHUDWidget.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetGuidLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WidgetBlueprint.h"
#include "Widgets/Layout/Anchors.h"
#include "WindowManager.h"

namespace DGRK2 {
namespace {

constexpr uint32 kNetClientRel = FUNC_Net | FUNC_NetClient | FUNC_NetReliable;
constexpr uint32 kNetServerRel = FUNC_Net | FUNC_NetServer | FUNC_NetReliable;

} // namespace

// ============================================================================
// 1. CreatePlayerBridgeSkeleton
// ============================================================================
UBlueprint* CreatePlayerBridgeSkeleton(FString& OutErr) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_PlayerBridge"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create BP_DGR_PlayerBridge");
        return nullptr;
    }
    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType StrT     = FK2Emitter::PinString();
    const FEdGraphPinType NameT    = FK2Emitter::PinName();
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);
    const FEdGraphPinType NameArrT = FK2Emitter::PinArray(NameT);

    auto AddV = [&](const TCHAR* Name, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, Name, T, S, Diag);
    };

    AddV(TEXT("OwnerPlayerState"),        FK2Emitter::PinObject(APlayerState::StaticClass()));
    AddV(TEXT("RegisteredPlayerKey"),     StrT);
    AddV(TEXT("bLocalClientInitialized"), BoolT, TEXT("false"));
    AddV(TEXT("HellCoins"),               IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("bHasPaidEntry"),           BoolT, TEXT("false"), true,  true);
    AddV(TEXT("bEntryPaymentPending"),    BoolT, TEXT("false"));
    AddV(TEXT("LastPendingEntryCost"),    IntT,  TEXT("0"));
    AddV(TEXT("LastCashOutPayout"),       IntT,  TEXT("0"),     true,  false);
    AddV(TEXT("bParticipatedInWonRound"), BoolT, TEXT("false"), true,  true);
    AddV(TEXT("bRepCanActivateIronWill"), BoolT, TEXT("false"), true,  true);
    AddV(TEXT("RepCurrentLP"),            IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("RepSoulsCount"),           IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("RepPendingSoulsCount"),    IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("RepAlcoholMax"),           IntT,  TEXT("15"),    true,  true);
    AddV(TEXT("RepActiveSoulRowsCsv"),    StrT,  TEXT(""),      true,  true);
    AddV(TEXT("RepPendingSoulRowsCsv"),   StrT,  TEXT(""),      true,  true);
    AddV(TEXT("RepActiveBuffRowsCsv"),    StrT,  TEXT(""),      true,  true);
    AddV(TEXT("RepCardRanksCsv"),         StrT,  TEXT(""),      true,  true);
    AddV(TEXT("RepUnlockedDrinkIDsCsv"),  StrT,  TEXT("10,20"), true,  true);
    AddV(TEXT("LastNotifiedLiverLevel"),  IntT,  TEXT("0"));
    AddV(TEXT("RepLiverXP"),              IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("RepAlcPenalty"),           IntT,  TEXT("0"),     true,  true);
    AddV(TEXT("bRepCanSurrender"),        BoolT, TEXT("false"), true,  true);

    // Combat HUD replicated fields + atomic RepNotify revision
    AddV(TEXT("RepIsSeatedAtCounter"),    BoolT,    TEXT("false"), true, false);
    AddV(TEXT("RepCanStandUp"),           BoolT,    TEXT("false"), true, false);
    AddV(TEXT("RepPlayerCurrentAlcohol"), IntT,     TEXT("0"),     true, false);
    AddV(TEXT("RepPlayerAlcoholMax"),     IntT,     TEXT("15"),    true, false);
    AddV(TEXT("RepRerollCost"),           IntT,     TEXT("0"),     true, false);
    AddV(TEXT("RepTrickUseCoinCost"),     IntT,     TEXT("0"),     true, false);
    AddV(TEXT("RepSuggestedChangeCost"),  IntT,     TEXT("0"),     true, false);
    AddV(TEXT("RepHandCards"),            IntArrT,  TEXT(""),      true, false);
    AddV(TEXT("RepHandSealed"),           BoolArrT, TEXT(""),      true, false);
    AddV(TEXT("RepHandRemainTurns"),      IntArrT,  TEXT(""),      true, false);
    AddV(TEXT("RepHandCardRanks"),        IntArrT,  TEXT(""),      true, false);
    AddV(TEXT("RepHandRequiredAlcohol"),  IntArrT,  TEXT(""),      true, false);
    AddV(TEXT("RepHandCanUse"),           BoolArrT, TEXT(""),      true, false);
    AddV(TEXT("RepPlayerHandLimit"),      IntT,     TEXT("4"),     true, false);
    AddV(TEXT("RepCombatHudRevision"),    IntT,     TEXT("0"),     true, true);
    AddV(TEXT("bRepDevModeEnabled"),      BoolT,    TEXT("false"), true, true);
    AddV(TEXT("bHelpDrawerOpen"),         BoolT,    TEXT("false"), false, false);

    // Pre-declare Client RPCs & helper events
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_ShowBarMenuNotice"), Diag, { FK2ParamSpec::In(TEXT("Notice"), StrT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_RefreshBarMenuPanel"), Diag, {}, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifyLiverLevelUp"), Diag, {
        FK2ParamSpec::In(TEXT("OldLevel"),   IntT), FK2ParamSpec::In(TEXT("NewLevel"),   IntT),
        FK2ParamSpec::In(TEXT("OldAlcMax"),  IntT), FK2ParamSpec::In(TEXT("NewAlcMax"),  IntT),
        FK2ParamSpec::In(TEXT("OldHandLim"), IntT), FK2ParamSpec::In(TEXT("NewHandLim"), IntT),
        FK2ParamSpec::In(TEXT("OldTricks"),  IntT), FK2ParamSpec::In(TEXT("NewTricks"),  IntT),
        FK2ParamSpec::In(TEXT("OldLP"),      IntT), FK2ParamSpec::In(TEXT("NewLP"),      IntT),
        FK2ParamSpec::In(TEXT("OldSoulCap"), IntT), FK2ParamSpec::In(TEXT("NewSoulCap"), IntT),
    }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_GrantCreditsPayout"),  Diag, { FK2ParamSpec::In(TEXT("CreditsPayout"), IntT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_RequestEntryPayment"), Diag, { FK2ParamSpec::In(TEXT("EntryCost"), IntT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_CancelEntryPayment"),  Diag, { FK2ParamSpec::In(TEXT("Reason"), StrT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_OpenSoulReplaceModal"), Diag, {
        FK2ParamSpec::In(TEXT("SpotIndex"), IntT),       FK2ParamSpec::In(TEXT("IncomingSoulRow"), NameT),
        FK2ParamSpec::In(TEXT("IncomingPrice"), IntT),   FK2ParamSpec::In(TEXT("PlayerCoins"), IntT),
        FK2ParamSpec::In(TEXT("bNeedsReplace"), BoolT),  FK2ParamSpec::In(TEXT("CurrentSoulRows"), NameArrT),
    }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_CloseSoulReplaceModal"), Diag, {}, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifySoulAbsorbed"),    Diag, { FK2ParamSpec::In(TEXT("SoulRowName"), NameT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_NotifySoulsEjected"),    Diag, { FK2ParamSpec::In(TEXT("SoulCount"), IntT) }, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_PlayPukeyKissVideo"),     Diag, {}, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("Client_GrantBorisMaskReward"),   Diag, {}, kNetClientRel).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("OpenDeferredBorisRewardPopup"),  Diag).End();
    FK2Builder::BeginCustomEvent(BP, TEXT("TryInjectBarMenuPanel"),        Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("ToggleHelpDrawer"),                Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("CloseHelpDrawer"),                 Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("TryInjectSpaceRigExtensions"),     Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("RestoreVanillaSpaceRigHUD"),       Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("RefreshLocalSession7HUDs"), Diag).End();
    FK2Builder::BeginFunction(BP, TEXT("RefreshLocalCombatHUD"),    Diag).End();

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bOnlyRelevantToOwner = true;
    Opts.bAlwaysRelevant = false;
    Opts.NetUpdateFrequency = 10.0f;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

// ============================================================================
// 2. FinalizePlayerBridge
// ============================================================================
bool FinalizePlayerBridge(const FPlayerBridgeBuildContext& Ctx, FString& OutErr) {
    UBlueprint* BP                   = Ctx.BridgeBP;
    UBlueprint* GMBP                 = Ctx.GMBP;
    UBlueprint* SaveBP               = Ctx.SaveBP;
    UWidgetBlueprint* BarMenuPanelWBP = Ctx.BarMenuPanelWBP;
    UWidgetBlueprint* IronWillHUD    = Ctx.IronWillHUD;
    UWidgetBlueprint* SurrenderHUD   = Ctx.SurrenderHUD;
    UWidgetBlueprint* PlayerHUDWBP   = Ctx.PlayerHUDWBP;
    UWidgetBlueprint* LevelUpToastWBP = Ctx.LevelUpToastWBP;
    UWidgetBlueprint* SoulReplaceWBP = Ctx.SoulReplaceWBP;
    UWidgetBlueprint* EscapeStatsWBP = Ctx.EscapeStatsWBP;
    UBlueprint* SoulCatalogBP        = Ctx.SoulCatalogBP;
    UBlueprint* BarOrderMenuStub     = Ctx.BarOrderMenuStub;
    UWidgetBlueprint* PreviewStub    = Ctx.BarOrderMenuPreviewStub;
    UWidgetBlueprint* TopBarResStub  = Ctx.TopBarResourcesStub;
    UWidgetBlueprint* SpaceRigHUDStub = Ctx.HUDSpaceRigStub;
    UWidgetBlueprint* DrinkCardWBP   = Ctx.DrinkCardInfoWBP;
    UWidgetBlueprint* TopBarCoinsWBP = Ctx.TopBarHellCoinsWBP;
    UWidgetBlueprint* InfoDrawerWBP  = Ctx.InfoDrawerWBP;
    if (!BP || !GMBP || !SaveBP || !BarMenuPanelWBP || !IronWillHUD || !SurrenderHUD ||
        !PlayerHUDWBP || !LevelUpToastWBP || !SoulReplaceWBP || !EscapeStatsWBP ||
        !SoulCatalogBP || !BarOrderMenuStub || !PreviewStub || !TopBarResStub || !SpaceRigHUDStub ||
        !DrinkCardWBP || !TopBarCoinsWBP || !InfoDrawerWBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizePlayerBridge");
        return false;
    }

    UClass* GMClass            = GMBP->GeneratedClass;
    UClass* SaveClass          = SaveBP->GeneratedClass;
    UClass* PanelClass         = BarMenuPanelWBP->GeneratedClass;
    UClass* OrderMenuClass     = BarOrderMenuStub->GeneratedClass;
    UClass* PreviewClass       = PreviewStub->GeneratedClass;
    UClass* TopBarResClass     = TopBarResStub->GeneratedClass;
    UClass* SpaceRigHUDClass   = SpaceRigHUDStub->GeneratedClass;
    UClass* DrinkCardInfoClass = DrinkCardWBP->GeneratedClass;
    UClass* TopBarCoinsClass   = TopBarCoinsWBP->GeneratedClass;
    UClass* InfoDrawerClass    = InfoDrawerWBP->GeneratedClass;
    UClass* IWClass            = IronWillHUD->GeneratedClass;
    UClass* SurClass           = SurrenderHUD->GeneratedClass;
    UClass* PHUDClass          = PlayerHUDWBP->GeneratedClass;
    UClass* ToastClass         = LevelUpToastWBP->GeneratedClass;
    UClass* SoulRepClass       = SoulReplaceWBP->GeneratedClass;
    UClass* EscapeStatsClass   = EscapeStatsWBP->GeneratedClass;
    UClass* SoulCatalogClass   = SoulCatalogBP->GeneratedClass;

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    UEnum* VisEnum = StaticEnum<ESlateVisibility>();

    FK2Emitter::AddVariable(BP, TEXT("IronWillHUDWidget"),           FK2Emitter::PinObject(IWClass),            Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SurrenderHUDWidget"),          FK2Emitter::PinObject(SurClass),           Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("PlayerHUDWidget"),             FK2Emitter::PinObject(PHUDClass),          Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("LevelUpToastWidget"),          FK2Emitter::PinObject(ToastClass),         Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SoulReplaceHUDWidget"),        FK2Emitter::PinObject(SoulRepClass),       Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InjectedEscapeStatsPanel"),    FK2Emitter::PinObject(EscapeStatsClass),   Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InjectedBarMenuPanel"),        FK2Emitter::PinObject(PanelClass),         Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InjectedDrinkCardInfo"),       FK2Emitter::PinObject(DrinkCardInfoClass), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InfoDrawerWidget"),            FK2Emitter::PinObject(InfoDrawerClass),    Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bWasSession7HudCursorActive"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bVanillaSpaceRigHUDHidden"),   BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bSavedUserChoiceHidden"),      BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SavedVanillaHUDVis"),          FK2Emitter::PinByte(VisEnum), { TEXT("SelfHitTestInvisible") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BarMenuInjectionCount"),       IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("TopBarCoinsInjectionCount"),   IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("bWindowManagerBound"),         BoolT, { TEXT("false") }, Diag);
    if (!FK2Emitter::CompileBlueprint(BP, Diag)) { OutErr = Diag.FormatSummary(); return false; }

    // RestoreVanillaSpaceRigHUD() — idempotent guard restoring vanilla HUD_SpaceRig_C & pre-seating H-key UserChoice state
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RestoreVanillaSpaceRigHUD"), Diag);
        F.If(F.Var(TEXT("bVanillaSpaceRigHUDHidden")), [&] {
            F.Set(TEXT("bVanillaSpaceRigHUDHidden"), false);
            FK2Val FoundHUDs;
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                FK2Arg::Named(TEXT("WorldContextObject"), F.Self()),
                FK2Arg::Out(FoundHUDs, TEXT("FoundWidgets")),
                FK2Arg::Named(TEXT("WidgetClass"), F.Cls(SpaceRigHUDClass)),
                FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
            });
            F.ForEach(FoundHUDs, [&](const FK2Val&, const FK2Val& SRW) {
                F.If(SRW.IsValidObj(), [&] {
                    F.CallOn(SRW, UWidget::StaticClass(), TEXT("SetVisibility"), {
                        FK2Arg::Named(TEXT("InVisibility"), F.Var(TEXT("SavedVanillaHUDVis"))),
                    });
                });
            });
        });
        F.If(F.Var(TEXT("bSavedUserChoiceHidden")), [&] {
            F.Set(TEXT("bSavedUserChoiceHidden"), false);
            F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
                FK2Val HUD = F.Call(AFSDHUD::StaticClass(), TEXT("GetFSDHUD"), { FK2Arg::Named(TEXT("InPlayerController"), PC) });
                F.If(HUD.IsValidObj(), [&] {
                    F.CallOn(HUD, AFSDHUD::StaticClass(), TEXT("SetHUDVisible"), {
                        FK2Arg::Named(TEXT("IsVisible"), F.Bool(false)),
                        FK2Arg::Named(TEXT("reason"),    F.Enum(StaticEnum<EHUDVisibilityReason>(), static_cast<int64>(EHUDVisibilityReason::UserChoice))),
                    });
                });
            });
        });
        F.End();
    }

    // EnsureToastWidgetReady
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("EnsureToastWidgetReady"), Diag, {}, &BoolT);
        F.Local(TEXT("Ok"), F.Bool(false));
        F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                F.If(!F.Var(TEXT("LevelUpToastWidget")).IsValidObj(), [&] {
                    F.TryCast(F.CreateWidget(ToastClass, PC), ToastClass, [&](const FK2Val& TW) {
                        F.Set(TEXT("LevelUpToastWidget"), TW);
                    });
                });
                F.If(F.Var(TEXT("LevelUpToastWidget")).IsValidObj(), [&] {
                    F.If(!F.CallOn(F.Var(TEXT("LevelUpToastWidget")), UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                        F.CallOn(F.Var(TEXT("LevelUpToastWidget")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                                 { FK2Arg::Named(TEXT("ZOrder"), F.Int(100000)) });
                    });
                    F.Set(TEXT("Ok"), true);
                });
            });
        });
        F.Return(F.Var(TEXT("Ok")));
        F.End();
    }

    // RefreshEscapeStatsPanel & TryInjectOrRefreshEscapeStats
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshEscapeStatsPanel"), Diag);
        F.If(F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
            F.TryCast(K2Ops::GetActorOfClass(F, GMClass), GMClass, [&](const FK2Val& GM) {
                F.Local(TEXT("RoundCsv"), F.Var(TEXT("RepActiveBuffRowsCsv")));
                F.If(K2Ops::StringLength(F, F.Var(TEXT("RepPendingSoulRowsCsv"))) > 0, [&] {
                    F.Set(TEXT("RoundCsv"), K2Ops::SelectString(F, K2Ops::StringLength(F, F.Var(TEXT("RoundCsv"))) > 0,
                          F.Var(TEXT("RoundCsv")) + TEXT(",") + F.Var(TEXT("RepPendingSoulRowsCsv")),
                          F.Var(TEXT("RepPendingSoulRowsCsv"))));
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
                    FK2Arg::Named(TEXT("ActiveSoulsCsv"),    F.Var(TEXT("RepActiveSoulRowsCsv"))),
                    FK2Arg::Named(TEXT("RoundBuffsCsv"),     F.Var(TEXT("RoundCsv"))),
                    FK2Arg::Named(TEXT("CardRanksCsv"),      F.Var(TEXT("RepCardRanksCsv"))),
                    FK2Arg::Named(TEXT("UnlockedDrinksCsv"), F.Var(TEXT("RepUnlockedDrinkIDsCsv"))),
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TryInjectOrRefreshEscapeStats"), Diag);
        F.Local(TEXT("bEsc"), F.Bool(false));
        FK2Val WM = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WM.IsValidObj(), [&] {
            FK2Val Win = F.CallOn(WM, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"));
            F.If(Win.IsValidObj(), [&] {
                FK2Val ClsN = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetClassDisplayName"),
                                     { F.Call(UGameplayStatics::StaticClass(), TEXT("GetObjectClass"), { Win }) });
                F.If(K2Ops::StringContains(F, ClsN, F.Str(TEXT("EscapeMenu"))), [&] { F.Set(TEXT("bEsc"), true); });
            });
        });
        F.IfElse(F.Var(TEXT("bEsc")), [&] {
            F.If(!F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
                F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
                    F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                        F.TryCast(F.CreateWidget(EscapeStatsClass, PC), EscapeStatsClass, [&](const FK2Val& EW) {
                            F.Set(TEXT("InjectedEscapeStatsPanel"), EW);
                        });
                    });
                });
            });
            F.If(F.Var(TEXT("InjectedEscapeStatsPanel")).IsValidObj(), [&] {
                F.If(!F.CallOn(F.Var(TEXT("InjectedEscapeStatsPanel")), UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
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
                    F.CallOn(Drw, UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                });
            });
        });
        F.End();
    }

    // RefreshLocalCombatHUD
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshLocalCombatHUD"), Diag);
        F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                F.TryCast(K2Ops::GetActorOfClass(F, GMClass), GMClass, [&](const FK2Val& GM) {
                    FK2Val BC = F.ExtGet(GM, GMClass, TEXT("BattleCore"));
                    F.If(BC.IsValidObj(), [&] {
                        FK2Val ShouldShow = F.BoolAnd(F.Var(TEXT("RepIsSeatedAtCounter")), F.ExtGet(GM, GMClass, TEXT("bRoundActive")));
                        FK2Val WM = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
                        F.IfElse(ShouldShow, [&] {
                            F.IfElse(WM.IsValidObj(), [&] {
                                FK2Val W = F.Var(TEXT("PlayerHUDWidget"));
                                FK2Val Already = F.Select(W.IsValidObj(), BoolT,
                                                          [&] { return F.CallOn(WM, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), { W }); },
                                                          [&] { return F.Bool(false); });
                                F.If(!Already, [&] {
                                    F.If(F.CallOn(WM, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen")), [&] {
                                        F.CallOn(WM, UWindowManager::StaticClass(), TEXT("CloseAllWindows"));
                                    });
                                    // Snapshot pre-seating H-key HUD hidden state AFTER closing any prior windows and BEFORE OpenWindowFromClass
                                    F.If(!F.Var(TEXT("bVanillaSpaceRigHUDHidden")), [&] {
                                        FK2Val PreHUD = F.Call(AFSDHUD::StaticClass(), TEXT("GetFSDHUD"), { FK2Arg::Named(TEXT("InPlayerController"), PC) });
                                        F.If(PreHUD.IsValidObj(), [&] {
                                            F.Set(TEXT("bSavedUserChoiceHidden"), !F.CallOn(PreHUD, AFSDHUD::StaticClass(), TEXT("GetHUDVisible")));
                                        });
                                    });
                                    FK2Val Opened = F.CallOn(WM, UWindowManager::StaticClass(), TEXT("OpenWindowFromClass"), {
                                        FK2Arg::Named(TEXT("WindowClass"), F.Cls(PHUDClass)),
                                        FK2Arg::Named(TEXT("ZOrder"),      F.Int(5)),
                                        FK2Arg::Named(TEXT("ShowCursor"),  F.Bool(true)),
                                    });
                                    F.TryCast(Opened, PHUDClass, [&](const FK2Val& PW) {
                                        F.Set(TEXT("PlayerHUDWidget"), PW);
                                        F.ExtSet(PW, PHUDClass, TEXT("OwningBridge"), F.Self());
                                        F.CallOn(GM, GMClass, TEXT("ScheduleResumeFemmeSubtitle"));
                                    });
                                });
                                F.If(F.Var(TEXT("PlayerHUDWidget")).IsValidObj(), [&] {
                                    F.If(!F.CallOn(F.Var(TEXT("PlayerHUDWidget")), UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                                        F.CallOn(F.Var(TEXT("PlayerHUDWidget")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                                                 { FK2Arg::Named(TEXT("ZOrder"), F.Int(5)) });
                                    });
                                });
                            }, [&] {
                                F.If(!F.Var(TEXT("PlayerHUDWidget")).IsValidObj(), [&] {
                                    F.TryCast(F.CreateWidget(PHUDClass, PC), PHUDClass, [&](const FK2Val& PW) {
                                        F.Set(TEXT("PlayerHUDWidget"), PW);
                                        F.ExtSet(PW, PHUDClass, TEXT("OwningBridge"), F.Self());
                                    });
                                });
                                F.If(F.Var(TEXT("PlayerHUDWidget")).IsValidObj(), [&] {
                                    F.If(!F.CallOn(F.Var(TEXT("PlayerHUDWidget")), UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                                        F.CallOn(F.Var(TEXT("PlayerHUDWidget")), UUserWidget::StaticClass(), TEXT("AddToViewport"),
                                                 { FK2Arg::Named(TEXT("ZOrder"), F.Int(0)) });
                                    });
                                });
                            });
                            FK2Val WRef = F.Var(TEXT("PlayerHUDWidget"));
                            F.If(WRef.IsValidObj(), [&] {
                                // Keep AFSDHUD::IsVisibleFlags == 0 ONLY while W_DGR_PlayerHUD is the top window
                                // (BP_PlayerController_SpaceRig::OnFirstWindowOpened sets EHUDVisibilityReason::UserChoice 0x01!)
                                // so UCommunicationComponent broadcasts OnSubtitleShout / OnPlayerShout for dwarf subtitles,
                                // while collapsing vanilla HUD_SpaceRig_C on every tick (since OnVisibilityChanged re-shows it).
                                FK2Val IsTop = F.Select(WM.IsValidObj(), BoolT,
                                    [&] { return F.CallOn(WM, UWindowManager::StaticClass(), TEXT("IsTopWindow"), { WRef }); },
                                    [&] { return F.Bool(true); });
                                FK2Val HUD = F.Call(AFSDHUD::StaticClass(), TEXT("GetFSDHUD"), { FK2Arg::Named(TEXT("InPlayerController"), PC) });
                                F.IfElse(IsTop, [&] {
                                    F.If(HUD.IsValidObj(), [&] {
                                        F.CallOn(HUD, AFSDHUD::StaticClass(), TEXT("SetHUDVisible"), {
                                            FK2Arg::Named(TEXT("IsVisible"), F.Bool(true)),
                                            FK2Arg::Named(TEXT("reason"),    F.Enum(StaticEnum<EHUDVisibilityReason>(), static_cast<int64>(EHUDVisibilityReason::UserChoice))),
                                        });
                                        F.CallOn(HUD, AFSDHUD::StaticClass(), TEXT("SetHUDVisible"), {
                                            FK2Arg::Named(TEXT("IsVisible"), F.Bool(true)),
                                            FK2Arg::Named(TEXT("reason"),    F.Enum(StaticEnum<EHUDVisibilityReason>(), static_cast<int64>(EHUDVisibilityReason::MenuActive))),
                                        });
                                    });
                                    FK2Val FoundHUDs;
                                    F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                                        FK2Arg::Named(TEXT("WorldContextObject"), F.Self()),
                                        FK2Arg::Out(FoundHUDs, TEXT("FoundWidgets")),
                                        FK2Arg::Named(TEXT("WidgetClass"), F.Cls(SpaceRigHUDClass)),
                                        FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
                                    });
                                    F.ForEach(FoundHUDs, [&](const FK2Val&, const FK2Val& SRW) {
                                        F.If(SRW.IsValidObj(), [&] {
                                            F.If(!F.Var(TEXT("bVanillaSpaceRigHUDHidden")), [&] {
                                                FK2Val CurVis = F.CallOn(SRW, UWidget::StaticClass(), TEXT("GetVisibility"));
                                                FK2Val IsAlreadyHidden = F.BoolOr(
                                                    CurVis == F.Enum(VisEnum, static_cast<int64>(ESlateVisibility::Collapsed)),
                                                    CurVis == F.Enum(VisEnum, static_cast<int64>(ESlateVisibility::Hidden)));
                                                F.If(!IsAlreadyHidden, [&] {
                                                    F.Set(TEXT("SavedVanillaHUDVis"), CurVis);
                                                });
                                                F.Set(TEXT("bVanillaSpaceRigHUDHidden"), true);
                                            });
                                            F.CallOn(SRW, UWidget::StaticClass(), TEXT("SetVisibility"), {
                                                FK2Arg::Named(TEXT("InVisibility"), F.Enum(VisEnum, static_cast<int64>(ESlateVisibility::Collapsed))),
                                            });
                                        });
                                    });
                                }, [&] {
                                    // Stacked window (e.g. EscapeMenu / SoulReplace) is on top: keep HUD_SpaceRig hidden and restore UserChoice mask
                                    F.If(HUD.IsValidObj(), [&] {
                                        F.CallOn(HUD, AFSDHUD::StaticClass(), TEXT("SetHUDVisible"), {
                                            FK2Arg::Named(TEXT("IsVisible"), F.Bool(false)),
                                            FK2Arg::Named(TEXT("reason"),    F.Enum(StaticEnum<EHUDVisibilityReason>(), static_cast<int64>(EHUDVisibilityReason::UserChoice))),
                                        });
                                    });
                                });
                                F.CallOn(WRef, PHUDClass, TEXT("RefreshFromBattleState"), {
                                    FK2Arg::Named(TEXT("InBridge"), F.Self()),
                                    FK2Arg::Named(TEXT("InGM"),     GM),
                                    FK2Arg::Named(TEXT("InCore"),   BC),
                                });
                                F.If(F.BoolAnd(F.BoolAnd(IsTop, !F.Var(TEXT("bHelpDrawerOpen"))),
                                               !F.CallOn(WRef, UWidget::StaticClass(), TEXT("HasKeyboardFocus"))), [&] {
                                    F.CallOn(WRef, UWidget::StaticClass(), TEXT("SetKeyboardFocus"));
                                });
                            });
                        }, [&] {
                            FK2Val WOff = F.Var(TEXT("PlayerHUDWidget"));
                            F.If(WOff.IsValidObj(), [&] {
                                FK2Val IsOpen = F.Select(WM.IsValidObj(), BoolT,
                                                         [&] { return F.CallOn(WM, UWindowManager::StaticClass(), TEXT("IsWindowOpen"), { WOff }); },
                                                         [&] { return F.Bool(false); });
                                F.If(F.BoolOr(F.ExtGet(WOff, PHUDClass, TEXT("bLastVisible")), IsOpen), [&] {
                                    F.CallOn(WOff, PHUDClass, TEXT("RefreshFromBattleState"), {
                                        FK2Arg::Named(TEXT("InBridge"), F.Self()),
                                        FK2Arg::Named(TEXT("InGM"),     GM),
                                        FK2Arg::Named(TEXT("InCore"),   BC),
                                    });
                                    F.IfElse(WM.IsValidObj(), [&] {
                                        F.If(IsOpen, [&] {
                                            F.CallOn(WM, UWindowManager::StaticClass(), TEXT("CloseWindow"), { WOff });
                                            F.If(F.BoolAnd(!F.CallOn(WM, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen")),
                                                           !F.Var(TEXT("bWasSession7HudCursorActive"))), [&] {
                                                F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
                                                F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"),
                                                       { FK2Arg::Named(TEXT("PlayerController"), PC) });
                                            });
                                            F.CallOn(GM, GMClass, TEXT("ScheduleResumeFemmeSubtitle"));
                                        });
                                    }, [&] {
                                        F.CallOn(WOff, UWidget::StaticClass(), TEXT("RemoveFromParent"));
                                        F.CallOn(GM, GMClass, TEXT("ScheduleResumeFemmeSubtitle"));
                                    });
                                });
                            });
                            F.SelfCall(TEXT("RestoreVanillaSpaceRigHUD"));
                        });
                    });
                }, [&] { F.Print(F.Str(TEXT("[DGR ERROR] RefreshLocalCombatHUD: BP_DGR_GameManager not found")), false); });
            });
        }, [&] { F.Print(F.Str(TEXT("[DGR ERROR] RefreshLocalCombatHUD: Owner is not APlayerController")), false); });
        F.End();
    }

    // RefreshLocalSession7HUDs
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshLocalSession7HUDs"), Diag);
        F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                F.SelfCall(TEXT("TryInjectBarMenuPanel"));
                auto EnsureHud = [&](const TCHAR* VarName, UClass* Cls, int32 ZOrd) {
                    F.If(!F.Var(VarName).IsValidObj(), [&] {
                        F.TryCast(F.CreateWidget(Cls, PC), Cls, [&](const FK2Val& W) {
                            F.Set(VarName, W);
                            F.ExtSet(W, Cls, TEXT("OwningBridge"), F.Self());
                            F.CallOn(W, UUserWidget::StaticClass(), TEXT("AddToViewport"), { FK2Arg::Named(TEXT("ZOrder"), F.Int(ZOrd)) });
                        });
                    });
                };
                EnsureHud(TEXT("IronWillHUDWidget"),  IWClass,  50);
                EnsureHud(TEXT("SurrenderHUDWidget"), SurClass, 51);
                F.TryCast(K2Ops::GetActorOfClass(F, GMClass), GMClass, [&](const FK2Val& GM) {
                    F.CallOn(F.Var(TEXT("IronWillHUDWidget")), IWClass, TEXT("RefreshIronWillState"), {
                        FK2Arg::Named(TEXT("bInVisible"),      F.Var(TEXT("bRepCanActivateIronWill"))),
                        FK2Arg::Named(TEXT("InRemainingLP"),   F.Var(TEXT("RepCurrentLP"))),
                        FK2Arg::Named(TEXT("bWipeActive"),     F.ExtGet(GM, GMClass, TEXT("bWipeCountdownActive"))),
                        FK2Arg::Named(TEXT("InWipeRemaining"), F.ExtGet(GM, GMClass, TEXT("WipeCountdownRemaining"))),
                    });
                    F.CallOn(F.Var(TEXT("SurrenderHUDWidget")), SurClass, TEXT("RefreshSurrenderState"), {
                        FK2Arg::Named(TEXT("bInVisible"), F.Var(TEXT("bRepCanSurrender"))),
                    });
                    F.SelfCall(TEXT("RefreshLocalCombatHUD"));
                    F.IfElse(F.BoolOr(F.Var(TEXT("bRepCanActivateIronWill")), F.Var(TEXT("bRepCanSurrender"))), [&] {
                        F.If(!F.Var(TEXT("bWasSession7HudCursorActive")), [&] {
                            F.Set(TEXT("bWasSession7HudCursorActive"), true);
                            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(true));
                            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"), {
                                FK2Arg::Named(TEXT("PlayerController"), PC),
                                FK2Arg::Named(TEXT("bHideCursorDuringCapture"), F.Bool(false)),
                            });
                        });
                    }, [&] {
                        F.If(F.BoolAnd(F.Var(TEXT("bWasSession7HudCursorActive")), !F.Var(TEXT("RepIsSeatedAtCounter"))), [&] {
                            F.Set(TEXT("bWasSession7HudCursorActive"), false);
                            FK2Val WM = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
                            FK2Val HasWin = F.Select(WM.IsValidObj(), BoolT,
                                                     [&] { return F.CallOn(WM, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen")); },
                                                     [&] { return F.Bool(false); });
                            F.If(!HasWin, [&] {
                                F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
                                F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"),
                                       { FK2Arg::Named(TEXT("PlayerController"), PC) });
                            });
                        });
                    });
                }, [&] { F.Print(F.Str(TEXT("[DGR ERROR] RefreshLocalSession7HUDs: BP_DGR_GameManager not found")), false); });
            });
        }, [&] { F.Print(F.Str(TEXT("[DGR ERROR] RefreshLocalSession7HUDs: Owner is not APlayerController")), false); });
        F.End();
    }

    // EventGraph: Bar Menu Injection & Client Refresh
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_ShowBarMenuNotice"), Diag, { FK2ParamSpec::In(TEXT("Notice"), StrT) }, kNetClientRel);
        Ev.If(Ev.Var(TEXT("InjectedBarMenuPanel")).IsValidObj(), [&] {
            Ev.CallOn(Ev.Var(TEXT("InjectedBarMenuPanel")), PanelClass, TEXT("ShowNotice"), { FK2Arg::Named(TEXT("InNotice"), Ev.Param(TEXT("Notice"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Client_RefreshBarMenuPanel"), Diag, {}, kNetClientRel);
        Ev.If(Ev.Var(TEXT("bHasPaidEntry")), [&] {
            Ev.Set(TEXT("bEntryPaymentPending"), false);
            Ev.Set(TEXT("LastPendingEntryCost"), 0);
        });
        Ev.If(Ev.Var(TEXT("InjectedBarMenuPanel")).IsValidObj(), [&] {
            Ev.TryCast(K2Ops::GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
                Ev.CallOn(Ev.Var(TEXT("InjectedBarMenuPanel")), PanelClass, TEXT("RefreshFromGameState"), {
                    FK2Arg::Named(TEXT("bRunInProgress"),  Ev.ExtGet(GM, GMClass, TEXT("bRunInProgress"))),
                    FK2Arg::Named(TEXT("bInIntermission"), Ev.ExtGet(GM, GMClass, TEXT("bInIntermission"))),
                    FK2Arg::Named(TEXT("bHardMode"),       Ev.ExtGet(GM, GMClass, TEXT("bHardMode"))),
                    FK2Arg::Named(TEXT("Level"),           Ev.ExtGet(GM, GMClass, TEXT("CurrentLevel"))),
                    FK2Arg::Named(TEXT("Round"),           Ev.ExtGet(GM, GMClass, TEXT("CurrentRound"))),
                    FK2Arg::Named(TEXT("LastWonLevel"),    Ev.ExtGet(GM, GMClass, TEXT("LastWonLevel"))),
                    FK2Arg::Named(TEXT("bCanCashOut"),     Ev.Var(TEXT("bParticipatedInWonRound"))),
                    FK2Arg::Named(TEXT("HellCoins"),       Ev.Var(TEXT("HellCoins"))),
                    FK2Arg::Named(TEXT("LiverXP"),         Ev.Var(TEXT("RepLiverXP"))),
                    FK2Arg::Named(TEXT("CurrentSouls"),    Ev.Var(TEXT("RepSoulsCount"))),
                    FK2Arg::Named(TEXT("PendingSouls"),    Ev.Var(TEXT("RepPendingSoulsCount"))),
                    FK2Arg::Named(TEXT("CurrentLP"),       Ev.Var(TEXT("RepCurrentLP"))),
                    FK2Arg::Named(TEXT("AlcPenalty"),      Ev.Var(TEXT("RepAlcPenalty"))),
                });
                Ev.CallOn(Ev.Var(TEXT("InjectedBarMenuPanel")), PanelClass, TEXT("SetDevModeVisible"), {
                    FK2Arg::Named(TEXT("bEnabled"), Ev.Var(TEXT("bRepDevModeEnabled"))),
                });
            });
        });
        Ev.SelfCall(TEXT("TryInjectSpaceRigExtensions"));
        Ev.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("bRepDevModeEnabled"), Diag);
        FK2Val DevOn = R.Var(TEXT("bRepDevModeEnabled"));
        R.If(R.Var(TEXT("PlayerHUDWidget")).IsValidObj(), [&] {
            R.CallOn(R.Var(TEXT("PlayerHUDWidget")), PHUDClass, TEXT("SetDevModeVisible"), {
                FK2Arg::Named(TEXT("bEnabled"), DevOn),
            });
        });
        R.If(R.Var(TEXT("InjectedBarMenuPanel")).IsValidObj(), [&] {
            R.CallOn(R.Var(TEXT("InjectedBarMenuPanel")), PanelClass, TEXT("SetDevModeVisible"), {
                FK2Arg::Named(TEXT("bEnabled"), DevOn),
            });
        });
        R.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("TryInjectBarMenuPanel"), Diag);
        Ev.SelfCall(TEXT("TryInjectOrRefreshEscapeStats"));
        Ev.SelfCall(TEXT("TryInjectSpaceRigExtensions"));
        FK2Val WM = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        Ev.If(WM.IsValidObj(), [&] {
            FK2Val Win = Ev.CallOn(WM, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"));
            Ev.TryCast(Win, OrderMenuClass, [&](const FK2Val& Ord) {
                FK2Val Tmpl = Ev.ExtGet(Ord, OrderMenuClass, TEXT("MENU_SpaceRigTemplate"));
                Ev.TryCast(Ev.CallOn(Tmpl, UWidget::StaticClass(), TEXT("GetParent")), UCanvasPanel::StaticClass(), [&](const FK2Val& Canvas) {
                    FK2Val OldP = Ev.Var(TEXT("InjectedBarMenuPanel"));
                    FK2Val SamePar = Ev.Select(OldP.IsValidObj(), BoolT,
                                               [&] { return Ev.CallOn(OldP, UWidget::StaticClass(), TEXT("GetParent")) == Canvas; },
                                               [&] { return Ev.Bool(false); });
                    Ev.If(!SamePar, [&] {
                        FK2Val PC0 = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { Ev.Int(0) });
                        Ev.TryCast(Ev.CreateWidget(PanelClass, PC0), PanelClass, [&](const FK2Val& P) {
                            Ev.Set(TEXT("InjectedBarMenuPanel"), P);
                            Ev.ExtSet(P, PanelClass, TEXT("OwningBridge"), Ev.Self());
                            FK2Val Slot   = Ev.CallOn(Canvas, UCanvasPanel::StaticClass(), TEXT("AddChildToCanvas"), { FK2Arg::Named(TEXT("Content"), P) });
                            FK2Val VHalf1 = K2Ops::MakeVector2D(Ev, 0.5f, 1.0f);
                            FK2Val Anch   = Ev.MakeStruct(FAnchors::StaticStruct(), { { TEXT("Minimum"), VHalf1 }, { TEXT("Maximum"), VHalf1 } });
                            Ev.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAutoSize"),  { FK2Arg::Named(TEXT("InbAutoSize"), Ev.Bool(true)) });
                            Ev.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAnchors"),   { FK2Arg::Named(TEXT("InAnchors"), Anch) });
                            Ev.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAlignment"), { FK2Arg::Named(TEXT("InAlignment"), VHalf1) });
                            Ev.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"),  { FK2Arg::Named(TEXT("InPosition"), K2Ops::MakeVector2D(Ev, 0.0f, -22.0f)) });
                            Ev.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetZOrder"),    { FK2Arg::Named(TEXT("InZOrder"), Ev.Int(100)) });
                            Ev.Set(TEXT("BarMenuInjectionCount"), Ev.Var(TEXT("BarMenuInjectionCount")) + 1);
                            Ev.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
                        });
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleFirstWindowOpened"), Diag);
        Ev.SelfCall(TEXT("TryInjectBarMenuPanel"));
        Ev.SelfCall(TEXT("Client_RefreshBarMenuPanel"));
        K2Ops::SetSelfTimer(Ev, TEXT("TryInjectBarMenuPanel"),      Ev.Float(0.05f), false);
        K2Ops::SetSelfTimer(Ev, TEXT("Client_RefreshBarMenuPanel"), Ev.Float(0.06f), false);
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("BindWindowManagerForBarMenu"), Diag);
        Ev.If(!Ev.Var(TEXT("bWindowManagerBound")), [&] {
            FK2Val WM = Ev.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
            Ev.If(WM.IsValidObj(), [&] {
                Ev.Set(TEXT("bWindowManagerBound"), true);
                Ev.BindDelegate(WM, UWindowManager::StaticClass(), TEXT("OnFirstWindowOpened"), TEXT("HandleFirstWindowOpened"));
            });
        });
        Ev.End();
    }

    // ClientId registration, TryInitLocalClient, ReceiveBeginPlay
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_RegisterClientId"), Diag,
                                                     { FK2ParamSpec::In(TEXT("InClientGuid"), StrT) }, kNetServerRel);
        Ev.TryCast(K2Ops::GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.TryCast(Ev.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
                Ev.CallOn(GM, GMClass, TEXT("RegisterPlayerClientId"), {
                    FK2Arg::Named(TEXT("InPlayerState"), Ev.ExtGet(PC, AController::StaticClass(), TEXT("PlayerState"))),
                    FK2Arg::Named(TEXT("InClientGuid"),  Ev.Param(TEXT("InClientGuid"))),
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("TryInitLocalClient"), Diag);
        Ev.If(!Ev.Var(TEXT("bLocalClientInitialized")), [&] {
            FK2Val Own = Ev.Call(AActor::StaticClass(), TEXT("GetOwner"));
            FK2Val PC0 = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { Ev.Int(0) });
            Ev.If(Own == PC0, [&] {
                Ev.Set(TEXT("bLocalClientInitialized"), true);
                K2Ops::ClearSelfTimer(Ev, TEXT("TryInitLocalClient"));
                auto CreateAndReg = [&] {
                    FK2Val Created = Ev.Call(UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), { Ev.Cls(SaveClass) });
                    Ev.TryCast(Created, SaveClass, [&](const FK2Val& SG) {
                        FK2Val GuidS = Ev.Call(UKismetGuidLibrary::StaticClass(), TEXT("Conv_GuidToString"),
                                               { Ev.Call(UKismetGuidLibrary::StaticClass(), TEXT("NewGuid")) });
                        Ev.ExtSet(SG, SaveClass, TEXT("ClientGuid"), GuidS);
                        Ev.Call(UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), { SG, Ev.Str(TEXT("DGR_ClientId")), Ev.Int(0) });
                        Ev.SelfCall(TEXT("Server_RegisterClientId"), { FK2Arg::Named(TEXT("InClientGuid"), GuidS) });
                        Ev.SelfCall(TEXT("BindWindowManagerForBarMenu"));
                    });
                };
                Ev.IfElse(Ev.Call(UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"), { Ev.Str(TEXT("DGR_ClientId")), Ev.Int(0) }), [&] {
                    FK2Val Loaded = Ev.Call(UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"), { Ev.Str(TEXT("DGR_ClientId")), Ev.Int(0) });
                    Ev.TryCast(Loaded, SaveClass, [&](const FK2Val& SG) {
                        Ev.SelfCall(TEXT("Server_RegisterClientId"), { FK2Arg::Named(TEXT("InClientGuid"), Ev.ExtGet(SG, SaveClass, TEXT("ClientGuid"))) });
                        Ev.SelfCall(TEXT("BindWindowManagerForBarMenu"));
                    }, CreateAndReg);
                }, CreateAndReg);
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        K2Ops::SetSelfTimer(Ev, TEXT("RefreshLocalSession7HUDs"), Ev.Float(0.25f), true);
        Ev.SelfCall(TEXT("TryInitLocalClient"));
        Ev.If(Ev.BoolAnd(!Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), !Ev.Var(TEXT("bLocalClientInitialized"))), [&] {
            K2Ops::SetSelfTimer(Ev, TEXT("TryInitLocalClient"), Ev.Float(0.25f), true);
        });
        Ev.End();
    }

    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveEndPlay"), Diag);
        Ev.SelfCall(TEXT("CloseHelpDrawer"));
        Ev.SelfCall(TEXT("RestoreVanillaSpaceRigHUD"));
        Ev.End();
    }

    AddPlayerBridgeSpaceRigExtensions(
        BP, OrderMenuClass, PreviewClass, TopBarResClass,
        DrinkCardInfoClass, TopBarCoinsClass, InfoDrawerClass, PHUDClass, Diag);
    AddPlayerBridgeRPCsAndOnReps(BP, GMClass, SoulRepClass, ToastClass, SoulCatalogClass, PHUDClass, Diag);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
