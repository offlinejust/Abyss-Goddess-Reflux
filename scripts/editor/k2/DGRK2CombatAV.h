#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UEdGraph;

namespace DGRK2 {

// Replaces DGRBuildFemmeDialogue.h, DGRBuildFemmeState.h, and DGRBuildCombatAV.h.
bool AddDialogueHelperFunctions(UBlueprint* GMBP, FString& OutErr);
void AddCombatAVSkeletonOnGameManager(UBlueprint* GMBP);
bool FinalizeCombatAVOnGameManager(
    UBlueprint* GMBP, UBlueprint* LocBP, UBlueprint* FemmeBP,
    UBlueprint* CounterBP, UBlueprint* BeerTapsBP, UBlueprint* JukeboxBP,
    UBlueprint* SeatCtrlBP, UBlueprint* ShotGlassBP, UBlueprint* BattleCoreBP,
    UBlueprint* BridgeBP, UBlueprint* MathBP, FString& OutErr);

} // namespace DGRK2
