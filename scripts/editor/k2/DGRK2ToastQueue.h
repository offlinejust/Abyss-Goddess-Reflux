#pragma once

#include "K2Builder.h"

#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Sound/SoundBase.h"

namespace DGRK2 {

// Adds FIFO non-overlapping queue support onto W_DGR_LevelUpToast:
//   - QueuedToastPayloads: TArray<FString> (encoded as "L0\tL1\tL2\tL3\tL4\tL5\tSoundTag")
//   - PlayToastPayload(Encoded): renders 1..6 lines, starts fade/slide animation matching Tick's OutBase=5.15, plays chime
//   - EnqueueEncodedToast(Payload): shows immediately if idle, else appends to FIFO queue
//   - EnqueueCustomToast(Header, Line1, Line2, Line3, SoundTag): encodes 4-line custom toast -> EnqueueEncodedToast
//   - TryDequeueNextToast(): called by Tick when current toast finishes -> starts next queued toast seamlessly
inline bool AddToastQueueSupport(UBlueprint* ToastWBP, FString& OutErr) {
    if (!ToastWBP) {
        OutErr = TEXT("Null ToastWBP in AddToastQueueSupport");
        return false;
    }

    FK2Diag Diag;
    const FEdGraphPinType StrT    = FK2Emitter::PinString();
    const FEdGraphPinType StrArrT = FK2Emitter::PinArray(StrT);
    const FEdGraphPinType IntT    = FK2Emitter::PinInt();

    FK2VarSpec Plain;
    FK2Emitter::AddVariable(ToastWBP, TEXT("QueuedToastPayloads"), StrArrT, Plain, Diag);

    // 1. PlayToastPayload(Payload: FString)
    {
        FK2Builder F = FK2Builder::BeginFunction(ToastWBP, TEXT("PlayToastPayload"), Diag, {
            FK2ParamSpec::In(TEXT("Payload"), StrT),
        });
        FK2Val Parts = F.Call(UKismetStringLibrary::StaticClass(), TEXT("ParseIntoArray"),
                              { F.Param(TEXT("Payload")), F.Str(TEXT("\t")), F.Bool(false) });
        F.SelfCall(TEXT("HideAllLines"));
        F.DeclareLocal(TEXT("Cnt"), IntT);
        F.Set(TEXT("Cnt"), F.Int(0));

        // Up to 6 text lines at indices 0..5; index 6 is SoundTag ("levelup" | "soul" | "eject" | "none")
        for (int32 i = 0; i < 6; ++i) {
            F.If(F.ArrLen(Parts) > F.Int(i), [&] {
                FK2Val Txt = F.ArrGet(Parts, F.Int(i));
                FK2Val L = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { Txt });
                F.If(L > F.Int(0), [&] {
                    F.SelfCall(TEXT("ApplyLineText"), {
                        FK2Arg::Named(TEXT("Index"), F.Var(TEXT("Cnt"))),
                        FK2Arg::Named(TEXT("Text"),  Txt),
                    });
                    F.Set(TEXT("Cnt"), F.Var(TEXT("Cnt")) + F.Int(1));
                });
            });
        }

        F.If(F.Var(TEXT("Cnt")) > F.Int(0), [&] {
            FK2Val CntM1 = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"),
                                  { F.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { F.Var(TEXT("Cnt")) - F.Int(1), F.Int(0) }) });
            F.Set(TEXT("ActiveLineCount"), F.Var(TEXT("Cnt")));
            // Must match Tick's OutBase = 5.15 + (Cnt-1)*0.14 + 0.40 fade-out + (Cnt-1)*0.12 stagger = 5.60 + (Cnt-1)*0.26
            F.Set(TEXT("TotalDuration"),   F.Float(5.60f) + CntM1 * F.Float(0.26f));
            F.Set(TEXT("ElapsedTime"),     F.Float(0.0f));
            F.Set(TEXT("bToastActive"),    F.Bool(true));

            // Optional soft chime
            F.If(F.ArrLen(Parts) > F.Int(6), [&] {
                FK2Val Tag = F.ArrGet(Parts, F.Int(6));
                F.If(Tag == F.Str(TEXT("levelup")), [&] {
                    FK2Val S = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LevelUp.SW_DGR_LevelUp")), USoundBase::StaticClass());
                    F.If(S.IsValidObj(), [&] {
                        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"),
                               { FK2Arg::Named(TEXT("Sound"), S), FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.45f)) });
                    });
                });
                F.If(Tag == F.Str(TEXT("soul")), [&] {
                    FK2Val S = F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_Soul_Gain.SW_DGR_Soul_Gain")), USoundBase::StaticClass());
                    F.If(S.IsValidObj(), [&] {
                        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"),
                               { FK2Arg::Named(TEXT("Sound"), S), FK2Arg::Named(TEXT("VolumeMultiplier"), F.Float(0.35f)) });
                    });
                });
            });
        });
        F.End();
    }

    // 2. EnqueueEncodedToast(Payload: FString)
    {
        FK2Builder F = FK2Builder::BeginFunction(ToastWBP, TEXT("EnqueueEncodedToast"), Diag, {
            FK2ParamSpec::In(TEXT("Payload"), StrT),
        });
        F.IfElse(F.Var(TEXT("bToastActive")), [&] {
            F.ArrAdd(F.Var(TEXT("QueuedToastPayloads")), F.Param(TEXT("Payload")));
        }, [&] {
            F.SelfCall(TEXT("PlayToastPayload"), { FK2Arg::Named(TEXT("Payload"), F.Param(TEXT("Payload"))) });
        });
        F.End();
    }

    // 3. EnqueueCustomToast(Header, Line1, Line2, Line3, SoundTag)
    {
        FK2Builder F = FK2Builder::BeginFunction(ToastWBP, TEXT("EnqueueCustomToast"), Diag, {
            FK2ParamSpec::In(TEXT("Header"),   StrT),
            FK2ParamSpec::In(TEXT("Line1"),    StrT),
            FK2ParamSpec::In(TEXT("Line2"),    StrT),
            FK2ParamSpec::In(TEXT("Line3"),    StrT),
            FK2ParamSpec::In(TEXT("SoundTag"), StrT),
        });
        FK2Val Sep = F.Str(TEXT("\t"));
        FK2Val Enc = F.Param(TEXT("Header")) + Sep + F.Param(TEXT("Line1")) + Sep +
                     F.Param(TEXT("Line2")) + Sep + F.Param(TEXT("Line3")) + Sep +
                     F.Str(TEXT("")) + Sep + F.Str(TEXT("")) + Sep + F.Param(TEXT("SoundTag"));
        F.SelfCall(TEXT("EnqueueEncodedToast"), { FK2Arg::Named(TEXT("Payload"), Enc) });
        F.End();
    }

    // 4. TryDequeueNextToast(): pops QueuedToastPayloads[0] and starts it if available
    {
        FK2Builder F = FK2Builder::BeginFunction(ToastWBP, TEXT("TryDequeueNextToast"), Diag);
        F.If(F.ArrLen(F.Var(TEXT("QueuedToastPayloads"))) > F.Int(0), [&] {
            FK2Val Next = F.ArrGet(F.Var(TEXT("QueuedToastPayloads")), F.Int(0));
            F.ArrRemoveAt(F.Var(TEXT("QueuedToastPayloads")), F.Int(0));
            F.SelfCall(TEXT("PlayToastPayload"), { FK2Arg::Named(TEXT("Payload"), Next) });
        });
        F.End();
    }

    if (Diag.HasErrors()) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
