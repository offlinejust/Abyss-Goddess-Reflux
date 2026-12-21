#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildBattleMath.h"

#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DGRDeckRules {

inline UK2Node_FunctionResult* AddFuncResult(UEdGraph* G, int32 X, int32 Y) {
    return DGRBattleMath::AddFuncResult(G, X, Y);
}

// Helper: build RowName FName from Prefix + 4-digit zero-padded ID (e.g. "DA_Drink_" + 10 -> "DA_Drink_0010")
inline UEdGraphPin* MakeFourDigitRowName(UEdGraph* G, const TCHAR* Prefix, UEdGraphPin* IdPin, int32 X, int32 Y) {
    UEdGraphPin* Lt10 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("10"), X, Y);
    UEdGraphPin* Lt100 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("100"), X, Y + 50);
    UEdGraphPin* Lt1000 = DGRBattleMath::MakeIntBinOp(G, TEXT("Less_IntInt"), IdPin, nullptr, TEXT("1000"), X, Y + 100);

    UK2Node_CallFunction* Sel0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 160, Y + 100);
    Sel0->FindPin(TEXT("A"))->DefaultValue = TEXT("0");
    Sel0->FindPin(TEXT("B"))->DefaultValue = TEXT("");
    DGRBP::Connect(Lt1000, Sel0->FindPin(TEXT("bPickA")));

    UK2Node_CallFunction* Sel00 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 340, Y + 60);
    Sel00->FindPin(TEXT("A"))->DefaultValue = TEXT("00");
    DGRBP::Connect(Sel0->GetReturnValuePin(), Sel00->FindPin(TEXT("B")));
    DGRBP::Connect(Lt100, Sel00->FindPin(TEXT("bPickA")));

    UK2Node_CallFunction* Sel000 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X + 520, Y + 20);
    Sel000->FindPin(TEXT("A"))->DefaultValue = TEXT("000");
    DGRBP::Connect(Sel00->GetReturnValuePin(), Sel000->FindPin(TEXT("B")));
    DGRBP::Connect(Lt10, Sel000->FindPin(TEXT("bPickA")));

    UK2Node_CallFunction* IdStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), X + 520, Y + 120);
    DGRBP::Connect(IdPin, IdStr->FindPin(TEXT("InInt")));

    UK2Node_CallFunction* PadStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + 700, Y + 60);
    DGRBP::Connect(Sel000->GetReturnValuePin(), PadStr->FindPin(TEXT("A")));
    DGRBP::Connect(IdStr->GetReturnValuePin(), PadStr->FindPin(TEXT("B")));

    UK2Node_CallFunction* FullStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), X + 860, Y + 60);
    FullStr->FindPin(TEXT("A"))->DefaultValue = Prefix;
    DGRBP::Connect(PadStr->GetReturnValuePin(), FullStr->FindPin(TEXT("B")));

    UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X + 1020, Y + 60);
    DGRBP::Connect(FullStr->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));
    return RowNm->GetReturnValuePin();
}

// Helper: extract 4-digit integer immediately following Marker (e.g. "DA_Drink_" or "DA_FamSkillItem_")
inline UEdGraphPin* ExtractIdAfterMarker(UEdGraph* G, UEdGraphPin* StrPin, const TCHAR* Marker, int32 X, int32 Y) {
    UK2Node_CallFunction* Spl = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), X, Y);
    DGRBP::Connect(StrPin, Spl->FindPin(TEXT("SourceString")));
    Spl->FindPin(TEXT("InStr"))->DefaultValue = Marker;
    UK2Node_CallFunction* Sub = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("GetSubstring"), X + 220, Y);
    DGRBP::Connect(Spl->FindPin(TEXT("RightS")), Sub->FindPin(TEXT("SourceString")));
    Sub->FindPin(TEXT("StartIndex"))->DefaultValue = TEXT("0");
    Sub->FindPin(TEXT("Length"))->DefaultValue = TEXT("4");
    UK2Node_CallFunction* ToI = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), X + 420, Y);
    DGRBP::Connect(Sub->GetReturnValuePin(), ToI->FindPin(TEXT("InString")));
    return ToI->GetReturnValuePin();
}

// Helper: extract int after KeyPrefix up to EndDelim (or fallback DefaultStr if KeyPrefix absent)
inline UEdGraphPin* ExtractJsonInt(UEdGraph* G, UEdGraphPin* StrPin, const TCHAR* KeyPrefix, const TCHAR* EndDelim,
                                   const TCHAR* DefaultStr, int32 X, int32 Y) {
    UK2Node_CallFunction* Spl1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), X, Y);
    DGRBP::Connect(StrPin, Spl1->FindPin(TEXT("SourceString")));
    Spl1->FindPin(TEXT("InStr"))->DefaultValue = KeyPrefix;
    UK2Node_CallFunction* Spl2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), X + 220, Y);
    DGRBP::Connect(Spl1->FindPin(TEXT("RightS")), Spl2->FindPin(TEXT("SourceString")));
    Spl2->FindPin(TEXT("InStr"))->DefaultValue = EndDelim;
    UK2Node_CallFunction* ToI = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), X + 440, Y);
    DGRBP::Connect(Spl2->FindPin(TEXT("LeftS")), ToI->FindPin(TEXT("InString")));
    return DGRBattleMath::MakeSelectInt(G, Spl1->GetReturnValuePin(), ToI->GetReturnValuePin(), nullptr, nullptr, DefaultStr, X + 620, Y);
}

// Helper: extract float after KeyPrefix up to EndDelim (or fallback DefaultStr if KeyPrefix absent)
inline UEdGraphPin* ExtractJsonFloat(UEdGraph* G, UEdGraphPin* StrPin, const TCHAR* KeyPrefix, const TCHAR* EndDelim,
                                     const TCHAR* DefaultStr, int32 X, int32 Y) {
    UK2Node_CallFunction* Spl1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), X, Y);
    DGRBP::Connect(StrPin, Spl1->FindPin(TEXT("SourceString")));
    Spl1->FindPin(TEXT("InStr"))->DefaultValue = KeyPrefix;
    UK2Node_CallFunction* Spl2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), X + 220, Y);
    DGRBP::Connect(Spl1->FindPin(TEXT("RightS")), Spl2->FindPin(TEXT("SourceString")));
    Spl2->FindPin(TEXT("InStr"))->DefaultValue = EndDelim;
    UK2Node_CallFunction* ToF = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToFloat"), X + 440, Y);
    DGRBP::Connect(Spl2->FindPin(TEXT("LeftS")), ToF->FindPin(TEXT("InString")));
    return DGRBattleMath::MakeSelectFloat(G, Spl1->GetReturnValuePin(), ToF->GetReturnValuePin(), nullptr, nullptr, DefaultStr, X + 620, Y);
}

