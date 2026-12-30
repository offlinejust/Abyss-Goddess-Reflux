#pragma once

#include "K2Builder.h"

namespace DGRK2 {

/**
 * Symmetrically locks or restores dwarf movement & controller-yaw body rotation
 * while seated at the DGR counter (fixes v1.3.0 items #10 leg-yaw and #11 off-stool drift).
 */
void EmitSeatMovementLock(FK2Builder& B, const FK2Val& CharVal, bool bLock);

/**
 * Keeps the seated dwarf pinned to SeatLocation/SeatRotation on Tick unless
 * 3P_DGR_ChainBreak_CountertopKiss_Montage is active.
 */
void EmitSeatTickCorrection(FK2Builder& E);

/**
 * Stops 1P and 3P montages on CharVal, optionally preserving 3P seated legs (DefaultGroup).
 */
void EmitStopCharMontages(FK2Builder& B, const FK2Val& CharVal, float BlendOut, bool bPreserveSeatPose = false);

} // namespace DGRK2
