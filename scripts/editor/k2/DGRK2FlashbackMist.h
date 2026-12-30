#pragma once

#include "CoreMinimal.h"

class UCanvasPanel;
class UMaterialInterface;
class UTexture2D;
class UWidgetBlueprint;
struct FK2Diag;

namespace DGRK2 {

/**
 * Builds the UI domain translucent material /Game/DGR_Mod/UI/Flashback/M_DGR_FlashbackMist
 * for story soul flashbacks (Lust, Silver Key, Gold Key, Rose).
 */
UMaterialInterface* BuildFlashbackMistMaterial(
    UTexture2D* DefaultArtTex,
    UTexture2D* MistShapeTex,
    UTexture2D* MistNoiseTex,
    FString& OutErr);

/**
 * Builds the bright cyan additive laser beam material /Game/DGR_Mod/Art/Materials/M_DGR_ScannerLaser
 * used by the Engineer class trick scanner lens beam.
 */
UMaterialInterface* BuildScannerLaserMaterial(FString& OutErr);

/**
 * Adds ImgFlashbackMist UImage overlay & flashback state variables to W_DGR_SoulReplaceHUD.
 */
void AddFlashbackMistWidgetAndVars(UWidgetBlueprint* WBP, UCanvasPanel* RootCanvas, FK2Diag& Diag);

/**
 * Emits StartFlashbackMist and StopFlashbackMist on W_DGR_SoulReplaceHUD (call before CloseReplaceModal).
 */
void EmitFlashbackMistFunctions(UWidgetBlueprint* WBP, FK2Diag& Diag);

/**
 * Emits TriggerFlashbackWave and TickFlashbackMist custom events on W_DGR_SoulReplaceHUD (call after FinishAbsorbAnim).
 */
void EmitFlashbackMistTickEvents(UWidgetBlueprint* WBP, FK2Diag& Diag);

} // namespace DGRK2
