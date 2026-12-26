#include "DGRK2BarCounter.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"

#include "AssetRegistryModule.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDistance.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionSmoothStep.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PlayerCharacter.h"
#include "SpaceRigBar.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {
namespace {

UMaterialInterface* BuildShotRingMaterial(FString& OutErr) {
    const FString FullPkg = TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ShotRing");
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_ShotRing"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, TEXT("M_DGR_ShotRing"))) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_ShotRing"), RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create UMaterial M_DGR_ShotRing"); return nullptr; }
    Mat->BlendMode = BLEND_Additive;
    Mat->SetShadingModel(MSM_Unlit);
    Mat->TwoSided = true;

    auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat); Mat->Expressions.Add(UV);
    auto* Center = NewObject<UMaterialExpressionConstant2Vector>(Mat); Center->R = 0.5f; Center->G = 0.5f; Mat->Expressions.Add(Center);
    auto* Dist = NewObject<UMaterialExpressionDistance>(Mat); Dist->A.Expression = UV; Dist->B.Expression = Center; Mat->Expressions.Add(Dist);
    auto* Radius = NewObject<UMaterialExpressionConstant>(Mat); Radius->R = 0.39f; Mat->Expressions.Add(Radius);
    auto* Diff = NewObject<UMaterialExpressionSubtract>(Mat); Diff->A.Expression = Dist; Diff->B.Expression = Radius; Mat->Expressions.Add(Diff);
    auto* AbsD = NewObject<UMaterialExpressionAbs>(Mat); AbsD->Input.Expression = Diff; Mat->Expressions.Add(AbsD);
    auto* EdgeMin = NewObject<UMaterialExpressionConstant>(Mat); EdgeMin->R = 0.085f; Mat->Expressions.Add(EdgeMin);
    auto* EdgeMax = NewObject<UMaterialExpressionConstant>(Mat); EdgeMax->R = 0.025f; Mat->Expressions.Add(EdgeMax);
    auto* RingMask = NewObject<UMaterialExpressionSmoothStep>(Mat);
    RingMask->Min.Expression = EdgeMin; RingMask->Max.Expression = EdgeMax; RingMask->Value.Expression = AbsD;
    Mat->Expressions.Add(RingMask);
    auto* GlowCol = NewObject<UMaterialExpressionConstant3Vector>(Mat); GlowCol->Constant = FLinearColor(0.22f, 0.92f, 1.0f, 1.0f); Mat->Expressions.Add(GlowCol);
    auto* Boost = NewObject<UMaterialExpressionConstant>(Mat); Boost->R = 6.0f; Mat->Expressions.Add(Boost);
    auto* Em1 = NewObject<UMaterialExpressionMultiply>(Mat); Em1->A.Expression = GlowCol; Em1->B.Expression = Boost; Mat->Expressions.Add(Em1);
    auto* EmF = NewObject<UMaterialExpressionMultiply>(Mat); EmF->A.Expression = Em1; EmF->B.Expression = RingMask; Mat->Expressions.Add(EmF);

    Mat->EmissiveColor.Expression = EmF;
    Mat->Opacity.Expression = RingMask;
    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_ShotRing");
        return nullptr;
    }
    return Mat;
}

