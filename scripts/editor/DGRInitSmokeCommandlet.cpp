#include "DGRInitSmokeCommandlet.h"

#include "FindInBlueprintManager.h"
#include "GameFramework/Actor.h"
#include "K2Builder.h"

UDGRInitSmokeCommandlet::UDGRInitSmokeCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRInitSmokeCommandlet::Main(const FString& Params) {
    FFindInBlueprintSearchManager::Get();

    FK2Diag Diag;
    UBlueprint* BP = FK2Emitter::CreateFreshBlueprint(
        TEXT("/Game/DGR_Mod"), TEXT("InitSpacerig"), AActor::StaticClass(), Diag);
    if (!BP || Diag.HasErrors()) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: %s"), *Diag.FormatSummary());
        return 1;
    }

    {
        FK2Builder Ev = FK2Builder::BeginEvent(BP, AActor::StaticClass(), TEXT("ReceiveBeginPlay"), Diag);
        Ev.Print(Ev.Str(TEXT("[DGR_MOD] InitSpacerig_C spawned in SpaceRig!")), true);
        Ev.End();
    }

    if (Diag.HasErrors() || !FK2Emitter::CompileBlueprint(BP, Diag) || !FK2Emitter::SaveBlueprint(BP, Diag)) {
        UE_LOG(LogTemp, Error, TEXT("DGR_INIT_SMOKE: %s"), *Diag.FormatSummary());
        return 1;
    }

    UE_LOG(LogTemp, Display, TEXT("DGR_INIT_SMOKE_PASS: class=%s errors=0"), *BP->GeneratedClass->GetPathName());
    return 0;
}
