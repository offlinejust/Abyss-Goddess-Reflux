#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD (DGR-authentic soul inspect/dialogue/absorb/replace UI) on FK2Builder.
UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr);

// Finalizes W_DGR_SoulReplaceHUD hand-choice gestures, PraySoul absorb animation & Bridge RPC wiring.
bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr);

} // namespace DGRK2
