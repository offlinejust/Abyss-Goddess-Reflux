#pragma once

#include "K2Builder.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

void AddChatCommandsOnGM(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatClass, UClass* BridgeClass, UClass* SoulMgrClass, FK2Diag& Diag);

} // namespace DGRK2
