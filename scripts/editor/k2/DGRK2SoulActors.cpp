#include "DGRK2SoulActors.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EInputKeys.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "InstantUsable.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PlayerCharacter.h"
#include "Sound/SoundBase.h"
#include "UsableComponent.h"

namespace DGRK2 {

namespace {

FRotator MakeBillboardPlaneRotation() {
    // Same upright camera-facing plane orientation as BP_DGR_FemmeBillboard:
    // +Z normal faces +X, +U goes left->right (-Y), +V goes top->bottom (-Z).
    const FMatrix OrientMat(
        FVector(0.0f, -1.0f, 0.0f),
        FVector(0.0f, 0.0f, -1.0f),
        FVector(1.0f, 0.0f, 0.0f),
        FVector::ZeroVector);
    return OrientMat.Rotator();
}

void EmitFaceLocalCameraYaw(FK2Builder& F, FName PivotVarName) {
    FK2Val CamMgr = F.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerCameraManager"), { F.Int(0) });
    F.If(CamMgr.IsValidObj(), [&] {
        FK2Val CamLoc = F.CallOn(CamMgr, APlayerCameraManager::StaticClass(), TEXT("GetCameraLocation"));
        FK2Val MyLoc = F.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
        FK2Val LookRot = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FindLookAtRotation"), { MyLoc, CamLoc });
        FK2Val YawOnly = F.MakeStruct(TBaseStructure<FRotator>::Get(), {
            { TEXT("Pitch"), F.Float(0.0f) },
            { TEXT("Yaw"),   LookRot.Field(TEXT("Yaw")) },
            { TEXT("Roll"),  F.Float(0.0f) },
        });
        F.CallOn(F.Var(PivotVarName), USceneComponent::StaticClass(), TEXT("SetWorldRotation"),
                 { FK2Arg::Named(TEXT("NewRotation"), YawOnly) });
    });
}

} // namespace

UBlueprint* BuildSoulActorBlueprint(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass || !BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP or BattleMathBP in BuildSoulActorBlueprint");
        return nullptr;
    }

    UStaticMesh* PlaneMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    UMaterialInterface* SubUVMat = DGRBP::RequireAsset<UMaterialInterface>(
        TEXT("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV.M_DGR_FemmeBillboard_SubUV"), OutErr);
    USoundBase* AuraSfx = LoadObject<USoundBase>(
        nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_SoulAura_Loop.SW_DGR_SoulAura_Loop"));
    if (!PlaneMesh || !SubUVMat) {
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_SoulActor"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // SCS Components
    USCS_Node* RootNode  = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* PivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("BillboardPivot"), RootNode);
    USCS_Node* MeshNode  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BillboardMesh"), PivotNode);
    USCS_Node* ColNode   = DGRBP::AddSCSComponent(BP, USphereComponent::StaticClass(), TEXT("UseCollider"), RootNode);
    USCS_Node* UsaNode   = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("SoulUsable"));
    USCS_Node* AudNode   = DGRBP::AddSCSComponent(BP, UAudioComponent::StaticClass(), TEXT("AuraAudio"), RootNode);

