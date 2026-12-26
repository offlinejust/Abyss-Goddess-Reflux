#include "DGRK2PassedOut.h"
#include "K2Builder.h"
#include "../DGRBlueprintBuilder.h"
#include "../DGRBuildFemmeBillboard.h"
#include "../DGRBuildSession5Stubs.h"
#include "../DGRBuildSession7Stubs.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CharacterStateComponent.h"
#include "CommunicationComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "DialogDataAsset.h"
#include "ECharacterState.h"
#include "ESpacerigStartType.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "FSDGameModeSpaceRig.h"
#include "FSDGameState.h"
#include "FSDPlayerController.h"
#include "FadeScreenSubSystem.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PassedOutStateComponent.h"
#include "PlayerCharacter.h"
#include "SpacerigStart.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {
namespace {

UBlueprint* GetOrCreateNativeHoldStub(FString& OutErr) {
    const TCHAR* Path = TEXT("/Game/UI/MainOnscreenHUD/HUD_Hold_Activation.HUD_Hold_Activation");
    if (UBlueprint* Old = LoadObject<UBlueprint>(nullptr, Path)) {
        if (Old->GeneratedClass &&
            Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("SetCountDown"))->FindPropertyByName(TEXT("Finished")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown")) &&
            Old->GeneratedClass->FindFunctionByName(TEXT("CancelCountDown"))->FindPropertyByName(TEXT("HideCountDown"))) {
            return Old;
        }
    }
    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/UI/MainOnscreenHUD"), TEXT("HUD_Hold_Activation"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass());
    if (!BP) { OutErr = TEXT("Native hold activation stub creation failed"); return nullptr; }

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType TextT  = FK2Emitter::PinText();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(BP, TEXT("ActionHeader"), TextT, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("InputText"),    TextT, Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("Icon"),         FK2Emitter::PinObject(UTexture2D::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("IconTint"),     FK2Emitter::PinByte(), { TEXT("5") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("HoldDuration"), FloatT, { TEXT("0.5") }, Diag);
    FK2Emitter::AddVariable(BP, TEXT("CountDownDuration"), FloatT, { TEXT("0.0") }, Diag);
    DGRStubs::AddMulticastDelegateStub(BP, TEXT("OnHoldingFinished"), {});

    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetHolding"), Diag, { FK2ParamSpec::In(TEXT("IsHolding"), BoolT) });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetCountDown"), Diag, {
            FK2ParamSpec::In(TEXT("InTime"), FloatT),
            FK2ParamSpec::In(TEXT("InTotalDuration"), FloatT),
            FK2ParamSpec::Out(TEXT("Finished"), BoolT),
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CancelCountDown"), Diag, {
            FK2ParamSpec::In(TEXT("HideCountDown"), BoolT),
        });
        F.End();
    }
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

} // namespace

