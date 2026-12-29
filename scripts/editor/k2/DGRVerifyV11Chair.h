#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV11Chair {

// Task 4 automated verification for Codex Restraint Stool, Flower Chains, 3P Sit Montage & disconnect cleanup.
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV11Chair
