#include "DGRBuildModules.h"
#include "DGRBuildLevelUpToast.h"

namespace DGRModTU {

UWidgetBlueprint* BuildLevelUpToastWidget(UBlueprint* LocBP, FString& OutErr) {
    return DGRLevelUpToast::BuildLevelUpToastWidget(LocBP, OutErr);
}

} // namespace DGRModTU