// ============================================================================
// 1. /Game/Character/States/BP_PassedOut (parent: UPassedOutStateComponent)
// ============================================================================
UBlueprint* BuildPassedOutBlueprint(UBlueprint* GameManagerBP, FString& OutErr) {
    if (!GameManagerBP || !GameManagerBP->GeneratedClass) {
        OutErr = TEXT("Null GameManagerBP passed to BuildPassedOutBlueprint");
        return nullptr;
    }
    UClass* GMClass = GameManagerBP->GeneratedClass;

    UDialogDataAsset* ReviveShout    = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_Revived"), OutErr);
    UDialogDataAsset* EnterShout     = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_PassingOut"), OutErr);
    UDialogDataAsset* AttentionShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk"), OutErr);
    UDialogDataAsset* WakeCabinShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(TEXT("/Game/Character/Shouts/SpaceRig"), TEXT("Shout_WakingUpInCabin_Drunk"), OutErr);
    UBlueprint* GlassBaseBP = DGRStubsS7::GetOrCreateBarGlassPhysicsBaseStub(OutErr);
    UBlueprint* IJukeboxBP  = DGRStubsS7::GetOrCreateIJukeboxStub(OutErr);
    if (!ReviveShout || !EnterShout || !AttentionShout || !WakeCabinShout || !GlassBaseBP || !IJukeboxBP) return nullptr;
    UClass* GlassBaseClass = GlassBaseBP->GeneratedClass;
    UClass* IJukeboxClass  = IJukeboxBP->GeneratedClass;

    UBlueprint* BP = DGRBP::CreateFreshBlueprint(
        TEXT("/Game/Character/States"), TEXT("BP_PassedOut"), UPassedOutStateComponent::StaticClass());
    if (!BP) { OutErr = TEXT("Failed to create BP_PassedOut"); return nullptr; }

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(BP, TEXT("Start Transform"), FK2Emitter::PinStruct(TBaseStructure<FTransform>::Get()), Plain, Diag);
    FK2Emitter::AddVariable(BP, TEXT("WakeInBed"),       BoolT, { TEXT("false") }, Diag);
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    // Pure function: AllPassedOut() -> bool AllPassedOut
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("AllPassedOut"), Diag, {
            FK2ParamSpec::Out(TEXT("AllPassedOut"), BoolT),
        }, nullptr, NAME_None, FUNC_BlueprintPure);
        F.Set(TEXT("AllPassedOut"), F.Bool(true));
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            FK2Val Chars = F.ExtGet(GS, AFSDGameState::StaticClass(), TEXT("ActivePlayerCharacters"));
            F.ForEach(Chars, [&](const FK2Val&, const FK2Val& Ch) {
                FK2Val St = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCurrentState"));
                FK2Val NotPO = F.Call(UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ByteByte"),
                                      { St, F.Byte((uint8)ECharacterState::PassedOut) });
                F.If(NotPO, [&] {
                    F.Set(TEXT("AllPassedOut"), F.Bool(false));
                    F.Break();
                });
            });
        });
        F.End();
    }

    // BeginFadeToBlack (Client Reliable RPC)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(
            BP, TEXT("BeginFadeToBlack"), Diag, {}, FUNC_Net | FUNC_NetClient | FUNC_NetReliable);
        Ev.Set(TEXT("WakeInBed"), Ev.Bool(true));
        Ev.Call(UFadeScreenSubSystem::StaticClass(), TEXT("FadeScreenToBlack"), {
            FK2Arg::Named(TEXT("FadeTime"),           Ev.Float(2.0f)),
            FK2Arg::Named(TEXT("Delay"),              Ev.Float(0.0f)),
            FK2Arg::Named(TEXT("ResetExistingFades"), Ev.Bool(true)),
            FK2Arg::Named(TEXT("CapFramerate"),       Ev.Bool(false)),
            FK2Arg::Named(TEXT("FadeWorldOnly"),      Ev.Bool(false)),
            FK2Arg::Named(TEXT("ToSpaceRig"),         Ev.Bool(false)),
        });
        Ev.End();
    }

    // Remove Drinking Mugs
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Remove Drinking Mugs"), Diag);
        FK2Val Mugs;
        Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
            FK2Arg::Named(TEXT("ActorClass"), Ev.Cls(GlassBaseClass)),
            FK2Arg::Out(Mugs, TEXT("OutActors")),
        });
        Ev.ForEach(Mugs, [&](const FK2Val&, const FK2Val& Mug) {
            Ev.CallOn(Mug, AActor::StaticClass(), TEXT("K2_DestroyActor"));
        });
        Ev.End();
    }

    // Turn Off Juke Box
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Turn Off Juke Box"), Diag);
        FK2Val Jukes;
        Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsWithInterface"), {
            FK2Arg::Named(TEXT("Interface"), Ev.Cls(IJukeboxClass)),
            FK2Arg::Out(Jukes, TEXT("OutActors")),
        });
        Ev.ForEach(Jukes, [&](const FK2Val&, const FK2Val& Juke) {
            Ev.InterfaceCall(Juke, IJukeboxClass, TEXT("StopJukebox"));
        });
        Ev.End();
    }

    // ExecuteMedBaySequence (Public)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("ExecuteMedBaySequence"), Diag);
        Ev.Set(TEXT("WakeInBed"), Ev.Bool(true));
        FK2Val Auth = Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("HasAuthority"));
        FK2Val Act1 = Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("GetStateActive"));
        Ev.If(Ev.BoolAnd(Auth, Act1), [&] {
            Ev.SelfCall(TEXT("BeginFadeToBlack"));
            Ev.SelfCall(TEXT("Turn Off Juke Box"));
            Ev.Delay(Ev.Float(2.5f));
            FK2Val Act2 = Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("GetStateActive"));
            Ev.If(Act2, [&] {
                Ev.SelfCall(TEXT("Remove Drinking Mugs"));
                FK2Val Ch = Ev.Var(TEXT("Character"));
                Ev.CallOn(Ch, AActor::StaticClass(), TEXT("K2_SetActorTransform"), {
                    FK2Arg::Named(TEXT("NewTransform"), Ev.Var(TEXT("Start Transform"))),
                    FK2Arg::Named(TEXT("bSweep"),       Ev.Bool(false)),
                    FK2Arg::Named(TEXT("bTeleport"),    Ev.Bool(false)),
                });
                Ev.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                    FK2Arg::Named(TEXT("NewState"), Ev.Enum(StaticEnum<ECharacterState>(), (int64)ECharacterState::Walking)),
                });
                FK2Val Comm = Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("CommunicationComponent"));
                Ev.CallOn(Comm, UCommunicationComponent::StaticClass(), TEXT("PlayPitched"), {
                    FK2Arg::Named(TEXT("NewShout"),       Ev.Obj(WakeCabinShout, UDialogDataAsset::StaticClass())),
                    FK2Arg::Named(TEXT("IgnoreCoolDown"), Ev.Bool(false)),
                });
            });
        });
        Ev.End();
    }

    // ReceiveBeginPlay
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UActorComponent::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.Delay(Ev.Float(0.5f));
        FK2Val Ch = Ev.Var(TEXT("Character"));
        Ev.Set(TEXT("Start Transform"), Ev.CallOn(Ch, AActor::StaticClass(), TEXT("GetTransform")));
        FK2Val GM = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameMode"));
        Ev.TryCast(GM, AFSDGameModeSpaceRig::StaticClass(), [&](const FK2Val& SR) {
            FK2Val Ctrl = Ev.CallOn(Ch, APawn::StaticClass(), TEXT("GetController"));
            Ev.TryCast(Ctrl, AFSDPlayerController::StaticClass(), [&](const FK2Val& PC) {
                FK2Val Sp = Ev.CallOn(SR, AFSDGameModeSpaceRig::StaticClass(), TEXT("GetFreeSpawnOfType"), {
                    FK2Arg::Named(TEXT("aType"),       Ev.Enum(StaticEnum<ESpacerigStartType>(), (int64)ESpacerigStartType::Medbay)),
                    FK2Arg::Named(TEXT("AController"), PC),
                });
                Ev.If(Sp.IsValidObj(), [&] {
                    Ev.TryCast(Sp, ASpacerigStart::StaticClass(), [&](const FK2Val& Start) {
                        Ev.Set(TEXT("Start Transform"), Ev.CallOn(Start, AActor::StaticClass(), TEXT("GetTransform")));
                    });
                });
            });
        });
        Ev.End();
    }

    // ReceiveStateEnter
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterStateComponent::StaticClass(), TEXT("ReceiveStateEnter"), Diag);
        Ev.Set(TEXT("WakeInBed"), Ev.Bool(false));
        Ev.If(Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val GMA = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) });
            Ev.TryCast(GMA, GMClass, [&](const FK2Val& GM) {
                Ev.CallOn(GM, GMClass, TEXT("EnforcePassedOutReviveBlock"), {
                    FK2Arg::Named(TEXT("TargetChar"), Ev.Var(TEXT("Character"))),
                });
                Ev.Delay(Ev.Float(0.05f));
                Ev.If(Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("GetStateActive")), [&] {
                    Ev.CallOn(GM, GMClass, TEXT("EnforcePassedOutReviveBlock"), {
                        FK2Arg::Named(TEXT("TargetChar"), Ev.Var(TEXT("Character"))),
                    });
                });
            });
        });
        Ev.End();
    }

    // ReceiveStateExit
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterStateComponent::StaticClass(), TEXT("ReceiveStateExit"), Diag);
        FK2Val IsLoc = Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("IsLocallyControlled"));
        Ev.If(Ev.BoolAnd(IsLoc, Ev.Var(TEXT("WakeInBed"))), [&] {
            Ev.Call(UFadeScreenSubSystem::StaticClass(), TEXT("FadeScreenFromBlack"), {
                FK2Arg::Named(TEXT("FadeTime"),           Ev.Float(2.0f)),
                FK2Arg::Named(TEXT("Delay"),              Ev.Float(0.0f)),
                FK2Arg::Named(TEXT("ResetExistingFades"), Ev.Bool(true)),
                FK2Arg::Named(TEXT("CapFramerate"),       Ev.Bool(false)),
                FK2Arg::Named(TEXT("FadeWorldOnly"),      Ev.Bool(false)),
                FK2Arg::Named(TEXT("ToSpaceRig"),         Ev.Bool(false)),
            });
        });
        Ev.End();
    }

    // ReceiveTeamPassedOut
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UPassedOutStateComponent::StaticClass(), TEXT("ReceiveTeamPassedOut"), Diag);
        auto RunVanilla = [&] {
            Ev.Set(TEXT("WakeInBed"), Ev.Bool(true));
            Ev.If(Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("HasAuthority")), [&] {
                Ev.Delay(Ev.Float(5.0f));
                Ev.SelfCall(TEXT("ExecuteMedBaySequence"));
            });
        };
        FK2Val GMA = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), { Ev.Cls(GMClass) });
        Ev.TryCast(GMA, GMClass, [&](const FK2Val& GM) {
            Ev.IfElse(Ev.ExtGet(GM, GMClass, TEXT("bInDGRGame")), [&] {
                Ev.If(Ev.Call(UCharacterStateComponent::StaticClass(), TEXT("HasAuthority")), [&] {
                    Ev.CallOn(GM, GMClass, TEXT("HandleDGRTeamPassedOut"));
                });
            }, RunVanilla);
        }, RunVanilla);
        Ev.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;

    if (UObject* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr) {
        if (FObjectProperty* P = CastField<FObjectProperty>(UPassedOutStateComponent::StaticClass()->FindPropertyByName(TEXT("ReviveShout"))))
            P->SetObjectPropertyValue_InContainer(CDO, ReviveShout);
        if (FObjectProperty* P = CastField<FObjectProperty>(UCharacterStateComponent::StaticClass()->FindPropertyByName(TEXT("EnterStateShout"))))
            P->SetObjectPropertyValue_InContainer(CDO, EnterShout);
        if (FObjectProperty* P = CastField<FObjectProperty>(UCharacterStateComponent::StaticClass()->FindPropertyByName(TEXT("AttentionShout"))))
            P->SetObjectPropertyValue_InContainer(CDO, AttentionShout);
    }
    if (!DGRBP::CompileAndSaveBlueprint(BP, OutErr)) return nullptr;
    return BP;
}

