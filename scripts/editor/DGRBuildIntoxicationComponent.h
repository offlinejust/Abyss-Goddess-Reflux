#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildSession7Stubs.h"

#include "CharacterIntoxicationComponent.h"
#include "CommunicationComponent.h"
#include "Curves/CurveFloat.h"
#include "DialogDataAsset.h"
#include "DrinkableDataAsset.h"
#include "ECharacterState.h"
#include "EDrinkableAlcoholStrength.h"
#include "EPostProcessingType.h"
#include "FSDPostProcessingActor.h"
#include "K2Node_Self.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "LerpingPercent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NoiseFunctionLibrary.h"
#include "PlayerCharacter.h"

namespace DGRIntox {

// Native UE 4.27.2 re-implementation of /Game/GameElements/Bar/BP_IntoxicationComponent
// Parent: UCharacterIntoxicationComponent
// Preserves 100% of all 13 vanilla functions & 18 properties from decompiled ScriptBytecode,
// plus DGR hooks (SPEC.md §6.1):
//   - External control of bIsDGRSyncInProgress / bUseDGRSyncOverride / OverrideNextAlcoholPct around Consume(DA_DGR_SyncAlcohol)
//   - Variant A scaling of regular alcoholic bar beer by DGRPlayerAlcoholMax (base Level 1 = 15)
//   - Vanilla Leaf Lover's Special (EDrinkableAlcoholStrength::NonAlcoholic -> -100%)
//   - Counter sobering freeze via OnIntoxicationChanged when bAtDGRCounter && !bIsDGRSyncInProgress
//   - RepNotify bAtDGRCounter: IgnoreMovement=true, IgnoreYaw=false, IgnorePitch=false,
//     DrunkenYaw/PitchNoiseStrength damped x0.25 (0.125), BeginShoutIntoxicationLimit > 1.0 (2.0), PP_Drunken preserved
inline UBlueprint* BuildIntoxicationComponentBlueprint(FString& OutErr) {
    UCurveFloat* CurveIntox = DGRStubsS7::GetOrCreateSimpleAssetStub<UCurveFloat>(
        TEXT("/Game/GameElements/Bar"), TEXT("Curve_Intoxication"), OutErr);
    if (!CurveIntox) return nullptr;

    UCurveFloat* CurveVFX = DGRStubsS7::GetOrCreateSimpleAssetStub<UCurveFloat>(
        TEXT("/Game/GameElements/Bar"), TEXT("Curve_Intoxication_VFX"), OutErr);
    if (!CurveVFX) return nullptr;

    UMaterial* PPDrunken = DGRStubsS7::GetOrCreateSimpleAssetStub<UMaterial>(
        TEXT("/Game/Character/Outline"), TEXT("PP_Drunken"), OutErr);
    if (!PPDrunken) return nullptr;

    UDialogDataAsset* DrunkShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_RandomShouts"), OutErr);
    if (!DrunkShout) return nullptr;

    UBlueprint* LibIntoxBP = DGRStubsS7::GetOrCreateLibIntoxicationStub(OutErr);
    if (!LibIntoxBP || !LibIntoxBP->GeneratedClass) return nullptr;
    UClass* LibIntoxClass = LibIntoxBP->GeneratedClass;

    UDrinkableDataAsset* SyncDrinkAsset = DGRStubsS7::CreateOrUpdateDGRSyncAlcoholAsset(OutErr);
    if (!SyncDrinkAsset) return nullptr;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"),
        TEXT("BP_IntoxicationComponent"),
        UCharacterIntoxicationComponent::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_IntoxicationComponent");
        return nullptr;
    }

