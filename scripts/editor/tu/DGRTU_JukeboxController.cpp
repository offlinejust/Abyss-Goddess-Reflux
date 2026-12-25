#include "DGRBuildModules.h"
#include "DGRBuildJukeboxController.h"

namespace DGRModTU {

UBlueprint* BuildJukeboxController(UBlueprint* JukeboxStub, FString& OutErr) {
    return DGRJukebox::BuildJukeboxController(JukeboxStub, OutErr);
}

} // namespace DGRModTU
