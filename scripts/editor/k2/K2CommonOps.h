#pragma once

#include "K2Builder.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"
#include "Styling/SlateColor.h"

namespace DGRK2 {
namespace K2Ops {

// ============================================================================
// Selection & Math
// ============================================================================
inline FK2Val SelectInt(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), IfTrue),
        FK2Arg::Named(TEXT("B"), IfFalse),
        FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val SelectFloat(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), IfTrue),
        FK2Arg::Named(TEXT("B"), IfFalse),
        FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val SelectString(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), IfTrue),
        FK2Arg::Named(TEXT("B"), IfFalse),
        FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val SelectColor(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), {
        FK2Arg::Named(TEXT("A"), IfTrue),
        FK2Arg::Named(TEXT("B"), IfFalse),
        FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val SelectVector(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectVector"), {
        FK2Arg::Named(TEXT("A"), IfTrue),
        FK2Arg::Named(TEXT("B"), IfFalse),
        FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val ClampInt(FK2Builder& F, const FK2Val& Value, const FK2Val& MinVal, const FK2Val& MaxVal) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), { Value, MinVal, MaxVal });
}

inline FK2Val ClampFloat(FK2Builder& F, const FK2Val& Value, const FK2Val& MinVal, const FK2Val& MaxVal) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FClamp"), { Value, MinVal, MaxVal });
}

inline FK2Val MinInt(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), { A, B });
}

inline FK2Val MaxInt(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { A, B });
}

inline FK2Val FMin(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMin"), { A, B });
}

inline FK2Val FMax(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), { A, B });
}

inline FK2Val FloorFloat(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { Value });
}

inline FK2Val RoundFloat(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), { Value });
}

inline FK2Val TruncFloat(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("FTrunc"), { Value });
}

inline FK2Val RandomIntInRange(FK2Builder& F, const FK2Val& MinVal, const FK2Val& MaxVal) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomIntegerInRange"), { MinVal, MaxVal });
}

inline FK2Val RandomFloatInRange(FK2Builder& F, const FK2Val& MinVal, const FK2Val& MaxVal) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("RandomFloatInRange"), { MinVal, MaxVal });
}

// ============================================================================
// Conversions & Strings
// ============================================================================
inline FK2Val IntToFloat(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Value });
}

inline FK2Val IntToString(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { Value });
}

inline FK2Val FloatToString(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_FloatToString"), { Value });
}

inline FK2Val StringToInt(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToInt"), { Value });
}

inline FK2Val StringToFloat(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToFloat"), { Value });
}

inline FK2Val StringToName(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { Value });
}

inline FK2Val NameToString(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_NameToString"), { Value });
}

inline FK2Val StringToText(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Value });
}

inline FK2Val TextToString(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), { Value });
}

inline FK2Val StringLength(FK2Builder& F, const FK2Val& Value) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Value });
}

inline FK2Val StringEqualsIgnoreCase(FK2Builder& F, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StriStri"), { A, B });
}

inline FK2Val StringContains(FK2Builder& F, const FK2Val& SearchIn, const FK2Val& Substring,
                             bool bUseCase = false, bool bSearchFromEnd = false) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Contains"), {
        FK2Arg::Named(TEXT("SearchIn"), SearchIn),
        FK2Arg::Named(TEXT("Substring"), Substring),
        FK2Arg::Named(TEXT("bUseCase"), F.Bool(bUseCase)),
        FK2Arg::Named(TEXT("bSearchFromEnd"), F.Bool(bSearchFromEnd)),
    });
}

inline FK2Val StringSplit(FK2Builder& F, const FK2Val& Source, const TCHAR* Delim,
                          FK2Val& OutLeft, FK2Val& OutRight) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Split"), {
        FK2Arg::Named(TEXT("SourceString"), Source),
        FK2Arg::Named(TEXT("InStr"), F.Str(Delim)),
        FK2Arg::Out(OutLeft, TEXT("LeftS")),
        FK2Arg::Out(OutRight, TEXT("RightS")),
    });
}

inline FK2Val StringSubstring(FK2Builder& F, const FK2Val& Source, const FK2Val& StartIdx, const FK2Val& Length) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("GetSubstring"), { Source, StartIdx, Length });
}

inline FK2Val ParseIntoArray(FK2Builder& F, const FK2Val& Source, const TCHAR* Delim, bool bCullEmpty = true) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"), {
        FK2Arg::Named(TEXT("SourceString"), Source),
        FK2Arg::Named(TEXT("Delimiter"), F.Str(Delim)),
        FK2Arg::Named(TEXT("CullEmptyStrings"), F.Bool(bCullEmpty)),
    });
}