// ============================================================================
// 2. W_DGR_IronWillHUD (wraps vanilla HUD_Hold_Activation)
// ============================================================================
UWidgetBlueprint* BuildIronWillHUDSkeleton(FString& OutErr) {
    UBlueprint* NativeBP = GetOrCreateNativeHoldStub(OutErr);
    if (!NativeBP) return nullptr;
    UClass* Native = NativeBP->GeneratedClass.Get();

    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_IronWillHUD"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Iron Will wrapper creation failed"); return nullptr; }

    UCanvasPanel* Root = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    WBP->WidgetTree->RootWidget = Root;
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

    UUserWidget* Child = WBP->WidgetTree->ConstructWidget<UUserWidget>(Native, TEXT("NativeIronWill"));
    Child->bIsVariable = true;
    auto SetTextProp = [&](const TCHAR* Name, const FText& Value) {
        if (FTextProperty* P = FindFProperty<FTextProperty>(Native, Name)) P->SetPropertyValue_InContainer(Child, Value);
    };
    SetTextProp(TEXT("ActionHeader"), FText::ChangeKey(TEXT(""), TEXT("8F2D6B9E4B9A8B703961DDBDD306510C"), FText::FromString(TEXT("Iron Will!"))));
    SetTextProp(TEXT("InputText"),    FText::ChangeKey(TEXT(""), TEXT("B106127E44FDA9A109BF0E9C4530D05D"), FText::FromString(TEXT("Hold [Jump]"))));
    if (FByteProperty* P = FindFProperty<FByteProperty>(Native, TEXT("IconTint"))) P->SetPropertyValue_InContainer(Child, 5);
    UObject* Icon = DGRFemme::GetOrCreateVanillaStubAsset(TEXT("/Game/UI/Art/Icons/Icons_KPI_Perks"), TEXT("Icon_Iron_Will"), UTexture2D::StaticClass());
    if (FObjectPropertyBase* P = FindFProperty<FObjectPropertyBase>(Native, TEXT("Icon"))) P->SetObjectPropertyValue_InContainer(Child, Icon);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Child)) {
        S->SetAnchors(FAnchors(0.5f, 0.80f)); S->SetAlignment(FVector2D(0.5f, 0.5f)); S->SetAutoSize(true);
    }

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    FK2Emitter::AddVariable(WBP, TEXT("NativeIronWill"), FK2Emitter::PinObject(Native), Plain, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"),   FK2Emitter::PinObject(AActor::StaticClass()), Plain, Diag);
    for (const TCHAR* N : { TEXT("bCanActivate"), TEXT("bWipeActive"), TEXT("bWasHolding"), TEXT("bActivationSent") })
        FK2Emitter::AddVariable(WBP, N, BoolT, { TEXT("false") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("RemainingLP"),        IntT,   { TEXT("0") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("WipeSecondsDisplay"), FloatT, { TEXT("0.0") }, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("LocalHoldElapsed"),   FloatT, { TEXT("0.0") }, Diag);
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshIronWillState"), Diag, {
            FK2ParamSpec::In(TEXT("bInVisible"),      BoolT),
            FK2ParamSpec::In(TEXT("InRemainingLP"),   IntT),
            FK2ParamSpec::In(TEXT("bWipeActive"),     BoolT),
            FK2ParamSpec::In(TEXT("InWipeRemaining"), FloatT),
        });
        FK2Val Vis  = F.Param(TEXT("bInVisible"));
        FK2Val Wipe = F.Param(TEXT("bWipeActive"));
        F.Set(TEXT("bCanActivate"),       Vis);
        F.Set(TEXT("RemainingLP"),        F.Param(TEXT("InRemainingLP")));
        F.Set(TEXT("bWipeActive"),        Wipe);
        F.Set(TEXT("WipeSecondsDisplay"), F.Param(TEXT("InWipeRemaining")));
        F.If(!Vis, [&] {
            F.Set(TEXT("bActivationSent"),  F.Bool(false));
            F.Set(TEXT("LocalHoldElapsed"), F.Float(0.0f));
            F.Set(TEXT("bWasHolding"),      F.Bool(false));
        });
        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        F.IfElse(F.BoolOr(Vis, Wipe), [&] {
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::SelfHitTestInvisible) });
            F.IfElse(Wipe, [&] {
                FK2Val El = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"),
                                   { F.Float(10.0f) - F.Param(TEXT("InWipeRemaining")), F.Float(0.0f), F.Float(10.0f) });
                F.CallOn(F.Var(TEXT("NativeIronWill")), Native, TEXT("SetCountDown"), {
                    FK2Arg::Named(TEXT("InTime"), El), FK2Arg::Named(TEXT("InTotalDuration"), F.Float(10.0f)),
                });
            }, [&] {
                F.CallOn(F.Var(TEXT("NativeIronWill")), Native, TEXT("CancelCountDown"), {
                    FK2Arg::Named(TEXT("HideCountDown"), F.Bool(true)),
                });
            });
        }, [&] {
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.End();
    }

    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

