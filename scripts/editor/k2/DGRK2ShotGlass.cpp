#include "DGRK2SeatAndHands.h"
#include "DGRK2ScannerScreen.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"
#include "infra/DGRMaterialBuilder.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationAsset.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SCS_Node.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FirstPersonSkeletalMeshComponent.h"
#include "FirstPersonStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "PlayerCharacter.h"

namespace DGRK2 {
namespace {

UMaterialInterface* BuildCardMeshMaterial(FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_CardMesh"), OutErr, true)) return nullptr;
    MB.SetUnlit(BLEND_Masked, true, 0.35f);
    MB.Mat->bDisableDepthTest = false;

    UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
    auto* CardTex = MB.TextureParam(TEXT("CardTex"), DefTex);
    CardTex->SamplerType = SAMPLERTYPE_Color;
    auto* TintParam = MB.VectorParam(TEXT("TintColor"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
    auto* MulCol = MB.Mul(CardTex, TintParam);

    MB.Mat->EmissiveColor.Connect(0, MulCol);
    MB.Mat->OpacityMask.Connect(4, CardTex);
    return MB.FinalizeAndSave(OutErr);
}

} // namespace

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, UWidgetBlueprint* ScannerWBP, FString& OutErr) {
    if (!LocBP || !LocBP->GeneratedClass) {
        OutErr = TEXT("BuildShotGlassItemBlueprint: null LocBP");
        return nullptr;
    }
    USkeletalMesh* ShotMesh = DGRBP::RequireAsset<USkeletalMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SK_DGR_ShotGlass.SK_DGR_ShotGlass"), OutErr);
    if (!ShotMesh) return nullptr;
    UAnimSequence* DrinkSeq = DGRBP::RequireAsset<UAnimSequence>(TEXT("/Game/DGR_Mod/Animations/ShotGlass/ANIM_DGR_ShotGlass_Drink.ANIM_DGR_ShotGlass_Drink"), OutErr);
    if (!DrinkSeq) return nullptr;
    UStaticMesh* PlaneSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    if (!PlaneSM) return nullptr;
    UMaterialInterface* CardMat = BuildCardMeshMaterial(OutErr);
    if (!CardMat) return nullptr;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Items"), TEXT("ITM_DGR_ShotGlass_Item"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }

    // SCS: Root -> 4 shot glasses (R/L x 1P/3P), 2 prop slots (1P/3P), 2 card fan roots -> 10 cards each
    USCS_Node* RootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    auto InitSkel = [&](const TCHAR* Name, UClass* CompCls, bool bFP) {
        USCS_Node* N = DGRBP::AddSCSComponent(BP, CompCls, Name, RootNode);
        if (USkeletalMeshComponent* C = Cast<USkeletalMeshComponent>(N->ComponentTemplate)) {
            C->SetSkeletalMesh(ShotMesh);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetSimulatePhysics(false);
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetVisibility(false, true);
        }
    };
    InitSkel(TEXT("FPShotMesh"),  UFirstPersonSkeletalMeshComponent::StaticClass(), true);
    InitSkel(TEXT("TPShotMesh"),  USkeletalMeshComponent::StaticClass(),            false);
    InitSkel(TEXT("FPShotMeshL"), UFirstPersonSkeletalMeshComponent::StaticClass(), true);
    InitSkel(TEXT("TPShotMeshL"), USkeletalMeshComponent::StaticClass(),            false);

    auto InitProp = [&](const TCHAR* Name, UClass* CompCls, bool bFP) {
        USCS_Node* N = DGRBP::AddSCSComponent(BP, CompCls, Name, RootNode);
        if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(N->ComponentTemplate)) {
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetSimulatePhysics(false);
            if (bFP) { C->SetCastShadow(false); C->bCastDynamicShadow = false; }
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetVisibility(false, true);
        }
    };
    InitProp(TEXT("FPPropMesh"), UFirstPersonStaticMeshComponent::StaticClass(), true);
    InitProp(TEXT("TPPropMesh"), UStaticMeshComponent::StaticClass(),            false);

    auto InitSkelProp = [&](const TCHAR* Name, UClass* CompCls, bool bFP) {
        USCS_Node* N = DGRBP::AddSCSComponent(BP, CompCls, Name, RootNode);
        if (USkeletalMeshComponent* C = Cast<USkeletalMeshComponent>(N->ComponentTemplate)) {
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetSimulatePhysics(false);
            if (bFP) { C->SetCastShadow(false); C->bCastDynamicShadow = false; }
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetVisibility(false, true);
        }
    };
    InitSkelProp(TEXT("FPSkelPropMesh"), UFirstPersonSkeletalMeshComponent::StaticClass(), true);
    InitSkelProp(TEXT("TPSkelPropMesh"), USkeletalMeshComponent::StaticClass(),            false);
    UStaticMesh* CylSM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto InitCable = [&](const TCHAR* Name, UClass* CompCls, bool bFP) {
        USCS_Node* N = DGRBP::AddSCSComponent(BP, CompCls, Name, RootNode);
        if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(N->ComponentTemplate)) {
            if (CylSM) C->SetStaticMesh(CylSM);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCastShadow(false);
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetVisibility(false, true);
        }
    };
    InitCable(TEXT("FPSkelCable"), UFirstPersonStaticMeshComponent::StaticClass(), true);
    InitCable(TEXT("TPSkelCable"), UStaticMeshComponent::StaticClass(),            false);

