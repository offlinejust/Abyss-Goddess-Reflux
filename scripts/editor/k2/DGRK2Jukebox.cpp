#include "DGRK2Jukebox.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"

#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "EVolumeType.h"
#include "Engine/EngineTypes.h"
#include "FSDGameUserSettings.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {

UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr) {
    if (!JukeboxStub || !JukeboxStub->GeneratedClass) {
        OutErr = TEXT("Null JukeboxStub passed to BuildJukeboxController");
        return nullptr;
    }
    UClass* JukeboxClass = JukeboxStub->GeneratedClass;
    UClass* FemmeClass = DGRBP::RequireAsset<UClass>(
        TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"), OutErr);
    if (!FemmeClass) return nullptr;

    USoundClass* MusicJukeboxClass = Cast<USoundClass>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("Music_JukeBox"), USoundClass::StaticClass()));
    USoundAttenuation* GenericAtten = Cast<USoundAttenuation>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("GenericSoundAttenuation"), USoundAttenuation::StaticClass()));

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_JukeboxController"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_JukeboxController"); return nullptr; }

    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    for (const TCHAR* CompName : { TEXT("BgmAudioA"), TEXT("BgmAudioB") }) {
        USCS_Node* Node = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), CompName, RootNode);
        if (UAudioComponent* AC = Infra::ConfigureAudio(Node, MusicJukeboxClass, GenericAtten, false)) {
            AC->VolumeMultiplier = 5.0f;
            AC->bOverrideAttenuation = true;
            AC->AttenuationOverrides.bAttenuate = true;
            AC->AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
            AC->AttenuationOverrides.AttenuationShapeExtents = FVector(1600.0f, 1600.0f, 1600.0f);
            AC->AttenuationOverrides.FalloffDistance = 2600.0f;
            AC->AttenuationOverrides.bAttenuateWithLPF = false;
        }
    }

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
    FK2Emitter::AddVariable(BP, TEXT("CurrentTrackPath"),    StrT,  { TEXT("") },      Diag);
    FK2Emitter::AddVariable(BP, TEXT("TrackStartAudioTime"), FltT,  { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(BP, TEXT("CurrentTrackLevel"),   IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("bVanillaLocked"),         BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bLastPushedJukeboxDance"), BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("StreamerGuardCount"),     IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("SyncCallCount"),      IntT,  { TEXT("0") },     Diag);
    FK2Emitter::AddVariable(BP, TEXT("BgmCache"),           FK2Emitter::PinMap(StrT, FK2Emitter::PinObject(USoundBase::StaticClass())), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("PendingBgmPath"),     StrT,  { TEXT("") },      Diag);
    FK2Emitter::AddVariable(BP, TEXT("PendingBgmStartT"),   FltT,  { TEXT("0.0") },   Diag);
    FK2Emitter::AddVariable(BP, TEXT("LastVanillaMusicIdx"), IntT, { TEXT("-2") },    Diag);
    FK2Emitter::AddVariable(BP, TEXT("VanillaTrackStartT"), FltT,  { TEXT("0.0") },   Diag);

    // 1. ResolveBgmTrackPath(Level, Phase) -> TrackPath [Pure] (cycles 1..5 on Level 6+: 6->1, 7->2, 8->3, 9->4, 10->5)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveBgmTrackPath"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("Phase"), IntT),
            FK2ParamSpec::Out(TEXT("TrackPath"), StrT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        FK2Val EffL = ((K2Ops::MaxInt(F, F.Param(TEXT("Level")), F.Int(1)) - 1) % 5) + 1;
        FK2Val P = F.Param(TEXT("Phase"));
        FK2Val Base = K2Ops::SelectString(F, EffL >= 5, F.Str(TEXT("bgm060")),
            K2Ops::SelectString(F, EffL == 4, F.Str(TEXT("bgm050")),
                K2Ops::SelectString(F, EffL == 3, F.Str(TEXT("bgm040")),
                    K2Ops::SelectString(F, EffL == 2, F.Str(TEXT("bgm030")), F.Str(TEXT("bgm020"))))));
        FK2Val Suf  = K2Ops::SelectString(F, P >= 2, F.Str(TEXT("_4")), K2Ops::SelectString(F, P == 1, F.Str(TEXT("_2")), F.Str(TEXT("_1"))));
        FK2Val Stem = Base + Suf;
        F.Set(TEXT("TrackPath"), F.Str(TEXT("/Game/DGR_Mod/Audio/BGM/SW_DGR_")) + Stem + F.Str(TEXT(".SW_DGR_")) + Stem);
        F.End();
    }

    UEnum* ColEnum = StaticEnum<ECollisionEnabled::Type>();

    // 2. ApplyVanillaJukeboxLock(bLock) & 3. ApplyMusicSliderVolume()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyVanillaJukeboxLock"), Diag, { FK2ParamSpec::In(TEXT("bLock"), BoolT) });
        F.If(!F.Var(TEXT("VanillaJukebox")).IsValidObj(), [&] {
            F.TryCast(K2Ops::GetActorOfClass(F, JukeboxClass), JukeboxClass, [&](const FK2Val& JB) { F.Set(TEXT("VanillaJukebox"), JB); });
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
                    F.ExtGet(JB, JukeboxClass, TEXT("MusicIndex")) != -1);
                F.IfElse(MusOn, [&] {
                    F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), { F.Enum(ColEnum, (int64)ECollisionEnabled::QueryOnly) });
                }, [&] {
                    F.CallOn(DS, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), { F.Enum(ColEnum, (int64)ECollisionEnabled::NoCollision) });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyMusicSliderVolume"), Diag);
        FK2Val US = F.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        F.If(US.IsValidObj(), [&] {
            FK2Val Raw  = F.CallOn(US, UFSDGameUserSettings::StaticClass(), TEXT("GetVolume"),
                { FK2Arg::Named(TEXT("volumeType"), F.Enum(StaticEnum<EVolumeType>(), (int64)EVolumeType::Music)) });
            FK2Val Norm = K2Ops::SelectFloat(F, Raw > 1.5f, Raw * 0.01f, Raw);
            FK2Val Sc   = K2Ops::ClampFloat(F, Norm, F.Float(0.0f), F.Float(1.0f)) * 5.0f;
            F.CallOn(F.Var(TEXT("BgmAudioA")), UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), { Sc });
            F.CallOn(F.Var(TEXT("BgmAudioB")), UAudioComponent::StaticClass(), TEXT("SetVolumeMultiplier"), { Sc });
        });
        F.End();
    }

    static const float BgmDurs[5] = { 96.f, 90.f, 89.6f, 82.5f, 81.2307708f };
    static const float BgmBpms[5] = { 125.f, 96.f, 150.f, 128.f, 130.f };
    static const float BgmOffs[5] = { 0.01f, 0.00f, 0.01f, 0.01f, 0.01f };
    auto SelectProfile = [](FK2Builder& F, const FK2Val& Lv, const float Vals[5]) {
        FK2Val EffL = ((K2Ops::MaxInt(F, Lv, F.Int(1)) - 1) % 5) + 1;
        FK2Val R = F.Float(Vals[0]);
        for (int32 L = 2; L <= 5; ++L) {
            R = K2Ops::SelectFloat(F, EffL >= L, F.Float(Vals[L - 1]), R);
        }
        return R;
    };

    // 4. PlayLoadedBgmTrack + Async BGM Load Events + SyncMusicPlayback() + OnRep_MusicStateCode
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayLoadedBgmTrack"), Diag, {
            FK2ParamSpec::In(TEXT("InSound"),  FK2Emitter::PinObject(USoundBase::StaticClass())),
            FK2ParamSpec::In(TEXT("InPath"),   StrT),
            FK2ParamSpec::In(TEXT("InStartT"), FltT),
        });
        F.If(F.Param(TEXT("InSound")).IsValidObj(), [&] {
            F.Set(TEXT("CurrentTrackPath"), F.Param(TEXT("InPath")));
            F.Set(TEXT("bUseChannelB"), !F.Var(TEXT("bUseChannelB")));
            auto Crossfade = [&](const TCHAR* FadeOutVar, const TCHAR* FadeInVar) {
                F.CallOn(F.Var(FadeOutVar), UAudioComponent::StaticClass(), TEXT("FadeOut"), {
                    FK2Arg::Named(TEXT("FadeOutDuration"), F.Float(0.8f)),
                    FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(0.0f)),
                });
                F.CallOn(F.Var(FadeInVar), UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), F.Param(TEXT("InSound"))) });
                F.CallOn(F.Var(FadeInVar), UAudioComponent::StaticClass(), TEXT("FadeIn"), {
                    FK2Arg::Named(TEXT("FadeInDuration"),  F.Float(0.8f)),
                    FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(1.0f)),
                    FK2Arg::Named(TEXT("StartTime"),       F.Param(TEXT("InStartT"))),
                });
            };
            F.IfElse(F.Var(TEXT("bUseChannelB")), [&] { Crossfade(TEXT("BgmAudioA"), TEXT("BgmAudioB")); },
                                                  [&] { Crossfade(TEXT("BgmAudioB"), TEXT("BgmAudioA")); });
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleBgmAsyncLoaded"), Diag, {
            FK2ParamSpec::In(TEXT("Loaded"), FK2Emitter::PinObject(UObject::StaticClass())),
        });
        Ev.TryCast(Ev.Param(TEXT("Loaded")), USoundBase::StaticClass(), [&](const FK2Val& Snd) {
            FK2Val ActualPath = Ev.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetPathName"), { Snd });
            Ev.If(K2Ops::StringLength(Ev, ActualPath) > 0, [&] {
                Ev.MapAdd(Ev.Var(TEXT("BgmCache")), ActualPath, Snd);
                FK2Val IsTarget = K2Ops::StringEqualsIgnoreCase(Ev, ActualPath, Ev.Var(TEXT("PendingBgmPath")));
                Ev.If(Ev.BoolAnd(Ev.BoolAnd(Ev.Var(TEXT("MusicStateCode")) > 0, IsTarget),
                                 Ev.Var(TEXT("CurrentTrackPath")) != ActualPath), [&] {
                    Ev.SelfCall(TEXT("PlayLoadedBgmTrack"), {
                        FK2Arg::Named(TEXT("InSound"),  Snd),
                        FK2Arg::Named(TEXT("InPath"),   ActualPath),
                        FK2Arg::Named(TEXT("InStartT"), Ev.Var(TEXT("PendingBgmStartT"))),
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("RequestAsyncLoadBgm"), Diag, {
            FK2ParamSpec::In(TEXT("InPath"), StrT),
        });
        Ev.AsyncLoadAsset(Ev.Param(TEXT("InPath")), TEXT("HandleBgmAsyncLoaded"));
        Ev.End();
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncMusicPlayback"), Diag);
        F.Set(TEXT("SyncCallCount"), F.Var(TEXT("SyncCallCount")) + 1);
        FK2Val Code = F.Var(TEXT("MusicStateCode"));
        FK2Val Act  = Code > 0;
        F.SelfCall(TEXT("ApplyVanillaJukeboxLock"), { FK2Arg::Named(TEXT("bLock"), Act) });
        F.SelfCall(TEXT("ApplyMusicSliderVolume"));
        F.If(!F.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
            F.TryCast(K2Ops::GetActorOfClass(F, FemmeClass), FemmeClass, [&](const FK2Val& FM) { F.Set(TEXT("DanceFemme"), FM); });
        });
        F.IfElse(Act, [&] {
            F.IfAnd({
                [&] { return F.Call(AActor::StaticClass(), TEXT("HasAuthority")); },
                [&] { return F.Var(TEXT("DanceFemme")).IsValidObj(); },
            }, [&] {
                F.Set(TEXT("bLastPushedJukeboxDance"), false);
                F.CallOn(F.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetJukeboxDanceMode"), {
                    FK2Arg::Named(TEXT("bDance"), F.Bool(false)),
                });
            });
            FK2Val Lv   = Code / 10;
            FK2Val Now  = K2Ops::GetAudioTimeSeconds(F);
            FK2Val Dur  = SelectProfile(F, Lv, BgmDurs);
            FK2Val Bpm  = SelectProfile(F, Lv, BgmBpms);
            FK2Val Off  = SelectProfile(F, Lv, BgmOffs);
            FK2Val Path;
            F.SelfCall(TEXT("ResolveBgmTrackPath"), {
                FK2Arg::Named(TEXT("Level"), Lv),
                FK2Arg::Named(TEXT("Phase"), Code % 10),
                FK2Arg::Out(Path, TEXT("TrackPath")),
            });
            F.If(Path != F.Var(TEXT("CurrentTrackPath")), [&] {
                FK2Val SameLv  = F.BoolAnd(Lv == F.Var(TEXT("CurrentTrackLevel")), F.Var(TEXT("CurrentTrackLevel")) > 0);
                FK2Val Elapsed = K2Ops::FMax(F, Now - F.Var(TEXT("TrackStartAudioTime")), F.Float(0.0f));
                FK2Val Wrapped = Elapsed - (K2Ops::IntToFloat(F, K2Ops::FloorFloat(F, Elapsed / Dur)) * Dur);
                F.Local(TEXT("L_StartT"), K2Ops::SelectFloat(F, SameLv, Wrapped, F.Float(0.0f)));
                F.Set(TEXT("TrackStartAudioTime"), Now - F.Var(TEXT("L_StartT")));
                F.Set(TEXT("CurrentTrackLevel"),   Lv);
                F.If(F.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetMusicBeatClock"), {
                        FK2Arg::Named(TEXT("ClockSec"), F.Var(TEXT("L_StartT"))),
                        FK2Arg::Named(TEXT("Stamp"),    Now),
                        FK2Arg::Named(TEXT("Bpm"),      Bpm),
                        FK2Arg::Named(TEXT("Offset"),   Off),
                    });
                });
                FK2Val CachedSnd;
                F.IfElse(F.MapTryGet(F.Var(TEXT("BgmCache")), Path, CachedSnd), [&] {
                    F.SelfCall(TEXT("PlayLoadedBgmTrack"), {
                        FK2Arg::Named(TEXT("InSound"),  CachedSnd),
                        FK2Arg::Named(TEXT("InPath"),   Path),
                        FK2Arg::Named(TEXT("InStartT"), F.Var(TEXT("L_StartT"))),
                    });
                }, [&] {
                    F.Set(TEXT("PendingBgmPath"),   Path);
                    F.Set(TEXT("PendingBgmStartT"), F.Var(TEXT("L_StartT")));
                    F.SelfCall(TEXT("RequestAsyncLoadBgm"), { FK2Arg::Named(TEXT("InPath"), Path) });
                });
            });
        }, [&] {
            for (const TCHAR* V : { TEXT("BgmAudioA"), TEXT("BgmAudioB") }) {
                F.CallOn(F.Var(V), UAudioComponent::StaticClass(), TEXT("FadeOut"), {
                    FK2Arg::Named(TEXT("FadeOutDuration"), F.Float(0.6f)),
                    FK2Arg::Named(TEXT("FadeVolumeLevel"), F.Float(0.0f)),
                });
            }
            F.Set(TEXT("CurrentTrackPath"),    TEXT(""));
            F.Set(TEXT("CurrentTrackLevel"),   0);
            F.Set(TEXT("TrackStartAudioTime"), 0.0f);
            F.If(F.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetMusicBeatClock"), {
                    FK2Arg::Named(TEXT("ClockSec"), F.Float(0.0f)),
                    FK2Arg::Named(TEXT("Stamp"),    F.Float(0.0f)),
                    FK2Arg::Named(TEXT("Bpm"),      F.Float(0.0f)),
                    FK2Arg::Named(TEXT("Offset"),   F.Float(0.0f)),
                });
            });
        });
        F.End();
    }
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("MusicStateCode"), Diag);
        R.SelfCall(TEXT("SyncMusicPlayback"));
        R.End();
    }

    // 5. StartRoundBGM, UpdateAlcoholPhase, StopRoundBGM
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StartRoundBGM"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT),
            FK2ParamSpec::In(TEXT("AlcoholPhase"), IntT),
        });
        FK2Val L = K2Ops::ClampInt(F, F.Param(TEXT("Level")),        F.Int(1), F.Int(99));
        FK2Val P = K2Ops::ClampInt(F, F.Param(TEXT("AlcoholPhase")), F.Int(0), F.Int(2));
        F.Set(TEXT("ActiveLevel"),        L);
        F.Set(TEXT("ActiveAlcoholPhase"), P);
        F.Set(TEXT("bDGRMusicActive"),    true);
        F.Set(TEXT("MusicStateCode"),     (L * 10) + P);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UpdateAlcoholPhase"), Diag, { FK2ParamSpec::In(TEXT("NewPhase"), IntT) });
        F.If(F.Var(TEXT("bDGRMusicActive")), [&] {
            FK2Val P = K2Ops::ClampInt(F, F.Param(TEXT("NewPhase")), F.Int(0), F.Int(2));
            F.Set(TEXT("ActiveAlcoholPhase"), P);
            F.Set(TEXT("MusicStateCode"),     (F.Var(TEXT("ActiveLevel")) * 10) + P);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopRoundBGM"), Diag);
        F.Set(TEXT("bDGRMusicActive"), false);
        F.Set(TEXT("MusicStateCode"),  0);
        F.End();
    }

    // 6. Single unified dance clock handler + EventGraph delegates
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HandleDanceClock"), Diag, {
            FK2ParamSpec::In(TEXT("bFromChannelB"),   BoolT),
            FK2ParamSpec::In(TEXT("PlaybackPercent"), FltT),
        });
        F.If(F.Var(TEXT("bUseChannelB")) == F.Param(TEXT("bFromChannelB")), [&] {
            F.If(!F.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
                F.TryCast(K2Ops::GetActorOfClass(F, FemmeClass), FemmeClass, [&](const FK2Val& FM) { F.Set(TEXT("DanceFemme"), FM); });
            });
            FK2Val FM = F.Var(TEXT("DanceFemme"));
            F.If(FM.IsValidObj(), [&] {
                FK2Val Lv   = F.Var(TEXT("MusicStateCode")) / 10;
                FK2Val Now  = K2Ops::GetAudioTimeSeconds(F);
                FK2Val ClkS = F.Param(TEXT("PlaybackPercent")) * SelectProfile(F, Lv, BgmDurs);
                F.Set(TEXT("TrackStartAudioTime"), Now - ClkS);
                F.CallOn(FM, FemmeClass, TEXT("SetMusicBeatClock"), {
                    FK2Arg::Named(TEXT("ClockSec"), ClkS),
                    FK2Arg::Named(TEXT("Stamp"),    Now),
                    FK2Arg::Named(TEXT("Bpm"),      SelectProfile(F, Lv, BgmBpms)),
                    FK2Arg::Named(TEXT("Offset"),   SelectProfile(F, Lv, BgmOffs)),
                });
            });
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("EnforceStreamerModeGuard"), Diag);
        Ev.SelfCall(TEXT("ApplyMusicSliderVolume"));
        Ev.IfElse(Ev.Var(TEXT("MusicStateCode")) > 0, [&] {
            Ev.If(Ev.Var(TEXT("VanillaJukebox")).IsValidObj(), [&] {
                FK2Val JB   = Ev.Var(TEXT("VanillaJukebox"));
                FK2Val Cue  = Ev.ExtGet(JB, JukeboxClass, TEXT("JukeBox_Random_Cue"));
                FK2Val Need = Ev.BoolOr(Ev.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("IsPlaying")),
                    Ev.ExtGet(JB, JukeboxClass, TEXT("MusicIndex")) != -1);
                Ev.If(Need, [&] {
                    Ev.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("Stop"));
                    Ev.Set(TEXT("StreamerGuardCount"), Ev.Var(TEXT("StreamerGuardCount")) + 1);
                    Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                        Ev.CallOn(JB, JukeboxClass, TEXT("StopJukebox"));
                    });
                });
            });
        }, [&] {
            // Outside active rounds: sync vanilla jukebox BPM beat clock on EVERY client + dance mode on server
            Ev.If(!Ev.Var(TEXT("VanillaJukebox")).IsValidObj(), [&] {
                Ev.TryCast(K2Ops::GetActorOfClass(Ev, JukeboxClass), JukeboxClass, [&](const FK2Val& JB) { Ev.Set(TEXT("VanillaJukebox"), JB); });
            });
            Ev.If(!Ev.Var(TEXT("DanceFemme")).IsValidObj(), [&] {
                Ev.TryCast(K2Ops::GetActorOfClass(Ev, FemmeClass), FemmeClass, [&](const FK2Val& FM) { Ev.Set(TEXT("DanceFemme"), FM); });
            });
            Ev.IfAnd({ [&] { return Ev.Var(TEXT("VanillaJukebox")).IsValidObj(); }, [&] { return Ev.Var(TEXT("DanceFemme")).IsValidObj(); } }, [&] {
                FK2Val JB  = Ev.Var(TEXT("VanillaJukebox"));
                FK2Val Cue = Ev.ExtGet(JB, JukeboxClass, TEXT("JukeBox_Random_Cue"));
                FK2Val MIdx = Ev.ExtGet(JB, JukeboxClass, TEXT("MusicIndex"));
                FK2Val Playing = Ev.Select(Cue.IsValidObj(), BoolT, [&] {
                    return Ev.BoolAnd(Ev.CallOn(Cue, UAudioComponent::StaticClass(), TEXT("IsPlaying")), MIdx != -1);
                }, [&] { return Ev.Bool(false); });
                Ev.Local(TEXT("L_JbPlay"), Playing);
                Ev.IfElse(Ev.Var(TEXT("L_JbPlay")), [&] {
                    Ev.If(MIdx != Ev.Var(TEXT("LastVanillaMusicIdx")), [&] {
                        Ev.Set(TEXT("LastVanillaMusicIdx"), MIdx);
                        FK2Val NowT = K2Ops::GetAudioTimeSeconds(Ev);
                        Ev.Set(TEXT("VanillaTrackStartT"), NowT);
                        static const float VanillaBpms[8] = { 128.f, 124.f, 120.f, 130.f, 126.f, 122.f, 132.f, 125.f };
                        FK2Val ModI = K2Ops::MaxInt(Ev, MIdx, Ev.Int(0)) % 8;
                        FK2Val TrackBpm = Ev.Float(VanillaBpms[0]);
                        for (int32 bi = 1; bi < 8; ++bi) {
                            TrackBpm = K2Ops::SelectFloat(Ev, ModI == bi, Ev.Float(VanillaBpms[bi]), TrackBpm);
                        }
                        Ev.CallOn(Ev.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetMusicBeatClock"), {
                            FK2Arg::Named(TEXT("ClockSec"), Ev.Float(0.0f)),
                            FK2Arg::Named(TEXT("Stamp"),    NowT),
                            FK2Arg::Named(TEXT("Bpm"),      TrackBpm),
                            FK2Arg::Named(TEXT("Offset"),   Ev.Float(0.0f)),
                        });
                    });
                }, [&] {
                    Ev.If(Ev.Var(TEXT("LastVanillaMusicIdx")) != -1, [&] {
                        Ev.Set(TEXT("LastVanillaMusicIdx"), -1);
                        Ev.CallOn(Ev.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetMusicBeatClock"), {
                            FK2Arg::Named(TEXT("ClockSec"), Ev.Float(0.0f)),
                            FK2Arg::Named(TEXT("Stamp"),    Ev.Float(0.0f)),
                            FK2Arg::Named(TEXT("Bpm"),      Ev.Float(0.0f)),
                            FK2Arg::Named(TEXT("Offset"),   Ev.Float(0.0f)),
                        });
                    });
                });
                Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    Ev.If(Ev.Var(TEXT("L_JbPlay")) != Ev.Var(TEXT("bLastPushedJukeboxDance")), [&] {
                        Ev.Set(TEXT("bLastPushedJukeboxDance"), Ev.Var(TEXT("L_JbPlay")));
                        Ev.CallOn(Ev.Var(TEXT("DanceFemme")), FemmeClass, TEXT("SetJukeboxDanceMode"), {
                            FK2Arg::Named(TEXT("bDance"), Ev.Var(TEXT("L_JbPlay"))),
                        });
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("EnforceStreamerModeGuardOnce"), Diag);
        Ev.SelfCall(TEXT("EnforceStreamerModeGuard"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleStreamerModeChanged"), Diag, { FK2ParamSpec::In(TEXT("NewValue"), BoolT) });
        Ev.SelfCall(TEXT("EnforceStreamerModeGuard"));
        K2Ops::SetSelfTimer(Ev, TEXT("EnforceStreamerModeGuardOnce"), Ev.Float(0.05f));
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
        Ev.SelfCall(TEXT("HandleDanceClock"), {
            FK2Arg::Named(TEXT("bFromChannelB"),   Ev.Bool(Ch != 0)),
            FK2Arg::Named(TEXT("PlaybackPercent"), Ev.Param(TEXT("PlaybackPercent"))),
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val US = Ev.Call(UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"));
        Ev.If(US.IsValidObj(), [&] {
            Ev.BindDelegate(US, UFSDGameUserSettings::StaticClass(), TEXT("OnJukeboxStreamerModeChanged"), TEXT("HandleStreamerModeChanged"));
            Ev.BindDelegate(US, UFSDGameUserSettings::StaticClass(), TEXT("OnSettingsChanged"),            TEXT("HandleAudioSettingsChanged"));
            Ev.SelfCall(TEXT("ApplyMusicSliderVolume"));
        });
        Ev.If(Ev.Var(TEXT("MusicStateCode")) > 0, [&] { Ev.SelfCall(TEXT("SyncMusicPlayback")); });
        K2Ops::SetSelfTimer(Ev, TEXT("EnforceStreamerModeGuard"), Ev.Float(0.5f), true);
        Ev.BindDelegate(Ev.Var(TEXT("BgmAudioA")), UAudioComponent::StaticClass(), TEXT("OnAudioPlaybackPercent"), TEXT("DanceClockA"));
        Ev.BindDelegate(Ev.Var(TEXT("BgmAudioB")), UAudioComponent::StaticClass(), TEXT("OnAudioPlaybackPercent"), TEXT("DanceClockB"));
        Ev.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
