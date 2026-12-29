#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/UI/W_DGR_EscapeStatsPanel (collapsible DGR personal dwarf stats panel injected into ESC menu).
UWidgetBlueprint* BuildEscapeStatsPanel(UBlueprint* BattleMathBP, UBlueprint* SoulCatalogBP, UBlueprint* LocBP, FString& OutErr);

} // namespace DGRK2
