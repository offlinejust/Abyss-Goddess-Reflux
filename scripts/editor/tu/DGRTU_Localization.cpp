#include "DGRBuildModules.h"
#include "DGRBuildLocalization.h"

namespace DGRModTU {

UBlueprint* BuildLocalizationLibrary(FString& OutErr) {
    return DGRLocalization::BuildLocalizationLibrary(OutErr);
}

} // namespace DGRModTU
