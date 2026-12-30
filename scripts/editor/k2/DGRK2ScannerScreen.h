#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class USkeletalMesh;
class UWidgetBlueprint;
class FK2Builder;
struct FK2Diag;
struct FK2Val;

namespace DGRK2 {

// Builds /Game/DGR_Mod/UI/W_DGR_ScannerScreen — live Engineer LaserPointer screen (1, 2, or 3 revealed shots + "?" scan state).
UWidgetBlueprint* BuildScannerScreenWidget(UBlueprint* LocBP, FString& OutErr);

// Adds FPScannerWidget, TPScannerWidget, FlyShotMesh SCS components & variables to BP_DGR_ShotGlassItem (pre-compile).
void AddShotGlassV12SCSAndVars(UBlueprint* BP, UWidgetBlueprint* ScannerWBP, USkeletalMesh* ShotMesh, FK2Diag& Diag);

// Emits SetScannerScreenState, StartScoutGlassFlight, and TickScoutGlassFlight on BP_DGR_ShotGlassItem (post-compile).
void EmitShotGlassV12Functions(UBlueprint* BP, UWidgetBlueprint* ScannerWBP, FK2Diag& Diag);

// Emits ResolveClassGesture and GetBreakthroughStrikeDelay on BP_DGR_SeatController.
void EmitSeatControllerClassHelpers(UBlueprint* SeatBP, FK2Diag& Diag);

// Emits Scout grappling-hook cable aimed from Muzzle socket directly to the selected shot glass (v1.3.0).
void EmitScoutCableAimV13(FK2Builder& F, const FK2Val& PropId);

} // namespace DGRK2
