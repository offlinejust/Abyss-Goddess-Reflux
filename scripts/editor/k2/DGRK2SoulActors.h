#pragma once

#include "CoreMinimal.h"

class UBlueprint;

namespace DGRK2 {

// Builds /Game/DGR_Mod/Core/BP_DGR_SoulActor on FK2Builder.
UBlueprint* BuildSoulActorBlueprint(UBlueprint* SoulCatalogBP, UBlueprint* BattleMathBP, FString& OutErr);

// Builds /Game/DGR_Mod/Core/BP_DGR_RabbitActor on FK2Builder.
UBlueprint* BuildRabbitActorBlueprint(UBlueprint* SoulCatalogBP, FString& OutErr);

} // namespace DGRK2
