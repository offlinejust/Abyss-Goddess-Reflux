#include "DGRBuildModules.h"
#include "DGRBuildSubtitlesWidget.h"

namespace DGRModTU {

UWidgetBlueprint* BuildSubtitlesOverlay(FString& OutErr) {
    return DGRSubtitles::BuildSubtitlesOverlay(OutErr);
}

} // namespace DGRModTU
