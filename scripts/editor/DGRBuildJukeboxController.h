#pragma once
#include "DGRBuildDanceTiming.h"

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "EVolumeType.h"
#include "FSDGameUserSettings.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"

namespace DGRJukebox {

// Build BP_DGR_JukeboxController:
// - Single atomic RepNotify MusicStateCode (0 = off, Level*10 + Clamp(Phase,0,2)) prevents cascading RepNotify loads.
// - Respects UFSDGameUserSettings::GetVolume(Music) (SetupDisableJukeboxMusic).
// - Event-driven subscription to UFSDGameUserSettings::OnJukeboxStreamerModeChanged + 1.0s guard timer.
inline UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr) {
    if (!JukeboxStub || !JukeboxStub->GeneratedClass) {
        OutErr = TEXT("Null JukeboxStub passed to BuildJukeboxController");
        return nullptr;
    }

    USoundClass* MusicJukeboxClass = Cast<USoundClass>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("Music_JukeBox"), USoundClass::StaticClass()));
    USoundAttenuation* GenericAtten = Cast<USoundAttenuation>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_JukeboxController"), AActor::StaticClass());
    if (!BP) {
        OutErr = TEXT("Failed to create BP_DGR_JukeboxController");
        return nullptr;
    }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* BgmANode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("BgmAudioA"), RootNode);
    USCS_Node* BgmBNode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("BgmAudioB"), RootNode);

    auto ConfigureBgmAudio = [&](USCS_Node* Node) {
        if (UAudioComponent* AC = Cast<UAudioComponent>(Node->ComponentTemplate)) {
            AC->bAutoActivate = false;
            // Source DGR BGM WAVs are mastered ~15 dB quieter than vanilla DRG Jukebox (-25.8 dB RMS, -16.5 dB peak).
            // Base gain 5.0 (+14 dB) matches vanilla Jukebox loudness; InnerRadius=1600cm covers the full bar counter (995cm from Jukebox) without LPF loss.
            AC->VolumeMultiplier = 5.0f;
            if (MusicJukeboxClass) AC->SoundClassOverride = MusicJukeboxClass;
            if (GenericAtten) AC->AttenuationSettings = GenericAtten;
            AC->bOverrideAttenuation = true;
            AC->AttenuationOverrides.bAttenuate = true;
            AC->AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
            AC->AttenuationOverrides.AttenuationShapeExtents = FVector(1600.0f, 1600.0f, 1600.0f);
            AC->AttenuationOverrides.FalloffDistance = 2600.0f;
            AC->AttenuationOverrides.bAttenuateWithLPF = false;
        }
    };
    ConfigureBgmAudio(BgmANode);
    ConfigureBgmAudio(BgmBNode);

    UClass* JukeboxClass = JukeboxStub->GeneratedClass;

    // Replicated state: single atomic RepNotify MusicStateCode (0 = off, >= 10 = Level*10 + Phase)
    DGRBP::AddVariable(BP, TEXT("MusicStateCode"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);
    DGRBP::AddVariable(BP, TEXT("bDGRMusicActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, false);
    DGRBP::AddVariable(BP, TEXT("ActiveLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, false);
    DGRBP::AddVariable(BP, TEXT("ActiveAlcoholPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, false);

    // Local/diagnostic state
    DGRBP::AddVariable(BP, TEXT("VanillaJukebox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, JukeboxClass));
    DGRBP::AddVariable(BP, TEXT("bUseChannelB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("CurrentTrackPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("bVanillaLocked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("StreamerGuardCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(BP, TEXT("SyncCallCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

    // --- Function: ResolveBgmTrackPath(Level: int32, Phase: int32) -> FString ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ResolveBgmTrackPath"), Entry);
        Entry->AddExtraFlags(FUNC_BlueprintPure);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InPhase = Entry->CreateUserDefinedPin(TEXT("Phase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_FunctionResult* Res = DGRBP::SpawnNode<UK2Node_FunctionResult>(G, 2400, 0);
        if (!Res->FindPin(UEdGraphSchema_K2::PN_Execute)) Res->AllocateDefaultPins();
        UEdGraphPin* OutPath = Res->CreateUserDefinedPin(TEXT("TrackPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Input);

        auto Cmp = [&](UEdGraphPin* A, const TCHAR* Op, int32 Val, int32 X, int32 Y) {
            UK2Node_CallFunction* N = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), Op, X, Y);
            DGRBP::Connect(A, N->FindPin(TEXT("A")));
            N->FindPin(TEXT("B"))->DefaultValue = FString::FromInt(Val);
            return N->GetReturnValuePin();
        };

        UEdGraphPin* Ge5 = Cmp(InLvl, TEXT("GreaterEqual_IntInt"), 5, 220, -200);
        UEdGraphPin* Eq4 = Cmp(InLvl, TEXT("EqualEqual_IntInt"), 4, 220, -100);
        UEdGraphPin* Eq3 = Cmp(InLvl, TEXT("EqualEqual_IntInt"), 3, 220, 0);
        UEdGraphPin* Eq2 = Cmp(InLvl, TEXT("EqualEqual_IntInt"), 2, 220, 100);

        UK2Node_CallFunction* S2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 460, 100);
        S2->FindPin(TEXT("A"))->DefaultValue = TEXT("bgm030");
        S2->FindPin(TEXT("B"))->DefaultValue = TEXT("bgm020");
        DGRBP::Connect(Eq2, S2->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S3 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 680, 0);
        S3->FindPin(TEXT("A"))->DefaultValue = TEXT("bgm040");
        DGRBP::Connect(S2->GetReturnValuePin(), S3->FindPin(TEXT("B")));
        DGRBP::Connect(Eq3, S3->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S4 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 900, -100);
        S4->FindPin(TEXT("A"))->DefaultValue = TEXT("bgm050");
        DGRBP::Connect(S3->GetReturnValuePin(), S4->FindPin(TEXT("B")));
        DGRBP::Connect(Eq4, S4->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* S5 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 1120, -200);
        S5->FindPin(TEXT("A"))->DefaultValue = TEXT("bgm060");
        DGRBP::Connect(S4->GetReturnValuePin(), S5->FindPin(TEXT("B")));
        DGRBP::Connect(Ge5, S5->FindPin(TEXT("bPickA")));

        UEdGraphPin* Ge2P = Cmp(InPhase, TEXT("GreaterEqual_IntInt"), 2, 220, 260);
        UEdGraphPin* Eq1P = Cmp(InPhase, TEXT("EqualEqual_IntInt"), 1, 220, 360);

        UK2Node_CallFunction* P1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 460, 360);
        P1->FindPin(TEXT("A"))->DefaultValue = TEXT("_2");
        P1->FindPin(TEXT("B"))->DefaultValue = TEXT("_1");
        DGRBP::Connect(Eq1P, P1->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* P2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectString"), 680, 260);
        P2->FindPin(TEXT("A"))->DefaultValue = TEXT("_4");
        DGRBP::Connect(P1->GetReturnValuePin(), P2->FindPin(TEXT("B")));
        DGRBP::Connect(Ge2P, P2->FindPin(TEXT("bPickA")));

        UK2Node_CallFunction* Stem = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1380, 0);
        DGRBP::Connect(S5->GetReturnValuePin(), Stem->FindPin(TEXT("A")));
        DGRBP::Connect(P2->GetReturnValuePin(), Stem->FindPin(TEXT("B")));

        UK2Node_CallFunction* C1 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1600, 0);
        C1->FindPin(TEXT("A"))->DefaultValue = TEXT("/Game/DGR_Mod/Audio/BGM/SW_DGR_");
        DGRBP::Connect(Stem->GetReturnValuePin(), C1->FindPin(TEXT("B")));

        UK2Node_CallFunction* C2 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 1820, 0);
        DGRBP::Connect(C1->GetReturnValuePin(), C2->FindPin(TEXT("A")));
        C2->FindPin(TEXT("B"))->DefaultValue = TEXT(".SW_DGR_");

        UK2Node_CallFunction* C3 = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), 2040, 0);
        DGRBP::Connect(C2->GetReturnValuePin(), C3->FindPin(TEXT("A")));
        DGRBP::Connect(Stem->GetReturnValuePin(), C3->FindPin(TEXT("B")));

        DGRBP::Connect(C3->GetReturnValuePin(), OutPath);
        DGRBP::Exec(Entry, Res);
    }

    // --- Function: ApplyVanillaJukeboxLock(bLock: bool) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyVanillaJukeboxLock"), Entry);
        UEdGraphPin* InLock = Entry->CreateUserDefinedPin(TEXT("bLock"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), EGPD_Output);

        UK2Node_VariableGet* GetJB1 = DGRBP::AddVarGet(G, TEXT("VanillaJukebox"), 180, 120);
        UK2Node_CallFunction* ValJB1 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 360, 120);
        DGRBP::Connect(GetJB1->FindPin(TEXT("VanillaJukebox")), ValJB1->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrHasJB = DGRBP::AddBranch(G, 540, 0);
        DGRBP::Exec(Entry, BrHasJB);
        DGRBP::Connect(ValJB1->GetReturnValuePin(), BrHasJB->GetConditionPin());

        UK2Node_CallFunction* FindJB = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), 780, 180);
        FindJB->FindPin(TEXT("ActorClass"))->DefaultObject = JukeboxClass;
        DGRBP::Exec(BrHasJB, FindJB, UEdGraphSchema_K2::PN_Else);

        UK2Node_DynamicCast* CastJB = DGRBP::AddCast(G, JukeboxClass, 1060, 180);
        DGRBP::Connect(FindJB->GetReturnValuePin(), CastJB->GetCastSourcePin());
        DGRBP::Exec(FindJB, CastJB);

        UK2Node_VariableSet* SetJB = DGRBP::AddVarSet(G, TEXT("VanillaJukebox"), 1340, 180);
        DGRBP::Connect(CastJB->GetCastResultPin(), SetJB->FindPin(TEXT("VanillaJukebox")));
        DGRBP::Exec(CastJB, SetJB);

        UK2Node_VariableGet* GetJB2 = DGRBP::AddVarGet(G, TEXT("VanillaJukebox"), 1540, 120);
        UK2Node_CallFunction* ValJB2 = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 1720, 120);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), ValJB2->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrValJB2 = DGRBP::AddBranch(G, 1900, 0);
        DGRBP::Exec(BrHasJB, BrValJB2, UEdGraphSchema_K2::PN_Then);
        DGRBP::Exec(SetJB, BrValJB2);
        DGRBP::Connect(ValJB2->GetReturnValuePin(), BrValJB2->GetConditionPin());

        UK2Node_VariableSet* SetLockVar = DGRBP::AddVarSet(G, TEXT("bVanillaLocked"), 2140, 0);
        DGRBP::Connect(InLock, SetLockVar->FindPin(TEXT("bVanillaLocked")));
        DGRBP::Exec(BrValJB2, SetLockVar, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* NotLock = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2380, 160);
        DGRBP::Connect(InLock, NotLock->FindPin(TEXT("A")));

        UK2Node_VariableGet* GetIU = DGRBP::AddVarGet(G, TEXT("InstantUsable"), 2380, -100, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetIU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCanU = DGRBP::AddCall(G, UInstantUsable::StaticClass(), TEXT("SetCanUse"), 2640, 0);
        DGRBP::Connect(GetIU->FindPin(TEXT("InstantUsable")), SetCanU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NotLock->GetReturnValuePin(), SetCanU->FindPin(TEXT("CanUse")));
        DGRBP::Exec(SetLockVar, SetCanU);

        UK2Node_VariableGet* GetDS = DGRBP::AddVarGet(G, TEXT("DanceSphere"), 2900, -100, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetDS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrLock = DGRBP::AddBranch(G, 3140, 0);
        DGRBP::Exec(SetCanU, BrLock);
        DGRBP::Connect(InLock, BrLock->GetConditionPin());

        // Lock == true: disable dance sphere overlaps & collision + stop vanilla jukebox
        UK2Node_CallFunction* GenOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetGenerateOverlapEvents"), 3420, -100);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), GenOff->FindPin(UEdGraphSchema_K2::PN_Self));
        GenOff->FindPin(TEXT("bInGenerateOverlapEvents"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrLock, GenOff, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* ColOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 3720, -100);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), ColOff->FindPin(UEdGraphSchema_K2::PN_Self));
        ColOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
        DGRBP::Exec(GenOff, ColOff);

        UK2Node_VariableGet* GetCue = DGRBP::AddVarGet(G, TEXT("JukeBox_Random_Cue"), 3960, -220, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetCue->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* StopCue = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("Stop"), 4040, -100);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), StopCue->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(ColOff, StopCue);

        UK2Node_CallFunction* HasAuth = DGRBP::AddCall(G, AActor::StaticClass(), TEXT("HasAuthority"), 4260, 0);
        UK2Node_IfThenElse* BrAuth = DGRBP::AddBranch(G, 4440, -100);
        DGRBP::Exec(StopCue, BrAuth);
        DGRBP::Connect(HasAuth->GetReturnValuePin(), BrAuth->GetConditionPin());

        UK2Node_CallFunction* CallStopJB = DGRBP::AddCall(G, JukeboxClass, TEXT("StopJukebox"), 4680, -100);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), CallStopJB->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrAuth, CallStopJB, UEdGraphSchema_K2::PN_Then);

        // Lock == false: UNCONDITIONALLY re-enable DanceSphere overlap events so vanilla BP_JukeBox::UpdateCurrentMusic
        // can re-enable dancing whenever a player turns the Jukebox on; set CollisionEnabled=QueryOnly iff vanilla music is currently playing.
        UK2Node_CallFunction* CuePlay = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("IsPlaying"), 3360, 260);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), CuePlay->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_VariableGet* GetIdxU = DGRBP::AddVarGet(G, TEXT("MusicIndex"), 3360, 340, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetIdxU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IdxOn = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 3560, 340);
        DGRBP::Connect(GetIdxU->FindPin(TEXT("MusicIndex")), IdxOn->FindPin(TEXT("A")));
        IdxOn->FindPin(TEXT("B"))->DefaultValue = TEXT("-1");
        UK2Node_CallFunction* MusicOn = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 3740, 280);
        DGRBP::Connect(CuePlay->GetReturnValuePin(), MusicOn->FindPin(TEXT("A")));
        DGRBP::Connect(IdxOn->GetReturnValuePin(), MusicOn->FindPin(TEXT("B")));

        UK2Node_CallFunction* SetGenOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetGenerateOverlapEvents"), 3460, 140);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), SetGenOn->FindPin(UEdGraphSchema_K2::PN_Self));
        SetGenOn->FindPin(TEXT("bInGenerateOverlapEvents"))->DefaultValue = TEXT("true");
        DGRBP::Exec(BrLock, SetGenOn, UEdGraphSchema_K2::PN_Else);

        UK2Node_IfThenElse* BrMusOn = DGRBP::AddBranch(G, 3760, 140);
        DGRBP::Exec(SetGenOn, BrMusOn);
        DGRBP::Connect(MusicOn->GetReturnValuePin(), BrMusOn->GetConditionPin());

        UK2Node_CallFunction* ColOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 4020, 80);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), ColOn->FindPin(UEdGraphSchema_K2::PN_Self));
        ColOn->FindPin(TEXT("NewType"))->DefaultValue = TEXT("QueryOnly");
        DGRBP::Exec(BrMusOn, ColOn, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* ColKeepOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 4020, 220);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), ColKeepOff->FindPin(UEdGraphSchema_K2::PN_Self));
        ColKeepOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
        DGRBP::Exec(BrMusOn, ColKeepOff, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: ApplyMusicSliderVolume() ---
    // Vanilla DRG's Music_JukeBox inherits from SFX (not Music), while vanilla Music has Volume=0.001 on Space Rig.
    // Normalize GetVolume(EVolumeType::Music) across both 0..1 and 0..100 scales and multiply by 5.0f (+14 dB)
    // to compensate for DGR BGM WAV mastering (-25.8 dB RMS) and track the global Music slider in real time.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("ApplyMusicSliderVolume"), Entry);

        UK2Node_CallFunction* GetUS = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 200, 140);
        UK2Node_CallFunction* ValUS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 440, 140);
        DGRBP::Connect(GetUS->GetReturnValuePin(), ValUS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrUS = DGRBP::AddBranch(G, 620, 0);
        DGRBP::Exec(Entry, BrUS);
        DGRBP::Connect(ValUS->GetReturnValuePin(), BrUS->GetConditionPin());

        UK2Node_CallFunction* GetMus = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetVolume"), 840, 140);
        DGRBP::Connect(GetUS->GetReturnValuePin(), GetMus->FindPin(UEdGraphSchema_K2::PN_Self));
        GetMus->FindPin(TEXT("volumeType"))->DefaultValue = TEXT("Music");

        // Universal scale normalization: if Raw > 1.5 (0..100 scale), divide by 100.0; else keep 0..1 as-is.
        UK2Node_CallFunction* IsPct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 1020, 220);
        DGRBP::Connect(GetMus->GetReturnValuePin(), IsPct->FindPin(TEXT("A")));
        IsPct->FindPin(TEXT("B"))->DefaultValue = TEXT("1.5");
        UK2Node_CallFunction* MulPct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1020, 140);
        DGRBP::Connect(GetMus->GetReturnValuePin(), MulPct->FindPin(TEXT("A")));
        MulPct->FindPin(TEXT("B"))->DefaultValue = TEXT("0.01");
        UK2Node_CallFunction* NormV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), 1200, 140);
        DGRBP::Connect(IsPct->GetReturnValuePin(), NormV->FindPin(TEXT("bPickA")));
        DGRBP::Connect(MulPct->GetReturnValuePin(), NormV->FindPin(TEXT("A")));
        DGRBP::Connect(GetMus->GetReturnValuePin(), NormV->FindPin(TEXT("B")));

        UK2Node_CallFunction* ClmpV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FClamp"), 1380, 140);
        DGRBP::Connect(NormV->GetReturnValuePin(), ClmpV->FindPin(TEXT("Value")));
        ClmpV->FindPin(TEXT("Min"))->DefaultValue = TEXT("0.0");
        ClmpV->FindPin(TEXT("Max"))->DefaultValue = TEXT("1.0");

        UK2Node_CallFunction* ScaledV = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_FloatFloat"), 1540, 140);
        DGRBP::Connect(ClmpV->GetReturnValuePin(), ScaledV->FindPin(TEXT("A")));
        ScaledV->FindPin(TEXT("B"))->DefaultValue = TEXT("5.0");

        UK2Node_VariableGet* GetA = DGRBP::AddVarGet(G, TEXT("BgmAudioA"), 1680, 200);
        UK2Node_CallFunction* SetVA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), 1760, 0);
        DGRBP::Connect(GetA->FindPin(TEXT("BgmAudioA")), SetVA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ScaledV->GetReturnValuePin(), SetVA->FindPin(TEXT("NewVolumeMultiplier")));
        DGRBP::Exec(BrUS, SetVA, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetB = DGRBP::AddVarGet(G, TEXT("BgmAudioB"), 2020, 200);
        UK2Node_CallFunction* SetVB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), 2100, 0);
        DGRBP::Connect(GetB->FindPin(TEXT("BgmAudioB")), SetVB->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(ScaledV->GetReturnValuePin(), SetVB->FindPin(TEXT("NewVolumeMultiplier")));
        DGRBP::Exec(SetVA, SetVB);
    }

    // --- Function: SyncMusicPlayback() (reads atomic MusicStateCode & mirrors DRG Music slider volume) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncMusicPlayback"), Entry);

        // SyncCallCount++
        UK2Node_VariableGet* GetSC = DGRBP::AddVarGet(G, TEXT("SyncCallCount"), 160, 140);
        UK2Node_CallFunction* IncSC = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 320, 140);
        DGRBP::Connect(GetSC->FindPin(TEXT("SyncCallCount")), IncSC->FindPin(TEXT("A")));
        IncSC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetSC = DGRBP::AddVarSet(G, TEXT("SyncCallCount"), 240, 0);
        DGRBP::Connect(IncSC->GetReturnValuePin(), SetSC->FindPin(TEXT("SyncCallCount")));
        DGRBP::Exec(Entry, SetSC);

        // IsActive = (MusicStateCode > 0)
        UK2Node_VariableGet* GetCode = DGRBP::AddVarGet(G, TEXT("MusicStateCode"), 480, 140);
        UK2Node_CallFunction* IsAct = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 660, 140);
        DGRBP::Connect(GetCode->FindPin(TEXT("MusicStateCode")), IsAct->FindPin(TEXT("A")));
        IsAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* CallLock = DGRBP::AddSelfCall(G, TEXT("ApplyVanillaJukeboxLock"), 540, 0);
        DGRBP::Connect(IsAct->GetReturnValuePin(), CallLock->FindPin(TEXT("bLock")));
        DGRBP::Exec(SetSC, CallLock);

        // Apply live DRG Music slider volume to BgmAudioA/B, then play/crossfade while MusicStateCode > 0
        UK2Node_CallFunction* CallVol = DGRBP::AddSelfCall(G, TEXT("ApplyMusicSliderVolume"), 940, 0);
        DGRBP::Exec(CallLock, CallVol);

        UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(G, 1740, 0);
        DGRBP::Exec(CallVol, BrPlay);
        DGRBP::Connect(IsAct->GetReturnValuePin(), BrPlay->GetConditionPin());

        // FALSE: FadeOut both channels and clear CurrentTrackPath
        {
            UK2Node_VariableGet* GetA = DGRBP::AddVarGet(G, TEXT("BgmAudioA"), 1960, 320);
            UK2Node_CallFunction* FadeA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 2140, 220);
            DGRBP::Connect(GetA->FindPin(TEXT("BgmAudioA")), FadeA->FindPin(UEdGraphSchema_K2::PN_Self));
            FadeA->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.6");
            FadeA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrPlay, FadeA, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetB = DGRBP::AddVarGet(G, TEXT("BgmAudioB"), 2340, 320);
            UK2Node_CallFunction* FadeB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 2520, 220);
            DGRBP::Connect(GetB->FindPin(TEXT("BgmAudioB")), FadeB->FindPin(UEdGraphSchema_K2::PN_Self));
            FadeB->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.6");
            FadeB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(FadeA, FadeB);

            UK2Node_VariableSet* ClrP = DGRBP::AddVarSet(G, TEXT("CurrentTrackPath"), 2800, 220);
            ClrP->FindPin(TEXT("CurrentTrackPath"))->DefaultValue = TEXT("");
            DGRBP::Exec(FadeB, ClrP);
        }

        // TRUE: Decode Level = MusicStateCode / 10, Phase = MusicStateCode % 10 -> ResolveBgmTrackPath -> crossfade
        {
            UK2Node_CallFunction* DecLvl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Divide_IntInt"), 1960, -160);
            DGRBP::Connect(GetCode->FindPin(TEXT("MusicStateCode")), DecLvl->FindPin(TEXT("A")));
            DecLvl->FindPin(TEXT("B"))->DefaultValue = TEXT("10");

            UK2Node_CallFunction* DecPh = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Percent_IntInt"), 1960, -60);
            DGRBP::Connect(GetCode->FindPin(TEXT("MusicStateCode")), DecPh->FindPin(TEXT("A")));
            DecPh->FindPin(TEXT("B"))->DefaultValue = TEXT("10");

            UK2Node_CallFunction* ResolveP = DGRBP::AddSelfCall(G, TEXT("ResolveBgmTrackPath"), 2200, -100);
            DGRBP::Connect(DecLvl->GetReturnValuePin(), ResolveP->FindPin(TEXT("Level")));
            DGRBP::Connect(DecPh->GetReturnValuePin(), ResolveP->FindPin(TEXT("Phase")));

            UK2Node_VariableGet* GetCurP = DGRBP::AddVarGet(G, TEXT("CurrentTrackPath"), 2460, -20);
            UK2Node_CallFunction* SameP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 2680, -80);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), SameP->FindPin(TEXT("A")));
            DGRBP::Connect(GetCurP->FindPin(TEXT("CurrentTrackPath")), SameP->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrSame = DGRBP::AddBranch(G, 2900, -120);
            DGRBP::Exec(BrPlay, BrSame, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(SameP->GetReturnValuePin(), BrSame->GetConditionPin());

            UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 3120, 0);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), MakeSoft->FindPin(TEXT("PathString")));
            UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 3340, 0);
            DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* LoadBlk = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 3580, -120);
            DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadBlk->FindPin(TEXT("Asset")));
            DGRBP::Exec(BrSame, LoadBlk, UEdGraphSchema_K2::PN_Else);

            UK2Node_DynamicCast* CastSnd = DGRBP::AddCast(G, USoundBase::StaticClass(), 3860, -120);
            DGRBP::Connect(LoadBlk->GetReturnValuePin(), CastSnd->GetCastSourcePin());
            DGRBP::Exec(LoadBlk, CastSnd);

            UK2Node_VariableSet* SetCurP = DGRBP::AddVarSet(G, TEXT("CurrentTrackPath"), 4140, -120);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), SetCurP->FindPin(TEXT("CurrentTrackPath")));
            DGRBP::Exec(CastSnd, SetCurP);

            UK2Node_VariableGet* GetUseB = DGRBP::AddVarGet(G, TEXT("bUseChannelB"), 4360, 0);
            UK2Node_CallFunction* FlipB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4520, 0);
            DGRBP::Connect(GetUseB->FindPin(TEXT("bUseChannelB")), FlipB->FindPin(TEXT("A")));
            UK2Node_VariableSet* SetUseB = DGRBP::AddVarSet(G, TEXT("bUseChannelB"), 4500, -120);
            DGRBP::Connect(FlipB->GetReturnValuePin(), SetUseB->FindPin(TEXT("bUseChannelB")));
            DGRBP::Exec(SetCurP, SetUseB);

            UK2Node_IfThenElse* BrChB = DGRBP::AddBranch(G, 4780, -120);
            DGRBP::Exec(SetUseB, BrChB);
            DGRBP::Connect(FlipB->GetReturnValuePin(), BrChB->GetConditionPin());

            UK2Node_VariableGet* GA1 = DGRBP::AddVarGet(G, TEXT("BgmAudioA"), 5000, -280);
            UK2Node_VariableGet* GB1 = DGRBP::AddVarGet(G, TEXT("BgmAudioB"), 5000, -200);
            UK2Node_CallFunction* OutA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 5200, -240);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), OutA->FindPin(UEdGraphSchema_K2::PN_Self));
            OutA->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.8");
            OutA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrChB, OutA, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* SetB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetSound"), 5460, -240);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), SetB->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSnd->GetCastResultPin(), SetB->FindPin(TEXT("NewSound")));
            DGRBP::Exec(OutA, SetB);

            UK2Node_CallFunction* InB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeIn"), 5720, -240);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), InB->FindPin(UEdGraphSchema_K2::PN_Self));
            InB->FindPin(TEXT("FadeInDuration"))->DefaultValue = TEXT("0.8");
            InB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(SetB, InB);

            UK2Node_CallFunction* OutB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 5200, 0);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), OutB->FindPin(UEdGraphSchema_K2::PN_Self));
            OutB->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.8");
            OutB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrChB, OutB, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* SetA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetSound"), 5460, 0);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), SetA->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSnd->GetCastResultPin(), SetA->FindPin(TEXT("NewSound")));
            DGRBP::Exec(OutB, SetA);

            UK2Node_CallFunction* InA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeIn"), 5720, 0);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), InA->FindPin(UEdGraphSchema_K2::PN_Self));
            InA->FindPin(TEXT("FadeInDuration"))->DefaultValue = TEXT("0.8");
            InA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(SetA, InA);
        }
    }

    // Wire single atomic OnRep_MusicStateCode -> SyncMusicPlayback
    {
        UK2Node_FunctionEntry* RepE = nullptr;
        UEdGraph* RepG = DGRBP::RequireFunctionGraph(BP, TEXT("OnRep_MusicStateCode"), RepE, OutErr);
        if (!RepG) return nullptr;
        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(RepG, TEXT("SyncMusicPlayback"), 280, 0);
        DGRBP::Exec(RepE, CallSync);
    }

    // --- Function: StartRoundBGM(Level: int32, AlcoholPhase: int32) (single atomic MusicStateCode update) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartRoundBGM"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InPh = Entry->CreateUserDefinedPin(TEXT("AlcoholPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_CallFunction* ClampLvl = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 240, 140);
        DGRBP::Connect(InLvl, ClampLvl->FindPin(TEXT("Value")));
        ClampLvl->FindPin(TEXT("Min"))->DefaultValue = TEXT("1");
        ClampLvl->FindPin(TEXT("Max"))->DefaultValue = TEXT("99");

        UK2Node_CallFunction* ClampPh = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 240, 260);
        DGRBP::Connect(InPh, ClampPh->FindPin(TEXT("Value")));
        ClampPh->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        ClampPh->FindPin(TEXT("Max"))->DefaultValue = TEXT("2");

        UK2Node_VariableSet* SetL = DGRBP::AddVarSet(G, TEXT("ActiveLevel"), 520, 0);
        DGRBP::Connect(ClampLvl->GetReturnValuePin(), SetL->FindPin(TEXT("ActiveLevel")));
        DGRBP::Exec(Entry, SetL);

        UK2Node_VariableSet* SetP = DGRBP::AddVarSet(G, TEXT("ActiveAlcoholPhase"), 780, 0);
        DGRBP::Connect(ClampPh->GetReturnValuePin(), SetP->FindPin(TEXT("ActiveAlcoholPhase")));
        DGRBP::Exec(SetL, SetP);

        UK2Node_VariableSet* SetA = DGRBP::AddVarSet(G, TEXT("bDGRMusicActive"), 1040, 0);
        SetA->FindPin(TEXT("bDGRMusicActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetP, SetA);

        // Code = ClampLvl * 10 + ClampPh -> single atomic RepNotify trigger!
        UK2Node_CallFunction* Mul10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_IntInt"), 1040, 180);
        DGRBP::Connect(ClampLvl->GetReturnValuePin(), Mul10->FindPin(TEXT("A")));
        Mul10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        UK2Node_CallFunction* AddPh = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1240, 180);
        DGRBP::Connect(Mul10->GetReturnValuePin(), AddPh->FindPin(TEXT("A")));
        DGRBP::Connect(ClampPh->GetReturnValuePin(), AddPh->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetCode = DGRBP::AddVarSet(G, TEXT("MusicStateCode"), 1340, 0);
        DGRBP::Connect(AddPh->GetReturnValuePin(), SetCode->FindPin(TEXT("MusicStateCode")));
        DGRBP::Exec(SetA, SetCode);
    }

    // --- Function: UpdateAlcoholPhase(NewPhase: int32) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("UpdateAlcoholPhase"), Entry);
        UEdGraphPin* InPh = Entry->CreateUserDefinedPin(TEXT("NewPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bDGRMusicActive"), 200, 120);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(G, 380, 0);
        DGRBP::Exec(Entry, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bDGRMusicActive")), BrAct->GetConditionPin());

        UK2Node_CallFunction* ClampPh = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Clamp"), 560, 140);
        DGRBP::Connect(InPh, ClampPh->FindPin(TEXT("Value")));
        ClampPh->FindPin(TEXT("Min"))->DefaultValue = TEXT("0");
        ClampPh->FindPin(TEXT("Max"))->DefaultValue = TEXT("2");

        UK2Node_VariableSet* SetP = DGRBP::AddVarSet(G, TEXT("ActiveAlcoholPhase"), 780, 0);
        DGRBP::Connect(ClampPh->GetReturnValuePin(), SetP->FindPin(TEXT("ActiveAlcoholPhase")));
        DGRBP::Exec(BrAct, SetP, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetLvl = DGRBP::AddVarGet(G, TEXT("ActiveLevel"), 820, 180);
        UK2Node_CallFunction* Mul10 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Multiply_IntInt"), 1000, 180);
        DGRBP::Connect(GetLvl->FindPin(TEXT("ActiveLevel")), Mul10->FindPin(TEXT("A")));
        Mul10->FindPin(TEXT("B"))->DefaultValue = TEXT("10");
        UK2Node_CallFunction* AddPh = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 1200, 180);
        DGRBP::Connect(Mul10->GetReturnValuePin(), AddPh->FindPin(TEXT("A")));
        DGRBP::Connect(ClampPh->GetReturnValuePin(), AddPh->FindPin(TEXT("B")));

        UK2Node_VariableSet* SetCode = DGRBP::AddVarSet(G, TEXT("MusicStateCode"), 1260, 0);
        DGRBP::Connect(AddPh->GetReturnValuePin(), SetCode->FindPin(TEXT("MusicStateCode")));
        DGRBP::Exec(SetP, SetCode);
    }

    // --- Function: StopRoundBGM() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StopRoundBGM"), Entry);

        UK2Node_VariableSet* SetA = DGRBP::AddVarSet(G, TEXT("bDGRMusicActive"), 260, 0);
        SetA->FindPin(TEXT("bDGRMusicActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetA);

        UK2Node_VariableSet* SetCode = DGRBP::AddVarSet(G, TEXT("MusicStateCode"), 540, 0);
        SetCode->FindPin(TEXT("MusicStateCode"))->DefaultValue = TEXT("0");
        DGRBP::Exec(SetA, SetCode);
    }

    // --- EventGraph: ReceiveBeginPlay, HandleStreamerModeChanged, EnforceStreamerModeGuard ---
    UEdGraph* EG = DGRBP::RequireEventGraph(BP, OutErr);
    if (!EG) return nullptr;

    UK2Node_CustomEvent* EvGuard = DGRBP::AddCustomEvent(EG, TEXT("EnforceStreamerModeGuard"), 0, 0, 420);
    UK2Node_CustomEvent* EvStreamer = DGRBP::AddCustomEvent(EG, TEXT("HandleStreamerModeChanged"), 0, 0, 820);
    DGRBP::AddCustomEventParam(EvStreamer, TEXT("NewValue"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean));
    UK2Node_CustomEvent* EvSettings = DGRBP::AddCustomEvent(EG, TEXT("HandleAudioSettingsChanged"), 0, 0, 1020);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // HandleAudioSettingsChanged -> ApplyMusicSliderVolume() immediately on Settings change
    {
        UK2Node_CallFunction* CallVolEv = DGRBP::AddSelfCall(EG, TEXT("ApplyMusicSliderVolume"), 320, 1020);
        DGRBP::Exec(EvSettings, CallVolEv);
    }

    // HandleStreamerModeChanged -> immediately call EnforceStreamerModeGuard + schedule 0.05s post-callback guard
    {
        UK2Node_CallFunction* CallG = DGRBP::AddSelfCall(EG, TEXT("EnforceStreamerModeGuard"), 320, 820);
        DGRBP::Exec(EvStreamer, CallG);
        UK2Node_CallFunction* TimerPost = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 640, 820);
        TimerPost->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("EnforceStreamerModeGuard");
        TimerPost->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.05");
        TimerPost->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CallG, TimerPost);
    }

    // EnforceStreamerModeGuard: refresh Music slider volume & while MusicStateCode > 0 stop vanilla JukeBox
    {
        UK2Node_CallFunction* CallVolGuard = DGRBP::AddSelfCall(EG, TEXT("ApplyMusicSliderVolume"), 220, 420);
        DGRBP::Exec(EvGuard, CallVolGuard);

        UK2Node_VariableGet* GetCode = DGRBP::AddVarGet(EG, TEXT("MusicStateCode"), 360, 540);
        UK2Node_CallFunction* IsAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 540, 540);
        DGRBP::Connect(GetCode->FindPin(TEXT("MusicStateCode")), IsAct->FindPin(TEXT("A")));
        IsAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 720, 420);
        DGRBP::Exec(CallVolGuard, BrAct);
        DGRBP::Connect(IsAct->GetReturnValuePin(), BrAct->GetConditionPin());

        UK2Node_VariableGet* GetJB = DGRBP::AddVarGet(EG, TEXT("VanillaJukebox"), 740, 560);
        UK2Node_CallFunction* ValJB = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 920, 560);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), ValJB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJB = DGRBP::AddBranch(EG, 1100, 420);
        DGRBP::Exec(BrAct, BrJB, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValJB->GetReturnValuePin(), BrJB->GetConditionPin());

        UK2Node_VariableGet* GetCue = DGRBP::AddVarGet(EG, TEXT("JukeBox_Random_Cue"), 1300, 560, JukeboxClass);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), GetCue->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsPlay = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("IsPlaying"), 1540, 560);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), IsPlay->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_VariableGet* GetIdx = DGRBP::AddVarGet(EG, TEXT("MusicIndex"), 1300, 660, JukeboxClass);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), GetIdx->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IdxActive = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("NotEqual_IntInt"), 1540, 660);
        DGRBP::Connect(GetIdx->FindPin(TEXT("MusicIndex")), IdxActive->FindPin(TEXT("A")));
        IdxActive->FindPin(TEXT("B"))->DefaultValue = TEXT("-1");

        UK2Node_CallFunction* NeedStop = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), 1760, 600);
        DGRBP::Connect(IsPlay->GetReturnValuePin(), NeedStop->FindPin(TEXT("A")));
        DGRBP::Connect(IdxActive->GetReturnValuePin(), NeedStop->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(EG, 1960, 420);
        DGRBP::Exec(BrJB, BrPlay, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(NeedStop->GetReturnValuePin(), BrPlay->GetConditionPin());

        UK2Node_CallFunction* StopCue = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("Stop"), 2200, 420);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), StopCue->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrPlay, StopCue, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetGC = DGRBP::AddVarGet(EG, TEXT("StreamerGuardCount"), 2440, 540);
        UK2Node_CallFunction* IncGC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2600, 540);
        DGRBP::Connect(GetGC->FindPin(TEXT("StreamerGuardCount")), IncGC->FindPin(TEXT("A")));
        IncGC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetGC = DGRBP::AddVarSet(EG, TEXT("StreamerGuardCount"), 2520, 420);
        DGRBP::Connect(IncGC->GetReturnValuePin(), SetGC->FindPin(TEXT("StreamerGuardCount")));
        DGRBP::Exec(StopCue, SetGC);

        UK2Node_CallFunction* HasAuthG = DGRBP::AddCall(EG, AActor::StaticClass(), TEXT("HasAuthority"), 2800, 540);
        UK2Node_IfThenElse* BrAuthG = DGRBP::AddBranch(EG, 2980, 420);
        DGRBP::Exec(SetGC, BrAuthG);
        DGRBP::Connect(HasAuthG->GetReturnValuePin(), BrAuthG->GetConditionPin());

        UK2Node_CallFunction* StopJBG = DGRBP::AddCall(EG, JukeboxClass, TEXT("StopJukebox"), 3240, 420);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), StopJBG->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrAuthG, StopJBG, UEdGraphSchema_K2::PN_Then);
    }

    // ReceiveBeginPlay: bind OnJukeboxStreamerModeChanged + Late Join SyncMusicPlayback if MusicStateCode > 0 + 1.0s backup timer
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);

        // Bind UFSDGameUserSettings::OnJukeboxStreamerModeChanged -> HandleStreamerModeChanged
        UK2Node_CallFunction* GetUS = DGRBP::AddCall(EG, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 200, 140);
        UK2Node_CallFunction* ValUS = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 460, 140);
        DGRBP::Connect(GetUS->GetReturnValuePin(), ValUS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrUS = DGRBP::AddBranch(EG, 640, 0);
        DGRBP::Exec(BeginPlay, BrUS);
        DGRBP::Connect(ValUS->GetReturnValuePin(), BrUS->GetConditionPin());

        UK2Node_CreateDelegate* DelStr = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 860, -140);
        DelStr->SelectedFunctionName = TEXT("HandleStreamerModeChanged");
        DelStr->AllocateDefaultPins();
        UK2Node_AddDelegate* BindStr = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 1060, 0);
        BindStr->SetFromProperty(UFSDGameUserSettings::StaticClass()->FindPropertyByName(TEXT("OnJukeboxStreamerModeChanged")),
                                 false, UFSDGameUserSettings::StaticClass());
        BindStr->AllocateDefaultPins();
        DGRBP::Connect(GetUS->GetReturnValuePin(), BindStr->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelStr->GetDelegateOutPin(), BindStr->GetDelegatePin());
        DGRBP::Exec(BrUS, BindStr, UEdGraphSchema_K2::PN_Then);

        // Also bind UFSDGameUserSettings::OnSettingsChanged -> HandleAudioSettingsChanged & apply initial Music slider volume
        UK2Node_CreateDelegate* DelSet = DGRBP::SpawnNode<UK2Node_CreateDelegate>(EG, 1120, -140);
        DelSet->SelectedFunctionName = TEXT("HandleAudioSettingsChanged");
        DelSet->AllocateDefaultPins();
        UK2Node_AddDelegate* BindSet = DGRBP::SpawnNode<UK2Node_AddDelegate>(EG, 1280, 0);
        BindSet->SetFromProperty(UFSDGameUserSettings::StaticClass()->FindPropertyByName(TEXT("OnSettingsChanged")),
                                 false, UFSDGameUserSettings::StaticClass());
        BindSet->AllocateDefaultPins();
        DGRBP::Connect(GetUS->GetReturnValuePin(), BindSet->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(DelSet->GetDelegateOutPin(), BindSet->GetDelegatePin());
        DGRBP::Exec(BindStr, BindSet);

        UK2Node_CallFunction* CallInitVol = DGRBP::AddSelfCall(EG, TEXT("ApplyMusicSliderVolume"), 1500, 0);
        DGRBP::Exec(BindSet, CallInitVol);

        // Late Join check: if MusicStateCode > 0 -> SyncMusicPlayback
        UK2Node_VariableGet* GetCode = DGRBP::AddVarGet(EG, TEXT("MusicStateCode"), 1720, 140);
        UK2Node_CallFunction* IsAct = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1900, 140);
        DGRBP::Connect(GetCode->FindPin(TEXT("MusicStateCode")), IsAct->FindPin(TEXT("A")));
        IsAct->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 2100, 0);
        DGRBP::Exec(CallInitVol, BrAct);
        DGRBP::Exec(BrUS, BrAct, UEdGraphSchema_K2::PN_Else);
        DGRBP::Connect(IsAct->GetReturnValuePin(), BrAct->GetConditionPin());

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncMusicPlayback"), 1960, -60);
        DGRBP::Exec(BrAct, CallSync, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* TimerG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 2280, 0);
        TimerG->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("EnforceStreamerModeGuard");
        TimerG->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.0");
        TimerG->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallSync, TimerG);
        DGRBP::Exec(BrAct, TimerG, UEdGraphSchema_K2::PN_Else);
        if(!DGRDanceTiming::BindClock(BP,EG,TimerG,OutErr))return nullptr;
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRJukebox
