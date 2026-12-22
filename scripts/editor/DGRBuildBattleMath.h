#pragma once

#include "DGRBlueprintBuilder.h"

#include "Engine/DataTable.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DGRBattleMath {

// Helper: create a fresh Blueprint Function Library (BPTYPE_FunctionLibrary)
inline UBlueprint* CreateFreshFunctionLibrary(const FString& PackagePath, const FString& AssetName) {
    const FString FullPkg = PackagePath / AssetName;
    UPackage* Package = CreatePackage(*FullPkg);
    if (!Package) return nullptr;
    Package->FullyLoad();

    if (UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), Package, FName(*AssetName))) {
        Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Existing->ClearFlags(RF_Public | RF_Standalone);
    }

    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        UBlueprintFunctionLibrary::StaticClass(), Package, FName(*AssetName),
        BPTYPE_FunctionLibrary, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (!BP) return nullptr;

    // Remove auto-generated stub graph if any
    TArray<UEdGraph*> ToRemove = BP->FunctionGraphs;
    for (UEdGraph* G : ToRemove) {
        FBlueprintEditorUtils::RemoveGraph(BP, G);
    }
    return BP;
}

inline UK2Node_FunctionResult* AddFuncResult(UEdGraph* G, int32 X, int32 Y) {
    for (UEdGraphNode* N : G->Nodes) {
        if (UK2Node_FunctionResult* Existing = Cast<UK2Node_FunctionResult>(N)) {
            Existing->NodePosX = X;
            Existing->NodePosY = Y;
            return Existing;
        }
    }
    UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, X, Y);
    if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
    return Res;
}

inline UEdGraphPin* MakeIntBinOp(UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B,
                                 const TCHAR* BDefault, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, X, Y);
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDefault) N->FindPin(TEXT("B"))->DefaultValue = BDefault;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeFloatBinOp(UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B,
                                   const TCHAR* BDefault, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, X, Y);
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDefault) N->FindPin(TEXT("B"))->DefaultValue = BDefault;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* IntToFloat(UEdGraph* G, UEdGraphPin* InInt, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X, Y);
    DGRBP::Connect(InInt, N->FindPin(TEXT("InInt")));
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeClampInt(UEdGraph* G, UEdGraphPin* Val, UEdGraphPin* MinPin, const TCHAR* MinDef,
                                 UEdGraphPin* MaxPin, const TCHAR* MaxDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), X, Y);
    DGRBP::Connect(Val, N->FindPin(TEXT("Value")));
    if (MinPin) DGRBP::Connect(MinPin, N->FindPin(TEXT("Min")));
    else if (MinDef) N->FindPin(TEXT("Min"))->DefaultValue = MinDef;
    if (MaxPin) DGRBP::Connect(MaxPin, N->FindPin(TEXT("Max")));
    else if (MaxDef) N->FindPin(TEXT("Max"))->DefaultValue = MaxDef;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeSelectInt(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, const TCHAR* ADef,
                                  UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (ADef) N->FindPin(TEXT("A"))->DefaultValue = ADef;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDef) N->FindPin(TEXT("B"))->DefaultValue = BDef;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* MakeSelectFloat(UEdGraph* G, UEdGraphPin* Cond, UEdGraphPin* A, const TCHAR* ADef,
                                    UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
    UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), X, Y);
    DGRBP::Connect(Cond, N->FindPin(TEXT("bPickA")));
    if (A) DGRBP::Connect(A, N->FindPin(TEXT("A")));
    else if (ADef) N->FindPin(TEXT("A"))->DefaultValue = ADef;
    if (B) DGRBP::Connect(B, N->FindPin(TEXT("B")));
    else if (BDef) N->FindPin(TEXT("B"))->DefaultValue = BDef;
    return N->GetReturnValuePin();
}

inline UEdGraphPin* NormalizePositiveMult(UEdGraph* G, UEdGraphPin* MultPin, int32 X, int32 Y) {
    UEdGraphPin* Gt0 = MakeFloatBinOp(G, TEXT("Greater_FloatFloat"), MultPin, nullptr, TEXT("0.0"), X, Y);
    return MakeSelectFloat(G, Gt0, MultPin, nullptr, nullptr, TEXT("1.0"), X + 180, Y);
}

