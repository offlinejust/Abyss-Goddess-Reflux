#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyStep2 {

// Runs all Step 2 runtime assertions (54 Souls catalog, Stage-3 localization,
// Soul/Rabbit actors, SoulReplaceHUD, SoulAndRabbitManager & Co-op integration).
// Returns failure count.
int32 RunAll(UWorld* World, int32& InOutMissingFuncCalls);

} // namespace DGRVerifyStep2
