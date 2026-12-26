#include "DGRK2SoulManager.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"

namespace DGRK2 {

void RemoveExistingFunctionGraph(UBlueprint* BP, FName FuncName) {
    if (!BP) return;
    if (UEdGraph* Existing = FK2Emitter::FindFunctionGraphByName(BP, FuncName)) {
        FBlueprintEditorUtils::RemoveGraph(BP, Existing);
    }
}

UBlueprint* CreateSoulAndRabbitManagerSkeleton(FString& OutErr) {
    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_SoulAndRabbitManager"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));

    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType ActorT  = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType PSType  = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());

    FK2VarSpec Plain;
    FK2VarSpec Rep; Rep.bReplicated = true;

    FK2Emitter::AddVariable(BP, TEXT("OwnerGameManager"), ActorT, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("DeckAndRules"),     ActorT, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BattleCore"),       ActorT, Plain, Diag);

    FK2Emitter::AddVariable(BP, TEXT("ActiveSoulsByKey"),      FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("PendingNextRoundByKey"), FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("ActiveRoundBuffsByKey"), FK2Emitter::PinMap(StrT, StrT), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("CursedTierByKey"),       FK2Emitter::PinMap(StrT, IntT), Plain, Diag);

    FK2Emitter::AddVariable(BP, TEXT("SpawnedSoulActors"),   FK2Emitter::PinArray(ActorT), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpawnedSoulSpots"),    FK2Emitter::PinArray(IntT),   Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpawnedSoulRows"),     FK2Emitter::PinArray(NameT),  Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpawnedSoulIsCursed"), FK2Emitter::PinArray(BoolT),  Plain, Diag);

    Plain.DefaultValue = TEXT("0");
    FK2Emitter::AddVariable(BP, TEXT("PendingCursedQueue"),              IntT,  Rep,   Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastIntermissionSpawnCount"),      IntT,  Plain, Diag);
    Plain.DefaultValue = TEXT("");
    FK2Emitter::AddVariable(BP, TEXT("SpawnedRabbitActor"),              ActorT, Plain, Diag);
    Plain.DefaultValue = TEXT("false");
    FK2Emitter::AddVariable(BP, TEXT("bRabbitCollectedThisIntermission"), BoolT, Plain, Diag);

    // Declare public stub signatures so GameManager can compile calls cleanly before FinalizeSoulAndRabbitManager
    auto AddStub = [&](FName Fn, const TArray<FK2ParamSpec>& Params, const FEdGraphPinType* Ret = nullptr) {
        FK2Builder F = FK2Builder::BeginFunction(BP, Fn, Diag, Params, Ret);
        if (Ret) {
            if (Ret->PinCategory == UEdGraphSchema_K2::PC_Float) F.Return(F.Float(1.0f));
            else if (Ret->PinCategory == UEdGraphSchema_K2::PC_Int) F.Return(F.Int(-1));
            else if (Ret->PinCategory == UEdGraphSchema_K2::PC_Boolean) F.Return(F.Bool(false));
        }
        F.End();
    };

    AddStub(TEXT("InitManager"), {
        FK2ParamSpec::In(TEXT("InGM"), ActorT),
        FK2ParamSpec::In(TEXT("InDeck"), ActorT),
        FK2ParamSpec::In(TEXT("InCore"), ActorT),
    });
    AddStub(TEXT("GetPlayerSoulStatBonuses"), {
        FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"), IntT),
        FK2ParamSpec::Out(TEXT("HandLimitBonus"), IntT),
        FK2ParamSpec::Out(TEXT("FreeChangeBonus"), IntT),
        FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"), IntT),
        FK2ParamSpec::Out(TEXT("CoinMult"), FloatT),
        FK2ParamSpec::Out(TEXT("BlessedDrawBonus"), IntT),
        FK2ParamSpec::Out(TEXT("ActivePassiveCount"), IntT),
    });
    AddStub(TEXT("GetPlayerVictoryCoinMult"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }, &FloatT);
    AddStub(TEXT("OnIntermissionStarted"), {});
    AddStub(TEXT("SpawnOrQueueCursedSoul"), { FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT) });
    AddStub(TEXT("TryPurchaseSoul"), {
        FK2ParamSpec::In(TEXT("PlayerKey"),        StrT),
        FK2ParamSpec::In(TEXT("RequesterPS"),      PSType),
        FK2ParamSpec::In(TEXT("RequesterChar"),    CharT),
        FK2ParamSpec::In(TEXT("SpotIndex"),        IntT),
        FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), IntT),
        FK2ParamSpec::In(TEXT("ExpectedSoulRow"),  NameT),
        FK2ParamSpec::Out(TEXT("bSuccess"),        BoolT),
        FK2ParamSpec::Out(TEXT("FailCode"),        IntT),
    });
    AddStub(TEXT("OnNewRoundStarting"), {});
    AddStub(TEXT("OnRoundEndedCleanup"), {});
    AddStub(TEXT("ApplyActivePlayerBonusesToBattleCore"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
    AddStub(TEXT("SyncPlayerBridgeSoulCSVs"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
    AddStub(TEXT("ResetForNewRun"), {});

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

bool FinalizeSoulAndRabbitManager(
    UBlueprint* ManagerBP, UBlueprint* GMBP, UBlueprint* DeckBP, UBlueprint* CoreBP,
    UBlueprint* BridgeBP, UBlueprint* CatalogBP, UBlueprint* MathBP,
    UBlueprint* SoulActorBP, UBlueprint* RabbitActorBP, UBlueprint* IntoxBP, FString& OutErr) {
    if (!ManagerBP || !GMBP || !DeckBP || !CoreBP || !BridgeBP || !CatalogBP || !MathBP ||
        !SoulActorBP || !RabbitActorBP || !IntoxBP) {
        OutErr = TEXT("Null Blueprint passed to FinalizeSoulAndRabbitManager");
        return false;
    }

    FSoulManagerClasses Cls;
    Cls.GM          = GMBP->GeneratedClass;
    Cls.Deck        = DeckBP->GeneratedClass;
    Cls.Core        = CoreBP->GeneratedClass;
    Cls.Bridge      = BridgeBP->GeneratedClass;
    Cls.Catalog     = CatalogBP->GeneratedClass;
    Cls.Math        = MathBP->GeneratedClass;
    Cls.SoulActor   = SoulActorBP->GeneratedClass;
    Cls.RabbitActor = RabbitActorBP->GeneratedClass;
    Cls.Intox       = IntoxBP->GeneratedClass;

    USoundBase* GainSfx    = LoadObject<USoundBase>(nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Gain.SW_DGR_Soul_Gain"));
    USoundBase* ConfessSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Confess.SW_DGR_Soul_Confess"));

    FK2Diag Diag;
    UBlueprint* BP = ManagerBP;

    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType NameArr = FK2Emitter::PinArray(NameT);
    const FEdGraphPinType StrArr  = FK2Emitter::PinArray(StrT);
    const FEdGraphPinType ActorT  = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType PSType  = FK2Emitter::PinObject(APlayerState::StaticClass());
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());

    // -------------------------------------------------------------------------
    // 1. ParseNameList(Csv: FString) -> TArray<FName> & JoinNameList(Arr: TArray<FName>) -> FString
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ParseNameList"), Diag,
            { FK2ParamSpec::In(TEXT("Csv"), StrT) }, &NameArr);
        F.DeclareLocal(TEXT("OutArr"), NameArr);
        FK2Val LenS = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { F.Param(TEXT("Csv")) });
        F.If(LenS > F.Int(0), [&] {
            FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                                  { F.Param(TEXT("Csv")), F.Str(TEXT(",")), F.Bool(true) });
            F.ForEach(Parts, [&](const FK2Val&, const FK2Val& Tok) {
                FK2Val TL = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Tok });
                F.If(TL > F.Int(0), [&] {
                    FK2Val Nm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Tok });
                    F.ArrAdd(F.Var(TEXT("OutArr")), Nm);
                });
            });
        });
        F.Return(F.Var(TEXT("OutArr")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("JoinNameList"), Diag,
            { FK2ParamSpec::In(TEXT("Arr"), NameArr) }, &StrT);
        F.DeclareLocal(TEXT("Strs"), StrArr);
        F.ForEach(F.Param(TEXT("Arr")), [&](const FK2Val&, const FK2Val& Nm) {
            FK2Val S = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), { Nm });
            F.ArrAdd(F.Var(TEXT("Strs")), S);
        });
        FK2Val Joined = F.Call(UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"),
                               { F.Var(TEXT("Strs")), F.Str(TEXT(",")) });
        F.Return(Joined);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 2. InitManager(InGM, InDeck, InCore)
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("InitManager"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("InitManager"), Diag, {
            FK2ParamSpec::In(TEXT("InGM"),   ActorT),
            FK2ParamSpec::In(TEXT("InDeck"), ActorT),
            FK2ParamSpec::In(TEXT("InCore"), ActorT),
        });
        F.Set(TEXT("OwnerGameManager"), F.Param(TEXT("InGM")));
        F.Set(TEXT("DeckAndRules"),     F.Param(TEXT("InDeck")));
        F.Set(TEXT("BattleCore"),       F.Param(TEXT("InCore")));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 3. GetPlayerActiveSoulRows(PlayerKey: FString) -> TArray<FName>
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerActiveSoulRows"), Diag,
            { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }, &NameArr);
        FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("ActiveSoulsByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
        FK2Val Arr = F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), Csv) });
        F.Return(Arr);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 4. GetPlayerSoulStatBonuses(PlayerKey: FString) -> all stat bonuses + active passive count
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("GetPlayerSoulStatBonuses"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerSoulStatBonuses"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
            FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"),    IntT),
            FK2ParamSpec::Out(TEXT("HandLimitBonus"),     IntT),
            FK2ParamSpec::Out(TEXT("FreeChangeBonus"),    IntT),
            FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"),   IntT),
            FK2ParamSpec::Out(TEXT("CoinMult"),           FloatT),
            FK2ParamSpec::Out(TEXT("BlessedDrawBonus"),   IntT),
            FK2ParamSpec::Out(TEXT("ActivePassiveCount"), IntT),
        });
        F.Set(TEXT("CoinMult"), F.Float(1.0f));

        auto AccumulateList = [&](const FK2Val& NameList, bool bCountPassive) {
            if (bCountPassive) {
                F.Set(TEXT("ActivePassiveCount"), F.ArrLen(NameList));
            }
            F.ForEach(NameList, [&](const FK2Val&, const FK2Val& RowN) {
                FK2Val bF, Alc, Hnd, Free, Off, Mult, Drw;
                F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                    FK2Arg::Named(TEXT("SoulRowName"), RowN),
                    FK2Arg::Out(bF,   TEXT("bFound")),
                    FK2Arg::Out(Alc,  TEXT("AlcoholMaxBonus")),
                    FK2Arg::Out(Hnd,  TEXT("HandLimitBonus")),
                    FK2Arg::Out(Free, TEXT("FreeChangeBonus")),
                    FK2Arg::Out(Off,  TEXT("ReqAlcoholOffset")),
                    FK2Arg::Out(Mult, TEXT("CoinMult")),
                    FK2Arg::Out(Drw,  TEXT("BlessedDrawBonus")),
                });
                F.If(bF, [&] {
                    F.Set(TEXT("AlcoholMaxBonus"),  F.Var(TEXT("AlcoholMaxBonus"))  + Alc);
                    F.Set(TEXT("HandLimitBonus"),   F.Var(TEXT("HandLimitBonus"))   + Hnd);
                    F.Set(TEXT("FreeChangeBonus"),  F.Var(TEXT("FreeChangeBonus"))  + Free);
                    F.Set(TEXT("ReqAlcoholOffset"), F.Var(TEXT("ReqAlcoholOffset")) + Off);
                    F.Set(TEXT("BlessedDrawBonus"), F.Var(TEXT("BlessedDrawBonus")) + Drw);
                    F.If(Mult > F.Float(1.0f), [&] {
                        F.Set(TEXT("CoinMult"), F.Var(TEXT("CoinMult")) * Mult);
                    });
                });
            });
        };

        FK2Val PassRows = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
        AccumulateList(PassRows, true);

        FK2Val BuffCsv = F.MapGetOrDefault(F.Var(TEXT("ActiveRoundBuffsByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
        FK2Val BuffRows = F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), BuffCsv) });
        AccumulateList(BuffRows, false);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 5. GetPlayerVictoryCoinMult(PlayerKey: FString) -> float
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("GetPlayerVictoryCoinMult"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerVictoryCoinMult"), Diag,
            { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }, &FloatT);
        FK2Val Mult;
        F.SelfCall(TEXT("GetPlayerSoulStatBonuses"), {
            FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
            FK2Arg::Out(Mult, TEXT("CoinMult")),
        });
        F.Return(Mult);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 6. SyncPlayerSoulStateToGM(PlayerKey: FString, TargetChar: APlayerCharacter*)
    //    Updates GM counts/AlcoholMax, syncs PlayerBridge, applies non-combat <=99% clamp if AlcMax dropped
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncPlayerSoulStateToGM"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),  StrT),
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val AlcBonus, PassCnt;
            F.SelfCall(TEXT("GetPlayerSoulStatBonuses"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                FK2Arg::Out(AlcBonus, TEXT("AlcoholMaxBonus")),
                FK2Arg::Out(PassCnt,  TEXT("ActivePassiveCount")),
            });
            FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
            FK2Val PendRows = F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), PendCsv) });

            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerActiveSoulsCountByKey")),  F.Param(TEXT("PlayerKey")), PassCnt);
            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerPendingSoulsCountByKey")), F.Param(TEXT("PlayerKey")), F.ArrLen(PendRows));

            FK2Val XP;
            F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                FK2Arg::Out(XP, TEXT("TotalXP")),
            });
            FK2Val BaseMax;
            F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"), XP),
                FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                FK2Arg::Out(BaseMax, TEXT("AlcoholMax")),
            });
            FK2Val OldMax = F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerAlcoholMaxByKey")),
                                              F.Param(TEXT("PlayerKey")), BaseMax);
            FK2Val NewMax = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { BaseMax + AlcBonus, F.Int(1) });
            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerAlcoholMaxByKey")), F.Param(TEXT("PlayerKey")), NewMax);

            F.CallOn(GM, Cls.GM, TEXT("SyncBridgeEconomyFromKey"),
                     { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
            F.SelfCall(TEXT("SyncPlayerBridgeSoulCSVs"),
                       { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });

            // Resolve TargetChar by PlayerKey if caller passed nullptr (e.g. OnNewRoundStarting / OnRoundEndedCleanup)
            F.DeclareLocal(TEXT("ResolvedChar"), CharT);
            F.Set(TEXT("ResolvedChar"), F.Param(TEXT("TargetChar")));
            F.If(!F.Var(TEXT("ResolvedChar")).IsValidObj(), [&] {
                FK2Val AllChars;
                F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
                    FK2Arg::Named(TEXT("ActorClass"), F.Cls(APlayerCharacter::StaticClass())),
                    FK2Arg::Out(AllChars, TEXT("OutActors")),
                });
                F.ForEach(AllChars, [&](const FK2Val&, const FK2Val& A) {
                    F.TryCast(A, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                        FK2Val CK;
                        F.CallOn(GM, Cls.GM, TEXT("ResolvePlayerKeyForChar"), {
                            FK2Arg::Named(TEXT("TargetChar"), Ch),
                            FK2Arg::Out(CK, TEXT("PlayerKey")),
                        });
                        F.If(CK == F.Param(TEXT("PlayerKey")), [&] {
                            F.Set(TEXT("ResolvedChar"), Ch);
                            F.Break();
                        });
                    });
                });
            });

            // Non-combat AlcoholMax update & <= 99% clamp (SPEC.md §6.1)
            F.IfAnd({
                [&] { return !F.ExtGet(GM, Cls.GM, TEXT("bRoundActive")); },
                [&] { return F.Var(TEXT("ResolvedChar")).IsValidObj(); },
            }, [&] {
                F.If(NewMax < OldMax, [&] {
                    FK2Val CurAlc;
                    F.CallOn(GM, Cls.GM, TEXT("PullCurrentAlcoholFromDRG"), {
                        FK2Arg::Named(TEXT("TargetChar"), F.Var(TEXT("ResolvedChar"))),
                        FK2Arg::Named(TEXT("AlcoholMax"), OldMax),
                        FK2Arg::Out(CurAlc, TEXT("CurrentAlcohol")),
                    });
                    F.CallOn(GM, Cls.GM, TEXT("ApplyNonCombatAlcoholMaxReduction"), {
                        FK2Arg::Named(TEXT("TargetChar"), F.Var(TEXT("ResolvedChar"))),
                        FK2Arg::Named(TEXT("CurrentAlcohol"), CurAlc),
                        FK2Arg::Named(TEXT("NewAlcoholMax"), NewMax),
                    });
                });
                FK2Val RawIntox = F.ExtGet(F.Var(TEXT("ResolvedChar")), APlayerCharacter::StaticClass(), TEXT("IntoxicationComponent"));
                F.TryCast(RawIntox, Cls.Intox, [&](const FK2Val& Intox) {
                    F.CallOn(Intox, Cls.Intox, TEXT("SetDGRBaseAlcoholMax"),
                             { FK2Arg::Named(TEXT("BaseAlcoholMax"), NewMax) });
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 7. ApplyActivePlayerBonusesToBattleCore(PlayerKey: FString)
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("ApplyActivePlayerBonusesToBattleCore"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyActivePlayerBonusesToBattleCore"), Diag,
            { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.TryCast(F.Var(TEXT("BattleCore")), Cls.Core, [&](const FK2Val& Core) {
                FK2Val XP;
                F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                    FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                    FK2Arg::Out(XP, TEXT("TotalXP")),
                });
                FK2Val BaseMax, BaseHand;
                F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                    FK2Arg::Named(TEXT("TotalXP"), XP),
                    FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                    FK2Arg::Out(BaseMax,  TEXT("AlcoholMax")),
                    FK2Arg::Out(BaseHand, TEXT("HandLimit")),
                });
                FK2Val AlcB, HandB, FreeB, OffB, MultB;
                F.SelfCall(TEXT("GetPlayerSoulStatBonuses"), {
                    FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                    FK2Arg::Out(AlcB,  TEXT("AlcoholMaxBonus")),
                    FK2Arg::Out(HandB, TEXT("HandLimitBonus")),
                    FK2Arg::Out(FreeB, TEXT("FreeChangeBonus")),
                    FK2Arg::Out(OffB,  TEXT("ReqAlcoholOffset")),
                    FK2Arg::Out(MultB, TEXT("CoinMult")),
                });
                F.ExtSet(Core, Cls.Core, TEXT("PlayerAlcoholMax"),
                         F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { BaseMax + AlcB, F.Int(1) }));
                F.ExtSet(Core, Cls.Core, TEXT("PlayerHandLimit"),
                         F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { BaseHand + HandB, F.Int(1) }));
                F.ExtSet(Core, Cls.Core, TEXT("PlayerFreeChangeCount"),   FreeB);
                F.ExtSet(Core, Cls.Core, TEXT("PlayerSoulAlcoholOffset"), OffB);
                F.ExtSet(Core, Cls.Core, TEXT("PlayerCoinMultSoul"),      MultB);
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 8. TryPurchaseSoul(PlayerKey, RequesterPS, RequesterChar, SpotIndex, ReplaceSlotIndex)
    //    -> (bSuccess: bool, FailCode: int32)
    //    FailCodes: 0=OK, 1=SpotNotFound, 2=NotPaidEntry, 3=InsufficientCoins,
    //               4=AlreadyOwnedOrMaxRank, 10=NeedReplaceSlot
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("TryPurchaseSoul"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TryPurchaseSoul"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),        StrT),
            FK2ParamSpec::In(TEXT("RequesterPS"),      PSType),
            FK2ParamSpec::In(TEXT("RequesterChar"),    CharT),
            FK2ParamSpec::In(TEXT("SpotIndex"),        IntT),
            FK2ParamSpec::In(TEXT("ReplaceSlotIndex"), IntT),
            FK2ParamSpec::In(TEXT("ExpectedSoulRow"),  NameT),
            FK2ParamSpec::Out(TEXT("bSuccess"),        BoolT),
            FK2ParamSpec::Out(TEXT("FailCode"),        IntT),
        });
        F.Set(TEXT("bSuccess"), F.Bool(false));
        F.Set(TEXT("FailCode"), F.Int(1));

        F.DeclareLocal(TEXT("FoundIdx"), IntT);
        F.Set(TEXT("FoundIdx"), F.Int(-1));
        F.ForEach(F.Var(TEXT("SpawnedSoulSpots")), [&](const FK2Val& Idx, const FK2Val& Sp) {
            F.If(Sp == F.Param(TEXT("SpotIndex")), [&] {
                F.Set(TEXT("FoundIdx"), Idx);
                F.Break();
            });
        });

        F.If(F.Var(TEXT("FoundIdx")) >= F.Int(0), [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val bPaid = F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")),
                                                 F.Param(TEXT("PlayerKey")), F.Bool(false));
                F.IfElse(!bPaid, [&] {
                    F.Set(TEXT("FailCode"), F.Int(2));
                }, [&] {
                    F.DeclareLocal(TEXT("EffRow"), NameT);
                    FK2Val RawRow = F.ArrGet(F.Var(TEXT("SpawnedSoulRows")), F.Var(TEXT("FoundIdx")));
                    FK2Val bCur   = F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx")));
                    F.Set(TEXT("EffRow"), RawRow);

                    F.DeclareLocal(TEXT("CurTier"), IntT);
                    F.Set(TEXT("CurTier"), F.MapGetOrDefault(F.Var(TEXT("CursedTierByKey")), F.Param(TEXT("PlayerKey")), F.Int(0)));

                    F.DeclareLocal(TEXT("bRejected"), BoolT);
                    F.Set(TEXT("bRejected"), F.Bool(false));
                    F.If(bCur, [&] {
                        F.IfElse(F.Var(TEXT("CurTier")) >= F.Int(3), [&] {
                            F.Set(TEXT("FailCode"), F.Int(4));
                            F.Set(TEXT("bRejected"), F.Bool(true));
                        }, [&] {
                            FK2Val TierRow = F.Call(Cls.Catalog, TEXT("GetCursedRowNameForTier"),
                                                    { FK2Arg::Named(TEXT("TierIndex"), F.Var(TEXT("CurTier"))) });
                            F.Set(TEXT("EffRow"), TierRow);
                        });
                    });
                    // Reject stale-spot replacement race if caller expected a different soul row on SpotIndex
                    F.IfAnd({
                        [&] { return !F.Var(TEXT("bRejected")); },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != F.Name(NAME_None); },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != RawRow; },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != F.Var(TEXT("EffRow")); },
                    }, [&] {
                        F.Set(TEXT("FailCode"), F.Int(1));
                        F.Set(TEXT("bRejected"), F.Bool(true));
                    });

                    F.If(!F.Var(TEXT("bRejected")), [&] {
                        FK2Val bSpecOk, Price, Cat, DrinkID, SkillID;
                        F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                            FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("EffRow"))),
                            FK2Arg::Out(bSpecOk, TEXT("bFound")),
                            FK2Arg::Out(Price,   TEXT("Price")),
                            FK2Arg::Out(Cat,     TEXT("Category")),
                            FK2Arg::Out(DrinkID, TEXT("TargetDrinkID")),
                            FK2Arg::Out(SkillID, TEXT("TargetSkillID")),
                        });
                        FK2Val CurCoins;
                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerCoins"), {
                            FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                            FK2Arg::Out(CurCoins, TEXT("Coins")),
                        });

                        F.IfElse(!bSpecOk, [&] {
                            F.Set(TEXT("FailCode"), F.Int(1));
                        }, [&] {
                            F.IfElse(CurCoins < Price, [&] {
                                F.Set(TEXT("FailCode"), F.Int(3));
                            }, [&] {
                                // Category validation & application
                                F.DeclareLocal(TEXT("bApplyOk"), BoolT);
                                F.Set(TEXT("bApplyOk"), F.Bool(false));

                                // Cat 1: SinUnlock (global drink unlock)
                                F.If(Cat == F.Int(1), [&] {
                                    F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
                                        FK2Val bUnl;
                                        F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                            FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                            FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                                        });
                                        F.IfElse(bUnl, [&] {
                                            F.Set(TEXT("FailCode"), F.Int(4));
                                        }, [&] {
                                            F.CallOn(Deck, Cls.Deck, TEXT("UnlockDrink"), { FK2Arg::Named(TEXT("DrinkID"), DrinkID) });
                                            F.Set(TEXT("bApplyOk"), F.Bool(true));
                                        });
                                    });
                                });

                                // Cat 2: SinRankUp (+1 personal rank up to 3 = R4)
                                F.If(Cat == F.Int(2), [&] {
                                    FK2Val Rk;
                                    F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                        FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                        FK2Arg::Named(TEXT("SkillID"), SkillID),
                                        FK2Arg::Out(Rk, TEXT("Rank")),
                                    });
                                    F.IfElse(Rk >= F.Int(3), [&] {
                                        F.Set(TEXT("FailCode"), F.Int(4));
                                    }, [&] {
                                        F.CallOn(GM, Cls.GM, TEXT("SetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                            FK2Arg::Named(TEXT("SkillID"), SkillID),
                                            FK2Arg::Named(TEXT("Rank"), Rk + F.Int(1)),
                                        });
                                        F.Set(TEXT("bApplyOk"), F.Bool(true));
                                    });
                                });

                                // Cat 3: DarekaRankUp (+1 personal rank on basic cards 1, 2, 3 up to R4)
                                F.If(Cat == F.Int(3), [&] {
                                    F.DeclareLocal(TEXT("AnyUp"), BoolT);
                                    F.Set(TEXT("AnyUp"), F.Bool(false));
                                    F.ForRange(F.Int(1), F.Int(4), [&](const FK2Val& Sk) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                            FK2Arg::Named(TEXT("SkillID"), Sk),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < F.Int(3), [&] {
                                            F.CallOn(GM, Cls.GM, TEXT("SetPlayerSkillRank"), {
                                                FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                                FK2Arg::Named(TEXT("SkillID"), Sk),
                                                FK2Arg::Named(TEXT("Rank"), Rk + F.Int(1)),
                                            });
                                            F.Set(TEXT("AnyUp"), F.Bool(true));
                                        });
                                    });
                                    F.IfElse(F.Var(TEXT("AnyUp")), [&] {
                                        F.Set(TEXT("bApplyOk"), F.Bool(true));
                                    }, [&] {
                                        F.Set(TEXT("FailCode"), F.Int(4));
                                    });
                                });

                                // Cat 4 & 5: NextRound effects (do NOT occupy SoulCap)
                                F.IfOr({ [&] { return Cat == F.Int(4); }, [&] { return Cat == F.Int(5); } }, [&] {
                                    FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")),
                                                                       F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
                                    F.DeclareLocal(TEXT("PendArr"), NameArr);
                                    F.Set(TEXT("PendArr"), F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), PendCsv) }));
                                    F.ArrAdd(F.Var(TEXT("PendArr")), F.Var(TEXT("EffRow")));
                                    FK2Val NewCsv = F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("PendArr"))) });
                                    F.MapAdd(F.Var(TEXT("PendingNextRoundByKey")), F.Param(TEXT("PlayerKey")), NewCsv);
                                    F.Set(TEXT("bApplyOk"), F.Bool(true));
                                });

                                // Cat 6, 7, 8: Passive souls (occupy 1 SoulCap slot, unique per player)
                                F.If(Cat >= F.Int(6), [&] {
                                    F.DeclareLocal(TEXT("ActArr"), NameArr);
                                    F.Set(TEXT("ActArr"), F.SelfCall(TEXT("GetPlayerActiveSoulRows"),
                                                                     { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) }));
                                    F.IfElse(F.ArrContains(F.Var(TEXT("ActArr")), F.Var(TEXT("EffRow"))), [&] {
                                        F.Set(TEXT("FailCode"), F.Int(4));
                                    }, [&] {
                                        FK2Val XP;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                            FK2Arg::Out(XP, TEXT("TotalXP")),
                                        });
                                        FK2Val Cap;
                                        F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                                            FK2Arg::Named(TEXT("TotalXP"), XP),
                                            FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                                            FK2Arg::Out(Cap, TEXT("SoulCapacity")),
                                        });
                                        F.IfElse(F.ArrLen(F.Var(TEXT("ActArr"))) >= Cap, [&] {
                                            F.IfAnd({
                                                [&] { return F.Param(TEXT("ReplaceSlotIndex")) >= F.Int(0); },
                                                [&] { return F.Param(TEXT("ReplaceSlotIndex")) < F.ArrLen(F.Var(TEXT("ActArr"))); },
                                            }, [&] {
                                                F.ArrSet(F.Var(TEXT("ActArr")), F.Param(TEXT("ReplaceSlotIndex")), F.Var(TEXT("EffRow")));
                                                FK2Val NewCsv = F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("ActArr"))) });
                                                F.MapAdd(F.Var(TEXT("ActiveSoulsByKey")), F.Param(TEXT("PlayerKey")), NewCsv);
                                                F.Set(TEXT("bApplyOk"), F.Bool(true));
                                            }, [&] {
                                                // Open W_DGR_SoulReplaceHUD on owning PlayerBridge if available
                                                F.Set(TEXT("FailCode"), F.Int(10));
                                                F.If(F.Param(TEXT("RequesterPS")).IsValidObj(), [&] {
                                                    FK2Val BrRaw;
                                                    FK2Val HasBr = F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")),
                                                                               F.Param(TEXT("RequesterPS")), BrRaw);
                                                    F.If(HasBr, [&] {
                                                        F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                                                            if (Cls.Bridge->FindFunctionByName(TEXT("Client_OpenSoulReplaceModal"))) {
                                                                F.CallOn(Br, Cls.Bridge, TEXT("Client_OpenSoulReplaceModal"), {
                                                                    FK2Arg::Named(TEXT("SpotIndex"), F.Param(TEXT("SpotIndex"))),
                                                                    FK2Arg::Named(TEXT("IncomingSoulRow"), F.Var(TEXT("EffRow"))),
                                                                    FK2Arg::Named(TEXT("IncomingPrice"), Price),
                                                                    FK2Arg::Named(TEXT("PlayerCoins"), CurCoins),
                                                                    FK2Arg::Named(TEXT("bNeedsReplace"), F.Bool(true)),
                                                                    FK2Arg::Named(TEXT("CurrentSoulRows"), F.Var(TEXT("ActArr"))),
                                                                });
                                                            }
                                                        });
                                                    });
                                                });
                                            });
                                        }, [&] {
                                            F.ArrAdd(F.Var(TEXT("ActArr")), F.Var(TEXT("EffRow")));
                                            FK2Val NewCsv = F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("ActArr"))) });
                                            F.MapAdd(F.Var(TEXT("ActiveSoulsByKey")), F.Param(TEXT("PlayerKey")), NewCsv);
                                            F.Set(TEXT("bApplyOk"), F.Bool(true));
                                        });
                                    });
                                });

                                // Commit transaction if bApplyOk
                                F.If(F.Var(TEXT("bApplyOk")), [&] {
                                    F.CallOn(GM, Cls.GM, TEXT("SetPlayerCoins"), {
                                        FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                        FK2Arg::Named(TEXT("NewCoins"), CurCoins - Price),
                                    });
                                    F.If(bCur, [&] {
                                        F.MapAdd(F.Var(TEXT("CursedTierByKey")), F.Param(TEXT("PlayerKey")), F.Var(TEXT("CurTier")) + F.Int(1));
                                    });

                                    // Play SFX & destroy soul actor, free spot, pop queued Cursed Soul if pending
                                    FK2Val ActorRef = F.ArrGet(F.Var(TEXT("SpawnedSoulActors")), F.Var(TEXT("FoundIdx")));
                                    F.If(ActorRef.IsValidObj(), [&] {
                                        FK2Val SfxLoc = F.CallOn(ActorRef, AActor::StaticClass(), TEXT("GetActorLocation"));
                                        if (GainSfx && ConfessSfx) {
                                            F.IfElse(bCur, [&] {
                                                F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"),
                                                       { FK2Arg::Named(TEXT("Sound"), F.Obj(ConfessSfx, USoundBase::StaticClass())),
                                                         FK2Arg::Named(TEXT("Location"), SfxLoc) });
                                            }, [&] {
                                                F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"),
                                                       { FK2Arg::Named(TEXT("Sound"), F.Obj(GainSfx, USoundBase::StaticClass())),
                                                         FK2Arg::Named(TEXT("Location"), SfxLoc) });
                                            });
                                        }
                                        F.CallOn(ActorRef, AActor::StaticClass(), TEXT("DestroyActor"));
                                    });
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulActors")),   F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulSpots")),    F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulRows")),     F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx")));

                                    F.If(F.Var(TEXT("PendingCursedQueue")) > F.Int(0), [&] {
                                        F.Set(TEXT("PendingCursedQueue"), F.Var(TEXT("PendingCursedQueue")) - F.Int(1));
                                        F.SelfCall(TEXT("SpawnOrQueueCursedSoul"));
                                    });

                                    F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                                        FK2Arg::Named(TEXT("PlayerKey"),  F.Param(TEXT("PlayerKey"))),
                                        FK2Arg::Named(TEXT("TargetChar"), F.Param(TEXT("RequesterChar"))),
                                    });
                                    F.If(F.Param(TEXT("RequesterPS")).IsValidObj(), [&] {
                                        FK2Val BrN;
                                        FK2Val HasN = F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")),
                                                                  F.Param(TEXT("RequesterPS")), BrN);
                                        F.If(HasN, [&] {
                                            F.TryCast(BrN, Cls.Bridge, [&](const FK2Val& Br) {
                                                if (Cls.Bridge->FindFunctionByName(TEXT("Client_NotifySoulAbsorbed"))) {
                                                    F.CallOn(Br, Cls.Bridge, TEXT("Client_NotifySoulAbsorbed"), {
                                                        FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("EffRow"))),
                                                    });
                                                }
                                            });
                                        });
                                    });
                                    F.Set(TEXT("bSuccess"), F.Bool(true));
                                    F.Set(TEXT("FailCode"), F.Int(0));
                                });
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 9. TryCollectRabbit(PlayerKey: FString, RequesterChar: APlayerCharacter*) -> bool
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TryCollectRabbit"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),     StrT),
            FK2ParamSpec::In(TEXT("RequesterChar"), CharT),
        }, &BoolT);
        F.DeclareLocal(TEXT("Ok"), BoolT);
        F.Set(TEXT("Ok"), F.Bool(false));

        F.IfAnd({
            [&] { return F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(); },
            [&] { return !F.Var(TEXT("bRabbitCollectedThisIntermission")); },
        }, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val bPaid = F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")),
                                                 F.Param(TEXT("PlayerKey")), F.Bool(false));
                F.If(bPaid, [&] {
                    F.Set(TEXT("bRabbitCollectedThisIntermission"), F.Bool(true));
                    F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(false));
                    FK2Val CurCoins;
                    F.CallOn(GM, Cls.GM, TEXT("GetPlayerCoins"), {
                        FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                        FK2Arg::Out(CurCoins, TEXT("Coins")),
                    });
                    FK2Val NewCoins = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { CurCoins + F.Int(50), F.Int(999) });
                    F.CallOn(GM, Cls.GM, TEXT("SetPlayerCoins"), {
                        FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                        FK2Arg::Named(TEXT("NewCoins"), NewCoins),
                    });
                    F.TryCast(F.Var(TEXT("SpawnedRabbitActor")), Cls.RabbitActor, [&](const FK2Val& Rab) {
                        F.CallOn(Rab, Cls.RabbitActor, TEXT("TriggerCollectVisuals"));
                    });
                    F.Set(TEXT("Ok"), F.Bool(true));
                });
            });
        });
        F.Return(F.Var(TEXT("Ok")));
        F.End();
    }

    // Build pool, spawning, round lifecycle & EventGraph handlers (second TU to keep files <= 800 lines)
    BuildSoulManagerSpawningAndLifecycle(BP, Cls, Diag);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
