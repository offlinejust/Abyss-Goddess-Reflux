#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UWidgetBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD skeleton on FK2Builder.
UWidgetBlueprint* BuildSoulReplaceHUDSkeleton(UBlueprint* SoulCatalogBP, FString& OutErr);

// Finalizes W_DGR_SoulReplaceHUD slot button -> Bridge->Server_ReplaceSoulSlot wiring.
bool FinalizeSoulReplaceHUD(UWidgetBlueprint* WBP, UBlueprint* BridgeBP, FString& OutErr);

} // namespace DGRK2
