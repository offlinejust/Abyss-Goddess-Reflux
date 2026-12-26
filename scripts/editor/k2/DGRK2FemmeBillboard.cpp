#include "DGRK2FemmeBillboard.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Components/ActorComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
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

FK2Val FemmeSelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

void FemmeLoadTexToVar(FK2Builder& F, const FK2Val& PathStr, FName DestVar) {
    FK2Val Len = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { PathStr });
    F.IfElse(Len > F.Int(0), [&] {
        F.Set(DestVar, F.LoadAsset(PathStr, UTexture2D::StaticClass()));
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
    if (!FamAnimsDT || !FamMouthDT || !FamAnimChooserDT || !FlipbooksDT || !FlipbooksDT->RowStruct || !StandTex) {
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

    const FMatrix OrientMat(FVector(0.f, -1.f, 0.f), FVector(0.f, 0.f, -1.f), FVector(1.f, 0.f, 0.f), FVector::ZeroVector);
    if (UStaticMeshComponent* VfxTpl = Cast<UStaticMeshComponent>(VfxNode->ComponentTemplate)) {
        VfxTpl->SetStaticMesh(PlaneMesh); VfxTpl->SetMaterial(0, SubUVMat);
        VfxTpl->SetRelativeLocation(FVector::ZeroVector); VfxTpl->SetRelativeRotation(OrientMat.Rotator());
        VfxTpl->SetRelativeScale3D(FVector(0.68f, 0.68f, 1.0f));
        VfxTpl->SetCollisionEnabled(ECollisionEnabled::NoCollision); VfxTpl->SetCastShadow(false); VfxTpl->SetVisibility(false);
    }
    if (UStaticMeshComponent* MeshTpl = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        MeshTpl->SetStaticMesh(PlaneMesh); MeshTpl->SetMaterial(0, SubUVMat);
        MeshTpl->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f)); MeshTpl->SetRelativeRotation(OrientMat.Rotator());
        MeshTpl->SetRelativeScale3D(FVector(0.98f, 1.90f, 1.0f));
        MeshTpl->SetCollisionEnabled(ECollisionEnabled::NoCollision); MeshTpl->SetCastShadow(false);
    }

    USoundClass* SpeakDwarfClass = Cast<USoundClass>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/SoundClasses"), TEXT("SpeakDwarf"), USoundClass::StaticClass()));
    USoundAttenuation* SpeakAtten = Cast<USoundAttenuation>(DGRBP::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Audio/SoundControl/AttenuationGroups"), TEXT("SpeakAttenation"), USoundAttenuation::StaticClass()));
    if (UAudioComponent* AudioTpl = Cast<UAudioComponent>(AudioNode->ComponentTemplate)) {
        AudioTpl->bAutoActivate = false; AudioTpl->SetRelativeLocation(FVector(0.0f, 0.0f, 155.0f));
        AudioTpl->SoundClassOverride = SpeakDwarfClass; AudioTpl->AttenuationSettings = SpeakAtten;
        AudioTpl->bOverrideAttenuation = false; AudioTpl->VolumeMultiplier = 1.0f;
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
    AddV(TEXT("DefaultIdleRowName"),     NmT,   TEXT("DA_FamAnim_Idle_A_00"));
    AddV(TEXT("CurrentIdleRowName"),     NmT,   TEXT("DA_FamAnim_Idle_A_00"), true, false);
    AddV(TEXT("QueuedClipRowName"),      NmT,   TEXT("None"), true, false);
    AddV(TEXT("QueuedClipRowName2"),     NmT,   TEXT("None"), true, false);
    AddV(TEXT("bExitCombatOnClipEnd"),   BoolT, TEXT("false"), true, false);
    AddV(TEXT("bHoldLastFrame"),         BoolT, TEXT("false"), true, false);
    AddV(TEXT("bDefeatSequenceActive"),  BoolT, TEXT("false"), true, false);
    AddV(TEXT("DefeatHoldClipRow"),      NmT,   TEXT("None"), true, false);
    AddV(TEXT("DefeatHoldRemaining"),    FltT,  TEXT("0.0"), true, false);
    AddV(TEXT("PukeHoldRemaining"),      FltT,  TEXT("0.0"), true, false);
    AddV(TEXT("PukeSparkDelay"),         FltT,  TEXT("-1.0"), true, false);
    AddV(TEXT("bPukeSparkSpawned"),      BoolT, TEXT("false"));
    AddV(TEXT("ActivePukeSparkComp"),    FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()));
    AddV(TEXT("bGoBackroomAfterDefeat"), BoolT, TEXT("false"), true, false);
    AddV(TEXT("IdleBlinkTimer"),         FltT,  TEXT("0.0"));
    AddV(TEXT("Brightness"),             FltT,  TEXT("0.92"));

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
    AddV(TEXT("MusicClockSeconds"),        FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockStamp"),          FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockBpm"),            FltT,  TEXT("0.0"));
    AddV(TEXT("MusicClockOffset"),         FltT,  TEXT("0.0"));
    AddV(TEXT("BackroomState"),            IntT,  TEXT("0"), true, true);
    AddV(TEXT("PendingPukeClipRow"),       NmT,   TEXT("Puke_00"), true, false);
    AddV(TEXT("bPendingCombatAfterReturn"),BoolT, TEXT("false"), true, false);
    AddV(TEXT("BackroomMoveSegment"),      IntT,  TEXT("0"));
    AddV(TEXT("BackroomTransitionCount"),  IntT,  TEXT("0"));

    // Forward-declare cross-file functions
    {
        FK2Builder S1 = FK2Builder::BeginFunction(BP, TEXT("AdvanceAfterPukeFinished"), Diag); S1.End();
        FK2Builder S2 = FK2Builder::BeginFunction(BP, TEXT("TickBackroomMovement"), Diag, { FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT) }); S2.End();
    }

    // 1. ApplyClipByRowName(InRowName)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyClipByRowName"), Diag, { FK2ParamSpec::In(TEXT("InRowName"), NmT) });
        F.If(F.Var(TEXT("bCombatMode")), [&] {
            F.CallOn(F.Var(TEXT("BillboardMesh")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
                FK2Arg::Named(TEXT("NewLocation"), ComputeFemmeContactLocation(F, F.Param(TEXT("InRowName")))),
            });
            F.CallOn(F.Var(TEXT("BillboardMesh")), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
                FK2Arg::Named(TEXT("NewScale3D"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(2.24f), F.Float(1.26f), F.Float(1.0f) })),
            });
            F.TryRow(FamAnimsDT, F.Param(TEXT("InRowName")), [&](const FK2Val& Anim) {
                F.Set(TEXT("Cols0"),           Anim.Field(TEXT("ColsPage0")));
                F.Set(TEXT("Rows0"),           Anim.Field(TEXT("RowsPage0")));
                F.Set(TEXT("Frames0"),         Anim.Field(TEXT("FramesPage0")));
                F.Set(TEXT("Cols1"),           Anim.Field(TEXT("ColsPage1")));
                F.Set(TEXT("Rows1"),           Anim.Field(TEXT("RowsPage1")));
                F.Set(TEXT("Frames1"),         Anim.Field(TEXT("FramesPage1")));
                F.Set(TEXT("TotalFrames"),     Anim.Field(TEXT("TotalFrames")));
                F.Set(TEXT("CurrentFPS"),      Anim.Field(TEXT("FPS")));
                F.Set(TEXT("bCurrentLooping"), Anim.Field(TEXT("bLooping")));
                F.Set(TEXT("AnimElapsed"),     F.Float(0.0f));
                F.Set(TEXT("CurrentFrameIdx"), F.Int(0));
                F.Set(TEXT("bApplyingClip"),   F.Bool(true));
                F.Set(TEXT("CurrentClipRowName"),     F.Param(TEXT("InRowName")));
                F.Set(TEXT("LastAppliedClipRowName"), F.Param(TEXT("InRowName")));
                F.Set(TEXT("bApplyingClip"),   F.Bool(false));

                FemmeLoadTexToVar(F, Anim.Field(TEXT("AtlasPage0")), TEXT("CurrentAtlas0"));
                FemmeLoadTexToVar(F, Anim.Field(TEXT("AtlasPage1")), TEXT("CurrentAtlas1"));

                F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
                    FK2Val MID = F.Var(TEXT("BillboardMID"));
                    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), F.Var(TEXT("CurrentAtlas0")) });
                    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Cols")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Var(TEXT("Cols0")) }) });
                    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Rows")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Var(TEXT("Rows0")) }) });
                    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("FrameIndex")), F.Float(0.0f) });
                });

                FK2Val Stripped = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), {
                    FK2Arg::Named(TEXT("SourceString"), Anim.Field(TEXT("ClipID"))),
                    FK2Arg::Named(TEXT("From"), F.Str(TEXT("T_FAM_"))),
                    FK2Arg::Named(TEXT("To"),   F.Str(TEXT(""))),
                });
                FK2Val MouthRowNm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Stripped });
                F.TryRow(FamMouthDT, MouthRowNm, [&](const FK2Val& M) {
                    F.Set(TEXT("bHasMouthData"),     F.Bool(true));
                    F.Set(TEXT("MouthSourceHeight"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { M.Field(TEXT("SourceHeight")) }));
                    F.Set(TEXT("MouthFrameCount"),   M.Field(TEXT("FrameCount")));
                    F.Set(TEXT("MouthFrameRate"),    M.Field(TEXT("FrameRate")));
                    F.Set(TEXT("SmallPosU"),         M.Field(TEXT("SmallPosU")));
                    F.Set(TEXT("SmallPosV"),         M.Field(TEXT("SmallPosV")));
                    F.Set(TEXT("SmallSizeU"),        M.Field(TEXT("SmallSizeU")));
                    F.Set(TEXT("SmallSizeV"),        M.Field(TEXT("SmallSizeV")));
                    F.Set(TEXT("LargePosU"),         M.Field(TEXT("LargePosU")));
                    F.Set(TEXT("LargePosV"),         M.Field(TEXT("LargePosV")));
                    F.Set(TEXT("LargeSizeU"),        M.Field(TEXT("LargeSizeU")));
                    F.Set(TEXT("LargeSizeV"),        M.Field(TEXT("LargeSizeV")));
                    F.Set(TEXT("SmallOffsetYStrings"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), {
                        FK2Arg::Named(TEXT("SourceString"), M.Field(TEXT("SmallFrameOffsetY_CSV"))),
                        FK2Arg::Named(TEXT("Delimiter"), F.Str(TEXT(","))), FK2Arg::Named(TEXT("CullEmptyStrings"), F.Bool(true)),
                    }));
                    F.Set(TEXT("LargeOffsetYStrings"), F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), {
                        FK2Arg::Named(TEXT("SourceString"), M.Field(TEXT("LargeFrameOffsetY_CSV"))),
                        FK2Arg::Named(TEXT("Delimiter"), F.Str(TEXT(","))), FK2Arg::Named(TEXT("CullEmptyStrings"), F.Bool(true)),
                    }));
                    FemmeLoadTexToVar(F, M.Field(TEXT("SmallTexture")), TEXT("MouthSmallTex"));
                    FemmeLoadTexToVar(F, M.Field(TEXT("LargeTexture")), TEXT("MouthLargeTex"));
                }, [&] {
                    F.Set(TEXT("bHasMouthData"), F.Bool(false));
                });
            });
        });
        F.End();
    }

    // 2. ApplyStandingPose()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyStandingPose"), Diag);
        F.CallOn(F.Var(TEXT("BillboardMesh")), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
            FK2Arg::Named(TEXT("NewLocation"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(0.0f), F.Float(0.0f), F.Float(95.0f) })),
        });
        F.CallOn(F.Var(TEXT("BillboardMesh")), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
            FK2Arg::Named(TEXT("NewScale3D"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(0.98f), F.Float(1.90f), F.Float(1.0f) })),
        });
        F.Set(TEXT("TotalFrames"),   F.Int(1));
        F.Set(TEXT("bHasMouthData"), F.Bool(false));
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MID = F.Var(TEXT("BillboardMID"));
            F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), F.Obj(StandTex, UTexture2D::StaticClass()) });
            F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Cols")), F.Float(1.0f) });
            F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Rows")), F.Float(1.0f) });
            F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("FrameIndex")), F.Float(0.0f) });
            F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("MouthEnable")), F.Float(0.0f) });
        });
        F.End();
    }

    // 3. OnRep_bCombatMode() & SetCombatMode(bInCombat)
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bCombatMode"), Diag);
        F.IfElse(F.Var(TEXT("bCombatMode")), [&] {
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("CurrentClipRowName"))) });
        }, [&] {
            F.Set(TEXT("QueuedClipRowName"),    F.Name(NAME_None));
            F.Set(TEXT("bExitCombatOnClipEnd"), F.Bool(false));
            F.SelfCall(TEXT("ApplyStandingPose"));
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
                F.Set(TEXT("bHoldLastFrame"),       F.Bool(false));
                F.Set(TEXT("bExitCombatOnClipEnd"), F.Bool(false));
                F.Set(TEXT("CurrentIdleRowName"),   F.Name(TEXT("DA_FamAnim_Idle_A_00")));
                F.Set(TEXT("bApplyingClip"),        F.Bool(true));
                F.Set(TEXT("CurrentClipRowName"),   F.Name(TEXT("DA_FamAnim_Idle_A_00")));
                F.Set(TEXT("bApplyingClip"),        F.Bool(false));
            });
            F.SelfCall(TEXT("OnRep_bCombatMode"));
        });
        F.End();
    }

    // 4. ResolveDGRAnimClip(Category, Level, FamAlcohol, Round) -> ClipRowName (BlueprintPure)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResolveDGRAnimClip"), Diag, {
            FK2ParamSpec::In(TEXT("Category"),   NmT),
            FK2ParamSpec::In(TEXT("Level"),      IntT),
            FK2ParamSpec::In(TEXT("FamAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("Round"),      IntT),
        }, &NmT, TEXT("ClipRowName"), FUNC_BlueprintPure);

        FK2Val Cat = F.Param(TEXT("Category"));
        FK2Val Lvl = F.Param(TEXT("Level"));
        FK2Val Alc = F.Param(TEXT("FamAlcohol"));
        FK2Val Rnd = F.Param(TEXT("Round"));

        FK2Val IsL1 = Lvl <= F.Int(1);
        FK2Val IsL2 = Lvl == F.Int(2);
        FK2Val IsL3 = Lvl == F.Int(3);
        FK2Val IsL4 = Lvl == F.Int(4);
        FK2Val GeL5 = Lvl >= F.Int(5);
        FK2Val IsMult10  = F.BoolAnd(GeL5, F.BoolAnd(Rnd > F.Int(0), (Rnd % F.Int(10)) == F.Int(0)));
        FK2Val IsL4OrM10 = F.BoolOr(IsL4, IsMult10);

        FK2Val A9 = Alc >= F.Int(9), A14 = Alc >= F.Int(14), A19 = Alc >= F.Int(19),
               A27 = Alc >= F.Int(27), A36 = Alc >= F.Int(36), A41 = Alc >= F.Int(41), A55 = Alc >= F.Int(55);

        FK2Val IdleL1 = FemmeSelStr(F, A9,  F.Str(TEXT("DA_FamAnim_Idle_A_02")), F.Str(TEXT("DA_FamAnim_Idle_A_00")));
        FK2Val IdleL2 = FemmeSelStr(F, A27, F.Str(TEXT("DA_FamAnim_Idle_B_01")), IdleL1);
        FK2Val IdleL3 = FemmeSelStr(F, A41, F.Str(TEXT("DA_FamAnim_Idle_B_00")),
                            FemmeSelStr(F, A27, F.Str(TEXT("DA_FamAnim_Idle_B_01")),
                                FemmeSelStr(F, A14, F.Str(TEXT("DA_FamAnim_Idle_A_02")), F.Str(TEXT("DA_FamAnim_Idle_A_00")))));
        FK2Val IdleL4 = FemmeSelStr(F, A36, F.Str(TEXT("DA_FamAnim_Idle_C_01")), F.Str(TEXT("DA_FamAnim_Idle_C_03")));
        FK2Val IdleL5 = FemmeSelStr(F, A55, F.Str(TEXT("DA_FamAnim_Idle_B_00")),
                            FemmeSelStr(F, A36, F.Str(TEXT("DA_FamAnim_Idle_B_01")),
                                FemmeSelStr(F, A19, F.Str(TEXT("DA_FamAnim_Idle_A_02")), F.Str(TEXT("DA_FamAnim_Idle_A_00")))));
        FK2Val IdleOut = FemmeSelStr(F, IsL1, IdleL1, FemmeSelStr(F, IsL2, IdleL2, FemmeSelStr(F, IsL3, IdleL3, FemmeSelStr(F, IsL4OrM10, IdleL4, IdleL5))));

        auto SimpleTier = [&](const TCHAR* A, const TCHAR* B, const TCHAR* C) {
            FK2Val T23 = FemmeSelStr(F, A27, F.Str(B), F.Str(A));
            FK2Val T5  = FemmeSelStr(F, A36, F.Str(B), F.Str(A));
            return FemmeSelStr(F, IsL1, F.Str(A), FemmeSelStr(F, IsL4OrM10, F.Str(C), FemmeSelStr(F, F.BoolOr(IsL2, IsL3), T23, T5)));
        };
        auto FullTier = [&](const TCHAR* L1, const TCHAR* A, const TCHAR* B, const TCHAR* C, const TCHAR* C4) {
            FK2Val T2 = FemmeSelStr(F, A27, F.Str(B), F.Str(A));
            FK2Val T3 = FemmeSelStr(F, A41, F.Str(C), T2);
            FK2Val T5 = FemmeSelStr(F, A55, F.Str(C), FemmeSelStr(F, A36, F.Str(B), F.Str(A)));
            return FemmeSelStr(F, IsL1, F.Str(L1), FemmeSelStr(F, IsL2, T2, FemmeSelStr(F, IsL3, T3, FemmeSelStr(F, IsL4OrM10, F.Str(C4), T5))));
        };

        FK2Val CheersOut = SimpleTier(TEXT("DA_FamAnim_Cheer_A_00"), TEXT("DA_FamAnim_Cheer_B_00"), TEXT("DA_FamAnim_Cheer_C_00"));
        FK2Val DrkWOut   = SimpleTier(TEXT("DA_FamAnim_Drink_Weak_A_00"), TEXT("DA_FamAnim_Drink_Weak_B_00"), TEXT("DA_FamAnim_Drink_Weak_C_00"));
        FK2Val DrkSOut   = SimpleTier(TEXT("DA_FamAnim_Drink_Strong_A_00"), TEXT("DA_FamAnim_Drink_Strong_B_00"), TEXT("DA_FamAnim_Drink_Strong_C_00"));
        FK2Val ResWOut   = FullTier(TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_A_01"), TEXT("DA_FamAnim_Result_B_01"), TEXT("DA_FamAnim_Result_C_01"), TEXT("DA_FamAnim_Idle_C_02"));
        FK2Val ResSOut   = FullTier(TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_A_00"), TEXT("DA_FamAnim_Result_B_00"), TEXT("DA_FamAnim_Result_C_00"), TEXT("DA_FamAnim_Idle_C_07"));
        FK2Val SugOut    = FullTier(TEXT("DA_FamAnim_Suggest_A_00"), TEXT("DA_FamAnim_Suggest_A_00"), TEXT("DA_FamAnim_Suggest_B_00"), TEXT("DA_FamAnim_Suggest_C_00"), TEXT("DA_FamAnim_Idle_C_05"));
        FK2Val SugYOut   = FullTier(TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_A_00"), TEXT("DA_FamAnim_Suggest_Yes_B_00"), TEXT("DA_FamAnim_Suggest_Yes_C_00"), TEXT("DA_FamAnim_Idle_C_06"));
        FK2Val Pk5       = FemmeSelStr(F, IsMult10, F.Str(TEXT("DA_FamAnim_Idle_C_04")), F.Str(TEXT("DA_FamAnim_Puke_02")));
        FK2Val PkOut     = FemmeSelStr(F, IsL1, F.Str(TEXT("DA_FamAnim_Puke_00")),
                            FemmeSelStr(F, IsL2, F.Str(TEXT("DA_FamAnim_Puke_01")),
                                FemmeSelStr(F, IsL3, F.Str(TEXT("DA_FamAnim_Puke_02")),
                                    FemmeSelStr(F, IsL4, F.Str(TEXT("DA_FamAnim_Puke_04")), Pk5))));

        FK2Val OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Win")), F.Str(TEXT("DA_FamAnim_Win_01")), F.Str(TEXT("DA_FamAnim_Idle_A_00")));
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Shuffle")),      F.Str(TEXT("DA_FamAnim_Shuffle_A_00")), OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Puke")),         PkOut,     OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("SuggestYes")),   SugYOut,   OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Suggest")),      SugOut,    OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("ResultStrong")), ResSOut,   OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("ResultWeak")),   ResWOut,   OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("DrinkStrong")),  DrkSOut,   OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("DrinkWeak")),    DrkWOut,   OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Cheers")),       CheersOut, OutS);
        OutS = FemmeSelStr(F, Cat == F.Name(TEXT("Idle")),         IdleOut,   OutS);

        F.Return(F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { OutS }));
        F.End();
    }

    // 5. SetIdleClipSoft, ReleaseHoldAndSetIdle, StopPukeSparks, SpawnPukeSparks, FinishDefeatSequence, AdvanceCombatClipQueue, OnRep_CurrentClipRowName
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetIdleClipSoft"), Diag, { FK2ParamSpec::In(TEXT("NewIdleClip"), NmT) });
        F.Set(TEXT("CurrentIdleRowName"), F.Param(TEXT("NewIdleClip")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ReleaseHoldAndSetIdle"), Diag, { FK2ParamSpec::In(TEXT("NewIdleClip"), NmT) });
        F.Set(TEXT("CurrentIdleRowName"), F.Param(TEXT("NewIdleClip")));
        F.If(F.Var(TEXT("bHoldLastFrame")), [&] {
            F.Set(TEXT("bHoldLastFrame"),     F.Bool(false));
            F.Set(TEXT("QueuedClipRowName"),  F.Name(NAME_None));
            F.Set(TEXT("QueuedClipRowName2"), F.Name(NAME_None));
            F.If(F.BoolAnd(F.Var(TEXT("bCombatMode")), !F.Var(TEXT("bDefeatSequenceActive"))), [&] {
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Param(TEXT("NewIdleClip"))) });
            });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("StopPukeSparks"), Diag);
        F.If(F.Var(TEXT("ActivePukeSparkComp")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("ActivePukeSparkComp")), UActorComponent::StaticClass(), TEXT("Deactivate"));
            F.CallOn(F.Var(TEXT("ActivePukeSparkComp")), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), {
                FK2Arg::Named(TEXT("Object"), F.Self()),
            });
            F.Set(TEXT("ActivePukeSparkComp"), F.NullObj(UParticleSystemComponent::StaticClass()));
        });
        F.Set(TEXT("bPukeSparkSpawned"), F.Bool(false));
        F.Set(TEXT("PukeSparkDelay"),    F.Float(-1.0f));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SpawnPukeSparks"), Diag);
        F.Set(TEXT("bPukeSparkSpawned"), F.Bool(true));
        FK2Val PS = F.LoadAsset(F.Str(TEXT("/Game/GameElements/Bar/DrinkEffects/P_DiscoStarDust.P_DiscoStarDust")), UParticleSystem::StaticClass());
        F.If(PS.IsValidObj(), [&] {
            FK2Val Comp = F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAtLocation"), {
                FK2Arg::Named(TEXT("EmitterTemplate"), PS),
                FK2Arg::Named(TEXT("Location"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(2312.6f), F.Float(-764.0f), F.Float(-604.0f) })),
                FK2Arg::Named(TEXT("Scale"),    F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(0.45f), F.Float(0.45f), F.Float(0.45f) })),
                FK2Arg::Named(TEXT("bAutoDestroy"), F.Bool(true)),
            });
            F.Set(TEXT("ActivePukeSparkComp"), Comp);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FinishDefeatSequence"), Diag);
        FK2Val GoBk = F.Var(TEXT("bGoBackroomAfterDefeat"));
        F.DeclareLocal(TEXT("L_GoBackroom"), BoolT, &GoBk);
        F.Set(TEXT("bDefeatSequenceActive"),  F.Bool(false));
        F.Set(TEXT("DefeatHoldRemaining"),    F.Float(0.0f));
        F.Set(TEXT("PukeHoldRemaining"),      F.Float(0.0f));
        F.SelfCall(TEXT("StopPukeSparks"));
        F.Set(TEXT("DefeatHoldClipRow"),      F.Name(NAME_None));
        F.Set(TEXT("bHoldLastFrame"),         F.Bool(false));
        F.Set(TEXT("bGoBackroomAfterDefeat"), F.Bool(false));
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
            F.Set(TEXT("PukeHoldRemaining"), F.Float(0.0f));
            FK2Val DoHold = F.BoolAnd(F.Var(TEXT("DefeatHoldClipRow")) != F.Name(NAME_None), F.Var(TEXT("DefeatHoldRemaining")) > F.Float(0.0f));
            F.IfElse(DoHold, [&] {
                F.Set(TEXT("L_Next"), F.Var(TEXT("DefeatHoldClipRow")));
                F.Set(TEXT("DefeatHoldClipRow"), F.Name(NAME_None));
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("L_Next"))) });
                F.Set(TEXT("bCurrentLooping"), F.Bool(true));
            }, [&] {
                F.SelfCall(TEXT("FinishDefeatSequence"));
            });
        }, [&] {
            F.IfElse(F.Var(TEXT("BackroomState")) == F.Int(1), [&] {
                F.SelfCall(TEXT("AdvanceAfterPukeFinished"));
            }, [&] {
                F.IfElse(F.Var(TEXT("bExitCombatOnClipEnd")), [&] {
                    F.Set(TEXT("bExitCombatOnClipEnd"), F.Bool(false));
                    F.SelfCall(TEXT("SetCombatMode"), { FK2Arg::Named(TEXT("bInCombat"), F.Bool(false)) });
                }, [&] {
                    F.IfElse(F.Var(TEXT("QueuedClipRowName")) != F.Name(NAME_None), [&] {
                        F.Set(TEXT("L_Next"), F.Var(TEXT("QueuedClipRowName")));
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
            FK2Val Already = F.BoolAnd(F.Var(TEXT("bCombatMode")), F.Var(TEXT("CurrentClipRowName")) == F.Var(TEXT("LastAppliedClipRowName")));
            F.If(!Already, [&] {
                F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("CurrentClipRowName"))) });
            });
        });
        F.End();
    }

    // 6. PlayVoiceLine, PlayVoiceByPath, ApplyChooserClip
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
            F.CallOn(F.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("SetSound"), { FK2Arg::Named(TEXT("NewSound"), F.Param(TEXT("InSound"))) });
            F.Set(TEXT("bIsSpeaking"), F.Bool(true));
            F.CallOn(F.Var(TEXT("VoiceAudio")), UAudioComponent::StaticClass(), TEXT("Play"), { F.Float(0.0f) });
        }, [&] {
            F.Set(TEXT("LastVoiceDuration"), F.Float(0.0f));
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
                FK2Arg::Named(TEXT("InSound"), SW),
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
            FK2Val Nm = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Row.Field(TEXT("ResultAsset")) });
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), Nm) });
        }, [&] {
            F.SelfCall(TEXT("ApplyClipByRowName"), { FK2Arg::Named(TEXT("InRowName"), F.Var(TEXT("DefaultIdleRowName"))) });
        });
        F.End();
    }

    // 7. GetVfxFlipbookInfo & PlayVfxFlipbook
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
        F.Set(TEXT("bFound"),     F.Bool(false));
        F.Set(TEXT("Cols"),       F.Int(1));
        F.Set(TEXT("Rows"),       F.Int(1));
        F.Set(TEXT("FrameCount"), F.Int(1));
        F.Set(TEXT("FPS"),        F.Float(24.0f));
        F.Set(TEXT("OrigWidth"),  F.Int(720));
        F.Set(TEXT("OrigHeight"), F.Int(720));
        F.TryRow(FlipbooksDT, F.Param(TEXT("FlipbookRowName")), [&](const FK2Val& Row) {
            F.Set(TEXT("bFound"),       F.Bool(true));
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
            FK2Arg::Out(Found, TEXT("bFound")), FK2Arg::Out(Atlas, TEXT("AtlasTexture")),
            FK2Arg::Out(Cols, TEXT("Cols")),    FK2Arg::Out(Rows, TEXT("Rows")),
            FK2Arg::Out(Frames, TEXT("FrameCount")), FK2Arg::Out(FPS, TEXT("FPS")),
            FK2Arg::Out(OW, TEXT("OrigWidth")), FK2Arg::Out(OH, TEXT("OrigHeight")),
        });
        F.If(Found, [&] {
            F.Set(TEXT("LastVfxFlipbookRow"), F.Param(TEXT("FlipbookRowName")));
            F.Set(TEXT("VfxCols"),            Cols);
            F.Set(TEXT("VfxRows"),            Rows);
            F.Set(TEXT("VfxTotalFrames"),     Frames);
            F.Set(TEXT("VfxFPS"),             FPS);
            F.Set(TEXT("VfxElapsed"),         F.Float(0.0f));
            F.Set(TEXT("bVfxPlaying"),        F.Bool(true));

            FK2Val Tex = F.LoadAsset(Atlas, UTexture2D::StaticClass());
            F.IfElse(Tex.IsValidObj(), [&] {
                F.If(F.Var(TEXT("VfxOverlayMID")).IsValidObj(), [&] {
                    FK2Val VM = F.Var(TEXT("VfxOverlayMID"));
                    F.CallOn(VM, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), Tex });
                    F.CallOn(VM, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Cols")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Var(TEXT("VfxCols")) }) });
                    F.CallOn(VM, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("Rows")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Var(TEXT("VfxRows")) }) });
                    F.CallOn(VM, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("FrameIndex")),  F.Float(0.0f) });
                    F.CallOn(VM, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),  { F.Name(TEXT("MouthEnable")), F.Float(0.0f) });

                    FK2Val SafeOH = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { OH, F.Int(1) });
                    FK2Val Asp = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { OW })
                               / F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { SafeOH });
                    FK2Val AspClp = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { Asp, F.Float(0.5f), F.Float(2.5f) });
                    F.CallOn(F.Var(TEXT("VfxOverlayPlane")), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
                        FK2Arg::Named(TEXT("NewScale3D"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { AspClp * F.Float(0.68f), F.Float(0.68f), F.Float(1.0f) })),
                    });
                    F.CallOn(F.Var(TEXT("VfxOverlayPlane")), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(true)) });
                });
            }, [&] {
                F.Print(F.Str(TEXT("[DGR_MOD] ERROR: PlayVfxFlipbook texture load failed")), false);
            });
        });
        F.End();
    }

    // 8. EventGraph + Backroom functions (split to DGRK2FemmeBackroom.cpp)
    if (!BuildFemmeEventsAndBackroom(BP, SubUVMat, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->NetUpdateFrequency = 10.0f;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
