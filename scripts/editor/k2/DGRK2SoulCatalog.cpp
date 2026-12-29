#include "DGRK2SoulCatalog.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/DataTableFunctionLibrary.h"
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

    auto ResolveIsRu = [LocClass](FK2Builder& F, const FK2Val& CultureOverride) -> FK2Val {
        FK2Val Col;
        F.Call(LocClass, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), CultureOverride),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        return K2Ops::StringEqualsIgnoreCase(F, Col, F.Str(TEXT("ru")));
    };

    // 1. GetAllCatalogSoulRows() -> TArray<FName> (reads all 54 rows live from DT_DGR_Souls)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetAllCatalogSoulRows"), Diag, {}, &NameArr);
        FK2Val OutNames;
        F.Call(UDataTableFunctionLibrary::StaticClass(), TEXT("GetDataTableRowNames"),
               { F.Obj(SoulsDT, UDataTable::StaticClass()), FK2Arg::Out(OutNames, TEXT("OutRowNames")) });
        F.Return(OutNames);
        F.End();
    }

    // 2. GetCursedRowNameForTier(TierIndex: int32) -> FName (0->Ice01, 1->Ice02, 2+->Ice03)
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetCursedRowNameForTier"), Diag,
            { FK2ParamSpec::In(TEXT("TierIndex"), IntT) }, &NameT);
        F.Local(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice01")));
        F.If(F.Param(TEXT("TierIndex")) == 1, [&] { F.Set(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice02"))); });
        F.If(F.Param(TEXT("TierIndex")) >= 2, [&] { F.Set(TEXT("Res"), F.Name(TEXT("DA_Soul_Unique_Ice03"))); });
        F.Return(F.Var(TEXT("Res")));
        F.End();
    }

    // 3. GetSoulSpec(SoulRowName: FName) -> full metadata & mechanical classification
    //    Categories: 0=Invalid, 1=SinUnlock, 2=SinRankUp, 3=DarekaRankUp,
    //                4=CommonRateBoost, 5=CommonNextRound, 6=VirtuePassive,
    //                7=SilverGoldPassive, 8=CursedPassive
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSoulSpec"), Diag, {
            FK2ParamSpec::In(TEXT("SoulRowName"),       NameT),
            FK2ParamSpec::Out(TEXT("bFound"),           BoolT),
            FK2ParamSpec::Out(TEXT("Price"),            IntT),
            FK2ParamSpec::Out(TEXT("DrawWeight"),       IntT),
            FK2ParamSpec::Out(TEXT("IconFlipbookID"),   StrT),
            FK2ParamSpec::Out(TEXT("Category"),         IntT),
            FK2ParamSpec::Out(TEXT("TargetDrinkID"),    IntT),
            FK2ParamSpec::Out(TEXT("TargetSkillID"),    IntT),
            FK2ParamSpec::Out(TEXT("AlcoholMaxBonus"),  IntT),
            FK2ParamSpec::Out(TEXT("HandLimitBonus"),   IntT),
            FK2ParamSpec::Out(TEXT("FreeChangeBonus"),  IntT),
            FK2ParamSpec::Out(TEXT("ReqAlcoholOffset"), IntT),
            FK2ParamSpec::Out(TEXT("CoinMult"),         FloatT),
            FK2ParamSpec::Out(TEXT("BlessedDrawBonus"), IntT),
            FK2ParamSpec::Out(TEXT("bIsSilverOrGold"),  BoolT),
            FK2ParamSpec::Out(TEXT("bIsCursed"),        BoolT),
            FK2ParamSpec::Out(TEXT("bIsLust"),          BoolT),
            FK2ParamSpec::Out(TEXT("LocNameKey"),       StrT),
            FK2ParamSpec::Out(TEXT("LocDescMainKey"),   StrT),
            FK2ParamSpec::Out(TEXT("LocDescSubKey"),    StrT),
        });

        F.Set(TEXT("bFound"), false);
        F.Set(TEXT("CoinMult"), 1.0f);
        F.DeclareLocal(TEXT("RowStr"), StrT);

        auto HasSub = [&](const TCHAR* Sub) -> FK2Val {
            return K2Ops::StringContains(F, F.Var(TEXT("RowStr")), F.Str(Sub));
        };
        auto EndsWith = [&](const TCHAR* Suf) -> FK2Val {
            return F.Call(UKismetStringLibrary::StaticClass(), TEXT("EndsWith"),
                          { F.Var(TEXT("RowStr")), F.Str(Suf) });
        };

        F.TryRow(SoulsDT, F.Param(TEXT("SoulRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"),          true);
            F.Set(TEXT("Price"),           Row.Field(TEXT("Price")));
            F.Set(TEXT("DrawWeight"),      Row.Field(TEXT("DrawWeight")));
            F.Set(TEXT("IconFlipbookID"),  Row.Field(TEXT("IconFlipbookID")));
            F.Set(TEXT("bIsSilverOrGold"), Row.Field(TEXT("bIsSilverOrGold")));
            F.Set(TEXT("bIsCursed"),       Row.Field(TEXT("bIsCursed")));
            F.Set(TEXT("bIsLust"),         Row.Field(TEXT("bIsLust")));
            F.Set(TEXT("LocNameKey"),      Row.Field(TEXT("LocNameKey")));
            F.Set(TEXT("LocDescMainKey"),  Row.Field(TEXT("LocDescMainKey")));
            F.Set(TEXT("LocDescSubKey"),   Row.Field(TEXT("LocDescSubKey")));
            F.Set(TEXT("RowStr"),          K2Ops::NameToString(F, F.Param(TEXT("SoulRowName"))));

            // 1. Cursed Passive (Ice01..03)
            F.If(Row.Field(TEXT("bIsCursed")), [&] {
                F.Set(TEXT("Category"),        8);
                F.Set(TEXT("FreeChangeBonus"), 1);
                F.Set(TEXT("AlcoholMaxBonus"), 5);
                F.If(EndsWith(TEXT("Ice02")), [&] { F.Set(TEXT("AlcoholMaxBonus"), 8); });
                F.If(EndsWith(TEXT("Ice03")), [&] { F.Set(TEXT("AlcoholMaxBonus"), 12); });
            });
            // 2. Silver / Gold Special Passive (+1 HandLimit, price 0)
            F.If(Row.Field(TEXT("bIsSilverOrGold")), [&] {
                F.Set(TEXT("Category"),       7);
                F.Set(TEXT("HandLimitBonus"), 1);
            });
            // 3. Dareka Basic Card Rank-Up (0001..0003 +1 rank)
            F.If(HasSub(TEXT("Dareka")), [&] {
                F.Set(TEXT("Category"),      3);
                F.Set(TEXT("TargetSkillID"), 1);
            });
            // 4. Seven Sins: map Sin name -> (DrinkID, SkillID), suffix -> Cat 1 / 2 / 4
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
                    F.Set(TEXT("TargetDrinkID"), S.DrinkID);
                    F.Set(TEXT("TargetSkillID"), S.SkillID);
                    F.IfElse(EndsWith(TEXT("01")), [&] {
                        F.Set(TEXT("Category"), 1);
                    }, [&] {
                        F.Set(TEXT("Category"), K2Ops::SelectInt(F, EndsWith(TEXT("05")), F.Int(4), F.Int(2)));
                    });
                });
            }
            // 5. Common Next-Round Effects
            F.If(HasSub(TEXT("Blessed01")), [&] {
                F.Set(TEXT("Category"),         5);
                F.Set(TEXT("ReqAlcoholOffset"), -3);
                F.Set(TEXT("BlessedDrawBonus"), 1);
            });
            F.If(HasSub(TEXT("Drunkard01")), [&] {
                F.Set(TEXT("Category"),        5);
                F.Set(TEXT("AlcoholMaxBonus"), 6);
            });
            F.If(HasSub(TEXT("Miser01")), [&] {
                F.Set(TEXT("Category"), 5);
                F.Set(TEXT("CoinMult"), 2.0f);
            });
            F.If(HasSub(TEXT("Rejection01")), [&] {
                F.Set(TEXT("Category"),        5);
                F.Set(TEXT("FreeChangeBonus"), 1);
            });
            // 6. Seven Virtue Passive Souls (+5 AlcoholMax, occupy 1 SoulCap slot)
            const TCHAR* Virtues[7] = {
                TEXT("Charity01"), TEXT("Hope01"), TEXT("Faith01"), TEXT("Justice01"),
                TEXT("Prudence01"), TEXT("Courage01"), TEXT("Order01")
            };
            for (const TCHAR* V : Virtues) {
                F.If(HasSub(V), [&] {
                    F.Set(TEXT("Category"),        6);
                    F.Set(TEXT("AlcoholMaxBonus"), 5);
                });
            }
        });
        F.End();
    }

    // 4. GetSoulSpotLocation(SpotIndex: int32) -> FVector (8 reachable Abyss Bar StaticMeshActors)
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulSpotLocation"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &VecT);
        const FVector Spots[8] = {
            FVector(2693.4f, -688.9f, -701.0f), // 0: SM_Refrigerator01_2
            FVector(2526.4f, -714.5f, -632.1f), // 1: SM_Crate_D_SM_Crate_D2_31
            FVector(2075.6f, -710.5f, -644.6f), // 2: SM_Crate_G4
            FVector(2823.7f, -552.4f, -700.0f), // 3: SM_Furniture_Chair_10
            FVector(2844.7f, -453.0f, -700.0f), // 4: SM_Furniture_Chair_7
            FVector(2589.9f,  350.4f, -700.0f), // 5: SM_Furniture_Tabel_2
            FVector(2487.1f,  360.0f, -700.0f), // 6: SM_Furniture_Chair_3
            FVector(1820.8f,  302.4f, -700.0f), // 7: SM_Furniture_Tabel_001_49
        };
        F.Local(TEXT("OutV"), K2Ops::MakeVector(F, Spots[0].X, Spots[0].Y, Spots[0].Z));
        for (int32 i = 1; i < 8; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == i, [&] {
                F.Set(TEXT("OutV"), K2Ops::MakeVector(F, Spots[i].X, Spots[i].Y, Spots[i].Z));
            });
        }
        F.Return(F.Var(TEXT("OutV")));
        F.End();
    }

    // 4b. GetSoulSpotActorName(SpotIndex: int32) -> FString (exact LVL_SpaceRig StaticMeshActor name)
    {
        FK2Builder F = FK2Builder::BeginFunction(
            BP, TEXT("GetSoulSpotActorName"), Diag,
            { FK2ParamSpec::In(TEXT("SpotIndex"), IntT) }, &StrT);
        const TCHAR* Names[8] = {
            TEXT("SM_Refrigerator01_2"),      TEXT("SM_Crate_D_SM_Crate_D2_31"),
            TEXT("SM_Crate_G4"),              TEXT("SM_Furniture_Chair_10"),
            TEXT("SM_Furniture_Chair_7"),     TEXT("SM_Furniture_Tabel_2"),
            TEXT("SM_Furniture_Chair_3"),     TEXT("SM_Furniture_Tabel_001_49"),
        };
        F.Local(TEXT("OutName"), F.Str(Names[0]));
        for (int32 i = 1; i < 8; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == i, [&] { F.Set(TEXT("OutName"), F.Str(Names[i])); });
        }
        F.Return(F.Var(TEXT("OutName")));
        F.End();
    }

    // 5. GetRabbitSpotLocation(SpotIndex: int32) -> FVector (5 reachable Abyss Bar spots)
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
        F.Local(TEXT("OutV"), K2Ops::MakeVector(F, RSpots[0].X, RSpots[0].Y, RSpots[0].Z));
        for (int32 i = 1; i < 5; ++i) {
            F.If(F.Param(TEXT("SpotIndex")) == i, [&] {
                F.Set(TEXT("OutV"), K2Ops::MakeVector(F, RSpots[i].X, RSpots[i].Y, RSpots[i].Z));
            });
        }
        F.Return(F.Var(TEXT("OutV")));
        F.End();
    }

    // 6. GetSoulDisplayStrings(SoulRowName, CultureOverride) -> (SoulName, DescMain, DescSub, AcceptText)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSoulDisplayStrings"), Diag, {
            FK2ParamSpec::In(TEXT("SoulRowName"),     NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("SoulName"),       StrT),
            FK2ParamSpec::Out(TEXT("DescMain"),       StrT),
            FK2ParamSpec::Out(TEXT("DescSub"),        StrT),
            FK2ParamSpec::Out(TEXT("AcceptText"),     StrT),
        });
        FK2Val Found, NameKey, MainKey, SubKey;
        F.SelfCall(TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("SoulRowName"))),
            FK2Arg::Out(Found,   TEXT("bFound")),
            FK2Arg::Out(NameKey, TEXT("LocNameKey")),
            FK2Arg::Out(MainKey, TEXT("LocDescMainKey")),
            FK2Arg::Out(SubKey,  TEXT("LocDescSubKey")),
        });
        F.If(Found, [&] {
            auto Lookup = [&](const TCHAR* TableCode, const FK2Val& KeyStr, FName OutVar) {
                FK2Val LocTxt;
                F.Call(LocClass, TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TableCode)),
                    FK2Arg::Named(TEXT("RowName"), K2Ops::StringToName(F, KeyStr)),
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

    // 7. GetSoulUIStrings(CultureOverride) -> localized RU/EN labels
    {
        struct FLabelRow { const TCHAR* OutVar; const TCHAR* Ru; const TCHAR* En; };
        static const FLabelRow Labels[] = {
            { TEXT("ReplaceModalTitle"),   TEXT("ЛИМИТ ДУШ ЗАПОЛНЕН - ВЫБЕРИТЕ СЛОТ ДЛЯ ЗАМЕНЫ"), TEXT("SOUL CAPACITY FULL - SELECT SLOT TO REPLACE") },
            { TEXT("CancelLabel"),         TEXT("ОТМЕНА"),                                        TEXT("CANCEL") },
            { TEXT("RabbitUsePrompt"),     TEXT("Кролик (+50)"),                                  TEXT("Rabbit (+50)") },
            { TEXT("SoulDefaultPrompt"),   TEXT("Душа"),                                          TEXT("Soul") },
            { TEXT("InspectSoulPrompt"),   TEXT("Осмотреть душу"),                                TEXT("Inspect Soul") },
            { TEXT("InspectCursedPrompt"), TEXT("Осмотреть проклятую душу"),                      TEXT("Inspect Cursed Soul") },
            { TEXT("AbsorbBtnPrefix"),     TEXT("Поглотить душу ("),                              TEXT("Absorb Soul (") },
            { TEXT("AbsorbFreeLabel"),     TEXT("Поглотить душу (Бесплатно)"),                    TEXT("Absorb Soul (Free)") },
            { TEXT("NotEnoughCoinsLabel"), TEXT("Недостаточно монет"),                            TEXT("Not enough coins") },
            { TEXT("CoinsBalancePrefix"),  TEXT("Ваши монеты: "),                                 TEXT("Your coins: ") },
            { TEXT("RefuseLabel"),         TEXT("Отказаться"),                                    TEXT("Refuse") },
            { TEXT("AbsorbShortLabel"),    TEXT("Поглотить"),                                     TEXT("Absorb") },
            { TEXT("FreeShortLabel"),      TEXT("Бесплатно"),                                     TEXT("Free") },
            { TEXT("NoSlotLabel"),         TEXT("Не занимает слот"),                              TEXT("No slot used") },
            { TEXT("SlotsPrefix"),         TEXT("Слоты душ: "),                                   TEXT("Soul slots: ") },
            { TEXT("SoulsEjectedPrefix"),  TEXT("Фамм изрыгнула душ: "),                          TEXT("Femme ejected souls: ") },
            { TEXT("SoulsEjectedSub"),     TEXT("Осмотрите подсвеченные объекты в баре"),         TEXT("Inspect highlighted objects in Abyss Bar") },
            { TEXT("SoulAbsorbedSuffix"),  TEXT(" - поглощена!"),                                 TEXT(" - absorbed!") },
        };
        TArray<FK2ParamSpec> Params;
        Params.Add(FK2ParamSpec::In(TEXT("CultureOverride"), StrT));
        for (const FLabelRow& R : Labels) {
            Params.Add(FK2ParamSpec::Out(R.OutVar, StrT));
        }
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSoulUIStrings"), Diag, Params);
        FK2Val IsRu = ResolveIsRu(F, F.Param(TEXT("CultureOverride")));
        for (const FLabelRow& R : Labels) {
            F.Set(R.OutVar, K2Ops::SelectString(F, IsRu, F.Str(R.Ru), F.Str(R.En)));
        }
        F.End();
    }

    // 8. GetSoulShortEffectText(SoulRowName, CultureOverride) -> concise 2-5 word summary
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSoulShortEffectText"), Diag, {
            FK2ParamSpec::In(TEXT("SoulRowName"),     NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("ShortEffect"),    StrT),
            FK2ParamSpec::Out(TEXT("bIsPassiveSlot"), BoolT),
        });
        FK2Val IsRu = ResolveIsRu(F, F.Param(TEXT("CultureOverride")));
        auto Sel = [&](const TCHAR* RuTxt, const TCHAR* EnTxt) {
            return K2Ops::SelectString(F, IsRu, F.Str(RuTxt), F.Str(EnTxt));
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
        F.Set(TEXT("bIsPassiveSlot"), F.BoolOr(Cat == 6, Cat == 8));
        F.If(bF, [&] {
            F.If(Cat == 1, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Открыть особый напиток и карту"), TEXT("Unlock special drink & card"))); });
            F.If(Cat == 2, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Ранг особой карты +1"), TEXT("Special card rank +1"))); });
            F.If(Cat == 3, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Ранг базовых карт +1"), TEXT("Basic cards rank +1"))); });
            F.If(Cat == 4, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: выше шанс особого напитка"), TEXT("1 round: higher special drink chance"))); });
            F.If(Cat == 5, [&] {
                F.If(Alc > 0,   [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Предел опьянения +"), TEXT("1 round: Alcohol Max +")) + K2Ops::IntToString(F, Alc)); });
                F.If(Free > 0,  [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Бесплатная замена +1"), TEXT("1 round: Free reroll +1"))); });
                F.If(Mult > 1.0f, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: Монеты за победу x2"), TEXT("1 round: Victory coins x2"))); });
                F.If(Drw > 0,   [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: +1 карта, требования карт -3"), TEXT("1 round: +1 card, card req -3"))); });
                F.IfAnd({ [&] { return Off < 0; }, [&] { return Drw == 0; } }, [&] {
                    F.Set(TEXT("ShortEffect"), Sel(TEXT("На 1 раунд: требования карт -3"), TEXT("1 round: card req -3")));
                });
            });
            F.If(Cat == 6, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Пассив: Предел опьянения +"), TEXT("Passive: Alcohol Max +")) + K2Ops::IntToString(F, Alc)); });
            F.If(Cat == 7, [&] { F.Set(TEXT("ShortEffect"), Sel(TEXT("Пассив: Лимит руки +1"), TEXT("Passive: Hand Limit +1"))); });
            F.If(Cat == 8, [&] {
                F.Set(TEXT("ShortEffect"), Sel(TEXT("Проклятая: Предел +"), TEXT("Cursed: Alcohol Max +")) + K2Ops::IntToString(F, Alc) + Sel(TEXT(", Замена +1"), TEXT(", Free reroll +1")));
            });
        });
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
