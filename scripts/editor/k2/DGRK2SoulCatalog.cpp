#include "DGRK2SoulCatalog.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/DataTableFunctionLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {

UBlueprint* BuildSoulCatalogLibrary(UBlueprint* LocBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("Null LocBP in BuildSoulCatalogLibrary");
        return nullptr;
    }

    UDataTable* SoulsDT = DGRBP::RequireAsset<UDataTable>(
        TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Souls.DT_DGR_Souls"), OutErr);
    if (!SoulsDT) {
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BPFL_DGR_SoulCatalog"),
        UBlueprintFunctionLibrary::StaticClass(), Diag, BPTYPE_FunctionLibrary);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    UClass* LocClass = LocBP->GeneratedClass;
    const FEdGraphPinType BoolT   = FK2Emitter::PinBool();
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType NameT   = FK2Emitter::PinName();
    const FEdGraphPinType NameArr = FK2Emitter::PinArray(NameT);
    const FEdGraphPinType VecT    = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());

    // -------------------------------------------------------------------------
    // 1. GetAllCatalogSoulRows() -> TArray<FName> (reads all 54 rows live from DT_DGR_Souls)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetAllCatalogSoulRows"), Diag, {}, &NameArr);
        FK2Val OutNames;
        F.Call(UDataTableFunctionLibrary::StaticClass(), TEXT("GetDataTableRowNames"),
               { F.Obj(SoulsDT, UDataTable::StaticClass()), FK2Arg::Out(OutNames, TEXT("OutRowNames")) });
        F.Return(OutNames);
        F.End();
    }

    // -------------------------------------------------------------------------
    // 2. GetCursedRowNameForTier(TierIndex: int32) -> FName (0->Ice01, 1->Ice02, 2+->Ice03)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetCursedRowNameForTier"), Diag,
            { FK2ParamSpec::In(TEXT("TierIndex"), IntT) }, &NameT);
        F.DeclareLocal(TEXT("Res"), NameT);
        F.Set(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice01")));
        F.If(F.Param(TEXT("TierIndex")) == F.Int(1), [&] {
            F.Set(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice02")));
        });
        F.If(F.Param(TEXT("TierIndex")) >= F.Int(2), [&] {
            F.Set(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice03")));
        });
        F.Return(F.Var(TEXT("Res")));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 3. GetSoulSpec(SoulRowName: FName) -> full metadata & mechanical classification
    //    Categories: 0=Invalid, 1=SinUnlock, 2=SinRankUp, 3=DarekaRankUp,
    //                4=CommonRateBoost, 5=CommonNextRound, 6=VirtuePassive,
    //                7=SilverGoldPassive, 8=CursedPassive
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulSpec"), Diag,
            {
                FK2ParamSpec::In(TEXT("SoulRowName"), NameT),
                FK2ParamSpec::Out(TEXT("bFound"), BoolT),
                FK2ParamSpec::Out(TEXT("Price"), IntT),
                FK2ParamSpec::Out(TEXT("DrawWeight"), IntT),
                FK2ParamSpec::Out(TEXT("IconFlipbookID"), StrT),
                FK2ParamSpec::Out(TEXT("Category"), IntT),
                FK2ParamSpec::Out(TEXT("TargetDrinkID"), IntT),
                FK2ParamSpec::Out(TEXT("TargetSkillID"), IntT),
                FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"), IntT),
                FK2ParamSpec::Out(TEXT("HandLimitBonus"), IntT),
                FK2ParamSpec::Out(TEXT("FreeChangeBonus"), IntT),
                FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"), IntT),
                FK2ParamSpec::Out(TEXT("CoinMult"), FloatT),
                FK2ParamSpec::Out(TEXT("BlessedDrawBonus"), IntT),
                FK2ParamSpec::Out(TEXT("bIsSilverOrGold"), BoolT),
                FK2ParamSpec::Out(TEXT("bIsCursed"), BoolT),
                FK2ParamSpec::Out(TEXT("bIsLust"), BoolT),
                FK2ParamSpec::Out(TEXT("LocNameKey"), StrT),
                FK2ParamSpec::Out(TEXT("LocDescMainKey"), StrT),
                FK2ParamSpec::Out(TEXT("LocDescSubKey"), StrT),
            });

        F.Set(TEXT("bFound"), F.Bool(false));
        F.Set(TEXT("CoinMult"), F.Float(1.0f));
        F.DeclareLocal(TEXT("RowStr"), StrT);

        auto HasSub = [&](const TCHAR* Sub) -> FK2Val {
            return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"),
                          { F.Var(TEXT("RowStr")), F.Str(Sub), F.Bool(false), F.Bool(false) });
        };
        auto EndsWith = [&](const TCHAR* Suf) -> FK2Val {
            return F.Call(UKismetStringLibrary::StaticClass(), TEXT("EndsWith"),
                          { F.Var(TEXT("RowStr")), F.Str(Suf) });
        };

        F.TryRow(SoulsDT, F.Param(TEXT("SoulRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"), F.Bool(true));
            F.Set(TEXT("Price"), Row.Field(TEXT("Price")));
            F.Set(TEXT("DrawWeight"), Row.Field(TEXT("DrawWeight")));
            F.Set(TEXT("IconFlipbookID"), Row.Field(TEXT("IconFlipbookID")));
            F.Set(TEXT("bIsSilverOrGold"), Row.Field(TEXT("bIsSilverOrGold")));
            F.Set(TEXT("bIsCursed"), Row.Field(TEXT("bIsCursed")));
            F.Set(TEXT("bIsLust"), Row.Field(TEXT("bIsLust")));
            F.Set(TEXT("LocNameKey"), Row.Field(TEXT("LocNameKey")));
            F.Set(TEXT("LocDescMainKey"), Row.Field(TEXT("LocDescMainKey")));
            F.Set(TEXT("LocDescSubKey"), Row.Field(TEXT("LocDescSubKey")));

            FK2Val StrN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"),
                                 { F.Param(TEXT("SoulRowName")) });
            F.Set(TEXT("RowStr"), StrN);

            // 1. Cursed Passive (Ice01..03)
            F.If(Row.Field(TEXT("bIsCursed")), [&] {
                F.Set(TEXT("Category"), F.Int(8));
                F.Set(TEXT("FreeChangeBonus"), F.Int(1));
                F.Set(TEXT("AlcoholMaxBonus"), F.Int(5));
                F.If(EndsWith(TEXT("Ice02")), [&] { F.Set(TEXT("AlcoholMaxBonus"), F.Int(8)); });
                F.If(EndsWith(TEXT("Ice03")), [&] { F.Set(TEXT("AlcoholMaxBonus"), F.Int(12)); });
            });

            // 2. Silver / Gold Special Passive (+1 HandLimit, price 0)
            F.If(Row.Field(TEXT("bIsSilverOrGold")), [&] {
                F.Set(TEXT("Category"), F.Int(7));
                F.Set(TEXT("HandLimitBonus"), F.Int(1));
            });

            // 3. Dareka Basic Card Rank-Up (0001..0003 +1 rank)
            F.If(HasSub(TEXT("Dareka")), [&] {
                F.Set(TEXT("Category"), F.Int(3));
                F.Set(TEXT("TargetSkillID"), F.Int(1));
            });

            // 4. Seven Sins: map Sin name -> (DrinkID, SkillID), suffix -> Cat 1 (Unlock) / 2 (RankUp) / 4 (RateBoost)
            struct FSinMap { const TCHAR* Name; int32 DrinkID; int32 SkillID; };
            const FSinMap Sins[7] = {
                { TEXT("Pride"),    50,  8 },
                { TEXT("Sloth"),    60,  5 },
                { TEXT("Lust"),     70,  9 },
                { TEXT("Wrath"),    80,  6 },
                { TEXT("Greed"),    90,  4 },
                { TEXT("Envy"),     100, 10 },
                { TEXT("Gluttony"), 110, 7 },
            };
            for (const FSinMap& S : Sins) {
                F.If(HasSub(S.Name), [&] {
                    F.Set(TEXT("TargetDrinkID"), F.Int(S.DrinkID));
                    F.Set(TEXT("TargetSkillID"), F.Int(S.SkillID));
                    F.IfElse(EndsWith(TEXT("01")), [&] {
                        F.Set(TEXT("Category"), F.Int(1));
                    }, [&] {
                        F.IfElse(EndsWith(TEXT("05")), [&] {
                            F.Set(TEXT("Category"), F.Int(4));
                        }, [&] {
                            F.Set(TEXT("Category"), F.Int(2));
                        });
                    });
                });
            }

            // 5. Common Next-Round Effects (Blessed01, Drunkard01, Miser01, Rejection01)
            F.If(HasSub(TEXT("Blessed01")), [&] {
                F.Set(TEXT("Category"), F.Int(5));
                F.Set(TEXT("ReqAlcoholOffset"), F.Int(-3));
                F.Set(TEXT("BlessedDrawBonus"), F.Int(1));
            });
            F.If(HasSub(TEXT("Drunkard01")), [&] {
                F.Set(TEXT("Category"), F.Int(5));
                F.Set(TEXT("AlcoholMaxBonus"), F.Int(6));
            });
            F.If(HasSub(TEXT("Miser01")), [&] {
                F.Set(TEXT("Category"), F.Int(5));
                F.Set(TEXT("CoinMult"), F.Float(2.0f));
            });
            F.If(HasSub(TEXT("Rejection01")), [&] {
                F.Set(TEXT("Category"), F.Int(5));
                F.Set(TEXT("FreeChangeBonus"), F.Int(1));
            });

            // 6. Seven Virtue Passive Souls (+5 AlcoholMax, occupy 1 SoulCap slot)
            const TCHAR* Virtues[7] = {
                TEXT("Charity01"), TEXT("Hope01"), TEXT("Faith01"), TEXT("Justice01"),
                TEXT("Prudence01"), TEXT("Courage01"), TEXT("Order01")
            };
            for (const TCHAR* V : Virtues) {
                F.If(HasSub(V), [&] {
                    F.Set(TEXT("Category"), F.Int(6));
                    F.Set(TEXT("AlcoholMaxBonus"), F.Int(5));
                });
            }
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 4. GetSoulSpotLocation(SpotIndex: int32) -> FVector (8 reachable Abyss Bar StaticMeshActors)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulSpotLocation"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &VecT);
        const FVector Spots[8] = {
            FVector(2693.4f, -688.9f, -701.0f), // 0: SM_Refrigerator01_2 (red fridge right of bar)
            FVector(2526.4f, -714.5f, -632.1f), // 1: SM_Crate_D_SM_Crate_D2_31 (large crate right of bar)
            FVector(2075.6f, -710.5f, -644.6f), // 2: SM_Crate_G4 (large crate left of bar)
            FVector(2823.7f, -552.4f, -700.0f), // 3: SM_Furniture_Chair_10 (chair 1 right of bar)
            FVector(2844.7f, -453.0f, -700.0f), // 4: SM_Furniture_Chair_7 (chair 2 right of bar)
            FVector(2589.9f,  350.4f, -700.0f), // 5: SM_Furniture_Tabel_2 (right hall table)
            FVector(2487.1f,  360.0f, -700.0f), // 6: SM_Furniture_Chair_3 (chair at right table)
            FVector(1820.8f,  302.4f, -700.0f), // 7: SM_Furniture_Tabel_001_49 (left hall table)
        };
        auto MakeVec = [&](const FVector& V) {
            return F.MakeStruct(TBaseStructure<FVector>::Get(), {
                { TEXT("X"), F.Float(V.X) }, { TEXT("Y"), F.Float(V.Y) }, { TEXT("Z"), F.Float(V.Z) }
            });
        };
        F.DeclareLocal(TEXT("OutV"), VecT);
        F.Set(TEXT("OutV"), MakeVec(Spots[0]));
        for (int32 i = 1; i < 8; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == F.Int(i), [&] {
                F.Set(TEXT("OutV"), MakeVec(Spots[i]));
            });
        }
        F.Return(F.Var(TEXT("OutV")));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 4b. GetSoulSpotActorName(SpotIndex: int32) -> FString (exact LVL_SpaceRig StaticMeshActor name)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulSpotActorName"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &StrT);
        const TCHAR* Names[8] = {
            TEXT("SM_Refrigerator01_2"),
            TEXT("SM_Crate_D_SM_Crate_D2_31"),
            TEXT("SM_Crate_G4"),
            TEXT("SM_Furniture_Chair_10"),
            TEXT("SM_Furniture_Chair_7"),
            TEXT("SM_Furniture_Tabel_2"),
            TEXT("SM_Furniture_Chair_3"),
            TEXT("SM_Furniture_Tabel_001_49"),
        };
        F.DeclareLocal(TEXT("OutName"), StrT);
        F.Set(TEXT("OutName"), F.Str(Names[0]));
        for (int32 i = 1; i < 8; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == F.Int(i), [&] {
                F.Set(TEXT("OutName"), F.Str(Names[i]));
            });
        }
        F.Return(F.Var(TEXT("OutName")));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 5. GetRabbitSpotLocation(SpotIndex: int32) -> FVector (5 reachable Abyss Bar spots)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetRabbitSpotLocation"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &VecT);
        const FVector RSpots[5] = {
            FVector(2526.4f, -714.5f, -585.0f), // 0: Top of crate right of bar near fridge
            FVector(2077.7f, -715.7f, -595.0f), // 1: Left counter papers
            FVector(2823.7f, -552.4f, -650.0f), // 2: Right chair
            FVector(2589.9f,  350.4f, -620.0f), // 3: Right hall table
            FVector(1820.8f,  302.4f, -620.0f), // 4: Left hall table
        };
        auto MakeVec = [&](const FVector& V) {
            return F.MakeStruct(TBaseStructure<FVector>::Get(), {
                { TEXT("X"), F.Float(V.X) }, { TEXT("Y"), F.Float(V.Y) }, { TEXT("Z"), F.Float(V.Z) }
            });
        };
        F.DeclareLocal(TEXT("OutV"), VecT);
        F.Set(TEXT("OutV"), MakeVec(RSpots[0]));
        for (int32 i = 1; i < 5; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == F.Int(i), [&] {
                F.Set(TEXT("OutV"), MakeVec(RSpots[i]));
            });
        }
        F.Return(F.Var(TEXT("OutV")));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 6. GetSoulDisplayStrings(SoulRowName: FName, CultureOverride: FString)
    //    -> (SoulName, DescMain, DescSub, AcceptText)
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulDisplayStrings"), Diag,
            {
                FK2ParamSpec::In(TEXT("SoulRowName"), NameT),
                FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
                FK2ParamSpec::Out(TEXT("SoulName"), StrT),
                FK2ParamSpec::Out(TEXT("DescMain"), StrT),
                FK2ParamSpec::Out(TEXT("DescSub"), StrT),
                FK2ParamSpec::Out(TEXT("AcceptText"), StrT),
            });

        FK2Val Found, NameKey, MainKey, SubKey;
        F.SelfCall(TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("SoulRowName"))),
            FK2Arg::Out(Found, TEXT("bFound")),
            FK2Arg::Out(NameKey, TEXT("LocNameKey")),
            FK2Arg::Out(MainKey, TEXT("LocDescMainKey")),
            FK2Arg::Out(SubKey, TEXT("LocDescSubKey")),
        });

        F.If(Found, [&] {
            auto Lookup = [&](const TCHAR* TableCode, const FK2Val& KeyStr, FName OutVar) {
                FK2Val RowN = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { KeyStr });
                FK2Val LocTxt;
                F.Call(LocClass, TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TableCode)),
                    FK2Arg::Named(TEXT("RowName"), RowN),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(LocTxt, TEXT("LocalizedText")),
                });
                F.Set(OutVar, LocTxt);
            };

            Lookup(TEXT("SoulsSkill"), NameKey, TEXT("SoulName"));
            Lookup(TEXT("Bar_Souls"),  MainKey, TEXT("DescMain"));
            Lookup(TEXT("SoulsSkill"), SubKey,  TEXT("DescSub"));

            FK2Val AcceptKey = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                MainKey, F.Str(TEXT("_010")), F.Str(TEXT("_020"))
            });
            Lookup(TEXT("Bar_Souls"), AcceptKey, TEXT("AcceptText"));
        });
        F.End();
    }

    // -------------------------------------------------------------------------
    // 7. GetSoulUIStrings(CultureOverride: FString) -> localized RU/EN labels for SoulReplaceHUD & Rabbit/Soul prompts
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulUIStrings"), Diag,
            {
                FK2ParamSpec::In(TEXT("CultureOverride"),      StrT),
                FK2ParamSpec::Out(TEXT("ReplaceModalTitle"),   StrT),
                FK2ParamSpec::Out(TEXT("CancelLabel"),         StrT),
                FK2ParamSpec::Out(TEXT("RabbitUsePrompt"),     StrT),
                FK2ParamSpec::Out(TEXT("SoulDefaultPrompt"),   StrT),
                FK2ParamSpec::Out(TEXT("InspectSoulPrompt"),   StrT),
                FK2ParamSpec::Out(TEXT("InspectCursedPrompt"), StrT),
                FK2ParamSpec::Out(TEXT("AbsorbBtnPrefix"),     StrT),
                FK2ParamSpec::Out(TEXT("AbsorbFreeLabel"),     StrT),
                FK2ParamSpec::Out(TEXT("NotEnoughCoinsLabel"), StrT),
                FK2ParamSpec::Out(TEXT("CoinsBalancePrefix"),  StrT),
                FK2ParamSpec::Out(TEXT("RefuseLabel"),         StrT),
                FK2ParamSpec::Out(TEXT("AbsorbShortLabel"),    StrT),
                FK2ParamSpec::Out(TEXT("FreeShortLabel"),      StrT),
                FK2ParamSpec::Out(TEXT("NoSlotLabel"),         StrT),
                FK2ParamSpec::Out(TEXT("SlotsPrefix"),         StrT),
                FK2ParamSpec::Out(TEXT("SoulsEjectedPrefix"),  StrT),
                FK2ParamSpec::Out(TEXT("SoulsEjectedSub"),     StrT),
                FK2ParamSpec::Out(TEXT("SoulAbsorbedSuffix"),  StrT),
            });
        FK2Val Col;
        F.Call(LocClass, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Col, F.Str(TEXT("ru")) });
        auto Pick = [&](FName OutVar, const TCHAR* RuTxt, const TCHAR* EnTxt) {
            F.Set(OutVar, F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), F.Str(RuTxt)),
                FK2Arg::Named(TEXT("B"), F.Str(EnTxt)),
                FK2Arg::Named(TEXT("bPickA"), IsRu),
            }));
        };
        Pick(TEXT("ReplaceModalTitle"),   TEXT("ЛИМИТ ДУШ ЗАПОЛНЕН — ВЫБЕРИТЕ СЛОТ ДЛЯ ЗАМЕНЫ"), TEXT("SOUL CAPACITY FULL — SELECT SLOT TO REPLACE"));
        Pick(TEXT("CancelLabel"),         TEXT("ОТМЕНА"),                                        TEXT("CANCEL"));
        Pick(TEXT("RabbitUsePrompt"),     TEXT("Кролик (+50)"),                                  TEXT("Rabbit (+50)"));
        Pick(TEXT("SoulDefaultPrompt"),   TEXT("Душа"),                                          TEXT("Soul"));
        Pick(TEXT("InspectSoulPrompt"),   TEXT("Осмотреть душу"),                                TEXT("Inspect Soul"));
        Pick(TEXT("InspectCursedPrompt"), TEXT("Осмотреть проклятую душу"),                      TEXT("Inspect Cursed Soul"));
        Pick(TEXT("AbsorbBtnPrefix"),     TEXT("Всосать душу ("),                                TEXT("Absorb Soul ("));
        Pick(TEXT("AbsorbFreeLabel"),     TEXT("Всосать душу (Бесплатно)"),                      TEXT("Absorb Soul (Free)"));
        Pick(TEXT("NotEnoughCoinsLabel"), TEXT("Недостаточно монет"),                            TEXT("Not enough coins"));
        Pick(TEXT("CoinsBalancePrefix"),  TEXT("Ваши монеты: "),                                 TEXT("Your coins: "));
        Pick(TEXT("RefuseLabel"),         TEXT("Отказаться"),                                    TEXT("Refuse"));
        Pick(TEXT("AbsorbShortLabel"),    TEXT("Всосать"),                                       TEXT("Absorb"));
        Pick(TEXT("FreeShortLabel"),      TEXT("Бесплатно"),                                     TEXT("Free"));
        Pick(TEXT("NoSlotLabel"),         TEXT("Не занимает слот"),                              TEXT("No slot used"));
        Pick(TEXT("SlotsPrefix"),         TEXT("Слоты душ: "),                                   TEXT("Soul slots: "));
        Pick(TEXT("SoulsEjectedPrefix"),  TEXT("Фемм изрыгнула душ: "),                          TEXT("Femme ejected souls: "));
        Pick(TEXT("SoulsEjectedSub"),     TEXT("Осмотрите подсвеченные объекты в баре"),         TEXT("Inspect highlighted objects in Abyss Bar"));
        Pick(TEXT("SoulAbsorbedSuffix"),  TEXT(" — поглощена!"),                                 TEXT(" — absorbed!"));
        F.End();
    }

    // -------------------------------------------------------------------------
    // 8. GetSoulShortEffectText(SoulRowName, CultureOverride) -> concise 2-5 word summary for quick reading
    // -------------------------------------------------------------------------
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulShortEffectText"), Diag,
            {
                FK2ParamSpec::In(TEXT("SoulRowName"),      NameT),
                FK2ParamSpec::In(TEXT("CultureOverride"),  StrT),
                FK2ParamSpec::Out(TEXT("ShortEffect"),     StrT),
                FK2ParamSpec::Out(TEXT("bIsPassiveSlot"),  BoolT),
            });
        FK2Val Col;
        F.Call(LocClass, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Col, F.Str(TEXT("ru")) });
        auto Sel = [&](const TCHAR* RuTxt, const TCHAR* EnTxt) {
            return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), F.Str(RuTxt)),
                FK2Arg::Named(TEXT("B"), F.Str(EnTxt)),
                FK2Arg::Named(TEXT("bPickA"), IsRu),
            });
        };

        FK2Val bF, Cat, Alc, Hnd, Free, Off, Mult, Drw;
        F.SelfCall(TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("SoulRowName"))),
            FK2Arg::Out(bF,   TEXT("bFound")),
            FK2Arg::Out(Cat,  TEXT("Category")),
            FK2Arg::Out(Alc,  TEXT("AlcoholMaxBonus")),
            FK2Arg::Out(Hnd,  TEXT("HandLimitBonus")),
            FK2Arg::Out(Free, TEXT("FreeChangeBonus")),
            FK2Arg::Out(Off,  TEXT("ReqAlcoholOffset")),
            FK2Arg::Out(Mult, TEXT("CoinMult")),
            FK2Arg::Out(Drw,  TEXT("BlessedDrawBonus")),
        });
        F.Set(TEXT("bIsPassiveSlot"), Cat >= F.Int(6));
        F.If(bF, [&] {
            F.If(Cat == F.Int(1), [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Открыть особый напиток и карту"), TEXT("Unlock special drink & card"))); });
            F.If(Cat == F.Int(2), [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Ранг особой карты +1"), TEXT("Special card rank +1"))); });
            F.If(Cat == F.Int(3), [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Ранг базовых карт +1"), TEXT("Basic cards rank +1"))); });
            F.If(Cat == F.Int(4), [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: выше шанс особого напитка"), TEXT("1 round: higher special drink chance"))); });
            F.If(Cat == F.Int(5), [&] {
                F.If(Alc > F.Int(0), [&] {
                    FK2Val S = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Alc });
                    F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Предел опьянения +"), TEXT("1 round: Alcohol Max +")) + S);
                });
                F.If(Free > F.Int(0), [&] {
                    F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Бесплатная замена +1"), TEXT("1 round: Free reroll +1")));
                });
                F.If(Mult > F.Float(1.0f), [&] {
                    F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Монеты за победу x2"), TEXT("1 round: Victory coins x2")));
                });
                F.If(Drw > F.Int(0), [&] {
                    F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: +1 карта, требования карт -3"), TEXT("1 round: +1 card, card req -3")));
                });
                F.If(Off < F.Int(0), [&] {
                    F.If(Drw == F.Int(0), [&] {
                        F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: требования карт -3"), TEXT("1 round: card req -3")));
                    });
                });
            });
            F.If(Cat == F.Int(6), [&] {
                FK2Val S = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Alc });
                F.Set(TEXT("ShortEffect"), Sel(TEXT("Пассив: Предел опьянения +"), TEXT("Passive: Alcohol Max +")) + S);
            });
            F.If(Cat == F.Int(7), [&] {
                F.Set(TEXT("ShortEffect"), Sel(TEXT("Пассив: Лимит руки +1"), TEXT("Passive: Hand Limit +1")));
            });
            F.If(Cat == F.Int(8), [&] {
                FK2Val S = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Alc });
                F.Set(TEXT("ShortEffect"), Sel(TEXT("Проклятая: Предел +"), TEXT("Cursed: Alcohol Max +")) + S + Sel(TEXT(", Замена +1"), TEXT(", Free reroll +1")));
            });
        });
        F.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
