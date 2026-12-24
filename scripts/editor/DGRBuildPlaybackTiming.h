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

// Read the exact same chooser and atlas metadata used by Femme playback.
// Include the result reaction, which the old Cheer+Drink timer omitted entirely.
inline bool AddDrinkSequenceDuration(UBlueprint* BP, FString& OutErr) {
    UClass* Femme = DGRBP::RequireAsset<UClass>(TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"), OutErr);
    UDataTable* DT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnims.DT_DGR_FamAnims"), OutErr);
    if (!Femme || !DT || !DT->RowStruct) return false;
    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetFullDrinkSequenceDuration"), Entry);
    DGRBP::AddLocalVariable(BP, G, TEXT("L_Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddLocalVariable(BP,G,TEXT("L_DrinkEnd"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),TEXT("0.0"));
    UEdGraphNode* Prev = Entry;
    for (int32 I = 0; I < 3; ++I) {
        const int32 X = I * 1400;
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
        auto* Sum = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), X + 1100, 160);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Duration"), X + 960, 300)->FindPin(TEXT("L_Duration")), Sum->FindPin(TEXT("A")));
        DGRBP::Connect(Dur->GetReturnValuePin(), Sum->FindPin(TEXT("B")));
        auto* Save = DGRBP::AddLocalVarSet(G, G, TEXT("L_Duration"), X + 1220, 0);
        DGRBP::Connect(Sum->GetReturnValuePin(), Save->FindPin(TEXT("L_Duration")));
        DGRBP::Exec(Row, Save);
        Prev = Save;
        if(I==1){auto* End=DGRBP::AddLocalVarSet(G,G,TEXT("L_DrinkEnd"),X+1300,0);DGRBP::Connect(DGRBP::AddLocalVarGet(G,G,TEXT("L_Duration"),X+1250,300)->FindPin(TEXT("L_Duration")),End->FindPin(TEXT("L_DrinkEnd")));DGRBP::Exec(Save,End);Prev=End;}
    }
    auto* Tail = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 4400, 160);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Duration"), 4200, 160)->FindPin(TEXT("L_Duration")), Tail->FindPin(TEXT("A")));
    Tail->FindPin(TEXT("B"))->DefaultValue = TEXT("0.25");
    auto* Result = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 4600, 0);
    if (!Result->FindPin(UEdGraphSchema_K2::PN_Execute)) Result->AllocateDefaultPins();
    auto* Out = Result->CreateUserDefinedPin(TEXT("Duration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
    auto* EndOut=Result->CreateUserDefinedPin(TEXT("DrinkEndDuration"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),EGPD_Input);
    DGRBP::Connect(DGRBP::AddLocalVarGet(G,G,TEXT("L_DrinkEnd"),4200,300)->FindPin(TEXT("L_DrinkEnd")),EndOut);
    DGRBP::Connect(Tail->GetReturnValuePin(), Out); DGRBP::Exec(Prev, Result);
    return true;
}
}
