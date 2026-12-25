#include "DGRBuildModules.h"
#include "DGRBuildIntoxicationComponent.h"

namespace DGRModTU {

UBlueprint* BuildIntoxicationComponentBlueprint(FString& OutErr) {
    return DGRIntox::BuildIntoxicationComponentBlueprint(OutErr);
}

} // namespace DGRModTU