    if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        M->SetStaticMesh(PlaneMesh);
        M->SetMaterial(0, SubUVMat);
        M->SetRelativeLocation(FVector(0.0f, 0.0f, 48.0f));
        M->SetRelativeRotation(MakeBillboardPlaneRotation());
        M->SetRelativeScale3D(FVector(0.62f, 0.62f, 1.0f));
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCastShadow(false);
        M->SetRenderCustomDepth(true);
        M->SetCustomDepthStencilValue(252);
    }
    if (USphereComponent* SC = Cast<USphereComponent>(ColNode->ComponentTemplate)) {
        SC->SetSphereRadius(52.0f);
        SC->SetRelativeLocation(FVector(0.0f, 0.0f, 48.0f));
        SC->SetCollisionProfileName(TEXT("Useable"));
        SC->SetSimulatePhysics(false);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsaNode->ComponentTemplate)) {
        UC->SetCanUse(true);
        if (FTextProperty* PT = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) {
            PT->SetPropertyValue_InContainer(UC, FText::FromString(TEXT("Soul")));
        }
        if (FIntProperty* PP = FindFProperty<FIntProperty>(UUsableComponentBase::StaticClass(), TEXT("Priority"))) {
            PP->SetPropertyValue_InContainer(UC, 12);
        }
    }
    if (UAudioComponent* AC = Cast<UAudioComponent>(AudNode->ComponentTemplate)) {
        AC->bAutoActivate = true;
        AC->VolumeMultiplier = 0.35f;
        AC->SetRelativeLocation(FVector(0.0f, 0.0f, 48.0f));
        if (AuraSfx) AC->SetSound(AuraSfx);
    }

    // Member variables
    FK2VarSpec RepNotify; RepNotify.bReplicated = true; RepNotify.bRepNotify = true;
    FK2VarSpec RepOnly;   RepOnly.bReplicated = true;
    FK2VarSpec Plain;
    FK2VarSpec Trans; Trans.bTransient = true;

    FK2Emitter::AddVariable(BP, TEXT("SoulRowName"),     FK2Emitter::PinName(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SoulPrice"),       FK2Emitter::PinInt(),  RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("SpotIndex"),       FK2Emitter::PinInt(),  RepOnly,   Diag);
    FK2Emitter::AddVariable(BP, TEXT("bIsCursedSoul"),   FK2Emitter::PinBool(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("bIsSilverOrGold"), FK2Emitter::PinBool(), RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BillboardMID"),    FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Trans, Diag);

    Plain.DefaultValue = TEXT("5");  FK2Emitter::AddVariable(BP, TEXT("AnimCols"),       FK2Emitter::PinInt(),   Plain, Diag);
    Plain.DefaultValue = TEXT("5");  FK2Emitter::AddVariable(BP, TEXT("AnimRows"),       FK2Emitter::PinInt(),   Plain, Diag);
    Plain.DefaultValue = TEXT("24"); FK2Emitter::AddVariable(BP, TEXT("AnimFrameCount"), FK2Emitter::PinInt(),   Plain, Diag);
    Plain.DefaultValue = TEXT("18.0"); FK2Emitter::AddVariable(BP, TEXT("AnimFPS"),      FK2Emitter::PinFloat(), Plain, Diag);
    Plain.DefaultValue = TEXT("0.0");  FK2Emitter::AddVariable(BP, TEXT("AnimTime"),     FK2Emitter::PinFloat(), Plain, Diag);

    // Event dispatcher so SoulAndRabbitManager binds cleanly without cyclic BP dependencies
    FK2Emitter::AddDispatcher(BP, TEXT("OnSoulUsed"), {
        FK2ParamSpec::In(TEXT("SoulActor"), FK2Emitter::PinObject(AActor::StaticClass())),
        FK2ParamSpec::In(TEXT("UserChar"),  FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
    }, Diag);

    // Compile skeleton once so SCS vars, member vars, and dispatcher are visible in skeleton class
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UClass* MathClass = BattleMathBP->GeneratedClass;

    // 1. RefreshSoulVisuals()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshSoulVisuals"), Diag);
        F.DeclareLocal(TEXT("Stencil"), FK2Emitter::PinInt());
        F.Set(TEXT("Stencil"), F.Int(252));
        F.If(F.Var(TEXT("bIsSilverOrGold")), [&] { F.Set(TEXT("Stencil"), F.Int(253)); });
        F.If(F.Var(TEXT("bIsCursedSoul")),   [&] { F.Set(TEXT("Stencil"), F.Int(254)); });

        F.CallOn(F.Var(TEXT("BillboardMesh")), UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), { F.Bool(true) });
        F.CallOn(F.Var(TEXT("BillboardMesh")), UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"),
                 { F.Var(TEXT("Stencil")) });

        // Ensure dynamic material instance exists
        F.If(!F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val NewMID = F.CallOn(F.Var(TEXT("BillboardMesh")), UPrimitiveComponent::StaticClass(),
                                     TEXT("CreateDynamicMaterialInstance"),
                                     { F.Int(0), F.Obj(SubUVMat, UMaterialInterface::StaticClass()) });
            F.Set(TEXT("BillboardMID"), NewMID);
        });

        // Query live DT_DGR_Souls + DT_DGR_Flipbooks for ghost atlas & localized UseText
        FK2Val Found, IconId;
        F.Call(CatalogClass, TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("SoulRowName"))),
            FK2Arg::Out(Found, TEXT("bFound")),
            FK2Arg::Out(IconId, TEXT("IconFlipbookID")),
        });

        F.IfElse(Found, [&] {
            FK2Val FbRow = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { IconId });
            FK2Val FbFound, AtlasPath, Cols, Rows, Frames, Fps;
            F.Call(MathClass, TEXT("GetFlipbookMetadata"), {
                FK2Arg::Named(TEXT("FlipbookRowName"), FbRow),
                FK2Arg::Out(FbFound, TEXT("bFound")),
                FK2Arg::Out(AtlasPath, TEXT("AtlasTexture")),
                FK2Arg::Out(Cols, TEXT("Cols")),
                FK2Arg::Out(Rows, TEXT("Rows")),
                FK2Arg::Out(Frames, TEXT("FrameCount")),
                FK2Arg::Out(Fps, TEXT("FPS")),
            });
            F.If(FbFound, [&] {
                F.Set(TEXT("AnimCols"), Cols);
                F.Set(TEXT("AnimRows"), Rows);
                F.Set(TEXT("AnimFrameCount"), Frames);
                F.Set(TEXT("AnimFPS"), Fps);
                F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
                    FK2Val Tex = F.LoadAsset(AtlasPath, UTexture2D::StaticClass());
                    F.If(Tex.IsValidObj(), [&] {
                        F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                                 TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), Tex });
                    });
                    F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                             TEXT("SetScalarParameterValue"),
                             { F.Name(TEXT("Cols")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Cols }) });
                    F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                             TEXT("SetScalarParameterValue"),
                             { F.Name(TEXT("Rows")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Rows }) });
                    F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                             TEXT("SetScalarParameterValue"), { F.Name(TEXT("MouthEnable")), F.Float(0.0f) });
                    F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                             TEXT("SetScalarParameterValue"), { F.Name(TEXT("Brightness")), F.Float(0.92f) });
                });
            });

            FK2Val SoulName;
            F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
                FK2Arg::Named(TEXT("SoulRowName"), F.Var(TEXT("SoulRowName"))),
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(SoulName, TEXT("SoulName")),
            });
            F.DeclareLocal(TEXT("Label"), FK2Emitter::PinString());
            F.Set(TEXT("Label"), SoulName);
            F.If(F.Var(TEXT("SoulPrice")) > F.Int(0), [&] {
                FK2Val PStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Var(TEXT("SoulPrice")) });
                F.Set(TEXT("Label"), F.Var(TEXT("Label")) + F.Str(TEXT(" (")) + PStr + F.Str(TEXT(")")));
            });
            FK2Val LabelTxt = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { F.Var(TEXT("Label")) });
            F.CallOn(F.Var(TEXT("SoulUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), { LabelTxt });
        }, [&] {
            FK2Val DefPrompt;
            F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
                FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                FK2Arg::Out(DefPrompt, TEXT("SoulDefaultPrompt")),
            });
            FK2Val DefTxt = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { DefPrompt });
            F.CallOn(F.Var(TEXT("SoulUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), { DefTxt });
        });
        F.End();
    }

    // 2. InitSoulActor(InRowName, InPrice, InSpotIndex, bInCursed, bInSilverOrGold)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("InitSoulActor"), Diag, {
            FK2ParamSpec::In(TEXT("InRowName"),       FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("InPrice"),         FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("InSpotIndex"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bInCursed"),       FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("bInSilverOrGold"), FK2Emitter::PinBool()),
        });
        F.Set(TEXT("SoulRowName"),     F.Param(TEXT("InRowName")));
        F.Set(TEXT("SoulPrice"),       F.Param(TEXT("InPrice")));
        F.Set(TEXT("SpotIndex"),       F.Param(TEXT("InSpotIndex")));
        F.Set(TEXT("bIsCursedSoul"),   F.Param(TEXT("bInCursed")));
        F.Set(TEXT("bIsSilverOrGold"), F.Param(TEXT("bInSilverOrGold")));
        F.SelfCall(TEXT("RefreshSoulVisuals"));
        F.End();
    }

    // 3. OnRep handlers
    for (const TCHAR* RepVar : { TEXT("SoulRowName"), TEXT("SoulPrice"), TEXT("bIsCursedSoul"), TEXT("bIsSilverOrGold") }) {
        FK2Builder R = FK2Builder::BeginOnRep(BP, RepVar, Diag);
        R.SelfCall(TEXT("RefreshSoulVisuals"));
        R.End();
    }

    // 4. EventGraph: HandleUsableUsed, ReceiveBeginPlay, ReceiveTick
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleUsableUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        FK2Val HasAuth = Ev.Call(AActor::StaticClass(), TEXT("HasAuthority"));
        Ev.If(HasAuth, [&] {
            Ev.EmitDelegate(TEXT("OnSoulUsed"), { Ev.Self(), Ev.Param(TEXT("User")) });
        });
        Ev.End();
    }
    {
        FK2Builder BP_Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        BP_Ev.BindDelegate(BP_Ev.Var(TEXT("SoulUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleUsableUsed"));
        BP_Ev.SelfCall(TEXT("RefreshSoulVisuals"));
        BP_Ev.End();
    }
    {
        FK2Builder Tk = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        EmitFaceLocalCameraYaw(Tk, TEXT("BillboardPivot"));
        Tk.Set(TEXT("AnimTime"), Tk.Var(TEXT("AnimTime")) + Tk.Param(TEXT("DeltaSeconds")));
        Tk.If(Tk.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val MaxF = Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { Tk.Var(TEXT("AnimFrameCount")), Tk.Int(1) });
            FK2Val Flr = Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"),
                                 { Tk.Var(TEXT("AnimTime")) * Tk.Var(TEXT("AnimFPS")) });
            FK2Val FrameIdx = Flr % MaxF;
            Tk.CallOn(Tk.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                      TEXT("SetScalarParameterValue"),
                      { Tk.Name(TEXT("FrameIndex")), Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { FrameIdx }) });
        });
        Tk.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

