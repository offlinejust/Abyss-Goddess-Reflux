#include "DGRK2Jukebox.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"
#include "../DGRBuildSession5Stubs.h"

#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "EVolumeType.h"
#include "Engine/EngineTypes.h"
#include "Engine/SCS_Node.h"
#include "FSDGameUserSettings.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

FK2Val SelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}
FK2Val SelFlt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

} // namespace

UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr) {
    if (!JukeboxStub || !JukeboxStub->GeneratedClass) {
        OutErr = TEXT("Null JukeboxStub passed to BuildJukeboxController");
        return nullptr;
    }
    UClass* JukeboxClass = JukeboxStub->GeneratedClass;
    UClass* FemmeClass = DGRBP::RequireAsset<UClass>(
        TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"), OutErr);
    if (!FemmeClass) return nullptr;

    USoundClass* MusicJukeboxClass = Cast<USoundClass>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("Music_JukeBox"), USoundClass::StaticClass()));
    USoundAttenuation* GenericAtten = Cast<USoundAttenuation>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_JukeboxController"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_JukeboxController"); return nullptr; }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* BgmANode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("BgmAudioA"), RootNode);
    USCS_Node* BgmBNode = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("BgmAudioB"), RootNode);
    auto ConfigAudio = [&](USCS_Node* Node) {
        if (UAudioComponent* AC = Cast<UAudioComponent>(Node->ComponentTemplate)) {
            AC->bAutoActivate = false;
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
    ConfigAudio(BgmANode);
    ConfigAudio(BgmBNode);

    FK2Diag Diag;
    FK2VarSpec Plain;
    FK2VarSpec Rep;  Rep.bReplicated = true;
    FK2VarSpec RepN; RepN.bReplicated = true; RepN.bRepNotify = true;
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();

    { FK2VarSpec S = RepN; S.DefaultValue = TEXT("0");     FK2Emitter::AddVariable(BP, TEXT("MusicStateCode"),     IntT,  S, Diag); }
    { FK2VarSpec S = Rep;  S.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(BP, TEXT("bDGRMusicActive"),    BoolT, S, Diag); }
    { FK2VarSpec S = Rep;  S.DefaultValue = TEXT("1");     FK2Emitter::AddVariable(BP, TEXT("ActiveLevel"),        IntT,  S, Diag); }
    { FK2VarSpec S = Rep;  S.DefaultValue = TEXT("0");     FK2Emitter::AddVariable(BP, TEXT("ActiveAlcoholPhase"), IntT,  S, Diag); }
    FK2Emitter::AddVariable(BP, TEXT("VanillaJukebox"),     FK2Emitter::PinObject(JukeboxClass), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("DanceFemme"),         FK2Emitter::PinObject(FemmeClass),   Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bUseChannelB"),       BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("CurrentTrackPath"),   StrT,  { TEXT("") },      Diag);
    FK2Emitter::AddVariable(BP, TEXT("bVanillaLocked"),     BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("StreamerGuardCount"), IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("SyncCallCount"),      IntT,  { TEXT("0") },     Diag);

    // 1. ResolveBgmTrackPath(Level, Phase) -> TrackPath (pure)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveBgmTrackPath"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::Out(TEXT("TrackPath"), StrT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val L = F.Param(TEXT("Level")), P = F.Param(TEXT("Phase"));
        FK2Val Base = SelStr(F, L >= F.Int(5), F.Str(TEXT("bgm060")),
                             SelStr(F, L == F.Int(4), F.Str(TEXT("bgm050")),
                                    SelStr(F, L == F.Int(3), F.Str(TEXT("bgm040")),
                                           SelStr(F, L == F.Int(2), F.Str(TEXT("bgm030")), F.Str(TEXT("bgm020"))))));
        FK2Val Suf  = SelStr(F, P >= F.Int(2), F.Str(TEXT("_4")), SelStr(F, P == F.Int(1), F.Str(TEXT("_2")), F.Str(TEXT("_1"))));
        FK2Val Stem = Base + Suf;
        F.Set(TEXT("TrackPath"), F.Str(TEXT("/Game/DGR_Mod/Audio/BGM/SW_DGR_")) + Stem + F.Str(TEXT(".SW_DGR_")) + Stem);
        F.End();
    }

    UEnum* ColEnum = FindObject<UEnum>(ANY_PACKAGE, TEXT("ECollisionEnabled"));

    // 2. ApplyVanillaJukeboxLock(bLock)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyVanillaJukeboxLock"), Diag, { FK2ParamSpec::In(TEXT("bLock"), BoolT) });
        F.If(!F.Var(TEXT("VanillaJukebox")).IsValidObj(), [&] {
            FK2Val A = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { F.Cls(JukeboxClass) });
            F.TryCast(A, JukeboxClass, [&](const FK2Val& JB) { F.Set(TEXT("VanillaJukebox"), JB); });
        });
        FK2Val JB = F.Var(TEXT("VanillaJukebox"));
        F.If(JB.IsValidObj(), [&] {
            FK2Val Lk = F.Param(TEXT("bLock"));
            F.Set(TEXT("bVanillaLocked"), Lk);
            F.CallOn(F.ExtGet(JB, JukeboxClass, TEXT("InstantUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"),
                     { FK2Arg::Named(TEXT("CanUse"), !Lk) });
            FK2Val DS  = F.ExtGet(JB, JukeboxClass, TEXT("DanceSphere"));
            FK2Val Cue = F.ExtGet(JB, JukeboxClass, TEXT("JukeBox_Random_Cue"));
            F.IfElse(Lk, [&] {
                F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetGenerateOverlapEvents"), { F.Bool(false) });
                F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), { F.Enum(ColEnum, (int64)ECollisionEnabled::NoCollision) });
                F.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("Stop"));
                F.If(F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    F.CallOn(JB, JukeboxClass, TEXT("StopJukebox"));
                });
            }, [&] {
                F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetGenerateOverlapEvents"), { F.Bool(true) });
                FK2Val MusOn = F.BoolAnd(F.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("IsPlaying")),
                                         F.ExtGet(JB, JukeboxClass, TEXT("MusicIndex")) != F.Int(-1));
                F.IfElse(MusOn, [&] {
                    F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), { F.Enum(ColEnum, (int64)ECollisionEnabled::QueryOnly) });
                }, [&] {
                    F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), { F.Enum(ColEnum, (int64)ECollisionEnabled::NoCollision) });
                });
            });
        });
        F.End();
    }

    // 3. ApplyMusicSliderVolume()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyMusicSliderVolume"), Diag);
        FK2Val US = F.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        F.If(US.IsValidObj(), [&] {
            FK2Val Raw = F.CallOn(US, UFSDGameUserSettings::StaticClass(), TEXT("GetVolume"),
                                  { FK2Arg::Named(TEXT("volumeType"), F.Enum(StaticEnum<EVolumeType>(), (int64)EVolumeType::Music)) });
            FK2Val Norm = SelFlt(F, Raw > F.Float(1.5f), Raw * F.Float(0.01f), Raw);
            FK2Val Sc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { Norm, F.Float(0.0f), F.Float(1.0f) }) * F.Float(5.0f);
            F.CallOn(F.Var(TEXT("BgmAudioA")), UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), { Sc });
            F.CallOn(F.Var(TEXT("BgmAudioB")), UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), { Sc });
        });
        F.End();
    }

    // 4. SyncMusicPlayback() + OnRep_MusicStateCode
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncMusicPlayback"), Diag);
        F.Set(TEXT("SyncCallCount"), F.Var(TEXT("SyncCallCount")) + F.Int(1));
        FK2Val Code = F.Var(TEXT("MusicStateCode"));
        FK2Val Act  = Code > F.Int(0);
        F.SelfCall(TEXT("ApplyVanillaJukeboxLock"), { FK2Arg::Named(TEXT("bLock"), Act) });
        F.SelfCall(TEXT("ApplyMusicSliderVolume"));
        F.IfElse(Act, [&] {
            FK2Val Path;
            F.SelfCall(TEXT("ResolveBgmTrackPath"), {
                FK2Arg::Named(TEXT("Level"), Code / F.Int(10)),
                FK2Arg::Named(TEXT("Phase"), Code % F.Int(10)),
                FK2Arg::Out(Path, TEXT("TrackPath")),
            });
            F.If(Path != F.Var(TEXT("CurrentTrackPath")), [&] {
                FK2Val Snd = F.LoadAsset(Path, USoundBase::StaticClass());
                F.If(Snd.IsValidObj(), [&] {
                    F.Set(TEXT("CurrentTrackPath"), Path);
                    F.Set(TEXT("bUseChannelB"), !F.Var(TEXT("bUseChannelB")));
                    auto Cross = [&](const TCHAR* FadeOutVar, const TCHAR* FadeInVar) {
                        F.CallOn(F.Var(FadeOutVar), UAudioComponent::StaticClass(), TEXT("FadeOut"),
                                 { FK2Arg::Named(TEXT("FadeOutDuration"), F.Float(0.8f)), FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(0.0f)) });
                        F.CallOn(F.Var(FadeInVar), UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), Snd) });
                        F.CallOn(F.Var(FadeInVar), UAudioComponent::StaticClass(), TEXT("FadeIn"),
                                 { FK2Arg::Named(TEXT("FadeInDuration"), F.Float(0.8f)), FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(1.0f)) });
                    };
                    F.IfElse(F.Var(TEXT("bUseChannelB")), [&] { Cross(TEXT("BgmAudioA"), TEXT("BgmAudioB")); },
                                   [&] { Cross(TEXT("BgmAudioB"), TEXT("BgmAudioA")); });
                });
            });
        }, [&] {
            for (const TCHAR* V : { TEXT("BgmAudioA"), TEXT("BgmAudioB") }) {
                F.CallOn(F.Var(V), UAudioComponent::StaticClass(), TEXT("FadeOut"),
                         { FK2Arg::Named(TEXT("FadeOutDuration"), F.Float(0.6f)), FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(0.0f)) });
            }
            F.Set(TEXT("CurrentTrackPath"), F.Str(TEXT("")));
        });
        F.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("MusicStateCode"), Diag);
        R.SelfCall(TEXT("SyncMusicPlayback"));
        R.End();
    }

    // 5. StartRoundBGM(Level, AlcoholPhase), UpdateAlcoholPhase(NewPhase), StopRoundBGM()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartRoundBGM"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("AlcoholPhase"), IntT),
        });
        FK2Val L = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("Level")), F.Int(1), F.Int(99) });
        FK2Val P = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("AlcoholPhase")), F.Int(0), F.Int(2) });
        F.Set(TEXT("ActiveLevel"), L);
        F.Set(TEXT("ActiveAlcoholPhase"), P);
        F.Set(TEXT("bDGRMusicActive"), F.Bool(true));
        F.Set(TEXT("MusicStateCode"), L * F.Int(10) + P);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UpdateAlcoholPhase"), Diag, { FK2ParamSpec::In(TEXT("NewPhase"), IntT) });
        F.If(F.Var(TEXT("bDGRMusicActive")), [&] {
            FK2Val P = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { F.Param(TEXT("NewPhase")), F.Int(0), F.Int(2) });
            F.Set(TEXT("ActiveAlcoholPhase"), P);
            F.Set(TEXT("MusicStateCode"), F.Var(TEXT("ActiveLevel")) * F.Int(10) + P);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopRoundBGM"), Diag);
        F.Set(TEXT("bDGRMusicActive"), F.Bool(false));
        F.Set(TEXT("MusicStateCode"), F.Int(0));
        F.End();
    }

    // 6. EventGraph: EnforceStreamerModeGuard, HandleStreamerModeChanged, HandleAudioSettingsChanged, DanceClockA/B, BeginPlay
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("EnforceStreamerModeGuard"), Diag);
        Ev.SelfCall(TEXT("ApplyMusicSliderVolume"));
        Ev.IfAnd({ [&] { return Ev.Var(TEXT("MusicStateCode")) > Ev.Int(0); }, [&] { return Ev.Var(TEXT("VanillaJukebox")).IsValidObj(); } }, [&] {
            FK2Val JB  = Ev.Var(TEXT("VanillaJukebox"));
            FK2Val Cue = Ev.ExtGet(JB, JukeboxClass, TEXT("JukeBox_Random_Cue"));
            FK2Val Need = Ev.BoolOr(Ev.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("IsPlaying")),
                                    Ev.ExtGet(JB, JukeboxClass, TEXT("MusicIndex")) != Ev.Int(-1));
            Ev.If(Need, [&] {
                Ev.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("Stop"));
                Ev.Set(TEXT("StreamerGuardCount"), Ev.Var(TEXT("StreamerGuardCount")) + Ev.Int(1));
                Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    Ev.CallOn(JB, JukeboxClass, TEXT("StopJukebox"));
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleStreamerModeChanged"), Diag, { FK2ParamSpec::In(TEXT("NewValue"), BoolT) });
        Ev.SelfCall(TEXT("EnforceStreamerModeGuard"));
        Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
            FK2Arg::Named(TEXT("Object"), Ev.Self()), FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("EnforceStreamerModeGuard"))),
            FK2Arg::Named(TEXT("Time"), Ev.Float(0.05f)), FK2Arg::Named(TEXT("bLooping"), Ev.Bool(false)),
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleAudioSettingsChanged"), Diag);
        Ev.SelfCall(TEXT("ApplyMusicSliderVolume"));
        Ev.End();
    }
    for (int32 Ch = 0; Ch < 2; ++Ch) {
        FEdGraphPinType SoundT = FK2Emitter::PinObject(USoundWave::StaticClass());
        SoundT.bIsConst = true;
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, Ch ? TEXT("DanceClockB") : TEXT("DanceClockA"), Diag, {
            FK2ParamSpec::In(TEXT("PlayingSoundWave"), SoundT),
            FK2ParamSpec::In(TEXT("PlaybackPercent"),  FltT),
        });
        Ev.If(Ev.Var(TEXT("bUseChannelB")) == Ev.Bool(Ch != 0), [&] {
            Ev.If(!Ev.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
                FK2Val A = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(FemmeClass) });
                Ev.TryCast(A, FemmeClass, [&](const FK2Val& FM) { Ev.Set(TEXT("DanceFemme"), FM); });
            });
            FK2Val FM = Ev.Var(TEXT("DanceFemme"));
            Ev.If(FM.IsValidObj(), [&] {
                FK2Val Lv = Ev.Var(TEXT("MusicStateCode")) / Ev.Int(10);
                auto Prof = [&](const float V[5]) {
                    FK2Val R = Ev.Float(V[0]);
                    for (int32 L = 2; L <= 5; ++L) R = SelFlt(Ev, Lv >= Ev.Int(L), Ev.Float(V[L - 1]), R);
                    return R;
                };
                const float Durs[5] = { 96.f, 90.f, 89.6f, 82.5f, 81.2307708f };
                const float Bpms[5] = { 125.f, 96.f, 150.f, 128.f, 130.f };
                const float Offs[5] = { 0.01f, 0.00f, 0.01f, 0.01f, 0.01f };
                Ev.ExtSet(FM, FemmeClass, TEXT("MusicClockSeconds"), Ev.Param(TEXT("PlaybackPercent")) * Prof(Durs));
                Ev.ExtSet(FM, FemmeClass, TEXT("MusicClockStamp"),   Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetAudioTimeSeconds")));
                Ev.ExtSet(FM, FemmeClass, TEXT("MusicClockBpm"),     Prof(Bpms));
                Ev.ExtSet(FM, FemmeClass, TEXT("MusicClockOffset"),  Prof(Offs));
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val US = Ev.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        Ev.If(US.IsValidObj(), [&] {
            Ev.BindDelegate(US, UFSDGameUserSettings::StaticClass(), TEXT("OnJukeboxStreamerModeChanged"), TEXT("HandleStreamerModeChanged"));
            Ev.BindDelegate(US, UFSDGameUserSettings::StaticClass(), TEXT("OnSettingsChanged"), TEXT("HandleAudioSettingsChanged"));
            Ev.SelfCall(TEXT("ApplyMusicSliderVolume"));
        });
        Ev.If(Ev.Var(TEXT("MusicStateCode")) > Ev.Int(0), [&] { Ev.SelfCall(TEXT("SyncMusicPlayback")); });
        Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
            FK2Arg::Named(TEXT("Object"), Ev.Self()), FK2Arg::Named(TEXT("FunctionName"), Ev.Str(TEXT("EnforceStreamerModeGuard"))),
            FK2Arg::Named(TEXT("Time"), Ev.Float(1.0f)), FK2Arg::Named(TEXT("bLooping"), Ev.Bool(true)),
        });
        Ev.BindDelegate(Ev.Var(TEXT("BgmAudioA")), UAudioComponent::StaticClass(), TEXT("OnAudioPlaybackPercent"), TEXT("DanceClockA"));
        Ev.BindDelegate(Ev.Var(TEXT("BgmAudioB")), UAudioComponent::StaticClass(), TEXT("OnAudioPlaybackPercent"), TEXT("DanceClockB"));
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true); CDO->bAlwaysRelevant = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
