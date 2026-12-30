#include "DGRK2SoulManager.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

void BuildSoulManagerSpawningAndLifecycle(UBlueprint* BP, const FSoulManagerClasses& Cls, FK2Diag& Diag) {
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType NameArr = FK2Emitter::PinArray(NameT);
    const FEdGraphPinType IntArr  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType StrArr  = FK2Emitter::PinArray(StrT);
    const FEdGraphPinType ActorT  = FK2Emitter::PinObject(AActor::StaticClass());
    const FEdGraphPinType CharT   = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType VecT    = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());

    auto MakeSpawnTransform = [](FK2Builder& F, const FK2Val& Loc) -> FK2Val {
        return K2Ops::MakeTransform(F, Loc, K2Ops::MakeRotator(F, 0.0f, 0.0f, 0.0f), K2Ops::MakeVector(F, 1.0f, 1.0f, 1.0f));
    };

    auto EmitDespawnRabbit = [&Cls](FK2Builder& F) {
        F.If(F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("SpawnedRabbitActor")), AActor::StaticClass(), TEXT("DestroyActor"));
            F.Set(TEXT("SpawnedRabbitActor"), F.NullObj(AActor::StaticClass()));
        });
        F.Set(TEXT("bRabbitCollectedThisIntermission"), false);
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(false));
        });
    };

    // 1. BuildEligibleIntermissionPool() -> (RowNames, Weights)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("BuildEligibleIntermissionPool"), Diag, {
            FK2ParamSpec::Out(TEXT("RowNames"), NameArr),
            FK2ParamSpec::Out(TEXT("Weights"),  IntArr),
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
                F.DeclareLocal(TEXT("PlayerKeys"), StrArr);
                F.Set(TEXT("PlayerKeys"), F.MapKeys(F.ExtGet(GM, Cls.GM, TEXT("PlayerLiverXPByKey"))));
                FK2Val bLustOk = F.ExtGet(GM, Cls.GM, TEXT("bLustSoulUnlocked"));
                FK2Val CurLv   = F.ExtGet(GM, Cls.GM, TEXT("CurrentLevel"));
                F.Local(TEXT("L_RigHasSilver"), F.Bool(false));
                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                    FK2Val Owned = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PK) });
                    F.If(F.ArrContains(Owned, F.Name(TEXT("DA_Soul_Special_Silver01"))), [&] {
                        F.Set(TEXT("L_RigHasSilver"), true);
                        F.Break();
                    });
                });
                FK2Val AllRows = F.Call(Cls.Catalog, TEXT("GetAllCatalogSoulRows"));

                F.ForEach(AllRows, [&](const FK2Val&, const FK2Val& RowN) {
                    FK2Val bF, W, Cat, DrinkID, SkillID, bCur, bLust;
                    F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN),
                        FK2Arg::Out(bF,      TEXT("bFound")),
                        FK2Arg::Out(W,       TEXT("DrawWeight")),
                        FK2Arg::Out(Cat,     TEXT("Category")),
                        FK2Arg::Out(DrinkID, TEXT("TargetDrinkID")),
                        FK2Arg::Out(SkillID, TEXT("TargetSkillID")),
                        FK2Arg::Out(bCur,    TEXT("bIsCursed")),
                        FK2Arg::Out(bLust,   TEXT("bIsLust")),
                    });
                    F.Local(TEXT("bAdd"), F.Bool(false));

                    F.IfAnd({
                        [&] { return bF; },
                        [&] { return !bCur; },
                        [&] { return F.BoolOr(!bLust, bLustOk); },
                    }, [&] {
                        FK2Val bEnds02 = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EndsWith"),
                                                { K2Ops::NameToString(F, RowN), F.Str(TEXT("02")) });

                        // Cat 1: SinUnlock
                        F.If(Cat == 1, [&] {
                            FK2Val bUnl;
                            F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                            });
                            F.If(!bUnl, [&] { F.Set(TEXT("bAdd"), true); });
                        });

                        // Cat 2: SinRankUp (*02 representative)
                        F.IfAnd({ [&] { return Cat == 2; }, [&] { return bEnds02; } }, [&] {
                            FK2Val bUnl;
                            F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                            });
                            F.If(bUnl, [&] {
                                F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == 0, [&] {
                                    F.Set(TEXT("bAdd"), true);
                                }, [&] {
                                    F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PK),
                                            FK2Arg::Named(TEXT("SkillID"), SkillID),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < 3, [&] { F.Set(TEXT("bAdd"), true); F.Break(); });
                                    });
                                });
                            });
                        });

                        // Cat 3: DarekaRankUp
                        F.IfAnd({ [&] { return Cat == 3; }, [&] { return RowN == F.Name(TEXT("DA_Soul_Unique_Dareka01")); } }, [&] {
                            F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == 0, [&] {
                                F.Set(TEXT("bAdd"), true);
                            }, [&] {
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    F.ForRange(F.Int(1), F.Int(4), [&](const FK2Val& Sk) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PK),
                                            FK2Arg::Named(TEXT("SkillID"), Sk),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < 3, [&] { F.Set(TEXT("bAdd"), true); F.Break(); });
                                    });
                                    F.If(F.Var(TEXT("bAdd")), [&] { F.Break(); });
                                });
                            });
                        });

                        // Cat 4: CommonRateBoost (*05)
                        F.If(Cat == 4, [&] {
                            FK2Val bUnl;
                            F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                            });
                            F.If(bUnl, [&] {
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    FK2Val Rk;
                                    F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                        FK2Arg::Named(TEXT("PlayerKey"), PK),
                                        FK2Arg::Named(TEXT("SkillID"), SkillID),
                                        FK2Arg::Out(Rk, TEXT("Rank")),
                                    });
                                    F.If(Rk >= 3, [&] { F.Set(TEXT("bAdd"), true); F.Break(); });
                                });
                            });
                        });

                        // Cat 5: CommonNextRound
                        F.If(Cat == 5, [&] { F.Set(TEXT("bAdd"), true); });

                        auto CheckAnyUnowned = [&](bool bAllowEmptyKeys) {
                            F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == 0, [&] {
                                if (bAllowEmptyKeys) { F.Set(TEXT("bAdd"), true); }
                            }, [&] {
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    FK2Val Owned = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PK) });
                                    F.If(!F.ArrContains(Owned, RowN), [&] { F.Set(TEXT("bAdd"), true); F.Break(); });
                                });
                            });
                        };

                        // Cat 6: Virtues (always eligible if unowned)
                        F.If(Cat == 6, [&] { CheckAnyUnowned(true); });

                        // Cat 7: Silver -> Gold strict rig-wide progression (Silver after L1 -> CurLv>=2; Gold after L2 -> CurLv>=3 AND rig has Silver)
                        // Duplicates story souls ONLY for dwarves who participated in the completed round (fallback to all PlayerKeys if no participation flags)
                        F.If(Cat == 7, [&] {
                            FK2Val IsSilver = RowN == F.Name(TEXT("DA_Soul_Special_Silver01"));
                            FK2Val IsGold   = RowN == F.Name(TEXT("DA_Soul_Special_Gold01"));
                            auto CheckStoryUnowned = [&](bool bAllowEmpty) {
                                F.DeclareLocal(TEXT("L_PartKeys"), StrArr);
                                F.ArrClear(F.Var(TEXT("L_PartKeys")));
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    FK2Val bP;
                                    F.If(F.BoolAnd(F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerParticipatedRoundByKey")), PK, bP), bP), [&] {
                                        F.ArrAdd(F.Var(TEXT("L_PartKeys")), PK);
                                    });
                                });
                                F.If(F.ArrLen(F.Var(TEXT("L_PartKeys"))) == 0, [&] {
                                    F.Set(TEXT("L_PartKeys"), F.Var(TEXT("PlayerKeys")));
                                });
                                F.IfElse(F.ArrLen(F.Var(TEXT("L_PartKeys"))) == 0, [&] {
                                    if (bAllowEmpty) { F.Set(TEXT("bAdd"), true); }
                                }, [&] {
                                    F.ForEach(F.Var(TEXT("L_PartKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                        FK2Val Owned = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PK) });
                                        F.If(!F.ArrContains(Owned, RowN), [&] { F.Set(TEXT("bAdd"), true); F.Break(); });
                                    });
                                });
                            };
                            F.If(F.BoolAnd(IsSilver, CurLv >= 2), [&] { CheckStoryUnowned(true); });
                            F.If(F.BoolAnd(F.BoolAnd(IsGold, CurLv >= 3), F.Var(TEXT("L_RigHasSilver"))), [&] { CheckStoryUnowned(false); });
                        });
                    });

                    F.If(F.Var(TEXT("bAdd")), [&] {
                        F.ArrAdd(F.Var(TEXT("RowNames")), RowN);
                        F.ArrAdd(F.Var(TEXT("Weights")),  K2Ops::MaxInt(F, W, F.Int(1)));
                    });
                });
            });
        });
        F.End();
    }

    // 2. SpawnSoulAtSpot
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnSoulAtSpot"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"),         NameT),
            FK2ParamSpec::In(TEXT("Price"),           IntT),
            FK2ParamSpec::In(TEXT("SpotIndex"),       IntT),
            FK2ParamSpec::In(TEXT("bIsCursed"),       BoolT),
            FK2ParamSpec::In(TEXT("bIsSilverOrGold"), BoolT),
        }, &ActorT);
        FK2Val Loc = F.Call(Cls.Catalog, TEXT("GetSoulSpotLocation"), { FK2Arg::Named(TEXT("SpotIndex"), F.Param(TEXT("SpotIndex"))) });
        FK2Val Spawned = F.SpawnActor(Cls.SoulActor, MakeSpawnTransform(F, Loc), {
            FK2Arg::Named(TEXT("CollisionHandlingOverride"),
                          F.Enum(StaticEnum<ESpawnActorCollisionHandlingMethod>(),
                                 (int64)ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        });
        F.If(Spawned.IsValidObj(), [&] {
            FK2Val CachedHost;
            F.If(F.MapTryGet(F.Var(TEXT("CachedSpotActors")), F.Param(TEXT("SpotIndex")), CachedHost), [&] {
                F.ExtSet(Spawned, Cls.SoulActor, TEXT("HostMeshActor"), CachedHost);
            });
            F.CallOn(Spawned, Cls.SoulActor, TEXT("InitSoulActor"), {
                FK2Arg::Named(TEXT("InRowName"),       F.Param(TEXT("RowName"))),
                FK2Arg::Named(TEXT("InPrice"),         F.Param(TEXT("Price"))),
                FK2Arg::Named(TEXT("InSpotIndex"),     F.Param(TEXT("SpotIndex"))),
                FK2Arg::Named(TEXT("bInCursed"),       F.Param(TEXT("bIsCursed"))),
                FK2Arg::Named(TEXT("bInSilverOrGold"), F.Param(TEXT("bIsSilverOrGold"))),
            });
            F.BindDelegate(Spawned, Cls.SoulActor, TEXT("OnSoulUsed"), TEXT("HandleSoulActorUsed"));
            F.ArrAdd(F.Var(TEXT("SpawnedSoulActors")),   Spawned);
            F.ArrAdd(F.Var(TEXT("SpawnedSoulSpots")),    F.Param(TEXT("SpotIndex")));
            F.ArrAdd(F.Var(TEXT("SpawnedSoulRows")),     F.Param(TEXT("RowName")));
            F.ArrAdd(F.Var(TEXT("SpawnedSoulIsCursed")), F.Param(TEXT("bIsCursed")));
        });
        F.Return(Spawned);
        F.End();
    }

    // 3. SpawnOrQueueCursedSoul() -> AssignedSpot: int32 (-1 if queued)
    {
        RemoveExistingFunctionGraph(BP, TEXT("SpawnOrQueueCursedSoul"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnOrQueueCursedSoul"), Diag,
            { FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT) });
        F.Set(TEXT("AssignedSpot"), -1);
        F.ForRange(F.Int(0), F.Int(8), [&](const FK2Val& Sp) {
            F.If(!F.ArrContains(F.Var(TEXT("SpawnedSoulSpots")), Sp), [&] {
                F.SelfCall(TEXT("SpawnSoulAtSpot"), {
                    FK2Arg::Named(TEXT("RowName"),         F.Name(TEXT("DA_Soul_Unique_Ice01"))),
                    FK2Arg::Named(TEXT("Price"),           F.Int(10)),
                    FK2Arg::Named(TEXT("SpotIndex"),       Sp),
                    FK2Arg::Named(TEXT("bIsCursed"),       F.Bool(true)),
                    FK2Arg::Named(TEXT("bIsSilverOrGold"), F.Bool(false)),
                });
                F.Set(TEXT("AssignedSpot"), Sp);
                F.Break();
            });
        });
        F.If(F.Var(TEXT("AssignedSpot")) < 0, [&] {
            F.Set(TEXT("PendingCursedQueue"), F.Var(TEXT("PendingCursedQueue")) + 1);
        });
        F.End();
    }

    // 3b. SpawnSpecificSoulDev(RowName) -> AssignedSpot: int32 (v1.3.1 DEV /agr soul <type>)
    {
        RemoveExistingFunctionGraph(BP, TEXT("SpawnSpecificSoulDev"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnSpecificSoulDev"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"),       NameT),
            FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT),
        });
        F.Set(TEXT("AssignedSpot"), -1);
        FK2Val RowN = F.Param(TEXT("RowName"));
        FK2Val bF, Price, bCur, bSG;
        F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"),     RowN),
            FK2Arg::Out(bF,    TEXT("bFound")),
            FK2Arg::Out(Price, TEXT("Price")),
            FK2Arg::Out(bCur,  TEXT("bIsCursed")),
            FK2Arg::Out(bSG,   TEXT("bIsSilverOrGold")),
        });
        F.If(bF, [&] {
            F.ForRange(F.Int(0), F.Int(8), [&](const FK2Val& Sp) {
                F.If(!F.ArrContains(F.Var(TEXT("SpawnedSoulSpots")), Sp), [&] {
                    F.SelfCall(TEXT("SpawnSoulAtSpot"), {
                        FK2Arg::Named(TEXT("RowName"),         RowN),
                        FK2Arg::Named(TEXT("Price"),           Price),
                        FK2Arg::Named(TEXT("SpotIndex"),       Sp),
                        FK2Arg::Named(TEXT("bIsCursed"),       bCur),
                        FK2Arg::Named(TEXT("bIsSilverOrGold"), bSG),
                    });
                    F.Set(TEXT("AssignedSpot"), Sp);
                    F.Break();
                });
            });
        });
        F.End();
    }

    // 4. SpawnRabbitAtSpot(SpotIndex) -> AActor* (with vertical LineTrace snap)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnRabbitAtSpot"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &ActorT);
        F.If(F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("SpawnedRabbitActor")), AActor::StaticClass(), TEXT("DestroyActor"));
            F.Set(TEXT("SpawnedRabbitActor"), F.NullObj(AActor::StaticClass()));
        });
        FK2Val BaseLoc = F.Call(Cls.Catalog, TEXT("GetRabbitSpotLocation"), { FK2Arg::Named(TEXT("SpotIndex"), F.Param(TEXT("SpotIndex"))) });
        F.Local(TEXT("SpawnLoc"), BaseLoc);

        FK2Val StartLoc = K2Ops::MakeVector(F, BaseLoc.Field(TEXT("X")), BaseLoc.Field(TEXT("Y")), BaseLoc.Field(TEXT("Z")) + 40.0f);
        FK2Val EndLoc   = K2Ops::MakeVector(F, BaseLoc.Field(TEXT("X")), BaseLoc.Field(TEXT("Y")), BaseLoc.Field(TEXT("Z")) - 80.0f);
        FK2Val OutHit;
        FK2Val bHit = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("LineTraceSingle"), {
            FK2Arg::Named(TEXT("Start"), StartLoc),
            FK2Arg::Named(TEXT("End"), EndLoc),
            FK2Arg::Named(TEXT("TraceChannel"), F.Enum(StaticEnum<ETraceTypeQuery>(), (int64)TraceTypeQuery1)),
            FK2Arg::Named(TEXT("bTraceComplex"), F.Bool(false)),
            FK2Arg::Named(TEXT("ActorsToIgnore"), F.MakeArray(ActorT, {})),
            FK2Arg::Named(TEXT("DrawDebugType"), F.Enum(StaticEnum<EDrawDebugTrace::Type>(), (int64)EDrawDebugTrace::None)),
            FK2Arg::Out(OutHit, TEXT("OutHit")),
            FK2Arg::Named(TEXT("bIgnoreSelf"), F.Bool(true)),
        });
        F.If(bHit, [&] { F.Set(TEXT("SpawnLoc"), OutHit.Field(TEXT("Location"))); });

        FK2Val Spawned = F.SpawnActor(Cls.RabbitActor, MakeSpawnTransform(F, F.Var(TEXT("SpawnLoc"))), {
            FK2Arg::Named(TEXT("CollisionHandlingOverride"),
                          F.Enum(StaticEnum<ESpawnActorCollisionHandlingMethod>(),
                                 (int64)ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        });
        F.Set(TEXT("SpawnedRabbitActor"), Spawned);
        F.Set(TEXT("bRabbitCollectedThisIntermission"), false);
        F.If(Spawned.IsValidObj(), [&] {
            F.BindDelegate(Spawned, Cls.RabbitActor, TEXT("OnRabbitUsed"), TEXT("HandleRabbitUsed"));
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(true));
            });
        });
        F.Return(Spawned);
        F.End();
    }

    // 5. DespawnNonCursedSouls() & DespawnAllSoulsAndRabbit()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DespawnNonCursedSouls"), Diag);
        F.Local(TEXT("Idx"), F.ArrLen(F.Var(TEXT("SpawnedSoulActors"))) - 1);
        F.While([&] { return F.Var(TEXT("Idx")) >= 0; }, [&] {
            F.If(!F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("Idx"))), [&] {
                FK2Val A = F.ArrGet(F.Var(TEXT("SpawnedSoulActors")), F.Var(TEXT("Idx")));
                F.If(A.IsValidObj(), [&] { F.CallOn(A, AActor::StaticClass(), TEXT("DestroyActor")); });
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulActors")),   F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulSpots")),    F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulRows")),     F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("Idx")));
            });
            F.Set(TEXT("Idx"), F.Var(TEXT("Idx")) - 1);
        });
        EmitDespawnRabbit(F);
        F.End();
    }
    {
        RemoveExistingFunctionGraph(BP, TEXT("DespawnAllSoulsAndRabbit"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DespawnAllSoulsAndRabbit"), Diag);
        F.ForEach(F.Var(TEXT("SpawnedSoulActors")), [&](const FK2Val&, const FK2Val& A) {
            F.If(A.IsValidObj(), [&] { F.CallOn(A, AActor::StaticClass(), TEXT("DestroyActor")); });
        });
        F.ArrClear(F.Var(TEXT("SpawnedSoulActors")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulSpots")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulRows")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulIsCursed")));
        F.Set(TEXT("PendingCursedQueue"), 0);
        EmitDespawnRabbit(F);
        F.End();
    }

    // 6. OnIntermissionStarted() -> spawns 3 unique souls + 30% Rabbit (preserves existing Cursed Souls!)
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnIntermissionStarted"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnIntermissionStarted"), Diag);
        F.SelfCall(TEXT("DespawnNonCursedSouls"));
        F.Set(TEXT("LastIntermissionSpawnCount"), 0);

        F.DeclareLocal(TEXT("PoolRows"), NameArr);
        F.DeclareLocal(TEXT("PoolW"),    IntArr);
        FK2Val OutRows, OutW;
        F.SelfCall(TEXT("BuildEligibleIntermissionPool"), {
            FK2Arg::Out(OutRows, TEXT("RowNames")),
            FK2Arg::Out(OutW,    TEXT("Weights")),
        });
        F.Set(TEXT("PoolRows"), OutRows);
        F.Set(TEXT("PoolW"),    OutW);

        F.DeclareLocal(TEXT("FreeSpots"), IntArr);
        F.ForRange(F.Int(0), F.Int(8), [&](const FK2Val& Sp) {
            F.If(!F.ArrContains(F.Var(TEXT("SpawnedSoulSpots")), Sp), [&] {
                F.ArrAdd(F.Var(TEXT("FreeSpots")), Sp);
            });
        });

        F.DeclareLocal(TEXT("PickIdx"),         IntT);
        F.DeclareLocal(TEXT("CachedSpArrIdx"),  IntT);
        F.DeclareLocal(TEXT("CachedFreeSpot"),  IntT);
        F.DeclareLocal(TEXT("CachedChosenRow"), NameT);
        // Honor bGuaranteedWhenAvailable for Silver (after L1) -> Gold (after L2 & Silver owned) in slot 0
        F.ForRange(F.Int(0), F.Int(3), [&](const FK2Val& Iter) {
            F.IfAnd({
                [&] { return F.ArrLen(F.Var(TEXT("PoolRows"))) > 0; },
                [&] { return F.ArrLen(F.Var(TEXT("FreeSpots"))) > 0; },
            }, [&] {
                FK2Val MaxSpIdx = K2Ops::MaxInt(F, F.ArrLen(F.Var(TEXT("FreeSpots"))) - 1, F.Int(0));
                F.Set(TEXT("CachedSpArrIdx"), K2Ops::RandomIntInRange(F, F.Int(0), MaxSpIdx));
                F.Set(TEXT("CachedFreeSpot"), F.ArrGet(F.Var(TEXT("FreeSpots")), F.Var(TEXT("CachedSpArrIdx"))));
                F.ArrRemoveAt(F.Var(TEXT("FreeSpots")), F.Var(TEXT("CachedSpArrIdx")));

                F.Set(TEXT("PickIdx"), -1);
                // Reserve guaranteed slots in priority order: Lust01 (after Overkill) > Silver01 > Gold01
                F.If(Iter <= 2, [&] {
                    FK2Val LustIdx = F.ArrFind(F.Var(TEXT("PoolRows")), F.Name(TEXT("DA_Soul_Unique_Lust01")));
                    F.IfElse(LustIdx >= 0, [&] {
                        F.Set(TEXT("PickIdx"), LustIdx);
                    }, [&] {
                        FK2Val SilIdx = F.ArrFind(F.Var(TEXT("PoolRows")), F.Name(TEXT("DA_Soul_Special_Silver01")));
                        F.IfElse(SilIdx >= 0, [&] {
                            F.Set(TEXT("PickIdx"), SilIdx);
                        }, [&] {
                            FK2Val GldIdx = F.ArrFind(F.Var(TEXT("PoolRows")), F.Name(TEXT("DA_Soul_Special_Gold01")));
                            F.If(GldIdx >= 0, [&] { F.Set(TEXT("PickIdx"), GldIdx); });
                        });
                    });
                });
                F.If(F.Var(TEXT("PickIdx")) < 0, [&] {
                    K2Ops::EmitWeightedPickInt(F, F.Var(TEXT("PoolW")), TEXT("PickIdx"), TEXT("SoulPick"));
                });
                F.If(F.Var(TEXT("PickIdx")) >= 0, [&] {
                    F.Set(TEXT("CachedChosenRow"), F.ArrGet(F.Var(TEXT("PoolRows")), F.Var(TEXT("PickIdx"))));
                    FK2Val Price, bSG;
                    F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                        FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("CachedChosenRow"))),
                        FK2Arg::Out(Price, TEXT("Price")),
                        FK2Arg::Out(bSG,   TEXT("bIsSilverOrGold")),
                    });
                    F.SelfCall(TEXT("SpawnSoulAtSpot"), {
                        FK2Arg::Named(TEXT("RowName"),         F.Var(TEXT("CachedChosenRow"))),
                        FK2Arg::Named(TEXT("Price"),           Price),
                        FK2Arg::Named(TEXT("SpotIndex"),       F.Var(TEXT("CachedFreeSpot"))),
                        FK2Arg::Named(TEXT("bIsCursed"),       F.Bool(false)),
                        FK2Arg::Named(TEXT("bIsSilverOrGold"), bSG),
                    });
                    F.ArrRemoveAt(F.Var(TEXT("PoolRows")), F.Var(TEXT("PickIdx")));
                    F.ArrRemoveAt(F.Var(TEXT("PoolW")),    F.Var(TEXT("PickIdx")));
                    F.Set(TEXT("LastIntermissionSpawnCount"), F.Var(TEXT("LastIntermissionSpawnCount")) + 1);
                });
            });
        });

        F.If(F.Var(TEXT("LastIntermissionSpawnCount")) > 0, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                F.ForEach(F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& BrRaw) {
                    F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                        if (Cls.Bridge->FindFunctionByName(TEXT("Client_NotifySoulsEjected"))) {
                            F.CallOn(Br, Cls.Bridge, TEXT("Client_NotifySoulsEjected"), {
                                FK2Arg::Named(TEXT("SoulCount"), F.Var(TEXT("LastIntermissionSpawnCount"))),
                            });
                        }
                    });
                });
            });
        });

        // 30% chance to spawn Rabbit on one of the 5 spots
        F.If(K2Ops::RandomFloatInRange(F, F.Float(0.0f), F.Float(1.0f)) < 0.30f, [&] {
            F.SelfCall(TEXT("SpawnRabbitAtSpot"), { FK2Arg::Named(TEXT("SpotIndex"), K2Ops::RandomIntInRange(F, F.Int(0), F.Int(4))) });
        });
        F.End();
    }

    // 7. OnNewRoundStarting()
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnNewRoundStarting"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnNewRoundStarting"), Diag);
        F.SelfCall(TEXT("DespawnAllSoulsAndRabbit"));
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));

        F.ForEach(F.MapKeys(F.Var(TEXT("PendingNextRoundByKey"))), [&](const FK2Val&, const FK2Val& PK) {
            FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), PK, F.Str(TEXT("")));
            F.MapAdd(F.Var(TEXT("ActiveRoundBuffsByKey")), PK, Csv);
        });
        F.MapClear(F.Var(TEXT("PendingNextRoundByKey")));

        F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
            FK2Val BoostArr = F.ExtGet(Deck, Cls.Deck, TEXT("BoostedSpecialDrinkIDs"));
            F.ArrClear(BoostArr);
            F.ForEach(F.MapKeys(F.Var(TEXT("ActiveRoundBuffsByKey"))), [&](const FK2Val&, const FK2Val& PK) {
                FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("ActiveRoundBuffsByKey")), PK, F.Str(TEXT("")));
                F.ForEach(F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), Csv) }), [&](const FK2Val&, const FK2Val& RN) {
                    FK2Val Cat, DrinkID;
                    F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Out(Cat,     TEXT("Category")),
                        FK2Arg::Out(DrinkID, TEXT("TargetDrinkID")),
                    });
                    F.IfAnd({ [&] { return Cat == 4; }, [&] { return DrinkID > 0; } }, [&] {
                        F.ArrAddUnique(BoostArr, DrinkID);
                    });
                });
            });
        });

        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ForEach(F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal"))) {
                        F.CallOn(Br, Cls.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                    }
                });
            });
            F.ForEach(F.MapKeys(F.ExtGet(GM, Cls.GM, TEXT("PlayerLiverXPByKey"))), [&](const FK2Val&, const FK2Val& PK) {
                F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                    FK2Arg::Named(TEXT("PlayerKey"),  PK),
                    FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())),
                });
            });
        });
        F.End();
    }

    // 8. OnRoundEndedCleanup()
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnRoundEndedCleanup"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnRoundEndedCleanup"), Diag);
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));
        F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
            F.ArrClear(F.ExtGet(Deck, Cls.Deck, TEXT("BoostedSpecialDrinkIDs")));
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ForEach(F.MapKeys(F.ExtGet(GM, Cls.GM, TEXT("PlayerLiverXPByKey"))), [&](const FK2Val&, const FK2Val& PK) {
                F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                    FK2Arg::Named(TEXT("PlayerKey"),  PK),
                    FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())),
                });
            });
        });
        F.End();
    }

    // 9. ResetForNewRun()
    {
        RemoveExistingFunctionGraph(BP, TEXT("ResetForNewRun"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResetForNewRun"), Diag);
        F.SelfCall(TEXT("DespawnAllSoulsAndRabbit"));
        F.MapClear(F.Var(TEXT("ActiveSoulsByKey")));
        F.MapClear(F.Var(TEXT("PendingNextRoundByKey")));
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));
        F.MapClear(F.Var(TEXT("CursedTierByKey")));
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ForEach(F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepActiveSoulRowsCsv"),  F.Str(TEXT("")));
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepPendingSoulRowsCsv"), F.Str(TEXT("")));
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepActiveBuffRowsCsv"),  F.Str(TEXT("")));
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepCardRanksCsv"),       F.Str(TEXT("")));
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepUnlockedDrinkIDsCsv"), F.Str(TEXT("10,20")));
                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal"))) {
                        F.CallOn(Br, Cls.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                    }
                });
            });
        });
        F.End();
    }

    // 9b. InspectSoulSpot(PlayerKey, RequesterPS, SpotIndex)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("InspectSoulSpot"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),   StrT),
            FK2ParamSpec::In(TEXT("RequesterPS"), FK2Emitter::PinObject(APlayerState::StaticClass())),
            FK2ParamSpec::In(TEXT("SpotIndex"),   IntT),
        });
        F.Local(TEXT("FoundIdx"), F.Int(-1));
        F.ForEach(F.Var(TEXT("SpawnedSoulSpots")), [&](const FK2Val& Idx, const FK2Val& Sp) {
            F.If(Sp == F.Param(TEXT("SpotIndex")), [&] { F.Set(TEXT("FoundIdx"), Idx); F.Break(); });
        });
        F.IfAnd({
            [&] { return F.Var(TEXT("FoundIdx")) >= 0; },
            [&] { return F.Param(TEXT("RequesterPS")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val PKey = F.Param(TEXT("PlayerKey"));
                FK2Val bPaidOrDev = F.BoolOr(
                    F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")), PKey, F.Bool(false)),
                    F.ExtGet(GM, Cls.GM, TEXT("bDevModeEnabled")));
                F.If(bPaidOrDev, [&] {
                    F.Local(TEXT("EffRow"),   F.ArrGet(F.Var(TEXT("SpawnedSoulRows")), F.Var(TEXT("FoundIdx"))));
                    F.Local(TEXT("bAllowed"), F.Bool(true));
                    F.If(F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx"))), [&] {
                        FK2Val Tier = F.MapGetOrDefault(F.Var(TEXT("CursedTierByKey")), PKey, F.Int(0));
                        F.IfElse(Tier >= 3, [&] {
                            F.Set(TEXT("bAllowed"), false);
                        }, [&] {
                            F.Set(TEXT("EffRow"), F.Call(Cls.Catalog, TEXT("GetCursedRowNameForTier"),
                                                         { FK2Arg::Named(TEXT("TierIndex"), Tier) }));
                        });
                    });
                    F.If(F.Var(TEXT("bAllowed")), [&] {
                        FK2Val bSpecOk, Price, Cat;
                        F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                            FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("EffRow"))),
                            FK2Arg::Out(bSpecOk, TEXT("bFound")),
                            FK2Arg::Out(Price,   TEXT("Price")),
                            FK2Arg::Out(Cat,     TEXT("Category")),
                        });
                        F.If(bSpecOk, [&] {
                            FK2Val CurCoins, XP, Cap;
                            F.CallOn(GM, Cls.GM, TEXT("GetPlayerCoins"), {
                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                FK2Arg::Out(CurCoins, TEXT("Coins")),
                            });
                            F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                FK2Arg::Out(XP, TEXT("TotalXP")),
                            });
                            F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                                FK2Arg::Named(TEXT("TotalXP"), XP),
                                FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                                FK2Arg::Out(Cap, TEXT("SoulCapacity")),
                            });
                            FK2Val ActArr = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PKey) });
                            FK2Val SlotRows;
                            F.SelfCall(TEXT("GetPlayerSlottedSoulRows"), {
                                FK2Arg::Named(TEXT("PlayerKey"), PKey),
                                FK2Arg::Out(SlotRows, TEXT("SlottedRows")),
                            });
                            F.Local(TEXT("bNeedRep"), F.Bool(false));
                            F.IfAnd({
                                [&] { return F.BoolOr(Cat == 6, Cat == 8); },
                                [&] { return !F.ArrContains(ActArr, F.Var(TEXT("EffRow"))); },
                                [&] { return F.ArrLen(SlotRows) >= Cap; },
                            }, [&] {
                                F.Set(TEXT("bNeedRep"), true);
                            });
                            FK2Val BrRaw;
                            F.If(F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")), F.Param(TEXT("RequesterPS")), BrRaw), [&] {
                                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_OpenSoulReplaceModal"))) {
                                        F.CallOn(Br, Cls.Bridge, TEXT("Client_OpenSoulReplaceModal"), {
                                            FK2Arg::Named(TEXT("SpotIndex"),       F.Param(TEXT("SpotIndex"))),
                                            FK2Arg::Named(TEXT("IncomingSoulRow"), F.Var(TEXT("EffRow"))),
                                            FK2Arg::Named(TEXT("IncomingPrice"),   Price),
                                            FK2Arg::Named(TEXT("PlayerCoins"),     CurCoins),
                                            FK2Arg::Named(TEXT("bNeedsReplace"),   F.Var(TEXT("bNeedRep"))),
                                            FK2Arg::Named(TEXT("CurrentSoulRows"), SlotRows),
                                        });
                                    }
                                });
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 9c. SyncPlayerBridgeSoulCSVs(PlayerKey)
    {
        RemoveExistingFunctionGraph(BP, TEXT("SyncPlayerBridgeSoulCSVs"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncPlayerBridgeSoulCSVs"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val PKey    = F.Param(TEXT("PlayerKey"));
            FK2Val ActCsv  = F.MapGetOrDefault(F.Var(TEXT("ActiveSoulsByKey")),      PKey, F.Str(TEXT("")));
            FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), PKey, F.Str(TEXT("")));
            FK2Val BuffCsv = F.MapGetOrDefault(F.Var(TEXT("ActiveRoundBuffsByKey")), PKey, F.Str(TEXT("")));

            F.Local(TEXT("RanksCsv"), F.Str(TEXT("")));
            F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& Sk) {
                FK2Val Rk;
                F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                    FK2Arg::Named(TEXT("PlayerKey"), PKey),
                    FK2Arg::Named(TEXT("SkillID"),   Sk),
                    FK2Arg::Out(Rk, TEXT("Rank")),
                });
                FK2Val Tok = F.Str(TEXT("R")) + K2Ops::IntToString(F, Rk + 1);
                F.Set(TEXT("RanksCsv"), K2Ops::SelectString(F, Sk == 1, Tok, F.Var(TEXT("RanksCsv")) + TEXT(",") + Tok));
            });

            F.Local(TEXT("UnlockedCsv"), F.Str(TEXT("10,20")));
            FK2Val DeckObj = F.ExtGet(GM, Cls.GM, TEXT("DeckAndRules"));
            F.If(DeckObj.IsValidObj(), [&] {
                FK2Val UArr = F.ExtGet(DeckObj, Cls.Deck, TEXT("UnlockedDrinkIDs"));
                F.If(F.ArrLen(UArr) > 0, [&] {
                    F.Set(TEXT("UnlockedCsv"), F.Str(TEXT("")));
                    F.ForEach(UArr, [&](const FK2Val& Idx, const FK2Val& DID) {
                        FK2Val Tok = K2Ops::IntToString(F, DID);
                        F.Set(TEXT("UnlockedCsv"), K2Ops::SelectString(F, Idx == 0, Tok, F.Var(TEXT("UnlockedCsv")) + TEXT(",") + Tok));
                    });
                });
            });

            F.ForEach(F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    F.ExtSet(Br, Cls.Bridge, TEXT("RepUnlockedDrinkIDsCsv"), F.Var(TEXT("UnlockedCsv")));
                    F.Local(TEXT("BrKey"), F.ExtGet(Br, Cls.Bridge, TEXT("RegisteredPlayerKey")));
                    F.If(K2Ops::StringLength(F, F.Var(TEXT("BrKey"))) == 0, [&] {
                        FK2Val ResK;
                        F.CallOn(GM, Cls.GM, TEXT("ResolvePlayerKeyForPS"), {
                            FK2Arg::Named(TEXT("TargetPS"), F.ExtGet(Br, Cls.Bridge, TEXT("OwnerPlayerState"))),
                            FK2Arg::Out(ResK, TEXT("PlayerKey")),
                        });
                        F.If(K2Ops::StringLength(F, ResK) > 0, [&] {
                            F.Set(TEXT("BrKey"), ResK);
                            F.ExtSet(Br, Cls.Bridge, TEXT("RegisteredPlayerKey"), ResK);
                        });
                    });
                    F.If(F.BoolAnd(K2Ops::StringLength(F, PKey) > 0, F.Var(TEXT("BrKey")) == PKey), [&] {
                        F.ExtSet(Br, Cls.Bridge, TEXT("RepActiveSoulRowsCsv"),  ActCsv);
                        F.ExtSet(Br, Cls.Bridge, TEXT("RepPendingSoulRowsCsv"), PendCsv);
                        F.ExtSet(Br, Cls.Bridge, TEXT("RepActiveBuffRowsCsv"),  BuffCsv);
                        F.ExtSet(Br, Cls.Bridge, TEXT("RepCardRanksCsv"),       F.Var(TEXT("RanksCsv")));
                    });
                });
            });
        });
        F.End();
    }

    // 10. EventGraph: HandleSoulActorUsed & HandleRabbitUsed
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleSoulActorUsed"), Diag, {
            FK2ParamSpec::In(TEXT("SoulActor"), ActorT),
            FK2ParamSpec::In(TEXT("UserChar"),  CharT),
        });
        Ev.IfAnd({
            [&] { return Ev.Param(TEXT("SoulActor")).IsValidObj(); },
            [&] { return Ev.Param(TEXT("UserChar")).IsValidObj(); },
        }, [&] {
            Ev.TryCast(Ev.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                Ev.TryCast(Ev.Param(TEXT("SoulActor")), Cls.SoulActor, [&](const FK2Val& SA) {
                    FK2Val PKey;
                    Ev.CallOn(GM, Cls.GM, TEXT("ResolvePlayerKeyForChar"), {
                        FK2Arg::Named(TEXT("TargetChar"), Ev.Param(TEXT("UserChar"))),
                        FK2Arg::Out(PKey, TEXT("PlayerKey")),
                    });
                    Ev.SelfCall(TEXT("InspectSoulSpot"), {
                        FK2Arg::Named(TEXT("PlayerKey"),   PKey),
                        FK2Arg::Named(TEXT("RequesterPS"), Ev.ExtGet(Ev.Param(TEXT("UserChar")), APawn::StaticClass(), TEXT("PlayerState"))),
                        FK2Arg::Named(TEXT("SpotIndex"),   Ev.ExtGet(SA, Cls.SoulActor, TEXT("SpotIndex"))),
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleRabbitUsed"), Diag, {
            FK2ParamSpec::In(TEXT("RabbitActor"), ActorT),
            FK2ParamSpec::In(TEXT("UserChar"),    CharT),
        });
        Ev.If(Ev.Param(TEXT("UserChar")).IsValidObj(), [&] {
            Ev.TryCast(Ev.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val PKey;
                Ev.CallOn(GM, Cls.GM, TEXT("ResolvePlayerKeyForChar"), {
                    FK2Arg::Named(TEXT("TargetChar"), Ev.Param(TEXT("UserChar"))),
                    FK2Arg::Out(PKey, TEXT("PlayerKey")),
                });
                Ev.SelfCall(TEXT("TryCollectRabbit"), {
                    FK2Arg::Named(TEXT("PlayerKey"),     PKey),
                    FK2Arg::Named(TEXT("RequesterChar"), Ev.Param(TEXT("UserChar"))),
                });
            });
        });
        Ev.End();
    }
}

} // namespace DGRK2
