#include "DGRK2Localization.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"
#include "K2CommonOps.h"

#include "DrinkableDataAsset.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRK2 {

namespace {

struct FBeerMappingRow {
    int32 Id;
    const TCHAR* Icon;
    const TCHAR* Asset;
    const TCHAR* MatchSubStr;
    int32 SpecialSkillID;
};

static const FBeerMappingRow kDGRBeers[12] = {
    { 10,  TEXT("Icons_OilyOafBrew_Label"),      TEXT("Drink_1st_OilyOafBrew"),       TEXT("OilyOaf"),        0  },
    { 20,  TEXT("Icons_GlyphidSlammer_Label"),   TEXT("Drink_1st_GlyphidSlammer"),    TEXT("GlyphidSlammer"), 0  },
    { 30,  TEXT("Icons_LeafLoverSpecial_Label"), TEXT("Drink_1st_LeafloversSpecial"), TEXT("Leaflover"),      0  },
    { 40,  TEXT("Icons_Blackout_Stout_Label"),   TEXT("Drink_2nd_BlackoutStout"),     TEXT("BlackoutStout"),  0  },
    { 50,  TEXT("Icons_WormholeSpecial_Label"),  TEXT("Drink_2nd_WormholeSpecial"),   TEXT("Wormhole"),       8  },
    { 60,  TEXT("Icons_BlackreachBlonde_Label"), TEXT("Drink_2nd_BlackreachBlonde"),  TEXT("Blackreach"),     5  },
    { 70,  TEXT("Icons_MacteraBrew_Label"),      TEXT("Drink_2nd_MacteraBrew"),       TEXT("Mactera"),        9  },
    { 80,  TEXT("Icons_FlintlockeDelight_Label"),TEXT("Drink_2nd_FlintlockesDelight"),TEXT("Flintlocke"),     6  },
    { 90,  TEXT("Icons_BurningLove_Label"),      TEXT("Drink_2nd_BurningLove"),       TEXT("BurningLove"),    4  },
    { 100, TEXT("Icons_RandoWeisser_Label"),     TEXT("Drink_2nd_RandoWeisser"),      TEXT("RandoWeisser"),   10 },
    { 110, TEXT("Icons_Malt_Rockbearer_Label"),  TEXT("Drink_2nd_MaltRockbearer"),    TEXT("MaltRockbearer"), 7  },
    { 120, TEXT("Icons_BlacklockLager_Label"),   TEXT("Drink_2nd_BlacklockLager"),    TEXT("BlacklockLager"), 0  },
};

} // namespace

