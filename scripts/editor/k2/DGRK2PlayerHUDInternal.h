#pragma once

#include "K2Builder.h"

#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Sound/SoundBase.h"
#include "Styling/SlateColor.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

struct FHUDClasses {
    UClass* Bridge  = nullptr;
    UClass* GM      = nullptr;
    UClass* Core    = nullptr;
    UClass* Coin    = nullptr;
    UClass* Counter = nullptr;
    UClass* Shot    = nullptr;
    UClass* Loc     = nullptr;
    UClass* UISub   = nullptr;
};

inline FK2Val HUDI2S(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { V });
}

inline FK2Val HUDS2T(FK2Builder& F, const FK2Val& V) {
    return F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { V });
}

inline FK2Val HUDSelStr(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val HUDSelInt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectInt"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val HUDSelFlt(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    return F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), {
        FK2Arg::Named(TEXT("A"), A), FK2Arg::Named(TEXT("B"), B), FK2Arg::Named(TEXT("bPickA"), Cond),
    });
}

inline FK2Val HUDSelBool(FK2Builder& F, const FK2Val& Cond, const FK2Val& A, const FK2Val& B) {
    FK2Val AI = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), { A });
    FK2Val BI = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), { B });
    return HUDSelInt(F, Cond, AI, BI) > F.Int(0);
}

inline void HUDSetTB(FK2Builder& F, FName TextVar, const FK2Val& StrVal) {
    F.CallOn(F.Var(TextVar), UTextBlock::StaticClass(), TEXT("SetText"), { HUDS2T(F, StrVal) });
}

inline void HUDSetVis(FK2Builder& F, FName WidgetVar, ESlateVisibility Vis) {
    F.CallOn(F.Var(WidgetVar), UWidget::StaticClass(), TEXT("SetVisibility"), {
        F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(Vis)),
    });
}

inline void HUDSetVisCond(FK2Builder& F, FName WidgetVar, const FK2Val& Cond,
                          ESlateVisibility TrueVis, ESlateVisibility FalseVis) {
    F.IfElse(Cond,
             [&] { HUDSetVis(F, WidgetVar, TrueVis); },
             [&] { HUDSetVis(F, WidgetVar, FalseVis); });
}

inline void HUDSetEnabled(FK2Builder& F, FName WidgetVar, const FK2Val& Cond) {
    F.CallOn(F.Var(WidgetVar), UWidget::StaticClass(), TEXT("SetIsEnabled"), {
        FK2Arg::Named(TEXT("bInIsEnabled"), Cond),
    });
}

inline void HUDSetImgPath(FK2Builder& F, FName ImgVar, const FK2Val& PathStr) {
    FK2Val Len = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), { PathStr });
    F.If(Len > F.Int(0), [&] {
        FK2Val Tex = F.LoadAsset(PathStr, UTexture2D::StaticClass());
        F.If(Tex.IsValidObj(), [&] {
            F.CallOn(F.Var(ImgVar), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                FK2Arg::Named(TEXT("Texture"), Tex),
                FK2Arg::Named(TEXT("bMatchSize"), F.Bool(false)),
            });
        });
    });
}

inline void HUDPlaySE(FK2Builder& F, const TCHAR* SoundPath) {
    FK2Val Snd = F.LoadAsset(F.Str(SoundPath), USoundBase::StaticClass());
    F.If(Snd.IsValidObj(), [&] {
        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
            FK2Arg::Named(TEXT("Sound"), Snd),
        });
    });
}

inline void HUDSetTextColor(FK2Builder& F, FName TextVar, float R, float G, float B, float A) {
    FK2Val Col = F.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeColor"), {
        FK2Arg::Named(TEXT("R"), F.Float(R)),
        FK2Arg::Named(TEXT("G"), F.Float(G)),
        FK2Arg::Named(TEXT("B"), F.Float(B)),
        FK2Arg::Named(TEXT("A"), F.Float(A)),
    });
    FK2Val SCol = F.MakeStruct(FSlateColor::StaticStruct(), {
        { TEXT("SpecifiedColor"), Col },
    });
    F.CallOn(F.Var(TextVar), UTextBlock::StaticClass(), TEXT("SetColorAndOpacity"), {
        FK2Arg::Named(TEXT("InColorAndOpacity"), SCol),
    });
}

inline void HUDSetTimer(FK2Builder& F, const TCHAR* FuncName, const FK2Val& TimeVal) {
    F.Call(UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), {
        FK2Arg::Named(TEXT("FunctionName"), F.Str(FuncName)),
        FK2Arg::Named(TEXT("Time"), TimeVal),
        FK2Arg::Named(TEXT("bLooping"), F.Bool(false)),
    });
}

bool BuildPlayerHUDActions(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag);
bool BuildPlayerHUDChoiceAndEvents(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag);

} // namespace DGRK2
