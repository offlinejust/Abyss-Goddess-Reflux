#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildSession7Stubs.h"

#include "CharacterStateComponent.h"
#include "CommunicationComponent.h"
#include "DialogDataAsset.h"
#include "ECharacterState.h"
#include "ESpacerigStartType.h"
#include "FSDGameModeSpaceRig.h"
#include "FSDGameState.h"
#include "FSDPlayerController.h"
#include "FadeScreenSubSystem.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "K2Node_Message.h"
#include "K2Node_Self.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PassedOutStateComponent.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"
#include "SpacerigStart.h"

namespace DGRPassedOut {

// Native UE 4.27.2 re-implementation of /Game/Character/States/BP_PassedOut
// Parent: UPassedOutStateComponent
// Preserves 100% of all 9 vanilla functions & 3 properties (+ CDO shout defaults) from decompiled ScriptBytecode,
// plus public ExecuteMedBaySequence() and DGR ReceiveTeamPassedOut / ReceiveStateEnter interception (SPEC.md §1.3, §7).
inline UBlueprint* BuildPassedOutBlueprint(UBlueprint* GameManagerBP, FString& OutErr) {
    if (!GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("Null GameManagerBP passed to BuildPassedOutBlueprint");
        return nullptr;
    }
    UClass* GMClass = GameManagerBP->GeneratedClass;

    UDialogDataAsset* ReviveShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_Revived"), OutErr);
    if (!ReviveShout) return nullptr;

    UDialogDataAsset* EnterShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_PassingOut"), OutErr);
    if (!EnterShout) return nullptr;

    UDialogDataAsset* AttentionShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk"), OutErr);
    if (!AttentionShout) return nullptr;

    UDialogDataAsset* WakeCabinShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig"), TEXT("Shout_WakingUpInCabin_Drunk"), OutErr);
    if (!WakeCabinShout) return nullptr;

    UBlueprint* GlassBaseBP = DGRStubsS7::GetOrCreateBarGlassPhysicsBaseStub(OutErr);
    if (!GlassBaseBP || !GlassBaseBP->GeneratedClass) return nullptr;
    UClass* GlassBaseClass = GlassBaseBP->GeneratedClass;

    UBlueprint* IJukeboxBP = DGRStubsS7::GetOrCreateIJukeboxStub(OutErr);
    if (!IJukeboxBP || !IJukeboxBP->GeneratedClass) return nullptr;
    UClass* IJukeboxClass = IJukeboxBP->GeneratedClass;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/Character/States"),
        TEXT("BP_PassedOut"),
        UPassedOutStateComponent::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_PassedOut");
        return nullptr;
    }

