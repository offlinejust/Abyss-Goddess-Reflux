#include "DGRK2Localization.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "DrinkableDataAsset.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"

namespace DGRK2 {

namespace {

FK2Val SelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelInt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val EqStri(FK2Builder& F, const FK2Val& A, const TCHAR* B) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { A, F.Str(B) });
}
FK2Val StrLen(FK2Builder& F, const FK2Val& S) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { S });
}
FK2Val MakeZeroPaddedName(FK2Builder& F, const TCHAR* Prefix, const FK2Val& IdVal, int32 PadDigits) {
    FK2Val Cur = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { IdVal });
    for (int32 p = 1; p < PadDigits; ++p) {
        Cur = SelStr(F, StrLen(F, Cur) < F.Int(PadDigits), F.Str(TEXT("0")) + Cur, Cur);
    }
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { F.Str(Prefix) + Cur });
}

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
        F.IfElse(StrLen(F, F.Param(TEXT("InCulture"))) > F.Int(0), [&] {
            F.Set(TEXT("Cult"), F.Param(TEXT("InCulture")));
        }, [&] {
            F.Set(TEXT("Cult"), F.Call(UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture")));
        });
        F.Set(TEXT("LocaleColumn"), F.Str(TEXT("en")));
        struct FMapE { const TCHAR* Cult; const TCHAR* Col; };
        static const FMapE Maps[] = {
            { TEXT("en"), TEXT("en") }, { TEXT("en-drg"), TEXT("en") }, { TEXT("ja"), TEXT("ja") },
            { TEXT("ko"), TEXT("ko") }, { TEXT("ru"), TEXT("ru") }, { TEXT("fr"), TEXT("fr") },
            { TEXT("de"), TEXT("de") }, { TEXT("es-ES"), TEXT("es") }, { TEXT("es"), TEXT("es") },
            { TEXT("es-419"), TEXT("es_419") }, { TEXT("it"), TEXT("it") }, { TEXT("pt-BR"), TEXT("pt_br") },
            { TEXT("pl"), TEXT("pl") }, { TEXT("tr"), TEXT("tr") }, { TEXT("zh-CN"), TEXT("zh_hans") },
            { TEXT("zh-Hans"), TEXT("zh_hans") }, { TEXT("zh-TW"), TEXT("zh_hant") }, { TEXT("zh-Hant"), TEXT("zh_hant") },
            { TEXT("th"), TEXT("th") },
        };
        for (const FMapE& M : Maps) {
            F.If(EqStri(F, F.Var(TEXT("Cult")), M.Cult), [&] { F.Set(TEXT("LocaleColumn"), F.Str(M.Col)); });
        }
        F.End();
    }

    // 2. 12 per-table lookup helpers
    struct FTableEntry { const TCHAR* Code; const TCHAR* FnName; UDataTable* DT; };
    const TArray<FTableEntry> LocTables = {
        { TEXT("Bar_Femme"), TEXT("LookupLoc_BarFemme"), LocBarFemmeDT },
        { TEXT("Battle"),    TEXT("LookupLoc_Battle"),   LocBattleDT },
        { TEXT("Drink"),     TEXT("LookupLoc_Drink"),    LocDrinkDT },
        { TEXT("Trick"),     TEXT("LookupLoc_Trick"),    LocTrickDT },
        { TEXT("FamRule"),   TEXT("LookupLoc_FamRule"),  LocFamRuleDT },
        { TEXT("UI"),        TEXT("LookupLoc_UI"),       LocUIDT },
        { TEXT("System"),    TEXT("LookupLoc_System"),   LocSystemDT },
        { TEXT("Help"),      TEXT("LookupLoc_Help"),     LocHelpDT },
        { TEXT("Bar_Souls"), TEXT("LookupLoc_BarSouls"), LocBarSoulsDT },
        { TEXT("SoulsSkill"),TEXT("LookupLoc_SoulsSkill"),LocSoulsSkDT },
        { TEXT("Item"),      TEXT("LookupLoc_Item"),     LocItemDT },
        { TEXT("BarTalk"),   TEXT("LookupLoc_BarTalk"),  LocBarTalkDT },
    };
    static const TCHAR* NonEnCols[] = {
        TEXT("ru"), TEXT("ja"), TEXT("zh_hans"), TEXT("zh_hant"), TEXT("ko"),
        TEXT("fr"), TEXT("de"), TEXT("pl"), TEXT("pt_br"), TEXT("es"),
        TEXT("es_419"), TEXT("it"), TEXT("tr"), TEXT("th")
    };
    for (const FTableEntry& TE : LocTables) {
        FK2Builder F = FK2Builder::BeginFunction(BP, TE.FnName, Diag, {
            FK2ParamSpec::In(TEXT("RowName"),       NameT),
            FK2ParamSpec::In(TEXT("LocaleCol"),     StrT),
            FK2ParamSpec::Out(TEXT("bFound"),       BoolT),
            FK2ParamSpec::Out(TEXT("LocalizedText"),StrT),
        });
        F.Set(TEXT("bFound"), F.Bool(false));
        F.Set(TEXT("LocalizedText"), F.Str(TEXT("")));
        F.TryRow(TE.DT, F.Param(TEXT("RowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"), F.Bool(true));
            F.Set(TEXT("LocalizedText"), Row.Field(TEXT("en")));
            for (const TCHAR* C : NonEnCols) {
                F.If(EqStri(F, F.Param(TEXT("LocaleCol")), C), [&] {
                    FK2Val Val = Row.Field(C);
                    F.If(StrLen(F, Val) > F.Int(0), [&] { F.Set(TEXT("LocalizedText"), Val); });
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
        F.Set(TEXT("bFound"), F.Bool(false));
        F.Set(TEXT("LocalizedText"), F.Str(TEXT("")));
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
        F.End();
    }

    // 4. GetBattleOrBarText(RowName, CultureOverride) -> (LocalizedText)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetBattleOrBarText"), Diag, {
            FK2ParamSpec::In(TEXT("RowName"),         NameT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("LocalizedText"),  StrT),
        });
        F.Set(TEXT("LocalizedText"), F.Str(TEXT("")));
        FK2Val OkB, TxtB;
        F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
            FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("Battle"))),
            FK2Arg::Named(TEXT("RowName"), F.Param(TEXT("RowName"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(OkB, TEXT("bFound")), FK2Arg::Out(TxtB, TEXT("LocalizedText")),
        });
        F.IfElse(OkB, [&] {
            F.Set(TEXT("LocalizedText"), TxtB);
        }, [&] {
            FK2Val OkBar, TxtBar;
            F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("Bar_Femme"))),
                FK2Arg::Named(TEXT("RowName"), F.Param(TEXT("RowName"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                FK2Arg::Out(OkBar, TEXT("bFound")), FK2Arg::Out(TxtBar, TEXT("LocalizedText")),
            });
            F.IfElse(OkBar, [&] {
                F.Set(TEXT("LocalizedText"), TxtBar);
            }, [&] {
                FK2Val RS = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), { F.Param(TEXT("RowName")) });
                F.Print(F.Str(TEXT("[DGR_MOD] ERROR: Missing Loc row: ")) + RS, false);
            });
        });
        F.End();
    }

    // 5. GetDrinkDisplayInfo(DrinkID, CultureOverride) -> (Name, IconPath, Alcohol)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetDrinkDisplayInfo"), Diag, {
            FK2ParamSpec::In(TEXT("DrinkID"),         IntT),
            FK2ParamSpec::In(TEXT("CultureOverride"), StrT),
            FK2ParamSpec::Out(TEXT("Name"),           StrT),
            FK2ParamSpec::Out(TEXT("IconPath"),       StrT),
            FK2ParamSpec::Out(TEXT("Alcohol"),        IntT),
        });
        F.Set(TEXT("Name"), F.Str(TEXT(""))); F.Set(TEXT("IconPath"), F.Str(TEXT(""))); F.Set(TEXT("Alcohol"), F.Int(0));
        F.If(F.Param(TEXT("DrinkID")) > F.Int(0), [&] {
            FK2Val RNm = MakeZeroPaddedName(F, TEXT("DA_Drink_"), F.Param(TEXT("DrinkID")), 4);
            F.TryRow(DrinksDT, RNm, [&](const FK2Val& Row) {
                F.Set(TEXT("Name"),    Row.Field(TEXT("DRGBeerName")));
                F.Set(TEXT("Alcohol"), Row.Field(TEXT("Alcohol")));

                struct FBeerMap { int32 Id; const TCHAR* Icon; const TCHAR* Asset; };
                static const FBeerMap BMs[12] = {
                    { 10,  TEXT("Icons_OilyOafBrew_Label"),      TEXT("Drink_1st_OilyOafBrew") },
                    { 20,  TEXT("Icons_GlyphidSlammer_Label"),   TEXT("Drink_1st_GlyphidSlammer") },
                    { 30,  TEXT("Icons_LeafLoverSpecial_Label"), TEXT("Drink_1st_LeafloversSpecial") },
                    { 40,  TEXT("Icons_Blackout_Stout_Label"),   TEXT("Drink_2nd_BlackoutStout") },
                    { 50,  TEXT("Icons_WormholeSpecial_Label"),  TEXT("Drink_2nd_WormholeSpecial") },
                    { 60,  TEXT("Icons_BlackreachBlonde_Label"), TEXT("Drink_2nd_BlackreachBlonde") },
                    { 70,  TEXT("Icons_MacteraBrew_Label"),      TEXT("Drink_2nd_MacteraBrew") },
                    { 80,  TEXT("Icons_FlintlockeDelight_Label"),TEXT("Drink_2nd_FlintlockesDelight") },
                    { 90,  TEXT("Icons_BurningLove_Label"),      TEXT("Drink_2nd_BurningLove") },
                    { 100, TEXT("Icons_RandoWeisser_Label"),     TEXT("Drink_2nd_RandoWeisser") },
                    { 110, TEXT("Icons_Malt_Rockbearer_Label"),  TEXT("Drink_2nd_MaltRockbearer") },
                    { 120, TEXT("Icons_BlacklockLager_Label"),   TEXT("Drink_2nd_BlacklockLager") },
                };
                F.DeclareLocal(TEXT("DrPath"), StrT); F.Set(TEXT("DrPath"), F.Str(TEXT("")));
                for (const FBeerMap& BM : BMs) {
                    F.If(F.Param(TEXT("DrinkID")) == F.Int(BM.Id), [&] {
                        F.Set(TEXT("IconPath"), F.Str(FString::Printf(TEXT("/Game/GameElements/Bar/Assets/%s.%s"), BM.Icon, BM.Icon)));
                        F.Set(TEXT("DrPath"),   F.Str(FString::Printf(TEXT("/Game/GameElements/Bar/Drinkables/%s.%s"), BM.Asset, BM.Asset)));
                    });
                }
                F.If(StrLen(F, F.Var(TEXT("DrPath"))) > F.Int(0), [&] {
                    FK2Val DA = F.LoadAsset(F.Var(TEXT("DrPath")), UDrinkableDataAsset::StaticClass());
                    F.If(DA.IsValidObj(), [&] {
                        FK2Val LocS = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"),
                                             { F.ExtGet(DA, UDrinkableDataAsset::StaticClass(), TEXT("DrinkableName")) });
                        F.If(StrLen(F, LocS) > F.Int(0), [&] { F.Set(TEXT("Name"), LocS); });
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
        F.Set(TEXT("Name"), F.Str(TEXT(""))); F.Set(TEXT("Desc"), F.Str(TEXT("")));
        F.Set(TEXT("IconPath"), F.Str(TEXT(""))); F.Set(TEXT("BaseReqAlcohol"), F.Int(0));
        F.If(F.Param(TEXT("SkillID")) > F.Int(0), [&] {
            FK2Val Rk = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Rank")), F.Int(1), F.Int(4) });
            FK2Val RNm = MakeZeroPaddedName(F, TEXT("DA_SkillItemV2_"), F.Param(TEXT("SkillID")), 4);
            F.TryRow(SkillCardsDT, RNm, [&](const FK2Val& Row) {
                FK2Val LK = Row.Field(TEXT("LocKey"));
                F.Set(TEXT("IconPath"), SelStr(F, Rk == F.Int(2), Row.Field(TEXT("IconR2")),
                                               SelStr(F, Rk == F.Int(3), Row.Field(TEXT("IconR3")),
                                                      SelStr(F, Rk == F.Int(4), Row.Field(TEXT("IconR4")), Row.Field(TEXT("IconR1"))))));
                F.Set(TEXT("BaseReqAlcohol"), SelInt(F, Rk == F.Int(2), Row.Field(TEXT("RankReqR2")),
                                                     SelInt(F, Rk == F.Int(3), Row.Field(TEXT("RankReqR3")),
                                                            SelInt(F, Rk == F.Int(4), Row.Field(TEXT("RankReqR4")), Row.Field(TEXT("RankReqR1"))))));
                FK2Val NmTxt, DsTxt;
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("Trick"))),
                    FK2Arg::Named(TEXT("RowName"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { LK })),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(NmTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Name"), NmTxt);

                FK2Val IsPass = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), { LK, F.Str(TEXT("_00_")) });
                FK2Val PassKey = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), { LK, F.Str(TEXT("_00_")), F.Str(TEXT("_")) });
                FK2Val ActKey  = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), { LK, F.Int(3) }) +
                                 F.Str(TEXT("_0")) + F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Rk });
                FK2Val DescRow = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { SelStr(F, IsPass, PassKey, ActKey) });
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("Trick"))),
                    FK2Arg::Named(TEXT("RowName"), DescRow),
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
        F.Set(TEXT("Name"), F.Str(TEXT(""))); F.Set(TEXT("Desc"), F.Str(TEXT("")));
        F.Set(TEXT("IconPath"), F.Str(TEXT(""))); F.Set(TEXT("CutInCategory"), F.Str(TEXT("")));
        F.If(F.Param(TEXT("TrickID")) > F.Int(0), [&] {
            FK2Val RNm = MakeZeroPaddedName(F, TEXT("DA_FamSkillItem_"), F.Param(TEXT("TrickID")), 4);
            F.TryRow(FamTricksDT, RNm, [&](const FK2Val& Row) {
                FK2Val LK = Row.Field(TEXT("LocKey"));
                F.Set(TEXT("IconPath"),      Row.Field(TEXT("IconTexture")));
                F.Set(TEXT("CutInCategory"), Row.Field(TEXT("CutInCategory")));
                FK2Val NmTxt, DsTxt;
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("FamRule"))),
                    FK2Arg::Named(TEXT("RowName"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { LK })),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(NmTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Name"), NmTxt);
                FK2Val DescK = F.Call(UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), { LK, F.Int(3) }) + F.Str(TEXT("_01"));
                F.SelfCall(TEXT("GetLocalizedRowFromTable"), {
                    FK2Arg::Named(TEXT("TableCode"), F.Name(TEXT("FamRule"))),
                    FK2Arg::Named(TEXT("RowName"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { DescK })),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
                    FK2Arg::Out(DsTxt, TEXT("LocalizedText")),
                });
                F.Set(TEXT("Desc"), DsTxt);
            });
        });
        F.End();
    }

    // 8. GetBarMenuStrings(CultureOverride) -> 52 localized RU/EN UI strings
    {
        struct FStrPair { const TCHAR* Key; const TCHAR* Ru; const TCHAR* En; };
        static const FStrPair BarStrs[] = {
            { TEXT("StartGameLabel"),    TEXT("Начать игру"),                 TEXT("Start Game") },
            { TEXT("ContinuePrefix"),    TEXT("Продолжить игру ("),           TEXT("Continue Game (") },
            { TEXT("LevelShort"),        TEXT("Ур. "),                        TEXT("Lv. ") },
            { TEXT("RoundShort"),        TEXT(", Раунд "),                    TEXT(", Round ") },
            { TEXT("HardModeLabel"),     TEXT("Сложный режим (x1.5 / x1.25)"),TEXT("Hard Mode (x1.5 / x1.25)") },
            { TEXT("CashOutIdleLabel"),  TEXT("Обналичить монеты ада"),       TEXT("Cash Out Hell Coins") },
            { TEXT("CashOutPrefix"),     TEXT("Обналичить: "),                TEXT("Cash Out: ") },
            { TEXT("CoinsShort"),        TEXT(" мон. (x"),                    TEXT(" coins (x") },
            { TEXT("CreditsSuffix"),     TEXT(" кр."),                        TEXT(" cr.") },
            { TEXT("WaitingDwarfLabel"), TEXT("Ожидание игрока..."),          TEXT("Waiting for dwarf...") },
            { TEXT("NoTricksLabel"),     TEXT("Трюки: нет"),                  TEXT("Tricks: none") },
            { TEXT("EmptyHandLabel"),    TEXT("Карт нет"),                    TEXT("No cards") },
            { TEXT("SoulsLabel"),        TEXT("Души"),                        TEXT("Souls") },
            { TEXT("CoinFlipLabel"),     TEXT("Монетка"),                     TEXT("Coin Flip") },
            { TEXT("HeavenLabel"),       TEXT("РАЙ"),                         TEXT("HEAVEN") },
            { TEXT("HellLabel"),         TEXT("АД"),                          TEXT("HELL") },
            { TEXT("CounterUsePrompt"),  TEXT("Сесть за стойку / Продолжить игру"), TEXT("Sit at Counter / Continue Game") },
            { TEXT("FemmeLabel"),        TEXT("Фемм: "),                      TEXT("Femme: ") },
            { TEXT("FemmeSpeakerName"),  TEXT("Фемм"),                        TEXT("Femme") },
            { TEXT("PlayBoardLabel"),    TEXT("Играть"),                      TEXT("Play") },
            { TEXT("RerollBoardLabel"),  TEXT("Замена"),                      TEXT("Reroll") },
            { TEXT("PickShotLabel"),     TEXT("Сыграть"),                     TEXT("Pick a Shot") },
            { TEXT("StandUpLabel"),      TEXT("Встать [ESC]"),                TEXT("Stand Up [ESC]") },
            { TEXT("StopGameLabel"),     TEXT("Завершить"),                   TEXT("Stop Game") },
            { TEXT("StopCoinLabel"),     TEXT("Остановить [Space]"),          TEXT("Stop [Space]") },
            { TEXT("AcceptRuleLabel"),   TEXT("Принять"),                     TEXT("Accept") },
            { TEXT("RerollRuleLabel"),   TEXT("Заменить"),                    TEXT("Change") },
            { TEXT("HintPhase1"),        TEXT("Запомните стопки: Играть или Замена"), TEXT("Memorize shots: Play or Reroll") },
            { TEXT("CardRequiredAlcoholLabel"), TEXT("Требуемое опьянение: "), TEXT("Required intoxication: ") },
            { TEXT("HintPhase3"),        TEXT("Сыграйте карту или перейдите к выбору стопки"), TEXT("Play a card or pick a shot") },
            { TEXT("HintPhase3Target"),  TEXT("Кликните по стопке на стойке для карты"), TEXT("Click a shot on the counter for the card") },
            { TEXT("HintPhase4"),        TEXT("Остановите монетку [Space]"),  TEXT("Stop the coin [Space]") },
            { TEXT("HintPhase5"),        TEXT("Наведите на стопку и кликните"), TEXT("Hover and click a shot") },
            { TEXT("HintPhase5TwoHands"),TEXT("Выберите две стопки на стойке"), TEXT("Pick two shots") },
            { TEXT("HintPhase10"),       TEXT("Фемм предлагает трюк"),        TEXT("Femme proposes a trick") },
            { TEXT("IWShortLabel"),      TEXT("ЖВ "),                         TEXT("IW ") },
            { TEXT("ConfirmStopTitle"),  TEXT("Точно завершить игру?\nБудет объявлена ничья и произойдёт сброс до Раунда 1 текущего уровня"), TEXT("End the game?\nA draw will be declared and progress will reset to Round 1 of the current level") },
            { TEXT("ConfirmYesLabel"),   TEXT("Да"),                          TEXT("Yes") },
            { TEXT("ConfirmNoLabel"),    TEXT("Нет"),                         TEXT("No") },
            { TEXT("LiverLevelPrefix"),  TEXT("Уровень печени: "),            TEXT("Liver Level: ") },
            { TEXT("MaxLabel"),          TEXT("MAX"),                         TEXT("MAX") },
            { TEXT("MetaAlcPrefix"),     TEXT("Опьянение: "),                 TEXT("Alcohol Max: ") },
            { TEXT("MetaHandPrefix"),    TEXT("Рука: "),                      TEXT("Hand: ") },
            { TEXT("MetaTricksPrefix"),  TEXT("Трюки: "),                     TEXT("Tricks: ") },
            { TEXT("MetaIWPrefix"),      TEXT("Железная воля: "),             TEXT("Iron Will: ") },
            { TEXT("MetaCoinsPrefix"),   TEXT("Монеты: "),                    TEXT("Coins: ") },
            { TEXT("MetaSoulsPrefix"),   TEXT("Души: "),                      TEXT("Souls: ") },
            { TEXT("HandLimitExceeded"), TEXT("Превышен лимит руки"),         TEXT("Hand Size Limit Exceeded") },
            { TEXT("DiscardBtn"),        TEXT("Сбросить"),                    TEXT("Discard") },
            { TEXT("DrawRestartLabel"),      TEXT("Начать заново"),           TEXT("Restart Round") },
            { TEXT("DrawContinueLaterLabel"),TEXT("Продолжить позже"),        TEXT("Continue Later") },
            { TEXT("HintPhase13"),           TEXT("Ничья! Начать раунд заново или продолжить позже?"), TEXT("Draw! Restart round or continue later?") },
        };
        TArray<FK2ParamSpec> Params;
        Params.Add(FK2ParamSpec::In(TEXT("CultureOverride"), StrT));
        for (const FStrPair& P : BarStrs) Params.Add(FK2ParamSpec::Out(P.Key, StrT));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetBarMenuStrings"), Diag, Params);
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = EqStri(F, Col, TEXT("ru"));
        for (const FStrPair& P : BarStrs) {
            F.Set(P.Key, SelStr(F, IsRu, F.Str(P.Ru), F.Str(P.En)));
        }
        F.End();
    }

    // 9. GetLevelUpToastStrings(CultureOverride) -> 6 localized RU/EN toast strings
    {
        struct FStrPair { const TCHAR* Key; const TCHAR* Ru; const TCHAR* En; };
        static const FStrPair ToastStrs[] = {
            { TEXT("HeaderPrefix"),   TEXT("ПОВЫШЕНИЕ УРОВНЯ: "), TEXT("LEVEL UP: ") },
            { TEXT("AlcMaxLabel"),    TEXT("Предел опьянения: "), TEXT("Max Intoxication: ") },
            { TEXT("HandLimitLabel"), TEXT("Лимит руки: "),       TEXT("Hand Limit: ") },
            { TEXT("TricksLabel"),    TEXT("Трюки: "),            TEXT("Tricks: ") },
            { TEXT("IronWillLabel"),  TEXT("Железная воля: "),    TEXT("Iron Will: ") },
            { TEXT("SoulCapLabel"),   TEXT("Вместимость душ: "),  TEXT("Soul Capacity: ") },
        };
        TArray<FK2ParamSpec> Params;
        Params.Add(FK2ParamSpec::In(TEXT("CultureOverride"), StrT));
        for (const FStrPair& P : ToastStrs) Params.Add(FK2ParamSpec::Out(P.Key, StrT));
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetLevelUpToastStrings"), Diag, Params);
        FK2Val Col;
        F.SelfCall(TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = EqStri(F, Col, TEXT("ru"));
        for (const FStrPair& P : ToastStrs) {
            F.Set(P.Key, SelStr(F, IsRu, F.Str(P.Ru), F.Str(P.En)));
        }
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
