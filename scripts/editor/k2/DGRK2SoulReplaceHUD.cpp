#include "DGRK2SoulReplaceHUD.h"

#include "DGRBlueprintBuilder.h"
#include "K2Builder.h"

#include "AssetRegistryModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "GameFunctionLibrary.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionFloor.h"
#include "Materials/MaterialExpressionFmod.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "WindowManager.h"

namespace DGRK2 {

namespace {

// Creates or loads a clean MD_UI Translucent SubUV material so UImage plays 5x5 ghost flipbooks at 24 fps!
UMaterial* GetOrCreateSoulSpriteUIMaterial(FString& OutErr) {
    const FString PkgName = TEXT("/Game/DGR_Mod/UI/M_DGR_SoulSprite_UI");
    if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *(PkgName + TEXT(".M_DGR_SoulSprite_UI")))) {
        if (Existing->MaterialDomain == MD_UI) return Existing;
    }

    UPackage* Pkg = CreatePackage(*PkgName);
    UMaterial* Mat = NewObject<UMaterial>(Pkg, TEXT("M_DGR_SoulSprite_UI"), RF_Public | RF_Standalone);
    if (!Mat) {
        OutErr = TEXT("Failed to allocate M_DGR_SoulSprite_UI");
        return nullptr;
    }
    Mat->MaterialDomain = MD_UI;
    Mat->BlendMode = BLEND_Translucent;

    auto MakeScalar = [&](FName Name, float Def) {
        auto* P = NewObject<UMaterialExpressionScalarParameter>(Mat);
        P->ParameterName = Name; P->DefaultValue = Def;
        Mat->Expressions.Add(P);
        return P;
    };
    auto* PCols  = MakeScalar(TEXT("Cols"), 5.0f);
    auto* PRows  = MakeScalar(TEXT("Rows"), 5.0f);
    auto* PFrame = MakeScalar(TEXT("FrameIndex"), 0.0f);

    auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat); Mat->Expressions.Add(UV);
    auto* UMask = NewObject<UMaterialExpressionComponentMask>(Mat); UMask->R = 1; UMask->G = 0; UMask->B = 0; UMask->A = 0;
    UMask->Input.Expression = UV; Mat->Expressions.Add(UMask);
    auto* VMask = NewObject<UMaterialExpressionComponentMask>(Mat); VMask->R = 0; VMask->G = 1; VMask->B = 0; VMask->A = 0;
    VMask->Input.Expression = UV; Mat->Expressions.Add(VMask);

    auto* FmodN = NewObject<UMaterialExpressionFmod>(Mat); FmodN->A.Expression = PFrame; FmodN->B.Expression = PCols; Mat->Expressions.Add(FmodN);
    auto* ColIdx = NewObject<UMaterialExpressionFloor>(Mat); ColIdx->Input.Expression = FmodN; Mat->Expressions.Add(ColIdx);
    auto* DivFC  = NewObject<UMaterialExpressionDivide>(Mat); DivFC->A.Expression = PFrame; DivFC->B.Expression = PCols; Mat->Expressions.Add(DivFC);
    auto* RowIdx = NewObject<UMaterialExpressionFloor>(Mat); RowIdx->Input.Expression = DivFC; Mat->Expressions.Add(RowIdx);

    auto* SafeS = NewObject<UMaterialExpressionConstant>(Mat); SafeS->R = 0.988f; Mat->Expressions.Add(SafeS);
    auto* SafeB = NewObject<UMaterialExpressionConstant>(Mat); SafeB->R = 0.006f; Mat->Expressions.Add(SafeB);
    auto* UMul  = NewObject<UMaterialExpressionMultiply>(Mat); UMul->A.Expression = UMask; UMul->B.Expression = SafeS; Mat->Expressions.Add(UMul);
    auto* USafe = NewObject<UMaterialExpressionAdd>(Mat); USafe->A.Expression = UMul; USafe->B.Expression = SafeB; Mat->Expressions.Add(USafe);
    auto* VMul  = NewObject<UMaterialExpressionMultiply>(Mat); VMul->A.Expression = VMask; VMul->B.Expression = SafeS; Mat->Expressions.Add(VMul);
    auto* VSafe = NewObject<UMaterialExpressionAdd>(Mat); VSafe->A.Expression = VMul; VSafe->B.Expression = SafeB; Mat->Expressions.Add(VSafe);

    auto* UAdd  = NewObject<UMaterialExpressionAdd>(Mat); UAdd->A.Expression = USafe; UAdd->B.Expression = ColIdx; Mat->Expressions.Add(UAdd);
    auto* SubU  = NewObject<UMaterialExpressionDivide>(Mat); SubU->A.Expression = UAdd; SubU->B.Expression = PCols; Mat->Expressions.Add(SubU);
    auto* VAdd  = NewObject<UMaterialExpressionAdd>(Mat); VAdd->A.Expression = VSafe; VAdd->B.Expression = RowIdx; Mat->Expressions.Add(VAdd);
    auto* SubV  = NewObject<UMaterialExpressionDivide>(Mat); SubV->A.Expression = VAdd; SubV->B.Expression = PRows; Mat->Expressions.Add(SubV);
    auto* SubUV = NewObject<UMaterialExpressionAppendVector>(Mat); SubUV->A.Expression = SubU; SubUV->B.Expression = SubV; Mat->Expressions.Add(SubUV);

    auto* TexP = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
    TexP->ParameterName = TEXT("SubUVTex");
    TexP->Coordinates.Expression = SubUV;
    if (UTexture2D* DefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_GHOST_A.T_DGR_SubUV_PF_GHOST_A"))) {
        TexP->Texture = DefTex;
    }
    Mat->Expressions.Add(TexP);

    Mat->EmissiveColor.Connect(0, TexP);
    Mat->Opacity.Connect(4, TexP);

    Mat->PreEditChange(nullptr);
    Mat->PostEditChange();
    Pkg->MarkPackageDirty();
    FAssetRegistryModule::AssetCreated(Mat);
    const FString Filename = FPackageName::LongPackageNameToFilename(PkgName, FPackageName::GetAssetPackageExtension());
    UPackage::SavePackage(Pkg, Mat, RF_Public | RF_Standalone, *Filename, GError, nullptr, false, true, SAVE_NoError);
    return Mat;
}

} // namespace

UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr) {
    if (!SoulCatalogBP || !SoulCatalogBP->GeneratedClass || !BattleMathBP || !BattleMathBP->GeneratedClass) {
        OutErr = TEXT("Null SoulCatalogBP or BattleMathBP in BuildSoulReplaceHUDSkeleton");
        return nullptr;
    }

    UMaterial* SoulUIMat = GetOrCreateSoulSpriteUIMaterial(OutErr);
    if (!SoulUIMat) return nullptr;

    UTexture2D* ObiNormL = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiFocL  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L"));
    UTexture2D* ObiNormR = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* ObiFocR  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R"));
    UTexture2D* CoinTex  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/Sprites/Icons/Coin/T_COINFLIP_I_TYPEA.T_COINFLIP_I_TYPEA"));

    FK2Diag Diag;
    UWidgetBlueprint* WBP = Cast<UWidgetBlueprint>(FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod/UI"), TEXT("W_DGR_SoulReplaceHUD"),
        UUserWidget::StaticClass(), Diag, BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!WBP || !WBP->WidgetTree || Diag.HasErrors()) {
        OutErr = Diag.HasErrors() ? Diag.FormatSummary() : TEXT("Failed to create W_DGR_SoulReplaceHUD");
        return nullptr;
    }

    UWidgetTree* T = WBP->WidgetTree;
    UCanvasPanel* Root = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
    T->RootWidget = Root;

    // Transparent full-screen container (NO dark backdrop covering DRG world or 3D dwarf hands!)
    UCanvasPanel* ModalOverlay = T->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ModalOverlay"));
    ModalOverlay->bIsVariable = true;
    ModalOverlay->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* S = Root->AddChildToCanvas(ModalOverlay)) {
        S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
        S->SetOffsets(FMargin(0.0f));
    }

    auto MakeLabel = [&](const TCHAR* Name, const TCHAR* Text, int32 Size, const FLinearColor& Col) {
        UTextBlock* TB = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        TB->bIsVariable = true;
        TB->SetText(FText::FromString(Text));
        FSlateFontInfo FI = TB->Font;
        FI.Size = Size;
        TB->SetFont(FI);
        TB->SetColorAndOpacity(FSlateColor(Col));
        TB->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
        return TB;
    };

    // 1. Floating animated Soul Ghost sprite in center of view (above hands, just like original DGR!)
    UImage* ImgSoulGhost = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgSoulGhost"));
    ImgSoulGhost->bIsVariable = true;
    ImgSoulGhost->SetVisibility(ESlateVisibility::HitTestInvisible);
    ImgSoulGhost->SetBrushSize(FVector2D(360.0f, 360.0f));
    if (UCanvasPanelSlot* GS = ModalOverlay->AddChildToCanvas(ImgSoulGhost)) {
        GS->SetAnchors(FAnchors(0.5f, 0.42f, 0.5f, 0.42f));
        GS->SetAlignment(FVector2D(0.5f, 0.5f));
        GS->SetOffsets(FMargin(0.0f, 0.0f, 360.0f, 360.0f));
    }

    // 2. Bottom-center DGR Dialogue Box (semi-transparent dark band with soul name & dialogue line)
    UBorder* DialogueBox = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DialogueBox"));
    DialogueBox->SetBrushColor(FLinearColor(0.03f, 0.02f, 0.05f, 0.84f));
    DialogueBox->SetPadding(FMargin(28.0f, 16.0f));
    if (UCanvasPanelSlot* DS = ModalOverlay->AddChildToCanvas(DialogueBox)) {
        DS->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
        DS->SetAlignment(FVector2D(0.5f, 1.0f));
        DS->SetOffsets(FMargin(0.0f, -190.0f, 760.0f, 148.0f));
    }
    UVerticalBox* DiagVBox = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogueVBox"));
    DialogueBox->SetContent(DiagVBox);

    UTextBlock* TxtTitle = MakeLabel(TEXT("TxtTitle"), TEXT("SOUL"), 24, FLinearColor(1.0f, 0.82f, 0.32f, 1.0f));
    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(TxtTitle)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    UTextBlock* TxtSoulDesc = MakeLabel(TEXT("TxtSoulDesc"), TEXT(""), 17, FLinearColor(0.95f, 0.94f, 0.98f, 1.0f));
    TxtSoulDesc->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = DiagVBox->AddChildToVerticalBox(TxtSoulDesc)) {
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    // 3. Compact Quick-Effect Info Card right next to the dialogue box (instant 1-glance summary!)
    UBorder* QuickCard = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("QuickEffectCard"));
    QuickCard->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.09f, 0.88f));
    QuickCard->SetPadding(FMargin(18.0f, 14.0f));
    if (UCanvasPanelSlot* QS = ModalOverlay->AddChildToCanvas(QuickCard)) {
        QS->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
        QS->SetAlignment(FVector2D(0.0f, 1.0f));
        QS->SetOffsets(FMargin(396.0f, -190.0f, 340.0f, 148.0f));
    }
    UVerticalBox* QuickVBox = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuickVBox"));
    QuickCard->SetContent(QuickVBox);

    UTextBlock* TxtShortEffect = MakeLabel(TEXT("TxtShortEffect"), TEXT(""), 19, FLinearColor(0.55f, 1.0f, 0.72f, 1.0f));
    TxtShortEffect->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtShortEffect)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
    }
    UTextBlock* TxtIncoming = MakeLabel(TEXT("TxtIncomingSoul"), TEXT(""), 15, FLinearColor(0.82f, 0.86f, 0.94f, 1.0f));
    TxtIncoming->SetAutoWrapText(true);
    if (UVerticalBoxSlot* VS = QuickVBox->AddChildToVerticalBox(TxtIncoming)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
    }
    UTextBlock* TxtCoinsInfo = MakeLabel(TEXT("TxtCoinsInfo"), TEXT(""), 15, FLinearColor(1.0f, 0.88f, 0.42f, 1.0f));
    QuickVBox->AddChildToVerticalBox(TxtCoinsInfo);

    // 4. DGR Hand Choice Obi Banners (Left = Refuse over left hand; Right = Absorb + coin cost over right hand)
    auto MakeHandObi = [&](bool bLeft, const TCHAR* RootN, const TCHAR* ImgN, const TCHAR* TxtN, const TCHAR* BtnN, UTexture2D* NormTex) {
        UOverlay* Box = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), RootN);
        Box->bIsVariable = true;
        if (UCanvasPanelSlot* S = ModalOverlay->AddChildToCanvas(Box)) {
            if (bLeft) {
                S->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
                S->SetAlignment(FVector2D(0.0f, 1.0f));
                S->SetOffsets(FMargin(90.0f, -18.0f, 440.0f, 148.0f));
            } else {
                S->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
                S->SetAlignment(FVector2D(1.0f, 1.0f));
                S->SetOffsets(FMargin(-90.0f, -18.0f, 440.0f, 148.0f));
            }
        }
        UImage* Img = T->ConstructWidget<UImage>(UImage::StaticClass(), ImgN);
        Img->bIsVariable = true;
        Img->SetVisibility(ESlateVisibility::HitTestInvisible);
        Img->SetBrushSize(FVector2D(430.0f, 98.0f));
        if (NormTex) Img->SetBrushFromTexture(NormTex, false);
        if (UOverlaySlot* OS = Box->AddChildToOverlay(Img)) {
            OS->SetHorizontalAlignment(HAlign_Center);
            OS->SetVerticalAlignment(VAlign_Center);
        }

        UVerticalBox* Cnt = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), bLeft ? TEXT("LeftObiCnt") : TEXT("RightObiCnt"));
        Cnt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Cnt->RenderTransformPivot = FVector2D(0.5f, 0.5f);
        Cnt->RenderTransform.Angle = bLeft ? 4.0f : -4.0f;
        if (UOverlaySlot* CS = Box->AddChildToOverlay(Cnt)) {
            CS->SetHorizontalAlignment(HAlign_Center);
            CS->SetVerticalAlignment(VAlign_Center);
        }
        UTextBlock* TB = MakeLabel(TxtN, bLeft ? TEXT("Refuse") : TEXT("Absorb"), 26, FLinearColor::White);
        TB->SetJustification(ETextJustify::Center);
        if (UVerticalBoxSlot* TS = Cnt->AddChildToVerticalBox(TB)) TS->SetHorizontalAlignment(HAlign_Center);

        if (!bLeft) {
            UHorizontalBox* CoinRow = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoxAbsorbCoin"));
            CoinRow->bIsVariable = true;
            if (UVerticalBoxSlot* CRS = Cnt->AddChildToVerticalBox(CoinRow)) {
                CRS->SetHorizontalAlignment(HAlign_Center);
                CRS->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
            }
            UImage* CImg = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ImgAbsorbCoin"));
            CImg->SetBrushSize(FVector2D(30.0f, 30.0f));
            if (CoinTex) CImg->SetBrushFromTexture(CoinTex, false);
            if (UHorizontalBoxSlot* IS = CoinRow->AddChildToHorizontalBox(CImg)) IS->SetVerticalAlignment(VAlign_Center);
            UTextBlock* CTxt = MakeLabel(TEXT("TxtAbsorbPrice"), TEXT("50"), 22, FLinearColor(1.0f, 0.86f, 0.42f, 1.0f));
            if (UHorizontalBoxSlot* PS = CoinRow->AddChildToHorizontalBox(CTxt)) {
                PS->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
                PS->SetVerticalAlignment(VAlign_Center);
            }
        }

        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), BtnN);
        Btn->bIsVariable = true;
        Btn->SetBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
        FButtonStyle TransparentStyle = Btn->WidgetStyle;
        TransparentStyle.Normal.TintColor = FSlateColor(FLinearColor(0, 0, 0, 0));
        TransparentStyle.Hovered.TintColor = FSlateColor(FLinearColor(0, 0, 0, 0));
        TransparentStyle.Pressed.TintColor = FSlateColor(FLinearColor(0, 0, 0, 0));
        Btn->SetStyle(TransparentStyle);
        if (UOverlaySlot* BS = Box->AddChildToOverlay(Btn)) {
            BS->SetHorizontalAlignment(HAlign_Fill);
            BS->SetVerticalAlignment(VAlign_Fill);
        }
    };

    MakeHandObi(true,  TEXT("BoxHandLeft"),  TEXT("ImgObiLeft"),  TEXT("TxtCancel"),        TEXT("BtnCancel"),        ObiNormL);
    MakeHandObi(false, TEXT("BoxHandRight"), TEXT("ImgObiRight"), TEXT("TxtConfirmAbsorb"), TEXT("BtnConfirmAbsorb"), ObiNormR);

    // 5. Compact SoulCap Replacement Slot Panel (only visible when SoulCap is full — sits cleanly on right side)
    UBorder* RepPanel = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ReplaceSlotsPanel"));
    RepPanel->bIsVariable = true;
    RepPanel->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.09f, 0.90f));
    RepPanel->SetPadding(FMargin(16.0f, 12.0f));
    RepPanel->SetVisibility(ESlateVisibility::Collapsed);
    if (UCanvasPanelSlot* RS = ModalOverlay->AddChildToCanvas(RepPanel)) {
        RS->SetAnchors(FAnchors(1.0f, 0.5f, 1.0f, 0.5f));
        RS->SetAlignment(FVector2D(1.0f, 0.5f));
        RS->SetOffsets(FMargin(-42.0f, -40.0f, 430.0f, 360.0f));
    }
    UVerticalBox* RepVBox = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ReplaceVBox"));
    RepPanel->SetContent(RepVBox);
    UTextBlock* TxtRepHdr = MakeLabel(TEXT("TxtReplaceHeader"), TEXT("SELECT SLOT TO REPLACE"), 18, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f));
    if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(TxtRepHdr)) VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));

    for (int32 i = 0; i < 7; ++i) {
        UButton* Btn = T->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("BtnSlot%d"), i));
        Btn->bIsVariable = true;
        Btn->SetBackgroundColor(FLinearColor(0.14f, 0.11f, 0.20f, 0.95f));
        Btn->SetVisibility(ESlateVisibility::Collapsed);
        UTextBlock* Txt = MakeLabel(*FString::Printf(TEXT("TxtSlot%d"), i), TEXT("Slot"), 16, FLinearColor(0.95f, 0.96f, 1.0f, 1.0f));
        Btn->SetContent(Txt);
        if (UVerticalBoxSlot* VS = RepVBox->AddChildToVerticalBox(Btn)) {
            VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    TArray<UWidget*> AllW;
    T->GetAllWidgets(AllW);
    for (UWidget* W : AllW) { if (W) W->bIsVariable = true; }

    FK2VarSpec Plain;
    FK2Emitter::AddVariable(WBP, TEXT("OwningBridge"),     FK2Emitter::PinObject(AActor::StaticClass()), Plain, Diag);
    Plain.DefaultValue = TEXT("-1"); FK2Emitter::AddVariable(WBP, TEXT("PendingSpotIndex"), FK2Emitter::PinInt(), Plain, Diag);
    Plain.DefaultValue = TEXT("");   FK2Emitter::AddVariable(WBP, TEXT("PendingSoulRow"),   FK2Emitter::PinName(), Plain, Diag);
    Plain.DefaultValue = TEXT("0");  FK2Emitter::AddVariable(WBP, TEXT("CurrentSlotCount"), FK2Emitter::PinInt(), Plain, Diag);
    Plain.DefaultValue = TEXT("");   FK2Emitter::AddVariable(WBP, TEXT("CurrentSoulRows"),  FK2Emitter::PinArray(FK2Emitter::PinName()), Plain, Diag);
    Plain.DefaultValue = TEXT("false"); FK2Emitter::AddVariable(WBP, TEXT("bModalVisible"), FK2Emitter::PinBool(), Plain, Diag);
    Plain.DefaultValue = TEXT("0.0");   FK2Emitter::AddVariable(WBP, TEXT("GhostAnimTime"), FK2Emitter::PinFloat(), Plain, Diag);
    Plain.DefaultValue = TEXT("24");    FK2Emitter::AddVariable(WBP, TEXT("GhostFrames"),   FK2Emitter::PinInt(), Plain, Diag);
    Plain.DefaultValue = TEXT("24.0");  FK2Emitter::AddVariable(WBP, TEXT("GhostFPS"),      FK2Emitter::PinFloat(), Plain, Diag);
    Plain.DefaultValue = TEXT("");      FK2Emitter::AddVariable(WBP, TEXT("GhostMID"),      FK2Emitter::PinObject(UMaterialInstanceDynamic::StaticClass()), Plain, Diag);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WBP);
    UClass* CatalogClass = SoulCatalogBP->GeneratedClass;
    UClass* MathClass    = BattleMathBP->GeneratedClass;

    // 1. OpenReplaceModal(SpotIndex, IncomingSoulRow, IncomingPrice, PlayerCoins, bNeedsReplace, CurrentRows)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("OpenReplaceModal"), Diag, {
            FK2ParamSpec::In(TEXT("SpotIndex"),       FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("IncomingSoulRow"), FK2Emitter::PinName()),
            FK2ParamSpec::In(TEXT("IncomingPrice"),   FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("PlayerCoins"),     FK2Emitter::PinInt()),
            FK2ParamSpec::In(TEXT("bNeedsReplace"),   FK2Emitter::PinBool()),
            FK2ParamSpec::In(TEXT("CurrentRows"),     FK2Emitter::PinArray(FK2Emitter::PinName())),
        });
        F.Set(TEXT("PendingSpotIndex"), F.Param(TEXT("SpotIndex")));
        F.Set(TEXT("PendingSoulRow"),   F.Param(TEXT("IncomingSoulRow")));
        F.Set(TEXT("CurrentSoulRows"),  F.Param(TEXT("CurrentRows")));
        F.Set(TEXT("CurrentSlotCount"), F.ArrLen(F.Param(TEXT("CurrentRows"))));
        F.Set(TEXT("GhostAnimTime"),    F.Float(0.0f));
        F.Set(TEXT("bModalVisible"),    F.Bool(true));

        // Load animated Ghost SubUV sprite into GhostMID
        F.If(!F.Var(TEXT("GhostMID")).IsValidObj(), [&] {
            FK2Val NewM = F.Call(UKismetMaterialLibrary::StaticClass(), TEXT("CreateDynamicMaterialInstance"), {
                FK2Arg::Named(TEXT("Parent"), F.Obj(SoulUIMat, UMaterialInterface::StaticClass())),
            });
            F.Set(TEXT("GhostMID"), NewM);
        });
        FK2Val bSpOk, IconId;
        F.Call(CatalogClass, TEXT("GetSoulSpec"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Out(bSpOk,  TEXT("bFound")),
            FK2Arg::Out(IconId, TEXT("IconFlipbookID")),
        });
        F.If(bSpOk, [&] {
            FK2Val FbRow = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), { IconId });
            FK2Val FbOk, AtlasPath, Cols, Rows, Frames, Fps;
            F.Call(MathClass, TEXT("GetFlipbookMetadata"), {
                FK2Arg::Named(TEXT("FlipbookRowName"), FbRow),
                FK2Arg::Out(FbOk, TEXT("bFound")), FK2Arg::Out(AtlasPath, TEXT("AtlasTexture")),
                FK2Arg::Out(Cols, TEXT("Cols")),   FK2Arg::Out(Rows, TEXT("Rows")),
                FK2Arg::Out(Frames, TEXT("FrameCount")), FK2Arg::Out(Fps, TEXT("FPS")),
            });
            F.IfAnd({ [&] { return FbOk; }, [&] { return F.Var(TEXT("GhostMID")).IsValidObj(); } }, [&] {
                F.Set(TEXT("GhostFrames"), Frames);
                F.Set(TEXT("GhostFPS"),    Fps);
                FK2Val Tex = F.LoadAsset(AtlasPath, UTexture2D::StaticClass());
                F.If(Tex.IsValidObj(), [&] {
                    F.CallOn(F.Var(TEXT("GhostMID")), UMaterialInstanceDynamic::StaticClass(),
                             TEXT("SetTextureParameterValue"), { F.Name(TEXT("SubUVTex")), Tex });
                });
                F.CallOn(F.Var(TEXT("GhostMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),
                         { F.Name(TEXT("Cols")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Cols }) });
                F.CallOn(F.Var(TEXT("GhostMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),
                         { F.Name(TEXT("Rows")), F.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Rows }) });
                F.CallOn(F.Var(TEXT("ImgSoulGhost")), UImage::StaticClass(), TEXT("SetBrushFromMaterial"), { F.Var(TEXT("GhostMID")) });
            });
        });

        // Localized labels + quick effect summary
        FK2Val LocRepTitle, LocRefuse, LocAbsorb, LocFree, LocNoCoins, LocBalPref, LocNoSlot, LocSlotsPref;
        F.Call(CatalogClass, TEXT("GetSoulUIStrings"), {
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(LocRepTitle,  TEXT("ReplaceModalTitle")),
            FK2Arg::Out(LocRefuse,    TEXT("RefuseLabel")),
            FK2Arg::Out(LocAbsorb,    TEXT("AbsorbShortLabel")),
            FK2Arg::Out(LocFree,      TEXT("FreeShortLabel")),
            FK2Arg::Out(LocNoCoins,   TEXT("NotEnoughCoinsLabel")),
            FK2Arg::Out(LocBalPref,   TEXT("CoinsBalancePrefix")),
            FK2Arg::Out(LocNoSlot,    TEXT("NoSlotLabel")),
            FK2Arg::Out(LocSlotsPref, TEXT("SlotsPrefix")),
        });
        FK2Val IncName, IncMain, IncSub;
        F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(IncName, TEXT("SoulName")),
            FK2Arg::Out(IncMain, TEXT("DescMain")),
            FK2Arg::Out(IncSub,  TEXT("DescSub")),
        });
        FK2Val ShortEff, bIsPassive;
        F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
            FK2Arg::Named(TEXT("SoulRowName"), F.Param(TEXT("IncomingSoulRow"))),
            FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
            FK2Arg::Out(ShortEff,   TEXT("ShortEffect")),
            FK2Arg::Out(bIsPassive, TEXT("bIsPassiveSlot")),
        });

        FK2Val PStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Param(TEXT("IncomingPrice")) });
        FK2Val CStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Param(TEXT("PlayerCoins")) });
        FK2Val SCntStr = F.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), { F.Var(TEXT("CurrentSlotCount")) });

        F.CallOn(F.Var(TEXT("TxtTitle")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { IncName }) });
        F.CallOn(F.Var(TEXT("TxtSoulDesc")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { IncMain }) });
        F.CallOn(F.Var(TEXT("TxtShortEffect")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { ShortEff }) });
        F.CallOn(F.Var(TEXT("TxtIncomingSoul")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { IncSub }) });

        FK2Val SlotNote = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
            FK2Arg::Named(TEXT("A"), LocSlotsPref + SCntStr),
            FK2Arg::Named(TEXT("B"), LocNoSlot),
            FK2Arg::Named(TEXT("bPickA"), bIsPassive),
        });
        F.CallOn(F.Var(TEXT("TxtCoinsInfo")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocBalPref + CStr + F.Str(TEXT("  |  ")) + SlotNote }) });
        F.CallOn(F.Var(TEXT("TxtCancel")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocRefuse }) });
        F.CallOn(F.Var(TEXT("TxtReplaceHeader")), UTextBlock::StaticClass(), TEXT("SetText"),
                 { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { LocRepTitle }) });

        UEnum* VisEnum = StaticEnum<ESlateVisibility>();
        FK2Val CanAfford = F.Param(TEXT("PlayerCoins")) >= F.Param(TEXT("IncomingPrice"));

        // Reset Obi textures to Normal
        if (ObiNormL) F.CallOn(F.Var(TEXT("ImgObiLeft")),  UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormL, UTexture2D::StaticClass()), F.Bool(false) });
        if (ObiNormR) F.CallOn(F.Var(TEXT("ImgObiRight")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { F.Obj(ObiNormR, UTexture2D::StaticClass()), F.Bool(false) });

        F.IfElse(F.Param(TEXT("bNeedsReplace")), [&] {
            F.CallOn(F.Var(TEXT("BoxHandRight")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
            F.CallOn(F.Var(TEXT("ReplaceSlotsPanel")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
            for (int32 i = 0; i < 7; ++i) {
                const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
                const FName TxtN(*FString::Printf(TEXT("TxtSlot%d"), i));
                F.IfElse(F.Int(i) < F.Var(TEXT("CurrentSlotCount")), [&] {
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetIsEnabled"), { CanAfford });
                    FK2Val RowN = F.ArrGet(F.Param(TEXT("CurrentRows")), F.Int(i));
                    FK2Val SName, SShort;
                    F.Call(CatalogClass, TEXT("GetSoulDisplayStrings"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SName, TEXT("SoulName")),
                    });
                    F.Call(CatalogClass, TEXT("GetSoulShortEffectText"), {
                        FK2Arg::Named(TEXT("SoulRowName"), RowN), FK2Arg::Named(TEXT("CultureOverride"), F.Str(TEXT(""))),
                        FK2Arg::Out(SShort, TEXT("ShortEffect")),
                    });
                    FK2Val Line = F.Str(FString::Printf(TEXT("[%d] "), i + 1)) + SName + F.Str(TEXT(" — ")) + SShort;
                    F.CallOn(F.Var(TxtN), UTextBlock::StaticClass(), TEXT("SetText"),
                             { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { Line }) });
                }, [&] {
                    F.CallOn(F.Var(BtnN), UWidget::StaticClass(), TEXT("SetVisibility"), { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
                });
            }
        }, [&] {
            F.CallOn(F.Var(TEXT("ReplaceSlotsPanel")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Collapsed) });
            F.CallOn(F.Var(TEXT("BoxHandRight")), UWidget::StaticClass(), TEXT("SetVisibility"),
                     { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
            F.CallOn(F.Var(TEXT("BtnConfirmAbsorb")), UWidget::StaticClass(), TEXT("SetIsEnabled"), { CanAfford });
            FK2Val RightLbl = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), LocAbsorb),
                FK2Arg::Named(TEXT("B"), LocNoCoins),
                FK2Arg::Named(TEXT("bPickA"), CanAfford),
            });
            F.CallOn(F.Var(TEXT("TxtConfirmAbsorb")), UTextBlock::StaticClass(), TEXT("SetText"),
                     { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { RightLbl }) });
            FK2Val PriceLbl = F.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), {
                FK2Arg::Named(TEXT("A"), PStr),
                FK2Arg::Named(TEXT("B"), LocFree),
                FK2Arg::Named(TEXT("bPickA"), F.Param(TEXT("IncomingPrice")) > F.Int(0)),
            });
            F.CallOn(F.Var(TEXT("TxtAbsorbPrice")), UTextBlock::StaticClass(), TEXT("SetText"),
                     { F.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), { PriceLbl }) });
        });

        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(VisEnum, (int64)ESlateVisibility::Visible) });
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.If(PC.IsValidObj(), [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(true));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"),
                   { FK2Arg::Named(TEXT("PlayerController"), PC), FK2Arg::Named(TEXT("InWidgetToFocus"), F.Self()) });
        });
        F.End();
    }

    // 2. CloseReplaceModal() stub (finalized in FinalizeSoulReplaceHUD)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), F.Int(-1));
        F.Set(TEXT("PendingSoulRow"),   F.Name(NAME_None));
        F.Set(TEXT("bModalVisible"),    F.Bool(false));
        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(StaticEnum<ESlateVisibility>(), (int64)ESlateVisibility::Collapsed) });
        F.End();
    }

    // 3. Tick: animate floating Ghost SubUV sprite at 24 fps while modal is visible
    {
        FK2Builder Tk = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Tick"), Diag);
        Tk.IfAnd({
            [&] { return Tk.Var(TEXT("bModalVisible")); },
            [&] { return Tk.Var(TEXT("GhostMID")).IsValidObj(); },
        }, [&] {
            Tk.Set(TEXT("GhostAnimTime"), Tk.Var(TEXT("GhostAnimTime")) + Tk.Param(TEXT("InDeltaTime")));
            FK2Val MaxF = Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Max"), { Tk.Var(TEXT("GhostFrames")), Tk.Int(1) });
            FK2Val Fr = Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("FFloor"), { Tk.Var(TEXT("GhostAnimTime")) * Tk.Var(TEXT("GhostFPS")) }) % MaxF;
            Tk.CallOn(Tk.Var(TEXT("GhostMID")), UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"),
                      { Tk.Name(TEXT("FrameIndex")), Tk.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"), { Fr }) });
        });
        Tk.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return nullptr;
    }
    return WBP;
}

bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr) {
    if (!WBP || !BridgeBP || !BridgeBP->GeneratedClass) {
        OutErr = TEXT("Null WBP or BridgeBP in FinalizeSoulReplaceHUD");
        return false;
    }

    UTexture2D* ObiNormL = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_L.T_DGR_HandObi_Normal_1W_L"));
    UTexture2D* ObiFocL  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_L.T_DGR_HandObi_Focus_1W_L"));
    UTexture2D* ObiNormR = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Normal_1W_R.T_DGR_HandObi_Normal_1W_R"));
    UTexture2D* ObiFocR  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/UI/HandChoice/T_DGR_HandObi_Focus_1W_R.T_DGR_HandObi_Focus_1W_R"));

    FK2Diag Diag;
    UClass* BridgeClass = BridgeBP->GeneratedClass;

    // Helper: SendInspectHand(GestureId: FName) -> Bridge->Server_SetSoulInspectHandState(GestureId)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SendInspectHand"), Diag, {
            FK2ParamSpec::In(TEXT("GestureId"), FK2Emitter::PinName()),
        });
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            if (BridgeClass->FindFunctionByName(TEXT("Server_SetSoulInspectHandState"))) {
                F.CallOn(Br, BridgeClass, TEXT("Server_SetSoulInspectHandState"), {
                    FK2Arg::Named(TEXT("GestureId"), F.Param(TEXT("GestureId"))),
                });
            }
        });
        F.End();
    }

    // 1. CloseReplaceModal() with cursor/input-mode guard
    {
        if (UEdGraph* OldClose = FK2Emitter::FindFunctionGraphByName(WBP, TEXT("CloseReplaceModal"))) {
            FBlueprintEditorUtils::RemoveGraph(WBP, OldClose);
        }
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("CloseReplaceModal"), Diag);
        F.Set(TEXT("PendingSpotIndex"), F.Int(-1));
        F.Set(TEXT("PendingSoulRow"),   F.Name(NAME_None));
        F.Set(TEXT("bModalVisible"),    F.Bool(false));
        F.CallOn(F.Var(TEXT("ModalOverlay")), UWidget::StaticClass(), TEXT("SetVisibility"),
                 { F.Enum(StaticEnum<ESlateVisibility>(), (int64)ESlateVisibility::Collapsed) });

        F.DeclareLocal(TEXT("bKeepCursor"), FK2Emitter::PinBool());
        F.Set(TEXT("bKeepCursor"), F.Bool(false));
        F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            F.IfOr({
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("RepIsSeatedAtCounter")); },
                [&] { return F.ExtGet(Br, BridgeClass, TEXT("bWasSession7HudCursorActive")); },
            }, [&] {
                F.Set(TEXT("bKeepCursor"), F.Bool(true));
            });
        });
        FK2Val WinMgr = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetWindowManager"));
        F.If(WinMgr.IsValidObj(), [&] {
            FK2Val AnyOpen = F.CallOn(WinMgr, UWindowManager::StaticClass(), TEXT("AnyWindowsOpen"));
            F.If(AnyOpen, [&] { F.Set(TEXT("bKeepCursor"), F.Bool(true)); });
        });
        FK2Val PC = F.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"));
        F.IfAnd({ [&] { return !F.Var(TEXT("bKeepCursor")); }, [&] { return PC.IsValidObj(); } }, [&] {
            F.ExtSet(PC, APlayerController::StaticClass(), TEXT("bShowMouseCursor"), F.Bool(false));
            F.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"),
                   { FK2Arg::Named(TEXT("PlayerController"), PC) });
        });
        F.End();
    }

    // 2. HandleSlotClicked(SlotIndex: -1 = absorb directly, 0..6 = replace passive slot)
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("HandleSlotClicked"), Diag, {
            FK2ParamSpec::In(TEXT("SlotIndex"), FK2Emitter::PinInt()),
        });
        F.DeclareLocal(TEXT("Spot"), FK2Emitter::PinInt());
        F.DeclareLocal(TEXT("Row"),  FK2Emitter::PinName());
        F.Set(TEXT("Spot"), F.Var(TEXT("PendingSpotIndex")));
        F.Set(TEXT("Row"),  F.Var(TEXT("PendingSoulRow")));
        F.SelfCall(TEXT("CloseReplaceModal"));
        F.If(F.Var(TEXT("Spot")) >= F.Int(0), [&] {
            // Play Codex 4.125s 1P/3P SoulAbsorb (PraySoul) animation + send absorb request!
            F.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), F.Name(TEXT("PraySoul"))) });
            F.TryCast(F.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
                if (BridgeClass->FindFunctionByName(TEXT("Server_ReplaceSoulSlot"))) {
                    F.CallOn(Br, BridgeClass, TEXT("Server_ReplaceSoulSlot"), {
                        FK2Arg::Named(TEXT("SpotIndex"), F.Var(TEXT("Spot"))),
                        FK2Arg::Named(TEXT("ReplaceSlotIndex"), F.Param(TEXT("SlotIndex"))),
                        FK2Arg::Named(TEXT("ExpectedSoulRow"), F.Var(TEXT("Row"))),
                    });
                }
            });
        });
        F.End();
    }

    // 3. EventGraph: Obi hover/unhover hand gestures + Refuse/Absorb/Slot clicks
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnLeftHovered"), Diag);
        if (ObiFocL) Ev.CallOn(Ev.Var(TEXT("ImgObiLeft")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { Ev.Obj(ObiFocL, UTexture2D::StaticClass()), Ev.Bool(false) });
        Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceHover_L"))) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnLeftUnhovered"), Diag);
        if (ObiNormL) Ev.CallOn(Ev.Var(TEXT("ImgObiLeft")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { Ev.Obj(ObiNormL, UTexture2D::StaticClass()), Ev.Bool(false) });
        Ev.If(Ev.Var(TEXT("bModalVisible")), [&] {
            Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceIdle_Both"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnRightHovered"), Diag);
        if (ObiFocR) Ev.CallOn(Ev.Var(TEXT("ImgObiRight")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { Ev.Obj(ObiFocR, UTexture2D::StaticClass()), Ev.Bool(false) });
        Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceHover_R"))) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnRightUnhovered"), Diag);
        if (ObiNormR) Ev.CallOn(Ev.Var(TEXT("ImgObiRight")), UImage::StaticClass(), TEXT("SetBrushFromTexture"), { Ev.Obj(ObiNormR, UTexture2D::StaticClass()), Ev.Bool(false) });
        Ev.If(Ev.Var(TEXT("bModalVisible")), [&] {
            Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceIdle_Both"))) });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnConfirmAbsorbClicked"), Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(-1)) });
        Ev.End();
    }
    for (int32 i = 0; i < 7; ++i) {
        const FName EvName(*FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, EvName, Diag);
        Ev.SelfCall(TEXT("HandleSlotClicked"), { FK2Arg::Named(TEXT("SlotIndex"), Ev.Int(i)) });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnCancelClicked"), Diag);
        Ev.SelfCall(TEXT("CloseReplaceModal"));
        Ev.SelfCall(TEXT("SendInspectHand"), { FK2Arg::Named(TEXT("GestureId"), Ev.Name(TEXT("ChoiceNo_L"))) });
        Ev.End();
    }
    {
        FK2Builder C = FK2Builder::BeginEvent(WBP, UUserWidget::StaticClass(), TEXT("Construct"), Diag);
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnCancelClicked"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnLeftHovered"));
        C.BindDelegate(C.Var(TEXT("BtnCancel")),        UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnLeftUnhovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnClicked"),   TEXT("OnConfirmAbsorbClicked"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnHovered"),   TEXT("OnRightHovered"));
        C.BindDelegate(C.Var(TEXT("BtnConfirmAbsorb")), UButton::StaticClass(), TEXT("OnUnhovered"), TEXT("OnRightUnhovered"));
        for (int32 i = 0; i < 7; ++i) {
            const FName BtnN(*FString::Printf(TEXT("BtnSlot%d"), i));
            const FName EvName(*FString::Printf(TEXT("OnSlotBtnClicked%d"), i));
            C.BindDelegate(C.Var(BtnN), UButton::StaticClass(), TEXT("OnClicked"), EvName);
        }
        C.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(WBP, Diag) || !FK2Emitter::SaveBlueprint(WBP, Diag)) {
        OutErr = Diag.FormatSummary();
        return false;
    }
    return true;
}

} // namespace DGRK2
