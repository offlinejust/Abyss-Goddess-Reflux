#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"
#include "DrinkableDataAsset.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"

namespace DGRLocalization {

namespace Detail {

inline UK2Node_FunctionResult* MakeResult(UEdGraph* G, int32 X, int32 Y = 0) {
    for (UEdGraphNode* N : G->Nodes) {
        if (UK2Node_FunctionResult* Existing = Cast<UK2Node_FunctionResult>(N)) {
            Existing->NodePosX = X;
            Existing->NodePosY = Y;
            return Existing;
        }
    }
    UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, X, Y);
    if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) {
        Res->AllocateDefaultPins();
    }
    return Res;
}

inline UEdGraphNode* BuildLocRowLookup(UBlueprint* BP, UEdGraph* G, UDataTable* DT,
                                       UEdGraphPin* RowNamePin, UEdGraphPin* LocaleColPin,
                                       const TCHAR* FoundLocalName, const TCHAR* TextLocalName,
                                       int32 BaseX, int32 BaseY, UEdGraphNode* Prev,
                                       FName PrevPin, FString& OutErr) {
    UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, DT, BaseX, BaseY);
    DGRBP::Connect(RowNamePin, GetRow->GetRowNamePin());
    if (Prev) DGRBP::Exec(Prev, GetRow, PrevPin);

    UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DT->RowStruct, BaseX + 300, BaseY + 220);
    if (!DGRBP::RequireConnect(GetRow->GetResultPin(), Brk->FindPin(DT->RowStruct->GetFName()), OutErr, TEXT("LocRow BreakStruct"))) {
        return nullptr;
    }

    UEdGraphPin* EnPin = DGRBP::FindStructPin(Brk, TEXT("en"));
    if (!EnPin) {
        OutErr = FString::Printf(TEXT("Missing 'en' column on %s"), *DT->GetName());
        return nullptr;
    }

    // Default to "en", set L_Found = true
    UK2Node_VariableSet* SetFound = DGRBP::AddLocalVarSet(G, G, FoundLocalName, BaseX + 340, BaseY);
    SetFound->FindPin(FoundLocalName)->DefaultValue = TEXT("true");
    DGRBP::Exec(GetRow, SetFound, GetRow->GetThenPin()->PinName);

    UK2Node_VariableSet* SetEn = DGRBP::AddLocalVarSet(G, G, TextLocalName, BaseX + 560, BaseY);
    DGRBP::Connect(EnPin, SetEn->FindPin(TextLocalName));
    DGRBP::Exec(SetFound, SetEn);

    // Match LocaleColPin against the 14 non-en columns; keep "en" fallback if matched value is empty
    const TArray<FString> NonEnCols = {
        TEXT("ru"), TEXT("ja"), TEXT("zh_hans"), TEXT("zh_hant"), TEXT("ko"),
        TEXT("fr"), TEXT("de"), TEXT("pl"), TEXT("pt_br"), TEXT("es"),
        TEXT("es_419"), TEXT("it"), TEXT("tr"), TEXT("th")
    };

    UEdGraphNode* CurPrev = SetEn;
    FName CurPin = UEdGraphSchema_K2::PN_Then;
    TArray<UEdGraphNode*> DoneNodes;

    for (int32 i = 0; i < NonEnCols.Num(); ++i) {
        UEdGraphPin* ColPin = DGRBP::FindStructPin(Brk, NonEnCols[i]);
        if (!ColPin) continue;
        const int32 X = BaseX + 820 + i * 380;

        UK2Node_CallFunction* EqCol = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), X, BaseY + 140);
        DGRBP::Connect(LocaleColPin, EqCol->FindPin(TEXT("A")));
        EqCol->FindPin(TEXT("B"))->DefaultValue = NonEnCols[i];

        UK2Node_CallFunction* LenVal = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), X, BaseY + 240);
        DGRBP::Connect(ColPin, LenVal->FindPin(TEXT("S")));
        UK2Node_CallFunction* NonEmpty = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), X + 140, BaseY + 240);
        DGRBP::Connect(LenVal->GetReturnValuePin(), NonEmpty->FindPin(TEXT("A")));
        NonEmpty->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* Both = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), X + 140, BaseY + 140);
        DGRBP::Connect(EqCol->GetReturnValuePin(), Both->FindPin(TEXT("A")));
        DGRBP::Connect(NonEmpty->GetReturnValuePin(), Both->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 220, BaseY);
        DGRBP::Exec(CurPrev, Br, CurPin);
        DGRBP::Connect(Both->GetReturnValuePin(), Br->GetConditionPin());

        UK2Node_VariableSet* SetCol = DGRBP::AddLocalVarSet(G, G, TextLocalName, X + 300, BaseY - 140);
        DGRBP::Connect(ColPin, SetCol->FindPin(TextLocalName));
        DGRBP::Exec(Br, SetCol, UEdGraphSchema_K2::PN_Then);
        DoneNodes.Add(SetCol);

        CurPrev = Br;
        CurPin = UEdGraphSchema_K2::PN_Else;
    }

    const int32 EndX = BaseX + 820 + NonEnCols.Num() * 380 + 180;
    UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, EndX, BaseY);
    DGRBP::Exec(GetRow, Merge, GetRow->GetRowNotFoundPin()->PinName);
    DGRBP::Exec(CurPrev, Merge, CurPin);
    for (UEdGraphNode* DN : DoneNodes) {
        DGRBP::Exec(DN, Merge);
    }
    return Merge;
}

inline UEdGraph* AddSingleTableLookupFunc(UBlueprint* BP, FName FuncName, UDataTable* DT, FString& OutErr) {
    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* G = DGRBP::AddFunctionGraph(BP, FuncName, Entry);
    UEdGraphPin* InRow = Entry->CreateUserDefinedPin(TEXT("RowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
    UEdGraphPin* InCol = Entry->CreateUserDefinedPin(TEXT("LocaleCol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

    DGRBP::AddLocalVariable(BP, G, TEXT("L_Found"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddLocalVariable(BP, G, TEXT("L_Text"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

    UK2Node_VariableSet* InitF = DGRBP::AddLocalVarSet(G, G, TEXT("L_Found"), 180, 0);
    InitF->FindPin(TEXT("L_Found"))->DefaultValue = TEXT("false");
    DGRBP::Exec(Entry, InitF);

    UK2Node_VariableSet* InitT = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), 360, 0);
    InitT->FindPin(TEXT("L_Text"))->DefaultValue = TEXT("");
    DGRBP::Exec(InitF, InitT);

    UEdGraphNode* Merge = BuildLocRowLookup(BP, G, DT, InRow, InCol, TEXT("L_Found"), TEXT("L_Text"),
                                            580, 0, InitT, UEdGraphSchema_K2::PN_Then, OutErr);
    if (!Merge) return nullptr;

    UK2Node_FunctionResult* Res = MakeResult(G, 7200, 0);
    UEdGraphPin* OutFound = Res->CreateUserDefinedPin(TEXT("bFound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
    UEdGraphPin* OutText = Res->CreateUserDefinedPin(TEXT("LocalizedText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Found"), 6980, 120)->FindPin(TEXT("L_Found")), OutFound);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Text"), 6980, 180)->FindPin(TEXT("L_Text")), OutText);
    DGRBP::Exec(Merge, Res);
    return G;
}

inline UEdGraphPin* MakeZeroPaddedName(UEdGraph* G, const TCHAR* Prefix, UEdGraphPin* IntPin, int32 PadDigits, int32 X, int32 Y) {
    // Convert int -> string, pad left with '0' to PadDigits (2 for 00XX, 4 for XXXX)
    UK2Node_CallFunction* ToStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X, Y);
    DGRBP::Connect(IntPin, ToStr->FindPin(TEXT("InInt")));

    UEdGraphPin* CurStr = ToStr->GetReturnValuePin();
    for (int32 p = 1; p < PadDigits; ++p) {
        UK2Node_CallFunction* LenN = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), X + p * 220, Y + 90);
        DGRBP::Connect(CurStr, LenN->FindPin(TEXT("S")));
        UK2Node_CallFunction* Lt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), X + p * 220, Y + 160);
        DGRBP::Connect(LenN->GetReturnValuePin(), Lt->FindPin(TEXT("A")));
        Lt->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(PadDigits);
        UK2Node_CallFunction* Pad1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + p * 220, Y);
        Pad1->FindPin(TEXT("A"))->DefaultValue = TEXT("0");
        DGRBP::Connect(CurStr, Pad1->FindPin(TEXT("B")));
        UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + p * 220 + 110, Y);
        DGRBP::Connect(Lt->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
        DGRBP::Connect(Pad1->GetReturnValuePin(), Sel->FindPin(TEXT("A")));
        DGRBP::Connect(CurStr, Sel->FindPin(TEXT("B")));
        CurStr = Sel->GetReturnValuePin();
    }

    UK2Node_CallFunction* Full = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + PadDigits * 240, Y);
    Full->FindPin(TEXT("A"))->DefaultValue = Prefix;
    DGRBP::Connect(CurStr, Full->FindPin(TEXT("B")));

    UK2Node_CallFunction* ToName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X + PadDigits * 240 + 200, Y);
    DGRBP::Connect(Full->GetReturnValuePin(), ToName->FindPin(TEXT("InString")));
    return ToName->GetReturnValuePin();
}

} // namespace Detail