inline UBlueprint* BuildBattleMathLibrary(FString& OutErr) {
    UBlueprint* BP = CreateFreshFunctionLibrary(TEXT("/Game/DGR_Mod/Core"), TEXT("BPFL_DGR_BattleMath"));
    if (!BP) {
        OutErr = TEXT("Failed to create BPFL_DGR_BattleMath");
        return nullptr;
    }

    UDataTable* PlayerLevelDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_PlayerLevelStatus.DT_DGR_PlayerLevelStatus"), OutErr);
    if (!PlayerLevelDT || !PlayerLevelDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_PlayerLevelStatus");
        return nullptr;
    }
    UDataTable* GameLevelsDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_GameLevels.DT_DGR_GameLevels"), OutErr);
    if (!GameLevelsDT || !GameLevelsDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_GameLevels");
        return nullptr;
    }
    UDataTable* MainRuleDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_MainGameRule.DT_DGR_MainGameRule"), OutErr);
    if (!MainRuleDT || !MainRuleDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_MainGameRule");
        return nullptr;
    }
    UDataTable* FlipbooksDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Flipbooks.DT_DGR_Flipbooks"), OutErr);
    if (!FlipbooksDT || !FlipbooksDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_Flipbooks");
        return nullptr;
    }

    // -----------------------------------------------------------------------
    // 0. GetMainGameRuleConfig() -> live scalar config from DT_DGR_MainGameRule ("Default")
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetMainGameRuleConfig"), Entry);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_HardMult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.5"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_BaseL1Max"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EntryCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("500"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_EntryGrant"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("100"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_MaxCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("999"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_IdleDelay"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("15.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_IdleRatePct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("2.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_WipeSec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("10.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SurrSec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("10.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RabChance"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RabCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("50"));

        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, MainRuleDT, 220, 0);
        GetRow->GetRowNamePin()->DefaultValue = TEXT("Default");
        DGRBP::Exec(Entry, GetRow);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, MainRuleDT->RowStruct, 500, 180);
        DGRBP::Connect(GetRow->GetResultPin(), Brk->FindPin(MainRuleDT->RowStruct->GetFName()));

        struct FRuleBind { const TCHAR* Loc; const TCHAR* Field; };
        const FRuleBind Binds[] = {
            { TEXT("L_HardMult"), TEXT("HardFamAlcoholMaxMultiplier") },
            { TEXT("L_BaseL1Max"), TEXT("BaseLevel1AlcoholMax") },
            { TEXT("L_EntryCost"), TEXT("EntryCostCredits") },
            { TEXT("L_EntryGrant"), TEXT("EntryGrantHellCoins") },
            { TEXT("L_MaxCoins"), TEXT("MaxHellCoins") },
            { TEXT("L_IdleDelay"), TEXT("FamIdleSoberDelaySec") },
            { TEXT("L_IdleRatePct"), TEXT("FamIdleSoberRatePctPerSec") },
            { TEXT("L_WipeSec"), TEXT("WipeCountdownSec") },
            { TEXT("L_SurrSec"), TEXT("SurrenderDelaySec") },
            { TEXT("L_RabChance"), TEXT("RabbitSpawnChance") },
            { TEXT("L_RabCoins"), TEXT("RabbitRewardCoins") },
        };
        UEdGraphNode* Prev = GetRow;
        FName PrevPin = GetRow->GetThenPin()->PinName;
        for (int32 i = 0; i < UE_ARRAY_COUNT(Binds); ++i) {
            UEdGraphPin* FP = DGRBP::FindStructPin(Brk, Binds[i].Field);
            if (!FP) {
                OutErr = FString::Printf(TEXT("Missing field %s on ST_DGR_MainGameRule"), Binds[i].Field);
                return nullptr;
            }
            UK2Node_VariableSet* S = DGRBP::AddLocalVarSet(G, G, Binds[i].Loc, 800 + i * 200, 0);
            DGRBP::Connect(FP, S->FindPin(Binds[i].Loc));
            DGRBP::Exec(Prev, S, PrevPin);
            Prev = S;
            PrevPin = UEdGraphSchema_K2::PN_Then;
        }

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3200, 0);
        auto WireOut = [&](const TCHAR* OutName, const TCHAR* LocName, FName Cat, int32 OY) {
            UEdGraphPin* OP = Res->CreateUserDefinedPin(OutName, DGRBP::MakePinType(Cat), EGPD_Input);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, LocName, 2960, OY)->FindPin(LocName), OP);
        };
        WireOut(TEXT("HardFamAlcoholMaxMultiplier"), TEXT("L_HardMult"), UEdGraphSchema_K2::PC_Float, 100);
        WireOut(TEXT("BaseLevel1AlcoholMax"), TEXT("L_BaseL1Max"), UEdGraphSchema_K2::PC_Int, 150);
        WireOut(TEXT("EntryCostCredits"), TEXT("L_EntryCost"), UEdGraphSchema_K2::PC_Int, 200);
        WireOut(TEXT("EntryGrantHellCoins"), TEXT("L_EntryGrant"), UEdGraphSchema_K2::PC_Int, 250);
        WireOut(TEXT("MaxHellCoins"), TEXT("L_MaxCoins"), UEdGraphSchema_K2::PC_Int, 300);
        WireOut(TEXT("FamIdleSoberDelaySec"), TEXT("L_IdleDelay"), UEdGraphSchema_K2::PC_Float, 350);
        WireOut(TEXT("FamIdleSoberRatePctPerSec"), TEXT("L_IdleRatePct"), UEdGraphSchema_K2::PC_Float, 400);
        WireOut(TEXT("WipeCountdownSec"), TEXT("L_WipeSec"), UEdGraphSchema_K2::PC_Float, 450);
        WireOut(TEXT("SurrenderDelaySec"), TEXT("L_SurrSec"), UEdGraphSchema_K2::PC_Float, 500);
        WireOut(TEXT("RabbitSpawnChance"), TEXT("L_RabChance"), UEdGraphSchema_K2::PC_Float, 550);
        WireOut(TEXT("RabbitRewardCoins"), TEXT("L_RabCoins"), UEdGraphSchema_K2::PC_Int, 600);
        DGRBP::Exec(Prev, Res, PrevPin);
        DGRBP::ExecRowNotFoundWithLog(G, GetRow, Res, 600, 320);
    }

    // -----------------------------------------------------------------------
    // 1. GetFamAlcoholMax(Level: int, Round: int, bHardMode: bool) -> ReturnValue: int
    //    L1..L4 read live RoundsJSON from DT_DGR_GameLevels (DA_GameLevel_01..04);
    //    L5+: 186 + 30*(L-5) + 6*(r-1); Hard: Round(Base * DT_DGR_MainGameRule.HardFamAlcoholMaxMultiplier)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFamAlcoholMax"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRnd = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_BaseMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("6"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_HardMult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.5"));

        UEdGraphPin* ClampedLvl = MakeIntBinOp(G, TEXT("Max"), InLvl, nullptr, TEXT("1"), 200, 120);
        UEdGraphPin* ClampedRnd = MakeClampInt(G, InRnd, nullptr, TEXT("1"), nullptr, TEXT("3"), 200, 220);

        // Read HardFamAlcoholMaxMultiplier from DT_DGR_MainGameRule
        UK2Node_GetDataTableRow* GetRule = DGRBP::AddGetDataTableRow(G, MainRuleDT, 240, 0);
        GetRule->GetRowNamePin()->DefaultValue = TEXT("Default");
        DGRBP::Exec(Entry, GetRule);
        UK2Node_BreakStruct* BrkRule = DGRBP::AddBreakStruct(G, MainRuleDT->RowStruct, 460, 140);
        DGRBP::Connect(GetRule->GetResultPin(), BrkRule->FindPin(MainRuleDT->RowStruct->GetFName()));
        UEdGraphPin* PHardMult = DGRBP::FindStructPin(BrkRule, TEXT("HardFamAlcoholMaxMultiplier"));
        if (!PHardMult) { OutErr = TEXT("Missing HardFamAlcoholMaxMultiplier on ST_DGR_MainGameRule"); return nullptr; }
        UK2Node_VariableSet* SetHM = DGRBP::AddLocalVarSet(G, G, TEXT("L_HardMult"), 680, 0);
        DGRBP::Connect(PHardMult, SetHM->FindPin(TEXT("L_HardMult")));
        DGRBP::Exec(GetRule, SetHM, GetRule->GetThenPin()->PinName);

        // Branch: ClampedLvl >= 5 ? formula : lookup DT_DGR_GameLevels DA_GameLevel_0{Level}
        UEdGraphPin* GeL5 = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), ClampedLvl, nullptr, TEXT("5"), 740, 180);
        UK2Node_IfThenElse* BrL5 = DGRBP::AddBranch(G, 920, 0);
        DGRBP::Exec(SetHM, BrL5);
        DGRBP::ExecRowNotFoundWithLog(G, GetRule, BrL5, 680, 260);
        DGRBP::Connect(GeL5, BrL5->GetConditionPin());

        // True (L5+): 186 + 30*(L-5) + 6*(r-1)
        UEdGraphPin* RndMinus1 = MakeIntBinOp(G, TEXT("Subtract_IntInt"), ClampedRnd, nullptr, TEXT("1"), 960, -240);
        UEdGraphPin* Step6 = MakeIntBinOp(G, TEXT("Multiply_IntInt"), RndMinus1, nullptr, TEXT("6"), 1140, -240);
        UEdGraphPin* LMinus5 = MakeIntBinOp(G, TEXT("Subtract_IntInt"), ClampedLvl, nullptr, TEXT("5"), 960, -140);
        UEdGraphPin* LStep30 = MakeIntBinOp(G, TEXT("Multiply_IntInt"), LMinus5, nullptr, TEXT("30"), 1140, -140);
        UEdGraphPin* L5Base = MakeIntBinOp(G, TEXT("Add_IntInt"), LStep30, nullptr, TEXT("186"), 1320, -140);
        UEdGraphPin* L5Val = MakeIntBinOp(G, TEXT("Add_IntInt"), L5Base, Step6, nullptr, 1500, -180);
        UK2Node_VariableSet* SetL5 = DGRBP::AddLocalVarSet(G, G, TEXT("L_BaseMax"), 1720, -120);
        DGRBP::Connect(L5Val, SetL5->FindPin(TEXT("L_BaseMax")));
        DGRBP::Exec(BrL5, SetL5, UEdGraphSchema_K2::PN_Then);

        // False (L1..L4): RowName = "DA_GameLevel_0" + IntToString(ClampedLvl)
        UK2Node_CallFunction* LvlStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 960, 260);
        DGRBP::Connect(ClampedLvl, LvlStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1140, 260);
        RowStr->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_GameLevel_0");
        DGRBP::Connect(LvlStr->GetReturnValuePin(), RowStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 1320, 260);
        DGRBP::Connect(RowStr->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetLvl = DGRBP::AddGetDataTableRow(G, GameLevelsDT, 1180, 120);
        DGRBP::Connect(RowNm->GetReturnValuePin(), GetLvl->GetRowNamePin());
        DGRBP::Exec(BrL5, GetLvl, UEdGraphSchema_K2::PN_Else);

        UK2Node_BreakStruct* BrkLvl = DGRBP::AddBreakStruct(G, GameLevelsDT->RowStruct, 1460, 260);
        DGRBP::Connect(GetLvl->GetResultPin(), BrkLvl->FindPin(GameLevelsDT->RowStruct->GetFName()));
        UEdGraphPin* PRounds = DGRBP::FindStructPin(BrkLvl, TEXT("RoundsJSON"));
        if (!PRounds) { OutErr = TEXT("Missing RoundsJSON on ST_DGR_GameLevels"); return nullptr; }

        // ParseIntoArray(RoundsJSON, "\"FamAlcoholMax\": ", false) -> element[ClampedRnd] -> Split(",") -> Conv_StringToInt
        UK2Node_CallFunction* ParseR = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 1720, 260);
        DGRBP::Connect(PRounds, ParseR->FindPin(TEXT("SourceString")));
        ParseR->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"FamAlcoholMax\": ");
        ParseR->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_CallArrayFunction* GetElem = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1980, 260);
        DGRBP::Connect(ParseR->GetReturnValuePin(), GetElem->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(ClampedRnd, GetElem->FindPin(TEXT("Index")));

        UK2Node_CallFunction* SplitComma = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 2200, 260);
        DGRBP::Connect(GetElem->FindPin(TEXT("Item")), SplitComma->FindPin(TEXT("SourceString")));
        SplitComma->FindPin(TEXT("InStr"))->DefaultValue = TEXT(",");

        UK2Node_CallFunction* ToInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 2440, 260);
        DGRBP::Connect(SplitComma->FindPin(TEXT("LeftS")), ToInt->FindPin(TEXT("InString")));

        UK2Node_VariableSet* SetL14 = DGRBP::AddLocalVarSet(G, G, TEXT("L_BaseMax"), 2640, 120);
        DGRBP::Connect(ToInt->GetReturnValuePin(), SetL14->FindPin(TEXT("L_BaseMax")));
        DGRBP::Exec(GetLvl, SetL14, GetLvl->GetThenPin()->PinName);

        // Finalize: apply HardFamAlcoholMaxMultiplier if bHardMode
        UEdGraphPin* GotBase = DGRBP::AddLocalVarGet(G, G, TEXT("L_BaseMax"), 2880, 140)->FindPin(TEXT("L_BaseMax"));
        UEdGraphPin* GotHM = DGRBP::AddLocalVarGet(G, G, TEXT("L_HardMult"), 2880, 220)->FindPin(TEXT("L_HardMult"));
        UEdGraphPin* BaseF = IntToFloat(G, GotBase, 3060, 140);
        UEdGraphPin* HardF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BaseF, GotHM, nullptr, 3240, 160);
        UK2Node_CallFunction* HardRound = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), 3420, 160);
        DGRBP::Connect(HardF, HardRound->FindPin(TEXT("A")));
        UEdGraphPin* FinalMax = MakeSelectInt(G, InHard, HardRound->GetReturnValuePin(), nullptr, GotBase, nullptr, 3600, 120);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3820, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalMax, OutPin);
        DGRBP::Exec(SetL5, Res);
        DGRBP::Exec(SetL14, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetLvl, Res, 1500, 360);
    }

    // -----------------------------------------------------------------------
    // 2. GetRerollCostBase(Level: int, Round: int) -> ReturnValue: int
    //    Reads live DT_DGR_GameLevels (L1..L5 R1..R10 -> RerollCostBase; L5 R11+ & L6+ -> DA_GameLevel_05 RerollCostBaseOverride = 60)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetRerollCostBase"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRnd = Entry->CreateUserDefinedPin(TEXT("Round"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        InRnd->DefaultValue = TEXT("1");

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        UEdGraphPin* Clamped = MakeClampInt(G, InLvl, nullptr, TEXT("1"), nullptr, TEXT("5"), 200, 120);

        UK2Node_CallFunction* LvlStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 380, 120);
        DGRBP::Connect(Clamped, LvlStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 560, 120);
        RowStr->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_GameLevel_0");
        DGRBP::Connect(LvlStr->GetReturnValuePin(), RowStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 740, 120);
        DGRBP::Connect(RowStr->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetLvl = DGRBP::AddGetDataTableRow(G, GameLevelsDT, 360, 0);
        DGRBP::Connect(RowNm->GetReturnValuePin(), GetLvl->GetRowNamePin());
        DGRBP::Exec(Entry, GetLvl);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, GameLevelsDT->RowStruct, 680, 220);
        DGRBP::Connect(GetLvl->GetResultPin(), Brk->FindPin(GameLevelsDT->RowStruct->GetFName()));
        UEdGraphPin* PBase = DGRBP::FindStructPin(Brk, TEXT("RerollCostBase"));
        UEdGraphPin* PRounds = DGRBP::FindStructPin(Brk, TEXT("RoundsJSON"));
        if (!PBase || !PRounds) { OutErr = TEXT("Missing RerollCostBase/RoundsJSON on ST_DGR_GameLevels"); return nullptr; }

        // Set base cost first, then guard L6+ override with explicit Branches so Array_Get(11) never executes on L1..L4
        UK2Node_VariableSet* SetBase = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cost"), 920, 0);
        DGRBP::Connect(PBase, SetBase->FindPin(TEXT("L_Cost")));
        DGRBP::Exec(GetLvl, SetBase, GetLvl->GetThenPin()->PinName);

        UEdGraphPin* IsL5R11 = MakeIntBinOp(G, TEXT("BooleanAND"),
            MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), InLvl, nullptr, TEXT("5"), 820, 140),
            MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), InRnd, nullptr, TEXT("11"), 820, 200),
            nullptr, 920, 170);
        UEdGraphPin* IsL6Plus = MakeIntBinOp(G, TEXT("BooleanOR"),
            MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), InLvl, nullptr, TEXT("6"), 820, 260),
            IsL5R11, nullptr, 1020, 200);
        UK2Node_IfThenElse* BrL6 = DGRBP::AddBranch(G, 1140, 0);
        DGRBP::Exec(SetBase, BrL6);
        DGRBP::Connect(IsL6Plus, BrL6->GetConditionPin());

        UK2Node_CallFunction* ParseOv = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), 1360, 240);
        DGRBP::Connect(PRounds, ParseOv->FindPin(TEXT("SourceString")));
        ParseOv->FindPin(TEXT("Delimiter"))->DefaultValue = TEXT("\"RerollCostBaseOverride\": ");
        ParseOv->FindPin(TEXT("CullEmptyStrings"))->DefaultValue = TEXT("false");

        UK2Node_CallArrayFunction* OvLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1580, 240);
        DGRBP::Connect(ParseOv->GetReturnValuePin(), OvLen->FindPin(TEXT("TargetArray")));
        UEdGraphPin* HasIdx11 = MakeIntBinOp(G, TEXT("Greater_IntInt"), OvLen->GetReturnValuePin(), nullptr, TEXT("11"), 1760, 240);
        UK2Node_IfThenElse* BrHas11 = DGRBP::AddBranch(G, 1560, 0);
        DGRBP::Exec(BrL6, BrHas11, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(HasIdx11, BrHas11->GetConditionPin());

        UK2Node_CallArrayFunction* GetOv11 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1920, 240);
        DGRBP::Connect(ParseOv->GetReturnValuePin(), GetOv11->FindPin(TEXT("TargetArray")));
        GetOv11->FindPin(TEXT("Index"))->DefaultValue = TEXT("11");

        UK2Node_CallFunction* SplitOv = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Split"), 2120, 240);
        DGRBP::Connect(GetOv11->FindPin(TEXT("Item")), SplitOv->FindPin(TEXT("SourceString")));
        SplitOv->FindPin(TEXT("InStr"))->DefaultValue = TEXT("}");

        UK2Node_CallFunction* OvInt = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), 2320, 240);
        DGRBP::Connect(SplitOv->FindPin(TEXT("LeftS")), OvInt->FindPin(TEXT("InString")));
        UEdGraphPin* OvGt0 = MakeIntBinOp(G, TEXT("Greater_IntInt"), OvInt->GetReturnValuePin(), nullptr, TEXT("0"), 2500, 240);
        UK2Node_IfThenElse* BrGt0 = DGRBP::AddBranch(G, 2040, 0);
        DGRBP::Exec(BrHas11, BrGt0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(OvGt0, BrGt0->GetConditionPin());

        UK2Node_VariableSet* SetOv = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cost"), 2380, 0);
        DGRBP::Connect(OvInt->GetReturnValuePin(), SetOv->FindPin(TEXT("L_Cost")));
        DGRBP::Exec(BrGt0, SetOv, UEdGraphSchema_K2::PN_Then);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2760, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cost"), 2560, 140)->FindPin(TEXT("L_Cost")), OutPin);
        DGRBP::Exec(SetOv, Res);
        DGRBP::Exec(BrGt0, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrHas11, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrL6, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::ExecRowNotFoundWithLog(G, GetLvl, Res, 920, 320);
    }

    // -----------------------------------------------------------------------
    // 3. GetRerollCost(TurnRerolls, FreeChangeCountPerTurn, RerollCostBase, CostCoinMultiplier) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetRerollCost"), Entry);
        UEdGraphPin* InRolls = Entry->CreateUserDefinedPin(TEXT("TurnRerolls"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFree = Entry->CreateUserDefinedPin(TEXT("FreeChangeCountPerTurn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBase = Entry->CreateUserDefinedPin(TEXT("RerollCostBase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMult = Entry->CreateUserDefinedPin(TEXT("CostCoinMultiplier"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* SafeFree = MakeIntBinOp(G, TEXT("Max"), InFree, nullptr, TEXT("0"), 220, 120);
        UEdGraphPin* Diff = MakeIntBinOp(G, TEXT("Subtract_IntInt"), InRolls, SafeFree, nullptr, 400, 100);
        UEdGraphPin* Paid = MakeIntBinOp(G, TEXT("Max"), Diff, nullptr, TEXT("0"), 580, 100);
        UEdGraphPin* SafeBase = MakeIntBinOp(G, TEXT("Max"), InBase, nullptr, TEXT("0"), 580, 200);
        UEdGraphPin* RawInt = MakeIntBinOp(G, TEXT("Multiply_IntInt"), Paid, SafeBase, nullptr, 760, 140);
        UEdGraphPin* RawF = IntToFloat(G, RawInt, 940, 140);
        UEdGraphPin* SafeMult = NormalizePositiveMult(G, InMult, 940, 240);
        UEdGraphPin* ScaledF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), RawF, SafeMult, nullptr, 1300, 140);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 1480, 140);
        DGRBP::Connect(ScaledF, Flr->FindPin(TEXT("A")));
        UEdGraphPin* FinalCost = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 1660, 140);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1700, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalCost, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 4. ApplyCoinGainedMultiplier(BaseCoins, Mult1, Mult2) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyCoinGainedMultiplier"), Entry);
        UEdGraphPin* InBase = Entry->CreateUserDefinedPin(TEXT("BaseCoins"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InM1 = Entry->CreateUserDefinedPin(TEXT("Mult1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InM2 = Entry->CreateUserDefinedPin(TEXT("Mult2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* Gt0 = MakeIntBinOp(G, TEXT("Greater_IntInt"), InBase, nullptr, TEXT("0"), 220, 80);
        UEdGraphPin* BaseF = IntToFloat(G, InBase, 220, 180);
        UEdGraphPin* SM1 = NormalizePositiveMult(G, InM1, 220, 280);
        UEdGraphPin* SM2 = NormalizePositiveMult(G, InM2, 220, 380);
        UEdGraphPin* M12 = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), SM1, SM2, nullptr, 600, 320);
        UEdGraphPin* Prod = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BaseF, M12, nullptr, 780, 200);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 960, 200);
        DGRBP::Connect(Prod, Flr->FindPin(TEXT("A")));
        UEdGraphPin* Safe = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 1140, 200);
        UEdGraphPin* FinalVal = MakeSelectInt(G, Gt0, Safe, nullptr, nullptr, TEXT("0"), 1320, 140);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1200, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 5. CalcDrinkDeckBonus(Alc0, Alc1, Alc2, SpecialCount, CoinMult1, CoinMult2) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcDrinkDeckBonus"), Entry);
        UEdGraphPin* A0 = Entry->CreateUserDefinedPin(TEXT("Alc0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* A1 = Entry->CreateUserDefinedPin(TEXT("Alc1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* A2 = Entry->CreateUserDefinedPin(TEXT("Alc2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* Spec = Entry->CreateUserDefinedPin(TEXT("SpecialCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* M1 = Entry->CreateUserDefinedPin(TEXT("CoinMult1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* M2 = Entry->CreateUserDefinedPin(TEXT("CoinMult2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* Sum01 = MakeIntBinOp(G, TEXT("Add_IntInt"), A0, A1, nullptr, 220, 80);
        UEdGraphPin* SumAll = MakeIntBinOp(G, TEXT("Add_IntInt"), Sum01, A2, nullptr, 400, 80);
        UEdGraphPin* SafeSpec = MakeIntBinOp(G, TEXT("Max"), Spec, nullptr, TEXT("0"), 220, 180);
        UEdGraphPin* SpecBonus = MakeIntBinOp(G, TEXT("Multiply_IntInt"), SafeSpec, nullptr, TEXT("5"), 400, 180);
        UEdGraphPin* Base = MakeIntBinOp(G, TEXT("Add_IntInt"), SumAll, SpecBonus, nullptr, 580, 120);

        UEdGraphPin* Eq01 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), A0, A1, nullptr, 220, 300);
        UEdGraphPin* Eq12 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), A1, A2, nullptr, 220, 380);
        UEdGraphPin* Eq02 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), A0, A2, nullptr, 220, 460);

        UEdGraphPin* Same3 = MakeIntBinOp(G, TEXT("BooleanAND"), Eq01, Eq12, nullptr, 440, 300);
        UEdGraphPin* Or01_12 = MakeIntBinOp(G, TEXT("BooleanOR"), Eq01, Eq12, nullptr, 440, 400);
        UEdGraphPin* Same2 = MakeIntBinOp(G, TEXT("BooleanOR"), Or01_12, Eq02, nullptr, 620, 420);

        // Same == 2 -> trunc toward zero (FTrunc(Base * 1.5))
        UEdGraphPin* BaseF = IntToFloat(G, Base, 760, 180);
        UEdGraphPin* Base15F = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BaseF, nullptr, TEXT("1.5"), 940, 180);
        UK2Node_CallFunction* Trunc15 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FTrunc"), 1120, 180);
        DGRBP::Connect(Base15F, Trunc15->FindPin(TEXT("A")));

        // Same == 3 -> Base * 2
        UEdGraphPin* Base2 = MakeIntBinOp(G, TEXT("Multiply_IntInt"), Base, nullptr, TEXT("2"), 940, 80);

        UEdGraphPin* After2 = MakeSelectInt(G, Same2, Trunc15->GetReturnValuePin(), nullptr, Base, nullptr, 1320, 220);
        UEdGraphPin* After3 = MakeSelectInt(G, Same3, Base2, nullptr, After2, nullptr, 1500, 160);
        UEdGraphPin* ClampedBase = MakeIntBinOp(G, TEXT("Max"), After3, nullptr, TEXT("0"), 1680, 160);

        // ApplyCoinGainedMultiplier inline: floor(ClampedBase * SafeM1 * SafeM2)
        UEdGraphPin* CBFloat = IntToFloat(G, ClampedBase, 1860, 160);
        UEdGraphPin* SM1 = NormalizePositiveMult(G, M1, 1860, 260);
        UEdGraphPin* SM2 = NormalizePositiveMult(G, M2, 1860, 360);
        UEdGraphPin* M12 = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), SM1, SM2, nullptr, 2240, 300);
        UEdGraphPin* FinalF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), CBFloat, M12, nullptr, 2420, 200);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 2600, 200);
        DGRBP::Connect(FinalF, Flr->FindPin(TEXT("A")));
        UEdGraphPin* FinalVal = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 2780, 200);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2620, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 6. CalcVictoryCoinReward(PlayerCurrentAlcohol, FamCurrentAlcohol, FamAlcoholMax,
    //                          bPlayerIsBust, CoinMult1, CoinMult2)
    //    -> (Reward: int, OverkillExcess: int, bIsFamOverkill: bool)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcVictoryCoinReward"), Entry);
        UEdGraphPin* PAlc = Entry->CreateUserDefinedPin(TEXT("PlayerCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* FAlc = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* FMax = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* PBust = Entry->CreateUserDefinedPin(TEXT("bPlayerIsBust"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* M1 = Entry->CreateUserDefinedPin(TEXT("CoinMult1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* M2 = Entry->CreateUserDefinedPin(TEXT("CoinMult2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* RawEx = MakeIntBinOp(G, TEXT("Subtract_IntInt"), FAlc, FMax, nullptr, 240, 120);
        UEdGraphPin* Excess = MakeIntBinOp(G, TEXT("Max"), RawEx, nullptr, TEXT("0"), 420, 120);
        UEdGraphPin* Ge10 = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), Excess, nullptr, TEXT("10"), 600, 120);
        UK2Node_CallFunction* NotBust = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 600, 220);
        DGRBP::Connect(PBust, NotBust->FindPin(TEXT("A")));
        UEdGraphPin* IsOK = MakeIntBinOp(G, TEXT("BooleanAND"), Ge10, NotBust->GetReturnValuePin(), nullptr, 780, 160);

        UEdGraphPin* SumPF = MakeIntBinOp(G, TEXT("Add_IntInt"), PAlc, FAlc, nullptr, 240, 320);
        UEdGraphPin* Base2 = MakeIntBinOp(G, TEXT("Multiply_IntInt"), SumPF, nullptr, TEXT("2"), 420, 320);
        UEdGraphPin* OKBonusRaw = MakeIntBinOp(G, TEXT("Multiply_IntInt"), Excess, nullptr, TEXT("5"), 600, 320);
        UEdGraphPin* OKBonus = MakeSelectInt(G, IsOK, OKBonusRaw, nullptr, nullptr, TEXT("0"), 960, 280);
        UEdGraphPin* BaseSum = MakeIntBinOp(G, TEXT("Add_IntInt"), Base2, OKBonus, nullptr, 1140, 280);
        UEdGraphPin* SafeBase = MakeIntBinOp(G, TEXT("Max"), BaseSum, nullptr, TEXT("0"), 1320, 280);

        UEdGraphPin* BaseF = IntToFloat(G, SafeBase, 1500, 280);
        UEdGraphPin* SM1 = NormalizePositiveMult(G, M1, 1500, 380);
        UEdGraphPin* SM2 = NormalizePositiveMult(G, M2, 1500, 480);
        UEdGraphPin* M12 = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), SM1, SM2, nullptr, 1880, 420);
        UEdGraphPin* Prod = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BaseF, M12, nullptr, 2060, 320);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 2240, 320);
        DGRBP::Connect(Prod, Flr->FindPin(TEXT("A")));
        UEdGraphPin* Reward = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 2420, 320);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2260, 0);
        UEdGraphPin* OutRew = Res->CreateUserDefinedPin(TEXT("Reward"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutEx = Res->CreateUserDefinedPin(TEXT("OverkillExcess"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutOK = Res->CreateUserDefinedPin(TEXT("bIsFamOverkill"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(Reward, OutRew);
        DGRBP::Connect(Excess, OutEx);
        DGRBP::Connect(IsOK, OutOK);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 7. GetFamRuleChangeCost(BaseChangeCost, CostCoinMultiplier) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFamRuleChangeCost"), Entry);
        UEdGraphPin* InBase = Entry->CreateUserDefinedPin(TEXT("BaseChangeCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMult = Entry->CreateUserDefinedPin(TEXT("CostCoinMultiplier"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* Safe = MakeIntBinOp(G, TEXT("Max"), InBase, nullptr, TEXT("0"), 220, 100);
        UEdGraphPin* BF = IntToFloat(G, Safe, 400, 100);
        UEdGraphPin* SafeMult = NormalizePositiveMult(G, InMult, 400, 220);
        UEdGraphPin* Prod = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BF, SafeMult, nullptr, 760, 100);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 940, 100);
        DGRBP::Connect(Prod, Flr->FindPin(TEXT("A")));
        UEdGraphPin* OutVal = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 1120, 100);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1140, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(OutVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 8. GetRandomPairBaseChangeCost(CostA, CostB) -> int (70% of sum)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetRandomPairBaseChangeCost"), Entry);
        UEdGraphPin* InA = Entry->CreateUserDefinedPin(TEXT("CostA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InB = Entry->CreateUserDefinedPin(TEXT("CostB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* SA = MakeIntBinOp(G, TEXT("Max"), InA, nullptr, TEXT("0"), 220, 80);
        UEdGraphPin* SB = MakeIntBinOp(G, TEXT("Max"), InB, nullptr, TEXT("0"), 220, 180);
        UEdGraphPin* Sum = MakeIntBinOp(G, TEXT("Add_IntInt"), SA, SB, nullptr, 400, 120);
        UEdGraphPin* SumF = IntToFloat(G, Sum, 580, 120);
        UEdGraphPin* P70 = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), SumF, nullptr, TEXT("0.7"), 760, 120);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 940, 120);
        DGRBP::Connect(P70, Flr->FindPin(TEXT("A")));
        UEdGraphPin* OutVal = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 1120, 120);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1320, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(OutVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 9. GetTrickUseCoinCost(bTaxActive, CostCoinMultiplier) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetTrickUseCoinCost"), Entry);
        UEdGraphPin* InTax = Entry->CreateUserDefinedPin(TEXT("bTaxActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InMult = Entry->CreateUserDefinedPin(TEXT("CostCoinMultiplier"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UEdGraphPin* SafeMult = NormalizePositiveMult(G, InMult, 200, 140);
        UEdGraphPin* RawF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), SafeMult, nullptr, TEXT("100.0"), 560, 140);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 740, 140);
        DGRBP::Connect(RawF, Flr->FindPin(TEXT("A")));
        UEdGraphPin* Safe = MakeIntBinOp(G, TEXT("Max"), Flr->GetReturnValuePin(), nullptr, TEXT("0"), 920, 140);
        UEdGraphPin* OutVal = MakeSelectInt(G, InTax, Safe, nullptr, nullptr, TEXT("0"), 1100, 100);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 980, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(OutVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 10. CalcBaseDrinkRate(UnlockedSpecialCount, bIgnoreBaseDrinkMinRate) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcBaseDrinkRate"), Entry);
        UEdGraphPin* InSpec = Entry->CreateUserDefinedPin(TEXT("UnlockedSpecialCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InIgn = Entry->CreateUserDefinedPin(TEXT("bIgnoreBaseDrinkMinRate"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UEdGraphPin* SafeSpec = MakeIntBinOp(G, TEXT("Max"), InSpec, nullptr, TEXT("0"), 220, 100);
        UEdGraphPin* Sub = MakeIntBinOp(G, TEXT("Multiply_IntInt"), SafeSpec, nullptr, TEXT("10"), 400, 100);
        UK2Node_CallFunction* RawRate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 580, 100);
        RawRate->FindPin(TEXT("A"))->DefaultValue = TEXT("100");
        DGRBP::Connect(Sub, RawRate->FindPin(TEXT("B")));
        UEdGraphPin* MinRate = MakeSelectInt(G, InIgn, nullptr, TEXT("0"), nullptr, TEXT("60"), 580, 220);
        UEdGraphPin* Clamped = MakeClampInt(G, RawRate->GetReturnValuePin(), MinRate, nullptr, nullptr, TEXT("100"), 800, 140);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1020, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(Clamped, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 11. CalcHandCountDrawWeight(BaseWeight, HandCountDrawDecay, CopiesInHand) -> float
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcHandCountDrawWeight"), Entry);
        UEdGraphPin* InBase = Entry->CreateUserDefinedPin(TEXT("BaseWeight"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InDecay = Entry->CreateUserDefinedPin(TEXT("HandCountDrawDecay"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InCopies = Entry->CreateUserDefinedPin(TEXT("CopiesInHand"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* ClampDec = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 240, 120);
        DGRBP::Connect(InDecay, ClampDec->FindPin(TEXT("Value")));
        ClampDec->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.01");
        ClampDec->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UEdGraphPin* SafeC = MakeIntBinOp(G, TEXT("Max"), InCopies, nullptr, TEXT("0"), 240, 240);
        UEdGraphPin* ExpF = IntToFloat(G, SafeC, 420, 240);
        UK2Node_CallFunction* Pow = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), 600, 160);
        DGRBP::Connect(ClampDec->GetReturnValuePin(), Pow->FindPin(TEXT("Base")));
        DGRBP::Connect(ExpF, Pow->FindPin(TEXT("Exp")));
        UEdGraphPin* OutW = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), InBase, Pow->GetReturnValuePin(), nullptr, 820, 120);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1040, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(OutW, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 12. CalcEffectiveRequiredAlcohol(BaseReq, Mult, bOffsetFromAlcoholMax,
    //                                  PlayerAlcoholMax, bBrainFogActive, SoulOffset) -> int
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcEffectiveRequiredAlcohol"), Entry);
        UEdGraphPin* InReq = Entry->CreateUserDefinedPin(TEXT("BaseReq"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMult = Entry->CreateUserDefinedPin(TEXT("Mult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InOff = Entry->CreateUserDefinedPin(TEXT("bOffsetFromAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InPMax = Entry->CreateUserDefinedPin(TEXT("PlayerAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFog = Entry->CreateUserDefinedPin(TEXT("bBrainFogActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InSoul = Entry->CreateUserDefinedPin(TEXT("SoulOffset"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* OffSum = MakeIntBinOp(G, TEXT("Add_IntInt"), InPMax, InReq, nullptr, 240, 120);
        UEdGraphPin* RawBase = MakeSelectInt(G, InOff, OffSum, nullptr, InReq, nullptr, 440, 120);
        UEdGraphPin* SafeBase = MakeIntBinOp(G, TEXT("Max"), RawBase, nullptr, TEXT("0"), 620, 120);
        UEdGraphPin* BaseF = IntToFloat(G, SafeBase, 800, 120);
        UEdGraphPin* ScaledF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), BaseF, InMult, nullptr, 980, 120);
        UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), 1160, 120);
        DGRBP::Connect(ScaledF, Rnd->FindPin(TEXT("A")));

        UEdGraphPin* FogAdd = MakeSelectInt(G, InFog, nullptr, TEXT("20"), nullptr, TEXT("0"), 1160, 240);
        UEdGraphPin* WithFog = MakeIntBinOp(G, TEXT("Add_IntInt"), Rnd->GetReturnValuePin(), FogAdd, nullptr, 1360, 160);
        UEdGraphPin* WithSoul = MakeIntBinOp(G, TEXT("Add_IntInt"), WithFog, InSoul, nullptr, 1540, 160);
        UEdGraphPin* FinalReq = MakeIntBinOp(G, TEXT("Max"), WithSoul, nullptr, TEXT("0"), 1720, 160);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1940, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalReq, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 13. CalcGlassAlcoholDelta(BaseAlcohol, GlassMult, bIgnorePerGlassEffects,
    //                           DemonLiverOffset, HeavyIntoxOffset) -> int
    //     Stage 1: Clamp(FTrunc(BaseAlcohol * GlassMult), -99, 99)
    //     Stage 2:
    //       !bIgnorePerGlassEffects: apply DemonLiverOffset (<=0), HeavyIntoxOffset (>=0), clamp [-99,99], then >= 0
    //       bIgnorePerGlassEffects (Water): ignore DemonLiverOffset, apply HeavyIntoxOffset (>=0), clamp [-99,99] (NO >=0 clamp)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcGlassAlcoholDelta"), Entry);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("BaseAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMult = Entry->CreateUserDefinedPin(TEXT("GlassMult"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InIgn = Entry->CreateUserDefinedPin(TEXT("bIgnorePerGlassEffects"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InDL = Entry->CreateUserDefinedPin(TEXT("DemonLiverOffset"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHI = Entry->CreateUserDefinedPin(TEXT("HeavyIntoxOffset"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* AlcF = IntToFloat(G, InAlc, 220, 100);
        UEdGraphPin* MultF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), AlcF, InMult, nullptr, 400, 100);
        UK2Node_CallFunction* Tr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FTrunc"), 580, 100);
        DGRBP::Connect(MultF, Tr->FindPin(TEXT("A")));
        UEdGraphPin* S1 = MakeClampInt(G, Tr->GetReturnValuePin(), nullptr, TEXT("-99"), nullptr, TEXT("99"), 760, 100);

        UEdGraphPin* SafeDL = MakeIntBinOp(G, TEXT("Min"), InDL, nullptr, TEXT("0"), 760, 240);
        UEdGraphPin* SafeHI = MakeIntBinOp(G, TEXT("Max"), InHI, nullptr, TEXT("0"), 760, 340);

        // Normal path
        UEdGraphPin* Norm1 = MakeClampInt(G, MakeIntBinOp(G, TEXT("Add_IntInt"), S1, SafeDL, nullptr, 980, 100),
                                          nullptr, TEXT("-99"), nullptr, TEXT("99"), 1160, 100);
        UEdGraphPin* Norm2 = MakeClampInt(G, MakeIntBinOp(G, TEXT("Add_IntInt"), Norm1, SafeHI, nullptr, 1340, 100),
                                          nullptr, TEXT("-99"), nullptr, TEXT("99"), 1520, 100);
        UEdGraphPin* NormFinal = MakeIntBinOp(G, TEXT("Max"), Norm2, nullptr, TEXT("0"), 1700, 100);

        // Water path (bIgnorePerGlassEffects == true)
        UEdGraphPin* WaterFinal = MakeClampInt(G, MakeIntBinOp(G, TEXT("Add_IntInt"), S1, SafeHI, nullptr, 980, 320),
                                               nullptr, TEXT("-99"), nullptr, TEXT("99"), 1160, 320);

        UEdGraphPin* FinalVal = MakeSelectInt(G, InIgn, WaterFinal, nullptr, NormFinal, nullptr, 1900, 200);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2120, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalVal, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 14. CalcTurnAlcoholDeltas(PlayerRawTotal, FamRawTotal, FamCurrentAlcohol,
    //                           bTwoHandsHalfProc, bPukeyKissActive, bDemonDecreeActive)
    //     -> (OutPlayerDelta: int, OutFamDelta: int)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcTurnAlcoholDeltas"), Entry);
        UEdGraphPin* InPRaw = Entry->CreateUserDefinedPin(TEXT("PlayerRawTotal"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFRaw = Entry->CreateUserDefinedPin(TEXT("FamRawTotal"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFCur = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InTwoH = Entry->CreateUserDefinedPin(TEXT("bTwoHandsHalfProc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InKiss = Entry->CreateUserDefinedPin(TEXT("bPukeyKissActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InDecree = Entry->CreateUserDefinedPin(TEXT("bDemonDecreeActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        // Two Hands x0.5 (trunc toward zero)
        UEdGraphPin* PRawF = IntToFloat(G, InPRaw, 220, 100);
        UEdGraphPin* PHalfF = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), PRawF, nullptr, TEXT("0.5"), 400, 100);
        UK2Node_CallFunction* PHalfTr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FTrunc"), 580, 100);
        DGRBP::Connect(PHalfF, PHalfTr->FindPin(TEXT("A")));
        UEdGraphPin* PAfterTwoH = MakeSelectInt(G, InTwoH, PHalfTr->GetReturnValuePin(), nullptr, InPRaw, nullptr, 760, 100);

        // Pukey Kiss: transfer max(0, P) to Fam, player gets 0
        UEdGraphPin* PPos = MakeIntBinOp(G, TEXT("Max"), PAfterTwoH, nullptr, TEXT("0"), 940, 180);
        UEdGraphPin* KissTransfer = MakeSelectInt(G, InKiss, PPos, nullptr, nullptr, TEXT("0"), 1120, 180);
        UEdGraphPin* OutP = MakeSelectInt(G, InKiss, nullptr, TEXT("0"), PAfterTwoH, nullptr, 1120, 60);

        // Demon's Decree (InvertAlcohol): applies strictly to Fam's own drink result (InFRaw),
        // before Pukey Kiss PostApply transfer:
        // if InFRaw > 0 -> -min(InFRaw, max(0, FamCur)); else Clamp(-InFRaw, -99, 99)
        UEdGraphPin* FGt0 = MakeIntBinOp(G, TEXT("Greater_IntInt"), InFRaw, nullptr, TEXT("0"), 1320, 180);
        UEdGraphPin* SafeFCur = MakeIntBinOp(G, TEXT("Max"), InFCur, nullptr, TEXT("0"), 1320, 280);
        UEdGraphPin* MinFC = MakeIntBinOp(G, TEXT("Min"), InFRaw, SafeFCur, nullptr, 1500, 260);
        UEdGraphPin* NegMinFC = MakeIntBinOp(G, TEXT("Multiply_IntInt"), MinFC, nullptr, TEXT("-1"), 1680, 260);

        UEdGraphPin* NegF = MakeIntBinOp(G, TEXT("Multiply_IntInt"), InFRaw, nullptr, TEXT("-1"), 1500, 380);
        UEdGraphPin* ClampedNegF = MakeClampInt(G, NegF, nullptr, TEXT("-99"), nullptr, TEXT("99"), 1680, 380);

        UEdGraphPin* FInverted = MakeSelectInt(G, FGt0, NegMinFC, nullptr, ClampedNegF, nullptr, 1880, 300);
        UEdGraphPin* FamOwnDelta = MakeSelectInt(G, InDecree, FInverted, nullptr, InFRaw, nullptr, 2080, 260);
        UEdGraphPin* OutF = MakeIntBinOp(G, TEXT("Add_IntInt"), FamOwnDelta, KissTransfer, nullptr, 2280, 260);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2480, 0);
        UEdGraphPin* ResP = Res->CreateUserDefinedPin(TEXT("OutPlayerDelta"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* ResF = Res->CreateUserDefinedPin(TEXT("OutFamDelta"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(OutP, ResP);
        DGRBP::Connect(OutF, ResF);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 15. ApplyAlcoholDelta(CurrentAlcohol, Delta) -> int (Stage 4: max(0, Current + Delta))
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyAlcoholDelta"), Entry);
        UEdGraphPin* InCur = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InDelta = Entry->CreateUserDefinedPin(TEXT("Delta"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* Sum = MakeIntBinOp(G, TEXT("Add_IntInt"), InCur, InDelta, nullptr, 240, 100);
        UEdGraphPin* Clamped = MakeIntBinOp(G, TEXT("Max"), Sum, nullptr, TEXT("0"), 420, 100);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 640, 0);
        UEdGraphPin* OutPin = Res->CreateUserDefinedPin(TEXT("ReturnValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(Clamped, OutPin);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 16. AddFamRuleGauge(CurrentGauge, CurrentOverflow, Amount) -> (NewGauge, NewOverflow, bTriggered)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AddFamRuleGauge"), Entry);
        UEdGraphPin* InG = Entry->CreateUserDefinedPin(TEXT("CurrentGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InO = Entry->CreateUserDefinedPin(TEXT("CurrentOverflow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InA = Entry->CreateUserDefinedPin(TEXT("Amount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* SG = MakeIntBinOp(G, TEXT("Max"), InG, nullptr, TEXT("0"), 220, 80);
        UEdGraphPin* SO = MakeIntBinOp(G, TEXT("Max"), InO, nullptr, TEXT("0"), 220, 160);
        UEdGraphPin* SA = MakeIntBinOp(G, TEXT("Max"), InA, nullptr, TEXT("0"), 220, 240);
        UEdGraphPin* SumGO = MakeIntBinOp(G, TEXT("Add_IntInt"), SG, SO, nullptr, 400, 120);
        UEdGraphPin* Total = MakeIntBinOp(G, TEXT("Add_IntInt"), SumGO, SA, nullptr, 580, 160);

        UEdGraphPin* NewG = MakeIntBinOp(G, TEXT("Min"), Total, nullptr, TEXT("3"), 780, 100);
        UEdGraphPin* Sub3 = MakeIntBinOp(G, TEXT("Subtract_IntInt"), Total, nullptr, TEXT("3"), 780, 200);
        UEdGraphPin* NewO = MakeIntBinOp(G, TEXT("Max"), Sub3, nullptr, TEXT("0"), 960, 200);
        UEdGraphPin* Trig = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), NewG, nullptr, TEXT("3"), 960, 100);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1180, 0);
        UEdGraphPin* OutG = Res->CreateUserDefinedPin(TEXT("NewGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutO = Res->CreateUserDefinedPin(TEXT("NewOverflow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutT = Res->CreateUserDefinedPin(TEXT("bTriggered"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(NewG, OutG);
        DGRBP::Connect(NewO, OutO);
        DGRBP::Connect(Trig, OutT);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 17. ConsumeFamRuleGaugeTrigger(CurrentOverflow) -> (NewGauge, NewOverflow)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ConsumeFamRuleGaugeTrigger"), Entry);
        UEdGraphPin* InO = Entry->CreateUserDefinedPin(TEXT("CurrentOverflow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* SO = MakeIntBinOp(G, TEXT("Max"), InO, nullptr, TEXT("0"), 220, 120);
        UEdGraphPin* NewG = MakeIntBinOp(G, TEXT("Min"), SO, nullptr, TEXT("3"), 420, 80);
        UEdGraphPin* Sub3 = MakeIntBinOp(G, TEXT("Subtract_IntInt"), SO, nullptr, TEXT("3"), 420, 180);
        UEdGraphPin* NewO = MakeIntBinOp(G, TEXT("Max"), Sub3, nullptr, TEXT("0"), 600, 180);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 820, 0);
        UEdGraphPin* OutG = Res->CreateUserDefinedPin(TEXT("NewGauge"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutO = Res->CreateUserDefinedPin(TEXT("NewOverflow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(NewG, OutG);
        DGRBP::Connect(NewO, OutO);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 18. CalcLiverLevelFromXP(TotalXP: int, bHardMode: bool)
    //     Reads live DT_DGR_PlayerLevelStatus (Level_01..Level_20) with incremental XP thresholds
    //     -> (Level, AlcoholMax, TrickCount, HandLimit, LP, SoulCapacity, XPToNextLevel)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcLiverLevelFromXP"), Entry);
        UEdGraphPin* InXP = Entry->CreateUserDefinedPin(TEXT("TotalXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("SafeXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("CumXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestAlcMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestTrickCnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestHandLim"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("2"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestSoulCap"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("RemNextXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("bDone"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        // SafeXP = Max(0, TotalXP)
        UK2Node_VariableSet* SetSafeXP = DGRBP::AddLocalVarSet(G, G, TEXT("SafeXP"), 220, 0);
        DGRBP::Connect(MakeIntBinOp(G, TEXT("Max"), InXP, nullptr, TEXT("0"), 80, 140), SetSafeXP->FindPin(TEXT("SafeXP")));
        DGRBP::Exec(Entry, SetSafeXP);

        // Loop condition: Idx <= 20 && !bDone
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("Idx"), 460, 140);
        UK2Node_VariableGet* GetDone = DGRBP::AddLocalVarGet(G, G, TEXT("bDone"), 460, 220);
        UK2Node_CallFunction* NotDone = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 620, 220);
        DGRBP::Connect(GetDone->FindPin(TEXT("bDone")), NotDone->FindPin(TEXT("A")));
        UEdGraphPin* Le20 = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("20"), 620, 140);
        UEdGraphPin* LoopCond = MakeIntBinOp(G, TEXT("BooleanAND"), Le20, NotDone->GetReturnValuePin(), nullptr, 800, 160);

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(SetSafeXP, BrLoop);
        DGRBP::Connect(LoopCond, BrLoop->GetConditionPin());

        // Build row name: "Level_0" + Idx if Idx < 10 else "Level_" + Idx
        UEdGraphPin* Lt10 = MakeIntBinOp(G, TEXT("Less_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("10"), 1160, 160);
        UK2Node_CallFunction* SelPrefix = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1340, 160);
        SelPrefix->FindPin(TEXT("A"))->DefaultValue = TEXT("Level_0");
        SelPrefix->FindPin(TEXT("B"))->DefaultValue = TEXT("Level_");
        DGRBP::Connect(Lt10, SelPrefix->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* IdxStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 1340, 280);
        DGRBP::Connect(GetIdx->FindPin(TEXT("Idx")), IdxStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1540, 200);
        DGRBP::Connect(SelPrefix->GetReturnValuePin(), RowStr->FindPin(TEXT("A")));
        DGRBP::Connect(IdxStr->GetReturnValuePin(), RowStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RowName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 1720, 200);
        DGRBP::Connect(RowStr->GetReturnValuePin(), RowName->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, PlayerLevelDT, 1920, 0);
        DGRBP::Connect(RowName->GetReturnValuePin(), GetRow->GetRowNamePin());
        DGRBP::Exec(BrLoop, GetRow, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, PlayerLevelDT->RowStruct, 2220, 180);
        DGRBP::Connect(GetRow->GetResultPin(), Brk->FindPin(PlayerLevelDT->RowStruct->GetFName()));

        UEdGraphPin* PinXP = DGRBP::FindStructPin(Brk, TEXT("XPToThisLevel"));
        UEdGraphPin* PinXPHard = DGRBP::FindStructPin(Brk, TEXT("XPToThisLevelHard"));
        UEdGraphPin* PinAlcMax = DGRBP::FindStructPin(Brk, TEXT("AlcoholMax"));
        UEdGraphPin* PinTrickCnt = DGRBP::FindStructPin(Brk, TEXT("TrickCount"));
        UEdGraphPin* PinHandLim = DGRBP::FindStructPin(Brk, TEXT("HandLimit"));
        UEdGraphPin* PinLP = DGRBP::FindStructPin(Brk, TEXT("LP"));
        UEdGraphPin* PinSoulCap = DGRBP::FindStructPin(Brk, TEXT("SoulCapacity"));
        if (!PinXP || !PinXPHard || !PinAlcMax || !PinTrickCnt || !PinHandLim || !PinLP || !PinSoulCap) {
            OutErr = TEXT("Missing expected field on ST_DGR_PlayerLevelStatus");
            return nullptr;
        }

        // RowReq = bHardMode ? XPToThisLevelHard : XPToThisLevel
        UEdGraphPin* RowReq = MakeSelectInt(G, InHard, PinXPHard, nullptr, PinXP, nullptr, 2480, 180);
        UK2Node_VariableGet* GetCum = DGRBP::AddLocalVarGet(G, G, TEXT("CumXP"), 2480, 80);
        UEdGraphPin* NewCum = MakeIntBinOp(G, TEXT("Add_IntInt"), GetCum->FindPin(TEXT("CumXP")), RowReq, nullptr, 2660, 120);
        UK2Node_VariableSet* SetCum = DGRBP::AddLocalVarSet(G, G, TEXT("CumXP"), 2840, 0);
        DGRBP::Connect(NewCum, SetCum->FindPin(TEXT("CumXP")));
        DGRBP::Exec(GetRow, SetCum, GetRow->GetThenPin()->PinName);

        // If SafeXP >= CumXP: record best level stats and continue; Else: RemNextXP = CumXP - SafeXP, bDone = true
        UK2Node_VariableGet* GetSafe = DGRBP::AddLocalVarGet(G, G, TEXT("SafeXP"), 3020, 160);
        UEdGraphPin* Reached = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), GetSafe->FindPin(TEXT("SafeXP")), SetCum->FindPin(TEXT("Output_Get")), nullptr, 3200, 160);
        UK2Node_IfThenElse* BrReach = DGRBP::AddBranch(G, 3380, 0);
        DGRBP::Exec(SetCum, BrReach);
        DGRBP::Connect(Reached, BrReach->GetConditionPin());

        // True: update Best* vars, Idx++, loop back to BrLoop
        UK2Node_VariableSet* SetBLvl = DGRBP::AddLocalVarSet(G, G, TEXT("BestLevel"), 3600, -120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("Idx")), SetBLvl->FindPin(TEXT("BestLevel")));
        DGRBP::Exec(BrReach, SetBLvl, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetBAlc = DGRBP::AddLocalVarSet(G, G, TEXT("BestAlcMax"), 3820, -120);
        DGRBP::Connect(PinAlcMax, SetBAlc->FindPin(TEXT("BestAlcMax")));
        DGRBP::Exec(SetBLvl, SetBAlc);

        UK2Node_VariableSet* SetBTrk = DGRBP::AddLocalVarSet(G, G, TEXT("BestTrickCnt"), 4040, -120);
        DGRBP::Connect(PinTrickCnt, SetBTrk->FindPin(TEXT("BestTrickCnt")));
        DGRBP::Exec(SetBAlc, SetBTrk);

        UK2Node_VariableSet* SetBHnd = DGRBP::AddLocalVarSet(G, G, TEXT("BestHandLim"), 4260, -120);
        DGRBP::Connect(PinHandLim, SetBHnd->FindPin(TEXT("BestHandLim")));
        DGRBP::Exec(SetBTrk, SetBHnd);

        UK2Node_VariableSet* SetBLP = DGRBP::AddLocalVarSet(G, G, TEXT("BestLP"), 4480, -120);
        DGRBP::Connect(PinLP, SetBLP->FindPin(TEXT("BestLP")));
        DGRBP::Exec(SetBHnd, SetBLP);

        UK2Node_VariableSet* SetBSoul = DGRBP::AddLocalVarSet(G, G, TEXT("BestSoulCap"), 4700, -120);
        DGRBP::Connect(PinSoulCap, SetBSoul->FindPin(TEXT("BestSoulCap")));
        DGRBP::Exec(SetBLP, SetBSoul);

        UEdGraphPin* NextIdx = MakeIntBinOp(G, TEXT("Add_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("1"), 4900, 0);
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("Idx"), 5080, -120);
        DGRBP::Connect(NextIdx, SetIdx->FindPin(TEXT("Idx")));
        DGRBP::Exec(SetBSoul, SetIdx);
        DGRBP::ExecRowNotFoundWithLog(G, GetRow, SetIdx, 1800, 360);
        DGRBP::Exec(SetIdx, BrLoop);

        // False: RemNextXP = CumXP - SafeXP, bDone = true -> loop back to BrLoop (exits immediately)
        UEdGraphPin* Rem = MakeIntBinOp(G, TEXT("Subtract_IntInt"), SetCum->FindPin(TEXT("Output_Get")), GetSafe->FindPin(TEXT("SafeXP")), nullptr, 3600, 260);
        UK2Node_VariableSet* SetRem = DGRBP::AddLocalVarSet(G, G, TEXT("RemNextXP"), 3820, 200);
        DGRBP::Connect(Rem, SetRem->FindPin(TEXT("RemNextXP")));
        DGRBP::Exec(BrReach, SetRem, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetDone = DGRBP::AddLocalVarSet(G, G, TEXT("bDone"), 4060, 200);
        SetDone->FindPin(TEXT("bDone"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetRem, SetDone);
        DGRBP::Exec(SetDone, BrLoop);

        // Loop exit -> FunctionResult
        UK2Node_FunctionResult* Res = AddFuncResult(G, 1240, -340);
        UEdGraphPin* OutLvl = Res->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutTrk = Res->CreateUserDefinedPin(TEXT("TrickCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutHnd = Res->CreateUserDefinedPin(TEXT("HandLimit"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutLP = Res->CreateUserDefinedPin(TEXT("LP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutSoul = Res->CreateUserDefinedPin(TEXT("SoulCapacity"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutRem = Res->CreateUserDefinedPin(TEXT("XPToNextLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);

        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestLevel"), 980, -460)->FindPin(TEXT("BestLevel")), OutLvl);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestAlcMax"), 980, -420)->FindPin(TEXT("BestAlcMax")), OutAlc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestTrickCnt"), 980, -380)->FindPin(TEXT("BestTrickCnt")), OutTrk);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestHandLim"), 980, -340)->FindPin(TEXT("BestHandLim")), OutHnd);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestLP"), 980, -300)->FindPin(TEXT("BestLP")), OutLP);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestSoulCap"), 980, -260)->FindPin(TEXT("BestSoulCap")), OutSoul);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("RemNextXP"), 980, -220)->FindPin(TEXT("RemNextXP")), OutRem);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 18b. CalcLiverXPProgress(TotalXP: int, bHardMode: bool)
    //      Reads live DT_DGR_PlayerLevelStatus (Level_01..Level_20)
    //      -> (Level, CurInLevelXP, ReqForNextXP, Progress01, AlcoholMax, TrickCount, HandLimit, MaxLP, SoulCapacity)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcLiverXPProgress"), Entry);
        UEdGraphPin* InXP = Entry->CreateUserDefinedPin(TEXT("TotalXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InHard = Entry->CreateUserDefinedPin(TEXT("bHardMode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("SafeXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("PrevCumXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("CumXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestAlcMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestTrickCnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestHandLim"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("2"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("BestSoulCap"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("CurInLvlXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("ReqNextXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("bDone"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        UK2Node_VariableSet* SetSafeXP = DGRBP::AddLocalVarSet(G, G, TEXT("SafeXP"), 220, 0);
        DGRBP::Connect(MakeIntBinOp(G, TEXT("Max"), InXP, nullptr, TEXT("0"), 80, 140), SetSafeXP->FindPin(TEXT("SafeXP")));
        DGRBP::Exec(Entry, SetSafeXP);

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("Idx"), 460, 140);
        UK2Node_VariableGet* GetDone = DGRBP::AddLocalVarGet(G, G, TEXT("bDone"), 460, 220);
        UK2Node_CallFunction* NotDone = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 620, 220);
        DGRBP::Connect(GetDone->FindPin(TEXT("bDone")), NotDone->FindPin(TEXT("A")));
        UEdGraphPin* Le20 = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("20"), 620, 140);
        UEdGraphPin* LoopCond = MakeIntBinOp(G, TEXT("BooleanAND"), Le20, NotDone->GetReturnValuePin(), nullptr, 800, 160);

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 980, 0);
        DGRBP::Exec(SetSafeXP, BrLoop);
        DGRBP::Connect(LoopCond, BrLoop->GetConditionPin());

        UEdGraphPin* Lt10 = MakeIntBinOp(G, TEXT("Less_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("10"), 1160, 160);
        UK2Node_CallFunction* SelPrefix = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1340, 160);
        SelPrefix->FindPin(TEXT("A"))->DefaultValue = TEXT("Level_0");
        SelPrefix->FindPin(TEXT("B"))->DefaultValue = TEXT("Level_");
        DGRBP::Connect(Lt10, SelPrefix->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* IdxStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 1340, 280);
        DGRBP::Connect(GetIdx->FindPin(TEXT("Idx")), IdxStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1540, 200);
        DGRBP::Connect(SelPrefix->GetReturnValuePin(), RowStr->FindPin(TEXT("A")));
        DGRBP::Connect(IdxStr->GetReturnValuePin(), RowStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RowName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 1720, 200);
        DGRBP::Connect(RowStr->GetReturnValuePin(), RowName->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, PlayerLevelDT, 1920, 0);
        DGRBP::Connect(RowName->GetReturnValuePin(), GetRow->GetRowNamePin());
        DGRBP::Exec(BrLoop, GetRow, UEdGraphSchema_K2::PN_Then);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, PlayerLevelDT->RowStruct, 2220, 180);
        DGRBP::Connect(GetRow->GetResultPin(), Brk->FindPin(PlayerLevelDT->RowStruct->GetFName()));

        UEdGraphPin* PinXP = DGRBP::FindStructPin(Brk, TEXT("XPToThisLevel"));
        UEdGraphPin* PinXPHard = DGRBP::FindStructPin(Brk, TEXT("XPToThisLevelHard"));
        UEdGraphPin* PinAlcMax = DGRBP::FindStructPin(Brk, TEXT("AlcoholMax"));
        UEdGraphPin* PinTrickCnt = DGRBP::FindStructPin(Brk, TEXT("TrickCount"));
        UEdGraphPin* PinHandLim = DGRBP::FindStructPin(Brk, TEXT("HandLimit"));
        UEdGraphPin* PinLP = DGRBP::FindStructPin(Brk, TEXT("LP"));
        UEdGraphPin* PinSoulCap = DGRBP::FindStructPin(Brk, TEXT("SoulCapacity"));
        if (!PinXP || !PinXPHard || !PinAlcMax || !PinTrickCnt || !PinHandLim || !PinLP || !PinSoulCap) {
            OutErr = TEXT("Missing expected field on ST_DGR_PlayerLevelStatus (CalcLiverXPProgress)");
            return nullptr;
        }

        UEdGraphPin* RowReq = MakeSelectInt(G, InHard, PinXPHard, nullptr, PinXP, nullptr, 2480, 180);
        UK2Node_VariableGet* GetCum = DGRBP::AddLocalVarGet(G, G, TEXT("CumXP"), 2480, 80);
        UK2Node_VariableSet* SetPrev = DGRBP::AddLocalVarSet(G, G, TEXT("PrevCumXP"), 2640, 0);
        DGRBP::Connect(GetCum->FindPin(TEXT("CumXP")), SetPrev->FindPin(TEXT("PrevCumXP")));
        DGRBP::Exec(GetRow, SetPrev, GetRow->GetThenPin()->PinName);

        UEdGraphPin* NewCum = MakeIntBinOp(G, TEXT("Add_IntInt"), GetCum->FindPin(TEXT("CumXP")), RowReq, nullptr, 2760, 120);
        UK2Node_VariableSet* SetCum = DGRBP::AddLocalVarSet(G, G, TEXT("CumXP"), 2900, 0);
        DGRBP::Connect(NewCum, SetCum->FindPin(TEXT("CumXP")));
        DGRBP::Exec(SetPrev, SetCum);

        UK2Node_VariableGet* GetSafe = DGRBP::AddLocalVarGet(G, G, TEXT("SafeXP"), 3080, 160);
        UEdGraphPin* Reached = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), GetSafe->FindPin(TEXT("SafeXP")), SetCum->FindPin(TEXT("Output_Get")), nullptr, 3260, 160);
        UK2Node_IfThenElse* BrReach = DGRBP::AddBranch(G, 3440, 0);
        DGRBP::Exec(SetCum, BrReach);
        DGRBP::Connect(Reached, BrReach->GetConditionPin());

        // True: reached this level
        UK2Node_VariableSet* SetBLvl = DGRBP::AddLocalVarSet(G, G, TEXT("BestLevel"), 3660, -120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("Idx")), SetBLvl->FindPin(TEXT("BestLevel")));
        UK2Node_VariableSet* SetBAlc = DGRBP::AddLocalVarSet(G, G, TEXT("BestAlcMax"), 3880, -120);
        DGRBP::Connect(PinAlcMax, SetBAlc->FindPin(TEXT("BestAlcMax")));
        UK2Node_VariableSet* SetBTrk = DGRBP::AddLocalVarSet(G, G, TEXT("BestTrickCnt"), 4100, -120);
        DGRBP::Connect(PinTrickCnt, SetBTrk->FindPin(TEXT("BestTrickCnt")));
        UK2Node_VariableSet* SetBHnd = DGRBP::AddLocalVarSet(G, G, TEXT("BestHandLim"), 4320, -120);
        DGRBP::Connect(PinHandLim, SetBHnd->FindPin(TEXT("BestHandLim")));
        UK2Node_VariableSet* SetBLP = DGRBP::AddLocalVarSet(G, G, TEXT("BestLP"), 4540, -120);
        DGRBP::Connect(PinLP, SetBLP->FindPin(TEXT("BestLP")));
        UK2Node_VariableSet* SetBSoul = DGRBP::AddLocalVarSet(G, G, TEXT("BestSoulCap"), 4760, -120);
        DGRBP::Connect(PinSoulCap, SetBSoul->FindPin(TEXT("BestSoulCap")));
        UEdGraphPin* NextIdx = MakeIntBinOp(G, TEXT("Add_IntInt"), GetIdx->FindPin(TEXT("Idx")), nullptr, TEXT("1"), 4960, 0);
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("Idx"), 5140, -120);
        DGRBP::Connect(NextIdx, SetIdx->FindPin(TEXT("Idx")));
        DGRBP::Exec(BrReach, SetBLvl, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetBLvl, SetBAlc);
        DGRBP::Exec(SetBAlc, SetBTrk);
        DGRBP::Exec(SetBTrk, SetBHnd);
        DGRBP::Exec(SetBHnd, SetBLP);
        DGRBP::Exec(SetBLP, SetBSoul);
        DGRBP::Exec(SetBSoul, SetIdx);
        DGRBP::ExecRowNotFoundWithLog(G, GetRow, SetIdx, 1800, 360);
        DGRBP::Exec(SetIdx, BrLoop);

        // False: currently inside BestLevel progressing toward Idx (CurInLvlXP = SafeXP - PrevCumXP, ReqNextXP = RowReq)
        UK2Node_VariableGet* GetPrev = DGRBP::AddLocalVarGet(G, G, TEXT("PrevCumXP"), 3600, 260);
        UEdGraphPin* CurIn = MakeIntBinOp(G, TEXT("Max"), MakeIntBinOp(G, TEXT("Subtract_IntInt"), GetSafe->FindPin(TEXT("SafeXP")), GetPrev->FindPin(TEXT("PrevCumXP")), nullptr, 3740, 260), nullptr, TEXT("0"), 3880, 260);
        UK2Node_VariableSet* SetCurIn = DGRBP::AddLocalVarSet(G, G, TEXT("CurInLvlXP"), 4020, 200);
        DGRBP::Connect(CurIn, SetCurIn->FindPin(TEXT("CurInLvlXP")));
        UK2Node_VariableSet* SetReqN = DGRBP::AddLocalVarSet(G, G, TEXT("ReqNextXP"), 4240, 200);
        DGRBP::Connect(RowReq, SetReqN->FindPin(TEXT("ReqNextXP")));
        UK2Node_VariableSet* SetDone = DGRBP::AddLocalVarSet(G, G, TEXT("bDone"), 4460, 200);
        SetDone->FindPin(TEXT("bDone"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrReach, SetCurIn, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetCurIn, SetReqN);
        DGRBP::Exec(SetReqN, SetDone);
        DGRBP::Exec(SetDone, BrLoop);

        // Progress01 = ReqNextXP <= 0 ? 1.0 : Clamp(CurInLvlXP / float(ReqNextXP), 0.0, 1.0)
        UK2Node_VariableGet* GetResCur = DGRBP::AddLocalVarGet(G, G, TEXT("CurInLvlXP"), 920, -560);
        UK2Node_VariableGet* GetResReq = DGRBP::AddLocalVarGet(G, G, TEXT("ReqNextXP"), 920, -520);
        UK2Node_CallFunction* CurF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1080, -560);
        DGRBP::Connect(GetResCur->FindPin(TEXT("CurInLvlXP")), CurF->FindPin(TEXT("InInt")));
        UEdGraphPin* SafeReqP = MakeIntBinOp(G, TEXT("Max"), GetResReq->FindPin(TEXT("ReqNextXP")), nullptr, TEXT("1"), 1080, -500);
        UK2Node_CallFunction* ReqF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1220, -500);
        DGRBP::Connect(SafeReqP, ReqF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* DivP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 1360, -530);
        DGRBP::Connect(CurF->GetReturnValuePin(), DivP->FindPin(TEXT("A")));
        DGRBP::Connect(ReqF->GetReturnValuePin(), DivP->FindPin(TEXT("B")));
        UK2Node_CallFunction* ClmpP = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1500, -530);
        DGRBP::Connect(DivP->GetReturnValuePin(), ClmpP->FindPin(TEXT("Value")));
        ClmpP->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClmpP->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");
        UEdGraphPin* IsMax = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), GetResReq->FindPin(TEXT("ReqNextXP")), nullptr, TEXT("0"), 1360, -610);
        UK2Node_CallFunction* SelPct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1660, -560);
        DGRBP::Connect(IsMax, SelPct->FindPin(TEXT("bPickA")));
        SelPct->FindPin(TEXT("A"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(ClmpP->GetReturnValuePin(), SelPct->FindPin(TEXT("B")));

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1860, -340);
        UEdGraphPin* OutLvl = Res->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutCur = Res->CreateUserDefinedPin(TEXT("CurInLevelXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutReq = Res->CreateUserDefinedPin(TEXT("ReqForNextXP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutPct = Res->CreateUserDefinedPin(TEXT("Progress01"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutTrk = Res->CreateUserDefinedPin(TEXT("TrickCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutHnd = Res->CreateUserDefinedPin(TEXT("HandLimit"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutLP = Res->CreateUserDefinedPin(TEXT("MaxLP"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutSoul = Res->CreateUserDefinedPin(TEXT("SoulCapacity"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);

        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestLevel"), 1580, -440)->FindPin(TEXT("BestLevel")), OutLvl);
        DGRBP::Connect(GetResCur->FindPin(TEXT("CurInLvlXP")), OutCur);
        DGRBP::Connect(GetResReq->FindPin(TEXT("ReqNextXP")), OutReq);
        DGRBP::Connect(SelPct->GetReturnValuePin(), OutPct);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestAlcMax"), 1580, -380)->FindPin(TEXT("BestAlcMax")), OutAlc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestTrickCnt"), 1580, -340)->FindPin(TEXT("BestTrickCnt")), OutTrk);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestHandLim"), 1580, -300)->FindPin(TEXT("BestHandLim")), OutHnd);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestLP"), 1580, -260)->FindPin(TEXT("BestLP")), OutLP);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("BestSoulCap"), 1580, -220)->FindPin(TEXT("BestSoulCap")), OutSoul);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 19. SelectGlassBartenderAI(Alc0, Alc1, Alc2, bOpen0, bOpen1, bOpen2,
    //                            PlayerPickedIdx0, PlayerPickedIdx1, BartenderPlacedIdx,
    //                            PlayerCurrentAlcohol, FamCurrentAlcohol, FamAlcoholMax,
    //                            Roll50, RollFallback) -> SelectedIndex: int
    //     1-to-1 DA_Fam_SelectGrassAlgorithm (SPEC.md §5.2)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SelectGlassBartenderAI"), Entry);
        UEdGraphPin* InA0 = Entry->CreateUserDefinedPin(TEXT("Alc0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InA1 = Entry->CreateUserDefinedPin(TEXT("Alc1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InA2 = Entry->CreateUserDefinedPin(TEXT("Alc2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InO0 = Entry->CreateUserDefinedPin(TEXT("bOpen0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InO1 = Entry->CreateUserDefinedPin(TEXT("bOpen1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InO2 = Entry->CreateUserDefinedPin(TEXT("bOpen2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InP0 = Entry->CreateUserDefinedPin(TEXT("PlayerPickedIdx0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InP1 = Entry->CreateUserDefinedPin(TEXT("PlayerPickedIdx1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBIdx = Entry->CreateUserDefinedPin(TEXT("BartenderPlacedIdx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InPAlc = Entry->CreateUserDefinedPin(TEXT("PlayerCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFAlc = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFMax = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InR50 = Entry->CreateUserDefinedPin(TEXT("Roll50"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InRFall = Entry->CreateUserDefinedPin(TEXT("RollFallback"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        // Availability of glasses 0, 1, 2
        auto IsAvail = [&](int32 Idx, int32 Y) {
            FString S = FString::FromInt(Idx);
            UEdGraphPin* Ne0 = MakeIntBinOp(G, TEXT("NotEqual_IntInt"), InP0, nullptr, *S, 240, Y);
            UEdGraphPin* Ne1 = MakeIntBinOp(G, TEXT("NotEqual_IntInt"), InP1, nullptr, *S, 240, Y + 50);
            return MakeIntBinOp(G, TEXT("BooleanAND"), Ne0, Ne1, nullptr, 440, Y + 20);
        };
        UEdGraphPin* Av0 = IsAvail(0, 100);
        UEdGraphPin* Av1 = IsAvail(1, 220);
        UEdGraphPin* Av2 = IsAvail(2, 340);

        // Helper: pick uniformly from subset {Av0, Av1, Av2} using RollFallback in [0, 1)
        auto PickUniform = [&](UEdGraphPin* Use0, UEdGraphPin* Use1, UEdGraphPin* Use2, int32 BaseX, int32 BaseY) -> UEdGraphPin* {
            UEdGraphPin* C0 = MakeSelectInt(G, Use0, nullptr, TEXT("1"), nullptr, TEXT("0"), BaseX, BaseY);
            UEdGraphPin* C1 = MakeSelectInt(G, Use1, nullptr, TEXT("1"), nullptr, TEXT("0"), BaseX, BaseY + 80);
            UEdGraphPin* C2 = MakeSelectInt(G, Use2, nullptr, TEXT("1"), nullptr, TEXT("0"), BaseX, BaseY + 160);
            UEdGraphPin* Cnt01 = MakeIntBinOp(G, TEXT("Add_IntInt"), C0, C1, nullptr, BaseX + 180, BaseY + 40);
            UEdGraphPin* Cnt = MakeIntBinOp(G, TEXT("Add_IntInt"), Cnt01, C2, nullptr, BaseX + 340, BaseY + 80);

            UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), BaseX + 180, BaseY + 220);
            DGRBP::Connect(InRFall, ClampR->FindPin(TEXT("Value")));
            ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
            ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");

            UEdGraphPin* Scaled = MakeFloatBinOp(G, TEXT("Multiply_FloatFloat"), ClampR->GetReturnValuePin(), IntToFloat(G, Cnt, BaseX + 340, BaseY + 180), nullptr, BaseX + 520, BaseY + 180);
            UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), BaseX + 700, BaseY + 180);
            DGRBP::Connect(Scaled, Flr->FindPin(TEXT("A")));
            UEdGraphPin* Rank = Flr->GetReturnValuePin(); // 0 .. Cnt-1

            // Map Rank -> index:
            // If Use0 && Rank == 0 -> 0
            // Else if Use1 && (Rank == C0) -> 1
            // Else if Use2 -> 2
            // Else if Use1 -> 1
            // Else if Use0 -> 0
            // Else -> -1
            UEdGraphPin* Pick0Cond = MakeIntBinOp(G, TEXT("BooleanAND"), Use0,
                                                  MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), Rank, nullptr, TEXT("0"), BaseX + 860, BaseY),
                                                  nullptr, BaseX + 1040, BaseY);
            UEdGraphPin* Pick1Cond = MakeIntBinOp(G, TEXT("BooleanAND"), Use1,
                                                  MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), Rank, C0, nullptr, BaseX + 860, BaseY + 100),
                                                  nullptr, BaseX + 1040, BaseY + 100);
            UEdGraphPin* Fb0 = MakeSelectInt(G, Use0, nullptr, TEXT("0"), nullptr, TEXT("-1"), BaseX + 1040, BaseY + 240);
            UEdGraphPin* Fb1 = MakeSelectInt(G, Use1, nullptr, TEXT("1"), Fb0, nullptr, BaseX + 1200, BaseY + 220);
            UEdGraphPin* Fb2 = MakeSelectInt(G, Use2, nullptr, TEXT("2"), Fb1, nullptr, BaseX + 1360, BaseY + 200);
            UEdGraphPin* Res1 = MakeSelectInt(G, Pick1Cond, nullptr, TEXT("1"), Fb2, nullptr, BaseX + 1520, BaseY + 140);
            return MakeSelectInt(G, Pick0Cond, nullptr, TEXT("0"), Res1, nullptr, BaseX + 1680, BaseY + 80);
        };

        UEdGraphPin* UniformAll = PickUniform(Av0, Av1, Av2, 700, 100);

        // Uniform excluding Center (index 1), with fallback to UniformAll if neither 0 nor 2 is available
        UK2Node_CallFunction* FalseBool = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 540, 560);
        FalseBool->FindPin(TEXT("A"))->DefaultValue = TEXT("0");
        FalseBool->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UEdGraphPin* UniformNoCenterRaw = PickUniform(Av0, FalseBool->GetReturnValuePin(), Av2, 700, 520);
        UEdGraphPin* HasNonCenter = MakeIntBinOp(G, TEXT("BooleanOR"), Av0, Av2, nullptr, 2400, 560);
        UEdGraphPin* UniformNoCenter = MakeSelectInt(G, HasNonCenter, UniformNoCenterRaw, nullptr, UniformAll, nullptr, 2580, 520);

        // AnyOpened = bOpen0 || bOpen1 || bOpen2
        UEdGraphPin* AnyOpen = MakeIntBinOp(G, TEXT("BooleanOR"),
                                            MakeIntBinOp(G, TEXT("BooleanOR"), InO0, InO1, nullptr, 700, 920),
                                            InO2, nullptr, 880, 920);

        // BartenderPlacedDegree
        UEdGraphPin* BIs0 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), InBIdx, nullptr, TEXT("0"), 700, 1020);
        UEdGraphPin* BIs1 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), InBIdx, nullptr, TEXT("1"), 700, 1080);
        UEdGraphPin* BIs2 = MakeIntBinOp(G, TEXT("EqualEqual_IntInt"), InBIdx, nullptr, TEXT("2"), 700, 1140);
        UEdGraphPin* BDeg2 = MakeSelectInt(G, BIs2, InA2, nullptr, nullptr, TEXT("-1"), 900, 1140);
        UEdGraphPin* BDeg1 = MakeSelectInt(G, BIs1, InA1, nullptr, BDeg2, nullptr, 1080, 1080);
        UEdGraphPin* BDeg = MakeSelectInt(G, BIs0, InA0, nullptr, BDeg1, nullptr, 1260, 1020);

        // IsFamNearLimit: (FamMax - FamCur < 5) || (FamMax > 0 && FamCur/FamMax > 0.8)
        UEdGraphPin* NearDiff = MakeIntBinOp(G, TEXT("Less_IntInt"),
                                             MakeIntBinOp(G, TEXT("Subtract_IntInt"), InFMax, InFAlc, nullptr, 700, 1240),
                                             nullptr, TEXT("5"), 880, 1240);
        UEdGraphPin* FMaxGt0 = MakeIntBinOp(G, TEXT("Greater_IntInt"), InFMax, nullptr, TEXT("0"), 700, 1340);
        UEdGraphPin* SafeDiv = MakeIntBinOp(G, TEXT("Max"), InFMax, nullptr, TEXT("1"), 700, 1420);
        UEdGraphPin* Ratio = MakeFloatBinOp(G, TEXT("Divide_FloatFloat"),
                                            IntToFloat(G, InFAlc, 880, 1360),
                                            IntToFloat(G, SafeDiv, 880, 1440), nullptr, 1060, 1380);
        UEdGraphPin* RatioGt08 = MakeFloatBinOp(G, TEXT("Greater_FloatFloat"), Ratio, nullptr, TEXT("0.8"), 1240, 1380);
        UEdGraphPin* NearRatio = MakeIntBinOp(G, TEXT("BooleanAND"), FMaxGt0, RatioGt08, nullptr, 1420, 1360);
        UEdGraphPin* IsNearLim = MakeIntBinOp(G, TEXT("BooleanOR"), NearDiff, NearRatio, nullptr, 1600, 1300);

        // Branch 1: Av1 && CenterDegree <= 1 && (Roll50 < 0.5 || PlayerCur <= 3 || IsNearLim)
        UEdGraphPin* CenterLe1 = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), InA1, nullptr, TEXT("1"), 1600, 1020);
        UEdGraphPin* RollLt05 = MakeFloatBinOp(G, TEXT("Less_FloatFloat"), InR50, nullptr, TEXT("0.5"), 1600, 1100);
        UEdGraphPin* PLe3 = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), InPAlc, nullptr, TEXT("3"), 1600, 1180);
        UEdGraphPin* B1Sub = MakeIntBinOp(G, TEXT("BooleanOR"),
                                          MakeIntBinOp(G, TEXT("BooleanOR"), RollLt05, PLe3, nullptr, 1780, 1120),
                                          IsNearLim, nullptr, 1960, 1180);
        UEdGraphPin* CondB1 = MakeIntBinOp(G, TEXT("BooleanAND"),
                                           MakeIntBinOp(G, TEXT("BooleanAND"), Av1, CenterLe1, nullptr, 1960, 1020),
                                           B1Sub, nullptr, 2140, 1080);

        // Branch 2: Av1 && BDeg >= 0 && CenterDegree < BDeg && (FamCur + CenterDegree <= FamMax)
        UEdGraphPin* FamPlusCenter = MakeIntBinOp(G, TEXT("Add_IntInt"), InFAlc, InA1, nullptr, 1600, 1520);
        UEdGraphPin* FitCenter = MakeIntBinOp(G, TEXT("LessEqual_IntInt"), FamPlusCenter, InFMax, nullptr, 1780, 1520);
        UEdGraphPin* BDegGe0 = MakeIntBinOp(G, TEXT("GreaterEqual_IntInt"), BDeg, nullptr, TEXT("0"), 1600, 1600);
        UEdGraphPin* CLtBDeg = MakeIntBinOp(G, TEXT("Less_IntInt"), InA1, BDeg, nullptr, 1780, 1600);
        UEdGraphPin* B2A = MakeIntBinOp(G, TEXT("BooleanAND"), Av1, BDegGe0, nullptr, 1960, 1560);
        UEdGraphPin* B2B = MakeIntBinOp(G, TEXT("BooleanAND"), CLtBDeg, FitCenter, nullptr, 1960, 1640);
        UEdGraphPin* CondB2 = MakeIntBinOp(G, TEXT("BooleanAND"), B2A, B2B, nullptr, 2140, 1600);

        // Branch 3: Av1 && (FamCur + CenterDegree > FamMax) -> UniformNoCenter
        UEdGraphPin* ExceedCenter = MakeIntBinOp(G, TEXT("Greater_IntInt"), FamPlusCenter, InFMax, nullptr, 1960, 1740);
        UEdGraphPin* CondB3 = MakeIntBinOp(G, TEXT("BooleanAND"), Av1, ExceedCenter, nullptr, 2140, 1740);

        // Priority chain when AnyOpen: B1 -> 1; else B2 -> 1; else B3 -> UniformNoCenter; else UniformAll
        UEdGraphPin* ResB3 = MakeSelectInt(G, CondB3, UniformNoCenter, nullptr, UniformAll, nullptr, 2780, 1040);
        UEdGraphPin* ResB2 = MakeSelectInt(G, CondB2, nullptr, TEXT("1"), ResB3, nullptr, 2960, 1040);
        UEdGraphPin* ResB1 = MakeSelectInt(G, CondB1, nullptr, TEXT("1"), ResB2, nullptr, 3140, 1040);
        UEdGraphPin* FinalPick = MakeSelectInt(G, AnyOpen, ResB1, nullptr, UniformAll, nullptr, 3320, 960);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3540, 0);
        UEdGraphPin* OutIdx = Res->CreateUserDefinedPin(TEXT("SelectedIndex"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalPick, OutIdx);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 14. GetFlipbookMetadata(FlipbookRowName: Name) -> (bFound, AtlasTexture, Cols, Rows, FrameCount, FPS)
    //     Reads live DT_DGR_Flipbooks (VFX_FamTrickBanner, VFX_TrickEffect, VFX_SoulGhost, VFX_RabbitSmoke)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFlipbookMetadata"), Entry);
        UEdGraphPin* InName = Entry->CreateUserDefinedPin(TEXT("FlipbookRowName"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Found"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Atlas"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Cols"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Rows"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Frames"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_FPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("15.0"));

        UK2Node_GetDataTableRow* GetFB = DGRBP::AddGetDataTableRow(G, FlipbooksDT, 240, 0);
        DGRBP::Connect(InName, GetFB->GetRowNamePin());
        DGRBP::Exec(Entry, GetFB);

        UK2Node_BreakStruct* Brk = DGRBP::AddBreakStruct(G, FlipbooksDT->RowStruct, 540, 220);
        DGRBP::Connect(GetFB->GetResultPin(), Brk->FindPin(FlipbooksDT->RowStruct->GetFName()));
        UEdGraphPin* PAtlas = DGRBP::FindStructPin(Brk, TEXT("AtlasTexture"));
        UEdGraphPin* PCols = DGRBP::FindStructPin(Brk, TEXT("Cols"));
        UEdGraphPin* PRows = DGRBP::FindStructPin(Brk, TEXT("Rows"));
        UEdGraphPin* PFrames = DGRBP::FindStructPin(Brk, TEXT("FrameCount"));
        UEdGraphPin* PFPS = DGRBP::FindStructPin(Brk, TEXT("FPS"));
        if (!PAtlas || !PCols || !PRows || !PFrames || !PFPS) {
            OutErr = TEXT("Missing expected fields on ST_DGR_Flipbooks");
            return nullptr;
        }

        UK2Node_VariableSet* SFound = DGRBP::AddLocalVarSet(G, G, TEXT("L_Found"), 760, 0);
        SFound->FindPin(TEXT("L_Found"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SAtlas = DGRBP::AddLocalVarSet(G, G, TEXT("L_Atlas"), 960, 0);
        DGRBP::Connect(PAtlas, SAtlas->FindPin(TEXT("L_Atlas")));
        UK2Node_VariableSet* SCols = DGRBP::AddLocalVarSet(G, G, TEXT("L_Cols"), 1160, 0);
        DGRBP::Connect(PCols, SCols->FindPin(TEXT("L_Cols")));
        UK2Node_VariableSet* SRows = DGRBP::AddLocalVarSet(G, G, TEXT("L_Rows"), 1360, 0);
        DGRBP::Connect(PRows, SRows->FindPin(TEXT("L_Rows")));
        UK2Node_VariableSet* SFrames = DGRBP::AddLocalVarSet(G, G, TEXT("L_Frames"), 1560, 0);
        DGRBP::Connect(PFrames, SFrames->FindPin(TEXT("L_Frames")));
        UK2Node_VariableSet* SFPS = DGRBP::AddLocalVarSet(G, G, TEXT("L_FPS"), 1760, 0);
        DGRBP::Connect(PFPS, SFPS->FindPin(TEXT("L_FPS")));

        DGRBP::Exec(GetFB, SFound, GetFB->GetThenPin()->PinName);
        DGRBP::Exec(SFound, SAtlas); DGRBP::Exec(SAtlas, SCols); DGRBP::Exec(SCols, SRows);
        DGRBP::Exec(SRows, SFrames); DGRBP::Exec(SFrames, SFPS);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2060, 0);
        UEdGraphPin* OF = Res->CreateUserDefinedPin(TEXT("bFound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OA = Res->CreateUserDefinedPin(TEXT("AtlasTexture"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        UEdGraphPin* OC = Res->CreateUserDefinedPin(TEXT("Cols"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OR = Res->CreateUserDefinedPin(TEXT("Rows"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OFr = Res->CreateUserDefinedPin(TEXT("FrameCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OFps = Res->CreateUserDefinedPin(TEXT("FPS"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Found"), 1860, 140)->FindPin(TEXT("L_Found")), OF);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Atlas"), 1860, 200)->FindPin(TEXT("L_Atlas")), OA);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Cols"), 1860, 260)->FindPin(TEXT("L_Cols")), OC);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Rows"), 1860, 320)->FindPin(TEXT("L_Rows")), OR);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Frames"), 1860, 380)->FindPin(TEXT("L_Frames")), OFr);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_FPS"), 1860, 440)->FindPin(TEXT("L_FPS")), OFps);
        DGRBP::Exec(SFPS, Res);
        DGRBP::ExecRowNotFoundWithLog(G, GetFB, Res, 760, 320);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    return BP;
}

} // namespace DGRBattleMath
