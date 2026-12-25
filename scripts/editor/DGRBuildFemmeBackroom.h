#pragma once

#include "CoreMinimal.h"
#include "DGRBlueprintBuilder.h"

#include "Engine/Blueprint.h"
#include "K2Node_Self.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DGRFemmeBackroom {

// Exact world-space path per SPEC.md §2 (behind rear edge of SM_Bar_2 Y = -738.9)
static constexpr float CounterHomeX = 2312.6f;
static constexpr float CounterHomeY = -775.4f;
static constexpr float CounterHomeZ = -693.0f;

static constexpr float WaypointX = 2260.0f;
static constexpr float WaypointY = -820.0f;
static constexpr float WaypointZ = -693.0f;

static constexpr float BackroomX = 2040.0f;
static constexpr float BackroomY = -860.0f;
static constexpr float BackroomZ = -693.0f;

inline void AddBackroomVariables(UBlueprint* BP) {
    // 0 = AtCounter, 1 = PlayingPukeAtCounter, 2 = MovingToBackroom, 3 = InBackroom, 4 = ReturningToCounter
    DGRBP::AddVariable(BP, TEXT("BackroomState"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("PendingPukeClipRow"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("Puke_00"), true, false);
    DGRBP::AddVariable(BP, TEXT("bPendingCombatAfterReturn"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("BackroomMoveSegment"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("BackroomTransitionCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    {
        UK2Node_FunctionEntry* AdvEntry = nullptr;
        DGRBP::AddFunctionGraph(BP, TEXT("AdvanceAfterPukeFinished"), AdvEntry);
    }
}

inline UEdGraphNode* WireBumpTransitionCount(UEdGraph* G, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_VariableGet* GetC = DGRBP::AddVarGet(G, TEXT("BackroomTransitionCount"), X, Y + 120);
    UK2Node_CallFunction* Inc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), X + 140, Y + 120);
    DGRBP::Connect(GetC->FindPin(TEXT("BackroomTransitionCount")), Inc->FindPin(TEXT("A")));
    Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
    UK2Node_VariableSet* SetC = DGRBP::AddVarSet(G, TEXT("BackroomTransitionCount"), X + 280, Y);
    DGRBP::Connect(Inc->GetReturnValuePin(), SetC->FindPin(TEXT("BackroomTransitionCount")));
    if (Prev) DGRBP::Exec(Prev, SetC, PrevPin);
    return SetC;
}

inline UEdGraphNode* WireSetLocation(UEdGraph* G, float TX, float TY, float TZ, int32 X, int32 Y, UEdGraphNode* Prev, FName PrevPin = UEdGraphSchema_K2::PN_Then) {
    UK2Node_CallFunction* SetLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocation"), X, Y);
    SetLoc->FindPin(TEXT("NewLocation"))->DefaultValue = FString::Printf(TEXT("%.1f,%.1f,%.1f"), TX, TY, TZ);
    SetLoc->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
    SetLoc->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
    if (Prev) DGRBP::Exec(Prev, SetLoc, PrevPin);
    return SetLoc;
}

inline bool AddBackroomFunctions(UBlueprint* BP, FString& OutErr) {
    // 1. OnRep_BackroomState()
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_BackroomState"), Entry, OutErr);
        if (!G) return false;

        UK2Node_VariableGet* GetSt = DGRBP::AddVarGet(G, TEXT("BackroomState"), 140, 140);
        auto IsSt = [&](int32 Val, int32 X, int32 Y) {
            UK2Node_CallFunction* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), X, Y + 120);
            DGRBP::Connect(GetSt->FindPin(TEXT("BackroomState")), Eq->FindPin(TEXT("A")));
            Eq->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return Eq->GetReturnValuePin();
        };

        // 0 = AtCounter -> snap to CounterHome
        UK2Node_IfThenElse* Br0 = DGRBP::AddBranch(G, 320, 0);
        DGRBP::Exec(Entry, Br0);
        DGRBP::Connect(IsSt(0, 180, 0), Br0->GetConditionPin());
        WireSetLocation(G, CounterHomeX, CounterHomeY, CounterHomeZ, 560, -140, Br0, UEdGraphSchema_K2::PN_Then);

        // 1 = PlayingPukeAtCounter -> ensure bCombatMode = true
        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(G, 560, 120);
        DGRBP::Exec(Br0, Br1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsSt(1, 420, 120), Br1->GetConditionPin());
        UK2Node_VariableSet* SetCM1 = DGRBP::AddVarSet(G, TEXT("bCombatMode"), 800, 80);
        SetCM1->FindPin(TEXT("bCombatMode"))->DefaultValue = TEXT("true");
        DGRBP::Exec(Br1, SetCM1, UEdGraphSchema_K2::PN_Then);

        // 2 = MovingToBackroom -> segment 0 + standing pose
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(G, 800, 260);
        DGRBP::Exec(Br1, Br2, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsSt(2, 660, 260), Br2->GetConditionPin());
        UK2Node_VariableSet* Seg2 = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 1040, 200);
        Seg2->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* Stand2 = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1280, 200);
        Stand2->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Br2, Seg2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Seg2, Stand2);

        // 3 = InBackroom -> snap to BackroomTarget + standing pose (Late Join safe)
        UK2Node_IfThenElse* Br3 = DGRBP::AddBranch(G, 1040, 400);
        DGRBP::Exec(Br2, Br3, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsSt(3, 900, 400), Br3->GetConditionPin());
        UEdGraphNode* Loc3 = WireSetLocation(G, BackroomX, BackroomY, BackroomZ, 1280, 340, Br3, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* Stand3 = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1540, 340);
        Stand3->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Loc3, Stand3);

        // 4 = ReturningToCounter -> segment 0 + standing pose
        UK2Node_IfThenElse* Br4 = DGRBP::AddBranch(G, 1280, 540);
        DGRBP::Exec(Br3, Br4, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsSt(4, 1140, 540), Br4->GetConditionPin());
        UK2Node_VariableSet* Seg4 = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 1520, 500);
        Seg4->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* Stand4 = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1760, 500);
        Stand4->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Br4, Seg4, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Seg4, Stand4);
    }

    // 2. StartOverkillPukeAndDepart(WonLevel: int32)
    //    Overkill uses full dedicated pukes: L1-L3 = DA_FamAnim_Puke_03 (4.96s), L4+ = DA_FamAnim_Puke_05 (5.50s)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartOverkillPukeAndDepart"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("WonLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* Ge4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 180, 180);
        DGRBP::Connect(InLvl, Ge4->FindPin(TEXT("A"))); Ge4->FindPin(TEXT("B"))->DefaultValue = TEXT("4");

        UK2Node_CallFunction* SelOK = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 380, 180);
        DGRBP::Connect(Ge4->GetReturnValuePin(), SelOK->FindPin(TEXT("bPickA")));
        SelOK->FindPin(TEXT("A"))->DefaultValue = TEXT("DA_FamAnim_Puke_05");
        SelOK->FindPin(TEXT("B"))->DefaultValue = TEXT("DA_FamAnim_Puke_03");
        UK2Node_CallFunction* RowNm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), 580, 180);
        DGRBP::Connect(SelOK->GetReturnValuePin(), RowNm->FindPin(TEXT("InString")));

        UEdGraphNode* HomeLoc = WireSetLocation(G, CounterHomeX, CounterHomeY, CounterHomeZ, 260, 0, Entry);
        UK2Node_VariableSet* SetRow = DGRBP::AddVarSet(G, TEXT("PendingPukeClipRow"), 520, 0);
        DGRBP::Connect(RowNm->GetReturnValuePin(), SetRow->FindPin(TEXT("PendingPukeClipRow")));
        UK2Node_VariableSet* SetSeg = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 760, 0);
        SetSeg->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSt = DGRBP::AddVarSet(G, TEXT("BackroomState"), 1000, 0);
        SetSt->FindPin(TEXT("BackroomState"))->DefaultValue = TEXT("1");

        DGRBP::Exec(HomeLoc, SetRow);
        DGRBP::Exec(SetRow, SetSeg);
        DGRBP::Exec(SetSeg, SetSt);
        UEdGraphNode* AfterCnt = WireBumpTransitionCount(G, 1240, 0, SetSt);

        UK2Node_CallFunction* SelHold = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1480, 180);
        DGRBP::Connect(Ge4->GetReturnValuePin(), SelHold->FindPin(TEXT("bPickA")));
        SelHold->FindPin(TEXT("A"))->DefaultValue = TEXT("1.5");
        SelHold->FindPin(TEXT("B"))->DefaultValue = TEXT("2.0");

        UK2Node_CallFunction* SelSpk = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1480, 260);
        DGRBP::Connect(Ge4->GetReturnValuePin(), SelSpk->FindPin(TEXT("bPickA")));
        SelSpk->FindPin(TEXT("A"))->DefaultValue = TEXT("-1.0"); // L4 overkill Puke_05 has built-in liquid, no firefly sparks
        SelSpk->FindPin(TEXT("B"))->DefaultValue = TEXT("4.5");  // L1-L3 overkill Puke_03 sparks after collapse at 4.5s

        UK2Node_CallFunction* StartDef = DGRBP::AddSelfCall(G, TEXT("Multicast_StartDefeatSequence"), 1720, 0);
        DGRBP::Connect(RowNm->GetReturnValuePin(), StartDef->FindPin(TEXT("PukeRow")));
        StartDef->FindPin(TEXT("DrunkHoldRow"))->DefaultValue = TEXT("None");
        StartDef->FindPin(TEXT("HoldSeconds"))->DefaultValue = TEXT("0.0");
        StartDef->FindPin(TEXT("bGoBackroomAfter"))->DefaultValue = TEXT("true");
        DGRBP::Connect(SelHold->GetReturnValuePin(), StartDef->FindPin(TEXT("PukeHoldSec")));
        DGRBP::Connect(SelSpk->GetReturnValuePin(), StartDef->FindPin(TEXT("SparkDelaySec")));
        DGRBP::Exec(AfterCnt, StartDef);
    }

    // 3. ReturnFromBackroom(bEnterCombatOnArrival: bool)
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ReturnFromBackroom"), Entry);
        UEdGraphPin* InCombat = Entry->CreateUserDefinedPin(TEXT("bEnterCombatOnArrival"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableGet* GetSt = DGRBP::AddVarGet(G, TEXT("BackroomState"), 180, 140);
        UK2Node_CallFunction* IsHome = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 340, 140);
        DGRBP::Connect(GetSt->FindPin(TEXT("BackroomState")), IsHome->FindPin(TEXT("A")));
        IsHome->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrHome = DGRBP::AddBranch(G, 520, 0);
        DGRBP::Exec(Entry, BrHome);
        DGRBP::Connect(IsHome->GetReturnValuePin(), BrHome->GetConditionPin());

        // Already at counter: just switch combat mode if requested
        UK2Node_IfThenElse* BrEnt = DGRBP::AddBranch(G, 760, -100);
        DGRBP::Exec(BrHome, BrEnt, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(InCombat, BrEnt->GetConditionPin());
        UK2Node_CallFunction* SetCmNow = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1020, -120);
        SetCmNow->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrEnt, SetCmNow, UEdGraphSchema_K2::PN_Then);

        // Not at counter: start segment 0 returning toward Waypoint -> CounterHome
        UK2Node_VariableSet* SetPend = DGRBP::AddVarSet(G, TEXT("bPendingCombatAfterReturn"), 760, 140);
        DGRBP::Connect(InCombat, SetPend->FindPin(TEXT("bPendingCombatAfterReturn")));
        UK2Node_VariableSet* SetSeg = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 1020, 140);
        SetSeg->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSt = DGRBP::AddVarSet(G, TEXT("BackroomState"), 1260, 140);
        SetSt->FindPin(TEXT("BackroomState"))->DefaultValue = TEXT("4");
        DGRBP::Exec(BrHome, SetPend, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetPend, SetSeg);
        DGRBP::Exec(SetSeg, SetSt);
        UEdGraphNode* AfterCnt = WireBumpTransitionCount(G, 1500, 140, SetSt);
        UK2Node_CallFunction* StandNow = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 1980, 140);
        StandNow->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("false");
        DGRBP::Exec(AfterCnt, StandNow);
    }

    // 4. AdvanceAfterPukeFinished() — called when non-looping clip ends while BackroomState == 1
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireEmptyFunctionGraph(BP, TEXT("AdvanceAfterPukeFinished"), Entry, OutErr);
        if (!G) return false;

        // Clear defeat sequence flags first so SetCombatMode(false) inside OnRep_BackroomState is never blocked
        UK2Node_VariableSet* ClrDef = DGRBP::AddVarSet(G, TEXT("bDefeatSequenceActive"), 140, 0);
        ClrDef->FindPin(TEXT("bDefeatSequenceActive"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* ClrRem = DGRBP::AddVarSet(G, TEXT("DefeatHoldRemaining"), 340, 0);
        ClrRem->FindPin(TEXT("DefeatHoldRemaining"))->DefaultValue = TEXT("0.0");
        UK2Node_VariableSet* ClrGoBk = DGRBP::AddVarSet(G, TEXT("bGoBackroomAfterDefeat"), 540, 0);
        ClrGoBk->FindPin(TEXT("bGoBackroomAfterDefeat"))->DefaultValue = TEXT("false");

        UK2Node_VariableSet* SetSeg = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 760, 0);
        SetSeg->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("0");
        UK2Node_VariableSet* SetSt = DGRBP::AddVarSet(G, TEXT("BackroomState"), 1000, 0);
        SetSt->FindPin(TEXT("BackroomState"))->DefaultValue = TEXT("2");
        DGRBP::Exec(Entry, ClrDef);
        DGRBP::Exec(ClrDef, ClrRem);
        DGRBP::Exec(ClrRem, ClrGoBk);
        DGRBP::Exec(ClrGoBk, SetSeg);
        DGRBP::Exec(SetSeg, SetSt);
        WireBumpTransitionCount(G, 1240, 0, SetSt);
    }

    // 5. TickBackroomMovement(DeltaSeconds: float) — 2-segment walk + SphereTrace detour around SM_Crate_D
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TickBackroomMovement"), Entry);
        UEdGraphPin* InDt = Entry->CreateUserDefinedPin(TEXT("DeltaSeconds"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Target"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Speed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("140.0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_NextPos"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FVector>::Get()));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ignore"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));

        UK2Node_VariableGet* GetSt = DGRBP::AddVarGet(G, TEXT("BackroomState"), 140, 140);
        UK2Node_CallFunction* IsDep = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 300, 100);
        DGRBP::Connect(GetSt->FindPin(TEXT("BackroomState")), IsDep->FindPin(TEXT("A")));
        IsDep->FindPin(TEXT("B"))->DefaultValue = TEXT("2");
        UK2Node_CallFunction* IsRet = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 300, 180);
        DGRBP::Connect(GetSt->FindPin(TEXT("BackroomState")), IsRet->FindPin(TEXT("A")));
        IsRet->FindPin(TEXT("B"))->DefaultValue = TEXT("4");
        UK2Node_CallFunction* IsMov = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 460, 140);
        DGRBP::Connect(IsDep->GetReturnValuePin(), IsMov->FindPin(TEXT("A")));
        DGRBP::Connect(IsRet->GetReturnValuePin(), IsMov->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrMov = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(Entry, BrMov);
        DGRBP::Connect(IsMov->GetReturnValuePin(), BrMov->GetConditionPin());

        // Select segment target & speed
        UK2Node_VariableGet* GetSeg = DGRBP::AddVarGet(G, TEXT("BackroomMoveSegment"), 680, 180);
        UK2Node_CallFunction* IsSeg0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 840, 180);
        DGRBP::Connect(GetSeg->FindPin(TEXT("BackroomMoveSegment")), IsSeg0->FindPin(TEXT("A")));
        IsSeg0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        auto MakeVecNode = [&](float X, float Y, float Z, int32 NX, int32 NY) {
            UK2Node_CallFunction* MV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), NX, NY);
            MV->FindPin(TEXT("X"))->DefaultValue = FString::Printf(TEXT("%.1f"), X);
            MV->FindPin(TEXT("Y"))->DefaultValue = FString::Printf(TEXT("%.1f"), Y);
            MV->FindPin(TEXT("Z"))->DefaultValue = FString::Printf(TEXT("%.1f"), Z);
            return MV->GetReturnValuePin();
        };
        UEdGraphPin* VHome = MakeVecNode(CounterHomeX, CounterHomeY, CounterHomeZ, 680, 300);
        UEdGraphPin* VWay = MakeVecNode(WaypointX, WaypointY, WaypointZ, 680, 400);
        UEdGraphPin* VBack = MakeVecNode(BackroomX, BackroomY, BackroomZ, 680, 500);

        UK2Node_CallFunction* FinalDest = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 920, 380);
        DGRBP::Connect(IsDep->GetReturnValuePin(), FinalDest->FindPin(TEXT("bPickA")));
        DGRBP::Connect(VBack, FinalDest->FindPin(TEXT("A")));
        DGRBP::Connect(VHome, FinalDest->FindPin(TEXT("B")));

        UK2Node_CallFunction* SegDest = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 1120, 280);
        DGRBP::Connect(IsSeg0->GetReturnValuePin(), SegDest->FindPin(TEXT("bPickA")));
        DGRBP::Connect(VWay, SegDest->FindPin(TEXT("A")));
        DGRBP::Connect(FinalDest->GetReturnValuePin(), SegDest->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetTgt = DGRBP::AddLocalVarSet(G, G, TEXT("L_Target"), 880, 0);
        DGRBP::Connect(SegDest->GetReturnValuePin(), SetTgt->FindPin(TEXT("L_Target")));

        UK2Node_CallFunction* SelSpd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 920, 120);
        DGRBP::Connect(IsDep->GetReturnValuePin(), SelSpd->FindPin(TEXT("bPickA")));
        SelSpd->FindPin(TEXT("A"))->DefaultValue = TEXT("140.0");
        SelSpd->FindPin(TEXT("B"))->DefaultValue = TEXT("220.0");
        UK2Node_VariableSet* SetSpd = DGRBP::AddLocalVarSet(G, G, TEXT("L_Speed"), 1140, 0);
        DGRBP::Connect(SelSpd->GetReturnValuePin(), SetSpd->FindPin(TEXT("L_Speed")));

        DGRBP::Exec(BrMov, SetTgt, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetTgt, SetSpd);

        // SphereTraceSingle (radius 22, step 45 uu) to detour around SM_Crate_D if blocking
        UK2Node_CallFunction* CurLoc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 1340, 180);
        UK2Node_VariableGet* GetTgt = DGRBP::AddLocalVarGet(G, G, TEXT("L_Target"), 1340, 260);
        UK2Node_CallFunction* Dir = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GetDirectionUnitVector"), 1540, 220);
        DGRBP::Connect(CurLoc->GetReturnValuePin(), Dir->FindPin(TEXT("From")));
        DGRBP::Connect(GetTgt->FindPin(TEXT("L_Target")), Dir->FindPin(TEXT("To")));
        UK2Node_CallFunction* StepVec = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_VectorFloat"), 1740, 220);
        DGRBP::Connect(Dir->GetReturnValuePin(), StepVec->FindPin(TEXT("A")));
        StepVec->FindPin(TEXT("B"))->DefaultValue = TEXT("45.0");
        UK2Node_CallFunction* TraceEnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), 1920, 220);
        DGRBP::Connect(CurLoc->GetReturnValuePin(), TraceEnd->FindPin(TEXT("A")));
        DGRBP::Connect(StepVec->GetReturnValuePin(), TraceEnd->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetIgn = DGRBP::AddLocalVarGet(G, G, TEXT("L_Ignore"), 1560, 420);
        UK2Node_Self* SelfNode = DGRBP::SpawnNode<UK2Node_Self>(G, 1560, 500);
        UK2Node_CallArrayFunction* AddIgn = DGRBP::AddArrayCall(G, TEXT("Array_AddUnique"), 1740, 420);
        DGRBP::Connect(GetIgn->FindPin(TEXT("L_Ignore")), AddIgn->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), AddIgn->FindPin(TEXT("NewItem")));
        DGRBP::Exec(SetSpd, AddIgn);

        UK2Node_CallFunction* Trace = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("SphereTraceSingle"), 1980, 0);
        DGRBP::Connect(CurLoc->GetReturnValuePin(), Trace->FindPin(TEXT("Start")));
        DGRBP::Connect(TraceEnd->GetReturnValuePin(), Trace->FindPin(TEXT("End")));
        Trace->FindPin(TEXT("Radius"))->DefaultValue = TEXT("22.0");
        Trace->FindPin(TEXT("TraceChannel"))->DefaultValue = TEXT("TraceTypeQuery1");
        DGRBP::Connect(GetIgn->FindPin(TEXT("L_Ignore")), Trace->FindPin(TEXT("ActorsToIgnore")));
        DGRBP::Exec(AddIgn, Trace);

        UK2Node_CallFunction* BrkHit = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("BreakHitResult"), 2280, 220);
        DGRBP::Connect(Trace->FindPin(TEXT("OutHit")), BrkHit->FindPin(TEXT("Hit")));
        UK2Node_CallFunction* HitObjNm = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), 2480, 280);
        DGRBP::Connect(BrkHit->FindPin(TEXT("HitActor")), HitObjNm->FindPin(TEXT("Object")));
        UK2Node_CallFunction* IsCrate = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Contains"), 2680, 280);
        DGRBP::Connect(HitObjNm->GetReturnValuePin(), IsCrate->FindPin(TEXT("SearchIn")));
        IsCrate->FindPin(TEXT("Substring"))->DefaultValue = TEXT("SM_Crate_D");
        UK2Node_CallFunction* HitCrate = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2860, 220);
        DGRBP::Connect(Trace->GetReturnValuePin(), HitCrate->FindPin(TEXT("A")));
        DGRBP::Connect(IsCrate->GetReturnValuePin(), HitCrate->FindPin(TEXT("B")));

        UEdGraphPin* DetourOff = MakeVecNode(0.0f, -28.0f, 0.0f, 2680, 380);
        UK2Node_CallFunction* DetourTgt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"), 2860, 380);
        DGRBP::Connect(GetTgt->FindPin(TEXT("L_Target")), DetourTgt->FindPin(TEXT("A")));
        DGRBP::Connect(DetourOff, DetourTgt->FindPin(TEXT("B")));
        UK2Node_CallFunction* UseTgt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), 3040, 280);
        DGRBP::Connect(HitCrate->GetReturnValuePin(), UseTgt->FindPin(TEXT("bPickA")));
        DGRBP::Connect(DetourTgt->GetReturnValuePin(), UseTgt->FindPin(TEXT("A")));
        DGRBP::Connect(GetTgt->FindPin(TEXT("L_Target")), UseTgt->FindPin(TEXT("B")));

        UK2Node_VariableGet* GetSpd = DGRBP::AddLocalVarGet(G, G, TEXT("L_Speed"), 3040, 140);
        UK2Node_CallFunction* Interp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("VInterpTo_Constant"), 3260, 160);
        DGRBP::Connect(CurLoc->GetReturnValuePin(), Interp->FindPin(TEXT("Current")));
        DGRBP::Connect(UseTgt->GetReturnValuePin(), Interp->FindPin(TEXT("Target")));
        DGRBP::Connect(InDt, Interp->FindPin(TEXT("DeltaTime")));
        DGRBP::Connect(GetSpd->FindPin(TEXT("L_Speed")), Interp->FindPin(TEXT("InterpSpeed")));

        UK2Node_VariableSet* SetNext = DGRBP::AddLocalVarSet(G, G, TEXT("L_NextPos"), 2380, 0);
        DGRBP::Connect(Interp->GetReturnValuePin(), SetNext->FindPin(TEXT("L_NextPos")));
        UK2Node_CallFunction* MoveA = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("K2_SetActorLocation"), 2640, 0);
        DGRBP::Connect(Interp->GetReturnValuePin(), MoveA->FindPin(TEXT("NewLocation")));
        MoveA->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        MoveA->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("true");
        DGRBP::Exec(Trace, SetNext);
        DGRBP::Exec(SetNext, MoveA);

        // Check arrival at segment target (< 4.0 uu)
        UK2Node_CallFunction* Dist = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Vector_Distance"), 2960, 140);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_NextPos"), 2800, 140)->FindPin(TEXT("L_NextPos")), Dist->FindPin(TEXT("V1")));
        DGRBP::Connect(GetTgt->FindPin(TEXT("L_Target")), Dist->FindPin(TEXT("V2")));
        UK2Node_CallFunction* Arrived = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 3140, 140);
        DGRBP::Connect(Dist->GetReturnValuePin(), Arrived->FindPin(TEXT("A")));
        Arrived->FindPin(TEXT("B"))->DefaultValue = TEXT("4.0");
        UK2Node_IfThenElse* BrArr = DGRBP::AddBranch(G, 2940, 0);
        DGRBP::Exec(MoveA, BrArr);
        DGRBP::Connect(Arrived->GetReturnValuePin(), BrArr->GetConditionPin());

        // Segment 0 -> advance to segment 1
        UK2Node_IfThenElse* BrS0 = DGRBP::AddBranch(G, 3220, 0);
        DGRBP::Exec(BrArr, BrS0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsSeg0->GetReturnValuePin(), BrS0->GetConditionPin());
        UK2Node_VariableSet* SetS1 = DGRBP::AddVarSet(G, TEXT("BackroomMoveSegment"), 3480, -120);
        SetS1->FindPin(TEXT("BackroomMoveSegment"))->DefaultValue = TEXT("1");
        DGRBP::Exec(BrS0, SetS1, UEdGraphSchema_K2::PN_Then);

        // Segment 1 arrived -> Depart(2) => InBackroom(3); Return(4) => AtCounter(0) (+ optional SetCombatMode(true))
        UK2Node_IfThenElse* BrFinDep = DGRBP::AddBranch(G, 3480, 120);
        DGRBP::Exec(BrS0, BrFinDep, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsDep->GetReturnValuePin(), BrFinDep->GetConditionPin());

        UK2Node_VariableSet* SetInBack = DGRBP::AddVarSet(G, TEXT("BackroomState"), 3760, 40);
        SetInBack->FindPin(TEXT("BackroomState"))->DefaultValue = TEXT("3");
        DGRBP::Exec(BrFinDep, SetInBack, UEdGraphSchema_K2::PN_Then);
        WireBumpTransitionCount(G, 4000, 40, SetInBack);

        UK2Node_VariableSet* SetAtCtr = DGRBP::AddVarSet(G, TEXT("BackroomState"), 3760, 260);
        SetAtCtr->FindPin(TEXT("BackroomState"))->DefaultValue = TEXT("0");
        DGRBP::Exec(BrFinDep, SetAtCtr, UEdGraphSchema_K2::PN_Else);
        UEdGraphNode* AftRetCnt = WireBumpTransitionCount(G, 4000, 260, SetAtCtr);
        UK2Node_VariableGet* GetPendC = DGRBP::AddVarGet(G, TEXT("bPendingCombatAfterReturn"), 4460, 380);
        UK2Node_IfThenElse* BrPendC = DGRBP::AddBranch(G, 4560, 260);
        DGRBP::Exec(AftRetCnt, BrPendC);
        DGRBP::Connect(GetPendC->FindPin(TEXT("bPendingCombatAfterReturn")), BrPendC->GetConditionPin());
        UK2Node_VariableSet* ClrPendC = DGRBP::AddVarSet(G, TEXT("bPendingCombatAfterReturn"), 4800, 220);
        ClrPendC->FindPin(TEXT("bPendingCombatAfterReturn"))->DefaultValue = TEXT("false");
        UK2Node_CallFunction* EnterC = DGRBP::AddSelfCall(G, TEXT("SetCombatMode"), 5060, 220);
        EnterC->FindPin(TEXT("bInCombat"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrPendC, ClrPendC, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(ClrPendC, EnterC);
    }

    return true;
}

} // namespace DGRFemmeBackroom
