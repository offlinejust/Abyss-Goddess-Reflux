#include "DGRK2PlayerHUDInternal.h"
#include "DGRK2DevCheats.h"
#include "infra/DGRMaterialBuilder.h"

#include "CommunicationComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PlayerCharacter.h"
#include "WindowWidget.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

void AddPouredBeersWidgetsOnPlayerHUD(FWidgetTreeBuilder& UI, UHorizontalBox* RowActions, UVerticalBox* TopLeftVBox, UBlueprint* WBP, FK2Diag& Diag) {
    if (!RowActions || !TopLeftVBox) return;

    UButton* BtnBeers = UI.AddStandardButton(TEXT("BtnPouredBeers"), TEXT("TxtPouredBeersBtn"), TEXT("Стопки"), 14, FMargin(8.0f, 3.0f));
    BtnBeers->IsFocusable = false;
    BtnBeers->SetVisibility(ESlateVisibility::Collapsed);
    if (UHorizontalBoxSlot* HS = RowActions->AddChildToHorizontalBox(BtnBeers)) {
        HS->SetPadding(FMargin(6.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }

    UBorder* BoxBeers = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxPouredBeers"));
    BoxBeers->SetBrushColor(FLinearColor(0.055f, 0.048f, 0.080f, 0.94f));
    BoxBeers->SetPadding(FMargin(14.0f, 10.0f));
    BoxBeers->SetVisibility(ESlateVisibility::Collapsed);

    USizeBox* BeersSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PouredBeersSizeBox"));
    BeersSB->SetWidthOverride(370.0f);
    BoxBeers->SetContent(BeersSB);

    UVerticalBox* BeersV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PouredBeersVBox"));
    BeersSB->SetContent(BeersV);

    FFloatProperty* WrapP = FindFProperty<FFloatProperty>(UTextLayoutWidget::StaticClass(), TEXT("WrapTextAt"));
    UTextBlock* TitleTB = UI.AddTextBlock(TEXT("TxtPouredBeersTitle"), TEXT("РАЗЛИТЫЕ НАПИТКИ"), 14, UI.Theme.Gold, true);
    if (UVerticalBoxSlot* VS = BeersV->AddChildToVerticalBox(TitleTB)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
        VS->SetHorizontalAlignment(HAlign_Left);
    }
    UTextBlock* NoteTB = UI.AddTextBlock(TEXT("TxtPouredBeersNote"), TEXT("Порядок, в котором разлито пиво, неизвестен"), 12, UI.Theme.AccentPink);
    NoteTB->SetAutoWrapText(true);
    if (WrapP) WrapP->SetPropertyValue_InContainer(NoteTB, 336.0f);
    if (UVerticalBoxSlot* VS = BeersV->AddChildToVerticalBox(NoteTB)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    for (int32 i = 0; i < 3; ++i) {
        UHorizontalBox* Row = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("PouredBeerRow%d"), i));
        UImage* Icon = UI.AddImage(*FString::Printf(TEXT("ImgPouredBeer%d"), i), FVector2D(36.0f, 36.0f));
        if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(Icon)) {
            HS->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
            HS->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* NameTB = UI.AddTextBlock(*FString::Printf(TEXT("TxtPouredBeerName%d"), i), TEXT(""), 13, UI.Theme.White, true);
        NameTB->SetAutoWrapText(true);
        if (WrapP) WrapP->SetPropertyValue_InContainer(NameTB, 230.0f);
        if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(NameTB)) {
            HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            HS->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* AlcTB = UI.AddTextBlock(*FString::Printf(TEXT("TxtPouredBeerAlc%d"), i), TEXT("+1"), 14, UI.Theme.Gold, true);
        AlcTB->SetAutoWrapText(false);
        if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(AlcTB)) {
            HS->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
            HS->SetHorizontalAlignment(HAlign_Right);
            HS->SetVerticalAlignment(VAlign_Center);
        }
        if (UVerticalBoxSlot* VS = BeersV->AddChildToVerticalBox(Row)) {
            VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, i < 2 ? 5.0f : 0.0f));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    if (UVerticalBoxSlot* BS = TopLeftVBox->AddChildToVerticalBox(BoxBeers)) {
        BS->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
        BS->SetHorizontalAlignment(HAlign_Left);
    }

    FK2VarSpec Sp;
    Sp.DefaultValue = TEXT("false");
    FK2Emitter::AddVariable(WBP, TEXT("bPouredBeersOpen"), FK2Emitter::PinBool(), Sp, Diag);
}

bool BuildPlayerHUDAnimations(UWidgetBlueprint* WBP, const FHUDClasses& C, FK2Diag& Diag) {
    const FEdGraphPinType FltT  = FK2Emitter::PinFloat();
    const FEdGraphPinType CharT = FK2Emitter::PinObject(APlayerCharacter::StaticClass());
    const FEdGraphPinType TxtT  = FK2Emitter::PinText();

    // 1. Dwarf shout forwarding handlers (guarded by bLastVisible so cached HUD never fires outside round)
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleDwarfSubtitleShout"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"),   CharT),
            FK2ParamSpec::In(TEXT("InText"),     TxtT),
            FK2ParamSpec::In(TEXT("InDuration"), FltT),
        });
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            FK2Val SubW = Ev.Var(TEXT("RoundVanillaHUDSubtitles"));
            Ev.If(SubW.IsValidObj(), [&] {
                Ev.CallOn(SubW, C.HUDSub, TEXT("OnSubtitleShoutStart"), {
                    FK2Arg::Named(TEXT("InSender"),   Ev.Param(TEXT("InSender"))),
                    FK2Arg::Named(TEXT("InText"),     Ev.Param(TEXT("InText"))),
                    FK2Arg::Named(TEXT("InDuration"), Ev.Param(TEXT("InDuration"))),
                });
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("HandleDwarfPlayerShout"), Diag, {
            FK2ParamSpec::In(TEXT("InSender"),   CharT),
            FK2ParamSpec::In(TEXT("InText"),     TxtT),
            FK2ParamSpec::In(TEXT("InDuration"), FltT),
        });
        Ev.If(Ev.Var(TEXT("bLastVisible")), [&] {
            FK2Val SubW = Ev.Var(TEXT("RoundVanillaHUDSubtitles"));
            Ev.If(SubW.IsValidObj(), [&] {
                Ev.CallOn(SubW, C.HUDSub, TEXT("OnPlayerShoutStart"), {
                    FK2Arg::Named(TEXT("InSender"),   Ev.Param(TEXT("InSender"))),
                    FK2Arg::Named(TEXT("InText"),     Ev.Param(TEXT("InText"))),
                    FK2Arg::Named(TEXT("InDuration"), Ev.Param(TEXT("InDuration"))),
                });
            });
        });
        Ev.End();
    }

    // 2. RebindDwarfSubtitles() — avoids double-firing if vanilla HUD_Subtitles already bound to CurrentComm,
    //    and rebinds cleanly if the player swapped dwarf class while W_DGR_PlayerHUD stayed cached in WindowManager.
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RebindDwarfSubtitles"), Diag);
        FK2Val SubW = F.Var(TEXT("RoundVanillaHUDSubtitles"));
        F.If(SubW.IsValidObj(), [&] {
            FK2Val Pawn = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayerPawn"));
            F.TryCast(Pawn, APlayerCharacter::StaticClass(), [&](const FK2Val& Ch) {
                FK2Val CurComm = F.CallOn(Ch, APlayerCharacter::StaticClass(), TEXT("GetCommunicationComponent"));
                F.If(CurComm.IsValidObj(), [&] {
                    FK2Val VanillaComm = F.ExtGet(SubW, C.HUDSub, TEXT("Communication"));
                    FK2Val AlreadySame = F.BoolOr(CurComm == F.Var(TEXT("BoundDwarfCommComp")), CurComm == VanillaComm);
                    F.If(!AlreadySame, [&] {
                        FK2Val OldC = F.Var(TEXT("BoundDwarfCommComp"));
                        F.If(OldC.IsValidObj(), [&] {
                            F.UnbindDelegate(OldC, UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleDwarfSubtitleShout"));
                            F.UnbindDelegate(OldC, UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleDwarfPlayerShout"));
                        });
                        F.BindDelegate(CurComm, UCommunicationComponent::StaticClass(), TEXT("OnSubtitleShout"), TEXT("HandleDwarfSubtitleShout"));
                        F.BindDelegate(CurComm, UCommunicationComponent::StaticClass(), TEXT("OnPlayerShout"),   TEXT("HandleDwarfPlayerShout"));
                        F.Set(TEXT("BoundDwarfCommComp"), CurComm);
                        F.ExtSet(SubW, C.HUDSub, TEXT("Communication"), CurComm);
                        F.Set(TEXT("DwarfSubRebindCount"), F.Var(TEXT("DwarfSubRebindCount")) + 1);
                    });
                });
            });
        });
        F.End();
    }

    // 3. UpdateGlassTooltip() — displays DRG beer description + mapped DGR card below top-left finish menu
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("UpdateGlassTooltip"), Diag);
        F.Local(TEXT("L_ShowTip"), F.Bool(false));
        FK2Val GIdx = F.Var(TEXT("LocalHoveredGlassIdx"));
        F.If(F.BoolAnd(F.Var(TEXT("bGlassHoverActive")), F.BoolAnd(GIdx >= 0, GIdx < F.ArrLen(F.Var(TEXT("CachedBoardDrinkIDs"))))), [&] {
            FK2Val IsOpen = F.Select(GIdx < F.ArrLen(F.Var(TEXT("CachedBoardGlassOpened"))), FK2Emitter::PinBool(),
                [&] { return F.ArrGet(F.Var(TEXT("CachedBoardGlassOpened")), GIdx); },
                [&] { return F.Bool(false); });
            FK2Val IsBrk  = F.Select(GIdx < F.ArrLen(F.Var(TEXT("CachedBoardGlassBroken"))), FK2Emitter::PinBool(),
                [&] { return F.ArrGet(F.Var(TEXT("CachedBoardGlassBroken")), GIdx); },
                [&] { return F.Bool(false); });
            F.If(F.BoolAnd(F.BoolOr(IsOpen, F.Var(TEXT("CachedBattlePhase")) == 1), !IsBrk), [&] {
                FK2Val DID = F.ArrGet(F.Var(TEXT("CachedBoardDrinkIDs")), GIdx);
                FK2Val bOk, DN, DD, AlcT, CN, CD;
                F.Call(C.Loc, TEXT("GetDrinkCardTooltipByID"), {
                    FK2Arg::Named(TEXT("DrinkID"),         DID),
                    FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                    FK2Arg::Out(bOk,  TEXT("bFound")),
                    FK2Arg::Out(DN,   TEXT("DrinkName")),
                    FK2Arg::Out(DD,   TEXT("DrinkDesc")),
                    FK2Arg::Out(AlcT, TEXT("AlcoholText")),
                    FK2Arg::Out(CN,   TEXT("CardName")),
                    FK2Arg::Out(CD,   TEXT("CardDesc")),
                });
                F.If(bOk, [&] {
                    F.Set(TEXT("L_ShowTip"), true);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerName"), DN);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerAlc"),  AlcT);
                    SetTextBlockString(F, TEXT("TxtGlassTipBeerDesc"), DD);
                    SetTextBlockString(F, TEXT("TxtGlassTipCardName"), CN);
                    SetTextBlockString(F, TEXT("TxtGlassTipCardDesc"), CD);
                });
            });
        });
        SetWidgetVisibilityIf(F, TEXT("GlassTooltipBox"), F.Var(TEXT("L_ShowTip")));
        F.End();
    }

    // 4. Fullscreen 1P Pukey Kiss Video (MD_UI SubUV material on 8x8 2-page atlas @ 11.25fps = 11.38s; never blocks input!)
    UMaterialInterface* UISubUVMat = nullptr;
    {
        FString MatErr;
        Infra::FMaterialGraphBuilder MB;
        if (MB.Begin(TEXT("/Game/DGR_Mod/Media/Materials"), TEXT("M_DGR_UI_SubUV"), MatErr, true)) {
            MB.Mat->MaterialDomain = MD_UI;
            MB.Mat->BlendMode = BLEND_Translucent;
            MB.Mat->SetShadingModel(MSM_Unlit);
            Infra::FSubUVSamplerResult SubUV = MB.BuildSubUVSampler(TEXT("SubUVTex"), 0.002f);
            UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page0.T_DGR_PukeyKiss_Page0"));
            if (!DefTex) DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
            if (SubUV.TextureSample && DefTex) {
                SubUV.TextureSample->Texture = DefTex;
                SubUV.TextureSample->SamplerType = SAMPLERTYPE_Color;
            }
            MB.Mat->EmissiveColor.Connect(0, SubUV.TextureSample);
            MB.Mat->Opacity.Connect(4, SubUV.TextureSample);
            UISubUVMat = MB.FinalizeAndSave(MatErr);
        }
        if (!UISubUVMat) {
            Diag.Error(TEXT("PlayerHUDAnimations"), FString::Printf(TEXT("Failed to build M_DGR_UI_SubUV: %s"), *MatErr));
            return false;
        }
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("PlayPukeyKissVideo"), Diag);
        F.If(F.Var(TEXT("bLastVisible")), [&] {
            F.Set(TEXT("bPukeyKissVideoPlaying"), true);
            F.Set(TEXT("PukeyKissElapsed"),       0.0f);
            F.Set(TEXT("PukeyKissCurPage"),       0);
            F.If(!F.Var(TEXT("PukeyKissMID")).IsValidObj(), [&] {
                FK2Val NewMID = F.Call(UKismetMaterialLibrary::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                    FK2Arg::Named(TEXT("WorldContextObject"), F.Self()),
                    FK2Arg::Named(TEXT("Parent"),             F.Obj(UISubUVMat, UMaterialInterface::StaticClass())),
                });
                F.Set(TEXT("PukeyKissMID"), NewMID);
            });
            F.If(!F.Var(TEXT("CachedPukeyTex0")).IsValidObj(), [&] {
                F.Set(TEXT("CachedPukeyTex0"), F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page0.T_DGR_PukeyKiss_Page0")), UTexture2D::StaticClass()));
            });
            F.If(F.Var(TEXT("PukeyKissMID")).IsValidObj(), [&] {
                F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                    FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("Cols"))), FK2Arg::Named(TEXT("Value"), F.Float(8.0f)),
                });
                F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                    FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("Rows"))), FK2Arg::Named(TEXT("Value"), F.Float(8.0f)),
                });
                F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                    FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("FrameIndex"))), FK2Arg::Named(TEXT("Value"), F.Float(0.0f)),
                });
                F.If(F.Var(TEXT("CachedPukeyTex0")).IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), {
                        FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("SubUVTex"))), FK2Arg::Named(TEXT("Value"), F.Var(TEXT("CachedPukeyTex0"))),
                    });
                });
                F.CallOn(F.Var(TEXT("ImgPukeyKissFrame")), UImage::StaticClass(), TEXT("SetBrushFromMaterial"), {
                    FK2Arg::Named(TEXT("Material"), F.Var(TEXT("PukeyKissMID"))),
                });
                F.CallOn(F.Var(TEXT("ImgPukeyKissFrame")), UImage::StaticClass(), TEXT("SetBrushSize"), {
                    FK2Arg::Named(TEXT("DesiredSize"), K2Ops::MakeVector2D(F, F.Float(1920.0f), F.Float(1080.0f))),
                });
            });
            SetWidgetVisibility(F, TEXT("PukeyKissOverlay"), ESlateVisibility::HitTestInvisible);
        });
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("StopPukeyKissVideo"), Diag);
        F.Set(TEXT("bPukeyKissVideoPlaying"), false);
        F.Set(TEXT("PukeyKissElapsed"),       0.0f);
        F.Set(TEXT("PukeyKissCurPage"),       -1);
        SetWidgetVisibility(F, TEXT("PukeyKissOverlay"), ESlateVisibility::Collapsed);
        F.End();
    }
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("TickPukeyKissVideo"), Diag, {
            FK2ParamSpec::In(TEXT("DeltaSeconds"), FltT),
        });
        F.If(F.Var(TEXT("bPukeyKissVideoPlaying")), [&] {
            F.Set(TEXT("PukeyKissElapsed"), F.Var(TEXT("PukeyKissElapsed")) + F.Param(TEXT("DeltaSeconds")));
            F.Local(TEXT("L_Frame"), FloorFloat(F, F.Var(TEXT("PukeyKissElapsed")) * 11.25f));
            F.IfElse(F.Var(TEXT("L_Frame")) >= 128, [&] {
                F.SelfCall(TEXT("StopPukeyKissVideo"));
            }, [&] {
                F.Local(TEXT("L_Page"), F.Var(TEXT("L_Frame")) / 64);
                F.If(F.Var(TEXT("L_Page")) != F.Var(TEXT("PukeyKissCurPage")), [&] {
                    F.Set(TEXT("PukeyKissCurPage"), F.Var(TEXT("L_Page")));
                    F.IfElse(F.Var(TEXT("L_Page")) == 0, [&] {
                        F.If(!F.Var(TEXT("CachedPukeyTex0")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedPukeyTex0"), F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page0.T_DGR_PukeyKiss_Page0")), UTexture2D::StaticClass()));
                        });
                        F.IfAnd({ [&] { return F.Var(TEXT("PukeyKissMID")).IsValidObj(); }, [&] { return F.Var(TEXT("CachedPukeyTex0")).IsValidObj(); } }, [&] {
                            F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), {
                                FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("SubUVTex"))), FK2Arg::Named(TEXT("Value"), F.Var(TEXT("CachedPukeyTex0"))),
                            });
                        });
                    }, [&] {
                        F.If(!F.Var(TEXT("CachedPukeyTex1")).IsValidObj(), [&] {
                            F.Set(TEXT("CachedPukeyTex1"), F.LoadAsset(F.Str(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_Page1.T_DGR_PukeyKiss_Page1")), UTexture2D::StaticClass()));
                        });
                        F.IfAnd({ [&] { return F.Var(TEXT("PukeyKissMID")).IsValidObj(); }, [&] { return F.Var(TEXT("CachedPukeyTex1")).IsValidObj(); } }, [&] {
                            F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetTextureParameterValue"), {
                                FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("SubUVTex"))), FK2Arg::Named(TEXT("Value"), F.Var(TEXT("CachedPukeyTex1"))),
                            });
                        });
                    });
                });
                F.If(F.Var(TEXT("PukeyKissMID")).IsValidObj(), [&] {
                    FK2Val LocalF = F.Var(TEXT("L_Frame")) % 64;
                    F.CallOn(F.Var(TEXT("PukeyKissMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), {
                        FK2Arg::Named(TEXT("ParameterName"), F.Name(TEXT("FrameIndex"))), FK2Arg::Named(TEXT("Value"), IntToFloat(F, LocalF)),
                    });
                });
            });
        });
        F.End();
    }

    // 5. Poured Beers Panel (Phase 3 & Phase 5 only; displays sorted DrinkIDs so shuffled glass order is NEVER leaked!)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("RefreshPouredBeersPanel"), Diag);
        FK2Val Ph = F.Var(TEXT("CachedBattlePhase"));
        FK2Val Allowed = F.BoolOr(Ph == 3, Ph == 5);
        FK2Val Col;
        F.Call(C.Loc, TEXT("ResolveDGRLocale"), {
            FK2Arg::Named(TEXT("InCulture"), F.Str(TEXT(""))),
            FK2Arg::Out(Col, TEXT("LocaleColumn")),
        });
        FK2Val IsRu = StringEqualsIgnoreCase(F, Col, F.Str(TEXT("ru")));
        SetTextBlockString(F, TEXT("TxtPouredBeersBtn"),   SelectString(F, IsRu, F.Str(TEXT("Стопки")),   F.Str(TEXT("Shots"))));
        SetTextBlockString(F, TEXT("TxtPouredBeersTitle"), SelectString(F, IsRu, F.Str(TEXT("РАЗЛИТЫЕ НАПИТКИ")), F.Str(TEXT("POURED DRINKS"))));
        SetTextBlockString(F, TEXT("TxtPouredBeersNote"),  SelectString(F, IsRu,
            F.Str(TEXT("Порядок, в котором разлито пиво, неизвестен")),
            F.Str(TEXT("The order of poured beers is unknown"))));

        SetWidgetVisibilityIf(F, TEXT("BtnPouredBeers"), Allowed, ESlateVisibility::Visible);
        F.If(!Allowed, [&] {
            F.Set(TEXT("bPouredBeersOpen"), false);
        });
        FK2Val ShowPanel = F.BoolAnd(Allowed, F.Var(TEXT("bPouredBeersOpen")));
        F.IfElse(ShowPanel, [&] {
            FK2Val IDs = F.Var(TEXT("CachedBoardDrinkIDs"));
            F.If(F.ArrLen(IDs) >= 3, [&] {
                F.Local(TEXT("S0"), F.ArrGet(IDs, 0));
                F.Local(TEXT("S1"), F.ArrGet(IDs, 1));
                F.Local(TEXT("S2"), F.ArrGet(IDs, 2));
                F.Local(TEXT("Tmp"), F.Int(0));
                auto SwapIfGt = [&](const TCHAR* A, const TCHAR* B) {
                    F.If(F.Var(A) > F.Var(B), [&] {
                        F.Set(TEXT("Tmp"), F.Var(A));
                        F.Set(A, F.Var(B));
                        F.Set(B, F.Var(TEXT("Tmp")));
                    });
                };
                // 3-element sorting network guarantees S0 <= S1 <= S2 (zero positional leak!)
                SwapIfGt(TEXT("S0"), TEXT("S1"));
                SwapIfGt(TEXT("S1"), TEXT("S2"));
                SwapIfGt(TEXT("S0"), TEXT("S1"));

                const TCHAR* SVars[3] = { TEXT("S0"), TEXT("S1"), TEXT("S2") };
                for (int32 i = 0; i < 3; ++i) {
                    FK2Val DID = F.Var(SVars[i]);
                    FK2Val DN, IconP, BaseAlc;
                    F.Call(C.Loc, TEXT("GetDrinkDisplayInfo"), {
                        FK2Arg::Named(TEXT("DrinkID"),         DID),
                        FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(DN,      TEXT("Name")),
                        FK2Arg::Out(IconP,   TEXT("IconPath")),
                        FK2Arg::Out(BaseAlc, TEXT("Alcohol")),
                    });
                    SetImageFromPath(F, *FString::Printf(TEXT("ImgPouredBeer%d"), i), IconP);
                    SetTextBlockString(F, *FString::Printf(TEXT("TxtPouredBeerName%d"), i), DN);
                    FK2Val AlcS = SelectString(F, DID == 120, F.Str(TEXT("X")),
                        SelectString(F, BaseAlc >= 0, F.Str(TEXT("+")) + IntToString(F, BaseAlc), IntToString(F, BaseAlc)));
                    SetTextBlockString(F, *FString::Printf(TEXT("TxtPouredBeerAlc%d"), i), AlcS);
                }
            });
            SetWidgetVisibility(F, TEXT("BoxPouredBeers"), ESlateVisibility::SelfHitTestInvisible);
        }, [&] {
            SetWidgetVisibility(F, TEXT("BoxPouredBeers"), ESlateVisibility::Collapsed);
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnClick_PouredBeersToggle"), Diag);
        Ev.If(Ev.BoolOr(Ev.Var(TEXT("CachedBattlePhase")) == 3, Ev.Var(TEXT("CachedBattlePhase")) == 5), [&] {
            PlayHUDClickSE(Ev, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_ClickButton.SW_DGR_ClickButton"));
            Ev.Set(TEXT("bPouredBeersOpen"), !Ev.Var(TEXT("bPouredBeersOpen")));
            Ev.SelfCall(TEXT("RefreshPouredBeersPanel"));
        });
        Ev.End();
    }

    // 6. OnClosed override (UWindowWidget) — always clear bLastVisible, stop Pukey Kiss video, close help drawer, and restore native Space Rig HUD
    {
        FK2Builder Ev = FK2Builder::BeginEvent(WBP, UWindowWidget::StaticClass(), TEXT("OnClosed"), Diag);
        Ev.Set(TEXT("bLastVisible"), false);
        Ev.Set(TEXT("bPouredBeersOpen"), false);
        Ev.SelfCall(TEXT("StopPukeyKissVideo"));
        SetWidgetVisibility(Ev, TEXT("GlassTooltipBox"), ESlateVisibility::Collapsed);
        SetWidgetVisibility(Ev, TEXT("BoxPouredBeers"),  ESlateVisibility::Collapsed);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), C.Bridge, [&](const FK2Val& Br) {
            Ev.CallOn(Br, C.Bridge, TEXT("CloseHelpDrawer"));
            Ev.CallOn(Br, C.Bridge, TEXT("RestoreVanillaSpaceRigHUD"));
        });
        Ev.End();
    }

    AddDevCheatEventsOnPlayerHUD(WBP, C.Bridge, Diag);

    return !Diag.HasErrors();
}

} // namespace DGRK2
