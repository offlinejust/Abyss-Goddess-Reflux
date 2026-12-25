#pragma once

#include "DGRBlueprintBuilder.h"
#include "Engine/DataTable.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"

namespace DGRPlaybackTiming {

inline UEdGraphPin* IsHeldFinalClip(UEdGraph* G, int32 X, int32 Y) {
    UEdGraphPin* Held = DGRBP::AddVarGet(G, TEXT("bHoldLastFrame"), X, Y)->FindPin(TEXT("bHoldLastFrame"));
    for (const FName Queue : { FName(TEXT("QueuedClipRowName")), FName(TEXT("QueuedClipRowName2")) }) {
        auto* Empty = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), X + 200, Y);
        DGRBP::Connect(DGRBP::AddVarGet(G, Queue, X, Y + 100)->FindPin(Queue), Empty->FindPin(TEXT("A")));
        Empty->FindPin(TEXT("B"))->DefaultValue = TEXT("None");
        auto* Both = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), X + 400, Y);
        DGRBP::Connect(Held, Both->FindPin(TEXT("A")));
        DGRBP::Connect(Empty->GetReturnValuePin(), Both->FindPin(TEXT("B")));
        Held = Both->GetReturnValuePin();
        Y += 200;
    }
    return Held;
}

// True only on a tick crossing the end of a complete source animation cycle.
inline UEdGraphPin* CycleBoundary(UEdGraph* G, UEdGraphPin* Delta, int32 X, int32 Y) {
    auto Bin = [&](const TCHAR* Fn, UEdGraphPin* A, UEdGraphPin* B, int32 DY) {
        auto* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Fn, X, Y + DY);
        DGRBP::Connect(A, N->FindPin(TEXT("A"))); DGRBP::Connect(B, N->FindPin(TEXT("B")));
        return N->GetReturnValuePin();
    };
    auto* El = DGRBP::AddVarGet(G, TEXT("AnimElapsed"), X - 200, Y);
    auto* FPS = DGRBP::AddVarGet(G, TEXT("CurrentFPS"), X - 200, Y + 80);
    auto* Frames = DGRBP::AddVarGet(G, TEXT("TotalFrames"), X - 200, Y + 160);
    auto* FramesF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X, Y + 160);
    DGRBP::Connect(Frames->FindPin(TEXT("TotalFrames")), FramesF->FindPin(TEXT("InInt")));
    auto* Duration = Bin(TEXT("Divide_FloatFloat"), FramesF->GetReturnValuePin(), FPS->FindPin(TEXT("CurrentFPS")), 240);
    auto* Previous = Bin(TEXT("Subtract_FloatFloat"), El->FindPin(TEXT("AnimElapsed")), Delta, 320);
    auto* NowCycles = Bin(TEXT("Divide_FloatFloat"), El->FindPin(TEXT("AnimElapsed")), Duration, 400);
    auto* PrevCycles = Bin(TEXT("Divide_FloatFloat"), Previous, Duration, 480);
    auto* NowFloor = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), X + 200, Y + 400);
    auto* PrevFloor = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), X + 200, Y + 480);
    DGRBP::Connect(NowCycles, NowFloor->FindPin(TEXT("A")));
    DGRBP::Connect(PrevCycles, PrevFloor->FindPin(TEXT("A")));
    return Bin(TEXT("Greater_IntInt"), NowFloor->GetReturnValuePin(), PrevFloor->GetReturnValuePin(), 560);
}

// Minimum looping reaction duration guard (e.g. Result_A_00/B_00 are 0.54s loops that should play ~1.6s,
// not flash for a single 0.54s hop). Non-Result loops (such as Idle_A_00 -> Idle_B_01 transitions)
// switch on the next cycle boundary without extra delay.
inline UEdGraphPin* ReactionMinDurationSatisfied(UEdGraph* G, int32 X, int32 Y) {
    UEdGraphPin* CurRow = DGRBP::AddVarGet(G, TEXT("CurrentClipRowName"), X - 220, Y)->FindPin(TEXT("CurrentClipRowName"));
    UEdGraphPin* IsResult = nullptr;
    for (const TCHAR* Name : {
            TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_B_00"), TEXT("DA_FamAnim_Result_C_00"),
            TEXT("DA_FamAnim_Result_A_01"), TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_C_01"),
            TEXT("DA_FamAnim_Idle_C_02"), TEXT("DA_FamAnim_Idle_C_07") }) {
        auto* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), X, Y);
        DGRBP::Connect(CurRow, Eq->FindPin(TEXT("A")));
        Eq->FindPin(TEXT("B"))->DefaultValue = Name;
        if (IsResult) {
            auto* Or = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), X + 220, Y);
            DGRBP::Connect(IsResult, Or->FindPin(TEXT("A")));
            DGRBP::Connect(Eq->GetReturnValuePin(), Or->FindPin(TEXT("B")));
            IsResult = Or->GetReturnValuePin();
        } else {
            IsResult = Eq->GetReturnValuePin();
        }
        Y += 70;
    }
    auto* NotResult = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), X + 440, Y - 140);
    DGRBP::Connect(IsResult, NotResult->FindPin(TEXT("A")));
    auto* GeMin = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_FloatFloat"), X + 440, Y - 60);
    DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("AnimElapsed"), X + 220, Y - 60)->FindPin(TEXT("AnimElapsed")), GeMin->FindPin(TEXT("A")));
    GeMin->FindPin(TEXT("B"))->DefaultValue = TEXT("1.50");
    auto* CanFinish = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), X + 660, Y - 100);
    DGRBP::Connect(NotResult->GetReturnValuePin(), CanFinish->FindPin(TEXT("A")));
    DGRBP::Connect(GeMin->GetReturnValuePin(), CanFinish->FindPin(TEXT("B")));
    return CanFinish->GetReturnValuePin();
}

