#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

// Adds SSOT per-player progress variables to BP_DGR_GameManager (replaces legacy 1700-line DGRBuildPlayerProgressSSOT.h).
void AddSSOTVariables(UBlueprint* GMBP);

// Adds SSOT leaf functions (coins, XP, penalties, ranks, hands, victory distribution) to BP_DGR_GameManager.
bool AddSSOTLeafFunctions(UBlueprint* GMBP, UClass* MathClass, UClass* DeckClass,
                          UClass* BridgeClass, UClass* SoulMgrClass, FString& OutErr);

// Adds validated server-side economy & combat RPC handlers to BP_DGR_GameManager.
bool AddCombatAndEconomyServerHandlers(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatCtrlClass,
                                       UClass* BridgeClass, UClass* MathClass, UClass* CounterClass,
                                       FString& OutErr);

} // namespace DGRK2
