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

inline UBlueprint* BuildDeckAndRulesBlueprint(UBlueprint* BattleMathBP, FString& OutErr) {
    if (!BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("BattleMathBP must be compiled before BuildDeckAndRulesBlueprint");
        return nullptr;
    }

    UDataTable* DrinksDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Drinks.DT_DGR_Drinks"), OutErr);
    UDataTable* DeckTemplatesDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_DeckTemplates.DT_DGR_DeckTemplates"), OutErr);
    if (!DrinksDT || !DrinksDT->RowStruct || !DeckTemplatesDT || !DeckTemplatesDT->RowStruct) {
        OutErr = TEXT("Failed to load DT_DGR_Drinks or DT_DGR_DeckTemplates");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DeckAndRules"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_DeckAndRules");
        return nullptr;
    }

    // Server-only authoritative helper actor (state replicated via BP_DGR_GameManager FRepDGRTableState)
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr)) {
        CDO->SetReplicates(false);
    }

    UClass* MathClass = BattleMathBP->GeneratedClass;

    // Member variables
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
    DGRBP::AddVariable(BP, TEXT("CurrentTemplateStrong"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
    DGRBP::AddVariable(BP, TEXT("CurrentTemplateWeak"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
    DGRBP::AddVariable(BP, TEXT("RoundDeckStrongPool"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("RoundDeckWeakPool"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));

    // Helper lambdas for clean graph construction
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
    auto I2F = [](UEdGraph* G, UEdGraphPin* P, int32 X, int32 Y) {
        return DGRBattleMath::IntToFloat(G, P, X, Y);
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
    // 2. UnlockDrink(DrinkID: int) -> Array_AddUnique(UnlockedDrinkIDs, DrinkID)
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
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetUnlockedSpecialCount"), Entry);
        UEdGraphPin* InAst = Entry->CreateUserDefinedPin(TEXT("bIncludeAstarquila"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 140, 120);
        const int32 SpecIDs[] = { 50, 60, 70, 80, 90, 100, 110 };
        UEdGraphPin* RunningSum = nullptr;
        int32 X = 380;
        for (int32 i = 0; i < 7; ++i) {
            UK2Node_CallArrayFunction* C = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), X, i * 90);
            DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), C->FindPin(TEXT("TargetArray")));
            C->FindPin(TEXT("ItemToFind"))->DefaultValue = FString::FromInt(SpecIDs[i]);
            UEdGraphPin* Bit = SelInt(G, C->GetReturnValuePin(), nullptr, TEXT("1"), nullptr, TEXT("0"), X + 260, i * 90);
            if (!RunningSum) {
                RunningSum = Bit;
            } else {
                RunningSum = IntOp(G, TEXT("Add_IntInt"), RunningSum, Bit, nullptr, X + 460, i * 90);
            }
        }
        // Optional 120 (Astarquila)
        UK2Node_CallArrayFunction* C120 = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), X, 650);
        DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), C120->FindPin(TEXT("TargetArray")));
        C120->FindPin(TEXT("ItemToFind"))->DefaultValue = TEXT("120");
        UEdGraphPin* Has120 = IntOp(G, TEXT("BooleanAND"), InAst, C120->GetReturnValuePin(), nullptr, X + 260, 650);
        UEdGraphPin* Bit120 = SelInt(G, Has120, nullptr, TEXT("1"), nullptr, TEXT("0"), X + 460, 650);
        UEdGraphPin* Total = IntOp(G, TEXT("Add_IntInt"), RunningSum, Bit120, nullptr, X + 680, 320);

        UK2Node_FunctionResult* Res = AddFuncResult(G, X + 920, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Count"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(Total, OutC);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 5. GetDrinkMetadata(DrinkID: int, FamCurrentAlcohol: int)
    //    Reads live DT_DGR_Drinks -> (Alcohol, bIsSpecial, bIgnorePerGlassEffects, SpecialSkillID)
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

        // RowName = "DA_Drink_00" + ID (if ID < 100) else "DA_Drink_0" + ID
        UEdGraphPin* Lt100 = IntOp(G, TEXT("Less_IntInt"), InID, nullptr, TEXT("100"), 180, 140);
        UK2Node_CallFunction* SelPre = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 360, 140);
        SelPre->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_Drink_00");
        SelPre->FindPin(TEXT("B"))->DefaultValue = TEXT("DA_Drink_0");
        DGRBP::Connect(Lt100, SelPre->FindPin(TEXT("bPickA")));
        UK2Node_CallFunction* IdStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), 360, 260);
        DGRBP::Connect(InID, IdStr->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* RowStr = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 560, 180);
        DGRBP::Connect(SelPre->GetReturnValuePin(), RowStr->FindPin(TEXT("A")));
        DGRBP::Connect(IdStr->GetReturnValuePin(), RowStr->FindPin(TEXT("B")));
        UK2Node_CallFunction* RowName = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 740, 180);
        DGRBP::Connect(RowStr->GetReturnValuePin(), RowName->FindPin(TEXT("InString")));

        UK2Node_GetDataTableRow* GetRow = DGRBP::AddGetDataTableRow(G, DrinksDT, 940, 0);
        DGRBP::Connect(RowName->GetReturnValuePin(), GetRow->GetRowNamePin());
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

        // Effective alcohol: if bAlcoholFollowsBartender -> Clamp(FamCurrentAlcohol, -99, 99), else Row.Alcohol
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

        // Map AdditionalSpecialSkill string ("DA_SkillItemV2_0004".."0010") -> int ID 4..10 (or 0)
        // Right(4) -> Conv_StringToInt works cleanly for "DA_SkillItemV2_0008" -> "0008" -> 8, "" -> 0!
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
        DGRBP::Exec(GetRow, Res, GetRow->GetRowNotFoundPin()->PinName);
    }

    // -----------------------------------------------------------------------
    // 6. SelectDeckTemplate(Roll0to99: int) -> (StrongCount: int, WeakCount: int)
    //    Reads live DT_DGR_DeckTemplates (DA_DeckTemplate00..03: 60% 3S+3W, 40% 4S+2W)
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
            int32 BaseX = 320 + i * 1100;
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

            UK2Node_VariableGet* GetAcc = DGRBP::AddLocalVarGet(G, G, TEXT("L_Acc"), BaseX + 580, 120);
            UEdGraphPin* NewAcc = IntOp(G, TEXT("Add_IntInt"), GetAcc->FindPin(TEXT("L_Acc")), PRate, nullptr, BaseX + 740, 140);
            UK2Node_VariableSet* SetAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Acc"), BaseX + 900, 80);
            DGRBP::Connect(NewAcc, SetAcc->FindPin(TEXT("L_Acc")));
            DGRBP::Exec(GetR, SetAcc, GetR->GetThenPin()->PinName);

            UEdGraphPin* Hit = IntOp(G, TEXT("Less_IntInt"), SafeRoll, SetAcc->FindPin(TEXT("Output_Get")), nullptr, BaseX + 900, 220);
            UK2Node_IfThenElse* BrHit = DGRBP::AddBranch(G, BaseX + 1060, 80);
            DGRBP::Exec(SetAcc, BrHit);
            DGRBP::Connect(Hit, BrHit->GetConditionPin());

            UK2Node_VariableSet* SetS = DGRBP::AddLocalVarSet(G, G, TEXT("L_S"), BaseX + 1220, 20);
            DGRBP::Connect(PS, SetS->FindPin(TEXT("L_S")));
            DGRBP::Exec(BrHit, SetS, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetW = DGRBP::AddLocalVarSet(G, G, TEXT("L_W"), BaseX + 1220, 100);
            DGRBP::Connect(PW, SetW->FindPin(TEXT("L_W")));
            DGRBP::Exec(SetS, SetW);

            UK2Node_VariableSet* SetPk = DGRBP::AddLocalVarSet(G, G, TEXT("L_Picked"), BaseX + 1220, 180);
            SetPk->FindPin(TEXT("L_Picked"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetW, SetPk);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BaseX + 1380, 0);
            DGRBP::Exec(BrNotP, Merge, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(GetR, Merge, GetR->GetRowNotFoundPin()->PinName);
            DGRBP::Exec(BrHit, Merge, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetPk, Merge);
            Prev = Merge;
        }

        UK2Node_VariableSet* StoreS = DGRBP::AddVarSet(G, TEXT("CurrentTemplateStrong"), 4800, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_S"), 4600, 120)->FindPin(TEXT("L_S")), StoreS->FindPin(TEXT("CurrentTemplateStrong")));
        DGRBP::Exec(Prev, StoreS, TEXT("then_0"));

        UK2Node_VariableSet* StoreW = DGRBP::AddVarSet(G, TEXT("CurrentTemplateWeak"), 5060, 0);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_W"), 4860, 120)->FindPin(TEXT("L_W")), StoreW->FindPin(TEXT("CurrentTemplateWeak")));
        DGRBP::Exec(StoreS, StoreW);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 5340, 0);
        UEdGraphPin* OutS = Res->CreateUserDefinedPin(TEXT("StrongCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutW = Res->CreateUserDefinedPin(TEXT("WeakCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(StoreS->FindPin(TEXT("Output_Get")), OutS);
        DGRBP::Connect(StoreW->FindPin(TEXT("Output_Get")), OutW);
        DGRBP::Exec(StoreW, Res);
    }

    // -----------------------------------------------------------------------
    // 7. ApplyDrinkTransformRules(SourceDrinkID, ActiveTrickA, ActiveTrickB, RollA, RollB, RollMain1, RollMain2) -> ResultDrinkID: int
    //    Sequential first-match-wins walk:
    //      1) ActiveTrickA AdditionalTransformRules
    //      2) ActiveTrickB AdditionalTransformRules
    //         - 0003 (Chaser): Any != 30 -> 30 (30%) [blocked if SuddenDeath 0008]
    //         - 0004 (Hellspiritus): Strong (!=40) -> 40 (20%); Source==10 -> 40 (100%)
    //         - 0006 (Astarquila): Source==20 -> 120 (100%, requires 120 unlocked)
    //         - 0011 (Armageddon): Strong (!=40) -> 40 (100%); Weak (!=30) -> 30 (100%, blocked if 0008)
    //      3) MainGameRule.DrinkTransformRules:
    //         - 10 -> 30 (30%, requires 30 unlocked or 0003 temp drawable; blocked if 0008)
    //         - 10 -> 40 (100%, requires 40 unlocked or 0008 temp drawable)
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

        // Helper: is source Strong? Strong IDs are 20, 40, 80, 90, 100, 110 (base Alcohol >= 4)
        UEdGraphPin* Is20 = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, nullptr, TEXT("20"), 220, 100);
        UEdGraphPin* Is40 = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, nullptr, TEXT("40"), 220, 150);
        UEdGraphPin* Ge80 = IntOp(G, TEXT("GreaterEqual_IntInt"), InSrc, nullptr, TEXT("80"), 220, 200);
        UEdGraphPin* Le110 = IntOp(G, TEXT("LessEqual_IntInt"), InSrc, nullptr, TEXT("110"), 220, 250);
        UEdGraphPin* Is80_110 = IntOp(G, TEXT("BooleanAND"), Ge80, Le110, nullptr, 400, 220);
        UEdGraphPin* IsStrong = IntOp(G, TEXT("BooleanOR"), IntOp(G, TEXT("BooleanOR"), Is20, Is40, nullptr, 400, 120), Is80_110, nullptr, 580, 160);
        UK2Node_CallFunction* IsWeak = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 760, 160);
        DGRBP::Connect(IsStrong, IsWeak->FindPin(TEXT("A")));

        UEdGraphPin* Is10 = IntOp(G, TEXT("EqualEqual_IntInt"), InSrc, nullptr, TEXT("10"), 220, 320);
        UEdGraphPin* Ne30 = IntOp(G, TEXT("NotEqual_IntInt"), InSrc, nullptr, TEXT("30"), 220, 380);
        UEdGraphPin* Ne40 = IntOp(G, TEXT("NotEqual_IntInt"), InSrc, nullptr, TEXT("40"), 220, 440);

        // SuddenDeath (0008) active?
        UEdGraphPin* SuddenDeath = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("8"), 220, 520),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("8"), 220, 580), nullptr, 420, 540);
        UK2Node_CallFunction* NotSD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 600, 540);
        DGRBP::Connect(SuddenDeath, NotSD->FindPin(TEXT("A")));

        // Chaser (0003) active -> Water temporarily drawable
        UEdGraphPin* HasChaser = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("3"), 220, 660),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("3"), 220, 720), nullptr, 420, 680);

        // Unlocked checks for 30, 40, 120
        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 220, 820);
        auto CheckUnl = [&](const TCHAR* IDStr, int32 Y) {
            UK2Node_CallArrayFunction* C = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), 420, Y);
            DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), C->FindPin(TEXT("TargetArray")));
            C->FindPin(TEXT("ItemToFind"))->DefaultValue = IDStr;
            return C->GetReturnValuePin();
        };
        UEdGraphPin* Unl30 = CheckUnl(TEXT("30"), 800);
        UEdGraphPin* Unl40 = CheckUnl(TEXT("40"), 880);
        UEdGraphPin* Unl120 = CheckUnl(TEXT("120"), 960);

        // Evaluate single trick transform -> returns transformed ID or 0 if no match
        auto EvalTrick = [&](UEdGraphPin* TPin, UEdGraphPin* RPin, int32 BaseX) -> UEdGraphPin* {
            // 0003: Any != 30 & !SD & R < 30 -> 30
            UEdGraphPin* IsT3 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("3"), BaseX, 100);
            UEdGraphPin* RLt30 = IntOp(G, TEXT("Less_IntInt"), RPin, nullptr, TEXT("30"), BaseX, 160);
            UEdGraphPin* Hit3 = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsT3, Ne30, nullptr, BaseX + 180, 100),
                IntOp(G, TEXT("BooleanAND"), NotSD->GetReturnValuePin(), RLt30, nullptr, BaseX + 180, 160), nullptr, BaseX + 360, 120);

            // 0004: (Strong & !=40 & R < 20) || (Src==10 & R < 100) -> 40
            UEdGraphPin* IsT4 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("4"), BaseX, 240);
            UEdGraphPin* RLt20 = IntOp(G, TEXT("Less_IntInt"), RPin, nullptr, TEXT("20"), BaseX, 300);
            UEdGraphPin* T4Strong = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsStrong, Ne40, nullptr, BaseX + 180, 240), RLt20, nullptr, BaseX + 360, 260);
            UEdGraphPin* Hit4 = IntOp(G, TEXT("BooleanAND"), IsT4,
                IntOp(G, TEXT("BooleanOR"), T4Strong, Is10, nullptr, BaseX + 540, 260), nullptr, BaseX + 720, 260);

            // 0006: Src == 20 & Unl120 -> 120 (100%)
            UEdGraphPin* IsT6 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("6"), BaseX, 380);
            UEdGraphPin* Hit6 = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), IsT6, Is20, nullptr, BaseX + 180, 380), Unl120, nullptr, BaseX + 360, 380);

            // 0011: Strong & !=40 -> 40; Weak & !=30 & !SD -> 30
            UEdGraphPin* IsT11 = IntOp(G, TEXT("EqualEqual_IntInt"), TPin, nullptr, TEXT("11"), BaseX, 460);
            UEdGraphPin* Hit11S = IntOp(G, TEXT("BooleanAND"), IsT11,
                IntOp(G, TEXT("BooleanAND"), IsStrong, Ne40, nullptr, BaseX + 180, 460), nullptr, BaseX + 360, 460);
            UEdGraphPin* Hit11W = IntOp(G, TEXT("BooleanAND"), IsT11,
                IntOp(G, TEXT("BooleanAND"),
                    IntOp(G, TEXT("BooleanAND"), IsWeak->GetReturnValuePin(), Ne30, nullptr, BaseX + 180, 520),
                    NotSD->GetReturnValuePin(), nullptr, BaseX + 360, 520), nullptr, BaseX + 540, 520);

            UEdGraphPin* R1 = SelInt(G, Hit11W, nullptr, TEXT("30"), nullptr, TEXT("0"), BaseX + 760, 520);
            UEdGraphPin* R2 = SelInt(G, Hit11S, nullptr, TEXT("40"), R1, nullptr, BaseX + 940, 460);
            UEdGraphPin* R3 = SelInt(G, Hit6, nullptr, TEXT("120"), R2, nullptr, BaseX + 1120, 380);
            UEdGraphPin* R4 = SelInt(G, Hit4, nullptr, TEXT("40"), R3, nullptr, BaseX + 1300, 260);
            return SelInt(G, Hit3, nullptr, TEXT("30"), R4, nullptr, BaseX + 1480, 160);
        };

        UEdGraphPin* ResA = EvalTrick(InTA, InRA, 960);
        UEdGraphPin* ResB = EvalTrick(InTB, InRB, 2600);

        // MainGameRule Rule 1: Src==10 && !SD && (Unl30 || HasChaser) && RollMain1 < 30 -> 30
        UEdGraphPin* Can30 = IntOp(G, TEXT("BooleanAND"), NotSD->GetReturnValuePin(),
            IntOp(G, TEXT("BooleanOR"), Unl30, HasChaser, nullptr, 4300, 200), nullptr, 4480, 200);
        UEdGraphPin* HitM1 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), Is10, Can30, nullptr, 4660, 200),
            IntOp(G, TEXT("Less_IntInt"), InRM1, nullptr, TEXT("30"), 4480, 280), nullptr, 4840, 220);

        // MainGameRule Rule 2: Src==10 && (Unl40 || SuddenDeath) && RollMain2 < 100 -> 40
        UEdGraphPin* Can40 = IntOp(G, TEXT("BooleanOR"), Unl40, SuddenDeath, nullptr, 4300, 380);
        UEdGraphPin* HitM2 = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), Is10, Can40, nullptr, 4660, 380),
            IntOp(G, TEXT("Less_IntInt"), InRM2, nullptr, TEXT("100"), 4480, 440), nullptr, 4840, 400);

        // Priority: ResA > 0 -> ResA; else ResB > 0 -> ResB; else HitM1 -> 30; else HitM2 -> 40; else InSrc
        UEdGraphPin* AfterM2 = SelInt(G, HitM2, nullptr, TEXT("40"), InSrc, nullptr, 5040, 380);
        UEdGraphPin* AfterM1 = SelInt(G, HitM1, nullptr, TEXT("30"), AfterM2, nullptr, 5220, 280);
        UEdGraphPin* AfterB = SelInt(G, IntOp(G, TEXT("Greater_IntInt"), ResB, nullptr, TEXT("0"), 5220, 180),
                                     ResB, nullptr, AfterM1, nullptr, 5400, 200);
        UEdGraphPin* FinalID = SelInt(G, IntOp(G, TEXT("Greater_IntInt"), ResA, nullptr, TEXT("0"), 5400, 100),
                                      ResA, nullptr, AfterB, nullptr, 5580, 120);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 5800, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("ResultDrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalID, OutID);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 8. PickDrinkForCategory(bWantStrong: bool, bIgnoreBaseMinRate: bool) -> DrinkID: int
    //    Uses BPFL_DGR_BattleMath::CalcBaseDrinkRate + BoostedSpecialDrinkIDs (weight 2 vs 1)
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

        // Default base drink: 10 if Weak; if Strong: 20 (or 50/50 20 vs 40 when SuddenDeath makes 0040 temporarily drawable)
        UK2Node_CallFunction* RndSD = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomBool"), -180, 220);
        UEdGraphPin* Pick40 = IntOp(G, TEXT("BooleanAND"), InSuddenDeath, RndSD->GetReturnValuePin(), nullptr, -40, 220);
        UEdGraphPin* StrongBase = SelInt(G, Pick40, nullptr, TEXT("40"), nullptr, TEXT("20"), 40, 220);
        UK2Node_VariableSet* SetBase = DGRBP::AddLocalVarSet(G, G, TEXT("L_Result"), 220, 0);
        DGRBP::Connect(SelInt(G, InStrong, StrongBase, nullptr, nullptr, TEXT("10"), 140, 140), SetBase->FindPin(TEXT("L_Result")));
        DGRBP::Exec(Entry, SetBase);

        // Gather unlocked specials for this category: Strong = {80,90,100,110}, Weak = {50,60,70}
        UK2Node_VariableGet* GetUnl = DGRBP::AddVarGet(G, TEXT("UnlockedDrinkIDs"), 200, 320);
        UK2Node_VariableGet* GetBst = DGRBP::AddVarGet(G, TEXT("BoostedSpecialDrinkIDs"), 200, 400);
        UK2Node_VariableGet* GetCands = DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), 200, 480);
        UK2Node_VariableGet* GetCWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CandWeights"), 200, 540);

        struct FCandDef { int32 ID; bool bStrong; };
        const FCandDef AllSpecs[7] = { {50, false}, {60, false}, {70, false}, {80, true}, {90, true}, {100, true}, {110, true} };
        UEdGraphNode* Prev = SetBase;
        for (int32 i = 0; i < 7; ++i) {
            int32 BX = 500 + i * 760;
            UEdGraphPin* CatMatch = AllSpecs[i].bStrong
                ? InStrong
                : [&]() {
                    UK2Node_CallFunction* NotS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), BX, 240);
                    DGRBP::Connect(InStrong, NotS->FindPin(TEXT("A")));
                    return NotS->GetReturnValuePin();
                }();
            UK2Node_CallArrayFunction* HasU = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), BX, 320);
            DGRBP::Connect(GetUnl->FindPin(TEXT("UnlockedDrinkIDs")), HasU->FindPin(TEXT("TargetArray")));
            HasU->FindPin(TEXT("ItemToFind"))->DefaultValue = FString::FromInt(AllSpecs[i].ID);
            UEdGraphPin* Elig = IntOp(G, TEXT("BooleanAND"), CatMatch, HasU->GetReturnValuePin(), nullptr, BX + 220, 280);

            UK2Node_IfThenElse* BrE = DGRBP::AddBranch(G, BX + 380, 0);
            DGRBP::Exec(Prev, BrE, Prev == SetBase ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));
            DGRBP::Connect(Elig, BrE->GetConditionPin());

            UK2Node_CallArrayFunction* HasB = DGRBP::AddArrayCall(G, TEXT("Array_Contains"), BX + 380, 400);
            DGRBP::Connect(GetBst->FindPin(TEXT("BoostedSpecialDrinkIDs")), HasB->FindPin(TEXT("TargetArray")));
            HasB->FindPin(TEXT("ItemToFind"))->DefaultValue = FString::FromInt(AllSpecs[i].ID);
            UEdGraphPin* W = SelInt(G, HasB->GetReturnValuePin(), nullptr, TEXT("2"), nullptr, TEXT("1"), BX + 580, 400);

            UK2Node_CallArrayFunction* AddId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 560, -80);
            DGRBP::Connect(GetCands->FindPin(TEXT("L_CandIDs")), AddId->FindPin(TEXT("TargetArray")));
            AddId->FindPin(TEXT("NewItem"))->DefaultValue = FString::FromInt(AllSpecs[i].ID);
            DGRBP::Exec(BrE, AddId, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* AddW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 560, 40);
            DGRBP::Connect(GetCWs->FindPin(TEXT("L_CandWeights")), AddW->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(W, AddW->FindPin(TEXT("NewItem")));
            DGRBP::Exec(AddId, AddW);

            UK2Node_VariableGet* GetTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), BX + 560, 180);
            UK2Node_VariableSet* SetTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_TotalW"), BX + 560, 120);
            DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GetTW->FindPin(TEXT("L_TotalW")), W, nullptr, BX + 740, 180), SetTW->FindPin(TEXT("L_TotalW")));
            DGRBP::Exec(AddW, SetTW);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BX + 720, 0);
            DGRBP::Exec(BrE, Merge, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetTW, Merge);
            Prev = Merge;
        }

        // Check if L_CandIDs.Num() > 0 and RandInt(0..99) >= CalcBaseDrinkRate(Num, bIgnoreBaseMinRate)
        int32 EndX = 5900;
        UK2Node_CallArrayFunction* LenC = DGRBP::AddArrayCall(G, TEXT("Array_Length"), EndX, 160);
        DGRBP::Connect(GetCands->FindPin(TEXT("L_CandIDs")), LenC->FindPin(TEXT("TargetArray")));

        UK2Node_CallFunction* CallRate = DGRBP::AddCall(G, MathClass, TEXT("CalcBaseDrinkRate"), EndX + 200, 0);
        DGRBP::Connect(LenC->GetReturnValuePin(), CallRate->FindPin(TEXT("UnlockedSpecialCount")));
        DGRBP::Connect(InIgnMin, CallRate->FindPin(TEXT("bIgnoreBaseDrinkMinRate")));
        DGRBP::Exec(Prev, CallRate, TEXT("then_0"));

        UK2Node_CallFunction* Rand100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), EndX + 200, 300);
        Rand100->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        Rand100->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");

        UEdGraphPin* HasCand = IntOp(G, TEXT("Greater_IntInt"), LenC->GetReturnValuePin(), nullptr, TEXT("0"), EndX + 460, 120);
        UEdGraphPin* PickSpec = IntOp(G, TEXT("GreaterEqual_IntInt"), Rand100->GetReturnValuePin(), CallRate->FindPin(TEXT("ReturnValue")), nullptr, EndX + 460, 220);
        UEdGraphPin* DoSpec = IntOp(G, TEXT("BooleanAND"), HasCand, PickSpec, nullptr, EndX + 640, 160);

        UK2Node_IfThenElse* BrSpec = DGRBP::AddBranch(G, EndX + 820, 0);
        DGRBP::Exec(CallRate, BrSpec);
        DGRBP::Connect(DoSpec, BrSpec->GetConditionPin());

        // Weighted pick from L_CandIDs / L_CandWeights
        UK2Node_VariableGet* GetTW2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), EndX + 820, 200);
        UEdGraphPin* MaxR = IntOp(G, TEXT("Subtract_IntInt"), GetTW2->FindPin(TEXT("L_TotalW")), nullptr, TEXT("1"), EndX + 980, 200);
        UK2Node_CallFunction* RandW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), EndX + 1140, 200);
        RandW->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(MaxR, RandW->FindPin(TEXT("Max")));

        UK2Node_VariableSet* SetRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_Roll"), EndX + 1360, -80);
        DGRBP::Connect(RandW->GetReturnValuePin(), SetRoll->FindPin(TEXT("L_Roll")));
        DGRBP::Exec(BrSpec, SetRoll, UEdGraphSchema_K2::PN_Then);

        // Loop over L_CandIDs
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

        // Return L_Result
        UK2Node_FunctionResult* Res = AddFuncResult(G, EndX + 3460, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Result"), EndX + 3260, 120)->FindPin(TEXT("L_Result")), OutID);
        DGRBP::Exec(BrSpec, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetResSpec, Res);
    }

    // -----------------------------------------------------------------------
    // 8b. InitRoundDrinkDeck(Roll0to99: int) -> (StrongCount: int, WeakCount: int)
    //     Selects DA_DeckTemplate00..03 (6 bottles: 3S+3W / 4S+2W / 5S+1W / 6S+0W)
    //     and populates RoundDeckStrongPool & RoundDeckWeakPool for the round.
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("InitRoundDrinkDeck"), Entry);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll0to99"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_S"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_W"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("3"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_I"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* CallTpl = DGRBP::AddSelfCall(G, TEXT("SelectDeckTemplate"), 220, 0);
        DGRBP::Connect(InRoll, CallTpl->FindPin(TEXT("Roll0to99")));
        DGRBP::Exec(Entry, CallTpl);

        UK2Node_VariableSet* SetS = DGRBP::AddLocalVarSet(G, G, TEXT("L_S"), 520, 0);
        DGRBP::Connect(CallTpl->FindPin(TEXT("StrongCount")), SetS->FindPin(TEXT("L_S")));
        UK2Node_VariableSet* SetW = DGRBP::AddLocalVarSet(G, G, TEXT("L_W"), 760, 0);
        DGRBP::Connect(CallTpl->FindPin(TEXT("WeakCount")), SetW->FindPin(TEXT("L_W")));

        UK2Node_CallArrayFunction* ClrS = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1020, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckStrongPool"), 860, 140)->FindPin(TEXT("RoundDeckStrongPool")), ClrS->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* ClrW = DGRBP::AddArrayCall(G, TEXT("Array_Clear"), 1260, 0);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckWeakPool"), 1100, 140)->FindPin(TEXT("RoundDeckWeakPool")), ClrW->FindPin(TEXT("TargetArray")));

        DGRBP::Exec(CallTpl, SetS); DGRBP::Exec(SetS, SetW); DGRBP::Exec(SetW, ClrS); DGRBP::Exec(ClrS, ClrW);

        // Fill RoundDeckStrongPool (L_S times)
        UK2Node_VariableSet* InitI1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 1500, 0);
        InitI1->FindPin(TEXT("L_I"))->DefaultValue = TEXT("0");
        DGRBP::Exec(ClrW, InitI1);

        UEdGraphPin* Cond1 = IntOp(G, TEXT("Less_IntInt"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 1680, 140)->FindPin(TEXT("L_I")),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_S"), 1680, 200)->FindPin(TEXT("L_S")), nullptr, 1860, 160);
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 2040, 0);
        DGRBP::Exec(InitI1, Br1);
        DGRBP::Connect(Cond1, Br1->GetConditionPin());

        UK2Node_CallFunction* PickS = DGRBP::AddSelfCall(G, TEXT("PickDrinkForCategory"), 2280, -60);
        PickS->FindPin(TEXT("bWantStrong"))->DefaultValue = TEXT("true");
        PickS->FindPin(TEXT("bIgnoreBaseMinRate"))->DefaultValue = TEXT("false");
        PickS->FindPin(TEXT("bSuddenDeath"))->DefaultValue = TEXT("false");
        UK2Node_CallArrayFunction* AddS = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 2600, -60);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckStrongPool"), 2440, 100)->FindPin(TEXT("RoundDeckStrongPool")), AddS->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(PickS->FindPin(TEXT("DrinkID")), AddS->FindPin(TEXT("NewItem")));
        UK2Node_VariableSet* IncI1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 2860, -60);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 2680, 140)->FindPin(TEXT("L_I")), nullptr, TEXT("1"), 2820, 140), IncI1->FindPin(TEXT("L_I")));
        DGRBP::Exec(Br1, PickS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(PickS, AddS); DGRBP::Exec(AddS, IncI1); DGRBP::Exec(IncI1, Br1);

        // Fill RoundDeckWeakPool (L_W times)
        UK2Node_VariableSet* InitI2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 2280, 320);
        InitI2->FindPin(TEXT("L_I"))->DefaultValue = TEXT("0");
        DGRBP::Exec(Br1, InitI2, UEdGraphSchema_K2::PN_Else);

        UEdGraphPin* Cond2 = IntOp(G, TEXT("Less_IntInt"),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 2460, 460)->FindPin(TEXT("L_I")),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_W"), 2460, 520)->FindPin(TEXT("L_W")), nullptr, 2640, 480);
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 2820, 320);
        DGRBP::Exec(InitI2, Br2);
        DGRBP::Connect(Cond2, Br2->GetConditionPin());

        UK2Node_CallFunction* PickW = DGRBP::AddSelfCall(G, TEXT("PickDrinkForCategory"), 3060, 260);
        PickW->FindPin(TEXT("bWantStrong"))->DefaultValue = TEXT("false");
        PickW->FindPin(TEXT("bIgnoreBaseMinRate"))->DefaultValue = TEXT("false");
        PickW->FindPin(TEXT("bSuddenDeath"))->DefaultValue = TEXT("false");
        UK2Node_CallArrayFunction* AddW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), 3380, 260);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckWeakPool"), 3220, 420)->FindPin(TEXT("RoundDeckWeakPool")), AddW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(PickW->FindPin(TEXT("DrinkID")), AddW->FindPin(TEXT("NewItem")));
        UK2Node_VariableSet* IncI2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_I"), 3640, 260);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), DGRBP::AddLocalVarGet(G, G, TEXT("L_I"), 3460, 460)->FindPin(TEXT("L_I")), nullptr, TEXT("1"), 3600, 460), IncI2->FindPin(TEXT("L_I")));
        DGRBP::Exec(Br2, PickW, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(PickW, AddW); DGRBP::Exec(AddW, IncI2); DGRBP::Exec(IncI2, Br2);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3200, 620);
        UEdGraphPin* OutS = Res->CreateUserDefinedPin(TEXT("StrongCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OutW = Res->CreateUserDefinedPin(TEXT("WeakCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_S"), 3000, 680)->FindPin(TEXT("L_S")), OutS);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_W"), 3000, 740)->FindPin(TEXT("L_W")), OutW);
        DGRBP::Exec(Br2, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 8c. PickDrinkFromRoundDeck(bWantStrong: bool, bSuddenDeath: bool) -> DrinkID: int
    //     Draws from RoundDeckStrongPool / RoundDeckWeakPool (DA_DeckTemplate00..03).
    //     Falls back to StrongPool if WeakPool is empty (6S+0W template), or PickDrinkForCategory
    //     when SuddenDeath is active or round deck has not been initialized yet.
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("PickDrinkFromRoundDeck"), Entry);
        UEdGraphPin* InStrong = Entry->CreateUserDefinedPin(TEXT("bWantStrong"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UEdGraphPin* InSD = Entry->CreateUserDefinedPin(TEXT("bSuddenDeath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Res"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));

        UK2Node_FunctionResult* Res = AddFuncResult(G, 3400, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Res"), 3200, 140)->FindPin(TEXT("L_Res")), OutID);

        UK2Node_CallArrayFunction* LenS = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 260, 140);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckStrongPool"), 80, 140)->FindPin(TEXT("RoundDeckStrongPool")), LenS->FindPin(TEXT("TargetArray")));
        UK2Node_CallArrayFunction* LenW = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 260, 220);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckWeakPool"), 80, 220)->FindPin(TEXT("RoundDeckWeakPool")), LenW->FindPin(TEXT("TargetArray")));
        UEdGraphPin* HasS = IntOp(G, TEXT("Greater_IntInt"), LenS->GetReturnValuePin(), nullptr, TEXT("0"), 460, 140);
        UEdGraphPin* HasW = IntOp(G, TEXT("Greater_IntInt"), LenW->GetReturnValuePin(), nullptr, TEXT("0"), 460, 220);
        UEdGraphPin* HasAnyPool = IntOp(G, TEXT("BooleanOR"), HasS, HasW, nullptr, 640, 180);

        // If SuddenDeath || !HasAnyPool -> fallback to PickDrinkForCategory
        UK2Node_CallFunction* NotPool = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 780, 220);
        DGRBP::Connect(HasAnyPool, NotPool->FindPin(TEXT("A")));
        UEdGraphPin* UseFallback = IntOp(G, TEXT("BooleanOR"), InSD, NotPool->GetReturnValuePin(), nullptr, 960, 180);
        UK2Node_IfThenElse* BrFB = DGRBP::AddBranch(G, 1140, 0);
        DGRBP::Exec(Entry, BrFB);
        DGRBP::Connect(UseFallback, BrFB->GetConditionPin());

        UK2Node_CallFunction* CallFB = DGRBP::AddSelfCall(G, TEXT("PickDrinkForCategory"), 1380, -180);
        DGRBP::Connect(InStrong, CallFB->FindPin(TEXT("bWantStrong")));
        CallFB->FindPin(TEXT("bIgnoreBaseMinRate"))->DefaultValue = TEXT("false");
        DGRBP::Connect(InSD, CallFB->FindPin(TEXT("bSuddenDeath")));
        UK2Node_VariableSet* SetFB = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 1720, -180);
        DGRBP::Connect(CallFB->FindPin(TEXT("DrinkID")), SetFB->FindPin(TEXT("L_Res")));
        DGRBP::Exec(BrFB, CallFB, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallFB, SetFB); DGRBP::Exec(SetFB, Res);

        // Else: use StrongPool if (bWantStrong && HasS) || (!HasW && HasS), else WeakPool
        UK2Node_CallFunction* NotW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1260, 240);
        DGRBP::Connect(HasW, NotW->FindPin(TEXT("A")));
        UEdGraphPin* PickStrongPool = IntOp(G, TEXT("BooleanAND"), HasS,
            IntOp(G, TEXT("BooleanOR"), InStrong, NotW->GetReturnValuePin(), nullptr, 1440, 200), nullptr, 1620, 180);
        UK2Node_IfThenElse* BrSP = DGRBP::AddBranch(G, 1800, 80);
        DGRBP::Exec(BrFB, BrSP, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(PickStrongPool, BrSP->GetConditionPin());

        // StrongPool pick (cached L_Idx)
        UK2Node_CallFunction* RndS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 2020, 120);
        RndS->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(IntOp(G, TEXT("Subtract_IntInt"), LenS->GetReturnValuePin(), nullptr, TEXT("1"), 1840, 280), RndS->FindPin(TEXT("Max")));
        UK2Node_VariableSet* CacheIS = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2260, 20);
        DGRBP::Connect(RndS->GetReturnValuePin(), CacheIS->FindPin(TEXT("L_Idx")));
        UK2Node_CallArrayFunction* GetS = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2480, 120);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckStrongPool"), 2300, 160)->FindPin(TEXT("RoundDeckStrongPool")), GetS->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2300, 220)->FindPin(TEXT("L_Idx")), GetS->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetRS = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 2700, 20);
        DGRBP::Connect(GetS->FindPin(TEXT("Item")), SetRS->FindPin(TEXT("L_Res")));
        DGRBP::Exec(BrSP, CacheIS, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CacheIS, SetRS); DGRBP::Exec(SetRS, Res);

        // WeakPool pick (cached L_Idx)
        UK2Node_CallFunction* RndW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 2020, 420);
        RndW->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(IntOp(G, TEXT("Subtract_IntInt"), LenW->GetReturnValuePin(), nullptr, TEXT("1"), 1840, 460), RndW->FindPin(TEXT("Max")));
        UK2Node_VariableSet* CacheIW = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2260, 340);
        DGRBP::Connect(RndW->GetReturnValuePin(), CacheIW->FindPin(TEXT("L_Idx")));
        UK2Node_CallArrayFunction* GetW = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2480, 420);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("RoundDeckWeakPool"), 2300, 460)->FindPin(TEXT("RoundDeckWeakPool")), GetW->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 2300, 520)->FindPin(TEXT("L_Idx")), GetW->FindPin(TEXT("Index")));
        UK2Node_VariableSet* SetRW = DGRBP::AddLocalVarSet(G, G, TEXT("L_Res"), 2700, 340);
        DGRBP::Connect(GetW->FindPin(TEXT("Item")), SetRW->FindPin(TEXT("L_Res")));
        DGRBP::Exec(BrSP, CacheIW, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CacheIW, SetRW); DGRBP::Exec(SetRW, Res);
    }

    // -----------------------------------------------------------------------
    // 9. GenerateBoard3Glasses(FamCurrentAlcohol, ActiveTrickA, ActiveTrickB, CoinMult1, CoinMult2)
    //    -> (ID0, ID1, ID2, Alc0, Alc1, Alc2, SpecialCount, DeckBonus)
    //    Patterns: 45% 1S+2W, 45% 2S+1W, 5% 0S+3W, 5% 3S+0W (or 3S+0W if SuddenDeath 0008)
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
        DGRBP::AddLocalVariable(BP, G, TEXT("L_PatRoll"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_ID2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("10"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc0"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Alc2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SpecCnt"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // SuddenDeath (0008) forces 3S+0W
        UEdGraphPin* IsSD = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTA, nullptr, TEXT("8"), 200, 160),
            IntOp(G, TEXT("EqualEqual_IntInt"), InTB, nullptr, TEXT("8"), 200, 220), nullptr, 380, 180);
        // Cache pure RNG into L_PatRoll before comparisons so Kismet VM evaluates it exactly once (45/45/5/5%)
        UK2Node_CallFunction* PatRoll = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), 200, 300);
        PatRoll->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        PatRoll->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");
        UK2Node_VariableSet* CachePat = DGRBP::AddLocalVarSet(G, G, TEXT("L_PatRoll"), 420, 0);
        DGRBP::Connect(PatRoll->GetReturnValuePin(), CachePat->FindPin(TEXT("L_PatRoll")));
        DGRBP::Exec(Entry, CachePat);

        UEdGraphPin* PatPin = DGRBP::AddLocalVarGet(G, G, TEXT("L_PatRoll"), 200, 380)->FindPin(TEXT("L_PatRoll"));
        // <45 -> 1; <90 -> 2; <95 -> 0; else -> 3
        UEdGraphPin* S95 = SelInt(G, IntOp(G, TEXT("Less_IntInt"), PatPin, nullptr, TEXT("95"), 400, 420), nullptr, TEXT("0"), nullptr, TEXT("3"), 580, 420);
        UEdGraphPin* S90 = SelInt(G, IntOp(G, TEXT("Less_IntInt"), PatPin, nullptr, TEXT("90"), 400, 340), nullptr, TEXT("2"), S95, nullptr, 760, 360);
        UEdGraphPin* S45 = SelInt(G, IntOp(G, TEXT("Less_IntInt"), PatPin, nullptr, TEXT("45"), 400, 260), nullptr, TEXT("1"), S90, nullptr, 940, 300);
        UEdGraphPin* FinalStrong = SelInt(G, IsSD, nullptr, TEXT("3"), S45, nullptr, 1120, 240);

        UK2Node_VariableSet* SetSC = DGRBP::AddLocalVarSet(G, G, TEXT("L_StrongCount"), 1320, 0);
        DGRBP::Connect(FinalStrong, SetSC->FindPin(TEXT("L_StrongCount")));
        DGRBP::Exec(CachePat, SetSC);

        // Generate 3 slots (i = 0, 1, 2): bWantStrong = (i < L_StrongCount)
        const TCHAR* IDVars[3] = { TEXT("L_ID0"), TEXT("L_ID1"), TEXT("L_ID2") };
        const TCHAR* AlcVars[3] = { TEXT("L_Alc0"), TEXT("L_Alc1"), TEXT("L_Alc2") };
        UEdGraphNode* Prev = SetSC;
        for (int32 i = 0; i < 3; ++i) {
            int32 BX = 1600 + i * 1450;
            UK2Node_VariableGet* GetSC = DGRBP::AddLocalVarGet(G, G, TEXT("L_StrongCount"), BX, 160);
            UEdGraphPin* WantS = IntOp(G, TEXT("Greater_IntInt"), GetSC->FindPin(TEXT("L_StrongCount")), nullptr, *FString::FromInt(i), BX + 180, 160);

            UK2Node_CallFunction* Pick = DGRBP::AddSelfCall(G, TEXT("PickDrinkFromRoundDeck"), BX + 360, 0);
            DGRBP::Connect(WantS, Pick->FindPin(TEXT("bWantStrong")));
            DGRBP::Connect(IsSD, Pick->FindPin(TEXT("bSuddenDeath")));
            DGRBP::Exec(Prev, Pick);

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
        }

        // Store BoardDrinkIDs, BoardDrinkAlcohols, BoardSpecialCount, LastBoardDeckBonus
        int32 FX = 6100;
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
    // 10. GetLevelComboChance(Level: int) -> Chance: float (L1=0.0, L2=0.4, L3=0.7, L4+=1.0)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetLevelComboChance"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* Ge4 = IntOp(G, TEXT("GreaterEqual_IntInt"), InLvl, nullptr, TEXT("4"), 220, 100);
        UEdGraphPin* Eq3 = IntOp(G, TEXT("EqualEqual_IntInt"), InLvl, nullptr, TEXT("3"), 220, 180);
        UEdGraphPin* Eq2 = IntOp(G, TEXT("EqualEqual_IntInt"), InLvl, nullptr, TEXT("2"), 220, 260);
        UEdGraphPin* S2 = SelFloat(G, Eq2, nullptr, TEXT("0.4"), nullptr, TEXT("0.0"), 440, 240);
        UEdGraphPin* S3 = SelFloat(G, Eq3, nullptr, TEXT("0.7"), S2, nullptr, 620, 180);
        UEdGraphPin* S4 = SelFloat(G, Ge4, nullptr, TEXT("1.0"), S3, nullptr, 800, 120);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1020, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("Chance"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(S4, OutC);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 11. GetFamTrickBaseChangeCost(TrickID: int) -> BaseCost: int
    //     3->50; 1,2,4,7,8->100; 6,9,11,12,13,15,19->200; 14,17->300; 18/other->0
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFamTrickBaseChangeCost"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        auto Eq = [&](int32 V, int32 Y) { return IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, *FString::FromInt(V), 200, Y); };
        UEdGraphPin* Is50 = Eq(3, 60);
        UEdGraphPin* Is100 = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("BooleanOR"), IntOp(G, TEXT("BooleanOR"), Eq(1, 120), Eq(2, 160), nullptr, 380, 140),
                  IntOp(G, TEXT("BooleanOR"), Eq(4, 200), Eq(7, 240), nullptr, 380, 220), nullptr, 560, 180),
            Eq(8, 280), nullptr, 740, 200);
        UEdGraphPin* Is200A = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("BooleanOR"), Eq(6, 340), Eq(9, 380), nullptr, 380, 360),
            IntOp(G, TEXT("BooleanOR"), Eq(11, 420), Eq(12, 460), nullptr, 380, 440), nullptr, 560, 400);
        UEdGraphPin* Is200B = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("BooleanOR"), Eq(13, 500), Eq(15, 540), nullptr, 380, 520),
            Eq(19, 580), nullptr, 560, 540);
        UEdGraphPin* Is200 = IntOp(G, TEXT("BooleanOR"), Is200A, Is200B, nullptr, 740, 460);
        UEdGraphPin* Is300 = IntOp(G, TEXT("BooleanOR"), Eq(14, 640), Eq(17, 680), nullptr, 380, 660);

        UEdGraphPin* C1 = SelInt(G, Is300, nullptr, TEXT("300"), nullptr, TEXT("0"), 960, 480);
        UEdGraphPin* C2 = SelInt(G, Is200, nullptr, TEXT("200"), C1, nullptr, 1140, 380);
        UEdGraphPin* C3 = SelInt(G, Is100, nullptr, TEXT("100"), C2, nullptr, 1320, 260);
        UEdGraphPin* C4 = SelInt(G, Is50, nullptr, TEXT("50"), C3, nullptr, 1500, 140);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 1720, 0);
        UEdGraphPin* OutC = Res->CreateUserDefinedPin(TEXT("BaseCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(C4, OutC);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 12. IsFamTrickEligible(TrickID, FamCurrentAlcohol, FamAlcoholMax) -> bEligible: bool
    //     Filters disabled 5, 10, 16; 6 requires 120 unlocked & Fam% >= 50%; 7 requires >=2 specials
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("IsFamTrickEligible"), Entry);
        UEdGraphPin* InID = Entry->CreateUserDefinedPin(TEXT("TrickID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFCur = Entry->CreateUserDefinedPin(TEXT("FamCurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InFMax = Entry->CreateUserDefinedPin(TEXT("FamAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Elig"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));

        // Call IsDrinkUnlocked(120) and GetUnlockedSpecialCount(true)
        UK2Node_CallFunction* CallU120 = DGRBP::AddSelfCall(G, TEXT("IsDrinkUnlocked"), 240, 0);
        CallU120->FindPin(TEXT("DrinkID"))->DefaultValue = TEXT("120");
        DGRBP::Exec(Entry, CallU120);

        UK2Node_CallFunction* CallSpecCnt = DGRBP::AddSelfCall(G, TEXT("GetUnlockedSpecialCount"), 520, 0);
        CallSpecCnt->FindPin(TEXT("bIncludeAstarquila"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallU120, CallSpecCnt);

        // Disabled check: ID < 1 || ID > 19 || ID == 5 || ID == 10 || ID == 16
        UEdGraphPin* BadRange = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("Less_IntInt"), InID, nullptr, TEXT("1"), 200, 220),
            IntOp(G, TEXT("Greater_IntInt"), InID, nullptr, TEXT("19"), 200, 280), nullptr, 380, 240);
        UEdGraphPin* IsDis = IntOp(G, TEXT("BooleanOR"),
            IntOp(G, TEXT("BooleanOR"),
                IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, TEXT("5"), 200, 340),
                IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, TEXT("10"), 200, 400), nullptr, 380, 360),
            IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, TEXT("16"), 200, 460), nullptr, 560, 400);
        UEdGraphPin* Blocked = IntOp(G, TEXT("BooleanOR"), BadRange, IsDis, nullptr, 740, 300);

        // Trick 6 check: if ID==6 -> requires U120 && FMax > 0 && FCur*100 >= FMax*50
        UEdGraphPin* Is6 = IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, TEXT("6"), 740, 420);
        UEdGraphPin* PctOk = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("Greater_IntInt"), InFMax, nullptr, TEXT("0"), 740, 500),
            IntOp(G, TEXT("GreaterEqual_IntInt"),
                IntOp(G, TEXT("Multiply_IntInt"), InFCur, nullptr, TEXT("100"), 740, 560),
                IntOp(G, TEXT("Multiply_IntInt"), InFMax, nullptr, TEXT("50"), 740, 620), nullptr, 920, 580), nullptr, 1100, 540);
        UEdGraphPin* T6Ok = IntOp(G, TEXT("BooleanAND"), CallU120->FindPin(TEXT("bUnlocked")), PctOk, nullptr, 1280, 500);
        UK2Node_CallFunction* NotT6Ok = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 1460, 500);
        DGRBP::Connect(T6Ok, NotT6Ok->FindPin(TEXT("A")));
        UEdGraphPin* Fail6 = IntOp(G, TEXT("BooleanAND"), Is6, NotT6Ok->GetReturnValuePin(), nullptr, 1640, 460);

        // Trick 7 check: if ID==7 -> requires SpecCnt >= 2
        UEdGraphPin* Is7 = IntOp(G, TEXT("EqualEqual_IntInt"), InID, nullptr, TEXT("7"), 740, 720);
        UEdGraphPin* SpecLt2 = IntOp(G, TEXT("Less_IntInt"), CallSpecCnt->FindPin(TEXT("Count")), nullptr, TEXT("2"), 920, 720);
        UEdGraphPin* Fail7 = IntOp(G, TEXT("BooleanAND"), Is7, SpecLt2, nullptr, 1100, 720);

        UEdGraphPin* AnyFail = IntOp(G, TEXT("BooleanOR"), Blocked,
            IntOp(G, TEXT("BooleanOR"), Fail6, Fail7, nullptr, 1820, 560), nullptr, 2000, 420);
        UK2Node_CallFunction* FinalElig = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2180, 420);
        DGRBP::Connect(AnyFail, FinalElig->FindPin(TEXT("A")));

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2400, 0);
        UEdGraphPin* OutB = Res->CreateUserDefinedPin(TEXT("bEligible"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(FinalElig->GetReturnValuePin(), OutB);
        DGRBP::Exec(CallSpecCnt, Res);
    }

    // -----------------------------------------------------------------------
    // 13. SuggestFemmeRule(Level, FamCurrentAlcohol, FamAlcoholMax, ExcludeA, ExcludeB)
    //     -> (OutTrickA, OutTrickB, OutBaseChangeCost, bIsCombo)
    //     Exact level pools (L1..L4, L5+ uses L4), weights, FamAlcoholHalfDouble on 0014,
    //     ComboChance (0.0 / 0.4 / 0.7 / 1.0), fixed combos + RandomPair (70% cost).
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
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SIds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_SWs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_STotW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CAs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CBs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CCosts"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CWs"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float, nullptr, EPinContainerType::Array));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_CTotW"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_RollF"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_AccF"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_TmpB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // Effective pool level = Clamp(Level, 1, 4) (L5+ uses L4 pool)
        UEdGraphPin* PoolLvl = DGRBattleMath::MakeClampInt(G, InLvl, nullptr, TEXT("1"), nullptr, TEXT("4"), 200, 140);
        // HalfDouble factor for 0014: 2.0 if (2 * FamCur >= FamMax && FamMax > 0) else 1.0
        UEdGraphPin* HalfCond = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("Greater_IntInt"), InFMax, nullptr, TEXT("0"), 200, 240),
            IntOp(G, TEXT("GreaterEqual_IntInt"),
                IntOp(G, TEXT("Multiply_IntInt"), InFCur, nullptr, TEXT("2"), 200, 300),
                InFMax, nullptr, 380, 300), nullptr, 560, 260);
        UEdGraphPin* HalfMult = SelFloat(G, HalfCond, nullptr, TEXT("2.0"), nullptr, TEXT("1.0"), 740, 260);

        // Build eligible singles array for PoolLvl
        // All enabled tricks in any level pool (1,2,3,4,6,7,8,9,11,12,13,14,15,17,19)
        struct FSingleDef { int32 ID; float W1, W2, W3, W4; bool bHalfDbl; };
        const FSingleDef Singles[] = {
            {  1, 2.0f, 1.0f, 0.0f, 0.0f, false },
            {  2, 0.0f, 0.0f, 1.0f, 1.0f, false },
            {  3, 0.5f, 0.5f, 0.0f, 0.0f, false },
            {  4, 2.0f, 0.0f, 0.0f, 0.0f, false },
            {  6, 0.0f, 0.0f, 2.0f, 2.0f, false },
            {  7, 1.0f, 1.0f, 1.0f, 1.0f, false },
            {  8, 0.0f, 1.5f, 1.0f, 1.0f, false },
            {  9, 0.0f, 1.5f, 1.0f, 1.0f, false },
            { 11, 0.0f, 0.0f, 1.5f, 1.0f, false },
            { 12, 0.0f, 0.0f, 1.5f, 1.0f, false },
            { 13, 0.0f, 0.0f, 1.5f, 1.5f, false },
            { 14, 0.0f, 0.0f, 1.0f, 1.0f, true  },
            { 15, 0.0f, 0.0f, 0.0f, 1.5f, false },
            { 17, 0.0f, 0.0f, 0.0f, 1.5f, false },
            { 19, 0.0f, 1.5f, 1.5f, 1.5f, false },
        };
        const int32 NumSingles = UE_ARRAY_COUNT(Singles);

        UEdGraphPin* IsL1 = IntOp(G, TEXT("EqualEqual_IntInt"), PoolLvl, nullptr, TEXT("1"), 200, 420);
        UEdGraphPin* IsL2 = IntOp(G, TEXT("EqualEqual_IntInt"), PoolLvl, nullptr, TEXT("2"), 200, 470);
        UEdGraphPin* IsL3 = IntOp(G, TEXT("EqualEqual_IntInt"), PoolLvl, nullptr, TEXT("3"), 200, 520);
        UEdGraphPin* ExSingleMode = IntOp(G, TEXT("EqualEqual_IntInt"), InExB, nullptr, TEXT("0"), 200, 580);

        UK2Node_VariableGet* GSIds = DGRBP::AddLocalVarGet(G, G, TEXT("L_SIds"), 400, 620);
        UK2Node_VariableGet* GSWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_SWs"), 400, 680);

        UEdGraphNode* Prev = Entry;
        for (int32 i = 0; i < NumSingles; ++i) {
            int32 BX = 1000 + i * 900;
            const FSingleDef& S = Singles[i];
            UEdGraphPin* W34 = SelFloat(G, IsL3, nullptr, *FString::SanitizeFloat(S.W3), nullptr, *FString::SanitizeFloat(S.W4), BX, 200);
            UEdGraphPin* W234 = SelFloat(G, IsL2, nullptr, *FString::SanitizeFloat(S.W2), W34, nullptr, BX + 160, 200);
            UEdGraphPin* WRaw = SelFloat(G, IsL1, nullptr, *FString::SanitizeFloat(S.W1), W234, nullptr, BX + 320, 200);
            UEdGraphPin* WFinal = S.bHalfDbl ? FloatOp(G, TEXT("Multiply_FloatFloat"), WRaw, HalfMult, nullptr, BX + 480, 200) : WRaw;

            // Eligible if WFinal > 0 && IsFamTrickEligible(S.ID) && !(ExSingleMode && ExcludeA == S.ID)
            UK2Node_CallFunction* CallElig = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), BX + 180, 0);
            CallElig->FindPin(TEXT("TrickID"))->DefaultValue = FString::FromInt(S.ID);
            DGRBP::Connect(InFCur, CallElig->FindPin(TEXT("FamCurrentAlcohol")));
            DGRBP::Connect(InFMax, CallElig->FindPin(TEXT("FamAlcoholMax")));
            DGRBP::Exec(Prev, CallElig, Prev == Entry ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));

            UEdGraphPin* WGt0 = FloatOp(G, TEXT("Greater_FloatFloat"), WFinal, nullptr, TEXT("0.0"), BX + 480, 300);
            UEdGraphPin* IsExcl = IntOp(G, TEXT("BooleanAND"), ExSingleMode,
                IntOp(G, TEXT("EqualEqual_IntInt"), InExA, nullptr, *FString::FromInt(S.ID), BX + 320, 360), nullptr, BX + 480, 360);
            UK2Node_CallFunction* NotEx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), BX + 640, 360);
            DGRBP::Connect(IsExcl, NotEx->FindPin(TEXT("A")));

            UEdGraphPin* Keep = IntOp(G, TEXT("BooleanAND"),
                IntOp(G, TEXT("BooleanAND"), WGt0, CallElig->FindPin(TEXT("bEligible")), nullptr, BX + 640, 240),
                NotEx->GetReturnValuePin(), nullptr, BX + 780, 280);

            UK2Node_IfThenElse* BrK = DGRBP::AddBranch(G, BX + 520, 0);
            DGRBP::Exec(CallElig, BrK);
            DGRBP::Connect(Keep, BrK->GetConditionPin());

            UK2Node_CallArrayFunction* AddId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 720, -80);
            DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), AddId->FindPin(TEXT("TargetArray")));
            AddId->FindPin(TEXT("NewItem"))->DefaultValue = FString::FromInt(S.ID);
            DGRBP::Exec(BrK, AddId, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* AddW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 720, 20);
            DGRBP::Connect(GSWs->FindPin(TEXT("L_SWs")), AddW->FindPin(TEXT("TargetArray")));
            DGRBP::Connect(WFinal, AddW->FindPin(TEXT("NewItem")));
            DGRBP::Exec(AddId, AddW);

            UK2Node_VariableGet* GetTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_STotW"), BX + 720, 140);
            UK2Node_VariableSet* SetTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_STotW"), BX + 720, 100);
            DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), GetTW->FindPin(TEXT("L_STotW")), WFinal, nullptr, BX + 860, 140), SetTW->FindPin(TEXT("L_STotW")));
            DGRBP::Exec(AddW, SetTW);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BX + 860, 0);
            DGRBP::Exec(BrK, Merge, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetTW, Merge);
            Prev = Merge;
        }

        // Now check ComboChance: Call GetLevelComboChance(Level), roll RandomFloat < Chance
        int32 CX = 14700;
        UK2Node_CallFunction* CallCC = DGRBP::AddSelfCall(G, TEXT("GetLevelComboChance"), CX, 0);
        DGRBP::Connect(InLvl, CallCC->FindPin(TEXT("Level")));
        DGRBP::Exec(Prev, CallCC, TEXT("then_0"));

        UK2Node_CallFunction* RandCC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), CX, 160);
        UEdGraphPin* TryCombo = FloatOp(G, TEXT("Less_FloatFloat"), RandCC->GetReturnValuePin(), CallCC->FindPin(TEXT("Chance")), nullptr, CX + 260, 140);
        UK2Node_IfThenElse* BrTryCombo = DGRBP::AddBranch(G, CX + 440, 0);
        DGRBP::Exec(CallCC, BrTryCombo);
        DGRBP::Connect(TryCombo, BrTryCombo->GetConditionPin());

        // --- Combo branch: populate L_CAs, L_CBs, L_CCosts, L_CWs for PoolLvl (L2, L3, L4) ---
        struct FComboDef { int32 A, B, Cost; bool bL2, bL3, bL4, bHalfDbl; };
        const FComboDef Combos[] = {
            // L2 combos (5 fixed + RandomPair)
            {  8,  9, 210, true,  false, false, false },
            {  1, 19, 210, true,  false, false, false },
            {  8,  7, 210, true,  false, false, false },
            {  8,  1, 140, true,  false, false, false },
            {  3, 19, 175, true,  false, false, false },
            // L3 & L4 shared combos (8 fixed)
            {  2, 12, 210, false, true,  true,  false },
            { 19, 11, 280, false, true,  true,  false },
            { 14, 19, 350, false, true,  true,  true  },
            { 14, 12, 350, false, true,  true,  true  },
            { 14,  9, 350, false, true,  true,  true  },
            { 13, 11, 280, false, true,  true,  false },
            { 13,  6, 280, false, true,  true,  false },
            { 13,  2, 210, false, true,  true,  false },
            // L4-only combos (6 fixed)
            { 17, 11, 350, false, false, true,  false },
            { 17,  6, 350, false, false, true,  false },
            { 17,  2, 280, false, false, true,  false },
            { 15, 19, 280, false, false, true,  false },
            { 15,  9, 280, false, false, true,  false },
            { 15,  2, 210, false, false, true,  false },
            // RandomPair entry (A=0, B=0, Cost=0) present in L2, L3, L4
            {  0,  0,   0, true,  true,  true,  false },
        };
        const int32 NumCombos = UE_ARRAY_COUNT(Combos);
        UEdGraphPin* IsL4 = IntOp(G, TEXT("EqualEqual_IntInt"), PoolLvl, nullptr, TEXT("4"), CX + 440, 260);
        UK2Node_VariableGet* GCAs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CAs"), CX + 440, 360);
        UK2Node_VariableGet* GCBs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CBs"), CX + 440, 420);
        UK2Node_VariableGet* GCCs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CCosts"), CX + 440, 480);
        UK2Node_VariableGet* GCWs = DGRBP::AddLocalVarGet(G, G, TEXT("L_CWs"), CX + 440, 540);

        UEdGraphNode* CPrev = BrTryCombo;
        for (int32 i = 0; i < NumCombos; ++i) {
            int32 BX = CX + 800 + i * 950;
            const FComboDef& C = Combos[i];

            // Level match
            UEdGraphPin* LvlMatch = nullptr;
            if (C.bL2) LvlMatch = IsL2;
            if (C.bL3) LvlMatch = LvlMatch ? IntOp(G, TEXT("BooleanOR"), LvlMatch, IsL3, nullptr, BX, 200) : IsL3;
            if (C.bL4) LvlMatch = LvlMatch ? IntOp(G, TEXT("BooleanOR"), LvlMatch, IsL4, nullptr, BX + 160, 200) : IsL4;

            UEdGraphNode* AfterElig = CPrev;
            UEdGraphPin* PairElig = LvlMatch;
            if (C.A > 0) {
                UK2Node_CallFunction* EA = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), BX + 100, -400);
                EA->FindPin(TEXT("TrickID"))->DefaultValue = FString::FromInt(C.A);
                DGRBP::Connect(InFCur, EA->FindPin(TEXT("FamCurrentAlcohol")));
                DGRBP::Connect(InFMax, EA->FindPin(TEXT("FamAlcoholMax")));
                DGRBP::Exec(CPrev, EA, CPrev == BrTryCombo ? UEdGraphSchema_K2::PN_Then : TEXT("then_0"));

                UK2Node_CallFunction* EB = DGRBP::AddSelfCall(G, TEXT("IsFamTrickEligible"), BX + 340, -400);
                EB->FindPin(TEXT("TrickID"))->DefaultValue = FString::FromInt(C.B);
                DGRBP::Connect(InFCur, EB->FindPin(TEXT("FamCurrentAlcohol")));
                DGRBP::Connect(InFMax, EB->FindPin(TEXT("FamAlcoholMax")));
                DGRBP::Exec(EA, EB);
                AfterElig = EB;

                // Exclude previous pair in EITHER order: (InExA==A && InExB==B) || (InExA==B && InExB==A)
                UEdGraphPin* SameEx1 = IntOp(G, TEXT("BooleanAND"),
                    IntOp(G, TEXT("EqualEqual_IntInt"), InExA, nullptr, *FString::FromInt(C.A), BX + 180, 300),
                    IntOp(G, TEXT("EqualEqual_IntInt"), InExB, nullptr, *FString::FromInt(C.B), BX + 180, 360), nullptr, BX + 360, 320);
                UEdGraphPin* SameEx2 = IntOp(G, TEXT("BooleanAND"),
                    IntOp(G, TEXT("EqualEqual_IntInt"), InExA, nullptr, *FString::FromInt(C.B), BX + 180, 420),
                    IntOp(G, TEXT("EqualEqual_IntInt"), InExB, nullptr, *FString::FromInt(C.A), BX + 180, 480), nullptr, BX + 360, 440);
                UEdGraphPin* SameEx = IntOp(G, TEXT("BooleanOR"), SameEx1, SameEx2, nullptr, BX + 460, 360);
                UK2Node_CallFunction* NotSameEx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), BX + 560, 360);
                DGRBP::Connect(SameEx, NotSameEx->FindPin(TEXT("A")));

                UEdGraphPin* BothElig = IntOp(G, TEXT("BooleanAND"), EA->FindPin(TEXT("bEligible")), EB->FindPin(TEXT("bEligible")), nullptr, BX + 520, 240);
                PairElig = IntOp(G, TEXT("BooleanAND"), IntOp(G, TEXT("BooleanAND"), LvlMatch, BothElig, nullptr, BX + 680, 240), NotSameEx->GetReturnValuePin(), nullptr, BX + 820, 260);
            } else {
                // RandomPair: eligible when L_SIds.Num() >= 2
                UK2Node_CallArrayFunction* SLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), BX + 180, 300);
                DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), SLen->FindPin(TEXT("TargetArray")));
                PairElig = IntOp(G, TEXT("BooleanAND"), LvlMatch,
                    IntOp(G, TEXT("GreaterEqual_IntInt"), SLen->GetReturnValuePin(), nullptr, TEXT("2"), BX + 380, 300), nullptr, BX + 560, 260);
            }

            UK2Node_IfThenElse* BrAddC = DGRBP::AddBranch(G, BX + 620, -400);
            DGRBP::Exec(AfterElig, BrAddC, (C.A == 0) ? (CPrev == BrTryCombo ? UEdGraphSchema_K2::PN_Then : TEXT("then_0")) : UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(PairElig, BrAddC->GetConditionPin());

            UK2Node_CallArrayFunction* AddCA = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 800, -520);
            DGRBP::Connect(GCAs->FindPin(TEXT("L_CAs")), AddCA->FindPin(TEXT("TargetArray")));
            AddCA->FindPin(TEXT("NewItem"))->DefaultValue = FString::FromInt(C.A);
            DGRBP::Exec(BrAddC, AddCA, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallArrayFunction* AddCB = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 800, -440);
            DGRBP::Connect(GCBs->FindPin(TEXT("L_CBs")), AddCB->FindPin(TEXT("TargetArray")));
            AddCB->FindPin(TEXT("NewItem"))->DefaultValue = FString::FromInt(C.B);
            DGRBP::Exec(AddCA, AddCB);

            UK2Node_CallArrayFunction* AddCC = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 800, -360);
            DGRBP::Connect(GCCs->FindPin(TEXT("L_CCosts")), AddCC->FindPin(TEXT("TargetArray")));
            AddCC->FindPin(TEXT("NewItem"))->DefaultValue = FString::FromInt(C.Cost);
            DGRBP::Exec(AddCB, AddCC);

            UK2Node_CallArrayFunction* AddCW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), BX + 800, -280);
            DGRBP::Connect(GCWs->FindPin(TEXT("L_CWs")), AddCW->FindPin(TEXT("TargetArray")));
            if (C.bHalfDbl) DGRBP::Connect(HalfMult, AddCW->FindPin(TEXT("NewItem")));
            else AddCW->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(AddCC, AddCW);

            UK2Node_VariableGet* GetCTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_CTotW"), BX + 800, -180);
            UK2Node_VariableSet* SetCTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_CTotW"), BX + 800, -210);
            DGRBP::Connect(FloatOp(G, TEXT("Add_FloatFloat"), GetCTW->FindPin(TEXT("L_CTotW")),
                                   C.bHalfDbl ? HalfMult : nullptr, C.bHalfDbl ? nullptr : TEXT("1.0"), BX + 920, -180),
                           SetCTW->FindPin(TEXT("L_CTotW")));
            DGRBP::Exec(AddCW, SetCTW);

            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, BX + 920, -400);
            DGRBP::Exec(BrAddC, Merge, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(SetCTW, Merge);
            CPrev = Merge;
        }

        // Pick weighted combo if L_CAs.Num() > 0; else fallback to single
        int32 CPX = CX + 800 + NumCombos * 950 + 100;
        UK2Node_CallArrayFunction* CLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), CPX, -220);
        DGRBP::Connect(GCAs->FindPin(TEXT("L_CAs")), CLen->FindPin(TEXT("TargetArray")));
        UK2Node_IfThenElse* BrHasC = DGRBP::AddBranch(G, CPX + 220, -400);
        DGRBP::Exec(CPrev, BrHasC, TEXT("then_0"));
        DGRBP::Connect(IntOp(G, TEXT("Greater_IntInt"), CLen->GetReturnValuePin(), nullptr, TEXT("0"), CPX + 120, -160), BrHasC->GetConditionPin());

        // Weighted pick from combos
        UK2Node_CallFunction* RndC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), CPX + 360, -200);
        UK2Node_VariableGet* GCTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_CTotW"), CPX + 360, -120);
        UK2Node_VariableSet* SetCRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_RollF"), CPX + 540, -400);
        DGRBP::Connect(FloatOp(G, TEXT("Multiply_FloatFloat"), RndC->GetReturnValuePin(), GCTW->FindPin(TEXT("L_CTotW")), nullptr, CPX + 520, -160), SetCRoll->FindPin(TEXT("L_RollF")));
        DGRBP::Exec(BrHasC, SetCRoll, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ZAccC = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), CPX + 760, -400);
        ZAccC->FindPin(TEXT("L_AccF"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetCRoll, ZAccC);
        UK2Node_VariableSet* ZIdxC = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CPX + 960, -400);
        ZIdxC->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(ZAccC, ZIdxC);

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

        // Hit combo at L_Idx: check if L_CAs[L_Idx] == 0 (RandomPair)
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

        // Fixed combo branch (False)
        UK2Node_VariableSet* SetFCA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), CPX + 2600, -360);
        DGRBP::Connect(GetCAI->FindPin(TEXT("Item")), SetFCA->FindPin(TEXT("L_OutA")));
        DGRBP::Exec(BrRandPair, SetFCA, UEdGraphSchema_K2::PN_Else);
        UK2Node_VariableSet* SetFCB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), CPX + 2820, -360);
        DGRBP::Connect(GetCBI->FindPin(TEXT("Item")), SetFCB->FindPin(TEXT("L_OutB")));
        DGRBP::Exec(SetFCA, SetFCB);
        UK2Node_VariableSet* SetFCC = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), CPX + 3040, -360);
        DGRBP::Connect(GetCCI->FindPin(TEXT("Item")), SetFCC->FindPin(TEXT("L_OutCost")));
        DGRBP::Exec(SetFCB, SetFCC);
        UK2Node_VariableSet* SetFCFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), CPX + 3260, -360);
        SetFCFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetFCC, SetFCFlag);

        // RandomPair branch (True): store Idx1 in L_TmpA and Idx2 in L_TmpB so pure RNG is NEVER re-evaluated!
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

        // Idx2 = (L_TmpA + RndRP2) % Len -> store in L_TmpB (guaranteed != L_TmpA!)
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
        DGRBP::Exec(SetIdx2, SetRPA);
        UK2Node_VariableSet* SetRPB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), CPX + 3740, -700);
        DGRBP::Connect(GetRPB->FindPin(TEXT("Item")), SetRPB->FindPin(TEXT("L_OutB")));
        DGRBP::Exec(SetRPA, SetRPB);

        // If {L_OutA, L_OutB} == {ExcludeA, ExcludeB} (either order) && Len >= 3, shift L_TmpB to a different index != L_TmpA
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

        // Shift L_TmpB = (L_TmpB + 1) % Len; if == L_TmpA -> (L_TmpB + 2) % Len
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
        DGRBP::Exec(CallRPCost, SetRPC);
        UK2Node_VariableSet* SetRPFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), CPX + 5440, -700);
        SetRPFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetRPC, SetRPFlag);

        // Next combo iteration
        UK2Node_VariableSet* IncCIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), CPX + 2180, -280);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdxC->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), CPX + 2020, -100), IncCIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrCHit, IncCIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncCIdx, BrCLoop);

        // --- Single-trick branch (from BrTryCombo Else, BrHasC Else, BrCLoop Else) ---
        int32 SPX = CPX + 100;
        UK2Node_ExecutionSequence* SingleEntry = DGRBP::AddSequence(G, 1, SPX, 200);
        DGRBP::Exec(BrTryCombo, SingleEntry, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrHasC, SingleEntry, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrCLoop, SingleEntry, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* SLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), SPX + 180, 360);
        DGRBP::Connect(GSIds->FindPin(TEXT("L_SIds")), SLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* RndS = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("RandomFloat"), SPX + 180, 460);
        UK2Node_VariableGet* GSTW = DGRBP::AddLocalVarGet(G, G, TEXT("L_STotW"), SPX + 180, 540);

        UK2Node_VariableSet* SetSRoll = DGRBP::AddLocalVarSet(G, G, TEXT("L_RollF"), SPX + 420, 200);
        DGRBP::Connect(FloatOp(G, TEXT("Multiply_FloatFloat"), RndS->GetReturnValuePin(), GSTW->FindPin(TEXT("L_STotW")), nullptr, SPX + 380, 480), SetSRoll->FindPin(TEXT("L_RollF")));
        DGRBP::Exec(SingleEntry, SetSRoll, TEXT("then_0"));

        UK2Node_VariableSet* ZAccS = DGRBP::AddLocalVarSet(G, G, TEXT("L_AccF"), SPX + 640, 200);
        ZAccS->FindPin(TEXT("L_AccF"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(SetSRoll, ZAccS);
        UK2Node_VariableSet* ZIdxS = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), SPX + 840, 200);
        ZIdxS->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(ZAccS, ZIdxS);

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
        UK2Node_VariableSet* SetSA = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutA"), SPX + 2240, 140);
        DGRBP::Connect(GetSIDI->FindPin(TEXT("Item")), SetSA->FindPin(TEXT("L_OutA")));
        DGRBP::Exec(BrSHit, SetSA, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetSB = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutB"), SPX + 2460, 140);
        SetSB->FindPin(TEXT("L_OutB"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetSA, SetSB);

        UK2Node_CallFunction* CallSCost = DGRBP::AddSelfCall(G, TEXT("GetFamTrickBaseChangeCost"), SPX + 2680, 140);
        DGRBP::Connect(SetSA->FindPin(TEXT("Output_Get")), CallSCost->FindPin(TEXT("TrickID")));
        DGRBP::Exec(SetSB, CallSCost);

        UK2Node_VariableSet* SetSCost = DGRBP::AddLocalVarSet(G, G, TEXT("L_OutCost"), SPX + 2960, 140);
        DGRBP::Connect(CallSCost->FindPin(TEXT("BaseCost")), SetSCost->FindPin(TEXT("L_OutCost")));
        DGRBP::Exec(CallSCost, SetSCost);

        UK2Node_VariableSet* SetSFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_IsCombo"), SPX + 3180, 140);
        SetSFlag->FindPin(TEXT("L_IsCombo"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetSCost, SetSFlag);

        UK2Node_VariableSet* IncSIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), SPX + 2080, 280);
        DGRBP::Connect(IntOp(G, TEXT("Add_IntInt"), GIdxS->FindPin(TEXT("L_Idx")), nullptr, TEXT("1"), SPX + 1920, 480), IncSIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrSHit, IncSIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(IncSIdx, BrSLoop);

        // Final FunctionResult
        UK2Node_FunctionResult* Res = AddFuncResult(G, CPX + 5400, 0);
        UEdGraphPin* OA = Res->CreateUserDefinedPin(TEXT("OutTrickA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OB = Res->CreateUserDefinedPin(TEXT("OutTrickB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OC = Res->CreateUserDefinedPin(TEXT("OutBaseChangeCost"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UEdGraphPin* OComb = Res->CreateUserDefinedPin(TEXT("bIsCombo"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutA"), CPX + 5160, 120)->FindPin(TEXT("L_OutA")), OA);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutB"), CPX + 5160, 180)->FindPin(TEXT("L_OutB")), OB);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_OutCost"), CPX + 5160, 240)->FindPin(TEXT("L_OutCost")), OC);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_IsCombo"), CPX + 5160, 300)->FindPin(TEXT("L_IsCombo")), OComb);
        DGRBP::Exec(SetFCFlag, Res);
        DGRBP::Exec(SetRPFlag, Res);
        DGRBP::Exec(SetSFlag, Res);
        DGRBP::Exec(BrSLoop, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 14. DrawBaseCardWithDecay(Copies1, Copies2, Copies3, Roll01: float) -> SkillID: int
    //     Base weights: 1=70 (decay 1.0), 2=20 (decay 0.7), 3=10 (decay 0.7)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("DrawBaseCardWithDecay"), Entry);
        UEdGraphPin* InC1 = Entry->CreateUserDefinedPin(TEXT("Copies1"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC2 = Entry->CreateUserDefinedPin(TEXT("Copies2"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InC3 = Entry->CreateUserDefinedPin(TEXT("Copies3"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InRoll = Entry->CreateUserDefinedPin(TEXT("Roll01"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_CallFunction* W1 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 240, 0);
        W1->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("70.0");
        W1->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(InC1, W1->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(Entry, W1);

        UK2Node_CallFunction* W2 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 540, 0);
        W2->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("20.0");
        W2->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("0.7");
        DGRBP::Connect(InC2, W2->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(W1, W2);

        UK2Node_CallFunction* W3 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 840, 0);
        W3->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("10.0");
        W3->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("0.7");
        DGRBP::Connect(InC3, W3->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(W2, W3);

        UEdGraphPin* P1 = W1->FindPin(TEXT("ReturnValue"));
        UEdGraphPin* P2 = W2->FindPin(TEXT("ReturnValue"));
        UEdGraphPin* P3 = W3->FindPin(TEXT("ReturnValue"));
        UEdGraphPin* W12 = FloatOp(G, TEXT("Add_FloatFloat"), P1, P2, nullptr, 1140, 140);
        UEdGraphPin* Tot = FloatOp(G, TEXT("Add_FloatFloat"), W12, P3, nullptr, 1320, 180);
        UK2Node_CallFunction* ClampR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1140, 260);
        DGRBP::Connect(InRoll, ClampR->FindPin(TEXT("Value")));
        ClampR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampR->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UEdGraphPin* Target = FloatOp(G, TEXT("Multiply_FloatFloat"), ClampR->GetReturnValuePin(), Tot, nullptr, 1500, 220);

        UEdGraphPin* Pick1 = FloatOp(G, TEXT("Less_FloatFloat"), Target, P1, nullptr, 1680, 140);
        UEdGraphPin* Pick2 = FloatOp(G, TEXT("Less_FloatFloat"), Target, W12, nullptr, 1680, 240);
        UEdGraphPin* S23 = SelInt(G, Pick2, nullptr, TEXT("2"), nullptr, TEXT("3"), 1860, 240);
        UEdGraphPin* FinalID = SelInt(G, Pick1, nullptr, TEXT("1"), S23, nullptr, 2040, 160);

        UK2Node_FunctionResult* Res = AddFuncResult(G, 2260, 0);
        UEdGraphPin* OutID = Res->CreateUserDefinedPin(TEXT("SkillID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalID, OutID);
        DGRBP::Exec(W3, Res);
    }

    // -----------------------------------------------------------------------
    // 15. DrawCardForDrink(DrinkID, CurrentHandCount, HandLimit, Copies1, Copies2, Copies3, Roll01)
    //     -> (DrawnSkillID, bDiscardedForCoins, DiscardCoins)
    //     Uses DT_DGR_Drinks AdditionalSpecialSkill; excess over HandLimit -> +20 coins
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
    //     Target = Min(Clamp(TrickCount + TrickCountBonus, 0, 5), Max(0, HandLimit)) (no coin discard)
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

        // Update L_C1/2/3 counters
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
    //     Pool = base cards (1:70, 2:20*0.7^C2, 3:10*0.7^C3) + unlocked special cards
    //     (50->8, 60->5, 70->9, 80->6, 90->4, 100->10, 110->7, weight 15.0 each)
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
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Result"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"));

        UK2Node_CallFunction* W1 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 220, 0);
        W1->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("70.0");
        W1->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(InC1, W1->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(Entry, W1);

        UK2Node_CallFunction* W2 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 520, 0);
        W2->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("20.0");
        W2->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("0.7");
        DGRBP::Connect(InC2, W2->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(W1, W2);

        UK2Node_CallFunction* W3 = DGRBP::AddCall(G, MathClass, TEXT("CalcHandCountDrawWeight"), 820, 0);
        W3->FindPin(TEXT("BaseWeight"))->DefaultValue = TEXT("10.0");
        W3->FindPin(TEXT("HandCountDrawDecay"))->DefaultValue = TEXT("0.7");
        DGRBP::Connect(InC3, W3->FindPin(TEXT("CopiesInHand")));
        DGRBP::Exec(W2, W3);

        auto AddCand = [&](const TCHAR* IDStr, UEdGraphPin* WPin, UEdGraphNode* Prev, FName PPin, int32 X, int32 Y) -> UEdGraphNode* {
            UK2Node_CallArrayFunction* AId = DGRBP::AddArrayCall(G, TEXT("Array_Add"), X, Y);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandIDs"), X - 140, Y + 100)->FindPin(TEXT("L_CandIDs")), AId->FindPin(TEXT("TargetArray")));
            AId->FindPin(TEXT("NewItem"))->DefaultValue = IDStr;
            UK2Node_CallArrayFunction* AW = DGRBP::AddArrayCall(G, TEXT("Array_Add"), X + 220, Y);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CandW"), X + 80, Y + 100)->FindPin(TEXT("L_CandW")), AW->FindPin(TEXT("TargetArray")));
            if (WPin) DGRBP::Connect(WPin, AW->FindPin(TEXT("NewItem")));
            else AW->FindPin(TEXT("NewItem"))->DefaultValue = TEXT("15.0");

            UEdGraphPin* NewTW = FloatOp(G, TEXT("Add_FloatFloat"),
                DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), X + 380, Y + 120)->FindPin(TEXT("L_TotalW")),
                WPin, WPin ? nullptr : TEXT("15.0"), X + 520, Y + 120);
            UK2Node_VariableSet* SetTW = DGRBP::AddLocalVarSet(G, G, TEXT("L_TotalW"), X + 700, Y);
            DGRBP::Connect(NewTW, SetTW->FindPin(TEXT("L_TotalW")));
            DGRBP::Exec(Prev, AId, PPin);
            DGRBP::Exec(AId, AW);
            DGRBP::Exec(AW, SetTW);
            return SetTW;
        };

        UEdGraphNode* Cur = AddCand(TEXT("1"), W1->GetReturnValuePin(), W3, UEdGraphSchema_K2::PN_Then, 1200, 0);
        Cur = AddCand(TEXT("2"), W2->GetReturnValuePin(), Cur, UEdGraphSchema_K2::PN_Then, 2100, 0);
        Cur = AddCand(TEXT("3"), W3->GetReturnValuePin(), Cur, UEdGraphSchema_K2::PN_Then, 3000, 0);

        // Unlocked special drink -> active skill card mapping (exact DT_DGR_Drinks)
        struct FSpecMap { const TCHAR* DrinkID; const TCHAR* SkillID; };
        const FSpecMap SpecMaps[7] = {
            { TEXT("50"), TEXT("8") }, { TEXT("60"), TEXT("5") }, { TEXT("70"), TEXT("9") },
            { TEXT("80"), TEXT("6") }, { TEXT("90"), TEXT("4") }, { TEXT("100"), TEXT("10") },
            { TEXT("110"), TEXT("7") }
        };
        FName CurPin = UEdGraphSchema_K2::PN_Then;
        for (int32 s = 0; s < 7; ++s) {
            int32 SX = 4000 + s * 1300;
            UK2Node_CallFunction* CallUnl = DGRBP::AddSelfCall(G, TEXT("IsDrinkUnlocked"), SX, 0);
            CallUnl->FindPin(TEXT("DrinkID"))->DefaultValue = SpecMaps[s].DrinkID;
            DGRBP::Exec(Cur, CallUnl, CurPin);

            UK2Node_IfThenElse* BrU = DGRBP::AddBranch(G, SX + 260, 0);
            DGRBP::Exec(CallUnl, BrU);
            DGRBP::Connect(CallUnl->FindPin(TEXT("bUnlocked")), BrU->GetConditionPin());

            UEdGraphNode* AddedS = AddCand(SpecMaps[s].SkillID, nullptr, BrU, UEdGraphSchema_K2::PN_Then, SX + 500, -100);
            UK2Node_ExecutionSequence* Merge = DGRBP::AddSequence(G, 1, SX + 1220, 0);
            DGRBP::Exec(AddedS, Merge);
            DGRBP::Exec(BrU, Merge, UEdGraphSchema_K2::PN_Else);
            Cur = Merge;
            CurPin = Merge->GetThenPinGivenIndex(0)->PinName;
        }

        // L_Target = Clamp(Roll01, 0.0, 0.9999) * L_TotalW
        const int32 LX = 13400;
        UK2Node_CallFunction* ClR = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), LX, 140);
        DGRBP::Connect(InRoll, ClR->FindPin(TEXT("Value")));
        ClR->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClR->FindPin(TEXT("Max"))->DefaultValue = TEXT("0.9999");
        UEdGraphPin* TgtVal = FloatOp(G, TEXT("Multiply_FloatFloat"), ClR->GetReturnValuePin(),
            DGRBP::AddLocalVarGet(G, G, TEXT("L_TotalW"), LX, 240)->FindPin(TEXT("L_TotalW")), nullptr, LX + 200, 180);
        UK2Node_VariableSet* SetTgt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Target"), LX + 400, 0);
        DGRBP::Connect(TgtVal, SetTgt->FindPin(TEXT("L_Target")));
        DGRBP::Exec(Cur, SetTgt, CurPin);

        // Weighted scan loop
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
