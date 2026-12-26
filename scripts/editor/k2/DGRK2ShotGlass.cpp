#include "DGRK2SeatAndHands.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationAsset.h"
#include "AssetRegistryModule.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FirstPersonSkeletalMeshComponent.h"
#include "FirstPersonStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

namespace {

FK2Val SGVec(FK2Builder& B, float X, float Y, float Z) {
    return B.MakeStruct(TBaseStructure<FVector>::Get(), {
        { TEXT("X"), B.Float(X) }, { TEXT("Y"), B.Float(Y) }, { TEXT("Z"), B.Float(Z) },
    });
}

FK2Val SGRot(FK2Builder& B, float Pitch, float Yaw, float Roll) {
    return B.MakeStruct(TBaseStructure<FRotator>::Get(), {
        { TEXT("Pitch"), B.Float(Pitch) }, { TEXT("Yaw"), B.Float(Yaw) }, { TEXT("Roll"), B.Float(Roll) },
    });
}

FK2Val SGCol(FK2Builder& B, float R, float G, float Bl, float A = 1.0f) {
    return B.MakeStruct(TBaseStructure<FLinearColor>::Get(), {
        { TEXT("R"), B.Float(R) }, { TEXT("G"), B.Float(G) }, { TEXT("B"), B.Float(Bl) }, { TEXT("A"), B.Float(A) },
    });
}

UMaterialInterface* BuildCardMeshMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_CardMesh");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_CardMesh"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("M_DGR_CardMesh"))) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_CardMesh"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_CardMesh"); return nullptr; }
    Mat->BlendMode = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;
    Mat->bDisableDepthTest = false;
    Mat->OpacityMaskClipValue = 0.35f;

    auto* CardTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    CardTex->ParameterName = FName(TEXT("CardTex"));
    CardTex->SamplerType = SAMPLERTYPE_Color;
    if (UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"))) {
        CardTex->Texture = DefTex;
    }
    Mat->Expressions.Add(CardTex);

    auto* TintParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
    TintParam->ParameterName = FName(TEXT("TintColor"));
    TintParam->DefaultValue = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);
    Mat->Expressions.Add(TintParam);

    auto* MulCol = NewObject<UMaterialExpressionMultiply>(Mat);
    MulCol->A.Connect(0, CardTex);
    MulCol->B.Connect(0, TintParam);
    Mat->Expressions.Add(MulCol);

    Mat->EmissiveColor.Connect(0, MulCol);
    Mat->OpacityMask.Connect(4, CardTex);

    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_CardMesh");
        return nullptr;
    }
    return Mat;
}

} // namespace

