#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV1Fixes {

// Runs runtime regression assertions for all 14 v1.0.0 bugfixes (#1-#14) and canonical RU "Фамм".
// Returns the number of failed assertions.
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV1Fixes
