#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV12 {

// v1.2.0 automated verification: Boris mask, 4 Class Tricks + 3P SlotGroups, 6 Props, PukeyKiss SubUV,
// Discard live counter, Breakthrough timing/no-drink, Bell stagger, and Lust Soul guaranteed Overkill spawn.
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV12