inline UBlueprint* BuildLocalizationLibrary(FString& OutErr) {
    // Load all 8 Stage 1-2 localization tables + 3 gameplay reference tables via RequireAsset (live DT reads)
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

    const FString FullPkg = TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization");
    UPackage* Package = CreatePackage(*FullPkg);
    if (!Package) {
        OutErr = TEXT("Failed to create package for BPFL_DGR_Localization");
        return nullptr;
    }
    Package->FullyLoad();
    if (UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Package, FName(TEXT("BPFL_DGR_Localization")))) {
        Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Existing->ClearFlags(RF_Public | RF_Standalone);
    }
    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        UBlueprintFunctionLibrary::StaticClass(), Package, FName(TEXT("BPFL_DGR_Localization")),
        BPTYPE_FunctionLibrary, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BPFL_DGR_Localization");
        return nullptr;
    }
    TArray<UEdGraph*> Stubs = BP->FunctionGraphs;
    for (UEdGraph* SG : Stubs) {
        FBlueprintEditorUtils::RemoveGraph(BP, SG);
    }

    // 1. ResolveDGRLocale(InCulture: FString) -> (LocaleColumn: FString)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResolveDGRLocale"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InCultPin = Entry->CreateUserDefinedPin(
            TEXT("InCulture"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Out"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));

        UK2Node_CallFunction* LenIn = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 200, 140);
        DGRBP::Connect(InCultPin, LenIn->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasIn = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 340, 140);
        DGRBP::Connect(LenIn->GetReturnValuePin(), HasIn->FindPin(TEXT("A")));
        HasIn->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrIn = DGRBP::AddBranch(G, 480, 0);
        DGRBP::Exec(Entry, BrIn);
        DGRBP::Connect(HasIn->GetReturnValuePin(), BrIn->GetConditionPin());

        UK2Node_VariableSet* SetIn = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cult"), 680, -80);
        DGRBP::Connect(InCultPin, SetIn->FindPin(TEXT("L_Cult")));
        DGRBP::Exec(BrIn, SetIn, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetCur = DGRBP::AddCall(G, UKismetInternationalizationLibrary::StaticClass(), TEXT("GetCurrentCulture"), 660, 140);
        UK2Node_VariableSet* SetCur = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cult"), 880, 80);
        DGRBP::Connect(GetCur->GetReturnValuePin(), SetCur->FindPin(TEXT("L_Cult")));
        DGRBP::Exec(BrIn, SetCur, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* InitOut = DGRBP::AddLocalVarSet(G, G, TEXT("L_Out"), 1120, 0);
        InitOut->FindPin(TEXT("L_Out"))->DefaultValue = TEXT("en");
        DGRBP::Exec(SetIn, InitOut);
        DGRBP::Exec(SetCur, InitOut);

        struct FLocMapEntry { const TCHAR* Cult; const TCHAR* Col; };
        const TArray<FLocMapEntry> Mappings = {
            { TEXT("en"),      TEXT("en") },
            { TEXT("en-drg"),  TEXT("en") },
            { TEXT("ja"),      TEXT("ja") },
            { TEXT("ko"),      TEXT("ko") },
            { TEXT("ru"),      TEXT("ru") },
            { TEXT("fr"),      TEXT("fr") },
            { TEXT("de"),      TEXT("de") },
            { TEXT("es-ES"),   TEXT("es") },
            { TEXT("es"),      TEXT("es") },
            { TEXT("es-419"),  TEXT("es_419") },
            { TEXT("it"),      TEXT("it") },
            { TEXT("pt-BR"),   TEXT("pt_br") },
            { TEXT("pl"),      TEXT("pl") },
            { TEXT("tr"),      TEXT("tr") },
            { TEXT("zh-CN"),   TEXT("zh_hans") },
            { TEXT("zh-Hans"), TEXT("zh_hans") },
            { TEXT("zh-TW"),   TEXT("zh_hant") },
            { TEXT("zh-Hant"), TEXT("zh_hant") },
            { TEXT("th"),      TEXT("th") },
        };

        UEdGraphNode* Prev = InitOut;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        TArray<UEdGraphNode*> Sets;
        UK2Node_VariableGet* GetCult = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cult"), 1260, 180);

        for (int32 i = 0; i < Mappings.Num(); ++i) {
            const int32 X = 1380 + i * 280;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), X, 160);
            DGRBP::Connect(GetCult->FindPin(TEXT("L_Cult")), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = Mappings[i].Cult;
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 120, 0);
            DGRBP::Exec(Prev, Br, PrevPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());
            UK2Node_VariableSet* SetCol = DGRBP::AddLocalVarSet(G, G, TEXT("L_Out"), X + 180, -140);
            SetCol->FindPin(TEXT("L_Out"))->DefaultValue = Mappings[i].Col;
            DGRBP::Exec(Br, SetCol, UEdGraphSchema_K2::PN_Then);
            Sets.Add(SetCol);
            Prev = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
        }

        const int32 EndX = 1380 + Mappings.Num() * 280 + 220;
        UK2Node_FunctionResult* Res = Detail::MakeResult(G, EndX, 0);
        UEdGraphPin* OutCol = Res->CreateUserDefinedPin(TEXT("LocaleColumn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Out"), EndX - 180, 120)->FindPin(TEXT("L_Out")), OutCol);
        DGRBP::Exec(Prev, Res, PrevPin);
        for (UEdGraphNode* S : Sets) DGRBP::Exec(S, Res);
    }

    // 2. Per-table helper functions (keeps each graph compact and under UE4 bytecode limits)
    struct FTableEntry { const TCHAR* Code; const TCHAR* FnName; UDataTable* DT; };
    const TArray<FTableEntry> LocTables = {
        { TEXT("Bar_Femme"), TEXT("LookupLoc_BarFemme"), LocBarFemmeDT },
        { TEXT("Battle"),    TEXT("LookupLoc_Battle"),   LocBattleDT },
        { TEXT("Drink"),     TEXT("LookupLoc_Drink"),    LocDrinkDT },
        { TEXT("Trick"),     TEXT("LookupLoc_Trick"),    LocTrickDT },
        { TEXT("FamRule"),   TEXT("LookupLoc_FamRule"),  LocFamRuleDT },
        { TEXT("UI"),         TEXT("LookupLoc_UI"),         LocUIDT },
        { TEXT("System"),     TEXT("LookupLoc_System"),     LocSystemDT },
        { TEXT("Help"),       TEXT("LookupLoc_Help"),       LocHelpDT },
        { TEXT("Bar_Souls"),  TEXT("LookupLoc_BarSouls"),   LocBarSoulsDT },
        { TEXT("SoulsSkill"), TEXT("LookupLoc_SoulsSkill"), LocSoulsSkDT },
        { TEXT("Item"),       TEXT("LookupLoc_Item"),       LocItemDT },
        { TEXT("BarTalk"),    TEXT("LookupLoc_BarTalk"),    LocBarTalkDT },
    };
    for (const FTableEntry& TE : LocTables) {
        if (!Detail::AddSingleTableLookupFunc(BP, TE.FnName, TE.DT, OutErr)) return nullptr;
    }

    // 3. GetLocalizedRowFromTable(TableCode: FName, RowName: FName, CultureOverride: FString) -> (bFound: bool, LocalizedText: FString)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetLocalizedRowFromTable"), Entry);
        UEdGraphPin* InTbl = Entry->CreateUserDefinedPin(TEXT("TableCode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UEdGraphPin* InRow = Entry->CreateUserDefinedPin(TEXT("RowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Col"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT("en"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Found"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Text"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_CallFunction* CallRes = DGRBP::AddSelfCall(G, TEXT("ResolveDGRLocale"), 220, 140);
        DGRBP::Connect(InCult, CallRes->FindPin(TEXT("InCulture")));
        UK2Node_VariableSet* SetCol = DGRBP::AddLocalVarSet(G, G, TEXT("L_Col"), 460, 0);
        DGRBP::Connect(CallRes->FindPin(TEXT("LocaleColumn")), SetCol->FindPin(TEXT("L_Col")));
        DGRBP::Exec(Entry, SetCol);

        UK2Node_VariableSet* InitF = DGRBP::AddLocalVarSet(G, G, TEXT("L_Found"), 680, 0);
        InitF->FindPin(TEXT("L_Found"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetCol, InitF);

        UEdGraphNode* Prev = InitF;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        TArray<UEdGraphNode*> DoneNodes;

        for (int32 i = 0; i < LocTables.Num(); ++i) {
            const int32 X = 900 + i * 520;
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), X, 140);
            DGRBP::Connect(InTbl, Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = LocTables[i].Code;
            UK2Node_IfThenElse* Br = DGRBP::AddBranch(G, X + 140, 0);
            DGRBP::Exec(Prev, Br, PrevPin);
            DGRBP::Connect(Eq->GetReturnValuePin(), Br->GetConditionPin());

            UK2Node_CallFunction* Lookup = DGRBP::AddSelfCall(G, LocTables[i].FnName, X + 220, -140);
            DGRBP::Connect(InRow, Lookup->FindPin(TEXT("RowName")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Col"), X + 100, -240)->FindPin(TEXT("L_Col")), Lookup->FindPin(TEXT("LocaleCol")));
            DGRBP::Exec(Br, Lookup, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetF = DGRBP::AddLocalVarSet(G, G, TEXT("L_Found"), X + 400, -140);
            DGRBP::Connect(Lookup->FindPin(TEXT("bFound")), SetF->FindPin(TEXT("L_Found")));
            UK2Node_VariableSet* SetT = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), X + 400, -40);
            DGRBP::Connect(Lookup->FindPin(TEXT("LocalizedText")), SetT->FindPin(TEXT("L_Text")));
            DGRBP::Exec(Lookup, SetF);
            DGRBP::Exec(SetF, SetT);
            DoneNodes.Add(SetT);

            Prev = Br;
            PrevPin = UEdGraphSchema_K2::PN_Else;
        }

        const int32 EndX = 900 + LocTables.Num() * 520 + 200;
        UK2Node_FunctionResult* Res = Detail::MakeResult(G, EndX, 0);
        UEdGraphPin* OutFound = Res->CreateUserDefinedPin(TEXT("bFound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OutText = Res->CreateUserDefinedPin(TEXT("LocalizedText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Found"), EndX - 180, 120)->FindPin(TEXT("L_Found")), OutFound);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Text"), EndX - 180, 180)->FindPin(TEXT("L_Text")), OutText);
        DGRBP::Exec(Prev, Res, PrevPin);
        for (UEdGraphNode* DN : DoneNodes) DGRBP::Exec(DN, Res);
    }

    // 4. GetBattleOrBarText(RowName: FName, CultureOverride: FString) -> (LocalizedText: FString)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetBattleOrBarText"), Entry);
        UEdGraphPin* InRow = Entry->CreateUserDefinedPin(TEXT("RowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Text"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_CallFunction* TryBattle = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 240, 0);
        TryBattle->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("Battle");
        DGRBP::Connect(InRow, TryBattle->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, TryBattle->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(Entry, TryBattle);

        UK2Node_IfThenElse* BrB = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(TryBattle, BrB);
        DGRBP::Connect(TryBattle->FindPin(TEXT("bFound")), BrB->GetConditionPin());

        UK2Node_VariableSet* SetB = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), 820, -120);
        DGRBP::Connect(TryBattle->FindPin(TEXT("LocalizedText")), SetB->FindPin(TEXT("L_Text")));
        DGRBP::Exec(BrB, SetB, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* TryBar = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 820, 100);
        TryBar->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("Bar_Femme");
        DGRBP::Connect(InRow, TryBar->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, TryBar->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(BrB, TryBar, UEdGraphSchema_K2::PN_Else);

        UK2Node_IfThenElse* BrBar = DGRBP::AddBranch(G, 1140, 100);
        DGRBP::Exec(TryBar, BrBar);
        DGRBP::Connect(TryBar->FindPin(TEXT("bFound")), BrBar->GetConditionPin());

        UK2Node_VariableSet* SetBar = DGRBP::AddLocalVarSet(G, G, TEXT("L_Text"), 1400, 40);
        DGRBP::Connect(TryBar->FindPin(TEXT("LocalizedText")), SetBar->FindPin(TEXT("L_Text")));
        DGRBP::Exec(BrBar, SetBar, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), 1360, 260);
        DGRBP::Connect(InRow, RowStr->FindPin(TEXT("InName")));
        UK2Node_CallFunction* Msg = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1540, 260);
        Msg->FindPin(TEXT("A"))->DefaultValue = TEXT("[DGR_MOD] ERROR: Missing Loc row: ");
        DGRBP::Connect(RowStr->GetReturnValuePin(), Msg->FindPin(TEXT("B")));
        UK2Node_CallFunction* PrErr = DGRBP::AddPrint(G, TEXT(""), 1740, 200, false);
        DGRBP::Connect(Msg->GetReturnValuePin(), PrErr->FindPin(TEXT("InString")));
        DGRBP::Exec(BrBar, PrErr, UEdGraphSchema_K2::PN_Else);

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 2060, 0);
        UEdGraphPin* OutText = Res->CreateUserDefinedPin(TEXT("LocalizedText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Text"), 1860, 100)->FindPin(TEXT("L_Text")), OutText);
        DGRBP::Exec(SetB, Res);
        DGRBP::Exec(SetBar, Res);
        DGRBP::Exec(PrErr, Res);
    }

    // 5. GetDrinkDisplayInfo(DrinkID: int32, CultureOverride: FString) -> (Name: FString, IconPath: FString, Alcohol: int32)
    // MOD_DESIGN_DOC.md §3.1 & SPEC.md §5.3: display vanilla DRG beer emblems (Icons_*_Label) and localized UDrinkableDataAsset::DrinkableName
    // (fallback: DRGBeerName from DT_DGR_Drinks; never DGR bottle icons or Hellmouth/Hellquila names).
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetDrinkDisplayInfo"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        (void)Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Icon"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DrinkPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 5600, 0);
        UEdGraphPin* OutNm = Res->CreateUserDefinedPin(TEXT("Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutIc = Res->CreateUserDefinedPin(TEXT("IconPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("Alcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Name"), 5400, 120)->FindPin(TEXT("L_Name")), OutNm);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Icon"), 5400, 180)->FindPin(TEXT("L_Icon")), OutIc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc"), 5400, 240)->FindPin(TEXT("L_Alc")), OutAlc);

        UK2Node_CallFunction* ValidID = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 180, -140);
        DGRBP::Connect(InID, ValidID->FindPin(TEXT("A")));
        ValidID->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrID = DGRBP::AddBranch(G, 360, -140);
        DGRBP::Exec(Entry, BrID);
        DGRBP::Connect(ValidID->GetReturnValuePin(), BrID->GetConditionPin());
        DGRBP::Exec(BrID, Res, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* RowNamePin = Detail::MakeZeroPaddedName(G, TEXT("DA_Drink_"), InID, 4, 200, 180);
        UK2Node_GetDataTableRow* GetDR = DGRBP::AddGetDataTableRow(G, DrinksDT, 1480, 0);
        DGRBP::Connect(RowNamePin, GetDR->GetRowNamePin());
        DGRBP::Exec(BrID, GetDR, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DrinksDT->RowStruct, 1780, 200);
        if (!DGRBP::RequireConnect(GetDR->GetResultPin(), Brk->FindPin(DrinksDT->RowStruct->GetFName()), OutErr, TEXT("DrinksDT Break"))) {
            return nullptr;
        }
        UEdGraphPin* PBeerName = DGRBP::FindStructPin(Brk, TEXT("DRGBeerName"));
        UEdGraphPin* PAlc = DGRBP::FindStructPin(Brk, TEXT("Alcohol"));
        if (!PBeerName || !PAlc) {
            OutErr = TEXT("Missing expected fields (DRGBeerName/Alcohol) on ST_DGR_Drinks");
            return nullptr;
        }

        // Default L_Name to DRGBeerName (fallback when vanilla UDrinkableDataAsset is absent in headless template)
        UK2Node_VariableSet* SetNmDef = DGRBP::AddLocalVarSet(G, G, TEXT("L_Name"), 1840, 0);
        DGRBP::Connect(PBeerName, SetNmDef->FindPin(TEXT("L_Name")));
        UK2Node_VariableSet* SetAlc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Alc"), 2060, 0);
        DGRBP::Connect(PAlc, SetAlc->FindPin(TEXT("L_Alc")));
        DGRBP::Exec(GetDR, SetNmDef, GetDR->GetThenPin()->PinName);
        DGRBP::Exec(SetNmDef, SetAlc);

        struct FBeerMap { int32 DrinkID; const TCHAR* IconStem; const TCHAR* DrinkAssetStem; };
        const FBeerMap BeerMaps[12] = {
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

        auto BuildStemSelector = [&](bool bIcon, int32 BaseX, int32 BaseY) -> UEdGraphPin* {
            UEdGraphPin* CurElse = nullptr;
            for (int32 i = 0; i < 12; ++i) {
                const int32 ColY = BaseY + i * 70;
                UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), BaseX, ColY);
                DGRBP::Connect(InID, Eq->FindPin(TEXT("A")));
                Eq->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(BeerMaps[i].DrinkID);
                UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BaseX + 180, ColY);
                DGRBP::Connect(Eq->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
                Sel->FindPin(TEXT("A"))->DefaultValue = bIcon ? BeerMaps[i].IconStem : BeerMaps[i].DrinkAssetStem;
                if (CurElse) DGRBP::Connect(CurElse, Sel->FindPin(TEXT("B")));
                else Sel->FindPin(TEXT("B"))->DefaultValue = TEXT("");
                CurElse = Sel->GetReturnValuePin();
            }
            return CurElse;
        };

        auto BuildAssetObjectPath = [&](const TCHAR* Prefix, UEdGraphPin* StemPin, int32 BaseX, int32 BaseY) -> UEdGraphPin* {
            UK2Node_CallFunction* LenS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), BaseX, BaseY);
            DGRBP::Connect(StemPin, LenS->FindPin(TEXT("S")));
            UK2Node_CallFunction* HasS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), BaseX + 140, BaseY);
            DGRBP::Connect(LenS->GetReturnValuePin(), HasS->FindPin(TEXT("A")));
            HasS->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
            UK2Node_CallFunction* C1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), BaseX, BaseY + 80);
            C1->FindPin(TEXT("A"))->DefaultValue = Prefix;
            DGRBP::Connect(StemPin, C1->FindPin(TEXT("B")));
            UK2Node_CallFunction* C2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), BaseX + 180, BaseY + 80);
            DGRBP::Connect(C1->GetReturnValuePin(), C2->FindPin(TEXT("A")));
            C2->FindPin(TEXT("B"))->DefaultValue = TEXT(".");
            UK2Node_CallFunction* C3 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), BaseX + 340, BaseY + 80);
            DGRBP::Connect(C2->GetReturnValuePin(), C3->FindPin(TEXT("A")));
            DGRBP::Connect(StemPin, C3->FindPin(TEXT("B")));
            UK2Node_CallFunction* Out = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BaseX + 520, BaseY + 40);
            DGRBP::Connect(HasS->GetReturnValuePin(), Out->FindPin(TEXT("bPickA")));
            DGRBP::Connect(C3->GetReturnValuePin(), Out->FindPin(TEXT("A")));
            Out->FindPin(TEXT("B"))->DefaultValue = TEXT("");
            return Out->GetReturnValuePin();
        };

        UEdGraphPin* IconStemPin = BuildStemSelector(true, 1800, 460);
        UEdGraphPin* IconFullPathPin = BuildAssetObjectPath(TEXT("/Game/GameElements/Bar/Assets/"), IconStemPin, 2240, 460);
        UK2Node_VariableSet* SetIcon = DGRBP::AddLocalVarSet(G, G, TEXT("L_Icon"), 2300, 0);
        DGRBP::Connect(IconFullPathPin, SetIcon->FindPin(TEXT("L_Icon")));
        DGRBP::Exec(SetAlc, SetIcon);

        UEdGraphPin* DrinkStemPin = BuildStemSelector(false, 2200, 1400);
        UEdGraphPin* DrinkFullPathPin = BuildAssetObjectPath(TEXT("/Game/GameElements/Bar/Drinkables/"), DrinkStemPin, 2640, 1400);
        UK2Node_VariableSet* SetDrPath = DGRBP::AddLocalVarSet(G, G, TEXT("L_DrinkPath"), 2540, 0);
        DGRBP::Connect(DrinkFullPathPin, SetDrPath->FindPin(TEXT("L_DrinkPath")));
        DGRBP::Exec(SetIcon, SetDrPath);

        // Try loading vanilla UDrinkableDataAsset to read game-localized DrinkableName (falls back to DRGBeerName)
        UEdGraphPin* DrPathGet = DGRBP::AddLocalVarGet(G, G, TEXT("L_DrinkPath"), 2720, 160)->FindPin(TEXT("L_DrinkPath"));
        UK2Node_CallFunction* LenDP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 2880, 160);
        DGRBP::Connect(DrPathGet, LenDP->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasDP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 3040, 160);
        DGRBP::Connect(LenDP->GetReturnValuePin(), HasDP->FindPin(TEXT("A")));
        HasDP->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrHasDP = DGRBP::AddBranch(G, 3200, 0);
        DGRBP::Exec(SetDrPath, BrHasDP);
        DGRBP::Connect(HasDP->GetReturnValuePin(), BrHasDP->GetConditionPin());

        UK2Node_DynamicCast* CastDA = DGRBP::AddSoftLoadObject(G, DrPathGet, UDrinkableDataAsset::StaticClass(), 3420, -40, BrHasDP, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableGet* GetDN = DGRBP::AddVarGet(G, TEXT("DrinkableName"), 4320, 140, UDrinkableDataAsset::StaticClass());
        DGRBP::Connect(CastDA->GetCastResultPin(), GetDN->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* DNStr = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), 4480, 140);
        DGRBP::Connect(GetDN->FindPin(TEXT("DrinkableName")), DNStr->FindPin(TEXT("InText")));
        UK2Node_CallFunction* LenDN = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 4660, 140);
        DGRBP::Connect(DNStr->GetReturnValuePin(), LenDN->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasDN = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 4820, 140);
        DGRBP::Connect(LenDN->GetReturnValuePin(), HasDN->FindPin(TEXT("A")));
        HasDN->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrHasDN = DGRBP::AddBranch(G, 4960, -40);
        DGRBP::Exec(CastDA, BrHasDN);
        DGRBP::Connect(HasDN->GetReturnValuePin(), BrHasDN->GetConditionPin());

        UK2Node_VariableSet* SetLocNm = DGRBP::AddLocalVarSet(G, G, TEXT("L_Name"), 5160, -80);
        DGRBP::Connect(DNStr->GetReturnValuePin(), SetLocNm->FindPin(TEXT("L_Name")));
        DGRBP::Exec(BrHasDN, SetLocNm, UEdGraphSchema_K2::PN_Then);

        DGRBP::Exec(SetLocNm, Res);
        DGRBP::Exec(BrHasDN, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastDA, Res, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(BrHasDP, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetDR, Res, 2200, 320);
    }

    // 6. GetSkillCardDisplayInfo(SkillID: int32, Rank: int32, CultureOverride: FString) -> (Name, Desc, IconPath, BaseReqAlcohol)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetSkillCardDisplayInfo"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("SkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRank = Entry->CreateUserDefinedPin(TEXT("Rank"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Desc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Icon"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Req"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_LocKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rank"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 5100, 0);
        UEdGraphPin* OutNm = Res->CreateUserDefinedPin(TEXT("Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutDs = Res->CreateUserDefinedPin(TEXT("Desc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutIc = Res->CreateUserDefinedPin(TEXT("IconPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutRq = Res->CreateUserDefinedPin(TEXT("BaseReqAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Name"), 4900, 100)->FindPin(TEXT("L_Name")), OutNm);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Desc"), 4900, 160)->FindPin(TEXT("L_Desc")), OutDs);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Icon"), 4900, 220)->FindPin(TEXT("L_Icon")), OutIc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Req"), 4900, 280)->FindPin(TEXT("L_Req")), OutRq);

        UK2Node_CallFunction* ValidID = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 180, -140);
        DGRBP::Connect(InID, ValidID->FindPin(TEXT("A")));
        ValidID->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrID = DGRBP::AddBranch(G, 360, -140);
        DGRBP::Exec(Entry, BrID);
        DGRBP::Connect(ValidID->GetReturnValuePin(), BrID->GetConditionPin());
        DGRBP::Exec(BrID, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 180, 120);
        DGRBP::Connect(InRank, ClampR->FindPin(TEXT("Value")));
        ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
        ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("4");
        UK2Node_VariableSet* SetR = DGRBP::AddLocalVarSet(G, G, TEXT("L_Rank"), 220, 0);
        DGRBP::Connect(ClampR->GetReturnValuePin(), SetR->FindPin(TEXT("L_Rank")));
        DGRBP::Exec(BrID, SetR, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* RowNamePin = Detail::MakeZeroPaddedName(G, TEXT("DA_SkillItemV2_"), InID, 4, 420, 180);
        UK2Node_GetDataTableRow* GetSR = DGRBP::AddGetDataTableRow(G, SkillCardsDT, 1700, 0);
        DGRBP::Connect(RowNamePin, GetSR->GetRowNamePin());
        DGRBP::Exec(SetR, GetSR);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, SkillCardsDT->RowStruct, 2000, 260);
        if (!DGRBP::RequireConnect(GetSR->GetResultPin(), Brk->FindPin(SkillCardsDT->RowStruct->GetFName()), OutErr, TEXT("SkillCardsDT Break"))) {
            return nullptr;
        }
        UEdGraphPin* PLocKey = DGRBP::FindStructPin(Brk, TEXT("LocKey"));
        UEdGraphPin* PIc1 = DGRBP::FindStructPin(Brk, TEXT("IconR1"));
        UEdGraphPin* PIc2 = DGRBP::FindStructPin(Brk, TEXT("IconR2"));
        UEdGraphPin* PIc3 = DGRBP::FindStructPin(Brk, TEXT("IconR3"));
        UEdGraphPin* PIc4 = DGRBP::FindStructPin(Brk, TEXT("IconR4"));
        UEdGraphPin* PRq1 = DGRBP::FindStructPin(Brk, TEXT("RankReqR1"));
        UEdGraphPin* PRq2 = DGRBP::FindStructPin(Brk, TEXT("RankReqR2"));
        UEdGraphPin* PRq3 = DGRBP::FindStructPin(Brk, TEXT("RankReqR3"));
        UEdGraphPin* PRq4 = DGRBP::FindStructPin(Brk, TEXT("RankReqR4"));
        if (!PLocKey || !PIc1 || !PIc2 || !PIc3 || !PIc4 || !PRq1 || !PRq2 || !PRq3 || !PRq4) {
            OutErr = TEXT("Missing expected fields on ST_DGR_SkillCards");
            return nullptr;
        }

        auto PickByRankStr = [&](UEdGraphPin* P1, UEdGraphPin* P2, UEdGraphPin* P3, UEdGraphPin* P4, int32 X, int32 Y) -> UEdGraphPin* {
            UEdGraphPin* LR = DGRBP::AddLocalVarGet(G, G, TEXT("L_Rank"), X, Y + 140)->FindPin(TEXT("L_Rank"));
            auto EqR = [&](int32 V, int32 OX) {
                UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, Y + 140);
                DGRBP::Connect(LR, E->FindPin(TEXT("A")));
                E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
                return E->GetReturnValuePin();
            };
            UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 160, Y);
            DGRBP::Connect(EqR(4, X + 160), S4->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P4, S4->FindPin(TEXT("A")));
            DGRBP::Connect(P1, S4->FindPin(TEXT("B")));
            UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 320, Y);
            DGRBP::Connect(EqR(3, X + 320), S3->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P3, S3->FindPin(TEXT("A")));
            DGRBP::Connect(S4->GetReturnValuePin(), S3->FindPin(TEXT("B")));
            UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 480, Y);
            DGRBP::Connect(EqR(2, X + 480), S2->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P2, S2->FindPin(TEXT("A")));
            DGRBP::Connect(S3->GetReturnValuePin(), S2->FindPin(TEXT("B")));
            return S2->GetReturnValuePin();
        };

        auto PickByRankInt = [&](UEdGraphPin* P1, UEdGraphPin* P2, UEdGraphPin* P3, UEdGraphPin* P4, int32 X, int32 Y) -> UEdGraphPin* {
            UEdGraphPin* LR = DGRBP::AddLocalVarGet(G, G, TEXT("L_Rank"), X, Y + 140)->FindPin(TEXT("L_Rank"));
            auto EqR = [&](int32 V, int32 OX) {
                UK2Node_CallFunction* E = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), OX, Y + 140);
                DGRBP::Connect(LR, E->FindPin(TEXT("A")));
                E->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(V);
                return E->GetReturnValuePin();
            };
            UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 160, Y);
            DGRBP::Connect(EqR(4, X + 160), S4->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P4, S4->FindPin(TEXT("A")));
            DGRBP::Connect(P1, S4->FindPin(TEXT("B")));
            UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 320, Y);
            DGRBP::Connect(EqR(3, X + 320), S3->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P3, S3->FindPin(TEXT("A")));
            DGRBP::Connect(S4->GetReturnValuePin(), S3->FindPin(TEXT("B")));
            UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X + 480, Y);
            DGRBP::Connect(EqR(2, X + 480), S2->FindPin(TEXT("bPickA")));
            DGRBP::Connect(P2, S2->FindPin(TEXT("A")));
            DGRBP::Connect(S3->GetReturnValuePin(), S2->FindPin(TEXT("B")));
            return S2->GetReturnValuePin();
        };

        UK2Node_VariableSet* SetLK = DGRBP::AddLocalVarSet(G, G, TEXT("L_LocKey"), 2060, 0);
        DGRBP::Connect(PLocKey, SetLK->FindPin(TEXT("L_LocKey")));
        DGRBP::Exec(GetSR, SetLK, GetSR->GetThenPin()->PinName);

        UK2Node_VariableSet* SetIc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Icon"), 2300, 0);
        DGRBP::Connect(PickByRankStr(PIc1, PIc2, PIc3, PIc4, 2100, 560), SetIc->FindPin(TEXT("L_Icon")));
        DGRBP::Exec(SetLK, SetIc);

        UK2Node_VariableSet* SetRq = DGRBP::AddLocalVarSet(G, G, TEXT("L_Req"), 2540, 0);
        DGRBP::Connect(PickByRankInt(PRq1, PRq2, PRq3, PRq4, 2700, 560), SetRq->FindPin(TEXT("L_Req")));
        DGRBP::Exec(SetIc, SetRq);

        // Name lookup in DT_DGR_Loc_Trick
        UEdGraphPin* LKPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_LocKey"), 2720, 140)->FindPin(TEXT("L_LocKey"));
        UK2Node_CallFunction* NameRow = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2880, 140);
        DGRBP::Connect(LKPin, NameRow->FindPin(TEXT("InString")));
        UK2Node_CallFunction* LookNm = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 3080, 0);
        LookNm->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("Trick");
        DGRBP::Connect(NameRow->GetReturnValuePin(), LookNm->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, LookNm->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(SetRq, LookNm);

        UK2Node_VariableSet* SetNm = DGRBP::AddLocalVarSet(G, G, TEXT("L_Name"), 3380, 0);
        DGRBP::Connect(LookNm->FindPin(TEXT("LocalizedText")), SetNm->FindPin(TEXT("L_Name")));
        DGRBP::Exec(LookNm, SetNm);

        // DescKey: passive SYS_00TRK_101_00_01 -> SYS_00TRK_101_01; active SYS_00TRK_01_00 -> SYS_00TRK_01_0{Rank}
        UK2Node_CallFunction* IsPassive = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 3540, 180);
        DGRBP::Connect(LKPin, IsPassive->FindPin(TEXT("SearchIn")));
        IsPassive->FindPin(TEXT("Substring"))->DefaultValue = TEXT("_00_");

        UK2Node_CallFunction* RepPass = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Replace"), 3740, 140);
        DGRBP::Connect(LKPin, RepPass->FindPin(TEXT("SourceString")));
        RepPass->FindPin(TEXT("From"))->DefaultValue = TEXT("_00_");
        RepPass->FindPin(TEXT("To"))->DefaultValue = TEXT("_");

        UK2Node_CallFunction* RStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 3540, 320);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Rank"), 3400, 320)->FindPin(TEXT("L_Rank")), RStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RepTo = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3720, 320);
        RepTo->FindPin(TEXT("A"))->DefaultValue = TEXT("_0");
        DGRBP::Connect(RStr->GetReturnValuePin(), RepTo->FindPin(TEXT("B")));
        // Replace trailing "_00" ONLY (avoid touching "SYS_00TRK" prefix!)
        UK2Node_CallFunction* ChopAct = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), 3740, 240);
        DGRBP::Connect(LKPin, ChopAct->FindPin(TEXT("SourceString")));
        ChopAct->FindPin(TEXT("Count"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* RepAct = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3900, 260);
        DGRBP::Connect(ChopAct->GetReturnValuePin(), RepAct->FindPin(TEXT("A")));
        DGRBP::Connect(RepTo->GetReturnValuePin(), RepAct->FindPin(TEXT("B")));

        UK2Node_CallFunction* SelDesc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 4100, 180);
        DGRBP::Connect(IsPassive->GetReturnValuePin(), SelDesc->FindPin(TEXT("bPickA")));
        DGRBP::Connect(RepPass->GetReturnValuePin(), SelDesc->FindPin(TEXT("A")));
        DGRBP::Connect(RepAct->GetReturnValuePin(), SelDesc->FindPin(TEXT("B")));

        UK2Node_CallFunction* DescName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 4280, 180);
        DGRBP::Connect(SelDesc->GetReturnValuePin(), DescName->FindPin(TEXT("InString")));

        UK2Node_CallFunction* LookDesc = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 4480, 0);
        LookDesc->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("Trick");
        DGRBP::Connect(DescName->GetReturnValuePin(), LookDesc->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, LookDesc->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(SetNm, LookDesc);

        UK2Node_VariableSet* SetDs = DGRBP::AddLocalVarSet(G, G, TEXT("L_Desc"), 4780, 0);
        DGRBP::Connect(LookDesc->FindPin(TEXT("LocalizedText")), SetDs->FindPin(TEXT("L_Desc")));
        DGRBP::Exec(LookDesc, SetDs);

        DGRBP::Exec(SetDs, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetSR, Res, 2900, 380);
    }

    // 7. GetFamTrickDisplayInfo(TrickID: int32, CultureOverride: FString) -> (Name, Desc, IconPath, CutInCategory)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFamTrickDisplayInfo"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Desc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Icon"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cat"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_LocKey"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 4300, 0);
        UEdGraphPin* OutNm = Res->CreateUserDefinedPin(TEXT("Name"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutDs = Res->CreateUserDefinedPin(TEXT("Desc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutIc = Res->CreateUserDefinedPin(TEXT("IconPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OutCt = Res->CreateUserDefinedPin(TEXT("CutInCategory"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Name"), 4100, 100)->FindPin(TEXT("L_Name")), OutNm);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Desc"), 4100, 160)->FindPin(TEXT("L_Desc")), OutDs);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Icon"), 4100, 220)->FindPin(TEXT("L_Icon")), OutIc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cat"), 4100, 280)->FindPin(TEXT("L_Cat")), OutCt);

        UK2Node_CallFunction* ValidID = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 180, -140);
        DGRBP::Connect(InID, ValidID->FindPin(TEXT("A")));
        ValidID->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrID = DGRBP::AddBranch(G, 360, -140);
        DGRBP::Exec(Entry, BrID);
        DGRBP::Connect(ValidID->GetReturnValuePin(), BrID->GetConditionPin());
        DGRBP::Exec(BrID, Res, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* RowNamePin = Detail::MakeZeroPaddedName(G, TEXT("DA_FamSkillItem_"), InID, 4, 200, 180);
        UK2Node_GetDataTableRow* GetFT = DGRBP::AddGetDataTableRow(G, FamTricksDT, 1480, 0);
        DGRBP::Connect(RowNamePin, GetFT->GetRowNamePin());
        DGRBP::Exec(BrID, GetFT, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, FamTricksDT->RowStruct, 1780, 220);
        if (!DGRBP::RequireConnect(GetFT->GetResultPin(), Brk->FindPin(FamTricksDT->RowStruct->GetFName()), OutErr, TEXT("FamTricksDT Break"))) {
            return nullptr;
        }
        UEdGraphPin* PLocKey = DGRBP::FindStructPin(Brk, TEXT("LocKey"));
        UEdGraphPin* PIcon = DGRBP::FindStructPin(Brk, TEXT("IconTexture"));
        UEdGraphPin* PCat = DGRBP::FindStructPin(Brk, TEXT("CutInCategory"));
        if (!PLocKey || !PIcon || !PCat) {
            OutErr = TEXT("Missing expected fields (LocKey/IconTexture/CutInCategory) on ST_DGR_FamTricks");
            return nullptr;
        }

        UK2Node_VariableSet* SetLK = DGRBP::AddLocalVarSet(G, G, TEXT("L_LocKey"), 1840, 0);
        DGRBP::Connect(PLocKey, SetLK->FindPin(TEXT("L_LocKey")));
        UK2Node_VariableSet* SetIc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Icon"), 2060, 0);
        DGRBP::Connect(PIcon, SetIc->FindPin(TEXT("L_Icon")));
        UK2Node_VariableSet* SetCt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cat"), 2280, 0);
        DGRBP::Connect(PCat, SetCt->FindPin(TEXT("L_Cat")));
        DGRBP::Exec(GetFT, SetLK, GetFT->GetThenPin()->PinName);
        DGRBP::Exec(SetLK, SetIc);
        DGRBP::Exec(SetIc, SetCt);

        UEdGraphPin* LKPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_LocKey"), 2460, 140)->FindPin(TEXT("L_LocKey"));
        UK2Node_CallFunction* NameRow = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 2640, 140);
        DGRBP::Connect(LKPin, NameRow->FindPin(TEXT("InString")));
        UK2Node_CallFunction* LookNm = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 2840, 0);
        LookNm->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("FamRule");
        DGRBP::Connect(NameRow->GetReturnValuePin(), LookNm->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, LookNm->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(SetCt, LookNm);

        UK2Node_VariableSet* SetNm = DGRBP::AddLocalVarSet(G, G, TEXT("L_Name"), 3140, 0);
        DGRBP::Connect(LookNm->FindPin(TEXT("LocalizedText")), SetNm->FindPin(TEXT("L_Name")));
        DGRBP::Exec(LookNm, SetNm);

        UK2Node_CallFunction* ChopDesc = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("LeftChop"), 3240, 160);
        DGRBP::Connect(LKPin, ChopDesc->FindPin(TEXT("SourceString")));
        ChopDesc->FindPin(TEXT("Count"))->DefaultValue = TEXT("3");
        UK2Node_CallFunction* RepDesc = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 3360, 160);
        DGRBP::Connect(ChopDesc->GetReturnValuePin(), RepDesc->FindPin(TEXT("A")));
        RepDesc->FindPin(TEXT("B"))->DefaultValue = TEXT("_01");
        UK2Node_CallFunction* DescRow = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 3480, 160);
        DGRBP::Connect(RepDesc->GetReturnValuePin(), DescRow->FindPin(TEXT("InString")));
        UK2Node_CallFunction* LookDs = DGRBP::AddSelfCall(G, TEXT("GetLocalizedRowFromTable"), 3680, 0);
        LookDs->FindPin(TEXT("TableCode"))->DefaultValue = TEXT("FamRule");
        DGRBP::Connect(DescRow->GetReturnValuePin(), LookDs->FindPin(TEXT("RowName")));
        DGRBP::Connect(InCult, LookDs->FindPin(TEXT("CultureOverride")));
        DGRBP::Exec(SetNm, LookDs);

        UK2Node_VariableSet* SetDs = DGRBP::AddLocalVarSet(G, G, TEXT("L_Desc"), 3980, 0);
        DGRBP::Connect(LookDs->FindPin(TEXT("LocalizedText")), SetDs->FindPin(TEXT("L_Desc")));
        DGRBP::Exec(LookDs, SetDs);

        DGRBP::Exec(SetDs, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetFT, Res, 2400, 340);
    }

    // 8. GetBarMenuStrings(CultureOverride: FString) -> localized labels for BarMenuPanel, BarCounter & diegetic 3D screens
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetBarMenuStrings"), Entry);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* ResLoc = DGRBP::AddSelfCall(G, TEXT("ResolveDGRLocale"), 180, 120);
        DGRBP::Connect(InCult, ResLoc->FindPin(TEXT("InCulture")));
        UK2Node_CallFunction* IsRu = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 380, 120);
        DGRBP::Connect(ResLoc->FindPin(TEXT("LocaleColumn")), IsRu->FindPin(TEXT("A")));
        IsRu->FindPin(TEXT("B"))->DefaultValue = TEXT("ru");

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 1100, 0);
        auto AddLocOut = [&](const TCHAR* PinName, const TCHAR* RuVal, const TCHAR* EnVal, int32 Y) {
            UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 640, Y);
            DGRBP::Connect(IsRu->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
            Sel->FindPin(TEXT("A"))->DefaultValue = RuVal;
            Sel->FindPin(TEXT("B"))->DefaultValue = EnVal;
            UEdGraphPin* OP = Res->CreateUserDefinedPin(PinName, DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
            DGRBP::Connect(Sel->GetReturnValuePin(), OP);
        };
        AddLocOut(TEXT("StartGameLabel"),    TEXT("Начать игру"),                 TEXT("Start Game"),              0);
        AddLocOut(TEXT("ContinuePrefix"),    TEXT("Продолжить игру ("),           TEXT("Continue Game ("),         70);
        AddLocOut(TEXT("LevelShort"),        TEXT("Ур. "),                        TEXT("Lv. "),                    140);
        AddLocOut(TEXT("RoundShort"),        TEXT(", Раунд "),                    TEXT(", Round "),               210);
        AddLocOut(TEXT("HardModeLabel"),     TEXT("Сложный режим (x1.5 / x1.25)"),TEXT("Hard Mode (x1.5 / x1.25)"),280);
        AddLocOut(TEXT("CashOutIdleLabel"),  TEXT("Обналичить монеты ада"),       TEXT("Cash Out Hell Coins"),     350);
        AddLocOut(TEXT("CashOutPrefix"),     TEXT("Обналичить: "),                TEXT("Cash Out: "),              420);
        AddLocOut(TEXT("CoinsShort"),        TEXT(" мон. (x"),                    TEXT(" coins (x"),               490);
        AddLocOut(TEXT("CreditsSuffix"),     TEXT(" кр."),                        TEXT(" cr."),                    560);
        AddLocOut(TEXT("WaitingDwarfLabel"), TEXT("Ожидание игрока..."),          TEXT("Waiting for dwarf..."),    630);
        AddLocOut(TEXT("NoTricksLabel"),     TEXT("Трюки: нет"),                  TEXT("Tricks: none"),            700);
        AddLocOut(TEXT("EmptyHandLabel"),    TEXT("Карт нет"),                    TEXT("No cards"),                770);
        AddLocOut(TEXT("SoulsLabel"),        TEXT("Души"),                        TEXT("Souls"),                   840);
        AddLocOut(TEXT("CoinFlipLabel"),     TEXT("Монетка"),                     TEXT("Coin Flip"),               910);
        AddLocOut(TEXT("HeavenLabel"),       TEXT("РАЙ"),                         TEXT("HEAVEN"),                  980);
        AddLocOut(TEXT("HellLabel"),         TEXT("АД"),                          TEXT("HELL"),                   1050);
        AddLocOut(TEXT("CounterUsePrompt"),  TEXT("Сесть за стойку / Продолжить игру"), TEXT("Sit at Counter / Continue Game"), 1120);
        AddLocOut(TEXT("FemmeLabel"),        TEXT("Фемм: "),                       TEXT("Femme: "),                   1190);
        AddLocOut(TEXT("FemmeSpeakerName"),  TEXT("Фемм"),                         TEXT("Femme"),                     1260);
        AddLocOut(TEXT("PlayBoardLabel"),    TEXT("Играть"),                       TEXT("Play"),                      1330);
        AddLocOut(TEXT("RerollBoardLabel"),  TEXT("Замена"),                       TEXT("Reroll"),                    1400);
        AddLocOut(TEXT("PickShotLabel"),     TEXT("Сыграть"),                      TEXT("Pick a Shot"),               1470);
        AddLocOut(TEXT("StandUpLabel"),      TEXT("Встать [ESC]"),                 TEXT("Stand Up [ESC]"),            1540);
        AddLocOut(TEXT("StopGameLabel"),     TEXT("Завершить"),                    TEXT("Stop Game"),                 1610);
        AddLocOut(TEXT("StopCoinLabel"),     TEXT("Остановить [Space]"),           TEXT("Stop [Space]"),              1680);
        AddLocOut(TEXT("AcceptRuleLabel"),   TEXT("Принять"),                      TEXT("Accept"),                    1750);
        AddLocOut(TEXT("RerollRuleLabel"),   TEXT("Заменить"),                     TEXT("Change"),                    1820);
        AddLocOut(TEXT("HintPhase1"),        TEXT("Запомните стопки: Играть или Замена"), TEXT("Memorize shots: Play or Reroll"), 1890);
        AddLocOut(TEXT("CardRequiredAlcoholLabel"), TEXT("Требуемое опьянение: "), TEXT("Required intoxication: "), 1950);
        AddLocOut(TEXT("HintPhase3"),        TEXT("Сыграйте карту или перейдите к выбору стопки"), TEXT("Play a card or pick a shot"), 1960);
        AddLocOut(TEXT("HintPhase3Target"),  TEXT("Кликните по стопке на стойке для карты"), TEXT("Click a shot on the counter for the card"), 2030);
        AddLocOut(TEXT("HintPhase4"),        TEXT("Остановите монетку [Space]"),   TEXT("Stop the coin [Space]"),     2100);
        AddLocOut(TEXT("HintPhase5"),        TEXT("Наведите на стопку и кликните"), TEXT("Hover and click a shot"),   2170);
        AddLocOut(TEXT("HintPhase5TwoHands"),TEXT("Выберите две стопки на стойке"), TEXT("Pick two shots"),           2240);
        AddLocOut(TEXT("HintPhase10"),       TEXT("Фемм предлагает трюк"),         TEXT("Femme proposes a trick"),    2310);
        AddLocOut(TEXT("IWShortLabel"),      TEXT("ЖВ "),                          TEXT("IW "),                       2380);
        AddLocOut(TEXT("ConfirmStopTitle"),  TEXT("Точно завершить игру?\nБудет объявлена ничья и произойдёт сброс до Раунда 1 текущего уровня"), TEXT("End the game?\nA draw will be declared and progress will reset to Round 1 of the current level"), 2450);
        AddLocOut(TEXT("ConfirmYesLabel"),   TEXT("Да"),                           TEXT("Yes"),                       2520);
        AddLocOut(TEXT("ConfirmNoLabel"),    TEXT("Нет"),                          TEXT("No"),                        2590);
        AddLocOut(TEXT("LiverLevelPrefix"),  TEXT("Уровень печени: "),             TEXT("Liver Level: "),             2660);
        AddLocOut(TEXT("MaxLabel"),          TEXT("MAX"),                          TEXT("MAX"),                       2730);
        AddLocOut(TEXT("MetaAlcPrefix"),     TEXT("Опьянение: "),                  TEXT("Alcohol Max: "),             2800);
        AddLocOut(TEXT("MetaHandPrefix"),    TEXT("Рука: "),                       TEXT("Hand: "),                    2870);
        AddLocOut(TEXT("MetaTricksPrefix"),  TEXT("Трюки: "),                      TEXT("Tricks: "),                  2940);
        AddLocOut(TEXT("MetaIWPrefix"),      TEXT("Железная воля: "),              TEXT("Iron Will: "),               3010);
        AddLocOut(TEXT("MetaCoinsPrefix"),   TEXT("Монеты: "),                     TEXT("Coins: "),                   3080);
        AddLocOut(TEXT("MetaSoulsPrefix"),   TEXT("Души: "),                       TEXT("Souls: "),                   3150);
        AddLocOut(TEXT("HandLimitExceeded"), TEXT("Превышен лимит руки"),          TEXT("Hand Size Limit Exceeded"),  3220);
        AddLocOut(TEXT("DiscardBtn"),        TEXT("Сбросить"),                     TEXT("Discard"),                   3290);
        // Bug #5: Draw offer choice labels
        AddLocOut(TEXT("DrawRestartLabel"),      TEXT("Начать заново"),             TEXT("Restart Round"),             3360);
        AddLocOut(TEXT("DrawContinueLaterLabel"),TEXT("Продолжить позже"),          TEXT("Continue Later"),            3430);
        AddLocOut(TEXT("HintPhase13"),           TEXT("Ничья! Начать раунд заново или продолжить позже?"), TEXT("Draw! Restart round or continue later?"), 3500);
        DGRBP::Exec(Entry, Res);
    }

    // 9. GetLevelUpToastStrings(CultureOverride: FString) -> unobtrusive top-right level-up toast labels (Bug #2)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetLevelUpToastStrings"), Entry);
        UEdGraphPin* InCult = Entry->CreateUserDefinedPin(TEXT("CultureOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);

        UK2Node_CallFunction* ResLoc = DGRBP::AddSelfCall(G, TEXT("ResolveDGRLocale"), 180, 120);
        DGRBP::Connect(InCult, ResLoc->FindPin(TEXT("InCulture")));
        UK2Node_CallFunction* IsRu = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), 380, 120);
        DGRBP::Connect(ResLoc->FindPin(TEXT("LocaleColumn")), IsRu->FindPin(TEXT("A")));
        IsRu->FindPin(TEXT("B"))->DefaultValue = TEXT("ru");

        UK2Node_FunctionResult* Res = Detail::MakeResult(G, 1020, 0);
        auto AddLocOut = [&](const TCHAR* PinName, const TCHAR* RuVal, const TCHAR* EnVal, int32 Y) {
            UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 640, Y);
            DGRBP::Connect(IsRu->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
            Sel->FindPin(TEXT("A"))->DefaultValue = RuVal;
            Sel->FindPin(TEXT("B"))->DefaultValue = EnVal;
            UEdGraphPin* OP = Res->CreateUserDefinedPin(PinName, DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
            DGRBP::Connect(Sel->GetReturnValuePin(), OP);
        };
        AddLocOut(TEXT("HeaderPrefix"),   TEXT("ПОВЫШЕНИЕ УРОВНЯ: "), TEXT("LEVEL UP: "),          0);
        AddLocOut(TEXT("AlcMaxLabel"),    TEXT("Предел опьянения: "), TEXT("Max Intoxication: "),  70);
        AddLocOut(TEXT("HandLimitLabel"), TEXT("Лимит руки: "),       TEXT("Hand Limit: "),        140);
        AddLocOut(TEXT("TricksLabel"),    TEXT("Трюки: "),            TEXT("Tricks: "),            210);
        AddLocOut(TEXT("IronWillLabel"),  TEXT("Железная воля: "),    TEXT("Iron Will: "),         280);
        AddLocOut(TEXT("SoulCapLabel"),   TEXT("Вместимость душ: "),  TEXT("Soul Capacity: "),     350);
        DGRBP::Exec(Entry, Res);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRLocalization
