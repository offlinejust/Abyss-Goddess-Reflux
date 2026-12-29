#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UClass;

namespace DGRK2 {

struct FGameManagerBuildContext;

bool AddDialogueHelperFunctions(UBlueprint* GMBP, UClass* MathClass, FString& OutErr);
void AddCombatAVSkeletonOnGameManager(UBlueprint* GMBP);
bool AddCombatAVV12HelpersOnGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr);
bool FinalizeCombatAVOnGameManager(const FGameManagerBuildContext& Ctx, FString& OutErr);

} // namespace DGRK2