    // --- 17 Vanilla member properties (+ auto-generated UberGraphFrame = 18) ---
    DGRBP::AddVariable(BP, TEXT("Seed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("DrunkEffectCoolDown"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("DrunkenMovementNoiseStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("1.5"));
    DGRBP::AddVariable(BP, TEXT("DrunkenYawNoiseStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.5"));
    DGRBP::AddVariable(BP, TEXT("DrunkenPitchNoiseStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.5"));
    DGRBP::AddVariable(BP, TEXT("IgnoreMovement"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(BP, TEXT("IgnoreYaw"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(BP, TEXT("IgnorePitch"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("true"));
    DGRBP::AddVariable(BP, TEXT("DrunkenEffect"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UMaterialInstanceDynamic::StaticClass()));
    DGRBP::AddVariable(BP, TEXT("EffectID"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Name), TEXT("DrunkEffect"));
    DGRBP::AddVariable(BP, TEXT("IntoxicationVisualStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("IntoxicationMovementStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("DrunkenShoutCoolDown"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));
    DGRBP::AddVariable(BP, TEXT("ShoutCooldownMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("5.0"));
    DGRBP::AddVariable(BP, TEXT("ShoutCooldownMin"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("3.0"));
    DGRBP::AddVariable(BP, TEXT("BeginShoutIntoxicationLimit"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.5"));
    DGRBP::AddVariable(BP, TEXT("DrunkEffectPushed"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

    // --- DGR Extension properties ---
    DGRBP::AddVariable(BP, TEXT("bIsDGRSyncInProgress"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("bUseDGRSyncOverride"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("OverrideNextAlcoholPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("bAtDGRCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("bDGRRoundActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("DGRPlayerAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("15"), true, false);
    DGRBP::AddVariable(BP, TEXT("DGRLastKnownPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("DGRSyncDrinkAsset"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UDrinkableDataAsset::StaticClass()));

    // First compile so GeneratedClass & CDO exist for referencing self custom events & defaults
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    // -----------------------------------------------------------------------
    // 1. Pure function: MyLerp(Current Value, Target Value, Delta Time) -> Result
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("MyLerp"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InCur = Entry->CreateUserDefinedPin(TEXT("Current Value"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InTgt = Entry->CreateUserDefinedPin(TEXT("Target Value"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);
        UEdGraphPin* InDt = Entry->CreateUserDefinedPin(TEXT("Delta Time"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_CallFunction* Interp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FInterpEaseInOut"), 280, 0);
        DGRBP::Connect(InCur, Interp->FindPin(TEXT("A")));
        DGRBP::Connect(InTgt, Interp->FindPin(TEXT("B")));
        DGRBP::Connect(InDt, Interp->FindPin(TEXT("Alpha")));
        Interp->FindPin(TEXT("Exponent"))->DefaultValue = TEXT("2.0");

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 580, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutRes = Res->CreateUserDefinedPin(TEXT("Result"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Input);
        DGRBP::Connect(Interp->GetReturnValuePin(), OutRes);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 2. Pure function: ToPercentStr(Progress) -> PercentString
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ToPercentStr"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InProg = Entry->CreateUserDefinedPin(TEXT("Progress"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_CallFunction* Mul100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 220, 0);
        DGRBP::Connect(InProg, Mul100->FindPin(TEXT("A")));
        Mul100->FindPin(TEXT("B"))->DefaultValue = TEXT("100.0");

        UK2Node_CallFunction* ToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_FloatToText"), 440, 0);
        DGRBP::Connect(Mul100->GetReturnValuePin(), ToText->FindPin(TEXT("Value")));
        ToText->FindPin(TEXT("RoundingMode"))->DefaultValue = TEXT("HalfToEven");
        ToText->FindPin(TEXT("bAlwaysSign"))->DefaultValue = TEXT("false");
        ToText->FindPin(TEXT("bUseGrouping"))->DefaultValue = TEXT("false");
        ToText->FindPin(TEXT("MinimumIntegralDigits"))->DefaultValue = TEXT("1");
        ToText->FindPin(TEXT("MaximumIntegralDigits"))->DefaultValue = TEXT("324");
        ToText->FindPin(TEXT("MinimumFractionalDigits"))->DefaultValue = TEXT("1");
        ToText->FindPin(TEXT("MaximumFractionalDigits"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* ToStr = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), 720, 0);
        DGRBP::Connect(ToText->GetReturnValuePin(), ToStr->FindPin(TEXT("InText")));

        UK2Node_CallFunction* Concat = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 940, 0);
        DGRBP::Connect(ToStr->GetReturnValuePin(), Concat->FindPin(TEXT("A")));
        Concat->FindPin(TEXT("B"))->DefaultValue = TEXT("%");

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1180, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutStr = Res->CreateUserDefinedPin(TEXT("PercentString"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);
        DGRBP::Connect(Concat->GetReturnValuePin(), OutStr);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 2b. Pure function: GetExactIntoxicationPct() -> int32 Percent
    //     Reads FLerpingPercent::TargetPercent directly (0..100, zero lerp lag).
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("GetExactIntoxicationPct"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);

        UK2Node_VariableGet* GetLP = DGRBP::AddVarGet(G, TEXT("IntoxicationPercent"), 200, 80);
        UK2Node_BreakStruct* Brk = DGRBP::SpawnNode<UK2Node_BreakStruct>(G, 440, 80);
        Brk->StructType = FLerpingPercent::StaticStruct();
        Brk->AllocateDefaultPins();
        DGRBP::Connect(GetLP->FindPin(TEXT("IntoxicationPercent")), Brk->FindPin(TEXT("LerpingPercent")));

        UK2Node_CallFunction* ByteToInt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_ByteToInt"), 700, 80);
        DGRBP::Connect(Brk->FindPin(TEXT("TargetPercent")), ByteToInt->FindPin(TEXT("InByte")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 960, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutPct = Res->CreateUserDefinedPin(TEXT("Percent"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(ByteToInt->GetReturnValuePin(), OutPct);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 3. Override BlueprintNativeEvent (FUNC_Const): GetAlcoholPct(Strength) -> int32
    //    - If bUseDGRSyncOverride: return OverrideNextAlcoholPct
    //    - Else BasePct = LIB_Intoxication::GetAlcoholStrengthPct(Strength, Character, this)
    //    - If Strength == NonAlcoholic (0): return BasePct (vanilla Leaf Lover's Special -100)
    //    - Else: EffMax = Max(1, DGRPlayerAlcoholMax);
    //            if EffMax == 15 -> return BasePct;
    //            else -> return Round(float(BasePct) * (15.0 / float(EffMax)))
    // -----------------------------------------------------------------------
    {
        UEdGraph* G = FBlueprintEditorUtils::CreateNewGraph(
            BP, TEXT("GetAlcoholPct"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
        FBlueprintEditorUtils::AddFunctionGraph(BP, G, false, UCharacterIntoxicationComponent::StaticClass());

        UK2Node_FunctionEntry* Entry = nullptr;
        UK2Node_FunctionResult* Res = nullptr;
        for (UEdGraphNode* N : G->Nodes) {
            if (UK2Node_FunctionEntry* E = Cast<UK2Node_FunctionEntry>(N)) Entry = E;
            else if (UK2Node_FunctionResult* R = Cast<UK2Node_FunctionResult>(N)) Res = R;
        }
        if (!Entry || !Res) {
            OutErr = TEXT("GetAlcoholPct override graph missing Entry or Result node");
            return nullptr;
        }
        UEdGraphPin* InStrength = Entry->FindPin(TEXT("Strength"));
        UEdGraphPin* OutRet = Res->FindPin(UEdGraphSchema_K2::PN_ReturnValue);
        if (!InStrength || !OutRet) {
            OutErr = TEXT("GetAlcoholPct override pins missing");
            return nullptr;
        }

        // Branch 1: bUseDGRSyncOverride (single ReturnNode via local L_Ret)
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Ret"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        UK2Node_VariableGet* GetLRetOut = DGRBP::AddLocalVarGet(G, G, TEXT("L_Ret"), 2000, 140);
        DGRBP::Connect(GetLRetOut->FindPin(TEXT("L_Ret")), OutRet);
        Res->NodePosX = 2240;
        Res->NodePosY = 40;

        UK2Node_VariableGet* GetUseOvr = DGRBP::AddVarGet(G, TEXT("bUseDGRSyncOverride"), 160, 120);
        UK2Node_IfThenElse* BrOvr = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrOvr);
        DGRBP::Connect(GetUseOvr->FindPin(TEXT("bUseDGRSyncOverride")), BrOvr->GetConditionPin());

        // True -> L_Ret = OverrideNextAlcoholPct -> Res
        UK2Node_VariableGet* GetOvrPct = DGRBP::AddVarGet(G, TEXT("OverrideNextAlcoholPct"), 600, -120);
        UK2Node_VariableSet* SetRetOvr = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ret"), 860, -120);
        DGRBP::Connect(GetOvrPct->FindPin(TEXT("OverrideNextAlcoholPct")), SetRetOvr->FindPin(TEXT("L_Ret")));
        DGRBP::Exec(BrOvr, SetRetOvr, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetRetOvr, Res);

        // False -> Call LIB_Intoxication::GetAlcoholStrengthPct(Strength, Character, this)
        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(G, TEXT("Character"), 520, 260);
        UK2Node_Self* SelfNode = DGRBP::SpawnNode<UK2Node_Self>(G, 520, 340);
        SelfNode->AllocateDefaultPins();

        UK2Node_CallFunction* CallLib = DGRBP::AddCall(G, LibIntoxClass, TEXT("GetAlcoholStrengthPct"), 740, 200);
        DGRBP::Connect(InStrength, CallLib->FindPin(TEXT("Strength")));
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), CallLib->FindPin(TEXT("Character")));
        if (UEdGraphPin* WcPin = CallLib->FindPin(TEXT("__WorldContext"))) {
            DGRBP::Connect(SelfNode->FindPin(UEdGraphSchema_K2::PN_Self), WcPin);
        }
        UEdGraphPin* BasePctPin = CallLib->FindPin(TEXT("Percent"));

        // Check if Strength == NonAlcoholic (0) or DGRPlayerAlcoholMax == 15
        UK2Node_CallFunction* IsNonAlc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ByteByte"), 740, 60);
        DGRBP::Connect(InStrength, IsNonAlc->FindPin(TEXT("A")));
        IsNonAlc->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetAlcMax = DGRBP::AddVarGet(G, TEXT("DGRPlayerAlcoholMax"), 740, 380);
        UK2Node_CallFunction* EffMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 940, 380);
        DGRBP::Connect(GetAlcMax->FindPin(TEXT("DGRPlayerAlcoholMax")), EffMax->FindPin(TEXT("A")));
        EffMax->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* IsBase15 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 1120, 320);
        DGRBP::Connect(EffMax->GetReturnValuePin(), IsBase15->FindPin(TEXT("A")));
        IsBase15->FindPin(TEXT("B"))->DefaultValue = TEXT("15");

        UK2Node_CallFunction* ReturnRaw = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1300, 120);
        DGRBP::Connect(IsNonAlc->GetReturnValuePin(), ReturnRaw->FindPin(TEXT("A")));
        DGRBP::Connect(IsBase15->GetReturnValuePin(), ReturnRaw->FindPin(TEXT("B")));

        // Scaled = Round(float(BasePct) * (15.0 / float(EffMax)))
        UK2Node_CallFunction* BaseF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1140, 480);
        DGRBP::Connect(BasePctPin, BaseF->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 1140, 560);
        DGRBP::Connect(EffMax->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* Ratio = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 1340, 540);
        Ratio->FindPin(TEXT("A"))->DefaultValue = TEXT("15.0");
        DGRBP::Connect(MaxF->GetReturnValuePin(), Ratio->FindPin(TEXT("B")));

        UK2Node_CallFunction* ScaledF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1540, 480);
        DGRBP::Connect(BaseF->GetReturnValuePin(), ScaledF->FindPin(TEXT("A")));
        DGRBP::Connect(Ratio->GetReturnValuePin(), ScaledF->FindPin(TEXT("B")));

        UK2Node_CallFunction* Rounded = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), 1720, 480);
        DGRBP::Connect(ScaledF->GetReturnValuePin(), Rounded->FindPin(TEXT("A")));

        UK2Node_CallFunction* SelVal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1720, 200);
        DGRBP::Connect(BasePctPin, SelVal->FindPin(TEXT("A")));
        DGRBP::Connect(Rounded->GetReturnValuePin(), SelVal->FindPin(TEXT("B")));
        DGRBP::Connect(ReturnRaw->GetReturnValuePin(), SelVal->FindPin(TEXT("bPickA")));

        UK2Node_VariableSet* SetRetNorm = DGRBP::AddLocalVarSet(G, G, TEXT("L_Ret"), 1940, 160);
        DGRBP::Connect(SelVal->GetReturnValuePin(), SetRetNorm->FindPin(TEXT("L_Ret")));
        DGRBP::Exec(BrOvr, SetRetNorm, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(SetRetNorm, Res);
    }

    // -----------------------------------------------------------------------
    // 4. EventGraph: all vanilla events + custom events + DGR OnIntoxicationChanged hook
    // -----------------------------------------------------------------------
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    // Pre-create custom events so SetPostProcessStrength and ReceiveDrunkTick can call them
    UK2Node_CustomEvent* EvPush = DGRBP::AddCustomEvent(EG, TEXT("Push Effects"), 0, 0, 0);
    UK2Node_CustomEvent* EvPop = DGRBP::AddCustomEvent(EG, TEXT("Pop Effects"), 0, 0, 320);
    DGRBP::AddCustomEventParam(EvPop, TEXT("DebugReason"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String));
    UK2Node_CustomEvent* EvLerpMove = DGRBP::AddCustomEvent(EG, TEXT("Lerp Movement Stength"), 0, 0, 640);
    UEdGraphPin* PinLerpMoveDt = DGRBP::AddCustomEventParam(EvLerpMove, TEXT("DeltaTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));
    UK2Node_CustomEvent* EvLerpPP = DGRBP::AddCustomEvent(EG, TEXT("Lerp Post Process Strength"), 0, 0, 960);
    UEdGraphPin* PinLerpPPDt = DGRBP::AddCustomEventParam(EvLerpPP, TEXT("DeltaTime"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));

    UK2Node_CustomEvent* EvIntoxChanged = DGRBP::AddCustomEvent(EG, TEXT("HandleDGRIntoxicationChanged"), 0, 0, 3200);
    DGRBP::AddCustomEventParam(EvIntoxChanged, TEXT("Player"),
                               DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, APlayerCharacter::StaticClass()));
    UEdGraphPin* PinProgChanged = DGRBP::AddCustomEventParam(
        EvIntoxChanged, TEXT("Progress"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float));

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // -----------------------------------------------------------------------
    // 5. Function: SetPostProcessStrength(NewStrength)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetPostProcessStrength"), Entry);
        UEdGraphPin* InStr = Entry->CreateUserDefinedPin(TEXT("NewStrength"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        UK2Node_CallFunction* ClampStr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 200, 120);
        DGRBP::Connect(InStr, ClampStr->FindPin(TEXT("Value")));
        ClampStr->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClampStr->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UK2Node_VariableGet* GetVis = DGRBP::AddVarGet(G, TEXT("IntoxicationVisualStrength"), 200, 240);
        UK2Node_CallFunction* Neq = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_FloatFloat"), 420, 120);
        DGRBP::Connect(ClampStr->GetReturnValuePin(), Neq->FindPin(TEXT("A")));
        DGRBP::Connect(GetVis->FindPin(TEXT("IntoxicationVisualStrength")), Neq->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrDiff = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(Entry, BrDiff);
        DGRBP::Connect(Neq->GetReturnValuePin(), BrDiff->GetConditionPin());

        // Sequence: [0] Push/Pop check, [1] Set IntoxicationVisualStrength & update MID 'Power'
        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(G, 2, 840, 0);
        DGRBP::Exec(BrDiff, Seq, UEdGraphSchema_K2::PN_Then);

        // Seq[0]: if (NewStrength > 0 && IntoxicationVisualStrength <= 0) Push Effects()
        //         else if (IntoxicationVisualStrength > 0 && NewStrength <= 0) Pop Effects("Visual Strength == 0")
        UK2Node_CallFunction* NewGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 1040, -180);
        DGRBP::Connect(InStr, NewGt0->FindPin(TEXT("A")));
        NewGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* CurLe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 1040, -100);
        DGRBP::Connect(GetVis->FindPin(TEXT("IntoxicationVisualStrength")), CurLe0->FindPin(TEXT("A")));
        CurLe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* AndPush = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1240, -140);
        DGRBP::Connect(NewGt0->GetReturnValuePin(), AndPush->FindPin(TEXT("A")));
        DGRBP::Connect(CurLe0->GetReturnValuePin(), AndPush->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrPush = DGRBP::AddBranch(G, 1420, -100);
        DGRBP::Exec(Seq, BrPush, TEXT("then_0"));
        DGRBP::Connect(AndPush->GetReturnValuePin(), BrPush->GetConditionPin());

        UK2Node_CallFunction* CallPush = DGRBP::AddSelfCall(G, TEXT("Push Effects"), 1660, -140);
        DGRBP::Exec(BrPush, CallPush, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CurGt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 1420, 40);
        DGRBP::Connect(GetVis->FindPin(TEXT("IntoxicationVisualStrength")), CurGt0->FindPin(TEXT("A")));
        CurGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* NewLe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 1420, 120);
        DGRBP::Connect(InStr, NewLe0->FindPin(TEXT("A")));
        NewLe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
        UK2Node_CallFunction* AndPop = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1620, 80);
        DGRBP::Connect(CurGt0->GetReturnValuePin(), AndPop->FindPin(TEXT("A")));
        DGRBP::Connect(NewLe0->GetReturnValuePin(), AndPop->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrPop = DGRBP::AddBranch(G, 1800, 40);
        DGRBP::Exec(BrPush, BrPop, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(AndPop->GetReturnValuePin(), BrPop->GetConditionPin());

        UK2Node_CallFunction* CallPop = DGRBP::AddSelfCall(G, TEXT("Pop Effects"), 2040, 40);
        CallPop->FindPin(TEXT("DebugReason"))->DefaultValue = TEXT("Visual Strength == 0");
        DGRBP::Exec(BrPop, CallPop, UEdGraphSchema_K2::PN_Then);

        // Seq[1]: IntoxicationVisualStrength = NewStrength; if IsValid(DrunkenEffect) -> SetScalarParameterValue("Power", IntoxicationVisualStrength)
        UK2Node_VariableSet* SetVis = DGRBP::AddVarSet(G, TEXT("IntoxicationVisualStrength"), 1080, 300);
        DGRBP::Connect(InStr, SetVis->FindPin(TEXT("IntoxicationVisualStrength")));
        DGRBP::Exec(Seq, SetVis, TEXT("then_1"));

        UK2Node_VariableGet* GetMid = DGRBP::AddVarGet(G, TEXT("DrunkenEffect"), 1320, 420);
        UK2Node_CallFunction* ValMid = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1500, 420);
        DGRBP::Connect(GetMid->FindPin(TEXT("DrunkenEffect")), ValMid->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrMid = DGRBP::AddBranch(G, 1680, 300);
        DGRBP::Exec(SetVis, BrMid);
        DGRBP::Connect(ValMid->GetReturnValuePin(), BrMid->GetConditionPin());

        UK2Node_CallFunction* SetParam = DGRBP::AddCall(G, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), 1920, 300);
        DGRBP::Connect(GetMid->FindPin(TEXT("DrunkenEffect")), SetParam->FindPin(UEdGraphSchema_K2::PN_Self));
        SetParam->FindPin(TEXT("ParameterName"))->DefaultValue = TEXT("Power");
        UK2Node_VariableGet* GetVis2 = DGRBP::AddVarGet(G, TEXT("IntoxicationVisualStrength"), 1720, 440);
        DGRBP::Connect(GetVis2->FindPin(TEXT("IntoxicationVisualStrength")), SetParam->FindPin(TEXT("Value")));
        DGRBP::Exec(BrMid, SetParam, UEdGraphSchema_K2::PN_Then);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // -----------------------------------------------------------------------
    // 6. Wire EventGraph bodies
    // -----------------------------------------------------------------------
    // 6a. Push Effects
    {
        UK2Node_VariableGet* GetEffId = DGRBP::AddVarGet(EG, TEXT("EffectID"), 180, 120);
        UK2Node_CallFunction* App0 = DGRBP::AddCall(EG, AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), 380, 0);
        App0->FindPin(TEXT("Type"))->DefaultValue = TEXT("GameWorld");
        App0->FindPin(TEXT("Material"))->DefaultObject = PPDrunken;
        App0->FindPin(TEXT("InWeight"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(GetEffId->FindPin(TEXT("EffectID")), App0->FindPin(TEXT("InID")));

        UK2Node_CallFunction* App1 = DGRBP::AddCall(EG, AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), 760, 0);
        App1->FindPin(TEXT("Type"))->DefaultValue = TEXT("CharacterSelector");
        App1->FindPin(TEXT("Material"))->DefaultObject = PPDrunken;
        App1->FindPin(TEXT("InWeight"))->DefaultValue = TEXT("1.0");
        DGRBP::Connect(GetEffId->FindPin(TEXT("EffectID")), App1->FindPin(TEXT("InID")));

        UK2Node_VariableSet* SetMid = DGRBP::AddVarSet(EG, TEXT("DrunkenEffect"), 1140, 0);
        DGRBP::Connect(App1->GetReturnValuePin(), SetMid->FindPin(TEXT("DrunkenEffect")));

        UK2Node_VariableSet* SetPushed = DGRBP::AddVarSet(EG, TEXT("DrunkEffectPushed"), 1400, 0);
        SetPushed->FindPin(TEXT("DrunkEffectPushed"))->DefaultValue = TEXT("true");

        DGRBP::Exec(EvPush, App0);
        DGRBP::Exec(App0, App1);
        DGRBP::Exec(App1, SetMid);
        DGRBP::Exec(SetMid, SetPushed);
    }

    // 6b. Pop Effects(DebugReason)
    {
        UK2Node_VariableGet* GetEffId = DGRBP::AddVarGet(EG, TEXT("EffectID"), 180, 420);
        UK2Node_CallFunction* Unapp = DGRBP::AddCall(EG, AFSDPostProcessingActor::StaticClass(), TEXT("UnapplyPostProcessingBlendablesByID"), 380, 320);
        DGRBP::Connect(GetEffId->FindPin(TEXT("EffectID")), Unapp->FindPin(TEXT("InID")));

        UK2Node_VariableSet* SetPushed = DGRBP::AddVarSet(EG, TEXT("DrunkEffectPushed"), 740, 320);
        SetPushed->FindPin(TEXT("DrunkEffectPushed"))->DefaultValue = TEXT("false");

        DGRBP::Exec(EvPop, Unapp);
        DGRBP::Exec(Unapp, SetPushed);
    }

    // 6c. Lerp Movement Stength(DeltaTime)
    {
        UK2Node_CallFunction* MapMove = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("GetIntoxicationProgressMapped"), 260, 740);
        MapMove->FindPin(TEXT("Curve"))->DefaultObject = CurveIntox;

        UK2Node_CallFunction* Mul10 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 260, 820);
        DGRBP::Connect(PinLerpMoveDt, Mul10->FindPin(TEXT("A")));
        Mul10->FindPin(TEXT("B"))->DefaultValue = TEXT("10.0");

        UK2Node_VariableGet* GetCur = DGRBP::AddVarGet(EG, TEXT("IntoxicationMovementStrength"), 260, 660);
        UK2Node_CallFunction* CallLerp = DGRBP::AddSelfCall(EG, TEXT("MyLerp"), 560, 720);
        DGRBP::Connect(GetCur->FindPin(TEXT("IntoxicationMovementStrength")), CallLerp->FindPin(TEXT("Current Value")));
        DGRBP::Connect(MapMove->GetReturnValuePin(), CallLerp->FindPin(TEXT("Target Value")));
        DGRBP::Connect(Mul10->GetReturnValuePin(), CallLerp->FindPin(TEXT("Delta Time")));

        UK2Node_VariableSet* SetMove = DGRBP::AddVarSet(EG, TEXT("IntoxicationMovementStrength"), 860, 640);
        DGRBP::Connect(CallLerp->FindPin(TEXT("Result")), SetMove->FindPin(TEXT("IntoxicationMovementStrength")));
        DGRBP::Exec(EvLerpMove, SetMove);
    }

    // 6d. Lerp Post Process Strength(DeltaTime)
    {
        UK2Node_CallFunction* MapVFX = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("GetIntoxicationProgressMapped"), 260, 1060);
        MapVFX->FindPin(TEXT("Curve"))->DefaultObject = CurveVFX;

        UK2Node_CallFunction* Mul10 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 260, 1140);
        DGRBP::Connect(PinLerpPPDt, Mul10->FindPin(TEXT("A")));
        Mul10->FindPin(TEXT("B"))->DefaultValue = TEXT("10.0");

        UK2Node_VariableGet* GetVis = DGRBP::AddVarGet(EG, TEXT("IntoxicationVisualStrength"), 260, 980);
        UK2Node_CallFunction* CallLerp = DGRBP::AddSelfCall(EG, TEXT("MyLerp"), 560, 1040);
        DGRBP::Connect(GetVis->FindPin(TEXT("IntoxicationVisualStrength")), CallLerp->FindPin(TEXT("Current Value")));
        DGRBP::Connect(MapVFX->GetReturnValuePin(), CallLerp->FindPin(TEXT("Target Value")));
        DGRBP::Connect(Mul10->GetReturnValuePin(), CallLerp->FindPin(TEXT("Delta Time")));

        UK2Node_CallFunction* CallSetPP = DGRBP::AddSelfCall(EG, TEXT("SetPostProcessStrength"), 860, 960);
        DGRBP::Connect(CallLerp->FindPin(TEXT("Result")), CallSetPP->FindPin(TEXT("NewStrength")));
        DGRBP::Exec(EvLerpPP, CallSetPP);
    }

    // 6e. ReceiveDrunkBegin
    {
        UK2Node_Event* EvBegin = DGRBP::AddEventNode(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkBegin"), 0, 1300);
        UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("IsLocallyControlled"), 260, 1380);
        UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(EG, 480, 1300);
        DGRBP::Exec(EvBegin, BrLoc);
        DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

        UK2Node_CallFunction* SetPP0 = DGRBP::AddSelfCall(EG, TEXT("SetPostProcessStrength"), 700, 1300);
        SetPP0->FindPin(TEXT("NewStrength"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableSet* SetMove0 = DGRBP::AddVarSet(EG, TEXT("IntoxicationMovementStrength"), 960, 1300);
        SetMove0->FindPin(TEXT("IntoxicationMovementStrength"))->DefaultValue = TEXT("0.0");

        UK2Node_CallFunction* RandSeed = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), 1220, 1400);
        RandSeed->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        RandSeed->FindPin(TEXT("Max"))->DefaultValue = TEXT("100000.0");

        UK2Node_VariableSet* SetSeed = DGRBP::AddVarSet(EG, TEXT("Seed"), 1440, 1300);
        DGRBP::Connect(RandSeed->GetReturnValuePin(), SetSeed->FindPin(TEXT("Seed")));

        DGRBP::Exec(BrLoc, SetPP0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetPP0, SetMove0);
        DGRBP::Exec(SetMove0, SetSeed);
    }

    // 6f. ReceiveDrunkEnd
    {
        UK2Node_Event* EvEnd = DGRBP::AddEventNode(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkEnd"), 0, 1580);
        UK2Node_VariableGet* GetPushed = DGRBP::AddVarGet(EG, TEXT("DrunkEffectPushed"), 260, 1660);
        UK2Node_IfThenElse* BrPush = DGRBP::AddBranch(EG, 480, 1580);
        DGRBP::Exec(EvEnd, BrPush);
        DGRBP::Connect(GetPushed->FindPin(TEXT("DrunkEffectPushed")), BrPush->GetConditionPin());

        UK2Node_CallFunction* SetPP0 = DGRBP::AddSelfCall(EG, TEXT("SetPostProcessStrength"), 700, 1580);
        SetPP0->FindPin(TEXT("NewStrength"))->DefaultValue = TEXT("0.0");

        UK2Node_VariableSet* SetMove0 = DGRBP::AddVarSet(EG, TEXT("IntoxicationMovementStrength"), 960, 1580);
        SetMove0->FindPin(TEXT("IntoxicationMovementStrength"))->DefaultValue = TEXT("0.0");

        UK2Node_CallFunction* CallPop = DGRBP::AddSelfCall(EG, TEXT("Pop Effects"), 1260, 1580);
        CallPop->FindPin(TEXT("DebugReason"))->DefaultValue = TEXT("Drunk State Ended");

        DGRBP::Exec(BrPush, SetPP0, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetPP0, SetMove0);
        DGRBP::Exec(SetMove0, CallPop);
    }

    // 6g. ReceivePassOutDrunk
    {
        UK2Node_Event* EvPass = DGRBP::AddEventNode(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceivePassOutDrunk"), 0, 1840);
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("HasAuthority"), 260, 1920);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 480, 1840);
        DGRBP::Exec(EvPass, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_CallFunction* Delay5 = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), 700, 1840);
        Delay5->FindPin(TEXT("Duration"))->DefaultValue = TEXT("5.0");

        // Guard Delay(5.0) race: only transition to PassedOut if still IsPassOutDrunk()
        UK2Node_CallFunction* StillPO = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("IsPassOutDrunk"), 920, 1940);
        UK2Node_IfThenElse* BrStillPO = DGRBP::AddBranch(EG, 1140, 1840);
        DGRBP::Connect(StillPO->GetReturnValuePin(), BrStillPO->GetConditionPin());

        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("Character"), 1360, 1940);
        UK2Node_CallFunction* ChgState = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("ChangeState"), 1560, 1840);
        DGRBP::Connect(GetChar->FindPin(TEXT("Character")), ChgState->FindPin(UEdGraphSchema_K2::PN_Self));
        ChgState->FindPin(TEXT("NewState"))->DefaultValue = TEXT("PassedOut");

        DGRBP::Exec(BrAuth, Delay5, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(Delay5, BrStillPO);
        DGRBP::Exec(BrStillPO, ChgState, UEdGraphSchema_K2::PN_Then);
    }

    // 6h. ReceiveDrunkTick(DeltaTime, DrunkTime)
    {
        UK2Node_Event* EvTick = DGRBP::AddEventNode(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkTick"), 0, 2120);
        UEdGraphPin* PinDt = EvTick->FindPin(TEXT("DeltaTime"));

        UK2Node_CallFunction* IsLoc = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("IsLocallyControlled"), 240, 2220);
        UK2Node_IfThenElse* BrLoc = DGRBP::AddBranch(EG, 440, 2120);
        DGRBP::Exec(EvTick, BrLoc);
        DGRBP::Connect(IsLoc->GetReturnValuePin(), BrLoc->GetConditionPin());

        UK2Node_CallFunction* CallLM = DGRBP::AddSelfCall(EG, TEXT("Lerp Movement Stength"), 660, 2120);
        DGRBP::Connect(PinDt, CallLM->FindPin(TEXT("DeltaTime")));
        UK2Node_CallFunction* CallLPP = DGRBP::AddSelfCall(EG, TEXT("Lerp Post Process Strength"), 920, 2120);
        DGRBP::Connect(PinDt, CallLPP->FindPin(TEXT("DeltaTime")));

        UK2Node_CallFunction* WorldDt = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetWorldDeltaSeconds"), 1140, 2260);
        UK2Node_VariableGet* GetCd = DGRBP::AddVarGet(EG, TEXT("DrunkEffectCoolDown"), 1140, 2200);
        UK2Node_CallFunction* SubCd = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 1340, 2220);
        DGRBP::Connect(GetCd->FindPin(TEXT("DrunkEffectCoolDown")), SubCd->FindPin(TEXT("A")));
        DGRBP::Connect(WorldDt->GetReturnValuePin(), SubCd->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetCd = DGRBP::AddVarSet(EG, TEXT("DrunkEffectCoolDown"), 1540, 2120);
        DGRBP::Connect(SubCd->GetReturnValuePin(), SetCd->FindPin(TEXT("DrunkEffectCoolDown")));

        UK2Node_CallFunction* CdLe0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 1760, 2220);
        DGRBP::Connect(SubCd->GetReturnValuePin(), CdLe0->FindPin(TEXT("A")));
        CdLe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");

        UK2Node_IfThenElse* BrCd = DGRBP::AddBranch(EG, 1960, 2120);
        DGRBP::Connect(CdLe0->GetReturnValuePin(), BrCd->GetConditionPin());

        DGRBP::Exec(BrLoc, CallLM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(CallLM, CallLPP);
        DGRBP::Exec(CallLPP, SetCd);
        DGRBP::Exec(SetCd, BrCd);

        UK2Node_ExecutionSequence* Seq = DGRBP::AddSequence(EG, 5, 2200, 2120);
        DGRBP::Exec(BrCd, Seq, UEdGraphSchema_K2::PN_Then);

        // Shared getters for Tick branches
        UK2Node_VariableGet* GetChar = DGRBP::AddVarGet(EG, TEXT("Character"), 2200, 2400);
        UK2Node_VariableGet* GetMoveStr = DGRBP::AddVarGet(EG, TEXT("IntoxicationMovementStrength"), 2200, 2460);
        UK2Node_VariableGet* GetTimeDrunk = DGRBP::AddVarGet(EG, TEXT("TimeDrunk"), 2200, 2520);
        UK2Node_VariableGet* GetSeed = DGRBP::AddVarGet(EG, TEXT("Seed"), 2200, 2580);

        // Seq[0]: Movement sway
        {
            UK2Node_VariableGet* GetIgnM = DGRBP::AddVarGet(EG, TEXT("IgnoreMovement"), 2480, 2060);
            UK2Node_CallFunction* NotIgnM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2660, 2060);
            DGRBP::Connect(GetIgnM->FindPin(TEXT("IgnoreMovement")), NotIgnM->FindPin(TEXT("A")));
            UK2Node_VariableGet* GetCanMove = DGRBP::AddVarGet(EG, TEXT("CanMove"), 2660, 2120, APlayerCharacter::StaticClass());
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetCanMove->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AndM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2860, 2080);
            DGRBP::Connect(NotIgnM->GetReturnValuePin(), AndM->FindPin(TEXT("A")));
            DGRBP::Connect(GetCanMove->FindPin(TEXT("CanMove")), AndM->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrM = DGRBP::AddBranch(EG, 3040, 2040);
            DGRBP::Exec(Seq, BrM, TEXT("then_0"));
            DGRBP::Connect(AndM->GetReturnValuePin(), BrM->GetConditionPin());

            UK2Node_CallFunction* ForceKey = DGRBP::AddCall(EG, APlayerCharacter::StaticClass(), TEXT("ForceIsPressingMovementInputKey"), 3260, 2040);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), ForceKey->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Exec(BrM, ForceKey, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* Pow2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), 3260, 2140);
            DGRBP::Connect(GetMoveStr->FindPin(TEXT("IntoxicationMovementStrength")), Pow2->FindPin(TEXT("Base")));
            Pow2->FindPin(TEXT("Exp"))->DefaultValue = TEXT("2.0");

            UK2Node_CallFunction* Time04 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3260, 2220);
            DGRBP::Connect(GetTimeDrunk->FindPin(TEXT("TimeDrunk")), Time04->FindPin(TEXT("A")));
            Time04->FindPin(TEXT("B"))->DefaultValue = TEXT("0.4");

            UK2Node_CallFunction* N2D = DGRBP::AddCall(EG, UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), 3480, 2200);
            DGRBP::Connect(GetSeed->FindPin(TEXT("Seed")), N2D->FindPin(TEXT("X")));
            DGRBP::Connect(Time04->GetReturnValuePin(), N2D->FindPin(TEXT("Y")));

            UK2Node_CallFunction* NPow = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3680, 2160);
            DGRBP::Connect(N2D->GetReturnValuePin(), NPow->FindPin(TEXT("A")));
            DGRBP::Connect(Pow2->GetReturnValuePin(), NPow->FindPin(TEXT("B")));

            UK2Node_VariableGet* GetMNoise = DGRBP::AddVarGet(EG, TEXT("DrunkenMovementNoiseStrength"), 3680, 2240);
            UK2Node_CallFunction* ScaleM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3880, 2180);
            DGRBP::Connect(NPow->GetReturnValuePin(), ScaleM->FindPin(TEXT("A")));
            DGRBP::Connect(GetMNoise->FindPin(TEXT("DrunkenMovementNoiseStrength")), ScaleM->FindPin(TEXT("B")));

            UK2Node_CallFunction* RightVec = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetActorRightVector"), 3880, 2100);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), RightVec->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AddRight = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("AddMovementInput"), 4120, 2040);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), AddRight->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(RightVec->GetReturnValuePin(), AddRight->FindPin(TEXT("WorldDirection")));
            DGRBP::Connect(ScaleM->GetReturnValuePin(), AddRight->FindPin(TEXT("ScaleValue")));
            AddRight->FindPin(TEXT("bForce"))->DefaultValue = TEXT("true");

            UK2Node_CallFunction* FwdVec = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("GetActorForwardVector"), 4120, 2180);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), FwdVec->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AddFwd = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("AddMovementInput"), 4420, 2040);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), AddFwd->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(FwdVec->GetReturnValuePin(), AddFwd->FindPin(TEXT("WorldDirection")));
            DGRBP::Connect(ScaleM->GetReturnValuePin(), AddFwd->FindPin(TEXT("ScaleValue")));
            AddFwd->FindPin(TEXT("bForce"))->DefaultValue = TEXT("true");

            DGRBP::Exec(ForceKey, AddRight);
            DGRBP::Exec(AddRight, AddFwd);
        }

        // Seq[1]: Yaw sway
        {
            UK2Node_VariableGet* GetIgnY = DGRBP::AddVarGet(EG, TEXT("IgnoreYaw"), 2480, 2360);
            UK2Node_CallFunction* NotIgnY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2660, 2360);
            DGRBP::Connect(GetIgnY->FindPin(TEXT("IgnoreYaw")), NotIgnY->FindPin(TEXT("A")));
            UK2Node_VariableGet* GetCanAim = DGRBP::AddVarGet(EG, TEXT("CanAim"), 2660, 2420, APlayerCharacter::StaticClass());
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetCanAim->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AndY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2860, 2380);
            DGRBP::Connect(NotIgnY->GetReturnValuePin(), AndY->FindPin(TEXT("A")));
            DGRBP::Connect(GetCanAim->FindPin(TEXT("CanAim")), AndY->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrY = DGRBP::AddBranch(EG, 3040, 2360);
            DGRBP::Exec(Seq, BrY, TEXT("then_1"));
            DGRBP::Connect(AndY->GetReturnValuePin(), BrY->GetConditionPin());

            UK2Node_CallFunction* Pow2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), 3260, 2440);
            DGRBP::Connect(GetMoveStr->FindPin(TEXT("IntoxicationMovementStrength")), Pow2->FindPin(TEXT("Base")));
            Pow2->FindPin(TEXT("Exp"))->DefaultValue = TEXT("2.0");

            UK2Node_CallFunction* Seed09 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3260, 2520);
            DGRBP::Connect(GetSeed->FindPin(TEXT("Seed")), Seed09->FindPin(TEXT("A")));
            Seed09->FindPin(TEXT("B"))->DefaultValue = TEXT("0.9");

            UK2Node_CallFunction* Time01 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3260, 2580);
            DGRBP::Connect(GetTimeDrunk->FindPin(TEXT("TimeDrunk")), Time01->FindPin(TEXT("A")));
            Time01->FindPin(TEXT("B"))->DefaultValue = TEXT("0.1");

            UK2Node_CallFunction* N2D = DGRBP::AddCall(EG, UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), 3480, 2520);
            DGRBP::Connect(Seed09->GetReturnValuePin(), N2D->FindPin(TEXT("X")));
            DGRBP::Connect(Time01->GetReturnValuePin(), N2D->FindPin(TEXT("Y")));

            UK2Node_CallFunction* NPow = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3680, 2480);
            DGRBP::Connect(N2D->GetReturnValuePin(), NPow->FindPin(TEXT("A")));
            DGRBP::Connect(Pow2->GetReturnValuePin(), NPow->FindPin(TEXT("B")));

