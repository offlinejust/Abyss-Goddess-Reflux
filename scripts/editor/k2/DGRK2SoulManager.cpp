#include "DGRK2SoulManager.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "infra/DGRAssetInfra.h"

#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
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

    FK2Emitter::AddVariable(BP, TEXT("PendingCursedQueue"),              IntT,   Rep,            Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastIntermissionSpawnCount"),      IntT,   { TEXT("0") },  Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpawnedRabbitActor"),              ActorT, Plain,          Diag);
    FK2Emitter::AddVariable(BP, TEXT("bRabbitCollectedThisIntermission"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("CachedSpotActors"), FK2Emitter::PinMap(IntT, FK2Emitter::PinObject(AStaticMeshActor::StaticClass())), Plain, Diag);

    auto AddStub = [&](FName Fn, const TArray<FK2ParamSpec>& Params, const FEdGraphPinType* Ret = nullptr) {
        FK2Builder F = FK2Builder::BeginFunction(BP, Fn, Diag, Params, Ret);
        if (Ret) {
            if (Ret->PinCategory == UEdGraphSchema_K2::PC_Float)        F.Return(F.Float(1.0f));
            else if (Ret->PinCategory == UEdGraphSchema_K2::PC_Int)     F.Return(F.Int(-1));
            else if (Ret->PinCategory == UEdGraphSchema_K2::PC_Boolean) F.Return(F.Bool(false));
        }
        F.End();
    };

    AddStub(TEXT("InitManager"), {
        FK2ParamSpec::In(TEXT("InGM"),   ActorT),
        FK2ParamSpec::In(TEXT("InDeck"), ActorT),
        FK2ParamSpec::In(TEXT("InCore"), ActorT),
    });
    AddStub(TEXT("GetPlayerSoulStatBonuses"), {
        FK2ParamSpec::In(TEXT("PlayerKey"),           StrT),
        FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"),    IntT),
        FK2ParamSpec::Out(TEXT("HandLimitBonus"),     IntT),
        FK2ParamSpec::Out(TEXT("FreeChangeBonus"),    IntT),
        FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"),   IntT),
        FK2ParamSpec::Out(TEXT("CoinMult"),           FloatT),
        FK2ParamSpec::Out(TEXT("BlessedDrawBonus"),   IntT),
        FK2ParamSpec::Out(TEXT("ActivePassiveCount"), IntT),
    });
    AddStub(TEXT("GetPlayerVictoryCoinMult"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }, &FloatT);
    AddStub(TEXT("OnIntermissionStarted"), {});
    AddStub(TEXT("SpawnOrQueueCursedSoul"), { FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT) });
    AddStub(TEXT("SpawnSpecificSoulDev"), {
        FK2ParamSpec::In(TEXT("RowName"),       NameT),
        FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT),
    });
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
    AddStub(TEXT("DespawnAllSoulsAndRabbit"), {});
    AddStub(TEXT("ApplyActivePlayerBonusesToBattleCore"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
    AddStub(TEXT("SyncPlayerBridgeSoulCSVs"), { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
    AddStub(TEXT("ResetForNewRun"), {});

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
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

    // 1. ParseNameList & JoinNameList
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ParseNameList"), Diag,
            { FK2ParamSpec::In(TEXT("Csv"), StrT) }, &NameArr);
        F.DeclareLocal(TEXT("OutArr"), NameArr);
        F.If(K2Ops::StringLength(F, F.Param(TEXT("Csv"))) > 0, [&] {
            FK2Val Parts = K2Ops::ParseIntoArray(F, F.Param(TEXT("Csv")), TEXT(","), true);
            F.ForEach(Parts, [&](const FK2Val&, const FK2Val& Tok) {
                F.If(K2Ops::StringLength(F, Tok) > 0, [&] {
                    F.ArrAdd(F.Var(TEXT("OutArr")), K2Ops::StringToName(F, Tok));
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
            F.ArrAdd(F.Var(TEXT("Strs")), K2Ops::NameToString(F, Nm));
        });
        F.Return(K2Ops::JoinStringArray(F, F.Var(TEXT("Strs")), TEXT(",")));
        F.End();
    }

    // 2. InitManager (also caches the 8 Abyss Bar StaticMeshActor soul hosts once at Space Rig startup)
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
        F.MapClear(F.Var(TEXT("CachedSpotActors")));
        FK2Val AllSMAs = K2Ops::GetAllActorsOfClass(F, AStaticMeshActor::StaticClass());
        F.ForEach(AllSMAs, [&](const FK2Val&, const FK2Val& A) {
            F.TryCast(A, AStaticMeshActor::StaticClass(), [&](const FK2Val& SMA) {
                FK2Val ObjName = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { SMA });
                for (int32 Sp = 0; Sp < 8; ++Sp) {
                    FK2Val Tgt = F.Call(Cls.Catalog, TEXT("GetSoulSpotActorName"), { FK2Arg::Named(TEXT("SpotIndex"), F.Int(Sp)) });
                    F.If(ObjName == Tgt, [&] {
                        F.MapAdd(F.Var(TEXT("CachedSpotActors")), F.Int(Sp), SMA);
                    });
                }
            });
        });
        F.End();
    }

    // 3. GetPlayerActiveSoulRows
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerActiveSoulRows"), Diag,
            { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) }, &NameArr);
        FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("ActiveSoulsByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
        F.Return(F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), Csv) }));
        F.End();
    }

    // 3b. GetPlayerSlottedSoulRows (excludes Silver/Gold key souls which never occupy a soul slot)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerSlottedSoulRows"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),           StrT),
            FK2ParamSpec::Out(TEXT("SlottedRows"),        NameArr),
            FK2ParamSpec::Out(TEXT("SlottedOrigIndices"), FK2Emitter::PinArray(IntT)),
        });
        FK2Val AllRows = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
        F.ForEach(AllRows, [&](const FK2Val& Idx, const FK2Val& RowN) {
            FK2Val bSG;
            F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                FK2Arg::Named(TEXT("SoulRowName"), RowN),
                FK2Arg::Out(bSG, TEXT("bIsSilverOrGold")),
            });
            F.If(!bSG, [&] {
                F.ArrAdd(F.Var(TEXT("SlottedRows")),        RowN);
                F.ArrAdd(F.Var(TEXT("SlottedOrigIndices")), Idx);
            });
        });
        F.End();
    }

    // 4. GetPlayerSoulStatBonuses
    {
        RemoveExistingFunctionGraph(BP, TEXT("GetPlayerSoulStatBonuses"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetPlayerSoulStatBonuses"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),           StrT),
            FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"),    IntT),
            FK2ParamSpec::Out(TEXT("HandLimitBonus"),     IntT),
            FK2ParamSpec::Out(TEXT("FreeChangeBonus"),    IntT),
            FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"),   IntT),
            FK2ParamSpec::Out(TEXT("CoinMult"),           FloatT),
            FK2ParamSpec::Out(TEXT("BlessedDrawBonus"),   IntT),
            FK2ParamSpec::Out(TEXT("ActivePassiveCount"), IntT),
        });
        F.Set(TEXT("CoinMult"), 1.0f);

        auto AccumulateList = [&](const FK2Val& NameList, bool bCountPassive) {
            F.ForEach(NameList, [&](const FK2Val&, const FK2Val& RowN) {
                FK2Val bF, Alc, Hnd, Free, Off, Mult, Drw, bSG;
                F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                    FK2Arg::Named(TEXT("SoulRowName"), RowN),
                    FK2Arg::Out(bF,   TEXT("bFound")),
                    FK2Arg::Out(Alc,  TEXT("AlcoholMaxBonus")),
                    FK2Arg::Out(Hnd,  TEXT("HandLimitBonus")),
                    FK2Arg::Out(Free, TEXT("FreeChangeBonus")),
                    FK2Arg::Out(Off,  TEXT("ReqAlcoholOffset")),
                    FK2Arg::Out(Mult, TEXT("CoinMult")),
                    FK2Arg::Out(Drw,  TEXT("BlessedDrawBonus")),
                    FK2Arg::Out(bSG,  TEXT("bIsSilverOrGold")),
                });
                F.If(bF, [&] {
                    if (bCountPassive) {
                        F.If(!bSG, [&] {
                            F.Set(TEXT("ActivePassiveCount"), F.Var(TEXT("ActivePassiveCount")) + 1);
                        });
                    }
                    F.Set(TEXT("AlcoholMaxBonus"),  F.Var(TEXT("AlcoholMaxBonus"))  + Alc);
                    F.Set(TEXT("HandLimitBonus"),   F.Var(TEXT("HandLimitBonus"))   + Hnd);
                    F.Set(TEXT("FreeChangeBonus"),  F.Var(TEXT("FreeChangeBonus"))  + Free);
                    F.Set(TEXT("ReqAlcoholOffset"), F.Var(TEXT("ReqAlcoholOffset")) + Off);
                    F.Set(TEXT("BlessedDrawBonus"), F.Var(TEXT("BlessedDrawBonus")) + Drw);
                    F.If(Mult > 1.0f, [&] {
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

    // 5. GetPlayerVictoryCoinMult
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

    // 6. SyncPlayerSoulStateToGM
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncPlayerSoulStateToGM"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),  StrT),
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val PKey = F.Param(TEXT("PlayerKey"));
            FK2Val AlcBonus, PassCnt;
            F.SelfCall(TEXT("GetPlayerSoulStatBonuses"), {
                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                FK2Arg::Out(AlcBonus, TEXT("AlcoholMaxBonus")),
                FK2Arg::Out(PassCnt,  TEXT("ActivePassiveCount")),
            });
            FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), PKey, F.Str(TEXT("")));
            FK2Val PendRows = F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), PendCsv) });

            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerActiveSoulsCountByKey")),  PKey, PassCnt);
            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerPendingSoulsCountByKey")), PKey, F.ArrLen(PendRows));

            FK2Val XP, BaseMax;
            F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                FK2Arg::Out(XP, TEXT("TotalXP")),
            });
            F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                FK2Arg::Named(TEXT("TotalXP"), XP),
                FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                FK2Arg::Out(BaseMax, TEXT("AlcoholMax")),
            });
            FK2Val OldMax = F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerAlcoholMaxByKey")), PKey, BaseMax);
            FK2Val NewMax = K2Ops::MaxInt(F, BaseMax + AlcBonus, F.Int(1));
            F.MapAdd(F.ExtGet(GM, Cls.GM, TEXT("PlayerAlcoholMaxByKey")), PKey, NewMax);

            F.CallOn(GM, Cls.GM, TEXT("SyncBridgeEconomyFromKey"), { FK2Arg::Named(TEXT("PlayerKey"), PKey) });
            F.SelfCall(TEXT("SyncPlayerBridgeSoulCSVs"),           { FK2Arg::Named(TEXT("PlayerKey"), PKey) });

            F.Local(TEXT("ResolvedChar"), F.Param(TEXT("TargetChar")));
            F.If(!F.Var(TEXT("ResolvedChar")).IsValidObj(), [&] {
                FK2Val AllChars = K2Ops::GetAllActorsOfClass(F, APlayerCharacter::StaticClass());
                F.ForEach(AllChars, [&](const FK2Val&, const FK2Val& A) {
                    F.TryCast(A, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                        FK2Val CK;
                        F.CallOn(GM, Cls.GM, TEXT("ResolvePlayerKeyForChar"), {
                            FK2Arg::Named(TEXT("TargetChar"), Ch),
                            FK2Arg::Out(CK, TEXT("PlayerKey")),
                        });
                        F.If(CK == PKey, [&] {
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
                    F.CallOn(Intox, Cls.Intox, TEXT("SetDGRBaseAlcoholMax"), { FK2Arg::Named(TEXT("BaseAlcoholMax"), NewMax) });
                });
            });
        });
        F.End();
    }

    // 7. ApplyActivePlayerBonusesToBattleCore
    {
        RemoveExistingFunctionGraph(BP, TEXT("ApplyActivePlayerBonusesToBattleCore"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyActivePlayerBonusesToBattleCore"), Diag,
            { FK2ParamSpec::In(TEXT("PlayerKey"), StrT) });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.TryCast(F.Var(TEXT("BattleCore")), Cls.Core, [&](const FK2Val& Core) {
                FK2Val XP, BaseMax, BaseHand, AlcB, HandB, FreeB, OffB, MultB;
                F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                    FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                    FK2Arg::Out(XP, TEXT("TotalXP")),
                });
                F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                    FK2Arg::Named(TEXT("TotalXP"), XP),
                    FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                    FK2Arg::Out(BaseMax,  TEXT("AlcoholMax")),
                    FK2Arg::Out(BaseHand, TEXT("HandLimit")),
                });
                F.SelfCall(TEXT("GetPlayerSoulStatBonuses"), {
                    FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                    FK2Arg::Out(AlcB,  TEXT("AlcoholMaxBonus")),
                    FK2Arg::Out(HandB, TEXT("HandLimitBonus")),
                    FK2Arg::Out(FreeB, TEXT("FreeChangeBonus")),
                    FK2Arg::Out(OffB,  TEXT("ReqAlcoholOffset")),
                    FK2Arg::Out(MultB, TEXT("CoinMult")),
                });
                F.ExtSet(Core, Cls.Core, TEXT("PlayerAlcoholMax"),        K2Ops::MaxInt(F, BaseMax + AlcB, F.Int(1)));
                F.ExtSet(Core, Cls.Core, TEXT("PlayerHandLimit"),         K2Ops::MaxInt(F, BaseHand + HandB, F.Int(1)));
                F.ExtSet(Core, Cls.Core, TEXT("PlayerFreeChangeCount"),   FreeB);
                F.ExtSet(Core, Cls.Core, TEXT("PlayerSoulAlcoholOffset"), OffB);
                F.ExtSet(Core, Cls.Core, TEXT("PlayerCoinMultSoul"),      MultB);
            });
        });
        F.End();
    }

    // 8. TryPurchaseSoul (FailCodes: 0=OK, 1=SpotNotFound, 2=NotPaidEntry, 3=InsufficientCoins, 4=AlreadyOwned/Max, 10=NeedReplaceSlot)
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
        F.Set(TEXT("bSuccess"), false);
        F.Set(TEXT("FailCode"), 1);

        F.Local(TEXT("FoundIdx"), F.Int(-1));
        F.ForEach(F.Var(TEXT("SpawnedSoulSpots")), [&](const FK2Val& Idx, const FK2Val& Sp) {
            F.If(Sp == F.Param(TEXT("SpotIndex")), [&] {
                F.Set(TEXT("FoundIdx"), Idx);
                F.Break();
            });
        });

        F.If(F.Var(TEXT("FoundIdx")) >= 0, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val PKey = F.Param(TEXT("PlayerKey"));
                FK2Val bPaid = F.BoolOr(
                    F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")), PKey, F.Bool(false)),
                    F.ExtGet(GM, Cls.GM, TEXT("bDevModeEnabled")));
                F.IfElse(!bPaid, [&] {
                    F.Set(TEXT("FailCode"), 2);
                }, [&] {
                    FK2Val RawRow = F.ArrGet(F.Var(TEXT("SpawnedSoulRows")), F.Var(TEXT("FoundIdx")));
                    FK2Val bCur   = F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx")));
                    F.Local(TEXT("EffRow"),    RawRow);
                    F.Local(TEXT("CurTier"),   F.MapGetOrDefault(F.Var(TEXT("CursedTierByKey")), PKey, F.Int(0)));
                    F.Local(TEXT("bRejected"), F.Bool(false));

                    F.If(bCur, [&] {
                        F.IfElse(F.Var(TEXT("CurTier")) >= 3, [&] {
                            F.Set(TEXT("FailCode"), 4);
                            F.Set(TEXT("bRejected"), true);
                        }, [&] {
                            F.Set(TEXT("EffRow"), F.Call(Cls.Catalog, TEXT("GetCursedRowNameForTier"),
                                                         { FK2Arg::Named(TEXT("TierIndex"), F.Var(TEXT("CurTier"))) }));
                        });
                    });
                    F.IfAnd({
                        [&] { return !F.Var(TEXT("bRejected")); },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != F.Name(NAME_None); },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != RawRow; },
                        [&] { return F.Param(TEXT("ExpectedSoulRow")) != F.Var(TEXT("EffRow")); },
                    }, [&] {
                        F.Set(TEXT("FailCode"), 1);
                        F.Set(TEXT("bRejected"), true);
                    });

                    F.If(!F.Var(TEXT("bRejected")), [&] {
                        FK2Val bSpecOk, Price, Cat, DrinkID, SkillID, CurCoins;
                        F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                            FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("EffRow"))),
                            FK2Arg::Out(bSpecOk, TEXT("bFound")),
                            FK2Arg::Out(Price,   TEXT("Price")),
                            FK2Arg::Out(Cat,     TEXT("Category")),
                            FK2Arg::Out(DrinkID, TEXT("TargetDrinkID")),
                            FK2Arg::Out(SkillID, TEXT("TargetSkillID")),
                        });
                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerCoins"), {
                            FK2Arg::Named(TEXT("PlayerKey"), PKey),
                            FK2Arg::Out(CurCoins, TEXT("Coins")),
                        });

                        F.IfElse(!bSpecOk, [&] {
                            F.Set(TEXT("FailCode"), 1);
                        }, [&] {
                            F.IfElse(CurCoins < Price, [&] {
                                F.Set(TEXT("FailCode"), 3);
                            }, [&] {
                                F.Local(TEXT("bApplyOk"), F.Bool(false));

                                // Cat 1: SinUnlock
                                F.If(Cat == 1, [&] {
                                    F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
                                        FK2Val bUnl;
                                        F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                            FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                            FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                                        });
                                        F.IfElse(bUnl, [&] { F.Set(TEXT("FailCode"), 4); }, [&] {
                                            F.CallOn(Deck, Cls.Deck, TEXT("UnlockDrink"), { FK2Arg::Named(TEXT("DrinkID"), DrinkID) });
                                            F.Set(TEXT("bApplyOk"), true);
                                        });
                                    });
                                });

                                // Cat 2: SinRankUp
                                F.If(Cat == 2, [&] {
                                    FK2Val Rk;
                                    F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                        FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                        FK2Arg::Named(TEXT("SkillID"), SkillID),
                                        FK2Arg::Out(Rk, TEXT("Rank")),
                                    });
                                    F.IfElse(Rk >= 3, [&] { F.Set(TEXT("FailCode"), 4); }, [&] {
                                        F.CallOn(GM, Cls.GM, TEXT("SetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                            FK2Arg::Named(TEXT("SkillID"), SkillID),
                                            FK2Arg::Named(TEXT("Rank"), Rk + 1),
                                        });
                                        F.Set(TEXT("bApplyOk"), true);
                                    });
                                });

                                // Cat 3: DarekaRankUp (basic cards 1..3)
                                F.If(Cat == 3, [&] {
                                    F.Local(TEXT("AnyUp"), F.Bool(false));
                                    F.ForRange(F.Int(1), F.Int(4), [&](const FK2Val& Sk) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                            FK2Arg::Named(TEXT("SkillID"), Sk),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < 3, [&] {
                                            F.CallOn(GM, Cls.GM, TEXT("SetPlayerSkillRank"), {
                                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                                FK2Arg::Named(TEXT("SkillID"), Sk),
                                                FK2Arg::Named(TEXT("Rank"), Rk + 1),
                                            });
                                            F.Set(TEXT("AnyUp"), true);
                                        });
                                    });
                                    F.IfElse(F.Var(TEXT("AnyUp")), [&] { F.Set(TEXT("bApplyOk"), true); }, [&] { F.Set(TEXT("FailCode"), 4); });
                                });

                                // Cat 4 & 5: NextRound effects
                                F.If(F.BoolOr(Cat == 4, Cat == 5), [&] {
                                    FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), PKey, F.Str(TEXT("")));
                                    F.DeclareLocal(TEXT("PendArr"), NameArr);
                                    F.Set(TEXT("PendArr"), F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), PendCsv) }));
                                    F.ArrAdd(F.Var(TEXT("PendArr")), F.Var(TEXT("EffRow")));
                                    F.MapAdd(F.Var(TEXT("PendingNextRoundByKey")), PKey,
                                             F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("PendArr"))) }));
                                    F.Set(TEXT("bApplyOk"), true);
                                });

                                // Cat 6, 7, 8: Passive souls (Cat 7 Silver/Gold NEVER occupy a soul slot and NEVER require replacement!)
                                F.If(Cat >= 6, [&] {
                                    F.DeclareLocal(TEXT("ActArr"), NameArr);
                                    F.Set(TEXT("ActArr"), F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PKey) }));
                                    F.IfElse(F.ArrContains(F.Var(TEXT("ActArr")), F.Var(TEXT("EffRow"))), [&] {
                                        F.Set(TEXT("FailCode"), 4);
                                    }, [&] {
                                        F.IfElse(Cat == 7, [&] {
                                            F.ArrAdd(F.Var(TEXT("ActArr")), F.Var(TEXT("EffRow")));
                                            F.MapAdd(F.Var(TEXT("ActiveSoulsByKey")), PKey,
                                                     F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("ActArr"))) }));
                                            F.Set(TEXT("bApplyOk"), true);
                                        }, [&] {
                                            FK2Val XP, Cap, SlotRows, SlotOrigIdx;
                                            F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                                FK2Arg::Out(XP, TEXT("TotalXP")),
                                            });
                                            F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                                                FK2Arg::Named(TEXT("TotalXP"), XP),
                                                FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                                                FK2Arg::Out(Cap, TEXT("SoulCapacity")),
                                            });
                                            F.SelfCall(TEXT("GetPlayerSlottedSoulRows"), {
                                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                                FK2Arg::Out(SlotRows,    TEXT("SlottedRows")),
                                                FK2Arg::Out(SlotOrigIdx, TEXT("SlottedOrigIndices")),
                                            });
                                            F.IfElse(F.ArrLen(SlotRows) >= Cap, [&] {
                                                F.IfAnd({
                                                    [&] { return F.Param(TEXT("ReplaceSlotIndex")) >= 0; },
                                                    [&] { return F.Param(TEXT("ReplaceSlotIndex")) < F.ArrLen(SlotOrigIdx); },
                                                }, [&] {
                                                    FK2Val OrigIdx = F.ArrGet(SlotOrigIdx, F.Param(TEXT("ReplaceSlotIndex")));
                                                    F.ArrSet(F.Var(TEXT("ActArr")), OrigIdx, F.Var(TEXT("EffRow")));
                                                    F.MapAdd(F.Var(TEXT("ActiveSoulsByKey")), PKey,
                                                             F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("ActArr"))) }));
                                                    F.Set(TEXT("bApplyOk"), true);
                                                }, [&] {
                                                    F.Set(TEXT("FailCode"), 10);
                                                    F.If(F.Param(TEXT("RequesterPS")).IsValidObj(), [&] {
                                                        FK2Val BrRaw;
                                                        F.If(F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")), F.Param(TEXT("RequesterPS")), BrRaw), [&] {
                                                            F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                                                                if (Cls.Bridge->FindFunctionByName(TEXT("Client_OpenSoulReplaceModal"))) {
                                                                    F.CallOn(Br, Cls.Bridge, TEXT("Client_OpenSoulReplaceModal"), {
                                                                        FK2Arg::Named(TEXT("SpotIndex"),       F.Param(TEXT("SpotIndex"))),
                                                                        FK2Arg::Named(TEXT("IncomingSoulRow"), F.Var(TEXT("EffRow"))),
                                                                        FK2Arg::Named(TEXT("IncomingPrice"),   Price),
                                                                        FK2Arg::Named(TEXT("PlayerCoins"),     CurCoins),
                                                                        FK2Arg::Named(TEXT("bNeedsReplace"),   F.Bool(true)),
                                                                        FK2Arg::Named(TEXT("CurrentSoulRows"), SlotRows),
                                                                    });
                                                                }
                                                            });
                                                        });
                                                    });
                                                });
                                            }, [&] {
                                                F.ArrAdd(F.Var(TEXT("ActArr")), F.Var(TEXT("EffRow")));
                                                F.MapAdd(F.Var(TEXT("ActiveSoulsByKey")), PKey,
                                                         F.SelfCall(TEXT("JoinNameList"), { FK2Arg::Named(TEXT("Arr"), F.Var(TEXT("ActArr"))) }));
                                                F.Set(TEXT("bApplyOk"), true);
                                            });
                                        });
                                    });
                                });

                                // Commit transaction
                                F.If(F.Var(TEXT("bApplyOk")), [&] {
                                    F.CallOn(GM, Cls.GM, TEXT("SetPlayerCoins"), {
                                        FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                        FK2Arg::Named(TEXT("NewCoins"), CurCoins - Price),
                                    });
                                    F.If(bCur, [&] {
                                        F.MapAdd(F.Var(TEXT("CursedTierByKey")), PKey, F.Var(TEXT("CurTier")) + 1);
                                    });

                                    FK2Val ActorRef = F.ArrGet(F.Var(TEXT("SpawnedSoulActors")), F.Var(TEXT("FoundIdx")));
                                    F.If(ActorRef.IsValidObj(), [&] {
                                        if (GainSfx && ConfessSfx) {
                                            FK2Val SfxPath = K2Ops::SelectString(F, bCur,
                                                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Confess.SW_DGR_Soul_Confess")),
                                                F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Gain.SW_DGR_Soul_Gain")));
                                            F.CallOn(GM, Cls.GM, TEXT("Multicast_PlayCombatAudio"), {
                                                FK2Arg::Named(TEXT("SoundAssetPath"), SfxPath),
                                                FK2Arg::Named(TEXT("bIs2D"),          F.Bool(false)),
                                                FK2Arg::Named(TEXT("StartTime"),      F.Float(0.0f)),
                                            });
                                        }
                                        F.CallOn(ActorRef, AActor::StaticClass(), TEXT("DestroyActor"));
                                    });
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulActors")),   F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulSpots")),    F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulRows")),     F.Var(TEXT("FoundIdx")));
                                    F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx")));

                                    F.If(F.Var(TEXT("PendingCursedQueue")) > 0, [&] {
                                        F.Set(TEXT("PendingCursedQueue"), F.Var(TEXT("PendingCursedQueue")) - 1);
                                        F.SelfCall(TEXT("SpawnOrQueueCursedSoul"));
                                    });

                                    F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                                        FK2Arg::Named(TEXT("PlayerKey"),  PKey),
                                        FK2Arg::Named(TEXT("TargetChar"), F.Param(TEXT("RequesterChar"))),
                                    });
                                    F.If(F.Param(TEXT("RequesterPS")).IsValidObj(), [&] {
                                        FK2Val BrN;
                                        F.If(F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")), F.Param(TEXT("RequesterPS")), BrN), [&] {
                                            F.TryCast(BrN, Cls.Bridge, [&](const FK2Val& Br) {
                                                if (Cls.Bridge->FindFunctionByName(TEXT("Client_NotifySoulAbsorbed"))) {
                                                    F.CallOn(Br, Cls.Bridge, TEXT("Client_NotifySoulAbsorbed"), {
                                                        FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("EffRow"))),
                                                    });
                                                }
                                            });
                                        });
                                    });
                                    F.Set(TEXT("bSuccess"), true);
                                    F.Set(TEXT("FailCode"), 0);
                                });
                            });
                        });
                    });
                });
            });
        });
        // On non-replacement failure (1/2/3/4), close the client's pending PraySoul anim & movement lock immediately
        F.IfAnd({
            [&] { return !F.Var(TEXT("bSuccess")); },
            [&] { return F.Var(TEXT("FailCode")) != 10; },
            [&] { return F.Param(TEXT("RequesterPS")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val BrF;
                F.If(F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")), F.Param(TEXT("RequesterPS")), BrF), [&] {
                    F.TryCast(BrF, Cls.Bridge, [&](const FK2Val& Br) {
                        if (Cls.Bridge->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal"))) {
                            F.CallOn(Br, Cls.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                        }
                    });
                });
            });
        });
        F.End();
    }

    // 9. TryCollectRabbit
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TryCollectRabbit"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),     StrT),
            FK2ParamSpec::In(TEXT("RequesterChar"), CharT),
        }, &BoolT);
        F.Local(TEXT("Ok"), F.Bool(false));
        F.IfAnd({
            [&] { return F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(); },
            [&] { return !F.Var(TEXT("bRabbitCollectedThisIntermission")); },
        }, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val PKey = F.Param(TEXT("PlayerKey"));
                FK2Val bPaidOrDev = F.BoolOr(
                    F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")), PKey, F.Bool(false)),
                    F.ExtGet(GM, Cls.GM, TEXT("bDevModeEnabled")));
                F.If(bPaidOrDev, [&] {
                    F.Set(TEXT("bRabbitCollectedThisIntermission"), true);
                    F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(false));
                    FK2Val CurCoins;
                    F.CallOn(GM, Cls.GM, TEXT("GetPlayerCoins"), {
                        FK2Arg::Named(TEXT("PlayerKey"), PKey),
                        FK2Arg::Out(CurCoins, TEXT("Coins")),
                    });
                    F.CallOn(GM, Cls.GM, TEXT("SetPlayerCoins"), {
                        FK2Arg::Named(TEXT("PlayerKey"), PKey),
                        FK2Arg::Named(TEXT("NewCoins"), K2Ops::MinInt(F, CurCoins + 50, F.Int(999))),
                    });
                    F.TryCast(F.Var(TEXT("SpawnedRabbitActor")), Cls.RabbitActor, [&](const FK2Val& Rab) {
                        F.CallOn(Rab, Cls.RabbitActor, TEXT("TriggerCollectVisuals"));
                    });
                    F.Set(TEXT("Ok"), true);
                });
            });
        });
        F.Return(F.Var(TEXT("Ok")));
        F.End();
    }

    BuildSoulManagerSpawningAndLifecycle(BP, Cls, Diag);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