inline UBlueprint* BuildDeckAndRulesBlueprint(UBlueprint* BattleMathBP, FString& OutErr) {
    if (!BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("BattleMathBP must be compiled before BuildDeckAndRulesBlueprint");
        return nullptr;
    }

    UDataTable* DrinksDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"), OutErr);
    if (!DrinksDT || !DrinksDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_Drinks"); return nullptr; }
    UDataTable* DeckTemplatesDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_DeckTemplates.DT_DGR_DeckTemplates"), OutErr);
    if (!DeckTemplatesDT || !DeckTemplatesDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_DeckTemplates"); return nullptr; }
    UDataTable* SkillCardsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_SkillCards.DT_DGR_SkillCards"), OutErr);
    if (!SkillCardsDT || !SkillCardsDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_SkillCards"); return nullptr; }
    UDataTable* FamTricksDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamTricks.DT_DGR_FamTricks"), OutErr);
    if (!FamTricksDT || !FamTricksDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_FamTricks"); return nullptr; }
    UDataTable* GameLevelsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_GameLevels.DT_DGR_GameLevels"), OutErr);
    if (!GameLevelsDT || !GameLevelsDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_GameLevels"); return nullptr; }
    UDataTable* MainRuleDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_MainGameRule.DT_DGR_MainGameRule"), OutErr);
    if (!MainRuleDT || !MainRuleDT->RowStruct) { OutErr = TEXT("Failed to load DT_DGR_MainGameRule"); return nullptr; }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DeckAndRules"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_DeckAndRules");
        return nullptr;
    }

    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr)) {
        CDO->SetReplicates(false);
    }

    UClass* MathClass = BattleMathBP->GeneratedClass;

    // Member variables (6-bottle cache variables removed; board uses native PickDrink)
    DGRBP::AddVariable(BP, TEXT("UnlockedDrinkIDs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("BoostedSpecialDrinkIDs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("BoardDrinkIDs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("BoardDrinkAlcohols"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("BoardSpecialCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("LastBoardDeckBonus"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    auto IntOp = [](UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeIntBinOp(G, Op, A, B, BDef, X, Y);
    };
    auto FloatOp = [](UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeFloatBinOp(G, Op, A, B, BDef, X, Y);
    };
    auto SelInt = [](UEdGraph* G, UEdGraphPin* C, UEdGraphPin* A, const TCHAR* ADef, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeSelectInt(G, C, A, ADef, B, BDef, X, Y);
    };
    auto SelFloat = [](UEdGraph* G, UEdGraphPin* C, UEdGraphPin* A, const TCHAR* ADef, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeSelectFloat(G, C, A, ADef, B, BDef, X, Y);
    };

    // -----------------------------------------------------------------------
    // 1. ResetToInitialDeck(): UnlockedDrinkIDs = [10, 20], BoostedSpecialDrinkIDs = []
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResetToInitialDeck"), Entry);

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 160, 160);
        UK2Node_CallArrayFunction* ClrUnl = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 340, 0);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), ClrUnl->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(Entry, ClrUnl);

        UK2Node_CallArrayFunction* Add10 = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 620, 0);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), Add10->FindPin(TEXT("TargetArray")));
        Add10->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("10");
        DGRBP::Exec(ClrUnl, Add10);

        UK2Node_CallArrayFunction* Add20 = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 900, 0);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), Add20->FindPin(TEXT("TargetArray")));
        Add20->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("20");
        DGRBP::Exec(Add10, Add20);

        UK2Node_VariableGet* GetBoost = DGRBP::AddVarGet(G, TEXT("BoostedSpecialDrinkIDs"), 940, 160);
        UK2Node_CallArrayFunction* ClrBoost = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1180, 0);
        DGRBP::Connect(GetBoost->FindPin(TEXT("BoostedSpecialDrinkIDs")), ClrBoost->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(Add20, ClrBoost);
    }

    // BeginPlay -> ResetToInitialDeck
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
        if (!EG) return nullptr;
        UK2Node_Event* EvBP = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_CallFunction* CallReset = DGRBP::AddSelfCall(EG, TEXT("ResetToInitialDeck"), 320, 0);
        DGRBP::Exec(EvBP, CallReset);
    }

    // -----------------------------------------------------------------------
    // 2. UnlockDrink(DrinkID: int)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UnlockDrink"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 180, 140);
        UK2Node_CallArrayFunction* AddU = DGRBP::AddArrayCall(G, TEXT("Array_AddUnique"), 420, 0);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), AddU->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InID, AddU->FindPin(TEXT("NewItem")));
        DGRBP::Exec(Entry, AddU);
    }

    // -----------------------------------------------------------------------
    // 3. IsDrinkUnlocked(DrinkID: int) -> bUnlocked: bool
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsDrinkUnlocked"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 180, 140);
        UK2Node_CallArrayFunction* Cont = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 420, 100);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), Cont->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(InID, Cont->FindPin(TEXT("ItemToFind")));

        UK2Node_FunctionResult* Res = AddFuncResult(G, 720, 0);
        UEdGraphPin* OutB = Res->CreateUserDefinedPin(TEXT("bUnlocked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(Cont->GetReturnValuePin(), OutB);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 4. GetUnlockedSpecialCount(bIncludeAstarquila: bool) -> Count: int
    //    Data-driven via DT_DGR_Drinks (bIsSpecial && (!bDrawOnlyByTransform || bIncludeAstarquila))
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetUnlockedSpecialCount"), Entry);
        UEdGraphPin* InAst = Entry->CreateUserDefinedPin(TEXT("bIncludeAstarquila"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 120, 160);
        UK2Node_CallArrayFunction* LenU = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 300, 160);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), LenU->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 300, 240);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrLoop);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GetIdx->FindPin(TEXT("L_Idx")), LenU->GetReturnValuePin(), nullptr, 460, 180), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetElem = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 740, 180);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), GetElem->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), GetElem->FindPin(TEXT("Index")));

        UEdGraphPin* RowNm = MakeFourDigitRowName(G, TEXT("DA_Drink_"), GetElem->FindPin(TEXT("Item")), 960, 180);
        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, DrinksDT, 1020, 0);
        DGRBP::Connect(RowNm, GetR->GetRowNamePin());
        DGRBP::Exec(BrLoop, GetR, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DrinksDT->RowStruct, 1300, 180);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(DrinksDT->RowStruct->GetFName()));
        UEdGraphPin* PSpec = DGRBP::FindStructPin(Brk, TEXT("bIsSpecial"));
        UEdGraphPin* POnlyX = DGRBP::FindStructPin(Brk, TEXT("bDrawOnlyByTransform"));
        if (!PSpec || !POnlyX) { OutErr = TEXT("Missing bIsSpecial/bDrawOnlyByTransform on ST_DGR_Drinks"); return nullptr; }

        UK2Node_CallFunction* NotOnlyX = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1540, 220);
        DGRBP::Connect(POnlyX, NotOnlyX->FindPin(TEXT("A")));
        UEdGraphPin* OkTrans = IntOp(G, TEXT("BooleanOR"), NotOnlyX->GetReturnValuePin(), InAst, nullptr, 1720, 220);
        UEdGraphPin* CountIt = IntOp(G, TEXT("BooleanAND"), PSpec, OkTrans, nullptr, 1880, 180);

        UK2Node_IfThenElse* BrCnt = DGRBP::AddBranch(G, 1980, 0);
        DGRBP::Exec(GetR, BrCnt, GetR->GetThenPin()->PinName);
        DGRBP::Connect(CountIt, BrCnt->GetConditionPin());

        UK2Node_VariableGet* GetC = DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), 2160, 140);
        UK2Node_VariableSet* SetC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cnt"), 2340, -60);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetC->FindPin(TEXT("L_Cnt")), nullptr, TEXT("1"), 2260, 140), SetC->FindPin(TEXT("L_Cnt")));
        DGRBP::Exec(BrCnt, SetC, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2600, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetIdx->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), 2460, 200), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetC, IncI);
        DGRBP::Exec(BrCnt, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, IncI, 1200, 360);
        DGRBP::Exec(IncI, BrLoop);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 820, -240);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Count"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cnt"), 640, -200)->FindPin(TEXT("L_Cnt")), OutC);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 5. GetDrinkMetadata(DrinkID: int, FamCurrentAlcohol: int)
    //    -> (Alcohol, bIsSpecial, bIgnorePerGlassEffects, SpecialSkillID)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetDrinkMetadata"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFamAlc = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Spec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ign"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Skill"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UEdGraphPin* RowName = MakeFourDigitRowName(G, TEXT("DA_Drink_"), InID, 180, 140);
        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, DrinksDT, 940, 0);
        DGRBP::Connect(RowName, GetRow->GetRowNamePin());
        DGRBP::Exec(Entry, GetRow);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DrinksDT->RowStruct, 1240, 160);
        DGRBP::Connect(GetRow->GetResultPin(), Brk->FindPin(DrinksDT->RowStruct->GetFName()));

        UEdGraphPin* PAlc = DGRBP::FindStructPin(Brk, TEXT("Alcohol"));
        UEdGraphPin* PSpec = DGRBP::FindStructPin(Brk, TEXT("bIsSpecial"));
        UEdGraphPin* PFollow = DGRBP::FindStructPin(Brk, TEXT("bAlcoholFollowsBartender"));
        UEdGraphPin* PIgn = DGRBP::FindStructPin(Brk, TEXT("bIgnorePerGlassAlcoholEffects"));
        UEdGraphPin* PAddSkill = DGRBP::FindStructPin(Brk, TEXT("AdditionalSpecialSkill"));
        if (!PAlc || !PSpec || !PFollow || !PIgn || !PAddSkill) {
            OutErr = TEXT("Missing expected field on ST_DGR_Drinks");
            return nullptr;
        }

        UEdGraphPin* ClampedFam = DGRBattleMath::MakeClampInt(G, InFamAlc, nullptr, TEXT("-99"), nullptr, TEXT("99"), 1540, 120);
        UEdGraphPin* EffAlc = SelInt(G, PFollow, ClampedFam, nullptr, PAlc, nullptr, 1740, 120);

        UK2Node_VariableSet* SetAlc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Alc"), 1940, 0);
        DGRBP::Connect(EffAlc, SetAlc->FindPin(TEXT("L_Alc")));
        DGRBP::Exec(GetRow, SetAlc, GetRow->GetThenPin()->PinName);

        UK2Node_VariableSet* SetSpec = DGRBP::AddLocalVarSet(G, G, TEXT("L_Spec"), 2160, 0);
        DGRBP::Connect(PSpec, SetSpec->FindPin(TEXT("L_Spec")));
        DGRBP::Exec(SetAlc, SetSpec);

        UK2Node_VariableSet* SetIgn = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ign"), 2380, 0);
        DGRBP::Connect(PIgn, SetIgn->FindPin(TEXT("L_Ign")));
        DGRBP::Exec(SetSpec, SetIgn);

        UK2Node_CallFunction* Right4 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Right"), 1940, 320);
        DGRBP::Connect(PAddSkill, Right4->FindPin(TEXT("SourceString")));
        Right4->FindPin(TEXT("Count"))->DefaultValue = TEXT("4");
        UK2Node_CallFunction* SkillInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 2160, 320);
        DGRBP::Connect(Right4->GetReturnValuePin(), SkillInt->FindPin(TEXT("InString")));

        UK2Node_VariableSet* SetSk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Skill"), 2600, 0);
        DGRBP::Connect(SkillInt->GetReturnValuePin(), SetSk->FindPin(TEXT("L_Skill")));
        DGRBP::Exec(SetIgn, SetSk);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2900, 0);
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("Alcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutSpec = Res->CreateUserDefinedPin(TEXT("bIsSpecial"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OutIgn = Res->CreateUserDefinedPin(TEXT("bIgnorePerGlassEffects"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OutSk = Res->CreateUserDefinedPin(TEXT("SpecialSkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc"), 2660, 140)->FindPin(TEXT("L_Alc")), OutAlc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Spec"), 2660, 200)->FindPin(TEXT("L_Spec")), OutSpec);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Ign"), 2660, 260)->FindPin(TEXT("L_Ign")), OutIgn);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Skill"), 2660, 320)->FindPin(TEXT("L_Skill")), OutSk);
        DGRBP::Exec(SetSk, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetRow, Res, 1000, 380);
    }

    // -----------------------------------------------------------------------
    // 6. SelectDeckTemplate(Roll0to99: int) -> (StrongCount: int, WeakCount: int)
    //    Reads live DT_DGR_DeckTemplates (DA_DeckTemplate00..03)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SelectDeckTemplate"), Entry);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll0to99"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_S"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_W"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Acc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Picked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UEdGraphPin* SafeRoll = DGRBattleMath::MakeClampInt(G, InRoll, nullptr, TEXT("0"), nullptr, TEXT("99"), 200, 160);
        UEdGraphNode* Prev = Entry;
        const TCHAR* RowNames[4] = { TEXT("DA_DeckTemplate00"), TEXT("DA_DeckTemplate01"), TEXT("DA_DeckTemplate02"), TEXT("DA_DeckTemplate03") };
        for (int32 i = 0; i < 4; ++i) {
            int32 BaseX = 320 + i * 1160;
            UK2Node_VariableGet* GetP = DGRBP::AddLocalVarGet(G, G, TEXT("L_Picked"), BaseX, 140);
            UK2Node_IfThenElse* BrNotP = DGRBP::AddBranch(G, BaseX + 140, 0);
            DGRBP::Exec(Prev, BrNotP, Prev == Entry ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));
            DGRBP::Connect(GetP->FindPin(TEXT("L_Picked")), BrNotP->GetConditionPin());

            UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, DeckTemplatesDT, BaseX + 340, 80);
            GetR->GetRowNamePin()->DefaultValue = RowNames[i];
            DGRBP::Exec(BrNotP, GetR, UEdGraphSchema_K2::PN_Else);

            UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DeckTemplatesDT->RowStruct, BaseX + 580, 240);
            DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(DeckTemplatesDT->RowStruct->GetFName()));
            UEdGraphPin* PRate = DGRBP::FindStructPin(Brk, TEXT("Rate"));
            UEdGraphPin* PS = DGRBP::FindStructPin(Brk, TEXT("StrongDrinkCount"));
            UEdGraphPin* PW = DGRBP::FindStructPin(Brk, TEXT("WeakDrinkCount"));
            if (!PRate || !PS || !PW) { OutErr = TEXT("Missing fields on ST_DGR_DeckTemplates"); return nullptr; }

            UEdGraphPin* RateIntPin = PRate;
            if (PRate->PinType.PinCategory == UEdGraphSchema_K2::PC_Float) {
                UK2Node_CallFunction* RndRate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), BaseX + 660, 180);
                DGRBP::Connect(PRate, RndRate->FindPin(TEXT("A")));
                RateIntPin = RndRate->GetReturnValuePin();
            }

            UK2Node_VariableGet* GetAcc = DGRBP::AddLocalVarGet(G, G, TEXT("L_Acc"), BaseX + 580, 120);
            UEdGraphPin* NewAcc = IntOp(G, TEXT("Add_IntInt"), GetAcc->FindPin(TEXT("L_Acc")), RateIntPin, nullptr, BaseX + 800, 140);
            UK2Node_VariableSet* SetAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Acc"), BaseX + 940, 80);
            DGRBP::Connect(NewAcc, SetAcc->FindPin(TEXT("L_Acc")));
            DGRBP::Exec(GetR, SetAcc, GetR->GetThenPin()->PinName);

            UEdGraphPin* Hit = IntOp(G, TEXT("Less_IntInt"), SafeRoll, SetAcc->FindPin(TEXT("Output_Get")), nullptr, BaseX + 940, 220);
            UK2Node_IfThenElse* BrHit = DGRBP::AddBranch(G, BaseX + 1100, 80);
            DGRBP::Exec(SetAcc, BrHit);
            DGRBP::Connect(Hit, BrHit->GetConditionPin());

            UK2Node_VariableSet* SetS = DGRBP::AddLocalVarSet(G, G, TEXT("L_S"), BaseX + 1260, 20);
            DGRBP::Connect(PS, SetS->FindPin(TEXT("L_S")));
            DGRBP::Exec(BrHit, SetS, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetW = DGRBP::AddLocalVarSet(G, G, TEXT("L_W"), BaseX + 1260, 100);
            DGRBP::Connect(PW, SetW->FindPin(TEXT("L_W")));
            DGRBP::Exec(SetS, SetW);

            UK2Node_VariableSet* SetPk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Picked"), BaseX + 1260, 180);
            SetPk->FindPin(TEXT("L_Picked"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetW, SetPk);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BaseX + 1420, 0);
            DGRBP::Exec(BrNotP, Merge, UEdGraphSchema_K2::PN_Then);
            DGRBP::ExecRowNotFoundWithLog(G, GetR, Merge, BaseX + 900, 360);
            DGRBP::Exec(BrHit, Merge, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetPk, Merge);
            Prev = Merge;
        }

        UK2Node_FunctionResult* Res = AddFuncResult(G, 5200, 0);
        UEdGraphPin* OutS = Res->CreateUserDefinedPin(TEXT("StrongCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutW = Res->CreateUserDefinedPin(TEXT("WeakCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_S"), 4980, 120)->FindPin(TEXT("L_S")), OutS);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_W"), 4980, 180)->FindPin(TEXT("L_W")), OutW);
        DGRBP::Exec(Prev, Res, TEXT("then_0"));
    }

    // -----------------------------------------------------------------------
    // 7. ApplyDrinkTransformRules(SourceDrinkID, ActiveTrickA, ActiveTrickB, RollTrickA, RollTrickB, RollMain1, RollMain2)
    //    -> ResultDrinkID: int
    //    Source classification (Alcohol >= 4) read from DT_DGR_Drinks;
    //    MainGameRule.DrinkTransformRules parsed live from DT_DGR_MainGameRule.RawMainGameRuleJSON.
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyDrinkTransformRules"), Entry);
        UEdGraphPin* InSrc = Entry->CreateUserDefinedPin(TEXT("SourceDrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InTA = Entry->CreateUserDefinedPin(TEXT("ActiveTrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InTB = Entry->CreateUserDefinedPin(TEXT("ActiveTrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRA = Entry->CreateUserDefinedPin(TEXT("RollTrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRB = Entry->CreateUserDefinedPin(TEXT("RollTrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRM1 = Entry->CreateUserDefinedPin(TEXT("RollMain1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRM2 = Entry->CreateUserDefinedPin(TEXT("RollMain2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_IsStrong"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Res"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Matched"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rules"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));

        UK2Node_VariableSet* InitRes = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 200, 0);
        DGRBP::Connect(InSrc, InitRes->FindPin(TEXT("L_Res")));
        DGRBP::Exec(Entry, InitRes);

        // Classify SourceDrinkID via DT_DGR_Drinks: Strong iff base Alcohol >= 4 (0x144deb944)
        UEdGraphPin* SrcRowNm = MakeFourDigitRowName(G, TEXT("DA_Drink_"), InSrc, 200, 180);
        UK2Node_GetDataTableRow* GetSrcR = DGRBP::AddGetDataTableRow(G, DrinksDT, 440, 0);
        DGRBP::Connect(SrcRowNm, GetSrcR->GetRowNamePin());
        DGRBP::Exec(InitRes, GetSrcR);

        UK2Node_BreakStruct* BrkSrc = DGRBP::AddBreakStruct(G, DrinksDT->RowStruct, 700, 180);
        DGRBP::Connect(GetSrcR->GetResultPin(), BrkSrc->FindPin(DrinksDT->RowStruct->GetFName()));
        UEdGraphPin* PSrcAlc = DGRBP::FindStructPin(BrkSrc, TEXT("Alcohol"));
        if (!PSrcAlc) { OutErr = TEXT("Missing Alcohol on ST_DGR_Drinks"); return nullptr; }

        UK2Node_VariableSet* SetStr = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsStrong"), 940, 0);
        DGRBP::Connect(IntOp(G, TEXT("GreaterEqual_IntInt"), PSrcAlc, nullptr, TEXT("4"), 840, 180), SetStr->FindPin(TEXT("L_IsStrong")));
        DGRBP::Exec(GetSrcR, SetStr, GetSrcR->GetThenPin()->PinName);

        UK2Node_ExecutionSequence* AfterCls = DGRBP::AddSequence(G, 1, 1180, 0);
        DGRBP::Exec(SetStr, AfterCls);
        DGRBP::ExecRowNotFoundWithLog(G, GetSrcR, AfterCls, 700, 360);

        // Evaluate ActiveTrickA and ActiveTrickB AdditionalTransformRules first
        UEdGraphPin* IsStrongPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_IsStrong"), 1260, 140)->FindPin(TEXT("L_IsStrong"));
        UK2Node_CallFunction* IsWeak = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1440, 140);
        DGRBP::Connect(IsStrongPin, IsWeak->FindPin(TEXT("A")));

        UEdGraphPin* Is10 = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, nullptr, TEXT("10"), 1260, 240);
        UEdGraphPin* Is20 = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, nullptr, TEXT("20"), 1260, 300);
        UEdGraphPin* Ne30 = IntOp(G, TEXT("NotEqual_IntInt"), InSrc, nullptr, TEXT("30"), 1260, 360);
        UEdGraphPin* Ne40 = IntOp(G, TEXT("NotEqual_IntInt"), InSrc, nullptr, TEXT("40"), 1260, 420);

        UEdGraphPin* SuddenDeath = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("8"), 1260, 500),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("8"), 1260, 560), nullptr, 1440, 520);
        UK2Node_CallFunction* NotSD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1600, 520);
        DGRBP::Connect(SuddenDeath, NotSD->FindPin(TEXT("A")));

        UEdGraphPin* HasChaser = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("3"), 1260, 640),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("3"), 1260, 700), nullptr, 1440, 660);

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 1260, 780);
        auto CheckUnlPin = [&](UEdGraphPin* IdToFind, const TCHAR* ConstId, int32 CX, int32 CY) {
            UK2Node_CallArrayFunction* C = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), CX, CY);
            DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), C->FindPin(TEXT("TargetArray")));
            if (IdToFind) DGRBP::Connect(IdToFind, C->FindPin(TEXT("ItemToFind")));
            else C->FindPin(TEXT("ItemToFind"))->DefaultValue = ConstId;
            return C->GetReturnValuePin();
        };
        UEdGraphPin* Unl120 = CheckUnlPin(nullptr, TEXT("120"), 1440, 780);

        auto EvalTrick = [&](UEdGraphPin* TPin, UEdGraphPin* RPin, int32 BaseX) -> UEdGraphPin* {
            UEdGraphPin* IsT3 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("3"), BaseX, 120);
            UEdGraphPin* RLt30 = IntOp(G, TEXT("Less_IntInt"), RPin, nullptr, TEXT("30"), BaseX, 180);
            UEdGraphPin* Hit3 = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsT3, Ne30, nullptr, BaseX + 180, 120),
                IntOp(G, TEXT("BooleanAND"), NotSD->GetReturnValuePin(), RLt30, nullptr, BaseX + 180, 180), nullptr, BaseX + 360, 140);

            UEdGraphPin* IsT4 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("4"), BaseX, 260);
            UEdGraphPin* RLt20 = IntOp(G, TEXT("Less_IntInt"), RPin, nullptr, TEXT("20"), BaseX, 320);
            UEdGraphPin* T4Strong = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsStrongPin, Ne40, nullptr, BaseX + 180, 260), RLt20, nullptr, BaseX + 360, 280);
            UEdGraphPin* Hit4 = IntOp(G, TEXT("BooleanAND"), IsT4,
                IntOp(G, TEXT("BooleanOR"), T4Strong, Is10, nullptr, BaseX + 540, 280), nullptr, BaseX + 720, 280);

            UEdGraphPin* IsT6 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("6"), BaseX, 400);
            UEdGraphPin* Hit6 = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsT6, Is20, nullptr, BaseX + 180, 400), Unl120, nullptr, BaseX + 360, 400);

            UEdGraphPin* IsT11 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("11"), BaseX, 480);
            UEdGraphPin* Hit11S = IntOp(G, TEXT("BooleanAND"), IsT11,
                IntOp(G, TEXT("BooleanAND"), IsStrongPin, Ne40, nullptr, BaseX + 180, 480), nullptr, BaseX + 360, 480);
            UEdGraphPin* Hit11W = IntOp(G, TEXT("BooleanAND"), IsT11,
                IntOp(G, TEXT("BooleanAND"),
                    IntOp(G, TEXT("BooleanAND"), IsWeak->GetReturnValuePin(), Ne30, nullptr, BaseX + 180, 540),
                    NotSD->GetReturnValuePin(), nullptr, BaseX + 360, 540), nullptr, BaseX + 540, 540);

            UEdGraphPin* R1 = SelInt(G, Hit11W, nullptr, TEXT("30"), nullptr, TEXT("0"), BaseX + 760, 540);
            UEdGraphPin* R2 = SelInt(G, Hit11S, nullptr, TEXT("40"), R1, nullptr, BaseX + 940, 480);
            UEdGraphPin* R3 = SelInt(G, Hit6, nullptr, TEXT("120"), R2, nullptr, BaseX + 1120, 400);
            UEdGraphPin* R4 = SelInt(G, Hit4, nullptr, TEXT("40"), R3, nullptr, BaseX + 1300, 280);
            return SelInt(G, Hit3, nullptr, TEXT("30"), R4, nullptr, BaseX + 1480, 180);
        };

        UEdGraphPin* ResA = EvalTrick(InTA, InRA, 1800);
        UEdGraphPin* ResB = EvalTrick(InTB, InRB, 3440);

        UEdGraphPin* TrickRes = SelInt(G, IntOp(G, TEXT("Greater_IntInt"), ResA, nullptr, TEXT("0"), 5100, 120),
                                       ResA, nullptr, ResB, nullptr, 5280, 140);
        UK2Node_IfThenElse* BrTrickHit = DGRBP::AddBranch(G, 5480, 0);
        DGRBP::Exec(AfterCls, BrTrickHit, TEXT("then_0"));
        DGRBP::Connect(IntOp(G, TEXT("Greater_IntInt"), TrickRes, nullptr, TEXT("0"), 5340, 220), BrTrickHit->GetConditionPin());

        UK2Node_VariableSet* SetTrRes = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 5720, -100);
        DGRBP::Connect(TrickRes, SetTrRes->FindPin(TEXT("L_Res")));
        DGRBP::Exec(BrTrickHit, SetTrRes, UEdGraphSchema_K2::PN_Then);

        // Else: walk DT_DGR_MainGameRule.RawMainGameRuleJSON -> "DrinkTransformRules": [...]
        UK2Node_GetDataTableRow* GetMR = DGRBP::AddGetDataTableRow(G, MainRuleDT, 5720, 120);
        GetMR->GetRowNamePin()->DefaultValue = TEXT("Default");
        DGRBP::Exec(BrTrickHit, GetMR, UEdGraphSchema_K2::PN_Else);

        UK2Node_BreakStruct* BrkMR = DGRBP::AddBreakStruct(G, MainRuleDT->RowStruct, 5980, 280);
        DGRBP::Connect(GetMR->GetResultPin(), BrkMR->FindPin(MainRuleDT->RowStruct->GetFName()));
        UEdGraphPin* PRawMR = DGRBP::FindStructPin(BrkMR, TEXT("RawMainGameRuleJSON"));
        if (!PRawMR) { OutErr = TEXT("Missing RawMainGameRuleJSON on ST_DGR_MainGameRule"); return nullptr; }

        UK2Node_CallFunction* SplDT1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 6240, 280);
        DGRBP::Connect(PRawMR, SplDT1->FindPin(TEXT("SourceString")));
        SplDT1->FindPin(TEXT("InStr"))->DefaultValue = TEXT("\"DrinkTransformRules\": [");
        UK2Node_CallFunction* SplDT2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 6460, 280);
        DGRBP::Connect(SplDT1->FindPin(TEXT("RightS")), SplDT2->FindPin(TEXT("SourceString")));
        SplDT2->FindPin(TEXT("InStr"))->DefaultValue = TEXT("]");
        UK2Node_CallFunction* ParseRules = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 6680, 280);
        DGRBP::Connect(SplDT2->FindPin(TEXT("LeftS")), ParseRules->FindPin(TEXT("SourceString")));
        ParseRules->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"SourceType\":");
        ParseRules->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* CacheRules = DGRBP::AddLocalVarSet(G, G, TEXT("L_Rules"), 6940, 120);
        DGRBP::Connect(ParseRules->GetReturnValuePin(), CacheRules->FindPin(TEXT("L_Rules")));
        DGRBP::Exec(GetMR, CacheRules, GetMR->GetThenPin()->PinName);

        // Loop L_Idx = 1 .. L_Rules.Num()-1 while !L_Matched
        UK2Node_VariableGet* GRules = DGRBP::AddLocalVarGet(G, G, TEXT("L_Rules"), 7120, 260);
        UK2Node_CallArrayFunction* LenR = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 7280, 260);
        DGRBP::Connect(GRules->FindPin(TEXT("L_Rules")), LenR->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 7280, 340);
        UK2Node_CallFunction* NotM = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 7280, 420);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Matched"), 7100, 420)->FindPin(TEXT("L_Matched")), NotM->FindPin(TEXT("A")));
        UEdGraphPin* LoopCond = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("Less_IntInt"), GIdx->FindPin(TEXT("L_Idx")), LenR->GetReturnValuePin(), nullptr, 7480, 280),
            NotM->GetReturnValuePin(), nullptr, 7660, 320);

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 7820, 120);
        DGRBP::Exec(CacheRules, BrLoop);
        DGRBP::Connect(LoopCond, BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetRuleStr = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 8020, 260);
        DGRBP::Connect(GRules->FindPin(TEXT("L_Rules")), GetRuleStr->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetRuleStr->FindPin(TEXT("Index")));

        // Split rule into Source half and Target half via "\"TargetDrink\""
        UK2Node_CallFunction* SplTgt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 8240, 260);
        DGRBP::Connect(GetRuleStr->FindPin(TEXT("Item")), SplTgt->FindPin(TEXT("SourceString")));
        SplTgt->FindPin(TEXT("InStr"))->DefaultValue = TEXT("\"TargetDrink\"");

        UEdGraphPin* RuleSrcID = ExtractIdAfterMarker(G, SplTgt->FindPin(TEXT("LeftS")), TEXT("DA_Drink_"), 8460, 200);
        UEdGraphPin* RuleTgtID = ExtractIdAfterMarker(G, SplTgt->FindPin(TEXT("RightS")), TEXT("DA_Drink_"), 8460, 340);
        UEdGraphPin* RuleRate = ExtractJsonInt(G, SplTgt->FindPin(TEXT("RightS")), TEXT("\"Rate\": "), TEXT(","), TEXT("0"), 8460, 480);

        UK2Node_CallFunction* ReqUnl = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 8460, 620);
        DGRBP::Connect(SplTgt->FindPin(TEXT("RightS")), ReqUnl->FindPin(TEXT("SearchIn")));
        ReqUnl->FindPin(TEXT("SubString"))->DefaultValue = TEXT("\"bRequireTargetUnlocked\": true");

        // Condition: InSrc == RuleSrcID && RuleTgtID != InSrc && !(SuddenDeath && RuleTgtID == 30) &&
        //            (!ReqUnl || IsUnlocked(RuleTgtID) || (RuleTgtID==30 && HasChaser) || (RuleTgtID==40 && SuddenDeath)) &&
        //            Roll < RuleRate (Roll = (L_Idx==1 ? InRM1 : InRM2))
        UEdGraphPin* SrcOk = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, RuleSrcID, nullptr, 9160, 200);
        UEdGraphPin* NeTgt = IntOp(G, TEXT("NotEqual_IntInt"), RuleTgtID, InSrc, nullptr, 9160, 260);
        UEdGraphPin* IsTgt30 = IntOp(G, TEXT("EqualEqual_IntInt"), RuleTgtID, nullptr, TEXT("30"), 9160, 320);
        UEdGraphPin* IsTgt40 = IntOp(G, TEXT("EqualEqual_IntInt"), RuleTgtID, nullptr, TEXT("40"), 9160, 380);
        UK2Node_CallFunction* NotBan30 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 9340, 320);
        DGRBP::Connect(IntOp(G, TEXT("BooleanAND"), SuddenDeath, IsTgt30, nullptr, 9260, 320), NotBan30->FindPin(TEXT("A")));

        UEdGraphPin* TgtUnl = CheckUnlPin(RuleTgtID, nullptr, 9160, 480);
        UEdGraphPin* Temp30 = IntOp(G, TEXT("BooleanAND"), IsTgt30, HasChaser, nullptr, 9160, 560);
        UEdGraphPin* Temp40 = IntOp(G, TEXT("BooleanAND"), IsTgt40, SuddenDeath, nullptr, 9160, 620);
        UK2Node_CallFunction* NotReqU = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 9160, 680);
        DGRBP::Connect(ReqUnl->GetReturnValuePin(), NotReqU->FindPin(TEXT("A")));
        UEdGraphPin* AvailTgt = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("BooleanOR"), NotReqU->GetReturnValuePin(), TgtUnl, nullptr, 9380, 520),
            IntOp(G, TEXT("BooleanOR"), Temp30, Temp40, nullptr, 9380, 600), nullptr, 9560, 560);

        UEdGraphPin* UseRoll = SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), GIdx->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), 9160, 760),
                                      InRM1, nullptr, InRM2, nullptr, 9360, 760);
        UEdGraphPin* RollOk = IntOp(G, TEXT("Less_IntInt"), UseRoll, RuleRate, nullptr, 9560, 760);

        UEdGraphPin* RuleHit = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), IntOp(G, TEXT("BooleanAND"), SrcOk, NeTgt, nullptr, 9620, 240), NotBan30->GetReturnValuePin(), nullptr, 9780, 280),
            IntOp(G, TEXT("BooleanAND"), AvailTgt, RollOk, nullptr, 9780, 620), nullptr, 9960, 420);

        UK2Node_IfThenElse* BrRuleHit = DGRBP::AddBranch(G, 10120, 120);
        DGRBP::Exec(BrLoop, BrRuleHit, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(RuleHit, BrRuleHit->GetConditionPin());

        UK2Node_VariableSet* SetMR = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 10360, 40);
        DGRBP::Connect(RuleTgtID, SetMR->FindPin(TEXT("L_Res")));
        UK2Node_VariableSet* SetMTrue = DGRBP::AddLocalVarSet(G, G, TEXT("L_Matched"), 10580, 40);
        SetMTrue->FindPin(TEXT("L_Matched"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrRuleHit, SetMR, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetMR, SetMTrue);

        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 10820, 140);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdx->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), 10660, 280), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetMTrue, IncI);
        DGRBP::Exec(BrRuleHit, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncI, BrLoop);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 8200, -180);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("ResultDrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Res"), 7960, -140)->FindPin(TEXT("L_Res")), OutID);
        DGRBP::Exec(SetTrRes, Res);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetMR, Res, 2400, 360);
    }

    // -----------------------------------------------------------------------
    // 8. PickDrinkForCategory(bWantStrong: bool, bIgnoreBaseMinRate: bool, bSuddenDeath: bool) -> DrinkID: int
    //    Data-driven via DT_DGR_Drinks + CalcBaseDrinkRate + BoostedSpecialDrinkIDs
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PickDrinkForCategory"), Entry);
        UEdGraphPin* InStrong = Entry->CreateUserDefinedPin(TEXT("bWantStrong"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InIgnMin = Entry->CreateUserDefinedPin(TEXT("bIgnoreBaseMinRate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InSuddenDeath = Entry->CreateUserDefinedPin(TEXT("bSuddenDeath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Result"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CandIDs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CandWeights"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TotalW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Roll"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Acc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ScanI"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Default base drink: 10 (Weak) or 20 (Strong; 50/50 20 vs 40 under SuddenDeath)
        UK2Node_CallFunction* RndSD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomBool"), -180, 220);
        UEdGraphPin* Pick40 = IntOp(G, TEXT("BooleanAND"), InSuddenDeath, RndSD->GetReturnValuePin(), nullptr, -40, 220);
        UEdGraphPin* StrongBase = SelInt(G, Pick40, nullptr, TEXT("40"), nullptr, TEXT("20"), 40, 220);
        UK2Node_VariableSet* SetBase = DGRBP::AddLocalVarSet(G, G, TEXT("L_Result"), 220, 0);
        DGRBP::Connect(SelInt(G, InStrong, StrongBase, nullptr, nullptr, TEXT("10"), 140, 140), SetBase->FindPin(TEXT("L_Result")));
        DGRBP::Exec(Entry, SetBase);

        // Scan UnlockedDrinkIDs and query DT_DGR_Drinks for bIsSpecial && !bDrawOnlyByTransform && (Alcohol >= 4) == bWantStrong
        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 260, 320);
        UK2Node_VariableGet* GetBst = DGRBP::AddVarGet(G, TEXT("BoostedSpecialDrinkIDs"), 260, 400);
        UK2Node_VariableGet* GetCands = DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), 260, 480);
        UK2Node_VariableGet* GetCWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CandWeights"), 260, 540);
        UK2Node_CallArrayFunction* LenU = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 460, 320);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), LenU->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetScanI = DGRBP::AddLocalVarGet(G, G, TEXT("L_ScanI"), 460, 240);

        UK2Node_IfThenElse* BrScan = DGRBP::AddBranch(G, 680, 0);
        DGRBP::Exec(SetBase, BrScan);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GetScanI->FindPin(TEXT("L_ScanI")), LenU->GetReturnValuePin(), nullptr, 580, 260), BrScan->GetConditionPin());

        UK2Node_CallArrayFunction* GetDID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 880, 220);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), GetDID->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetScanI->FindPin(TEXT("L_ScanI")), GetDID->FindPin(TEXT("Index")));

        UEdGraphPin* RowNm = MakeFourDigitRowName(G, TEXT("DA_Drink_"), GetDID->FindPin(TEXT("Item")), 1100, 220);
        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, DrinksDT, 1140, -60);
        DGRBP::Connect(RowNm, GetR->GetRowNamePin());
        DGRBP::Exec(BrScan, GetR, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, DrinksDT->RowStruct, 1420, 140);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(DrinksDT->RowStruct->GetFName()));
        UEdGraphPin* PAlc = DGRBP::FindStructPin(Brk, TEXT("Alcohol"));
        UEdGraphPin* PSpec = DGRBP::FindStructPin(Brk, TEXT("bIsSpecial"));
        UEdGraphPin* POnlyX = DGRBP::FindStructPin(Brk, TEXT("bDrawOnlyByTransform"));
        if (!PAlc || !PSpec || !POnlyX) { OutErr = TEXT("Missing Alcohol/bIsSpecial/bDrawOnlyByTransform on ST_DGR_Drinks"); return nullptr; }

        UK2Node_CallFunction* NotOnlyX = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1660, 200);
        DGRBP::Connect(POnlyX, NotOnlyX->FindPin(TEXT("A")));
        UEdGraphPin* DrinkStrong = IntOp(G, TEXT("GreaterEqual_IntInt"), PAlc, nullptr, TEXT("4"), 1660, 120);
        UEdGraphPin* CatMatch = IntOp(G, TEXT("EqualEqual_BoolBool"), DrinkStrong, InStrong, nullptr, 1840, 120);
        UEdGraphPin* Elig = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), PSpec, NotOnlyX->GetReturnValuePin(), nullptr, 1840, 200),
            CatMatch, nullptr, 2020, 160);

        UK2Node_IfThenElse* BrE = DGRBP::AddBranch(G, 2180, -60);
        DGRBP::Exec(GetR, BrE, GetR->GetThenPin()->PinName);
        DGRBP::Connect(Elig, BrE->GetConditionPin());

        UK2Node_CallArrayFunction* HasB = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 2360, 280);
        DGRBP::Connect(GetBst->FindPin(TEXT("BoostedSpecialDrinkIDs")), HasB->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetDID->FindPin(TEXT("Item")), HasB->FindPin(TEXT("ItemToFind")));
        UEdGraphPin* W = SelInt(G, HasB->GetReturnValuePin(), nullptr, TEXT("2"), nullptr, TEXT("1"), 2560, 280);

        UK2Node_CallArrayFunction* AddId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2440, -140);
        DGRBP::Connect(GetCands->FindPin(TEXT("L_CandIDs")), AddId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetDID->FindPin(TEXT("Item")), AddId->FindPin(TEXT("NewItem")));
        DGRBP::Exec(BrE, AddId, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* AddW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2680, -140);
        DGRBP::Connect(GetCWs->FindPin(TEXT("L_CandWeights")), AddW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(W, AddW->FindPin(TEXT("NewItem")));
        DGRBP::Exec(AddId, AddW);

        UK2Node_VariableGet* GetTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), 2760, 100);
        UK2Node_VariableSet* SetTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_TotalW"), 2920, -140);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetTW->FindPin(TEXT("L_TotalW")), W, nullptr, 2900, 100), SetTW->FindPin(TEXT("L_TotalW")));
        DGRBP::Exec(AddW, SetTW);

        UK2Node_VariableSet* IncScan = DGRBP::AddLocalVarSet(G, G, TEXT("L_ScanI"), 3180, -60);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetScanI->FindPin(TEXT("L_ScanI")), nullptr, TEXT("1"), 3020, 220), IncScan->FindPin(TEXT("L_ScanI")));
        DGRBP::Exec(SetTW, IncScan);
        DGRBP::Exec(BrE, IncScan, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, IncScan, 1600, 360);
        DGRBP::Exec(IncScan, BrScan);

        // After scan: check L_CandIDs.Num() > 0 && RandInt(0..99) >= CalcBaseDrinkRate(Num, bIgnoreBaseMinRate)
        int32 EndX = 3600;
        UK2Node_CallArrayFunction* LenC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), EndX, 160);
        DGRBP::Connect(GetCands->FindPin(TEXT("L_CandIDs")), LenC->FindPin(TEXT("TargetArray")));

        UK2Node_CallFunction* CallRate = DGRBP::AddCall(G, MathClass, TEXT("CalcBaseDrinkRate"), EndX + 200, 0);
        DGRBP::Connect(LenC->GetReturnValuePin(), CallRate->FindPin(TEXT("UnlockedSpecialCount")));
        DGRBP::Connect(InIgnMin, CallRate->FindPin(TEXT("bIgnoreBaseDrinkMinRate")));
        DGRBP::Exec(BrScan, CallRate, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* Rand100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), EndX + 200, 300);
        Rand100->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        Rand100->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");

        UEdGraphPin* HasCand = IntOp(G, TEXT("Greater_IntInt"), LenC->GetReturnValuePin(), nullptr, TEXT("0"), EndX + 460, 120);
        UEdGraphPin* PickSpec = IntOp(G, TEXT("GreaterEqual_IntInt"), Rand100->GetReturnValuePin(), CallRate->FindPin(TEXT("ReturnValue")), nullptr, EndX + 460, 220);
        UEdGraphPin* DoSpec = IntOp(G, TEXT("BooleanAND"), HasCand, PickSpec, nullptr, EndX + 640, 160);

        UK2Node_IfThenElse* BrSpec = DGRBP::AddBranch(G, EndX + 820, 0);
        DGRBP::Exec(CallRate, BrSpec);
        DGRBP::Connect(DoSpec, BrSpec->GetConditionPin());

        UK2Node_VariableGet* GetTW2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), EndX + 820, 200);
        UEdGraphPin* MaxR = IntOp(G, TEXT("Subtract_IntInt"), GetTW2->FindPin(TEXT("L_TotalW")), nullptr, TEXT("1"), EndX + 980, 200);
        UK2Node_CallFunction* RandW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), EndX + 1140, 200);
        RandW->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(MaxR, RandW->FindPin(TEXT("Max")));

        UK2Node_VariableSet* SetRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_Roll"), EndX + 1360, -80);
        DGRBP::Connect(RandW->GetReturnValuePin(), SetRoll->FindPin(TEXT("L_Roll")));
        DGRBP::Exec(BrSpec, SetRoll, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), EndX + 1580, 120);
        UEdGraphPin* InBounds = IntOp(G, TEXT("Less_IntInt"), GetIdx->FindPin(TEXT("L_Idx")), LenC->GetReturnValuePin(), nullptr, EndX + 1740, 120);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, EndX + 1920, -80);
        DGRBP::Exec(SetRoll, BrLoop);
        DGRBP::Connect(InBounds, BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetWI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), EndX + 2100, 140);
        DGRBP::Connect(GetCWs->FindPin(TEXT("L_CandWeights")), GetWI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), GetWI->FindPin(TEXT("Index")));

        UK2Node_VariableGet* GetAcc = DGRBP::AddLocalVarGet(G, G, TEXT("L_Acc"), EndX + 2100, 240);
        UK2Node_VariableSet* SetAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Acc"), EndX + 2340, -80);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetAcc->FindPin(TEXT("L_Acc")), GetWI->FindPin(TEXT("Item")), nullptr, EndX + 2260, 200), SetAcc->FindPin(TEXT("L_Acc")));
        DGRBP::Exec(BrLoop, SetAcc, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetRoll = DGRBP::AddLocalVarGet(G, G, TEXT("L_Roll"), EndX + 2400, 160);
        UEdGraphPin* HitW = IntOp(G, TEXT("Less_IntInt"), GetRoll->FindPin(TEXT("L_Roll")), SetAcc->FindPin(TEXT("Output_Get")), nullptr, EndX + 2580, 120);
        UK2Node_IfThenElse* BrHitW = DGRBP::AddBranch(G, EndX + 2760, -80);
        DGRBP::Exec(SetAcc, BrHitW);
        DGRBP::Connect(HitW, BrHitW->GetConditionPin());

        UK2Node_CallArrayFunction* GetIDI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), EndX + 2940, 120);
        DGRBP::Connect(GetCands->FindPin(TEXT("L_CandIDs")), GetIDI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), GetIDI->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetResSpec = DGRBP::AddLocalVarSet(G, G, TEXT("L_Result"), EndX + 3140, -140);
        DGRBP::Connect(GetIDI->FindPin(TEXT("Item")), SetResSpec->FindPin(TEXT("L_Result")));
        DGRBP::Exec(BrHitW, SetResSpec, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* IncIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), EndX + 2960, 20);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetIdx->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), EndX + 2780, 240), IncIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrHitW, IncIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncIdx, BrLoop);

        UK2Node_FunctionResult* Res = AddFuncResult(G, EndX + 3460, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Result"), EndX + 3260, 120)->FindPin(TEXT("L_Result")), OutID);
        DGRBP::Exec(BrSpec, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetResSpec, Res);
    }

    // -----------------------------------------------------------------------
    // 9. GenerateBoard3Glasses(FamCurrentAlcohol, ActiveTrickA, ActiveTrickB, CoinMult1, CoinMult2)
    //    -> (ID0, ID1, ID2, Alc0, Alc1, Alc2, SpecialCount, DeckBonus)
    //    Reads DrinkDeckPatterns from DT_DGR_MainGameRule.RawMainGameRuleJSON and calls PickDrinkForCategory directly.
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GenerateBoard3Glasses"), Entry);
        UEdGraphPin* InFamAlc = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InTA = Entry->CreateUserDefinedPin(TEXT("ActiveTrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InTB = Entry->CreateUserDefinedPin(TEXT("ActiveTrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InM1 = Entry->CreateUserDefinedPin(TEXT("CoinMult1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InM2 = Entry->CreateUserDefinedPin(TEXT("CoinMult2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_StrongCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatParts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatSC"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatTotW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatRoll"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatAcc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SpecCnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UEdGraphPin* IsSD = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("8"), 200, 160),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("8"), 200, 220), nullptr, 380, 180);

        UK2Node_IfThenElse* BrSD = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrSD);
        DGRBP::Connect(IsSD, BrSD->GetConditionPin());

        // SuddenDeath -> L_StrongCount = 3
        UK2Node_VariableSet* SetSD3 = DGRBP::AddLocalVarSet(G, G, TEXT("L_StrongCount"), 800, -140);
        SetSD3->FindPin(TEXT("L_StrongCount"))->DefaultValue = TEXT("3");
        DGRBP::Exec(BrSD, SetSD3, UEdGraphSchema_K2::PN_Then);

        // Normal: parse DrinkDeckPatterns from DT_DGR_MainGameRule.RawMainGameRuleJSON
        UK2Node_GetDataTableRow* GetMR = DGRBP::AddGetDataTableRow(G, MainRuleDT, 800, 100);
        GetMR->GetRowNamePin()->DefaultValue = TEXT("Default");
        DGRBP::Exec(BrSD, GetMR, UEdGraphSchema_K2::PN_Else);

        UK2Node_BreakStruct* BrkMR = DGRBP::AddBreakStruct(G, MainRuleDT->RowStruct, 1060, 260);
        DGRBP::Connect(GetMR->GetResultPin(), BrkMR->FindPin(MainRuleDT->RowStruct->GetFName()));
        UEdGraphPin* PRawMR = DGRBP::FindStructPin(BrkMR, TEXT("RawMainGameRuleJSON"));
        if (!PRawMR) { OutErr = TEXT("Missing RawMainGameRuleJSON on ST_DGR_MainGameRule"); return nullptr; }

        UK2Node_CallFunction* SplP1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 1320, 260);
        DGRBP::Connect(PRawMR, SplP1->FindPin(TEXT("SourceString")));
        SplP1->FindPin(TEXT("InStr"))->DefaultValue = TEXT("\"DrinkDeckPatterns\": [");
        UK2Node_CallFunction* SplP2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 1540, 260);
        DGRBP::Connect(SplP1->FindPin(TEXT("RightS")), SplP2->FindPin(TEXT("SourceString")));
        SplP2->FindPin(TEXT("InStr"))->DefaultValue = TEXT("]");
        UK2Node_CallFunction* ParseP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 1760, 260);
        DGRBP::Connect(SplP2->FindPin(TEXT("LeftS")), ParseP->FindPin(TEXT("SourceString")));
        ParseP->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"StrongDrinkCount\": ");
        ParseP->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* CacheP = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatParts"), 2020, 100);
        DGRBP::Connect(ParseP->GetReturnValuePin(), CacheP->FindPin(TEXT("L_PatParts")));
        DGRBP::Exec(GetMR, CacheP, GetMR->GetThenPin()->PinName);

        // Parse loop: L_PatIdx = 1 .. L_PatParts.Num()-1
        UK2Node_VariableGet* GPParts = DGRBP::AddLocalVarGet(G, G, TEXT("L_PatParts"), 2200, 240);
        UK2Node_CallArrayFunction* LenP = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2360, 240);
        DGRBP::Connect(GPParts->FindPin(TEXT("L_PatParts")), LenP->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GPIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_PatIdx"), 2360, 320);

        UK2Node_IfThenElse* BrPLoop = DGRBP::AddBranch(G, 2620, 100);
        DGRBP::Exec(CacheP, BrPLoop);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GPIdx->FindPin(TEXT("L_PatIdx")), LenP->GetReturnValuePin(), nullptr, 2520, 260), BrPLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetPE = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2820, 240);
        DGRBP::Connect(GPParts->FindPin(TEXT("L_PatParts")), GetPE->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GPIdx->FindPin(TEXT("L_PatIdx")), GetPE->FindPin(TEXT("Index")));

        UK2Node_CallFunction* SplSC = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 3040, 240);
        DGRBP::Connect(GetPE->FindPin(TEXT("Item")), SplSC->FindPin(TEXT("SourceString")));
        SplSC->FindPin(TEXT("InStr"))->DefaultValue = TEXT(",");
        UK2Node_CallFunction* SCInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 3260, 240);
        DGRBP::Connect(SplSC->FindPin(TEXT("LeftS")), SCInt->FindPin(TEXT("InString")));
        UEdGraphPin* PWInt = ExtractJsonInt(G, GetPE->FindPin(TEXT("Item")), TEXT("\"Weight\": "), TEXT("}"), TEXT("0"), 3040, 380);

        UK2Node_CallArrayFunction* AddSC = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3600, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PatSC"), 3440, 120)->FindPin(TEXT("L_PatSC")), AddSC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SCInt->GetReturnValuePin(), AddSC->FindPin(TEXT("NewItem")));
        DGRBP::Exec(BrPLoop, AddSC, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* AddPW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3840, 40);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PatW"), 3680, 120)->FindPin(TEXT("L_PatW")), AddPW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(PWInt, AddPW->FindPin(TEXT("NewItem")));
        DGRBP::Exec(AddSC, AddPW);

        UK2Node_VariableSet* AddTot = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatTotW"), 4100, 40);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PatTotW"), 3920, 180)->FindPin(TEXT("L_PatTotW")), PWInt, nullptr, 4060, 180), AddTot->FindPin(TEXT("L_PatTotW")));
        DGRBP::Exec(AddPW, AddTot);

        UK2Node_VariableSet* IncPI = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatIdx"), 4360, 40);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GPIdx->FindPin(TEXT("L_PatIdx")), nullptr, TEXT("1"), 4200, 200), IncPI->FindPin(TEXT("L_PatIdx")));
        DGRBP::Exec(AddTot, IncPI);
        DGRBP::Exec(IncPI, BrPLoop);

        // Weighted pick from L_PatSC / L_PatW if L_PatTotW > 0
        const int32 PX = 4680;
        UK2Node_VariableGet* GPTot = DGRBP::AddLocalVarGet(G, G, TEXT("L_PatTotW"), PX, 240);
        UK2Node_IfThenElse* BrHasP = DGRBP::AddBranch(G, PX + 200, 100);
        DGRBP::Exec(BrPLoop, BrHasP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IntOp(G, TEXT("Greater_IntInt"), GPTot->FindPin(TEXT("L_PatTotW")), nullptr, TEXT("0"), PX + 100, 240), BrHasP->GetConditionPin());

        UK2Node_CallFunction* RndP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), PX + 360, 260);
        RndP->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(IntOp(G, TEXT("Subtract_IntInt"), GPTot->FindPin(TEXT("L_PatTotW")), nullptr, TEXT("1"), PX + 240, 320), RndP->FindPin(TEXT("Max")));
        UK2Node_VariableSet* SetPRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatRoll"), PX + 560, 40);
        DGRBP::Connect(RndP->GetReturnValuePin(), SetPRoll->FindPin(TEXT("L_PatRoll")));
        DGRBP::Exec(BrHasP, SetPRoll, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ZeroPI = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatIdx"), PX + 780, 40);
        ZeroPI->FindPin(TEXT("L_PatIdx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetPRoll, ZeroPI);

        UK2Node_CallArrayFunction* LenPSC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), PX + 940, 240);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PatSC"), PX + 780, 240)->FindPin(TEXT("L_PatSC")), LenPSC->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GPIdx2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_PatIdx"), PX + 940, 320);
        UK2Node_IfThenElse* BrPickP = DGRBP::AddBranch(G, PX + 1180, 40);
        DGRBP::Exec(ZeroPI, BrPickP);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GPIdx2->FindPin(TEXT("L_PatIdx")), LenPSC->GetReturnValuePin(), nullptr, PX + 1080, 260), BrPickP->GetConditionPin());

        UK2Node_CallArrayFunction* GetPWI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), PX + 1380, 240);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PatW"), PX + 1220, 240)->FindPin(TEXT("L_PatW")), GetPWI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GPIdx2->FindPin(TEXT("L_PatIdx")), GetPWI->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetPAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatAcc"), PX + 1620, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PatAcc"), PX + 1440, 340)->FindPin(TEXT("L_PatAcc")), GetPWI->FindPin(TEXT("Item")), nullptr, PX + 1580, 300), SetPAcc->FindPin(TEXT("L_PatAcc")));
        DGRBP::Exec(BrPickP, SetPAcc, UEdGraphSchema_K2::PN_Then);

        UK2Node_IfThenElse* BrPHit = DGRBP::AddBranch(G, PX + 1880, 0);
        DGRBP::Exec(SetPAcc, BrPHit);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_PatRoll"), PX + 1700, 220)->FindPin(TEXT("L_PatRoll")), SetPAcc->FindPin(TEXT("Output_Get")), nullptr, PX + 1800, 180), BrPHit->GetConditionPin());

        UK2Node_CallArrayFunction* GetSCI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), PX + 2060, 220);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_PatSC"), PX + 1900, 220)->FindPin(TEXT("L_PatSC")), GetSCI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GPIdx2->FindPin(TEXT("L_PatIdx")), GetSCI->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetSCFinal = DGRBP::AddLocalVarSet(G, G, TEXT("L_StrongCount"), PX + 2240, -60);
        DGRBP::Connect(GetSCI->FindPin(TEXT("Item")), SetSCFinal->FindPin(TEXT("L_StrongCount")));
        DGRBP::Exec(BrPHit, SetSCFinal, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* IncPI2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatIdx"), PX + 2140, 100);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GPIdx2->FindPin(TEXT("L_PatIdx")), nullptr, TEXT("1"), PX + 1980, 320), IncPI2->FindPin(TEXT("L_PatIdx")));
        DGRBP::Exec(BrPHit, IncPI2, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncPI2, BrPickP);

        // Merge into 3-slot PickDrinkForCategory loop
        UK2Node_ExecutionSequence* PatternDone = DGRBP::AddSequence(G, 1, PX + 2560, 0);
        DGRBP::Exec(SetSD3, PatternDone);
        DGRBP::Exec(SetSCFinal, PatternDone);
        DGRBP::Exec(BrPickP, PatternDone, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrHasP, PatternDone, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetMR, PatternDone, PX + 1600, 360);

        // Generate 3 slots (i = 0, 1, 2) via native PickDrinkForCategory -> ApplyDrinkTransformRules -> GetDrinkMetadata
        const TCHAR* IDVars[3] = { TEXT("L_ID0"), TEXT("L_ID1"), TEXT("L_ID2") };
        const TCHAR* AlcVars[3] = { TEXT("L_Alc0"), TEXT("L_Alc1"), TEXT("L_Alc2") };
        UEdGraphNode* Prev = PatternDone;
        FName PrevPin = TEXT("then_0");
        const int32 SlotStartX = PX + 2800;
        for (int32 i = 0; i < 3; ++i) {
            int32 BX = SlotStartX + i * 1450;
            UK2Node_VariableGet* GetSC = DGRBP::AddLocalVarGet(G, G, TEXT("L_StrongCount"), BX, 160);
            UEdGraphPin* WantS = IntOp(G, TEXT("Greater_IntInt"), GetSC->FindPin(TEXT("L_StrongCount")), nullptr, *FString::FromInt(i), BX + 180, 160);

            UK2Node_CallFunction* Pick = DGRBP::AddSelfCall(G, TEXT("PickDrinkForCategory"), BX + 360, 0);
            DGRBP::Connect(WantS, Pick->FindPin(TEXT("bWantStrong")));
            Pick->FindPin(TEXT("bIgnoreBaseMinRate"))->DefaultValue = TEXT("false");
            DGRBP::Connect(IsSD, Pick->FindPin(TEXT("bSuddenDeath")));
            DGRBP::Exec(Prev, Pick, PrevPin);

            auto MkRand100 = [&](int32 RY) {
                UK2Node_CallFunction* R = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), BX + 560, RY);
                R->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
                R->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
                return R->GetReturnValuePin();
            };

            UK2Node_CallFunction* Xform = DGRBP::AddSelfCall(G, TEXT("ApplyDrinkTransformRules"), BX + 800, 0);
            DGRBP::Connect(Pick->FindPin(TEXT("DrinkID")), Xform->FindPin(TEXT("SourceDrinkID")));
            DGRBP::Connect(InTA, Xform->FindPin(TEXT("ActiveTrickA")));
            DGRBP::Connect(InTB, Xform->FindPin(TEXT("ActiveTrickB")));
            DGRBP::Connect(MkRand100(180), Xform->FindPin(TEXT("RollTrickA")));
            DGRBP::Connect(MkRand100(260), Xform->FindPin(TEXT("RollTrickB")));
            DGRBP::Connect(MkRand100(340), Xform->FindPin(TEXT("RollMain1")));
            DGRBP::Connect(MkRand100(420), Xform->FindPin(TEXT("RollMain2")));
            DGRBP::Exec(Pick, Xform);

            UK2Node_CallFunction* Meta = DGRBP::AddSelfCall(G, TEXT("GetDrinkMetadata"), BX + 1080, 0);
            DGRBP::Connect(Xform->FindPin(TEXT("ResultDrinkID")), Meta->FindPin(TEXT("DrinkID")));
            DGRBP::Connect(InFamAlc, Meta->FindPin(TEXT("FamCurrentAlcohol")));
            DGRBP::Exec(Xform, Meta);

            UK2Node_VariableSet* SetID = DGRBP::AddLocalVarSet(G, G, IDVars[i], BX + 1320, 0);
            DGRBP::Connect(Xform->FindPin(TEXT("ResultDrinkID")), SetID->FindPin(IDVars[i]));
            DGRBP::Exec(Meta, SetID);

            UK2Node_VariableSet* SetAlc = DGRBP::AddLocalVarSet(G, G, AlcVars[i], BX + 1320, 120);
            DGRBP::Connect(Meta->FindPin(TEXT("Alcohol")), SetAlc->FindPin(AlcVars[i]));
            DGRBP::Exec(SetID, SetAlc);

            UK2Node_VariableGet* GetSp = DGRBP::AddLocalVarGet(G, G, TEXT("L_SpecCnt"), BX + 1120, 260);
            UEdGraphPin* AddBit = SelInt(G, Meta->FindPin(TEXT("bIsSpecial")), nullptr, TEXT("1"), nullptr, TEXT("0"), BX + 1120, 340);
            UK2Node_VariableSet* SetSp = DGRBP::AddLocalVarSet(G, G, TEXT("L_SpecCnt"), BX + 1320, 260);
            DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetSp->FindPin(TEXT("L_SpecCnt")), AddBit, nullptr, BX + 1320, 360), SetSp->FindPin(TEXT("L_SpecCnt")));
            DGRBP::Exec(SetAlc, SetSp);

            Prev = SetSp;
            PrevPin = UEdGraphSchema_K2::PN_Then;
        }

        int32 FX = SlotStartX + 4500;
        UK2Node_VariableGet* GIDs = DGRBP::AddVarGet(G, TEXT("BoardDrinkIDs"), FX, 180);
        UK2Node_VariableGet* GAlcs = DGRBP::AddVarGet(G, TEXT("BoardDrinkAlcohols"), FX, 260);
        UK2Node_CallArrayFunction* ClrIDs = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), FX + 200, 0);
        DGRBP::Connect(GIDs->FindPin(TEXT("BoardDrinkIDs")), ClrIDs->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(Prev, ClrIDs);
        UK2Node_CallArrayFunction* ClrAlcs = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), FX + 420, 0);
        DGRBP::Connect(GAlcs->FindPin(TEXT("BoardDrinkAlcohols")), ClrAlcs->FindPin(TEXT("TargetArray")));
        DGRBP::Exec(ClrIDs, ClrAlcs);

        UEdGraphNode* StorePrev = ClrAlcs;
        for (int32 i = 0; i < 3; ++i) {
            int32 SX = FX + 660 + i * 440;
            UK2Node_CallArrayFunction* AddID = DGRBP::AddArrayCall(G, TEXT("Array_Add"), SX, 0);
            DGRBP::Connect(GIDs->FindPin(TEXT("BoardDrinkIDs")), AddID->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, IDVars[i], SX - 100, 140)->FindPin(IDVars[i]), AddID->FindPin(TEXT("NewItem")));
            DGRBP::Exec(StorePrev, AddID);

            UK2Node_CallArrayFunction* AddA = DGRBP::AddArrayCall(G, TEXT("Array_Add"), SX + 220, 0);
            DGRBP::Connect(GAlcs->FindPin(TEXT("BoardDrinkAlcohols")), AddA->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, AlcVars[i], SX + 120, 140)->FindPin(AlcVars[i]), AddA->FindPin(TEXT("NewItem")));
            DGRBP::Exec(AddID, AddA);
            StorePrev = AddA;
        }

        UK2Node_VariableSet* SetMemSp = DGRBP::AddVarSet(G, TEXT("BoardSpecialCount"), FX + 2040, 0);
        UEdGraphPin* LSpecPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_SpecCnt"), FX + 1860, 160)->FindPin(TEXT("L_SpecCnt"));
        DGRBP::Connect(LSpecPin, SetMemSp->FindPin(TEXT("BoardSpecialCount")));
        DGRBP::Exec(StorePrev, SetMemSp);

        UK2Node_CallFunction* CalcBonus = DGRBP::AddCall(G, MathClass, TEXT("CalcDrinkDeckBonus"), FX + 2300, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc0"), FX + 2060, 220)->FindPin(TEXT("L_Alc0")), CalcBonus->FindPin(TEXT("Alc0")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc1"), FX + 2060, 280)->FindPin(TEXT("L_Alc1")), CalcBonus->FindPin(TEXT("Alc1")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc2"), FX + 2060, 340)->FindPin(TEXT("L_Alc2")), CalcBonus->FindPin(TEXT("Alc2")));
        DGRBP::Connect(LSpecPin, CalcBonus->FindPin(TEXT("SpecialCount")));
        DGRBP::Connect(InM1, CalcBonus->FindPin(TEXT("CoinMult1")));
        DGRBP::Connect(InM2, CalcBonus->FindPin(TEXT("CoinMult2")));
        DGRBP::Exec(SetMemSp, CalcBonus);

        UK2Node_VariableSet* SetBon = DGRBP::AddVarSet(G, TEXT("LastBoardDeckBonus"), FX + 2620, 0);
        DGRBP::Connect(CalcBonus->FindPin(TEXT("ReturnValue")), SetBon->FindPin(TEXT("LastBoardDeckBonus")));
        DGRBP::Exec(CalcBonus, SetBon);

        UK2Node_FunctionResult* Res = AddFuncResult(G, FX + 2920, 0);
        UEdGraphPin* OID0 = Res->CreateUserDefinedPin(TEXT("ID0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OID1 = Res->CreateUserDefinedPin(TEXT("ID1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OID2 = Res->CreateUserDefinedPin(TEXT("ID2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OA0 = Res->CreateUserDefinedPin(TEXT("Alc0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OA1 = Res->CreateUserDefinedPin(TEXT("Alc1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OA2 = Res->CreateUserDefinedPin(TEXT("Alc2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OSp = Res->CreateUserDefinedPin(TEXT("SpecialCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OBon = Res->CreateUserDefinedPin(TEXT("DeckBonus"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_ID0"), FX + 2680, 140)->FindPin(TEXT("L_ID0")), OID0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_ID1"), FX + 2680, 190)->FindPin(TEXT("L_ID1")), OID1);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_ID2"), FX + 2680, 240)->FindPin(TEXT("L_ID2")), OID2);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc0"), FX + 2680, 290)->FindPin(TEXT("L_Alc0")), OA0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc1"), FX + 2680, 340)->FindPin(TEXT("L_Alc1")), OA1);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Alc2"), FX + 2680, 390)->FindPin(TEXT("L_Alc2")), OA2);
        DGRBP::Connect(LSpecPin, OSp);
        DGRBP::Connect(SetBon->FindPin(TEXT("Output_Get")), OBon);
        DGRBP::Exec(SetBon, Res);
    }

    // -----------------------------------------------------------------------
    // 10. GetLevelComboChance(Level: int) -> Chance: float (live DT_DGR_GameLevels)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetLevelComboChance"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Chance"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

        UEdGraphPin* PoolLvl = DGRBattleMath::MakeClampInt(G, InLvl, nullptr, TEXT("1"), nullptr, TEXT("4"), 180, 140);
        UK2Node_CallFunction* LStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 360, 140);
        DGRBP::Connect(PoolLvl, LStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 540, 140);
        RStr->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_GameLevel_0");
        DGRBP::Connect(LStr->GetReturnValuePin(), RStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 720, 140);
        DGRBP::Connect(RStr->GetReturnValuePin(), RNm->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, GameLevelsDT, 360, 0);
        DGRBP::Connect(RNm->GetReturnValuePin(), GetR->GetRowNamePin());
        DGRBP::Exec(Entry, GetR);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, GameLevelsDT->RowStruct, 680, 220);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(GameLevelsDT->RowStruct->GetFName()));
        UEdGraphPin* PCh = DGRBP::FindStructPin(Brk, TEXT("ComboChance"));
        if (!PCh) { OutErr = TEXT("Missing ComboChance on ST_DGR_GameLevels"); return nullptr; }

        UK2Node_VariableSet* SetCh = DGRBP::AddLocalVarSet(G, G, TEXT("L_Chance"), 980, 0);
        DGRBP::Connect(PCh, SetCh->FindPin(TEXT("L_Chance")));
        DGRBP::Exec(GetR, SetCh, GetR->GetThenPin()->PinName);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1260, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Chance"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Chance"), 1060, 140)->FindPin(TEXT("L_Chance")), OutC);
        DGRBP::Exec(SetCh, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, Res, 680, 320);
    }

    // -----------------------------------------------------------------------
    // 11. GetFamTrickBaseChangeCost(TrickID: int) -> BaseCost: int (live DT_DGR_FamTricks)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFamTrickBaseChangeCost"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UEdGraphPin* RNm = MakeFourDigitRowName(G, TEXT("DA_FamSkillItem_"), InID, 180, 160);
        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, FamTricksDT, 420, 0);
        DGRBP::Connect(RNm, GetR->GetRowNamePin());
        DGRBP::Exec(Entry, GetR);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, FamTricksDT->RowStruct, 700, 160);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(FamTricksDT->RowStruct->GetFName()));
        UEdGraphPin* PCost = DGRBP::FindStructPin(Brk, TEXT("ChangeCost"));
        if (!PCost) { OutErr = TEXT("Missing ChangeCost on ST_DGR_FamTricks"); return nullptr; }

        UK2Node_VariableSet* SetC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cost"), 980, 0);
        DGRBP::Connect(PCost, SetC->FindPin(TEXT("L_Cost")));
        DGRBP::Exec(GetR, SetC, GetR->GetThenPin()->PinName);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1260, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("BaseCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cost"), 1060, 140)->FindPin(TEXT("L_Cost")), OutC);
        DGRBP::Exec(SetC, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, Res, 680, 320);
    }

    // -----------------------------------------------------------------------
    // 12. IsFamTrickEligible(TrickID, FamCurrentAlcohol, FamAlcoholMax) -> bEligible: bool
    //     Reads bIsEnabled & dynamic unlock/percent requirements live from DT_DGR_FamTricks
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsFamTrickEligible"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFCur = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFMax = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Elig"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UEdGraphPin* RNm = MakeFourDigitRowName(G, TEXT("DA_FamSkillItem_"), InID, 180, 180);
        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, FamTricksDT, 360, 0);
        DGRBP::Connect(RNm, GetR->GetRowNamePin());
        DGRBP::Exec(Entry, GetR);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, FamTricksDT->RowStruct, 640, 200);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(FamTricksDT->RowStruct->GetFName()));
        UEdGraphPin* PEn = DGRBP::FindStructPin(Brk, TEXT("bIsEnabled"));
        UEdGraphPin* PRaw = DGRBP::FindStructPin(Brk, TEXT("RawPropsJSON"));
        if (!PEn || !PRaw) { OutErr = TEXT("Missing bIsEnabled/RawPropsJSON on ST_DGR_FamTricks"); return nullptr; }

        UK2Node_CallFunction* CallU120 = DGRBP::AddSelfCall(G, TEXT("IsDrinkUnlocked"), 940, 0);
        CallU120->FindPin(TEXT("DrinkID"))->DefaultValue = TEXT("120");
        DGRBP::Exec(GetR, CallU120, GetR->GetThenPin()->PinName);

        UK2Node_CallFunction* CallSpecCnt = DGRBP::AddSelfCall(G, TEXT("GetUnlockedSpecialCount"), 1220, 0);
        CallSpecCnt->FindPin(TEXT("bIncludeAstarquila"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallU120, CallSpecCnt);

        // RequiredUnlockedDrinks DA_Drink_0120
        UK2Node_CallFunction* Need120 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 1500, 180);
        DGRBP::Connect(PRaw, Need120->FindPin(TEXT("SearchIn")));
        Need120->FindPin(TEXT("SubString"))->DefaultValue = TEXT("DA_Drink_0120");
        UK2Node_CallFunction* NotNeed120 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1720, 180);
        DGRBP::Connect(Need120->GetReturnValuePin(), NotNeed120->FindPin(TEXT("A")));
        UEdGraphPin* Ok120 = IntOp(G, TEXT("BooleanOR"), NotNeed120->GetReturnValuePin(), CallU120->FindPin(TEXT("bUnlocked")), nullptr, 1900, 180);

        // RequiredFamAlcoholPercent
        UEdGraphPin* ReqPct = ExtractJsonInt(G, PRaw, TEXT("\"RequiredFamAlcoholPercent\": "), TEXT(","), TEXT("0"), 1500, 300);
        UEdGraphPin* NoPct = IntOp(G, TEXT("LessEqual_IntInt"), ReqPct, nullptr, TEXT("0"), 2160, 280);
        UEdGraphPin* PctMet = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("Greater_IntInt"), InFMax, nullptr, TEXT("0"), 2160, 340),
            IntOp(G, TEXT("GreaterEqual_IntInt"),
                IntOp(G, TEXT("Multiply_IntInt"), InFCur, nullptr, TEXT("100"), 2160, 400),
                IntOp(G, TEXT("Multiply_IntInt"), InFMax, ReqPct, nullptr, 2160, 460), nullptr, 2340, 420), nullptr, 2500, 380);
        UEdGraphPin* OkPct = IntOp(G, TEXT("BooleanOR"), NoPct, PctMet, nullptr, 2660, 340);

        // RequiredUnlockedSpecialDrinkCount
        UEdGraphPin* ReqSpec = ExtractJsonInt(G, PRaw, TEXT("\"RequiredUnlockedSpecialDrinkCount\": "), TEXT(","), TEXT("0"), 1500, 560);
        UEdGraphPin* OkSpec = IntOp(G, TEXT("GreaterEqual_IntInt"), CallSpecCnt->FindPin(TEXT("Count")), ReqSpec, nullptr, 2240, 560);

        UEdGraphPin* AllOk = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), PEn, Ok120, nullptr, 2840, 220),
            IntOp(G, TEXT("BooleanAND"), OkPct, OkSpec, nullptr, 2840, 440), nullptr, 3020, 320);

        UK2Node_VariableSet* SetE = DGRBP::AddLocalVarSet(G, G, TEXT("L_Elig"), 3220, 0);
        DGRBP::Connect(AllOk, SetE->FindPin(TEXT("L_Elig")));
        DGRBP::Exec(CallSpecCnt, SetE);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3520, 0);
        UEdGraphPin* OutB = Res->CreateUserDefinedPin(TEXT("bEligible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Elig"), 3320, 140)->FindPin(TEXT("L_Elig")), OutB);
        DGRBP::Exec(SetE, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, Res, 1000, 360);
    }

    // -----------------------------------------------------------------------
    // 13. SuggestFemmeRule(Level, FamCurrentAlcohol, FamAlcoholMax, ExcludeA, ExcludeB)
    //     -> (OutTrickA, OutTrickB, OutBaseChangeCost, bIsCombo)
    //     100% data-driven from DT_DGR_GameLevels (FamSkillItemsJSON + ComboPairsJSON) & DT_DGR_FamTricks
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SuggestFemmeRule"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFCur = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFMax = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InExA = Entry->CreateUserDefinedPin(TEXT("ExcludeA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InExB = Entry->CreateUserDefinedPin(TEXT("ExcludeB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_OutA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_OutB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_OutCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("100"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_IsCombo"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SingleParts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ComboParts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SIds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SWs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SCosts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_STotW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CAs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CBs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CCosts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CWs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CTotW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RollF"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_AccF"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CurCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("100"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CurW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ComboCh"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

        UEdGraphPin* PoolLvl = DGRBattleMath::MakeClampInt(G, InLvl, nullptr, TEXT("1"), nullptr, TEXT("4"), 180, 140);
        UEdGraphPin* HalfCond = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("Greater_IntInt"), InFMax, nullptr, TEXT("0"), 180, 240),
            IntOp(G, TEXT("GreaterEqual_IntInt"),
                IntOp(G, TEXT("Multiply_IntInt"), InFCur, nullptr, TEXT("2"), 180, 300),
                InFMax, nullptr, 360, 300), nullptr, 540, 260);
        UEdGraphPin* HalfMult = SelFloat(G, HalfCond, nullptr, TEXT("2.0"), nullptr, TEXT("1.0"), 720, 260);
        UEdGraphPin* ExSingleMode = IntOp(G, TEXT("EqualEqual_IntInt"), InExB, nullptr, TEXT("0"), 180, 380);

        // Fetch DA_GameLevel_0{PoolLvl}
        UK2Node_CallFunction* LStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 340, 140);
        DGRBP::Connect(PoolLvl, LStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 520, 140);
        RStr->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_GameLevel_0");
        DGRBP::Connect(LStr->GetReturnValuePin(), RStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 700, 140);
        DGRBP::Connect(RStr->GetReturnValuePin(), RNm->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetLvl = DGRBP::AddGetDataTableRow(G, GameLevelsDT, 360, 0);
        DGRBP::Connect(RNm->GetReturnValuePin(), GetLvl->GetRowNamePin());
        DGRBP::Exec(Entry, GetLvl);

        UK2Node_BreakStruct* BrkLvl = DGRBP::AddBreakStruct(G, GameLevelsDT->RowStruct, 940, 180);
        DGRBP::Connect(GetLvl->GetResultPin(), BrkLvl->FindPin(GameLevelsDT->RowStruct->GetFName()));
        UEdGraphPin* PComboCh = DGRBP::FindStructPin(BrkLvl, TEXT("ComboChance"));
        UEdGraphPin* PSinglesJ = DGRBP::FindStructPin(BrkLvl, TEXT("FamSkillItemsJSON"));
        UEdGraphPin* PCombosJ = DGRBP::FindStructPin(BrkLvl, TEXT("ComboPairsJSON"));
        if (!PComboCh || !PSinglesJ || !PCombosJ) { OutErr = TEXT("Missing fields on ST_DGR_GameLevels"); return nullptr; }

        UK2Node_CallFunction* ParseS = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 1220, 180);
        DGRBP::Connect(PSinglesJ, ParseS->FindPin(TEXT("SourceString")));
        ParseS->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"SkillItem\": ");
        ParseS->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_CallFunction* ParseC = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 1220, 320);
        DGRBP::Connect(PCombosJ, ParseC->FindPin(TEXT("SourceString")));
        ParseC->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"bRandomPair\": ");
        ParseC->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetCC = DGRBP::AddLocalVarSet(G, G, TEXT("L_ComboCh"), 1480, 0);
        DGRBP::Connect(PComboCh, SetCC->FindPin(TEXT("L_ComboCh")));
        UK2Node_VariableSet* SetSP = DGRBP::AddLocalVarSet(G, G, TEXT("L_SingleParts"), 1720, 0);
        DGRBP::Connect(ParseS->GetReturnValuePin(), SetSP->FindPin(TEXT("L_SingleParts")));
        UK2Node_VariableSet* SetCP = DGRBP::AddLocalVarSet(G, G, TEXT("L_ComboParts"), 1980, 0);
        DGRBP::Connect(ParseC->GetReturnValuePin(), SetCP->FindPin(TEXT("L_ComboParts")));
        DGRBP::Exec(GetLvl, SetCC, GetLvl->GetThenPin()->PinName);
        DGRBP::Exec(SetCC, SetSP); DGRBP::Exec(SetSP, SetCP);

        // --- Parse Singles loop (L_Idx = 1 .. L_SingleParts.Num()-1) ---
        UK2Node_VariableGet* GSP = DGRBP::AddLocalVarGet(G, G, TEXT("L_SingleParts"), 2200, 160);
        UK2Node_CallArrayFunction* LenSP = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2380, 160);
        DGRBP::Connect(GSP->FindPin(TEXT("L_SingleParts")), LenSP->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2380, 240);

        UK2Node_IfThenElse* BrSL = DGRBP::AddBranch(G, 2660, 0);
        DGRBP::Exec(SetCP, BrSL);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GIdx->FindPin(TEXT("L_Idx")), LenSP->GetReturnValuePin(), nullptr, 2560, 180), BrSL->GetConditionPin());

        UK2Node_CallArrayFunction* GetSE = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2860, 160);
        DGRBP::Connect(GSP->FindPin(TEXT("L_SingleParts")), GetSE->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdx->FindPin(TEXT("L_Idx")), GetSE->FindPin(TEXT("Index")));

        UEdGraphPin* SID = ExtractIdAfterMarker(G, GetSE->FindPin(TEXT("Item")), TEXT("DA_FamSkillItem_"), 3080, 160);
        UEdGraphPin* SWBase = ExtractJsonFloat(G, GetSE->FindPin(TEXT("Item")), TEXT("\"Weight\": "), TEXT(","), TEXT("1.0"), 3080, 280);
        UEdGraphPin* SCost = ExtractJsonInt(G, GetSE->FindPin(TEXT("Item")), TEXT("\"ChangeCost\": "), TEXT("}"), TEXT("100"), 3080, 400);
        UK2Node_CallFunction* SHalf = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 3080, 520);
        DGRBP::Connect(GetSE->FindPin(TEXT("Item")), SHalf->FindPin(TEXT("SearchIn")));
        SHalf->FindPin(TEXT("SubString"))->DefaultValue = TEXT("FamAlcoholHalfDouble");
        UEdGraphPin* SWFin = FloatOp(G, TEXT("Multiply_FloatFloat"), SWBase, SelFloat(G, SHalf->GetReturnValuePin(), HalfMult, nullptr, nullptr, TEXT("1.0"), 3340, 520), nullptr, 3540, 320);

        UK2Node_VariableSet* CacheTA = DGRBP::AddLocalVarSet(G, G, TEXT("L_TmpA"), 3800, 0);
        DGRBP::Connect(SID, CacheTA->FindPin(TEXT("L_TmpA")));
        UK2Node_VariableSet* CacheTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurW"), 4020, 0);
        DGRBP::Connect(SWFin, CacheTW->FindPin(TEXT("L_CurW")));
        UK2Node_VariableSet* CacheTC = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurCost"), 4240, 0);
        DGRBP::Connect(SCost, CacheTC->FindPin(TEXT("L_CurCost")));
        DGRBP::Exec(BrSL, CacheTA, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheTA, CacheTW); DGRBP::Exec(CacheTW, CacheTC);

        UK2Node_CallFunction* CallEligS = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), 4480, 0);
        DGRBP::Connect(CacheTA->FindPin(TEXT("Output_Get")), CallEligS->FindPin(TEXT("TrickID")));
        DGRBP::Connect(InFCur, CallEligS->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(InFMax, CallEligS->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Exec(CacheTC, CallEligS);

        UEdGraphPin* IsExS = IntOp(G, TEXT("BooleanAND"), ExSingleMode,
            IntOp(G, TEXT("EqualEqual_IntInt"), InExA, CacheTA->FindPin(TEXT("Output_Get")), nullptr, 4660, 220), nullptr, 4820, 220);
        UK2Node_CallFunction* NotExS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4980, 220);
        DGRBP::Connect(IsExS, NotExS->FindPin(TEXT("A")));
        UEdGraphPin* KeepS = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), FloatOp(G, TEXT("Greater_FloatFloat"), CacheTW->FindPin(TEXT("Output_Get")), nullptr, TEXT("0.0"), 4740, 140),
                  CallEligS->FindPin(TEXT("bEligible")), nullptr, 4940, 140),
            NotExS->GetReturnValuePin(), nullptr, 5140, 180);

        UK2Node_IfThenElse* BrKeepS = DGRBP::AddBranch(G, 5320, 0);
        DGRBP::Exec(CallEligS, BrKeepS);
        DGRBP::Connect(KeepS, BrKeepS->GetConditionPin());

        UK2Node_VariableGet* GSIds = DGRBP::AddLocalVarGet(G, G, TEXT("L_SIds"), 5480, 160);
        UK2Node_VariableGet* GSWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_SWs"), 5480, 220);
        UK2Node_VariableGet* GSCosts = DGRBP::AddLocalVarGet(G, G, TEXT("L_SCosts"), 5480, 280);
        UK2Node_CallArrayFunction* AddSId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 5560, -80);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), AddSId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheTA->FindPin(TEXT("Output_Get")), AddSId->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddSW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 5780, -80);
        DGRBP::Connect(GSWs->FindPin(TEXT("L_SWs")), AddSW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheTW->FindPin(TEXT("Output_Get")), AddSW->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddSC = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 6000, -80);
        DGRBP::Connect(GSCosts->FindPin(TEXT("L_SCosts")), AddSC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheTC->FindPin(TEXT("Output_Get")), AddSC->FindPin(TEXT("NewItem")));
        UK2Node_VariableSet* SetSTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_STotW"), 6240, -80);
        DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), DGRBP::AddLocalVarGet(G, G, TEXT("L_STotW"), 6080, 120)->FindPin(TEXT("L_STotW")), CacheTW->FindPin(TEXT("Output_Get")), nullptr, 6220, 120), SetSTW->FindPin(TEXT("L_STotW")));
        DGRBP::Exec(BrKeepS, AddSId, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(AddSId, AddSW); DGRBP::Exec(AddSW, AddSC); DGRBP::Exec(AddSC, SetSTW);

        UK2Node_VariableSet* IncSI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 6500, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdx->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), 6360, 220), IncSI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetSTW, IncSI);
        DGRBP::Exec(BrKeepS, IncSI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncSI, BrSL);

        // --- Combo Chance check ---
        const int32 CX = 6900;
        UK2Node_CallFunction* RandCC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), CX, 160);
        UEdGraphPin* TryCombo = FloatOp(G, TEXT("Less_FloatFloat"), RandCC->GetReturnValuePin(),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_ComboCh"), CX, 240)->FindPin(TEXT("L_ComboCh")), nullptr, CX + 220, 160);
        UK2Node_IfThenElse* BrTryCombo = DGRBP::AddBranch(G, CX + 400, 0);
        DGRBP::Exec(BrSL, BrTryCombo, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(TryCombo, BrTryCombo->GetConditionPin());

        // --- Parse Combos loop (L_Idx = 1 .. L_ComboParts.Num()-1) ---
        UK2Node_VariableSet* InitCI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CX + 640, -340);
        InitCI->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("1");
        DGRBP::Exec(BrTryCombo, InitCI, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GCP = DGRBP::AddLocalVarGet(G, G, TEXT("L_ComboParts"), CX + 820, -180);
        UK2Node_CallArrayFunction* LenCP = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CX + 1000, -180);
        DGRBP::Connect(GCP->FindPin(TEXT("L_ComboParts")), LenCP->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GIdxC0 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), CX + 1000, -100);

        UK2Node_IfThenElse* BrCPLoop = DGRBP::AddBranch(G, CX + 1280, -340);
        DGRBP::Exec(InitCI, BrCPLoop);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GIdxC0->FindPin(TEXT("L_Idx")), LenCP->GetReturnValuePin(), nullptr, CX + 1180, -160), BrCPLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetCE = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CX + 1480, -180);
        DGRBP::Connect(GCP->FindPin(TEXT("L_ComboParts")), GetCE->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxC0->FindPin(TEXT("L_Idx")), GetCE->FindPin(TEXT("Index")));

        UK2Node_CallFunction* IsRP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), CX + 1700, -180);
        DGRBP::Connect(GetCE->FindPin(TEXT("Item")), IsRP->FindPin(TEXT("SourceString")));
        IsRP->FindPin(TEXT("InPrefix"))->DefaultValue = TEXT("true");

        UEdGraphPin* CWBase = ExtractJsonFloat(G, GetCE->FindPin(TEXT("Item")), TEXT("\"Weight\": "), TEXT(","), TEXT("1.0"), CX + 1700, -60);
        UEdGraphPin* CCostVal = ExtractJsonInt(G, GetCE->FindPin(TEXT("Item")), TEXT("\"ChangeCost\": "), TEXT("}"), TEXT("0"), CX + 1700, 60);
        UK2Node_CallFunction* CHalf = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), CX + 1700, 180);
        DGRBP::Connect(GetCE->FindPin(TEXT("Item")), CHalf->FindPin(TEXT("SearchIn")));
        CHalf->FindPin(TEXT("SubString"))->DefaultValue = TEXT("FamAlcoholHalfDouble");
        UEdGraphPin* CWFin = FloatOp(G, TEXT("Multiply_FloatFloat"), CWBase, SelFloat(G, CHalf->GetReturnValuePin(), HalfMult, nullptr, nullptr, TEXT("1.0"), CX + 1960, 180), nullptr, CX + 2160, 40);

        UK2Node_CallFunction* SplPart = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), CX + 1700, 300);
        DGRBP::Connect(GetCE->FindPin(TEXT("Item")), SplPart->FindPin(TEXT("SourceString")));
        SplPart->FindPin(TEXT("InStr"))->DefaultValue = TEXT("\"PartnerSkillItem\"");
        UEdGraphPin* CAId = ExtractIdAfterMarker(G, SplPart->FindPin(TEXT("LeftS")), TEXT("DA_FamSkillItem_"), CX + 1960, 280);
        UEdGraphPin* CBId = ExtractIdAfterMarker(G, SplPart->FindPin(TEXT("RightS")), TEXT("DA_FamSkillItem_"), CX + 1960, 380);

        UK2Node_VariableSet* CacheCA = DGRBP::AddLocalVarSet(G, G, TEXT("L_TmpA"), CX + 2460, -340);
        DGRBP::Connect(SelInt(G, IsRP->GetReturnValuePin(), nullptr, TEXT("0"), CAId, nullptr, CX + 2300, -200), CacheCA->FindPin(TEXT("L_TmpA")));
        UK2Node_VariableSet* CacheCB = DGRBP::AddLocalVarSet(G, G, TEXT("L_TmpB"), CX + 2680, -340);
        DGRBP::Connect(SelInt(G, IsRP->GetReturnValuePin(), nullptr, TEXT("0"), CBId, nullptr, CX + 2300, -100), CacheCB->FindPin(TEXT("L_TmpB")));
        UK2Node_VariableSet* CacheCC = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurCost"), CX + 2900, -340);
        DGRBP::Connect(CCostVal, CacheCC->FindPin(TEXT("L_CurCost")));
        UK2Node_VariableSet* CacheCW = DGRBP::AddLocalVarSet(G, G, TEXT("L_CurW"), CX + 3120, -340);
        DGRBP::Connect(CWFin, CacheCW->FindPin(TEXT("L_CurW")));
        DGRBP::Exec(BrCPLoop, CacheCA, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheCA, CacheCB); DGRBP::Exec(CacheCB, CacheCC); DGRBP::Exec(CacheCC, CacheCW);

        UK2Node_IfThenElse* BrIsRPItem = DGRBP::AddBranch(G, CX + 3360, -340);
        DGRBP::Exec(CacheCW, BrIsRPItem);
        DGRBP::Connect(IntOp(G, TEXT("EqualEqual_IntInt"), CacheCA->FindPin(TEXT("Output_Get")), nullptr, TEXT("0"), CX + 3240, -180), BrIsRPItem->GetConditionPin());

        // RandomPair item: eligible iff L_SIds.Num() >= 2
        UK2Node_CallArrayFunction* SLenChk = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CX + 3560, -480);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), SLenChk->FindPin(TEXT("TargetArray")));
        UK2Node_IfThenElse* BrRPOk = DGRBP::AddBranch(G, CX + 3820, -480);
        DGRBP::Exec(BrIsRPItem, BrRPOk, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IntOp(G, TEXT("GreaterEqual_IntInt"), SLenChk->GetReturnValuePin(), nullptr, TEXT("2"), CX + 3720, -420), BrRPOk->GetConditionPin());

        // Fixed pair item: eligible iff IsFamTrickEligible(A) && IsFamTrickEligible(B) && !SameAsExclude
        UK2Node_CallFunction* EA = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), CX + 3580, -240);
        DGRBP::Connect(CacheCA->FindPin(TEXT("Output_Get")), EA->FindPin(TEXT("TrickID")));
        DGRBP::Connect(InFCur, EA->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(InFMax, EA->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Exec(BrIsRPItem, EA, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* EB = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), CX + 3840, -240);
        DGRBP::Connect(CacheCB->FindPin(TEXT("Output_Get")), EB->FindPin(TEXT("TrickID")));
        DGRBP::Connect(InFCur, EB->FindPin(TEXT("FamCurrentAlcohol")));
        DGRBP::Connect(InFMax, EB->FindPin(TEXT("FamAlcoholMax")));
        DGRBP::Exec(EA, EB);

        UEdGraphPin* SameEx1 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InExA, CacheCA->FindPin(TEXT("Output_Get")), nullptr, CX + 3840, -80),
            IntOp(G, TEXT("EqualEqual_IntInt"), InExB, CacheCB->FindPin(TEXT("Output_Get")), nullptr, CX + 3840, -20), nullptr, CX + 4020, -60);
        UEdGraphPin* SameEx2 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InExA, CacheCB->FindPin(TEXT("Output_Get")), nullptr, CX + 3840, 40),
            IntOp(G, TEXT("EqualEqual_IntInt"), InExB, CacheCA->FindPin(TEXT("Output_Get")), nullptr, CX + 3840, 100), nullptr, CX + 4020, 60);
        UK2Node_CallFunction* NotSameEx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), CX + 4180, 0);
        DGRBP::Connect(IntOp(G, TEXT("BooleanOR"), SameEx1, SameEx2, nullptr, CX + 4100, 0), NotSameEx->FindPin(TEXT("A")));

        UK2Node_IfThenElse* BrFixOk = DGRBP::AddBranch(G, CX + 4360, -240);
        DGRBP::Exec(EB, BrFixOk);
        DGRBP::Connect(IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), EA->FindPin(TEXT("bEligible")), EB->FindPin(TEXT("bEligible")), nullptr, CX + 4180, -140),
            NotSameEx->GetReturnValuePin(), nullptr, CX + 4300, -100), BrFixOk->GetConditionPin());

        // Add eligible combo entry
        UK2Node_VariableGet* GCAs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CAs"), CX + 4540, -120);
        UK2Node_VariableGet* GCBs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CBs"), CX + 4540, -60);
        UK2Node_VariableGet* GCCs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CCosts"), CX + 4540, 0);
        UK2Node_VariableGet* GCWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CWs"), CX + 4540, 60);

        UK2Node_CallArrayFunction* AddCA = DGRBP::AddArrayCall(G, TEXT("Array_Add"), CX + 4640, -400);
        DGRBP::Connect(GCAs->FindPin(TEXT("L_CAs")), AddCA->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheCA->FindPin(TEXT("Output_Get")), AddCA->FindPin(TEXT("NewItem")));
        DGRBP::Exec(BrRPOk, AddCA, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrFixOk, AddCA, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* AddCB = DGRBP::AddArrayCall(G, TEXT("Array_Add"), CX + 4860, -400);
        DGRBP::Connect(GCBs->FindPin(TEXT("L_CBs")), AddCB->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheCB->FindPin(TEXT("Output_Get")), AddCB->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddCC = DGRBP::AddArrayCall(G, TEXT("Array_Add"), CX + 5080, -400);
        DGRBP::Connect(GCCs->FindPin(TEXT("L_CCosts")), AddCC->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheCC->FindPin(TEXT("Output_Get")), AddCC->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AddCW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), CX + 5300, -400);
        DGRBP::Connect(GCWs->FindPin(TEXT("L_CWs")), AddCW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CacheCW->FindPin(TEXT("Output_Get")), AddCW->FindPin(TEXT("NewItem")));
        UK2Node_VariableSet* SetCTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_CTotW"), CX + 5540, -400);
        DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), DGRBP::AddLocalVarGet(G, G, TEXT("L_CTotW"), CX + 5380, -240)->FindPin(TEXT("L_CTotW")), CacheCW->FindPin(TEXT("Output_Get")), nullptr, CX + 5520, -240), SetCTW->FindPin(TEXT("L_CTotW")));
        DGRBP::Exec(AddCA, AddCB); DGRBP::Exec(AddCB, AddCC); DGRBP::Exec(AddCC, AddCW); DGRBP::Exec(AddCW, SetCTW);

        UK2Node_VariableSet* IncCI0 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CX + 5800, -340);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdxC0->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), CX + 5640, -140), IncCI0->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetCTW, IncCI0);
        DGRBP::Exec(BrRPOk, IncCI0, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrFixOk, IncCI0, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncCI0, BrCPLoop);

        // --- Pick weighted combo if L_CAs.Num() > 0; else fallback to single ---
        const int32 CPX = CX + 6200;
        UK2Node_CallArrayFunction* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CPX, -220);
        DGRBP::Connect(GCAs->FindPin(TEXT("L_CAs")), CLen->FindPin(TEXT("TargetArray")));
        UK2Node_IfThenElse* BrHasC = DGRBP::AddBranch(G, CPX + 220, -400);
        DGRBP::Exec(BrCPLoop, BrHasC, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IntOp(G, TEXT("Greater_IntInt"), CLen->GetReturnValuePin(), nullptr, TEXT("0"), CPX + 120, -160), BrHasC->GetConditionPin());

        UK2Node_CallFunction* RndC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), CPX + 260, -200);
        UK2Node_CallFunction* ClampRndC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), CPX + 380, -200);
        DGRBP::Connect(RndC->GetReturnValuePin(), ClampRndC->FindPin(TEXT("Value")));
        ClampRndC->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampRndC->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UK2Node_VariableGet* GCTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_CTotW"), CPX + 360, -120);
        UK2Node_VariableSet* SetCRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_RollF"), CPX + 540, -400);
        DGRBP::Connect(FloatOp(G, TEXT("Multiply_FloatFloat"), ClampRndC->GetReturnValuePin(), GCTW->FindPin(TEXT("L_CTotW")), nullptr, CPX + 520, -160), SetCRoll->FindPin(TEXT("L_RollF")));
        DGRBP::Exec(BrHasC, SetCRoll, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ZAccC = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), CPX + 760, -400);
        ZAccC->FindPin(TEXT("L_AccF"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ZIdxC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CPX + 960, -400);
        ZIdxC->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetCRoll, ZAccC); DGRBP::Exec(ZAccC, ZIdxC);

        UK2Node_VariableGet* GIdxC = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), CPX + 1120, -240);
        UK2Node_IfThenElse* BrCLoop = DGRBP::AddBranch(G, CPX + 1280, -400);
        DGRBP::Exec(ZIdxC, BrCLoop);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GIdxC->FindPin(TEXT("L_Idx")), CLen->GetReturnValuePin(), nullptr, CPX + 1180, -180), BrCLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetCWI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 1440, -200);
        DGRBP::Connect(GCWs->FindPin(TEXT("L_CWs")), GetCWI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxC->FindPin(TEXT("L_Idx")), GetCWI->FindPin(TEXT("Index")));
        UK2Node_VariableGet* GAccC = DGRBP::AddLocalVarGet(G, G, TEXT("L_AccF"), CPX + 1440, -120);
        UK2Node_VariableSet* SetAccC = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), CPX + 1660, -400);
        DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), GAccC->FindPin(TEXT("L_AccF")), GetCWI->FindPin(TEXT("Item")), nullptr, CPX + 1620, -160), SetAccC->FindPin(TEXT("L_AccF")));
        DGRBP::Exec(BrCLoop, SetAccC, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GRollC = DGRBP::AddLocalVarGet(G, G, TEXT("L_RollF"), CPX + 1780, -200);
        UK2Node_IfThenElse* BrCHit = DGRBP::AddBranch(G, CPX + 1960, -400);
        DGRBP::Exec(SetAccC, BrCHit);
        DGRBP::Connect(FloatOp(G, TEXT("Less_FloatFloat"), GRollC->FindPin(TEXT("L_RollF")), SetAccC->FindPin(TEXT("Output_Get")), nullptr, CPX + 1860, -160), BrCHit->GetConditionPin());

        UK2Node_CallArrayFunction* GetCAI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 2140, -240);
        DGRBP::Connect(GCAs->FindPin(TEXT("L_CAs")), GetCAI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxC->FindPin(TEXT("L_Idx")), GetCAI->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GetCBI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 2140, -140);
        DGRBP::Connect(GCBs->FindPin(TEXT("L_CBs")), GetCBI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxC->FindPin(TEXT("L_Idx")), GetCBI->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GetCCI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 2140, -40);
        DGRBP::Connect(GCCs->FindPin(TEXT("L_CCosts")), GetCCI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxC->FindPin(TEXT("L_Idx")), GetCCI->FindPin(TEXT("Index")));

        UK2Node_IfThenElse* BrRandPair = DGRBP::AddBranch(G, CPX + 2360, -480);
        DGRBP::Exec(BrCHit, BrRandPair, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IntOp(G, TEXT("EqualEqual_IntInt"), GetCAI->FindPin(TEXT("Item")), nullptr, TEXT("0"), CPX + 2260, -340), BrRandPair->GetConditionPin());

        // Fixed combo branch
        UK2Node_VariableSet* SetFCA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), CPX + 2600, -360);
        DGRBP::Connect(GetCAI->FindPin(TEXT("Item")), SetFCA->FindPin(TEXT("L_OutA")));
        UK2Node_VariableSet* SetFCB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), CPX + 2820, -360);
        DGRBP::Connect(GetCBI->FindPin(TEXT("Item")), SetFCB->FindPin(TEXT("L_OutB")));
        UK2Node_VariableSet* SetFCC = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), CPX + 3040, -360);
        DGRBP::Connect(GetCCI->FindPin(TEXT("Item")), SetFCC->FindPin(TEXT("L_OutCost")));
        UK2Node_VariableSet* SetFCFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), CPX + 3260, -360);
        SetFCFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrRandPair, SetFCA, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetFCA, SetFCB); DGRBP::Exec(SetFCB, SetFCC); DGRBP::Exec(SetFCC, SetFCFlag);

        // RandomPair branch
        UK2Node_CallArrayFunction* SLenRP = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CPX + 2560, -820);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), SLenRP->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* RndRP1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), CPX + 2760, -820);
        RndRP1->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(IntOp(G, TEXT("Subtract_IntInt"), SLenRP->GetReturnValuePin(), nullptr, TEXT("1"), CPX + 2660, -740), RndRP1->FindPin(TEXT("Max")));

        UK2Node_VariableSet* SetIdx1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_TmpA"), CPX + 2980, -700);
        DGRBP::Connect(RndRP1->GetReturnValuePin(), SetIdx1->FindPin(TEXT("L_TmpA")));
        DGRBP::Exec(BrRandPair, SetIdx1, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* RndRP2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), CPX + 2980, -560);
        RndRP2->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
        DGRBP::Connect(IntOp(G, TEXT("Subtract_IntInt"), SLenRP->GetReturnValuePin(), nullptr, TEXT("1"), CPX + 2860, -500), RndRP2->FindPin(TEXT("Max")));

        UEdGraphPin* SumIdx = IntOp(G, TEXT("Add_IntInt"), SetIdx1->FindPin(TEXT("Output_Get")), RndRP2->GetReturnValuePin(), nullptr, CPX + 3180, -580);
        UEdGraphPin* Idx2Mod = IntOp(G, TEXT("Percent_IntInt"), SumIdx, SLenRP->GetReturnValuePin(), nullptr, CPX + 3340, -580);
        UK2Node_VariableSet* SetIdx2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_TmpB"), CPX + 3240, -700);
        DGRBP::Connect(Idx2Mod, SetIdx2->FindPin(TEXT("L_TmpB")));
        DGRBP::Exec(SetIdx1, SetIdx2);

        UK2Node_CallArrayFunction* GetRPA = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 3460, -820);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), GetRPA->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SetIdx1->FindPin(TEXT("Output_Get")), GetRPA->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GetRPB = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 3460, -540);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), GetRPB->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SetIdx2->FindPin(TEXT("Output_Get")), GetRPB->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetRPA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), CPX + 3540, -700);
        DGRBP::Connect(GetRPA->FindPin(TEXT("Item")), SetRPA->FindPin(TEXT("L_OutA")));
        UK2Node_VariableSet* SetRPB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), CPX + 3740, -700);
        DGRBP::Connect(GetRPB->FindPin(TEXT("Item")), SetRPB->FindPin(TEXT("L_OutB")));
        DGRBP::Exec(SetIdx2, SetRPA); DGRBP::Exec(SetRPA, SetRPB);

        UEdGraphPin* RPMatch1 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("EqualEqual_IntInt"), SetRPA->FindPin(TEXT("Output_Get")), InExA, nullptr, CPX + 3600, -440),
            IntOp(G, TEXT("EqualEqual_IntInt"), SetRPB->FindPin(TEXT("Output_Get")), InExB, nullptr, CPX + 3600, -380), nullptr, CPX + 3780, -420);
        UEdGraphPin* RPMatch2 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("EqualEqual_IntInt"), SetRPA->FindPin(TEXT("Output_Get")), InExB, nullptr, CPX + 3600, -320),
            IntOp(G, TEXT("EqualEqual_IntInt"), SetRPB->FindPin(TEXT("Output_Get")), InExA, nullptr, CPX + 3600, -260), nullptr, CPX + 3780, -300);
        UEdGraphPin* RPMatch = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanOR"), RPMatch1, RPMatch2, nullptr, CPX + 3940, -380),
            IntOp(G, TEXT("GreaterEqual_IntInt"), SLenRP->GetReturnValuePin(), nullptr, TEXT("3"), CPX + 3780, -220), nullptr, CPX + 4100, -360);

        UK2Node_IfThenElse* BrRPShift = DGRBP::AddBranch(G, CPX + 3960, -700);
        DGRBP::Exec(SetRPB, BrRPShift);
        DGRBP::Connect(RPMatch, BrRPShift->GetConditionPin());

        UEdGraphPin* NextB1 = IntOp(G, TEXT("Percent_IntInt"),
            IntOp(G, TEXT("Add_IntInt"), SetIdx2->FindPin(TEXT("Output_Get")), nullptr, TEXT("1"), CPX + 4100, -560),
            SLenRP->GetReturnValuePin(), nullptr, CPX + 4260, -560);
        UEdGraphPin* NextB2 = IntOp(G, TEXT("Percent_IntInt"),
            IntOp(G, TEXT("Add_IntInt"), SetIdx2->FindPin(TEXT("Output_Get")), nullptr, TEXT("2"), CPX + 4100, -480),
            SLenRP->GetReturnValuePin(), nullptr, CPX + 4260, -480);
        UEdGraphPin* SafeBIdx = SelInt(G,
            IntOp(G, TEXT("EqualEqual_IntInt"), NextB1, SetIdx1->FindPin(TEXT("Output_Get")), nullptr, CPX + 4420, -560),
            NextB2, nullptr, NextB1, nullptr, CPX + 4580, -520);
        UK2Node_CallArrayFunction* GetRPB2 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), CPX + 4740, -520);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), GetRPB2->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SafeBIdx, GetRPB2->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetRPB2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), CPX + 4180, -820);
        DGRBP::Connect(GetRPB2->FindPin(TEXT("Item")), SetRPB2->FindPin(TEXT("L_OutB")));
        DGRBP::Exec(BrRPShift, SetRPB2, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallCostA = DGRBP::AddSelfCall(G, TEXT("GetFamTrickBaseChangeCost"), CPX + 4460, -700);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutA"), CPX + 4320, -640)->FindPin(TEXT("L_OutA")), CallCostA->FindPin(TEXT("TrickID")));
        DGRBP::Exec(BrRPShift, CallCostA, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetRPB2, CallCostA);
        UK2Node_CallFunction* CallCostB = DGRBP::AddSelfCall(G, TEXT("GetFamTrickBaseChangeCost"), CPX + 4720, -700);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutB"), CPX + 4580, -640)->FindPin(TEXT("L_OutB")), CallCostB->FindPin(TEXT("TrickID")));
        DGRBP::Exec(CallCostA, CallCostB);
        UK2Node_CallFunction* CallRPCost = DGRBP::AddCall(G, MathClass, TEXT("GetRandomPairBaseChangeCost"), CPX + 4980, -700);
        DGRBP::Connect(CallCostA->FindPin(TEXT("BaseCost")), CallRPCost->FindPin(TEXT("CostA")));
        DGRBP::Connect(CallCostB->FindPin(TEXT("BaseCost")), CallRPCost->FindPin(TEXT("CostB")));
        DGRBP::Exec(CallCostB, CallRPCost);

        UK2Node_VariableSet* SetRPC = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), CPX + 5240, -700);
        DGRBP::Connect(CallRPCost->FindPin(TEXT("ReturnValue")), SetRPC->FindPin(TEXT("L_OutCost")));
        UK2Node_VariableSet* SetRPFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), CPX + 5440, -700);
        SetRPFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallRPCost, SetRPC); DGRBP::Exec(SetRPC, SetRPFlag);

        UK2Node_VariableSet* IncCIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CPX + 2180, -280);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdxC->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), CPX + 2020, -100), IncCIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrCHit, IncCIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncCIdx, BrCLoop);

        // --- Single-trick branch ---
        const int32 SPX = CPX + 100;
        UK2Node_ExecutionSequence* SingleEntry = DGRBP::AddSequence(G, 1, SPX, 200);
        DGRBP::Exec(BrTryCombo, SingleEntry, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrHasC, SingleEntry, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrCLoop, SingleEntry, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* SLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), SPX + 180, 360);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), SLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* RndS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), SPX + 80, 460);
        UK2Node_CallFunction* ClampRndS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), SPX + 200, 460);
        DGRBP::Connect(RndS->GetReturnValuePin(), ClampRndS->FindPin(TEXT("Value")));
        ClampRndS->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampRndS->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UK2Node_VariableGet* GSTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_STotW"), SPX + 180, 540);

        UK2Node_VariableSet* SetSRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_RollF"), SPX + 420, 200);
        DGRBP::Connect(FloatOp(G, TEXT("Multiply_FloatFloat"), ClampRndS->GetReturnValuePin(), GSTW->FindPin(TEXT("L_STotW")), nullptr, SPX + 380, 480), SetSRoll->FindPin(TEXT("L_RollF")));
        DGRBP::Exec(SingleEntry, SetSRoll, TEXT("then_0"));

        UK2Node_VariableSet* ZAccS = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), SPX + 640, 200);
        ZAccS->FindPin(TEXT("L_AccF"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ZIdxS = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), SPX + 840, 200);
        ZIdxS->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetSRoll, ZAccS); DGRBP::Exec(ZAccS, ZIdxS);

        UK2Node_VariableGet* GIdxS = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), SPX + 1000, 360);
        UK2Node_IfThenElse* BrSLoop = DGRBP::AddBranch(G, SPX + 1160, 200);
        DGRBP::Exec(ZIdxS, BrSLoop);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GIdxS->FindPin(TEXT("L_Idx")), SLen->GetReturnValuePin(), nullptr, SPX + 1080, 420), BrSLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetSWI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), SPX + 1340, 380);
        DGRBP::Connect(GSWs->FindPin(TEXT("L_SWs")), GetSWI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxS->FindPin(TEXT("L_Idx")), GetSWI->FindPin(TEXT("Index")));
        UK2Node_VariableGet* GAccS = DGRBP::AddLocalVarGet(G, G, TEXT("L_AccF"), SPX + 1340, 460);
        UK2Node_VariableSet* SetAccS = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), SPX + 1560, 200);
        DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), GAccS->FindPin(TEXT("L_AccF")), GetSWI->FindPin(TEXT("Item")), nullptr, SPX + 1520, 420), SetAccS->FindPin(TEXT("L_AccF")));
        DGRBP::Exec(BrSLoop, SetAccS, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GRollS = DGRBP::AddLocalVarGet(G, G, TEXT("L_RollF"), SPX + 1680, 380);
        UK2Node_IfThenElse* BrSHit = DGRBP::AddBranch(G, SPX + 1860, 200);
        DGRBP::Exec(SetAccS, BrSHit);
        DGRBP::Connect(FloatOp(G, TEXT("Less_FloatFloat"), GRollS->FindPin(TEXT("L_RollF")), SetAccS->FindPin(TEXT("Output_Get")), nullptr, SPX + 1760, 420), BrSHit->GetConditionPin());

        UK2Node_CallArrayFunction* GetSIDI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), SPX + 2040, 360);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), GetSIDI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxS->FindPin(TEXT("L_Idx")), GetSIDI->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GetSCostI = DGRBP::AddArrayCall(G, TEXT("Array_Get"), SPX + 2040, 440);
        DGRBP::Connect(GSCosts->FindPin(TEXT("L_SCosts")), GetSCostI->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GIdxS->FindPin(TEXT("L_Idx")), GetSCostI->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetSA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), SPX + 2240, 140);
        DGRBP::Connect(GetSIDI->FindPin(TEXT("Item")), SetSA->FindPin(TEXT("L_OutA")));
        UK2Node_VariableSet* SetSB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), SPX + 2460, 140);
        SetSB->FindPin(TEXT("L_OutB"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSCost = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), SPX + 2680, 140);
        DGRBP::Connect(GetSCostI->FindPin(TEXT("Item")), SetSCost->FindPin(TEXT("L_OutCost")));
        UK2Node_VariableSet* SetSFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), SPX + 2900, 140);
        SetSFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrSHit, SetSA, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSA, SetSB); DGRBP::Exec(SetSB, SetSCost); DGRBP::Exec(SetSCost, SetSFlag);

        UK2Node_VariableSet* IncSIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), SPX + 2080, 280);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdxS->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), SPX + 1920, 480), IncSIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrSHit, IncSIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncSIdx, BrSLoop);

        // Floating-point rounding fallback: if BrSLoop exhausted with SLen > 0, pick last valid candidate in L_SIds
        UK2Node_IfThenElse* BrSFall = DGRBP::AddBranch(G, SPX + 1500, 620);
        DGRBP::Exec(BrSLoop, BrSFall, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IntOp(G, TEXT("Greater_IntInt"), SLen->GetReturnValuePin(), nullptr, TEXT("0"), SPX + 1320, 680), BrSFall->GetConditionPin());

        UEdGraphPin* LastSIdx = IntOp(G, TEXT("Subtract_IntInt"), SLen->GetReturnValuePin(), nullptr, TEXT("1"), SPX + 1660, 740);
        UK2Node_CallArrayFunction* GetLastSID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), SPX + 1860, 740);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), GetLastSID->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(LastSIdx, GetLastSID->FindPin(TEXT("Index")));
        UK2Node_CallArrayFunction* GetLastSCost = DGRBP::AddArrayCall(G, TEXT("Array_Get"), SPX + 1860, 820);
        DGRBP::Connect(GSCosts->FindPin(TEXT("L_SCosts")), GetLastSCost->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(LastSIdx, GetLastSCost->FindPin(TEXT("Index")));

        UK2Node_VariableSet* SetFallA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), SPX + 2100, 620);
        DGRBP::Connect(GetLastSID->FindPin(TEXT("Item")), SetFallA->FindPin(TEXT("L_OutA")));
        UK2Node_VariableSet* SetFallB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), SPX + 2320, 620);
        SetFallB->FindPin(TEXT("L_OutB"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetFallC = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), SPX + 2540, 620);
        DGRBP::Connect(GetLastSCost->FindPin(TEXT("Item")), SetFallC->FindPin(TEXT("L_OutCost")));
        UK2Node_VariableSet* SetFallFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), SPX + 2760, 620);
        SetFallFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrSFall, SetFallA, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFallA, SetFallB); DGRBP::Exec(SetFallB, SetFallC); DGRBP::Exec(SetFallC, SetFallFlag);

        UK2Node_FunctionResult* Res = AddFuncResult(G, CPX + 5700, 0);
        UEdGraphPin* OA = Res->CreateUserDefinedPin(TEXT("OutTrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OB = Res->CreateUserDefinedPin(TEXT("OutTrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OC = Res->CreateUserDefinedPin(TEXT("OutBaseChangeCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OComb = Res->CreateUserDefinedPin(TEXT("bIsCombo"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutA"), CPX + 5460, 120)->FindPin(TEXT("L_OutA")), OA);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutB"), CPX + 5460, 180)->FindPin(TEXT("L_OutB")), OB);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutCost"), CPX + 5460, 240)->FindPin(TEXT("L_OutCost")), OC);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_IsCombo"), CPX + 5460, 300)->FindPin(TEXT("L_IsCombo")), OComb);
        DGRBP::Exec(SetFCFlag, Res);
        DGRBP::Exec(SetRPFlag, Res);
        DGRBP::Exec(SetSFlag, Res);
        DGRBP::Exec(SetFallFlag, Res);
        DGRBP::Exec(BrSFall, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetLvl, Res, 1000, 400);
    }

    // -----------------------------------------------------------------------
    // 14. DrawBaseCardWithDecay(Copies1, Copies2, Copies3, Roll01: float) -> SkillID: int
    //     Reads RandomDrawRate & HandCountDrawDecay live from DT_DGR_SkillCards (DA_SkillItemV2_0001..0003)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DrawBaseCardWithDecay"), Entry);
        UEdGraphPin* InC1 = Entry->CreateUserDefinedPin(TEXT("Copies1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC2 = Entry->CreateUserDefinedPin(TEXT("Copies2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC3 = Entry->CreateUserDefinedPin(TEXT("Copies3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll01"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_W1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("70.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_W2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("20.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_W3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("10.0"));

        const TCHAR* CardRows[3] = { TEXT("DA_SkillItemV2_0001"), TEXT("DA_SkillItemV2_0002"), TEXT("DA_SkillItemV2_0003") };
        const TCHAR* WeightLocs[3] = { TEXT("L_W1"), TEXT("L_W2"), TEXT("L_W3") };
        UEdGraphPin* CopyPins[3] = { InC1, InC2, InC3 };
        UEdGraphNode* Prev = Entry;
        FName PrevPin = UEdGraphSchema_K2::PN_Then;
        for (int32 i = 0; i < 3; ++i) {
            int32 BX = 260 + i * 1160;
            UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, SkillCardsDT, BX, 0);
            GetR->GetRowNamePin()->DefaultValue = CardRows[i];
            DGRBP::Exec(Prev, GetR, PrevPin);

            UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, SkillCardsDT->RowStruct, BX + 260, 160);
            DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(SkillCardsDT->RowStruct->GetFName()));
            UEdGraphPin* PRate = DGRBP::FindStructPin(Brk, TEXT("RandomDrawRate"));
            UEdGraphPin* PRaw = DGRBP::FindStructPin(Brk, TEXT("RawPropsJSON"));
            if (!PRate || !PRaw) { OutErr = TEXT("Missing RandomDrawRate/RawPropsJSON on ST_DGR_SkillCards"); return nullptr; }

            UEdGraphPin* DecayPin = ExtractJsonFloat(G, PRaw, TEXT("\"HandCountDrawDecay\": "), TEXT(","), TEXT("1.0"), BX + 480, 260);
            UK2Node_CallFunction* CalcW = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), BX + 820, 0);
            DGRBP::Connect(PRate, CalcW->FindPin(TEXT("BaseWeight")));
            DGRBP::Connect(DecayPin, CalcW->FindPin(TEXT("HandCountDrawDecay")));
            DGRBP::Connect(CopyPins[i], CalcW->FindPin(TEXT("CopiesInHand")));
            DGRBP::Exec(GetR, CalcW, GetR->GetThenPin()->PinName);

            UK2Node_VariableSet* SetW = DGRBP::AddLocalVarSet(G, G, WeightLocs[i], BX + 1080, 0);
            DGRBP::Connect(CalcW->GetReturnValuePin(), SetW->FindPin(WeightLocs[i]));
            DGRBP::Exec(CalcW, SetW);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BX + 1300, 0);
            DGRBP::Exec(SetW, Merge);
            DGRBP::ExecRowNotFoundWithLog(G, GetR, Merge, BX + 900, 360);
            Prev = Merge;
            PrevPin = TEXT("then_0");
        }

        const int32 EX = 4000;
        UEdGraphPin* P1 = DGRBP::AddLocalVarGet(G, G, TEXT("L_W1"), EX, 100)->FindPin(TEXT("L_W1"));
        UEdGraphPin* P2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_W2"), EX, 160)->FindPin(TEXT("L_W2"));
        UEdGraphPin* P3 = DGRBP::AddLocalVarGet(G, G, TEXT("L_W3"), EX, 220)->FindPin(TEXT("L_W3"));
        UEdGraphPin* W12 = FloatOp(G, TEXT("Add_FloatFloat"), P1, P2, nullptr, EX + 180, 140);
        UEdGraphPin* Tot = FloatOp(G, TEXT("Add_FloatFloat"), W12, P3, nullptr, EX + 360, 180);
        UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), EX + 180, 260);
        DGRBP::Connect(InRoll, ClampR->FindPin(TEXT("Value")));
        ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UEdGraphPin* Target = FloatOp(G, TEXT("Multiply_FloatFloat"), ClampR->GetReturnValuePin(), Tot, nullptr, EX + 540, 220);

        UEdGraphPin* Pick1 = FloatOp(G, TEXT("Less_FloatFloat"), Target, P1, nullptr, EX + 720, 140);
        UEdGraphPin* Pick2 = FloatOp(G, TEXT("Less_FloatFloat"), Target, W12, nullptr, EX + 720, 240);
        UEdGraphPin* S23 = SelInt(G, Pick2, nullptr, TEXT("2"), nullptr, TEXT("3"), EX + 900, 240);
        UEdGraphPin* FinalID = SelInt(G, Pick1, nullptr, TEXT("1"), S23, nullptr, EX + 1080, 160);

        UK2Node_FunctionResult* Res = AddFuncResult(G, EX + 1300, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("SkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalID, OutID);
        DGRBP::Exec(Prev, Res, PrevPin);
    }

    // -----------------------------------------------------------------------
    // 15. DrawCardForDrink(DrinkID, CurrentHandCount, HandLimit, Copies1, Copies2, Copies3, Roll01)
    //     -> (DrawnSkillID, bDiscardedForCoins, DiscardCoins)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DrawCardForDrink"), Entry);
        UEdGraphPin* InDID = Entry->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHCnt = Entry->CreateUserDefinedPin(TEXT("CurrentHandCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHLim = Entry->CreateUserDefinedPin(TEXT("HandLimit"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC1 = Entry->CreateUserDefinedPin(TEXT("Copies1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC2 = Entry->CreateUserDefinedPin(TEXT("Copies2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC3 = Entry->CreateUserDefinedPin(TEXT("Copies3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll01"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_CallFunction* CallMeta = DGRBP::AddSelfCall(G, TEXT("GetDrinkMetadata"), 240, 0);
        DGRBP::Connect(InDID, CallMeta->FindPin(TEXT("DrinkID")));
        CallMeta->FindPin(TEXT("FamCurrentAlcohol"))->DefaultValue = TEXT("0");
        DGRBP::Exec(Entry, CallMeta);

        UK2Node_CallFunction* CallBase = DGRBP::AddSelfCall(G, TEXT("DrawBaseCardWithDecay"), 540, 0);
        DGRBP::Connect(InC1, CallBase->FindPin(TEXT("Copies1")));
        DGRBP::Connect(InC2, CallBase->FindPin(TEXT("Copies2")));
        DGRBP::Connect(InC3, CallBase->FindPin(TEXT("Copies3")));
        DGRBP::Connect(InRoll, CallBase->FindPin(TEXT("Roll01")));
        DGRBP::Exec(CallMeta, CallBase);

        UEdGraphPin* SpecSk = CallMeta->FindPin(TEXT("SpecialSkillID"));
        UEdGraphPin* HasSpec = IntOp(G, TEXT("Greater_IntInt"), SpecSk, nullptr, TEXT("0"), 840, 140);
        UEdGraphPin* FinalSk = SelInt(G, HasSpec, SpecSk, nullptr, CallBase->FindPin(TEXT("SkillID")), nullptr, 1020, 140);

        UEdGraphPin* IsFull = IntOp(G, TEXT("GreaterEqual_IntInt"), InHCnt, InHLim, nullptr, 840, 260);
        UEdGraphPin* DiscCoins = SelInt(G, IsFull, nullptr, TEXT("20"), nullptr, TEXT("0"), 1020, 260);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1260, 0);
        UEdGraphPin* OSk = Res->CreateUserDefinedPin(TEXT("DrawnSkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* ODisc = Res->CreateUserDefinedPin(TEXT("bDiscardedForCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OCoins = Res->CreateUserDefinedPin(TEXT("DiscardCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalSk, OSk);
        DGRBP::Connect(IsFull, ODisc);
        DGRBP::Connect(DiscCoins, OCoins);
        DGRBP::Exec(CallBase, Res);
    }

    // -----------------------------------------------------------------------
    // 16. BuildInitialHand(TrickCount, TrickCountBonus, HandLimit) -> InitialCards: TArray<int32>
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("BuildInitialHand"), Entry);
        UEdGraphPin* InTC = Entry->CreateUserDefinedPin(TEXT("TrickCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBonus = Entry->CreateUserDefinedPin(TEXT("TrickCountBonus"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHLim = Entry->CreateUserDefinedPin(TEXT("HandLimit"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Hand"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Target"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_I"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_C1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_C2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_C3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UEdGraphPin* RawT = DGRBattleMath::MakeClampInt(G, IntOp(G, TEXT("Add_IntInt"), InTC, InBonus, nullptr, 160, 120),
                                                        nullptr, TEXT("0"), nullptr, TEXT("5"), 340, 120);
        UEdGraphPin* SafeLim = IntOp(G, TEXT("Max"), InHLim, nullptr, TEXT("0"), 340, 220);
        UK2Node_VariableSet* SetTgt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Target"), 560, 0);
        DGRBP::Connect(IntOp(G, TEXT("Min"), RawT, SafeLim, nullptr, 520, 160), SetTgt->FindPin(TEXT("L_Target")));
        DGRBP::Exec(Entry, SetTgt);

        UK2Node_VariableGet* GI = DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 760, 140);
        UK2Node_VariableGet* GT = DGRBP::AddLocalVarGet(G, G, TEXT("L_Target"), 760, 200);
        UK2Node_IfThenElse* BrL = DGRBP::AddBranch(G, 940, 0);
        DGRBP::Exec(SetTgt, BrL);
        DGRBP::Connect(IntOp(G, TEXT("Less_IntInt"), GI->FindPin(TEXT("L_I")), GT->FindPin(TEXT("L_Target")), nullptr, 860, 160), BrL->GetConditionPin());

        UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), 1120, 260);
        UK2Node_CallFunction* CallDraw = DGRBP::AddSelfCall(G, TEXT("DrawBaseCardWithDecay"), 1200, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_C1"), 1020, 80)->FindPin(TEXT("L_C1")), CallDraw->FindPin(TEXT("Copies1")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_C2"), 1020, 140)->FindPin(TEXT("L_C2")), CallDraw->FindPin(TEXT("Copies2")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_C3"), 1020, 200)->FindPin(TEXT("L_C3")), CallDraw->FindPin(TEXT("Copies3")));
        DGRBP::Connect(Rnd->GetReturnValuePin(), CallDraw->FindPin(TEXT("Roll01")));
        DGRBP::Exec(BrL, CallDraw, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GHand = DGRBP::AddLocalVarGet(G, G, TEXT("L_Hand"), 1440, 140);
        UK2Node_CallArrayFunction* AddH = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 1540, 0);
        DGRBP::Connect(GHand->FindPin(TEXT("L_Hand")), AddH->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CallDraw->FindPin(TEXT("SkillID")), AddH->FindPin(TEXT("NewItem")));
        DGRBP::Exec(CallDraw, AddH);

        UEdGraphPin* Drawn = CallDraw->FindPin(TEXT("SkillID"));
        UK2Node_VariableSet* SetC1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_C1"), 1820, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_C1"), 1660, 180)->FindPin(TEXT("L_C1")),
                             SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), Drawn, nullptr, TEXT("1"), 1660, 240), nullptr, TEXT("1"), nullptr, TEXT("0"), 1820, 240),
                             nullptr, 1960, 200), SetC1->FindPin(TEXT("L_C1")));
        DGRBP::Exec(AddH, SetC1);

        UK2Node_VariableSet* SetC2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_C2"), 2120, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_C2"), 1960, 280)->FindPin(TEXT("L_C2")),
                             SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), Drawn, nullptr, TEXT("2"), 1960, 340), nullptr, TEXT("1"), nullptr, TEXT("0"), 2120, 340),
                             nullptr, 2260, 300), SetC2->FindPin(TEXT("L_C2")));
        DGRBP::Exec(SetC1, SetC2);

        UK2Node_VariableSet* SetC3 = DGRBP::AddLocalVarSet(G, G, TEXT("L_C3"), 2420, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_C3"), 2260, 380)->FindPin(TEXT("L_C3")),
                             SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), Drawn, nullptr, TEXT("3"), 2260, 440), nullptr, TEXT("1"), nullptr, TEXT("0"), 2420, 440),
                             nullptr, 2560, 400), SetC3->FindPin(TEXT("L_C3")));
        DGRBP::Exec(SetC2, SetC3);

        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 2720, 0);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GI->FindPin(TEXT("L_I")), nullptr, TEXT("1"), 2600, 140), IncI->FindPin(TEXT("L_I")));
        DGRBP::Exec(SetC3, IncI);
        DGRBP::Exec(IncI, BrL);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1200, -240);
        UEdGraphPin* OHand = Res->CreateUserDefinedPin(TEXT("InitialCards"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array), EGPD_Input);
        DGRBP::Connect(GHand->FindPin(TEXT("L_Hand")), OHand);
        DGRBP::Exec(BrL, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 17. DrawRandomAvailableActiveCard(Copies1, Copies2, Copies3, Roll01) -> SkillID: int
    //     Strictly uses live DT_DGR_SkillCards.RandomDrawRate & HandCountDrawDecay (0 invented weights).
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DrawRandomAvailableActiveCard"), Entry);
        UEdGraphPin* InC1 = Entry->CreateUserDefinedPin(TEXT("Copies1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC2 = Entry->CreateUserDefinedPin(TEXT("Copies2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC3 = Entry->CreateUserDefinedPin(TEXT("Copies3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll01"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_CandIDs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CandW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TotalW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Target"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Acc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ScanID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Result"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));

        // Scan SkillID = 1..10 in DT_DGR_SkillCards; include only cards with RandomDrawRate > 0.0
        UK2Node_VariableGet* GScan = DGRBP::AddLocalVarGet(G, G, TEXT("L_ScanID"), 200, 180);
        UK2Node_IfThenElse* BrScan = DGRBP::AddBranch(G, 440, 0);
        DGRBP::Exec(Entry, BrScan);
        DGRBP::Connect(IntOp(G, TEXT("LessEqual_IntInt"), GScan->FindPin(TEXT("L_ScanID")), nullptr, TEXT("10"), 340, 180), BrScan->GetConditionPin());

        UEdGraphPin* RNm = MakeFourDigitRowName(G, TEXT("DA_SkillItemV2_"), GScan->FindPin(TEXT("L_ScanID")), 640, 180);
        UK2Node_GetDataTableRow* GetR = DGRBP::AddGetDataTableRow(G, SkillCardsDT, 720, -40);
        DGRBP::Connect(RNm, GetR->GetRowNamePin());
        DGRBP::Exec(BrScan, GetR, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, SkillCardsDT->RowStruct, 1000, 160);
        DGRBP::Connect(GetR->GetResultPin(), Brk->FindPin(SkillCardsDT->RowStruct->GetFName()));
        UEdGraphPin* PRate = DGRBP::FindStructPin(Brk, TEXT("RandomDrawRate"));
        UEdGraphPin* PRaw = DGRBP::FindStructPin(Brk, TEXT("RawPropsJSON"));
        if (!PRate || !PRaw) { OutErr = TEXT("Missing RandomDrawRate/RawPropsJSON on ST_DGR_SkillCards"); return nullptr; }

        UK2Node_IfThenElse* BrPos = DGRBP::AddBranch(G, 1320, -40);
        DGRBP::Exec(GetR, BrPos, GetR->GetThenPin()->PinName);
        DGRBP::Connect(FloatOp(G, TEXT("Greater_FloatFloat"), PRate, nullptr, TEXT("0.0"), 1220, 140), BrPos->GetConditionPin());

        // Resolve copies for ScanID (1->InC1, 2->InC2, 3->InC3, else 0)
        UEdGraphPin* Cop3 = SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), GScan->FindPin(TEXT("L_ScanID")), nullptr, TEXT("3"), 1360, 260), InC3, nullptr, nullptr, TEXT("0"), 1540, 260);
        UEdGraphPin* Cop2 = SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), GScan->FindPin(TEXT("L_ScanID")), nullptr, TEXT("2"), 1360, 200), InC2, nullptr, Cop3, nullptr, 1700, 220);
        UEdGraphPin* Cop1 = SelInt(G, IntOp(G, TEXT("EqualEqual_IntInt"), GScan->FindPin(TEXT("L_ScanID")), nullptr, TEXT("1"), 1360, 140), InC1, nullptr, Cop2, nullptr, 1860, 180);

        UEdGraphPin* DecayP = ExtractJsonFloat(G, PRaw, TEXT("\"HandCountDrawDecay\": "), TEXT(","), TEXT("1.0"), 1480, 360);
        UK2Node_CallFunction* CalcW = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 2140, -80);
        DGRBP::Connect(PRate, CalcW->FindPin(TEXT("BaseWeight")));
        DGRBP::Connect(DecayP, CalcW->FindPin(TEXT("HandCountDrawDecay")));
        DGRBP::Connect(Cop1, CalcW->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(BrPos, CalcW, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallArrayFunction* AId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2440, -80);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), 2280, 100)->FindPin(TEXT("L_CandIDs")), AId->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GScan->FindPin(TEXT("L_ScanID")), AId->FindPin(TEXT("NewItem")));
        UK2Node_CallArrayFunction* AW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2680, -80);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandW"), 2520, 100)->FindPin(TEXT("L_CandW")), AW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(CalcW->GetReturnValuePin(), AW->FindPin(TEXT("NewItem")));
        UK2Node_VariableSet* SetTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_TotalW"), 2940, -80);
        DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), 2760, 140)->FindPin(TEXT("L_TotalW")), CalcW->GetReturnValuePin(), nullptr, 2900, 140), SetTW->FindPin(TEXT("L_TotalW")));
        DGRBP::Exec(CalcW, AId); DGRBP::Exec(AId, AW); DGRBP::Exec(AW, SetTW);

        UK2Node_VariableSet* IncScan = DGRBP::AddLocalVarSet(G, G, TEXT("L_ScanID"), 3200, -40);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GScan->FindPin(TEXT("L_ScanID")), nullptr, TEXT("1"), 3060, 220), IncScan->FindPin(TEXT("L_ScanID")));
        DGRBP::Exec(SetTW, IncScan);
        DGRBP::Exec(BrPos, IncScan, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetR, IncScan, 1600, 360);
        DGRBP::Exec(IncScan, BrScan);

        // Weighted scan loop
        const int32 LX = 3600;
        UK2Node_CallFunction* ClR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), LX, 140);
        DGRBP::Connect(InRoll, ClR->FindPin(TEXT("Value")));
        ClR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClR->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UEdGraphPin* TgtVal = FloatOp(G, TEXT("Multiply_FloatFloat"), ClR->GetReturnValuePin(),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), LX, 240)->FindPin(TEXT("L_TotalW")), nullptr, LX + 200, 180);
        UK2Node_VariableSet* SetTgt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Target"), LX + 400, 0);
        DGRBP::Connect(TgtVal, SetTgt->FindPin(TEXT("L_Target")));
        DGRBP::Exec(BrScan, SetTgt, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* LenC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), LX + 640, 140);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), LX + 480, 140)->FindPin(TEXT("L_CandIDs")), LenC->FindPin(TEXT("TargetArray")));
        UEdGraphPin* LoopCond = IntOp(G, TEXT("Less_IntInt"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), LX + 640, 220)->FindPin(TEXT("L_Idx")), LenC->GetReturnValuePin(), nullptr, LX + 840, 160);
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, LX + 1020, 0);
        DGRBP::Exec(SetTgt, BrLoop);
        DGRBP::Connect(LoopCond, BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* GetW = DGRBP::AddArrayCall(G, TEXT("Array_Get"), LX + 1240, 140);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandW"), LX + 1080, 140)->FindPin(TEXT("L_CandW")), GetW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), LX + 1080, 220)->FindPin(TEXT("L_Idx")), GetW->FindPin(TEXT("Index")));
        UEdGraphPin* NewAcc = FloatOp(G, TEXT("Add_FloatFloat"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_Acc"), LX + 1240, 240)->FindPin(TEXT("L_Acc")), GetW->FindPin(TEXT("Item")), nullptr, LX + 1440, 180);
        UK2Node_VariableSet* SetAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Acc"), LX + 1640, -40);
        DGRBP::Connect(NewAcc, SetAcc->FindPin(TEXT("L_Acc")));
        DGRBP::Exec(BrLoop, SetAcc, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* HitW = FloatOp(G, TEXT("Less_FloatFloat"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_Target"), LX + 1840, 140)->FindPin(TEXT("L_Target")),
            SetAcc->FindPin(TEXT("Output_Get")), nullptr, LX + 2020, 140);
        UK2Node_IfThenElse* BrHit = DGRBP::AddBranch(G, LX + 2200, -40);
        DGRBP::Exec(SetAcc, BrHit);
        DGRBP::Connect(HitW, BrHit->GetConditionPin());

        UK2Node_CallArrayFunction* GetID = DGRBP::AddArrayCall(G, TEXT("Array_Get"), LX + 2400, 140);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), LX + 2240, 140)->FindPin(TEXT("L_CandIDs")), GetID->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), LX + 2240, 220)->FindPin(TEXT("L_Idx")), GetID->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetRes = DGRBP::AddLocalVarSet(G, G, TEXT("L_Result"), LX + 2600, -100);
        DGRBP::Connect(GetID->FindPin(TEXT("Item")), SetRes->FindPin(TEXT("L_Result")));
        DGRBP::Exec(BrHit, SetRes, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), LX + 2440, 40);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), LX + 2260, 300)->FindPin(TEXT("L_Idx")),
                             nullptr, TEXT("1"), LX + 2400, 300), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrHit, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncI, BrLoop);

        UK2Node_FunctionResult* Res = AddFuncResult(G, LX + 2900, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("SkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Result"), LX + 2700, 160)->FindPin(TEXT("L_Result")), OutID);
        DGRBP::Exec(SetRes, Res);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    return BP;
}

} // namespace DGRDeckRules
