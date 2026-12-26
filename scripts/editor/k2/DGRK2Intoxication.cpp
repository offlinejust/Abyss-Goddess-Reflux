#include "DGRK2Intoxication.h"

#include "DGRBlueprintBuilder.h"
#include "DGRBuildSession7Stubs.h"
#include "K2Builder.h"

#include "CharacterIntoxicationComponent.h"
#include "CommunicationComponent.h"
#include "Curves/CurveFloat.h"
#include "DialogDataAsset.h"
#include "DrinkableDataAsset.h"
#include "ECharacterState.h"
#include "EDrinkableAlcoholStrength.h"
#include "EPostProcessingType.h"
#include "FSDPostProcessingActor.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "LerpingPercent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NoiseFunctionLibrary.h"
#include "PlayerCharacter.h"

namespace DGRK2 {

UBlueprint* BuildIntoxicationComponentBlueprint(FString& OutErr) {
    UCurveFloat* CurveIntox = DGRStubsS7::GetOrCreateSimpleAssetStub<UCurveFloat>(
        TEXT("/Game/GameElements/Bar"), TEXT("Curve_Intoxication"), OutErr);
    UCurveFloat* CurveVFX = DGRStubsS7::GetOrCreateSimpleAssetStub<UCurveFloat>(
        TEXT("/Game/GameElements/Bar"), TEXT("Curve_Intoxication_VFX"), OutErr);
    UMaterial* PPDrunken = DGRStubsS7::GetOrCreateSimpleAssetStub<UMaterial>(
        TEXT("/Game/Character/Outline"), TEXT("PP_Drunken"), OutErr);
    UDialogDataAsset* DrunkShout = DGRStubsS7::GetOrCreateSimpleAssetStub<UDialogDataAsset>(
        TEXT("/Game/Character/Shouts/SpaceRig/Bar"), TEXT("Shout_BarBeingDrunk_RandomShouts"), OutErr);
    UBlueprint* LibIntoxBP = DGRStubsS7::GetOrCreateLibIntoxicationStub(OutErr);
    UDrinkableDataAsset* SyncDrinkAsset = DGRStubsS7::CreateOrUpdateDGRSyncAlcoholAsset(OutErr);
    if (!CurveIntox || !CurveVFX || !PPDrunken || !DrunkShout || !LibIntoxBP || !LibIntoxBP->GeneratedClass || !SyncDrinkAsset) {
        return nullptr;
    }
    UClass* LibIntoxClass = LibIntoxBP->GeneratedClass;

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/GameElements/Bar"), TEXT("BP_IntoxicationComponent"),
        UCharacterIntoxicationComponent::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    const FEdGraphPinType BoolT  = FK2Emitter::PinBool();
    const FEdGraphPinType IntT   = FK2Emitter::PinInt();
    const FEdGraphPinType FloatT = FK2Emitter::PinFloat();
    const FEdGraphPinType StrT   = FK2Emitter::PinString();
    const FEdGraphPinType NameT  = FK2Emitter::PinName();

    auto AddV = [&](FName N, const FEdGraphPinType& T, const TCHAR* Def, bool bRep = false, bool bRepN = false) {
        FK2VarSpec S; S.DefaultValue = Def; S.bReplicated = bRep; S.bRepNotify = bRepN;
        FK2Emitter::AddVariable(BP, N, T, S, Diag);
    };

    // 17 Vanilla member properties
    AddV(TEXT("Seed"),                         FloatT, TEXT("0.0"));
    AddV(TEXT("DrunkEffectCoolDown"),          FloatT, TEXT("0.0"));
    AddV(TEXT("DrunkenMovementNoiseStrength"), FloatT, TEXT("1.5"));
    AddV(TEXT("DrunkenYawNoiseStrength"),      FloatT, TEXT("0.5"));
    AddV(TEXT("DrunkenPitchNoiseStrength"),    FloatT, TEXT("0.5"));
    AddV(TEXT("IgnoreMovement"),               BoolT,  TEXT("true"));
    AddV(TEXT("IgnoreYaw"),                    BoolT,  TEXT("true"));
    AddV(TEXT("IgnorePitch"),                  BoolT,  TEXT("true"));
    AddV(TEXT("DrunkenEffect"),                FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), TEXT(""));
    AddV(TEXT("EffectID"),                     NameT,  TEXT("DrunkEffect"));
    AddV(TEXT("IntoxicationVisualStrength"),   FloatT, TEXT("0.0"));
    AddV(TEXT("IntoxicationMovementStrength"), FloatT, TEXT("0.0"));
    AddV(TEXT("DrunkenShoutCoolDown"),         FloatT, TEXT("0.0"));
    AddV(TEXT("ShoutCooldownMax"),             FloatT, TEXT("5.0"));
    AddV(TEXT("ShoutCooldownMin"),             FloatT, TEXT("3.0"));
    AddV(TEXT("BeginShoutIntoxicationLimit"),  FloatT, TEXT("0.5"));
    AddV(TEXT("DrunkEffectPushed"),            BoolT,  TEXT("false"));

