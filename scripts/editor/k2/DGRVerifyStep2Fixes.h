#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyStep2Fixes {

// TDD regression suite reproducing all 7 Critical/Important findings from Step 2 independent review.
int32 RunAll(UWorld* World, int32& InOutMissingFuncCalls);

} // namespace DGRVerifyStep2Fixes
