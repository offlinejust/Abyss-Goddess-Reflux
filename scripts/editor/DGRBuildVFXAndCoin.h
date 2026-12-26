#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRLegacyMathHelpers.h"
#include "DGRBuildSession5Stubs.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "FSDPostProcessingActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"

namespace DGRVFXCoin {

// ---------------------------------------------------------------------------
// 1. BP_DGR_DrinkVFXController
//    Safe visual & audio effects for all 12 DGR drinks (SPEC.md §5.3):
//    - Zero teleport (Wormhole), zero physics impulse (Flintlocke's),
//      zero InstantPassout (Blackout Stout), zero TBF_RandoWeisser swap,
//      zero CurrentAlcohol wipe on Water.
//    - Custom replicated scale 1.25 for Malt Rockbearer (0110) for 10s
//      via RepNotify + Reset Player Scale On Clients.
//    - Local PP_BlackLockVisualEffect via AFSDPostProcessingActor (8s) for 0120.
// ---------------------------------------------------------------------------
inline UBlueprint* BuildDrinkVFXControllerBlueprint(UBlueprint* PCStubBP, FString& OutErr) {
    if (!PCStubBP || !PCStubBP->GeneratedClass) {
        OutErr = TEXT("PCStubBP required for Reset Player Scale On Clients");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_DrinkVFXController"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_DrinkVFXController");
        return nullptr;
    }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    (void)RootNode;

    // Replicated RepNotify state for Malt Rockbearer scale 1.25 (Late Join safe)
    DGRBP::AddVariable(BP, TEXT("ScaledCharacter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()),
                       TEXT(""), true, true);
    DGRBP::AddVariable(BP, TEXT("ReplicatedScaleValue"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.0"), true, true);

    // Local VFX tracking (client-side cleanup)
    DGRBP::AddVariable(BP, TEXT("PrevScaledCharacter"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("ActiveParticleComp"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UParticleSystemComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("ActiveNiagaraComp"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UNiagaraComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("ActiveAudioComp"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UAudioComponent::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("ActiveBlackLockMID"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("bBlackLockPPActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LastAppliedDrinkID"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("LastVFXAssetLoaded"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("LastSFXAssetLoaded"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    auto IntOp = [](UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeIntBinOp(G, Op, A, B, BDef, X, Y);
    };

    // --- Function: SyncReplicatedScale() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncReplicatedScale"), Entry);

        // First: if PrevScaledCharacter is valid and != ScaledCharacter, restore PrevScaledCharacter scale to 1.0
        UK2Node_VariableGet* GetPrev = DGRBP::AddVarGet(G, TEXT("PrevScaledCharacter"), 160, 140);
        UK2Node_VariableGet* GetC = DGRBP::AddVarGet(G, TEXT("ScaledCharacter"), 160, 220);
        UK2Node_CallFunction* ValPrev = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 380, 140);
        DGRBP::Connect(GetPrev->FindPin(TEXT("PrevScaledCharacter")), ValPrev->FindPin(TEXT("Object")));
        UK2Node_CallFunction* NePrev = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ObjectObject"), 380, 220);
        DGRBP::Connect(GetPrev->FindPin(TEXT("PrevScaledCharacter")), NePrev->FindPin(TEXT("A")));
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), NePrev->FindPin(TEXT("B")));
        UEdGraphPin* NeedRestore = IntOp(G, TEXT("BooleanAND"), ValPrev->GetReturnValuePin(), NePrev->GetReturnValuePin(), nullptr, 580, 180);

        UK2Node_IfThenElse* BrPrev = DGRBP::AddBranch(G, 760, 0);
        DGRBP::Exec(Entry, BrPrev);
        DGRBP::Connect(NeedRestore, BrPrev->GetConditionPin());

        UK2Node_CallFunction* RestSc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorScale3D"), 1000, -80);
        DGRBP::Connect(GetPrev->FindPin(TEXT("PrevScaledCharacter")), RestSc->FindPin(UEdGraphSchema_K2::PN_Self));
        RestSc->FindPin(TEXT("NewScale3D"))->DefaultValue = TEXT("1.0,1.0,1.0");
        DGRBP::Exec(BrPrev, RestSc, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetPrev = DGRBP::AddVarSet(G, TEXT("PrevScaledCharacter"), 1320, 0);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), SetPrev->FindPin(TEXT("PrevScaledCharacter")));
        DGRBP::Exec(RestSc, SetPrev);
        DGRBP::Exec(BrPrev, SetPrev, UEdGraphSchema_K2::PN_Else);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1540, 140);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 1740, 0);
        DGRBP::Exec(SetPrev, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        UK2Node_VariableGet* GetS = DGRBP::AddVarGet(G, TEXT("ReplicatedScaleValue"), 1760, 220);
        UK2Node_CallFunction* MkVec = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), 1960, 220);
        DGRBP::Connect(GetS->FindPin(TEXT("ReplicatedScaleValue")), MkVec->FindPin(TEXT("X")));
        DGRBP::Connect(GetS->FindPin(TEXT("ReplicatedScaleValue")), MkVec->FindPin(TEXT("Y")));
        DGRBP::Connect(GetS->FindPin(TEXT("ReplicatedScaleValue")), MkVec->FindPin(TEXT("Z")));

        UK2Node_CallFunction* SetSc = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("SetActorScale3D"), 2180, 0);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), SetSc->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkVec->GetReturnValuePin(), SetSc->FindPin(TEXT("NewScale3D")));
        DGRBP::Exec(BrC, SetSc, UEdGraphSchema_K2::PN_Then);
    }

    for (const TCHAR* RepFn : { TEXT("OnRep_ScaledCharacter"), TEXT("OnRep_ReplicatedScaleValue") }) {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, RepFn, RepEntry, OutErr);
        if (!RepG) return nullptr;
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(RepG, TEXT("SyncReplicatedScale"), 280, 0);
        DGRBP::Exec(RepEntry, CallSync);
    }

    // --- Function: ClearLocalShotVFX() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ClearLocalShotVFX"), Entry);

