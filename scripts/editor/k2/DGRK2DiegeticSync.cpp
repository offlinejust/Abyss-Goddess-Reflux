#include "DGRK2DiegeticScreens.h"

#include "K2CommonOps.h"

#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"

namespace DGRK2 {

using namespace K2Ops;

// ============================================================================
// Replicated diegetic screen state on BP_DGR_GameManager (split from DGRK2DiegeticScreens.cpp)
// ============================================================================
void AddDiegeticSyncSkeletonOnGM(UBlueprint* GMBP) {
    FK2Diag Diag;
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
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
            FK2Val HoldPre = R.ExtGet(Cr, CoreClass, TEXT("bHoldPreDrinkScreenValues"));
            FK2Val FamAlc  = SelectInt(R, HoldPre,
                R.ExtGet(Cr, CoreClass, TEXT("LastFamAlcBeforeDrink")),
                R.ExtGet(Cr, CoreClass, TEXT("FamCurrentAlcohol")));
            FK2Val PlAlc   = SelectInt(R, HoldPre,
                R.ExtGet(Cr, CoreClass, TEXT("LastPlayerAlcBeforeDrink")),
                R.Var(TEXT("RepActivePlayerAlcohol")));

            R.CallOn(BC, CounterClass, TEXT("RefreshDiegeticScreens"), {
                FK2Arg::Named(TEXT("Level"),            R.ExtGet(Cr, CoreClass, TEXT("CurrentLevel"))),
                FK2Arg::Named(TEXT("Round"),            R.ExtGet(Cr, CoreClass, TEXT("CurrentRound"))),
                FK2Arg::Named(TEXT("bHardMode"),        R.ExtGet(Cr, CoreClass, TEXT("bHardMode"))),
                FK2Arg::Named(TEXT("FamAlcohol"),       FamAlc),
                FK2Arg::Named(TEXT("FamAlcoholMax"),    R.ExtGet(Cr, CoreClass, TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("FamRuleGauge"),     R.ExtGet(Cr, CoreClass, TEXT("FamRuleGauge"))),
                FK2Arg::Named(TEXT("TrickA"),           R.ExtGet(Cr, CoreClass, TEXT("ActiveFamTrickA"))),
                FK2Arg::Named(TEXT("TrickB"),           R.ExtGet(Cr, CoreClass, TEXT("ActiveFamTrickB"))),
                FK2Arg::Named(TEXT("BattlePhase"),      R.ExtGet(Cr, CoreClass, TEXT("BattlePhase"))),
                FK2Arg::Named(TEXT("CoinPhase"),        R.Var(TEXT("RepCoinPhase"))),
                FK2Arg::Named(TEXT("bCoinActive"),      R.Var(TEXT("bRepCoinActive"))),
                FK2Arg::Named(TEXT("PlayerName"),       R.Var(TEXT("RepActivePlayerName"))),
                FK2Arg::Named(TEXT("bHasSeatedPlayer"), R.Var(TEXT("bRepHasSeatedPlayer"))),
                FK2Arg::Named(TEXT("PlayerAlcohol"),    PlAlc),
                FK2Arg::Named(TEXT("PlayerAlcoholMax"), R.Var(TEXT("RepActivePlayerAlcoholMax"))),
                FK2Arg::Named(TEXT("HellCoins"),        R.Var(TEXT("RepActivePlayerCoins"))),
                FK2Arg::Named(TEXT("CurrentLP"),        R.Var(TEXT("RepActivePlayerLP"))),
                FK2Arg::Named(TEXT("ActiveSoulsCount"), R.Var(TEXT("RepActivePlayerSoulsCount"))),
                FK2Arg::Named(TEXT("HandCards"),        R.Var(TEXT("RepActiveHandCards"))),
                FK2Arg::Named(TEXT("HandRanks"),        R.Var(TEXT("RepActiveHandRanks"))),
                FK2Arg::Named(TEXT("BoardDrinkIDs"),         R.ExtGet(Cr, CoreClass, TEXT("BoardDrinkIDs"))),
                FK2Arg::Named(TEXT("BoardGlassOpened"),      R.ExtGet(Cr, CoreClass, TEXT("BoardGlassOpened"))),
                FK2Arg::Named(TEXT("BoardGlassBroken"),      R.ExtGet(Cr, CoreClass, TEXT("BoardGlassBroken"))),
                FK2Arg::Named(TEXT("BoardGlassMultipliers"), R.ExtGet(Cr, CoreClass, TEXT("BoardGlassMultipliers"))),
                FK2Arg::Named(TEXT("AllowedTrickID"),        R.ExtGet(Cr, CoreClass, TEXT("AllowedTrickID"))),
            });
            FK2Val Seat = R.Var(TEXT("SeatController"));
            R.If(Seat.IsValidObj(), [&] {
                // Only update ShotGlass hand cards from DiegeticSync for remote observers; local seated player's W_DGR_PlayerHUD is single local writer
                FK2Val SeatedCh = R.ExtGet(Seat, SeatClass, TEXT("SeatedCharacter"));
                FK2Val IsLocalSeat = R.Select(SeatedCh.IsValidObj(), FK2Emitter::PinBool(),
                    [&] { return R.CallOn(SeatedCh, APawn::StaticClass(), TEXT("IsLocallyControlled")); },
                    [&] { return R.Bool(false); });
                FK2Val Shot = R.ExtGet(Seat, SeatClass, TEXT("ShotGlassItem"));
                R.If(R.BoolAnd(Shot.IsValidObj(), !IsLocalSeat), [&] {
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
            F.If(F.Var(TEXT("BarCounter")).IsValidObj(), [&] {
                FK2Val CurSeatCh = F.Select(SC.IsValidObj(), FK2Emitter::PinObject(AActor::StaticClass()),
                    [&] { return F.ExtGet(SC, SeatClass, TEXT("SeatedCharacter")); },
                    [&] { return F.NullObj(AActor::StaticClass()); });
                F.CallOn(F.Var(TEXT("BarCounter")), CounterClass, TEXT("SetStoolIgnoredActor"), {
                    FK2Arg::Named(TEXT("InActor"), CurSeatCh),
                });
            });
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
                        FK2Val UsableRk, bHasUsable;
                        F.CallOn(Cr, CoreClass, TEXT("ResolveUsableSkillRank"), {
                            FK2Arg::Named(TEXT("SkillID"), CID),
                            FK2Arg::Out(UsableRk,   TEXT("UsableRank")),
                            FK2Arg::Out(bHasUsable, TEXT("bHasUsableRank")),
                        });
                        FK2Val DispRk = SelectInt(F, bHasUsable, UsableRk, F.Int(0));
                        F.ArrAdd(F.Var(TEXT("Ranks")), DispRk + 1);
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