inline FK2Val JoinStringArray(FK2Builder& F, const FK2Val& SourceArray, const TCHAR* Separator) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("JoinStringArray"), {
        FK2Arg::Named(TEXT("SourceArray"), SourceArray),
        FK2Arg::Named(TEXT("Separator"), F.Str(Separator)),
    });
}

inline FK2Val MakeZeroPaddedRowName(FK2Builder& F, const TCHAR* Prefix, const FK2Val& IdVal) {
    FK2Val Pad = SelectString(F, IdVal < 10, F.Str(TEXT("000")),
        SelectString(F, IdVal < 100, F.Str(TEXT("00")),
            SelectString(F, IdVal < 1000, F.Str(TEXT("0")), F.Str(TEXT("")))));
    return StringToName(F, F.Str(Prefix) + Pad + IntToString(F, IdVal));
}

inline FK2Val ExtractIdAfter(FK2Builder& F, const FK2Val& Source, const TCHAR* Marker) {
    FK2Val Left, Right;
    StringSplit(F, Source, Marker, Left, Right);
    return StringToInt(F, StringSubstring(F, Right, F.Int(0), F.Int(4)));
}

inline FK2Val ExtractJsonInt(FK2Builder& F, const FK2Val& Source, const TCHAR* KeyPrefix,
                             const TCHAR* EndDelim, int32 DefaultVal) {
    FK2Val L1, R1, L2, R2;
    FK2Val Found = StringSplit(F, Source, KeyPrefix, L1, R1);
    StringSplit(F, R1, EndDelim, L2, R2);
    return SelectInt(F, Found, StringToInt(F, L2), F.Int(DefaultVal));
}

inline FK2Val ExtractJsonFloat(FK2Builder& F, const FK2Val& Source, const TCHAR* KeyPrefix,
                               const TCHAR* EndDelim, float DefaultVal) {
    FK2Val L1, R1, L2, R2;
    FK2Val Found = StringSplit(F, Source, KeyPrefix, L1, R1);
    StringSplit(F, R1, EndDelim, L2, R2);
    return SelectFloat(F, Found, StringToFloat(F, L2), F.Float(DefaultVal));
}

// ============================================================================
// Struct Constructors
// ============================================================================
inline FK2Val MakeVector(FK2Builder& F, const FK2Val& X, const FK2Val& Y, const FK2Val& Z) {
    return F.MakeStruct(TBaseStructure<FVector>::Get(), {
        { TEXT("X"), X }, { TEXT("Y"), Y }, { TEXT("Z"), Z },
    });
}
inline FK2Val MakeVector(FK2Builder& F, float X, float Y, float Z) {
    return MakeVector(F, F.Float(X), F.Float(Y), F.Float(Z));
}

inline FK2Val MakeVector2D(FK2Builder& F, const FK2Val& X, const FK2Val& Y) {
    return F.MakeStruct(TBaseStructure<FVector2D>::Get(), {
        { TEXT("X"), X }, { TEXT("Y"), Y },
    });
}
inline FK2Val MakeVector2D(FK2Builder& F, float X, float Y) {
    return MakeVector2D(F, F.Float(X), F.Float(Y));
}

inline FK2Val MakeRotator(FK2Builder& F, const FK2Val& Pitch, const FK2Val& Yaw, const FK2Val& Roll) {
    return F.MakeStruct(TBaseStructure<FRotator>::Get(), {
        { TEXT("Pitch"), Pitch }, { TEXT("Yaw"), Yaw }, { TEXT("Roll"), Roll },
    });
}
inline FK2Val MakeRotator(FK2Builder& F, float Pitch, float Yaw, float Roll) {
    return MakeRotator(F, F.Float(Pitch), F.Float(Yaw), F.Float(Roll));
}

inline FK2Val MakeLinearColor(FK2Builder& F, const FK2Val& R, const FK2Val& G, const FK2Val& B, const FK2Val& A) {
    return F.MakeStruct(TBaseStructure<FLinearColor>::Get(), {
        { TEXT("R"), R }, { TEXT("G"), G }, { TEXT("B"), B }, { TEXT("A"), A },
    });
}
inline FK2Val MakeLinearColor(FK2Builder& F, float R, float G, float B, float A = 1.0f) {
    return MakeLinearColor(F, F.Float(R), F.Float(G), F.Float(B), F.Float(A));
}

inline FK2Val MakeSlateColor(FK2Builder& F, const FK2Val& LinearColorVal) {
    return F.MakeStruct(FSlateColor::StaticStruct(), {
        { TEXT("SpecifiedColor"), LinearColorVal },
    });
}

inline FK2Val MakeTransform(FK2Builder& F, const FK2Val& Loc, const FK2Val& Rot, const FK2Val& Scale) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), {
        FK2Arg::Named(TEXT("Location"), Loc),
        FK2Arg::Named(TEXT("Rotation"), Rot),
        FK2Arg::Named(TEXT("Scale"), Scale),
    });
}
inline FK2Val MakeTransform(FK2Builder& F, const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator,
                            const FVector& Scale = FVector::OneVector) {
    return MakeTransform(F,
        MakeVector(F, Loc.X, Loc.Y, Loc.Z),
        MakeRotator(F, Rot.Pitch, Rot.Yaw, Rot.Roll),
        MakeVector(F, Scale.X, Scale.Y, Scale.Z));
}

// ============================================================================
// World, Timers, Audio, Materials & Components
// ============================================================================
inline FK2Val GetActorOfClass(FK2Builder& F, UClass* ActorClass) {
    return F.Call(UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), {
        FK2Arg::Named(TEXT("ActorClass"), F.Cls(ActorClass)),
    });
}

inline FK2Val GetAllActorsOfClass(FK2Builder& F, UClass* ActorClass) {
    FK2Val OutArr;
    F.Call(UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), {
        FK2Arg::Named(TEXT("ActorClass"), F.Cls(ActorClass)),
        FK2Arg::Out(OutArr, TEXT("OutActors")),
    });
    return OutArr;
}

inline void SetSelfTimer(FK2Builder& F, const TCHAR* FuncName, const FK2Val& TimeSec, bool bLooping = false) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
        FK2Arg::Named(TEXT("Object"), F.Self()),
        FK2Arg::Named(TEXT("FunctionName"), F.Str(FuncName)),
        FK2Arg::Named(TEXT("Time"), TimeSec),
        FK2Arg::Named(TEXT("bLooping"), F.Bool(bLooping)),
    });
}

inline void ClearSelfTimer(FK2Builder& F, const TCHAR* FuncName) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), {
        FK2Arg::Named(TEXT("Object"), F.Self()),
        FK2Arg::Named(TEXT("FunctionName"), F.Str(FuncName)),
    });
}

inline FK2Val GetGameTimeSeconds(FK2Builder& F) {
    return F.Call(UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"));
}

inline FK2Val GetAudioTimeSeconds(FK2Builder& F) {
    return F.Call(UGameplayStatics::StaticClass(), TEXT("GetAudioTimeSeconds"));
}

inline void PlaySound2DByPath(FK2Builder& F, const FK2Val& PathStr, float Volume = 1.0f, float StartTime = 0.0f) {
    F.If(StringLength(F, PathStr) > 0, [&] {
        FK2Val Sound = F.LoadAsset(PathStr, USoundWave::StaticClass());
        F.If(Sound.IsValidObj(), [&] {
            F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
                FK2Arg::Named(TEXT("Sound"), Sound),
                FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(Volume)),
                FK2Arg::Named(TEXT("StartTime"), F.Float(StartTime)),
            });
        });
    });
}

inline FK2Val CreateDynamicMaterial(FK2Builder& F, const FK2Val& PrimComp, UMaterialInterface* SourceMat,
                                    int32 ElementIndex = 0) {
    return F.CallOn(PrimComp, UPrimitiveComponent::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
        FK2Arg::Named(TEXT("ElementIndex"), F.Int(ElementIndex)),
        FK2Arg::Named(TEXT("SourceMaterial"), F.Obj(SourceMat, UMaterialInterface::StaticClass())),
    });
}

inline void SetMIDScalar(FK2Builder& F, const FK2Val& MID, FName ParamName, const FK2Val& Value) {
    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
        FK2Arg::Named(TEXT("ParameterName"), F.Name(ParamName)),
        FK2Arg::Named(TEXT("Value"), Value),
    });
}

inline void SetMIDTexture(FK2Builder& F, const FK2Val& MID, FName ParamName, const FK2Val& TexVal) {
    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), {
        FK2Arg::Named(TEXT("ParameterName"), F.Name(ParamName)),
        FK2Arg::Named(TEXT("Value"), TexVal),
    });
}

inline void SetMIDVector(FK2Builder& F, const FK2Val& MID, FName ParamName, const FK2Val& ColorVal) {
    F.CallOn(MID, UMaterialInstanceDynamic::StaticClass(), TEXT("SetVectorParameterValue"), {
        FK2Arg::Named(TEXT("ParameterName"), F.Name(ParamName)),
        FK2Arg::Named(TEXT("Value"), ColorVal),
    });
}