        // 1) Destroy ActiveParticleComp if valid
        UK2Node_VariableGet* GetP = DGRBP::AddVarGet(G, TEXT("ActiveParticleComp"), 160, 140);
        UK2Node_CallFunction* ValP = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 140);
        DGRBP::Connect(GetP->FindPin(TEXT("ActiveParticleComp")), ValP->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrP = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrP);
        DGRBP::Connect(ValP->GetReturnValuePin(), BrP->GetConditionPin());

        UK2Node_CallFunction* DestP = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), 780, -60);
        DGRBP::Connect(GetP->FindPin(TEXT("ActiveParticleComp")), DestP->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrP, DestP, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* ClrP = DGRBP::AddVarSet(G, TEXT("ActiveParticleComp"), 1040, -60);
        DGRBP::Exec(DestP, ClrP);

        // 2) Destroy ActiveNiagaraComp if valid
        UK2Node_VariableGet* GetN = DGRBP::AddVarGet(G, TEXT("ActiveNiagaraComp"), 1260, 140);
        UK2Node_CallFunction* ValN = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1460, 140);
        DGRBP::Connect(GetN->FindPin(TEXT("ActiveNiagaraComp")), ValN->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrN = DGRBP::AddBranch(G, 1640, 0);
        DGRBP::Exec(BrP, BrN, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrP, BrN);
        DGRBP::Connect(ValN->GetReturnValuePin(), BrN->GetConditionPin());

        UK2Node_CallFunction* DestN = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), 1880, -60);
        DGRBP::Connect(GetN->FindPin(TEXT("ActiveNiagaraComp")), DestN->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrN, DestN, UEdGraphSchema_K2::PN_Then);
        UK2Node_VariableSet* ClrN = DGRBP::AddVarSet(G, TEXT("ActiveNiagaraComp"), 2140, -60);
        DGRBP::Exec(DestN, ClrN);

        // 3) Unapply BlackLock PP if bBlackLockPPActive
        UK2Node_VariableGet* GetBL = DGRBP::AddVarGet(G, TEXT("bBlackLockPPActive"), 2360, 140);
        UK2Node_IfThenElse* BrBL = DGRBP::AddBranch(G, 2560, 0);
        DGRBP::Exec(BrN, BrBL, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrN, BrBL);
        DGRBP::Connect(GetBL->FindPin(TEXT("bBlackLockPPActive")), BrBL->GetConditionPin());

        UK2Node_CallFunction* UnPP = DGRBP::AddCall(G, AFSDPostProcessingActor::StaticClass(), TEXT("UnapplyPostProcessingBlendablesByID"), 2820, -60);
        UnPP->FindPin(TEXT("InID"))->DefaultValue = TEXT("DGR_BlackLock");
        DGRBP::Exec(BrBL, UnPP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* ClrBL = DGRBP::AddVarSet(G, TEXT("bBlackLockPPActive"), 3160, -60);
        ClrBL->FindPin(TEXT("bBlackLockPPActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(UnPP, ClrBL);

        UK2Node_VariableSet* ClrMID = DGRBP::AddVarSet(G, TEXT("ActiveBlackLockMID"), 3440, -60);
        DGRBP::Exec(ClrBL, ClrMID);

        // 4) Stop & destroy ActiveAudioComp (prevents looping BeerEffect_Blackout_heartbeat_Cue / Fuse / BlackLock ambience from leaking forever)
        UK2Node_VariableGet* GetA = DGRBP::AddVarGet(G, TEXT("ActiveAudioComp"), 3660, 140);
        UK2Node_CallFunction* ValA = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3860, 140);
        DGRBP::Connect(GetA->FindPin(TEXT("ActiveAudioComp")), ValA->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrA = DGRBP::AddBranch(G, 4040, 0);
        DGRBP::Exec(BrBL, BrA, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(ClrMID, BrA);
        DGRBP::Connect(ValA->GetReturnValuePin(), BrA->GetConditionPin());

        UK2Node_CallFunction* StopA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Stop"), 4280, -60);
        DGRBP::Connect(GetA->FindPin(TEXT("ActiveAudioComp")), StopA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrA, StopA, UEdGraphSchema_K2::PN_Then);
        UK2Node_CallFunction* DestA = DGRBP::AddCall(G, UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), 4520, -60);
        DGRBP::Connect(GetA->FindPin(TEXT("ActiveAudioComp")), DestA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(StopA, DestA);
        UK2Node_VariableSet* ClrA = DGRBP::AddVarSet(G, TEXT("ActiveAudioComp"), 4780, -60);
        DGRBP::Exec(DestA, ClrA);
    }

    // --- EventGraph: Multicast_PlayDrinkVFX, Multicast_PlayShrinkSFX, ResetMaltRockbearerScale, TriggerDrinkVFX ---
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    UK2Node_CustomEvent* EvMCPlay = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_PlayDrinkVFX"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 0);
    UEdGraphPin* MCTarget = DGRBP::AddCustomEventParam(
        EvMCPlay, TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));
    UEdGraphPin* MCDrink = DGRBP::AddCustomEventParam(
        EvMCPlay, TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int));

    UK2Node_CustomEvent* EvMCShrink = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_PlayShrinkSFX"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 2600);
    UEdGraphPin* ShrinkTarget = DGRBP::AddCustomEventParam(
        EvMCShrink, TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));

    UK2Node_CustomEvent* EvMCClear = DGRBP::AddCustomEvent(
        EG, TEXT("Multicast_ClearShotVFX"), FUNC_Net | FUNC_NetMulticast | FUNC_NetReliable, 0, 3200);
    {
        UK2Node_Self* SelfClr = DGRBP::SpawnNode<UK2Node_Self>(EG, 260, 3320);
        SelfClr->AllocateDefaultPins();
        UK2Node_CallFunction* ClrT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 360, 3200);
        DGRBP::Connect(SelfClr->FindPin(UEdGraphSchema_K2::PN_Self), ClrT->FindPin(TEXT("Object")));
        ClrT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("OnShotVFXExpired");
        UK2Node_CallFunction* CallClr = DGRBP::AddSelfCall(EG, TEXT("ClearLocalShotVFX"), 660, 3200);
        DGRBP::Exec(EvMCClear, ClrT);
        DGRBP::Exec(ClrT, CallClr);
    }

    UK2Node_CustomEvent* EvResetScale = DGRBP::AddCustomEvent(EG, TEXT("ResetMaltRockbearerScale"), 0, 0, 3100);
    UK2Node_CustomEvent* EvClearTimer = DGRBP::AddCustomEvent(EG, TEXT("OnShotVFXExpired"), 0, 0, 3600);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // OnShotVFXExpired -> ClearLocalShotVFX
    {
        UK2Node_CallFunction* CallClr = DGRBP::AddSelfCall(EG, TEXT("ClearLocalShotVFX"), 320, 3600);
        DGRBP::Exec(EvClearTimer, CallClr);
    }

    // Multicast_PlayShrinkSFX: load BeerEffectShrink_Cue & PlaySoundAtLocation
    {
        UK2Node_CallFunction* ValT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 260, 2720);
        DGRBP::Connect(ShrinkTarget, ValT->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrT = DGRBP::AddBranch(EG, 440, 2600);
        DGRBP::Exec(EvMCShrink, BrT);
        DGRBP::Connect(ValT->GetReturnValuePin(), BrT->GetConditionPin());

        UK2Node_CallFunction* MakeS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 640, 2720);
        MakeS->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectShrink_Cue.BeerEffectShrink_Cue");
        UK2Node_CallFunction* ToRef = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 860, 2720);
        DGRBP::Connect(MakeS->GetReturnValuePin(), ToRef->FindPin(TEXT("SoftObjectPath")));
        UK2Node_CallFunction* LoadS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 1080, 2600);
        DGRBP::Connect(ToRef->GetReturnValuePin(), LoadS->FindPin(TEXT("Asset")));
        DGRBP::Exec(BrT, LoadS, UEdGraphSchema_K2::PN_Then);

        UK2Node_DynamicCast* CastS = DGRBP::AddCast(EG, USoundBase::StaticClass(), 1340, 2600);
        DGRBP::Connect(LoadS->GetReturnValuePin(), CastS->GetCastSourcePin());
        DGRBP::Exec(LoadS, CastS);

        UK2Node_CallFunction* GetLoc = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetActorLocation"), 1340, 2760);
        DGRBP::Connect(ShrinkTarget, GetLoc->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* PlayS = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"), 1620, 2600);
        DGRBP::Connect(CastS->GetCastResultPin(), PlayS->FindPin(TEXT("Sound")));
        DGRBP::Connect(GetLoc->GetReturnValuePin(), PlayS->FindPin(TEXT("Location")));
        DGRBP::Exec(CastS, PlayS);
    }

    // ResetMaltRockbearerScale (Authority): clear timer, reset actor scale to 1.0, Reset Player Scale On Clients, shrink SFX
    {
        UK2Node_CallFunction* ClrT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), 300, 3100);
        ClrT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("ResetMaltRockbearerScale");
        DGRBP::Exec(EvResetScale, ClrT);

        UK2Node_VariableGet* GetC = DGRBP::AddVarGet(EG, TEXT("ScaledCharacter"), 520, 3220);
        UK2Node_CallFunction* ValC = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 720, 3220);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(EG, 900, 3100);
        DGRBP::Exec(ClrT, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        // Set ReplicatedScaleValue = 1.0, SyncReplicatedScale, Reset Player Scale On Clients, Multicast_PlayShrinkSFX, ScaledCharacter = nullptr
        UK2Node_VariableSet* Set1 = DGRBP::AddVarSet(EG, TEXT("ReplicatedScaleValue"), 1140, 3040);
        Set1->FindPin(TEXT("ReplicatedScaleValue"))->DefaultValue = TEXT("1.0");
        DGRBP::Exec(BrC, Set1, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncReplicatedScale"), 1420, 3040);
        DGRBP::Exec(Set1, CallSync);

        UK2Node_CallFunction* GetCtrl = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("GetController"), 1420, 3220);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), GetCtrl->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_DynamicCast* CastPC = DGRBP::AddCast(EG, PCStubBP->GeneratedClass, 1700, 3040);
        DGRBP::Connect(GetCtrl->GetReturnValuePin(), CastPC->GetCastSourcePin());
        DGRBP::Exec(CallSync, CastPC);

        UK2Node_CallFunction* ResetClients = DGRBP::AddCall(EG, PCStubBP->GeneratedClass, TEXT("Reset Player Scale On Clients"), 2020, 2980);
        DGRBP::Connect(CastPC->GetCastResultPin(), ResetClients->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(CastPC, ResetClients);

        UK2Node_CallFunction* CallShrink = DGRBP::AddSelfCall(EG, TEXT("Multicast_PlayShrinkSFX"), 2380, 3040);
        DGRBP::Connect(GetC->FindPin(TEXT("ScaledCharacter")), CallShrink->FindPin(TEXT("TargetChar")));
        DGRBP::Exec(ResetClients, CallShrink);
        DGRBP::Exec(CastPC, CallShrink, UEdGraphSchema_K2::PN_CastFailed);

        UK2Node_VariableSet* ClrC = DGRBP::AddVarSet(EG, TEXT("ScaledCharacter"), 2680, 3040);
        DGRBP::Exec(CallShrink, ClrC);
    }

    // Body of Multicast_PlayDrinkVFX(TargetChar, DrinkID)
    {
        UK2Node_CallFunction* ValT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 260, 140);
        DGRBP::Connect(MCTarget, ValT->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrT = DGRBP::AddBranch(EG, 440, 0);
        DGRBP::Exec(EvMCPlay, BrT);
        DGRBP::Connect(ValT->GetReturnValuePin(), BrT->GetConditionPin());

        UK2Node_VariableSet* SetLastID = DGRBP::AddVarSet(EG, TEXT("LastAppliedDrinkID"), 680, 0);
        DGRBP::Connect(MCDrink, SetLastID->FindPin(TEXT("LastAppliedDrinkID")));
        DGRBP::Exec(BrT, SetLastID, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetVfxF = DGRBP::AddVarSet(EG, TEXT("LastVFXAssetLoaded"), 940, 0);
        SetVfxF->FindPin(TEXT("LastVFXAssetLoaded"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetLastID, SetVfxF);

        UK2Node_VariableSet* SetSfxF = DGRBP::AddVarSet(EG, TEXT("LastSFXAssetLoaded"), 1200, 0);
        SetSfxF->FindPin(TEXT("LastSFXAssetLoaded"))->DefaultValue = TEXT("false");
        DGRBP::Exec(SetVfxF, SetSfxF);

        // Clear any prior shot VFX cleanly before applying new one
        UK2Node_CallFunction* CallClrPre = DGRBP::AddSelfCall(EG, TEXT("ClearLocalShotVFX"), 1480, 0);
        DGRBP::Exec(SetSfxF, CallClrPre);

        // Helper: select string by DrinkID for Cascade Particle path, SFX path, Duration
        auto SelByID = [&](const TArray<TPair<int32, FString>>& Map, const FString& Def, int32 BX, int32 BY) -> UEdGraphPin* {
            UEdGraphPin* Cur = nullptr;
            for (int32 i = Map.Num() - 1; i >= 0; --i) {
                UEdGraphPin* Eq = IntOp(EG, TEXT("EqualEqual_IntInt"), MCDrink, nullptr, *FString::FromInt(Map[i].Key), BX, BY + i * 60);
                UK2Node_CallFunction* S = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), BX + 180 + (Map.Num() - 1 - i) * 160, BY + i * 60);
                DGRBP::Connect(Eq, S->FindPin(TEXT("bPickA")));
                S->FindPin(TEXT("A"))->DefaultValue = Map[i].Value;
                if (Cur) DGRBP::Connect(Cur, S->FindPin(TEXT("B")));
                else S->FindPin(TEXT("B"))->DefaultValue = Def;
                Cur = S->GetReturnValuePin();
            }
            return Cur;
        };

        // Cascade UParticleSystem paths (drinks 40, 50, 60, 70, 80, 90)
        TArray<TPair<int32, FString>> CascadeMap;
        CascadeMap.Emplace(40, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BlackoutAroundDwarf.P_BlackoutAroundDwarf"));
        CascadeMap.Emplace(50, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_WormHoleTeleport.P_BeerEffect_WormHoleTeleport"));
        CascadeMap.Emplace(60, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_DiscoLightOn.P_BeerEffect_DiscoLightOn"));
        CascadeMap.Emplace(70, TEXT("/Game/GameElements/Bar/DrinkEffects/P_MacteraDrunkInsectSwarm.P_MacteraDrunkInsectSwarm"));
        CascadeMap.Emplace(80, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_Flintlocks_Trail.P_BeerEffect_Flintlocks_Trail"));
        CascadeMap.Emplace(90, TEXT("/Game/GameElements/Bar/DrinkEffects/P_BeerEffect_BurningLove_AfterburnTrail.P_BeerEffect_BurningLove_AfterburnTrail"));
        UEdGraphPin* CascadePath = SelByID(CascadeMap, TEXT(""), 400, 420);

        // SFX USoundCue paths (drinks 40..120)
        TArray<TPair<int32, FString>> SfxMap;
        SfxMap.Emplace( 40, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Blackout_heartbeat_Cue.BeerEffect_Blackout_heartbeat_Cue"));
        SfxMap.Emplace( 50, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_Generic_Cue.BeerEffectPuff_Generic_Cue"));
        SfxMap.Emplace( 60, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_DiscoEffect_ON_Cue.BeerEffectPuff_DiscoEffect_ON_Cue"));
        SfxMap.Emplace( 70, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Stomach_BuildUp_Cue.BeerEffect_Stomach_BuildUp_Cue"));
        SfxMap.Emplace( 80, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_Flintlockes_Fuse_Cue.BeerEffect_Flintlockes_Fuse_Cue"));
        SfxMap.Emplace( 90, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_BurningLove_Ignite_Cue.BeerEffect_BurningLove_Ignite_Cue"));
        SfxMap.Emplace(100, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectPuff_Generic_Cue.BeerEffectPuff_Generic_Cue"));
        SfxMap.Emplace(110, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffectGrow_Cue.BeerEffectGrow_Cue"));
        SfxMap.Emplace(120, TEXT("/Game/Audio/SFX/BeerEffects/BeerEffect_BlackLockLager_Ambience_Cue.BeerEffect_BlackLockLager_Ambience_Cue"));
        UEdGraphPin* SfxPath = SelByID(SfxMap, TEXT(""), 400, 900);

        // Sequence: [0] Cascade VFX, [1] Niagara VFX (100), [2] BlackLock PP (120), [3] SFX, [4] Timer
        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(EG, 5, 1800, 0);
        DGRBP::Exec(CallClrPre, Seq);

        // [0] Cascade UParticleSystem
        {
            UK2Node_CallFunction* LenC = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Len"), 2040, 260);
            DGRBP::Connect(CascadePath, LenC->FindPin(TEXT("S")));
            UK2Node_IfThenElse* BrC = DGRBP::AddBranch(EG, 2240, 120);
            DGRBP::Exec(Seq, BrC, TEXT("then_0"));
            DGRBP::Connect(IntOp(EG, TEXT("Greater_IntInt"), LenC->GetReturnValuePin(), nullptr, TEXT("0"), 2160, 320), BrC->GetConditionPin());

            UK2Node_CallFunction* MkS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2440, 260);
            DGRBP::Connect(CascadePath, MkS->FindPin(TEXT("PathString")));
            UK2Node_CallFunction* ToR = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2660, 260);
            DGRBP::Connect(MkS->GetReturnValuePin(), ToR->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* Ld = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 2880, 120);
            DGRBP::Connect(ToR->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
            DGRBP::Exec(BrC, Ld, UEdGraphSchema_K2::PN_Then);

            UK2Node_DynamicCast* CastPS = DGRBP::AddCast(EG, UParticleSystem::StaticClass(), 3140, 120);
            DGRBP::Connect(Ld->GetReturnValuePin(), CastPS->GetCastSourcePin());
            DGRBP::Exec(Ld, CastPS);

            UK2Node_CallFunction* GetRoot = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetRootComponent"), 3140, 280);
            DGRBP::Connect(MCTarget, GetRoot->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SpawnPS = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), 3440, 120);
            DGRBP::Connect(CastPS->GetCastResultPin(), SpawnPS->FindPin(TEXT("EmitterTemplate")));
            DGRBP::Connect(GetRoot->GetReturnValuePin(), SpawnPS->FindPin(TEXT("AttachToComponent")));
            SpawnPS->FindPin(TEXT("bAutoDestroy"))->DefaultValue = TEXT("true");
            DGRBP::Exec(CastPS, SpawnPS);

            UK2Node_VariableSet* SetP = DGRBP::AddVarSet(EG, TEXT("ActiveParticleComp"), 3760, 120);
            DGRBP::Connect(SpawnPS->GetReturnValuePin(), SetP->FindPin(TEXT("ActiveParticleComp")));
            DGRBP::Exec(SpawnPS, SetP);

            UK2Node_VariableSet* SetOk = DGRBP::AddVarSet(EG, TEXT("LastVFXAssetLoaded"), 4040, 120);
            SetOk->FindPin(TEXT("LastVFXAssetLoaded"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetP, SetOk);
        }

        // [1] Niagara NS_RandoWeisser_Smoke_Burst for DrinkID == 100 (NO TBF_RandoWeisser!)
        {
            UK2Node_IfThenElse* Br100 = DGRBP::AddBranch(EG, 2240, 560);
            DGRBP::Exec(Seq, Br100, TEXT("then_1"));
            DGRBP::Connect(IntOp(EG, TEXT("EqualEqual_IntInt"), MCDrink, nullptr, TEXT("100"), 2040, 640), Br100->GetConditionPin());

            UK2Node_CallFunction* MkS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2440, 680);
            MkS->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/GameElements/Bar/DrinkEffects/NS_RandoWeisser_Smoke_Burst.NS_RandoWeisser_Smoke_Burst");
            UK2Node_CallFunction* ToR = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2660, 680);
            DGRBP::Connect(MkS->GetReturnValuePin(), ToR->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* Ld = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 2880, 560);
            DGRBP::Connect(ToR->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
            DGRBP::Exec(Br100, Ld, UEdGraphSchema_K2::PN_Then);

            UK2Node_DynamicCast* CastNS = DGRBP::AddCast(EG, UNiagaraSystem::StaticClass(), 3140, 560);
            DGRBP::Connect(Ld->GetReturnValuePin(), CastNS->GetCastSourcePin());
            DGRBP::Exec(Ld, CastNS);

            UK2Node_CallFunction* GetRoot = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetRootComponent"), 3140, 720);
            DGRBP::Connect(MCTarget, GetRoot->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SpawnNS = DGRBP::AddCall(EG, UNiagaraFunctionLibrary::StaticClass(), TEXT("SpawnSystemAttached"), 3440, 560);
            DGRBP::Connect(CastNS->GetCastResultPin(), SpawnNS->FindPin(TEXT("SystemTemplate")));
            DGRBP::Connect(GetRoot->GetReturnValuePin(), SpawnNS->FindPin(TEXT("AttachToComponent")));
            SpawnNS->FindPin(TEXT("bAutoDestroy"))->DefaultValue = TEXT("true");
            DGRBP::Exec(CastNS, SpawnNS);

            UK2Node_VariableSet* SetN = DGRBP::AddVarSet(EG, TEXT("ActiveNiagaraComp"), 3760, 560);
            DGRBP::Connect(SpawnNS->GetReturnValuePin(), SetN->FindPin(TEXT("ActiveNiagaraComp")));
            DGRBP::Exec(SpawnNS, SetN);

            UK2Node_VariableSet* SetOk = DGRBP::AddVarSet(EG, TEXT("LastVFXAssetLoaded"), 4040, 560);
            SetOk->FindPin(TEXT("LastVFXAssetLoaded"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetN, SetOk);
        }

        // [2] BlackLock Lager PP_BlackLockVisualEffect for DrinkID == 120 (local owning client only)
        {
            UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("IsLocallyControlled"), 2000, 1080);
            DGRBP::Connect(MCTarget, IsLoc->FindPin(UEdGraphSchema_K2::PN_Self));
            UEdGraphPin* Cond120 = IntOp(EG, TEXT("BooleanAND"),
                IntOp(EG, TEXT("EqualEqual_IntInt"), MCDrink, nullptr, TEXT("120"), 2000, 1000),
                IsLoc->GetReturnValuePin(), nullptr, 2220, 1040);
            UK2Node_IfThenElse* Br120 = DGRBP::AddBranch(EG, 2400, 960);
            DGRBP::Exec(Seq, Br120, TEXT("then_2"));
            DGRBP::Connect(Cond120, Br120->GetConditionPin());

            UK2Node_CallFunction* MkS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2600, 1080);
            MkS->FindPin(TEXT("PathString"))->DefaultValue = TEXT("/Game/GameElements/Bar/DrinkEffects/PP_BlackLockVisualEffect.PP_BlackLockVisualEffect");
            UK2Node_CallFunction* ToR = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2820, 1080);
            DGRBP::Connect(MkS->GetReturnValuePin(), ToR->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* Ld = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 3040, 960);
            DGRBP::Connect(ToR->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
            DGRBP::Exec(Br120, Ld, UEdGraphSchema_K2::PN_Then);

            UK2Node_DynamicCast* CastMat = DGRBP::AddCast(EG, UMaterialInterface::StaticClass(), 3300, 960);
            DGRBP::Connect(Ld->GetReturnValuePin(), CastMat->GetCastSourcePin());
            DGRBP::Exec(Ld, CastMat);

            UK2Node_CallFunction* ApplyPP = DGRBP::AddCall(EG, AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), 3600, 960);
            ApplyPP->FindPin(TEXT("Type"))->DefaultValue = TEXT("GameWorld");
            DGRBP::Connect(CastMat->GetCastResultPin(), ApplyPP->FindPin(TEXT("Material")));
            ApplyPP->FindPin(TEXT("InWeight"))->DefaultValue = TEXT("1.0");
            ApplyPP->FindPin(TEXT("InID"))->DefaultValue = TEXT("DGR_BlackLock");
            DGRBP::Exec(CastMat, ApplyPP);

            UK2Node_VariableSet* SetMID = DGRBP::AddVarSet(EG, TEXT("ActiveBlackLockMID"), 3940, 960);
            DGRBP::Connect(ApplyPP->GetReturnValuePin(), SetMID->FindPin(TEXT("ActiveBlackLockMID")));
            DGRBP::Exec(ApplyPP, SetMID);

            UK2Node_CallFunction* ValMID = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4160, 1100);
            DGRBP::Connect(SetMID->FindPin(TEXT("Output_Get")), ValMID->FindPin(TEXT("Object")));
            UK2Node_IfThenElse* BrMID = DGRBP::AddBranch(EG, 4340, 960);
            DGRBP::Exec(SetMID, BrMID);
            DGRBP::Connect(ValMID->GetReturnValuePin(), BrMID->GetConditionPin());

            UK2Node_CallFunction* SetPow = DGRBP::AddCall(EG, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 4600, 900);
            DGRBP::Connect(SetMID->FindPin(TEXT("Output_Get")), SetPow->FindPin(UEdGraphSchema_K2::PN_Self));
            SetPow->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Power");
            SetPow->FindPin(TEXT("Value"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(BrMID, SetPow, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableSet* SetBL = DGRBP::AddVarSet(EG, TEXT("bBlackLockPPActive"), 4940, 960);
            SetBL->FindPin(TEXT("bBlackLockPPActive"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetPow, SetBL);
            DGRBP::Exec(BrMID, SetBL, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableSet* SetOk = DGRBP::AddVarSet(EG, TEXT("LastVFXAssetLoaded"), 5220, 960);
            SetOk->FindPin(TEXT("LastVFXAssetLoaded"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetBL, SetOk);
        }

        // [3] SFX playback for drinks 40..120
        {
            UK2Node_CallFunction* LenS = DGRBP::AddCall(EG, UKismetStringLibrary::StaticClass(), TEXT("Len"), 2040, 1480);
            DGRBP::Connect(SfxPath, LenS->FindPin(TEXT("S")));
            UK2Node_IfThenElse* BrS = DGRBP::AddBranch(EG, 2240, 1360);
            DGRBP::Exec(Seq, BrS, TEXT("then_3"));
            DGRBP::Connect(IntOp(EG, TEXT("Greater_IntInt"), LenS->GetReturnValuePin(), nullptr, TEXT("0"), 2160, 1540), BrS->GetConditionPin());

            UK2Node_CallFunction* MkS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2440, 1480);
            DGRBP::Connect(SfxPath, MkS->FindPin(TEXT("PathString")));
            UK2Node_CallFunction* ToR = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2660, 1480);
            DGRBP::Connect(MkS->GetReturnValuePin(), ToR->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* Ld = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 2880, 1360);
            DGRBP::Connect(ToR->GetReturnValuePin(), Ld->FindPin(TEXT("Asset")));
            DGRBP::Exec(BrS, Ld, UEdGraphSchema_K2::PN_Then);

            UK2Node_DynamicCast* CastSnd = DGRBP::AddCast(EG, USoundBase::StaticClass(), 3140, 1360);
            DGRBP::Connect(Ld->GetReturnValuePin(), CastSnd->GetCastSourcePin());
            DGRBP::Exec(Ld, CastSnd);

            UK2Node_CallFunction* GetRoot = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("K2_GetRootComponent"), 3140, 1520);
            DGRBP::Connect(MCTarget, GetRoot->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* SpawnS = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("SpawnSoundAttached"), 3440, 1360);
            DGRBP::Connect(CastSnd->GetCastResultPin(), SpawnS->FindPin(TEXT("Sound")));
            DGRBP::Connect(GetRoot->GetReturnValuePin(), SpawnS->FindPin(TEXT("AttachToComponent")));
            if (UEdGraphPin* PStop = SpawnS->FindPin(TEXT("bStopWhenAttachedToDestroyed"))) PStop->DefaultValue = TEXT("true");
            if (UEdGraphPin* PAuto = SpawnS->FindPin(TEXT("bAutoDestroy"))) PAuto->DefaultValue = TEXT("true");
            DGRBP::Exec(CastSnd, SpawnS);

            UK2Node_VariableSet* SetActA = DGRBP::AddVarSet(EG, TEXT("ActiveAudioComp"), 3740, 1360);
            DGRBP::Connect(SpawnS->GetReturnValuePin(), SetActA->FindPin(TEXT("ActiveAudioComp")));
            DGRBP::Exec(SpawnS, SetActA);

            UK2Node_VariableSet* SetOk = DGRBP::AddVarSet(EG, TEXT("LastSFXAssetLoaded"), 4000, 1360);
            SetOk->FindPin(TEXT("LastSFXAssetLoaded"))->DefaultValue = TEXT("true");
            DGRBP::Exec(SetActA, SetOk);
        }

        // [4] Auto-cleanup timer (8s for most, 10s for Burning Love 90)
        {
            UEdGraphPin* Dur = DGRBattleMath::MakeSelectFloat(EG,
                IntOp(EG, TEXT("EqualEqual_IntInt"), MCDrink, nullptr, TEXT("90"), 2040, 1860),
                nullptr, TEXT("10.0"), nullptr, TEXT("8.0"), 2240, 1860);
            UK2Node_CallFunction* SetT = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2480, 1760);
            SetT->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("OnShotVFXExpired");
            DGRBP::Connect(Dur, SetT->FindPin(TEXT("Time")));
            SetT->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
            DGRBP::Exec(Seq, SetT, TEXT("then_4"));
        }
    }

    // --- Function: TriggerDrinkVFX(TargetChar: APlayerCharacter*, DrinkID: int) (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("TriggerDrinkVFX"), Entry);
        UEdGraphPin* InChar = Entry->CreateUserDefinedPin(
            TEXT("TargetChar"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()), EGPD_Output);
        UEdGraphPin* InDID = Entry->CreateUserDefinedPin(
            TEXT("DrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* ValC = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 200, 140);
        DGRBP::Connect(InChar, ValC->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrC = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrC);
        DGRBP::Connect(ValC->GetReturnValuePin(), BrC->GetConditionPin());

        // If DrinkID == 110 (Malt Rockbearer): set ScaledCharacter, ReplicatedScaleValue=1.25, SyncReplicatedScale, 10s timer
        UK2Node_IfThenElse* Br110 = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(BrC, Br110, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IntOp(G, TEXT("EqualEqual_IntInt"), InDID, nullptr, TEXT("110"), 440, 200), Br110->GetConditionPin());

        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("ScaledCharacter"), 860, -100);
        DGRBP::Connect(InChar, SetSC->FindPin(TEXT("ScaledCharacter")));
        DGRBP::Exec(Br110, SetSC, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* SetSV = DGRBP::AddVarSet(G, TEXT("ReplicatedScaleValue"), 1120, -100);
        SetSV->FindPin(TEXT("ReplicatedScaleValue"))->DefaultValue = TEXT("1.25");
        DGRBP::Exec(SetSC, SetSV);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncReplicatedScale"), 1400, -100);
        DGRBP::Exec(SetSV, CallSync);

        UK2Node_CallFunction* SetTimer10 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1680, -100);
        SetTimer10->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("ResetMaltRockbearerScale");
        SetTimer10->FindPin(TEXT("Time"))->DefaultValue = TEXT("10.0");
        SetTimer10->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallSync, SetTimer10);

        // Merge -> Multicast_PlayDrinkVFX(TargetChar, DrinkID)
        UK2Node_CallFunction* CallMC = DGRBP::AddSelfCall(G, TEXT("Multicast_PlayDrinkVFX"), 2020, 0);
        DGRBP::Connect(InChar, CallMC->FindPin(TEXT("TargetChar")));
        DGRBP::Connect(InDID, CallMC->FindPin(TEXT("DrinkID")));
        DGRBP::Exec(SetTimer10, CallMC);
        DGRBP::Exec(Br110, CallMC, UEdGraphSchema_K2::PN_Else);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    return BP;
}

// ---------------------------------------------------------------------------
// 2. BP_DGR_CoinFlipActor
//    Replicated 3D coin ("Heaven & Hell" card 0008, SPEC.md §5.2):
//    - 18-frame cycle [0..17]: [0..5] & [15..17] = Heaven (Water 0030, -3),
//      [6..14] = Hell (Hellspiritus 0040, +9).
//    - RotateSpeedPercent by rank R1..R4: 100% (60fps), 50% (40fps), 25% (24fps), 10% (12fps).
//    - RepNotify sync for Late Join & client-authoritative stop phase validation.
// ---------------------------------------------------------------------------
inline UBlueprint* BuildCoinFlipActorBlueprint(FString& OutErr) {
    UStaticMesh* CoinMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"), OutErr);
    if (!CoinMesh) {
        OutErr = TEXT("Failed to load SM_DGR_Coin");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_CoinFlipActor"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_CoinFlipActor");
        return nullptr;
    }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* MeshNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("CoinMesh"), RootNode);
    if (UStaticMeshComponent* MC = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        MC->SetStaticMesh(CoinMesh);
        MC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MC->SetGenerateOverlapEvents(false);
        MC->SetSimulatePhysics(false);
        MC->SetVisibility(false, true);
    }

    DGRBP::AddVariable(BP, TEXT("bCoinActive"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("CoinStartTime"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"), true, true);
    DGRBP::AddVariable(BP, TEXT("RotateSpeedPercent"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("100.0"), true, true);
    DGRBP::AddVariable(BP, TEXT("FinalStopPhase"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("-1"), true, true);

    auto IntOp = [](UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeIntBinOp(G, Op, A, B, BDef, X, Y);
    };
    auto FloatOp = [](UEdGraph* G, const TCHAR* Op, UEdGraphPin* A, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeFloatBinOp(G, Op, A, B, BDef, X, Y);
    };
    auto SelInt = [](UEdGraph* G, UEdGraphPin* C, UEdGraphPin* A, const TCHAR* ADef, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeSelectInt(G, C, A, ADef, B, BDef, X, Y);
    };
    auto SelFloat = [](UEdGraph* G, UEdGraphPin* C, UEdGraphPin* A, const TCHAR* ADef, UEdGraphPin* B, const TCHAR* BDef, int32 X, int32 Y) {
        return DGRBattleMath::MakeSelectFloat(G, C, A, ADef, B, BDef, X, Y);
    };

    // --- Function: ResolveCoinPhase(Phase: int) -> (bIsHeaven: bool, ResultDrinkID: int) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResolveCoinPhase"), Entry);
        UEdGraphPin* InP = Entry->CreateUserDefinedPin(TEXT("Phase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* Clamped = DGRBattleMath::MakeClampInt(G, InP, nullptr, TEXT("0"), nullptr, TEXT("17"), 220, 120);
        UEdGraphPin* Le5 = IntOp(G, TEXT("LessEqual_IntInt"), Clamped, nullptr, TEXT("5"), 420, 80);
        UEdGraphPin* Ge15 = IntOp(G, TEXT("GreaterEqual_IntInt"), Clamped, nullptr, TEXT("15"), 420, 160);
        UEdGraphPin* IsHeav = IntOp(G, TEXT("BooleanOR"), Le5, Ge15, nullptr, 620, 120);
        UEdGraphPin* DID = SelInt(G, IsHeav, nullptr, TEXT("30"), nullptr, TEXT("40"), 820, 160);

        UK2Node_FunctionResult* Res = DGRBattleMath::AddFuncResult(G, 1040, 0);
        UEdGraphPin* OH = Res->CreateUserDefinedPin(TEXT("bIsHeaven"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OD = Res->CreateUserDefinedPin(TEXT("ResultDrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(IsHeav, OH);
        DGRBP::Connect(DID, OD);
        DGRBP::Exec(Entry, Res);
    }

    // --- Function: GetRotateSpeedForRank(SkillRank: int) -> (SpeedPercent: float, FramesPerSec: float) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetRotateSpeedForRank"), Entry);
        UEdGraphPin* InR = Entry->CreateUserDefinedPin(TEXT("SkillRank"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UEdGraphPin* Ge4 = IntOp(G, TEXT("GreaterEqual_IntInt"), InR, nullptr, TEXT("4"), 220, 80);
        UEdGraphPin* Eq3 = IntOp(G, TEXT("EqualEqual_IntInt"), InR, nullptr, TEXT("3"), 220, 160);
        UEdGraphPin* Eq2 = IntOp(G, TEXT("EqualEqual_IntInt"), InR, nullptr, TEXT("2"), 220, 240);

        UEdGraphPin* Sp2 = SelFloat(G, Eq2, nullptr, TEXT("50.0"), nullptr, TEXT("100.0"), 440, 200);
        UEdGraphPin* Sp3 = SelFloat(G, Eq3, nullptr, TEXT("25.0"), Sp2, nullptr, 620, 140);
        UEdGraphPin* Sp4 = SelFloat(G, Ge4, nullptr, TEXT("10.0"), Sp3, nullptr, 800, 80);

        UEdGraphPin* Fps2 = SelFloat(G, Eq2, nullptr, TEXT("40.0"), nullptr, TEXT("60.0"), 440, 360);
        UEdGraphPin* Fps3 = SelFloat(G, Eq3, nullptr, TEXT("24.0"), Fps2, nullptr, 620, 300);
        UEdGraphPin* Fps4 = SelFloat(G, Ge4, nullptr, TEXT("12.0"), Fps3, nullptr, 800, 240);

        UK2Node_FunctionResult* Res = DGRBattleMath::AddFuncResult(G, 1020, 0);
        UEdGraphPin* OSp = Res->CreateUserDefinedPin(TEXT("SpeedPercent"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        UEdGraphPin* OFps = Res->CreateUserDefinedPin(TEXT("FramesPerSec"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(Sp4, OSp);
        DGRBP::Connect(Fps4, OFps);
        DGRBP::Exec(Entry, Res);
    }

    // --- Function: GetSyncedServerTime() -> ServerTime: float (AGameStateBase::GetServerWorldTimeSeconds with GetTimeSeconds fallback) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetSyncedServerTime"), Entry);
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Time"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

        UK2Node_CallFunction* GetGS = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetGameState"), 180, 140);
        UK2Node_CallFunction* ValGS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetGS->GetReturnValuePin(), ValGS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrGS = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(Entry, BrGS);
        DGRBP::Connect(ValGS->GetReturnValuePin(), BrGS->GetConditionPin());

        UK2Node_CallFunction* GetST = DGRBP::AddCall(G, AGameStateBase::StaticClass(), TEXT("GetServerWorldTimeSeconds"), 840, 80);
        DGRBP::Connect(GetGS->GetReturnValuePin(), GetST->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableSet* SetST = DGRBP::AddLocalVarSet(G, G, TEXT("L_Time"), 1140, -60);
        DGRBP::Connect(GetST->GetReturnValuePin(), SetST->FindPin(TEXT("L_Time")));
        DGRBP::Exec(BrGS, SetST, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* GetWT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 840, 260);
        UK2Node_VariableSet* SetWT = DGRBP::AddLocalVarSet(G, G, TEXT("L_Time"), 1140, 140);
        DGRBP::Connect(GetWT->GetReturnValuePin(), SetWT->FindPin(TEXT("L_Time")));
        DGRBP::Exec(BrGS, SetWT, UEdGraphSchema_K2::PN_Else);

        UK2Node_FunctionResult* Res = DGRBattleMath::AddFuncResult(G, 1460, 0);
        UEdGraphPin* OT = Res->CreateUserDefinedPin(TEXT("ServerTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Time"), 1260, 280)->FindPin(TEXT("L_Time")), OT);
        DGRBP::Exec(SetST, Res);
        DGRBP::Exec(SetWT, Res);
    }

    // --- Function: GetCurrentPhase() -> Phase: int (0..17) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetCurrentPhase"), Entry);

        UK2Node_CallFunction* Now = DGRBP::AddSelfCall(G, TEXT("GetSyncedServerTime"), 220, 0);
        DGRBP::Exec(Entry, Now);

        UK2Node_VariableGet* GetFin = DGRBP::AddVarGet(G, TEXT("FinalStopPhase"), 220, 140);
        UK2Node_VariableGet* GetStart = DGRBP::AddVarGet(G, TEXT("CoinStartTime"), 220, 220);
        UK2Node_VariableGet* GetSpd = DGRBP::AddVarGet(G, TEXT("RotateSpeedPercent"), 220, 300);

        UEdGraphPin* Elapsed = FloatOp(G, TEXT("FMax"),
            FloatOp(G, TEXT("Subtract_FloatFloat"), Now->FindPin(TEXT("ServerTime")), GetStart->FindPin(TEXT("CoinStartTime")), nullptr, 480, 220),
            nullptr, TEXT("0.0"), 660, 220);

        // Map RotateSpeedPercent -> FPS (<=10 -> 12, <=25 -> 24, <=50 -> 40, else 60)
        UEdGraphPin* Fps50 = SelFloat(G, FloatOp(G, TEXT("LessEqual_FloatFloat"), GetSpd->FindPin(TEXT("RotateSpeedPercent")), nullptr, TEXT("50.0"), 480, 380), nullptr, TEXT("40.0"), nullptr, TEXT("60.0"), 680, 380);
        UEdGraphPin* Fps25 = SelFloat(G, FloatOp(G, TEXT("LessEqual_FloatFloat"), GetSpd->FindPin(TEXT("RotateSpeedPercent")), nullptr, TEXT("25.0"), 480, 460), nullptr, TEXT("24.0"), Fps50, nullptr, 860, 420);
        UEdGraphPin* Fps = SelFloat(G, FloatOp(G, TEXT("LessEqual_FloatFloat"), GetSpd->FindPin(TEXT("RotateSpeedPercent")), nullptr, TEXT("10.0"), 480, 540), nullptr, TEXT("12.0"), Fps25, nullptr, 1040, 460);

        UEdGraphPin* FramesF = FloatOp(G, TEXT("Multiply_FloatFloat"), Elapsed, Fps, nullptr, 1220, 320);
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 1400, 320);
        DGRBP::Connect(FramesF, Flr->FindPin(TEXT("A")));
        UEdGraphPin* DynPhase = IntOp(G, TEXT("Percent_IntInt"), Flr->GetReturnValuePin(), nullptr, TEXT("18"), 1580, 320);

        UEdGraphPin* HasFin = IntOp(G, TEXT("GreaterEqual_IntInt"), GetFin->FindPin(TEXT("FinalStopPhase")), nullptr, TEXT("0"), 1580, 140);
        UEdGraphPin* FinalP = SelInt(G, HasFin, GetFin->FindPin(TEXT("FinalStopPhase")), nullptr, DynPhase, nullptr, 1780, 200);

        UK2Node_FunctionResult* Res = DGRBattleMath::AddFuncResult(G, 2000, 0);
        UEdGraphPin* OP = Res->CreateUserDefinedPin(TEXT("Phase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(FinalP, OP);
        DGRBP::Exec(Now, Res);
    }

    // --- Function: SyncCoinVisual() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncCoinVisual"), Entry);

        UK2Node_VariableGet* GetM = DGRBP::AddVarGet(G, TEXT("CoinMesh"), 180, 140);
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bCoinActive"), 180, 220);
        UK2Node_CallFunction* SetVis = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("SetVisibility"), 420, 0);
        DGRBP::Connect(GetM->FindPin(TEXT("CoinMesh")), SetVis->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(GetAct->FindPin(TEXT("bCoinActive")), SetVis->FindPin(TEXT("bNewVisibility")));
        DGRBP::Exec(Entry, SetVis);

        UK2Node_VariableGet* GetFin = DGRBP::AddVarGet(G, TEXT("FinalStopPhase"), 660, 160);
        UK2Node_IfThenElse* BrFin = DGRBP::AddBranch(G, 880, 0);
        DGRBP::Exec(SetVis, BrFin);
        DGRBP::Connect(IntOp(G, TEXT("GreaterEqual_IntInt"), GetFin->FindPin(TEXT("FinalStopPhase")), nullptr, TEXT("0"), 780, 220), BrFin->GetConditionPin());

        UK2Node_CallFunction* CallRes = DGRBP::AddSelfCall(G, TEXT("ResolveCoinPhase"), 1120, -60);
        DGRBP::Connect(GetFin->FindPin(TEXT("FinalStopPhase")), CallRes->FindPin(TEXT("Phase")));
        DGRBP::Exec(BrFin, CallRes, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* Pitch = SelFloat(G, CallRes->FindPin(TEXT("bIsHeaven")), nullptr, TEXT("0.0"), nullptr, TEXT("180.0"), 1400, 140);
        UK2Node_CallFunction* MkRot = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 1600, 140);
        DGRBP::Connect(Pitch, MkRot->FindPin(TEXT("Pitch")));

        UK2Node_CallFunction* SetRot = DGRBP::AddCall(G, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), 1840, -60);
        DGRBP::Connect(GetM->FindPin(TEXT("CoinMesh")), SetRot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkRot->GetReturnValuePin(), SetRot->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(CallRes, SetRot);
    }

    for (const TCHAR* RepFn : { TEXT("OnRep_bCoinActive"), TEXT("OnRep_CoinStartTime"), TEXT("OnRep_RotateSpeedPercent"), TEXT("OnRep_FinalStopPhase") }) {
        UK2Node_FunctionEntry* RepEntry = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, RepFn, RepEntry, OutErr);
        if (!RepG) return nullptr;
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(RepG, TEXT("SyncCoinVisual"), 280, 0);
        DGRBP::Exec(RepEntry, CallSync);
    }

    // --- Function: StartCoinFlip(SkillRank: int) (Authority) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartCoinFlip"), Entry);
        UEdGraphPin* InRank = Entry->CreateUserDefinedPin(TEXT("SkillRank"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* GetSpd = DGRBP::AddSelfCall(G, TEXT("GetRotateSpeedForRank"), 240, 0);
        DGRBP::Connect(InRank, GetSpd->FindPin(TEXT("SkillRank")));
        DGRBP::Exec(Entry, GetSpd);

        UK2Node_VariableSet* SetSpd = DGRBP::AddVarSet(G, TEXT("RotateSpeedPercent"), 540, 0);
        DGRBP::Connect(GetSpd->FindPin(TEXT("SpeedPercent")), SetSpd->FindPin(TEXT("RotateSpeedPercent")));
        DGRBP::Exec(GetSpd, SetSpd);

        UK2Node_CallFunction* Now = DGRBP::AddSelfCall(G, TEXT("GetSyncedServerTime"), 760, 0);
        DGRBP::Exec(SetSpd, Now);
        UK2Node_VariableSet* SetTime = DGRBP::AddVarSet(G, TEXT("CoinStartTime"), 1060, 0);
        DGRBP::Connect(Now->FindPin(TEXT("ServerTime")), SetTime->FindPin(TEXT("CoinStartTime")));
        DGRBP::Exec(Now, SetTime);

        UK2Node_VariableSet* SetFin = DGRBP::AddVarSet(G, TEXT("FinalStopPhase"), 1080, 0);
        SetFin->FindPin(TEXT("FinalStopPhase"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(SetTime, SetFin);

        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bCoinActive"), 1340, 0);
        SetAct->FindPin(TEXT("bCoinActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetFin, SetAct);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncCoinVisual"), 1600, 0);
        DGRBP::Exec(SetAct, CallSync);
    }

    // --- Function: StopCoinFlipAtPhase(ClientStopPhase: int) -> (bAccepted, bIsHeaven, ResultDrinkID) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StopCoinFlipAtPhase"), Entry);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(TEXT("ClientStopPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_Acc"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Heav"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_DID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bCoinActive"), 180, 120);
        UK2Node_VariableGet* GetFin = DGRBP::AddVarGet(G, TEXT("FinalStopPhase"), 180, 180);
        UEdGraphPin* NotStopped = IntOp(G, TEXT("EqualEqual_IntInt"), GetFin->FindPin(TEXT("FinalStopPhase")), nullptr, TEXT("-1"), 360, 180);
        UEdGraphPin* InRange = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("GreaterEqual_IntInt"), InPhase, nullptr, TEXT("0"), 180, 260),
            IntOp(G, TEXT("LessEqual_IntInt"), InPhase, nullptr, TEXT("17"), 180, 320), nullptr, 360, 280);
        UEdGraphPin* Valid = IntOp(G, TEXT("BooleanAND"),
            IntOp(G, TEXT("BooleanAND"), GetAct->FindPin(TEXT("bCoinActive")), NotStopped, nullptr, 540, 140),
            InRange, nullptr, 720, 200);

        UK2Node_IfThenElse* BrV = DGRBP::AddBranch(G, 900, 0);
        DGRBP::Exec(Entry, BrV);
        DGRBP::Connect(Valid, BrV->GetConditionPin());

        UK2Node_VariableSet* SetFin = DGRBP::AddVarSet(G, TEXT("FinalStopPhase"), 1140, -80);
        DGRBP::Connect(InPhase, SetFin->FindPin(TEXT("FinalStopPhase")));
        DGRBP::Exec(BrV, SetFin, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncCoinVisual"), 1400, -80);
        DGRBP::Exec(SetFin, CallSync);

        UK2Node_CallFunction* CallRes = DGRBP::AddSelfCall(G, TEXT("ResolveCoinPhase"), 1660, -80);
        DGRBP::Connect(InPhase, CallRes->FindPin(TEXT("Phase")));
        DGRBP::Exec(CallSync, CallRes);

        UK2Node_VariableSet* SetAcc = DGRBP::AddLocalVarSet(G, G, TEXT("L_Acc"), 1940, -80);
        SetAcc->FindPin(TEXT("L_Acc"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallRes, SetAcc);
        UK2Node_VariableSet* SetH = DGRBP::AddLocalVarSet(G, G, TEXT("L_Heav"), 2160, -80);
        DGRBP::Connect(CallRes->FindPin(TEXT("bIsHeaven")), SetH->FindPin(TEXT("L_Heav")));
        DGRBP::Exec(SetAcc, SetH);
        UK2Node_VariableSet* SetD = DGRBP::AddLocalVarSet(G, G, TEXT("L_DID"), 2380, -80);
        DGRBP::Connect(CallRes->FindPin(TEXT("ResultDrinkID")), SetD->FindPin(TEXT("L_DID")));
        DGRBP::Exec(SetH, SetD);

        UK2Node_FunctionResult* Res = DGRBattleMath::AddFuncResult(G, 2680, 0);
        UEdGraphPin* OAcc = Res->CreateUserDefinedPin(TEXT("bAccepted"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OH = Res->CreateUserDefinedPin(TEXT("bIsHeaven"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Input);
        UEdGraphPin* OD = Res->CreateUserDefinedPin(TEXT("ResultDrinkID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Acc"), 2460, 120)->FindPin(TEXT("L_Acc")), OAcc);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_Heav"), 2460, 180)->FindPin(TEXT("L_Heav")), OH);
        DGRBP::Connect(DGRBP::AddLocalVarGet(G, G, TEXT("L_DID"), 2460, 240)->FindPin(TEXT("L_DID")), OD);
        DGRBP::Exec(SetD, Res);
        DGRBP::Exec(BrV, Res, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: HideCoin() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("HideCoin"), Entry);
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bCoinActive"), 240, 0);
        SetAct->FindPin(TEXT("bCoinActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetAct);
        UK2Node_VariableSet* SetFin = DGRBP::AddVarSet(G, TEXT("FinalStopPhase"), 500, 0);
        SetFin->FindPin(TEXT("FinalStopPhase"))->DefaultValue = TEXT("-1");
        DGRBP::Exec(SetAct, SetFin);
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncCoinVisual"), 760, 0);
        DGRBP::Exec(SetFin, CallSync);
    }

    // --- EventGraph: ReceiveTick spins CoinMesh while bCoinActive && FinalStopPhase == -1 ---
    {
        UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;
        UK2Node_Event* EvTick = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveTick"), 0, 0);
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bCoinActive"), 200, 140);
        UK2Node_VariableGet* GetFin = DGRBP::AddVarGet(EG, TEXT("FinalStopPhase"), 200, 200);
        UEdGraphPin* Spinning = IntOp(EG, TEXT("BooleanAND"), GetAct->FindPin(TEXT("bCoinActive")),
            IntOp(EG, TEXT("EqualEqual_IntInt"), GetFin->FindPin(TEXT("FinalStopPhase")), nullptr, TEXT("-1"), 380, 200), nullptr, 560, 160);
        UK2Node_IfThenElse* BrSpin = DGRBP::AddBranch(EG, 740, 0);
        DGRBP::Exec(EvTick, BrSpin);
        DGRBP::Connect(Spinning, BrSpin->GetConditionPin());

        UK2Node_CallFunction* GetP = DGRBP::AddSelfCall(EG, TEXT("GetCurrentPhase"), 980, 0);
        DGRBP::Exec(BrSpin, GetP, UEdGraphSchema_K2::PN_Then);

        UEdGraphPin* Pitch = FloatOp(EG, TEXT("Multiply_FloatFloat"),
            DGRBattleMath::IntToFloat(EG, GetP->FindPin(TEXT("Phase")), 1220, 160), nullptr, TEXT("20.0"), 1400, 160);
        UK2Node_CallFunction* MkRot = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), 1580, 160);
        DGRBP::Connect(Pitch, MkRot->FindPin(TEXT("Pitch")));

        UK2Node_VariableGet* GetM = DGRBP::AddVarGet(EG, TEXT("CoinMesh"), 1580, 60);
        UK2Node_CallFunction* SetRot = DGRBP::AddCall(EG, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), 1820, 0);
        DGRBP::Connect(GetM->FindPin(TEXT("CoinMesh")), SetRot->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(MkRot->GetReturnValuePin(), SetRot->FindPin(TEXT("NewRotation")));
        DGRBP::Exec(GetP, SetRot);
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        return nullptr;
    }
    return BP;
}

} // namespace DGRVFXCoin