    // --- 2 Vanilla member properties (+ auto-generated UberGraphFrame = 3) ---
    DGRBP::AddVariable(BP, TEXT("Start Transform"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FTransform>::Get()));
    DGRBP::AddVariable(BP, TEXT("WakeInBed"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    // -----------------------------------------------------------------------
    // 1. Pure function: AllPassedOut() -> bool AllPassedOut
    //    Loops UGameFunctionLibrary::GetFSDGameState(this)->ActivePlayerCharacters;
    //    returns false if any character's GetCurrentState() != PassedOut (11), else true.
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("AllPassedOut"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Result"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1900, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAll = Res->CreateUserDefinedPin(
            TEXT("AllPassedOut"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UK2Node_VariableGet* GetLRes = DGRBP::AddLocalVarGet(G, G, TEXT("L_Result"), 1680, 120);
        DGRBP::Connect(GetLRes->FindPin(TEXT("L_Result")), OutAll);

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"), 160, 220);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 380, 220);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 560, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());
        DGRBP::Exec(BrGS, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableGet* GetChars = DGRBP::AddVarGet(G, TEXT("ActivePlayerCharacters"), 560, 260, AFSDGameState::StaticClass());
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetChars->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 800, 260);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrLen->FindPin(TEXT("TargetArray")));

        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 800, 160);
        UK2Node_CallFunction* LtLen = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 980, 180);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), LtLen->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LtLen->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1160, 0);
        DGRBP::Exec(BrGS, BrLoop, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(LtLen->GetReturnValuePin(), BrLoop->GetConditionPin());
        DGRBP::Exec(BrLoop, Res, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1360, 220);
        DGRBP::Connect(GetChars->FindPin(TEXT("ActivePlayerCharacters")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* GetSt = DGRBP::AddCall(G, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"), 1560, 220);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), GetSt->FindPin(UEdGraphSchema_K2::PN_Self));

        // ECharacterState::PassedOut == 11
        UK2Node_CallFunction* NeqPO = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ByteByte"), 1760, 220);
        DGRBP::Connect(GetSt->GetReturnValuePin(), NeqPO->FindPin(TEXT("A")));
        NeqPO->FindPin(TEXT("B"))->DefaultValue = TEXT("11");

        UK2Node_IfThenElse* BrNotPO = DGRBP::AddBranch(G, 1400, -100);
        DGRBP::Exec(BrLoop, BrNotPO, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NeqPO->GetReturnValuePin(), BrNotPO->GetConditionPin());

        // True (not passed out) -> L_Result = false -> return
        UK2Node_VariableSet* SetFalse = DGRBP::AddLocalVarSet(G, G, TEXT("L_Result"), 1640, -160);
        SetFalse->FindPin(TEXT("L_Result"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrNotPO, SetFalse, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetFalse, Res);

        // False (is passed out) -> L_Idx++ -> loop
        UK2Node_CallFunction* IncIdx = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1640, -20);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), IncIdx->FindPin(TEXT("A")));
        IncIdx->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1840, -40);
        DGRBP::Connect(IncIdx->GetReturnValuePin(), SetIdx->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(BrNotPO, SetIdx, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetIdx, BrLoop);
    }

    // -----------------------------------------------------------------------
    // 2. EventGraph: all vanilla events & custom events + ExecuteMedBaySequence
    // -----------------------------------------------------------------------
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP);

    UK2Node_CustomEvent* EvFadeBlack = DGRBP::AddCustomEvent(
        EG, TEXT("BeginFadeToBlack"), FUNC_Net | FUNC_NetClient | FUNC_NetReliable, 0, 0);
    UK2Node_CustomEvent* EvRemoveMugs = DGRBP::AddCustomEvent(EG, TEXT("Remove Drinking Mugs"), 0, 0, 340);
    UK2Node_CustomEvent* EvTurnOffJuke = DGRBP::AddCustomEvent(EG, TEXT("Turn Off Juke Box"), 0, 0, 740);
    UK2Node_CustomEvent* EvMedBay = DGRBP::AddCustomEvent(EG, TEXT("ExecuteMedBaySequence"), 0, 0, 1180);

    // Temp loop indices as local/member-free: use EventGraph helper variables (private transient)
    DGRBP::AddVariable(BP, TEXT("DGR_LoopIdxA"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DGR_LoopIdxB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DGR_CachedMugs"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));
    DGRBP::AddVariable(BP, TEXT("DGR_CachedJukes"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, AActor::StaticClass(), EPinContainerType::Array));

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // 2a. BeginFadeToBlack (Client Reliable RPC): WakeInBed = true -> FadeScreenToBlack(2.0, 0.0, true, false, false, false, nullptr)
    {
        UK2Node_VariableSet* SetWake = DGRBP::AddVarSet(EG, TEXT("WakeInBed"), 280, 0);
        SetWake->FindPin(TEXT("WakeInBed"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* FadeTo = DGRBP::AddCall(EG, UFadeScreenSubSystem::StaticClass(), TEXT("FadeScreenToBlack"), 540, 0);
        FadeTo->FindPin(TEXT("FadeTime"))->DefaultValue = TEXT("2.0");
        FadeTo->FindPin(TEXT("Delay"))->DefaultValue = TEXT("0.0");
        FadeTo->FindPin(TEXT("ResetExistingFades"))->DefaultValue = TEXT("true");
        FadeTo->FindPin(TEXT("CapFramerate"))->DefaultValue = TEXT("false");
        FadeTo->FindPin(TEXT("FadeWorldOnly"))->DefaultValue = TEXT("false");
        FadeTo->FindPin(TEXT("ToSpaceRig"))->DefaultValue = TEXT("false");

        DGRBP::Exec(EvFadeBlack, SetWake);
        DGRBP::Exec(SetWake, FadeTo);
    }

    // 2b. Remove Drinking Mugs: GetAllActorsOfClass(Bar_Glass_Physics_Base) -> loop K2_DestroyActor
    {
        UK2Node_CallFunction* GetMugs = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), 280, 340);
        GetMugs->FindPin(TEXT("ActorClass"))->DefaultObject = GlassBaseClass;

        UK2Node_VariableSet* StoreMugs = DGRBP::AddVarSet(EG, TEXT("DGR_CachedMugs"), 580, 340);
        DGRBP::Connect(GetMugs->FindPin(TEXT("OutActors")), StoreMugs->FindPin(TEXT("DGR_CachedMugs")));

        UK2Node_VariableSet* ResetIdx = DGRBP::AddVarSet(EG, TEXT("DGR_LoopIdxA"), 860, 340);
        ResetIdx->FindPin(TEXT("DGR_LoopIdxA"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetIdx = DGRBP::AddVarGet(EG, TEXT("DGR_LoopIdxA"), 1100, 460);
        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(EG, TEXT("DGR_CachedMugs"), 1100, 520);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(EG, TEXT("Array_Length"), 1300, 520);
        DGRBP::Connect(GetArr->FindPin(TEXT("DGR_CachedMugs")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* Lt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1500, 480);
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxA")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br = DGRBP::AddBranch(EG, 1700, 340);
        DGRBP::Connect(Lt->GetReturnValuePin(), Br->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(EG, TEXT("Array_Get"), 1920, 460);
        DGRBP::Connect(GetArr->FindPin(TEXT("DGR_CachedMugs")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxA")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_CallFunction* Dest = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_DestroyActor"), 2140, 340);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), Dest->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2380, 460);
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxA")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddVarSet(EG, TEXT("DGR_LoopIdxA"), 2400, 340);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("DGR_LoopIdxA")));

        DGRBP::Exec(EvRemoveMugs, GetMugs);
        DGRBP::Exec(GetMugs, StoreMugs);
        DGRBP::Exec(StoreMugs, ResetIdx);
        DGRBP::Exec(ResetIdx, Br);
        DGRBP::Exec(Br, Dest, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Dest, SetIdx);
        DGRBP::Exec(SetIdx, Br);
    }

    // 2c. Turn Off Juke Box: GetAllActorsWithInterface(IJukebox) -> loop StopJukebox()
    {
        UK2Node_CallFunction* GetJukes = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetAllActorsWithInterface"), 280, 740);
        GetJukes->FindPin(TEXT("Interface"))->DefaultObject = IJukeboxClass;

        UK2Node_VariableSet* StoreJukes = DGRBP::AddVarSet(EG, TEXT("DGR_CachedJukes"), 600, 740);
        DGRBP::Connect(GetJukes->FindPin(TEXT("OutActors")), StoreJukes->FindPin(TEXT("DGR_CachedJukes")));

        UK2Node_VariableSet* ResetIdx = DGRBP::AddVarSet(EG, TEXT("DGR_LoopIdxB"), 880, 740);
        ResetIdx->FindPin(TEXT("DGR_LoopIdxB"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetIdx = DGRBP::AddVarGet(EG, TEXT("DGR_LoopIdxB"), 1100, 860);
        UK2Node_VariableGet* GetArr = DGRBP::AddVarGet(EG, TEXT("DGR_CachedJukes"), 1100, 920);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(EG, TEXT("Array_Length"), 1300, 920);
        DGRBP::Connect(GetArr->FindPin(TEXT("DGR_CachedJukes")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* Lt = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1500, 880);
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxB")), Lt->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Lt->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br = DGRBP::AddBranch(EG, 1700, 740);
        DGRBP::Connect(Lt->GetReturnValuePin(), Br->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(EG, TEXT("Array_Get"), 1920, 860);
        DGRBP::Connect(GetArr->FindPin(TEXT("DGR_CachedJukes")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxB")), ArrGet->FindPin(TEXT("Index")));

        // Interface message call: StopJukebox on actor via UK2Node_Message
        UK2Node_Message* StopJuke = NewObject<UK2Node_Message>(EG);
        StopJuke->FunctionReference.SetExternalMember(TEXT("StopJukebox"), IJukeboxClass);
        EG->AddNode(StopJuke, false, false);
        StopJuke->CreateNewGuid();
        StopJuke->PostPlacedNewNode();
        StopJuke->AllocateDefaultPins();
        StopJuke->NodePosX = 2160;
        StopJuke->NodePosY = 740;
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), StopJuke->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_CallFunction* Inc = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2420, 860);
        DGRBP::Connect(GetIdx->FindPin(TEXT("DGR_LoopIdxB")), Inc->FindPin(TEXT("A")));
        Inc->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetIdx = DGRBP::AddVarSet(EG, TEXT("DGR_LoopIdxB"), 2440, 740);
        DGRBP::Connect(Inc->GetReturnValuePin(), SetIdx->FindPin(TEXT("DGR_LoopIdxB")));

        DGRBP::Exec(EvTurnOffJuke, GetJukes);
        DGRBP::Exec(GetJukes, StoreJukes);
        DGRBP::Exec(StoreJukes, ResetIdx);
        DGRBP::Exec(ResetIdx, Br);
        DGRBP::Exec(Br, StopJuke, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(StopJuke, SetIdx);
        DGRBP::Exec(SetIdx, Br);
    }

    // 2d. ExecuteMedBaySequence() (Public):
    //     WakeInBed = true -> if HasAuthority && GetStateActive:
    //       BeginFadeToBlack() -> Turn Off Juke Box() -> Delay(2.5) -> if GetStateActive:
    //         Remove Drinking Mugs() -> Character->K2_SetActorTransform(Start Transform, false, false)
    //         -> Character->ChangeState(Walking) -> PlayPitched(Shout_WakingUpInCabin_Drunk)
    {
        UK2Node_VariableSet* SetWake = DGRBP::AddVarSet(EG, TEXT("WakeInBed"), 280, 1180);
        SetWake->FindPin(TEXT("WakeInBed"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("HasAuthority"), 280, 1300);
        UK2Node_CallFunction* IsAct1 = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("GetStateActive"), 280, 1360);
        UK2Node_CallFunction* And1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 520, 1320);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), And1->FindPin(TEXT("A")));
        DGRBP::Connect(IsAct1->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br1 = DGRBP::AddBranch(EG, 720, 1180);
        DGRBP::Connect(And1->GetReturnValuePin(), Br1->GetConditionPin());

        UK2Node_CallFunction* CallFade = DGRBP::AddSelfCall(EG, TEXT("BeginFadeToBlack"), 960, 1180);
        UK2Node_CallFunction* CallJuke = DGRBP::AddSelfCall(EG, TEXT("Turn Off Juke Box"), 1220, 1180);
        UK2Node_CallFunction* Delay25 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 1500, 1180);
        Delay25->FindPin(TEXT("Duration"))->DefaultValue = TEXT("2.5");

        UK2Node_CallFunction* IsAct2 = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("GetStateActive"), 1500, 1320);
        UK2Node_IfThenElse* Br2 = DGRBP::AddBranch(EG, 1780, 1180);
        DGRBP::Connect(IsAct2->GetReturnValuePin(), Br2->GetConditionPin());

        UK2Node_CallFunction* CallMugs = DGRBP::AddSelfCall(EG, TEXT("Remove Drinking Mugs"), 2020, 1180);

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("Character"), 2040, 1320);
        UK2Node_VariableGet* GetStartTf = DGRBP::AddVarGet(EG, TEXT("Start Transform"), 2040, 1380);
        UK2Node_CallFunction* SetTf = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_SetActorTransform"), 2340, 1180);
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), SetTf->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetStartTf->FindPin(TEXT("Start Transform")), SetTf->FindPin(TEXT("NewTransform")));
        SetTf->FindPin(TEXT("bSweep"))->DefaultValue = TEXT("false");
        SetTf->FindPin(TEXT("bTeleport"))->DefaultValue = TEXT("false");

        UK2Node_CallFunction* ChgWalk = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 2680, 1180);
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), ChgWalk->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgWalk->FindPin(TEXT("NewState"))->DefaultValue = TEXT("Walking");

        UK2Node_VariableGet* GetComm = DGRBP::AddVarGet(EG, TEXT("CommunicationComponent"), 2680, 1320, APlayerCharacter::StaticClass());
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetComm->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* PlaySh = DGRBP::AddCall(EG, UCommunicationComponent::StaticClass(), TEXT("PlayPitched"), 2980, 1180);
        DGRBP::Connect(GetComm->FindPin(TEXT("CommunicationComponent")), PlaySh->FindPin(UEdGraphSchema_K2::PN_Self));
        PlaySh->FindPin(TEXT("NewShout"))->DefaultObject = WakeCabinShout;
        PlaySh->FindPin(TEXT("IgnoreCoolDown"))->DefaultValue = TEXT("false");

        DGRBP::Exec(EvMedBay, SetWake);
        DGRBP::Exec(SetWake, Br1);
        DGRBP::Exec(Br1, CallFade, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallFade, CallJuke);
        DGRBP::Exec(CallJuke, Delay25);
        DGRBP::Exec(Delay25, Br2, TEXT("Completed"));
        DGRBP::Exec(Br2, CallMugs, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallMugs, SetTf);
        DGRBP::Exec(SetTf, ChgWalk);
        DGRBP::Exec(ChgWalk, PlaySh);
    }

    // 2e. ReceiveBeginPlay: Delay(0.5) -> Start Transform = Character->GetTransform(),
    //     then if SpaceRig GameMode -> GetFreeSpawnOfType(Medbay=1, FSDPC) -> Start Transform = SpacerigStart->GetTransform()
    {
        UK2Node_Event* EvBP = DGRBP::AddEventNode(EG, UActorComponent::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 1620);
        UK2Node_CallFunction* Delay05 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 260, 1620);
        Delay05->FindPin(TEXT("Duration"))->DefaultValue = TEXT("0.5");

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("Character"), 480, 1740);
        UK2Node_CallFunction* GetCharTf = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetTransform"), 680, 1740);
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetCharTf->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetTf1 = DGRBP::AddVarSet(EG, TEXT("Start Transform"), 900, 1620);
        DGRBP::Connect(GetCharTf->GetReturnValuePin(), SetTf1->FindPin(TEXT("Start Transform")));

        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetGameMode"), 920, 1760);
        UK2Node_DynamicCast* CastSR = DGRBP::AddCast(EG, AFSDGameModeSpaceRig::StaticClass(), 1160, 1620);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastSR->GetCastSourcePin());

        UK2Node_CallFunction* GetCtrl = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("GetController"), 1200, 1780);
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetCtrl->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(EG, AFSDPlayerController::StaticClass(), 1460, 1620);
        DGRBP::Connect(GetCtrl->GetReturnValuePin(), CastPC->GetCastSourcePin());

        UK2Node_CallFunction* GetSpawn = DGRBP::AddCall(EG, AFSDGameModeSpaceRig::StaticClass(), TEXT("GetFreeSpawnOfType"), 1760, 1620);
        DGRBP::Connect(CastSR->GetCastResultPin(), GetSpawn->FindPin(UEdGraphSchema_K2::PN_Self));
        GetSpawn->FindPin(TEXT("aType"))->DefaultValue = TEXT("Medbay");
        DGRBP::Connect(CastPC->GetCastResultPin(), GetSpawn->FindPin(TEXT("AController")));

        UK2Node_CallFunction* ValSp = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2040, 1740);
        DGRBP::Connect(GetSpawn->GetReturnValuePin(), ValSp->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSp = DGRBP::AddBranch(EG, 2220, 1620);
        DGRBP::Connect(ValSp->GetReturnValuePin(), BrSp->GetConditionPin());

        UK2Node_DynamicCast* CastStart = DGRBP::AddCast(EG, ASpacerigStart::StaticClass(), 2440, 1620);
        DGRBP::Connect(GetSpawn->GetReturnValuePin(), CastStart->GetCastSourcePin());

        UK2Node_CallFunction* GetStartTf = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetTransform"), 2680, 1740);
        DGRBP::Connect(CastStart->GetCastResultPin(), GetStartTf->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetTf2 = DGRBP::AddVarSet(EG, TEXT("Start Transform"), 2920, 1620);
        DGRBP::Connect(GetStartTf->GetReturnValuePin(), SetTf2->FindPin(TEXT("Start Transform")));

        DGRBP::Exec(EvBP, Delay05);
        DGRBP::Exec(Delay05, SetTf1, TEXT("Completed"));
        DGRBP::Exec(SetTf1, CastSR);
        DGRBP::Exec(CastSR, CastPC);
        DGRBP::Exec(CastPC, GetSpawn);
        DGRBP::Exec(GetSpawn, BrSp);
        DGRBP::Exec(BrSp, CastStart, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CastStart, SetTf2);
    }

    // 2f. ReceiveStateEnter: WakeInBed = false
    //     + DGR hook (Authority): call GM->EnforcePassedOutReviveBlock(Character) immediately and after Delay(0.05)
    {
        UK2Node_Event* EvEnter = DGRBP::AddEventNode(EG, UCharacterStateComponent::StaticClass(), TEXT("ReceiveStateEnter"), 0, 2020);
        UK2Node_VariableSet* SetWake0 = DGRBP::AddVarSet(EG, TEXT("WakeInBed"), 280, 2020);
        SetWake0->FindPin(TEXT("WakeInBed"))->DefaultValue = TEXT("false");

        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("HasAuthority"), 280, 2140);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 520, 2020);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 740, 2020);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 1020, 2020);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("Character"), 1060, 2160);
        UK2Node_CallFunction* CallEnf1 = DGRBP::AddCall(EG, GMClass, TEXT("EnforcePassedOutReviveBlock"), 1340, 2020);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallEnf1->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), CallEnf1->FindPin(TEXT("TargetChar")));

        UK2Node_CallFunction* DelayTick = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 1660, 2020);
        DelayTick->FindPin(TEXT("Duration"))->DefaultValue = TEXT("0.05");

        UK2Node_CallFunction* IsStillAct = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("GetStateActive"), 1660, 2140);
        UK2Node_IfThenElse* BrStill = DGRBP::AddBranch(EG, 1920, 2020);
        DGRBP::Connect(IsStillAct->GetReturnValuePin(), BrStill->GetConditionPin());

        UK2Node_CallFunction* CallEnf2 = DGRBP::AddCall(EG, GMClass, TEXT("EnforcePassedOutReviveBlock"), 2160, 2020);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallEnf2->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), CallEnf2->FindPin(TEXT("TargetChar")));

        DGRBP::Exec(EvEnter, SetWake0);
        DGRBP::Exec(SetWake0, BrAuth);
        DGRBP::Exec(BrAuth, GetGM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, CallEnf1);
        DGRBP::Exec(CallEnf1, DelayTick);
        DGRBP::Exec(DelayTick, BrStill, TEXT("Completed"));
        DGRBP::Exec(BrStill, CallEnf2, UEdGraphSchema_K2::PN_Then);
    }

    // 2g. ReceiveStateExit: if (IsLocallyControlled() && WakeInBed) -> FadeScreenFromBlack(2.0, 0.0, true, false, false, false)
    {
        UK2Node_Event* EvExit = DGRBP::AddEventNode(EG, UCharacterStateComponent::StaticClass(), TEXT("ReceiveStateExit"), 0, 2380);
        UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("IsLocallyControlled"), 240, 2480);
        UK2Node_VariableGet* GetWake = DGRBP::AddVarGet(EG, TEXT("WakeInBed"), 240, 2540);
        UK2Node_CallFunction* And = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 460, 2500);
        DGRBP::Connect(IsLoc->GetReturnValuePin(), And->FindPin(TEXT("A")));
        DGRBP::Connect(GetWake->FindPin(TEXT("WakeInBed")), And->FindPin(TEXT("B")));

        UK2Node_IfThenElse* Br = DGRBP::AddBranch(EG, 660, 2380);
        DGRBP::Exec(EvExit, Br);
        DGRBP::Connect(And->GetReturnValuePin(), Br->GetConditionPin());

        UK2Node_CallFunction* FadeFrom = DGRBP::AddCall(EG, UFadeScreenSubSystem::StaticClass(), TEXT("FadeScreenFromBlack"), 900, 2380);
        FadeFrom->FindPin(TEXT("FadeTime"))->DefaultValue = TEXT("2.0");
        FadeFrom->FindPin(TEXT("Delay"))->DefaultValue = TEXT("0.0");
        FadeFrom->FindPin(TEXT("ResetExistingFades"))->DefaultValue = TEXT("true");
        FadeFrom->FindPin(TEXT("CapFramerate"))->DefaultValue = TEXT("false");
        FadeFrom->FindPin(TEXT("FadeWorldOnly"))->DefaultValue = TEXT("false");
        FadeFrom->FindPin(TEXT("ToSpaceRig"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Br, FadeFrom, UEdGraphSchema_K2::PN_Then);
    }

    // 2h. ReceiveTeamPassedOut:
    //     Check GM = GetActorOfClass(BP_DGR_GameManager).
    //     If valid && GM->bInDGRGame == true:
    //         if HasAuthority(): GM->HandleDGRTeamPassedOut() (delays MedBay for WipeCountdownTimer or triggers immediate MedBay defeat)
    //     Else (vanilla outside DGR game):
    //         WakeInBed = true; if HasAuthority(): Delay(5.0) -> ExecuteMedBaySequence()
    {
        UK2Node_Event* EvTeam = DGRBP::AddEventNode(EG, UPassedOutStateComponent::StaticClass(), TEXT("ReceiveTeamPassedOut"), 0, 2740);
        UK2Node_CallFunction* GetGM = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 280, 2740);
        GetGM->FindPin(TEXT("ActorClass"))->DefaultObject = GMClass;
        UK2Node_DynamicCast* CastGM = DGRBP::AddCast(EG, GMClass, 560, 2740);
        DGRBP::Connect(GetGM->GetReturnValuePin(), CastGM->GetCastSourcePin());

        UK2Node_VariableGet* GetInGame = DGRBP::AddVarGet(EG, TEXT("bInDGRGame"), 820, 2860, GMClass);
        DGRBP::Connect(CastGM->GetCastResultPin(), GetInGame->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrInGame = DGRBP::AddBranch(EG, 1020, 2740);
        DGRBP::Connect(GetInGame->FindPin(TEXT("bInDGRGame")), BrInGame->GetConditionPin());

        // True (in DGR game): if HasAuthority() -> GM->HandleDGRTeamPassedOut()
        UK2Node_CallFunction* HasAuthDGR = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("HasAuthority"), 1240, 2660);
        UK2Node_IfThenElse* BrAuthDGR = DGRBP::AddBranch(EG, 1480, 2600);
        DGRBP::Connect(HasAuthDGR->GetReturnValuePin(), BrAuthDGR->GetConditionPin());

        UK2Node_CallFunction* CallHandle = DGRBP::AddCall(EG, GMClass, TEXT("HandleDGRTeamPassedOut"), 1740, 2600);
        DGRBP::Connect(CastGM->GetCastResultPin(), CallHandle->FindPin(UEdGraphSchema_K2::PN_Self));

        // False or CastFailed (vanilla): WakeInBed = true -> if HasAuthority() -> Delay(5.0) -> ExecuteMedBaySequence()
        UK2Node_VariableSet* SetWakeVan = DGRBP::AddVarSet(EG, TEXT("WakeInBed"), 1260, 2940);
        SetWakeVan->FindPin(TEXT("WakeInBed"))->DefaultValue = TEXT("true");

        UK2Node_CallFunction* HasAuthVan = DGRBP::AddCall(EG, UCharacterStateComponent::StaticClass(), TEXT("HasAuthority"), 1260, 3060);
        UK2Node_IfThenElse* BrAuthVan = DGRBP::AddBranch(EG, 1520, 2940);
        DGRBP::Connect(HasAuthVan->GetReturnValuePin(), BrAuthVan->GetConditionPin());

        UK2Node_CallFunction* Delay5 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 1760, 2940);
        Delay5->FindPin(TEXT("Duration"))->DefaultValue = TEXT("5.0");

        UK2Node_CallFunction* CallMed = DGRBP::AddSelfCall(EG, TEXT("ExecuteMedBaySequence"), 2040, 2940);

        DGRBP::Exec(EvTeam, GetGM);
        DGRBP::Exec(GetGM, CastGM);
        DGRBP::Exec(CastGM, BrInGame);
        DGRBP::Exec(BrInGame, BrAuthDGR, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(BrAuthDGR, CallHandle, UEdGraphSchema_K2::PN_Then);

        DGRBP::Exec(BrInGame, SetWakeVan, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastGM, SetWakeVan, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(SetWakeVan, BrAuthVan);
        DGRBP::Exec(BrAuthVan, Delay5, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Delay5, CallMed, TEXT("Completed"));
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    // Set vanilla CDO defaults (ReviveShout, EnterStateShout, AttentionShout)
    if (UObject* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr) {
        if (FObjectProperty* P = CastField<FObjectProperty>(UPassedOutStateComponent::StaticClass()->FindPropertyByName(TEXT("ReviveShout")))) {
            P->SetObjectPropertyValue_InContainer(CDO, ReviveShout);
        }
        if (FObjectProperty* P = CastField<FObjectProperty>(UCharacterStateComponent::StaticClass()->FindPropertyByName(TEXT("EnterStateShout")))) {
            P->SetObjectPropertyValue_InContainer(CDO, EnterShout);
        }
        if (FObjectProperty* P = CastField<FObjectProperty>(UCharacterStateComponent::StaticClass()->FindPropertyByName(TEXT("AttentionShout")))) {
            P->SetObjectPropertyValue_InContainer(CDO, AttentionShout);
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRPassedOut
