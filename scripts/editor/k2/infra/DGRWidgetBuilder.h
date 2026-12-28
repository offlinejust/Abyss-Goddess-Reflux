#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "K2CommonOps.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "DGRBlueprintBuilder.h"

namespace DGRK2 {
namespace Infra {

struct FDGRTheme {
    UFont* NativeFont = nullptr;
    UTexture2D* BtnNormal = nullptr;
    UTexture2D* BtnHovered = nullptr;
    UTexture2D* BtnPressed = nullptr;
    UTexture2D* DialogueBox = nullptr;

    FLinearColor AccentPink  = FLinearColor(1.00f, 0.00f, 0.353f, 1.0f);
    FLinearColor Gold        = FLinearColor(1.00f, 0.85f, 0.36f,  1.0f);
    FLinearColor DarkPanel   = FLinearColor(0.055f, 0.048f, 0.058f, 1.0f);
    FLinearColor Translucent = FLinearColor(0.085f, 0.072f, 0.082f, 0.94f);
    FLinearColor DangerRed   = FLinearColor(0.88f, 0.16f, 0.24f,  1.0f);
    FLinearColor White       = FLinearColor::White;
    FLinearColor MutedText   = FLinearColor(0.78f, 0.76f, 0.80f,  1.0f);

    static FDGRTheme LoadDefault() {
        FDGRTheme Theme;
        Theme.NativeFont = Cast<UFont>(DGRBP::GetOrCreateVanillaStubAsset(
            TEXT("/Game/Art/Fonts"), TEXT("Acumin_Pro_Condensed"), UFont::StaticClass()));
        Theme.BtnNormal   = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Normal.T_DGR_UI_Btn_Normal"));
        Theme.BtnHovered  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Hovered.T_DGR_UI_Btn_Hovered"));
        Theme.BtnPressed  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_Btn_Pressed.T_DGR_UI_Btn_Pressed"));
        Theme.DialogueBox = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/Common/T_DGR_UI_DialogueBox.T_DGR_UI_DialogueBox"));
        return Theme;
    }
};

struct FWidgetFontSpec {
    const TCHAR* WidgetVarName;
    int32 FontSize;
    int32 OutlineSize = 0;
};

class FWidgetTreeBuilder {
public:
    UWidgetTree* Tree = nullptr;
    FDGRTheme Theme;

    FWidgetTreeBuilder(UWidgetTree* InTree, const FDGRTheme& InTheme)
        : Tree(InTree), Theme(InTheme) {}

    UCanvasPanel* MakeRootCanvas(FName Name = TEXT("RootCanvas"),
                                 ESlateVisibility Vis = ESlateVisibility::SelfHitTestInvisible) {
        UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
        Root->SetVisibility(Vis);
        Tree->RootWidget = Root;
        return Root;
    }

    UTextBlock* AddTextBlock(FName Name, const TCHAR* DefaultText, int32 FontSize,
                             const FLinearColor& Color = FLinearColor::White,
                             bool bWithShadow = false) {
        UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetText(FText::FromString(DefaultText));
        FSlateFontInfo FI = TB->Font;
        if (Theme.NativeFont) FI.FontObject = Theme.NativeFont;
        FI.Size = FontSize;
        TB->SetFont(FI);
        TB->SetColorAndOpacity(FSlateColor(Color));
        if (bWithShadow) {
            TB->SetShadowOffset(FVector2D(2.0f, 2.0f));
            TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
        }
        return TB;
    }

    UImage* AddImage(FName Name, const FVector2D& BrushSize, UTexture2D* OptTex = nullptr) {
        UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Img->bIsVariable = true;
        Img->SetBrushSize(BrushSize);
        if (OptTex) {
            Img->SetBrushFromTexture(OptTex, false);
        }
        return Img;
    }

