#pragma once

#include "CoreMinimal.h"

class UBlueprint;
struct FK2Diag;

namespace DGRK2 {

struct FSoulManagerClasses {
    UClass* GM = nullptr;
    UClass* Deck = nullptr;
    UClass* Core = nullptr;
    UClass* Bridge = nullptr;
    UClass* Catalog = nullptr;
    UClass* Math = nullptr;
    UClass* SoulActor = nullptr;
    UClass* RabbitActor = nullptr;
    UClass* Intox = nullptr;
};

// Step 3 (before GameManager skeleton): creates BP_DGR_SoulAndRabbitManager class, variables, and stub signatures.
UBlueprint* CreateSoulAndRabbitManagerSkeleton(FString& OutErr);

// Step 5 (after FinalizeGameManager): replaces stub graphs with full FK2Builder implementation and saves BP.
bool FinalizeSoulAndRabbitManager(
    UBlueprint* ManagerBP, UBlueprint* GMBP, UBlueprint* DeckBP, UBlueprint* CoreBP,
    UBlueprint* BridgeBP, UBlueprint* CatalogBP, UBlueprint* MathBP,
    UBlueprint* SoulActorBP, UBlueprint* RabbitActorBP, UBlueprint* IntoxBP, FString& OutErr);

// Internal helper implemented in DGRK2SoulManagerSpawning.cpp (pool, spawning, round lifecycle, events).
void BuildSoulManagerSpawningAndLifecycle(UBlueprint* BP, const FSoulManagerClasses& Cls, FK2Diag& Diag);

// Internal helper: removes existing stub graph with same name before BeginFunction builds the real body.
void RemoveExistingFunctionGraph(UBlueprint* BP, FName FuncName);

} // namespace DGRK2
