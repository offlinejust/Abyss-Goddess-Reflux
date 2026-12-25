#pragma once

#include "CoreMinimal.h"

class UWorld;

struct FK2SuiteCounters {
    int32 Passed = 0;
    int32 Failed = 0;
    void Expect(bool Cond, const TCHAR* Name, const FString& Detail = TEXT(""));
};

void RunK2BuilderTestSuites(FK2SuiteCounters& R, UWorld* World);
void RunK2ReviewFixSuites(FK2SuiteCounters& R, UWorld* World);
