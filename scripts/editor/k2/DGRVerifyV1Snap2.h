#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace DGRVerifyV1Snap2 {

// Runs runtime regression assertions for v1.0.0-snapshot.2 fixes:
// 1a (soul movement/drunk sway lock + PraySoul anim skip on LMB),
// 1b (central soul ghost sprite via native UTexture2D SubUV + ClipToBounds),
// 1c (QuickEffectCard autosize & wrapping),
// 1d (RU "Поглотить" instead of "Всосать"),
// 1e (ESC in soul modal triggers Refuse via UWindowWidget),
// 1f/2/2a (W_DGR_SoulReplaceHUD RootCanvas SelfHitTestInvisible & widget Collapsed on close).
int32 RunAll(UWorld* World, int32& OutMissingFuncCalls);

} // namespace DGRVerifyV1Snap2