    void ApplyStandardButtonStyle(UButton* Btn, const FMargin& Pad = FMargin(14.0f, 7.0f)) const {
        Btn->SetBackgroundColor(FLinearColor::White);
        FButtonStyle Style = Btn->WidgetStyle;
        if (Theme.BtnNormal && Theme.BtnHovered && Theme.BtnPressed) {
            auto SetBrush = [](FSlateBrush& B, UTexture2D* Tex, const FLinearColor& Tint) {
                B.SetResourceObject(Tex);
                B.DrawAs = ESlateBrushDrawType::Image;
                B.TintColor = FSlateColor(Tint);
            };
            SetBrush(Style.Normal,   Theme.BtnNormal,  FLinearColor::White);
            SetBrush(Style.Hovered,  Theme.BtnHovered, FLinearColor::White);
            SetBrush(Style.Pressed,  Theme.BtnPressed, FLinearColor::White);
            SetBrush(Style.Disabled, Theme.BtnNormal,  FLinearColor(0.45f, 0.45f, 0.45f, 0.75f));
        } else {
            Style.Normal.TintColor   = FSlateColor(FLinearColor(0.137f, 0.122f, 0.125f, 0.98f));
            Style.Hovered.TintColor  = FSlateColor(Theme.AccentPink);
            Style.Pressed.TintColor  = FSlateColor(FLinearColor(0.72f, 0.00f, 0.25f, 1.0f));
            Style.Disabled.TintColor = FSlateColor(FLinearColor(0.085f, 0.075f, 0.085f, 0.85f));
        }
        Style.NormalPadding = Pad;
        Style.PressedPadding = FMargin(Pad.Left, Pad.Top + 1.0f, Pad.Right, FMath::Max(0.0f, Pad.Bottom - 1.0f));
        Btn->SetStyle(Style);
    }

    void ApplyInvisibleButtonStyle(UButton* Btn) const {
        Btn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        FButtonStyle InvsStyle;
        FSlateBrush EmptyBrush;
        EmptyBrush.DrawAs = ESlateBrushDrawType::Image;
        EmptyBrush.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        InvsStyle.Normal = EmptyBrush;
        InvsStyle.Hovered = EmptyBrush;
        InvsStyle.Pressed = EmptyBrush;
        InvsStyle.Disabled = EmptyBrush;
        InvsStyle.NormalPadding = FMargin(0.0f);
        InvsStyle.PressedPadding = FMargin(0.0f);
        Btn->SetStyle(InvsStyle);
    }

    UScaleBox* WrapScaleDown(UTextBlock* TB, FName BoxName) {
        UScaleBox* SB = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), BoxName);
        SB->SetStretch(EStretch::ScaleToFit);
        SB->SetStretchDirection(EStretchDirection::DownOnly);
        SB->SetContent(TB);
        return SB;
    }

    UButton* AddStandardButton(FName BtnName, FName TextName, const TCHAR* Label, int32 FontSize = 15,
                               const FMargin& Pad = FMargin(14.0f, 7.0f)) {
        UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
        Btn->bIsVariable = true;
        ApplyStandardButtonStyle(Btn, Pad);
        Btn->AddChild(WrapScaleDown(AddTextBlock(TextName, Label, FontSize), *FString::Printf(TEXT("SB_%s"), *BtnName.ToString())));
        return Btn;
    }

    UButton* AddInvisibleButton(FName BtnName) {
        UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), BtnName);
        Btn->bIsVariable = true;
        ApplyInvisibleButtonStyle(Btn);
        return Btn;
    }

    UBorder* AddCanvasBorder(UCanvasPanel* Root, FName Name, const FAnchors& Anch, const FMargin& Offsets,
                             const FVector2D& Align, const FLinearColor& Color, bool bUseDialogueTex = true,
                             const FMargin& Padding = FMargin(14.0f, 10.0f), bool bAutoSize = true) {
        UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        Border->bIsVariable = true;
        if (bUseDialogueTex && Theme.DialogueBox) {
            Border->SetBrushFromTexture(Theme.DialogueBox);
            Border->SetBrushColor(FLinearColor(1.0f, 1.0f, 1.0f, Color.A));
        } else {
            Border->SetBrushColor(Color);
        }
        Border->SetPadding(Padding);
        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Border)) {
            S->SetAnchors(Anch);
            S->SetOffsets(Offsets);
            S->SetAlignment(Align);
            S->SetAutoSize(bAutoSize);
        }
        return Border;
    }

    void MarkAllVariables() const {
        TArray<UWidget*> All;
        Tree->GetAllWidgets(All);
        for (UWidget* W : All) {
            if (W) W->bIsVariable = true;
        }
    }
};

// ============================================================================
// Runtime UMG K2 Helpers
// ============================================================================
inline void SetTextBlockString(FK2Builder& F, FName TextWidgetVar, const FK2Val& StrVal) {
    F.CallOn(F.Var(TextWidgetVar), UTextBlock::StaticClass(), TEXT("SetText"), {
        K2Ops::StringToText(F, StrVal),
    });
}

inline void SetWidgetVisibility(FK2Builder& F, FName WidgetVar, ESlateVisibility Vis) {
    F.CallOn(F.Var(WidgetVar), UWidget::StaticClass(), TEXT("SetVisibility"), {
        FK2Arg::Named(TEXT("InVisibility"), F.Enum(StaticEnum<ESlateVisibility>(), static_cast<int64>(Vis))),
    });
}

inline void SetWidgetVisibilityIf(FK2Builder& F, FName WidgetVar, const FK2Val& bShow,
                                  ESlateVisibility TrueVis = ESlateVisibility::SelfHitTestInvisible,
                                  ESlateVisibility FalseVis = ESlateVisibility::Collapsed) {
    F.IfElse(bShow,
        [&] { SetWidgetVisibility(F, WidgetVar, TrueVis); },
        [&] { SetWidgetVisibility(F, WidgetVar, FalseVis); });
}

inline void SetWidgetEnabled(FK2Builder& F, FName WidgetVar, const FK2Val& bEnabled) {
    F.CallOn(F.Var(WidgetVar), UWidget::StaticClass(), TEXT("SetIsEnabled"), {
        FK2Arg::Named(TEXT("bInIsEnabled"), bEnabled),
    });
}

inline void SetTextColor(FK2Builder& F, FName TextWidgetVar, const FK2Val& LinearColorVal) {
    F.CallOn(F.Var(TextWidgetVar), UTextBlock::StaticClass(), TEXT("SetColorAndOpacity"), {
        FK2Arg::Named(TEXT("InColorAndOpacity"), K2Ops::MakeSlateColor(F, LinearColorVal)),
    });
}

inline void SetImageFromPath(FK2Builder& F, FName ImageVar, const FK2Val& PathStr, bool bMatchSize = false) {
    F.If(K2Ops::StringLength(F, PathStr) > 0, [&] {
        FK2Val Tex = F.LoadAsset(PathStr, UTexture2D::StaticClass());
        F.If(Tex.IsValidObj(), [&] {
            F.CallOn(F.Var(ImageVar), UImage::StaticClass(), TEXT("SetBrushFromTexture"), {
                FK2Arg::Named(TEXT("Texture"), Tex),
                FK2Arg::Named(TEXT("bMatchSize"), F.Bool(bMatchSize)),
            });
        });
    });
}

inline void SetProgressBarPercent(FK2Builder& F, FName BarVar, const FK2Val& CurInt, const FK2Val& MaxInt) {
    FK2Val CurF = K2Ops::IntToFloat(F, CurInt);
    FK2Val MaxF = K2Ops::IntToFloat(F, K2Ops::MaxInt(F, MaxInt, F.Int(1)));
    FK2Val Pct = K2Ops::ClampFloat(F, CurF / MaxF, F.Float(0.0f), F.Float(1.0f));
    F.CallOn(F.Var(BarVar), UProgressBar::StaticClass(), TEXT("SetPercent"), { Pct });
}

inline void EmitConstructFonts(FK2Builder& Ev, const TArray<FWidgetFontSpec>& Specs,
                               const TCHAR* PrimaryFontPath = nullptr) {
    FK2Val FallbackFont = Ev.LoadAsset(
        Ev.Str(TEXT("/Game/Art/Fonts/Acumin_Pro_Condensed.Acumin_Pro_Condensed")), UFont::StaticClass());
    FK2Val ChosenFont = FallbackFont;
    if (PrimaryFontPath && *PrimaryFontPath) {
        FK2Val PrimaryFont = Ev.LoadAsset(Ev.Str(PrimaryFontPath), UFont::StaticClass());
        ChosenFont = Ev.Select(PrimaryFont.IsValidObj(), FK2Emitter::PinObject(UFont::StaticClass()),
            [&] { return PrimaryFont; },
            [&] { return FallbackFont; });
    }
    Ev.If(ChosenFont.IsValidObj(), [&] {
        for (const FWidgetFontSpec& Sp : Specs) {
            TArray<FK2FieldInit> Fields = {
                { TEXT("FontObject"), ChosenFont },
                { TEXT("Size"), Ev.Int(Sp.FontSize) },
            };
            if (Sp.OutlineSize > 0) {
                FK2Val Outl = Ev.MakeStruct(FFontOutlineSettings::StaticStruct(), {
                    { TEXT("OutlineSize"),  Ev.Int(Sp.OutlineSize) },
                    { TEXT("OutlineColor"), K2Ops::MakeLinearColor(Ev, 0.0f, 0.0f, 0.0f, 1.0f) },
                });
                Fields.Add({ TEXT("OutlineSettings"), Outl });
            }
            FK2Val FI = Ev.MakeStruct(FSlateFontInfo::StaticStruct(), Fields);
            Ev.CallOn(Ev.Var(Sp.WidgetVarName), UTextBlock::StaticClass(), TEXT("SetFont"), {
                FK2Arg::Named(TEXT("InFontInfo"), FI),
            });
        }
    });
}

} // namespace Infra
} // namespace DGRK2
