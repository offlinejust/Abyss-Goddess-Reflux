#include "DGRK2PlayerBridgeInternal.h"

#include "K2Builder.h"
#include "K2CommonOps.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "DrinkableDataAsset.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Layout/Margin.h"
#include "SpaceRigBarMenuItem.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Layout/Anchors.h"
#include "WindowManager.h"

namespace DGRK2 {

bool AddPlayerBridgeSpaceRigExtensions(
    UBlueprint* BP, UClass* OrderMenuClass, UClass* PreviewClass, UClass* TopBarResClass,
    UClass* DrinkCardInfoClass, UClass* TopBarCoinsClass, UClass* InfoDrawerClass,
    UClass* PHUDClass, FK2Diag& Diag) {
    const FEdGraphPinType BoolT = FK2Emitter::PinBool();
    const FEdGraphPinType StrT  = FK2Emitter::PinString();

    // 1. ToggleHelpDrawer() — single viewport-owned W_DGR_InfoDrawer (Z=95000) shared by BarMenu and CombatHUD
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("ToggleHelpDrawer"), Diag);
        F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                F.If(!F.Var(TEXT("InfoDrawerWidget")).IsValidObj(), [&] {
                    F.TryCast(F.CreateWidget(InfoDrawerClass, PC), InfoDrawerClass, [&](const FK2Val& DW) {
                        F.Set(TEXT("InfoDrawerWidget"), DW);
                        F.ExtSet(DW, InfoDrawerClass, TEXT("OwningBridge"), F.Self());
                    });
                });
                FK2Val DW = F.Var(TEXT("InfoDrawerWidget"));
                F.If(DW.IsValidObj(), [&] {
                    F.If(!F.CallOn(DW, UUserWidget::StaticClass(), TEXT("IsInViewport")), [&] {
                        F.CallOn(DW, UUserWidget::StaticClass(), TEXT("AddToViewport"), {
                            FK2Arg::Named(TEXT("ZOrder"), F.Int(95000)),
                        });
                    });
                    F.Set(TEXT("bHelpDrawerOpen"), !F.Var(TEXT("bHelpDrawerOpen")));
                    F.CallOn(DW, InfoDrawerClass, TEXT("SetDrawerOpen"), {
                        FK2Arg::Named(TEXT("bOpen"), F.Var(TEXT("bHelpDrawerOpen"))),
                    });
                    F.IfElse(F.Var(TEXT("bHelpDrawerOpen")), [&] {
                        F.CallOn(DW, UWidget::StaticClass(), TEXT("SetKeyboardFocus"));
                    }, [&] {
                        FK2Val PW = F.Var(TEXT("PlayerHUDWidget"));
                        F.If(PW.IsValidObj(), [&] {
                            F.If(F.ExtGet(PW, PHUDClass, TEXT("bLastVisible")), [&] {
                                F.CallOn(PW, UWidget::StaticClass(), TEXT("SetKeyboardFocus"));
                            });
                        });
                    });
                });
            });
        });
        F.End();
    }

    // 2. CloseHelpDrawer() — idempotent collapse used by ESC, OnClosed, EndPlay, and window exit
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("CloseHelpDrawer"), Diag);
        F.Set(TEXT("bHelpDrawerOpen"), false);
        FK2Val DW = F.Var(TEXT("InfoDrawerWidget"));
        F.If(DW.IsValidObj(), [&] {
            F.CallOn(DW, InfoDrawerClass, TEXT("SetDrawerOpen"), {
                FK2Arg::Named(TEXT("bOpen"), F.Bool(false)),
            });
        });
        FK2Val PW = F.Var(TEXT("PlayerHUDWidget"));
        F.If(PW.IsValidObj(), [&] {
            F.If(F.ExtGet(PW, PHUDClass, TEXT("bLastVisible")), [&] {
                F.CallOn(PW, UWidget::StaticClass(), TEXT("SetKeyboardFocus"));
            });
        });
        F.End();
    }

    // 2b. RefreshTopBarHellCoinsInPanel(ParentBox, PC) — deduplicated per-ParentBox injection & coin refresh
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("RefreshTopBarHellCoinsInPanel"), Diag, {
            FK2ParamSpec::In(TEXT("ParentBox"), FK2Emitter::PinObject(UHorizontalBox::StaticClass())),
            FK2ParamSpec::In(TEXT("PC"),        FK2Emitter::PinObject(APlayerController::StaticClass())),
        });
        F.Local(TEXT("L_HasCoinW"), F.Bool(false));
        FK2Val PBox = F.Param(TEXT("ParentBox"));
        F.If(PBox.IsValidObj(), [&] {
            FK2Val Kids = F.CallOn(PBox, UPanelWidget::StaticClass(), TEXT("GetAllChildren"));
            F.ForEach(Kids, [&](const FK2Val&, const FK2Val& Kid) {
                F.TryCast(Kid, TopBarCoinsClass, [&](const FK2Val& ExistingCoin) {
                    F.Set(TEXT("L_HasCoinW"), true);
                    F.CallOn(ExistingCoin, TopBarCoinsClass, TEXT("RefreshCoins"), {
                        FK2Arg::Named(TEXT("InCoins"), F.Var(TEXT("HellCoins"))),
                    });
                });
            });
            F.If(!F.Var(TEXT("L_HasCoinW")), [&] {
                F.TryCast(F.CreateWidget(TopBarCoinsClass, F.Param(TEXT("PC"))), TopBarCoinsClass, [&](const FK2Val& NewCoin) {
                    FK2Val HSlot = F.CallOn(PBox, UHorizontalBox::StaticClass(), TEXT("AddChildToHorizontalBox"), {
                        FK2Arg::Named(TEXT("Content"), NewCoin),
                    });
                    F.If(HSlot.IsValidObj(), [&] {
                        FK2Val Pad = F.MakeStruct(TBaseStructure<FMargin>::Get(), {
                            { TEXT("Left"),   F.Float(10.0f) }, { TEXT("Top"),    F.Float(0.0f) },
                            { TEXT("Right"),  F.Float(0.0f)  }, { TEXT("Bottom"), F.Float(0.0f) },
                        });
                        F.CallOn(HSlot, UHorizontalBoxSlot::StaticClass(), TEXT("SetPadding"), {
                            FK2Arg::Named(TEXT("InPadding"), Pad),
                        });
                        F.CallOn(HSlot, UHorizontalBoxSlot::StaticClass(), TEXT("SetVerticalAlignment"), {
                            FK2Arg::Named(TEXT("InVerticalAlignment"), F.Enum(StaticEnum<EVerticalAlignment>(), static_cast<int64>(VAlign_Center))),
                        });
                    });
                    F.Set(TEXT("TopBarCoinsInjectionCount"), F.Var(TEXT("TopBarCoinsInjectionCount")) + 1);
                    F.CallOn(NewCoin, TopBarCoinsClass, TEXT("RefreshCoins"), {
                        FK2Arg::Named(TEXT("InCoins"), F.Var(TEXT("HellCoins"))),
                    });
                });
            });
        });
        F.End();
    }

    // 3. TryInjectSpaceRigExtensions() — Bar Menu Drink<->Card preview + Space Rig TopBar Hell Coins + Drawer auto-close
    {
        FK2Builder F = FK2Builder::BeginFunction(BP, TEXT("TryInjectSpaceRigExtensions"), Diag);
        F.Local(TEXT("L_BarMenuOpen"), F.Bool(false));
        F.Local(TEXT("L_CombatOpen"),  F.Bool(false));
        F.Local(TEXT("L_DrinkName"),   StrT);
        F.Local(TEXT("L_WalkPar"),     FK2Emitter::PinObject(UPanelWidget::StaticClass()));
        F.Local(TEXT("L_AttachCanv"),  FK2Emitter::PinObject(UCanvasPanel::StaticClass()));

        F.TryCast(F.Call(AActor::StaticClass(), TEXT("GetOwner")), APlayerController::StaticClass(), [&](const FK2Val& PC) {
            F.If(F.CallOn(PC, AController::StaticClass(), TEXT("IsLocalController")), [&] {
                // A. Organic Drink<->Card info in UI_Bar_OrderMenu::Preview
                FK2Val WM = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
                F.If(WM.IsValidObj(), [&] {
                    FK2Val Win = F.CallOn(WM, UWindowManager::StaticClass(), TEXT("GetCurrentWindow"));
                    F.TryCast(Win, OrderMenuClass, [&](const FK2Val& Ord) {
                        F.Set(TEXT("L_BarMenuOpen"), true);
                        // Dock Drink<->Card panel on parent UCanvasPanel TOP-LEFT beside the beer poster (never inside Preview VBox!)
                        F.Set(TEXT("L_AttachCanv"), F.NullObj(UCanvasPanel::StaticClass()));
                        FK2Val Tmpl = F.ExtGet(Ord, OrderMenuClass, TEXT("MENU_SpaceRigTemplate"));
                        F.If(Tmpl.IsValidObj(), [&] {
                            F.TryCast(F.CallOn(Tmpl, UWidget::StaticClass(), TEXT("GetParent")), UCanvasPanel::StaticClass(), [&](const FK2Val& Cv) {
                                F.Set(TEXT("L_AttachCanv"), Cv);
                            });
                        });
                        FK2Val Prev = F.ExtGet(Ord, OrderMenuClass, TEXT("Preview"));
                        F.If(Prev.IsValidObj(), [&] {
                            F.If(!F.Var(TEXT("L_AttachCanv")).IsValidObj(), [&] {
                                F.Set(TEXT("L_WalkPar"), F.CallOn(Prev, UWidget::StaticClass(), TEXT("GetParent")));
                                F.ForRange(F.Int(0), F.Int(3), [&](const FK2Val&) {
                                    F.If(F.BoolAnd(F.Var(TEXT("L_WalkPar")).IsValidObj(), !F.Var(TEXT("L_AttachCanv")).IsValidObj()), [&] {
                                        F.TryCast(F.Var(TEXT("L_WalkPar")), UCanvasPanel::StaticClass(), [&](const FK2Val& Cv) {
                                            F.Set(TEXT("L_AttachCanv"), Cv);
                                        }, [&] {
                                            F.Set(TEXT("L_WalkPar"), F.CallOn(F.Var(TEXT("L_WalkPar")), UWidget::StaticClass(), TEXT("GetParent")));
                                        });
                                    });
                                });
                            });
                            F.If(F.Var(TEXT("L_AttachCanv")).IsValidObj(), [&] {
                                FK2Val TargetCanv = F.Var(TEXT("L_AttachCanv"));
                                FK2Val OldInfo = F.Var(TEXT("InjectedDrinkCardInfo"));
                                FK2Val SamePar = F.Select(OldInfo.IsValidObj(), BoolT,
                                    [&] { return F.CallOn(OldInfo, UWidget::StaticClass(), TEXT("GetParent")) == TargetCanv; },
                                    [&] { return F.Bool(false); });
                                F.If(!SamePar, [&] {
                                    F.TryCast(F.CreateWidget(DrinkCardInfoClass, PC), DrinkCardInfoClass, [&](const FK2Val& NewInfo) {
                                        F.Set(TEXT("InjectedDrinkCardInfo"), NewInfo);
                                        FK2Val Slot = F.CallOn(TargetCanv, UCanvasPanel::StaticClass(), TEXT("AddChildToCanvas"), {
                                            FK2Arg::Named(TEXT("Content"), NewInfo),
                                        });
                                        FK2Val V10 = K2Ops::MakeVector2D(F, 1.0f, 0.0f);
                                        FK2Val Anch = F.MakeStruct(FAnchors::StaticStruct(), { { TEXT("Minimum"), V10 }, { TEXT("Maximum"), V10 } });
                                        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAutoSize"),  { FK2Arg::Named(TEXT("InbAutoSize"), F.Bool(true)) });
                                        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAnchors"),   { FK2Arg::Named(TEXT("InAnchors"), Anch) });
                                        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetAlignment"), { FK2Arg::Named(TEXT("InAlignment"), V10) });
                                        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetPosition"),  { FK2Arg::Named(TEXT("InPosition"), K2Ops::MakeVector2D(F, -562.0f, 120.0f)) });
                                        F.CallOn(Slot, UCanvasPanelSlot::StaticClass(), TEXT("SetZOrder"),    { FK2Arg::Named(TEXT("InZOrder"), F.Int(95)) });
                                    });
                                });
                            });

                            F.Set(TEXT("L_DrinkName"), TEXT(""));
                            FK2Val Item = F.ExtGet(Prev, PreviewClass, TEXT("PreviewItem"));
                            F.If(Item.IsValidObj(), [&] {
                                FK2Val DA = F.CallOn(Item, USpaceRigBarMenuItem::StaticClass(), TEXT("GetSelectedDrinkableType"));
                                F.If(DA.IsValidObj(), [&] {
                                    F.Set(TEXT("L_DrinkName"), F.Call(UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"), { DA }));
                                });
                            });
                            FK2Val InfoW = F.Var(TEXT("InjectedDrinkCardInfo"));
                            F.If(InfoW.IsValidObj(), [&] {
                                F.CallOn(InfoW, DrinkCardInfoClass, TEXT("RefreshFromDrinkAsset"), {
                                    FK2Arg::Named(TEXT("DrinkAssetName"),    F.Var(TEXT("L_DrinkName"))),
                                    FK2Arg::Named(TEXT("UnlockedDrinksCsv"), F.Var(TEXT("RepUnlockedDrinkIDsCsv"))),
                                    FK2Arg::Named(TEXT("CardRanksCsv"),      F.Var(TEXT("RepCardRanksCsv"))),
                                });
                            });
                        });
                    });
                });

                // B. Space Rig TopBar Hell Coins counter (deduplicated per ParentBox via GetAllChildren)
                FK2Val FoundTopBars;
                F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), {
                    FK2Arg::Named(TEXT("WorldContextObject"), F.Self()),
                    FK2Arg::Out(FoundTopBars, TEXT("FoundWidgets")),
                    FK2Arg::Named(TEXT("WidgetClass"), F.Cls(TopBarResClass)),
                    FK2Arg::Named(TEXT("TopLevelOnly"), F.Bool(false)),
                });
                F.ForEach(FoundTopBars, [&](const FK2Val&, const FK2Val& TopW) {
                    F.TryCast(TopW, TopBarResClass, [&](const FK2Val& TopBar) {
                        FK2Val PBox = F.ExtGet(TopBar, TopBarResClass, TEXT("ParentBox"));
                        F.SelfCall(TEXT("RefreshTopBarHellCoinsInPanel"), {
                            FK2Arg::Named(TEXT("ParentBox"), PBox),
                            FK2Arg::Named(TEXT("PC"),        PC),
                        });
                    });
                });

                // C. Auto-close help drawer if neither Bar Order Menu nor Combat HUD is currently open
                FK2Val PW = F.Var(TEXT("PlayerHUDWidget"));
                F.If(PW.IsValidObj(), [&] {
                    F.Set(TEXT("L_CombatOpen"), F.ExtGet(PW, PHUDClass, TEXT("bLastVisible")));
                });
                F.If(F.BoolAnd(F.Var(TEXT("bHelpDrawerOpen")), F.BoolAnd(!F.Var(TEXT("L_BarMenuOpen")), !F.Var(TEXT("L_CombatOpen")))), [&] {
                    F.SelfCall(TEXT("CloseHelpDrawer"));
                });
            });
        });
        F.End();
    }

    return !Diag.HasErrors();
}

} // namespace DGRK2
