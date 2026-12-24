#pragma once
#include "DGRBlueprintBuilder.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
namespace DGRRoundXP {
inline UEdGraphNode* Commit(UEdGraph* G,UEdGraphNode* Prev){
 auto* Stop=DGRBP::AddVarSet(G,TEXT("bRoundActive"),-2600,4900);Stop->FindPin(TEXT("bRoundActive"))->DefaultValue=TEXT("false");DGRBP::Exec(Prev,Stop);
 auto* Map=DGRBP::AddVarGet(G,TEXT("PendingLiverXPByKey"),-2600,5100);
 auto* Keys=DGRBP::AddCall(G,UBlueprintMapLibrary::StaticClass(),TEXT("Map_Keys"),-2400,4900);DGRBP::Connect(Map->FindPin(TEXT("PendingLiverXPByKey")),Keys->FindPin(TEXT("TargetMap")));DGRBP::Exec(Stop,Keys);
 auto* Save=DGRBP::AddVarSet(G,TEXT("PendingXPCommitKeys"),-2200,4900);DGRBP::Connect(Keys->FindPin(TEXT("Keys")),Save->FindPin(TEXT("PendingXPCommitKeys")));DGRBP::Exec(Keys,Save);
 auto* Init=DGRBP::AddVarSet(G,TEXT("PendingXPCommitIndex"),-2000,4900);Init->FindPin(TEXT("PendingXPCommitIndex"))->DefaultValue=TEXT("0");DGRBP::Exec(Save,Init);
 auto* Arr=DGRBP::AddVarGet(G,TEXT("PendingXPCommitKeys"),-2000,5100);auto* Idx=DGRBP::AddVarGet(G,TEXT("PendingXPCommitIndex"),-2000,5200);
 auto* Len=DGRBP::AddArrayCall(G,TEXT("Array_Length"),-1800,5100);DGRBP::Connect(Arr->FindPin(TEXT("PendingXPCommitKeys")),Len->FindPin(TEXT("TargetArray")));
 auto* Less=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Less_IntInt"),-1600,5100);DGRBP::Connect(Idx->FindPin(TEXT("PendingXPCommitIndex")),Less->FindPin(TEXT("A")));DGRBP::Connect(Len->GetReturnValuePin(),Less->FindPin(TEXT("B")));
 auto* Loop=DGRBP::AddBranch(G,-1400,4900);DGRBP::Exec(Init,Loop);DGRBP::Connect(Less->GetReturnValuePin(),Loop->GetConditionPin());
 auto* Key=DGRBP::AddArrayCall(G,TEXT("Array_Get"),-1400,5200);DGRBP::Connect(Arr->FindPin(TEXT("PendingXPCommitKeys")),Key->FindPin(TEXT("TargetArray")));DGRBP::Connect(Idx->FindPin(TEXT("PendingXPCommitIndex")),Key->FindPin(TEXT("Index")));
 auto* Find=DGRBP::AddCall(G,UBlueprintMapLibrary::StaticClass(),TEXT("Map_Find"),-1200,5200);DGRBP::Connect(Map->FindPin(TEXT("PendingLiverXPByKey")),Find->FindPin(TEXT("TargetMap")));DGRBP::Connect(Key->FindPin(TEXT("Item")),Find->FindPin(TEXT("Key")));
 auto* Add=DGRBP::AddSelfCall(G,TEXT("AddPlayerLiverXP"),-1000,4900);DGRBP::Connect(Key->FindPin(TEXT("Item")),Add->FindPin(TEXT("PlayerKey")));DGRBP::Connect(Find->FindPin(TEXT("Value")),Add->FindPin(TEXT("DeltaXP")));DGRBP::Connect(DGRBP::AddVarGet(G,TEXT("bHardMode"),-1200,5300)->FindPin(TEXT("bHardMode")),Add->FindPin(TEXT("bInHardMode")));DGRBP::Exec(Loop,Add,UEdGraphSchema_K2::PN_Then);
 auto* Inc=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Add_IntInt"),-800,5100);DGRBP::Connect(Idx->FindPin(TEXT("PendingXPCommitIndex")),Inc->FindPin(TEXT("A")));Inc->FindPin(TEXT("B"))->DefaultValue=TEXT("1");auto* Next=DGRBP::AddVarSet(G,TEXT("PendingXPCommitIndex"),-600,4900);DGRBP::Connect(Inc->GetReturnValuePin(),Next->FindPin(TEXT("PendingXPCommitIndex")));DGRBP::Exec(Add,Next);DGRBP::Exec(Next,Loop);
 auto* Clear=DGRBP::AddCall(G,UBlueprintMapLibrary::StaticClass(),TEXT("Map_Clear"),-400,4900);DGRBP::Connect(Map->FindPin(TEXT("PendingLiverXPByKey")),Clear->FindPin(TEXT("TargetMap")));DGRBP::Exec(Loop,Clear,UEdGraphSchema_K2::PN_Else);return Clear;
}
}
