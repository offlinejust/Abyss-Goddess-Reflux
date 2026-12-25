#pragma once
#include "DGRBlueprintBuilder.h"
#include "DGRBuildSession5Stubs.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputCoreTypes.h"
#include "Kismet2/BlueprintEditorUtils.h"
namespace DGRNativeIW {
inline UBlueprint* NativeHoldStub(FString& Err) {
 const TCHAR* Path=TEXT("/Game/UI/MainOnscreenHUD/HUD_Hold_Activation.HUD_Hold_Activation");
 if(auto* Old=LoadObject<UBlueprint>(nullptr,Path)){
  if(Old->GeneratedClass &&
     Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown")) &&
     Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown"))->FindPropertyByName(TEXT("Finished")) &&
     Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown")) &&
     Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown"))->FindPropertyByName(TEXT("HideCountDown")))
   return Old;
 }
 auto* BP=DGRBP::CreateFreshBlueprint(TEXT("/Game/UI/MainOnscreenHUD"),TEXT("HUD_Hold_Activation"),UUserWidget::StaticClass(),UWidgetBlueprint::StaticClass(),UWidgetBlueprintGeneratedClass::StaticClass());
 if(!BP){Err=TEXT("Native hold activation stub creation failed");return nullptr;}
 auto TextT=DGRBP::MakePinType(UEdGraphSchema_K2::PC_Text);auto FloatT=DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float);auto BoolT=DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean);
 for(const auto& Name:{TEXT("ActionHeader"),TEXT("InputText")})DGRBP::AddVariable(BP,Name,TextT);
 DGRBP::AddVariable(BP,TEXT("Icon"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object,UTexture2D::StaticClass()));
 DGRBP::AddVariable(BP,TEXT("IconTint"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Byte),TEXT("5"));
 DGRBP::AddVariable(BP,TEXT("HoldDuration"),FloatT,TEXT("0.5"));
 DGRBP::AddVariable(BP,TEXT("CountDownDuration"),FloatT,TEXT("0.0"));
 DGRStubs::AddMulticastDelegateStub(BP,TEXT("OnHoldingFinished"),{});
 auto Fn=[&](const TCHAR* Name,const TArray<TPair<FName,FEdGraphPinType>>& Params){UK2Node_FunctionEntry* E=nullptr;DGRBP::AddFunctionGraph(BP,Name,E);for(const auto& P:Params)E->CreateUserDefinedPin(P.Key,P.Value,EGPD_Output);};
 Fn(TEXT("SetHolding"),{TPair<FName,FEdGraphPinType>(FName(TEXT("IsHolding")),BoolT)});
 Fn(TEXT("SetCountDown"),{TPair<FName,FEdGraphPinType>(FName(TEXT("InTime")),FloatT),TPair<FName,FEdGraphPinType>(FName(TEXT("InTotalDuration")),FloatT)});
 {
 UK2Node_FunctionEntry* Entry=nullptr;
 UEdGraph* CountGraph=DGRBP::RequireFunctionGraph(BP,TEXT("SetCountDown"),Entry,Err);
 if(!CountGraph)return nullptr;
 auto* Result=DGRBP::SpawnNode<UK2Node_FunctionResult>(CountGraph,300,0);if(!Result->FindPin(UEdGraphSchema_K2::PN_Execute))Result->AllocateDefaultPins();
 Result->CreateUserDefinedPin(TEXT("Finished"),BoolT,EGPD_Input);
 if(!DGRBP::Exec(Entry,Result)){Err=TEXT("Native SetCountDown result exec connection failed");return nullptr;}
 }
 Fn(TEXT("CancelCountDown"),{TPair<FName,FEdGraphPinType>(FName(TEXT("HideCountDown")),BoolT)});
 if(!DGRBP::CompileAndSaveBlueprint(BP,Err))return nullptr;return BP;
}
inline UWidgetBlueprint* Build(FString& Err) {
 auto* NativeBP=NativeHoldStub(Err);if(!NativeBP)return nullptr;UClass* Native=NativeBP->GeneratedClass.Get();
 auto* W=Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(TEXT("/Game/DGR_Mod/UI"),TEXT("W_DGR_IronWillHUD"),UUserWidget::StaticClass(),UWidgetBlueprint::StaticClass(),UWidgetBlueprintGeneratedClass::StaticClass()));
 if(!W||!W->WidgetTree){Err=TEXT("Iron Will wrapper creation failed");return nullptr;}
 auto* Root=W->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("RootCanvas"));W->WidgetTree->RootWidget=Root;Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
 // Instantiate the actual vanilla HUD widget class at runtime; no DGR artwork is copied over it.
 auto* Child=W->WidgetTree->ConstructWidget<UUserWidget>(Native,TEXT("NativeIronWill"));Child->bIsVariable=true;
 auto SetText=[&](const TCHAR* Name,const FText& Value){if(auto* P=FindFProperty<FTextProperty>(Native,Name))P->SetPropertyValue_InContainer(Child,Value);};
 SetText(TEXT("ActionHeader"),FText::ChangeKey(TEXT(""),TEXT("8F2D6B9E4B9A8B703961DDBDD306510C"),FText::FromString(TEXT("Iron Will!"))));
 SetText(TEXT("InputText"),FText::ChangeKey(TEXT(""),TEXT("B106127E44FDA9A109BF0E9C4530D05D"),FText::FromString(TEXT("Hold [Jump]"))));
 if(auto* P=FindFProperty<FByteProperty>(Native,TEXT("IconTint")))P->SetPropertyValue_InContainer(Child,5);
 auto* Icon=DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks"),TEXT("Icon_Iron_Will"),UTexture2D::StaticClass());
 if(auto* P=FindFProperty<FObjectPropertyBase>(Native,TEXT("Icon")))P->SetObjectPropertyValue_InContainer(Child,Icon);
 if(auto* S=Root->AddChildToCanvas(Child)){S->SetAnchors(FAnchors(.5f,.80f));S->SetAlignment(FVector2D(.5f,.5f));S->SetAutoSize(true);}
 DGRBP::AddVariable(W,TEXT("NativeIronWill"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object,Native));
 DGRBP::AddVariable(W,TEXT("OwningBridge"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object,AActor::StaticClass()));
 for(const auto& P:{TEXT("bCanActivate"),TEXT("bWipeActive"),TEXT("bWasHolding"),TEXT("bActivationSent")})DGRBP::AddVariable(W,P,DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),TEXT("false"));
 DGRBP::AddVariable(W,TEXT("RemainingLP"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int),TEXT("0"));
 DGRBP::AddVariable(W,TEXT("WipeSecondsDisplay"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),TEXT("0.0"));
 DGRBP::AddVariable(W,TEXT("LocalHoldElapsed"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),TEXT("0.0"));
 if(!DGRBP::CompileAndSaveBlueprint(W,Err))return nullptr;
 UK2Node_FunctionEntry* E=nullptr;auto* G=DGRBP::AddFunctionGraph(W,TEXT("RefreshIronWillState"),E);
 auto* Vis=E->CreateUserDefinedPin(TEXT("bInVisible"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),EGPD_Output);
 auto* LP=E->CreateUserDefinedPin(TEXT("InRemainingLP"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int),EGPD_Output);
 auto* Wipe=E->CreateUserDefinedPin(TEXT("bWipeActive"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean),EGPD_Output);
 auto* Time=E->CreateUserDefinedPin(TEXT("InWipeRemaining"),DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float),EGPD_Output);
 UEdGraphNode* Prev=E;int32 X=200;
 for(const auto& P:{TPair<FName,UEdGraphPin*>(TEXT("bCanActivate"),Vis),TPair<FName,UEdGraphPin*>(TEXT("RemainingLP"),LP),TPair<FName,UEdGraphPin*>(TEXT("bWipeActive"),Wipe),TPair<FName,UEdGraphPin*>(TEXT("WipeSecondsDisplay"),Time)}){auto* N=DGRBP::AddVarSet(G,P.Key,X,0);DGRBP::Connect(P.Value,N->FindPin(P.Key));DGRBP::Exec(Prev,N);Prev=N;X+=200;}
 // If !bInVisible -> clear hold latch so next pass-out can activate cleanly
 auto* BrVisRst=DGRBP::AddBranch(G,1000,0);DGRBP::Exec(Prev,BrVisRst);DGRBP::Connect(Vis,BrVisRst->GetConditionPin());
 auto* ClrSent=DGRBP::AddVarSet(G,TEXT("bActivationSent"),1160,120);ClrSent->FindPin(TEXT("bActivationSent"))->DefaultValue=TEXT("false");
 auto* ClrHold=DGRBP::AddVarSet(G,TEXT("LocalHoldElapsed"),1340,120);ClrHold->FindPin(TEXT("LocalHoldElapsed"))->DefaultValue=TEXT("0.0");
 auto* ClrWasH=DGRBP::AddVarSet(G,TEXT("bWasHolding"),1520,120);ClrWasH->FindPin(TEXT("bWasHolding"))->DefaultValue=TEXT("false");
 DGRBP::Exec(BrVisRst,ClrSent,UEdGraphSchema_K2::PN_Else);DGRBP::Exec(ClrSent,ClrHold);DGRBP::Exec(ClrHold,ClrWasH);
 auto* Any=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("BooleanOR"),1520,260);DGRBP::Connect(Vis,Any->FindPin(TEXT("A")));DGRBP::Connect(Wipe,Any->FindPin(TEXT("B")));
 auto* B=DGRBP::AddBranch(G,1720,0);DGRBP::Exec(BrVisRst,B,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(ClrWasH,B);DGRBP::Connect(Any->GetReturnValuePin(),B->GetConditionPin());
 auto* Show=DGRBP::AddCall(G,UWidget::StaticClass(),TEXT("SetVisibility"),1940,-80);Show->FindPin(TEXT("InVisibility"))->DefaultValue=TEXT("SelfHitTestInvisible");DGRBP::Exec(B,Show,UEdGraphSchema_K2::PN_Then);
 auto* Hide=DGRBP::AddCall(G,UWidget::StaticClass(),TEXT("SetVisibility"),1940,80);Hide->FindPin(TEXT("InVisibility"))->DefaultValue=TEXT("Collapsed");DGRBP::Exec(B,Hide,UEdGraphSchema_K2::PN_Else);
 auto* WB=DGRBP::AddBranch(G,2160,-80);DGRBP::Exec(Show,WB);DGRBP::Connect(Wipe,WB->GetConditionPin());
 auto* GN=DGRBP::AddVarGet(G,TEXT("NativeIronWill"),2160,240);
 // Vanilla HUD_Hold_Activation::SetCountDown(InTime, InTotalDuration) displays (InTotalDuration - InTime), so pass elapsed = Clamp(10.0 - InWipeRemaining, 0, 10)!
 auto* ElapsedSub=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("Subtract_FloatFloat"),2160,-280);
 ElapsedSub->FindPin(TEXT("A"))->DefaultValue=TEXT("10.0");DGRBP::Connect(Time,ElapsedSub->FindPin(TEXT("B")));
 auto* ElapsedClp=DGRBP::AddCall(G,UKismetMathLibrary::StaticClass(),TEXT("FClamp"),2340,-280);
 DGRBP::Connect(ElapsedSub->GetReturnValuePin(),ElapsedClp->FindPin(TEXT("Value")));
 ElapsedClp->FindPin(TEXT("Min"))->DefaultValue=TEXT("0.0");ElapsedClp->FindPin(TEXT("Max"))->DefaultValue=TEXT("10.0");
 auto* Count=DGRBP::AddCall(G,Native,TEXT("SetCountDown"),2540,-160);DGRBP::Connect(GN->FindPin(TEXT("NativeIronWill")),Count->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(ElapsedClp->GetReturnValuePin(),Count->FindPin(TEXT("InTime")));Count->FindPin(TEXT("InTotalDuration"))->DefaultValue=TEXT("10.0");DGRBP::Exec(WB,Count,UEdGraphSchema_K2::PN_Then);
 auto* Cancel=DGRBP::AddCall(G,Native,TEXT("CancelCountDown"),2540,0);DGRBP::Connect(GN->FindPin(TEXT("NativeIronWill")),Cancel->FindPin(UEdGraphSchema_K2::PN_Self));Cancel->FindPin(TEXT("HideCountDown"))->DefaultValue=TEXT("true");DGRBP::Exec(WB,Cancel,UEdGraphSchema_K2::PN_Else);
 if(!DGRBP::CompileAndSaveBlueprint(W,Err))return nullptr;return W;
}
inline bool Finalize(UWidgetBlueprint* W,UBlueprint* Bridge,FString& Err){
 if(!W||!Bridge){Err=TEXT("Native Iron Will finalize missing assets");return false;}
 auto* NativeBP=NativeHoldStub(Err);if(!NativeBP)return false;UClass* Native=NativeBP->GeneratedClass.Get();auto* EG=DGRBP::RequireEventGraph(W,Err);if(!EG)return false;
 auto* Done=DGRBP::AddCustomEvent(EG,TEXT("HandleActivateClicked"),0,0,400);
 FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(W);
 auto* GetBr=DGRBP::AddVarGet(EG,TEXT("OwningBridge"),0,540);auto* Cast=DGRBP::AddCast(EG,Bridge->GeneratedClass,200,400);DGRBP::Connect(GetBr->FindPin(TEXT("OwningBridge")),Cast->GetCastSourcePin());DGRBP::Exec(Done,Cast);
 auto* NotSent=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("Not_PreBool"),220,660);
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("bActivationSent"),40,660)->FindPin(TEXT("bActivationSent")),NotSent->FindPin(TEXT("A")));
 auto* CanNow=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),360,620);
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("bCanActivate"),180,580)->FindPin(TEXT("bCanActivate")),CanNow->FindPin(TEXT("A")));
 DGRBP::Connect(NotSent->GetReturnValuePin(),CanNow->FindPin(TEXT("B")));
 auto* Can=DGRBP::AddBranch(EG,440,400);DGRBP::Connect(CanNow->GetReturnValuePin(),Can->GetConditionPin());DGRBP::Exec(Cast,Can);
 auto* MarkSent=DGRBP::AddVarSet(EG,TEXT("bActivationSent"),660,400);MarkSent->FindPin(TEXT("bActivationSent"))->DefaultValue=TEXT("true");
 auto* RPC=DGRBP::AddCall(EG,Bridge->GeneratedClass,TEXT("Server_ActivateIronWill"),900,400);DGRBP::Connect(Cast->GetCastResultPin(),RPC->FindPin(UEdGraphSchema_K2::PN_Self));
 DGRBP::Exec(Can,MarkSent,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(MarkSent,RPC);
 auto* Ctor=DGRBP::AddEventNode(EG,UUserWidget::StaticClass(),TEXT("Construct"),0,0);
 auto* GN=DGRBP::AddVarGet(EG,TEXT("NativeIronWill"),0,180);
 auto* D=DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG,200,-160);D->SelectedFunctionName=TEXT("HandleActivateClicked");D->AllocateDefaultPins();
 auto* Bind=DGRBP::SpawnNode<UK2Node_AddDelegate>(EG,400,0);Bind->SetFromProperty(Native->FindPropertyByName(TEXT("OnHoldingFinished")),false,Native);Bind->AllocateDefaultPins();DGRBP::Connect(GN->FindPin(TEXT("NativeIronWill")),Bind->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(D->GetDelegateOutPin(),Bind->GetDelegatePin());DGRBP::Exec(Ctor,Bind);
 // Tick: poll Jump key (SpaceBar or Gamepad_FaceButton_Bottom), edge-trigger vanilla SetHolding, and drive deterministic 0.50s hold completion
 auto* Tick=DGRBP::AddEventNode(EG,UUserWidget::StaticClass(),TEXT("Tick"),0,900);
 UEdGraphPin* DeltaPin=Tick->FindPin(TEXT("InDeltaTime"));
 auto* PC=DGRBP::AddCall(EG,UUserWidget::StaticClass(),TEXT("GetOwningPlayer"),0,1100);
 auto* KeySp=DGRBP::AddCall(EG,APlayerController::StaticClass(),TEXT("IsInputKeyDown"),200,1100);DGRBP::Connect(PC->GetReturnValuePin(),KeySp->FindPin(UEdGraphSchema_K2::PN_Self));KeySp->FindPin(TEXT("Key"))->DefaultValue=TEXT("SpaceBar");
 auto* KeyGp=DGRBP::AddCall(EG,APlayerController::StaticClass(),TEXT("IsInputKeyDown"),200,1180);DGRBP::Connect(PC->GetReturnValuePin(),KeyGp->FindPin(UEdGraphSchema_K2::PN_Self));KeyGp->FindPin(TEXT("Key"))->DefaultValue=TEXT("Gamepad_FaceButton_Bottom");
 auto* AnyKey=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("BooleanOR"),380,1120);DGRBP::Connect(KeySp->GetReturnValuePin(),AnyKey->FindPin(TEXT("A")));DGRBP::Connect(KeyGp->GetReturnValuePin(),AnyKey->FindPin(TEXT("B")));
 auto* Valid=DGRBP::AddCall(EG,UKismetSystemLibrary::StaticClass(),TEXT("IsValid"),200,1280);DGRBP::Connect(PC->GetReturnValuePin(),Valid->FindPin(TEXT("Object")));
 auto* BV=DGRBP::AddBranch(EG,400,900);DGRBP::Exec(Tick,BV);DGRBP::Connect(Valid->GetReturnValuePin(),BV->GetConditionPin());
 auto* NotSentT=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("Not_PreBool"),380,1260);
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("bActivationSent"),200,1360)->FindPin(TEXT("bActivationSent")),NotSentT->FindPin(TEXT("A")));
 auto* CanHold=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),540,1220);
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("bCanActivate"),380,1360)->FindPin(TEXT("bCanActivate")),CanHold->FindPin(TEXT("A")));
 DGRBP::Connect(NotSentT->GetReturnValuePin(),CanHold->FindPin(TEXT("B")));
 auto* Held=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("BooleanAND"),680,1160);
 DGRBP::Connect(AnyKey->GetReturnValuePin(),Held->FindPin(TEXT("A")));DGRBP::Connect(CanHold->GetReturnValuePin(),Held->FindPin(TEXT("B")));
 // Edge-trigger NativeIronWill->SetHolding(Held) only when holding state changes
 auto* Chg=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("NotEqual_BoolBool"),840,1120);
 DGRBP::Connect(Held->GetReturnValuePin(),Chg->FindPin(TEXT("A")));
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("bWasHolding"),680,1260)->FindPin(TEXT("bWasHolding")),Chg->FindPin(TEXT("B")));
 auto* BrChg=DGRBP::AddBranch(EG,860,900);DGRBP::Exec(BV,BrChg,UEdGraphSchema_K2::PN_Then);DGRBP::Connect(Chg->GetReturnValuePin(),BrChg->GetConditionPin());
 auto* SetWas=DGRBP::AddVarSet(EG,TEXT("bWasHolding"),1080,820);DGRBP::Connect(Held->GetReturnValuePin(),SetWas->FindPin(TEXT("bWasHolding")));
 auto* Set=DGRBP::AddCall(EG,Native,TEXT("SetHolding"),1300,820);DGRBP::Connect(GN->FindPin(TEXT("NativeIronWill")),Set->FindPin(UEdGraphSchema_K2::PN_Self));DGRBP::Connect(Held->GetReturnValuePin(),Set->FindPin(TEXT("IsHolding")));
 DGRBP::Exec(BrChg,SetWas,UEdGraphSchema_K2::PN_Then);DGRBP::Exec(SetWas,Set);
 // Accumulate LocalHoldElapsed while Held, reset to 0 when released; fire HandleActivateClicked at >= 0.50s (matches vanilla HoldDuration)
 auto* BrHeld=DGRBP::AddBranch(EG,1560,900);DGRBP::Exec(Set,BrHeld);DGRBP::Exec(BrChg,BrHeld,UEdGraphSchema_K2::PN_Else);DGRBP::Connect(Held->GetReturnValuePin(),BrHeld->GetConditionPin());
 auto* AddDt=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("Add_FloatFloat"),1760,760);
 DGRBP::Connect(DGRBP::AddVarGet(EG,TEXT("LocalHoldElapsed"),1580,760)->FindPin(TEXT("LocalHoldElapsed")),AddDt->FindPin(TEXT("A")));
 if(DeltaPin)DGRBP::Connect(DeltaPin,AddDt->FindPin(TEXT("B")));
 auto* SetEl=DGRBP::AddVarSet(EG,TEXT("LocalHoldElapsed"),1940,820);DGRBP::Connect(AddDt->GetReturnValuePin(),SetEl->FindPin(TEXT("LocalHoldElapsed")));
 DGRBP::Exec(BrHeld,SetEl,UEdGraphSchema_K2::PN_Then);
 auto* GeDone=DGRBP::AddCall(EG,UKismetMathLibrary::StaticClass(),TEXT("GreaterEqual_FloatFloat"),2140,760);
 DGRBP::Connect(AddDt->GetReturnValuePin(),GeDone->FindPin(TEXT("A")));GeDone->FindPin(TEXT("B"))->DefaultValue=TEXT("0.5");
 auto* BrDone=DGRBP::AddBranch(EG,2200,820);DGRBP::Exec(SetEl,BrDone);DGRBP::Connect(GeDone->GetReturnValuePin(),BrDone->GetConditionPin());
 auto* FireAct=DGRBP::AddSelfCall(EG,TEXT("HandleActivateClicked"),2440,820);DGRBP::Exec(BrDone,FireAct,UEdGraphSchema_K2::PN_Then);
 auto* ResetEl=DGRBP::AddVarSet(EG,TEXT("LocalHoldElapsed"),1800,1040);ResetEl->FindPin(TEXT("LocalHoldElapsed"))->DefaultValue=TEXT("0.0");
 DGRBP::Exec(BrHeld,ResetEl,UEdGraphSchema_K2::PN_Else);
 return DGRBP::CompileAndSaveBlueprint(W,Err);
}
}
