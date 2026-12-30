#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "K2CommonOps.h"
#include "DGRBlueprintBuilder.h"
#include "infra/DGRAssetInfra.h"
#include "infra/DGRMaterialBuilder.h"

#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDistance.h"
#include "Materials/MaterialExpressionSmoothStep.h"
#include "Materials/MaterialInterface.h"
#include "SpaceRigBar.h"
#include "UsableComponent.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {
namespace {

UMaterialInterface* BuildShotRingMaterial(FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_ShotRing"), OutErr, true)) return nullptr;
    MB.SetUnlit(BLEND_Additive, true);

    auto* UV = MB.AddExpr<UMaterialExpressionTextureCoordinate>();
    auto* Center = MB.AddExpr<UMaterialExpressionConstant2Vector>();
    Center->R = 0.5f;
    Center->G = 0.5f;
    auto* Dist = MB.AddExpr<UMaterialExpressionDistance>();
    Dist->A.Expression = UV;
    Dist->B.Expression = Center;
    auto* AbsD = MB.AddExpr<UMaterialExpressionAbs>();
    AbsD->Input.Expression = MB.Sub(Dist, MB.Const(0.39f));

    auto* RingMask = MB.AddExpr<UMaterialExpressionSmoothStep>();
    RingMask->Min.Expression   = MB.Const(0.085f);
    RingMask->Max.Expression   = MB.Const(0.025f);
    RingMask->Value.Expression = AbsD;

    auto* GlowCol = MB.AddExpr<UMaterialExpressionConstant3Vector>();
    GlowCol->Constant = FLinearColor(0.22f, 0.92f, 1.0f, 1.0f);
    auto* Emissive = MB.Mul(MB.Mul(GlowCol, MB.Const(6.0f)), RingMask);

    MB.Mat->EmissiveColor.Expression = Emissive;
    MB.Mat->Opacity.Expression       = RingMask;
    return MB.FinalizeAndSave(OutErr);
}

UMaterialInterface* BuildShotGlassEmptyMaterial(FString& OutErr) {
    Infra::FMaterialGraphBuilder MB;
    if (!MB.Begin(TEXT("/Game/DGR_Mod/Art/Materials"), TEXT("M_DGR_ShotGlass_Empty"), OutErr, true)) return nullptr;
    MB.SetUnlit(BLEND_Masked, false, 0.5f);
    MB.Mat->OpacityMask.Expression = MB.Const(0.0f);
    return MB.FinalizeAndSave(OutErr);
}

} // namespace

