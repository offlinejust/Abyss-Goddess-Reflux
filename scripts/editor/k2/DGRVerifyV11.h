#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV11 {

// Verifies v1.1.0 features (black-platinum assets, DGR digit font, dwarf subtitles,
// styled animated screens, card-gain flight, bar menu extensions, jukebox dance, localization).
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);
int32 RunSnap2Checks(UWorld* World, int32& OutMissingFuncCalls);
int32 RunSnap4Checks(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV11