UBlueprint* BuildRabbitActorBlueprint(UBlueprint* SoulCatalogBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP in BuildRabbitActorBlueprint");
        return nullptr;
    }
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UStaticMesh* PlaneMesh = DGRBP::RequireAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"), OutErr);
    UMaterialInterface* SubUVMat = DGRBP::RequireAsset<UMaterialInterface>(
        TEXT("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV.M_DGR_FemmeBillboard_SubUV"), OutErr);
    UTexture2D* RabbitTex = DGRBP::RequireAsset<UTexture2D>(
        TEXT("/Game/DGR_Mod/Media/Sprites/Rabbit/T_DGR_GUI_Item_340pxSQ_StuffedAnimal.T_DGR_GUI_Item_340pxSQ_StuffedAnimal"), OutErr);
    UTexture2D* SmokeTex = DGRBP::RequireAsset<UTexture2D>(
        TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_RabbitSmoke_Temp.T_DGR_SubUV_PF_RabbitSmoke_Temp"), OutErr);
    USoundBase* CoinSfx = LoadObject<USoundBase>(
        nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_GainCoins.SW_DGR_GainCoins"));
    if (!PlaneMesh || !SubUVMat || !RabbitTex || !SmokeTex) {
        return nullptr;
    }

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/Core"), TEXT("BP_DGR_RabbitActor"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    USCS_Node* RootNode  = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("Root"));
    USCS_Node* PivotNode = DGRBP::AddSCSComponent(BP, USceneComponent::StaticClass(), TEXT("BillboardPivot"), RootNode);
    USCS_Node* MeshNode  = DGRBP::AddSCSComponent(BP, UStaticMeshComponent::StaticClass(), TEXT("BillboardMesh"), PivotNode);
    USCS_Node* ColNode   = DGRBP::AddSCSComponent(BP, USphereComponent::StaticClass(), TEXT("UseCollider"), RootNode);
    USCS_Node* UsaNode   = DGRBP::AddSCSComponent(BP, UInstantUsable::StaticClass(), TEXT("RabbitUsable"));

    if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(MeshNode->ComponentTemplate)) {
        M->SetStaticMesh(PlaneMesh);
        M->SetMaterial(0, SubUVMat);
        M->SetRelativeLocation(FVector(0.0f, 0.0f, 26.0f));
        M->SetRelativeRotation(MakeBillboardPlaneRotation());
        M->SetRelativeScale3D(FVector(0.48f, 0.48f, 1.0f));
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCastShadow(false);
    }
    if (USphereComponent* SC = Cast<USphereComponent>(ColNode->ComponentTemplate)) {
        SC->SetSphereRadius(45.0f);
        SC->SetRelativeLocation(FVector(0.0f, 0.0f, 26.0f));
        SC->SetCollisionProfileName(TEXT("Useable"));
        SC->SetSimulatePhysics(false);
    }
    if (UInstantUsable* UC = Cast<UInstantUsable>(UsaNode->ComponentTemplate)) {
        UC->SetCanUse(true);
        if (FTextProperty* PT = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) {
            PT->SetPropertyValue_InContainer(UC, FText::FromString(TEXT("Rabbit (+50)")));
        }
        if (FIntProperty* PP = FindFProperty<FIntProperty>(UUsableComponentBase::StaticClass(), TEXT("Priority"))) {
            PP->SetPropertyValue_InContainer(UC, 12);
        }
    }

    FK2VarSpec RepNotify; RepNotify.bReplicated = true; RepNotify.bRepNotify = true;
    FK2VarSpec Plain;
    FK2VarSpec Trans; Trans.bTransient = true;

    FK2Emitter::AddVariable(BP, TEXT("bCollected"),   FK2Emitter::PinBool(),  RepNotify, Diag);
    FK2Emitter::AddVariable(BP, TEXT("BillboardMID"), FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Trans, Diag);
    Plain.DefaultValue = TEXT("0.0");   FK2Emitter::AddVariable(BP, TEXT("SmokeTime"),     FK2Emitter::PinFloat(), Plain, Diag);
    Plain.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(BP, TEXT("bPlayingSmoke"), FK2Emitter::PinBool(),  Plain, Diag);

    FK2Emitter::AddDispatcher(BP, TEXT("OnRabbitUsed"), {
        FK2ParamSpec::In(TEXT("RabbitActor"), FK2Emitter::PinObject(AActor::StaticClass())),
        FK2ParamSpec::In(TEXT("UserChar"),    FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
    }, Diag);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);

    // 1. RefreshLocalizedPrompt(CultureOverride: FString)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshLocalizedPrompt"), Diag, {
            FK2ParamSpec::In(TEXT("CultureOverride"), FK2Emitter::PinString()),
        });
        FK2Val RabPrompt;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Param(TEXT("CultureOverride"))),
            FK2Arg::Out(RabPrompt, TEXT("RabbitUsePrompt")),
        });
        FK2Val Txt = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { RabPrompt });
        F.CallOn(F.Var(TEXT("RabbitUsable")), UUsableComponent::StaticClass(), TEXT("SetUseText"), { Txt });
        F.ExtSet(F.Var(TEXT("RabbitUsable")), UUsableComponent::StaticClass(), TEXT("UseText"), Txt);
        F.End();
    }

    // 2. ApplyRabbitMaterial()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ApplyRabbitMaterial"), Diag);
        F.If(F.Var(TEXT("bCollected")), [&] {
            F.CallOn(F.Var(TEXT("RabbitUsable")), UInstantUsable::StaticClass(), TEXT("SetCanUse"), { F.Bool(false) });
        });
        F.If(!F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            FK2Val NewMID = F.CallOn(F.Var(TEXT("BillboardMesh")), UPrimitiveComponent::StaticClass(),
                                     TEXT("CreateDynamicMaterialInstance"),
                                     { F.Int(0), F.Obj(SubUVMat, UMaterialInterface::StaticClass()) });
            F.Set(TEXT("BillboardMID"), NewMID);
        });
        F.If(F.Var(TEXT("BillboardMID")).IsValidObj(), [&] {
            F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                     TEXT("SetScalarParameterValue"), { F.Name(TEXT("MouthEnable")), F.Float(0.0f) });
            F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                     TEXT("SetScalarParameterValue"), { F.Name(TEXT("Brightness")), F.Float(0.92f) });
            F.IfElse(F.Var(TEXT("bCollected")), [&] {
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), F.Obj(SmokeTex, UTexture2D::StaticClass()) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("Cols")), F.Float(3.0f) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("Rows")), F.Float(2.0f) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("FrameIndex")), F.Float(0.0f) });
                F.Set(TEXT("SmokeTime"), F.Float(0.0f));
                F.Set(TEXT("bPlayingSmoke"), F.Bool(true));
            }, [&] {
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), F.Obj(RabbitTex, UTexture2D::StaticClass()) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("Cols")), F.Float(1.0f) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("Rows")), F.Float(1.0f) });
                F.CallOn(F.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                         TEXT("SetScalarParameterValue"), { F.Name(TEXT("FrameIndex")), F.Float(0.0f) });
            });
        });
        F.End();
    }

    // 2. TriggerCollectVisuals()
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TriggerCollectVisuals"), Diag);
        F.Set(TEXT("bCollected"), F.Bool(true));
        F.SelfCall(TEXT("ApplyRabbitMaterial"));
        if (CoinSfx) {
            FK2Val Loc = F.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
            F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"),
                   { FK2Arg::Named(TEXT("Sound"), F.Obj(CoinSfx, USoundBase::StaticClass())),
                     FK2Arg::Named(TEXT("Location"), Loc) });
        }
        F.End();
    }

    // 3. OnRep_bCollected
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("bCollected"), Diag);
        R.SelfCall(TEXT("ApplyRabbitMaterial"));
        if (CoinSfx) {
            R.If(R.Var(TEXT("bCollected")), [&] {
                FK2Val Loc = R.Call(AActor::StaticClass(), TEXT("GetActorLocation"));
                R.Call(UGameplayStatics::StaticClass(), TEXT("PlaySoundAtLocation"),
                       { FK2Arg::Named(TEXT("Sound"), R.Obj(CoinSfx, USoundBase::StaticClass())),
                         FK2Arg::Named(TEXT("Location"), Loc) });
            });
        }
        R.End();
    }

    // 4. EventGraph: HandleUsableUsed, ReceiveBeginPlay, ReceiveTick
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleUsableUsed"), Diag, {
            FK2ParamSpec::In(TEXT("User"), FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("Key"),  FK2Emitter::PinByte(StaticEnum<EInputKeys>())),
        });
        Ev.IfAnd({
            [&] { return Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")); },
            [&] { return !Ev.Var(TEXT("bCollected")); },
        }, [&] {
            Ev.EmitDelegate(TEXT("OnRabbitUsed"), { Ev.Self(), Ev.Param(TEXT("User")) });
        });
        Ev.End();
    }
    {
        FK2Builder BP_Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        BP_Ev.BindDelegate(BP_Ev.Var(TEXT("RabbitUsable")), UInstantUsable::StaticClass(), TEXT("OnUsedBy"), TEXT("HandleUsableUsed"));
        BP_Ev.SelfCall(TEXT("RefreshLocalizedPrompt"), { FK2Arg::Named(TEXT("CultureOverride"), BP_Ev.Str(TEXT(""))) });
        BP_Ev.SelfCall(TEXT("ApplyRabbitMaterial"));
        BP_Ev.End();
    }
    {
        FK2Builder Tk = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveTick"), Diag);
        EmitFaceLocalCameraYaw(Tk, TEXT("BillboardPivot"));
        Tk.IfAnd({
            [&] { return Tk.Var(TEXT("bPlayingSmoke")); },
            [&] { return Tk.Var(TEXT("BillboardMID")).IsValidObj(); },
        }, [&] {
            Tk.Set(TEXT("SmokeTime"), Tk.Var(TEXT("SmokeTime")) + Tk.Param(TEXT("DeltaSeconds")));
            FK2Val Fr = Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), {
                Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { Tk.Var(TEXT("SmokeTime")) * Tk.Float(12.0f) }),
                Tk.Int(0), Tk.Int(5)
            });
            Tk.CallOn(Tk.Var(TEXT("BillboardMID")), UMaterialInstanceDynamic::StaticClass(),
                      TEXT("SetScalarParameterValue"),
                      { Tk.Name(TEXT("FrameIndex")), Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Fr }) });
            Tk.If(Tk.Var(TEXT("SmokeTime")) >= Tk.Float(0.55f), [&] {
                Tk.Set(TEXT("bPlayingSmoke"), Tk.Bool(false));
                Tk.If(Tk.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
                    Tk.Call(AActor::StaticClass(), TEXT("DestroyActor"));
                });
            });
        });
        Tk.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (AActor* CDO = Cast<AActor>(BP->GeneratedClass->GetDefaultObject())) {
        CDO->SetReplicates(true);
        CDO->bAlwaysRelevant = true;
        CDO->PrimaryActorTick.bCanEverTick = true;
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