    // DGR Extension properties
    AddV(TEXT("bIsDGRSyncInProgress"),   BoolT, TEXT("false"));
    AddV(TEXT("bUseDGRSyncOverride"),    BoolT, TEXT("false"));
    AddV(TEXT("OverrideNextAlcoholPct"), IntT,  TEXT("0"));
    AddV(TEXT("bAtDGRCounter"),          BoolT, TEXT("false"), true, true);
    AddV(TEXT("bDGRRoundActive"),        BoolT, TEXT("false"), true, false);
    AddV(TEXT("DGRPlayerAlcoholMax"),    IntT,  TEXT("15"),    true, false);
    AddV(TEXT("DGRLastKnownPct"),        IntT,  TEXT("0"));
    AddV(TEXT("DGRSyncDrinkAsset"),      FK2Emitter::PinObject(UDrinkableDataAsset::StaticClass()), TEXT(""));

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }

    // 1. Pure: MyLerp(Current Value, Target Value, Delta Time) -> Result
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("MyLerp"), Diag, {
            FK2ParamSpec::In(TEXT("Current Value"), FloatT),
            FK2ParamSpec::In(TEXT("Target Value"),  FloatT),
            FK2ParamSpec::In(TEXT("Delta Time"),    FloatT),
        }, &FloatT, TEXT("Result"), FUNC_BlueprintPure);
        F.Return(F.Call(UKismetMathLibrary::StaticClass(), TEXT("FInterpEaseInOut"), {
            FK2Arg::Named(TEXT("A"), F.Param(TEXT("Current Value"))),
            FK2Arg::Named(TEXT("B"), F.Param(TEXT("Target Value"))),
            FK2Arg::Named(TEXT("Alpha"), F.Param(TEXT("Delta Time"))),
            FK2Arg::Named(TEXT("Exponent"), F.Float(2.0f)),
        }));
        F.End();
    }

    // 2. Pure: ToPercentStr(Progress) -> PercentString
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ToPercentStr"), Diag, {
            FK2ParamSpec::In(TEXT("Progress"), FloatT),
        }, &StrT, TEXT("PercentString"), FUNC_BlueprintPure);
        FK2Val Txt = F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_FloatToText"), {
            FK2Arg::Named(TEXT("Value"), F.Param(TEXT("Progress")) * F.Float(100.0f)),
            FK2Arg::Named(TEXT("RoundingMode"), F.Enum(FindObject<UEnum>(ANY_PACKAGE, TEXT("ERoundingMode")), (int64)ERoundingMode::HalfToEven)),
            FK2Arg::Named(TEXT("bAlwaysSign"), F.Bool(false)),
            FK2Arg::Named(TEXT("bUseGrouping"), F.Bool(false)),
            FK2Arg::Named(TEXT("MinimumIntegralDigits"), F.Int(1)),
            FK2Arg::Named(TEXT("MaximumIntegralDigits"), F.Int(324)),
            FK2Arg::Named(TEXT("MinimumFractionalDigits"), F.Int(1)),
            FK2Arg::Named(TEXT("MaximumFractionalDigits"), F.Int(1)),
        });
        F.Return(F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), { Txt }) + F.Str(TEXT("%")));
        F.End();
    }

    // 2b. Pure: GetExactIntoxicationPct() -> Percent: int32
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("GetExactIntoxicationPct"), Diag, {},
                                                 &IntT, TEXT("Percent"), FUNC_BlueprintPure);
        FK2Val TgtByte = F.Field(F.Var(TEXT("IntoxicationPercent")), TEXT("TargetPercent"));
        F.Return(F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_ByteToInt"), { TgtByte }));
        F.End();
    }

    // 3. Override: GetAlcoholPct(Strength) -> int32 (Variant A beer scaling + DGR sync override)
    {
        FK2Builder F = FK2Builder::BeginOverrideFunction(BP, UCharacterIntoxicationComponent::StaticClass(), TEXT("GetAlcoholPct"), Diag);
        F.DeclareLocal(TEXT("Ret"), IntT);
        F.IfElse(F.Var(TEXT("bUseDGRSyncOverride")), [&] {
            F.Set(TEXT("Ret"), F.Var(TEXT("OverrideNextAlcoholPct")));
        }, [&] {
            FK2Val BasePct;
            F.Call(LibIntoxClass, TEXT("GetAlcoholStrengthPct"), {
                FK2Arg::Named(TEXT("Strength"),  F.Param(TEXT("Strength"))),
                FK2Arg::Named(TEXT("Character"), F.Var(TEXT("Character"))),
                FK2Arg::Out(BasePct, TEXT("Percent")),
            });
            FK2Val EffMax = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Var(TEXT("DGRPlayerAlcoholMax")), F.Int(1) });
            FK2Val IsNonAlc = F.Param(TEXT("Strength")) == F.Enum(StaticEnum<EDrinkableAlcoholStrength>(), 0);
            FK2Val RawOrBase = F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanOR"), { IsNonAlc, EffMax == F.Int(15) });
            FK2Val BaseF = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { BasePct });
            FK2Val MaxF  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { EffMax });
            FK2Val Scaled = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { BaseF * (F.Float(15.0f) / MaxF) });
            F.Set(TEXT("Ret"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
                FK2Arg::Named(TEXT("A"), BasePct), FK2Arg::Named(TEXT("B"), Scaled), FK2Arg::Named(TEXT("bPickA"), RawOrBase),
            }));
        });
        F.Return(F.Var(TEXT("Ret")));
        F.End();
    }

    // 4. EventGraph custom events (Push Effects, Pop Effects, Lerp Movement Stength, Lerp Post Process Strength)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Push Effects"), Diag);
        UEnum* PPEnum = StaticEnum<EPostProcessingType>();
        Ev.Call(AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), {
            FK2Arg::Named(TEXT("Type"),     Ev.Enum(PPEnum, (int64)EPostProcessingType::GameWorld)),
            FK2Arg::Named(TEXT("Material"), Ev.Obj(PPDrunken, UMaterialInterface::StaticClass())),
            FK2Arg::Named(TEXT("InWeight"), Ev.Float(1.0f)),
            FK2Arg::Named(TEXT("InID"),     Ev.Var(TEXT("EffectID"))),
        });
        FK2Val MID = Ev.Call(AFSDPostProcessingActor::StaticClass(), TEXT("ApplyPostProcessingMaterial"), {
            FK2Arg::Named(TEXT("Type"),     Ev.Enum(PPEnum, (int64)EPostProcessingType::CharacterSelector)),
            FK2Arg::Named(TEXT("Material"), Ev.Obj(PPDrunken, UMaterialInterface::StaticClass())),
            FK2Arg::Named(TEXT("InWeight"), Ev.Float(1.0f)),
            FK2Arg::Named(TEXT("InID"),     Ev.Var(TEXT("EffectID"))),
        });
        Ev.Set(TEXT("DrunkenEffect"), MID);
        Ev.Set(TEXT("DrunkEffectPushed"), Ev.Bool(true));
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Pop Effects"), Diag, {
            FK2ParamSpec::In(TEXT("DebugReason"), StrT),
        });
        Ev.Call(AFSDPostProcessingActor::StaticClass(), TEXT("UnapplyPostProcessingBlendablesByID"), {
            FK2Arg::Named(TEXT("InID"), Ev.Var(TEXT("EffectID"))),
        });
        Ev.Set(TEXT("DrunkEffectPushed"), Ev.Bool(false));
        Ev.End();
    }

    // 5. Function: SetPostProcessStrength(NewStrength)
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetPostProcessStrength"), Diag, {
            FK2ParamSpec::In(TEXT("NewStrength"), FloatT),
        });
        FK2Val Clmp = F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { F.Param(TEXT("NewStrength")), F.Float(0.0f), F.Float(1.0f) });
        F.If(Clmp != F.Var(TEXT("IntoxicationVisualStrength")), [&] {
            F.IfElse(F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"),
                            { F.Param(TEXT("NewStrength")) > F.Float(0.0f), F.Var(TEXT("IntoxicationVisualStrength")) <= F.Float(0.0f) }), [&] {
                F.SelfCall(TEXT("Push Effects"));
            }, [&] {
                F.If(F.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"),
                            { F.Var(TEXT("IntoxicationVisualStrength")) > F.Float(0.0f), F.Param(TEXT("NewStrength")) <= F.Float(0.0f) }), [&] {
                    F.SelfCall(TEXT("Pop Effects"), { FK2Arg::Named(TEXT("DebugReason"), F.Str(TEXT("Visual Strength == 0"))) });
                });
            });
            F.Set(TEXT("IntoxicationVisualStrength"), F.Param(TEXT("NewStrength")));
            F.If(F.Var(TEXT("DrunkenEffect")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("DrunkenEffect")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                    FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("Power"))),
                    FK2Arg::Named(TEXT("Value"),         F.Var(TEXT("IntoxicationVisualStrength"))),
                });
            });
        });
        F.End();
    }

    // 6. Remaining EventGraph events (Lerp*, DrunkBegin/End/PassOut/Tick, BeginPlay, HandleDGRIntoxicationChanged)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Lerp Movement Stength"), Diag, { FK2ParamSpec::In(TEXT("DeltaTime"), FloatT) });
        FK2Val MapM = Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("GetIntoxicationProgressMapped"),
                              { FK2Arg::Named(TEXT("Curve"), Ev.Obj(CurveIntox, UCurveFloat::StaticClass())) });
        FK2Val OutM;
        Ev.SelfCall(TEXT("MyLerp"), {
            FK2Arg::Named(TEXT("Current Value"), Ev.Var(TEXT("IntoxicationMovementStrength"))),
            FK2Arg::Named(TEXT("Target Value"),  MapM),
            FK2Arg::Named(TEXT("Delta Time"),    Ev.Param(TEXT("DeltaTime")) * Ev.Float(10.0f)),
            FK2Arg::Out(OutM, TEXT("Result")),
        });
        Ev.Set(TEXT("IntoxicationMovementStrength"), OutM);
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Lerp Post Process Strength"), Diag, { FK2ParamSpec::In(TEXT("DeltaTime"), FloatT) });
        FK2Val MapV = Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("GetIntoxicationProgressMapped"),
                              { FK2Arg::Named(TEXT("Curve"), Ev.Obj(CurveVFX, UCurveFloat::StaticClass())) });
        FK2Val OutV;
        Ev.SelfCall(TEXT("MyLerp"), {
            FK2Arg::Named(TEXT("Current Value"), Ev.Var(TEXT("IntoxicationVisualStrength"))),
            FK2Arg::Named(TEXT("Target Value"),  MapV),
            FK2Arg::Named(TEXT("Delta Time"),    Ev.Param(TEXT("DeltaTime")) * Ev.Float(10.0f)),
            FK2Arg::Out(OutV, TEXT("Result")),
        });
        Ev.SelfCall(TEXT("SetPostProcessStrength"), { FK2Arg::Named(TEXT("NewStrength"), OutV) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkBegin"), Diag);
        Ev.If(Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("IsLocallyControlled")), [&] {
            Ev.SelfCall(TEXT("SetPostProcessStrength"), { FK2Arg::Named(TEXT("NewStrength"), Ev.Float(0.0f)) });
            Ev.Set(TEXT("IntoxicationMovementStrength"), Ev.Float(0.0f));
            Ev.Set(TEXT("Seed"), Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), { Ev.Float(0.0f), Ev.Float(100000.0f) }));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkEnd"), Diag);
        Ev.If(Ev.Var(TEXT("DrunkEffectPushed")), [&] {
            Ev.SelfCall(TEXT("SetPostProcessStrength"), { FK2Arg::Named(TEXT("NewStrength"), Ev.Float(0.0f)) });
            Ev.Set(TEXT("IntoxicationMovementStrength"), Ev.Float(0.0f));
            Ev.SelfCall(TEXT("Pop Effects"), { FK2Arg::Named(TEXT("DebugReason"), Ev.Str(TEXT("Drunk State Ended"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceivePassOutDrunk"), Diag);
        Ev.If(Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("HasAuthority")), [&] {
            Ev.Delay(Ev.Float(5.0f));
            Ev.IfAnd({
                [&] { return Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("IsPassOutDrunk")); },
                [&] { return Ev.Var(TEXT("Character")).IsValidObj(); },
            }, [&] {
                Ev.CallOn(Ev.Var(TEXT("Character")), APlayerCharacter::StaticClass(), TEXT("ChangeState"), {
                    FK2Arg::Named(TEXT("NewState"), Ev.Enum(StaticEnum<ECharacterState>(), (int64)ECharacterState::PassedOut)),
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UCharacterIntoxicationComponent::StaticClass(), TEXT("ReceiveDrunkTick"), Diag);
        Ev.If(Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("IsLocallyControlled")), [&] {
            Ev.SelfCall(TEXT("Lerp Movement Stength"),      { FK2Arg::Named(TEXT("DeltaTime"), Ev.Param(TEXT("DeltaTime"))) });
            Ev.SelfCall(TEXT("Lerp Post Process Strength"), { FK2Arg::Named(TEXT("DeltaTime"), Ev.Param(TEXT("DeltaTime"))) });
            FK2Val Wdt = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetWorldDeltaSeconds"));
            Ev.Set(TEXT("DrunkEffectCoolDown"), Ev.Var(TEXT("DrunkEffectCoolDown")) - Wdt);
            Ev.If(Ev.Var(TEXT("DrunkEffectCoolDown")) <= Ev.Float(0.0f), [&] {
                FK2Val Ch = Ev.Var(TEXT("Character"));
                FK2Val MS = Ev.Var(TEXT("IntoxicationMovementStrength"));
                FK2Val TD = Ev.Var(TEXT("TimeDrunk"));
                FK2Val Sd = Ev.Var(TEXT("Seed"));
                // Movement sway
                Ev.IfAnd({ [&] { return !Ev.Var(TEXT("IgnoreMovement")); }, [&] { return Ch.IsValidObj(); },
                           [&] { return Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("CanMove")); } }, [&] {
                    Ev.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("ForceIsPressingMovementInputKey"));
                    FK2Val Pow2 = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), { MS, Ev.Float(2.0f) });
                    FK2Val N = Ev.Call(UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), { Sd, TD * Ev.Float(0.4f) });
                    FK2Val Scale = N * Pow2 * Ev.Var(TEXT("DrunkenMovementNoiseStrength"));
                    Ev.CallOn(Ch, APawn::StaticClass(), TEXT("AddMovementInput"), {
                        FK2Arg::Named(TEXT("WorldDirection"), Ev.CallOn(Ch, AActor::StaticClass(), TEXT("GetActorRightVector"))),
                        FK2Arg::Named(TEXT("ScaleValue"), Scale), FK2Arg::Named(TEXT("bForce"), Ev.Bool(true)),
                    });
                    Ev.CallOn(Ch, APawn::StaticClass(), TEXT("AddMovementInput"), {
                        FK2Arg::Named(TEXT("WorldDirection"), Ev.CallOn(Ch, AActor::StaticClass(), TEXT("GetActorForwardVector"))),
                        FK2Arg::Named(TEXT("ScaleValue"), Scale), FK2Arg::Named(TEXT("bForce"), Ev.Bool(true)),
                    });
                });
                // Yaw sway
                Ev.IfAnd({ [&] { return !Ev.Var(TEXT("IgnoreYaw")); }, [&] { return Ch.IsValidObj(); },
                           [&] { return Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("CanAim")); } }, [&] {
                    FK2Val Pow2 = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), { MS, Ev.Float(2.0f) });
                    FK2Val N = Ev.Call(UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), { Sd * Ev.Float(0.9f), TD * Ev.Float(0.1f) });
                    Ev.CallOn(Ch, APawn::StaticClass(), TEXT("AddControllerYawInput"), { N * Pow2 * Ev.Var(TEXT("DrunkenYawNoiseStrength")) });
                });
                // Pitch sway
                Ev.IfAnd({ [&] { return !Ev.Var(TEXT("IgnorePitch")); }, [&] { return Ch.IsValidObj(); },
                           [&] { return Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("CanAim")); } }, [&] {
                    FK2Val Pow3 = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), { MS, Ev.Float(3.0f) });
                    FK2Val N = Ev.Call(UNoiseFunctionLibrary::StaticClass(), TEXT("Noise2D"), { Sd * Ev.Float(0.8f), TD * Ev.Float(0.5f) });
                    Ev.CallOn(Ch, APawn::StaticClass(), TEXT("AddControllerPitchInput"), { N * Pow3 * Ev.Var(TEXT("DrunkenPitchNoiseStrength")) });
                });
                // Shouts
                Ev.IfAnd({ [&] { return MS > Ev.Var(TEXT("BeginShoutIntoxicationLimit")); },
                           [&] { return !Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("IsPassOutDrunk")); } }, [&] {
                    Ev.Set(TEXT("DrunkenShoutCoolDown"), Ev.Var(TEXT("DrunkenShoutCoolDown")) - Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetWorldDeltaSeconds")));
                    Ev.IfAnd({ [&] { return Ev.Var(TEXT("DrunkenShoutCoolDown")) < Ev.Float(0.0f); }, [&] { return Ch.IsValidObj(); } }, [&] {
                        FK2Val Comm = Ev.ExtGet(Ch, APlayerCharacter::StaticClass(), TEXT("CommunicationComponent"));
                        Ev.If(Comm.IsValidObj(), [&] {
                            Ev.CallOn(Comm, UCommunicationComponent::StaticClass(), TEXT("ShoutCustom"),
                                      { FK2Arg::Named(TEXT("NewShout"), Ev.Obj(DrunkShout, UDialogDataAsset::StaticClass())) });
                        });
                        Ev.Set(TEXT("DrunkenShoutCoolDown"), Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"),
                                                                     { Ev.Var(TEXT("ShoutCooldownMin")), Ev.Var(TEXT("ShoutCooldownMax")) }));
                    });
                });
                // Cooldown randomizer
                FK2Val Lim = Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), { Ev.Float(-2.0f), Ev.Float(-4.0f) });
                Ev.If(Ev.Var(TEXT("DrunkEffectCoolDown")) <= Lim, [&] {
                    Ev.Set(TEXT("DrunkEffectCoolDown"), Ev.Float(0.0f));
                    Ev.IfElse(Ev.Var(TEXT("bAtDGRCounter")), [&] {
                        Ev.Set(TEXT("IgnoreMovement"), Ev.Bool(true));
                        Ev.Set(TEXT("IgnorePitch"),    Ev.Bool(false));
                        Ev.Set(TEXT("IgnoreYaw"),      Ev.Bool(false));
                    }, [&] {
                        Ev.Set(TEXT("IgnoreMovement"), Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomBoolWithWeight"), { Ev.Float(0.5f) }));
                        Ev.Set(TEXT("IgnorePitch"),    Ev.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomBoolWithWeight"), { Ev.Float(0.5f) }));
                        Ev.Set(TEXT("IgnoreYaw"),      Ev.Bool(false));
                    });
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("HandleDGRIntoxicationChanged"), Diag, {
            FK2ParamSpec::In(TEXT("Player"),   FK2Emitter::PinObject(APlayerCharacter::StaticClass())),
            FK2ParamSpec::In(TEXT("Progress"), FloatT),
        });
        FK2Val NewPct;
        Ev.SelfCall(TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(NewPct, TEXT("Percent")) });
        FK2Val Diff = Ev.Var(TEXT("DGRLastKnownPct")) - NewPct;
        Ev.IfAnd({
            [&] { return Ev.Var(TEXT("bAtDGRCounter")); },
            [&] { return !Ev.Var(TEXT("bIsDGRSyncInProgress")); },
            [&] { return NewPct > Ev.Int(0); },
            [&] { return Diff == Ev.Int(1); },
        }, [&] {
            Ev.Set(TEXT("bIsDGRSyncInProgress"),   Ev.Bool(true));
            Ev.Set(TEXT("bUseDGRSyncOverride"),    Ev.Bool(true));
            Ev.Set(TEXT("OverrideNextAlcoholPct"), Ev.Int(1));
            Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), { Ev.Var(TEXT("DGRSyncDrinkAsset")) });
            Ev.Set(TEXT("bUseDGRSyncOverride"),    Ev.Bool(false));
            Ev.Set(TEXT("bIsDGRSyncInProgress"),   Ev.Bool(false));
        }, [&] {
            Ev.IfAnd({
                [&] { return !Ev.Var(TEXT("bIsDGRSyncInProgress")); },
                [&] { return Ev.Var(TEXT("bDGRRoundActive")); },
                [&] { return Ev.Var(TEXT("DGRLastKnownPct")) > Ev.Int(0); },
                [&] { return Ev.Var(TEXT("DGRLastKnownPct")) < Ev.Int(100); },
                [&] { return Diff > Ev.Int(1); },
            }, [&] {
                Ev.Set(TEXT("bIsDGRSyncInProgress"),   Ev.Bool(true));
                Ev.Set(TEXT("bUseDGRSyncOverride"),    Ev.Bool(true));
                Ev.Set(TEXT("OverrideNextAlcoholPct"), Diff);
                Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), { Ev.Var(TEXT("DGRSyncDrinkAsset")) });
                Ev.Set(TEXT("bUseDGRSyncOverride"),    Ev.Bool(false));
                Ev.Set(TEXT("bIsDGRSyncInProgress"),   Ev.Bool(false));
            }, [&] {
                Ev.Set(TEXT("DGRLastKnownPct"), NewPct);
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, UActorComponent::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.If(Ev.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("HasAuthority")), [&] {
            Ev.BindDelegate(Ev.Self(), UCharacterIntoxicationComponent::StaticClass(),
                            TEXT("OnIntoxicationChanged"), TEXT("HandleDGRIntoxicationChanged"));
        });
        Ev.End();
    }

    // 7. OnRep_bAtDGRCounter, SetDGRCounterMode, SetDGRRoundActive, SyncDGRAlcohol, CalcSyncedCurrentAlcohol, SetDGRBaseAlcoholMax, ClampNonCombatAlcoholReduction
    {
        FK2Builder R = FK2Builder::BeginOnRep(BP, TEXT("bAtDGRCounter"), Diag);
        R.IfElse(R.Var(TEXT("bAtDGRCounter")), [&] {
            R.Set(TEXT("IgnoreMovement"),              R.Bool(true));
            R.Set(TEXT("IgnoreYaw"),                   R.Bool(false));
            R.Set(TEXT("IgnorePitch"),                 R.Bool(false));
            R.Set(TEXT("DrunkenYawNoiseStrength"),     R.Float(0.125f));
            R.Set(TEXT("DrunkenPitchNoiseStrength"),   R.Float(0.125f));
            R.Set(TEXT("BeginShoutIntoxicationLimit"), R.Float(2.0f));
        }, [&] {
            R.Set(TEXT("IgnoreMovement"),              R.Bool(false));
            R.Set(TEXT("DrunkenYawNoiseStrength"),     R.Float(0.5f));
            R.Set(TEXT("DrunkenPitchNoiseStrength"),   R.Float(0.5f));
            R.Set(TEXT("BeginShoutIntoxicationLimit"), R.Float(0.5f));
        });
        R.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDGRCounterMode"), Diag, { FK2ParamSpec::In(TEXT("bInAtCounter"), BoolT) });
        F.Set(TEXT("bAtDGRCounter"), F.Param(TEXT("bInAtCounter")));
        F.SelfCall(TEXT("OnRep_bAtDGRCounter"));
        FK2Val Pct; F.SelfCall(TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(Pct, TEXT("Percent")) });
        F.Set(TEXT("DGRLastKnownPct"), Pct);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDGRRoundActive"), Diag, { FK2ParamSpec::In(TEXT("bInActive"), BoolT) });
        F.Set(TEXT("bDGRRoundActive"), F.Param(TEXT("bInActive")));
        FK2Val Pct; F.SelfCall(TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(Pct, TEXT("Percent")) });
        F.Set(TEXT("DGRLastKnownPct"), Pct);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SyncDGRAlcohol"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("AlcoholMax"),     IntT),
            FK2ParamSpec::In(TEXT("bIsBust"),        BoolT),
        }, &IntT, TEXT("AppliedTargetPct"));
        FK2Val EffMax = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("AlcoholMax")), F.Int(1) });
        FK2Val AlcF   = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { F.Param(TEXT("CurrentAlcohol")) });
        FK2Val MaxF   = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { EffMax });
        FK2Val RawPct = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), {
            F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { (AlcF / MaxF) * F.Float(100.0f) }), F.Int(0), F.Int(99),
        });
        FK2Val Tgt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
            FK2Arg::Named(TEXT("A"), F.Int(100)), FK2Arg::Named(TEXT("B"), RawPct), FK2Arg::Named(TEXT("bPickA"), F.Param(TEXT("bIsBust"))),
        });
        F.DeclareLocal(TEXT("TgtPct"), IntT); F.Set(TEXT("TgtPct"), Tgt);
        F.Set(TEXT("DGRLastKnownPct"), F.Var(TEXT("TgtPct")));
        FK2Val CurPct; F.SelfCall(TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(CurPct, TEXT("Percent")) });
        FK2Val Delta = F.Var(TEXT("TgtPct")) - CurPct;
        F.If(Delta != F.Int(0), [&] {
            F.Set(TEXT("bIsDGRSyncInProgress"),   F.Bool(true));
            F.Set(TEXT("bUseDGRSyncOverride"),    F.Bool(true));
            F.Set(TEXT("OverrideNextAlcoholPct"), Delta);
            F.Call(UCharacterIntoxicationComponent::StaticClass(), TEXT("Consume"), { F.Var(TEXT("DGRSyncDrinkAsset")) });
            F.Set(TEXT("bUseDGRSyncOverride"),    F.Bool(false));
            F.Set(TEXT("bIsDGRSyncInProgress"),   F.Bool(false));
        });
        F.Return(F.Var(TEXT("TgtPct")));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CalcSyncedCurrentAlcohol"), Diag, {
            FK2ParamSpec::In(TEXT("AlcoholMax"), IntT),
        }, &IntT, TEXT("CurrentAlcohol"), FUNC_BlueprintPure);
        FK2Val EffMax = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("AlcoholMax")), F.Int(1) });
        FK2Val Pct; F.SelfCall(TEXT("GetExactIntoxicationPct"), { FK2Arg::Out(Pct, TEXT("Percent")) });
        FK2Val Rnd = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), {
            (F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Pct }) / F.Float(100.0f)) *
            F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { EffMax }),
        });
        FK2Val SafeCap = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { EffMax - F.Int(1), F.Int(0) });
        FK2Val Upper = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
            FK2Arg::Named(TEXT("A"), SafeCap), FK2Arg::Named(TEXT("B"), EffMax), FK2Arg::Named(TEXT("bPickA"), Pct < F.Int(100)),
        });
        F.Return(F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { Rnd, F.Int(0), Upper }));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("SetDGRBaseAlcoholMax"), Diag, { FK2ParamSpec::In(TEXT("BaseAlcoholMax"), IntT) });
        F.Set(TEXT("DGRPlayerAlcoholMax"), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("BaseAlcoholMax")), F.Int(1) }));
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ClampNonCombatAlcoholReduction"), Diag, {
            FK2ParamSpec::In(TEXT("CurrentAlcohol"), IntT),
            FK2ParamSpec::In(TEXT("NewAlcoholMax"),  IntT),
        }, &IntT, TEXT("ClampedAlcohol"), FUNC_BlueprintPure);
        FK2Val EffMax  = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("NewAlcoholMax")), F.Int(1) });
        FK2Val SafeAlc = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Param(TEXT("CurrentAlcohol")), F.Int(0) });
        FK2Val Cap99   = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), {
            F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), {
                F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { EffMax }) * F.Float(0.99f),
            }), F.Int(0),
        });
        FK2Val Clmp = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { SafeAlc, Cap99 });
        F.Return(F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
            FK2Arg::Named(TEXT("A"), Clmp), FK2Arg::Named(TEXT("B"), SafeAlc), FK2Arg::Named(TEXT("bPickA"), SafeAlc >= EffMax),
        }));
        F.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    if (UObject* CDO = BP->GeneratedClass ? BP->GeneratedClass->GetDefaultObject() : nullptr) {
        if (FObjectProperty* DrinkProp = CastField<FObjectProperty>(BP->GeneratedClass->FindPropertyByName(TEXT("DGRSyncDrinkAsset")))) {
            DrinkProp->SetObjectPropertyValue_InContainer(CDO, SyncDrinkAsset);
        }
        if (FStructProperty* CdProp = CastField<FStructProperty>(UCharacterIntoxicationComponent::StaticClass()->FindPropertyByName(TEXT("SoberingUpCoolDown")))) {
            void* StructPtr = CdProp->ContainerPtrToValuePtr<void>(CDO);
            if (FFloatProperty* DurProp = CastField<FFloatProperty>(CdProp->Struct->FindPropertyByName(TEXT("CountDownDuration")))) {
                DurProp->SetPropertyValue_InContainer(StructPtr, 24.0f);
            }
        }
        if (FBoolProperty* RepProp = CastField<FBoolProperty>(UActorComponent::StaticClass()->FindPropertyByName(TEXT("bReplicates")))) {
            RepProp->SetPropertyValue_InContainer(CDO, true);
        }
    }
    if (!FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return BP;
}

} // namespace DGRK2