            UK2Node_VariableGet* GetYNoise = DGRBP::AddVarGet(EG, TEXT("DrunkenYawNoiseStrength"), 3680, 2560);
            UK2Node_CallFunction* ScaleY = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3880, 2500);
            DGRBP::Connect(NPow->GetReturnValuePin(), ScaleY->FindPin(TEXT("A")));
            DGRBP::Connect(GetYNoise->FindPin(TEXT("DrunkenYawNoiseStrength")), ScaleY->FindPin(TEXT("B")));

            UK2Node_CallFunction* AddYaw = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("AddControllerYawInput"), 4120, 2360);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), AddYaw->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ScaleY->GetReturnValuePin(), AddYaw->FindPin(TEXT("Val")));
            DGRBP::Exec(BrY, AddYaw, UEdGraphSchema_K2::PN_Then);
        }

        // Seq[2]: Pitch sway
        {
            UK2Node_VariableGet* GetIgnP = DGRBP::AddVarGet(EG, TEXT("IgnorePitch"), 2480, 2680);
            UK2Node_CallFunction* NotIgnP = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2660, 2680);
            DGRBP::Connect(GetIgnP->FindPin(TEXT("IgnorePitch")), NotIgnP->FindPin(TEXT("A")));
            UK2Node_VariableGet* GetCanAim = DGRBP::AddVarGet(EG, TEXT("CanAim"), 2660, 2740, APlayerCharacter::StaticClass());
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetCanAim->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* AndP = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2860, 2700);
            DGRBP::Connect(NotIgnP->GetReturnValuePin(), AndP->FindPin(TEXT("A")));
            DGRBP::Connect(GetCanAim->FindPin(TEXT("CanAim")), AndP->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrP = DGRBP::AddBranch(EG, 3040, 2680);
            DGRBP::Exec(Seq, BrP, TEXT("then_2"));
            DGRBP::Connect(AndP->GetReturnValuePin(), BrP->GetConditionPin());

            UK2Node_CallFunction* Pow3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), 3260, 2760);
            DGRBP::Connect(GetMoveStr->FindPin(TEXT("IntoxicationMovementStrength")), Pow3->FindPin(TEXT("Base")));
            Pow3->FindPin(TEXT("Exp"))->DefaultValue = TEXT("3.0");

            UK2Node_CallFunction* Seed08 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3260, 2840);
            DGRBP::Connect(GetSeed->FindPin(TEXT("Seed")), Seed08->FindPin(TEXT("A")));
            Seed08->FindPin(TEXT("B"))->DefaultValue = TEXT("0.8");

            UK2Node_CallFunction* Time05 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3260, 2900);
            DGRBP::Connect(GetTimeDrunk->FindPin(TEXT("TimeDrunk")), Time05->FindPin(TEXT("A")));
            Time05->FindPin(TEXT("B"))->DefaultValue = TEXT("0.5");

            UK2Node_CallFunction* N2D = DGRBP::AddCall(EG, UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), 3480, 2840);
            DGRBP::Connect(Seed08->GetReturnValuePin(), N2D->FindPin(TEXT("X")));
            DGRBP::Connect(Time05->GetReturnValuePin(), N2D->FindPin(TEXT("Y")));

            UK2Node_CallFunction* NPow = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3680, 2800);
            DGRBP::Connect(N2D->GetReturnValuePin(), NPow->FindPin(TEXT("A")));
            DGRBP::Connect(Pow3->GetReturnValuePin(), NPow->FindPin(TEXT("B")));

            UK2Node_VariableGet* GetPNoise = DGRBP::AddVarGet(EG, TEXT("DrunkenPitchNoiseStrength"), 3680, 2880);
            UK2Node_CallFunction* ScaleP = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 3880, 2820);
            DGRBP::Connect(NPow->GetReturnValuePin(), ScaleP->FindPin(TEXT("A")));
            DGRBP::Connect(GetPNoise->FindPin(TEXT("DrunkenPitchNoiseStrength")), ScaleP->FindPin(TEXT("B")));

            UK2Node_CallFunction* AddPitch = DGRBP::AddCall(EG, APawn::StaticClass(), TEXT("AddControllerPitchInput"), 4120, 2680);
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), AddPitch->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(ScaleP->GetReturnValuePin(), AddPitch->FindPin(TEXT("Val")));
            DGRBP::Exec(BrP, AddPitch, UEdGraphSchema_K2::PN_Then);
        }

        // Seq[3]: Drunk shouts (suppressed when BeginShoutIntoxicationLimit > 1.0 at DGR counter)
        {
            UK2Node_CallFunction* IsPass = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("IsPassOutDrunk"), 2480, 2980);
            UK2Node_CallFunction* NotPass = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2680, 2980);
            DGRBP::Connect(IsPass->GetReturnValuePin(), NotPass->FindPin(TEXT("A")));

            UK2Node_VariableGet* GetLim = DGRBP::AddVarGet(EG, TEXT("BeginShoutIntoxicationLimit"), 2480, 3060);
            UK2Node_CallFunction* GtLim = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 2680, 3040);
            DGRBP::Connect(GetMoveStr->FindPin(TEXT("IntoxicationMovementStrength")), GtLim->FindPin(TEXT("A")));
            DGRBP::Connect(GetLim->FindPin(TEXT("BeginShoutIntoxicationLimit")), GtLim->FindPin(TEXT("B")));

            UK2Node_CallFunction* AndSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2880, 3000);
            DGRBP::Connect(GtLim->GetReturnValuePin(), AndSh->FindPin(TEXT("A")));
            DGRBP::Connect(NotPass->GetReturnValuePin(), AndSh->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrSh = DGRBP::AddBranch(EG, 3060, 2980);
            DGRBP::Exec(Seq, BrSh, TEXT("then_3"));
            DGRBP::Connect(AndSh->GetReturnValuePin(), BrSh->GetConditionPin());

            UK2Node_CallFunction* Wdt = DGRBP::AddCall(EG, UGameplayStatics::StaticClass(), TEXT("GetWorldDeltaSeconds"), 3260, 3080);
            UK2Node_VariableGet* GetShCd = DGRBP::AddVarGet(EG, TEXT("DrunkenShoutCoolDown"), 3260, 3020);
            UK2Node_CallFunction* SubSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 3460, 3040);
            DGRBP::Connect(GetShCd->FindPin(TEXT("DrunkenShoutCoolDown")), SubSh->FindPin(TEXT("A")));
            DGRBP::Connect(Wdt->GetReturnValuePin(), SubSh->FindPin(TEXT("B")));

            UK2Node_VariableSet* SetShCd = DGRBP::AddVarSet(EG, TEXT("DrunkenShoutCoolDown"), 3660, 2980);
            DGRBP::Connect(SubSh->GetReturnValuePin(), SetShCd->FindPin(TEXT("DrunkenShoutCoolDown")));
            DGRBP::Exec(BrSh, SetShCd, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* ShLt0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_FloatFloat"), 3880, 3060);
            DGRBP::Connect(SubSh->GetReturnValuePin(), ShLt0->FindPin(TEXT("A")));
            ShLt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0.0");
            UK2Node_IfThenElse* BrFireSh = DGRBP::AddBranch(EG, 4080, 2980);
            DGRBP::Exec(SetShCd, BrFireSh);
            DGRBP::Connect(ShLt0->GetReturnValuePin(), BrFireSh->GetConditionPin());

            UK2Node_VariableGet* GetComm = DGRBP::AddVarGet(EG, TEXT("CommunicationComponent"), 4280, 3080, APlayerCharacter::StaticClass());
            DGRBP::Connect(GetChar->FindPin(TEXT("Character")), GetComm->FindPin(UEdGraphSchema_K2::PN_Self));
            UK2Node_CallFunction* Shout = DGRBP::AddCall(EG, UCommunicationComponent::StaticClass(), TEXT("ShoutCustom"), 4500, 2980);
            DGRBP::Connect(GetComm->FindPin(TEXT("CommunicationComponent")), Shout->FindPin(UEdGraphSchema_K2::PN_Self));
            Shout->FindPin(TEXT("NewShout"))->DefaultObject = DrunkShout;
            DGRBP::Exec(BrFireSh, Shout, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetMin = DGRBP::AddVarGet(EG, TEXT("ShoutCooldownMin"), 4500, 3100);
            UK2Node_VariableGet* GetMax = DGRBP::AddVarGet(EG, TEXT("ShoutCooldownMax"), 4500, 3160);
            UK2Node_CallFunction* RandSh = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), 4720, 3100);
            DGRBP::Connect(GetMin->FindPin(TEXT("ShoutCooldownMin")), RandSh->FindPin(TEXT("Min")));
            DGRBP::Connect(GetMax->FindPin(TEXT("ShoutCooldownMax")), RandSh->FindPin(TEXT("Max")));

            UK2Node_VariableSet* ResetSh = DGRBP::AddVarSet(EG, TEXT("DrunkenShoutCoolDown"), 4940, 2980);
            DGRBP::Connect(RandSh->GetReturnValuePin(), ResetSh->FindPin(TEXT("DrunkenShoutCoolDown")));
            DGRBP::Exec(Shout, ResetSh);
        }

        // Seq[4]: DrunkEffectCoolDown randomizer (when bAtDGRCounter==true, lock IgnoreMovement=true, IgnorePitch=false, IgnoreYaw=false)
        {
            UK2Node_CallFunction* RandLim = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), 2480, 3260);
            RandLim->FindPin(TEXT("Min"))->DefaultValue = TEXT("-2.0");
            RandLim->FindPin(TEXT("Max"))->DefaultValue = TEXT("-4.0");
            UK2Node_VariableGet* GetCd2 = DGRBP::AddVarGet(EG, TEXT("DrunkEffectCoolDown"), 2480, 3200);
            UK2Node_CallFunction* CdLeRand = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("LessEqual_FloatFloat"), 2700, 3220);
            DGRBP::Connect(GetCd2->FindPin(TEXT("DrunkEffectCoolDown")), CdLeRand->FindPin(TEXT("A")));
            DGRBP::Connect(RandLim->GetReturnValuePin(), CdLeRand->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrRoll = DGRBP::AddBranch(EG, 2920, 3200);
            DGRBP::Exec(Seq, BrRoll, TEXT("then_4"));
            DGRBP::Connect(CdLeRand->GetReturnValuePin(), BrRoll->GetConditionPin());

            UK2Node_VariableSet* ResetCd = DGRBP::AddVarSet(EG, TEXT("DrunkEffectCoolDown"), 3140, 3200);
            ResetCd->FindPin(TEXT("DrunkEffectCoolDown"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrRoll, ResetCd, UEdGraphSchema_K2::PN_Then);

            UK2Node_VariableGet* GetAtC = DGRBP::AddVarGet(EG, TEXT("bAtDGRCounter"), 3360, 3280);
            UK2Node_IfThenElse* BrAtC = DGRBP::AddBranch(EG, 3540, 3200);
            DGRBP::Exec(ResetCd, BrAtC);
            DGRBP::Connect(GetAtC->FindPin(TEXT("bAtDGRCounter")), BrAtC->GetConditionPin());

            // True (at DGR counter): IgnoreMovement=true, IgnorePitch=false, IgnoreYaw=false
            UK2Node_VariableSet* C_IgnM = DGRBP::AddVarSet(EG, TEXT("IgnoreMovement"), 3780, 3140);
            C_IgnM->FindPin(TEXT("IgnoreMovement"))->DefaultValue = TEXT("true");
            UK2Node_VariableSet* C_IgnP = DGRBP::AddVarSet(EG, TEXT("IgnorePitch"), 4020, 3140);
            C_IgnP->FindPin(TEXT("IgnorePitch"))->DefaultValue = TEXT("false");
            UK2Node_VariableSet* C_IgnY = DGRBP::AddVarSet(EG, TEXT("IgnoreYaw"), 4260, 3140);
            C_IgnY->FindPin(TEXT("IgnoreYaw"))->DefaultValue = TEXT("false");
            DGRBP::Exec(BrAtC, C_IgnM, UEdGraphSchema_K2::PN_Then);
            DGRBP::Exec(C_IgnM, C_IgnP);
            DGRBP::Exec(C_IgnP, C_IgnY);

            // False (vanilla): RandomBoolWithWeight(0.5) for IgnoreMovement & IgnorePitch, IgnoreYaw=false
            UK2Node_CallFunction* RandM = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("RandomBoolWithWeight"), 3780, 3340);
            RandM->FindPin(TEXT("Weight"))->DefaultValue = TEXT("0.5");
            UK2Node_VariableSet* V_IgnM = DGRBP::AddVarSet(EG, TEXT("IgnoreMovement"), 4020, 3280);
            DGRBP::Connect(RandM->GetReturnValuePin(), V_IgnM->FindPin(TEXT("IgnoreMovement")));

            UK2Node_CallFunction* RandP = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("RandomBoolWithWeight"), 4260, 3340);
            RandP->FindPin(TEXT("Weight"))->DefaultValue = TEXT("0.5");
            UK2Node_VariableSet* V_IgnP = DGRBP::AddVarSet(EG, TEXT("IgnorePitch"), 4500, 3280);
            DGRBP::Connect(RandP->GetReturnValuePin(), V_IgnP->FindPin(TEXT("IgnorePitch")));

            UK2Node_VariableSet* V_IgnY = DGRBP::AddVarSet(EG, TEXT("IgnoreYaw"), 4740, 3280);
            V_IgnY->FindPin(TEXT("IgnoreYaw"))->DefaultValue = TEXT("false");

            DGRBP::Exec(BrAtC, V_IgnM, UEdGraphSchema_K2::PN_Else);
            DGRBP::Exec(V_IgnM, V_IgnP);
            DGRBP::Exec(V_IgnP, V_IgnY);
        }
    }

    // 6i. ReceiveBeginPlay (Authority): bind OnIntoxicationChanged -> HandleDGRIntoxicationChanged
    {
        UK2Node_Event* EvBP = DGRBP::AddEventNode(EG, UActorComponent::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 2900);
        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("HasAuthority"), 240, 2980);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(EG, 440, 2900);
        DGRBP::Exec(EvBP, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_AddDelegate* BindDel = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 720, 2900);
        BindDel->SetFromProperty(
            UCharacterIntoxicationComponent::StaticClass()->FindPropertyByName(TEXT("OnIntoxicationChanged")),
            false, UCharacterIntoxicationComponent::StaticClass());
        BindDel->AllocateDefaultPins();

        UK2Node_CreateDelegate* MakeDel = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 480, 3040);
        MakeDel->SetFunction(TEXT("HandleDGRIntoxicationChanged"));
        MakeDel->AllocateDefaultPins();
        DGRBP::Connect(MakeDel->FindPin(TEXT("OutputDelegate")), BindDel->FindPin(TEXT("Delegate")));
        DGRBP::Exec(BrAuth, BindDel, UEdGraphSchema_K2::PN_Then);
    }

    // 6j. HandleDGRIntoxicationChanged(Player, Progress):
    //     NewPct = GetExactIntoxicationPct() (reads FLerpingPercent::TargetPercent directly)
    //     Natural DRG sobering drops TargetPercent by strictly 1 (-1% / 24s) to a non-zero value
    //     (minimum non-zero DGR alcohol at max AlcoholMax=57 is 2% -> 1%), whereas ClearIntoxication() sets 0.
    //     If (bAtDGRCounter && !bIsDGRSyncInProgress && NewPct > 0 && (DGRLastKnownPct - NewPct) == 1):
    //         bIsDGRSyncInProgress = true; bUseDGRSyncOverride = true; OverrideNextAlcoholPct = 1;
    //         Consume(DGRSyncDrinkAsset);
    //         bUseDGRSyncOverride = false; bIsDGRSyncInProgress = false;
    //     Else:
    //         DGRLastKnownPct = NewPct
    {
        UK2Node_CallFunction* NewPct = DGRBP::AddSelfCall(EG, TEXT("GetExactIntoxicationPct"), 320, 3300);
        UEdGraphPin* NewPctPin = NewPct->FindPin(TEXT("Percent"));

        UK2Node_VariableGet* GetAtC = DGRBP::AddVarGet(EG, TEXT("bAtDGRCounter"), 560, 3400);
        UK2Node_VariableGet* GetInSync = DGRBP::AddVarGet(EG, TEXT("bIsDGRSyncInProgress"), 560, 3460);
        UK2Node_CallFunction* NotSync = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 760, 3460);
        DGRBP::Connect(GetInSync->FindPin(TEXT("bIsDGRSyncInProgress")), NotSync->FindPin(TEXT("A")));

        UK2Node_CallFunction* GtZero = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 560, 3540);
        DGRBP::Connect(NewPctPin, GtZero->FindPin(TEXT("A")));
        GtZero->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_VariableGet* GetLast = DGRBP::AddVarGet(EG, TEXT("DGRLastKnownPct"), 560, 3620);
        UK2Node_CallFunction* Diff = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 760, 3600);
        DGRBP::Connect(GetLast->FindPin(TEXT("DGRLastKnownPct")), Diff->FindPin(TEXT("A")));
        DGRBP::Connect(NewPctPin, Diff->FindPin(TEXT("B")));

        UK2Node_CallFunction* IsOne = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"), 940, 3600);
        DGRBP::Connect(Diff->GetReturnValuePin(), IsOne->FindPin(TEXT("A")));
        IsOne->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* And1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 960, 3420);
        DGRBP::Connect(GetAtC->FindPin(TEXT("bAtDGRCounter")), And1->FindPin(TEXT("A")));
        DGRBP::Connect(NotSync->GetReturnValuePin(), And1->FindPin(TEXT("B")));

        UK2Node_CallFunction* And2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1140, 3540);
        DGRBP::Connect(GtZero->GetReturnValuePin(), And2->FindPin(TEXT("A")));
        DGRBP::Connect(IsOne->GetReturnValuePin(), And2->FindPin(TEXT("B")));

        UK2Node_CallFunction* And3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1320, 3460);
        DGRBP::Connect(And1->GetReturnValuePin(), And3->FindPin(TEXT("A")));
        DGRBP::Connect(And2->GetReturnValuePin(), And3->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrFreeze = DGRBP::AddBranch(EG, 1520, 3200);
        DGRBP::Exec(EvIntoxChanged, BrFreeze);
        DGRBP::Connect(And3->GetReturnValuePin(), BrFreeze->GetConditionPin());

        // True: compensate strictly +1% natural sobering drop
        UK2Node_VariableSet* SetSync1 = DGRBP::AddVarSet(EG, TEXT("bIsDGRSyncInProgress"), 1760, 3140);
        SetSync1->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetOvr1 = DGRBP::AddVarSet(EG, TEXT("bUseDGRSyncOverride"), 2020, 3140);
        SetOvr1->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetPct = DGRBP::AddVarSet(EG, TEXT("OverrideNextAlcoholPct"), 2280, 3140);
        SetPct->FindPin(TEXT("OverrideNextAlcoholPct"))->DefaultValue = TEXT("1");

        UK2Node_VariableGet* GetAsset = DGRBP::AddVarGet(EG, TEXT("DGRSyncDrinkAsset"), 2320, 3260);
        UK2Node_CallFunction* CallConsume = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), 2560, 3140);
        DGRBP::Connect(GetAsset->FindPin(TEXT("DGRSyncDrinkAsset")), CallConsume->FindPin(TEXT("Drinkable")));

        UK2Node_VariableSet* SetOvr0 = DGRBP::AddVarSet(EG, TEXT("bUseDGRSyncOverride"), 2820, 3140);
        SetOvr0->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetSync0 = DGRBP::AddVarSet(EG, TEXT("bIsDGRSyncInProgress"), 3080, 3140);
        SetSync0->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("false");

        DGRBP::Exec(BrFreeze, SetSync1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSync1, SetOvr1);
        DGRBP::Exec(SetOvr1, SetPct);
        DGRBP::Exec(SetPct, CallConsume);
        DGRBP::Exec(CallConsume, SetOvr0);
        DGRBP::Exec(SetOvr0, SetSync0);

        // False: Branch B — anti-cheese guard during active DGR round:
        // If !bIsDGRSyncInProgress && bDGRRoundActive && DGRLastKnownPct > 0 && DGRLastKnownPct < 100 && (DGRLastKnownPct - NewPct) > 1
        // restore DGRLastKnownPct atomically via Consume(DGRSyncDrinkAsset) so Leaf Lover's / abrupt drop cannot cheese intoxication!
        UK2Node_VariableGet* GetRA = DGRBP::AddVarGet(EG, TEXT("bDGRRoundActive"), 1560, 3520);
        UK2Node_CallFunction* LastGt0 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1560, 3580);
        DGRBP::Connect(GetLast->FindPin(TEXT("DGRLastKnownPct")), LastGt0->FindPin(TEXT("A"))); LastGt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* LastLt100 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1560, 3640);
        DGRBP::Connect(GetLast->FindPin(TEXT("DGRLastKnownPct")), LastLt100->FindPin(TEXT("A"))); LastLt100->FindPin(TEXT("B"))->DefaultValue = TEXT("100");
        UK2Node_CallFunction* DropGt1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1560, 3700);
        DGRBP::Connect(Diff->GetReturnValuePin(), DropGt1->FindPin(TEXT("A"))); DropGt1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* B1 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1740, 3520);
        DGRBP::Connect(NotSync->GetReturnValuePin(), B1->FindPin(TEXT("A"))); DGRBP::Connect(GetRA->FindPin(TEXT("bDGRRoundActive")), B1->FindPin(TEXT("B")));
        UK2Node_CallFunction* B2 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1740, 3600);
        DGRBP::Connect(LastGt0->GetReturnValuePin(), B2->FindPin(TEXT("A"))); DGRBP::Connect(LastLt100->GetReturnValuePin(), B2->FindPin(TEXT("B")));
        UK2Node_CallFunction* B3 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 1900, 3560);
        DGRBP::Connect(B1->GetReturnValuePin(), B3->FindPin(TEXT("A"))); DGRBP::Connect(B2->GetReturnValuePin(), B3->FindPin(TEXT("B")));
        UK2Node_CallFunction* B4 = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 2060, 3620);
        DGRBP::Connect(B3->GetReturnValuePin(), B4->FindPin(TEXT("A"))); DGRBP::Connect(DropGt1->GetReturnValuePin(), B4->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrRevert = DGRBP::AddBranch(EG, 1760, 3420);
        DGRBP::Exec(BrFreeze, BrRevert, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(B4->GetReturnValuePin(), BrRevert->GetConditionPin());

        UK2Node_VariableSet* RS1 = DGRBP::AddVarSet(EG, TEXT("bIsDGRSyncInProgress"), 1980, 3360);
        RS1->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* RO1 = DGRBP::AddVarSet(EG, TEXT("bUseDGRSyncOverride"), 2220, 3360);
        RO1->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* RPct = DGRBP::AddVarSet(EG, TEXT("OverrideNextAlcoholPct"), 2460, 3360);
        DGRBP::Connect(Diff->GetReturnValuePin(), RPct->FindPin(TEXT("OverrideNextAlcoholPct")));
        UK2Node_CallFunction* RCons = DGRBP::AddCall(EG, UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), 2720, 3360);
        DGRBP::Connect(GetAsset->FindPin(TEXT("DGRSyncDrinkAsset")), RCons->FindPin(TEXT("Drinkable")));
        UK2Node_VariableSet* RO0 = DGRBP::AddVarSet(EG, TEXT("bUseDGRSyncOverride"), 2980, 3360);
        RO0->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* RS0 = DGRBP::AddVarSet(EG, TEXT("bIsDGRSyncInProgress"), 3220, 3360);
        RS0->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrRevert, RS1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(RS1, RO1); DGRBP::Exec(RO1, RPct); DGRBP::Exec(RPct, RCons);
        DGRBP::Exec(RCons, RO0); DGRBP::Exec(RO0, RS0);

        // Normal: update DGRLastKnownPct = NewPct
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(EG, TEXT("DGRLastKnownPct"), 1980, 3660);
        DGRBP::Connect(NewPctPin, SetLast->FindPin(TEXT("DGRLastKnownPct")));
        DGRBP::Exec(BrRevert, SetLast, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 7. RepNotify: OnRep_bAtDGRCounter()
    //    When true:  IgnoreMovement=true, IgnoreYaw=false, IgnorePitch=false,
    //                DrunkenYawNoiseStrength=0.125, DrunkenPitchNoiseStrength=0.125,
    //                BeginShoutIntoxicationLimit=2.0
    //    When false: DrunkenYawNoiseStrength=0.5, DrunkenPitchNoiseStrength=0.5,
    //                BeginShoutIntoxicationLimit=0.5
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_bAtDGRCounter"), Entry, OutErr);
        if (!G) return nullptr;
        UK2Node_VariableGet* GetAtC = DGRBP::AddVarGet(G, TEXT("bAtDGRCounter"), 160, 120);
        UK2Node_IfThenElse* BrAtC = DGRBP::AddBranch(G, 360, 0);
        DGRBP::Exec(Entry, BrAtC);
        DGRBP::Connect(GetAtC->FindPin(TEXT("bAtDGRCounter")), BrAtC->GetConditionPin());

        // True branch (counter seated)
        UK2Node_VariableSet* T_IgnM = DGRBP::AddVarSet(G, TEXT("IgnoreMovement"), 600, -100);
        T_IgnM->FindPin(TEXT("IgnoreMovement"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* T_IgnY = DGRBP::AddVarSet(G, TEXT("IgnoreYaw"), 840, -100);
        T_IgnY->FindPin(TEXT("IgnoreYaw"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* T_IgnP = DGRBP::AddVarSet(G, TEXT("IgnorePitch"), 1080, -100);
        T_IgnP->FindPin(TEXT("IgnorePitch"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* T_Yaw = DGRBP::AddVarSet(G, TEXT("DrunkenYawNoiseStrength"), 1320, -100);
        T_Yaw->FindPin(TEXT("DrunkenYawNoiseStrength"))->DefaultValue = TEXT("0.125");
        UK2Node_VariableSet* T_Pitch = DGRBP::AddVarSet(G, TEXT("DrunkenPitchNoiseStrength"), 1600, -100);
        T_Pitch->FindPin(TEXT("DrunkenPitchNoiseStrength"))->DefaultValue = TEXT("0.125");
        UK2Node_VariableSet* T_Shout = DGRBP::AddVarSet(G, TEXT("BeginShoutIntoxicationLimit"), 1880, -100);
        T_Shout->FindPin(TEXT("BeginShoutIntoxicationLimit"))->DefaultValue = TEXT("2.0");

        DGRBP::Exec(BrAtC, T_IgnM, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(T_IgnM, T_IgnY);
        DGRBP::Exec(T_IgnY, T_IgnP);
        DGRBP::Exec(T_IgnP, T_Yaw);
        DGRBP::Exec(T_Yaw, T_Pitch);
        DGRBP::Exec(T_Pitch, T_Shout);

        // False branch (vanilla restored: also reset IgnoreMovement=false so vanilla drunk walking stagger resumes!)
        UK2Node_VariableSet* F_IgnM = DGRBP::AddVarSet(G, TEXT("IgnoreMovement"), 360, 140);
        F_IgnM->FindPin(TEXT("IgnoreMovement"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* F_Yaw = DGRBP::AddVarSet(G, TEXT("DrunkenYawNoiseStrength"), 600, 140);
        F_Yaw->FindPin(TEXT("DrunkenYawNoiseStrength"))->DefaultValue = TEXT("0.5");
        UK2Node_VariableSet* F_Pitch = DGRBP::AddVarSet(G, TEXT("DrunkenPitchNoiseStrength"), 880, 140);
        F_Pitch->FindPin(TEXT("DrunkenPitchNoiseStrength"))->DefaultValue = TEXT("0.5");
        UK2Node_VariableSet* F_Shout = DGRBP::AddVarSet(G, TEXT("BeginShoutIntoxicationLimit"), 1160, 140);
        F_Shout->FindPin(TEXT("BeginShoutIntoxicationLimit"))->DefaultValue = TEXT("0.5");

        DGRBP::Exec(BrAtC, F_IgnM, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(F_IgnM, F_Yaw);
        DGRBP::Exec(F_Yaw, F_Pitch);
        DGRBP::Exec(F_Pitch, F_Shout);
    }

    // -----------------------------------------------------------------------
    // 8. Function: SetDGRCounterMode(bInAtCounter)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetDGRCounterMode"), Entry);
        UEdGraphPin* InAtC = Entry->CreateUserDefinedPin(
            TEXT("bInAtCounter"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableSet* SetAtC = DGRBP::AddVarSet(G, TEXT("bAtDGRCounter"), 240, 0);
        DGRBP::Connect(InAtC, SetAtC->FindPin(TEXT("bAtDGRCounter")));
        UK2Node_CallFunction* CallRep = DGRBP::AddSelfCall(G, TEXT("OnRep_bAtDGRCounter"), 500, 0);

        UK2Node_CallFunction* GetExact = DGRBP::AddSelfCall(G, TEXT("GetExactIntoxicationPct"), 760, 140);

        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("DGRLastKnownPct"), 1060, 0);
        DGRBP::Connect(GetExact->FindPin(TEXT("Percent")), SetLast->FindPin(TEXT("DGRLastKnownPct")));

        DGRBP::Exec(Entry, SetAtC);
        DGRBP::Exec(SetAtC, CallRep);
        DGRBP::Exec(CallRep, SetLast);
    }

    // -----------------------------------------------------------------------
    // 8b. Function: SetDGRRoundActive(bInActive)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetDGRRoundActive"), Entry);
        UEdGraphPin* InAct = Entry->CreateUserDefinedPin(
            TEXT("bInActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);
        UK2Node_VariableSet* SetAct = DGRBP::AddVarSet(G, TEXT("bDGRRoundActive"), 220, 0);
        DGRBP::Connect(InAct, SetAct->FindPin(TEXT("bDGRRoundActive")));
        UK2Node_CallFunction* GetExact = DGRBP::AddSelfCall(G, TEXT("GetExactIntoxicationPct"), 440, 140);
        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("DGRLastKnownPct"), 680, 0);
        DGRBP::Connect(GetExact->FindPin(TEXT("Percent")), SetLast->FindPin(TEXT("DGRLastKnownPct")));
        DGRBP::Exec(Entry, SetAct);
        DGRBP::Exec(SetAct, SetLast);
    }

    // -----------------------------------------------------------------------
    // 9. Function: SyncDGRAlcohol(CurrentAlcohol, AlcoholMax, bIsBust) -> int32 AppliedTargetPct
    //    Atomic Consume(DA_DGR_SyncAlcohol) with bIsDGRSyncInProgress / bUseDGRSyncOverride
    //    Non-bust: Clamp(Round((float(CurrentAlcohol) / Max(1, AlcoholMax)) * 100.0), 0, 99)
    //    Bust:     100
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncDGRAlcohol"), Entry);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InBust = Entry->CreateUserDefinedPin(TEXT("bIsBust"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        DGRBP::AddLocalVariable(BP, G, TEXT("L_TargetPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(BP, G, TEXT("L_Delta"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* EffMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 240, 140);
        DGRBP::Connect(InMax, EffMax->FindPin(TEXT("A")));
        EffMax->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        // NOTE (Bug #7): Do NOT overwrite DGRPlayerAlcoholMax with penalized EffMax here!
        // DGRPlayerAlcoholMax holds the unpenalized BASE limit (for Variant A beer scaling & Iron Will/Wake99)
        // and is updated exclusively via SetDGRBaseAlcoholMax().

        // Compute non-bust TargetPct = Clamp(Round((float(InAlc) / float(EffMax)) * 100.0), 0, 99)
        UK2Node_CallFunction* AlcF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 440, 220);
        DGRBP::Connect(InAlc, AlcF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 440, 300);
        DGRBP::Connect(EffMax->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* Div = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 640, 240);
        DGRBP::Connect(AlcF->GetReturnValuePin(), Div->FindPin(TEXT("A")));
        DGRBP::Connect(MaxF->GetReturnValuePin(), Div->FindPin(TEXT("B")));
        UK2Node_CallFunction* Mul100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 820, 240);
        DGRBP::Connect(Div->GetReturnValuePin(), Mul100->FindPin(TEXT("A")));
        Mul100->FindPin(TEXT("B"))->DefaultValue = TEXT("100.0");
        UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), 1000, 240);
        DGRBP::Connect(Mul100->GetReturnValuePin(), Rnd->FindPin(TEXT("A")));
        UK2Node_CallFunction* Clmp99 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 1180, 240);
        DGRBP::Connect(Rnd->GetReturnValuePin(), Clmp99->FindPin(TEXT("Value")));
        Clmp99->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        Clmp99->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");

        UK2Node_CallFunction* SelTgt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1380, 200);
        SelTgt->FindPin(TEXT("A"))->DefaultValue = TEXT("100");
        DGRBP::Connect(Clmp99->GetReturnValuePin(), SelTgt->FindPin(TEXT("B")));
        DGRBP::Connect(InBust, SelTgt->FindPin(TEXT("bPickA")));

        UK2Node_VariableSet* SetLTgt = DGRBP::AddLocalVarSet(G, G, TEXT("L_TargetPct"), 1580, 0);
        DGRBP::Connect(SelTgt->GetReturnValuePin(), SetLTgt->FindPin(TEXT("L_TargetPct")));
        DGRBP::Exec(Entry, SetLTgt);

        UK2Node_VariableSet* SetLast = DGRBP::AddVarSet(G, TEXT("DGRLastKnownPct"), 1840, 0);
        DGRBP::Connect(SelTgt->GetReturnValuePin(), SetLast->FindPin(TEXT("DGRLastKnownPct")));
        DGRBP::Exec(SetLTgt, SetLast);

        // CurrentPct = GetExactIntoxicationPct() (FLerpingPercent::TargetPercent, zero lerp lag)
        UK2Node_CallFunction* CurExact = DGRBP::AddSelfCall(G, TEXT("GetExactIntoxicationPct"), 2040, 340);

        UK2Node_VariableGet* GetLTgt = DGRBP::AddLocalVarGet(G, G, TEXT("L_TargetPct"), 2160, 240);
        UK2Node_CallFunction* SubDelta = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 2360, 280);
        DGRBP::Connect(GetLTgt->FindPin(TEXT("L_TargetPct")), SubDelta->FindPin(TEXT("A")));
        DGRBP::Connect(CurExact->FindPin(TEXT("Percent")), SubDelta->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetLDelta = DGRBP::AddLocalVarSet(G, G, TEXT("L_Delta"), 2560, 0);
        DGRBP::Connect(SubDelta->GetReturnValuePin(), SetLDelta->FindPin(TEXT("L_Delta")));
        DGRBP::Exec(SetLast, SetLDelta);

        UK2Node_CallFunction* DeltaNeq0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 2760, 140);
        DGRBP::Connect(SubDelta->GetReturnValuePin(), DeltaNeq0->FindPin(TEXT("A")));
        DeltaNeq0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_IfThenElse* BrDelta = DGRBP::AddBranch(G, 2960, 0);
        DGRBP::Exec(SetLDelta, BrDelta);
        DGRBP::Connect(DeltaNeq0->GetReturnValuePin(), BrDelta->GetConditionPin());

        // True: atomic Consume(DGRSyncDrinkAsset)
        UK2Node_VariableSet* SetSync1 = DGRBP::AddVarSet(G, TEXT("bIsDGRSyncInProgress"), 3200, -100);
        SetSync1->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("true");
        UK2Node_VariableSet* SetOvr1 = DGRBP::AddVarSet(G, TEXT("bUseDGRSyncOverride"), 3460, -100);
        SetOvr1->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("true");

        UK2Node_VariableGet* GetLDelta = DGRBP::AddLocalVarGet(G, G, TEXT("L_Delta"), 3500, 40);
        UK2Node_VariableSet* SetOvrPct = DGRBP::AddVarSet(G, TEXT("OverrideNextAlcoholPct"), 3720, -100);
        DGRBP::Connect(GetLDelta->FindPin(TEXT("L_Delta")), SetOvrPct->FindPin(TEXT("OverrideNextAlcoholPct")));

        UK2Node_VariableGet* GetAsset = DGRBP::AddVarGet(G, TEXT("DGRSyncDrinkAsset"), 3760, 40);
        UK2Node_CallFunction* CallConsume = DGRBP::AddCall(G, UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), 4000, -100);
        DGRBP::Connect(GetAsset->FindPin(TEXT("DGRSyncDrinkAsset")), CallConsume->FindPin(TEXT("Drinkable")));

        UK2Node_VariableSet* SetOvr0 = DGRBP::AddVarSet(G, TEXT("bUseDGRSyncOverride"), 4260, -100);
        SetOvr0->FindPin(TEXT("bUseDGRSyncOverride"))->DefaultValue = TEXT("false");
        UK2Node_VariableSet* SetSync0 = DGRBP::AddVarSet(G, TEXT("bIsDGRSyncInProgress"), 4520, -100);
        SetSync0->FindPin(TEXT("bIsDGRSyncInProgress"))->DefaultValue = TEXT("false");

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 4820, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutTgt = Res->CreateUserDefinedPin(TEXT("AppliedTargetPct"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        UK2Node_VariableGet* GetLTgtOut = DGRBP::AddLocalVarGet(G, G, TEXT("L_TargetPct"), 4600, 120);
        DGRBP::Connect(GetLTgtOut->FindPin(TEXT("L_TargetPct")), OutTgt);

        DGRBP::Exec(BrDelta, SetSync1, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetSync1, SetOvr1);
        DGRBP::Exec(SetOvr1, SetOvrPct);
        DGRBP::Exec(SetOvrPct, CallConsume);
        DGRBP::Exec(CallConsume, SetOvr0);
        DGRBP::Exec(SetOvr0, SetSync0);
        DGRBP::Exec(SetSync0, Res);
        DGRBP::Exec(BrDelta, Res, UEdGraphSchema_K2::PN_Else);
    }

    // -----------------------------------------------------------------------
    // 10. Pure function: CalcSyncedCurrentAlcohol(AlcoholMax) -> int32 CurrentAlcohol
    //     Clamp(Round((float(GetExactIntoxicationPct()) / 100.0) * float(Max(1, AlcoholMax))), 0, Max(1, AlcoholMax))
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("CalcSyncedCurrentAlcohol"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("AlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* EffMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 220, 80);
        DGRBP::Connect(InMax, EffMax->FindPin(TEXT("A")));
        EffMax->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 420, 80);
        DGRBP::Connect(EffMax->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));

        UK2Node_CallFunction* GetExact = DGRBP::AddSelfCall(G, TEXT("GetExactIntoxicationPct"), 220, -40);
        UK2Node_CallFunction* ExactF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 420, -40);
        DGRBP::Connect(GetExact->FindPin(TEXT("Percent")), ExactF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* Div100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_FloatFloat"), 600, -40);
        DGRBP::Connect(ExactF->GetReturnValuePin(), Div100->FindPin(TEXT("A")));
        Div100->FindPin(TEXT("B"))->DefaultValue = TEXT("100.0");

        UK2Node_CallFunction* Mul = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 780, 40);
        DGRBP::Connect(Div100->GetReturnValuePin(), Mul->FindPin(TEXT("A")));
        DGRBP::Connect(MaxF->GetReturnValuePin(), Mul->FindPin(TEXT("B")));

        UK2Node_CallFunction* Rnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Round"), 960, 40);
        DGRBP::Connect(Mul->GetReturnValuePin(), Rnd->FindPin(TEXT("A")));

        // Bug #7 fix: when DRG IntoxPct < 100, never round 99% up to AlcoholMax (which would instant-bust!).
        UK2Node_CallFunction* IsLt100 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 960, -80);
        DGRBP::Connect(GetExact->FindPin(TEXT("Percent")), IsLt100->FindPin(TEXT("A")));
        IsLt100->FindPin(TEXT("B"))->DefaultValue = TEXT("100");
        UK2Node_CallFunction* MaxMinus1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), 960, 140);
        DGRBP::Connect(EffMax->GetReturnValuePin(), MaxMinus1->FindPin(TEXT("A")));
        MaxMinus1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_CallFunction* SafeCap = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 1080, 140);
        DGRBP::Connect(MaxMinus1->GetReturnValuePin(), SafeCap->FindPin(TEXT("A")));
        SafeCap->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* UpperLim = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1140, -20);
        DGRBP::Connect(IsLt100->GetReturnValuePin(), UpperLim->FindPin(TEXT("bPickA")));
        DGRBP::Connect(SafeCap->GetReturnValuePin(), UpperLim->FindPin(TEXT("A")));
        DGRBP::Connect(EffMax->GetReturnValuePin(), UpperLim->FindPin(TEXT("B")));

        UK2Node_CallFunction* Clmp = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 1260, 40);
        DGRBP::Connect(Rnd->GetReturnValuePin(), Clmp->FindPin(TEXT("Value")));
        Clmp->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        DGRBP::Connect(UpperLim->GetReturnValuePin(), Clmp->FindPin(TEXT("Max")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1460, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutAlc = Res->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(Clmp->GetReturnValuePin(), OutAlc);
        DGRBP::Exec(Entry, Res);
    }

    // -----------------------------------------------------------------------
    // 10b. Function: SetDGRBaseAlcoholMax(BaseAlcoholMax) — sets unpenalized base limit for Option A beer scaling
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SetDGRBaseAlcoholMax"), Entry);
        UEdGraphPin* InBase = Entry->CreateUserDefinedPin(TEXT("BaseAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UK2Node_CallFunction* SafeBase = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 220, 120);
        DGRBP::Connect(InBase, SafeBase->FindPin(TEXT("A")));
        SafeBase->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetBase = DGRBP::AddVarSet(G, TEXT("DGRPlayerAlcoholMax"), 420, 0);
        DGRBP::Connect(SafeBase->GetReturnValuePin(), SetBase->FindPin(TEXT("DGRPlayerAlcoholMax")));
        DGRBP::Exec(Entry, SetBase);
    }

    // -----------------------------------------------------------------------
    // 11. Pure function: ClampNonCombatAlcoholReduction(CurrentAlcohol, NewAlcoholMax) -> int32 ClampedAlcohol
    //     SPEC.md §6.1: If CurrentAlcohol >= NewAlcoholMax:
    //       Min(CurrentAlcohol, Max(0, Floor(0.99 * NewAlcoholMax)))
    //     Else: Max(0, CurrentAlcohol)
    // -----------------------------------------------------------------------
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ClampNonCombatAlcoholReduction"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InAlc = Entry->CreateUserDefinedPin(TEXT("CurrentAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InMax = Entry->CreateUserDefinedPin(TEXT("NewAlcoholMax"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* EffMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 220, 120);
        DGRBP::Connect(InMax, EffMax->FindPin(TEXT("A")));
        EffMax->FindPin(TEXT("B"))->DefaultValue = TEXT("1");

        UK2Node_CallFunction* SafeAlc = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 220, 20);
        DGRBP::Connect(InAlc, SafeAlc->FindPin(TEXT("A")));
        SafeAlc->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* GeMax = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), 440, 20);
        DGRBP::Connect(SafeAlc->GetReturnValuePin(), GeMax->FindPin(TEXT("A")));
        DGRBP::Connect(EffMax->GetReturnValuePin(), GeMax->FindPin(TEXT("B")));

        UK2Node_CallFunction* MaxF = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), 440, 140);
        DGRBP::Connect(EffMax->GetReturnValuePin(), MaxF->FindPin(TEXT("InInt")));
        UK2Node_CallFunction* Mul99 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 640, 140);
        DGRBP::Connect(MaxF->GetReturnValuePin(), Mul99->FindPin(TEXT("A")));
        Mul99->FindPin(TEXT("B"))->DefaultValue = TEXT("0.99");
        UK2Node_CallFunction* Flr = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FFloor"), 820, 140);
        DGRBP::Connect(Mul99->GetReturnValuePin(), Flr->FindPin(TEXT("A")));
        UK2Node_CallFunction* CapGe0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Max"), 1000, 140);
        DGRBP::Connect(Flr->GetReturnValuePin(), CapGe0->FindPin(TEXT("A")));
        CapGe0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_CallFunction* MinVal = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Min"), 1180, 140);
        DGRBP::Connect(SafeAlc->GetReturnValuePin(), MinVal->FindPin(TEXT("A")));
        DGRBP::Connect(CapGe0->GetReturnValuePin(), MinVal->FindPin(TEXT("B")));

        UK2Node_CallFunction* Sel = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), 1380, 60);
        DGRBP::Connect(MinVal->GetReturnValuePin(), Sel->FindPin(TEXT("A")));
        DGRBP::Connect(SafeAlc->GetReturnValuePin(), Sel->FindPin(TEXT("B")));
        DGRBP::Connect(GeMax->GetReturnValuePin(), Sel->FindPin(TEXT("bPickA")));

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 1620, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutClmp = Res->CreateUserDefinedPin(TEXT("ClampedAlcohol"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Input);
        DGRBP::Connect(Sel->GetReturnValuePin(), OutClmp);
        DGRBP::Exec(Entry, Res);
    }

    // Compile first so CDO reflects all new properties, then set CDO defaults (SoberingUpCoolDown=24.0 & DGRSyncDrinkAsset)
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    if (UObject* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr) {
        if (FObjectProperty* DrinkProp = CastField<FObjectProperty>(BP->GeneratedClass->FindPropertyByName(TEXT("DGRSyncDrinkAsset")))) {
            DrinkProp->SetObjectPropertyValue_InContainer(CDO, SyncDrinkAsset);
        }
        if (FStructProperty* CdProp = CastField<FStructProperty>(UCharacterIntoxicationComponent::StaticClass()->FindPropertyByName(TEXT("SoberingUpCoolDown")))) {
            void* StructPtr = CdProp->ContainerPtrToValuePtr<void>(CDO);
            if (FFloatProperty* DurProp = CastField<FFloatProperty>(CdProp->Struct->FindPropertyByName(TEXT("CountDownDuration")))) {
                DurProp->SetPropertyValue_InContainer(StructPtr, 24.0f);
            }
        }
        if (FBoolProperty* RepProp = CastField<FBoolProperty>(UActorComponent::StaticClass()->FindPropertyByName(TEXT("bReplicates")))) {
            RepProp->SetPropertyValue_InContainer(CDO, true);
        }
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRIntox
