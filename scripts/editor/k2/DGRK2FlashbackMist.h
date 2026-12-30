#pragma once

#include "CoreMinimal.h"

class UCanvasPanel;
class UMaterialInterface;
class UWidgetBlueprint;
struct FK2Diag;

namespace DGRK2 {

/**
 * Builds the bright cyan additive laser beam material /Game/DGR_Mod/Art/Materials/M_DGR_ScannerLaser
 * used by the Engineer class trick scanner lens beam (MD_Surface — never MD_UI!).
 */
UMaterialInterface* BuildScannerLaserMaterial(FString& OutErr);

/**
 * Adds native Slate UTexture2D flashback container (FlashbackContainer + ImgFlashbackMist +
 * ImgMistSmokeA/B) and state variables to W_DGR_SoulReplaceHUD.
 * Note: Uses native UTexture2D + UMG RenderTransform/Opacity because MD_UI materials cooked by
 * UE 4.27.2 FSD-Template render invisible in DRG Shipping SlateRHIRenderer.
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