UBlueprint* BuildBarCounter(
    UBlueprint* BeerTapsBP, UBlueprint* DrinksBoxStub, UBlueprint* BartenderStub,
    UWidgetBlueprint* ScreenLeftWBP, UWidgetBlueprint* ScreenRightWBP,
    UWidgetBlueprint* GlassBadgeWBP, UBlueprint* LocBP, FString& OutErr) {
    (void)BartenderStub;
    if (!BeerTapsBP || !DrinksBoxStub || !ScreenLeftWBP || !ScreenRightWBP || !GlassBadgeWBP || !LocBP) {
        OutErr = TEXT("Null Blueprint passed to BuildBarCounter");
        return nullptr;
    }

    UStaticMesh* BaseSM        = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Base.SM_DGR_BarCounter_Base"), OutErr);
    UStaticMesh* LidSM         = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Lid.SM_DGR_BarCounter_Lid"), OutErr);
    UStaticMesh* TraySM        = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Tray.SM_DGR_Tray"), OutErr);
    UStaticMesh* ShotSM        = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ShotGlass.SM_DGR_ShotGlass"), OutErr);
    UStaticMesh* ScreenSM      = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_ScreenFrame.SM_DGR_ScreenFrame"), OutErr);
    UStaticMesh* PlaneSM       = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    UStaticMesh* CylinderSM    = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), OutErr);
    UStaticMesh* EyeBallSM     = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_Ball.SM_DGR_Eye_Ball"), OutErr);
    UStaticMesh* EyeLidUpperSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_LidUpper.SM_DGR_Eye_LidUpper"), OutErr);
    UStaticMesh* EyeLidLowerSM = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Eye_LidLower.SM_DGR_Eye_LidLower"), OutErr);
    UStaticMesh* CandelabraSM  = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_Candelabra.SM_DGR_Candelabra"), OutErr);
    UStaticMesh* StoolSM       = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_RestraintStool.SM_DGR_RestraintStool"), OutErr);
    USkeletalMesh* ChainsSK       = DGRBP::RequireAsset<USkeletalMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SK_DGR_FlowerChains.SK_DGR_FlowerChains"), OutErr);
    UAnimSequence* ChainsAnim     = DGRBP::RequireAsset<UAnimSequence>(TEXT("/Game/DGR_Mod/Animations/Props/A_DGR_FlowerChains_Bind.A_DGR_FlowerChains_Bind"), OutErr);
    UAnimSequence* ChainsBreakAn  = DGRBP::RequireAsset<UAnimSequence>(TEXT("/Game/DGR_Mod/Animations/Props/A_DGR_FlowerChains_Break.A_DGR_FlowerChains_Break"), OutErr);
    UStaticMesh* PowerLightSM     = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_PowerLightning.SM_DGR_PowerLightning"), OutErr);
    UMaterialInterface* ShotLiquidMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ShotGlass_Liquid.M_DGR_ShotGlass_Liquid"), OutErr);
    UMaterialInterface* CardMeshMat   = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_CardMesh.M_DGR_CardMesh"), OutErr);
    UMaterialInterface* StreamMat     = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_PukeyKiss_Stream.M_DGR_PukeyKiss_Stream"), OutErr);

    if (!BaseSM || !LidSM || !TraySM || !ShotSM || !ScreenSM || !PlaneSM || !CylinderSM || !ShotLiquidMat || !CardMeshMat ||
        !EyeBallSM || !EyeLidUpperSM || !EyeLidLowerSM || !CandelabraSM || !StoolSM || !ChainsSK || !ChainsAnim ||
        !ChainsBreakAn || !PowerLightSM || !StreamMat) {
        OutErr = TEXT("Missing required BarCounter StaticMesh/SkeletalMesh/Anim assets");
        return nullptr;
    }

    UMaterialInterface* RingMat       = BuildShotRingMaterial(OutErr);
    UMaterialInterface* EmptyGlassMat = BuildShotGlassEmptyMaterial(OutErr);
    if (!RingMat || !EmptyGlassMat) return nullptr;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_BarCounter"), AActor::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_DGR_BarCounter"); return nullptr; }

    // SCS Hierarchy
    USCS_Node* RootNode     = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* BaseNode     = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BaseMesh"), RootNode);
    USCS_Node* LidPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("LidPivot"), RootNode);
    USCS_Node* LidNode      = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LidMesh"), LidPivotNode);
    USCS_Node* TrayNode     = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("TrayMesh"), LidPivotNode);

    USCS_Node* ShotN[3], *LiqN[3], *RingN[3], *BadgeN[3];
    for (int32 i = 0; i < 3; ++i) {
        ShotN[i]  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("ShotGlass%d"), i), TrayNode);
        LiqN[i]   = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("ShotLiquid%d"), i), ShotN[i]);
        RingN[i]  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("ShotRing%d"), i), TrayNode);
        BadgeN[i] = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(),     *FString::Printf(TEXT("GlassBadge%d"), i), TrayNode);
    }

    USCS_Node* CandelabraNode = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("Candelabra"), TrayNode);
    USCS_Node* EyeSockN[3], *EyeBallN[3], *EyeUpN[3], *EyeLwN[3];
    for (int32 i = 0; i < 3; ++i) {
        EyeSockN[i] = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(),      *FString::Printf(TEXT("EyeSocket%d"), i), CandelabraNode);
        EyeBallN[i] = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeBall%d"), i), EyeSockN[i]);
        EyeUpN[i]   = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeUpperLid%d"), i), EyeSockN[i]);
        EyeLwN[i]   = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("EyeLowerLid%d"), i), EyeSockN[i]);
    }

    USCS_Node* LeftScreenPivotNode  = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("LeftScreenPivot"), RootNode);
    USCS_Node* LeftScreenNode       = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LeftScreenMesh"), LeftScreenPivotNode);
    USCS_Node* LeftWidgetNode       = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("LeftScreenWidget"), LeftScreenNode);
    USCS_Node* LeftEmbN[2] = {
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LeftDrinkEmblem0"), LeftScreenNode),
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("LeftDrinkEmblem1"), LeftScreenNode),
    };
    USCS_Node* RightScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("RightScreenPivot"), RootNode);
    USCS_Node* RightScreenNode      = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightScreenMesh"), RightScreenPivotNode);
    USCS_Node* RightWidgetNode      = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("RightScreenWidget"), RightScreenNode);
    USCS_Node* RightEmbN[2] = {
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightDrinkEmblem0"), RightScreenNode),
        DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightDrinkEmblem1"), RightScreenNode),
    };
    USCS_Node* FlyingCardNode       = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("FlyingCardMesh"), RootNode);
    USCS_Node* UsableBoxNode        = DGRBP::AddSCSComponent(BP, UBoxComponent::StaticClass(), TEXT("CounterUsableCollider"), RootNode);
    USCS_Node* UsableNode           = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("CounterUsable"));
    USCS_Node* StoolMeshNode        = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RestraintStoolMesh"), RootNode);
    USCS_Node* ChainsMeshNode       = DGRBP::AddSCSComponent(BP, USkeletalMeshComponent::StaticClass(), TEXT("FlowerChainsMesh"), RootNode);
    USCS_Node* PowerLightNode       = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("PowerLightningMesh"), RootNode);
    USCS_Node* KissStreamNode       = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("PukeyKissStreamMesh"), RootNode);

    if (UStaticMeshComponent* BC = Infra::ConfigureStaticMesh(BaseNode, BaseSM, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, false)) {
        BC->SetCollisionProfileName(TEXT("BlockAll"));
    }
    if (USceneComponent* LP = Cast<USceneComponent>(LidPivotNode->ComponentTemplate)) {
        LP->SetRelativeLocation(FVector(0.0f, 0.0f, 83.7f));
    }
    if (UStaticMeshComponent* LC = Infra::ConfigureStaticMesh(LidNode, LidSM, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, false)) {
        LC->SetCollisionProfileName(TEXT("BlockAll"));
    }
    if (UStaticMeshComponent* TC = Infra::ConfigureStaticMesh(TrayNode, TraySM, FVector(0.0f, 0.0f, -3.0f), FRotator(0.0f, 0.0f, 180.0f))) {
        TC->SetSimulatePhysics(false);
        TC->SetVisibility(false, true);
    }

    const float ShotXs[3] = { 24.0f, 0.0f, -24.0f };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Infra::ConfigureStaticMesh(ShotN[i], ShotSM, FVector(ShotXs[i], 0.0f, 1.2f))) {
            SC->SetMaterial(1, EmptyGlassMat);
            SC->SetSimulatePhysics(false);
        }
        if (UStaticMeshComponent* LC = Infra::ConfigureStaticMesh(LiqN[i], CylinderSM, FVector(0.0f, 0.0f, 4.25f), FRotator::ZeroRotator, FVector(0.044f, 0.044f, 0.052f), true, ShotLiquidMat)) {
            LC->SetCastShadow(false);
        }
        if (UStaticMeshComponent* RC = Infra::ConfigureStaticMesh(RingN[i], PlaneSM, FVector(ShotXs[i], 0.0f, 1.45f), FRotator::ZeroRotator, FVector(0.18f, 0.18f, 1.0f), true, RingMat)) {
            RC->SetCastShadow(false);
            RC->SetVisibility(false);
        }
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(BadgeN[i]->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetWidgetClass(TSubclassOf<UUserWidget>(GlassBadgeWBP->GeneratedClass.Get()));
            WC->SetDrawSize(FVector2D(320.0f, 320.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true);
            WC->SetTwoSided(false);
            WC->SetBlendMode(EWidgetBlendMode::Transparent);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false);
            WC->SetVisibility(false);
            WC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 27.5f));
            WC->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(1.0f, 0.115f, 0.115f));
        }
    }
    const FVector CandLoc(45.0f, 24.0f, 0.0f);
    const FRotator CandRot(0.0f, -47.0f, 0.0f);
    Infra::ConfigureStaticMesh(CandelabraNode, CandelabraSM, CandLoc, CandRot);
    const FTransform CandXform(CandRot, CandLoc);
    // Seated dwarf 1P eye position in Side-B Tray local space (BarCounter local (0, -90.6, 148.0), Tray Z = 86.7 -> Z = 61.3)
    const FVector DwarfEyeInCand = CandXform.InverseTransformPosition(FVector(0.0f, -90.6f, 61.3f));
    const FVector EyeSocketLocs[3] = { FVector(10.0f, 0.0f, 14.0f), FVector(0.0f, 0.0f, 18.5f), FVector(-10.0f, 0.0f, 14.0f) };
    for (int32 i = 0; i < 3; ++i) {
        if (USceneComponent* ES = Cast<USceneComponent>(EyeSockN[i]->ComponentTemplate)) {
            ES->SetRelativeLocation(EyeSocketLocs[i]);
        }
        // Aim ONLY the eyeball mesh (pupil faces local -Y) directly at the seated dwarf; keep candelabra & eyelids untouched
        const FVector LookDir = (DwarfEyeInCand - EyeSocketLocs[i]).GetSafeNormal();
        const FVector YAxis   = -LookDir;
        const FVector XAxis   = FVector::CrossProduct(YAxis, FVector::UpVector).GetSafeNormal();
        const FVector ZAxis   = FVector::CrossProduct(XAxis, YAxis).GetSafeNormal();
        const FRotator EyeLookRot = FMatrix(XAxis, YAxis, ZAxis, FVector::ZeroVector).Rotator();
        Infra::ConfigureStaticMesh(EyeBallN[i], EyeBallSM, FVector::ZeroVector, EyeLookRot);
        Infra::ConfigureStaticMesh(EyeUpN[i],   EyeLidUpperSM);
        Infra::ConfigureStaticMesh(EyeLwN[i],   EyeLidLowerSM);
    }
    if (USceneComponent* P = Cast<USceneComponent>(LeftScreenPivotNode->ComponentTemplate))  { P->SetRelativeLocation(FVector(112.0f, 0.0f, 34.0f));  P->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f)); }
    if (USceneComponent* P = Cast<USceneComponent>(RightScreenPivotNode->ComponentTemplate)) { P->SetRelativeLocation(FVector(-112.0f, 0.0f, 34.0f)); P->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f)); }
    Infra::ConfigureStaticMesh(LeftScreenNode,  ScreenSM);
    Infra::ConfigureStaticMesh(RightScreenNode, ScreenSM);

    auto ConfigScreenWidget = [](USCS_Node* Node, UClass* Cls) {
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(Node->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World);
            WC->SetWidgetClass(Cls);
            WC->SetDrawSize(FVector2D(512.0f, 512.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f));
            WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true);
            WC->SetTwoSided(false);
            WC->SetBlendMode(EWidgetBlendMode::Opaque);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false);
            WC->SetVisibility(false);
            WC->SetRelativeLocation(FVector(0.0f, 0.96f, 29.0f));
            WC->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(1.0f, 0.0545f, 0.0545f));
        }
    };
    ConfigScreenWidget(LeftWidgetNode,  ScreenLeftWBP->GeneratedClass);
    ConfigScreenWidget(RightWidgetNode, ScreenRightWBP->GeneratedClass);

    // Floating world-space beer emblems above monitors (normal +Y, U=+X, V=-Z) & 3D flying card (normal -Y toward seated dwarf)
    const FRotator FacePlusYRot  = FMatrix(FVector(1.f, 0.f, 0.f),  FVector(0.f, 0.f, -1.f), FVector(0.f, 1.f, 0.f),  FVector::ZeroVector).Rotator();
    const FRotator FaceMinusYRot = FMatrix(FVector(-1.f, 0.f, 0.f), FVector(0.f, 0.f, -1.f), FVector(0.f, -1.f, 0.f), FVector::ZeroVector).Rotator();
    for (int32 i = 0; i < 2; ++i) {
        for (USCS_Node* EN : { LeftEmbN[i], RightEmbN[i] }) {
            if (UStaticMeshComponent* EC = Infra::ConfigureStaticMesh(EN, PlaneSM, FVector(0.0f, 1.5f, 60.0f), FacePlusYRot, FVector(0.22f, 0.22f, 1.0f), true, CardMeshMat)) {
                EC->SetCastShadow(false);
                EC->SetVisibility(false);
            }
        }
    }
    if (UStaticMeshComponent* FC = Infra::ConfigureStaticMesh(FlyingCardNode, PlaneSM, FVector(-72.0f, -6.0f, 159.0f), FaceMinusYRot, FVector(0.22f, 0.22f, 1.0f), true, CardMeshMat)) {
        FC->SetCastShadow(false);
        FC->SetVisibility(false);
    }

    if (UBoxComponent* BoxC = Cast<UBoxComponent>(UsableBoxNode->ComponentTemplate)) {
        BoxC->SetBoxExtent(FVector(105.0f, 65.0f, 65.0f));
        BoxC->SetRelativeLocation(FVector(0.0f, -45.0f, 95.0f));
        BoxC->SetCollisionProfileName(TEXT("Useable"));
        BoxC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsableNode->ComponentTemplate)) {
        Infra::ConfigureInstantUsable(UC, TEXT("Сесть за стойку"), 10, false);
        UC->SetCanUse(false);
    }

    // Seat pivot in BarCounter local space (BarCounter at 2312.6,-693.6,-687.6 Yaw=-180; Dwarf floor at 2312.6,-603.0,-687.6 -> local (0,-90.6,0))
    // Orient stool & chains so the stool seat center (~20cm offset) sits in local -Y (World +Y, behind the seated dwarf).
    const float ChairYaw = (StoolSM->GetBounds().Origin.Y > 0.0f) ? 180.0f : 0.0f;
    // ScaleZ=1.14 raises cushion top from 54.0cm to 61.56cm to match DRG's 1.2x CharacterMesh0 seated butt (60.5-61.6cm) while keeping base flush on floor Z=0
    if (UStaticMeshComponent* StC = Infra::ConfigureStaticMesh(
            StoolMeshNode, StoolSM, FVector(0.0f, -90.6f, -95.0f), FRotator(0.0f, ChairYaw, 0.0f), FVector(1.0f, 1.0f, 1.14f), true)) {
        StC->SetGenerateOverlapEvents(false);
        StC->SetVisibility(false);
    }
    if (USkeletalMeshComponent* ChC = Cast<USkeletalMeshComponent>(ChainsMeshNode->ComponentTemplate)) {
        ChC->SetSkeletalMesh(ChainsSK);
        ChC->SetRelativeLocation(FVector(0.0f, -90.6f, 0.0f));
        ChC->SetRelativeRotation(FRotator(0.0f, ChairYaw, 0.0f));
        ChC->SetCollisionProfileName(TEXT("NoCollision"));
        ChC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ChC->SetGenerateOverlapEvents(false);
        ChC->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        ChC->AnimationData.AnimToPlay = ChainsAnim;
        ChC->AnimationData.bSavedLooping = false;
        ChC->AnimationData.bSavedPlaying = false;
        ChC->AnimationData.SavedPosition = 0.0f;
        ChC->bUseAttachParentBound = false;
        ChC->SetBoundsScale(2.0f);
        ChC->SetVisibility(false);
    }
    if (UStaticMeshComponent* PL = Infra::ConfigureStaticMesh(
            PowerLightNode, PowerLightSM, FVector(0.0f, -90.6f, 0.0f), FRotator(0.0f, ChairYaw, 0.0f), FVector::OneVector, true)) {
        PL->SetCastShadow(false);
        PL->SetVisibility(false);
    }
    if (UStaticMeshComponent* KS = Infra::ConfigureStaticMesh(
            KissStreamNode, CylinderSM, FVector(0.0f, 62.0f, 143.0f), FRotator(0.0f, 0.0f, 90.0f), FVector(0.045f, 0.045f, 0.16f), true, StreamMat)) {
        KS->SetCastShadow(false);
        KS->SetVisibility(false);
    }

    UClass* TapsClass      = BeerTapsBP->GeneratedClass;
    UClass* DrinksBoxClass = DrinksBoxStub->GeneratedClass;
    UClass* LeftWCls       = ScreenLeftWBP->GeneratedClass;
    UClass* RightWCls      = ScreenRightWBP->GeneratedClass;
    UClass* BadgeWCls      = GlassBadgeWBP->GeneratedClass;
    UClass* LocClass       = LocBP->GeneratedClass;

    FK2Diag Diag;
    auto AddV = [&](FName N, const FEdGraphPinType& Ty, const TCHAR* Def = TEXT(""), bool bRep = false, bool bRepN = false) {
        FK2VarSpec Sp; Sp.DefaultValue = Def; Sp.bReplicated = bRep; Sp.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, Ty, Sp, Diag);
    };
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType IntT  = FK2Emitter::PinInt();
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();

    AddV(TEXT("bIsSideB"),                   BoolT, TEXT("false"), true, true);
    AddV(TEXT("BeerTaps"),                   FK2Emitter::PinObject(TapsClass), TEXT(""), true, false);
    AddV(TEXT("FlipAlpha"),                  FltT,  TEXT("0.0"));
    AddV(TEXT("bVanillaBarHidden"),          BoolT, TEXT("false"));
    AddV(TEXT("LastFlipBlockedReason"),      StrT,  TEXT(""));
    AddV(TEXT("ClearedGlassCount"),          IntT,  TEXT("0"));
    AddV(TEXT("DiegeticScreenRefreshCount"), IntT,  TEXT("0"));
    AddV(TEXT("RepHoveredGlassIdx"),         IntT,  TEXT("-1"), true, false);
    AddV(TEXT("RepSelectedGlass0"),          IntT,  TEXT("-1"), true, false);
    AddV(TEXT("RepFamRuleGauge"),            IntT,  TEXT("0"),  true, false);
    AddV(TEXT("RefillSeqCount"),             IntT,  TEXT("0"),  true, true);
    AddV(TEXT("RefillElapsed"),              FltT,  TEXT("99.0"));
    AddV(TEXT("ShuffleSeqCount"),            IntT,  TEXT("0"),  true, true);
    AddV(TEXT("ShuffleTimer"),               FltT,  TEXT("0.0"));
    for (int32 i = 0; i < 3; ++i) {
        AddV(*FString::Printf(TEXT("GlassBroken%d"),     i), BoolT, TEXT("false"), true, false);
        AddV(*FString::Printf(TEXT("HoverLiftAlpha%d"),  i), FltT,  TEXT("0.0"));
        AddV(*FString::Printf(TEXT("EyeOpenAlpha%d"),    i), FltT,  TEXT("0.0"));
        AddV(*FString::Printf(TEXT("GlassTaken%d"),      i), BoolT, TEXT("false"), true, false);
        AddV(*FString::Printf(TEXT("GlassScaleAlpha%d"), i), FltT,  TEXT("1.0"));
        AddV(*FString::Printf(TEXT("GlassFillAlpha%d"),  i), FltT,  TEXT("1.0"));
        AddV(*FString::Printf(TEXT("bWantBadgeVis%d"),   i), BoolT, TEXT("false"));
    }

    if (!BuildBarCounterV11IntoxAnim(BP, LeftWCls, RightWCls, LocClass, Diag) ||
        !BuildBarCounterV11ChairAndChains(BP, ChainsAnim, ChainsBreakAn, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // 1. HideVanillaBarMesh()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HideVanillaBarMesh"), Diag);
        F.Local(TEXT("L_Actors"), K2Ops::GetAllActorsOfClass(F, AStaticMeshActor::StaticClass()));
        F.ForEach(F.Var(TEXT("L_Actors")), [&](const FK2Val&, const FK2Val& Item) {
            FK2Val Nm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { Item });
            F.If(K2Ops::StringEqualsIgnoreCase(F, Nm, F.Str(TEXT("SM_Bar_2"))), [&] {
                F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"),    { FK2Arg::Named(TEXT("bNewHidden"), F.Bool(true)) });
                F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), F.Bool(false)) });
                F.Set(TEXT("bVanillaBarHidden"), true);
            });
        });
        F.End();
    }

    // 2. SetDrinksBoxesHidden(bHide) & 3. ClearStandingGlasses()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDrinksBoxesHidden"), Diag, { FK2ParamSpec::In(TEXT("bHide"), BoolT) });
        F.Local(TEXT("L_Boxes"), K2Ops::GetAllActorsOfClass(F, DrinksBoxClass));
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"),    { FK2Arg::Named(TEXT("bNewHidden"), F.Param(TEXT("bHide"))) });
            F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), !F.Param(TEXT("bHide"))) });
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearStandingGlasses"), Diag);
        F.Local(TEXT("L_Cnt"),   F.Int(0));
        F.Local(TEXT("L_Boxes"), K2Ops::GetAllActorsOfClass(F, DrinksBoxClass));
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                FK2Val Drk = F.ExtGet(Box, DrinksBoxClass, TEXT("DrinkableActor"));
                F.If(Drk.IsValidObj(), [&] {
                    F.CallOn(Drk, AActor::StaticClass(), TEXT("K2_DestroyActor"));
                    F.Set(TEXT("L_Cnt"), F.Var(TEXT("L_Cnt")) + 1);
                });
            });
        });
        F.Set(TEXT("ClearedGlassCount"), F.Var(TEXT("L_Cnt")));
        F.End();
    }

    // 4. CanFlipToSideB() -> bCanFlip
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CanFlipToSideB"), Diag, {}, &BoolT, TEXT("bCanFlip"));
        F.Set(TEXT("LastFlipBlockedReason"), TEXT(""));
        F.Local(TEXT("L_CanFlip"), F.Bool(true));

        F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
            F.If(F.ExtGet(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("TapMode")) == 1, [&] {
                F.Set(TEXT("L_CanFlip"), false);
                F.Set(TEXT("LastFlipBlockedReason"), TEXT("Дождитесь окончания разлива"));
            });
        });
        F.If(F.Var(TEXT("L_CanFlip")), [&] {
            F.TryCast(K2Ops::GetActorOfClass(F, ASpaceRigBar::StaticClass()), ASpaceRigBar::StaticClass(), [&](const FK2Val& Bar) {
                FK2Val Avail  = F.CallOn(Bar, ASpaceRigBar::StaticClass(), TEXT("GetAvailableDrinkableSlots"));
                FK2Val HasUnc = F.CallOn(Bar, ASpaceRigBar::StaticClass(), TEXT("HasUnclaimedDrinkables"));
                F.If(!F.BoolOr(Avail >= 4, HasUnc), [&] {
                    F.Set(TEXT("L_CanFlip"), false);
                    F.Set(TEXT("LastFlipBlockedReason"), TEXT("Дождитесь окончания разлива"));
                });
            });
        });
        F.Return(F.Var(TEXT("L_CanFlip")));
        F.End();
    }

    // 5. OnRep_bIsSideB()
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bIsSideB"), Diag);
        FK2Val Side = F.Var(TEXT("bIsSideB"));
        F.SelfCall(TEXT("SetDrinksBoxesHidden"), { FK2Arg::Named(TEXT("bHide"), Side) });
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("TrayMesh")), Side, true);
        F.CallOn(F.Var(TEXT("CounterUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), {
            FK2Arg::Named(TEXT("CanUse"), Side),
        });
        UEnum* ColEnum = StaticEnum<ECollisionEnabled::Type>();
        auto ToggleUsableBox = [&](const FK2Val& BoxComp, const FK2Val& bEnable) {
            F.IfElse(bEnable, [&] {
                F.CallOn(BoxComp, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), {
                    FK2Arg::Named(TEXT("InCollisionProfileName"), F.Name(TEXT("Useable"))),
                    FK2Arg::Named(TEXT("bUpdateOverlaps"), F.Bool(true)),
                });
                F.CallOn(BoxComp, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                    FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::QueryOnly)),
                });
            }, [&] {
                F.CallOn(BoxComp, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                    FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::NoCollision)),
                });
            });
        };
        ToggleUsableBox(F.Var(TEXT("CounterUsableCollider")), Side);

        K2Ops::SetComponentVisibility(F, F.Var(TEXT("LeftScreenWidget")),  Side);
        K2Ops::SetComponentVisibility(F, F.Var(TEXT("RightScreenWidget")), Side);
        F.IfElse(Side, [&] {
            F.CallOn(F.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        }, [&] {
            F.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), F.Bool(false)) });
            F.SelfCall(TEXT("ResetWorldCardGainAnim"));
            F.Set(TEXT("bChainsLocked"), false);
            for (int32 i = 0; i < 3; ++i) {
                F.Set(*FString::Printf(TEXT("bWantBadgeVis%d"), i), false);
                K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("ShotRing%d"),   i)), F.Bool(false));
                K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("GlassBadge%d"), i)), F.Bool(false));
            }
        });

        F.TryCast(K2Ops::GetActorOfClass(F, ASpaceRigBar::StaticClass()), ASpaceRigBar::StaticClass(), [&](const FK2Val& Bar) {
            FK2Val BU = F.ExtGet(Bar, ASpaceRigBar::StaticClass(), TEXT("BarUsable"));
            F.If(BU.IsValidObj(), [&] {
                F.CallOn(BU, UInstantUsable::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), !Side) });
            });
            FK2Val BBox = F.ExtGet(Bar, ASpaceRigBar::StaticClass(), TEXT("BarUsableCollider"));
            F.If(BBox.IsValidObj(), [&] { ToggleUsableBox(BBox, !Side); });
        });
        F.End();
    }

    // 6. Tray state helpers: SetHoveredGlass, TriggerGlassRefill, TriggerChaosShuffle, SetGlassesTaken, ClearTray
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetHoveredGlass"), Diag, {
            FK2ParamSpec::In(TEXT("HoveredIdx"),   IntT),
            FK2ParamSpec::In(TEXT("Selected0Idx"), IntT),
        });
        F.Set(TEXT("RepHoveredGlassIdx"), F.Param(TEXT("HoveredIdx")));
        F.Set(TEXT("RepSelectedGlass0"),  F.Param(TEXT("Selected0Idx")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("RefillSeqCount"), Diag);
        F.Set(TEXT("RefillElapsed"), 0.0f);
        for (int32 i = 0; i < 3; ++i) {
            F.Set(*FString::Printf(TEXT("GlassScaleAlpha%d"), i), 0.0f);
            F.Set(*FString::Printf(TEXT("GlassFillAlpha%d"),  i), 0.0f);
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerGlassRefill"), Diag);
        for (int32 i = 0; i < 3; ++i) F.Set(*FString::Printf(TEXT("GlassTaken%d"), i), false);
        F.Set(TEXT("RefillSeqCount"), F.Var(TEXT("RefillSeqCount")) + 1);
        F.SelfCall(TEXT("OnRep_RefillSeqCount"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("ShuffleSeqCount"), Diag);
        F.Set(TEXT("ShuffleTimer"), 1.05f);
        for (int32 i = 0; i < 3; ++i) {
            K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("GlassBadge%d"), i)), F.Bool(false));
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerChaosShuffle"), Diag);
        F.Set(TEXT("ShuffleSeqCount"), F.Var(TEXT("ShuffleSeqCount")) + 1);
        F.SelfCall(TEXT("OnRep_ShuffleSeqCount"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetGlassesTaken"), Diag, {
            FK2ParamSpec::In(TEXT("bTaken0"), BoolT),
            FK2ParamSpec::In(TEXT("bTaken1"), BoolT),
            FK2ParamSpec::In(TEXT("bTaken2"), BoolT),
        });
        F.Set(TEXT("GlassTaken0"), F.Param(TEXT("bTaken0")));
        F.Set(TEXT("GlassTaken1"), F.Param(TEXT("bTaken1")));
        F.Set(TEXT("GlassTaken2"), F.Param(TEXT("bTaken2")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearTray"), Diag);
        F.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), F.Bool(true)) });
        F.Set(TEXT("RepHoveredGlassIdx"), -1);
        F.Set(TEXT("RepSelectedGlass0"),  -1);
        for (int32 i = 0; i < 3; ++i) {
            F.Set(*FString::Printf(TEXT("GlassTaken%d"),    i), true);
            F.Set(*FString::Printf(TEXT("bWantBadgeVis%d"), i), false);
            K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("GlassBadge%d"), i)), F.Bool(false));
            K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("ShotRing%d"),   i)), F.Bool(false));
        }
        F.End();
    }

    // 7. RefreshDiegeticScreens(...)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshDiegeticScreens"), Diag, {
            FK2ParamSpec::In(TEXT("Level"), IntT), FK2ParamSpec::In(TEXT("Round"), IntT), FK2ParamSpec::In(TEXT("bHardMode"), BoolT),
            FK2ParamSpec::In(TEXT("FamAlcohol"), IntT), FK2ParamSpec::In(TEXT("FamAlcoholMax"), IntT), FK2ParamSpec::In(TEXT("FamRuleGauge"), IntT),
            FK2ParamSpec::In(TEXT("TrickA"), IntT), FK2ParamSpec::In(TEXT("TrickB"), IntT), FK2ParamSpec::In(TEXT("BattlePhase"), IntT),
            FK2ParamSpec::In(TEXT("CoinPhase"), IntT), FK2ParamSpec::In(TEXT("bCoinActive"), BoolT), FK2ParamSpec::In(TEXT("PlayerName"), StrT),
            FK2ParamSpec::In(TEXT("bHasSeatedPlayer"), BoolT), FK2ParamSpec::In(TEXT("PlayerAlcohol"), IntT), FK2ParamSpec::In(TEXT("PlayerAlcoholMax"), IntT),
            FK2ParamSpec::In(TEXT("HellCoins"), IntT), FK2ParamSpec::In(TEXT("CurrentLP"), IntT), FK2ParamSpec::In(TEXT("ActiveSoulsCount"), IntT),
            FK2ParamSpec::In(TEXT("HandCards"), FK2Emitter::PinArray(IntT)), FK2ParamSpec::In(TEXT("HandRanks"), FK2Emitter::PinArray(IntT)),
            FK2ParamSpec::In(TEXT("BoardDrinkIDs"), FK2Emitter::PinArray(IntT)),
            FK2ParamSpec::In(TEXT("BoardGlassOpened"), FK2Emitter::PinArray(BoolT)),
            FK2ParamSpec::In(TEXT("BoardGlassBroken"), FK2Emitter::PinArray(BoolT)),
            FK2ParamSpec::In(TEXT("BoardGlassMultipliers"), FK2Emitter::PinArray(FltT)),
            FK2ParamSpec::In(TEXT("AllowedTrickID"), IntT),
        });
        F.Set(TEXT("DiegeticScreenRefreshCount"), F.Var(TEXT("DiegeticScreenRefreshCount")) + 1);
        F.Set(TEXT("RepFamRuleGauge"), F.Param(TEXT("FamRuleGauge")));
        F.Set(TEXT("bChainsLocked"), F.BoolAnd(
            F.BoolAnd(F.Var(TEXT("bIsSideB")), F.Param(TEXT("bHasSeatedPlayer"))),
            F.BoolAnd(F.Param(TEXT("BattlePhase")) >= 2, F.Param(TEXT("BattlePhase")) != 12)));

        F.If(!F.Param(TEXT("bHasSeatedPlayer")), [&] {
            F.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), F.Bool(false)) });
            F.SelfCall(TEXT("ResetWorldCardGainAnim"));
        });
        FK2Val AnimBusy = F.Var(TEXT("IntoxAnimTimer")) > 0.0f;
        FK2Val LUO = F.CallOn(F.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        F.TryCast(LUO, LeftWCls, [&](const FK2Val& LW) {
            F.CallOn(LW, LeftWCls, TEXT("RefreshLeftScreen"), {
                FK2Arg::Named(TEXT("Level"),                F.Param(TEXT("Level"))),
                FK2Arg::Named(TEXT("Round"),                F.Param(TEXT("Round"))),
                FK2Arg::Named(TEXT("bHardMode"),            F.Param(TEXT("bHardMode"))),
                FK2Arg::Named(TEXT("FamAlcohol"),           F.Param(TEXT("FamAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"),        F.Param(TEXT("FamAlcoholMax"))),
                FK2Arg::Named(TEXT("FamRuleGauge"),         F.Param(TEXT("FamRuleGauge"))),
                FK2Arg::Named(TEXT("TrickA"),               F.Param(TEXT("TrickA"))),
                FK2Arg::Named(TEXT("TrickB"),               F.Param(TEXT("TrickB"))),
                FK2Arg::Named(TEXT("BattlePhase"),          F.Param(TEXT("BattlePhase"))),
                FK2Arg::Named(TEXT("CoinPhase"),            F.Param(TEXT("CoinPhase"))),
                FK2Arg::Named(TEXT("bCoinActive"),          F.Param(TEXT("bCoinActive"))),
                FK2Arg::Named(TEXT("bPreserveAlcoholAnim"), AnimBusy),
                FK2Arg::Named(TEXT("AllowedTrickID"),       F.Param(TEXT("AllowedTrickID"))),
            });
            F.CallOn(F.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });

        FK2Val RUO = F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        F.TryCast(RUO, RightWCls, [&](const FK2Val& RW) {
            F.CallOn(RW, RightWCls, TEXT("RefreshRightScreen"), {
                FK2Arg::Named(TEXT("PlayerName"),           F.Param(TEXT("PlayerName"))),
                FK2Arg::Named(TEXT("bHasSeatedPlayer"),     F.Param(TEXT("bHasSeatedPlayer"))),
                FK2Arg::Named(TEXT("PlayerAlcohol"),        F.Param(TEXT("PlayerAlcohol"))),
                FK2Arg::Named(TEXT("PlayerAlcoholMax"),     F.Param(TEXT("PlayerAlcoholMax"))),
                FK2Arg::Named(TEXT("HellCoins"),            F.Param(TEXT("HellCoins"))),
                FK2Arg::Named(TEXT("CurrentLP"),            F.Param(TEXT("CurrentLP"))),
                FK2Arg::Named(TEXT("ActiveSoulsCount"),     F.Param(TEXT("ActiveSoulsCount"))),
                FK2Arg::Named(TEXT("HandCards"),            F.Param(TEXT("HandCards"))),
                FK2Arg::Named(TEXT("HandRanks"),            F.Param(TEXT("HandRanks"))),
                FK2Arg::Named(TEXT("bPreserveAlcoholAnim"), AnimBusy),
            });
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });

        FK2Val MinA = K2Ops::MinInt(F, F.ArrLen(F.Param(TEXT("BoardDrinkIDs"))),
            K2Ops::MinInt(F, F.ArrLen(F.Param(TEXT("BoardGlassOpened"))), F.ArrLen(F.Param(TEXT("BoardGlassBroken")))));
        F.If(MinA >= 3, [&] {
            FK2Val Ph        = F.Param(TEXT("BattlePhase"));
            FK2Val IsP1      = Ph == 1;
            FK2Val InBoardPh = F.BoolAnd(Ph >= 1, Ph <= 6);
            FK2Val HasR1 = F.BoolOr(F.Param(TEXT("TrickA")) == 1, F.Param(TEXT("TrickB")) == 1);
            FK2Val HasR2 = F.BoolOr(F.Param(TEXT("TrickA")) == 2, F.Param(TEXT("TrickB")) == 2);
            FK2Val Mult3 = K2Ops::SelectInt(F, HasR2, F.Int(3), K2Ops::SelectInt(F, HasR1, F.Int(2), F.Int(1)));
            FK2Val AnimOk = F.BoolAnd(F.Var(TEXT("ShuffleTimer")) <= 0.0f, F.Var(TEXT("RefillElapsed")) >= 0.32f);

            for (int32 i = 0; i < 3; ++i) {
                const FName BName(*FString::Printf(TEXT("GlassBadge%d"),    i));
                const FName WName(*FString::Printf(TEXT("bWantBadgeVis%d"), i));
                const FName TName(*FString::Printf(TEXT("GlassTaken%d"),    i));
                FK2Val GID = F.ArrGet(F.Param(TEXT("BoardDrinkIDs")),    i);
                FK2Val GOp = F.ArrGet(F.Param(TEXT("BoardGlassOpened")), i);
                FK2Val GBr = F.ArrGet(F.Param(TEXT("BoardGlassBroken")), i);
                FK2Val NotGone = F.BoolAnd(!GBr, !F.Var(TName));
                FK2Val Want = F.BoolAnd(F.BoolAnd(F.Var(TEXT("bIsSideB")), InBoardPh),
                                        F.BoolAnd(F.BoolOr(GOp, IsP1), NotGone));
                F.Set(WName, Want);
                K2Ops::SetComponentVisibility(F, F.Var(BName), F.BoolAnd(F.Var(WName), AnimOk));
                FK2Val GMultF = F.Select(F.ArrLen(F.Param(TEXT("BoardGlassMultipliers"))) > i, FltT,
                    [&] { return F.ArrGet(F.Param(TEXT("BoardGlassMultipliers")), i); },
                    [&] { return F.Float(1.0f); });
                FK2Val EffMult = K2Ops::MaxInt(F, F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), {
                    K2Ops::IntToFloat(F, Mult3) * K2Ops::FMax(F, GMultF, F.Float(1.0f)),
                }), F.Int(1));
                FK2Val BUO = F.CallOn(F.Var(BName), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
                F.TryCast(BUO, BadgeWCls, [&](const FK2Val& BW) {
                    F.CallOn(BW, BadgeWCls, TEXT("RefreshGlassBadge"), {
                        FK2Arg::Named(TEXT("bVisible"),        F.Var(WName)),
                        FK2Arg::Named(TEXT("DrinkID"),         GID),
                        FK2Arg::Named(TEXT("RuleAlcoholMult"), EffMult),
                    });
                    F.CallOn(F.Var(BName), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
                });
            }
        });
        F.End();
    }

    // 8. FlipToSideB, SyncTrayGlasses, FlipToSideA
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FlipToSideB"), Diag, {}, &BoolT, TEXT("bSuccess"));
        F.IfElse(F.SelfCall(TEXT("CanFlipToSideB")), [&] {
            F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
            });
            F.SelfCall(TEXT("ClearStandingGlasses"));
            F.Set(TEXT("bIsSideB"), true);
            F.SelfCall(TEXT("OnRep_bIsSideB"));
            F.Return(F.Bool(true));
        }, [&] {
            F.Print(F.Str(TEXT("[DGR_MOD] FlipToSideB blocked: Дождитесь окончания разлива")), false);
            F.Return(F.Bool(false));
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncTrayGlasses"), Diag, {
            FK2ParamSpec::In(TEXT("bBroken0"), BoolT),
            FK2ParamSpec::In(TEXT("bBroken1"), BoolT),
            FK2ParamSpec::In(TEXT("bBroken2"), BoolT),
        });
        for (int32 i = 0; i < 3; ++i) {
            const FName PN(*FString::Printf(TEXT("bBroken%d"), i));
            F.Set(*FString::Printf(TEXT("GlassBroken%d"), i), F.Param(PN));
            K2Ops::SetComponentVisibility(F, F.Var(*FString::Printf(TEXT("ShotGlass%d"), i)), F.BoolAnd(F.Var(TEXT("bIsSideB")), !F.Param(PN)));
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FlipToSideA"), Diag);
        F.SelfCall(TEXT("StopIntoxGainAnim"), { FK2Arg::Named(TEXT("bPreserveRightEmblems"), F.Bool(false)) });
        F.SelfCall(TEXT("ResetWorldCardGainAnim"));
        F.Set(TEXT("bChainsLocked"),      false);
        F.Set(TEXT("RepHoveredGlassIdx"), -1);
        F.Set(TEXT("RepSelectedGlass0"),  -1);
        F.Set(TEXT("ShuffleTimer"),       0.0f);
        F.Set(TEXT("GlassTaken0"),        false);
        F.Set(TEXT("GlassTaken1"),        false);
        F.Set(TEXT("GlassTaken2"),        false);
        F.Set(TEXT("bIsSideB"),           false);
        F.SelfCall(TEXT("OnRep_bIsSideB"));
        F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
        });
        F.End();
    }

    // 9. ReceiveBeginPlay & ReceiveTick
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val PromptStr;
        E.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), E.Str(TEXT(""))),
            FK2Arg::Out(PromptStr, TEXT("CounterUsePrompt")),
        });
        E.CallOn(E.Var(TEXT("CounterUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), {
            FK2Arg::Named(TEXT("NewText"), K2Ops::StringToText(E, PromptStr)),
        });
        E.SelfCall(TEXT("HideVanillaBarMesh"));
        E.If(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val Taps = E.SpawnActor(TapsClass, K2Ops::MakeTransform(E, FVector(2312.6f, -728.6f, -635.9f)));
            UEnum* AttEnum = StaticEnum<EAttachmentRule>();
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_AttachToComponent"), {
                FK2Arg::Named(TEXT("Parent"),       E.Var(TEXT("Root"))),
                FK2Arg::Named(TEXT("LocationRule"), E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::SnapToTarget))),
                FK2Arg::Named(TEXT("RotationRule"), E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::SnapToTarget))),
                FK2Arg::Named(TEXT("ScaleRule"),    E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::KeepWorld))),
            });
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_SetActorRelativeLocation"), {
                FK2Arg::Named(TEXT("NewRelativeLocation"), K2Ops::MakeVector(E, 0.0f, 37.9f, 43.2f)),
            });
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_SetActorRelativeRotation"), {
                FK2Arg::Named(TEXT("NewRelativeRotation"), K2Ops::MakeRotator(E, 0.0f, 180.0f, 0.0f)),
            });
            E.Set(TEXT("BeerTaps"), Taps);
        });
        E.End();
    }

    if (!BuildBarCounterTick(BP, BadgeWCls, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // ReceiveEndPlay: ensure tracked chain spark emitter is deactivated & destroyed cleanly
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveEndPlay"), Diag);
        Ev.SelfCall(TEXT("StopChainSparks"));
        Ev.End();
    }

    Infra::FActorCDOOptions Opts;
    Opts.bReplicates = true;
    Opts.bAlwaysRelevant = true;
    Opts.bOverrideTick = true;
    Opts.bCanEverTick = true;
    Opts.bStartWithTickEnabled = true;
    return Infra::CompileAndFinalizeActor(BP, Diag, OutErr, Opts) ? BP : nullptr;
}

} // namespace DGRK2