    USCS_Node* FPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("FPCardFanRoot"), RootNode);
    USCS_Node* TPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("TPCardFanRoot"), RootNode);
    auto InitCardMesh = [&](USCS_Node* Node, bool bFP) {
        if (UStaticMeshComponent* C = Infra::ConfigureStaticMesh(Node, PlaneSM, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.0692f, 0.1230f, 1.0f), true, CardMat)) {
            if (bFP) {
                if (FBoolProperty* PFP = FindFProperty<FBoolProperty>(UFirstPersonStaticMeshComponent::StaticClass(), TEXT("EnabledFPFOV"))) {
                    PFP->SetPropertyValue_InContainer(C, true);
                }
            }
            C->SetGenerateOverlapEvents(false);
            C->SetSimulatePhysics(false);
            C->SetCastShadow(false);
            C->bCastDynamicShadow = false;
            C->SetOnlyOwnerSee(bFP);
            C->SetOwnerNoSee(!bFP);
            C->SetVisibility(false, true);
        }
    };
    for (int32 i = 0; i < 10; ++i) {
        InitCardMesh(DGRBP::AddSCSComponent(BP, UFirstPersonStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("FPCard%d"), i), FPRootNode), true);
        InitCardMesh(DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(),            *FString::Printf(TEXT("TPCard%d"), i), TPRootNode), false);
    }

    // Variables
    const FEdGraphPinType BoolT    = FK2Emitter::PinBool();
    const FEdGraphPinType IntT     = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT   = FK2Emitter::PinFloat();
    const FEdGraphPinType NameT    = FK2Emitter::PinName();
    const FEdGraphPinType CharT    = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType MidT     = FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass());
    const FEdGraphPinType IntArrT  = FK2Emitter::PinArray(IntT);
    const FEdGraphPinType BoolArrT = FK2Emitter::PinArray(BoolT);

    auto AddV = [&](FName N, const FEdGraphPinType& T, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, T, S, Diag);
    };
    AddV(TEXT("AttachedCharacter"),    CharT,    TEXT(""),                       true, true);
    AddV(TEXT("bShotGlassVisible"),    BoolT,    TEXT("false"),                  true, true);
    AddV(TEXT("bLeftShotVisible"),     BoolT,    TEXT("false"),                  true, true);
    AddV(TEXT("SocketName"),           NameT,    TEXT("Dwarf_HandR_AttachSocket"));
    AddV(TEXT("SocketNameL"),          NameT,    TEXT("Dwarf_HandL_AttachSocket"));
    AddV(TEXT("CardBoneNameL"),        NameT,    TEXT("Dwarf_ArmLHand"));
    AddV(TEXT("FanHandCount"),         IntT,     TEXT("0"));
    AddV(TEXT("ActiveFPClassPSC"),     FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()));
    AddV(TEXT("ActiveTPClassPSC"),     FK2Emitter::PinObject(UParticleSystemComponent::StaticClass()));
    AddV(TEXT("FanBattlePhase"),       IntT,     TEXT("0"));
    AddV(TEXT("FanHasSeated"),         BoolT,    TEXT("false"));
    AddV(TEXT("LocalHoveredCardIdx"),  IntT,     TEXT("-1"));
    AddV(TEXT("LocalSelectedCardIdx"), IntT,     TEXT("-1"));
    AddV(TEXT("DiscardMarkedMask"),    IntT,     TEXT("0"));
    AddV(TEXT("CardFanRevealAlpha"),   FloatT,   TEXT("0.0"));
    AddV(TEXT("bCardFanForceHidden"),  BoolT,    TEXT("false"));
    AddV(TEXT("CardLaunchIdx"),        IntT,     TEXT("-1"));
    AddV(TEXT("CardLaunchTimer"),      FloatT,   TEXT("0.0"));
    AddV(TEXT("FanCardCanUse"),        BoolArrT, TEXT(""));
    AddV(TEXT("FanCardSealed"),        BoolArrT, TEXT(""));
    AddV(TEXT("FanCanAffordCardCost"), BoolT,    TEXT("true"));
    for (int32 i = 0; i < 10; ++i) {
        AddV(*FString::Printf(TEXT("CardPopAlpha%d"), i), FloatT, TEXT("0.0"));
        AddV(*FString::Printf(TEXT("FPCardMID%d"),    i), MidT);
        AddV(*FString::Printf(TEXT("TPCardMID%d"),    i), MidT);
    }
    AddShotGlassV12SCSAndVars(BP, ScannerWBP, ShotMesh, Diag);

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    UClass* LocCls = LocBP->GeneratedClass;

    // 1. SyncAttachmentAndVisibility()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncAttachmentAndVisibility"), Diag);
        FK2Val SnapRule = F.Enum(StaticEnum<EAttachmentRule>(), static_cast<int64>(EAttachmentRule::SnapToTarget));
        auto AttachComp = [&](FName CompV, const FK2Val& Parent, const FK2Val& Sock) {
            F.CallOn(F.Var(CompV), USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), {
                FK2Arg::Named(TEXT("Parent"),               Parent),
                FK2Arg::Named(TEXT("SocketName"),           Sock),
                FK2Arg::Named(TEXT("LocationRule"),         SnapRule),
                FK2Arg::Named(TEXT("RotationRule"),         SnapRule),
                FK2Arg::Named(TEXT("ScaleRule"),            SnapRule),
                FK2Arg::Named(TEXT("bWeldSimulatedBodies"), F.Bool(false)),
            });
        };

        FK2Val Ch = F.Var(TEXT("AttachedCharacter"));
        F.IfElse(Ch.IsValidObj(), [&] {
            FK2Val FPMesh = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
            FK2Val TPMesh = F.ExtGet(Ch, ACharacter::StaticClass(), TEXT("Mesh"));
            FK2Val SockR  = F.Var(TEXT("SocketName"));
            FK2Val SockL  = F.Var(TEXT("SocketNameL"));
            FK2Val BoneL  = F.Var(TEXT("CardBoneNameL"));

            AttachComp(TEXT("FPShotMesh"),    FPMesh, SockR);
            AttachComp(TEXT("TPShotMesh"),    TPMesh, SockR);
            AttachComp(TEXT("FPShotMeshL"),   FPMesh, SockL);
            AttachComp(TEXT("TPShotMeshL"),   TPMesh, SockL);
            AttachComp(TEXT("FPPropMesh"),     FPMesh, SockR);
            AttachComp(TEXT("TPPropMesh"),     TPMesh, SockR);
            AttachComp(TEXT("FPSkelPropMesh"), FPMesh, SockR);
            AttachComp(TEXT("TPSkelPropMesh"), TPMesh, SockR);
            AttachComp(TEXT("FPCardFanRoot"),  FPMesh, BoneL);
            AttachComp(TEXT("TPCardFanRoot"),  TPMesh, BoneL);

            for (const TCHAR* ShotV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
                F.CallOn(F.Var(ShotV), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(F, 0.0f, 0.0f, -6.2f)),
                    FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, 0.0f, 0.0f, 180.0f)),
                    FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                });
                K2Ops::SetComponentRelScale(F, F.Var(ShotV), K2Ops::MakeVector(F, 0.95f, 0.95f, 0.95f));
            }
            for (const TCHAR* FanV : { TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
                F.CallOn(F.Var(FanV), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(F, 16.4976f, 5.3237f, -0.9073f)),
                    FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, -63.6276f, 96.9556f, 18.8357f)),
                    FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                });
            }

            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FPShotMesh")),  F.Var(TEXT("bShotGlassVisible")), true);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("TPShotMesh")),  F.Var(TEXT("bShotGlassVisible")), true);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FPShotMeshL")), F.Var(TEXT("bLeftShotVisible")),  true);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("TPShotMeshL")), F.Var(TEXT("bLeftShotVisible")),  true);
        }, [&] {
            FK2Val Root = F.Var(TEXT("Root"));
            FK2Val None = F.Name(NAME_None);
            for (const TCHAR* CompV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL"),
                                        TEXT("FPPropMesh"), TEXT("TPPropMesh"), TEXT("FPSkelPropMesh"), TEXT("TPSkelPropMesh"),
                                        TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
                AttachComp(CompV, Root, None);
                K2Ops::SetComponentVisibility(F, F.Var(CompV), F.Bool(false), true);
            }
            F.Set(TEXT("CardFanRevealAlpha"), 0.0f);
            F.Set(TEXT("bCardFanForceHidden"), false);
        });
        F.End();
    }

    // 2. RepNotifies -> SyncAttachmentAndVisibility
    for (const TCHAR* VarNm : { TEXT("AttachedCharacter"), TEXT("bShotGlassVisible"), TEXT("bLeftShotVisible") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, VarNm, Diag);
        R.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        R.End();
    }

    // 3. AttachToCharacter, ResetLiquidFull, PlayDrinkLiquidAnim, SetShotHandsVisible, SetShotVisible
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AttachToCharacter"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("bVisible"),   BoolT),
        });
        F.Call(AActor::StaticClass(), TEXT("SetOwner"), { FK2Arg::Named(TEXT("NewOwner"), F.Param(TEXT("TargetChar"))) });
        F.Set(TEXT("AttachedCharacter"), F.Param(TEXT("TargetChar")));
        F.Set(TEXT("bShotGlassVisible"), F.Param(TEXT("bVisible")));
        F.Set(TEXT("bLeftShotVisible"),  false);
        F.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ResetLiquidFull"), Diag);
        for (const TCHAR* MeshV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
            FK2Val M = F.Var(MeshV);
            F.CallOn(M, USkeletalMeshComponent::StaticClass(), TEXT("PlayAnimation"), {
                FK2Arg::Named(TEXT("NewAnimToPlay"), F.Obj(DrinkSeq, UAnimationAsset::StaticClass())),
                FK2Arg::Named(TEXT("bLooping"),      F.Bool(false)),
            });
            F.CallOn(M, USkeletalMeshComponent::StaticClass(), TEXT("SetPosition"), {
                FK2Arg::Named(TEXT("InPos"),         F.Float(0.0f)),
                FK2Arg::Named(TEXT("bFireNotifies"), F.Bool(false)),
            });
            F.CallOn(M, USkeletalMeshComponent::StaticClass(), TEXT("Stop"));
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("PlayDrinkLiquidAnim"), Diag, {
            FK2ParamSpec::In(TEXT("PlayRate"), FloatT),
        });
        for (const TCHAR* MeshV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
            FK2Val M = F.Var(MeshV);
            F.CallOn(M, USkeletalMeshComponent::StaticClass(), TEXT("PlayAnimation"), {
                FK2Arg::Named(TEXT("NewAnimToPlay"), F.Obj(DrinkSeq, UAnimationAsset::StaticClass())),
                FK2Arg::Named(TEXT("bLooping"),      F.Bool(false)),
            });
            F.CallOn(M, USkeletalMeshComponent::StaticClass(), TEXT("SetPlayRate"), {
                FK2Arg::Named(TEXT("Rate"), F.Param(TEXT("PlayRate"))),
            });
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetShotHandsVisible"), Diag, {
            FK2ParamSpec::In(TEXT("bRightVisible"), BoolT),
            FK2ParamSpec::In(TEXT("bLeftVisible"),  BoolT),
        });
        F.Set(TEXT("bShotGlassVisible"), F.Param(TEXT("bRightVisible")));
        F.Set(TEXT("bLeftShotVisible"),  F.Param(TEXT("bLeftVisible")));
        F.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        F.If(F.BoolOr(F.Param(TEXT("bRightVisible")), F.Param(TEXT("bLeftVisible"))), [&] {
            F.SelfCall(TEXT("ResetLiquidFull"));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetShotVisible"), Diag, {
            FK2ParamSpec::In(TEXT("bVisible"), BoolT),
        });
        F.SelfCall(TEXT("SetShotHandsVisible"), {
            FK2Arg::Named(TEXT("bRightVisible"), F.Param(TEXT("bVisible"))),
            FK2Arg::Named(TEXT("bLeftVisible"),  F.Bool(false)),
        });
        F.End();
    }

    // 4. ShowTrickProp(PropId)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ShowTrickProp"), Diag, {
            FK2ParamSpec::In(TEXT("PropId"), NameT),
        });
        struct FPropSpec { const TCHAR* Key; const TCHAR* MeshPath; float Scl; };
        static const FPropSpec Props[7] = {
            { TEXT("Check"),        TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Lighter.SM_DGR_Prop_Lighter"), 1.6f  },
            { TEXT("CoolOff"),      TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Icepick.SM_DGR_Prop_Icepick"), 1.0f  },
            { TEXT("Bell"),         TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Bell.SM_DGR_Prop_Bell"),       1.0f  },
            { TEXT("Breakthrough"), TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Hammer.SM_DGR_Prop_Hammer"),   1.0f  },
            { TEXT("Doping"),       TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Syringe.SM_DGR_Prop_Syringe"), 1.0f  },
            { TEXT("CoinFlip"),     TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin.SM_DGR_Coin"),                       0.55f },
            { TEXT("ResetShot"),    TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_Pistol.SM_DGR_Prop_Pistol"),   1.0f  },
        };
        F.Local(TEXT("L_Matched"), F.Bool(false));
        for (const FPropSpec& P : Props) {
            F.If(F.Param(TEXT("PropId")) == F.Name(P.Key), [&] {
                F.Set(TEXT("L_Matched"), true);
                FK2Val SM = F.LoadAsset(F.Str(P.MeshPath), UStaticMesh::StaticClass());
                F.If(SM.IsValidObj(), [&] {
                    for (const TCHAR* CompV : { TEXT("FPPropMesh"), TEXT("TPPropMesh") }) {
                        FK2Val C = F.Var(CompV);
                        F.CallOn(C, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), { FK2Arg::Named(TEXT("NewMesh"), SM) });
                        F.CallOn(C, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                            FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(F, 0.0f, 0.0f, 0.0f)),
                            FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, 0.0f, 0.0f, 0.0f)),
                            FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                            FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                        });
                        K2Ops::SetComponentRelScale(F, C, K2Ops::MakeVector(F, P.Scl, P.Scl, P.Scl));
                        K2Ops::SetComponentVisibility(F, C, F.Bool(true));
                    }
                });
            });
        }
        F.If(!F.Var(TEXT("L_Matched")), [&] {
            for (const TCHAR* CompV : { TEXT("FPPropMesh"), TEXT("TPPropMesh") }) {
                K2Ops::SetComponentVisibility(F, F.Var(CompV), F.Bool(false));
            }
        });

        struct FSkelPropSpec { const TCHAR* Key; const TCHAR* MeshPath; bool bLeftHand; bool bIsScanner; };
        static const FSkelPropSpec SkelProps[7] = {
            { TEXT("Class_Driller"),    TEXT("/Game/WeaponsNTools/FlameThrower/SK_Flamethrower_A.SK_Flamethrower_A"),             false, false },
            { TEXT("Class_Engineer"),   TEXT("/Game/WeaponsNTools/LaserPointer/SK_LaserPointer.SK_LaserPointer"),                 false, true  },
            { TEXT("Class_Engineer_L"), TEXT("/Game/WeaponsNTools/LaserPointer/SK_LaserPointer.SK_LaserPointer"),                 false, true  },
            { TEXT("Class_Engineer_C"), TEXT("/Game/WeaponsNTools/LaserPointer/SK_LaserPointer.SK_LaserPointer"),                 false, true  },
            { TEXT("Class_Engineer_R"), TEXT("/Game/WeaponsNTools/LaserPointer/SK_LaserPointer.SK_LaserPointer"),                 false, true  },
            { TEXT("Class_Scout"),      TEXT("/Game/WeaponsNTools/GrapplingGun/SK_Pistol_GrapplingGun_01.SK_Pistol_GrapplingGun_01"), false, false },
            { TEXT("Class_Gunner"),     TEXT("/Game/WeaponsNTools/Revolver/SK_Revolver_A.SK_Revolver_A"),                         false, false },
        };
        F.Local(TEXT("L_SkelMatched"), F.Bool(false));
        F.Local(TEXT("L_ScannerVis"),  F.Bool(false));
        FK2Val SnapRule2 = F.Enum(StaticEnum<EAttachmentRule>(), static_cast<int64>(EAttachmentRule::SnapToTarget));
        for (const FSkelPropSpec& SP : SkelProps) {
            F.If(F.Param(TEXT("PropId")) == F.Name(SP.Key), [&] {
                F.Set(TEXT("L_SkelMatched"), true);
                if (SP.bIsScanner) F.Set(TEXT("L_ScannerVis"), true);
                FK2Val SK = F.LoadAsset(F.Str(SP.MeshPath), USkeletalMesh::StaticClass());
                FK2Val Ch = F.Var(TEXT("AttachedCharacter"));
                F.IfAnd({ [&] { return SK.IsValidObj(); }, [&] { return Ch.IsValidObj(); } }, [&] {
                    FK2Val FPMesh = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetFPMesh"));
                    FK2Val TPMesh = F.ExtGet(Ch, ACharacter::StaticClass(), TEXT("Mesh"));
                    FK2Val Sock   = F.Var(SP.bLeftHand ? TEXT("SocketNameL") : TEXT("SocketName"));
                    auto BindSkel = [&](const TCHAR* CompV, const FK2Val& Parent) {
                        FK2Val C = F.Var(CompV);
                        F.CallOn(C, USkeletalMeshComponent::StaticClass(), TEXT("SetSkeletalMesh"), {
                            FK2Arg::Named(TEXT("NewMesh"), SK),
                            FK2Arg::Named(TEXT("bReinitPose"), F.Bool(true)),
                        });
                        F.If(Parent.IsValidObj(), [&] {
                            F.CallOn(C, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), {
                                FK2Arg::Named(TEXT("Parent"),               Parent),
                                FK2Arg::Named(TEXT("SocketName"),           Sock),
                                FK2Arg::Named(TEXT("LocationRule"),         SnapRule2),
                                FK2Arg::Named(TEXT("RotationRule"),         SnapRule2),
                                FK2Arg::Named(TEXT("ScaleRule"),            SnapRule2),
                                FK2Arg::Named(TEXT("bWeldSimulatedBodies"), F.Bool(false)),
                            });
                        });
                        K2Ops::SetComponentRelScale(F, C, K2Ops::MakeVector(F, 1.0f, 1.0f, 1.0f));
                        K2Ops::SetComponentVisibility(F, C, F.Bool(true));
                    };
                    BindSkel(TEXT("FPSkelPropMesh"), FPMesh);
                    BindSkel(TEXT("TPSkelPropMesh"), TPMesh);
                });
            });
        }
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("FPScannerWidget")), F.Var(TEXT("L_ScannerVis")));
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("TPScannerWidget")), F.Var(TEXT("L_ScannerVis")));
        F.If(!F.Var(TEXT("L_SkelMatched")), [&] {
            for (const TCHAR* CompV : { TEXT("FPSkelPropMesh"), TEXT("TPSkelPropMesh"), TEXT("FPSkelCable"), TEXT("TPSkelCable") }) {
                K2Ops::SetComponentVisibility(F, F.Var(CompV), F.Bool(false));
            }
        });
        F.End();
    }

    // 4b. TriggerClassTrickVFX(PropId, bActive) — native DRG Blowtorch flame, Revolver muzzleflash, GrapplingGun cable
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerClassTrickVFX"), Diag, {
            FK2ParamSpec::In(TEXT("PropId"),  NameT),
            FK2ParamSpec::In(TEXT("bActive"), BoolT),
        });
        auto ClearPSCs = [&](bool bSoftDeactivate) {
            for (const TCHAR* PV : { TEXT("ActiveFPClassPSC"), TEXT("ActiveTPClassPSC") }) {
                F.If(F.Var(PV).IsValidObj(), [&] {
                    if (bSoftDeactivate) {
                        F.CallOn(F.Var(PV), UActorComponent::StaticClass(), TEXT("Deactivate"));
                    } else {
                        F.CallOn(F.Var(PV), UActorComponent::StaticClass(), TEXT("K2_DestroyComponent"), { FK2Arg::Named(TEXT("Object"), F.Self()) });
                    }
                    F.Set(PV, F.NullObj(UParticleSystemComponent::StaticClass()));
                });
            }
        };
        auto SpawnPairedPS = [&](const TCHAR* FPPath, const TCHAR* TPPath, const TCHAR* FPComp, const TCHAR* TPComp, FName Sock, const FVector& Loc, float Scl) {
            FK2Val FPPS = F.LoadAsset(F.Str(FPPath), UParticleSystem::StaticClass());
            FK2Val TPPS = F.LoadAsset(F.Str(TPPath), UParticleSystem::StaticClass());
            FK2Val LocV = K2Ops::MakeVector(F, Loc.X, Loc.Y, Loc.Z);
            FK2Val SclV = K2Ops::MakeVector(F, Scl, Scl, Scl);
            F.If(FPPS.IsValidObj(), [&] {
                FK2Val C = F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), {
                    FK2Arg::Named(TEXT("EmitterTemplate"),   FPPS),
                    FK2Arg::Named(TEXT("AttachToComponent"), F.Var(FPComp)),
                    FK2Arg::Named(TEXT("AttachPointName"),   F.Name(Sock)),
                    FK2Arg::Named(TEXT("Location"),          LocV),
                    FK2Arg::Named(TEXT("Scale"),             SclV),
                    FK2Arg::Named(TEXT("bAutoDestroy"),      F.Bool(true)),
                });
                F.If(C.IsValidObj(), [&] {
                    F.CallOn(C, UPrimitiveComponent::StaticClass(), TEXT("SetOnlyOwnerSee"), { F.Bool(true) });
                    F.Set(TEXT("ActiveFPClassPSC"), C);
                });
            });
            F.If(TPPS.IsValidObj(), [&] {
                FK2Val C = F.Call(UGameplayStatics::StaticClass(), TEXT("SpawnEmitterAttached"), {
                    FK2Arg::Named(TEXT("EmitterTemplate"),   TPPS),
                    FK2Arg::Named(TEXT("AttachToComponent"), F.Var(TPComp)),
                    FK2Arg::Named(TEXT("AttachPointName"),   F.Name(Sock)),
                    FK2Arg::Named(TEXT("Location"),          LocV),
                    FK2Arg::Named(TEXT("Scale"),             SclV),
                    FK2Arg::Named(TEXT("bAutoDestroy"),      F.Bool(true)),
                });
                F.If(C.IsValidObj(), [&] {
                    F.CallOn(C, UPrimitiveComponent::StaticClass(), TEXT("SetOwnerNoSee"), { F.Bool(true) });
                    F.Set(TEXT("ActiveTPClassPSC"), C);
                });
            });
        };
        F.IfElse(F.Param(TEXT("bActive")), [&] {
            ClearPSCs(false);
            FK2Val PID = F.Param(TEXT("PropId"));
            F.If(PID == F.Name(TEXT("Class_Driller")), [&] {
                SpawnPairedPS(TEXT("/Game/WeaponsNTools/FlameThrower/Particles/P_WPN_Flamethrower_Plume_1stPerson.P_WPN_Flamethrower_Plume_1stPerson"),
                              TEXT("/Game/WeaponsNTools/FlameThrower/Particles/P_WPN_Flamethrower_Plume_1stPerson.P_WPN_Flamethrower_Plume_1stPerson"),
                              TEXT("FPSkelPropMesh"), TEXT("TPSkelPropMesh"), TEXT("Muzzle"), FVector::ZeroVector, 0.55f);
            });
            F.If(PID == F.Name(TEXT("Class_Gunner")), [&] {
                SpawnPairedPS(TEXT("/Game/WeaponsNTools/Revolver/P_FP_Pistol_B_Muzzleflash.P_FP_Pistol_B_Muzzleflash"),
                              TEXT("/Game/WeaponsNTools/Revolver/P_TP_Pistol_B_Muzzleflash.P_TP_Pistol_B_Muzzleflash"),
                              TEXT("FPSkelPropMesh"), TEXT("TPSkelPropMesh"), TEXT("Muzzle"), FVector::ZeroVector, 1.0f);
            });
            F.If(PID == F.Name(TEXT("ResetShot")), [&] {
                SpawnPairedPS(TEXT("/Game/WeaponsNTools/Revolver/P_FP_Pistol_B_Muzzleflash.P_FP_Pistol_B_Muzzleflash"),
                              TEXT("/Game/WeaponsNTools/Revolver/P_TP_Pistol_B_Muzzleflash.P_TP_Pistol_B_Muzzleflash"),
                              TEXT("FPPropMesh"), TEXT("TPPropMesh"), NAME_None, FVector(0.0f, -18.0f, 6.0f), 1.15f);
            });
            F.If(PID == F.Name(TEXT("Class_Scout")), [&] {
                FK2Val CabMat = F.LoadAsset(F.Str(TEXT("/Game/WeaponsNTools/GrapplingGun/Materials/M_Grapplinggun_Cable.M_Grapplinggun_Cable")), UMaterialInterface::StaticClass());
                FK2Val SnapR = F.Enum(StaticEnum<EAttachmentRule>(), static_cast<int64>(EAttachmentRule::SnapToTarget));
                for (int32 k = 0; k < 2; ++k) {
                    FK2Val Cab = F.Var(k == 0 ? TEXT("FPSkelCable") : TEXT("TPSkelCable"));
                    FK2Val Par = F.Var(k == 0 ? TEXT("FPSkelPropMesh") : TEXT("TPSkelPropMesh"));
                    F.CallOn(Cab, USceneComponent::StaticClass(), TEXT("K2_AttachToComponent"), {
                        FK2Arg::Named(TEXT("Parent"), Par), FK2Arg::Named(TEXT("SocketName"), F.Name(NAME_None)),
                        FK2Arg::Named(TEXT("LocationRule"), SnapR), FK2Arg::Named(TEXT("RotationRule"), SnapR),
                        FK2Arg::Named(TEXT("ScaleRule"), SnapR), FK2Arg::Named(TEXT("bWeldSimulatedBodies"), F.Bool(false)),
                    });
                    F.If(CabMat.IsValidObj(), [&] {
                        F.CallOn(Cab, UPrimitiveComponent::StaticClass(), TEXT("SetMaterial"), { F.Int(0), CabMat });
                    });
                    F.CallOn(Cab, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                        FK2Arg::Named(TEXT("NewLocation"), K2Ops::MakeVector(F, 0.0f, 65.0f, 13.0f)),
                        FK2Arg::Named(TEXT("NewRotation"), K2Ops::MakeRotator(F, 0.0f, 0.0f, 90.0f)),
                        FK2Arg::Named(TEXT("bSweep"), F.Bool(false)), FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
                    });
                    K2Ops::SetComponentRelScale(F, Cab, K2Ops::MakeVector(F, 0.025f, 0.025f, 1.10f));
                    K2Ops::SetComponentVisibility(F, Cab, F.Bool(true));
                }
            });
        }, [&] {
            ClearPSCs(true);
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("FPSkelCable")), F.Bool(false));
            K2Ops::SetComponentVisibility(F, F.Var(TEXT("TPSkelCable")), F.Bool(false));
        });
        F.End();
    }

    // 5. Card fan setters: SetCardDiscardMask, TriggerCardLaunch, SetCardFanForceHidden
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCardDiscardMask"), Diag, { FK2ParamSpec::In(TEXT("Mask"), IntT) });
        F.Set(TEXT("DiscardMarkedMask"), F.Param(TEXT("Mask")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerCardLaunch"), Diag, { FK2ParamSpec::In(TEXT("CardIdx"), IntT) });
        F.Set(TEXT("CardLaunchIdx"),   F.Param(TEXT("CardIdx")));
        F.Set(TEXT("CardLaunchTimer"), 0.28f);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCardFanForceHidden"), Diag, { FK2ParamSpec::In(TEXT("bHidden"), BoolT) });
        F.Set(TEXT("bCardFanForceHidden"), F.Param(TEXT("bHidden")));
        F.End();
    }

    // 6. RefreshHandCards(Cards, Ranks, BattlePhase, bHasSeated)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshHandCards"), Diag, {
            FK2ParamSpec::In(TEXT("Cards"),       IntArrT),
            FK2ParamSpec::In(TEXT("Ranks"),       IntArrT),
            FK2ParamSpec::In(TEXT("BattlePhase"), IntT),
            FK2ParamSpec::In(TEXT("bHasSeated"),  BoolT),
        });
        F.Set(TEXT("FanBattlePhase"), F.Param(TEXT("BattlePhase")));
        F.Set(TEXT("FanHasSeated"),   F.Param(TEXT("bHasSeated")));
        FK2Val LenC = F.ArrLen(F.Param(TEXT("Cards")));
        FK2Val LenR = F.ArrLen(F.Param(TEXT("Ranks")));
        // Skip overwriting card fan if Cards arrived before sibling Ranks array in replication
        F.If(!F.BoolAnd(LenC > 0, LenR < LenC), [&] {
            FK2Val Clp10 = K2Ops::MinInt(F, K2Ops::MinInt(F, LenC, LenR), F.Int(10));
            F.Set(TEXT("FanHandCount"), Clp10);

            for (int32 i = 0; i < 10; ++i) {
                const FName FPN(*FString::Printf(TEXT("FPCard%d"),    i));
                const FName TPN(*FString::Printf(TEXT("TPCard%d"),    i));
                const FName FPMN(*FString::Printf(TEXT("FPCardMID%d"), i));
                const FName TPMN(*FString::Printf(TEXT("TPCardMID%d"), i));

                F.IfElse(F.Int(i) < F.Var(TEXT("FanHandCount")), [&] {
                    FK2Val IconPath;
                    F.Call(LocCls, TEXT("GetSkillCardDisplayInfo"), {
                        FK2Arg::Named(TEXT("SkillID"),         F.ArrGet(F.Param(TEXT("Cards")), i)),
                        FK2Arg::Named(TEXT("Rank"),            F.ArrGet(F.Param(TEXT("Ranks")), i)),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(IconPath, TEXT("IconPath")),
                    });
                    FK2Val Tex = F.LoadAsset(IconPath, UTexture2D::StaticClass());
                    F.If(Tex.IsValidObj(), [&] {
                        auto ApplyTex = [&](FName CompV, FName MidV) {
                            F.If(!F.Var(MidV).IsValidObj(), [&] {
                                F.Set(MidV, F.CallOn(F.Var(CompV), UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                                    FK2Arg::Named(TEXT("ElementIndex"), F.Int(0)),
                                }));
                            });
                            F.If(F.Var(MidV).IsValidObj(), [&] {
                                K2Ops::SetMIDTexture(F, F.Var(MidV), TEXT("CardTex"), Tex);
                            });
                        };
                        ApplyTex(FPN, FPMN);
                        ApplyTex(TPN, TPMN);
                    });
                }, [&] {
                    K2Ops::SetComponentVisibility(F, F.Var(FPN), F.Bool(false));
                    K2Ops::SetComponentVisibility(F, F.Var(TPN), F.Bool(false));
                });
            }
        });
        F.End();
    }

    // 7. UpdateCardFanHighlights(CanUse, Sealed, bCanAffordCost, HoveredIdx, SelectedIdx)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("UpdateCardFanHighlights"), Diag, {
            FK2ParamSpec::In(TEXT("CanUse"),         BoolArrT),
            FK2ParamSpec::In(TEXT("Sealed"),         BoolArrT),
            FK2ParamSpec::In(TEXT("bCanAffordCost"), BoolT),
            FK2ParamSpec::In(TEXT("HoveredIdx"),     IntT),
            FK2ParamSpec::In(TEXT("SelectedIdx"),    IntT),
        });
        F.Set(TEXT("FanCardCanUse"),        F.Param(TEXT("CanUse")));
        F.Set(TEXT("FanCardSealed"),        F.Param(TEXT("Sealed")));
        F.Set(TEXT("FanCanAffordCardCost"), F.Param(TEXT("bCanAffordCost")));
        F.Set(TEXT("LocalHoveredCardIdx"),  F.Param(TEXT("HoveredIdx")));
        F.Set(TEXT("LocalSelectedCardIdx"), F.Param(TEXT("SelectedIdx")));

        FK2Val LenCU = F.ArrLen(F.Param(TEXT("CanUse")));
        FK2Val LenSd = F.ArrLen(F.Param(TEXT("Sealed")));
        for (int32 i = 0; i < 10; ++i) {
            const FName FPMN(*FString::Printf(TEXT("FPCardMID%d"), i));
            F.IfAnd({
                [&] { return F.Var(FPMN).IsValidObj(); },
                [&] { return F.Int(i) < F.Var(TEXT("FanHandCount")); },
            }, [&] {
                FK2Val OkCU  = F.Select(F.Int(i) < LenCU, BoolT, [&] { return F.ArrGet(F.Param(TEXT("CanUse")), i); }, [&] { return F.Bool(false); });
                FK2Val IsSd  = F.Select(F.Int(i) < LenSd, BoolT, [&] { return F.ArrGet(F.Param(TEXT("Sealed")), i); }, [&] { return F.Bool(false); });
                FK2Val EnAll = F.BoolAnd(F.BoolAnd(OkCU, !IsSd), F.Param(TEXT("bCanAffordCost")));
                FK2Val IsH   = (F.Param(TEXT("HoveredIdx"))  == i);
                FK2Val IsS   = (F.Param(TEXT("SelectedIdx")) == i);
                FK2Val MBit  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), { F.Var(TEXT("DiscardMarkedMask")), F.Int(1 << i) });
                FK2Val IsM   = (MBit != 0);

                FK2Val CBase = K2Ops::SelectColor(F, EnAll, K2Ops::MakeLinearColor(F, 1.0f, 1.0f, 1.0f),   K2Ops::MakeLinearColor(F, 0.42f, 0.42f, 0.48f));
                FK2Val CHov  = K2Ops::SelectColor(F, IsH,   K2Ops::MakeLinearColor(F, 1.18f, 1.15f, 1.06f), CBase);
                FK2Val CSel  = K2Ops::SelectColor(F, IsS,   K2Ops::MakeLinearColor(F, 1.30f, 1.14f, 0.72f), CHov);
                FK2Val CFin  = K2Ops::SelectColor(F, IsM,   K2Ops::MakeLinearColor(F, 1.30f, 0.42f, 0.48f), CSel);
                K2Ops::SetMIDVector(F, F.Var(FPMN), TEXT("TintColor"), CFin);
            });
        }
        F.End();
    }

    auto ComputeFanPolarTrig = [](FK2Builder& B, const FK2Val& CardIdxF, FK2Val& OutTheta, FK2Val& OutSinT, FK2Val& OutCosT) {
        FK2Val SprClp     = K2Ops::ClampFloat(B, (B.Var(TEXT("CardFanRevealAlpha")) - 0.40f) / 0.60f, B.Float(0.0f), B.Float(1.0f));
        FK2Val SpreadEase = SprClp * (B.Float(2.0f) - SprClp);
        FK2Val HalfCnt    = K2Ops::IntToFloat(B, B.Var(TEXT("FanHandCount")) - 1) * 0.5f;
        FK2Val StepDeg    = K2Ops::SelectFloat(B, B.Var(TEXT("FanHandCount")) > 5, B.Float(8.5f), B.Float(13.0f));
        OutTheta = ((CardIdxF - HalfCnt) * StepDeg) * SpreadEase;
        OutSinT  = B.Call(UKismetMathLibrary::StaticClass(), TEXT("DegSin"), { OutTheta });
        OutCosT  = B.Call(UKismetMathLibrary::StaticClass(), TEXT("DegCos"), { OutTheta });
    };

    // 7b. GetCardRestWorldLocation(CardIdx) -> un-popped stable slot center in world space (prevents hover pop-up oscillation!)
    {
        const FEdGraphPinType VecT = FK2Emitter::PinStruct(TBaseStructure<FVector>::Get());
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetCardRestWorldLocation"), Diag, {
            FK2ParamSpec::In(TEXT("CardIdx"), IntT),
            FK2ParamSpec::Out(TEXT("RestWorldLoc"), VecT),
        });
        FK2Val Theta, SinT, CosT;
        ComputeFanPolarTrig(F, K2Ops::IntToFloat(F, F.Param(TEXT("CardIdx"))), Theta, SinT, CosT);
        FK2Val RestLocal = K2Ops::MakeVector(F,
            F.Float(14.194f) * SinT,
            F.Float(14.194f) * (F.Float(1.0f) - CosT),
            K2Ops::IntToFloat(F, F.Param(TEXT("CardIdx"))) * 0.08f);
        FK2Val RootXf = F.CallOn(F.Var(TEXT("FPCardFanRoot")), USceneComponent::StaticClass(), TEXT("K2_GetComponentToWorld"));
        F.Set(TEXT("RestWorldLoc"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("TransformLocation"), {
            FK2Arg::Named(TEXT("T"),        RootXf),
            FK2Arg::Named(TEXT("Location"), RestLocal),
        }));
        F.End();
    }

    EmitShotGlassV12Functions(BP, ScannerWBP, Diag);

    // 8. EventGraph: ReceiveBeginPlay & ReceiveTick (in-hand polar \/ card fan animation + Scout glass flight)
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt = E.Param(TEXT("DeltaSeconds"));
        E.SelfCall(TEXT("TickScoutGlassFlight"), { FK2Arg::Named(TEXT("DeltaSeconds"), Dt) });

        FK2Val ShowFan = E.BoolAnd(
            E.BoolAnd(E.BoolAnd(E.Var(TEXT("AttachedCharacter")).IsValidObj(), E.Var(TEXT("FanHasSeated"))),
                      E.BoolAnd(E.Var(TEXT("FanBattlePhase")) == 3, E.Var(TEXT("FanHandCount")) > 0)),
            !E.Var(TEXT("bCardFanForceHidden")));

        E.Set(TEXT("CardFanRevealAlpha"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(TEXT("CardFanRevealAlpha"))),
            FK2Arg::Named(TEXT("Target"),      K2Ops::SelectFloat(E, ShowFan, E.Float(1.0f), E.Float(0.0f))),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), K2Ops::SelectFloat(E, ShowFan, E.Float(14.0f), E.Float(24.0f))),
        }));
        E.Set(TEXT("CardLaunchTimer"), K2Ops::FMax(E, E.Var(TEXT("CardLaunchTimer")) - Dt, E.Float(0.0f)));

        FK2Val AnyRevVis = E.Var(TEXT("CardFanRevealAlpha")) > 0.04f;
        K2Ops::SetComponentVisibility(E, E.Var(TEXT("FPCardFanRoot")), AnyRevVis, false);
        K2Ops::SetComponentVisibility(E, E.Var(TEXT("TPCardFanRoot")), AnyRevVis, false);

        // Two-stage staging: LiftAlpha (0..0.45) + SpreadAlpha (0.40..1.00)
        FK2Val LiftClp    = K2Ops::ClampFloat(E, E.Var(TEXT("CardFanRevealAlpha")) / 0.45f, E.Float(0.0f), E.Float(1.0f));
        FK2Val InvLift    = E.Float(1.0f) - (LiftClp * (E.Float(2.0f) - LiftClp));
        FK2Val YHide      = InvLift * 14.0f;
        FK2Val ZHide      = InvLift * -2.0f;
        FK2Val HideScl    = E.Float(1.0f) - (InvLift * 0.25f);
        FK2Val LaunchAct  = E.Var(TEXT("CardLaunchTimer")) > 0.0f;

        for (int32 i = 0; i < 10; ++i) {
            const FName FPN(*FString::Printf(TEXT("FPCard%d"),      i));
            const FName TPN(*FString::Printf(TEXT("TPCard%d"),      i));
            const FName PopN(*FString::Printf(TEXT("CardPopAlpha%d"), i));

            FK2Val CVis       = E.BoolAnd(E.Int(i) < E.Var(TEXT("FanHandCount")), AnyRevVis);
            FK2Val IsSel      = (E.Var(TEXT("LocalSelectedCardIdx")) == i);
            FK2Val IsHov      = (E.Var(TEXT("LocalHoveredCardIdx"))  == i);
            FK2Val IsLaunched = E.BoolAnd(LaunchAct, E.Var(TEXT("CardLaunchIdx")) == i);
            FK2Val IsMarked   = (E.Call(UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), { E.Var(TEXT("DiscardMarkedMask")), E.Int(1 << i) }) != 0);

            FK2Val PopH   = K2Ops::SelectFloat(E, IsHov,                 E.Float(0.60f), E.Float(0.0f));
            FK2Val PopSM  = K2Ops::SelectFloat(E, E.BoolOr(IsSel, IsMarked), E.Float(1.0f), PopH);
            FK2Val PopTgt = K2Ops::SelectFloat(E, IsLaunched,            E.Float(2.40f), PopSM);
            E.Set(PopN, E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
                FK2Arg::Named(TEXT("Current"),     E.Var(PopN)),
                FK2Arg::Named(TEXT("Target"),      PopTgt),
                FK2Arg::Named(TEXT("DeltaTime"),   Dt),
                FK2Arg::Named(TEXT("InterpSpeed"), E.Float(16.0f)),
            }));

            FK2Val PopClp  = K2Ops::ClampFloat(E, E.Var(PopN), E.Float(0.0f), E.Float(1.0f));
            FK2Val Theta, SinT, CosT;
            ComputeFanPolarTrig(E, E.Float(static_cast<float>(i)), Theta, SinT, CosT);
            FK2Val Slide   = E.Var(PopN) * 3.0f;
            FK2Val MkLoc   = K2Ops::MakeVector(E,
                (E.Float(14.194f) + Slide) * SinT,
                ((E.Float(14.194f) * (E.Float(1.0f) - CosT)) - (Slide * CosT)) + YHide,
                (E.Float(static_cast<float>(i) * 0.08f) + (PopClp * 0.45f)) + ZHide);
            FK2Val MkRot   = K2Ops::MakeRotator(E, E.Float(0.0f), Theta * (E.Float(1.0f) - (PopClp * 0.50f)), E.Float(0.0f));
            FK2Val SclMult = (E.Float(1.0f) + (PopClp * 0.16f)) * HideScl;
            FK2Val MkScl   = K2Ops::MakeVector(E, SclMult * 0.0692f, SclMult * 0.1230f, E.Float(1.0f));

            for (FName CompV : { FPN, TPN }) {
                FK2Val C = E.Var(CompV);
                E.CallOn(C, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), MkLoc),
                    FK2Arg::Named(TEXT("NewRotation"), MkRot),
                });
                K2Ops::SetComponentRelScale(E, C, MkScl);
                K2Ops::SetComponentVisibility(E, C, CVis);
            }
        }
        E.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.bDisableReplicateMovement = true;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = true;
    Opts.bStartWithTickEnabled = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
