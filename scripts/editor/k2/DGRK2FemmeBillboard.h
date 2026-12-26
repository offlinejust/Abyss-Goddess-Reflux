#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UMaterialInterface;
class FK2Builder;
struct FK2Val;
struct FK2Diag;

namespace DGRK2 {

UBlueprint* BuildFemmeBillboard(FString& OutErr);

// Adds GetFullDrinkSequenceDuration(Out Duration, Out DrinkEndDuration) onto BP_DGR_BattleCore
bool AddDrinkSequenceDuration(UBlueprint* BP, FString& OutErr);

// Internal helpers shared across DGRK2Femme*.cpp
UMaterialInterface* BuildOrUpdateSubUVBillboardMaterial(FString& OutErr);
FK2Val ComputeFemmeContactLocation(FK2Builder& F, const FK2Val& RowName);
bool BuildFemmeEventsAndBackroom(UBlueprint* BP, UMaterialInterface* SubUVMat, FK2Diag& Diag);

} // namespace DGRK2