bool FinalizeIronWillHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) { OutErr = TEXT("Native Iron Will finalize missing assets"); return false; }
    UBlueprint* NativeBP = GetOrCreateNativeHoldStub(OutErr);
    if (!NativeBP) return false;
    UClass* Native      = NativeBP->GeneratedClass.Get();
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    FK2Diag Diag;
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleActivateClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.If(Ev.BoolAnd(Ev.Var(TEXT("bCanActivate")), !Ev.Var(TEXT("bActivationSent"))), [&] {
                Ev.Set(TEXT("bActivationSent"), Ev.Bool(true));
                Ev.CallOn(Br, BridgeClass, TEXT("Server_ActivateIronWill"));
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("NativeIronWill")), Native, TEXT("OnHoldingFinished"), TEXT("HandleActivateClicked"));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        FK2Val PC = Ev.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        Ev.If(PC.IsValidObj(), [&] {
            FK2Val Sp = Ev.CallOn(PC, APlayerController::StaticClass(), TEXT("IsInputKeyDown"), { Ev.Key(TEXT("SpaceBar")) });
            FK2Val Gp = Ev.CallOn(PC, APlayerController::StaticClass(), TEXT("IsInputKeyDown"), { Ev.Key(TEXT("Gamepad_FaceButton_Bottom")) });
            FK2Val Held = Ev.BoolAnd(Ev.BoolOr(Sp, Gp), Ev.BoolAnd(Ev.Var(TEXT("bCanActivate")), !Ev.Var(TEXT("bActivationSent"))));
            Ev.If(Held != Ev.Var(TEXT("bWasHolding")), [&] {
                Ev.Set(TEXT("bWasHolding"), Held);
                Ev.CallOn(Ev.Var(TEXT("NativeIronWill")), Native, TEXT("SetHolding"), { FK2Arg::Named(TEXT("IsHolding"), Held) });
            });
            Ev.IfElse(Held, [&] {
                Ev.Set(TEXT("LocalHoldElapsed"), Ev.Var(TEXT("LocalHoldElapsed")) + Ev.Param(TEXT("InDeltaTime")));
                Ev.If(Ev.Var(TEXT("LocalHoldElapsed")) >= Ev.Float(0.5f), [&] { Ev.SelfCall(TEXT("HandleActivateClicked")); });
            }, [&] {
                Ev.Set(TEXT("LocalHoldElapsed"), Ev.Float(0.0f));
            });
        });
        Ev.End();
    }
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