// Read the exact same chooser and atlas metadata used by Femme playback.
// Outputs:
//   - Duration: full Cheer + Drink + Result (minimum 1.65s for looping Result) + 0.25s tail
//   - DrinkEndDuration: exact source-script voice trigger delay (CheerDur + CS_FamAnim_Drink_* wait)
inline bool AddDrinkSequenceDuration(UBlueprint* BP, FString& OutErr) {
    UClass* Femme = DGRBP::RequireAsset<UClass>(TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"), OutErr);
    UDataTable* DT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnims.DT_DGR_FamAnims"), OutErr);
    if (!Femme || !DT || !DT->RowStruct) return false;
    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFullDrinkSequenceDuration"), Entry);
    DGRBP::AddLocalVariable(BP, G, TEXT("L_Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddLocalVariable(BP, G, TEXT("L_DrinkEnd"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddLocalVariable(BP, G, TEXT("L_CheerDur"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    UEdGraphNode* Prev = Entry;
    for (int32 I = 0; I < 3; ++I) {
        const int32 X = I * 1600;
        auto* Cat = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), X, 200);
        DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("bLastFamDrinkStrong"), X - 160, 200)->FindPin(TEXT("bLastFamDrinkStrong")), Cat->FindPin(TEXT("bPickA")));
        Cat->FindPin(TEXT("A"))->DefaultValue = I == 0 ? TEXT("Cheers") : (I == 1 ? TEXT("DrinkStrong") : TEXT("ResultStrong"));
        Cat->FindPin(TEXT("B"))->DefaultValue = I == 0 ? TEXT("Cheers") : (I == 1 ? TEXT("DrinkWeak") : TEXT("ResultWeak"));
        auto* Nm = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), X + 160, 200);
        DGRBP::Connect(Cat->GetReturnValuePin(), Nm->FindPin(TEXT("InString")));
        auto* Resolve = DGRBP::AddCall(G, Femme, TEXT("ResolveDGRAnimClip"), X + 320, 180);
        Resolve->FindPin(UEdGraphSchema_K2::PN_Self)->DefaultObject = Femme->GetDefaultObject();
        DGRBP::Connect(Nm->GetReturnValuePin(), Resolve->FindPin(TEXT("Category")));
        for (const auto& Pair : { TPair<FName, FName>(TEXT("CurrentLevel"), TEXT("Level")),
                                 TPair<FName, FName>(TEXT("CurrentRound"), TEXT("Round")),
                                 TPair<FName, FName>(TEXT("FamCurrentAlcohol"), TEXT("FamAlcohol")) }) {
            DGRBP::Connect(DGRBP::AddVarGet(G, Pair.Key, X + 100, 340)->FindPin(Pair.Key), Resolve->FindPin(Pair.Value));
        }
        auto* Row = DGRBP::AddGetDataTableRow(G, DT, X + 500, 0);
        DGRBP::Connect(Resolve->FindPin(TEXT("ClipRowName")), Row->GetRowNamePin());
        DGRBP::Exec(Prev, Row);
        auto* Data = DGRBP::AddBreakStruct(G, DT->RowStruct, X + 660, 160);
        DGRBP::Connect(Row->GetResultPin(), Data->FindPin(DT->RowStruct->GetFName()));
        auto* Frames = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), X + 800, 160);
        DGRBP::Connect(DGRBP::FindStructPin(Data, TEXT("TotalFrames")), Frames->FindPin(TEXT("InInt")));
        auto* Dur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), X + 960, 160);
        DGRBP::Connect(Frames->GetReturnValuePin(), Dur->FindPin(TEXT("A")));
        DGRBP::Connect(DGRBP::FindStructPin(Data, TEXT("FPS")), Dur->FindPin(TEXT("B")));

        UEdGraphPin* EffDurPin = Dur->GetReturnValuePin();
        if (I == 2) {
            // Looping Result reaction holds for at least 1.65s (matches 3 cycles of 0.54s Result_A/B_00).
            auto* MaxRes = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), X + 1060, 220);
            DGRBP::Connect(EffDurPin, MaxRes->FindPin(TEXT("A")));
            MaxRes->FindPin(TEXT("B"))->DefaultValue = TEXT("1.65");
            EffDurPin = MaxRes->GetReturnValuePin();
        }

        auto* Sum = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), X + 1140, 160);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Duration"), X + 960, 300)->FindPin(TEXT("L_Duration")), Sum->FindPin(TEXT("A")));
        DGRBP::Connect(EffDurPin, Sum->FindPin(TEXT("B")));
        auto* Save = DGRBP::AddLocalVarSet(G, G, TEXT("L_Duration"), X + 1280, 0);
        DGRBP::Connect(Sum->GetReturnValuePin(), Save->FindPin(TEXT("L_Duration")));
        DGRBP::Exec(Row, Save);
        Prev = Save;

        if (I == 0) {
            auto* SaveCheer = DGRBP::AddLocalVarSet(G, G, TEXT("L_CheerDur"), X + 1440, 0);
            DGRBP::Connect(Dur->GetReturnValuePin(), SaveCheer->FindPin(TEXT("L_CheerDur")));
            DGRBP::Exec(Save, SaveCheer);
            Prev = SaveCheer;
        } else if (I == 1) {
            // Exact original CS_FamAnim_Drink_* voice offset from start of Drink clip:
            // Strong_A=2.2, Strong_B=2.6, Strong_C=3.4, Weak_A=1.8, Weak_B=2.6, Weak_C=3.2
            struct FVoiceWait { const TCHAR* Row; const TCHAR* Sec; };
            static const FVoiceWait Waits[] = {
                { TEXT("DA_FamAnim_Drink_Strong_A_00"), TEXT("2.2") },
                { TEXT("DA_FamAnim_Drink_Strong_B_00"), TEXT("2.6") },
                { TEXT("DA_FamAnim_Drink_Strong_C_00"), TEXT("3.4") },
                { TEXT("DA_FamAnim_Drink_Weak_A_00"),   TEXT("1.8") },
                { TEXT("DA_FamAnim_Drink_Weak_B_00"),   TEXT("2.6") },
                { TEXT("DA_FamAnim_Drink_Weak_C_00"),   TEXT("3.2") },
            };
            UEdGraphPin* WaitPin = nullptr;
            int32 WY = 420;
            for (const FVoiceWait& W : Waits) {
                auto* Eq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_NameName"), X + 900, WY);
                DGRBP::Connect(Resolve->FindPin(TEXT("ClipRowName")), Eq->FindPin(TEXT("A")));
                Eq->FindPin(TEXT("B"))->DefaultValue = W.Row;
                auto* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), X + 1140, WY);
                DGRBP::Connect(Eq->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));
                Sel->FindPin(TEXT("A"))->DefaultValue = W.Sec;
                if (WaitPin) DGRBP::Connect(WaitPin, Sel->FindPin(TEXT("B")));
                else Sel->FindPin(TEXT("B"))->DefaultValue = TEXT("2.2");
                WaitPin = Sel->GetReturnValuePin();
                WY += 75;
            }
            auto* AddCheer = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), X + 1320, 420);
            DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_CheerDur"), X + 1140, 900)->FindPin(TEXT("L_CheerDur")), AddCheer->FindPin(TEXT("A")));
            DGRBP::Connect(WaitPin, AddCheer->FindPin(TEXT("B")));
            auto* End = DGRBP::AddLocalVarSet(G, G, TEXT("L_DrinkEnd"), X + 1440, 0);
            DGRBP::Connect(AddCheer->GetReturnValuePin(), End->FindPin(TEXT("L_DrinkEnd")));
            DGRBP::Exec(Save, End);
            Prev = End;
        }
    }
    auto* Tail = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 5000, 160);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Duration"), 4800, 160)->FindPin(TEXT("L_Duration")), Tail->FindPin(TEXT("A")));
    Tail->FindPin(TEXT("B"))->DefaultValue = TEXT("0.25");
    auto* Result = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 5200, 0);
    if (!Result->FindPin(UEdGraphSchema_K2::PN_Execute)) Result->AllocateDefaultPins();
    auto* Out = Result->CreateUserDefinedPin(TEXT("Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
    auto* EndOut = Result->CreateUserDefinedPin(TEXT("DrinkEndDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_DrinkEnd"), 4800, 300)->FindPin(TEXT("L_DrinkEnd")), EndOut);
    DGRBP::Connect(Tail->GetReturnValuePin(), Out);
    DGRBP::Exec(Prev, Result);
    return true;
}

} // namespace DGRPlaybackTiming