UBlueprint* BuildLocalizationLibrary(FString& OutErr) {
    UDataTable* LocBarFemmeDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Bar_Femme.DT_DGR_Loc_Bar_Femme"), OutErr);
    UDataTable* LocBattleDT   = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Battle.DT_DGR_Loc_Battle"), OutErr);
    UDataTable* LocDrinkDT    = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Drink.DT_DGR_Loc_Drink"), OutErr);
    UDataTable* LocTrickDT    = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Trick.DT_DGR_Loc_Trick"), OutErr);
    UDataTable* LocFamRuleDT  = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_FamRule.DT_DGR_Loc_FamRule"), OutErr);
    UDataTable* LocUIDT       = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_UI.DT_DGR_Loc_UI"), OutErr);
    UDataTable* LocSystemDT   = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_System.DT_DGR_Loc_System"), OutErr);
    UDataTable* LocHelpDT     = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Help.DT_DGR_Loc_Help"), OutErr);
    UDataTable* LocBarSoulsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Bar_Souls.DT_DGR_Loc_Bar_Souls"), OutErr);
    UDataTable* LocSoulsSkDT  = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_SoulsSkill.DT_DGR_Loc_SoulsSkill"), OutErr);
    UDataTable* LocItemDT     = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_Item.DT_DGR_Loc_Item"), OutErr);
    UDataTable* LocBarTalkDT  = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Loc_BarTalk.DT_DGR_Loc_BarTalk"), OutErr);
    UDataTable* DrinksDT      = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"), OutErr);
    UDataTable* SkillCardsDT  = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_SkillCards.DT_DGR_SkillCards"), OutErr);
    UDataTable* FamTricksDT   = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamTricks.DT_DGR_FamTricks"), OutErr);
    if (!LocBarFemmeDT || !LocBattleDT || !LocDrinkDT || !LocTrickDT || !LocFamRuleDT ||
        !LocUIDT || !LocSystemDT || !LocHelpDT || !LocBarSoulsDT || !LocSoulsSkDT || !LocItemDT || !LocBarTalkDT ||
        !DrinksDT || !SkillCardsDT || !FamTricksDT) {
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BPFL_DGR_Localization"),
        UBlueprintFunctionLibrary::StaticClass(), Diag, BPTYPE_FunctionLibrary);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType NameT = FK2Emitter::PinName();

    // 1. ResolveDGRLocale(InCulture: FString) -> (LocaleColumn: FString) [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveDGRLocale"), Diag, {
            FK2ParamSpec::In(TEXT("InCulture"), StrT),
            FK2ParamSpec::Out(TEXT("LocaleColumn"), StrT),
        }, nullptr, UEdGraphSchema_K2::PN_ReturnValue, FUNC_BlueprintPure);
        F.DeclareLocal(TEXT("Cult"), StrT);
        F.IfElse(K2Ops::StringLength(F, F.Param(TEXT("InCulture"))) > 0, [&] {
            F.Set(TEXT("Cult"), F.Param(TEXT("InCulture")));
        }, [&] {
            F.Set(TEXT("Cult"), F.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture")));
        });
        F.Set(TEXT("LocaleColumn"), TEXT("en"));
        struct FCultureMapping { const TCHAR* Culture; const TCHAR* Column; };
        static const FCultureMapping Mappings[] = {
            { TEXT("en"), TEXT("en") }, { TEXT("en-drg"), TEXT("en") }, { TEXT("ja"), TEXT("ja") },
            { TEXT("ko"), TEXT("ko") }, { TEXT("ru"), TEXT("ru") }, { TEXT("fr"), TEXT("fr") },
            { TEXT("de"), TEXT("de") }, { TEXT("es-ES"), TEXT("es") }, { TEXT("es"), TEXT("es") },
            { TEXT("es-419"), TEXT("es_419") }, { TEXT("it"), TEXT("it") }, { TEXT("pt-BR"), TEXT("pt_br") },
            { TEXT("pl"), TEXT("pl") }, { TEXT("tr"), TEXT("tr") }, { TEXT("zh-CN"), TEXT("zh_hans") },
            { TEXT("zh-Hans"), TEXT("zh_hans") }, { TEXT("zh-TW"), TEXT("zh_hant") }, { TEXT("zh-Hant"), TEXT("zh_hant") },
            { TEXT("th"), TEXT("th") },
        };
        for (const FCultureMapping& M : Mappings) {
            F.If(K2Ops::StringEqualsIgnoreCase(F, F.Var(TEXT("Cult")), F.Str(M.Culture)), [&] {
                F.Set(TEXT("LocaleColumn"), M.Column);
            });
        }
        F.End();
    }

    // 2. 12 per-table lookup helpers
    struct FTableEntry { const TCHAR* Code; const TCHAR* FnName; UDataTable* DT; };
    const TArray<FTableEntry> LocTables = {
        { TEXT("Bar_Femme"),  TEXT("LookupLoc_BarFemme"),   LocBarFemmeDT },
        { TEXT("Battle"),     TEXT("LookupLoc_Battle"),     LocBattleDT },
        { TEXT("Drink"),      TEXT("LookupLoc_Drink"),      LocDrinkDT },
        { TEXT("Trick"),      TEXT("LookupLoc_Trick"),      LocTrickDT },
        { TEXT("FamRule"),    TEXT("LookupLoc_FamRule"),    LocFamRuleDT },
        { TEXT("UI"),         TEXT("LookupLoc_UI"),         LocUIDT },
        { TEXT("System"),     TEXT("LookupLoc_System"),     LocSystemDT },
        { TEXT("Help"),       TEXT("LookupLoc_Help"),       LocHelpDT },
        { TEXT("Bar_Souls"),  TEXT("LookupLoc_BarSouls"),   LocBarSoulsDT },
        { TEXT("SoulsSkill"), TEXT("LookupLoc_SoulsSkill"), LocSoulsSkDT },
        { TEXT("Item"),       TEXT("LookupLoc_Item"),       LocItemDT },
        { TEXT("BarTalk"),    TEXT("LookupLoc_BarTalk"),    LocBarTalkDT },
    };
    static const TCHAR* NonEnCols[] = {
        TEXT("ru"), TEXT("ja"), TEXT("zh_hans"), TEXT("zh_hant"), TEXT("ko"),
        TEXT("fr"), TEXT("de"), TEXT("pl"), TEXT("pt_br"), TEXT("es"),
        TEXT("es_419"), TEXT("it"), TEXT("tr"), TEXT("th")
    };
    for (const FTableEntry& TE : LocTables) {
        FK2Builder F = FK2Builder::BeginFunction(BP, TE.FnName, Diag, {
            FK2ParamSpec::In(TEXT("RowName"),        NameT),
            FK2ParamSpec::In(TEXT("LocaleCol"),      StrT),
            FK2ParamSpec::Out(TEXT("bFound"),        BoolT),
            FK2ParamSpec::Out(TEXT("LocalizedText"), StrT),
        });
        F.Set(TEXT("bFound"), false);
        F.Set(TEXT("LocalizedText"), TEXT(""));
        F.TryRow(TE.DT, F.Param(TEXT("RowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"), true);
            F.Set(TEXT("LocalizedText"), Row.Field(TEXT("en")));
            for (const TCHAR* C : NonEnCols) {
                F.If(K2Ops::StringEqualsIgnoreCase(F, F.Param(TEXT("LocaleCol")), F.Str(C)), [&] {
                    FK2Val Val = Row.Field(C);
                    F.If(K2Ops::StringLength(F, Val) > 0, [&] { F.Set(TEXT("LocalizedText"), Val); });
                });
            }
        });
        F.End();
    }

    // 3. GetLocalizedRowFromTable(TableCode, RowName, CultureOverride) -> (bFound, LocalizedText)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetLocalizedRowFromTable"), Diag, {
            FK2ParamSpec::In(TEXT("TableCode"),       NameT),
            FK2ParamSpec::In(TEXT("RowName"),         NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("bFound"),         BoolT),
            FK2ParamSpec::Out(TEXT("LocalizedText"),  StrT),
        });
        F.Set(TEXT("bFound"), false);
        F.Set(TEXT("LocalizedText"), TEXT(""));
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        for (const FTableEntry& TE : LocTables) {
            F.If(F.Param(TEXT("TableCode")) == F.Name(TE.Code), [&] {
                FK2Val Ok, Txt;
                F.SelfCall(TE.FnName, {
                    FK2Arg::Named(TEXT("RowName"),   F.Param(TEXT("RowName"))),
                    FK2Arg::Named(TEXT("LocaleCol"), Col),
                    FK2Arg::Out(Ok,  TEXT("bFound")),
                    FK2Arg::Out(Txt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("bFound"), Ok);
                F.Set(TEXT("LocalizedText"), Txt);
            });
        }
        // Normalize CJK/Unicode Roman numeral glyphs (U+2160..U+2164) unsupported by Amarante/Oswald fonts to ASCII
        F.If(F.Var(TEXT("bFound")), [&] {
            struct FRomanFix { const TCHAR* Uni; const TCHAR* Ascii; };
            static const FRomanFix Fixes[] = {
                { TEXT("\u2160"), TEXT("I") }, { TEXT("\u2161"), TEXT("II") }, { TEXT("\u2162"), TEXT("III") },
                { TEXT("\u2163"), TEXT("IV") }, { TEXT("\u2164"), TEXT("V") },
            };
            for (const FRomanFix& RF : Fixes) {
                F.Set(TEXT("LocalizedText"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                    F.Var(TEXT("LocalizedText")), F.Str(RF.Uni), F.Str(RF.Ascii),
                }));
            }
        });
        F.End();
    }

    // 4. GetBattleOrBarText(RowName, CultureOverride) -> (LocalizedText)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetBattleOrBarText"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"),         NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("LocalizedText"),  StrT),
        });
        F.Set(TEXT("LocalizedText"), TEXT(""));
        FK2Val OkB, TxtB;
        F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
            FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Battle"))),
            FK2Arg::Named(TEXT("RowName"),         F.Param(TEXT("RowName"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(OkB,  TEXT("bFound")),
            FK2Arg::Out(TxtB, TEXT("LocalizedText")),
        });
        F.IfElse(OkB, [&] {
            F.Set(TEXT("LocalizedText"), TxtB);
        }, [&] {
            FK2Val OkBar, TxtBar;
            F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Bar_Femme"))),
                FK2Arg::Named(TEXT("RowName"),         F.Param(TEXT("RowName"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                FK2Arg::Out(OkBar,  TEXT("bFound")),
                FK2Arg::Out(TxtBar, TEXT("LocalizedText")),
            });
            F.IfElse(OkBar, [&] {
                F.Set(TEXT("LocalizedText"), TxtBar);
            }, [&] {
                F.Print(F.Str(TEXT("[DGR_MOD] ERROR: Missing Loc row: ")) + K2Ops::NameToString(F, F.Param(TEXT("RowName"))), false);
            });
        });
        F.End();
    }

    // 5. GetDrinkDisplayInfo(DrinkID, CultureOverride) -> (Name, Description, IconPath, Alcohol)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetDrinkDisplayInfo"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"),         IntT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("Name"),           StrT),
            FK2ParamSpec::Out(TEXT("Description"),    StrT),
            FK2ParamSpec::Out(TEXT("IconPath"),       StrT),
            FK2ParamSpec::Out(TEXT("Alcohol"),        IntT),
        });
        F.Set(TEXT("Name"),        TEXT(""));
        F.Set(TEXT("Description"), TEXT(""));
        F.Set(TEXT("IconPath"),    TEXT(""));
        F.Set(TEXT("Alcohol"),     0);
        F.If(F.Param(TEXT("DrinkID")) > 0, [&] {
            F.TryRow(DrinksDT, K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_Drink_"), F.Param(TEXT("DrinkID"))), [&](const FK2Val& Row) {
                F.Set(TEXT("Name"),    Row.Field(TEXT("DRGBeerName")));
                F.Set(TEXT("Alcohol"), Row.Field(TEXT("Alcohol")));

                F.Local(TEXT("DrPath"), F.Str(TEXT("")));
                for (const FBeerMappingRow& B : kDGRBeers) {
                    F.If(F.Param(TEXT("DrinkID")) == B.Id, [&] {
                        F.Set(TEXT("IconPath"), F.Str(FString::Printf(TEXT("/Game/GameElements/Bar/Assets/%s.%s"), B.Icon, B.Icon)));
                        F.Set(TEXT("DrPath"),   F.Str(FString::Printf(TEXT("/Game/GameElements/Bar/Drinkables/%s.%s"), B.Asset, B.Asset)));
                    });
                }
                F.If(K2Ops::StringLength(F, F.Var(TEXT("DrPath"))) > 0, [&] {
                    FK2Val DA = F.LoadAsset(F.Var(TEXT("DrPath")), UDrinkableDataAsset::StaticClass());
                    F.If(DA.IsValidObj(), [&] {
                        FK2Val LocS = K2Ops::TextToString(F, F.ExtGet(DA, UDrinkableDataAsset::StaticClass(), TEXT("DrinkableName")));
                        F.If(K2Ops::StringLength(F, LocS) > 0, [&] { F.Set(TEXT("Name"), LocS); });
                        FK2Val DescS = K2Ops::TextToString(F, F.ExtGet(DA, UDrinkableDataAsset::StaticClass(), TEXT("DrinkableDescription")));
                        F.If(K2Ops::StringLength(F, DescS) > 0, [&] { F.Set(TEXT("Description"), DescS); });
                    });
                });
            });
        });
        F.End();
    }

    // 6. GetSkillCardDisplayInfo(SkillID, Rank, CultureOverride) -> (Name, Desc, IconPath, BaseReqAlcohol)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetSkillCardDisplayInfo"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"),         IntT),
            FK2ParamSpec::In(TEXT("Rank"),            IntT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("Name"),           StrT),
            FK2ParamSpec::Out(TEXT("Desc"),           StrT),
            FK2ParamSpec::Out(TEXT("IconPath"),       StrT),
            FK2ParamSpec::Out(TEXT("BaseReqAlcohol"), IntT),
        });
        F.Set(TEXT("Name"),           TEXT(""));
        F.Set(TEXT("Desc"),           TEXT(""));
        F.Set(TEXT("IconPath"),       TEXT(""));
        F.Set(TEXT("BaseReqAlcohol"), 0);
        F.If(F.Param(TEXT("SkillID")) > 0, [&] {
            FK2Val Rank = K2Ops::ClampInt(F, F.Param(TEXT("Rank")), F.Int(1), F.Int(4));
            F.TryRow(SkillCardsDT, K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_SkillItemV2_"), F.Param(TEXT("SkillID"))), [&](const FK2Val& Row) {
                FK2Val LK = Row.Field(TEXT("LocKey"));
                F.Set(TEXT("IconPath"), K2Ops::SelectString(F, Rank == 2, Row.Field(TEXT("IconR2")),
                    K2Ops::SelectString(F, Rank == 3, Row.Field(TEXT("IconR3")),
                        K2Ops::SelectString(F, Rank == 4, Row.Field(TEXT("IconR4")), Row.Field(TEXT("IconR1"))))));
                F.Set(TEXT("BaseReqAlcohol"), K2Ops::SelectInt(F, Rank == 2, Row.Field(TEXT("RankReqR2")),
                    K2Ops::SelectInt(F, Rank == 3, Row.Field(TEXT("RankReqR3")),
                        K2Ops::SelectInt(F, Rank == 4, Row.Field(TEXT("RankReqR4")), Row.Field(TEXT("RankReqR1"))))));
                FK2Val NmTxt, DsTxt;
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Trick"))),
                    FK2Arg::Named(TEXT("RowName"),         K2Ops::StringToName(F, LK)),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(NmTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Name"), NmTxt);

                FK2Val IsPass  = K2Ops::StringContains(F, LK, F.Str(TEXT("_00_")));
                FK2Val PassKey = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), { LK, F.Str(TEXT("_00_")), F.Str(TEXT("_")) });
                FK2Val ActKey  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), { LK, F.Int(3) })
                               + F.Str(TEXT("_0")) + K2Ops::IntToString(F, Rank);
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("Trick"))),
                    FK2Arg::Named(TEXT("RowName"),         K2Ops::StringToName(F, K2Ops::SelectString(F, IsPass, PassKey, ActKey))),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(DsTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Desc"), DsTxt);
            });
        });
        F.End();
    }

    // 7. GetFamTrickDisplayInfo(TrickID, CultureOverride) -> (Name, Desc, IconPath, CutInCategory)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetFamTrickDisplayInfo"), Diag, {
            FK2ParamSpec::In(TEXT("TrickID"),         IntT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("Name"),           StrT),
            FK2ParamSpec::Out(TEXT("Desc"),           StrT),
            FK2ParamSpec::Out(TEXT("IconPath"),       StrT),
            FK2ParamSpec::Out(TEXT("CutInCategory"),  StrT),
        });
        F.Set(TEXT("Name"),          TEXT(""));
        F.Set(TEXT("Desc"),          TEXT(""));
        F.Set(TEXT("IconPath"),      TEXT(""));
        F.Set(TEXT("CutInCategory"), TEXT(""));
        F.If(F.Param(TEXT("TrickID")) > 0, [&] {
            F.TryRow(FamTricksDT, K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_FamSkillItem_"), F.Param(TEXT("TrickID"))), [&](const FK2Val& Row) {
                FK2Val LK = Row.Field(TEXT("LocKey"));
                F.Set(TEXT("IconPath"),      Row.Field(TEXT("IconTexture")));
                F.Set(TEXT("CutInCategory"), Row.Field(TEXT("CutInCategory")));
                FK2Val NmTxt, DsTxt;
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("FamRule"))),
                    FK2Arg::Named(TEXT("RowName"),         K2Ops::StringToName(F, LK)),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(NmTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Name"), NmTxt);
                FK2Val DescKey = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), { LK, F.Int(3) }) + F.Str(TEXT("_01"));
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"),       F.Name(TEXT("FamRule"))),
                    FK2Arg::Named(TEXT("RowName"),         K2Ops::StringToName(F, DescKey)),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(DsTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Desc"), DsTxt);
            });
        });
        F.End();
    }

    struct FLocalizedPair { const TCHAR* Key; const TCHAR* Ru; const TCHAR* En; };
    auto EmitLocalizedBundle = [&](const TCHAR* FuncName, const FLocalizedPair* Pairs, int32 Count) {
        TArray<FK2ParamSpec> Params;
        Params.Add(FK2ParamSpec::In(TEXT("CultureOverride"), StrT));
        for (int32 i = 0; i < Count; ++i) {
            Params.Add(FK2ParamSpec::Out(Pairs[i].Key, StrT));
        }
        FK2Builder F = FK2Builder::BeginFunction(BP, FuncName, Diag, Params);
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = K2Ops::StringEqualsIgnoreCase(F, Col, F.Str(TEXT("ru")));
        for (int32 i = 0; i < Count; ++i) {
            F.Set(Pairs[i].Key, K2Ops::SelectString(F, IsRu, F.Str(Pairs[i].Ru), F.Str(Pairs[i].En)));
        }
        F.End();
    };

    // 8. GetBarMenuStrings(CultureOverride) -> 52 localized RU/EN UI strings
    static const FLocalizedPair BarStrs[] = {
        { TEXT("StartGameLabel"),          TEXT("Начать игру"),                 TEXT("Start Game") },
        { TEXT("ContinuePrefix"),          TEXT("Продолжить игру ("),           TEXT("Continue Game (") },
        { TEXT("LevelShort"),              TEXT("Ур. "),                        TEXT("Lv. ") },
        { TEXT("RoundShort"),              TEXT(", Раунд "),                    TEXT(", Round ") },
        { TEXT("HardModeLabel"),           TEXT("Сложный режим (x1.5 / x1.25)"),TEXT("Hard Mode (x1.5 / x1.25)") },
        { TEXT("CashOutIdleLabel"),        TEXT("Обналичить монеты ада"),       TEXT("Cash Out Hell Coins") },
        { TEXT("CashOutPrefix"),           TEXT("Обналичить: "),                TEXT("Cash Out: ") },
        { TEXT("CoinsShort"),              TEXT(" мон. (x"),                    TEXT(" coins (x") },
        { TEXT("CreditsSuffix"),           TEXT(" кр."),                        TEXT(" cr.") },
        { TEXT("WaitingDwarfLabel"),       TEXT("Ожидание игрока..."),          TEXT("Waiting for dwarf...") },
        { TEXT("NoTricksLabel"),           TEXT("Трюки: нет"),                  TEXT("Tricks: none") },
        { TEXT("EmptyHandLabel"),          TEXT("Карт нет"),                    TEXT("No cards") },
        { TEXT("SoulsLabel"),              TEXT("Души"),                        TEXT("Souls") },
        { TEXT("CoinFlipLabel"),           TEXT("Монетка"),                     TEXT("Coin Flip") },
        { TEXT("HeavenLabel"),             TEXT("РАЙ"),                         TEXT("HEAVEN") },
        { TEXT("HellLabel"),               TEXT("АД"),                          TEXT("HELL") },
        { TEXT("CounterUsePrompt"),        TEXT("Сесть за стойку / Продолжить игру"), TEXT("Sit at Counter / Continue Game") },
        { TEXT("FemmeLabel"),              TEXT("Фамм: "),                      TEXT("Femme: ") },
        { TEXT("FemmeSpeakerName"),        TEXT("Фамм"),                        TEXT("Femme") },
        { TEXT("PlayBoardLabel"),          TEXT("Играть"),                      TEXT("Play") },
        { TEXT("RerollBoardLabel"),        TEXT("Замена"),                      TEXT("Reroll") },
        { TEXT("PickShotLabel"),           TEXT("Сыграть"),                     TEXT("Pick a Shot") },
        { TEXT("StandUpLabel"),            TEXT("Встать [ESC]"),                TEXT("Stand Up [ESC]") },
        { TEXT("StopGameLabel"),           TEXT("Завершить"),                   TEXT("Stop Game") },
        { TEXT("StopCoinLabel"),           TEXT("Остановить [Space]"),          TEXT("Stop [Space]") },
        { TEXT("AcceptRuleLabel"),         TEXT("Принять"),                     TEXT("Accept") },
        { TEXT("RerollRuleLabel"),         TEXT("Заменить"),                    TEXT("Change") },
        { TEXT("HintPhase1"),              TEXT("Запомните стопки: Играть или Замена"), TEXT("Memorize shots: Play or Reroll") },
        { TEXT("CardRequiredAlcoholLabel"),TEXT("Требуемое опьянение: "),       TEXT("Required intoxication: ") },
        { TEXT("HintPhase3"),              TEXT("Сыграйте карту или перейдите к выбору стопки"), TEXT("Play a card or pick a shot") },
        { TEXT("HintPhase3Target"),        TEXT("Кликните по стопке на стойке для карты"), TEXT("Click a shot on the counter for the card") },
        { TEXT("HintPhase4"),              TEXT("Остановите монетку [Space]"),  TEXT("Stop the coin [Space]") },
        { TEXT("HintPhase5"),              TEXT("Наведите на стопку и кликните"), TEXT("Hover and click a shot") },
        { TEXT("HintPhase5TwoHands"),      TEXT("Выберите две стопки на стойке"), TEXT("Pick two shots") },
        { TEXT("HintPhase10"),             TEXT("Фамм предлагает трюк"),        TEXT("Femme proposes a trick") },
        { TEXT("IWShortLabel"),            TEXT("ЖВ "),                         TEXT("IW ") },
        { TEXT("ConfirmStopTitle"),        TEXT("Точно завершить игру?\nБудет объявлена ничья и произойдёт сброс до Раунда 1 текущего уровня"), TEXT("End the game?\nA draw will be declared and progress will reset to Round 1 of the current level") },
        { TEXT("ConfirmYesLabel"),         TEXT("Да"),                          TEXT("Yes") },
        { TEXT("ConfirmNoLabel"),          TEXT("Нет"),                         TEXT("No") },
        { TEXT("LiverLevelPrefix"),        TEXT("Уровень печени: "),            TEXT("Liver Level: ") },
        { TEXT("MaxLabel"),                TEXT("MAX"),                         TEXT("MAX") },
        { TEXT("MetaAlcPrefix"),           TEXT("Опьянение: "),                 TEXT("Alcohol Max: ") },
        { TEXT("MetaHandPrefix"),          TEXT("Рука: "),                      TEXT("Hand: ") },
        { TEXT("MetaTricksPrefix"),        TEXT("Трюки: "),                     TEXT("Tricks: ") },
        { TEXT("MetaIWPrefix"),            TEXT("Железная воля: "),             TEXT("Iron Will: ") },
        { TEXT("MetaCoinsPrefix"),         TEXT("Монеты: "),                    TEXT("Coins: ") },
        { TEXT("MetaSoulsPrefix"),         TEXT("Души: "),                      TEXT("Souls: ") },
        { TEXT("HandLimitExceeded"),       TEXT("Превышен лимит руки"),         TEXT("Hand Size Limit Exceeded") },
        { TEXT("DiscardBtn"),              TEXT("Сбросить"),                    TEXT("Discard") },
        { TEXT("DrawRestartLabel"),        TEXT("Начать заново"),               TEXT("Restart Round") },
        { TEXT("DrawContinueLaterLabel"),  TEXT("Продолжить позже"),            TEXT("Continue Later") },
        { TEXT("HintPhase13"),             TEXT("Ничья! Начать раунд заново или продолжить позже?"), TEXT("Draw! Restart round or continue later?") },
    };
    EmitLocalizedBundle(TEXT("GetBarMenuStrings"), BarStrs, UE_ARRAY_COUNT(BarStrs));

    // 9. GetLevelUpToastStrings(CultureOverride) -> 6 localized RU/EN toast strings
    static const FLocalizedPair ToastStrs[] = {
        { TEXT("HeaderPrefix"),   TEXT("ПОВЫШЕНИЕ УРОВНЯ: "), TEXT("LEVEL UP: ") },
        { TEXT("AlcMaxLabel"),    TEXT("Предел опьянения: "), TEXT("Max Intoxication: ") },
        { TEXT("HandLimitLabel"), TEXT("Лимит руки: "),       TEXT("Hand Limit: ") },
        { TEXT("TricksLabel"),    TEXT("Трюки: "),            TEXT("Tricks: ") },
        { TEXT("IronWillLabel"),  TEXT("Железная воля: "),    TEXT("Iron Will: ") },
        { TEXT("SoulCapLabel"),   TEXT("Вместимость душ: "),  TEXT("Soul Capacity: ") },
    };
    EmitLocalizedBundle(TEXT("GetLevelUpToastStrings"), ToastStrs, UE_ARRAY_COUNT(ToastStrs));

    // 10. GetV11UIStrings(CultureOverride) -> localized RU/EN strings for bar menu extensions, resource tooltip & help drawer
    static const FLocalizedPair V11Strs[] = {
        { TEXT("SpaceRigResetWarning"),  TEXT("Внимание: пересоздание Space Rig сбрасывает прогресс и монеты мода"), TEXT("Note: Reloading Space Rig resets mod progress and Hell Coins") },
        { TEXT("TopBarCoinsTooltip"),    TEXT("Монеты ада AGR (сбрасываются при пересоздании Space Rig)"),           TEXT("AGR Hell Coins (reset on Space Rig reload)") },
        { TEXT("DrinkCardHeader"),       TEXT("В РУЛЕТКЕ AGR"),                                                      TEXT("IN AGR ROULETTE") },
        { TEXT("DrinkCardAlcPrefix"),    TEXT("Опьянение: "),                                                        TEXT("Intoxication: ") },
        { TEXT("DrinkCardFollowFemme"),  TEXT("как у Фамм"),                                                         TEXT("matches Femme") },
        { TEXT("BasePoolCardsTitle"),    TEXT("Базовые карты трюков"),                                               TEXT("Core Trick Cards") },
        { TEXT("BasePoolCardsDesc"),     TEXT("70% Проверка (открыть стопку) · 20% В две руки (2 стопки) · 10% Охлаждение (-2)"), TEXT("70% Check (reveal shot) · 20% Two Hands (2 shots) · 10% Cool Off (-2)") },
        { TEXT("SpecialCardPrefix"),     TEXT("Особая карта: "),                                                     TEXT("Special Card: ") },
        { TEXT("HelpDrawerTitle"),       TEXT("СПРАВКА И ПРАВИЛА AGR"),                                              TEXT("AGR HELP & RULES") },
        { TEXT("HelpCloseLabel"),        TEXT("Закрыть [ESC]"),                                                      TEXT("Close [ESC]") },
        { TEXT("HelpResetSectionTitle"), TEXT("Прогресс, монеты и Space Rig"),                                       TEXT("Progress, Coins & Space Rig") },
        { TEXT("HelpResetSectionBody"),     TEXT("Прогресс, уровень печени, души и монеты ада хранятся в текущем Space Rig и сбрасываются при его пересоздании. Обналичивайте монеты ада в кредиты DRG в меню бара!"), TEXT("Progress, liver level, souls, and Hell Coins persist only in the current Space Rig and reset when it reloads. Cash out Hell Coins into DRG credits at the bar menu!") },
        { TEXT("CardCostPrefix"),           TEXT("\nСтоимость: "),                                                       TEXT("\nCost: ") },
        { TEXT("CardNotEnoughCoinsPrefix"), TEXT("\nНе хватает монет: "),                                                TEXT("\nNot enough coins: ") },
        { TEXT("SurrenderPrompt"),          TEXT("СДАТЬСЯ"),                                                             TEXT("SURRENDER RUN") },
        { TEXT("SurrenderBtn"),             TEXT("СДАТЬСЯ"),                                                             TEXT("SURRENDER") },
    };
    EmitLocalizedBundle(TEXT("GetV11UIStrings"), V11Strs, UE_ARRAY_COUNT(V11Strs));

    // 10b. LocalizeSystemNotice(InNotice, CultureOverride) -> translates Russian runtime bar notices for non-RU clients
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("LocalizeSystemNotice"), Diag, {
            FK2ParamSpec::In(TEXT("InNotice"),        StrT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("LocalizedNotice"), StrT),
        });
        F.Set(TEXT("LocalizedNotice"), F.Param(TEXT("InNotice")));
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        F.If(!K2Ops::StringEqualsIgnoreCase(F, Col, F.Str(TEXT("ru"))), [&] {
            FK2Val S = F.Param(TEXT("InNotice"));
            struct FNoticeMap { const TCHAR* RuSub; const TCHAR* EnFull; };
            static const FNoticeMap Maps[] = {
                { TEXT("Дождитесь окончания разлива"),  TEXT("Wait for beer pouring to finish") },
                { TEXT("Инициализация профиля"),        TEXT("Initializing profile, please try again") },
                { TEXT("Профиль ещё не зарегистрирован"), TEXT("Profile not registered yet, please retry") },
                { TEXT("Менеджер игры недоступен"),     TEXT("Game manager unavailable — entry fee refunded") },
                { TEXT("Ошибка регистрации профиля"),   TEXT("Profile registration error — entry fee refunded") },
                { TEXT("Ошибка оплаты входа"),          TEXT("Entry payment error (SaveGame unavailable)") },
                { TEXT("Ошибка начисления кредитов"),   TEXT("Credits payout error") },
            };
            F.If(K2Ops::StringContains(F, S, F.Str(TEXT("Недостаточно кредитов (нужно "))), [&] {
                F.Set(TEXT("LocalizedNotice"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                    FK2Arg::Named(TEXT("SourceString"), S),
                    FK2Arg::Named(TEXT("From"), F.Str(TEXT("Недостаточно кредитов (нужно "))),
                    FK2Arg::Named(TEXT("To"),   F.Str(TEXT("Not enough credits (need "))),
                }));
            });
            for (const FNoticeMap& M : Maps) {
                F.If(K2Ops::StringContains(F, S, F.Str(M.RuSub)), [&] {
                    F.Set(TEXT("LocalizedNotice"), F.Str(M.EnFull));
                });
            }
        });
        F.End();
    }

    // 11. GetBarDrinkCardMapping(DrinkAssetName, CultureOverride) -> DGR roulette drink & trick card mapping for DRG bar menu
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetBarDrinkCardMapping"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkAssetName"),  StrT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("bIsDGRDrink"),    BoolT),
            FK2ParamSpec::Out(TEXT("DrinkID"),        IntT),
            FK2ParamSpec::Out(TEXT("AlcoholText"),    StrT),
            FK2ParamSpec::Out(TEXT("SpecialSkillID"), IntT),
            FK2ParamSpec::Out(TEXT("CardName"),       StrT),
            FK2ParamSpec::Out(TEXT("CardDesc"),       StrT),
            FK2ParamSpec::Out(TEXT("CardIconPath"),   StrT),
        });
        F.Set(TEXT("bIsDGRDrink"),    false);
        F.Set(TEXT("DrinkID"),        0);
        F.Set(TEXT("AlcoholText"),    TEXT(""));
        F.Set(TEXT("SpecialSkillID"), 0);
        F.Set(TEXT("CardName"),       TEXT(""));
        F.Set(TEXT("CardDesc"),       TEXT(""));
        F.Set(TEXT("CardIconPath"),   TEXT(""));

        FK2Val InName = F.Param(TEXT("DrinkAssetName"));
        F.If(K2Ops::StringLength(F, InName) > 0, [&] {
            F.Local(TEXT("L_DID"), F.Int(0));
            F.Local(TEXT("L_SID"), F.Int(0));
            for (const FBeerMappingRow& S : kDGRBeers) {
                F.If(K2Ops::StringContains(F, InName, F.Str(S.MatchSubStr)), [&] {
                    F.Set(TEXT("L_DID"), S.Id);
                    F.Set(TEXT("L_SID"), S.SpecialSkillID);
                });
            }
            F.If(F.Var(TEXT("L_DID")) > 0, [&] {
                F.Set(TEXT("bIsDGRDrink"),    true);
                F.Set(TEXT("DrinkID"),        F.Var(TEXT("L_DID")));
                F.Set(TEXT("SpecialSkillID"), F.Var(TEXT("L_SID")));

                FK2Val FollowStr, BaseTitle, BaseDesc, SpecPref;
                F.SelfCall(TEXT("GetV11UIStrings"), {
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(FollowStr, TEXT("DrinkCardFollowFemme")),
                    FK2Arg::Out(BaseTitle, TEXT("BasePoolCardsTitle")),
                    FK2Arg::Out(BaseDesc,  TEXT("BasePoolCardsDesc")),
                    FK2Arg::Out(SpecPref,  TEXT("SpecialCardPrefix")),
                });

                F.TryRow(DrinksDT, K2Ops::MakeZeroPaddedRowName(F, TEXT("DA_Drink_"), F.Var(TEXT("L_DID"))), [&](const FK2Val& Row) {
                    FK2Val Alc = Row.Field(TEXT("Alcohol"));
                    FK2Val AlcSigned = K2Ops::SelectString(F, Alc >= 0, F.Str(TEXT("+")) + K2Ops::IntToString(F, Alc), K2Ops::IntToString(F, Alc));
                    F.Set(TEXT("AlcoholText"), K2Ops::SelectString(F, F.Var(TEXT("L_DID")) == 120, FollowStr, AlcSigned));
                });

                F.IfElse(F.Var(TEXT("L_SID")) > 0, [&] {
                    FK2Val CN, CD, CI;
                    F.SelfCall(TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"),         F.Var(TEXT("L_SID"))),
                        FK2Arg::Named(TEXT("Rank"),            F.Int(1)),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                        FK2Arg::Out(CN, TEXT("Name")),
                        FK2Arg::Out(CD, TEXT("Desc")),
                        FK2Arg::Out(CI, TEXT("IconPath")),
                    });
                    F.Set(TEXT("CardName"),     SpecPref + CN);
                    F.Set(TEXT("CardDesc"),     CD);
                    F.Set(TEXT("CardIconPath"), CI);
                }, [&] {
                    FK2Val CI1;
                    F.SelfCall(TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"),         F.Int(1)),
                        FK2Arg::Named(TEXT("Rank"),            F.Int(1)),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                        FK2Arg::Out(CI1, TEXT("IconPath")),
                    });
                    F.Set(TEXT("CardName"),     BaseTitle);
                    F.Set(TEXT("CardDesc"),     BaseDesc);
                    F.Set(TEXT("CardIconPath"), CI1);
                });
            });
        });
        F.End();
    }

    // 12. GetDrinkCardTooltipByID(DrinkID, CultureOverride) -> SSOT beer description + mapped card for HUD glass hover
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetDrinkCardTooltipByID"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"),         IntT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("bFound"),         BoolT),
            FK2ParamSpec::Out(TEXT("DrinkName"),      StrT),
            FK2ParamSpec::Out(TEXT("DrinkDesc"),      StrT),
            FK2ParamSpec::Out(TEXT("AlcoholText"),    StrT),
            FK2ParamSpec::Out(TEXT("CardName"),       StrT),
            FK2ParamSpec::Out(TEXT("CardDesc"),       StrT),
        });
        F.Set(TEXT("bFound"),      false);
        F.Set(TEXT("DrinkName"),   TEXT(""));
        F.Set(TEXT("DrinkDesc"),   TEXT(""));
        F.Set(TEXT("AlcoholText"), TEXT(""));
        F.Set(TEXT("CardName"),    TEXT(""));
        F.Set(TEXT("CardDesc"),    TEXT(""));

        FK2Val InID = F.Param(TEXT("DrinkID"));
        F.If(InID > 0, [&] {
            F.Local(TEXT("L_MatchAsset"), F.Str(TEXT("")));
            for (const FBeerMappingRow& B : kDGRBeers) {
                F.If(InID == B.Id, [&] { F.Set(TEXT("L_MatchAsset"), B.Asset); });
            }
            F.If(K2Ops::StringLength(F, F.Var(TEXT("L_MatchAsset"))) > 0, [&] {
                FK2Val DN, DD;
                F.SelfCall(TEXT("GetDrinkDisplayInfo"), {
                    FK2Arg::Named(TEXT("DrinkID"),         InID),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(DN, TEXT("Name")),
                    FK2Arg::Out(DD, TEXT("Description")),
                });
                FK2Val IsDGR, AlcT, CN, CD;
                F.SelfCall(TEXT("GetBarDrinkCardMapping"), {
                    FK2Arg::Named(TEXT("DrinkAssetName"),  F.Var(TEXT("L_MatchAsset"))),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(IsDGR, TEXT("bIsDGRDrink")),
                    FK2Arg::Out(AlcT,  TEXT("AlcoholText")),
                    FK2Arg::Out(CN,    TEXT("CardName")),
                    FK2Arg::Out(CD,    TEXT("CardDesc")),
                });
                F.Set(TEXT("bFound"),      IsDGR);
                F.Set(TEXT("DrinkName"),   DN);
                F.Set(TEXT("DrinkDesc"),   DD);
                F.Set(TEXT("AlcoholText"), AlcT);
                F.Set(TEXT("CardName"),    CN);
                F.Set(TEXT("CardDesc"),    CD);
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