UBlueprint* BuildShotGlassItemBlueprint(UBlueprint* LocBP, FString& OutErr) {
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

    USCS_Node* FPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("FPCardFanRoot"), RootNode);
    USCS_Node* TPRootNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("TPCardFanRoot"), RootNode);
    for (int32 i = 0; i < 10; ++i) {
        USCS_Node* FPNode = DGRBP::AddSCSComponent(BP, UFirstPersonStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("FPCard%d"), i), FPRootNode);
        if (UFirstPersonStaticMeshComponent* FP = Cast<UFirstPersonStaticMeshComponent>(FPNode->ComponentTemplate)) {
            if (FBoolProperty* PFP = FindFProperty<FBoolProperty>(UFirstPersonStaticMeshComponent::StaticClass(), TEXT("EnabledFPFOV"))) {
                PFP->SetPropertyValue_InContainer(FP, true);
            }
            FP->SetStaticMesh(PlaneSM);
            FP->SetMaterial(0, CardMat);
            FP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            FP->SetGenerateOverlapEvents(false);
            FP->SetSimulatePhysics(false);
            FP->SetCastShadow(false);
            FP->bCastDynamicShadow = false;
            FP->SetOnlyOwnerSee(true);
            FP->SetOwnerNoSee(false);
            FP->SetRelativeScale3D(FVector(0.0692f, 0.1230f, 1.0f));
            FP->SetVisibility(false, true);
        }
        USCS_Node* TPNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("TPCard%d"), i), TPRootNode);
        if (UStaticMeshComponent* TP = Cast<UStaticMeshComponent>(TPNode->ComponentTemplate)) {
            TP->SetStaticMesh(PlaneSM);
            TP->SetMaterial(0, CardMat);
            TP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            TP->SetGenerateOverlapEvents(false);
            TP->SetSimulatePhysics(false);
            TP->SetCastShadow(false);
            TP->bCastDynamicShadow = false;
            TP->SetOnlyOwnerSee(false);
            TP->SetOwnerNoSee(true);
            TP->SetRelativeScale3D(FVector(0.0692f, 0.1230f, 1.0f));
            TP->SetVisibility(false, true);
        }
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
        AddV(*FString::Printf(TEXT("FPCardMID%d"), i),    MidT);
        AddV(*FString::Printf(TEXT("TPCardMID%d"), i),    MidT);
    }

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
        auto SetVis = [&](FName CompV, const FK2Val& bVis, bool bProp = true) {
            F.CallOn(F.Var(CompV), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                FK2Arg::Named(TEXT("bNewVisibility"),       bVis),
                FK2Arg::Named(TEXT("bPropagateToChildren"), F.Bool(bProp)),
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
            AttachComp(TEXT("FPPropMesh"),    FPMesh, SockR);
            AttachComp(TEXT("TPPropMesh"),    TPMesh, SockR);
            AttachComp(TEXT("FPCardFanRoot"), FPMesh, BoneL);
            AttachComp(TEXT("TPCardFanRoot"), TPMesh, BoneL);

            for (const TCHAR* ShotV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL") }) {
                F.CallOn(F.Var(ShotV), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), SGVec(F, 0.0f, 0.0f, -6.2f)),
                    FK2Arg::Named(TEXT("NewRotation"), SGRot(F, 0.0f, 0.0f, 180.0f)),
                    FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                });
                F.CallOn(F.Var(ShotV), USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
                    FK2Arg::Named(TEXT("NewScale3D"), SGVec(F, 0.95f, 0.95f, 0.95f)),
                });
            }
            for (const TCHAR* FanV : { TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
                F.CallOn(F.Var(FanV), USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), SGVec(F, 16.4976f, 5.3237f, -0.9073f)),
                    FK2Arg::Named(TEXT("NewRotation"), SGRot(F, -63.6276f, 96.9556f, 18.8357f)),
                    FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                });
            }

            SetVis(TEXT("FPShotMesh"),  F.Var(TEXT("bShotGlassVisible")));
            SetVis(TEXT("TPShotMesh"),  F.Var(TEXT("bShotGlassVisible")));
            SetVis(TEXT("FPShotMeshL"), F.Var(TEXT("bLeftShotVisible")));
            SetVis(TEXT("TPShotMeshL"), F.Var(TEXT("bLeftShotVisible")));
        }, [&] {
            FK2Val Root = F.Var(TEXT("Root"));
            FK2Val None = F.Name(NAME_None);
            for (const TCHAR* CompV : { TEXT("FPShotMesh"), TEXT("TPShotMesh"), TEXT("FPShotMeshL"), TEXT("TPShotMeshL"),
                                        TEXT("FPPropMesh"), TEXT("TPPropMesh"), TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
                AttachComp(CompV, Root, None);
                SetVis(CompV, F.Bool(false));
            }
            F.Set(TEXT("CardFanRevealAlpha"), F.Float(0.0f));
        });
        F.End();
    }

    // 2. RepNotifies -> SyncAttachmentAndVisibility
    for (const TCHAR* VarNm : { TEXT("AttachedCharacter"), TEXT("bShotGlassVisible"), TEXT("bLeftShotVisible") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, VarNm, Diag);
        R.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        R.End();
    }

    // 3. AttachToCharacter(TargetChar, bVisible)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AttachToCharacter"), Diag, {
            FK2ParamSpec::In(TEXT("TargetChar"), CharT),
            FK2ParamSpec::In(TEXT("bVisible"),   BoolT),
        });
        F.Call(AActor::StaticClass(), TEXT("SetOwner"), { FK2Arg::Named(TEXT("NewOwner"), F.Param(TEXT("TargetChar"))) });
        F.Set(TEXT("AttachedCharacter"), F.Param(TEXT("TargetChar")));
        F.Set(TEXT("bShotGlassVisible"), F.Param(TEXT("bVisible")));
        F.Set(TEXT("bLeftShotVisible"),  F.Bool(false));
        F.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        F.End();
    }

    // 4. ResetLiquidFull()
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

    // 5. PlayDrinkLiquidAnim(PlayRate)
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

    // 6. SetShotHandsVisible(bRightVisible, bLeftVisible) & SetShotVisible(bVisible)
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

    // 7. ShowTrickProp(PropId)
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
        FK2Val FalseV = F.Bool(false);
        F.DeclareLocal(TEXT("L_Matched"), BoolT, &FalseV);
        for (const FPropSpec& P : Props) {
            F.If(F.Param(TEXT("PropId")) == F.Name(P.Key), [&] {
                F.Set(TEXT("L_Matched"), F.Bool(true));
                FK2Val SM = F.LoadAsset(F.Str(P.MeshPath), UStaticMesh::StaticClass());
                F.If(SM.IsValidObj(), [&] {
                    for (const TCHAR* CompV : { TEXT("FPPropMesh"), TEXT("TPPropMesh") }) {
                        FK2Val C = F.Var(CompV);
                        F.CallOn(C, UStaticMeshComponent::StaticClass(), TEXT("SetStaticMesh"), { FK2Arg::Named(TEXT("NewMesh"), SM) });
                        F.CallOn(C, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                            FK2Arg::Named(TEXT("NewLocation"), SGVec(F, 0.0f, 0.0f, 0.0f)),
                            FK2Arg::Named(TEXT("NewRotation"), SGRot(F, 0.0f, 0.0f, 0.0f)),
                            FK2Arg::Named(TEXT("bSweep"),      F.Bool(false)),
                            FK2Arg::Named(TEXT("bTeleport"),   F.Bool(true)),
                        });
                        F.CallOn(C, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
                            FK2Arg::Named(TEXT("NewScale3D"), SGVec(F, P.Scl, P.Scl, P.Scl)),
                        });
                        F.CallOn(C, USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                            FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(true)),
                        });
                    }
                });
            });
        }
        F.If(!F.Var(TEXT("L_Matched")), [&] {
            for (const TCHAR* CompV : { TEXT("FPPropMesh"), TEXT("TPPropMesh") }) {
                F.CallOn(F.Var(CompV), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                    FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)),
                });
            }
        });
        F.End();
    }

    // 8. Card fan setters: SetCardDiscardMask, TriggerCardLaunch, SetCardFanForceHidden
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCardDiscardMask"), Diag, { FK2ParamSpec::In(TEXT("Mask"), IntT) });
        F.Set(TEXT("DiscardMarkedMask"), F.Param(TEXT("Mask")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerCardLaunch"), Diag, { FK2ParamSpec::In(TEXT("CardIdx"), IntT) });
        F.Set(TEXT("CardLaunchIdx"),   F.Param(TEXT("CardIdx")));
        F.Set(TEXT("CardLaunchTimer"), F.Float(0.28f));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCardFanForceHidden"), Diag, { FK2ParamSpec::In(TEXT("bHidden"), BoolT) });
        F.Set(TEXT("bCardFanForceHidden"), F.Param(TEXT("bHidden")));
        F.End();
    }

    // 9. RefreshHandCards(Cards, Ranks, BattlePhase, bHasSeated)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshHandCards"), Diag, {
            FK2ParamSpec::In(TEXT("Cards"),       IntArrT),
            FK2ParamSpec::In(TEXT("Ranks"),       IntArrT),
            FK2ParamSpec::In(TEXT("BattlePhase"), IntT),
            FK2ParamSpec::In(TEXT("bHasSeated"),  BoolT),
        });
        FK2Val MinCR = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(F.Param(TEXT("Cards"))), F.ArrLen(F.Param(TEXT("Ranks"))) });
        FK2Val Clp10 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { MinCR, F.Int(10) });
        F.Set(TEXT("FanHandCount"),   Clp10);
        F.Set(TEXT("FanBattlePhase"), F.Param(TEXT("BattlePhase")));
        F.Set(TEXT("FanHasSeated"),   F.Param(TEXT("bHasSeated")));

        for (int32 i = 0; i < 10; ++i) {
            const FName FPN(*FString::Printf(TEXT("FPCard%d"), i));
            const FName TPN(*FString::Printf(TEXT("TPCard%d"), i));
            const FName FPMN(*FString::Printf(TEXT("FPCardMID%d"), i));
            const FName TPMN(*FString::Printf(TEXT("TPCardMID%d"), i));

            F.IfElse(F.Int(i) < F.Var(TEXT("FanHandCount")), [&] {
                FK2Val IconPath;
                F.Call(LocCls, TEXT("GetSkillCardDisplayInfo"), {
                    FK2Arg::Named(TEXT("SkillID"),         F.ArrGet(F.Param(TEXT("Cards")), F.Int(i))),
                    FK2Arg::Named(TEXT("Rank"),            F.ArrGet(F.Param(TEXT("Ranks")), F.Int(i))),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(IconPath, TEXT("IconPath")),
                });
                FK2Val Tex = F.LoadAsset(IconPath, UTexture2D::StaticClass());
                F.If(Tex.IsValidObj(), [&] {
                    auto ApplyTex = [&](FName CompV, FName MidV) {
                        F.If(!F.Var(MidV).IsValidObj(), [&] {
                            FK2Val NewMid = F.CallOn(F.Var(CompV), UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                                FK2Arg::Named(TEXT("ElementIndex"), F.Int(0)),
                            });
                            F.Set(MidV, NewMid);
                        });
                        F.If(F.Var(MidV).IsValidObj(), [&] {
                            F.CallOn(F.Var(MidV), UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), {
                                FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("CardTex"))),
                                FK2Arg::Named(TEXT("Value"),         Tex),
                            });
                        });
                    };
                    ApplyTex(FPN, FPMN);
                    ApplyTex(TPN, TPMN);
                });
            }, [&] {
                F.CallOn(F.Var(FPN), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)) });
                F.CallOn(F.Var(TPN), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)) });
            });
        }
        F.End();
    }

    // 10. UpdateCardFanHighlights(CanUse, Sealed, bCanAffordCost, HoveredIdx, SelectedIdx)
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
                FK2Val OkCU = F.Select(F.Int(i) < LenCU, BoolT, [&] { return F.ArrGet(F.Param(TEXT("CanUse")), F.Int(i)); }, [&] { return F.Bool(false); });
                FK2Val IsSd = F.Select(F.Int(i) < LenSd, BoolT, [&] { return F.ArrGet(F.Param(TEXT("Sealed")), F.Int(i)); }, [&] { return F.Bool(false); });
                FK2Val EnAll = F.BoolAnd(F.BoolAnd(OkCU, !IsSd), F.Param(TEXT("bCanAffordCost")));
                FK2Val IsH   = (F.Param(TEXT("HoveredIdx"))  == F.Int(i));
                FK2Val IsS   = (F.Param(TEXT("SelectedIdx")) == F.Int(i));
                FK2Val MBit  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), { F.Var(TEXT("DiscardMarkedMask")), F.Int(1 << i) });
                FK2Val IsM   = (MBit != F.Int(0));

                auto SelC = [&](const FK2Val& Cond, const FK2Val& ColA, const FK2Val& ColB) {
                    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), {
                        FK2Arg::Named(TEXT("A"), ColA), FK2Arg::Named(TEXT("B"), ColB), FK2Arg::Named(TEXT("bPickA"), Cond),
                    });
                };
                FK2Val CBase = SelC(EnAll, SGCol(F, 1.0f, 1.0f, 1.0f),   SGCol(F, 0.42f, 0.42f, 0.48f));
                FK2Val CHov  = SelC(IsH,   SGCol(F, 1.18f, 1.15f, 1.06f), CBase);
                FK2Val CSel  = SelC(IsS,   SGCol(F, 1.30f, 1.14f, 0.72f), CHov);
                FK2Val CFin  = SelC(IsM,   SGCol(F, 1.30f, 0.42f, 0.48f), CSel);

                F.CallOn(F.Var(FPMN), UMaterialInstanceDynamic::StaticClass(), TEXT("SetVectorParameterValue"), {
                    FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("TintColor"))),
                    FK2Arg::Named(TEXT("Value"),         CFin),
                });
            });
        }
        F.End();
    }

    // 11. EventGraph: ReceiveBeginPlay & ReceiveTick (in-hand polar \/ card fan animation)
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        E.SelfCall(TEXT("SyncAttachmentAndVisibility"));
        E.End();
    }
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        FK2Val Dt = E.Param(TEXT("DeltaSeconds"));

        FK2Val ShowFan = E.BoolAnd(
            E.BoolAnd(E.BoolAnd(E.Var(TEXT("AttachedCharacter")).IsValidObj(), E.Var(TEXT("FanHasSeated"))),
                      E.BoolAnd(E.Var(TEXT("FanBattlePhase")) == E.Int(3), E.Var(TEXT("FanHandCount")) > E.Int(0))),
            !E.Var(TEXT("bCardFanForceHidden")));

        FK2Val FanTgt = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), E.Float(1.0f)), FK2Arg::Named(TEXT("B"), E.Float(0.0f)), FK2Arg::Named(TEXT("bPickA"), ShowFan),
        });
        FK2Val FanSpd = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), E.Float(14.0f)), FK2Arg::Named(TEXT("B"), E.Float(24.0f)), FK2Arg::Named(TEXT("bPickA"), ShowFan),
        });
        FK2Val NewAlpha = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
            FK2Arg::Named(TEXT("Current"),     E.Var(TEXT("CardFanRevealAlpha"))),
            FK2Arg::Named(TEXT("Target"),      FanTgt),
            FK2Arg::Named(TEXT("DeltaTime"),   Dt),
            FK2Arg::Named(TEXT("InterpSpeed"), FanSpd),
        });
        E.Set(TEXT("CardFanRevealAlpha"), NewAlpha);

        FK2Val NewLT = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), {
            E.Var(TEXT("CardLaunchTimer")) - Dt, E.Float(0.0f),
        });
        E.Set(TEXT("CardLaunchTimer"), NewLT);

        FK2Val AnyRevVis = (E.Var(TEXT("CardFanRevealAlpha")) > E.Float(0.04f));
        for (const TCHAR* RootV : { TEXT("FPCardFanRoot"), TEXT("TPCardFanRoot") }) {
            E.CallOn(E.Var(RootV), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                FK2Arg::Named(TEXT("bNewVisibility"),       AnyRevVis),
                FK2Arg::Named(TEXT("bPropagateToChildren"), E.Bool(false)),
            });
        }

        // Two-stage staging: LiftAlpha (0..0.45) + SpreadAlpha (0.40..1.00)
        FK2Val LiftClp = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), {
            E.Var(TEXT("CardFanRevealAlpha")) / E.Float(0.45f), E.Float(0.0f), E.Float(1.0f),
        });
        FK2Val LiftEase = LiftClp * (E.Float(2.0f) - LiftClp);
        FK2Val InvLift  = E.Float(1.0f) - LiftEase;

        FK2Val SprClp = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), {
            (E.Var(TEXT("CardFanRevealAlpha")) - E.Float(0.40f)) / E.Float(0.60f), E.Float(0.0f), E.Float(1.0f),
        });
        FK2Val SpreadEase = SprClp * (E.Float(2.0f) - SprClp);
        FK2Val YHide   = InvLift * E.Float(14.0f);
        FK2Val ZHide   = InvLift * E.Float(-2.0f);
        FK2Val HideScl = E.Float(1.0f) - (InvLift * E.Float(0.25f));
        FK2Val LaunchAct = (E.Var(TEXT("CardLaunchTimer")) > E.Float(0.0f));

        FK2Val HalfCnt = E.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { E.Var(TEXT("FanHandCount")) - E.Int(1) }) * E.Float(0.5f);
        FK2Val StepDeg = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
            FK2Arg::Named(TEXT("A"), E.Float(8.5f)), FK2Arg::Named(TEXT("B"), E.Float(13.0f)),
            FK2Arg::Named(TEXT("bPickA"), E.Var(TEXT("FanHandCount")) > E.Int(5)),
        });

        for (int32 i = 0; i < 10; ++i) {
            const FName FPN(*FString::Printf(TEXT("FPCard%d"), i));
            const FName TPN(*FString::Printf(TEXT("TPCard%d"), i));
            const FName PopN(*FString::Printf(TEXT("CardPopAlpha%d"), i));

            FK2Val CVis       = E.BoolAnd(E.Int(i) < E.Var(TEXT("FanHandCount")), AnyRevVis);
            FK2Val IsSel      = (E.Var(TEXT("LocalSelectedCardIdx")) == E.Int(i));
            FK2Val IsHov      = (E.Var(TEXT("LocalHoveredCardIdx"))  == E.Int(i));
            FK2Val IsLaunched = E.BoolAnd(LaunchAct, E.Var(TEXT("CardLaunchIdx")) == E.Int(i));
            FK2Val IsMarked   = (E.Call(UKismetMathLibrary::StaticClass(), TEXT("And_IntInt"), { E.Var(TEXT("DiscardMarkedMask")), E.Int(1 << i) }) != E.Int(0));

            FK2Val PopH = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), E.Float(0.60f)), FK2Arg::Named(TEXT("B"), E.Float(0.0f)), FK2Arg::Named(TEXT("bPickA"), IsHov),
            });
            FK2Val PopSM = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), E.Float(1.0f)), FK2Arg::Named(TEXT("B"), PopH), FK2Arg::Named(TEXT("bPickA"), E.BoolOr(IsSel, IsMarked)),
            });
            FK2Val PopTgt = E.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
                FK2Arg::Named(TEXT("A"), E.Float(2.40f)), FK2Arg::Named(TEXT("B"), PopSM), FK2Arg::Named(TEXT("bPickA"), IsLaunched),
            });
            FK2Val PopNow = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpTo"), {
                FK2Arg::Named(TEXT("Current"),     E.Var(PopN)),
                FK2Arg::Named(TEXT("Target"),      PopTgt),
                FK2Arg::Named(TEXT("DeltaTime"),   Dt),
                FK2Arg::Named(TEXT("InterpSpeed"), E.Float(16.0f)),
            });
            E.Set(PopN, PopNow);

            FK2Val PopClp = E.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { E.Var(PopN), E.Float(0.0f), E.Float(1.0f) });
            FK2Val Theta  = ((E.Float(static_cast<float>(i)) - HalfCnt) * StepDeg) * SpreadEase;
            FK2Val SinT   = E.Call(UKismetMathLibrary::StaticClass(), TEXT("DegSin"), { Theta });
            FK2Val CosT   = E.Call(UKismetMathLibrary::StaticClass(), TEXT("DegCos"), { Theta });
            FK2Val Slide  = E.Var(PopN) * E.Float(3.0f);

            FK2Val CXLoc = (E.Float(14.194f) + Slide) * SinT;
            FK2Val CYLoc = ((E.Float(14.194f) * (E.Float(1.0f) - CosT)) - (Slide * CosT)) + YHide;
            FK2Val CZLoc = (E.Float(static_cast<float>(i) * 0.08f) + (PopClp * E.Float(0.45f))) + ZHide;
            FK2Val MkLoc = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { CXLoc, CYLoc, CZLoc });

            FK2Val YawDeg = Theta * (E.Float(1.0f) - (PopClp * E.Float(0.50f)));
            FK2Val MkRot  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), { FK2Arg::Named(TEXT("Yaw"), YawDeg) });

            FK2Val SclMult = (E.Float(1.0f) + (PopClp * E.Float(0.16f))) * HideScl;
            FK2Val MkScl   = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), {
                SclMult * E.Float(0.0692f), SclMult * E.Float(0.1230f), E.Float(1.0f),
            });

            for (FName CompV : { FPN, TPN }) {
                FK2Val C = E.Var(CompV);
                E.CallOn(C, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocationAndRotation"), {
                    FK2Arg::Named(TEXT("NewLocation"), MkLoc),
                    FK2Arg::Named(TEXT("NewRotation"), MkRot),
                });
                E.CallOn(C, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
                    FK2Arg::Named(TEXT("NewScale3D"), MkScl),
                });
                E.CallOn(C, USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                    FK2Arg::Named(TEXT("bNewVisibility"), CVis),
                });
            }
        }
        E.End();
    }

    if (Diag.HasErrors() || !DGRBP::CompileAndSaveBlueprint(BP, OutErr)) {
        if (OutErr.IsEmpty()) OutErr = Diag.FormatSummary();
        return nullptr;
    }

    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->SetReplicatingMovement(false);
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }

    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
