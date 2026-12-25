#include "DGRBuildModules.h"
#include "DGRBuildPlayerHUD.h"

namespace DGRModTU {

UWidgetBlueprint* BuildPlayerHUDSkeleton(UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
                                         FString& OutErr) {
    return DGRPlayerHUD::BuildPlayerHUDSkeleton(HUDSubtitlesStub, UISubtitleStub, OutErr);
}

bool FinalizePlayerHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, UBlueprint* GMBP, UBlueprint* CoreBP,
                       UBlueprint* CoinBP, UBlueprint* BarCounterBP, UBlueprint* ShotGlassBP, UBlueprint* LocBP,
                       UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    return DGRPlayerHUD::FinalizePlayerHUD(
        WBP, BridgeBP, GMBP, CoreBP, CoinBP, BarCounterBP, ShotGlassBP, LocBP, UISubtitleStub, OutErr);
}

} // namespace DGRModTU