inline void SetComponentVisibility(FK2Builder& F, const FK2Val& Comp, const FK2Val& bVisible,
                                   bool bPropagateToChildren = false) {
    F.CallOn(Comp, USceneComponent::StaticClass(), TEXT("SetVisibility"), {
        FK2Arg::Named(TEXT("bNewVisibility"), bVisible),
        FK2Arg::Named(TEXT("bPropagateToChildren"), F.Bool(bPropagateToChildren)),
    });
}

inline void SetComponentRelLoc(FK2Builder& F, const FK2Val& Comp, const FK2Val& NewLoc) {
    F.CallOn(Comp, USceneComponent::StaticClass(), TEXT("K2_SetRelativeLocation"), {
        FK2Arg::Named(TEXT("NewLocation"), NewLoc),
        FK2Arg::Named(TEXT("bSweep"), F.Bool(false)),
        FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
    });
}

inline void SetComponentRelRot(FK2Builder& F, const FK2Val& Comp, const FK2Val& NewRot) {
    F.CallOn(Comp, USceneComponent::StaticClass(), TEXT("K2_SetRelativeRotation"), {
        FK2Arg::Named(TEXT("NewRotation"), NewRot),
        FK2Arg::Named(TEXT("bSweep"), F.Bool(false)),
        FK2Arg::Named(TEXT("bTeleport"), F.Bool(true)),
    });
}

inline void SetComponentRelScale(FK2Builder& F, const FK2Val& Comp, const FK2Val& NewScale) {
    F.CallOn(Comp, USceneComponent::StaticClass(), TEXT("SetRelativeScale3D"), {
        FK2Arg::Named(TEXT("NewScale3D"), NewScale),
    });
}

// ============================================================================
// Weighted random pick (float or int32 weights -> picked index in OutIndexLocal)
// ============================================================================
inline void EmitWeightedPick(FK2Builder& F, const FK2Val& WeightsArr, FName OutIndexLocalName,
                             const TCHAR* TempPrefix = TEXT("WP")) {
    const FName SumName  = F.Em.NextTempName(*FString::Printf(TEXT("%s_Sum"), TempPrefix));
    const FName RollName = F.Em.NextTempName(*FString::Printf(TEXT("%s_Roll"), TempPrefix));
    const FName AccName  = F.Em.NextTempName(*FString::Printf(TEXT("%s_Acc"), TempPrefix));

    F.Local(SumName, F.Float(0.0f));
    F.ForEach(WeightsArr, [&](const FK2Val&, const FK2Val& W) {
        F.If(W > 0.0f, [&] {
            F.Set(SumName, F.Var(SumName) + W);
        });
    });
    F.Set(OutIndexLocalName, -1);
    F.If(F.Var(SumName) > 0.0f, [&] {
        F.Local(RollName, RandomFloatInRange(F, F.Float(0.0f), F.Var(SumName)));
        F.Local(AccName, F.Float(0.0f));
        F.ForEach(WeightsArr, [&](const FK2Val& Idx, const FK2Val& W) {
            F.If(W > 0.0f, [&] {
                F.Set(OutIndexLocalName, Idx);
                F.Set(AccName, F.Var(AccName) + W);
                F.If(F.Var(RollName) <= F.Var(AccName), [&] {
                    F.Break();
                });
            });
        });
    });
}

inline void EmitWeightedPickInt(FK2Builder& F, const FK2Val& IntWeightsArr, FName OutIndexLocalName,
                                const TCHAR* TempPrefix = TEXT("WPI")) {
    const FName SumName  = F.Em.NextTempName(*FString::Printf(TEXT("%s_Sum"), TempPrefix));
    const FName RollName = F.Em.NextTempName(*FString::Printf(TEXT("%s_Roll"), TempPrefix));
    const FName AccName  = F.Em.NextTempName(*FString::Printf(TEXT("%s_Acc"), TempPrefix));

    F.Local(SumName, F.Int(0));
    F.ForEach(IntWeightsArr, [&](const FK2Val&, const FK2Val& W) {
        F.If(W > 0, [&] {
            F.Set(SumName, F.Var(SumName) + W);
        });
    });
    F.Set(OutIndexLocalName, -1);
    F.If(F.Var(SumName) > 0, [&] {
        F.Local(RollName, RandomIntInRange(F, F.Int(0), F.Var(SumName) - 1));
        F.Local(AccName, F.Int(0));
        F.ForEach(IntWeightsArr, [&](const FK2Val& Idx, const FK2Val& W) {
            F.If(W > 0, [&] {
                F.Set(OutIndexLocalName, Idx);
                F.Set(AccName, F.Var(AccName) + W);
                F.If(F.Var(RollName) < F.Var(AccName), [&] {
                    F.Break();
                });
            });
        });
    });
}

} // namespace K2Ops
} // namespace DGRK2
