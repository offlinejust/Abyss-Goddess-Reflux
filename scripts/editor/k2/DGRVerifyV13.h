#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV13 {

// v1.3.0 automated verification: Level 5+ progression & live BGM phases, backroom sprites & MC easter egg,
// jukebox dance lock & BPM sync, Scout/Engineer aimed tricks & laser, PukeyKiss 12.25s sync, coop BustBoth/card 201,
// seat movement lock, and story soul flashback mist without skip.
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV13
