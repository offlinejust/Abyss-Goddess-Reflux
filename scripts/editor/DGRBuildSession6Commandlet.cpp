#include "DGRBuildSession6Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBattleMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRSession6, Log, All);

UDGRBuildSession6Commandlet::UDGRBuildSession6Commandlet() {
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UDGRBuildSession6Commandlet::Main(const FString& Params) {
    UE_LOG(LogDGRSession6, Display, TEXT("=== DGR Session 6 Blueprint Builder ==="));

    FString Err;
    UBlueprint* BattleMathBP = DGRBattleMath::BuildBattleMathLibrary(Err);
    if (!BattleMathBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildBattleMathLibrary failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *BattleMathBP->GetPathName());

    UE_LOG(LogDGRSession6, Display, TEXT("=== DGR Session 6 Builder SUCCEEDED ==="));
    return 0;
}
