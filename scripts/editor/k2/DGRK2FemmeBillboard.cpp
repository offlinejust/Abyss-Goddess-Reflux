#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"

#include "Components/ActorComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "InstantUsable.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetStringLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

namespace DGRK2 {
namespace {

void FemmeLoadTexToVar(FK2Builder& F, const FK2Val& PathStr, FName DestVar) {
    F.IfElse(K2Ops::StringLength(F, PathStr) > 0, [&] {
        FK2Val Cached;
        F.IfElse(F.MapTryGet(F.Var(TEXT("AtlasTexCache")), PathStr, Cached), [&] {
            F.Set(DestVar, Cached);
        }, [&] {
            FK2Val Loaded = F.LoadAsset(PathStr, UTexture2D::StaticClass());
            F.If(Loaded.IsValidObj(), [&] { F.MapAdd(F.Var(TEXT("AtlasTexCache")), PathStr, Loaded); });
            F.Set(DestVar, Loaded);
        });
    }, [&] {
        F.Set(DestVar, F.NullObj(UTexture2D::StaticClass()));
    });
}

} // namespace

UBlueprint* BuildFemmeBillboard(FString& OutErr) {
    UStaticMesh* PlaneMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    if (!PlaneMesh) return nullptr;
    UMaterialInterface* SubUVMat = BuildOrUpdateSubUVBillboardMaterial(OutErr);
    if (!SubUVMat) return nullptr;
    UDataTable* FamAnimsDT       = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnims.DT_DGR_FamAnims"), OutErr);
    UDataTable* FamMouthDT       = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamMouthTable.DT_DGR_FamMouthTable"), OutErr);
    UDataTable* FamAnimChooserDT = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_FamAnimChooser.DT_DGR_FamAnimChooser"), OutErr);
    UDataTable* FlipbooksDT      = DGRBP::RequireAsset<UDataTable>(TEXT("/Game/DGR_Mod/Data/Tables/DT_DGR_Flipbooks.DT_DGR_Flipbooks"), OutErr);
    UTexture2D* StandTex         = DGRBP::RequireAsset<UTexture2D>(TEXT("/Game/DGR_Mod/Media/Sprites/FamStand/T_FAM_STAND1_I_TYPEA.T_FAM_STAND1_I_TYPEA"), OutErr);
    UTexture2D* StandTex2        = DGRBP::RequireAsset<UTexture2D>(TEXT("/Game/DGR_Mod/Media/Sprites/FamStand/T_FAM_STAND2_I_TYPEA.T_FAM_STAND2_I_TYPEA"), OutErr);
    if (!FamAnimsDT || !FamMouthDT || !FamAnimChooserDT || !FlipbooksDT || !FlipbooksDT->RowStruct || !StandTex || !StandTex2) {
        OutErr = TEXT("Missing required FemmeBillboard DataTables or StandTex");
        return nullptr;
    }

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_FemmeBillboard"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_FemmeBillboard"); return nullptr; }

    // SCS Components
    USCS_Node* RootNode     = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* MeshNode     = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BillboardMesh"), RootNode);
    USCS_Node* VfxPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("VfxWorldPivot"), RootNode);
    USCS_Node* VfxNode      = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("VfxOverlayPlane"), VfxPivotNode);
    USCS_Node* AudioNode    = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("VoiceAudio"), RootNode);
    USCS_Node* LightNode    = DGRBP::AddSCSComponent(BP, UPointLightComponent::StaticClass(), TEXT("FemmeCombatLight"), RootNode);
    USCS_Node* BrColNode    = DGRBP::AddSCSComponent(BP, UBoxComponent::StaticClass(), TEXT("BackroomUseCollider"), RootNode);
    USCS_Node* BrUsaNode    = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("BackroomUsable"));

    if (UBoxComponent* BC = Cast<UBoxComponent>(BrColNode->ComponentTemplate)) {
        BC->SetBoxExtent(FVector(75.0f, 75.0f, 75.0f));
        BC->SetRelativeLocation(FVector(0.0f, 0.0f, 55.0f));
        BC->SetCollisionProfileName(TEXT("Useable"));
        BC->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        BC->SetSimulatePhysics(false);
    }
    if (UInstantUsable* BU = Cast<UInstantUsable>(BrUsaNode->ComponentTemplate)) {
        Infra::ConfigureInstantUsable(BU, UTF8_TO_TCHAR(u8"Осмотреть Фамм"), 15);
        BU->SetCanUse(false);
    }

    if (UPointLightComponent* PL = Cast<UPointLightComponent>(LightNode->ComponentTemplate)) {
        PL->SetRelativeLocation(FVector(0.0f, 0.0f, 148.0f));
        PL->SetIntensity(1200.0f);
        PL->AttenuationRadius = 280.0f;
        PL->SourceRadius = 28.0f;
        PL->SetLightColor(FLinearColor(1.0f, 0.86f, 0.94f));
        PL->SetCastShadows(false);
        PL->SetVisibility(false);
    }

    const FMatrix OrientMat(FVector(0.f, -1.f, 0.f), FVector(0.f, 0.f, -1.f), FVector(1.f, 0.f, 0.f), FVector::ZeroVector);
    if (UStaticMeshComponent* VfxTpl = Infra::ConfigureStaticMesh(VfxNode, PlaneMesh, FVector::ZeroVector, OrientMat.Rotator(), FVector(0.68f, 0.68f, 1.0f), true, SubUVMat)) {
        VfxTpl->SetCastShadow(false);
        VfxTpl->SetVisibility(false);
    }
    if (UStaticMeshComponent* MeshTpl = Infra::ConfigureStaticMesh(MeshNode, PlaneMesh, FVector(0.0f, 0.0f, 95.0f), OrientMat.Rotator(), FVector(0.98f, 1.90f, 1.0f), true, SubUVMat)) {
        MeshTpl->SetCastShadow(false);
    }

    USoundClass* SpeakDwarfClass = Cast<USoundClass>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SpeakDwarf"), USoundClass::StaticClass()));
    USoundAttenuation* SpeakAtten = Cast<USoundAttenuation>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("SpeakAttenation"), USoundAttenuation::StaticClass()));
    if (UAudioComponent* AudioTpl = Infra::ConfigureAudio(AudioNode, SpeakDwarfClass, SpeakAtten, false)) {
        AudioTpl->SetRelativeLocation(FVector(0.0f, 0.0f, 155.0f));
        AudioTpl->bOverrideAttenuation = false;
        AudioTpl->VolumeMultiplier = 1.0f;
    }

    // Member variables
    FK2Diag Diag;
    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec Sp; Sp.DefaultValue = Def; Sp.bReplicated = bRep; Sp.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();
    const FEdGraphPinType NmT   = FK2Emitter::PinName();
    const FEdGraphPinType TexT  = FK2Emitter::PinObject(UTexture2D::StaticClass());
    const FEdGraphPinType MidT  = FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass());

    AddV(TEXT("BillboardMID"),           MidT);
    AddV(TEXT("CurrentClipRowName"),     NmT,   TEXT("DA_FamAnim_Idle_A_00"), true, true);
    AddV(TEXT("LastAppliedClipRowName"), NmT,   TEXT("None"));
    AddV(TEXT("bCombatMode"),            BoolT, TEXT("false"), true, true);
    AddV(TEXT("bUseDarkStandPose"),      BoolT, TEXT("false"), true, true);
    AddV(TEXT("bJukeboxDanceMode"),      BoolT, TEXT("false"), true, true);
    AddV(TEXT("JukeboxDanceClipRow"),    NmT,   TEXT("DA_FamAnim_Idle_B_00"), true, true);
    AddV(TEXT("DefaultIdleRowName"),     NmT,   TEXT("DA_FamAnim_Idle_A_00"));
    AddV(TEXT("CurrentIdleRowName"),     NmT,   TEXT("DA_FamAnim_Idle_A_00"), true, false);
    AddV(TEXT("QueuedClipRowName"),      NmT,   TEXT("None"), true, false);
    AddV(TEXT("QueuedClipRowName2"),     NmT,   TEXT("None"), true, false);
    AddV(TEXT("bExitCombatOnClipEnd"),   BoolT, TEXT("false"), true, false);
    AddV(TEXT("bHoldLastFrame"),         BoolT, TEXT("false"), true, false);
    AddV(TEXT("bDefeatSequenceActive"),  BoolT, TEXT("false"), true, false);
    AddV(TEXT("bDefeatHoldIndefinite"),  BoolT, TEXT("false"), true, false);
    AddV(TEXT("DefeatHoldClipRow"),      NmT,   TEXT("None"), true, false);
    AddV(TEXT("DefeatHoldRemaining"),    FltT,  TEXT("0.0"), true, false);
    AddV(TEXT("PukeHoldRemaining"),      FltT,  TEXT("0.0"), true, false);
    AddV(TEXT("PukeSparkDelay"),         FltT,  TEXT("-1.0"), true, false);
    AddV(TEXT("bPukeSparkSpawned"),      BoolT, TEXT("false"));
    AddV(TEXT("ActivePukeSparkComp"),    FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()));
    AddV(TEXT("bGoBackroomAfterDefeat"), BoolT, TEXT("false"), true, false);
    AddV(TEXT("IdleBlinkTimer"),         FltT,  TEXT("0.0"));
    AddV(TEXT("Brightness"),             FltT,  TEXT("0.94"));
    AddV(TEXT("CombatBrightness"),       FltT,  TEXT("1.15"));
    AddV(TEXT("CombatContrastGamma"),    FltT,  TEXT("1.05"));

    AddV(TEXT("CurrentAtlas0"),   TexT);
    AddV(TEXT("CurrentAtlas1"),   TexT);
    AddV(TEXT("Cols0"),           IntT,  TEXT("6"));
    AddV(TEXT("Rows0"),           IntT,  TEXT("5"));
    AddV(TEXT("Frames0"),         IntT,  TEXT("30"));
    AddV(TEXT("Cols1"),           IntT,  TEXT("0"));
    AddV(TEXT("Rows1"),           IntT,  TEXT("0"));
    AddV(TEXT("Frames1"),         IntT,  TEXT("0"));
    AddV(TEXT("TotalFrames"),     IntT,  TEXT("30"));
    AddV(TEXT("CurrentFPS"),      FltT,  TEXT("15.0"));
    AddV(TEXT("bCurrentLooping"), BoolT, TEXT("true"));
    AddV(TEXT("AnimElapsed"),     FltT,  TEXT("0.0"));
    AddV(TEXT("CurrentFrameIdx"), IntT,  TEXT("0"));
    AddV(TEXT("BarSwayElapsed"),  FltT,  TEXT("0.0"));
    AddV(TEXT("bBarSwayActive"),  BoolT, TEXT("false"));

    AddV(TEXT("bHasMouthData"),         BoolT, TEXT("false"));
    AddV(TEXT("MouthSmallTex"),         TexT);
    AddV(TEXT("MouthLargeTex"),         TexT);
    AddV(TEXT("MouthSourceHeight"),     FltT,  TEXT("2160.0"));
    AddV(TEXT("MouthFrameCount"),       IntT,  TEXT("48"));
    AddV(TEXT("MouthFrameRate"),        FltT,  TEXT("24.0"));
    AddV(TEXT("SmallPosU"),             FltT,  TEXT("0.485"));
    AddV(TEXT("SmallPosV"),             FltT,  TEXT("0.391"));
    AddV(TEXT("SmallSizeU"),            FltT,  TEXT("0.030"));
    AddV(TEXT("SmallSizeV"),            FltT,  TEXT("0.020"));
    AddV(TEXT("LargePosU"),             FltT,  TEXT("0.484"));
    AddV(TEXT("LargePosV"),             FltT,  TEXT("0.385"));
    AddV(TEXT("LargeSizeU"),            FltT,  TEXT("0.032"));
    AddV(TEXT("LargeSizeV"),            FltT,  TEXT("0.037"));
    AddV(TEXT("SmallOffsetYStrings"),   FK2Emitter::PinArray(StrT));
    AddV(TEXT("LargeOffsetYStrings"),   FK2Emitter::PinArray(StrT));
    AddV(TEXT("LastEnvelopeValue"),     FltT,  TEXT("0.0"));
    AddV(TEXT("PeakEnvelopeValue"),     FltT,  TEXT("0.0"));
    AddV(TEXT("EnvelopeCallbackCount"), IntT,  TEXT("0"));
    AddV(TEXT("CurrentMouthState"),     IntT,  TEXT("0"));
    AddV(TEXT("bIsSpeaking"),           BoolT, TEXT("false"));
    AddV(TEXT("LastVoiceDuration"),     FltT,  TEXT("0.0"));
    AddV(TEXT("VoiceSafetyTimer"),      FltT,  TEXT("0.0"));

    AddV(TEXT("VfxOverlayMID"),      MidT);
    AddV(TEXT("VfxCols"),            IntT,  TEXT("1"));
    AddV(TEXT("VfxRows"),            IntT,  TEXT("1"));
    AddV(TEXT("VfxTotalFrames"),     IntT,  TEXT("1"));
    AddV(TEXT("VfxFPS"),             FltT,  TEXT("15.0"));
    AddV(TEXT("VfxElapsed"),         FltT,  TEXT("0.0"));
    AddV(TEXT("bVfxPlaying"),        BoolT, TEXT("false"));
    AddV(TEXT("LastVfxFlipbookRow"), NmT,   TEXT("None"));
    AddV(TEXT("bApplyingClip"),      BoolT, TEXT("false"));

    // DanceTiming + Backroom variables
    AddV(TEXT("MusicClockSeconds"),         FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockStamp"),           FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockBpm"),             FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockOffset"),          FltT,  TEXT("0.0"));
    AddV(TEXT("BackroomState"),             IntT,  TEXT("0"), true, true);
    AddV(TEXT("bBackroomEasterEggUsed"),    BoolT, TEXT("false"), true, true);
    AddV(TEXT("PendingPukeClipRow"),        NmT,   TEXT("Puke_00"), true, false);
    AddV(TEXT("bPendingCombatAfterReturn"), BoolT, TEXT("false"), true, false);
    AddV(TEXT("BackroomMoveSegment"),       IntT,  TEXT("0"));
    AddV(TEXT("BackroomTransitionCount"),   IntT,  TEXT("0"));
    AddV(TEXT("AtlasTexCache"),             FK2Emitter::PinMap(StrT, TexT));
    AddV(TEXT("PreloadQueuePaths"),         FK2Emitter::PinArray(StrT));
    AddV(TEXT("PreloadQueueIdx"),           IntT,  TEXT("0"));

    // Forward-declare cross-file functions
    {
        FK2Builder::BeginFunction(BP, TEXT("AdvanceAfterPukeFinished"), Diag).End();
        FK2Builder::BeginFunction(BP, TEXT("TickBackroomMovement"), Diag, { FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT) }).End();
    }

    // 0. SetMusicBeatClock(ClockSec, Stamp, Bpm, Offset)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetMusicBeatClock"), Diag, {
            FK2ParamSpec::In(TEXT("ClockSec"), FltT),
            FK2ParamSpec::In(TEXT("Stamp"),    FltT),
            FK2ParamSpec::In(TEXT("Bpm"),      FltT),
            FK2ParamSpec::In(TEXT("Offset"),   FltT),
        });
        F.Set(TEXT("MusicClockSeconds"), F.Param(TEXT("ClockSec")));
        F.Set(TEXT("MusicClockStamp"),   F.Param(TEXT("Stamp")));
        F.Set(TEXT("MusicClockBpm"),     F.Param(TEXT("Bpm")));
        F.Set(TEXT("MusicClockOffset"),  F.Param(TEXT("Offset")));
        F.End();
    }

    // 1. ApplyClipByRowName(InRowName)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyClipByRowName"), Diag, { FK2ParamSpec::In(TEXT("InRowName"), NmT) });
        FK2Val CanAnimate = F.BoolOr(F.Var(TEXT("bCombatMode")), F.BoolAnd(F.Var(TEXT("bJukeboxDanceMode")), F.Var(TEXT("BackroomState")) == 0));
        F.If(CanAnimate, [&] {
            K2Ops::SetComponentRelLoc(F, F.Var(TEXT("BillboardMesh")), ComputeFemmeContactLocation(F, F.Param(TEXT("InRowName"))));
            K2Ops::SetComponentRelScale(F, F.Var(TEXT("BillboardMesh")), K2Ops::MakeVector(F, 2.24f, 1.26f, 1.0f));
            F.TryRow(FamAnimsDT, F.Param(TEXT("InRowName")), [&](const FK2Val& Anim) {
                F.Set(TEXT("Cols0"),           Anim.Field(TEXT("ColsPage0")));
                F.Set(TEXT("Rows0"),           Anim.Field(TEXT("RowsPage0")));
                F.Set(TEXT("Frames0"),         Anim.Field(TEXT("FramesPage0")));
                F.Set(TEXT("Cols1"),           Anim.Field(TEXT("ColsPage1")));
                F.Set(TEXT("Rows1"),           Anim.Field(TEXT("RowsPage1")));
                F.Set(TEXT("Frames1"),         Anim.Field(TEXT("FramesPage1")));
                F.Set(TEXT("TotalFrames"),     Anim.Field(TEXT("TotalFrames")));
                F.Set(TEXT("CurrentFPS"),      Anim.Field(TEXT("FPS")));
                FK2Val IsBlinkClip = F.Param(TEXT("InRowName")) == F.Name(TEXT("DA_FamAnim_STANDBY_A_TYPEA_MABATAKI"));
                F.Set(TEXT("bCurrentLooping"), F.BoolAnd(Anim.Field(TEXT("bLooping")), !IsBlinkClip));
                F.Set(TEXT("AnimElapsed"),     0.0f);
                F.Set(TEXT("CurrentFrameIdx"), 0);
                F.Set(TEXT("bApplyingClip"),   true);
                F.Set(TEXT("CurrentClipRowName"),     F.Param(TEXT("InRowName")));
                F.Set(TEXT("LastAppliedClipRowName"), F.Param(TEXT("InRowName")));
                F.Set(TEXT("bApplyingClip"),   false);

                FemmeLoadTexToVar(F, Anim.Field(TEXT("AtlasPage0")), TEXT("CurrentAtlas0"));
                FemmeLoadTexToVar(F, Anim.Field(TEXT("AtlasPage1")), TEXT("CurrentAtlas1"));

                F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
                    FK2Val MID = F.Var(TEXT("BillboardMID"));
                    K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),   F.Var(TEXT("CurrentAtlas0")));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),       K2Ops::IntToFloat(F, F.Var(TEXT("Cols0"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),       K2Ops::IntToFloat(F, F.Var(TEXT("Rows0"))));
                    K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"), F.Float(0.0f));
                });

                FK2Val Stripped = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                    FK2Arg::Named(TEXT("SourceString"), Anim.Field(TEXT("ClipID"))),
                    FK2Arg::Named(TEXT("From"), F.Str(TEXT("T_FAM_"))),
                    FK2Arg::Named(TEXT("To"),   F.Str(TEXT(""))),
                });
                F.TryRow(FamMouthDT, K2Ops::StringToName(F, Stripped), [&](const FK2Val& M) {
                    F.Set(TEXT("bHasMouthData"),       true);
                    F.Set(TEXT("MouthSourceHeight"),   K2Ops::IntToFloat(F, M.Field(TEXT("SourceHeight"))));
                    F.Set(TEXT("MouthFrameCount"),     M.Field(TEXT("FrameCount")));
                    F.Set(TEXT("MouthFrameRate"),      M.Field(TEXT("FrameRate")));
                    F.Set(TEXT("SmallPosU"),           M.Field(TEXT("SmallPosU")));
                    F.Set(TEXT("SmallPosV"),           M.Field(TEXT("SmallPosV")));
                    F.Set(TEXT("SmallSizeU"),          M.Field(TEXT("SmallSizeU")));
                    F.Set(TEXT("SmallSizeV"),          M.Field(TEXT("SmallSizeV")));
                    F.Set(TEXT("LargePosU"),           M.Field(TEXT("LargePosU")));
                    F.Set(TEXT("LargePosV"),           M.Field(TEXT("LargePosV")));
                    F.Set(TEXT("LargeSizeU"),          M.Field(TEXT("LargeSizeU")));
                    F.Set(TEXT("LargeSizeV"),          M.Field(TEXT("LargeSizeV")));
                    F.Set(TEXT("SmallOffsetYStrings"), K2Ops::ParseIntoArray(F, M.Field(TEXT("SmallFrameOffsetY_CSV")), TEXT(","), true));
                    F.Set(TEXT("LargeOffsetYStrings"), K2Ops::ParseIntoArray(F, M.Field(TEXT("LargeFrameOffsetY_CSV")), TEXT(","), true));
                    FemmeLoadTexToVar(F, M.Field(TEXT("SmallTexture")), TEXT("MouthSmallTex"));
                    FemmeLoadTexToVar(F, M.Field(TEXT("LargeTexture")), TEXT("MouthLargeTex"));
                }, [&] {
                    F.Set(TEXT("bHasMouthData"), false);
                });
            });
        });
        F.End();
    }

    // 2. StopPukeSparks, SpawnPukeSparks, ApplyStandingPose, RefreshNonCombatVisualState, OnRep_*, SetCombatMode, SetJukeboxDanceMode
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopPukeSparks"), Diag);
        K2Ops::ClearSelfTimer(F, TEXT("StopPukeSparks"));
        F.If(F.Var(TEXT("ActivePukeSparkComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActivePukeSparkComp")), UActorComponent::StaticClass(), TEXT("Deactivate"));
            F.CallOn(F.Var(TEXT("ActivePukeSparkComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), {
                FK2Arg::Named(TEXT("Object"), F.Self()),
            });
            F.Set(TEXT("ActivePukeSparkComp"), F.NullObj(UParticleSystemComponent::StaticClass()));
        });
        F.Set(TEXT("bPukeSparkSpawned"), false);
        F.Set(TEXT("PukeSparkDelay"),    -1.0f);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnPukeSparks"), Diag);
        F.SelfCall(TEXT("StopPukeSparks"));
        F.Set(TEXT("bPukeSparkSpawned"), true);
        FK2Val PS = F.LoadAsset(F.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/P_DiscoStarDust.P_DiscoStarDust")), UParticleSystem::StaticClass());
        F.If(PS.IsValidObj(), [&] {
            F.Set(TEXT("ActivePukeSparkComp"), F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAtLocation"), {
                FK2Arg::Named(TEXT("EmitterTemplate"), PS),
                FK2Arg::Named(TEXT("Location"),        K2Ops::MakeVector(F, 2312.6f, -764.0f, -604.0f)),
                FK2Arg::Named(TEXT("Scale"),           K2Ops::MakeVector(F, 0.35f, 0.35f, 0.35f)),
                FK2Arg::Named(TEXT("bAutoDestroy"),    F.Bool(true)),
            }));
            K2Ops::SetSelfTimer(F, TEXT("StopPukeSparks"), F.Float(3.5f), false);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyStandingPose"), Diag);
        F.SelfCall(TEXT("StopPukeSparks"));
        FK2Val St = F.Var(TEXT("BackroomState"));
        FK2Val IsLying = St == 3;
        FK2Val IsWalkOut = St == 2;
        FK2Val IsWalkRet = St == 4;
        FK2Val LocZ = K2Ops::SelectFloat(F, IsLying, F.Float(58.0f), F.Float(95.0f));
        FK2Val ScX  = K2Ops::SelectFloat(F, IsLying, F.Float(1.85f),
            K2Ops::SelectFloat(F, IsWalkOut, F.Float(1.45f),
                K2Ops::SelectFloat(F, IsWalkRet, F.Float(-1.45f), F.Float(0.98f))));
        FK2Val ScY  = K2Ops::SelectFloat(F, IsLying, F.Float(1.15f),
            K2Ops::SelectFloat(F, F.BoolOr(IsWalkOut, IsWalkRet), F.Float(1.85f), F.Float(1.90f)));
        K2Ops::SetComponentRelLoc(F, F.Var(TEXT("BillboardMesh")), K2Ops::MakeVector(F, F.Float(0.0f), F.Float(0.0f), LocZ));
        K2Ops::SetComponentRelScale(F, F.Var(TEXT("BillboardMesh")), K2Ops::MakeVector(F, ScX, ScY, F.Float(1.0f)));
        F.Set(TEXT("TotalFrames"),   1);
        F.Set(TEXT("bHasMouthData"), false);
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = F.Var(TEXT("BillboardMID"));
            F.Local(TEXT("L_Tex"), F.Select(F.Var(TEXT("bUseDarkStandPose")), FK2Emitter::PinObject(UTexture2D::StaticClass()),
                [&] { return F.Obj(StandTex2, UTexture2D::StaticClass()); },
                [&] { return F.Obj(StandTex,  UTexture2D::StaticClass()); }));
            F.If(F.BoolOr(IsWalkOut, IsWalkRet), [&] {
                FK2Val WT = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Art/Femme/T_FAM_BACKROOM_WALK.T_FAM_BACKROOM_WALK")), UTexture2D::StaticClass());
                F.If(WT.IsValidObj(), [&] { F.Set(TEXT("L_Tex"), WT); });
            });
            F.If(IsLying, [&] {
                FK2Val LT = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Art/Femme/T_FAM_BACKROOM_LYING.T_FAM_BACKROOM_LYING")), UTexture2D::StaticClass());
                F.If(LT.IsValidObj(), [&] { F.Set(TEXT("L_Tex"), LT); });
            });
            K2Ops::SetMIDTexture(F, MID, TEXT("SubUVTex"),    F.Var(TEXT("L_Tex")));
            K2Ops::SetMIDScalar(F,  MID, TEXT("Cols"),        F.Float(1.0f));
            K2Ops::SetMIDScalar(F,  MID, TEXT("Rows"),        F.Float(1.0f));
            K2Ops::SetMIDScalar(F,  MID, TEXT("FrameIndex"),  F.Float(0.0f));
            K2Ops::SetMIDScalar(F,  MID, TEXT("MouthEnable"), F.Float(0.0f));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshNonCombatVisualState"), Diag);
        F.If(F.BoolAnd(!F.Var(TEXT("bCombatMode")), !F.Var(TEXT("bDefeatSequenceActive"))), [&] {
            F.IfElse(F.BoolAnd(F.Var(TEXT("bJukeboxDanceMode")), F.Var(TEXT("BackroomState")) == 0), [&] {
                F.Local(TEXT("DanceClip"), F.Var(TEXT("JukeboxDanceClipRow")));
                F.If(F.Var(TEXT("DanceClip")) == F.Name(NAME_None), [&] {
                    F.Set(TEXT("DanceClip"), F.Name(TEXT("DA_FamAnim_Idle_B_00")));
                });
                F.Set(TEXT("CurrentIdleRowName"), F.Var(TEXT("DanceClip")));
                F.Set(TEXT("QueuedClipRowName"),  F.Name(NAME_None));
                F.Set(TEXT("QueuedClipRowName2"), F.Name(NAME_None));
                F.Set(TEXT("bHoldLastFrame"),     false);
                F.If(F.BoolOr(F.Var(TEXT("TotalFrames")) <= 1, F.Var(TEXT("LastAppliedClipRowName")) != F.Var(TEXT("DanceClip"))), [&] {
                    F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("DanceClip"))) });
                });
            }, [&] {
                F.SelfCall(TEXT("ApplyStandingPose"));
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bCombatMode"), Diag);
        FK2Val InCmb = F.Var(TEXT("bCombatMode"));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("FemmeCombatLight")), InCmb);
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = F.Var(TEXT("BillboardMID"));
            K2Ops::SetMIDScalar(F, MID, TEXT("Brightness"),
                K2Ops::SelectFloat(F, InCmb, F.Var(TEXT("CombatBrightness")), F.Var(TEXT("Brightness"))));
            K2Ops::SetMIDScalar(F, MID, TEXT("ContrastGamma"),
                K2Ops::SelectFloat(F, InCmb, F.Var(TEXT("CombatContrastGamma")), F.Float(1.0f)));
        });
        F.IfElse(InCmb, [&] {
            FK2Val HasIdle = F.BoolAnd(!F.Var(TEXT("bDefeatSequenceActive")),
                                       F.Var(TEXT("CurrentIdleRowName")) != F.Name(NAME_None));
            FK2Val StartRow = K2Ops::StringToName(F, K2Ops::SelectString(F, HasIdle,
                K2Ops::NameToString(F, F.Var(TEXT("CurrentIdleRowName"))),
                K2Ops::NameToString(F, F.Var(TEXT("CurrentClipRowName")))));
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), StartRow) });
        }, [&] {
            F.Set(TEXT("QueuedClipRowName"),    F.Name(NAME_None));
            F.Set(TEXT("bExitCombatOnClipEnd"), false);
            F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bUseDarkStandPose"), Diag);
        F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDarkStandPose"), Diag, { FK2ParamSpec::In(TEXT("bDark"), BoolT) });
        F.If(F.Var(TEXT("bUseDarkStandPose")) != F.Param(TEXT("bDark")), [&] {
            F.Set(TEXT("bUseDarkStandPose"), F.Param(TEXT("bDark")));
            F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bJukeboxDanceMode"), Diag);
        F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("JukeboxDanceClipRow"), Diag);
        F.SelfCall(TEXT("RefreshNonCombatVisualState"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetJukeboxDanceMode"), Diag, { FK2ParamSpec::In(TEXT("bDance"), BoolT) });
        FK2Val EffectiveDance = F.BoolAnd(F.Param(TEXT("bDance")), F.Var(TEXT("BackroomState")) == 0);
        F.If(F.Var(TEXT("bJukeboxDanceMode")) != EffectiveDance, [&] {
            F.If(EffectiveDance, [&] {
                F.IfElse(K2Ops::RandomIntInRange(F, F.Int(0), F.Int(1)) == 0, [&] {
                    F.Set(TEXT("JukeboxDanceClipRow"), F.Name(TEXT("DA_FamAnim_Idle_B_00")));
                }, [&] {
                    F.Set(TEXT("JukeboxDanceClipRow"), F.Name(TEXT("DA_FamAnim_Idle_B_01")));
                });
            });
            F.Set(TEXT("bJukeboxDanceMode"), EffectiveDance);
            F.SelfCall(TEXT("OnRep_bJukeboxDanceMode"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCombatMode"), Diag, { FK2ParamSpec::In(TEXT("bInCombat"), BoolT) });
        F.If(!F.BoolAnd(!F.Param(TEXT("bInCombat")), F.Var(TEXT("bDefeatSequenceActive"))), [&] {
            F.Set(TEXT("bCombatMode"), F.Param(TEXT("bInCombat")));
            F.If(!F.Param(TEXT("bInCombat")), [&] {
                F.Set(TEXT("QueuedClipRowName"),    F.Name(NAME_None));
                F.Set(TEXT("QueuedClipRowName2"),   F.Name(NAME_None));
                F.Set(TEXT("bHoldLastFrame"),       false);
                F.Set(TEXT("bExitCombatOnClipEnd"), false);
                F.Set(TEXT("CurrentIdleRowName"),   F.Name(TEXT("DA_FamAnim_Idle_A_00")));
                F.Set(TEXT("bApplyingClip"),        true);
                F.Set(TEXT("CurrentClipRowName"),   F.Name(TEXT("DA_FamAnim_Idle_A_00")));
                F.Set(TEXT("bApplyingClip"),        false);
            });
            F.SelfCall(TEXT("OnRep_bCombatMode"));
        });
        F.End();
    }

    // 3. ResolveDGRAnimClip(Category, Level, FamAlcohol, Round, FamAlcoholMax=0) -> ClipRowName [Pure]
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveDGRAnimClip"), Diag, {
            FK2ParamSpec::In(TEXT("Category"),      NmT),
            FK2ParamSpec::In(TEXT("Level"),         IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"),    IntT),
            FK2ParamSpec::In(TEXT("Round"),         IntT),
            FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT, TEXT("0")),
        }, &NmT, TEXT("ClipRowName"), FUNC_BlueprintPure);

        FK2Val Cat = F.Param(TEXT("Category"));
        FK2Val Lvl = F.Param(TEXT("Level"));
        FK2Val Alc = F.Param(TEXT("FamAlcohol"));
        FK2Val Rnd = K2Ops::ClampInt(F, F.Param(TEXT("Round")), F.Int(1), F.Int(3));
        FK2Val Theme = ((K2Ops::MaxInt(F, Lvl, F.Int(1)) - 1) % 4) + 1;
        FK2Val IsT1 = Theme == 1, IsT2 = Theme == 2, IsT3 = Theme == 3, IsT4 = Theme == 4;
        FK2Val GeL5 = Lvl >= 5;

        FK2Val EstMax  = ((K2Ops::MaxInt(F, Lvl, F.Int(5)) - 5) * 30) + ((Rnd - 1) * 6) + 186;
        FK2Val SafeMax = K2Ops::MaxInt(F, K2Ops::SelectInt(F, F.Param(TEXT("FamAlcoholMax")) > 0, F.Param(TEXT("FamAlcoholMax")), EstMax), F.Int(1));
        FK2Val Pct     = K2Ops::IntToFloat(F, Alc) / K2Ops::IntToFloat(F, SafeMax);

        FK2Val A9  = F.Select(GeL5, BoolT, [&] { return Pct >= 0.50f; }, [&] { return Alc >= 9;  });
        FK2Val A14 = F.Select(GeL5, BoolT, [&] { return Pct >= 0.25f; }, [&] { return Alc >= 14; });
        FK2Val A27 = F.Select(GeL5, BoolT, [&] { return Pct >= 0.33f; }, [&] { return Alc >= 27; });
        FK2Val A36 = F.Select(GeL5, BoolT, [&] { return Pct >= 0.50f; }, [&] { return Alc >= 36; });
        FK2Val A41 = F.Select(GeL5, BoolT, [&] { return Pct >= 0.66f; }, [&] { return Alc >= 41; });

        FK2Val IdleT1 = K2Ops::SelectString(F, A9,  F.Str(TEXT("DA_FamAnim_Idle_A_02")), F.Str(TEXT("DA_FamAnim_Idle_A_00")));
        FK2Val IdleT2 = K2Ops::SelectString(F, A27, F.Str(TEXT("DA_FamAnim_Idle_B_01")), IdleT1);
        FK2Val IdleT3 = K2Ops::SelectString(F, A41, F.Str(TEXT("DA_FamAnim_Idle_B_00")),
            K2Ops::SelectString(F, A27, F.Str(TEXT("DA_FamAnim_Idle_B_01")),
                K2Ops::SelectString(F, A14, F.Str(TEXT("DA_FamAnim_Idle_A_02")), F.Str(TEXT("DA_FamAnim_Idle_A_00")))));
        FK2Val IdleT4 = K2Ops::SelectString(F, A36, F.Str(TEXT("DA_FamAnim_Idle_C_01")), F.Str(TEXT("DA_FamAnim_Idle_C_03")));
        FK2Val IdleOut = K2Ops::SelectString(F, IsT1, IdleT1,
            K2Ops::SelectString(F, IsT2, IdleT2,
                K2Ops::SelectString(F, IsT3, IdleT3, IdleT4)));

        auto SimpleTier = [&](const TCHAR* A, const TCHAR* B, const TCHAR* C) {
            FK2Val T23 = K2Ops::SelectString(F, A27, F.Str(B), F.Str(A));
            return K2Ops::SelectString(F, IsT4, F.Str(C),
                K2Ops::SelectString(F, IsT1, F.Str(A), T23));
        };
        auto FullTier = [&](const TCHAR* L1, const TCHAR* A, const TCHAR* B, const TCHAR* C, const TCHAR* C4) {
            FK2Val T2 = K2Ops::SelectString(F, A27, F.Str(B), F.Str(A));
            FK2Val T3 = K2Ops::SelectString(F, A41, F.Str(C), T2);
            return K2Ops::SelectString(F, IsT4, F.Str(C4),
                K2Ops::SelectString(F, IsT1, F.Str(L1),
                    K2Ops::SelectString(F, IsT2, T2, T3)));
        };

        FK2Val CheersOut = SimpleTier(TEXT("DA_FamAnim_Cheer_A_00"),        TEXT("DA_FamAnim_Cheer_B_00"),        TEXT("DA_FamAnim_Cheer_C_00"));
        FK2Val DrkWOut   = SimpleTier(TEXT("DA_FamAnim_Drink_Weak_A_00"),   TEXT("DA_FamAnim_Drink_Weak_B_00"),   TEXT("DA_FamAnim_Drink_Weak_C_00"));
        FK2Val DrkSOut   = SimpleTier(TEXT("DA_FamAnim_Drink_Strong_A_00"), TEXT("DA_FamAnim_Drink_Strong_B_00"), TEXT("DA_FamAnim_Drink_Strong_C_00"));
        FK2Val ResWOut   = FullTier(TEXT("DA_FamAnim_Result_B_01"),      TEXT("DA_FamAnim_Result_A_01"),      TEXT("DA_FamAnim_Result_B_01"),      TEXT("DA_FamAnim_Result_C_01"),      TEXT("DA_FamAnim_Idle_C_02"));
        FK2Val ResSOut   = FullTier(TEXT("DA_FamAnim_Result_A_00"),      TEXT("DA_FamAnim_Result_A_00"),      TEXT("DA_FamAnim_Result_B_00"),      TEXT("DA_FamAnim_Result_C_00"),      TEXT("DA_FamAnim_Idle_C_07"));
        FK2Val SugOut    = FullTier(TEXT("DA_FamAnim_Suggest_A_00"),     TEXT("DA_FamAnim_Suggest_A_00"),     TEXT("DA_FamAnim_Suggest_B_00"),     TEXT("DA_FamAnim_Suggest_C_00"),     TEXT("DA_FamAnim_Idle_C_05"));
        FK2Val SugYOut   = FullTier(TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_B_00"), TEXT("DA_FamAnim_Suggest_Yes_C_00"), TEXT("DA_FamAnim_Idle_C_06"));
        FK2Val PkOut     = K2Ops::SelectString(F, IsT1, F.Str(TEXT("DA_FamAnim_Puke_00")),
            K2Ops::SelectString(F, IsT2, F.Str(TEXT("DA_FamAnim_Puke_01")),
                K2Ops::SelectString(F, IsT3, F.Str(TEXT("DA_FamAnim_Puke_02")), F.Str(TEXT("DA_FamAnim_Puke_04")))));

        FK2Val OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Win")), F.Str(TEXT("DA_FamAnim_Win_01")), F.Str(TEXT("DA_FamAnim_Idle_A_00")));
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Shuffle")),      K2Ops::SelectString(F, IsT4, IdleT4, F.Str(TEXT("DA_FamAnim_Shuffle_A_00"))), OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Puke")),         PkOut,     OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("SuggestYes")),   SugYOut,   OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Suggest")),      SugOut,    OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("ResultStrong")), ResSOut,   OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("ResultWeak")),   ResWOut,   OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("DrinkStrong")),  DrkSOut,   OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("DrinkWeak")),    DrkWOut,   OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Cheers")),       CheersOut, OutS);
        OutS = K2Ops::SelectString(F, Cat == F.Name(TEXT("Idle")),         IdleOut,   OutS);
        F.Return(K2Ops::StringToName(F, OutS));
        F.End();
    }

    // 4. Idle/Hold/Sparks/Defeat/Queue helpers
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetIdleClipSoft"), Diag, { FK2ParamSpec::In(TEXT("NewIdleClip"), NmT) });
        F.Set(TEXT("CurrentIdleRowName"), F.Param(TEXT("NewIdleClip")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ReleaseHoldAndSetIdle"), Diag, { FK2ParamSpec::In(TEXT("NewIdleClip"), NmT) });
        F.Set(TEXT("CurrentIdleRowName"), F.Param(TEXT("NewIdleClip")));
        FK2Val SnapIdle = F.BoolAnd(
            F.Var(TEXT("bCurrentLooping")),
            F.Var(TEXT("CurrentClipRowName")) != F.Param(TEXT("NewIdleClip")));
        F.If(F.BoolOr(F.Var(TEXT("bHoldLastFrame")), SnapIdle), [&] {
            F.Set(TEXT("bHoldLastFrame"),     false);
            F.Set(TEXT("QueuedClipRowName"),  F.Name(NAME_None));
            F.Set(TEXT("QueuedClipRowName2"), F.Name(NAME_None));
            F.If(F.BoolAnd(F.Var(TEXT("bCombatMode")), !F.Var(TEXT("bDefeatSequenceActive"))), [&] {
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Param(TEXT("NewIdleClip"))) });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FinishDefeatSequence"), Diag);
        F.Local(TEXT("L_GoBackroom"), F.Var(TEXT("bGoBackroomAfterDefeat")));
        F.Set(TEXT("bDefeatSequenceActive"),  false);
        F.Set(TEXT("bDefeatHoldIndefinite"),  false);
        F.Set(TEXT("DefeatHoldRemaining"),    0.0f);
        F.Set(TEXT("PukeHoldRemaining"),      0.0f);
        F.SelfCall(TEXT("StopPukeSparks"));
        F.Set(TEXT("DefeatHoldClipRow"),      F.Name(NAME_None));
        F.Set(TEXT("bHoldLastFrame"),         false);
        F.Set(TEXT("bGoBackroomAfterDefeat"), false);
        F.IfElse(F.Var(TEXT("L_GoBackroom")), [&] {
            F.SelfCall(TEXT("AdvanceAfterPukeFinished"));
        }, [&] {
            F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AdvanceCombatClipQueue"), Diag);
        F.DeclareLocal(TEXT("L_Next"), NmT);
        F.IfElse(F.Var(TEXT("bDefeatSequenceActive")), [&] {
            F.SelfCall(TEXT("StopPukeSparks"));
            F.Set(TEXT("PukeHoldRemaining"), 0.0f);
            FK2Val DoHold = F.BoolAnd(
                F.Var(TEXT("DefeatHoldClipRow")) != F.Name(NAME_None),
                F.BoolOr(F.Var(TEXT("bDefeatHoldIndefinite")), F.Var(TEXT("DefeatHoldRemaining")) > 0.0f));
            F.IfElse(DoHold, [&] {
                F.Set(TEXT("L_Next"), F.Var(TEXT("DefeatHoldClipRow")));
                F.Set(TEXT("DefeatHoldClipRow"), F.Name(NAME_None));
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("L_Next"))) });
                F.Set(TEXT("bCurrentLooping"), true);
            }, [&] {
                F.SelfCall(TEXT("FinishDefeatSequence"));
            });
        }, [&] {
            F.IfElse(F.Var(TEXT("BackroomState")) == 1, [&] {
                F.SelfCall(TEXT("AdvanceAfterPukeFinished"));
            }, [&] {
                F.IfElse(F.Var(TEXT("bExitCombatOnClipEnd")), [&] {
                    F.Set(TEXT("bExitCombatOnClipEnd"), false);
                    F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                }, [&] {
                    F.IfElse(F.Var(TEXT("QueuedClipRowName")) != F.Name(NAME_None), [&] {
                        F.Set(TEXT("L_Next"),             F.Var(TEXT("QueuedClipRowName")));
                        F.Set(TEXT("QueuedClipRowName"),  F.Var(TEXT("QueuedClipRowName2")));
                        F.Set(TEXT("QueuedClipRowName2"), F.Name(NAME_None));
                        F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("L_Next"))) });
                    }, [&] {
                        F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("CurrentIdleRowName"))) });
                    });
                });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("CurrentClipRowName"), Diag);
        F.If(!F.Var(TEXT("bApplyingClip")), [&] {
            FK2Val AnimActive = F.BoolOr(F.Var(TEXT("bCombatMode")), F.BoolAnd(F.Var(TEXT("bJukeboxDanceMode")), F.Var(TEXT("BackroomState")) == 0));
            FK2Val Already = F.BoolAnd(AnimActive, F.Var(TEXT("CurrentClipRowName")) == F.Var(TEXT("LastAppliedClipRowName")));
            F.If(!Already, [&] {
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("CurrentClipRowName"))) });
            });
        });
        F.End();
    }

    // 5. PlayVoiceLine, PlayVoiceByPath, ApplyChooserClip
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayVoiceLine"), Diag, {
            FK2ParamSpec::In(TEXT("InSound"), FK2Emitter::PinObject(USoundWave::StaticClass())),
            FK2ParamSpec::In(TEXT("OptionalClipRow"), NmT),
        });
        F.If(F.BoolAnd(F.Var(TEXT("bCombatMode")), F.Param(TEXT("OptionalClipRow")) != F.Name(NAME_None)), [&] {
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Param(TEXT("OptionalClipRow"))) });
        });
        F.IfElse(F.Param(TEXT("InSound")).IsValidObj(), [&] {
            F.Set(TEXT("LastVoiceDuration"), F.ExtGet(F.Param(TEXT("InSound")), USoundBase::StaticClass(), TEXT("Duration")));
            F.Set(TEXT("VoiceSafetyTimer"),  K2Ops::FMax(F, F.Var(TEXT("LastVoiceDuration")), F.Float(0.5f)) + 0.75f);
            F.CallOn(F.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), F.Param(TEXT("InSound"))) });
            F.Set(TEXT("bIsSpeaking"), true);
            F.CallOn(F.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("Play"), { F.Float(0.0f) });
        }, [&] {
            F.Set(TEXT("LastVoiceDuration"), 0.0f);
            F.Set(TEXT("VoiceSafetyTimer"),  0.0f);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayVoiceByPath"), Diag, {
            FK2ParamSpec::In(TEXT("InAssetPath"), StrT),
            FK2ParamSpec::In(TEXT("OptionalClipRow"), NmT),
        });
        FK2Val SW = F.LoadAsset(F.Param(TEXT("InAssetPath")), USoundWave::StaticClass());
        F.If(SW.IsValidObj(), [&] {
            F.SelfCall(TEXT("PlayVoiceLine"), {
                FK2Arg::Named(TEXT("InSound"),         SW),
                FK2Arg::Named(TEXT("OptionalClipRow"), F.Param(TEXT("OptionalClipRow"))),
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyChooserClip"), Diag, {
            FK2ParamSpec::In(TEXT("InChooserRowName"), NmT),
        });
        F.TryRow(FamAnimChooserDT, F.Param(TEXT("InChooserRowName")), [&](const FK2Val& Row) {
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), K2Ops::StringToName(F, Row.Field(TEXT("ResultAsset")))) });
        }, [&] {
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("DefaultIdleRowName"))) });
        });
        F.End();
    }

    // 6. GetVfxFlipbookInfo & PlayVfxFlipbook
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetVfxFlipbookInfo"), Diag, {
            FK2ParamSpec::In(TEXT("FlipbookRowName"), NmT),
            FK2ParamSpec::Out(TEXT("bFound"),       BoolT),
            FK2ParamSpec::Out(TEXT("AtlasTexture"), StrT),
            FK2ParamSpec::Out(TEXT("Cols"),         IntT),
            FK2ParamSpec::Out(TEXT("Rows"),         IntT),
            FK2ParamSpec::Out(TEXT("FrameCount"),   IntT),
            FK2ParamSpec::Out(TEXT("FPS"),          FltT),
            FK2ParamSpec::Out(TEXT("OrigWidth"),    IntT),
            FK2ParamSpec::Out(TEXT("OrigHeight"),   IntT),
        });
        F.Set(TEXT("bFound"),     false);
        F.Set(TEXT("Cols"),       1);
        F.Set(TEXT("Rows"),       1);
        F.Set(TEXT("FrameCount"), 1);
        F.Set(TEXT("FPS"),        24.0f);
        F.Set(TEXT("OrigWidth"),  720);
        F.Set(TEXT("OrigHeight"), 720);
        F.TryRow(FlipbooksDT, F.Param(TEXT("FlipbookRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"),       true);
            F.Set(TEXT("AtlasTexture"), Row.Field(TEXT("AtlasTexture")));
            F.Set(TEXT("Cols"),         Row.Field(TEXT("Cols")));
            F.Set(TEXT("Rows"),         Row.Field(TEXT("Rows")));
            F.Set(TEXT("FrameCount"),   Row.Field(TEXT("FrameCount")));
            F.Set(TEXT("FPS"),          Row.Field(TEXT("FPS")));
            F.Set(TEXT("OrigWidth"),    Row.Field(TEXT("OrigWidth")));
            F.Set(TEXT("OrigHeight"),   Row.Field(TEXT("OrigHeight")));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayVfxFlipbook"), Diag, {
            FK2ParamSpec::In(TEXT("FlipbookRowName"), NmT),
        });
        FK2Val Found, Atlas, Cols, Rows, Frames, FPS, OW, OH;
        F.SelfCall(TEXT("GetVfxFlipbookInfo"), {
            FK2Arg::Named(TEXT("FlipbookRowName"), F.Param(TEXT("FlipbookRowName"))),
            FK2Arg::Out(Found,  TEXT("bFound")),     FK2Arg::Out(Atlas,  TEXT("AtlasTexture")),
            FK2Arg::Out(Cols,   TEXT("Cols")),       FK2Arg::Out(Rows,   TEXT("Rows")),
            FK2Arg::Out(Frames, TEXT("FrameCount")), FK2Arg::Out(FPS,    TEXT("FPS")),
            FK2Arg::Out(OW,     TEXT("OrigWidth")),  FK2Arg::Out(OH,     TEXT("OrigHeight")),
        });
        F.If(Found, [&] {
            F.Set(TEXT("LastVfxFlipbookRow"), F.Param(TEXT("FlipbookRowName")));
            F.Set(TEXT("VfxCols"),            Cols);
            F.Set(TEXT("VfxRows"),            Rows);
            F.Set(TEXT("VfxTotalFrames"),     Frames);
            F.Set(TEXT("VfxFPS"),             FPS);
            F.Set(TEXT("VfxElapsed"),         0.0f);
            F.Set(TEXT("bVfxPlaying"),        true);

            FK2Val Tex = F.LoadAsset(Atlas, UTexture2D::StaticClass());
            F.IfElse(Tex.IsValidObj(), [&] {
                F.If(F.Var(TEXT("VfxOverlayMID")).IsValidObj(), [&] {
                    FK2Val VM = F.Var(TEXT("VfxOverlayMID"));
                    K2Ops::SetMIDTexture(F, VM, TEXT("SubUVTex"),    Tex);
                    K2Ops::SetMIDScalar(F,  VM, TEXT("Cols"),        K2Ops::IntToFloat(F, F.Var(TEXT("VfxCols"))));
                    K2Ops::SetMIDScalar(F,  VM, TEXT("Rows"),        K2Ops::IntToFloat(F, F.Var(TEXT("VfxRows"))));
                    K2Ops::SetMIDScalar(F,  VM, TEXT("FrameIndex"),  F.Float(0.0f));
                    K2Ops::SetMIDScalar(F,  VM, TEXT("MouthEnable"), F.Float(0.0f));

                    FK2Val Asp = K2Ops::IntToFloat(F, OW) / K2Ops::IntToFloat(F, K2Ops::MaxInt(F, OH, F.Int(1)));
                    FK2Val AspClp = K2Ops::ClampFloat(F, Asp, F.Float(0.5f), F.Float(2.5f));
                    K2Ops::SetComponentRelScale(F, F.Var(TEXT("VfxOverlayPlane")), K2Ops::MakeVector(F, AspClp * 0.95f, F.Float(0.95f), F.Float(1.0f)));
                    K2Ops::SetComponentVisibility(F, F.Var(TEXT("VfxOverlayPlane")), F.Bool(true));
                });
            }, [&] {
                F.Print(F.Str(TEXT("[DGR_MOD] ERROR: PlayVfxFlipbook texture load failed")), false);
            });
        });
        F.End();
    }

    // 7. EventGraph + Decomposed Tick + Backroom functions (DGRK2FemmeBackroom.cpp)
    if (!BuildFemmeEventsAndBackroom(BP, SubUVMat, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.NetUpdateFrequency = 10.0f;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = true;
    Opts.bStartWithTickEnabled = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
