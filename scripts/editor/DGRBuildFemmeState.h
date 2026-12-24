#pragma once
#include "DGRBlueprintBuilder.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
namespace DGRFemmeState {
// Reconcile persistent combat/idle state without interrupting reactions or defeat clips.
inline UEdGraphNode* Refresh(UEdGraph* G,UClass* Core,UClass* Femme,UEdGraphNode* Prev) {
 auto* F=DGRBP::AddVarGet(G,TEXT("FemmeBillboard"),-2200,800);
 auto* C=DGRBP::AddVarGet(G,TEXT("BattleCore"),-2200,900);
 auto Valid=[&](UEdGraphPin* Obj,int32 Y){auto* N=DGRBP::AddCall(G,UKismetSystemLibrary::StaticClass(),TEXT("IsValid"),-2000,Y);DGRBP::Connect(Obj,N->FindPin(TEXT("Object")));return N->GetReturnValuePin();};
 auto Both=[&](UEdGraphPin* A,UEdGraphPin* B,int32 X,int32 Y){auto* N=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),X,Y);DGRBP::Connect(A,N->FindPin(TEXT("A")));DGRBP::Connect(B,N->FindPin(TEXT("B")));return N->GetReturnValuePin();};
 auto* B=DGRBP::AddBranch(G,-1600,600);DGRBP::Exec(Prev,B);
 DGRBP::Connect(Both(Valid(F->FindPin(TEXT("FemmeBillboard")),800),Valid(C->FindPin(TEXT("BattleCore")),900),-1800,800),B->GetConditionPin());
 auto GetF=[&](const TCHAR* Name,int32 Y){auto* N=DGRBP::AddVarGet(G,Name,-1500,Y,Femme);DGRBP::Connect(F->FindPin(TEXT("FemmeBillboard")),N->FindPin(UEdGraphSchema_K2::PN_Self));return N->FindPin(Name);};
 auto* At=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_IntInt"),-1300,800);DGRBP::Connect(GetF(TEXT("BackroomState"),800),At->FindPin(TEXT("A")));At->FindPin(TEXT("B"))->DefaultValue=TEXT("0");
 auto* ND=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Not_PreBool"),-1300,900);DGRBP::Connect(GetF(TEXT("bDefeatSequenceActive"),900),ND->FindPin(TEXT("A")));
 auto* Ready=DGRBP::AddBranch(G,-900,600);DGRBP::Exec(B,Ready,UEdGraphSchema_K2::PN_Then);
 auto* Active=DGRBP::AddVarGet(G,TEXT("bRoundActive"),-1300,1000);
 DGRBP::Connect(Both(Both(At->GetReturnValuePin(),ND->GetReturnValuePin(),-1100,800),Active->FindPin(TEXT("bRoundActive")),-1000,1000),Ready->GetConditionPin());
 auto* IsCM=DGRBP::AddBranch(G,-700,600);DGRBP::Exec(Ready,IsCM,UEdGraphSchema_K2::PN_Then);DGRBP::Connect(GetF(TEXT("bCombatMode"),1100),IsCM->GetConditionPin());
 auto* SetCM=DGRBP::AddCall(G,Femme,TEXT("SetCombatMode"),-500,700);DGRBP::Connect(F->FindPin(TEXT("FemmeBillboard")),SetCM->FindPin(UEdGraphSchema_K2::PN_Self));SetCM->FindPin(TEXT("bInCombat"))->DefaultValue=TEXT("true");DGRBP::Exec(IsCM,SetCM,UEdGraphSchema_K2::PN_Else);
 auto* Resolve=DGRBP::AddCall(G,Femme,TEXT("ResolveDGRAnimClip"),-500,1000);DGRBP::Connect(F->FindPin(TEXT("FemmeBillboard")),Resolve->FindPin(UEdGraphSchema_K2::PN_Self));Resolve->FindPin(TEXT("Category"))->DefaultValue=TEXT("Idle");
 for(const auto& P:{TPair<FName,FName>(TEXT("CurrentLevel"),TEXT("Level")),TPair<FName,FName>(TEXT("CurrentRound"),TEXT("Round")),TPair<FName,FName>(TEXT("FamCurrentAlcohol"),TEXT("FamAlcohol"))}){auto* V=DGRBP::AddVarGet(G,P.Key,-700,1200,Core);DGRBP::Connect(C->FindPin(TEXT("BattleCore")),V->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(V->FindPin(P.Key),Resolve->FindPin(P.Value));}
 auto* Soft=DGRBP::AddCall(G,Femme,TEXT("SetIdleClipSoft"),-200,600);DGRBP::Connect(F->FindPin(TEXT("FemmeBillboard")),Soft->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(Resolve->FindPin(TEXT("ClipRowName")),Soft->FindPin(TEXT("NewIdleClip")));DGRBP::Exec(IsCM,Soft,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(SetCM,Soft);
 auto* Merge=DGRBP::AddSequence(G,1,0,600);DGRBP::Exec(B,Merge,UEdGraphSchema_K2::PN_Else);DGRBP::Exec(Ready,Merge,UEdGraphSchema_K2::PN_Else);DGRBP::Exec(Soft,Merge);return Merge;
}
}
