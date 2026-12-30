#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DGRImportV13AssetsCommandlet.generated.h"

/**
 * Headless v1.3.0 asset importer:
 * - Aimed 1P Engineer (L/C/R) & Scout (L/C/R) class trick animations + montages
 * - Synchronized 3P PukeyKiss (12.25s + reversed jump back) + Calibrated 3P Sit
 * - Codex dismissive_wave_loose 1P/3P animations + montages
 * - Backroom sprites (T_FAM_BACKROOM_WALK, T_FAM_BACKROOM_LYING) + MC voice (VO_MC_BackroomFlirt)
 * - 4 Flashback artworks + mist masks (T_DGR_MistShape, T_DGR_MistNoise) + M_DGR_FlashbackMist & M_DGR_ScannerLaser
 * Usage: UE4Editor-Cmd.exe FSD.uproject -run=DGRImportV13Assets
 */
UCLASS()
class UDGRImportV13AssetsCommandlet : public UCommandlet {
    GENERATED_BODY()
public:
    UDGRImportV13AssetsCommandlet();
    virtual int32 Main(const FString& Params) override;
};
