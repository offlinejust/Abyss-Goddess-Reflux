#include "DGRBuildSession6Commandlet.h"
#include "DGRBlueprintBuilder.h"
#include "DGRBuildBattleMath.h"
#include "DGRBuildDeckAndRules.h"
#include "DGRBuildSession5Stubs.h"
#include "DGRBuildVFXAndCoin.h"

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

    UBlueprint* DeckRulesBP = DGRDeckRules::BuildDeckAndRulesBlueprint(BattleMathBP, Err);
    if (!DeckRulesBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildDeckAndRulesBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *DeckRulesBP->GetPathName());

    UBlueprint* PCStubBP = DGRStubs::GetOrCreatePlayerControllerSpaceRigStub(Err);
    if (!PCStubBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("GetOrCreatePlayerControllerSpaceRigStub failed: %s"), *Err);
        return 1;
    }

    UBlueprint* DrinkVFXBP = DGRVFXCoin::BuildDrinkVFXControllerBlueprint(PCStubBP, Err);
    if (!DrinkVFXBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildDrinkVFXControllerBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *DrinkVFXBP->GetPathName());

    UBlueprint* CoinBP = DGRVFXCoin::BuildCoinFlipActorBlueprint(Err);
    if (!CoinBP) {
        UE_LOG(LogDGRSession6, Error, TEXT("BuildCoinFlipActorBlueprint failed: %s"), *Err);
        return 1;
    }
    UE_LOG(LogDGRSession6, Display, TEXT("Built and compiled: %s"), *CoinBP->GetPathName());

    UE_LOG(LogDGRSession6, Display, TEXT("=== DGR Session 6 Builder SUCCEEDED ==="));
    return 0;
}
