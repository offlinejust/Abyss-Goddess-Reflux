#include "DGRK2SoulManager.h"

#include "K2Builder.h"

#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetMathLibrary.h"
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
        FK2Val ZeroRot = F.MakeStruct(TBaseStructure<FRotator>::Get(), {
            { TEXT("Pitch"), F.Float(0.0f) }, { TEXT("Yaw"), F.Float(0.0f) }, { TEXT("Roll"), F.Float(0.0f) }
        });
        FK2Val OneScale = F.MakeStruct(TBaseStructure<FVector>::Get(), {
            { TEXT("X"), F.Float(1.0f) }, { TEXT("Y"), F.Float(1.0f) }, { TEXT("Z"), F.Float(1.0f) }
        });
        return F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), { Loc, ZeroRot, OneScale });
    };

    // -------------------------------------------------------------------------
    // 1. BuildEligibleIntermissionPool() -> (RowNames: TArray<FName>, Weights: TArray<int32>)
    // -------------------------------------------------------------------------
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
                    F.DeclareLocal(TEXT("bAdd"), BoolT);
                    F.Set(TEXT("bAdd"), F.Bool(false));

                    F.IfAnd({
                        [&] { return bF; },
                        [&] { return !bCur; },
                        [&] { return F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { !bLust, bLustOk }); },
                    }, [&] {
                        FK2Val RowStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), { RowN });
                        FK2Val bEnds02 = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EndsWith"), { RowStr, F.Str(TEXT("02")) });

                        // Cat 1: SinUnlock -> only if DrinkID not yet unlocked globally
                        F.If(Cat == F.Int(1), [&] {
                            FK2Val bUnl;
                            F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                            });
                            F.If(!bUnl, [&] { F.Set(TEXT("bAdd"), F.Bool(true)); });
                        });

                        // Cat 2: SinRankUp -> representative *02 row only, drink unlocked, >=1 player < R4 (or 0 players)
                        F.IfAnd({ [&] { return Cat == F.Int(2); }, [&] { return bEnds02; } }, [&] {
                            FK2Val bUnl;
                            F.CallOn(Deck, Cls.Deck, TEXT("IsDrinkUnlocked"), {
                                FK2Arg::Named(TEXT("DrinkID"), DrinkID),
                                FK2Arg::Out(bUnl, TEXT("bUnlocked")),
                            });
                            F.If(bUnl, [&] {
                                F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == F.Int(0), [&] {
                                    F.Set(TEXT("bAdd"), F.Bool(true));
                                }, [&] {
                                    F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PK),
                                            FK2Arg::Named(TEXT("SkillID"), SkillID),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < F.Int(3), [&] {
                                            F.Set(TEXT("bAdd"), F.Bool(true));
                                            F.Break();
                                        });
                                    });
                                });
                            });
                        });

                        // Cat 3: DarekaRankUp -> representative Dareka01 only, >=1 player has basic skill 1..3 < R4
                        F.IfAnd({ [&] { return Cat == F.Int(3); }, [&] { return RowN == F.Name(TEXT("DA_Soul_Unique_Dareka01")); } }, [&] {
                            F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == F.Int(0), [&] {
                                F.Set(TEXT("bAdd"), F.Bool(true));
                            }, [&] {
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    F.ForRange(F.Int(1), F.Int(4), [&](const FK2Val& Sk) {
                                        FK2Val Rk;
                                        F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                                            FK2Arg::Named(TEXT("PlayerKey"), PK),
                                            FK2Arg::Named(TEXT("SkillID"), Sk),
                                            FK2Arg::Out(Rk, TEXT("Rank")),
                                        });
                                        F.If(Rk < F.Int(3), [&] {
                                            F.Set(TEXT("bAdd"), F.Bool(true));
                                            F.Break();
                                        });
                                    });
                                    F.If(F.Var(TEXT("bAdd")), [&] { F.Break(); });
                                });
                            });
                        });

                        // Cat 4: CommonRateBoost (*05) -> drink unlocked AND >=1 player reached R4 (rank >= 3)
                        F.If(Cat == F.Int(4), [&] {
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
                                    F.If(Rk >= F.Int(3), [&] {
                                        F.Set(TEXT("bAdd"), F.Bool(true));
                                        F.Break();
                                    });
                                });
                            });
                        });

                        // Cat 5: CommonNextRound -> always eligible
                        F.If(Cat == F.Int(5), [&] { F.Set(TEXT("bAdd"), F.Bool(true)); });

                        // Cat 6 & 7: Virtues + Silver/Gold -> story locks lifted, eligible if >=1 player doesn't own it yet
                        F.IfOr({ [&] { return Cat == F.Int(6); }, [&] { return Cat == F.Int(7); } }, [&] {
                            F.IfElse(F.ArrLen(F.Var(TEXT("PlayerKeys"))) == F.Int(0), [&] {
                                F.Set(TEXT("bAdd"), F.Bool(true));
                            }, [&] {
                                F.ForEach(F.Var(TEXT("PlayerKeys")), [&](const FK2Val&, const FK2Val& PK) {
                                    FK2Val Owned = F.SelfCall(TEXT("GetPlayerActiveSoulRows"), { FK2Arg::Named(TEXT("PlayerKey"), PK) });
                                    F.If(!F.ArrContains(Owned, RowN), [&] {
                                        F.Set(TEXT("bAdd"), F.Bool(true));
                                        F.Break();
                                    });
                                });
                            });
                        });
                    });

                    F.If(F.Var(TEXT("bAdd")), [&] {
                        F.ArrAdd(F.Var(TEXT("RowNames")), RowN);
                        F.ArrAdd(F.Var(TEXT("Weights")),  F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { W, F.Int(1) }));
                    });
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 2. SpawnSoulAtSpot(RowName, Price, SpotIndex, bIsCursed, bIsSilverOrGold) -> AActor*
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnSoulAtSpot"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"),         NameT),
            FK2ParamSpec::In(TEXT("Price"),           IntT),
            FK2ParamSpec::In(TEXT("SpotIndex"),       IntT),
            FK2ParamSpec::In(TEXT("bIsCursed"),       BoolT),
            FK2ParamSpec::In(TEXT("bIsSilverOrGold"), BoolT),
        }, &ActorT);
        FK2Val Loc = F.Call(Cls.Catalog, TEXT("GetSoulSpotLocation"), { FK2Arg::Named(TEXT("SpotIndex"), F.Param(TEXT("SpotIndex"))) });
        FK2Val Tx  = MakeSpawnTransform(F, Loc);
        FK2Val Spawned = F.SpawnActor(Cls.SoulActor, Tx, {
            FK2Arg::Named(TEXT("CollisionHandlingOverride"),
                          F.Enum(StaticEnum<ESpawnActorCollisionHandlingMethod>(),
                                 (int64)ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        });
        F.If(Spawned.IsValidObj(), [&] {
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

    // -------------------------------------------------------------------------
    // 3. SpawnOrQueueCursedSoul() -> AssignedSpot: int32 (-1 if queued)
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("SpawnOrQueueCursedSoul"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnOrQueueCursedSoul"), Diag,
            { FK2ParamSpec::Out(TEXT("AssignedSpot"), IntT) });
        F.Set(TEXT("AssignedSpot"), F.Int(-1));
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
        F.If(F.Var(TEXT("AssignedSpot")) < F.Int(0), [&] {
            F.Set(TEXT("PendingCursedQueue"), F.Var(TEXT("PendingCursedQueue")) + F.Int(1));
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 4. SpawnRabbitAtSpot(SpotIndex: int32) -> AActor* (with vertical LineTrace snap)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnRabbitAtSpot"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &ActorT);
        F.If(F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("SpawnedRabbitActor")), AActor::StaticClass(), TEXT("DestroyActor"));
            F.Set(TEXT("SpawnedRabbitActor"), F.NullObj(AActor::StaticClass()));
        });
        F.DeclareLocal(TEXT("SpawnLoc"), VecT);
        FK2Val BaseLoc = F.Call(Cls.Catalog, TEXT("GetRabbitSpotLocation"), { FK2Arg::Named(TEXT("SpotIndex"), F.Param(TEXT("SpotIndex"))) });
        F.Set(TEXT("SpawnLoc"), BaseLoc);

        // Vertical LineTrace downward to snap onto Abyss Bar surface if geometry exists
        FK2Val StartLoc = F.MakeStruct(TBaseStructure<FVector>::Get(), {
            { TEXT("X"), BaseLoc.Field(TEXT("X")) },
            { TEXT("Y"), BaseLoc.Field(TEXT("Y")) },
            { TEXT("Z"), BaseLoc.Field(TEXT("Z")) + F.Float(40.0f) },
        });
        FK2Val EndLoc = F.MakeStruct(TBaseStructure<FVector>::Get(), {
            { TEXT("X"), BaseLoc.Field(TEXT("X")) },
            { TEXT("Y"), BaseLoc.Field(TEXT("Y")) },
            { TEXT("Z"), BaseLoc.Field(TEXT("Z")) - F.Float(80.0f) },
        });
        FK2Val EmptyIgnore = F.MakeArray(ActorT, {});
        FK2Val OutHit;
        FK2Val bHit = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("LineTraceSingle"), {
            FK2Arg::Named(TEXT("Start"), StartLoc),
            FK2Arg::Named(TEXT("End"), EndLoc),
            FK2Arg::Named(TEXT("TraceChannel"), F.Enum(StaticEnum<ETraceTypeQuery>(), (int64)TraceTypeQuery1)),
            FK2Arg::Named(TEXT("bTraceComplex"), F.Bool(false)),
            FK2Arg::Named(TEXT("ActorsToIgnore"), EmptyIgnore),
            FK2Arg::Named(TEXT("DrawDebugType"), F.Enum(StaticEnum<EDrawDebugTrace::Type>(), (int64)EDrawDebugTrace::None)),
            FK2Arg::Out(OutHit, TEXT("OutHit")),
            FK2Arg::Named(TEXT("bIgnoreSelf"), F.Bool(true)),
        });
        F.If(bHit, [&] {
            F.Set(TEXT("SpawnLoc"), OutHit.Field(TEXT("Location")));
        });

        FK2Val Tx = MakeSpawnTransform(F, F.Var(TEXT("SpawnLoc")));
        FK2Val Spawned = F.SpawnActor(Cls.RabbitActor, Tx, {
            FK2Arg::Named(TEXT("CollisionHandlingOverride"),
                          F.Enum(StaticEnum<ESpawnActorCollisionHandlingMethod>(),
                                 (int64)ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        });
        F.Set(TEXT("SpawnedRabbitActor"), Spawned);
        F.Set(TEXT("bRabbitCollectedThisIntermission"), F.Bool(false));
        F.If(Spawned.IsValidObj(), [&] {
            F.BindDelegate(Spawned, Cls.RabbitActor, TEXT("OnRabbitUsed"), TEXT("HandleRabbitUsed"));
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(true));
            });
        });
        F.Return(Spawned);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 5. DespawnNonCursedSouls() & DespawnAllSoulsAndRabbit()
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DespawnNonCursedSouls"), Diag);
        F.DeclareLocal(TEXT("Idx"), IntT);
        F.Set(TEXT("Idx"), F.ArrLen(F.Var(TEXT("SpawnedSoulActors"))) - F.Int(1));
        F.While([&] { return F.Var(TEXT("Idx")) >= F.Int(0); }, [&] {
            FK2Val bCur = F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("Idx")));
            F.If(!bCur, [&] {
                FK2Val A = F.ArrGet(F.Var(TEXT("SpawnedSoulActors")), F.Var(TEXT("Idx")));
                F.If(A.IsValidObj(), [&] { F.CallOn(A, AActor::StaticClass(), TEXT("DestroyActor")); });
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulActors")),   F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulSpots")),    F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulRows")),     F.Var(TEXT("Idx")));
                F.ArrRemoveAt(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("Idx")));
            });
            F.Set(TEXT("Idx"), F.Var(TEXT("Idx")) - F.Int(1));
        });
        F.If(F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("SpawnedRabbitActor")), AActor::StaticClass(), TEXT("DestroyActor"));
            F.Set(TEXT("SpawnedRabbitActor"), F.NullObj(AActor::StaticClass()));
        });
        F.Set(TEXT("bRabbitCollectedThisIntermission"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(false));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("DespawnAllSoulsAndRabbit"), Diag);
        F.ForEach(F.Var(TEXT("SpawnedSoulActors")), [&](const FK2Val&, const FK2Val& A) {
            F.If(A.IsValidObj(), [&] { F.CallOn(A, AActor::StaticClass(), TEXT("DestroyActor")); });
        });
        F.ArrClear(F.Var(TEXT("SpawnedSoulActors")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulSpots")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulRows")));
        F.ArrClear(F.Var(TEXT("SpawnedSoulIsCursed")));
        F.Set(TEXT("PendingCursedQueue"), F.Int(0));
        F.If(F.Var(TEXT("SpawnedRabbitActor")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("SpawnedRabbitActor")), AActor::StaticClass(), TEXT("DestroyActor"));
            F.Set(TEXT("SpawnedRabbitActor"), F.NullObj(AActor::StaticClass()));
        });
        F.Set(TEXT("bRabbitCollectedThisIntermission"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            F.ExtSet(GM, Cls.GM, TEXT("bRabbitSpawned"), F.Bool(false));
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 6. OnIntermissionStarted() -> spawns 3 unique souls + 30% Rabbit (preserves existing Cursed Souls!)
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnIntermissionStarted"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnIntermissionStarted"), Diag);
        F.SelfCall(TEXT("DespawnNonCursedSouls"));
        F.Set(TEXT("LastIntermissionSpawnCount"), F.Int(0));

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

        F.ForRange(F.Int(0), F.Int(3), [&](const FK2Val&) {
            F.IfAnd({
                [&] { return F.ArrLen(F.Var(TEXT("PoolRows"))) > F.Int(0); },
                [&] { return F.ArrLen(F.Var(TEXT("FreeSpots"))) > F.Int(0); },
            }, [&] {
                FK2Val MaxSpIdx = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"),
                                         { F.ArrLen(F.Var(TEXT("FreeSpots"))) - F.Int(1), F.Int(0) });
                FK2Val PickSpArrIdx = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"),
                                             { F.Int(0), MaxSpIdx });
                FK2Val FreeSpot = F.ArrGet(F.Var(TEXT("FreeSpots")), PickSpArrIdx);
                F.ArrRemoveAt(F.Var(TEXT("FreeSpots")), PickSpArrIdx);

                // Weighted random draw from PoolRows
                F.DeclareLocal(TEXT("TotalW"), IntT);
                F.Set(TEXT("TotalW"), F.Int(0));
                F.ForEach(F.Var(TEXT("PoolW")), [&](const FK2Val&, const FK2Val& Wv) {
                    F.Set(TEXT("TotalW"), F.Var(TEXT("TotalW")) + Wv);
                });
                FK2Val Roll = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"),
                                     { F.Int(0), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Var(TEXT("TotalW")) - F.Int(1), F.Int(0) }) });
                F.DeclareLocal(TEXT("Acc"), IntT);
                F.DeclareLocal(TEXT("PickIdx"), IntT);
                F.Set(TEXT("Acc"), F.Int(0));
                F.Set(TEXT("PickIdx"), F.Int(0));
                F.ForEach(F.Var(TEXT("PoolW")), [&](const FK2Val& Idx, const FK2Val& Wv) {
                    F.Set(TEXT("Acc"), F.Var(TEXT("Acc")) + Wv);
                    F.If(Roll < F.Var(TEXT("Acc")), [&] {
                        F.Set(TEXT("PickIdx"), Idx);
                        F.Break();
                    });
                });

                FK2Val ChosenRow = F.ArrGet(F.Var(TEXT("PoolRows")), F.Var(TEXT("PickIdx")));
                FK2Val Price, bSG;
                F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                    FK2Arg::Named(TEXT("SoulRowName"), ChosenRow),
                    FK2Arg::Out(Price, TEXT("Price")),
                    FK2Arg::Out(bSG,   TEXT("bIsSilverOrGold")),
                });
                F.SelfCall(TEXT("SpawnSoulAtSpot"), {
                    FK2Arg::Named(TEXT("RowName"),         ChosenRow),
                    FK2Arg::Named(TEXT("Price"),           Price),
                    FK2Arg::Named(TEXT("SpotIndex"),       FreeSpot),
                    FK2Arg::Named(TEXT("bIsCursed"),       F.Bool(false)),
                    FK2Arg::Named(TEXT("bIsSilverOrGold"), bSG),
                });
                F.ArrRemoveAt(F.Var(TEXT("PoolRows")), F.Var(TEXT("PickIdx")));
                F.ArrRemoveAt(F.Var(TEXT("PoolW")),    F.Var(TEXT("PickIdx")));
                F.Set(TEXT("LastIntermissionSpawnCount"), F.Var(TEXT("LastIntermissionSpawnCount")) + F.Int(1));
            });
        });

        // Notify all players how many souls Femme ejected (queued non-overlapping toast)
        F.If(F.Var(TEXT("LastIntermissionSpawnCount")) > F.Int(0), [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val BrVals = F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")));
                F.ForEach(BrVals, [&](const FK2Val&, const FK2Val& BrRaw) {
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
        FK2Val RabRoll = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), { F.Float(0.0f), F.Float(1.0f) });
        F.If(RabRoll < F.Float(0.30f), [&] {
            FK2Val RSpot = F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { F.Int(0), F.Int(4) });
            F.SelfCall(TEXT("SpawnRabbitAtSpot"), { FK2Arg::Named(TEXT("SpotIndex"), RSpot) });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 7. OnNewRoundStarting() -> despawn all, promote PendingNextRound -> ActiveRoundBuffs, boost drinks, sync
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnNewRoundStarting"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnNewRoundStarting"), Diag);
        F.SelfCall(TEXT("DespawnAllSoulsAndRabbit"));
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));

        FK2Val PendKeys = F.MapKeys(F.Var(TEXT("PendingNextRoundByKey")));
        F.ForEach(PendKeys, [&](const FK2Val&, const FK2Val& PK) {
            FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), PK, F.Str(TEXT("")));
            F.MapAdd(F.Var(TEXT("ActiveRoundBuffsByKey")), PK, Csv);
        });
        F.MapClear(F.Var(TEXT("PendingNextRoundByKey")));

        // Populate DeckAndRules->BoostedSpecialDrinkIDs from active Common *05 buffs
        F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
            FK2Val BoostArr = F.ExtGet(Deck, Cls.Deck, TEXT("BoostedSpecialDrinkIDs"));
            F.ArrClear(BoostArr);
            FK2Val ActKeys = F.MapKeys(F.Var(TEXT("ActiveRoundBuffsByKey")));
            F.ForEach(ActKeys, [&](const FK2Val&, const FK2Val& PK) {
                FK2Val Csv = F.MapGetOrDefault(F.Var(TEXT("ActiveRoundBuffsByKey")), PK, F.Str(TEXT("")));
                FK2Val Rows = F.SelfCall(TEXT("ParseNameList"), { FK2Arg::Named(TEXT("Csv"), Csv) });
                F.ForEach(Rows, [&](const FK2Val&, const FK2Val& RN) {
                    FK2Val Cat, DrinkID;
                    F.Call(Cls.Catalog, TEXT("GetSoulSpec"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RN),
                        FK2Arg::Out(Cat,     TEXT("Category")),
                        FK2Arg::Out(DrinkID, TEXT("TargetDrinkID")),
                    });
                    F.IfAnd({ [&] { return Cat == F.Int(4); }, [&] { return DrinkID > F.Int(0); } }, [&] {
                        F.ArrAddUnique(BoostArr, DrinkID);
                    });
                });
            });
        });

        // Close any open SoulReplaceHUD modals on all players and sync GM AlcoholMax / pending counts
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val BrVals = F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")));
            F.ForEach(BrVals, [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal"))) {
                        F.CallOn(Br, Cls.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                    }
                });
            });
            FK2Val AllP = F.MapKeys(F.ExtGet(GM, Cls.GM, TEXT("PlayerLiverXPByKey")));
            F.ForEach(AllP, [&](const FK2Val&, const FK2Val& PK) {
                F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                    FK2Arg::Named(TEXT("PlayerKey"),  PK),
                    FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())),
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 8. OnRoundEndedCleanup() -> expire NextRound buffs & BoostedSpecialDrinkIDs, resync AlcoholMax
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("OnRoundEndedCleanup"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("OnRoundEndedCleanup"), Diag);
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));
        F.TryCast(F.Var(TEXT("DeckAndRules")), Cls.Deck, [&](const FK2Val& Deck) {
            F.ArrClear(F.ExtGet(Deck, Cls.Deck, TEXT("BoostedSpecialDrinkIDs")));
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val AllP = F.MapKeys(F.ExtGet(GM, Cls.GM, TEXT("PlayerLiverXPByKey")));
            F.ForEach(AllP, [&](const FK2Val&, const FK2Val& PK) {
                F.SelfCall(TEXT("SyncPlayerSoulStateToGM"), {
                    FK2Arg::Named(TEXT("PlayerKey"),  PK),
                    FK2Arg::Named(TEXT("TargetChar"), F.NullObj(APlayerCharacter::StaticClass())),
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 9. ResetForNewRun() -> despawn all, clear all run soul maps & queues
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("ResetForNewRun"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResetForNewRun"), Diag);
        F.SelfCall(TEXT("DespawnAllSoulsAndRabbit"));
        F.MapClear(F.Var(TEXT("ActiveSoulsByKey")));
        F.MapClear(F.Var(TEXT("PendingNextRoundByKey")));
        F.MapClear(F.Var(TEXT("ActiveRoundBuffsByKey")));
        F.MapClear(F.Var(TEXT("CursedTierByKey")));
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val BrVals = F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")));
            F.ForEach(BrVals, [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal"))) {
                        F.CallOn(Br, Cls.Bridge, TEXT("Client_CloseSoulReplaceModal"));
                    }
                });
            });
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 9b. InspectSoulSpot(PlayerKey, RequesterPS, SpotIndex) -> opens soul inspect/absorb/replace modal on client
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("InspectSoulSpot"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"),   StrT),
            FK2ParamSpec::In(TEXT("RequesterPS"), FK2Emitter::PinObject(APlayerState::StaticClass())),
            FK2ParamSpec::In(TEXT("SpotIndex"),   IntT),
        });
        F.DeclareLocal(TEXT("FoundIdx"), IntT);
        F.Set(TEXT("FoundIdx"), F.Int(-1));
        F.ForEach(F.Var(TEXT("SpawnedSoulSpots")), [&](const FK2Val& Idx, const FK2Val& Sp) {
            F.If(Sp == F.Param(TEXT("SpotIndex")), [&] {
                F.Set(TEXT("FoundIdx"), Idx);
                F.Break();
            });
        });
        F.IfAnd({
            [&] { return F.Var(TEXT("FoundIdx")) >= F.Int(0); },
            [&] { return F.Param(TEXT("RequesterPS")).IsValidObj(); },
        }, [&] {
            F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
                FK2Val bPaid = F.MapGetOrDefault(F.ExtGet(GM, Cls.GM, TEXT("PlayerHasPaidEntryByKey")),
                                                 F.Param(TEXT("PlayerKey")), F.Bool(false));
                F.If(bPaid, [&] {
                    F.DeclareLocal(TEXT("EffRow"), NameT);
                    F.Set(TEXT("EffRow"), F.ArrGet(F.Var(TEXT("SpawnedSoulRows")), F.Var(TEXT("FoundIdx"))));
                    FK2Val bCur = F.ArrGet(F.Var(TEXT("SpawnedSoulIsCursed")), F.Var(TEXT("FoundIdx")));
                    F.DeclareLocal(TEXT("bAllowed"), BoolT);
                    F.Set(TEXT("bAllowed"), F.Bool(true));
                    F.If(bCur, [&] {
                        FK2Val Tier = F.MapGetOrDefault(F.Var(TEXT("CursedTierByKey")), F.Param(TEXT("PlayerKey")), F.Int(0));
                        F.IfElse(Tier >= F.Int(3), [&] {
                            F.Set(TEXT("bAllowed"), F.Bool(false));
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
                                FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                FK2Arg::Out(CurCoins, TEXT("Coins")),
                            });
                            F.CallOn(GM, Cls.GM, TEXT("GetPlayerLiverXP"), {
                                FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                                FK2Arg::Out(XP, TEXT("TotalXP")),
                            });
                            F.Call(Cls.Math, TEXT("CalcLiverLevelFromXP"), {
                                FK2Arg::Named(TEXT("TotalXP"), XP),
                                FK2Arg::Named(TEXT("bHardMode"), F.ExtGet(GM, Cls.GM, TEXT("bHardMode"))),
                                FK2Arg::Out(Cap, TEXT("SoulCapacity")),
                            });
                            FK2Val ActArr = F.SelfCall(TEXT("GetPlayerActiveSoulRows"),
                                                       { FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))) });
                            F.DeclareLocal(TEXT("bNeedRep"), BoolT);
                            F.Set(TEXT("bNeedRep"), F.Bool(false));
                            F.IfAnd({
                                [&] { return Cat >= F.Int(6); },
                                [&] { return !F.ArrContains(ActArr, F.Var(TEXT("EffRow"))); },
                                [&] { return F.ArrLen(ActArr) >= Cap; },
                            }, [&] {
                                F.Set(TEXT("bNeedRep"), F.Bool(true));
                            });
                            FK2Val BrRaw;
                            FK2Val HasBr = F.MapTryGet(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")),
                                                       F.Param(TEXT("RequesterPS")), BrRaw);
                            F.If(HasBr, [&] {
                                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                                    if (Cls.Bridge->FindFunctionByName(TEXT("Client_OpenSoulReplaceModal"))) {
                                        F.CallOn(Br, Cls.Bridge, TEXT("Client_OpenSoulReplaceModal"), {
                                            FK2Arg::Named(TEXT("SpotIndex"),       F.Param(TEXT("SpotIndex"))),
                                            FK2Arg::Named(TEXT("IncomingSoulRow"), F.Var(TEXT("EffRow"))),
                                            FK2Arg::Named(TEXT("IncomingPrice"),   Price),
                                            FK2Arg::Named(TEXT("PlayerCoins"),     CurCoins),
                                            FK2Arg::Named(TEXT("bNeedsReplace"),   F.Var(TEXT("bNeedRep"))),
                                            FK2Arg::Named(TEXT("CurrentSoulRows"), ActArr),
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

    // -------------------------------------------------------------------------
    // 9c. SyncPlayerBridgeSoulCSVs(PlayerKey: FString) -> replicates passive/pending/round soul CSVs & card ranks to PlayerBridge
    // -------------------------------------------------------------------------
    {
        RemoveExistingFunctionGraph(BP, TEXT("SyncPlayerBridgeSoulCSVs"));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncPlayerBridgeSoulCSVs"), Diag, {
            FK2ParamSpec::In(TEXT("PlayerKey"), StrT),
        });
        F.TryCast(F.Var(TEXT("OwnerGameManager")), Cls.GM, [&](const FK2Val& GM) {
            FK2Val ActCsv  = F.MapGetOrDefault(F.Var(TEXT("ActiveSoulsByKey")),      F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
            FK2Val PendCsv = F.MapGetOrDefault(F.Var(TEXT("PendingNextRoundByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));
            FK2Val BuffCsv = F.MapGetOrDefault(F.Var(TEXT("ActiveRoundBuffsByKey")), F.Param(TEXT("PlayerKey")), F.Str(TEXT("")));

            F.DeclareLocal(TEXT("RanksCsv"), StrT);
            F.Set(TEXT("RanksCsv"), F.Str(TEXT("")));
            F.ForRange(F.Int(1), F.Int(11), [&](const FK2Val& Sk) {
                FK2Val Rk;
                F.CallOn(GM, Cls.GM, TEXT("GetPlayerSkillRank"), {
                    FK2Arg::Named(TEXT("PlayerKey"), F.Param(TEXT("PlayerKey"))),
                    FK2Arg::Named(TEXT("SkillID"),   Sk),
                    FK2Arg::Out(Rk, TEXT("Rank")),
                });
                FK2Val Tok = F.Str(TEXT("R")) + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Rk + F.Int(1) });
                F.IfElse(Sk == F.Int(1), [&] {
                    F.Set(TEXT("RanksCsv"), Tok);
                }, [&] {
                    F.Set(TEXT("RanksCsv"), F.Var(TEXT("RanksCsv")) + F.Str(TEXT(",")) + Tok);
                });
            });

            FK2Val BrVals = F.MapValues(F.ExtGet(GM, Cls.GM, TEXT("PlayerBridges")));
            F.ForEach(BrVals, [&](const FK2Val&, const FK2Val& BrRaw) {
                F.TryCast(BrRaw, Cls.Bridge, [&](const FK2Val& Br) {
                    FK2Val BrKey = F.ExtGet(Br, Cls.Bridge, TEXT("RegisteredPlayerKey"));
                    F.If(BrKey == F.Param(TEXT("PlayerKey")), [&] {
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

    // -------------------------------------------------------------------------
    // 10. EventGraph: HandleSoulActorUsed & HandleRabbitUsed (Usable delegate callbacks)
    // -------------------------------------------------------------------------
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
                    FK2Val PS = Ev.ExtGet(Ev.Param(TEXT("UserChar")), APawn::StaticClass(), TEXT("PlayerState"));
                    Ev.SelfCall(TEXT("InspectSoulSpot"), {
                        FK2Arg::Named(TEXT("PlayerKey"),   PKey),
                        FK2Arg::Named(TEXT("RequesterPS"), PS),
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
