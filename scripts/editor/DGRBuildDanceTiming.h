#pragma once
#include "DGRBlueprintBuilder.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
namespace DGRDanceTiming {
inline void Variables(UBlueprint* BP){for(const TCHAR* Name:{TEXT("MusicClockSeconds"),TEXT("MusicClockStamp"),TEXT("MusicClockBpm"),TEXT("MusicClockOffset")})DGRBP::AddVariable(BP,Name,DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),TEXT("0.0"));}
inline UEdGraphPin* FrameTime(UEdGraph* G,UEdGraphPin* Normal){
 auto Get=[&](const TCHAR* N){return DGRBP::AddVarGet(G,N,6000,-3800)->FindPin(N);};
 auto Bin=[&](const TCHAR* Fn,UEdGraphPin* A,UEdGraphPin* B,const TCHAR* Def=nullptr){auto* N=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),Fn,6200,-3800);if(A)DGRBP::Connect(A,N->FindPin(TEXT("A")));if(B)DGRBP::Connect(B,N->FindPin(TEXT("B")));else if(Def)N->FindPin(TEXT("B"))->DefaultValue=Def;return N->GetReturnValuePin();};
 auto* Now=DGRBP::AddCall(G,UGameplayStatics::StaticClass(),TEXT("GetAudioTimeSeconds"),6000,-4000);
 auto* Age=Bin(TEXT("Subtract_FloatFloat"),Now->GetReturnValuePin(),Get(TEXT("MusicClockStamp")));
 auto* Fresh=Bin(TEXT("BooleanAND"),Bin(TEXT("GreaterEqual_FloatFloat"),Age,nullptr,TEXT("0")),Bin(TEXT("Less_FloatFloat"),Age,nullptr,TEXT("0.25")));
 UEdGraphPin* Dance=nullptr;
 for(const TCHAR* Name:{TEXT("DA_FamAnim_Idle_B_00"),TEXT("DA_FamAnim_Idle_B_01"),TEXT("DA_FamAnim_Idle_C_01"),TEXT("DA_FamAnim_Idle_C_03")}){auto* Eq=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_NameName"),6200,-4000);DGRBP::Connect(Get(TEXT("CurrentClipRowName")),Eq->FindPin(TEXT("A")));Eq->FindPin(TEXT("B"))->DefaultValue=Name;Dance=Dance?Bin(TEXT("BooleanOR"),Dance,Eq->GetReturnValuePin()):Eq->GetReturnValuePin();}
 auto* Valid=Bin(TEXT("BooleanAND"),Bin(TEXT("BooleanAND"),Dance,Fresh),Bin(TEXT("Greater_FloatFloat"),Get(TEXT("MusicClockBpm")),nullptr,TEXT("0")));
 auto* Sec=Bin(TEXT("Subtract_FloatFloat"),Bin(TEXT("Add_FloatFloat"),Get(TEXT("MusicClockSeconds")),Age),Get(TEXT("MusicClockOffset")));
 auto* Speed=Bin(TEXT("Divide_FloatFloat"),Get(TEXT("MusicClockBpm")),nullptr,TEXT("120.0"));
 auto* Scaled=Bin(TEXT("Multiply_FloatFloat"),Sec,Speed);
 auto* FramesF=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Conv_IntToFloat"),6200,-4200);DGRBP::Connect(Get(TEXT("TotalFrames")),FramesF->FindPin(TEXT("InInt")));
 auto* Duration=Bin(TEXT("Divide_FloatFloat"),FramesF->GetReturnValuePin(),Get(TEXT("CurrentFPS")));
 auto* Impact=Bin(TEXT("Multiply_FloatFloat"),Duration,nullptr,TEXT("0.25"));
 auto* Select=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("SelectFloat"),6600,-3800);DGRBP::Connect(Valid,Select->FindPin(TEXT("bPickA")));DGRBP::Connect(Bin(TEXT("Add_FloatFloat"),Scaled,Impact),Select->FindPin(TEXT("A")));DGRBP::Connect(Normal,Select->FindPin(TEXT("B")));return Select->GetReturnValuePin();
}
inline bool BindClock(UBlueprint* BP,UEdGraph* EG,UEdGraphNode* Prev,FString& Err){
 auto* Femme=DGRBP::RequireAsset<UClass>(TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"),Err);if(!Femme)return false;
 DGRBP::AddVariable(BP,TEXT("DanceFemme"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object,Femme));
 for(int Channel=0;Channel<2;++Channel){
  const FName Handler=Channel?TEXT("DanceClockB"):TEXT("DanceClockA");auto* Ev=DGRBP::AddCustomEvent(EG,Handler,0,0,10000+Channel*1500);
  auto SoundT=DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object,USoundWave::StaticClass());SoundT.bIsConst=true;
  DGRBP::AddCustomEventParam(Ev,TEXT("PlayingSoundWave"),SoundT);auto* Percent=DGRBP::AddCustomEventParam(Ev,TEXT("PlaybackPercent"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
  auto* Ch=DGRBP::AddVarGet(EG,TEXT("bUseChannelB"),0,10200);auto* Eq=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("EqualEqual_BoolBool"),200,10200);DGRBP::Connect(Ch->FindPin(TEXT("bUseChannelB")),Eq->FindPin(TEXT("A")));Eq->FindPin(TEXT("B"))->DefaultValue=Channel?TEXT("true"):TEXT("false");
  auto* Br=DGRBP::AddBranch(EG,400,10000);DGRBP::Exec(Ev,Br);DGRBP::Connect(Eq->GetReturnValuePin(),Br->GetConditionPin());
  auto* Ref=DGRBP::AddVarGet(EG,TEXT("DanceFemme"),400,10200);auto* Valid=DGRBP::AddCall(EG,UKismetSystemLibrary::StaticClass(),TEXT("IsValid"),600,10200);DGRBP::Connect(Ref->FindPin(TEXT("DanceFemme")),Valid->FindPin(TEXT("Object")));auto* Have=DGRBP::AddBranch(EG,800,10000);DGRBP::Exec(Br,Have,UEdGraphSchema_K2::PN_Then);DGRBP::Connect(Valid->GetReturnValuePin(),Have->GetConditionPin());
  auto* Find=DGRBP::AddCall(EG,UGameplayStatics::StaticClass(),TEXT("GetActorOfClass"),1000,10100);Find->FindPin(TEXT("ActorClass"))->DefaultObject=Femme;auto* Cast=DGRBP::AddCast(EG,Femme,1200,10100);DGRBP::Connect(Find->GetReturnValuePin(),Cast->GetCastSourcePin());DGRBP::Exec(Have,Find,UEdGraphSchema_K2::PN_Else);DGRBP::Exec(Find,Cast);
  auto* Save=DGRBP::AddVarSet(EG,TEXT("DanceFemme"),1400,10100);DGRBP::Connect(Cast->GetCastResultPin(),Save->FindPin(TEXT("DanceFemme")));DGRBP::Exec(Cast,Save);
  auto* Level=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("Divide_IntInt"),1000,10500);DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("MusicStateCode"),800,10500)->FindPin(TEXT("MusicStateCode")),Level->FindPin(TEXT("A")));Level->FindPin(TEXT("B"))->DefaultValue=TEXT("10");
  auto Profile=[&](const TArray<float>& Values){UEdGraphPin* Result=nullptr;for(int L=1;L<=5;++L){auto* Match=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("GreaterEqual_IntInt"),1200,10500);DGRBP::Connect(Level->GetReturnValuePin(),Match->FindPin(TEXT("A")));Match->FindPin(TEXT("B"))->DefaultValue=FString::FromInt(L);auto* S=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("SelectFloat"),1400,10500);DGRBP::Connect(Match->GetReturnValuePin(),S->FindPin(TEXT("bPickA")));S->FindPin(TEXT("A"))->DefaultValue=FString::SanitizeFloat(Values[L-1]);if(Result)DGRBP::Connect(Result,S->FindPin(TEXT("B")));else S->FindPin(TEXT("B"))->DefaultValue=FString::SanitizeFloat(Values[0]);Result=S->GetReturnValuePin();}return Result;};
  // Integer-level profiles are exact sample durations; audio percent is the local playback clock.
  auto* Duration=Profile({96.f,90.f,89.6f,82.5f,81.2307708f});auto* Bpm=Profile({125.f,96.f,150.f,128.f,130.f});auto* Offset=Profile({.02f,.34f,.02f,.02f,.02f});
  auto* Seconds=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("Multiply_FloatFloat"),1600,10500);DGRBP::Connect(Percent,Seconds->FindPin(TEXT("A")));DGRBP::Connect(Duration,Seconds->FindPin(TEXT("B")));
  auto* Now=DGRBP::AddCall(EG,UGameplayStatics::StaticClass(),TEXT("GetAudioTimeSeconds"),1600,10600);
  UEdGraphNode* Tail=nullptr;int32 X=1800;
  for(const auto& P:{TPair<FName,UEdGraphPin*>(TEXT("MusicClockSeconds"),Seconds->GetReturnValuePin()),TPair<FName,UEdGraphPin*>(TEXT("MusicClockStamp"),Now->GetReturnValuePin()),TPair<FName,UEdGraphPin*>(TEXT("MusicClockBpm"),Bpm),TPair<FName,UEdGraphPin*>(TEXT("MusicClockOffset"),Offset)}){auto* N=DGRBP::AddVarSet(EG,P.Key,X,10000,Femme);DGRBP::Connect(Ref->FindPin(TEXT("DanceFemme")),N->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(P.Value,N->FindPin(P.Key));if(Tail)DGRBP::Exec(Tail,N);else{DGRBP::Exec(Have,N,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(Save,N);}Tail=N;X+=200;}
  auto* Audio=DGRBP::AddVarGet(EG,Channel?TEXT("BgmAudioB"):TEXT("BgmAudioA"),0,9800);
  auto* Del=DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG,200,9800);Del->SelectedFunctionName=Handler;Del->AllocateDefaultPins();auto* Bind=DGRBP::SpawnNode<UK2Node_AddDelegate>(EG,400,9800);Bind->SetFromProperty(UAudioComponent::StaticClass()->FindPropertyByName(TEXT("OnAudioPlaybackPercent")),false,UAudioComponent::StaticClass());Bind->AllocateDefaultPins();DGRBP::Connect(Audio->FindPin(Channel?TEXT("BgmAudioB"):TEXT("BgmAudioA")),Bind->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(Del->GetDelegateOutPin(),Bind->GetDelegatePin());DGRBP::Exec(Prev,Bind);Prev=Bind;
 }
 return true;
}
}
