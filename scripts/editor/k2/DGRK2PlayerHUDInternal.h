#pragma once

#include "K2CommonOps.h"
#include "infra/DGRWidgetBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Sound/SoundBase.h"
#include "WidgetBlueprint.h"

class UHorizontalBox;
class UVerticalBox;

namespace DGRK2 {

struct FHUDClasses {
    UClass* Bridge  = nullptr;
    UClass* GM      = nullptr;
    UClass* Core    = nullptr;
    UClass* Coin    = nullptr;
    UClass* Counter = nullptr;
    UClass* Shot    = nullptr;
    UClass* Loc     = nullptr;
    UClass* HUDSub  = nullptr;
    UClass* UISub   = nullptr;
};

inline FK2Val SelectBool(FK2Builder& F, const FK2Val& Cond, const FK2Val& IfTrue, const FK2Val& IfFalse) {
    FK2Val AInt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), { IfTrue });
    FK2Val BInt = F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_BoolToInt"), { IfFalse });
    return K2Ops::SelectInt(F, Cond, AInt, BInt) > 0;
}

inline void PlayHUDClickSE(FK2Builder& F, const TCHAR* SoundPath) {
    FK2Val Sound = F.LoadAsset(F.Str(SoundPath), USoundBase::StaticClass());
    F.If(Sound.IsValidObj(), [&] {
        F.Call(UGameplayStatics::StaticClass(), TEXT("PlaySound2D"), {
            FK2Arg::Named(TEXT("Sound"), Sound),
        });
    });
}

bool BuildPlayerHUDActions(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag);
bool BuildPlayerHUDChoiceAndEvents(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag);
bool BuildPlayerHUDAnimations(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag);
void AddPouredBeersWidgetsOnPlayerHUD(Infra::FWidgetTreeBuilder& UI, UHorizontalBox* RowActions, UVerticalBox* TopLeftVBox, UBlueprint* WBP, FK2Diag& Diag);

} // namespace DGRK2