UMaterialInterface* BuildShotGlassEmptyMaterial(FString& OutErr) {
    const TCHAR* AssetName = TEXT("M_DGR_ShotGlass_Empty");
    const FString FullPkg = FString::Printf(TEXT("/Game/DGR_Mod/Art/Materials/%s"), AssetName);
    UPackage* Pkg = CreatePackage(*FullPkg);
    if (!Pkg) { OutErr = TEXT("Failed to create package M_DGR_ShotGlass_Empty"); return nullptr; }
    Pkg->FullyLoad();
    if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Pkg, AssetName)) {
        Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        Old->ClearFlags(RF_Public | RF_Standalone);
    }
    UMaterial* Mat = NewObject<UMaterial>(Pkg, AssetName, RF_Public | RF_Standalone);
    if (!Mat) { OutErr = TEXT("Failed to create M_DGR_ShotGlass_Empty"); return nullptr; }
    Mat->BlendMode = BLEND_Masked;
    Mat->SetShadingModel(MSM_Unlit);
    auto* Zero = NewObject<UMaterialExpressionConstant>(Mat); Zero->R = 0.0f; Mat->Expressions.Add(Zero);
    Mat->OpacityMask.Expression = Zero;
    Mat->OpacityMaskClipValue = 0.5f;
    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(FullPkg, FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    if (!UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError)) {
        OutErr = TEXT("Failed to save M_DGR_ShotGlass_Empty");
        return nullptr;
    }
    return Mat;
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
    UMaterialInterface* ShotLiquidMat = DGRBP::RequireAsset<UMaterialInterface>(TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ShotGlass_Liquid.M_DGR_ShotGlass_Liquid"), OutErr);

    if (!BaseSM || !LidSM || !TraySM || !ShotSM || !ScreenSM || !PlaneSM || !CylinderSM || !ShotLiquidMat ||
        !EyeBallSM || !EyeLidUpperSM || !EyeLidLowerSM || !CandelabraSM) {
        OutErr = TEXT("Missing required BarCounter StaticMesh/Material assets");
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
    USCS_Node* RightScreenPivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("RightScreenPivot"), RootNode);
    USCS_Node* RightScreenNode      = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("RightScreenMesh"), RightScreenPivotNode);
    USCS_Node* RightWidgetNode      = DGRBP::AddSCSComponent(BP, UWidgetComponent::StaticClass(), TEXT("RightScreenWidget"), RightScreenNode);
    USCS_Node* UsableBoxNode        = DGRBP::AddSCSComponent(BP, UBoxComponent::StaticClass(), TEXT("CounterUsableCollider"), RootNode);
    USCS_Node* UsableNode           = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("CounterUsable"));

    if (UStaticMeshComponent* BC = Cast<UStaticMeshComponent>(BaseNode->ComponentTemplate)) { BC->SetStaticMesh(BaseSM); BC->SetCollisionProfileName(TEXT("BlockAll")); }
    if (USceneComponent* LP = Cast<USceneComponent>(LidPivotNode->ComponentTemplate)) LP->SetRelativeLocation(FVector(0.0f, 0.0f, 83.7f));
    if (UStaticMeshComponent* LC = Cast<UStaticMeshComponent>(LidNode->ComponentTemplate)) { LC->SetStaticMesh(LidSM); LC->SetCollisionProfileName(TEXT("BlockAll")); }
    if (UStaticMeshComponent* TC = Cast<UStaticMeshComponent>(TrayNode->ComponentTemplate)) {
        TC->SetStaticMesh(TraySM); TC->SetRelativeLocation(FVector(0.0f, 0.0f, -3.0f)); TC->SetRelativeRotation(FRotator(0.0f, 0.0f, 180.0f));
        TC->SetSimulatePhysics(false); TC->SetCollisionEnabled(ECollisionEnabled::NoCollision); TC->SetVisibility(false, true);
    }

    const float ShotXs[3] = { 24.0f, 0.0f, -24.0f };
    for (int32 i = 0; i < 3; ++i) {
        if (UStaticMeshComponent* SC = Cast<UStaticMeshComponent>(ShotN[i]->ComponentTemplate)) {
            SC->SetStaticMesh(ShotSM); SC->SetMaterial(1, EmptyGlassMat); SC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 1.2f));
            SC->SetSimulatePhysics(false); SC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        if (UStaticMeshComponent* LC = Cast<UStaticMeshComponent>(LiqN[i]->ComponentTemplate)) {
            LC->SetStaticMesh(CylinderSM); LC->SetMaterial(0, ShotLiquidMat); LC->SetRelativeLocation(FVector(0.0f, 0.0f, 4.25f));
            LC->SetRelativeScale3D(FVector(0.044f, 0.044f, 0.052f)); LC->SetCollisionEnabled(ECollisionEnabled::NoCollision); LC->SetCastShadow(false);
        }
        if (UStaticMeshComponent* RC = Cast<UStaticMeshComponent>(RingN[i]->ComponentTemplate)) {
            RC->SetStaticMesh(PlaneSM); RC->SetMaterial(0, RingMat); RC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 1.45f));
            RC->SetRelativeScale3D(FVector(0.18f, 0.18f, 1.0f)); RC->SetCollisionEnabled(ECollisionEnabled::NoCollision); RC->SetCastShadow(false); RC->SetVisibility(false);
        }
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(BadgeN[i]->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World); WC->SetWidgetClass(TSubclassOf<UUserWidget>(GlassBadgeWBP->GeneratedClass.Get()));
            WC->SetDrawSize(FVector2D(256.0f, 256.0f)); WC->SetPivot(FVector2D(0.5f, 0.5f)); WC->SetDrawAtDesiredSize(false);
            WC->SetManuallyRedraw(true); WC->SetTwoSided(false); WC->SetBlendMode(EWidgetBlendMode::Transparent);
            WC->SetCollisionEnabled(ECollisionEnabled::NoCollision); WC->SetCastShadow(false); WC->SetVisibility(false);
            WC->SetRelativeLocation(FVector(ShotXs[i], 0.0f, 19.5f)); WC->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            WC->SetRelativeScale3D(FVector(1.0f, 0.0625f, 0.0625f));
        }
    }
    if (UStaticMeshComponent* CC = Cast<UStaticMeshComponent>(CandelabraNode->ComponentTemplate)) {
        CC->SetStaticMesh(CandelabraSM); CC->SetRelativeLocation(FVector(54.0f, -23.0f, 0.0f));
        CC->SetRelativeRotation(FRotator(0.0f, -32.0f, 0.0f)); CC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    const FVector EyeSocketLocs[3] = { FVector(10.0f, 0.0f, 14.0f), FVector(0.0f, 0.0f, 18.5f), FVector(-10.0f, 0.0f, 14.0f) };
    for (int32 i = 0; i < 3; ++i) {
        if (USceneComponent* ES = Cast<USceneComponent>(EyeSockN[i]->ComponentTemplate)) ES->SetRelativeLocation(EyeSocketLocs[i]);
        auto SetupPart = [](USCS_Node* N, UStaticMesh* SM) {
            if (UStaticMeshComponent* C = Cast<UStaticMeshComponent>(N->ComponentTemplate)) { C->SetStaticMesh(SM); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
        };
        SetupPart(EyeBallN[i], EyeBallSM); SetupPart(EyeUpN[i], EyeLidUpperSM); SetupPart(EyeLwN[i], EyeLidLowerSM);
    }
    if (USceneComponent* P = Cast<USceneComponent>(LeftScreenPivotNode->ComponentTemplate))  { P->SetRelativeLocation(FVector(112.0f, 0.0f, 34.0f)); P->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f)); }
    if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(LeftScreenNode->ComponentTemplate))  { M->SetStaticMesh(ScreenSM); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
    if (USceneComponent* P = Cast<USceneComponent>(RightScreenPivotNode->ComponentTemplate)) { P->SetRelativeLocation(FVector(-112.0f, 0.0f, 34.0f)); P->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f)); }
    if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(RightScreenNode->ComponentTemplate)) { M->SetStaticMesh(ScreenSM); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
    auto ConfigScreenW = [](USCS_Node* N, UClass* Cls) {
        if (UWidgetComponent* WC = Cast<UWidgetComponent>(N->ComponentTemplate)) {
            WC->SetWidgetSpace(EWidgetSpace::World); WC->SetWidgetClass(Cls); WC->SetDrawSize(FVector2D(512.0f, 512.0f));
            WC->SetPivot(FVector2D(0.5f, 0.5f)); WC->SetDrawAtDesiredSize(false); WC->SetManuallyRedraw(true);
            WC->SetTwoSided(false); WC->SetBlendMode(EWidgetBlendMode::Opaque); WC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WC->SetCastShadow(false); WC->SetVisibility(false); WC->SetRelativeLocation(FVector(0.0f, 1.05f, 29.0f));
            WC->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f)); WC->SetRelativeScale3D(FVector(1.0f, 0.053125f, 0.053125f));
        }
    };
    ConfigScreenW(LeftWidgetNode, ScreenLeftWBP->GeneratedClass);
    ConfigScreenW(RightWidgetNode, ScreenRightWBP->GeneratedClass);
    if (UBoxComponent* BoxC = Cast<UBoxComponent>(UsableBoxNode->ComponentTemplate)) {
        BoxC->SetBoxExtent(FVector(105.0f, 65.0f, 65.0f)); BoxC->SetRelativeLocation(FVector(0.0f, -45.0f, 95.0f));
        BoxC->SetCollisionProfileName(TEXT("Useable")); BoxC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsableNode->ComponentTemplate)) {
        UC->SetCanUse(false);
        if (FTextProperty* PT = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) PT->SetPropertyValue_InContainer(UC, FText::FromString(TEXT("Сесть за стойку")));
        if (FIntProperty* PP = FindFProperty<FIntProperty>(UUsableComponentBase::StaticClass(), TEXT("Priority"))) PP->SetPropertyValue_InContainer(UC, 10);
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
    const FEdGraphPinType ActT  = FK2Emitter::PinObject(AActor::StaticClass());

    AddV(TEXT("bIsSideB"),                  BoolT, TEXT("false"), true, true);
    AddV(TEXT("BeerTaps"),                  FK2Emitter::PinObject(TapsClass), TEXT(""), true, false);
    AddV(TEXT("FlipAlpha"),                 FltT,  TEXT("0.0"));
    AddV(TEXT("bVanillaBarHidden"),         BoolT, TEXT("false"));
    AddV(TEXT("HiddenSeasonalActors"),      FK2Emitter::PinArray(ActT));
    AddV(TEXT("LastFlipBlockedReason"),     StrT,  TEXT(""));
    AddV(TEXT("ClearedGlassCount"),         IntT,  TEXT("0"));
    AddV(TEXT("DiegeticScreenRefreshCount"),IntT,  TEXT("0"));
    AddV(TEXT("RepHoveredGlassIdx"),        IntT,  TEXT("-1"), true, false);
    AddV(TEXT("RepSelectedGlass0"),         IntT,  TEXT("-1"), true, false);
    AddV(TEXT("RepFamRuleGauge"),           IntT,  TEXT("0"),  true, false);
    AddV(TEXT("RefillSeqCount"),            IntT,  TEXT("0"),  true, true);
    AddV(TEXT("RefillElapsed"),             FltT,  TEXT("99.0"));
    AddV(TEXT("ShuffleSeqCount"),           IntT,  TEXT("0"),  true, true);
    AddV(TEXT("ShuffleTimer"),              FltT,  TEXT("0.0"));
    for (int32 i = 0; i < 3; ++i) {
        AddV(*FString::Printf(TEXT("GlassBroken%d"),     i), BoolT, TEXT("false"), true, false);
        AddV(*FString::Printf(TEXT("HoverLiftAlpha%d"),  i), FltT,  TEXT("0.0"));
        AddV(*FString::Printf(TEXT("EyeOpenAlpha%d"),    i), FltT,  TEXT("0.0"));
        AddV(*FString::Printf(TEXT("GlassTaken%d"),      i), BoolT, TEXT("false"), true, false);
        AddV(*FString::Printf(TEXT("GlassScaleAlpha%d"), i), FltT,  TEXT("1.0"));
        AddV(*FString::Printf(TEXT("GlassFillAlpha%d"),  i), FltT,  TEXT("1.0"));
        AddV(*FString::Printf(TEXT("bWantBadgeVis%d"),   i), BoolT, TEXT("false"));
    }

    // 1. HideVanillaBarMesh()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("HideVanillaBarMesh"), Diag);
        FK2Val Actors;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(AStaticMeshActor::StaticClass())),
            FK2Arg::Out(Actors, TEXT("OutActors")),
        });
        F.DeclareLocal(TEXT("L_Actors"), FK2Emitter::PinArray(ActT), &Actors);
        F.ForEach(F.Var(TEXT("L_Actors")), [&](const FK2Val&, const FK2Val& Item) {
            FK2Val Nm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { Item });
            F.If(F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { Nm, F.Str(TEXT("SM_Bar_2")) }), [&] {
                F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), { FK2Arg::Named(TEXT("bNewHidden"), F.Bool(true)) });
                F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), F.Bool(false)) });
                F.Set(TEXT("bVanillaBarHidden"), F.Bool(true));
            });
        });
        F.End();
    }

    // 2. IsSeasonalDecorExempt(Candidate) -> bExempt
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("IsSeasonalDecorExempt"), Diag,
            { FK2ParamSpec::In(TEXT("Candidate"), ActT) }, &BoolT, TEXT("bExempt"));
        FK2Val ObjCls = F.Call(UGameplayStatics::StaticClass(), TEXT("GetObjectClass"), { F.Param(TEXT("Candidate")) });
        FK2Val Any = F.Call(UKismetMathLibrary::StaticClass(), TEXT("ClassIsChildOf"), {
            FK2Arg::Named(TEXT("TestClass"), ObjCls),
            FK2Arg::Named(TEXT("ParentClass"), F.Cls(APlayerCharacter::StaticClass())),
        });
        FK2Val Nm = F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { F.Param(TEXT("Candidate")) });
        const TCHAR* Prefixes[] = {
            TEXT("BP_DGR_"), TEXT("BP_SpaceRig_Bar"), TEXT("BP_DrinksBox"), TEXT("BP_TipJar"),
            TEXT("SM_Bar_2"), TEXT("SM_SpaceRigBase"), TEXT("InitSpacerig"), TEXT("Jukebox"), TEXT("BP_Jukebox"),
        };
        for (const TCHAR* Pfx : Prefixes) {
            FK2Val SW = F.Call(UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), {
                FK2Arg::Named(TEXT("SourceString"), Nm),
                FK2Arg::Named(TEXT("InPrefix"), F.Str(Pfx)),
                FK2Arg::Named(TEXT("SearchCase"), F.Enum(StaticEnum<ESearchCase::Type>(), ESearchCase::IgnoreCase)),
            });
            Any = F.BoolOr(Any, SW);
        }
        for (const TCHAR* Sub : { TEXT("Light"), TEXT("PostProcess") }) {
            FK2Val Ct = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), {
                FK2Arg::Named(TEXT("SearchIn"), Nm),
                FK2Arg::Named(TEXT("Substring"), F.Str(Sub)),
                FK2Arg::Named(TEXT("bUseCase"), F.Bool(false)),
            });
            Any = F.BoolOr(Any, Ct);
        }
        F.Return(Any);
        F.End();
    }

    // 3. SetSeasonalDecorHidden(bHide)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetSeasonalDecorHidden"), Diag, { FK2ParamSpec::In(TEXT("bHide"), BoolT) });
        F.IfElse(F.Param(TEXT("bHide")), [&] {
            UEnum* ObjTyEnum = StaticEnum<EObjectTypeQuery>();
            FK2Val ObjTypes = F.MakeArray(FK2Emitter::PinByte(ObjTyEnum), {
                F.Enum(ObjTyEnum, EObjectTypeQuery::ObjectTypeQuery1),
                F.Enum(ObjTyEnum, EObjectTypeQuery::ObjectTypeQuery2),
                F.Enum(ObjTyEnum, EObjectTypeQuery::ObjectTypeQuery4),
            });
            FK2Val EmptyIgn = F.MakeArray(ActT, {});
            FK2Val Ov1, Ov2;
            F.Call(UKismetSystemLibrary::StaticClass(), TEXT("BoxOverlapActors"), {
                FK2Arg::Named(TEXT("BoxPos"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(2330.0f), F.Float(-715.0f), F.Float(-607.5f) })),
                FK2Arg::Named(TEXT("BoxExtent"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(160.0f), F.Float(85.0f), F.Float(87.5f) })),
                FK2Arg::Named(TEXT("ObjectTypes"), ObjTypes),
                FK2Arg::Named(TEXT("ActorClassFilter"), F.Cls(AActor::StaticClass())),
                FK2Arg::Named(TEXT("ActorsToIgnore"), EmptyIgn),
                FK2Arg::Out(Ov1, TEXT("OutActors")),
            });
            F.DeclareLocal(TEXT("L_Overlap"), FK2Emitter::PinArray(ActT), &Ov1);
            F.Call(UKismetSystemLibrary::StaticClass(), TEXT("BoxOverlapActors"), {
                FK2Arg::Named(TEXT("BoxPos"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(2050.0f), F.Float(-840.0f), F.Float(-610.0f) })),
                FK2Arg::Named(TEXT("BoxExtent"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { F.Float(100.0f), F.Float(80.0f), F.Float(120.0f) })),
                FK2Arg::Named(TEXT("ObjectTypes"), ObjTypes),
                FK2Arg::Named(TEXT("ActorClassFilter"), F.Cls(AActor::StaticClass())),
                FK2Arg::Named(TEXT("ActorsToIgnore"), EmptyIgn),
                FK2Arg::Out(Ov2, TEXT("OutActors")),
            });
            F.ArrAppend(F.Var(TEXT("L_Overlap")), Ov2);
            F.ForEach(F.Var(TEXT("L_Overlap")), [&](const FK2Val&, const FK2Val& Item) {
                FK2Val IsEx = F.SelfCall(TEXT("IsSeasonalDecorExempt"), { FK2Arg::Named(TEXT("Candidate"), Item) });
                F.If(!IsEx, [&] {
                    F.ArrAddUnique(F.Var(TEXT("HiddenSeasonalActors")), Item);
                    F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), { FK2Arg::Named(TEXT("bNewHidden"), F.Bool(true)) });
                    F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), F.Bool(false)) });
                });
            });
        }, [&] {
            F.ForEach(F.Var(TEXT("HiddenSeasonalActors")), [&](const FK2Val&, const FK2Val& Item) {
                F.If(Item.IsValidObj(), [&] {
                    F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), { FK2Arg::Named(TEXT("bNewHidden"), F.Bool(false)) });
                    F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), F.Bool(true)) });
                });
            });
            F.ArrClear(F.Var(TEXT("HiddenSeasonalActors")));
        });
        F.End();
    }

    // 4. SetDrinksBoxesHidden(bHide)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDrinksBoxesHidden"), Diag, { FK2ParamSpec::In(TEXT("bHide"), BoolT) });
        FK2Val Boxes;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(DrinksBoxClass)),
            FK2Arg::Out(Boxes, TEXT("OutActors")),
        });
        F.DeclareLocal(TEXT("L_Boxes"), FK2Emitter::PinArray(ActT), &Boxes);
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), { FK2Arg::Named(TEXT("bNewHidden"), F.Param(TEXT("bHide"))) });
            F.CallOn(Item, AActor::StaticClass(), TEXT("SetActorEnableCollision"), { FK2Arg::Named(TEXT("bNewActorEnableCollision"), !F.Param(TEXT("bHide"))) });
        });
        F.End();
    }

    // 5. ClearStandingGlasses()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClearStandingGlasses"), Diag);
        FK2Val Z = F.Int(0);
        F.DeclareLocal(TEXT("L_Cnt"), IntT, &Z);
        FK2Val Boxes;
        F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(DrinksBoxClass)),
            FK2Arg::Out(Boxes, TEXT("OutActors")),
        });
        F.DeclareLocal(TEXT("L_Boxes"), FK2Emitter::PinArray(ActT), &Boxes);
        F.ForEach(F.Var(TEXT("L_Boxes")), [&](const FK2Val&, const FK2Val& Item) {
            F.TryCast(Item, DrinksBoxClass, [&](const FK2Val& Box) {
                FK2Val Drk = F.ExtGet(Box, DrinksBoxClass, TEXT("DrinkableActor"));
                F.If(Drk.IsValidObj(), [&] {
                    F.CallOn(Drk, AActor::StaticClass(), TEXT("K2_DestroyActor"));
                    F.Set(TEXT("L_Cnt"), F.Var(TEXT("L_Cnt")) + F.Int(1));
                });
            });
        });
        F.Set(TEXT("ClearedGlassCount"), F.Var(TEXT("L_Cnt")));
        F.End();
    }

    // 6. CanFlipToSideB() -> bCanFlip
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CanFlipToSideB"), Diag, {}, &BoolT, TEXT("bCanFlip"));
        F.Set(TEXT("LastFlipBlockedReason"), F.Str(TEXT("")));
        FK2Val TInit = F.Bool(true);
        F.DeclareLocal(TEXT("L_CanFlip"), BoolT, &TInit);

        F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
            F.If(F.ExtGet(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("TapMode")) == F.Int(1), [&] {
                F.Set(TEXT("L_CanFlip"), F.Bool(false));
                F.Set(TEXT("LastFlipBlockedReason"), F.Str(TEXT("Дождитесь окончания разлива")));
            });
        });
        F.If(F.Var(TEXT("L_CanFlip")), [&] {
            FK2Val BarAct = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
                FK2Arg::Named(TEXT("ActorClass"), F.Cls(ASpaceRigBar::StaticClass())),
            });
            F.TryCast(BarAct, ASpaceRigBar::StaticClass(), [&](const FK2Val& Bar) {
                FK2Val Avail = F.CallOn(Bar, ASpaceRigBar::StaticClass(), TEXT("GetAvailableDrinkableSlots"));
                FK2Val HasUnc = F.CallOn(Bar, ASpaceRigBar::StaticClass(), TEXT("HasUnclaimedDrinkables"));
                F.If(!F.BoolOr(Avail >= F.Int(4), HasUnc), [&] {
                    F.Set(TEXT("L_CanFlip"), F.Bool(false));
                    F.Set(TEXT("LastFlipBlockedReason"), F.Str(TEXT("Дождитесь окончания разлива")));
                });
            });
        });
        F.Return(F.Var(TEXT("L_CanFlip")));
        F.End();
    }

    // 7. OnRep_bIsSideB()
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("bIsSideB"), Diag);
        FK2Val Side = F.Var(TEXT("bIsSideB"));
        F.SelfCall(TEXT("SetSeasonalDecorHidden"), { FK2Arg::Named(TEXT("bHide"), Side) });
        F.SelfCall(TEXT("SetDrinksBoxesHidden"),   { FK2Arg::Named(TEXT("bHide"), Side) });
        F.CallOn(F.Var(TEXT("TrayMesh")), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
            FK2Arg::Named(TEXT("bNewVisibility"), Side), FK2Arg::Named(TEXT("bPropagateToChildren"), F.Bool(true)),
        });
        F.CallOn(F.Var(TEXT("CounterUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), {
            FK2Arg::Named(TEXT("CanUse"), Side),
        });
        UEnum* ColEnum = StaticEnum<ECollisionEnabled::Type>();
        F.IfElse(Side, [&] {
            F.CallOn(F.Var(TEXT("CounterUsableCollider")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), {
                FK2Arg::Named(TEXT("InCollisionProfileName"), F.Name(TEXT("Useable"))), FK2Arg::Named(TEXT("bUpdateOverlaps"), F.Bool(true)),
            });
            F.CallOn(F.Var(TEXT("CounterUsableCollider")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::QueryOnly)),
            });
        }, [&] {
            F.CallOn(F.Var(TEXT("CounterUsableCollider")), UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::NoCollision)),
            });
        });

        F.CallOn(F.Var(TEXT("LeftScreenWidget")),  USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), Side) });
        F.CallOn(F.Var(TEXT("RightScreenWidget")), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), Side) });
        F.IfElse(Side, [&] {
            F.CallOn(F.Var(TEXT("LeftScreenWidget")),  UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        }, [&] {
            for (int32 i = 0; i < 3; ++i) {
                F.Set(*FString::Printf(TEXT("bWantBadgeVis%d"), i), F.Bool(false));
                F.CallOn(F.Var(*FString::Printf(TEXT("ShotRing%d"),   i)), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)) });
                F.CallOn(F.Var(*FString::Printf(TEXT("GlassBadge%d"), i)), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)) });
            }
        });

        FK2Val BarAct = F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), F.Cls(ASpaceRigBar::StaticClass())),
        });
        F.TryCast(BarAct, ASpaceRigBar::StaticClass(), [&](const FK2Val& Bar) {
            FK2Val BU = F.ExtGet(Bar, ASpaceRigBar::StaticClass(), TEXT("BarUsable"));
            F.If(BU.IsValidObj(), [&] {
                F.CallOn(BU, UInstantUsable::StaticClass(), TEXT("SetCanUse"), { FK2Arg::Named(TEXT("CanUse"), !Side) });
            });
            FK2Val BBox = F.ExtGet(Bar, ASpaceRigBar::StaticClass(), TEXT("BarUsableCollider"));
            F.If(BBox.IsValidObj(), [&] {
                F.IfElse(Side, [&] {
                    F.CallOn(BBox, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                        FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::NoCollision)),
                    });
                }, [&] {
                    F.CallOn(BBox, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionProfileName"), {
                        FK2Arg::Named(TEXT("InCollisionProfileName"), F.Name(TEXT("Useable"))), FK2Arg::Named(TEXT("bUpdateOverlaps"), F.Bool(true)),
                    });
                    F.CallOn(BBox, UPrimitiveComponent::StaticClass(), TEXT("SetCollisionEnabled"), {
                        FK2Arg::Named(TEXT("NewType"), F.Enum(ColEnum, ECollisionEnabled::QueryOnly)),
                    });
                });
            });
        });
        F.End();
    }

    // 8. SetHoveredGlass / Refill / Shuffle / SetGlassesTaken
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetHoveredGlass"), Diag, {
            FK2ParamSpec::In(TEXT("HoveredIdx"), IntT), FK2ParamSpec::In(TEXT("Selected0Idx"), IntT),
        });
        F.Set(TEXT("RepHoveredGlassIdx"), F.Param(TEXT("HoveredIdx")));
        F.Set(TEXT("RepSelectedGlass0"),  F.Param(TEXT("Selected0Idx")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("RefillSeqCount"), Diag);
        F.Set(TEXT("RefillElapsed"), F.Float(0.0f));
        for (int32 i = 0; i < 3; ++i) {
            F.Set(*FString::Printf(TEXT("GlassScaleAlpha%d"), i), F.Float(0.0f));
            F.Set(*FString::Printf(TEXT("GlassFillAlpha%d"),  i), F.Float(0.0f));
        }
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerGlassRefill"), Diag);
        for (int32 i = 0; i < 3; ++i) F.Set(*FString::Printf(TEXT("GlassTaken%d"), i), F.Bool(false));
        F.Set(TEXT("RefillSeqCount"), F.Var(TEXT("RefillSeqCount")) + F.Int(1));
        F.SelfCall(TEXT("OnRep_RefillSeqCount"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginOnRep(BP, TEXT("ShuffleSeqCount"), Diag);
        F.Set(TEXT("ShuffleTimer"), F.Float(1.05f));
        for (int32 i = 0; i < 3; ++i)
            F.CallOn(F.Var(*FString::Printf(TEXT("GlassBadge%d"), i)), USceneComponent::StaticClass(), TEXT("SetVisibility"), { FK2Arg::Named(TEXT("bNewVisibility"), F.Bool(false)) });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerChaosShuffle"), Diag);
        F.Set(TEXT("ShuffleSeqCount"), F.Var(TEXT("ShuffleSeqCount")) + F.Int(1));
        F.SelfCall(TEXT("OnRep_ShuffleSeqCount"));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetGlassesTaken"), Diag, {
            FK2ParamSpec::In(TEXT("bTaken0"), BoolT), FK2ParamSpec::In(TEXT("bTaken1"), BoolT), FK2ParamSpec::In(TEXT("bTaken2"), BoolT),
        });
        F.Set(TEXT("GlassTaken0"), F.Param(TEXT("bTaken0")));
        F.Set(TEXT("GlassTaken1"), F.Param(TEXT("bTaken1")));
        F.Set(TEXT("GlassTaken2"), F.Param(TEXT("bTaken2")));
        F.End();
    }

    // 9. RefreshDiegeticScreens(...)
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
        });
        F.Set(TEXT("DiegeticScreenRefreshCount"), F.Var(TEXT("DiegeticScreenRefreshCount")) + F.Int(1));
        F.Set(TEXT("RepFamRuleGauge"), F.Param(TEXT("FamRuleGauge")));

        FK2Val LUO = F.CallOn(F.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        F.TryCast(LUO, LeftWCls, [&](const FK2Val& LW) {
            F.CallOn(LW, LeftWCls, TEXT("RefreshLeftScreen"), {
                FK2Arg::Named(TEXT("Level"), F.Param(TEXT("Level"))), FK2Arg::Named(TEXT("Round"), F.Param(TEXT("Round"))),
                FK2Arg::Named(TEXT("bHardMode"), F.Param(TEXT("bHardMode"))), FK2Arg::Named(TEXT("FamAlcohol"), F.Param(TEXT("FamAlcohol"))),
                FK2Arg::Named(TEXT("FamAlcoholMax"), F.Param(TEXT("FamAlcoholMax"))), FK2Arg::Named(TEXT("FamRuleGauge"), F.Param(TEXT("FamRuleGauge"))),
                FK2Arg::Named(TEXT("TrickA"), F.Param(TEXT("TrickA"))), FK2Arg::Named(TEXT("TrickB"), F.Param(TEXT("TrickB"))),
                FK2Arg::Named(TEXT("BattlePhase"), F.Param(TEXT("BattlePhase"))), FK2Arg::Named(TEXT("CoinPhase"), F.Param(TEXT("CoinPhase"))),
                FK2Arg::Named(TEXT("bCoinActive"), F.Param(TEXT("bCoinActive"))),
            });
            F.CallOn(F.Var(TEXT("LeftScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });

        FK2Val RUO = F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
        F.TryCast(RUO, RightWCls, [&](const FK2Val& RW) {
            F.CallOn(RW, RightWCls, TEXT("RefreshRightScreen"), {
                FK2Arg::Named(TEXT("PlayerName"), F.Param(TEXT("PlayerName"))), FK2Arg::Named(TEXT("bHasSeatedPlayer"), F.Param(TEXT("bHasSeatedPlayer"))),
                FK2Arg::Named(TEXT("PlayerAlcohol"), F.Param(TEXT("PlayerAlcohol"))), FK2Arg::Named(TEXT("PlayerAlcoholMax"), F.Param(TEXT("PlayerAlcoholMax"))),
                FK2Arg::Named(TEXT("HellCoins"), F.Param(TEXT("HellCoins"))), FK2Arg::Named(TEXT("CurrentLP"), F.Param(TEXT("CurrentLP"))),
                FK2Arg::Named(TEXT("ActiveSoulsCount"), F.Param(TEXT("ActiveSoulsCount"))),
                FK2Arg::Named(TEXT("HandCards"), F.Param(TEXT("HandCards"))), FK2Arg::Named(TEXT("HandRanks"), F.Param(TEXT("HandRanks"))),
            });
            F.CallOn(F.Var(TEXT("RightScreenWidget")), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
        });

        FK2Val Min1 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(F.Param(TEXT("BoardGlassOpened"))), F.ArrLen(F.Param(TEXT("BoardGlassBroken"))) });
        FK2Val MinA = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { F.ArrLen(F.Param(TEXT("BoardDrinkIDs"))), Min1 });
        F.If(MinA >= F.Int(3), [&] {
            FK2Val IsP1 = F.Param(TEXT("BattlePhase")) == F.Int(1);
            FK2Val HasR1 = F.BoolOr(F.Param(TEXT("TrickA")) == F.Int(1), F.Param(TEXT("TrickB")) == F.Int(1));
            FK2Val HasR2 = F.BoolOr(F.Param(TEXT("TrickA")) == F.Int(2), F.Param(TEXT("TrickB")) == F.Int(2));
            FK2Val Mult2 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), { FK2Arg::Named(TEXT("A"), F.Int(2)), FK2Arg::Named(TEXT("B"), F.Int(1)), FK2Arg::Named(TEXT("bPickA"), HasR1) });
            FK2Val Mult3 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), { FK2Arg::Named(TEXT("A"), F.Int(3)), FK2Arg::Named(TEXT("B"), Mult2), FK2Arg::Named(TEXT("bPickA"), HasR2) });
            FK2Val AnimOk = F.BoolAnd(F.Var(TEXT("ShuffleTimer")) <= F.Float(0.0f), F.Var(TEXT("RefillElapsed")) >= F.Float(0.32f));

            for (int32 i = 0; i < 3; ++i) {
                const FName BName(*FString::Printf(TEXT("GlassBadge%d"), i));
                const FName WName(*FString::Printf(TEXT("bWantBadgeVis%d"), i));
                FK2Val GID = F.ArrGet(F.Param(TEXT("BoardDrinkIDs")), F.Int(i));
                FK2Val GOp = F.ArrGet(F.Param(TEXT("BoardGlassOpened")), F.Int(i));
                FK2Val GBr = F.ArrGet(F.Param(TEXT("BoardGlassBroken")), F.Int(i));
                FK2Val Want = F.BoolAnd(F.Var(TEXT("bIsSideB")), F.BoolAnd(F.BoolOr(GOp, IsP1), !GBr));
                F.Set(WName, Want);
                F.CallOn(F.Var(BName), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                    FK2Arg::Named(TEXT("bNewVisibility"), F.BoolAnd(F.Var(WName), AnimOk)),
                });
                FK2Val BUO = F.CallOn(F.Var(BName), UWidgetComponent::StaticClass(), TEXT("GetUserWidgetObject"));
                F.TryCast(BUO, BadgeWCls, [&](const FK2Val& BW) {
                    F.CallOn(BW, BadgeWCls, TEXT("RefreshGlassBadge"), {
                        FK2Arg::Named(TEXT("bVisible"), F.Var(WName)),
                        FK2Arg::Named(TEXT("DrinkID"), GID),
                        FK2Arg::Named(TEXT("RuleAlcoholMult"), Mult3),
                    });
                    F.CallOn(F.Var(BName), UWidgetComponent::StaticClass(), TEXT("RequestRenderUpdate"));
                });
            }
        });
        F.End();
    }

    // 10. FlipToSideB() -> bSuccess
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FlipToSideB"), Diag, {}, &BoolT, TEXT("bSuccess"));
        FK2Val CanF = F.SelfCall(TEXT("CanFlipToSideB"));
        F.IfElse(CanF, [&] {
            F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
            });
            F.SelfCall(TEXT("ClearStandingGlasses"));
            F.Set(TEXT("bIsSideB"), F.Bool(true));
            F.SelfCall(TEXT("OnRep_bIsSideB"));
            F.Return(F.Bool(true));
        }, [&] {
            F.Print(F.Str(TEXT("[DGR_MOD] FlipToSideB blocked: Дождитесь окончания разлива")), false);
            F.Return(F.Bool(false));
        });
        F.End();
    }

    // 11. SyncTrayGlasses(bBroken0..2)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncTrayGlasses"), Diag, {
            FK2ParamSpec::In(TEXT("bBroken0"), BoolT), FK2ParamSpec::In(TEXT("bBroken1"), BoolT), FK2ParamSpec::In(TEXT("bBroken2"), BoolT),
        });
        for (int32 i = 0; i < 3; ++i) {
            const FName PN(*FString::Printf(TEXT("bBroken%d"), i));
            F.Set(*FString::Printf(TEXT("GlassBroken%d"), i), F.Param(PN));
            F.CallOn(F.Var(*FString::Printf(TEXT("ShotGlass%d"), i)), USceneComponent::StaticClass(), TEXT("SetVisibility"), {
                FK2Arg::Named(TEXT("bNewVisibility"), F.BoolAnd(F.Var(TEXT("bIsSideB")), !F.Param(PN))),
            });
        }
        F.End();
    }

    // 12. FlipToSideA()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("FlipToSideA"), Diag);
        F.Set(TEXT("RepHoveredGlassIdx"), F.Int(-1));
        F.Set(TEXT("RepSelectedGlass0"),  F.Int(-1));
        F.Set(TEXT("ShuffleTimer"),       F.Float(0.0f));
        F.Set(TEXT("GlassTaken0"),        F.Bool(false));
        F.Set(TEXT("GlassTaken1"),        F.Bool(false));
        F.Set(TEXT("GlassTaken2"),        F.Bool(false));
        F.Set(TEXT("bIsSideB"),           F.Bool(false));
        F.SelfCall(TEXT("OnRep_bIsSideB"));
        F.If(F.Var(TEXT("BeerTaps")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("BeerTaps")), TapsClass, TEXT("SetTapMode"), { FK2Arg::Named(TEXT("NewMode"), F.Int(0)) });
        });
        F.End();
    }

    // 13. ReceiveBeginPlay
    {
        FK2Builder E = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        FK2Val PromptStr;
        E.Call(LocClass, TEXT("GetBarMenuStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), E.Str(TEXT(""))),
            FK2Arg::Out(PromptStr, TEXT("CounterUsePrompt")),
        });
        FK2Val PromptTxt = E.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { PromptStr });
        E.CallOn(E.Var(TEXT("CounterUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), {
            FK2Arg::Named(TEXT("NewText"), PromptTxt),
        });
        E.SelfCall(TEXT("HideVanillaBarMesh"));
        E.If(E.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val Loc = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { E.Float(2312.6f), E.Float(-728.6f), E.Float(-635.9f) });
            FK2Val Rot = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), { E.Float(0.0f), E.Float(0.0f), E.Float(0.0f) });
            FK2Val Scl = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { E.Float(1.0f), E.Float(1.0f), E.Float(1.0f) });
            FK2Val Xf  = E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), { Loc, Rot, Scl });
            FK2Val Taps = E.SpawnActor(TapsClass, Xf);
            UEnum* AttEnum = StaticEnum<EAttachmentRule>();
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_AttachToComponent"), {
                FK2Arg::Named(TEXT("Parent"), E.Var(TEXT("Root"))),
                FK2Arg::Named(TEXT("LocationRule"), E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::SnapToTarget))),
                FK2Arg::Named(TEXT("RotationRule"), E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::SnapToTarget))),
                FK2Arg::Named(TEXT("ScaleRule"),    E.Enum(AttEnum, static_cast<int64>(EAttachmentRule::KeepWorld))),
            });
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_SetActorRelativeLocation"), {
                FK2Arg::Named(TEXT("NewRelativeLocation"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector"), { E.Float(0.0f), E.Float(37.9f), E.Float(43.2f) })),
            });
            E.CallOn(Taps, AActor::StaticClass(), TEXT("K2_SetActorRelativeRotation"), {
                FK2Arg::Named(TEXT("NewRelativeRotation"), E.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), { E.Float(0.0f), E.Float(0.0f), E.Float(180.0f) })),
            });
            E.Set(TEXT("BeerTaps"), Taps);
        });
        E.End();
    }

    // 14. ReceiveTick (split to DGRK2BarCounterTick.cpp)
    if (!BuildBarCounterTick(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
        CDO->PrimaryActorTick.bStartWithTickEnabled = true;
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace DGRK2
