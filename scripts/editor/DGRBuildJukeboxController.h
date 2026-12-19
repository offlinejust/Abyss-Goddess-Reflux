#pragma once

#include "DGRBlueprintBuilder.h"
#include "DGRBuildFemmeBillboard.h"
#include "DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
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

// Build BP_DGR_JukeboxController (replicated BGM controller + BP_JukeBox_2742 lock/dance-sphere/LateJoin/StreamerMode guard)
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
            if (MusicJukeboxClass) AC->SoundClassOverride = MusicJukeboxClass;
            if (GenericAtten) AC->AttenuationSettings = GenericAtten;
            AC->bOverrideAttenuation = true;
            AC->AttenuationOverrides.bAttenuate = true;
            AC->AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
            AC->AttenuationOverrides.AttenuationShapeExtents = FVector(500.0f, 500.0f, 500.0f);
            AC->AttenuationOverrides.FalloffDistance = 1000.0f;
            AC->AttenuationOverrides.bAttenuateWithLPF = true;
            AC->AttenuationOverrides.LPFRadiusMin = 500.0f;
            AC->AttenuationOverrides.LPFRadiusMax = 1000.0f;
        }
    };
    ConfigureBgmAudio(BgmANode);
    ConfigureBgmAudio(BgmBNode);

    UClass* JukeboxClass = JukeboxStub->GeneratedClass;

    // Replicated state (all RepNotify -> guarantees Late Join sync)
    DGRBP::AddVariable(BP, TEXT("bDGRMusicActive"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"), true, true);
    DGRBP::AddVariable(BP, TEXT("ActiveLevel"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("1"), true, true);
    DGRBP::AddVariable(BP, TEXT("ActiveAlcoholPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"), true, true);

    // Local/diagnostic state
    DGRBP::AddVariable(BP, TEXT("VanillaJukebox"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, JukeboxClass));
    DGRBP::AddVariable(BP, TEXT("bUseChannelB"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("CurrentTrackPath"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(BP, TEXT("bVanillaLocked"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));
    DGRBP::AddVariable(BP, TEXT("StreamerGuardCount"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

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

        // Level prefix: L1=bgm020, L2=bgm030, L3=bgm040, L4=bgm050, L5+=bgm060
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

        // Phase suffix: 0 -> _1, 1 -> _2, >=2 -> _4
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

        // Build "/Game/DGR_Mod/Audio/BGM/SW_DGR_" + Prefix + Suffix + ".SW_DGR_" + Prefix + Suffix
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

        // Cache VanillaJukebox if not valid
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

        // Merge: verify VanillaJukebox valid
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

        // InstantUsable->SetCanUse(!bLock)
        UK2Node_CallFunction* NotLock = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 2380, 160);
        DGRBP::Connect(InLock, NotLock->FindPin(TEXT("A")));

        UK2Node_VariableGet* GetIU = DGRBP::AddVarGet(G, TEXT("InstantUsable"), 2380, -100, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetIU->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetCanU = DGRBP::AddCall(G, UInstantUsable::StaticClass(), TEXT("SetCanUse"), 2640, 0);
        DGRBP::Connect(GetIU->FindPin(TEXT("InstantUsable")), SetCanU->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NotLock->GetReturnValuePin(), SetCanU->FindPin(TEXT("CanUse")));
        DGRBP::Exec(SetLockVar, SetCanU);

        // DanceSphere->SetGenerateOverlapEvents(!bLock)
        UK2Node_VariableGet* GetDS = DGRBP::AddVarGet(G, TEXT("DanceSphere"), 2900, -100, JukeboxClass);
        DGRBP::Connect(GetJB2->FindPin(TEXT("VanillaJukebox")), GetDS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* SetGenOv = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetGenerateOverlapEvents"), 3120, 0);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), SetGenOv->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(NotLock->GetReturnValuePin(), SetGenOv->FindPin(TEXT("bInGenerateOverlapEvents")));
        DGRBP::Exec(SetCanU, SetGenOv);

        // Branch on bLock for DanceSphere Collision + StopJukebox + JukeBox_Random_Cue::Stop
        UK2Node_IfThenElse* BrLock = DGRBP::AddBranch(G, 3440, 0);
        DGRBP::Exec(SetGenOv, BrLock);
        DGRBP::Connect(InLock, BrLock->GetConditionPin());

        // TRUE (Lock): DanceSphere NoCollision -> JukeBox_Random_Cue->Stop() -> Authority: StopJukebox()
        UK2Node_CallFunction* ColOff = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 3720, -100);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), ColOff->FindPin(UEdGraphSchema_K2::PN_Self));
        ColOff->FindPin(TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
        DGRBP::Exec(BrLock, ColOff, UEdGraphSchema_K2::PN_Then);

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

        // FALSE (Unlock): DanceSphere QueryOnly
        UK2Node_CallFunction* ColOn = DGRBP::AddCall(G, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), 3720, 140);
        DGRBP::Connect(GetDS->FindPin(TEXT("DanceSphere")), ColOn->FindPin(UEdGraphSchema_K2::PN_Self));
        ColOn->FindPin(TEXT("NewType"))->DefaultValue = TEXT("QueryOnly");
        DGRBP::Exec(BrLock, ColOn, UEdGraphSchema_K2::PN_Else);
    }

    // --- Function: SyncMusicPlayback() (handles start/crossfade/stop + SetupDisableJukeboxMusic/volumeMusic check) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("SyncMusicPlayback"), Entry);

        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(G, TEXT("bDGRMusicActive"), 180, 140);
        UK2Node_CallFunction* CallLock = DGRBP::AddSelfCall(G, TEXT("ApplyVanillaJukeboxLock"), 360, 0);
        DGRBP::Connect(GetAct->FindPin(TEXT("bDGRMusicActive")), CallLock->FindPin(TEXT("bLock")));
        DGRBP::Exec(Entry, CallLock);

        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(G, 660, 0);
        DGRBP::Exec(CallLock, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bDGRMusicActive")), BrAct->GetConditionPin());

        // FALSE: FadeOut both channels and clear CurrentTrackPath
        {
            UK2Node_VariableGet* GetA = DGRBP::AddVarGet(G, TEXT("BgmAudioA"), 880, 320);
            UK2Node_CallFunction* FadeA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 1060, 220);
            DGRBP::Connect(GetA->FindPin(TEXT("BgmAudioA")), FadeA->FindPin(UEdGraphSchema_K2::PN_Self));
            FadeA->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.6");
            FadeA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrAct, FadeA, UEdGraphSchema_K2::PN_Else);

            UK2Node_VariableGet* GetB = DGRBP::AddVarGet(G, TEXT("BgmAudioB"), 1260, 320);
            UK2Node_CallFunction* FadeB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 1440, 220);
            DGRBP::Connect(GetB->FindPin(TEXT("BgmAudioB")), FadeB->FindPin(UEdGraphSchema_K2::PN_Self));
            FadeB->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.6");
            FadeB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(FadeA, FadeB);

            UK2Node_VariableSet* ClrP = DGRBP::AddVarSet(G, TEXT("CurrentTrackPath"), 1720, 220);
            ClrP->FindPin(TEXT("CurrentTrackPath"))->DefaultValue = TEXT("");
            DGRBP::Exec(FadeB, ClrP);
        }

        // TRUE: ResolveBgmTrackPath -> if changed -> load SoundBase -> crossfade channel A <-> B
        {
            UK2Node_VariableGet* GetLvl = DGRBP::AddVarGet(G, TEXT("ActiveLevel"), 880, -140);
            UK2Node_VariableGet* GetPh = DGRBP::AddVarGet(G, TEXT("ActiveAlcoholPhase"), 880, -60);
            UK2Node_CallFunction* ResolveP = DGRBP::AddSelfCall(G, TEXT("ResolveBgmTrackPath"), 1100, -100);
            DGRBP::Connect(GetLvl->FindPin(TEXT("ActiveLevel")), ResolveP->FindPin(TEXT("Level")));
            DGRBP::Connect(GetPh->FindPin(TEXT("ActiveAlcoholPhase")), ResolveP->FindPin(TEXT("Phase")));

            UK2Node_VariableGet* GetCurP = DGRBP::AddVarGet(G, TEXT("CurrentTrackPath"), 1360, -20);
            UK2Node_CallFunction* SameP = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), 1580, -80);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), SameP->FindPin(TEXT("A")));
            DGRBP::Connect(GetCurP->FindPin(TEXT("CurrentTrackPath")), SameP->FindPin(TEXT("B")));

            UK2Node_IfThenElse* BrSame = DGRBP::AddBranch(G, 1800, -120);
            DGRBP::Exec(BrAct, BrSame, UEdGraphSchema_K2::PN_Then);
            DGRBP::Connect(SameP->GetReturnValuePin(), BrSame->GetConditionPin());

            // Load USoundBase from string path
            UK2Node_CallFunction* MakeSoft = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("MakeSoftObjectPath"), 2020, 0);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), MakeSoft->FindPin(TEXT("PathString")));
            UK2Node_CallFunction* ToSoftRef = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftObjPathToSoftObjRef"), 2240, 0);
            DGRBP::Connect(MakeSoft->GetReturnValuePin(), ToSoftRef->FindPin(TEXT("SoftObjectPath")));
            UK2Node_CallFunction* LoadBlk = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("LoadAsset_Blocking"), 2480, -120);
            DGRBP::Connect(ToSoftRef->GetReturnValuePin(), LoadBlk->FindPin(TEXT("Asset")));
            DGRBP::Exec(BrSame, LoadBlk, UEdGraphSchema_K2::PN_Else);

            UK2Node_DynamicCast* CastSnd = DGRBP::AddCast(G, USoundBase::StaticClass(), 2760, -120);
            DGRBP::Connect(LoadBlk->GetReturnValuePin(), CastSnd->GetCastSourcePin());
            DGRBP::Exec(LoadBlk, CastSnd);

            UK2Node_VariableSet* SetCurP = DGRBP::AddVarSet(G, TEXT("CurrentTrackPath"), 3040, -120);
            DGRBP::Connect(ResolveP->FindPin(TEXT("TrackPath")), SetCurP->FindPin(TEXT("CurrentTrackPath")));
            DGRBP::Exec(CastSnd, SetCurP);

            // Toggle bUseChannelB and crossfade (0.8s)
            UK2Node_VariableGet* GetUseB = DGRBP::AddVarGet(G, TEXT("bUseChannelB"), 3260, 0);
            UK2Node_CallFunction* FlipB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 3420, 0);
            DGRBP::Connect(GetUseB->FindPin(TEXT("bUseChannelB")), FlipB->FindPin(TEXT("A")));
            UK2Node_VariableSet* SetUseB = DGRBP::AddVarSet(G, TEXT("bUseChannelB"), 3400, -120);
            DGRBP::Connect(FlipB->GetReturnValuePin(), SetUseB->FindPin(TEXT("bUseChannelB")));
            DGRBP::Exec(SetCurP, SetUseB);

            UK2Node_IfThenElse* BrChB = DGRBP::AddBranch(G, 3680, -120);
            DGRBP::Exec(SetUseB, BrChB);
            DGRBP::Connect(FlipB->GetReturnValuePin(), BrChB->GetConditionPin());

            // True -> FadeOut A, SetSound+FadeIn B
            UK2Node_VariableGet* GA1 = DGRBP::AddVarGet(G, TEXT("BgmAudioA"), 3900, -280);
            UK2Node_VariableGet* GB1 = DGRBP::AddVarGet(G, TEXT("BgmAudioB"), 3900, -200);
            UK2Node_CallFunction* OutA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 4100, -240);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), OutA->FindPin(UEdGraphSchema_K2::PN_Self));
            OutA->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.8");
            OutA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrChB, OutA, UEdGraphSchema_K2::PN_Then);

            UK2Node_CallFunction* SetB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetSound"), 4360, -240);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), SetB->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSnd->GetCastResultPin(), SetB->FindPin(TEXT("NewSound")));
            DGRBP::Exec(OutA, SetB);

            UK2Node_CallFunction* InB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeIn"), 4620, -240);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), InB->FindPin(UEdGraphSchema_K2::PN_Self));
            InB->FindPin(TEXT("FadeInDuration"))->DefaultValue = TEXT("0.8");
            InB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(SetB, InB);

            // False -> FadeOut B, SetSound+FadeIn A
            UK2Node_CallFunction* OutB = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeOut"), 4100, 0);
            DGRBP::Connect(GB1->FindPin(TEXT("BgmAudioB")), OutB->FindPin(UEdGraphSchema_K2::PN_Self));
            OutB->FindPin(TEXT("FadeOutDuration"))->DefaultValue = TEXT("0.8");
            OutB->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("0.0");
            DGRBP::Exec(BrChB, OutB, UEdGraphSchema_K2::PN_Else);

            UK2Node_CallFunction* SetA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("SetSound"), 4360, 0);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), SetA->FindPin(UEdGraphSchema_K2::PN_Self));
            DGRBP::Connect(CastSnd->GetCastResultPin(), SetA->FindPin(TEXT("NewSound")));
            DGRBP::Exec(OutB, SetA);

            UK2Node_CallFunction* InA = DGRBP::AddCall(G, UAudioComponent::StaticClass(), TEXT("FadeIn"), 4620, 0);
            DGRBP::Connect(GA1->FindPin(TEXT("BgmAudioA")), InA->FindPin(UEdGraphSchema_K2::PN_Self));
            InA->FindPin(TEXT("FadeInDuration"))->DefaultValue = TEXT("0.8");
            InA->FindPin(TEXT("FadeVolumeLevel"))->DefaultValue = TEXT("1.0");
            DGRBP::Exec(SetA, InA);
        }
    }

    // Wire all 3 OnRep functions -> SyncMusicPlayback
    for (const TCHAR* RepFn : { TEXT("OnRep_bDGRMusicActive"), TEXT("OnRep_ActiveLevel"), TEXT("OnRep_ActiveAlcoholPhase") }) {
        UK2Node_FunctionEntry* RepE = nullptr;
        UEdGraph* RepG = DGRBP::FindFunctionGraph(BP, RepFn, RepE);
        if (RepG && RepE) {
            UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(RepG, TEXT("SyncMusicPlayback"), 280, 0);
            DGRBP::Exec(RepE, CallSync);
        }
    }

    // --- Function: StartRoundBGM(Level: int32, AlcoholPhase: int32) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StartRoundBGM"), Entry);
        UEdGraphPin* InLvl = Entry->CreateUserDefinedPin(TEXT("Level"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);
        UEdGraphPin* InPh = Entry->CreateUserDefinedPin(TEXT("AlcoholPhase"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), EGPD_Output);

        UK2Node_VariableSet* SetL = DGRBP::AddVarSet(G, TEXT("ActiveLevel"), 260, 0);
        DGRBP::Connect(InLvl, SetL->FindPin(TEXT("ActiveLevel")));
        DGRBP::Exec(Entry, SetL);

        UK2Node_VariableSet* SetP = DGRBP::AddVarSet(G, TEXT("ActiveAlcoholPhase"), 520, 0);
        DGRBP::Connect(InPh, SetP->FindPin(TEXT("ActiveAlcoholPhase")));
        DGRBP::Exec(SetL, SetP);

        UK2Node_VariableSet* SetA = DGRBP::AddVarSet(G, TEXT("bDGRMusicActive"), 780, 0);
        SetA->FindPin(TEXT("bDGRMusicActive"))->DefaultValue = TEXT("true");
        DGRBP::Exec(SetP, SetA);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncMusicPlayback"), 1060, 0);
        DGRBP::Exec(SetA, CallSync);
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

        UK2Node_VariableSet* SetP = DGRBP::AddVarSet(G, TEXT("ActiveAlcoholPhase"), 620, 0);
        DGRBP::Connect(InPh, SetP->FindPin(TEXT("ActiveAlcoholPhase")));
        DGRBP::Exec(BrAct, SetP, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncMusicPlayback"), 900, 0);
        DGRBP::Exec(SetP, CallSync);
    }

    // --- Function: StopRoundBGM() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(BP, TEXT("StopRoundBGM"), Entry);

        UK2Node_VariableSet* SetA = DGRBP::AddVarSet(G, TEXT("bDGRMusicActive"), 260, 0);
        SetA->FindPin(TEXT("bDGRMusicActive"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, SetA);

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(G, TEXT("SyncMusicPlayback"), 540, 0);
        DGRBP::Exec(SetA, CallSync);
    }

    // --- EventGraph: ReceiveBeginPlay (Late Join sync + 1.0s StreamerMode guard timer) ---
    UEdGraph* EG = FBlueprintEditorUtils::FindEventGraph(BP);

    UK2Node_CustomEvent* EvGuard = DGRBP::AddCustomEvent(EG, TEXT("EnforceStreamerModeGuard"), 0, 0, 380);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // EnforceStreamerModeGuard: while bDGRMusicActive, ensure vanilla JukeBox_Random_Cue never resumes (e.g. OnStreamerModeChanged)
    {
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bDGRMusicActive"), 200, 500);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 380, 380);
        DGRBP::Exec(EvGuard, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bDGRMusicActive")), BrAct->GetConditionPin());

        UK2Node_VariableGet* GetJB = DGRBP::AddVarGet(EG, TEXT("VanillaJukebox"), 580, 520);
        UK2Node_CallFunction* ValJB = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 760, 520);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), ValJB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrJB = DGRBP::AddBranch(EG, 940, 380);
        DGRBP::Exec(BrAct, BrJB, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ValJB->GetReturnValuePin(), BrJB->GetConditionPin());

        UK2Node_VariableGet* GetCue = DGRBP::AddVarGet(EG, TEXT("JukeBox_Random_Cue"), 1140, 520, JukeboxClass);
        DGRBP::Connect(GetJB->FindPin(TEXT("VanillaJukebox")), GetCue->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsPlay = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("IsPlaying"), 1380, 520);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), IsPlay->FindPin(UEdGraphSchema_K2::PN_Self));

        UK2Node_IfThenElse* BrPlay = DGRBP::AddBranch(EG, 1600, 380);
        DGRBP::Exec(BrJB, BrPlay, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(IsPlay->GetReturnValuePin(), BrPlay->GetConditionPin());

        UK2Node_CallFunction* StopCue = DGRBP::AddCall(EG, UAudioComponent::StaticClass(), TEXT("Stop"), 1840, 380);
        DGRBP::Connect(GetCue->FindPin(TEXT("JukeBox_Random_Cue")), StopCue->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Exec(BrPlay, StopCue, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetGC = DGRBP::AddVarGet(EG, TEXT("StreamerGuardCount"), 2060, 500);
        UK2Node_CallFunction* IncGC = DGRBP::AddCall(EG, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 2220, 500);
        DGRBP::Connect(GetGC->FindPin(TEXT("StreamerGuardCount")), IncGC->FindPin(TEXT("A")));
        IncGC->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetGC = DGRBP::AddVarSet(EG, TEXT("StreamerGuardCount"), 2140, 380);
        DGRBP::Connect(IncGC->GetReturnValuePin(), SetGC->FindPin(TEXT("StreamerGuardCount")));
        DGRBP::Exec(StopCue, SetGC);
    }

    // ReceiveBeginPlay: if bDGRMusicActive -> SyncMusicPlayback (Late Join!); start 1.0s StreamerMode guard timer
    {
        UK2Node_Event* BeginPlay = DGRBP::AddEventNode(EG, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, 0);
        UK2Node_VariableGet* GetAct = DGRBP::AddVarGet(EG, TEXT("bDGRMusicActive"), 180, 120);
        UK2Node_IfThenElse* BrAct = DGRBP::AddBranch(EG, 360, 0);
        DGRBP::Exec(BeginPlay, BrAct);
        DGRBP::Connect(GetAct->FindPin(TEXT("bDGRMusicActive")), BrAct->GetConditionPin());

        UK2Node_CallFunction* CallSync = DGRBP::AddSelfCall(EG, TEXT("SyncMusicPlayback"), 600, -60);
        DGRBP::Exec(BrAct, CallSync, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* TimerG = DGRBP::AddCall(EG, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 920, 0);
        TimerG->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("EnforceStreamerModeGuard");
        TimerG->FindPin(TEXT("Time"))->DefaultValue = TEXT("1.0");
        TimerG->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("true");
        DGRBP::Exec(CallSync, TimerG);
        DGRBP::Exec(BrAct, TimerG, UEdGraphSchema_K2::PN_Else);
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