// ============================================================================
// 3. W_DGR_SurrenderHUD
// ============================================================================
UWidgetBlueprint* BuildSurrenderHUDSkeleton(FString& OutErr) {
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(DGRBP::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SurrenderHUD"),
        UUserWidget::StaticClass(), UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree) { OutErr = TEXT("Failed to create W_DGR_SurrenderHUD"); return nullptr; }

    UFont* NativeFont = Cast<UFont>(DGRFemme::GetOrCreateVanillaStubAsset(
        TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
    auto ApplyFont = [&](UTextBlock* TB, int32 Size) {
        if (!TB || !NativeFont) return;
        FSlateFontInfo FI = TB->Font; FI.FontObject = NativeFont; FI.Size = Size; TB->SetFont(FI);
    };

    UCanvasPanel* RootCanvas = WBP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    RootCanvas->bIsVariable = true; RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WBP->WidgetTree->RootWidget = RootCanvas;

    UBorder* RootBorder = WBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
    RootBorder->bIsVariable = true;
    if (UTexture2D* DlgBoxTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"))) {
        RootBorder->SetBrushFromTexture(DlgBoxTex); RootBorder->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.96f));
    } else {
        RootBorder->SetBrushColor(FLinearColor(0.085f, 0.072f, 0.085f, 0.94f));
    }
    RootBorder->SetPadding(FMargin(14.0f, 10.0f));
    if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(RootBorder)) {
        Slot->SetAnchors(FAnchors(0.5f, 0.87f, 0.5f, 0.87f)); Slot->SetAlignment(FVector2D(0.5f, 0.5f)); Slot->SetSize(FVector2D(320.0f, 92.0f));
    }

    UVerticalBox* VBox = WBP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainVBox"));
    VBox->bIsVariable = true; RootBorder->AddChild(VBox);

    UTextBlock* TxtPrompt = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Prompt"));
    TxtPrompt->bIsVariable = true;
    TxtPrompt->SetText(FText::FromString(TEXT("SURRENDER RUN / СДАТЬСЯ")));
    TxtPrompt->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.72f, 0.30f, 1.0f)));
    ApplyFont(TxtPrompt, 18); VBox->AddChildToVerticalBox(TxtPrompt);

    UButton* BtnSur = WBP->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Surrender"));
    BtnSur->bIsVariable = true; BtnSur->SetBackgroundColor(FLinearColor::White);
    {
        FButtonStyle SStyle = BtnSur->WidgetStyle;
        UTexture2D* BtnNorm = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
        UTexture2D* BtnHov  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
        UTexture2D* BtnPrs  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
        if (BtnNorm && BtnHov && BtnPrs) {
            auto SetB = [](FSlateBrush& B, UTexture2D* T, FLinearColor C) { B.SetResourceObject(T); B.DrawAs = ESlateBrushDrawType::Image; B.TintColor = FSlateColor(C); };
            SetB(SStyle.Normal, BtnNorm, FLinearColor::White); SetB(SStyle.Hovered, BtnHov, FLinearColor::White);
            SetB(SStyle.Pressed, BtnPrs, FLinearColor::White); SetB(SStyle.Disabled, BtnNorm, FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            SStyle.Normal.TintColor  = FSlateColor(FLinearColor(0.14f, 0.12f, 0.14f, 0.98f));
            SStyle.Hovered.TintColor = FSlateColor(FLinearColor(1.00f, 0.00f, 0.353f, 1.0f));
            SStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
        }
        BtnSur->SetStyle(SStyle);
    }
    UTextBlock* TxtBtn = WBP->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_SurrenderBtn"));
    TxtBtn->SetText(FText::FromString(TEXT("СДАТЬСЯ"))); ApplyFont(TxtBtn, 16);
    BtnSur->AddChild(TxtBtn); VBox->AddChildToVerticalBox(BtnSur);

    FK2Diag Diag;
    FK2VarSpec Plain;
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"),        FK2Emitter::PinObject(AActor::StaticClass()), Plain, Diag);
    FK2Emitter::AddVariable(WBP, TEXT("bSurrenderAvailable"), BoolT, { TEXT("false") }, Diag);
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;

    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshSurrenderState"), Diag, {
            FK2ParamSpec::In(TEXT("bInVisible"), BoolT),
        });
        F.Set(TEXT("bSurrenderAvailable"), F.Param(TEXT("bInVisible")));
        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        F.IfElse(F.Param(TEXT("bInVisible")), [&] {
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
        }, [&] {
            F.Call(UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
        });
        F.End();
    }
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return nullptr; }
    if (!DGRBP::CompileAndSaveBlueprint(WBP, OutErr)) return nullptr;
    return WBP;
}

bool FinalizeSurrenderHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) { OutErr = TEXT("Null WBP or BridgeBP in FinalizeSurrenderHUD"); return false; }
    UClass* BridgeClass = BridgeBP->GeneratedClass;
    FK2Diag Diag;
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleSurrenderClicked"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_Surrender"));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        Ev.BindDelegate(Ev.Var(TEXT("Btn_Surrender")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleSurrenderClicked"));
        Ev.End();
    }
    if (Diag.HasErrors()) { OutErr = Diag.FormatSummary(); return false; }
    return DGRBP::CompileAndSaveBlueprint(WBP, OutErr);
}

} // namespace DGRK2
