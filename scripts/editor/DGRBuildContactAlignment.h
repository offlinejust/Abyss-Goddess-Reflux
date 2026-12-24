#pragma once
#include "DGRBlueprintBuilder.h"
#include "Kismet/KismetMathLibrary.h"
namespace DGRContactAlignment {
inline UEdGraphPin* Location(UEdGraph* G,UEdGraphPin* Row){
 UEdGraphPin* Contact=nullptr;
 for(const TCHAR* Name:{TEXT("DA_FamAnim_Result_A_01"),TEXT("DA_FamAnim_Result_B_01"),TEXT("DA_FamAnim_Result_C_01")}){auto* Eq=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_NameName"),-800,440);DGRBP::Connect(Row,Eq->FindPin(TEXT("A")));Eq->FindPin(TEXT("B"))->DefaultValue=Name;if(Contact){auto* Or=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("BooleanOR"),-600,440);DGRBP::Connect(Contact,Or->FindPin(TEXT("A")));DGRBP::Connect(Eq->GetReturnValuePin(),Or->FindPin(TEXT("B")));Contact=Or->GetReturnValuePin();}else Contact=Eq->GetReturnValuePin();}
 // Counter top: -687.6+51.7=-635.9; actor root -693; elbow anchor 96% of 126-unit sprite.
 // Sprite centre relative Z = (-635.9+693) + (0.96-0.5)*126 = 115.06.
 auto* Z=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("SelectFloat"),-400,440);DGRBP::Connect(Contact,Z->FindPin(TEXT("bPickA")));Z->FindPin(TEXT("A"))->DefaultValue=TEXT("115.06");Z->FindPin(TEXT("B"))->DefaultValue=TEXT("134.0");
 auto* V=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("MakeVector"),-200,440);DGRBP::Connect(Z->GetReturnValuePin(),V->FindPin(TEXT("Z")));return V->GetReturnValuePin();
}
}
