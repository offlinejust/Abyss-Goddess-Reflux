#pragma once
#include "DGRBlueprintBuilder.h"

namespace DGRCardRequirements {
inline void AddEffectiveRequirement(UBlueprint* BP, UClass* MathClass) {
    UK2Node_FunctionEntry* Entry = nullptr;
    UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetEffectiveCardRequirement"), Entry);
    auto IntT = DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int);
    auto* ID = Entry->CreateUserDefinedPin(TEXT("SkillID"), IntT, EGPD_Output);
    auto* Rank = Entry->CreateUserDefinedPin(TEXT("Rank"), IntT, EGPD_Output);
    auto* Base = DGRBP::AddSelfCall(G, TEXT("GetSkillBaseReqAlcohol"), 200, 0);
    DGRBP::Connect(ID, Base->FindPin(TEXT("SkillID")));
    DGRBP::Connect(Rank, Base->FindPin(TEXT("Rank")));
    auto* Max = DGRBP::AddSelfCall(G, TEXT("GetEffectivePlayerAlcoholMax"), 450, 0);
    auto* Fog = DGRBP::AddSelfCall(G, TEXT("HasActiveFamTrick"), 700, 0);
    Fog->FindPin(TEXT("TrickID"))->DefaultValue = TEXT("9");
    auto* Req = DGRBP::AddCall(G, MathClass, TEXT("CalcEffectiveRequiredAlcohol"), 950, 0);
    DGRBP::Connect(Base->FindPin(TEXT("BaseReq")), Req->FindPin(TEXT("BaseReq")));
    Req->FindPin(TEXT("Mult"))->DefaultValue = TEXT("1.0");
    DGRBP::Connect(Base->FindPin(TEXT("bOffsetFromMax")), Req->FindPin(TEXT("bOffsetFromAlcoholMax")));
    DGRBP::Connect(Max->FindPin(TEXT("MaxAlc")), Req->FindPin(TEXT("PlayerAlcoholMax")));
    DGRBP::Connect(Fog->FindPin(TEXT("bActive")), Req->FindPin(TEXT("bBrainFogActive")));
    DGRBP::Connect(DGRBP::AddVarGet(G, TEXT("PlayerSoulAlcoholOffset"), 700, 180)->FindPin(TEXT("PlayerSoulAlcoholOffset")), Req->FindPin(TEXT("SoulOffset")));
    auto* Result = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1200, 0);
    if (!Result->FindPin(UEdGraphSchema_K2::PN_Execute)) Result->AllocateDefaultPins();
    auto* Out = Result->CreateUserDefinedPin(TEXT("RequiredAlcohol"), IntT, EGPD_Input);
    DGRBP::Connect(Req->GetReturnValuePin(), Out);
    DGRBP::Exec(Entry, Base); DGRBP::Exec(Base, Max); DGRBP::Exec(Max, Fog);
    DGRBP::Exec(Fog, Req); DGRBP::Exec(Req, Result);
}
}
