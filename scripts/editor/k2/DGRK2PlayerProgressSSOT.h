#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

// Adds SSOT per-player progress variables to BP_DGR_GameManager.
void AddSSOTVariables(UBlueprint* GMBP);

// Adds SSOT leaf functions (coins, XP, penalties, ranks, hands, bridge lookup, victory distribution) to BP_DGR_GameManager.
bool AddSSOTLeafFunctions(UBlueprint* GMBP, UClass* MathClass, UClass* DeckClass,
                          UClass* BridgeClass, UClass* SoulMgrClass, FString& OutErr);

// Adds validated server-side economy and combat RPC handlers to BP_DGR_GameManager.
bool AddCombatAndEconomyServerHandlers(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatCtrlClass,
                                       UClass* BridgeClass, UClass* MathClass, UClass* CounterClass,
                                       FString& OutErr);

} // namespace DGRK2
