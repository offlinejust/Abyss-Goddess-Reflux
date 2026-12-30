#include "DGRVerifyCombatCommandlet.h"
#include "DGRVerifyStep2Souls.h"
#include "DGRVerifyV1Fixes.h"
#include "DGRVerifyV12.h"
#include "DGRVerifyV13.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerState.h"
#include "InstantUsable.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/Material.h"
#include "Misc/OutputDevice.h"
#include "PlayerCharacter.h"
#include "SingleUsableComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"
#include "WindowWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyCombat, Log, All);

namespace {

class FArrayErrorCapture : public FOutputDevice {
public:
    int32 ArrayErrors = 0;
    int32 AccessedNoneWarnings = 0;
    virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override {
        if (Verbosity == ELogVerbosity::Error &&
            (Category == FName(TEXT("LogArray")) || FCString::Stristr(V, TEXT("Attempted to access index")))) {
            ++ArrayErrors;
        }
        if (Category == FName(TEXT("LogScript")) && FCString::Stristr(V, TEXT("Accessed None"))) {
            ++AccessedNoneWarnings;
        }
    }
};

int32 GMissingFuncCalls = 0;

struct FBPFuncCall {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    FString FuncNameStr;
    TArray<uint8> ParamsBuf;

    FBPFuncCall(UObject* InTarget, const TCHAR* FuncName) : Target(InTarget), FuncNameStr(FuncName ? FuncName : TEXT("")) {
        if (Target) {
            Func = Target->FindFunction(FName(FuncName));
        }
        if (Func) {
            ParamsBuf.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->InitializeValue_InContainer(ParamsBuf.GetData());
                }
            }
        }
    }

    ~FBPFuncCall() {
        if (Func && ParamsBuf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->DestroyValue_InContainer(ParamsBuf.GetData());
                }
            }
        }
    }

    bool IsValid() const { return Target != nullptr && Func != nullptr; }

    template <typename T>
    bool SetParam(const TCHAR* Name, const T& Val) {
        if (!Func) return false;
        FProperty* Prop = Func->FindPropertyByName(FName(Name));
        if (!Prop) return false;
        *Prop->ContainerPtrToValuePtr<T>(ParamsBuf.GetData()) = Val;
        return true;
    }

    bool SetBool(const TCHAR* Name, bool Val) {
        if (!Func) return false;
        FBoolProperty* Prop = CastField<FBoolProperty>(Func->FindPropertyByName(FName(Name)));
        if (!Prop) return false;
        Prop->SetPropertyValue_InContainer(ParamsBuf.GetData(), Val);
        return true;
    }

    void Execute() {
        if (Target && Func) {
            Target->ProcessEvent(Func, ParamsBuf.GetData());
        } else if (Target && !Func) {
            ++GMissingFuncCalls;
            UE_LOG(LogDGRVerifyCombat, Error, TEXT("[FAIL] FBPFuncCall: function '%s' not found on '%s'"),
                   *FuncNameStr, *Target->GetClass()->GetName());
        }
    }

    template <typename T>
    T GetParam(const TCHAR* Name, T DefaultVal = T()) const {
        if (!Func) return DefaultVal;
        FProperty* Prop = Func->FindPropertyByName(FName(Name));
        if (!Prop) return DefaultVal;
        return *Prop->ContainerPtrToValuePtr<T>(ParamsBuf.GetData());
    }

    bool GetBool(const TCHAR* Name, bool DefaultVal = false) const {
        if (!Func) return DefaultVal;
        FBoolProperty* Prop = CastField<FBoolProperty>(Func->FindPropertyByName(FName(Name)));
        if (!Prop) return DefaultVal;
        return Prop->GetPropertyValue_InContainer(ParamsBuf.GetData());
    }
};

template <typename T>
T GetObjProp(UObject* Obj, const TCHAR* Name, T DefaultVal = T()) {
    if (!Obj) return DefaultVal;
    FProperty* Prop = Obj->GetClass()->FindPropertyByName(FName(Name));
    if (!Prop) return DefaultVal;
    return *Prop->ContainerPtrToValuePtr<T>(Obj);
}

template <typename T>
bool SetObjProp(UObject* Obj, const TCHAR* Name, const T& Val) {
    if (!Obj) return false;
    FProperty* Prop = Obj->GetClass()->FindPropertyByName(FName(Name));
    if (!Prop) return false;
    *Prop->ContainerPtrToValuePtr<T>(Obj) = Val;
    return true;
}

bool SetObjBool(UObject* Obj, const TCHAR* Name, bool Val) {
    if (!Obj) return false;
    FBoolProperty* Prop = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(FName(Name)));
    if (!Prop) return false;
    Prop->SetPropertyValue_InContainer(Obj, Val);
    return true;
}

bool GetObjBool(UObject* Obj, const TCHAR* Name, bool DefaultVal = false) {
    if (!Obj) return DefaultVal;
    FBoolProperty* Prop = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(FName(Name)));
    if (!Prop) return DefaultVal;
    return Prop->GetPropertyValue_InContainer(Obj);
}

bool SetObjPtr(UObject* Obj, const TCHAR* Name, UObject* Ptr) {
    if (!Obj) return false;
    FObjectPropertyBase* Prop = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(FName(Name)));
    if (!Prop) return false;
    Prop->SetObjectPropertyValue_InContainer(Obj, Ptr);
    return true;
}

TArray<int32>* GetIntArrayPtr(UObject* Obj, const TCHAR* Name) {
    if (!Obj) return nullptr;
    FArrayProperty* Prop = CastField<FArrayProperty>(Obj->GetClass()->FindPropertyByName(FName(Name)));
    if (!Prop) return nullptr;
    return Prop->ContainerPtrToValuePtr<TArray<int32>>(Obj);
}

TArray<bool>* GetBoolArrayPtr(UObject* Obj, const TCHAR* Name) {
    if (!Obj) return nullptr;
    FArrayProperty* Prop = CastField<FArrayProperty>(Obj->GetClass()->FindPropertyByName(FName(Name)));
    if (!Prop) return nullptr;
    return Prop->ContainerPtrToValuePtr<TArray<bool>>(Obj);
}

} // namespace

UDGRVerifyCombatCommandlet::UDGRVerifyCombatCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UDGRVerifyCombatCommandlet::Main(const FString& Params) {
    GMissingFuncCalls = 0;
    int32 Failures = 0;
    auto Check = [&](bool Cond, const FString& Msg) {
        if (!Cond) {
            ++Failures;
            UE_LOG(LogDGRVerifyCombat, Error, TEXT("[FAIL] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyCombat, Display, TEXT("[PASS] %s"), *Msg);
        }
    };

    FArrayErrorCapture ArrayCap;
    GLog->AddOutputDevice(&ArrayCap);
    FEditorScriptExecutionGuard ScriptGuard;

    UClass* MathClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.BPFL_DGR_BattleMath_C"));
    UClass* DeckClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
    UClass* CoreClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
    UClass* GMClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    UClass* FemmeClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));

    Check(MathClass != nullptr, TEXT("Load BPFL_DGR_BattleMath_C"));
    Check(DeckClass != nullptr, TEXT("Load BP_DGR_DeckAndRules_C"));
    Check(CoreClass != nullptr, TEXT("Load BP_DGR_BattleCore_C"));
    Check(GMClass != nullptr, TEXT("Load BP_DGR_GameManager_C"));
    Check(FemmeClass != nullptr, TEXT("Load BP_DGR_FemmeBillboard_C"));

    if (Failures > 0) {
        GLog->RemoveOutputDevice(&ArrayCap);
        return 1;
    }

    UObject* MathCDO = MathClass->GetDefaultObject();

    // 1. Live DT_DGR_MainGameRule via GetMainGameRuleConfig
    {
        FBPFuncCall Call(MathCDO, TEXT("GetMainGameRuleConfig"));
        Check(Call.IsValid(), TEXT("Find GetMainGameRuleConfig"));
        Call.Execute();
        Check(FMath::IsNearlyEqual(Call.GetParam<float>(TEXT("HardFamAlcoholMaxMultiplier")), 1.5f, 0.001f),
              TEXT("MainGameRule.HardFamAlcoholMaxMultiplier == 1.5"));
        Check(Call.GetParam<int32>(TEXT("MaxHellCoins")) == 999, TEXT("MainGameRule.MaxHellCoins == 999"));
        Check(FMath::IsNearlyEqual(Call.GetParam<float>(TEXT("FamIdleSoberDelaySec")), 15.0f, 0.001f),
              TEXT("MainGameRule.FamIdleSoberDelaySec == 15.0"));
        Check(FMath::IsNearlyEqual(Call.GetParam<float>(TEXT("FamIdleSoberRatePctPerSec")), 2.0f, 0.001f),
              TEXT("MainGameRule.FamIdleSoberRatePctPerSec == 2.0"));
        Check(FMath::IsNearlyEqual(Call.GetParam<float>(TEXT("WipeCountdownSec")), 10.0f, 0.001f),
              TEXT("MainGameRule.WipeCountdownSec == 10.0"));
    }

    // 2. Live DT_DGR_GameLevels via GetFamAlcoholMax
    {
        auto TestFamMax = [&](int32 L, int32 R, bool bHard, int32 Expected) {
            FBPFuncCall Call(MathCDO, TEXT("GetFamAlcoholMax"));
            Call.SetParam<int32>(TEXT("Level"), L);
            Call.SetParam<int32>(TEXT("Round"), R);
            Call.SetBool(TEXT("bHardMode"), bHard);
            Call.Execute();
            const int32 Got = Call.GetParam<int32>(TEXT("ReturnValue"));
            Check(Got == Expected, FString::Printf(TEXT("GetFamAlcoholMax(L%d R%d Hard=%d) == %d (got %d)"), L, R, bHard ? 1 : 0, Expected, Got));
        };
        TestFamMax(1, 1, false, 6);
        TestFamMax(1, 2, false, 12);
        TestFamMax(1, 3, false, 18);
        TestFamMax(1, 1, true, 9);
        TestFamMax(2, 1, false, 36);
        TestFamMax(3, 1, false, 66);
        TestFamMax(4, 3, false, 168);
        TestFamMax(5, 1, false, 186);
        TestFamMax(5, 3, false, 198);
        TestFamMax(6, 1, false, 216);
        TestFamMax(6, 1, true, 324);
    }

    // 3. Live DT_DGR_GameLevels via GetRerollCostBase (zero Array OOB on L1..L4)
    {
        const int32 ExpectedCosts[] = { 10, 20, 30, 40, 50, 60, 60 };
        for (int32 L = 1; L <= 7; ++L) {
            FBPFuncCall Call(MathCDO, TEXT("GetRerollCostBase"));
            Call.SetParam<int32>(TEXT("Level"), L);
            Call.SetParam<int32>(TEXT("Round"), 1);
            Call.Execute();
            const int32 Got = Call.GetParam<int32>(TEXT("ReturnValue"));
            Check(Got == ExpectedCosts[L - 1],
                  FString::Printf(TEXT("GetRerollCostBase(L%d, R1) == %d (got %d)"), L, ExpectedCosts[L - 1], Got));
        }
        {
            FBPFuncCall Call511(MathCDO, TEXT("GetRerollCostBase"));
            Call511.SetParam<int32>(TEXT("Level"), 5);
            Call511.SetParam<int32>(TEXT("Round"), 11);
            Call511.Execute();
            const int32 Got511 = Call511.GetParam<int32>(TEXT("ReturnValue"));
            Check(Got511 == 60, FString::Printf(TEXT("snap12 Item 2: GetRerollCostBase(L5, R11) == 60 (got %d)"), Got511));
        }
        Check(ArrayCap.ArrayErrors == 0, FString::Printf(TEXT("GetRerollCostBase zero Array OOB errors (got %d)"), ArrayCap.ArrayErrors));
    }

    // 4. Live DT_DGR_Flipbooks via BattleMath & FemmeBillboard
    {
        FBPFuncCall Call(MathCDO, TEXT("GetFlipbookMetadata"));
        Check(Call.IsValid(), TEXT("Find BPFL_DGR_BattleMath::GetFlipbookMetadata"));
        Call.SetParam<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_FAM_TRICK_TYPE_BOTTLE")));
        Call.Execute();
        Check(Call.GetBool(TEXT("bFound")), TEXT("GetFlipbookMetadata(PF_FAM_TRICK_TYPE_BOTTLE) bFound"));
        Check(Call.GetParam<int32>(TEXT("Cols")) == 7 && Call.GetParam<int32>(TEXT("Rows")) == 6 &&
              Call.GetParam<int32>(TEXT("FrameCount")) == 42,
              TEXT("GetFlipbookMetadata grid 7x6 frames=42 (full original 24fps timeline)"));
    }

    // Spawn transient game world for Actor Blueprint runtime tests (read-only, never saved)
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    Check(World != nullptr, TEXT("Create transient UWorld"));
    if (!World) {
        GLog->RemoveOutputDevice(&ArrayCap);
        return 1;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AActor* Deck = World->SpawnActor<AActor>(DeckClass, FTransform::Identity, SpawnParams);
    AActor* Core = World->SpawnActor<AActor>(CoreClass, FTransform::Identity, SpawnParams);
    AActor* GM = World->SpawnActor<AActor>(GMClass, FTransform::Identity, SpawnParams);
    AActor* Femme = World->SpawnActor<AActor>(FemmeClass, FTransform::Identity, SpawnParams);

    Check(Deck && Core && GM && Femme, TEXT("Spawn transient Deck, Core, GM, Femme actors"));

    // 4b. FemmeBillboard::GetVfxFlipbookInfo live DT_DGR_Flipbooks
    {
        FBPFuncCall Call(Femme, TEXT("GetVfxFlipbookInfo"));
        Check(Call.IsValid(), TEXT("Find BP_DGR_FemmeBillboard::GetVfxFlipbookInfo"));
        Call.SetParam<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_FAM_TRICK_TYPE_BOTTLE")));
        Call.Execute();
        Check(Call.GetBool(TEXT("bFound")) && Call.GetParam<int32>(TEXT("FrameCount")) == 42,
              FString::Printf(TEXT("FemmeBillboard::GetVfxFlipbookInfo live DT_DGR_Flipbooks (found=%d frames=%d)"),
                              Call.GetBool(TEXT("bFound")) ? 1 : 0, Call.GetParam<int32>(TEXT("FrameCount"))));
    }

    // 5. No 6-bottle cache on DeckAndRules + native GenerateBoard3Glasses
    Check(DeckClass->FindPropertyByName(FName(TEXT("RoundDeckStrongPool"))) == nullptr &&
          DeckClass->FindPropertyByName(FName(TEXT("RoundDeckWeakPool"))) == nullptr,
          TEXT("6-bottle cache removed from BP_DGR_DeckAndRules"));
    {
        bool bAllValid = true;
        for (int32 i = 0; i < 30; ++i) {
            FBPFuncCall Call(Deck, TEXT("GenerateBoard3Glasses"));
            Call.SetParam<int32>(TEXT("FamCurrentAlcohol"), 0);
            Call.SetParam<int32>(TEXT("ActiveTrickA"), 0);
            Call.SetParam<int32>(TEXT("ActiveTrickB"), 0);
            Call.SetParam<float>(TEXT("CoinMult1"), 1.0f);
            Call.SetParam<float>(TEXT("CoinMult2"), 1.0f);
            Call.Execute();
            const int32 ID0 = Call.GetParam<int32>(TEXT("ID0"));
            const int32 ID1 = Call.GetParam<int32>(TEXT("ID1"));
            const int32 ID2 = Call.GetParam<int32>(TEXT("ID2"));
            if (ID0 <= 0 || ID1 <= 0 || ID2 <= 0) bAllValid = false;
        }
        Check(bAllValid, TEXT("GenerateBoard3Glasses produces valid drink IDs across 30 deals"));
    }

    // 6. SuggestFemmeRule on L3 and L4 never returns out-of-pool TrickID=1
    {
        bool bL3Valid = true;
        bool bL4Valid = true;
        for (int32 i = 0; i < 30; ++i) {
            FBPFuncCall C3(Deck, TEXT("SuggestFemmeRule"));
            C3.SetParam<int32>(TEXT("Level"), 3);
            C3.SetParam<int32>(TEXT("FamCurrentAlcohol"), 10);
            C3.SetParam<int32>(TEXT("FamAlcoholMax"), 66);
            C3.SetParam<int32>(TEXT("ExcludeA"), 0);
            C3.SetParam<int32>(TEXT("ExcludeB"), 0);
            C3.Execute();
            const int32 A3 = C3.GetParam<int32>(TEXT("OutTrickA"));
            if (A3 == 1 || A3 <= 0) bL3Valid = false;

            FBPFuncCall C4(Deck, TEXT("SuggestFemmeRule"));
            C4.SetParam<int32>(TEXT("Level"), 4);
            C4.SetParam<int32>(TEXT("FamCurrentAlcohol"), 10);
            C4.SetParam<int32>(TEXT("FamAlcoholMax"), 108);
            C4.SetParam<int32>(TEXT("ExcludeA"), 0);
            C4.SetParam<int32>(TEXT("ExcludeB"), 0);
            C4.Execute();
            const int32 A4 = C4.GetParam<int32>(TEXT("OutTrickA"));
            if (A4 == 1 || A4 <= 0) bL4Valid = false;
        }
        Check(bL3Valid, TEXT("SuggestFemmeRule(L3) never returns out-of-pool TrickID=1"));
        Check(bL4Valid, TEXT("SuggestFemmeRule(L4) never returns out-of-pool TrickID=1"));
    }

    // 7. DrawRandomAvailableActiveCard: strictly live DT_DGR_SkillCards weights (only 1..3 have RandomDrawRate > 0) & HandCountDrawDecay = 0.7
    {
        bool bOnly123 = true;
        bool SeenCard[4] = { false, false, false, false };
        int32 Count1Base = 0;
        int32 Count1Decayed = 0;
        for (int32 i = 0; i < 40; ++i) {
            const float Roll = static_cast<float>(i) / 40.0f;
            FBPFuncCall Call(Deck, TEXT("DrawRandomAvailableActiveCard"));
            Check(Call.SetParam<int32>(TEXT("Copies1"), 0) &&
                  Call.SetParam<int32>(TEXT("Copies2"), 0) &&
                  Call.SetParam<int32>(TEXT("Copies3"), 0) &&
                  Call.SetParam<float>(TEXT("Roll01"), Roll),
                  TEXT("Bind DrawRandomAvailableActiveCard params"));
            Call.Execute();
            const int32 SID = Call.GetParam<int32>(TEXT("SkillID"));
            if (SID < 1 || SID > 3) bOnly123 = false;
            else SeenCard[SID] = true;
            if (SID == 1) ++Count1Base;

            FBPFuncCall CallDec(Deck, TEXT("DrawRandomAvailableActiveCard"));
            CallDec.SetParam<int32>(TEXT("Copies1"), 0);
            CallDec.SetParam<int32>(TEXT("Copies2"), 2);
            CallDec.SetParam<int32>(TEXT("Copies3"), 2);
            CallDec.SetParam<float>(TEXT("Roll01"), Roll);
            CallDec.Execute();
            const int32 SIDDec = CallDec.GetParam<int32>(TEXT("SkillID"));
            if (SIDDec < 1 || SIDDec > 3) bOnly123 = false;
            if (SIDDec == 1) ++Count1Decayed;
        }
        Check(bOnly123 && SeenCard[1] && SeenCard[2] && SeenCard[3],
              FString::Printf(TEXT("DrawRandomAvailableActiveCard sweeps [0,1) strictly within {1,2,3} (seen 1=%d 2=%d 3=%d)"),
                              SeenCard[1] ? 1 : 0, SeenCard[2] ? 1 : 0, SeenCard[3] ? 1 : 0));
        Check(Count1Decayed > Count1Base,
              FString::Printf(TEXT("DrawRandomAvailableActiveCard HandCountDrawDecay=0.7 increases Card1 share when Copies2=Copies3=2 (%d > %d)"),
                              Count1Decayed, Count1Base));
    }

    // Wire Core <-> Deck <-> GM
    SetObjPtr(Core, TEXT("DeckAndRules"), Deck);
    SetObjPtr(Core, TEXT("OwnerGameManager"), GM);
    SetObjPtr(GM, TEXT("BattleCore"), Core);
    SetObjPtr(GM, TEXT("DeckAndRules"), Deck);

    // 8. StartBattleRound + BartenderPlacedIdx randomness (not stuck at 2)
    {
        FBPFuncCall StartC(Core, TEXT("StartBattleRound"));
        StartC.SetParam<int32>(TEXT("Level"), 1);
        StartC.SetParam<int32>(TEXT("Round"), 1);
        Check(StartC.SetBool(TEXT("bInHardMode"), false), TEXT("Bind StartBattleRound::bInHardMode"));
        StartC.Execute();

        bool Seen[3] = { false, false, false };
        for (int32 i = 0; i < 40; ++i) {
            FBPFuncCall Deal(Core, TEXT("EnterPlayDrinkToBoard"));
            Deal.Execute();
            const int32 BPIdx = GetObjProp<int32>(Core, TEXT("BartenderPlacedIdx"), -1);
            if (BPIdx >= 0 && BPIdx <= 2) Seen[BPIdx] = true;
        }
        Check(Seen[0] && Seen[1] && Seen[2], TEXT("BartenderPlacedIdx spans 0, 1, 2 across deals"));
    }

    // 9. Idle sobering anti-exploit: rejected RerollBoard does NOT reset IdleElapsedSeconds; valid PlayBoard DOES
    {
        SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("DefaultPlayer"));
        {
            FBPFuncCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"));
            Ens.SetParam<FString>(TEXT("PlayerKey"), TEXT("DefaultPlayer"));
            Ens.Execute();
        }
        SetObjProp<int32>(Core, TEXT("BattlePhase"), 1);
        {
            FBPFuncCall SetC(Core, TEXT("SSOT_SetCoins"));
            SetC.SetParam<int32>(TEXT("NewCoins"), 0);
            SetC.Execute();
        }
        SetObjProp<int32>(Core, TEXT("PlayerFreeChangeCount"), 0);
        SetObjProp<int32>(Core, TEXT("CurrentTurnRerolls"), 0);
        SetObjProp<float>(GM, TEXT("IdleElapsedSeconds"), 12.0f);

        SetObjProp<int32>(Core, TEXT("CurrentTurnRerolls"), 1);
        FBPFuncCall BadRR(Core, TEXT("RerollBoard"));
        BadRR.Execute();
        Check(!BadRR.GetBool(TEXT("bSuccess")), TEXT("Paid 2nd RerollBoard with 0 coins rejected"));
        const float IdleAfterBad = GetObjProp<float>(GM, TEXT("IdleElapsedSeconds"), -1.0f);
        Check(FMath::IsNearlyEqual(IdleAfterBad, 12.0f, 0.01f),
              FString::Printf(TEXT("Rejected RerollBoard preserves IdleElapsedSeconds=12.0 (got %.2f)"), IdleAfterBad));

        FBPFuncCall GoodPlay(Core, TEXT("PlayBoard"));
        GoodPlay.Execute();
        Check(GoodPlay.GetBool(TEXT("bSuccess")), TEXT("Valid PlayBoard succeeds"));
        const float IdleAfterGood = GetObjProp<float>(GM, TEXT("IdleElapsedSeconds"), -1.0f);
        Check(FMath::IsNearlyEqual(IdleAfterGood, 0.0f, 0.01f),
              FString::Printf(TEXT("Valid PlayBoard resets IdleElapsedSeconds=0.0 (got %.2f)"), IdleAfterGood));
    }

    auto SetSSOTHand = [&](const TArray<int32>& C, const TArray<bool>& S, const TArray<int32>& R) {
        FBPFuncCall SetH(Core, TEXT("SSOT_SetHand"));
        SetH.SetParam<TArray<int32>>(TEXT("Cards"), C);
        SetH.SetParam<TArray<bool>>(TEXT("Sealed"), S);
        SetH.SetParam<TArray<int32>>(TEXT("Remain"), R);
        SetH.Execute();
    };
    auto GetSSOTHandCards = [&]() -> TArray<int32> {
        FBPFuncCall GetH(Core, TEXT("SSOT_GetHand"));
        GetH.Execute();
        return GetH.GetParam<TArray<int32>>(TEXT("Cards"));
    };
    auto SetSSOTPenalties = [&](int32 Pen, int32 Ice, bool bBlk) {
        FBPFuncCall SetP(Core, TEXT("SSOT_SetPenalties"));
        SetP.SetParam<int32>(TEXT("Penalty"), Pen);
        SetP.SetParam<int32>(TEXT("IcepickCount"), Ice);
        SetP.SetBool(TEXT("bIronWillBlocked"), bBlk);
        SetP.Execute();
    };

    // 10. Card 0007 (Doping) stacking in PendingDopingCardIDs
    {
        SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
        SetObjProp<int32>(Core, TEXT("PlayerHandLimit"), 6);
        SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 10);
        SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 20);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickA"), 0);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickB"), 0);
        SetSSOTHand({ 7, 7 }, { false, false }, { 0, 0 });
        if (TArray<int32>* PD = GetIntArrayPtr(Core, TEXT("PendingDopingCardIDs"))) { PD->Reset(); }

        FBPFuncCall U1(Core, TEXT("UseTrickCard"));
        U1.SetParam<int32>(TEXT("HandIndex"), 0);
        U1.SetParam<int32>(TEXT("TargetGlassIdx"), 0);
        U1.Execute();
        FBPFuncCall U2(Core, TEXT("UseTrickCard"));
        U2.SetParam<int32>(TEXT("HandIndex"), 0);
        U2.SetParam<int32>(TEXT("TargetGlassIdx"), 0);
        U2.Execute();

        TArray<int32>* PD = GetIntArrayPtr(Core, TEXT("PendingDopingCardIDs"));
        Check(U1.GetBool(TEXT("bSuccess")) && U2.GetBool(TEXT("bSuccess")) && PD && PD->Num() == 2,
              FString::Printf(TEXT("Card 0007 stacks into PendingDopingCardIDs (num=%d)"), PD ? PD->Num() : -1));

        // Execute RunPostCheerPhases to verify BOTH stacked passive Demon Liver cards (101..104) are actually granted into SSOT hand
        SetObjProp<int32>(Core, TEXT("PlayerHandLimit"), 6);
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), -1);
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);
        SetObjProp<int32>(Core, TEXT("PendingPukeyKissReplaceChecks"), -1);
        SetObjProp<int32>(Core, TEXT("PendingBreakthroughChecks"), 0);
        SetObjProp<int32>(Core, TEXT("FamRuleGauge"), 0);
        SetObjProp<int32>(Core, TEXT("LastPlayerDrinkCount"), 1);

        FBPFuncCall PostCheer(Core, TEXT("RunPostCheerPhases"));
        Check(PostCheer.IsValid(), TEXT("Find RunPostCheerPhases"));
        PostCheer.Execute();

        TArray<int32> HC = GetSSOTHandCards();
        int32 PassiveCount = 0;
        for (int32 CID : HC) {
            if (CID >= 101 && CID <= 104) ++PassiveCount;
        }
        Check(PassiveCount == 2 && PD && PD->Num() == 0,
              FString::Printf(TEXT("RunPostCheerPhases grants 2 stacked Demon Liver passives (got %d) and clears PendingDopingCardIDs (rem=%d)"),
                              PassiveCount, PD ? PD->Num() : -1));
    }

    // 11. DA_FamSkillItem_0017 uses >= (PlayerCurrentAlcohol == PlayerAlcoholMax) AND 0014 fires strictly BEFORE BustBoth
    {
        // Save real CDO default CheerHoldSeconds before overriding to 0.0 for synchronous unit tests
        const float DefaultCheerHold = GetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 0.0f);
        Check(DefaultCheerHold >= 4.8f, FString::Printf(TEXT("snap12 Item 1: Core default CheerHoldSeconds >= 4.8s (got %.2f)"), DefaultCheerHold));
        SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 0.0f);

        // Test 0017 exact boundary >= (PlayerCurrentAlcohol == EffectiveMax after -10 penalty):
        // PlayerAlcoholMax=25, Penalty=0 -> after +5 drink, PlayerAlc=15; Fam drinks +5 -> LastPlayerDelta(5) <= LastFamDelta(5)
        // triggers 0017 -> Penalty=10 -> EffectiveMax=15 -> 15 >= 15 MUST bust (would NOT bust with old >).
        SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
        SetSSOTHand({}, {}, {});
        SetSSOTPenalties(0, 0, false);
        SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 10);
        SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 25);
        SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0);
        SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 30);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickA"), 17);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickB"), 0);
        if (TArray<int32>* IDs = GetIntArrayPtr(Core, TEXT("BoardDrinkIDs"))) { *IDs = { 20, 20, 20 }; }
        if (TArray<int32>* Alcs = GetIntArrayPtr(Core, TEXT("BoardDrinkAlcohols"))) { *Alcs = { 5, 5, 5 }; }
        if (TArray<bool>* Brk = GetBoolArrayPtr(Core, TEXT("BoardGlassBroken"))) { *Brk = { false, false, false }; }
        if (TArray<bool>* Opn = GetBoolArrayPtr(Core, TEXT("BoardGlassOpened"))) { *Opn = { false, false, false }; }
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);

        FBPFuncCall Cheer17(Core, TEXT("RunBartenderSelectAndCheer"));
        Cheer17.Execute();
        const int32 Out17 = GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0);
        const int32 PA17 = GetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), -1);
        Check(Out17 == 3 && PA17 == 15, FString::Printf(TEXT("Trick 0017 triggers at exact boundary PlayerAlcohol(15) == EffectiveMax(15) (LastRoundOutcome=%d, PA=%d)"), Out17, PA17));

        // Test 0014 strictly BEFORE BustBoth: both exceed MaxAlc, Fam exceeds by only 2 (< OverkillMargin=10), so 0014 rolls Fam back and outcome must be BustPlayer(3), NOT BustBoth(1)!
        SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
        SetSSOTHand({}, {}, {});
        SetSSOTPenalties(0, 0, false);
        SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 14);
        SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 15);
        SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 10);
        SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 12);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickA"), 14);
        SetObjProp<int32>(Core, TEXT("ActiveFamTrickB"), 0);
        if (TArray<int32>* IDs = GetIntArrayPtr(Core, TEXT("BoardDrinkIDs"))) { *IDs = { 20, 20, 20 }; }
        if (TArray<int32>* Alcs = GetIntArrayPtr(Core, TEXT("BoardDrinkAlcohols"))) { *Alcs = { 5, 5, 5 }; }
        if (TArray<bool>* Brk = GetBoolArrayPtr(Core, TEXT("BoardGlassBroken"))) { *Brk = { false, false, false }; }
        if (TArray<bool>* Opn = GetBoolArrayPtr(Core, TEXT("BoardGlassOpened"))) { *Opn = { false, false, false }; }
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
        SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);

        FBPFuncCall Cheer14(Core, TEXT("RunBartenderSelectAndCheer"));
        Cheer14.Execute();
        const int32 Out14 = GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0);
        const int32 FamAlcAfter14 = GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), -1);
        Check(Out14 == 3 && FamAlcAfter14 < 12,
              FString::Printf(TEXT("Trick 0014 fires BEFORE BustBoth (LastRoundOutcome=%d, expected 3; FamAlc=%d < 12)"), Out14, FamAlcAfter14));

        // Restore real CheerHoldSeconds default so subsequent tests verify cheer-hold deferral (BattlePhase==7)
        SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), DefaultCheerHold);
    }

    // 12. TickFemmeIdleSobering enforces 15.0s delay when counter is empty + LevelWinCount increments
    {
        SetObjBool(GM, TEXT("bInDGRGame"), true);
        SetObjPtr(GM, TEXT("SeatedPlayer"), nullptr);
        SetObjProp<float>(GM, TEXT("IdleElapsedSeconds"), 0.0f);
        SetObjProp<float>(GM, TEXT("FamSoberAccumulator"), 0.0f);
        SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 100);
        SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 50);

        FBPFuncCall T10(GM, TEXT("TickFemmeIdleSobering"));
        T10.SetParam<float>(TEXT("DeltaSeconds"), 10.0f);
        T10.Execute();
        const int32 FamAfter10 = GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), -1);
        Check(FamAfter10 == 50, FString::Printf(TEXT("IdleSobering empty counter: 10s (<15s) keeps FamAlc=50 (got %d)"), FamAfter10));

        FBPFuncCall T6(GM, TEXT("TickFemmeIdleSobering"));
        T6.SetParam<float>(TEXT("DeltaSeconds"), 6.0f);
        T6.Execute();
        const int32 FamAfter16 = GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), -1);
        Check(FamAfter16 == 48, FString::Printf(TEXT("IdleSobering threshold crossing (10+6=16s -> 1.0s sober): FamAlc == 48 (got %d)"), FamAfter16));

        FBPFuncCall T2(GM, TEXT("TickFemmeIdleSobering"));
        T2.SetParam<float>(TEXT("DeltaSeconds"), 2.0f);
        T2.Execute();
        const int32 FamAfter18 = GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), -1);
        Check(FamAfter18 == 44, FString::Printf(TEXT("IdleSobering empty counter (18s -> 3.0s sober @ 2%%/s of 100): FamAlc == 44 (got %d)"), FamAfter18));

        // LevelWinCount increment (0 -> 1 -> 2 -> 0 and Level 1 -> 2)
        SetObjProp<int32>(GM, TEXT("CurrentLevel"), 1);
        SetObjProp<int32>(GM, TEXT("CurrentRound"), 1);
        SetObjProp<int32>(GM, TEXT("LevelWinCount"), 0);
        for (int32 w = 1; w <= 3; ++w) {
            FBPFuncCall WinC(GM, TEXT("HandleBattleRoundEnded"));
            WinC.SetParam<int32>(TEXT("Outcome"), 2);
            WinC.SetParam<int32>(TEXT("WonLevel"), 1);
            WinC.Execute();
        }
        const int32 LvlAfter3 = GetObjProp<int32>(GM, TEXT("CurrentLevel"), -1);
        const int32 WCAfter3 = GetObjProp<int32>(GM, TEXT("LevelWinCount"), -1);
        Check(LvlAfter3 == 2 && WCAfter3 == 0,
              FString::Printf(TEXT("HandleBattleRoundEnded advances L1->L2 after 3 wins (Level=%d, WinCount=%d)"), LvlAfter3, WCAfter3));
    }

    // 13. Zero duplicate personal scalars on BP_DGR_BattleCore (SSOT lives exclusively on GameManager *ByKey)
    {
        const TCHAR* RemovedVars[] = {
            TEXT("RoundAlcoholMaxPenalty"), TEXT("PlayerCoins"), TEXT("PlayerTotalXP"),
            TEXT("HandCards"), TEXT("HandSealed"), TEXT("HandRemainTurns"),
            TEXT("IcepickUseCount"), TEXT("bIronWillBlockedByIcepick"), TEXT("CardRanks")
        };
        for (const TCHAR* VarName : RemovedVars) {
            Check(CoreClass->FindPropertyByName(FName(VarName)) == nullptr,
                  FString::Printf(TEXT("Removed duplicate personal var from BattleCore: %s"), VarName));
        }
        // Forcing-card flags must replicate so non-host clients run accurate two-step glass selection
        for (const TCHAR* RepFlag : {
                 TEXT("bTwoHandsActive"), TEXT("bMadnessBellProc"),
                 TEXT("bBreakthroughActive"), TEXT("bPukeyKissActive") }) {
            FProperty* P = CoreClass->FindPropertyByName(FName(RepFlag));
            Check(P != nullptr && P->HasAnyPropertyFlags(CPF_Net),
                  FString::Printf(TEXT("BattleCore forcing flag replicated: %s"), RepFlag));
        }
        // Single atomic RepNotify revision replaces host-only suppression flag
        UClass* BrCls13 = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        FProperty* RevProp = BrCls13 ? BrCls13->FindPropertyByName(FName(TEXT("RepCombatHudRevision"))) : nullptr;
        Check(RevProp != nullptr && RevProp->HasAnyPropertyFlags(CPF_Net | CPF_RepNotify),
              TEXT("PlayerBridge exposes RepCombatHudRevision with CPF_Net | CPF_RepNotify"));
        Check(BrCls13 && BrCls13->FindPropertyByName(FName(TEXT("bSuppressHudRepRefresh"))) == nullptr,
              TEXT("PlayerBridge removed host-only bSuppressHudRepRefresh"));
    }

    // 14. Multi-player SSOT isolation (PlayerA vs PlayerB: coins, XP, ranks, frozen RemainTurns on player switch)
    {
        for (const TCHAR* K : { TEXT("PlayerA"), TEXT("PlayerB") }) {
            FBPFuncCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"));
            Ens.SetParam<FString>(TEXT("PlayerKey"), K);
            Ens.Execute();
        }
        {
            FBPFuncCall SC(GM, TEXT("SetPlayerCoins"));
            SC.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            SC.SetParam<int32>(TEXT("NewCoins"), 140);
            SC.Execute();
            FBPFuncCall SCB(GM, TEXT("SetPlayerCoins"));
            SCB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
            SCB.SetParam<int32>(TEXT("NewCoins"), 25);
            SCB.Execute();
        }
        {
            FBPFuncCall AX(GM, TEXT("AddPlayerLiverXP"));
            Check(AX.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA")) &&
                  AX.SetParam<int32>(TEXT("DeltaXP"), 35) &&
                  AX.SetBool(TEXT("bInHardMode"), false),
                  TEXT("Bind AddPlayerLiverXP(PlayerA, 35, bInHardMode=false)"));
            AX.Execute();
        }
        {
            FBPFuncCall SR(GM, TEXT("SetPlayerSkillRank"));
            SR.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            SR.SetParam<int32>(TEXT("SkillID"), 1);
            SR.SetParam<int32>(TEXT("Rank"), 3);
            SR.Execute();
        }
        // Give PlayerA a passive card (101) with RemainTurns=2, switch to PlayerB and tick ReduceAlcohol -> PlayerA's RemainTurns stays frozen at 2!
        SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("PlayerA"));
        SetSSOTHand({ 1, 101 }, { false, false }, { 0, 2 });
        SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("PlayerB"));
        SetSSOTHand({ 2, 201 }, { false, false }, { 0, 2 });
        {
            FBPFuncCall Red(Core, TEXT("RunReduceAlcoholAndNextTurn"));
            Red.Execute();
        }
        // Check PlayerB decremented 2 -> 1, while PlayerA remained frozen at 2
        {
            FBPFuncCall GB(GM, TEXT("GetPlayerHandArrays"));
            GB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
            GB.Execute();
            TArray<int32> RemB = GB.GetParam<TArray<int32>>(TEXT("Remain"));
            Check(RemB.Num() == 2 && RemB[1] == 1,
                  FString::Printf(TEXT("Active PlayerB passive RemainTurns decremented 2->1 (got %d)"), RemB.Num() == 2 ? RemB[1] : -1));
        }
        {
            FBPFuncCall GA(GM, TEXT("GetPlayerHandArrays"));
            GA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            GA.Execute();
            TArray<int32> RemA = GA.GetParam<TArray<int32>>(TEXT("Remain"));
            Check(RemA.Num() == 2 && RemA[1] == 2,
                  FString::Printf(TEXT("Benched PlayerA passive RemainTurns frozen at 2 (got %d)"), RemA.Num() == 2 ? RemA[1] : -1));
        }
        {
            FBPFuncCall GCA(GM, TEXT("GetPlayerCoins"));
            GCA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            GCA.Execute();
            FBPFuncCall GCB(GM, TEXT("GetPlayerCoins"));
            GCB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
            GCB.Execute();
            FBPFuncCall GXA(GM, TEXT("GetPlayerLiverXP"));
            GXA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            GXA.Execute();
            FBPFuncCall GXB(GM, TEXT("GetPlayerLiverXP"));
            GXB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
            GXB.Execute();
            FBPFuncCall GRA(GM, TEXT("GetPlayerSkillRank"));
            GRA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            GRA.SetParam<int32>(TEXT("SkillID"), 1);
            GRA.Execute();
            FBPFuncCall GRB(GM, TEXT("GetPlayerSkillRank"));
            GRB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
            GRB.SetParam<int32>(TEXT("SkillID"), 1);
            GRB.Execute();
            Check(GCA.GetParam<int32>(TEXT("Coins")) == 140 && GCB.GetParam<int32>(TEXT("Coins")) == 25,
                  TEXT("SSOT isolated HellCoins (PlayerA=140, PlayerB=25)"));
            Check(GXA.GetParam<int32>(TEXT("TotalXP")) == 35 && GXB.GetParam<int32>(TEXT("TotalXP")) == 0,
                  TEXT("SSOT isolated LiverXP (PlayerA=35, PlayerB=0)"));
            Check(GRA.GetParam<int32>(TEXT("Rank")) == 3 && GRB.GetParam<int32>(TEXT("Rank")) == 0,
                  TEXT("SSOT isolated CardRank[1] (PlayerA=3, PlayerB=0)"));
        }
    }

    // 15. AwardVictoryToParticipants: 100% reward to participants, 0 to non-participants
    {
        FBPFuncCall MarkA(GM, TEXT("MarkPlayerParticipatedInRound"));
        MarkA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        MarkA.Execute();

        FBPFuncCall Aw(GM, TEXT("AwardVictoryToParticipants"));
        Aw.SetParam<int32>(TEXT("RewardCoins"), 50);
        Aw.SetParam<int32>(TEXT("WonLevel"), 1);
        Aw.Execute();

        FBPFuncCall GCA(GM, TEXT("GetPlayerCoins"));
        GCA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        GCA.Execute();
        FBPFuncCall GCB(GM, TEXT("GetPlayerCoins"));
        GCB.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerB"));
        GCB.Execute();
        Check(GCA.GetParam<int32>(TEXT("Coins")) == 190 && GCB.GetParam<int32>(TEXT("Coins")) == 25,
              FString::Printf(TEXT("AwardVictoryToParticipants gave +50 to PlayerA (190) and +0 to PlayerB (25): got A=%d B=%d"),
                              GCA.GetParam<int32>(TEXT("Coins")), GCB.GetParam<int32>(TEXT("Coins"))));
    }

    // 16. TriggerRunDefeat preserves meta progress (LiverXP, HellCoins) and clears hands
    {
        SetObjBool(GM, TEXT("bInDGRGame"), true);
        FBPFuncCall Def(GM, TEXT("TriggerRunDefeat"));
        Def.SetBool(TEXT("bUseMedBay"), false);
        Def.Execute();

        Check(!GetObjBool(GM, TEXT("bInDGRGame"), true), TEXT("TriggerRunDefeat sets bInDGRGame=false"));
        FBPFuncCall GCA(GM, TEXT("GetPlayerCoins"));
        GCA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        GCA.Execute();
        FBPFuncCall GXA(GM, TEXT("GetPlayerLiverXP"));
        GXA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        GXA.Execute();
        FBPFuncCall GHA(GM, TEXT("GetPlayerHandArrays"));
        GHA.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        GHA.Execute();
        TArray<int32> CardsAfterDefeat = GHA.GetParam<TArray<int32>>(TEXT("Cards"));
        FBPFuncCall GRDef(GM, TEXT("GetPlayerSkillRank"));
        GRDef.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
        GRDef.SetParam<int32>(TEXT("SkillID"), 1);
        GRDef.Execute();
        Check(GCA.GetParam<int32>(TEXT("Coins")) == 190 && GXA.GetParam<int32>(TEXT("TotalXP")) == 35 &&
              CardsAfterDefeat.Num() == 0 && GRDef.GetParam<int32>(TEXT("Rank")) == 0,
              FString::Printf(TEXT("TriggerRunDefeat preserves Coins=190, XP=35, clears hand, resets composite CardRank[1]=0 (got Coins=%d XP=%d Cards=%d Rank=%d)"),
                              GCA.GetParam<int32>(TEXT("Coins")), GXA.GetParam<int32>(TEXT("TotalXP")),
                              CardsAfterDefeat.Num(), GRDef.GetParam<int32>(TEXT("Rank"))));

        // Verify HandleBustBothDraw preserves Cool Off run penalty (0003) & clears round-scoped penalty (0017) + icepick/IW flags
        {
            FBPFuncCall SP1(GM, TEXT("SetPlayerRoundPenalties"));
            SP1.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            SP1.SetParam<int32>(TEXT("Penalty"), 10);
            SP1.SetParam<int32>(TEXT("IcepickCount"), 2);
            SP1.SetBool(TEXT("bIronWillBlocked"), true);
            SP1.Execute();
            FBPFuncCall AddRunP(GM, TEXT("AddPlayerRunAlcPenalty"));
            AddRunP.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            AddRunP.SetParam<int32>(TEXT("Delta"), 10);
            AddRunP.Execute();
            FBPFuncCall DrawC(GM, TEXT("HandleBustBothDraw"));
            Check(DrawC.IsValid(), TEXT("Find HandleBustBothDraw"));
            DrawC.Execute();
            FBPFuncCall GP1(GM, TEXT("GetPlayerRoundPenalties"));
            GP1.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerA"));
            GP1.Execute();
            Check(GP1.GetParam<int32>(TEXT("Penalty")) == 10 && GP1.GetParam<int32>(TEXT("IcepickCount")) == 0 &&
                  !GP1.GetBool(TEXT("bIronWillBlocked")),
                  FString::Printf(TEXT("HandleBustBothDraw preserves CoolOff RunPenalty=10, clears RoundPenalty/icepick/IW flags (pen=%d ice=%d blk=%d)"),
                                  GP1.GetParam<int32>(TEXT("Penalty")), GP1.GetParam<int32>(TEXT("IcepickCount")),
                                  GP1.GetBool(TEXT("bIronWillBlocked")) ? 1 : 0));
        }

        // Create a single transient concrete Blueprint subclass of abstract APlayerCharacter for tests 16-17
        UBlueprint* VerifyCharBP = FKismetEditorUtilities::CreateBlueprint(
            APlayerCharacter::StaticClass(), GetTransientPackage(), FName(TEXT("BP_DGR_VerifyPlayerChar")),
            BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
        if (VerifyCharBP) {
            FKismetEditorUtilities::CompileBlueprint(VerifyCharBP);
        }
        UClass* ConcretePCClass = VerifyCharBP ? VerifyCharBP->GeneratedClass.Get() : nullptr;
        Check(ConcretePCClass != nullptr, TEXT("Create transient concrete APlayerCharacter class"));
        FActorSpawnParameters AlwaysSpawnParams;
        AlwaysSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        // Verify AddPlayerLiverXP never regenerates spent Iron Will LP (adds only positive level-up delta) via real runtime path
        {
            APlayerState* PS_LP = World->SpawnActor<APlayerState>();
            APlayerCharacter* Char_LP = ConcretePCClass
                ? World->SpawnActor<APlayerCharacter>(ConcretePCClass, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnParams)
                : nullptr;
            Check(PS_LP != nullptr && Char_LP != nullptr, TEXT("Spawn PS_LP and Char_LP for Iron Will LP test"));
            if (PS_LP && Char_LP) {
                UClass* IntoxClass = LoadObject<UClass>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"));
                Check(IntoxClass != nullptr, TEXT("Load BP_IntoxicationComponent_C for test 16"));
                if (IntoxClass) {
                    UActorComponent* IntoxComp = NewObject<UActorComponent>(Char_LP, IntoxClass);
                    IntoxComp->RegisterComponent();
                    SetObjProp<UObject*>(Char_LP, TEXT("IntoxicationComponent"), IntoxComp);
                }
                UActorComponent* UsableComp = NewObject<UActorComponent>(Char_LP, USingleUsableComponent::StaticClass());
                UsableComp->RegisterComponent();
                SetObjProp<UObject*>(Char_LP, TEXT("UsableComponent"), UsableComp);

                PS_LP->SetPlayerName(TEXT("LPTest"));
                Char_LP->SetPlayerState(PS_LP);
                Check(PS_LP->GetPawn() == Char_LP,
                      TEXT("PS_LP->GetPawn() matches Char_LP after SetPlayerState"));

                FBPFuncCall RegLP(GM, TEXT("RegisterPlayerClientId"));
                RegLP.SetParam<UObject*>(TEXT("InPlayerState"), PS_LP);
                RegLP.SetParam<FString>(TEXT("InClientGuid"), TEXT("LPGUID"));
                RegLP.Execute();
                const FString KeyLP = TEXT("LPTest_LPGUID");

                // Level up from 0 -> 100 XP (reaches Lv3+ with MaxLP >= 1)
                FBPFuncCall AX1(GM, TEXT("AddPlayerLiverXP"));
                AX1.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                AX1.SetParam<int32>(TEXT("DeltaXP"), 100);
                AX1.SetBool(TEXT("bInHardMode"), false);
                AX1.Execute();

                FBPFuncCall GetLP1(GM, TEXT("GetPlayerCurrentLP"));
                GetLP1.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                GetLP1.Execute();
                const int32 LPBeforeSpend = GetLP1.GetParam<int32>(TEXT("CurrentLP"));

                // Simulate another player currently seated at the counter with active alcohol = 7
                SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("OtherSeatedPlayer"));
                SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 7);

                // Spend LP through real gameplay path: BustPlayerInGame -> Server_HandleActivateIronWill
                FBPFuncCall BustLP(GM, TEXT("BustPlayerInGame"));
                BustLP.SetParam<UObject*>(TEXT("TargetChar"), Char_LP);
                BustLP.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                BustLP.Execute();

                FBPFuncCall IW(GM, TEXT("Server_HandleActivateIronWill"));
                IW.SetParam<UObject*>(TEXT("RequesterPS"), PS_LP);
                IW.Execute();
                const bool bIWActivated = IW.GetBool(TEXT("bActivated"));

                FBPFuncCall GetLPAfterIW(GM, TEXT("GetPlayerCurrentLP"));
                GetLPAfterIW.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                GetLPAfterIW.Execute();
                const int32 LPAfterIW = GetLPAfterIW.GetParam<int32>(TEXT("CurrentLP"));
                const int32 OtherAlcAfterIW = GetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), -1);
                Check(LPBeforeSpend >= 1 && bIWActivated && LPAfterIW == LPBeforeSpend - 1,
                      FString::Printf(TEXT("IronWill consumes 1 LP via runtime path (before=%d, activated=%d, after=%d)"),
                                      LPBeforeSpend, bIWActivated ? 1 : 0, LPAfterIW));
                Check(OtherAlcAfterIW == 7,
                      FString::Printf(TEXT("IronWill by downed player does not wipe other active player's alcohol (got %d, expected 7)"),
                                      OtherAlcAfterIW));

                // Add +5 XP within the same LP tier -> CurrentLP MUST remain unchanged (no infinite Iron Will regeneration!)
                FBPFuncCall AX2(GM, TEXT("AddPlayerLiverXP"));
                AX2.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                AX2.SetParam<int32>(TEXT("DeltaXP"), 5);
                AX2.SetBool(TEXT("bInHardMode"), false);
                AX2.Execute();

                FBPFuncCall GetLP2(GM, TEXT("GetPlayerCurrentLP"));
                GetLP2.SetParam<FString>(TEXT("PlayerKey"), KeyLP);
                GetLP2.Execute();
                const int32 LPAfterGain = GetLP2.GetParam<int32>(TEXT("CurrentLP"));
                Check(LPAfterGain == LPAfterIW,
                      FString::Printf(TEXT("AddPlayerLiverXP does not regenerate spent LP (afterIW=%d, after +5XP=%d)"),
                                      LPAfterIW, LPAfterGain));
            }
        }

        // Verify InitPlayerHandIfEmpty anti-exploit: once initialized in a round, emptying the hand does NOT refill it on re-seat
        {
            FBPFuncCall LvUp(GM, TEXT("AddPlayerLiverXP"));
            LvUp.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            LvUp.SetParam<int32>(TEXT("DeltaXP"), 200);
            LvUp.SetBool(TEXT("bInHardMode"), false);
            LvUp.Execute();

            FBPFuncCall Init1(GM, TEXT("InitPlayerHandIfEmpty"));
            Init1.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            Init1.Execute();

            FBPFuncCall Get1(GM, TEXT("GetPlayerHandArrays"));
            Get1.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            Get1.Execute();
            const int32 InitialCount = Get1.GetParam<TArray<int32>>(TEXT("Cards")).Num();

            // Simulate legitimately playing out all cards -> hand becomes empty
            FBPFuncCall EmptyH(GM, TEXT("SetPlayerHandArrays"));
            EmptyH.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            EmptyH.SetParam<TArray<int32>>(TEXT("Cards"), {});
            EmptyH.SetParam<TArray<bool>>(TEXT("Sealed"), {});
            EmptyH.SetParam<TArray<int32>>(TEXT("Remain"), {});
            EmptyH.Execute();

            // StandUp + Re-seat triggers InitPlayerHandIfEmpty -> MUST NOT refill hand!
            FBPFuncCall Init2(GM, TEXT("InitPlayerHandIfEmpty"));
            Init2.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            Init2.Execute();

            FBPFuncCall Get2(GM, TEXT("GetPlayerHandArrays"));
            Get2.SetParam<FString>(TEXT("PlayerKey"), TEXT("PlayerHandAntiExploit"));
            Get2.Execute();
            const int32 CountAfterReseat = Get2.GetParam<TArray<int32>>(TEXT("Cards")).Num();
            Check(InitialCount > 0 && CountAfterReseat == 0,
                  FString::Printf(TEXT("InitPlayerHandIfEmpty anti-exploit: initial=%d, after empty+reseat=%d (expected 0)"),
                                  InitialCount, CountAfterReseat));
        }
    }

    // 17. All 9 combat RPCs + 3 Sandbox economy RPCs exist on BP_DGR_PlayerBridge_C,
    //     all Server_Handle* exist on BP_DGR_GameManager_C, and live runtime handler contracts pass.
    {
        UClass* BridgeClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        UClass* SeatCtrlClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        Check(BridgeClass != nullptr, TEXT("Load BP_DGR_PlayerBridge_C"));
        Check(SeatCtrlClass != nullptr, TEXT("Load BP_DGR_SeatController_C"));
        if (BridgeClass) {
            const TCHAR* BridgeRPCs[] = {
                TEXT("Server_StopCoinFlip"), TEXT("Server_PlayBoard"), TEXT("Server_ProceedToSelectGlass"),
                TEXT("Server_UseTrickCard"), TEXT("Server_SelectGlass"), TEXT("Server_RerollBoard"),
                TEXT("Server_StandUp"), TEXT("Server_AcceptSuggestedRule"), TEXT("Server_RerollSuggestedRule"),
                TEXT("Server_ConfirmEntryPaid"), TEXT("Client_GrantCreditsPayout"), TEXT("Client_RequestEntryPayment")
            };
            for (const TCHAR* Rpc : BridgeRPCs) {
                Check(BridgeClass->FindFunctionByName(FName(Rpc)) != nullptr,
                      FString::Printf(TEXT("BP_DGR_PlayerBridge_C declares %s"), Rpc));
            }
        }
        const TCHAR* GMHandlers[] = {
            TEXT("Server_HandleConfirmEntryPaid"), TEXT("Server_HandlePlayBoard"), TEXT("Server_HandleProceedToSelectGlass"),
            TEXT("Server_HandleUseTrickCard"), TEXT("Server_HandleSelectGlass"), TEXT("Server_HandleRerollBoard"),
            TEXT("Server_HandleStandUp"), TEXT("Server_HandleAcceptSuggestedRule"), TEXT("Server_HandleRerollSuggestedRule")
        };
        for (const TCHAR* H : GMHandlers) {
            Check(GMClass->FindFunctionByName(FName(H)) != nullptr,
                  FString::Printf(TEXT("BP_DGR_GameManager_C declares %s"), H));
        }

        if (BridgeClass && SeatCtrlClass) {
            UBlueprint* VerifyCharBP17 = FindObject<UBlueprint>(GetTransientPackage(), TEXT("BP_DGR_VerifyPlayerChar"));
            UClass* ConcretePCClass17 = VerifyCharBP17 ? VerifyCharBP17->GeneratedClass.Get() : nullptr;
            FActorSpawnParameters AlwaysSpawnParams17;
            AlwaysSpawnParams17.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            APlayerState* PS_Unreg = World->SpawnActor<APlayerState>();
            APlayerState* PS_Owner = World->SpawnActor<APlayerState>();
            APlayerState* PS_Other = World->SpawnActor<APlayerState>();
            APlayerCharacter* Char_Owner = ConcretePCClass17
                ? World->SpawnActor<APlayerCharacter>(ConcretePCClass17, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnParams17)
                : nullptr;
            APlayerCharacter* Char_NoPS = ConcretePCClass17
                ? World->SpawnActor<APlayerCharacter>(ConcretePCClass17, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnParams17)
                : nullptr;
            AActor* Bridge_Owner = World->SpawnActor<AActor>(BridgeClass, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnParams17);
            AActor* SeatCtrl = World->SpawnActor<AActor>(SeatCtrlClass, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnParams17);
            Check(PS_Unreg && PS_Owner && PS_Other && Char_Owner && Char_NoPS && Bridge_Owner && SeatCtrl,
                  TEXT("Spawn test 17 runtime fixtures"));
            if (PS_Unreg && PS_Owner && PS_Other && Char_Owner && Char_NoPS && Bridge_Owner && SeatCtrl) {
                PS_Unreg->SetPlayerName(TEXT("UnregPlayer"));
                PS_Owner->SetPlayerName(TEXT("OwnerPlayer"));
                PS_Other->SetPlayerName(TEXT("OtherPlayer"));
                Char_Owner->SetPlayerState(PS_Owner);
                SetObjProp<UObject*>(Bridge_Owner, TEXT("OwnerPlayerState"), PS_Owner);
                SetObjProp<UObject*>(GM, TEXT("SeatController"), SeatCtrl);

                // Register fixture bridge in GM->PlayerBridges (PollPlayerArray only runs in live GameState)
                if (FMapProperty* BrMapProp = CastField<FMapProperty>(GMClass->FindPropertyByName(FName(TEXT("PlayerBridges"))))) {
                    FScriptMapHelper Helper(BrMapProp, BrMapProp->ContainerPtrToValuePtr<void>(GM));
                    Helper.AddPair(&PS_Owner, &Bridge_Owner);
                }

                // 17a. Unregistered PlayerKey guard (no orphan writes, no round start)
                SetObjBool(GM, TEXT("bRoundActive"), false);
                {
                    FBPFuncCall ConfU(GM, TEXT("Server_HandleConfirmEntryPaid"));
                    ConfU.SetParam<UObject*>(TEXT("RequesterPS"), PS_Unreg);
                    ConfU.Execute();
                    FBPFuncCall StartU(GM, TEXT("Server_HandleStartOrContinueRequest"));
                    StartU.SetParam<UObject*>(TEXT("RequesterPS"), PS_Unreg);
                    StartU.SetBool(TEXT("bRequestedHardMode"), false);
                    StartU.Execute();
                    bool bHasOrphanPaidKey17a = false;
                    if (FMapProperty* PaidProp17a = CastField<FMapProperty>(GMClass->FindPropertyByName(FName(TEXT("PlayerHasPaidEntryByKey"))))) {
                        FScriptMapHelper Helper17a(PaidProp17a, PaidProp17a->ContainerPtrToValuePtr<void>(GM));
                        FString UnregName17a = PS_Unreg->GetPlayerName();
                        bHasOrphanPaidKey17a = (Helper17a.FindValueFromHash(&UnregName17a) != nullptr);
                    }
                    Check(!bHasOrphanPaidKey17a && !GetObjBool(GM, TEXT("bRoundActive")),
                          TEXT("Unregistered RequesterPS blocked in ConfirmEntryPaid and StartOrContinue"));
                }

                // 17b. Registered idempotent entry payment
                const FString OwnerKey = TEXT("OwnerPlayer_OWN1");
                {
                    FBPFuncCall RegO(GM, TEXT("RegisterPlayerClientId"));
                    RegO.SetParam<UObject*>(TEXT("InPlayerState"), PS_Owner);
                    RegO.SetParam<FString>(TEXT("InClientGuid"), TEXT("OWN1"));
                    RegO.Execute();

                    for (int32 i = 0; i < 2; ++i) {
                        FBPFuncCall ConfO(Bridge_Owner, TEXT("Server_ConfirmEntryPaid"));
                        ConfO.Execute();
                    }
                    FBPFuncCall CoinsO(GM, TEXT("GetPlayerCoins"));
                    CoinsO.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                    CoinsO.Execute();
                    Check(CoinsO.GetParam<int32>(TEXT("Coins")) == 100 &&
                          GetObjProp<int32>(Bridge_Owner, TEXT("HellCoins")) == 100 &&
                          GetObjBool(Bridge_Owner, TEXT("bHasPaidEntry")),
                          FString::Printf(TEXT("Idempotent Bridge->GM Server_ConfirmEntryPaid (coins=%d, brCoins=%d, paid=%d)"),
                                          CoinsO.GetParam<int32>(TEXT("Coins")),
                                          GetObjProp<int32>(Bridge_Owner, TEXT("HellCoins")),
                                          GetObjBool(Bridge_Owner, TEXT("bHasPaidEntry")) ? 1 : 0));

                    // Verify Client_CancelEntryPayment clears pending flag and pending cost
                    SetObjBool(Bridge_Owner, TEXT("bEntryPaymentPending"), true);
                    SetObjProp<int32>(Bridge_Owner, TEXT("LastPendingEntryCost"), 500);
                    FBPFuncCall CancelO(Bridge_Owner, TEXT("Client_CancelEntryPayment"));
                    CancelO.SetParam<FString>(TEXT("Reason"), TEXT("test"));
                    CancelO.Execute();
                    Check(!GetObjBool(Bridge_Owner, TEXT("bEntryPaymentPending")) &&
                          GetObjProp<int32>(Bridge_Owner, TEXT("LastPendingEntryCost")) == 0,
                          TEXT("Client_CancelEntryPayment resets bEntryPaymentPending and LastPendingEntryCost"));
                }

                // 17c. CashOut payout caching (L2 Hard: 100 * 8.0 * 1.25 = 1000) & balance zeroing
                {
                    FBPFuncCall MarkO(GM, TEXT("MarkPlayerParticipatedInRound"));
                    MarkO.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                    MarkO.Execute();
                    FBPFuncCall AwO(GM, TEXT("AwardVictoryToParticipants"));
                    AwO.SetParam<int32>(TEXT("RewardCoins"), 0);
                    AwO.SetParam<int32>(TEXT("WonLevel"), 2);
                    AwO.Execute();
                    SetObjProp<int32>(GM, TEXT("LastWonLevel"), 2);
                    SetObjBool(GM, TEXT("bInIntermission"), true);
                    SetObjBool(GM, TEXT("bHardMode"), true);

                    FBPFuncCall CashO(GM, TEXT("Server_HandleCashOutRequest"));
                    CashO.SetParam<UObject*>(TEXT("RequesterPS"), PS_Owner);
                    CashO.Execute();

                    FBPFuncCall CoinsAfter(GM, TEXT("GetPlayerCoins"));
                    CoinsAfter.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                    CoinsAfter.Execute();
                    const int32 CachedPay = GetObjProp<int32>(Bridge_Owner, TEXT("LastCashOutPayout"));
                    Check(CachedPay == 1000 && CoinsAfter.GetParam<int32>(TEXT("Coins")) == 0 &&
                          GetObjProp<int32>(Bridge_Owner, TEXT("HellCoins")) == 0 &&
                          !GetObjBool(Bridge_Owner, TEXT("bHasPaidEntry")) &&
                          !GetObjBool(Bridge_Owner, TEXT("bParticipatedInWonRound")),
                          FString::Printf(TEXT("Server_HandleCashOutRequest cached payout=1000 & zeroed state (pay=%d coins=%d brCoins=%d paid=%d won=%d)"),
                                          CachedPay, CoinsAfter.GetParam<int32>(TEXT("Coins")),
                                          GetObjProp<int32>(Bridge_Owner, TEXT("HellCoins")),
                                          GetObjBool(Bridge_Owner, TEXT("bHasPaidEntry")) ? 1 : 0,
                                          GetObjBool(Bridge_Owner, TEXT("bParticipatedInWonRound")) ? 1 : 0));
                }

                // 17c-2. InitAllPaidPlayersHands initializes fresh hands for ALL paid players at round start
                {
                    SetObjBool(GM, TEXT("bHardMode"), false);
                    const FString OtherKey = TEXT("OtherPlayer_OTH1");
                    FBPFuncCall RegOth(GM, TEXT("RegisterPlayerClientId"));
                    RegOth.SetParam<UObject*>(TEXT("InPlayerState"), PS_Other);
                    RegOth.SetParam<FString>(TEXT("InClientGuid"), TEXT("OTH1"));
                    RegOth.Execute();
                    if (FMapProperty* PaidProp = CastField<FMapProperty>(GMClass->FindPropertyByName(FName(TEXT("PlayerHasPaidEntryByKey"))))) {
                        FScriptMapHelper Helper(PaidProp, PaidProp->ContainerPtrToValuePtr<void>(GM));
                        FString KO = OwnerKey; bool bT = true;
                        FString KT = OtherKey;
                        Helper.AddPair(&KO, &bT);
                        Helper.AddPair(&KT, &bT);
                    }
                    for (const FString& K : { OwnerKey, OtherKey }) {
                        FBPFuncCall AX(GM, TEXT("AddPlayerLiverXP"));
                        AX.SetParam<FString>(TEXT("PlayerKey"), K);
                        AX.SetParam<int32>(TEXT("DeltaXP"), 200);
                        AX.SetBool(TEXT("bInHardMode"), false);
                        AX.Execute();
                    }
                    FBPFuncCall ClrP(GM, TEXT("ClearAllRoundParticipationFlags"));
                    ClrP.Execute();
                    FBPFuncCall InitAll(GM, TEXT("InitAllPaidPlayersHands"));
                    InitAll.Execute();
                    FBPFuncCall GO(GM, TEXT("GetPlayerHandArrays"));
                    GO.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                    GO.Execute();
                    FBPFuncCall GT(GM, TEXT("GetPlayerHandArrays"));
                    GT.SetParam<FString>(TEXT("PlayerKey"), OtherKey);
                    GT.Execute();
                    Check(GO.GetParam<TArray<int32>>(TEXT("Cards")).Num() > 0 &&
                          GT.GetParam<TArray<int32>>(TEXT("Cards")).Num() > 0,
                          FString::Printf(TEXT("InitAllPaidPlayersHands dealt hands to all paid players (owner=%d other=%d)"),
                                          GO.GetParam<TArray<int32>>(TEXT("Cards")).Num(),
                                          GT.GetParam<TArray<int32>>(TEXT("Cards")).Num()));
                }

                // 17d. End-to-end Bridge->GM->BattleCore routing for all 8 combat RPCs + owner validation
                {
                    SetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter"), Char_NoPS);
                    SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("SENTINEL"));
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 1);
                    FBPFuncCall PBNull(GM, TEXT("Server_HandlePlayBoard"));
                    PBNull.SetParam<UObject*>(TEXT("RequesterPS"), nullptr);
                    PBNull.Execute();
                    Check(GetObjProp<FString>(Core, TEXT("ActivePlayerKey")) == TEXT("SENTINEL"),
                          TEXT("WireOwnerValidation rejects nullptr RequesterPS against nullptr PlayerState"));

                    SetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter"), Char_Owner);
                    FBPFuncCall PBOther(GM, TEXT("Server_HandlePlayBoard"));
                    PBOther.SetParam<UObject*>(TEXT("RequesterPS"), PS_Other);
                    PBOther.Execute();
                    Check(GetObjProp<FString>(Core, TEXT("ActivePlayerKey")) == TEXT("SENTINEL"),
                          TEXT("WireOwnerValidation rejects non-owner RequesterPS"));

                    // Seed clean BattleCore round for OwnerKey and invoke all 8 RPCs strictly through Bridge_Owner
                    SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), OwnerKey);
                    SetObjBool(GM, TEXT("bHardMode"), false);
                    {
                        FBPFuncCall SetC(GM, TEXT("SetPlayerCoins"));
                        SetC.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                        SetC.SetParam<int32>(TEXT("NewCoins"), 200);
                        SetC.Execute();
                        FBPFuncCall SR(Core, TEXT("StartBattleRound"));
                        SR.SetParam<int32>(TEXT("Level"), 1);
                        SR.SetParam<int32>(TEXT("Round"), 1);
                        SR.SetBool(TEXT("bInHardMode"), false);
                        SR.SetParam<int32>(TEXT("InPlayerAlcMax"), 15);
                        SR.SetParam<int32>(TEXT("InPlayerTrickCount"), 1);
                        SR.SetParam<int32>(TEXT("InPlayerHandLimit"), 4);
                        SR.SetParam<int32>(TEXT("InPlayerCoins"), 200);
                        SR.SetParam<int32>(TEXT("InPlayerTotalXP"), 200);
                        SR.Execute();
                    }

                    // 1) Server_RerollBoard
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 1);
                    SetObjProp<int32>(Core, TEXT("CurrentTurnRerolls"), 0);
                    FBPFuncCall RR(Bridge_Owner, TEXT("Server_RerollBoard"));
                    RR.Execute();
                    Check(GetObjProp<int32>(Core, TEXT("CurrentTurnRerolls")) == 1,
                          FString::Printf(TEXT("Bridge->GM Server_RerollBoard incremented rerolls (got %d)"),
                                          GetObjProp<int32>(Core, TEXT("CurrentTurnRerolls"))));

                    // 2) Server_PlayBoard
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 1);
                    SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("BEFORE_PB"));
                    FBPFuncCall PB(Bridge_Owner, TEXT("Server_PlayBoard"));
                    PB.Execute();
                    Check(GetObjProp<FString>(Core, TEXT("ActivePlayerKey")) == OwnerKey &&
                          GetObjProp<int32>(Core, TEXT("BattlePhase")) != 1,
                          FString::Printf(TEXT("Bridge->GM Server_PlayBoard routed (key=%s phase=%d)"),
                                          *GetObjProp<FString>(Core, TEXT("ActivePlayerKey")),
                                          GetObjProp<int32>(Core, TEXT("BattlePhase"))));

                    // 3) Server_UseTrickCard
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
                    {
                        FBPFuncCall SetH(GM, TEXT("SetPlayerHandArrays"));
                        SetH.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                        SetH.SetParam<TArray<int32>>(TEXT("Cards"), { 1 });
                        SetH.SetParam<TArray<bool>>(TEXT("Sealed"), { false });
                        SetH.SetParam<TArray<int32>>(TEXT("Remain"), { 0 });
                        SetH.Execute();
                    }
                    FBPFuncCall UT(Bridge_Owner, TEXT("Server_UseTrickCard"));
                    UT.SetParam<int32>(TEXT("HandIndex"), 0);
                    UT.SetParam<int32>(TEXT("TargetGlassIdx"), 0);
                    UT.Execute();
                    Check(GetObjProp<FString>(Core, TEXT("ActivePlayerKey")) == OwnerKey,
                          TEXT("Bridge->GM Server_UseTrickCard routed through owner validation"));

                    // 4) Server_ProceedToSelectGlass
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
                    FBPFuncCall PSG(Bridge_Owner, TEXT("Server_ProceedToSelectGlass"));
                    PSG.Execute();
                    Check(GetObjProp<int32>(Core, TEXT("BattlePhase")) != 3,
                          FString::Printf(TEXT("Bridge->GM Server_ProceedToSelectGlass transitioned phase (got %d)"),
                                          GetObjProp<int32>(Core, TEXT("BattlePhase"))));

                    // 5) Server_SelectGlass holds BattlePhase==7 (Cheer) with Cheer AV & shot glass visible until RunPostCheerPhases runs
                    SetObjBool(Core, TEXT("bBreakthroughActive"), false);
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
                    SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), -1);
                    FBPFuncCall SG(Bridge_Owner, TEXT("Server_SelectGlass"));
                    SG.SetParam<int32>(TEXT("GlassIdx0"), 0);
                    SG.SetParam<int32>(TEXT("GlassIdx1"), -1);
                    SG.Execute();
                    Check(GetObjProp<int32>(Core, TEXT("BattlePhase")) == 7,
                          FString::Printf(TEXT("Bridge->GM Server_SelectGlass holds Cheer phase 7 (got %d)"),
                                          GetObjProp<int32>(Core, TEXT("BattlePhase"))));
                    Check(GetObjProp<FName>(GM, TEXT("LastAVEventName")) == FName(TEXT("Cheer")) &&
                          GetObjProp<FString>(GM, TEXT("LastPlayedCombatSoundPath")).Contains(TEXT("SW_DGR_CheersReaction")) &&
                          GetObjBool(SeatCtrl, TEXT("bShotGlassHeld")),
                          FString::Printf(TEXT("Cheer AV preserved before next turn (ev=%s snd=%s shot=%d)"),
                                          *GetObjProp<FName>(GM, TEXT("LastAVEventName")).ToString(),
                                          *GetObjProp<FString>(GM, TEXT("LastPlayedCombatSoundPath")),
                                          GetObjBool(SeatCtrl, TEXT("bShotGlassHeld")) ? 1 : 0));
                    FBPFuncCall PostCheerAdv(Core, TEXT("RunPostCheerPhases"));
                    PostCheerAdv.Execute();
                    const int32 PostPh = GetObjProp<int32>(Core, TEXT("BattlePhase"));
                    Check(PostPh == 1 || PostPh == 10,
                          FString::Printf(TEXT("RunPostCheerPhases advances from Cheer to phase 1/10 (got %d)"), PostPh));

                    // 6) Server_RerollSuggestedRule
                    {
                        FBPFuncCall SetC(GM, TEXT("SetPlayerCoins"));
                        SetC.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                        SetC.SetParam<int32>(TEXT("NewCoins"), 200);
                        SetC.Execute();
                    }
                    SetObjProp<int32>(Core, TEXT("SuggestedBaseChangeCost"), 50);
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 10);
                    FBPFuncCall RRule(Bridge_Owner, TEXT("Server_RerollSuggestedRule"));
                    RRule.Execute();
                    {
                        FBPFuncCall GetCR(GM, TEXT("GetPlayerCoins"));
                        GetCR.SetParam<FString>(TEXT("PlayerKey"), OwnerKey);
                        GetCR.Execute();
                        Check(GetCR.GetParam<int32>(TEXT("Coins")) < 200,
                              FString::Printf(TEXT("Bridge->GM Server_RerollSuggestedRule deducted coins (got %d)"),
                                              GetCR.GetParam<int32>(TEXT("Coins"))));
                    }

                    // 7) Server_AcceptSuggestedRule (synchronous check with CheerHoldSeconds=0; real >0 defers 1.85s for cut-in)
                    const float SavedCheerHoldAcc = GetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 4.85f);
                    SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 0.0f);
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 10);
                    FBPFuncCall ARule(Bridge_Owner, TEXT("Server_AcceptSuggestedRule"));
                    ARule.Execute();
                    Check(GetObjProp<int32>(Core, TEXT("BattlePhase")) != 10,
                          FString::Printf(TEXT("Bridge->GM Server_AcceptSuggestedRule transitioned phase (got %d)"),
                                          GetObjProp<int32>(Core, TEXT("BattlePhase"))));
                    SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), SavedCheerHoldAcc);

                    // 8) Server_StandUp safe window (Phase 1, or Phase 3 with no forcing cards)
                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 4);
                    FBPFuncCall StandUnsafe(Bridge_Owner, TEXT("Server_StandUp"));
                    StandUnsafe.Execute();
                    Check(GetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter")) == Char_Owner,
                          TEXT("Bridge->GM Server_StandUp blocked outside safe window (BattlePhase=4)"));

                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
                    SetObjBool(Core, TEXT("bTwoHandsActive"), false);
                    FBPFuncCall StandPhase3(Bridge_Owner, TEXT("Server_StandUp"));
                    StandPhase3.Execute();
                    Check(GetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter")) == Char_Owner,
                          TEXT("Bridge->GM Server_StandUp blocked after pressing Play (BattlePhase=3, Item 8)"));

                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
                    SetObjBool(Core, TEXT("bTwoHandsActive"), true);
                    FBPFuncCall StandForced(Bridge_Owner, TEXT("Server_StandUp"));
                    StandForced.Execute();
                    Check(GetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter")) == Char_Owner,
                          TEXT("Bridge->GM Server_StandUp blocked during forcing card (BattlePhase=3, bTwoHandsActive=true)"));
                    SetObjBool(Core, TEXT("bTwoHandsActive"), false);

                    SetObjProp<int32>(Core, TEXT("BattlePhase"), 1);
                    FBPFuncCall StandSafe(Bridge_Owner, TEXT("Server_StandUp"));
                    StandSafe.Execute();
                    Check(GetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter")) == nullptr,
                          TEXT("Bridge->GM Server_StandUp unseats owner inside safe window (BattlePhase=1)"));

                    // Unregistered seated player must be rejected by both HandleCounterUsableUsed and WireOwnerValidation
                    Char_NoPS->SetPlayerState(PS_Unreg);
                    SetObjBool(GM, TEXT("bRoundActive"), true);
                    FBPFuncCall UseUnreg(GM, TEXT("HandleCounterUsableUsed"));
                    UseUnreg.SetParam<UObject*>(TEXT("User"), Char_NoPS);
                    UseUnreg.Execute();
                    bool bHasOrphanPaidKey = false;
                    if (FMapProperty* PaidProp = CastField<FMapProperty>(GMClass->FindPropertyByName(FName(TEXT("PlayerHasPaidEntryByKey"))))) {
                        FScriptMapHelper Helper(PaidProp, PaidProp->ContainerPtrToValuePtr<void>(GM));
                        FString UnregName = PS_Unreg->GetPlayerName();
                        bHasOrphanPaidKey = (Helper.FindValueFromHash(&UnregName) != nullptr);
                    }
                    Check(GetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter")) != Char_NoPS && !bHasOrphanPaidKey,
                          TEXT("HandleCounterUsableUsed blocks unregistered player without orphan SSOT entry"));

                    SetObjProp<UObject*>(SeatCtrl, TEXT("SeatedCharacter"), Char_NoPS);
                    SetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("SENTINEL"));
                    FBPFuncCall PBUnreg(GM, TEXT("Server_HandlePlayBoard"));
                    PBUnreg.SetParam<UObject*>(TEXT("RequesterPS"), PS_Unreg);
                    PBUnreg.Execute();
                    Check(GetObjProp<FString>(Core, TEXT("ActivePlayerKey")) == TEXT("SENTINEL"),
                          TEXT("WireOwnerValidation rejects unregistered RequesterPS"));
                }
            }
        }
    }

    // =========================================================================
    // 10. v0.22.0 Localization, VFX overlay, Tray glasses, Combat AV & PlayerHUD
    // =========================================================================
    UE_LOG(LogDGRVerifyCombat, Display, TEXT("--- 10. v0.22.0 Localization, Combat AV & W_DGR_PlayerHUD ---"));
    {
        // 10a. BPFL_DGR_Localization (all 8 Stage 1-2 loc tables + 3 ref tables)
        UClass* LocClass = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
        Check(LocClass != nullptr, TEXT("Loaded BPFL_DGR_Localization_C"));
        if (LocClass) {
            UObject* LocCDO = LocClass->GetDefaultObject();
            auto TestLocale = [&](const TCHAR* In, const TCHAR* Exp) {
                FBPFuncCall C(LocCDO, TEXT("ResolveDGRLocale"));
                C.SetParam<FString>(TEXT("InCulture"), In);
                C.Execute();
                const FString Got = C.GetParam<FString>(TEXT("LocaleColumn"));
                Check(Got == Exp, FString::Printf(TEXT("ResolveDGRLocale(%s) == %s (got %s)"), In, Exp, *Got));
            };
            TestLocale(TEXT("ru"), TEXT("ru"));
            TestLocale(TEXT("en-drg"), TEXT("en"));
            TestLocale(TEXT("zh-CN"), TEXT("zh_hans"));
            TestLocale(TEXT("xx-XX"), TEXT("en"));

            {
                struct FExpectedBeer { int32 DrinkID; const TCHAR* Name; const TCHAR* IconStem; };
                const FExpectedBeer ExpectedBeers[12] = {
                    { 10,  TEXT("Oily Oaf Brew"),        TEXT("Icons_OilyOafBrew_Label") },
                    { 20,  TEXT("Glyphid Slammer"),      TEXT("Icons_GlyphidSlammer_Label") },
                    { 30,  TEXT("Leaf Lover's Special"), TEXT("Icons_LeafLoverSpecial_Label") },
                    { 40,  TEXT("Blackout Stout"),       TEXT("Icons_Blackout_Stout_Label") },
                    { 50,  TEXT("Wormhole Special"),     TEXT("Icons_WormholeSpecial_Label") },
                    { 60,  TEXT("Blackreach Blonde"),    TEXT("Icons_BlackreachBlonde_Label") },
                    { 70,  TEXT("Mactera Brew"),         TEXT("Icons_MacteraBrew_Label") },
                    { 80,  TEXT("Flintlocke's Delight"), TEXT("Icons_FlintlockeDelight_Label") },
                    { 90,  TEXT("Burning Love"),         TEXT("Icons_BurningLove_Label") },
                    { 100, TEXT("Randoweisser"),         TEXT("Icons_RandoWeisser_Label") },
                    { 110, TEXT("Malt Rockbearer"),      TEXT("Icons_Malt_Rockbearer_Label") },
                    { 120, TEXT("Blacklock Lager"),      TEXT("Icons_BlacklockLager_Label") },
                };
                for (const FExpectedBeer& B : ExpectedBeers) {
                    FBPFuncCall Dr(LocCDO, TEXT("GetDrinkDisplayInfo"));
                    Dr.SetParam<int32>(TEXT("DrinkID"), B.DrinkID);
                    Dr.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                    Dr.Execute();
                    const FString GotNm = Dr.GetParam<FString>(TEXT("Name"));
                    const FString GotIc = Dr.GetParam<FString>(TEXT("IconPath"));
                    const FString ExpIc = FString::Printf(TEXT("/Game/GameElements/Bar/Assets/%s.%s"), B.IconStem, B.IconStem);
                    const bool bNoDgrName = !GotNm.Contains(TEXT("Hellmouth")) && !GotNm.Contains(TEXT("Hellquila")) &&
                                            !GotNm.Contains(TEXT("\u0425\u0435\u043b\u043b\u043c\u043e\u0442")) &&
                                            !GotNm.Contains(TEXT("\u0425\u0435\u043b\u043b\u0442\u0435\u043a\u0438\u043b\u0430"));
                    Check(GotNm == B.Name && bNoDgrName && GotIc == ExpIc,
                          FString::Printf(TEXT("GetDrinkDisplayInfo(%d): name='%s' (exp '%s') icon='%s'"),
                                          B.DrinkID, *GotNm, B.Name, *GotIc));
                }
            }
            {
                FBPFuncCall Sk3(LocCDO, TEXT("GetSkillCardDisplayInfo"));
                Sk3.SetParam<int32>(TEXT("SkillID"), 3);
                Sk3.SetParam<int32>(TEXT("Rank"), 2);
                Sk3.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Sk3.Execute();
                Check(!Sk3.GetParam<FString>(TEXT("Name")).IsEmpty() && !Sk3.GetParam<FString>(TEXT("Desc")).IsEmpty() && !Sk3.GetParam<FString>(TEXT("IconPath")).IsEmpty(),
                      FString::Printf(TEXT("GetSkillCardDisplayInfo(3,2,ru): name='%s' descLen=%d"),
                                      *Sk3.GetParam<FString>(TEXT("Name")), Sk3.GetParam<FString>(TEXT("Desc")).Len()));

                FBPFuncCall Sk101(LocCDO, TEXT("GetSkillCardDisplayInfo"));
                Sk101.SetParam<int32>(TEXT("SkillID"), 101);
                Sk101.SetParam<int32>(TEXT("Rank"), 1);
                Sk101.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Sk101.Execute();
                Check(!Sk101.GetParam<FString>(TEXT("Name")).IsEmpty() && !Sk101.GetParam<FString>(TEXT("Desc")).IsEmpty(),
                      FString::Printf(TEXT("GetSkillCardDisplayInfo(101,1,ru) passive: name='%s' descLen=%d"),
                                      *Sk101.GetParam<FString>(TEXT("Name")), Sk101.GetParam<FString>(TEXT("Desc")).Len()));
            }
            {
                FBPFuncCall FT1(LocCDO, TEXT("GetFamTrickDisplayInfo"));
                FT1.SetParam<int32>(TEXT("TrickID"), 1);
                FT1.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                FT1.Execute();
                const FString Cat = FT1.GetParam<FString>(TEXT("CutInCategory"));
                Check(!FT1.GetParam<FString>(TEXT("Name")).IsEmpty() && Cat.Contains(TEXT("Rule")),
                      FString::Printf(TEXT("GetFamTrickDisplayInfo(1,ru): name='%s' cat='%s'"), *FT1.GetParam<FString>(TEXT("Name")), *Cat));

                // ID <= 0 guard regression: empty output, zero missing-row logs
                FBPFuncCall FT0(LocCDO, TEXT("GetFamTrickDisplayInfo"));
                FT0.SetParam<int32>(TEXT("TrickID"), 0);
                FT0.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                FT0.Execute();
                FBPFuncCall Dr0(LocCDO, TEXT("GetDrinkDisplayInfo"));
                Dr0.SetParam<int32>(TEXT("DrinkID"), 0);
                Dr0.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Dr0.Execute();
                FBPFuncCall Sk0(LocCDO, TEXT("GetSkillCardDisplayInfo"));
                Sk0.SetParam<int32>(TEXT("SkillID"), 0);
                Sk0.SetParam<int32>(TEXT("Rank"), 1);
                Sk0.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Sk0.Execute();
                Check(FT0.GetParam<FString>(TEXT("Name")).IsEmpty() &&
                      Dr0.GetParam<FString>(TEXT("Name")).IsEmpty() &&
                      Sk0.GetParam<FString>(TEXT("Name")).IsEmpty(),
                      TEXT("Loc ID<=0 guards return empty strings without DT lookup"));
            }
            auto TestTable = [&](const TCHAR* Tbl, const TCHAR* Row, const TCHAR* Cult) {
                FBPFuncCall C(LocCDO, TEXT("GetLocalizedRowFromTable"));
                C.SetParam<FName>(TEXT("TableCode"), FName(Tbl));
                C.SetParam<FName>(TEXT("RowName"), FName(Row));
                C.SetParam<FString>(TEXT("CultureOverride"), Cult);
                C.Execute();
                Check(C.GetBool(TEXT("bFound")) && !C.GetParam<FString>(TEXT("LocalizedText")).IsEmpty(),
                      FString::Printf(TEXT("Loc[%s][%s](%s) found"), Tbl, Row, Cult));
            };
            TestTable(TEXT("UI"), TEXT("SYS_05BTN_ING_001"), TEXT("ru"));
            TestTable(TEXT("System"), TEXT("SYS_STARTUP_000"), TEXT("en"));
            TestTable(TEXT("Help"), TEXT("HELP_000_TITLE"), TEXT("ru"));
            {
                FBPFuncCall Bat(LocCDO, TEXT("GetBattleOrBarText"));
                Bat.SetParam<FName>(TEXT("RowName"), FName(TEXT("BATTLE_TRICK_COOLDOWN_020")));
                Bat.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Bat.Execute();
                FBPFuncCall Bar(LocCDO, TEXT("GetBattleOrBarText"));
                Bar.SetParam<FName>(TEXT("RowName"), FName(TEXT("BAR_F_NEXTBATTLE_PHASE000_040")));
                Bar.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                Bar.Execute();
                Check(!Bat.GetParam<FString>(TEXT("LocalizedText")).IsEmpty() && !Bar.GetParam<FString>(TEXT("LocalizedText")).IsEmpty(),
                      TEXT("GetBattleOrBarText resolves both Battle and Bar_Femme rows"));
            }
        }

        // 10b. FemmeBillboard PlayVfxFlipbook
        UClass* FemmeCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        UClass* CounterCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
        UClass* TapsCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BeerTaps.BP_DGR_BeerTaps_C"));
        UClass* JBCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"));
        UClass* SeatCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        UClass* GMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        UClass* CoreCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        UClass* BrCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        UClass* DeckCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
        Check(FemmeCls && CounterCls && TapsCls && JBCls && SeatCls && GMCls && CoreCls && BrCls && DeckCls,
              TEXT("Loaded all Stage 2 AV classes"));

        if (FemmeCls && CounterCls && TapsCls && JBCls && SeatCls && GMCls && CoreCls && BrCls && DeckCls) {
            AActor* AVFemme = World->SpawnActor<AActor>(FemmeCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* Counter = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* Taps = World->SpawnActor<AActor>(TapsCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* JB = World->SpawnActor<AActor>(JBCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* Seat = World->SpawnActor<AActor>(SeatCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* AVGM = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* AVCore = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* AVDeck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            AActor* Br = World->SpawnActor<AActor>(BrCls, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
            if (PS) PS->SetPlayerName(TEXT("AVPlayer"));

            // PlayVfxFlipbook test
            if (AVFemme) {
                FBPFuncCall P1(AVFemme, TEXT("PlayVfxFlipbook"));
                P1.SetParam<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_FAM_TRICK_TYPE_RULE")));
                P1.Execute();
                Check(GetObjBool(AVFemme, TEXT("bVfxPlaying")) && GetObjProp<int32>(AVFemme, TEXT("VfxTotalFrames")) > 0 &&
                      GetObjProp<FName>(AVFemme, TEXT("LastVfxFlipbookRow")) == FName(TEXT("PF_FAM_TRICK_TYPE_RULE")),
                      TEXT("FemmeBillboard PlayVfxFlipbook(PF_FAM_TRICK_TYPE_RULE) active"));

                FBPFuncCall P2(AVFemme, TEXT("PlayVfxFlipbook"));
                P2.SetParam<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_TRICKEFFECT_FIRE_A")));
                P2.Execute();
                Check(GetObjBool(AVFemme, TEXT("bVfxPlaying")) &&
                      GetObjProp<FName>(AVFemme, TEXT("LastVfxFlipbookRow")) == FName(TEXT("PF_TRICKEFFECT_FIRE_A")),
                      TEXT("FemmeBillboard PlayVfxFlipbook(PF_TRICKEFFECT_FIRE_A) active"));
            }

            // SyncTrayGlasses test
            if (Counter) {
                SetObjBool(Counter, TEXT("bIsSideB"), true);
                FBPFuncCall SG(Counter, TEXT("SyncTrayGlasses"));
                SG.SetBool(TEXT("bBroken0"), false);
                SG.SetBool(TEXT("bBroken1"), true);
                SG.SetBool(TEXT("bBroken2"), false);
                SG.Execute();
                USceneComponent* G0 = Cast<USceneComponent>(GetObjProp<UObject*>(Counter, TEXT("ShotGlass0")));
                USceneComponent* G1 = Cast<USceneComponent>(GetObjProp<UObject*>(Counter, TEXT("ShotGlass1")));
                USceneComponent* G2 = Cast<USceneComponent>(GetObjProp<UObject*>(Counter, TEXT("ShotGlass2")));
                Check(G0 && G1 && G2 && G0->GetVisibleFlag() && !G1->GetVisibleFlag() && G2->GetVisibleFlag(),
                      TEXT("BarCounter SyncTrayGlasses(false,true,false) matches visibility"));
            }

            // Full AV chain: AVGM <-> AVCore <-> AVFemme/Counter/Taps/JB/Seat/Br
            if (AVGM && AVCore && AVDeck && Counter && Taps && AVFemme && JB && Seat && Br && PS) {
                SetObjProp<UObject*>(Counter, TEXT("BeerTaps"), Taps);
                SetObjProp<UObject*>(AVGM, TEXT("FemmeBillboard"), AVFemme);
                SetObjProp<UObject*>(AVGM, TEXT("BarCounter"), Counter);
                SetObjProp<UObject*>(AVGM, TEXT("JukeboxController"), JB);
                SetObjProp<UObject*>(AVGM, TEXT("SeatController"), Seat);
                SetObjProp<UObject*>(AVGM, TEXT("BattleCore"), AVCore);
                SetObjProp<UObject*>(AVGM, TEXT("DeckAndRules"), AVDeck);
                SetObjProp<UObject*>(AVCore, TEXT("OwnerGameManager"), AVGM);
                SetObjProp<UObject*>(AVCore, TEXT("DeckAndRules"), AVDeck);
                SetObjBool(AVGM, TEXT("bRoundActive"), true);
                SetObjBool(AVGM, TEXT("bInDGRGame"), true);
                SetObjBool(AVFemme, TEXT("bCombatMode"), true);
                SetObjProp<UObject*>(Seat, TEXT("SeatedPlayerState"), PS);
                SetObjProp<UObject*>(Br, TEXT("OwnerPlayerState"), PS);

                const FString AVKey = TEXT("AVPlayer_TEST");
                {
                    FBPFuncCall Reg(AVGM, TEXT("RegisterPlayerClientId"));
                    Check(Reg.SetParam<UObject*>(TEXT("InPlayerState"), PS) &&
                          Reg.SetParam<FString>(TEXT("InClientGuid"), TEXT("TEST")),
                          TEXT("Bind RegisterPlayerClientId(InPlayerState, InClientGuid)"));
                    Reg.Execute();
                    if (FMapProperty* BProp = CastField<FMapProperty>(GMCls->FindPropertyByName(FName(TEXT("PlayerBridges"))))) {
                        FScriptMapHelper H(BProp, BProp->ContainerPtrToValuePtr<void>(AVGM));
                        H.AddPair(&PS, &Br);
                    }
                    FBPFuncCall SetH(AVGM, TEXT("SetPlayerHandArrays"));
                    SetH.SetParam<FString>(TEXT("PlayerKey"), AVKey);
                    SetH.SetParam<TArray<int32>>(TEXT("Cards"), { 1, 2 });
                    SetH.SetParam<TArray<bool>>(TEXT("Sealed"), { false, false });
                    SetH.SetParam<TArray<int32>>(TEXT("Remain"), { 0, 0 });
                    SetH.Execute();
                }
                SetObjProp<FString>(AVCore, TEXT("ActivePlayerKey"), AVKey);
                SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 1);

                // PlayDrinkToBoard AV -> BeerTaps::ShotPourCount > 0, AVEventCount > 0
                {
                    FBPFuncCall E(AVCore, TEXT("EnterPlayDrinkToBoard"));
                    E.Execute();
                    Check(GetObjProp<int32>(Taps, TEXT("ShotPourCount")) > 0 && GetObjProp<int32>(AVGM, TEXT("AVEventCount")) > 0,
                          FString::Printf(TEXT("AV PlayDrinkToBoard: pour=%d avCnt=%d"),
                                          GetObjProp<int32>(Taps, TEXT("ShotPourCount")), GetObjProp<int32>(AVGM, TEXT("AVEventCount"))));
                }
                // SyncActivePlayerHUDState in Phase 1 -> RepIsSeatedAtCounter, RepHandCards, RepCanStandUp == true, RepRerollCost (10 -> 20)
                {
                    SetObjProp<int32>(AVCore, TEXT("CurrentLevel"), 1);
                    SetObjProp<int32>(AVCore, TEXT("CurrentTurnRerolls"), 0);
                    SetObjProp<int32>(AVCore, TEXT("PlayerFreeChangeCount"), 0);
                    FBPFuncCall S(AVGM, TEXT("SyncActivePlayerHUDState"));
                    S.Execute();
                    FArrayProperty* HCProp = CastField<FArrayProperty>(BrCls->FindPropertyByName(FName(TEXT("RepHandCards"))));
                    FArrayProperty* CUProp = CastField<FArrayProperty>(BrCls->FindPropertyByName(FName(TEXT("RepHandCanUse"))));
                    const int32 HCN = HCProp ? FScriptArrayHelper(HCProp, HCProp->ContainerPtrToValuePtr<void>(Br)).Num() : -1;
                    const int32 CUN = CUProp ? FScriptArrayHelper(CUProp, CUProp->ContainerPtrToValuePtr<void>(Br)).Num() : -1;
                    Check(GetObjBool(Br, TEXT("RepIsSeatedAtCounter")) && HCN > 0 && HCN == CUN && GetObjBool(Br, TEXT("RepCanStandUp")),
                          FString::Printf(TEXT("SyncActivePlayerHUDState Phase1: seated=%d hand=%d canUse=%d canStand=%d"),
                                          GetObjBool(Br, TEXT("RepIsSeatedAtCounter")), HCN, CUN, GetObjBool(Br, TEXT("RepCanStandUp"))));
                    const int32 RC0 = GetObjProp<int32>(Br, TEXT("RepRerollCost"), -1);
                    Check(RC0 == 0, FString::Printf(TEXT("SyncActivePlayerHUDState L1 reroll 0->1 cost == 0 (free, got %d)"), RC0));

                    SetObjProp<int32>(AVCore, TEXT("CurrentTurnRerolls"), 1);
                    FBPFuncCall S2(AVGM, TEXT("SyncActivePlayerHUDState"));
                    S2.Execute();
                    const int32 RC1 = GetObjProp<int32>(Br, TEXT("RepRerollCost"), -1);
                    Check(RC1 == 10, FString::Printf(TEXT("SyncActivePlayerHUDState L1 reroll 1->2 cost == 10 (got %d)"), RC1));

                    // Live W_DGR_PlayerHUD::RefreshFromBattleState runtime check (catches severed exec links!)
                    if (UClass* LiveHUDCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"))) {
                        if (UUserWidget* LiveHUD = CreateWidget<UUserWidget>(World, LiveHUDCls)) {
                            const int32 SavedPh = GetObjProp<int32>(AVCore, TEXT("BattlePhase"), 1);
                            SetObjBool(AVGM, TEXT("bRoundActive"), true);
                            SetObjBool(Br, TEXT("RepIsSeatedAtCounter"), true);

                            // Phase 5 -> bGlassPickActive == true, CachedBattlePhase == 5, BtnWorldPickCatcher == Visible
                            SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 5);
                            {
                                FBPFuncCall Rf5(LiveHUD, TEXT("RefreshFromBattleState"));
                                Rf5.SetParam<UObject*>(TEXT("InBridge"), Br);
                                Rf5.SetParam<UObject*>(TEXT("InGM"), AVGM);
                                Rf5.SetParam<UObject*>(TEXT("InCore"), AVCore);
                                Rf5.Execute();
                            }
                            const bool GPA = GetObjBool(LiveHUD, TEXT("bGlassPickActive"));
                            const int32 CPh = GetObjProp<int32>(LiveHUD, TEXT("CachedBattlePhase"), -1);
                            UWidget* CatcherW = LiveHUD->WidgetTree ? LiveHUD->WidgetTree->FindWidget(TEXT("BtnWorldPickCatcher")) : nullptr;
                            const bool CatcherVis = CatcherW && CatcherW->GetVisibility() == ESlateVisibility::Visible;
                            Check(GPA && CPh == 5 && CatcherVis,
                                  FString::Printf(TEXT("W_DGR_PlayerHUD Phase5 refresh: bGlassPickActive=%d CachedBattlePhase=%d CatcherVisible=%d"),
                                                  GPA ? 1 : 0, CPh, CatcherVis ? 1 : 0));

                            // Phase 1 -> live Hand Choice Obi TxtCoinLeft shows "20"
                            SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 1);
                            {
                                FBPFuncCall Rf1(LiveHUD, TEXT("RefreshFromBattleState"));
                                Rf1.SetParam<UObject*>(TEXT("InBridge"), Br);
                                Rf1.SetParam<UObject*>(TEXT("InGM"), AVGM);
                                Rf1.SetParam<UObject*>(TEXT("InCore"), AVCore);
                                Rf1.Execute();
                            }
                            UTextBlock* RrCostTB = LiveHUD->WidgetTree ? Cast<UTextBlock>(LiveHUD->WidgetTree->FindWidget(TEXT("TxtCoinLeft"))) : nullptr;
                            const FString RrCostStr = RrCostTB ? RrCostTB->GetText().ToString() : TEXT("<null>");
                            Check(RrCostStr == TEXT("10"),
                                  FString::Printf(TEXT("W_DGR_PlayerHUD Phase1 TxtCoinLeft == '10' (got '%s')"), *RrCostStr));

                            SetObjProp<int32>(AVCore, TEXT("BattlePhase"), SavedPh);
                        }
                    }
                    SetObjProp<int32>(AVCore, TEXT("CurrentTurnRerolls"), 0);
                }
                // Force card active -> RepCanStandUp == false
                {
                    SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 3);
                    SetObjBool(AVCore, TEXT("bTwoHandsActive"), true);
                    FBPFuncCall S(AVGM, TEXT("SyncActivePlayerHUDState"));
                    S.Execute();
                    Check(!GetObjBool(Br, TEXT("RepCanStandUp")), TEXT("SyncActivePlayerHUDState blocks StandUp when forcing card active"));
                    SetObjBool(AVCore, TEXT("bTwoHandsActive"), false);
                }
                // UseTrickCard AV -> VFX banner + combat sound path
                {
                    FBPFuncCall AV(AVGM, TEXT("NotifyBattlePhaseAV"));
                    AV.SetParam<FName>(TEXT("EventCode"), FName(TEXT("UseTrickCard")));
                    AV.SetParam<int32>(TEXT("ParamA"), 1);
                    AV.SetParam<int32>(TEXT("ParamB"), 0);
                    AV.Execute();
                    Check(GetObjProp<FName>(AVFemme, TEXT("LastVfxFlipbookRow")) != NAME_None &&
                          !GetObjProp<FString>(AVGM, TEXT("LastPlayedCombatSoundPath")).IsEmpty(),
                          FString::Printf(TEXT("AV UseTrickCard: vfx=%s snd=%s"),
                                          *GetObjProp<FName>(AVFemme, TEXT("LastVfxFlipbookRow")).ToString(),
                                          *GetObjProp<FString>(AVGM, TEXT("LastPlayedCombatSoundPath"))));
                }
                // Cheer AV -> Jukebox ActiveAlcoholPhase updates (v1.3.0 L1 DGR thresholds: 7 -> phase 1, 14 -> phase 2)
                {
                    SetObjBool(JB, TEXT("bDGRMusicActive"), true);
                    SetObjProp<int32>(JB, TEXT("ActiveLevel"), 1);
                    FBPFuncCall AV1(AVGM, TEXT("NotifyBattlePhaseAV"));
                    AV1.SetParam<FName>(TEXT("EventCode"), FName(TEXT("Cheer")));
                    AV1.SetParam<int32>(TEXT("ParamA"), 7);
                    AV1.SetParam<int32>(TEXT("ParamB"), 18);
                    AV1.Execute();
                    Check(GetObjProp<int32>(JB, TEXT("ActiveAlcoholPhase")) == 1,
                          FString::Printf(TEXT("AV Cheer L1 A7 sets Jukebox phase 1 (got %d)"), GetObjProp<int32>(JB, TEXT("ActiveAlcoholPhase"))));

                    FBPFuncCall AV2(AVGM, TEXT("NotifyBattlePhaseAV"));
                    AV2.SetParam<FName>(TEXT("EventCode"), FName(TEXT("Cheer")));
                    AV2.SetParam<int32>(TEXT("ParamA"), 14);
                    AV2.SetParam<int32>(TEXT("ParamB"), 18);
                    AV2.Execute();
                    Check(GetObjProp<int32>(JB, TEXT("ActiveAlcoholPhase")) == 2,
                          FString::Printf(TEXT("AV Cheer L1 A14 sets Jukebox phase 2 (got %d)"), GetObjProp<int32>(JB, TEXT("ActiveAlcoholPhase"))));
                }
                // RoundWin AV -> SW_DGR_me002 fanfare + original CS_Battle_Win.json overkill vs non-overkill pools
                {
                    FBPFuncCall AVW(AVGM, TEXT("NotifyBattlePhaseAV"));
                    AVW.SetParam<FName>(TEXT("EventCode"), FName(TEXT("RoundWin")));
                    AVW.SetParam<int32>(TEXT("ParamA"), 1);
                    AVW.SetParam<int32>(TEXT("ParamB"), 1);
                    AVW.Execute();
                    Check(GetObjProp<FString>(AVGM, TEXT("LastPlayedCombatSoundPath")).Contains(TEXT("SW_DGR_me002")),
                          FString::Printf(TEXT("AV RoundWin plays SW_DGR_me002 (got '%s')"),
                                          *GetObjProp<FString>(AVGM, TEXT("LastPlayedCombatSoundPath"))));
                    const FName OkSpoken = GetObjProp<FName>(AVGM, TEXT("LastSpokenLocRow"));
                    Check(OkSpoken == FName(TEXT("BATTLE_WIN_PHASE010_010")) || OkSpoken == FName(TEXT("BATTLE_WIN_PHASE010_030")),
                          FString::Printf(TEXT("AV RoundWin overkill L1-L3 speaks CS_Battle_Win overkill line 010_010/010_030 (got '%s')"),
                                          *OkSpoken.ToString()));

                    FBPFuncCall AVWN(AVGM, TEXT("NotifyBattlePhaseAV"));
                    AVWN.SetParam<FName>(TEXT("EventCode"), FName(TEXT("RoundWin")));
                    AVWN.SetParam<int32>(TEXT("ParamA"), 1);
                    AVWN.SetParam<int32>(TEXT("ParamB"), 0);
                    AVWN.Execute();
                    const FName NormSpoken = GetObjProp<FName>(AVGM, TEXT("LastSpokenLocRow"));
                    const bool bValidNorm =
                        NormSpoken == FName(TEXT("BATTLE_WIN_PHASE000_000")) || NormSpoken == FName(TEXT("BATTLE_WIN_PHASE000_010")) ||
                        NormSpoken == FName(TEXT("BATTLE_WIN_PHASE000_020")) || NormSpoken == FName(TEXT("BATTLE_WIN_PHASE010_000")) ||
                        NormSpoken == FName(TEXT("BATTLE_WIN_PHASE010_020")) || NormSpoken == FName(TEXT("BATTLE_WIN_PHASE010_040"));
                    Check(bValidNorm,
                          FString::Printf(TEXT("AV RoundWin non-overkill speaks valid CS_Battle_Win normal line, never 010_010/010_030 (got '%s')"),
                                          *NormSpoken.ToString()));
                }
                // Level 4 & 5 Femme animation routing per CT_MovieSource_Fam_V3 (GAME_LOGIC_SPEC.md §13.1)
                {
                    int32 SavedLvl = GetObjProp<int32>(AVCore, TEXT("CurrentLevel"), 1);
                    int32 SavedRnd = GetObjProp<int32>(AVCore, TEXT("CurrentRound"), 1);
                    struct FCheerCase { int32 Lvl; int32 Rnd; int32 Alc; const TCHAR* Exp; };
                    const FCheerCase Cases[] = {
                        { 4, 1,  10, TEXT("DA_FamAnim_Cheer_C_00") },
                        { 5, 1,  10, TEXT("DA_FamAnim_Cheer_A_00") },
                        { 6, 1,  80, TEXT("DA_FamAnim_Cheer_B_00") },
                        { 8, 1,  10, TEXT("DA_FamAnim_Cheer_C_00") },
                    };
                    for (const FCheerCase& CC : Cases) {
                        SetObjProp<int32>(AVCore, TEXT("CurrentLevel"), CC.Lvl);
                        SetObjProp<int32>(AVCore, TEXT("CurrentRound"), CC.Rnd);
                        SetObjProp<FName>(AVFemme, TEXT("CurrentClipRowName"), NAME_None);
                        FBPFuncCall AVCL(AVGM, TEXT("NotifyBattlePhaseAV"));
                        AVCL.SetParam<FName>(TEXT("EventCode"), FName(TEXT("Cheer")));
                        AVCL.SetParam<int32>(TEXT("ParamA"), CC.Alc);
                        AVCL.SetParam<int32>(TEXT("ParamB"), 60);
                        AVCL.Execute();
                        Check(GetObjProp<FName>(AVFemme, TEXT("CurrentClipRowName")) == FName(CC.Exp),
                              FString::Printf(TEXT("AV Cheer L%d R%d A%d uses %s (got '%s')"),
                                              CC.Lvl, CC.Rnd, CC.Alc, CC.Exp, *GetObjProp<FName>(AVFemme, TEXT("CurrentClipRowName")).ToString()));
                    }
                    SetObjProp<int32>(AVCore, TEXT("CurrentLevel"), SavedLvl);
                    SetObjProp<int32>(AVCore, TEXT("CurrentRound"), SavedRnd);
                }
                // Card 0003 (CoolOff) bust AV routing: both 3rd-use and immediate 1st-use bust must end with RoundBustPlayer
                {
                    FString CoolKey = TEXT("CoolOffAV_Test");
                    FBPFuncCall EnsCK(AVGM, TEXT("EnsurePlayerProgressInitialized"));
                    EnsCK.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                    EnsCK.Execute();
                    SetObjProp<FString>(AVCore, TEXT("ActivePlayerKey"), CoolKey);
                    // 3rd-use bust
                    {
                        FBPFuncCall SetP3(AVGM, TEXT("SetPlayerRoundPenalties"));
                        SetP3.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                        SetP3.SetParam<int32>(TEXT("Penalty"), 0);
                        SetP3.SetParam<int32>(TEXT("IcepickCount"), 2);
                        SetP3.SetBool(TEXT("bIronWillBlocked"), false);
                        SetP3.Execute();
                        {
                            TArray<int32> Cards = { 3 };
                            TArray<bool> Sealed = { false };
                            TArray<int32> Remain = { 0 };
                            FBPFuncCall SH(AVGM, TEXT("SetPlayerHandArrays"));
                            SH.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                            SH.SetParam<TArray<int32>>(TEXT("Cards"), Cards);
                            SH.SetParam<TArray<bool>>(TEXT("Sealed"), Sealed);
                            SH.SetParam<TArray<int32>>(TEXT("Remain"), Remain);
                            SH.Execute();
                        }
                        SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 3);
                        SetObjProp<int32>(AVCore, TEXT("PlayerAlcoholMax"), 15);
                        SetObjProp<int32>(AVCore, TEXT("PlayerCurrentAlcohol"), 10);
                        SetObjProp<int32>(AVCore, TEXT("AllowedTrickID"), 0);
                        SetObjProp<FName>(AVGM, TEXT("LastAVEventName"), NAME_None);
                        FBPFuncCall Use3(AVCore, TEXT("UseTrickCard"));
                        Use3.SetParam<int32>(TEXT("HandIndex"), 0);
                        Use3.SetParam<int32>(TEXT("TargetGlassIdx"), -1);
                        Use3.Execute();
                        Check(GetObjProp<FName>(AVGM, TEXT("LastAVEventName")) == FName(TEXT("RoundBustPlayer")),
                              FString::Printf(TEXT("CoolOff 3rd-use bust ends with RoundBustPlayer (got '%s')"),
                                              *GetObjProp<FName>(AVGM, TEXT("LastAVEventName")).ToString()));
                        FBPFuncCall GetP3(AVGM, TEXT("GetPlayerRoundPenalties"));
                        GetP3.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                        GetP3.Execute();
                        Check(GetP3.GetBool(TEXT("bIronWillBlocked")),
                              TEXT("CoolOff 3rd-use bust sets bIronWillBlocked=true"));
                    }
                    // 1st-use immediate bust (alc=14, max=15 -> -8=6 vs effMax=12? No: set max=10, pen=9? Use R0 pen=3, alc=17 -> 17-8=9 > effMax(10-3=7))
                    {
                        FBPFuncCall SetP1(AVGM, TEXT("SetPlayerRoundPenalties"));
                        SetP1.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                        SetP1.SetParam<int32>(TEXT("Penalty"), 0);
                        SetP1.SetParam<int32>(TEXT("IcepickCount"), 0);
                        SetP1.SetBool(TEXT("bIronWillBlocked"), false);
                        SetP1.Execute();
                        TArray<int32> Cards = { 3 };
                        TArray<bool> Sealed = { false };
                        TArray<int32> Remain = { 0 };
                        FBPFuncCall SH(AVGM, TEXT("SetPlayerHandArrays"));
                        SH.SetParam<FString>(TEXT("PlayerKey"), CoolKey);
                        SH.SetParam<TArray<int32>>(TEXT("Cards"), Cards);
                        SH.SetParam<TArray<bool>>(TEXT("Sealed"), Sealed);
                        SH.SetParam<TArray<int32>>(TEXT("Remain"), Remain);
                        SH.Execute();
                        SetObjProp<int32>(AVCore, TEXT("BattlePhase"), 3);
                        SetObjProp<int32>(AVCore, TEXT("PlayerAlcoholMax"), 10);
                        SetObjProp<int32>(AVCore, TEXT("PlayerCurrentAlcohol"), 17);
                        SetObjProp<int32>(AVCore, TEXT("AllowedTrickID"), 0);
                        SetObjProp<FName>(AVGM, TEXT("LastAVEventName"), NAME_None);
                        FBPFuncCall Use1(AVCore, TEXT("UseTrickCard"));
                        Use1.SetParam<int32>(TEXT("HandIndex"), 0);
                        Use1.SetParam<int32>(TEXT("TargetGlassIdx"), -1);
                        Use1.Execute();
                        Check(GetObjProp<FName>(AVGM, TEXT("LastAVEventName")) == FName(TEXT("RoundBustPlayer")),
                              FString::Printf(TEXT("CoolOff 1st-use immediate bust ends with RoundBustPlayer (got '%s')"),
                                              *GetObjProp<FName>(AVGM, TEXT("LastAVEventName")).ToString()));
                    }
                }
            }
        }

        // 10c. W_DGR_PlayerHUD class (UWindowWidget), key functions, delegate wrappers & ESC handling
        UClass* PHUDCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
        Check(PHUDCls != nullptr, TEXT("Loaded W_DGR_PlayerHUD_C"));
        if (PHUDCls) {
            Check(PHUDCls->IsChildOf(UWindowWidget::StaticClass()),
                  TEXT("W_DGR_PlayerHUD inherits UWindowWidget"));
            for (const TCHAR* Fn : {
                     TEXT("RefreshFromBattleState"), TEXT("HandlePlayBoardClicked"),
                     TEXT("HandleCardClicked"), TEXT("HandleGlassClicked"),
                     TEXT("HandleGlassHovered"), TEXT("HandleGlassUnhovered"),
                     TEXT("HandleWorldPickClicked"), TEXT("UpdateCardTooltip"),
                     TEXT("HandleStopCoinClicked"), TEXT("OnKeyDown"),
                     TEXT("OnClick_HandLeft"), TEXT("OnClick_HandRight"), TEXT("OnClick_StandUp"),
                     TEXT("OnClick_StopGame"), TEXT("OnClick_WorldPick"),
                     TEXT("ExecuteDeferredStandUp"), TEXT("ReceiveCanCloseWindow"),
                     TEXT("ReceiveCloseCommand"), TEXT("RaycastWorldTargets"),
                     TEXT("HandleConfirmStopYesClicked"), TEXT("HandleConfirmStopNoClicked") }) {
                Check(PHUDCls->FindFunctionByName(FName(Fn)) != nullptr,
                      FString::Printf(TEXT("W_DGR_PlayerHUD has function %s"), Fn));
            }
            UUserWidget* PHUDCDO = Cast<UUserWidget>(PHUDCls->GetDefaultObject());
            Check(PHUDCDO && PHUDCDO->bIsFocusable, TEXT("W_DGR_PlayerHUD CDO has bIsFocusable=true"));
            FBoolProperty* PClose = FindFProperty<FBoolProperty>(PHUDCls, TEXT("bHandleCloseCommand"));
            Check(PClose && PHUDCDO && PClose->GetPropertyValue_InContainer(PHUDCDO),
                  TEXT("W_DGR_PlayerHUD CDO has bHandleCloseCommand=true"));
            UWidgetBlueprintGeneratedClass* WBGC = Cast<UWidgetBlueprintGeneratedClass>(PHUDCls);
            int32 FocusableButtons = 0;
            bool HasRedundantUI = false;
            bool HasPickCatcher = false;
            bool HasCardTooltip = false;
            bool HasConfirmStop = false;
            bool HasConfirmYes = false;
            bool HasConfirmNo = false;
            if (WBGC && WBGC->GetWidgetTreeArchetype()) {
                TArray<UWidget*> Ws;
                WBGC->GetWidgetTreeArchetype()->GetAllWidgets(Ws);
                for (UWidget* W : Ws) {
                    if (!W) continue;
                    const FString WN = W->GetName();
                    if (WN == TEXT("TopBar") || WN == TEXT("RowPlayerStatus") || WN == TEXT("BtnGlass0") || WN == TEXT("RowCards")) {
                        HasRedundantUI = true;
                    }
                    if (WN == TEXT("BtnWorldPickCatcher")) HasPickCatcher = true;
                    if (WN == TEXT("CardTooltipBox")) HasCardTooltip = true;
                    if (WN == TEXT("BoxConfirmStop")) HasConfirmStop = true;
                    if (WN == TEXT("BtnHandLeft")) HasConfirmYes = true;
                    if (WN == TEXT("BtnHandRight")) HasConfirmNo = true;
                    if (UButton* B = Cast<UButton>(W)) {
                        if (B->IsFocusable) FocusableButtons++;
                    }
                }
            }
            Check(!HasRedundantUI, TEXT("W_DGR_PlayerHUD has NO TopBar/RowPlayerStatus/BtnGlass0/RowCards"));
            Check(HasPickCatcher && HasCardTooltip, TEXT("W_DGR_PlayerHUD has BtnWorldPickCatcher and CardTooltipBox"));
            Check(HasConfirmStop && HasConfirmYes && HasConfirmNo, TEXT("W_DGR_PlayerHUD has Stop Game confirmation modal (BoxConfirmStop + 3D Hand Choice Obi)"));
            Check(FocusableButtons == 0,
                  FString::Printf(TEXT("W_DGR_PlayerHUD buttons do not steal keyboard focus (focusable=%d)"), FocusableButtons));
            if (UFunction* RayFn = PHUDCls->FindFunctionByName(TEXT("RaycastWorldTargets"))) {
                FProperty* OG = RayFn->FindPropertyByName(TEXT("OutGlassIdx"));
                FProperty* OC = RayFn->FindPropertyByName(TEXT("OutCardIdx"));
                Check(OG && OC && OG->HasAnyPropertyFlags(CPF_OutParm) && OC->HasAnyPropertyFlags(CPF_OutParm),
                      TEXT("W_DGR_PlayerHUD::RaycastWorldTargets exposes OutGlassIdx/OutCardIdx output params"));
            }
            bool HasRrCoinBox = false, HasRrCoinImg = false, HasRrCostTxt = false;
            if (WBGC && WBGC->GetWidgetTreeArchetype()) {
                TArray<UWidget*> Ws2;
                WBGC->GetWidgetTreeArchetype()->GetAllWidgets(Ws2);
                for (UWidget* W : Ws2) {
                    if (!W) continue;
                    if (W->GetName() == TEXT("BoxCoinLeft")) HasRrCoinBox = true;
                    if (W->GetName() == TEXT("ImgCoinLeft")) HasRrCoinImg = true;
                    if (W->GetName() == TEXT("TxtCoinLeft")) HasRrCostTxt = true;
                }
            }
            Check(HasRrCoinBox && HasRrCoinImg && HasRrCostTxt,
                  TEXT("W_DGR_PlayerHUD Hand Choice Obi has BoxCoinLeft/ImgCoinLeft/TxtCoinLeft"));
        }

        // 11. v0.23.0: Diegetic 3D screens (W_DGR_ScreenLeft/Right + UWidgetComponent), BarMenu localization & Femme overkill/backroom
        {
            UClass* ScrLCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenLeft.W_DGR_ScreenLeft_C"));
            UClass* ScrRCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScreenRight.W_DGR_ScreenRight_C"));
            Check(ScrLCls != nullptr && ScrLCls->FindFunctionByName(TEXT("RefreshLeftScreen")) != nullptr,
                  TEXT("Loaded W_DGR_ScreenLeft_C with RefreshLeftScreen"));
            Check(ScrRCls != nullptr && ScrRCls->FindFunctionByName(TEXT("RefreshRightScreen")) != nullptr,
                  TEXT("Loaded W_DGR_ScreenRight_C with RefreshRightScreen"));
            if (UWidgetBlueprintGeneratedClass* RWGC = Cast<UWidgetBlueprintGeneratedClass>(ScrRCls)) {
                bool HasCoinBox = false, HasIWBox = false, HasIWIcon = false;
                bool CoinClipOk = false, CoinScaleOk = false, IWBlueOk = false;
                float CoinBoxW = 0.0f, IWBoxW = 0.0f;
                int32 CoinFontSz = 0, IWFontSz = 0;
                if (RWGC->GetWidgetTreeArchetype()) {
                    TArray<UWidget*> RWs;
                    RWGC->GetWidgetTreeArchetype()->GetAllWidgets(RWs);
                    for (UWidget* W : RWs) {
                        if (!W) continue;
                        if (W->GetName() == TEXT("BoxCoinIcon")) {
                            HasCoinBox = true;
                            CoinClipOk = (W->Clipping == EWidgetClipping::ClipToBounds);
                            if (USizeBox* SB = Cast<USizeBox>(W)) CoinBoxW = SB->WidthOverride;
                        }
                        if (W->GetName() == TEXT("ImgCoinIcon")) {
                            CoinScaleOk = (W->RenderTransform.Scale.X >= 1.8f && W->RenderTransform.Scale.Y >= 1.8f);
                        }
                        if (W->GetName() == TEXT("BoxIronWillIcon")) {
                            HasIWBox = true;
                            if (USizeBox* SB = Cast<USizeBox>(W)) IWBoxW = SB->WidthOverride;
                        }
                        if (W->GetName() == TEXT("ImgIronWillIcon")) {
                            HasIWIcon = true;
                            if (UImage* ImgIW = Cast<UImage>(W)) {
                                IWBlueOk = (ImgIW->ColorAndOpacity.B > ImgIW->ColorAndOpacity.R);
                            }
                        }
                        if (W->GetName() == TEXT("TxtHellCoins")) {
                            if (UTextBlock* TB = Cast<UTextBlock>(W)) CoinFontSz = TB->Font.Size;
                        }
                        if (W->GetName() == TEXT("TxtCurrentLP")) {
                            if (UTextBlock* TB = Cast<UTextBlock>(W)) IWFontSz = TB->Font.Size;
                        }
                    }
                }
                Check(HasCoinBox && HasIWBox && HasIWIcon, TEXT("W_DGR_ScreenRight has sized BoxCoinIcon, BoxIronWillIcon, ImgIronWillIcon"));
                Check(CoinClipOk && CoinScaleOk, TEXT("W_DGR_ScreenRight BoxCoinIcon clips and scales ImgCoinIcon >= 1.8x"));
                Check(IWBlueOk, TEXT("W_DGR_ScreenRight ImgIronWillIcon is canonical DRG cyan-blue (B > R)"));
                Check(CoinBoxW >= 70.0f && IWBoxW >= 62.0f && CoinFontSz >= 54 && IWFontSz >= 54,
                      FString::Printf(TEXT("W_DGR_ScreenRight fixed-band sizes: CoinBox=%.0f IWBox=%.0f CoinFont=%d IWFont=%d"),
                                      CoinBoxW, IWBoxW, CoinFontSz, IWFontSz));
            }

            // v0.23.0-snap.9: W_DGR_BarMenuPanel meta-stats widgets + CalcLiverXPProgress
            UClass* BarMenuCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"));
            Check(BarMenuCls != nullptr, TEXT("Loaded W_DGR_BarMenuPanel_C"));
            if (UWidgetBlueprintGeneratedClass* BMWGC = Cast<UWidgetBlueprintGeneratedClass>(BarMenuCls)) {
                bool HasXPBar = false, HasLvTxt = false, HasXPTxt = false, HasL1 = false, HasL2 = false;
                if (BMWGC->GetWidgetTreeArchetype()) {
                    TArray<UWidget*> BWs;
                    BMWGC->GetWidgetTreeArchetype()->GetAllWidgets(BWs);
                    for (UWidget* W : BWs) {
                        if (!W) continue;
                        const FString WN = W->GetName();
                        if (WN == TEXT("BarLiverXP")) HasXPBar = true;
                        if (WN == TEXT("TxtLiverLevel")) HasLvTxt = true;
                        if (WN == TEXT("TxtLiverXP")) HasXPTxt = true;
                        if (WN == TEXT("TxtMetaStatsLine1")) HasL1 = true;
                        if (WN == TEXT("TxtMetaStatsLine2")) HasL2 = true;
                    }
                }
                Check(HasXPBar && HasLvTxt && HasXPTxt && HasL1 && HasL2,
                      TEXT("W_DGR_BarMenuPanel has meta-stats widgets (BarLiverXP/TxtLiverLevel/TxtLiverXP/Line1/Line2)"));
            }
            UClass* MathCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.BPFL_DGR_BattleMath_C"));
            Check(MathCls23 != nullptr && MathCls23->FindFunctionByName(TEXT("CalcLiverXPProgress")) != nullptr,
                  TEXT("BPFL_DGR_BattleMath has CalcLiverXPProgress"));
            if (MathCls23) {
                UObject* MathCDO23 = MathCls23->GetDefaultObject();
                FBPFuncCall XP0(MathCDO23, TEXT("CalcLiverXPProgress"));
                XP0.SetParam<int32>(TEXT("TotalXP"), 0);
                XP0.SetParam<bool>(TEXT("bHardMode"), false);
                XP0.Execute();
                const int32 Lv0 = XP0.GetParam<int32>(TEXT("Level"));
                const int32 Cur0 = XP0.GetParam<int32>(TEXT("CurInLevelXP"));
                const int32 Req0 = XP0.GetParam<int32>(TEXT("ReqForNextXP"));
                Check(Lv0 == 1 && Cur0 == 0 && Req0 > 0,
                      FString::Printf(TEXT("CalcLiverXPProgress(0,false): Lv=%d Cur=%d Req=%d"), Lv0, Cur0, Req0));
                FBPFuncCall XPMax(MathCDO23, TEXT("CalcLiverXPProgress"));
                XPMax.SetParam<int32>(TEXT("TotalXP"), 999999);
                XPMax.SetParam<bool>(TEXT("bHardMode"), false);
                XPMax.Execute();
                const int32 LvM = XPMax.GetParam<int32>(TEXT("Level"));
                const float PctM = XPMax.GetParam<float>(TEXT("Progress01"));
                Check(LvM == 20 && PctM >= 0.99f,
                      FString::Printf(TEXT("CalcLiverXPProgress(999999,false): Lv=%d Pct=%.2f"), LvM, PctM));
            }

            // BarMenu localization check (ru vs en)
            UClass* LocCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
            Check(LocCls23 != nullptr && LocCls23->FindFunctionByName(TEXT("GetBarMenuStrings")) != nullptr,
                  TEXT("BPFL_DGR_Localization has GetBarMenuStrings"));
            if (LocCls23) {
                UObject* LocCDO = LocCls23->GetDefaultObject();
                FBPFuncCall GetEn(LocCDO, TEXT("GetBarMenuStrings"));
                GetEn.SetParam<FString>(TEXT("CultureOverride"), FString(TEXT("en")));
                GetEn.Execute();
                const FString StartEn = GetEn.GetParam<FString>(TEXT("StartGameLabel"));
                const FString CashEn = GetEn.GetParam<FString>(TEXT("CashOutIdleLabel"));
                const FString FemmeEn = GetEn.GetParam<FString>(TEXT("FemmeLabel"));
                const FString SpkEn = GetEn.GetParam<FString>(TEXT("FemmeSpeakerName"));
                FBPFuncCall GetRu(LocCDO, TEXT("GetBarMenuStrings"));
                GetRu.SetParam<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
                GetRu.Execute();
                const FString StartRu = GetRu.GetParam<FString>(TEXT("StartGameLabel"));
                const FString FemmeRu = GetRu.GetParam<FString>(TEXT("FemmeLabel"));
                const FString SpkRu = GetRu.GetParam<FString>(TEXT("FemmeSpeakerName"));
                Check(StartEn == TEXT("Start Game") && CashEn == TEXT("Cash Out Hell Coins") && StartRu != StartEn && StartRu.Len() > 0,
                      FString::Printf(TEXT("GetBarMenuStrings localized en='%s'/'%s' ru='%s'"), *StartEn, *CashEn, *StartRu));
                Check(FemmeEn == TEXT("Femme: ") && FemmeRu != FemmeEn && FemmeRu.Contains(TEXT("Фамм")),
                      FString::Printf(TEXT("GetBarMenuStrings FemmeLabel en='%s' ru='%s'"), *FemmeEn, *FemmeRu));
                Check(SpkEn == TEXT("Femme") && SpkRu.Contains(TEXT("Фамм")),
                      FString::Printf(TEXT("GetBarMenuStrings FemmeSpeakerName en='%s' ru='%s'"), *SpkEn, *SpkRu));

                FBPFuncCall GetUI(LocCDO, TEXT("GetLocalizedRowFromTable"));
                GetUI.SetParam<FName>(TEXT("TableCode"), FName(TEXT("UI")));
                GetUI.SetParam<FName>(TEXT("RowName"), FName(TEXT("SYS_05BTN_BOARD_000")));
                GetUI.SetParam<FString>(TEXT("CultureOverride"), FString(TEXT("ru")));
                GetUI.Execute();
                const FString UIFemmeRu = GetUI.GetParam<FString>(TEXT("LocalizedText"));
                Check(GetUI.GetBool(TEXT("bFound")) && UIFemmeRu.Contains(TEXT("Фамм")) && !UIFemmeRu.Contains(TEXT("Фемм")),
                      FString::Printf(TEXT("DT_DGR_Loc_UI SYS_05BTN_BOARD_000 ru='%s' (expected Фамм)"), *UIFemmeRu));
            }

            // Spawn BarCounter + GM + Core + FemmeBillboard for diegetic screen & backroom tests
            UClass* BCCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
            UClass* GMCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
            UClass* CoreCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
            UClass* FemCls23 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
            Check(BCCls23 && GMCls23 && CoreCls23 && FemCls23, TEXT("Loaded v0.23.0 actor classes"));

            if (BCCls23 && GMCls23 && CoreCls23 && FemCls23) {
                AActor* BC23 = World->SpawnActor<AActor>(BCCls23, FVector(2312.6f, -693.6f, -687.6f), FRotator(0.0f, -180.0f, 0.0f), SpawnParams);
                AActor* GM23 = World->SpawnActor<AActor>(GMCls23, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
                AActor* Cr23 = World->SpawnActor<AActor>(CoreCls23, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
                AActor* Fm23 = World->SpawnActor<AActor>(FemCls23, FVector(2323.0f, -775.4f, -693.0f), FRotator(0.0f, 90.0f, 0.0f), SpawnParams);

                // Validate Candelabra positioned near left monitor clear of 1P choice hands (Y >= 20.0 in Side-B tray space)
                if (BC23) {
                    TArray<UStaticMeshComponent*> SMCs;
                    BC23->GetComponents<UStaticMeshComponent>(SMCs);
                    bool FoundCand = false;
                    float CandY = -999.0f;
                    for (UStaticMeshComponent* SMC : SMCs) {
                        if (SMC && SMC->GetName() == TEXT("Candelabra")) {
                            FoundCand = true;
                            CandY = SMC->GetRelativeLocation().Y;
                            break;
                        }
                    }
                    Check(FoundCand && CandY >= 20.0f,
                          FString::Printf(TEXT("BP_DGR_BarCounter Candelabra positioned near left monitor (found=%d Y=%.1f)"), FoundCand ? 1 : 0, CandY));
                }

                // Validate WidgetComponent templates on BarCounter (2 side screens + 3 floating GlassBadges; 3D cards moved to ITM_DGR_ShotGlass_Item)
                TArray<UWidgetComponent*> WComps;
                if (BC23) BC23->GetComponents<UWidgetComponent>(WComps);
                Check(WComps.Num() == 5, FString::Printf(TEXT("BP_DGR_BarCounter has 5 UWidgetComponents (got %d)"), WComps.Num()));
                for (UWidgetComponent* WC : WComps) {
                    const FString WName = WC->GetName();
                    if (WName.StartsWith(TEXT("GlassBadge"))) {
                        Check(WC->GetWidgetSpace() == EWidgetSpace::World &&
                              WC->GetDrawSize().Equals(FVector2D(320.0f, 320.0f), 0.1f) &&
                              WC->GetManuallyRedraw() &&
                              FMath::IsNearlyEqual(WC->GetRelativeRotation().Yaw, -90.0f, 1.0f),
                              FString::Printf(TEXT("%s config World/320x320/manualRedraw/Yaw=-90 (space=%d draw=%.0fx%.0f yaw=%.1f)"),
                                              *WName, (int32)WC->GetWidgetSpace(), WC->GetDrawSize().X, WC->GetDrawSize().Y,
                                              WC->GetRelativeRotation().Yaw));
                    } else {
                        Check(WC->GetWidgetSpace() == EWidgetSpace::World &&
                              WC->GetDrawSize().Equals(FVector2D(512.0f, 512.0f), 0.1f) &&
                              WC->GetManuallyRedraw() &&
                              FMath::IsNearlyEqual(WC->GetRelativeRotation().Yaw, 90.0f, 1.0f),
                              FString::Printf(TEXT("%s config World/512x512/manualRedraw/Yaw=90 (space=%d draw=%.0fx%.0f manual=%d yaw=%.1f)"),
                                              *WName, (int32)WC->GetWidgetSpace(), WC->GetDrawSize().X, WC->GetDrawSize().Y,
                                              WC->GetManuallyRedraw() ? 1 : 0, WC->GetRelativeRotation().Yaw));
                    }
                }
                // Verify BarCounter functions: eyeballs, chaos shuffle, empty refill, taken glasses
                for (const TCHAR* BCFn : { TEXT("TriggerChaosShuffle"), TEXT("TriggerGlassRefill"),
                                           TEXT("SetGlassesTaken") }) {
                    Check(BCCls23->FindFunctionByName(FName(BCFn)) != nullptr,
                          FString::Printf(TEXT("BP_DGR_BarCounter has function %s"), BCFn));
                }
                {
                    FBPFuncCall SetTk(BC23, TEXT("SetGlassesTaken"));
                    SetTk.SetParam<bool>(TEXT("bTaken0"), true);
                    SetTk.SetParam<bool>(TEXT("bTaken1"), false);
                    SetTk.SetParam<bool>(TEXT("bTaken2"), true);
                    SetTk.Execute();
                    Check(GetObjProp<bool>(BC23, TEXT("GlassTaken0")) && !GetObjProp<bool>(BC23, TEXT("GlassTaken1")) &&
                          GetObjProp<bool>(BC23, TEXT("GlassTaken2")),
                          TEXT("SetGlassesTaken marks picked glasses hidden"));
                    FBPFuncCall RefG(BC23, TEXT("TriggerGlassRefill"));
                    RefG.Execute();
                    Check(!GetObjProp<bool>(BC23, TEXT("GlassTaken0")) && !GetObjProp<bool>(BC23, TEXT("GlassTaken2")) &&
                          GetObjProp<float>(BC23, TEXT("RefillElapsed")) < 0.05f,
                          TEXT("TriggerGlassRefill clears GlassTaken and resets RefillElapsed=0"));
                    FBPFuncCall ShG(BC23, TEXT("TriggerChaosShuffle"));
                    ShG.Execute();
                    Check(GetObjProp<float>(BC23, TEXT("ShuffleTimer")) > 0.9f,
                          TEXT("TriggerChaosShuffle starts ShuffleTimer > 0.9s"));
                }
                // Check SetHoveredGlass updates replicated hover/selection indices
                {
                    FBPFuncCall SetHov(BC23, TEXT("SetHoveredGlass"));
                    SetHov.SetParam<int32>(TEXT("HoveredIdx"), 1);
                    SetHov.SetParam<int32>(TEXT("Selected0Idx"), 2);
                    SetHov.Execute();
                    Check(GetObjProp<int32>(BC23, TEXT("RepHoveredGlassIdx")) == 1 &&
                          GetObjProp<int32>(BC23, TEXT("RepSelectedGlass0")) == 2,
                          TEXT("BP_DGR_BarCounter SetHoveredGlass updates RepHoveredGlassIdx=1 RepSelectedGlass0=2"));
                }

                // Wire GM -> BarCounter/BattleCore/FemmeBillboard & verify SyncDiegeticScreenState
                SetObjProp<AActor*>(GM23, TEXT("BarCounter"), BC23);
                SetObjProp<AActor*>(GM23, TEXT("BattleCore"), Cr23);
                SetObjProp<AActor*>(GM23, TEXT("FemmeBillboard"), Fm23);
                SetObjProp<bool>(GM23, TEXT("bRoundActive"), true);
                SetObjProp<bool>(GM23, TEXT("bInDGRGame"), true);
                SetObjProp<int32>(Cr23, TEXT("FamCurrentAlcohol"), 4);
                SetObjProp<int32>(Cr23, TEXT("FamAlcoholMax"), 6);

                const int32 Rev0 = GetObjProp<int32>(GM23, TEXT("RepDiegeticScreenRevision"));
                const int32 Ref0 = GetObjProp<int32>(BC23, TEXT("DiegeticScreenRefreshCount"));
                FBPFuncCall SyncScr(GM23, TEXT("SyncDiegeticScreenState"));
                SyncScr.Execute();
                const int32 Rev1 = GetObjProp<int32>(GM23, TEXT("RepDiegeticScreenRevision"));
                const int32 Ref1 = GetObjProp<int32>(BC23, TEXT("DiegeticScreenRefreshCount"));
                Check(Rev1 == Rev0 + 1 && Ref1 == Ref0 + 1,
                      FString::Printf(TEXT("SyncDiegeticScreenState bumps rev %d->%d and BarCounter refresh %d->%d"), Rev0, Rev1, Ref0, Ref1));

                // Sobering updates diegetic screen revision when FamCurrentAlcohol drops (empty counter)
                SetObjProp<float>(GM23, TEXT("IdleElapsedSeconds"), 20.0f);
                SetObjProp<float>(GM23, TEXT("FamSoberAccumulator"), 0.99f);
                FBPFuncCall Sob(GM23, TEXT("TickFemmeIdleSobering"));
                Sob.SetParam<float>(TEXT("DeltaSeconds"), 1.0f);
                Sob.Execute();
                Check(GetObjProp<int32>(GM23, TEXT("RepDiegeticScreenRevision")) > Rev1,
                      TEXT("TickFemmeIdleSobering triggers SyncDiegeticScreenState on alcohol drop"));

                // Seated-player SyncDiegeticScreenState (covers BrPS::PN_Then chain through pure GetPlayerCurrentLP)
                UClass* SeatCls23 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
                Check(SeatCls23 != nullptr, TEXT("Loaded BP_DGR_SeatController_C for seated diegetic screen test"));
                if (SeatCls23) {
                    AActor* Seat23 = World->SpawnActor<AActor>(SeatCls23, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
                    // Seated-player sobering guard (Item 10): Femme must NEVER sober up while ANY dwarf is seated
                    SetObjProp<bool>(Seat23, TEXT("bIsSeated"), true);
                    SetObjProp<UObject*>(GM23, TEXT("SeatController"), Seat23);
                    SetObjProp<int32>(Cr23, TEXT("FamCurrentAlcohol"), 5);
                    SetObjProp<int32>(Cr23, TEXT("BattlePhase"), 1);
                    SetObjProp<float>(GM23, TEXT("IdleElapsedSeconds"), 120.0f);
                    SetObjProp<float>(GM23, TEXT("FamSoberAccumulator"), 0.99f);
                    FBPFuncCall SobP1(GM23, TEXT("TickFemmeIdleSobering"));
                    SobP1.SetParam<float>(TEXT("DeltaSeconds"), 1.0f);
                    SobP1.Execute();
                    Check(GetObjProp<int32>(Cr23, TEXT("FamCurrentAlcohol")) == 5 &&
                          FMath::IsNearlyEqual(GetObjProp<float>(GM23, TEXT("IdleElapsedSeconds"), -1.0f), 0.0f, 0.001f) &&
                          FMath::IsNearlyEqual(GetObjProp<float>(GM23, TEXT("FamSoberAccumulator"), -1.0f), 0.0f, 0.001f),
                          TEXT("TickFemmeIdleSobering never sobers & resets timers while seated (Item 10)"));
                    SetObjProp<bool>(Seat23, TEXT("bIsSeated"), false);
                    APlayerState* PS23 = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
                    PS23->SetPlayerName(TEXT("ScoutTest"));
                    FBPFuncCall Reg23(GM23, TEXT("RegisterPlayerClientId"));
                    Reg23.SetParam<UObject*>(TEXT("InPlayerState"), PS23);
                    Reg23.SetParam<FString>(TEXT("InClientGuid"), FString(TEXT("V23S")));
                    Reg23.Execute();
                    FBPFuncCall SetC23(GM23, TEXT("SetPlayerCoins"));
                    SetC23.SetParam<FString>(TEXT("PlayerKey"), FString(TEXT("ScoutTest_V23S")));
                    SetC23.SetParam<int32>(TEXT("NewCoins"), 100);
                    SetC23.Execute();
                    SetObjProp<UObject*>(Seat23, TEXT("SeatedPlayerState"), PS23);
                    SetObjProp<UObject*>(GM23, TEXT("SeatController"), Seat23);
                    SetObjProp<UObject*>(Cr23, TEXT("OwnerGameManager"), GM23);

                    const int32 RevPreSeat = GetObjProp<int32>(GM23, TEXT("RepDiegeticScreenRevision"));
                    const int32 RefPreSeat = GetObjProp<int32>(BC23, TEXT("DiegeticScreenRefreshCount"));
                    FBPFuncCall SyncSeated(GM23, TEXT("SyncDiegeticScreenState"));
                    SyncSeated.Execute();
                    const int32 Rev2 = GetObjProp<int32>(GM23, TEXT("RepDiegeticScreenRevision"));
                    const int32 Ref2 = GetObjProp<int32>(BC23, TEXT("DiegeticScreenRefreshCount"));
                    const bool bHasSeat = GetObjProp<bool>(GM23, TEXT("bRepHasSeatedPlayer"));
                    const int32 PlCoins = GetObjProp<int32>(GM23, TEXT("RepActivePlayerCoins"));
                    Check(Rev2 == RevPreSeat + 1 && Ref2 == RefPreSeat + 1 && bHasSeat && PlCoins == 100,
                          FString::Printf(TEXT("Seated SyncDiegeticScreenState rev %d->%d ref %d->%d hasSeat=%d coins=%d"),
                                          RevPreSeat, Rev2, RefPreSeat, Ref2, bHasSeat ? 1 : 0, PlCoins));
                }

                // Overkill puke clip mapping (L1=Puke_00, L2=Puke_01, L3=Puke_02, L4/L5+=Puke_04) + bLustSoulUnlocked + EndRoundToSideA guard
                struct FPukeCase { int32 Level; const TCHAR* ExpectedClip; };
                const FPukeCase PukeCases[5] = {
                    { 1, TEXT("DA_FamAnim_Puke_03") },
                    { 2, TEXT("DA_FamAnim_Puke_03") },
                    { 3, TEXT("DA_FamAnim_Puke_03") },
                    { 4, TEXT("DA_FamAnim_Puke_05") },
                    { 5, TEXT("DA_FamAnim_Puke_05") },
                };
                for (const FPukeCase& PC : PukeCases) {
                    SetObjProp<int32>(Fm23, TEXT("BackroomState"), 0);
                    SetObjProp<bool>(Fm23, TEXT("bCombatMode"), true);
                    SetObjProp<bool>(Fm23, TEXT("bDefeatSequenceActive"), false);
                    SetObjProp<bool>(GM23, TEXT("bLustSoulUnlocked"), false);
                    SetObjProp<bool>(Cr23, TEXT("bLastIsOverkill"), true);
                    FBPFuncCall WinEv(GM23, TEXT("HandleBattleRoundEnded"));
                    WinEv.SetParam<int32>(TEXT("Outcome"), 2);
                    WinEv.SetParam<int32>(TEXT("WonLevel"), PC.Level);
                    WinEv.Execute();
                    const int32 BkSt = GetObjProp<int32>(Fm23, TEXT("BackroomState"));
                    const bool bCm = GetObjProp<bool>(Fm23, TEXT("bCombatMode"));
                    const bool bDef = GetObjProp<bool>(Fm23, TEXT("bDefeatSequenceActive"));
                    const FName HoldRow = GetObjProp<FName>(Fm23, TEXT("DefeatHoldClipRow"));
                    const float PukHold = GetObjProp<float>(Fm23, TEXT("PukeHoldRemaining"));
                    const FName Clip = GetObjProp<FName>(Fm23, TEXT("CurrentClipRowName"));
                    Check(GetObjProp<bool>(GM23, TEXT("bLustSoulUnlocked")) && BkSt == 1 && bCm && bDef &&
                          HoldRow == NAME_None && PukHold >= 1.4f && Clip == FName(PC.ExpectedClip),
                          FString::Printf(TEXT("Overkill L%d -> Lust=1 BackroomState=%d bCombat=%d bDef=%d Hold='%s' PukHold=%.2f Clip='%s' (expected '%s')"),
                                          PC.Level, BkSt, bCm ? 1 : 0, bDef ? 1 : 0, *HoldRow.ToString(), PukHold, *Clip.ToString(), PC.ExpectedClip));
                }

                // Simulate non-looping Puke clip finishing -> walk segment 0 -> segment 1 -> InBackroom (2040, -860, -693)
                FBPFuncCall AdvPuke(Fm23, TEXT("AdvanceAfterPukeFinished"));
                AdvPuke.Execute();
                Check(GetObjProp<int32>(Fm23, TEXT("BackroomState")) == 2 && !GetObjProp<bool>(Fm23, TEXT("bCombatMode")),
                      TEXT("After Puke ends -> BackroomState=2 (MovingToBackroom), standing pose"));
                for (int32 Step = 0; Step < 25; ++Step) {
                    FBPFuncCall TickM(Fm23, TEXT("TickBackroomMovement"));
                    TickM.SetParam<float>(TEXT("DeltaSeconds"), 0.2f);
                    TickM.Execute();
                    if (GetObjProp<int32>(Fm23, TEXT("BackroomState")) == 3) break;
                }
                const FVector BackLoc = Fm23->GetActorLocation();
                Check(GetObjProp<int32>(Fm23, TEXT("BackroomState")) == 3 &&
                      FVector::Dist(BackLoc, FVector(2088.0f, -1218.2f, -700.4f)) <= 5.0f,
                      FString::Printf(TEXT("Backroom arrival state=%d loc=%s (expected 2088.0,-1218.2,-700.4)"),
                                      GetObjProp<int32>(Fm23, TEXT("BackroomState")), *BackLoc.ToString()));

                // Return to counter with bEnterCombatOnArrival=true
                FBPFuncCall RetBk(Fm23, TEXT("ReturnFromBackroom"));
                RetBk.SetBool(TEXT("bEnterCombatOnArrival"), true);
                RetBk.Execute();
                for (int32 Step = 0; Step < 25; ++Step) {
                    FBPFuncCall TickM(Fm23, TEXT("TickBackroomMovement"));
                    TickM.SetParam<float>(TEXT("DeltaSeconds"), 0.2f);
                    TickM.Execute();
                    if (GetObjProp<int32>(Fm23, TEXT("BackroomState")) == 0) break;
                }
                const FVector HomeLoc = Fm23->GetActorLocation();
                Check(GetObjProp<int32>(Fm23, TEXT("BackroomState")) == 0 &&
                      GetObjProp<bool>(Fm23, TEXT("bCombatMode")) &&
                      FVector::Dist(HomeLoc, FVector(2312.6f, -775.4f, -693.0f)) <= 5.0f,
                      FString::Printf(TEXT("Return to counter state=%d combat=%d loc=%s (expected 2312.6,-775.4,-693)"),
                                      GetObjProp<int32>(Fm23, TEXT("BackroomState")),
                                      GetObjProp<bool>(Fm23, TEXT("bCombatMode")) ? 1 : 0, *HomeLoc.ToString()));
            }
        }
    }

    // v0.23.0-snap.11 checks (Items 0–14)
    {
        // Item 0: fast shot drinking rates
        UClass* SeatC = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        if (SeatC) {
            UObject* SeatCDO = SeatC->GetDefaultObject();
            Check(FMath::IsNearlyEqual(GetObjProp<float>(SeatCDO, TEXT("DrinkingPlayRate"), 0.0f), 1.0f, 0.01f) &&
                  FMath::IsNearlyEqual(GetObjProp<float>(SeatCDO, TEXT("CheersPlayRate"), 0.0f), 1.0f, 0.01f),
                  TEXT("snap11 Item 0: SeatController v0.24 shot DrinkingPlayRate=1.0 CheersPlayRate=1.0"));
        }

        // Item 1/1a: badge intent flags on BarCounter
        UClass* BarC = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
        if (BarC) {
            Check(BarC->FindPropertyByName(TEXT("bWantBadgeVis0")) != nullptr &&
                  BarC->FindPropertyByName(TEXT("bWantBadgeVis1")) != nullptr &&
                  BarC->FindPropertyByName(TEXT("bWantBadgeVis2")) != nullptr,
                  TEXT("snap11 Item 1: BarCounter declares bWantBadgeVis0/1/2"));
        }

        // Item 2: ResolveDGRAnimClip + Puke_04 non-looping + StartNormalDefeatPuke
        UClass* FemC = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        if (FemC) {
            FActorSpawnParameters AlwaysSpawnS11;
            AlwaysSpawnS11.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* FmT = World->SpawnActor<AActor>(FemC, FVector::ZeroVector, FRotator::ZeroRotator, AlwaysSpawnS11);
            if (FmT) {
                auto CheckClip = [&](const TCHAR* Cat, int32 Lvl, int32 Alc, int32 Rnd, const TCHAR* Exp) {
                    FBPFuncCall R(FmT, TEXT("ResolveDGRAnimClip"));
                    R.SetParam<FName>(TEXT("Category"), FName(Cat));
                    R.SetParam<int32>(TEXT("Level"), Lvl);
                    R.SetParam<int32>(TEXT("FamAlcohol"), Alc);
                    R.SetParam<int32>(TEXT("Round"), Rnd);
                    R.Execute();
                    const FName Got = R.GetParam<FName>(TEXT("ClipRowName"));
                    Check(Got == FName(Exp),
                          FString::Printf(TEXT("snap11 Item 2: Resolve(%s, L%d, A%d, R%d)='%s' (expected '%s')"),
                                          Cat, Lvl, Alc, Rnd, *Got.ToString(), Exp));
                };
                CheckClip(TEXT("Idle"), 1, 0, 1, TEXT("DA_FamAnim_Idle_A_00"));
                CheckClip(TEXT("Idle"), 1, 9, 1, TEXT("DA_FamAnim_Idle_A_02"));
                CheckClip(TEXT("Idle"), 2, 27, 1, TEXT("DA_FamAnim_Idle_B_01"));
                CheckClip(TEXT("Idle"), 3, 41, 1, TEXT("DA_FamAnim_Idle_B_00"));
                CheckClip(TEXT("Idle"), 4, 0, 1, TEXT("DA_FamAnim_Idle_C_03"));
                CheckClip(TEXT("Idle"), 4, 36, 1, TEXT("DA_FamAnim_Idle_C_01"));
                CheckClip(TEXT("Idle"), 8, 0, 1, TEXT("DA_FamAnim_Idle_C_03"));
                CheckClip(TEXT("DrinkStrong"), 2, 30, 1, TEXT("DA_FamAnim_Drink_Strong_B_00"));
                CheckClip(TEXT("Puke"), 1, 0, 1, TEXT("DA_FamAnim_Puke_00"));
                CheckClip(TEXT("Puke"), 2, 0, 1, TEXT("DA_FamAnim_Puke_01"));
                CheckClip(TEXT("Puke"), 3, 0, 1, TEXT("DA_FamAnim_Puke_02"));
                CheckClip(TEXT("Puke"), 4, 0, 1, TEXT("DA_FamAnim_Puke_04"));
                CheckClip(TEXT("Puke"), 8, 0, 1, TEXT("DA_FamAnim_Puke_04"));
                CheckClip(TEXT("Win"), 1, 0, 1, TEXT("DA_FamAnim_Win_01"));

                FBPFuncCall NormP(FmT, TEXT("StartNormalDefeatPuke"));
                NormP.SetParam<int32>(TEXT("WonLevel"), 1);
                NormP.SetParam<int32>(TEXT("WonRound"), 1);
                NormP.Execute();
                Check(GetObjProp<bool>(FmT, TEXT("bDefeatSequenceActive")) &&
                      !GetObjProp<bool>(FmT, TEXT("bCurrentLooping")) &&
                      GetObjProp<FName>(FmT, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Puke_00")) &&
                      GetObjProp<FName>(FmT, TEXT("DefeatHoldClipRow")) == FName(TEXT("DA_FamAnim_STANDBY_A_TYPEA_04")) &&
                      GetObjProp<float>(FmT, TEXT("PukeHoldRemaining"), 0.0f) >= 2.4f &&
                      GetObjProp<float>(FmT, TEXT("DefeatHoldRemaining"), 0.0f) >= 4.4f,
                      TEXT("v1.2: StartNormalDefeatPuke activates non-looping Puke_00 + 2.5s down-hold + 4.5s STANDBY_A_TYPEA_04 hold"));

                auto TickFemme = [&](float Delta) {
                    FBPFuncCall Tick(FmT, TEXT("ReceiveTick"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), Delta);
                    Tick.Execute();
                };
                const int32 DefeatFrames = GetObjProp<int32>(FmT, TEXT("TotalFrames"));
                const float DefeatFPS = GetObjProp<float>(FmT, TEXT("CurrentFPS"));
                Check(DefeatFrames > 1 && DefeatFPS > 0, TEXT("Defeat clip has a playable full timeline"));
                if (DefeatFrames > 1 && DefeatFPS > 0) {
                    TickFemme(1.0f / DefeatFPS);
                    Check(GetObjProp<int32>(FmT, TEXT("CurrentFrameIdx")) == 1,
                          TEXT("Femme advances one source frame per frame interval"));
                    TickFemme((DefeatFrames - 1.5f) / DefeatFPS);
                    Check(GetObjProp<FName>(FmT, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Puke_00")) &&
                          GetObjProp<bool>(FmT, TEXT("bDefeatSequenceActive")),
                          TEXT("Defeat clip remains active through its last source frame"));
                    // Puke_00 holds its final frame for 2.5s (with sparks), then transitions into Idle_A_03
                    TickFemme(1.0f / DefeatFPS);
                    Check(GetObjProp<FName>(FmT, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Puke_00")) &&
                          GetObjProp<float>(FmT, TEXT("PukeHoldRemaining")) > 2.0f,
                          TEXT("Defeat puke holds final down-behind-counter frame while sparks play"));
                    TickFemme(2.6f);
                    TickFemme(0.05f);
                    Check(GetObjProp<FName>(FmT, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_STANDBY_A_TYPEA_04")) &&
                          GetObjProp<bool>(FmT, TEXT("bCurrentLooping")),
                          TEXT("Full defeat clip + down hold transitions into exhausted STANDBY_A_TYPEA_04"));
                    TickFemme(3.5f);
                    Check(GetObjProp<bool>(FmT, TEXT("bDefeatSequenceActive")) &&
                          FMath::IsNearlyEqual(GetObjProp<float>(FmT, TEXT("DefeatHoldRemaining")), 1.0f, 0.05f),
                          TEXT("Drunk hold counts elapsed time exactly once and remains active after 3.5s"));
                    // Step across 4.0s cycle boundary while hold is still > 0 (remaining 0.2s), then expire inside [4.0..6.0) without crossing 6.0s
                    TickFemme(0.8f); // AnimElapsed = 4.30s, DefeatHoldRemaining = 0.20s
                    const float HoldCycle = GetObjProp<int32>(FmT, TEXT("TotalFrames")) / GetObjProp<float>(FmT, TEXT("CurrentFPS"));
                    const float HoldEnd = FMath::CeilToFloat(4.5f / HoldCycle) * HoldCycle;
                    TickFemme(HoldEnd - 4.3f - 0.02f); // AnimElapsed = 5.98s, DefeatHoldRemaining <= 0, still inside cycle [4.0..6.0)
                    Check(GetObjProp<bool>(FmT, TEXT("bDefeatSequenceActive")),
                          TEXT("Expired drunk hold preserves its unfinished source cycle"));
                    TickFemme(0.04f); // AnimElapsed = 6.02s -> crosses cycle boundary -> FinishDefeatSequence()
                    Check(!GetObjProp<bool>(FmT, TEXT("bDefeatSequenceActive")) &&
                          !GetObjProp<bool>(FmT, TEXT("bCombatMode")),
                          TEXT("Normal defeat returns to standing only after the full drunk hold and source cycle"));
                }

                FBPFuncCall Overkill(FmT, TEXT("StartOverkillPukeAndDepart"));
                Overkill.SetParam<int32>(TEXT("WonLevel"), 1);
                Overkill.Execute();
                const int32 OverkillFrames = GetObjProp<int32>(FmT, TEXT("TotalFrames"));
                const float OverkillFPS = GetObjProp<float>(FmT, TEXT("CurrentFPS"));
                if (OverkillFrames > 1 && OverkillFPS > 0) {
                    TickFemme((OverkillFrames + 0.5f) / OverkillFPS);
                    TickFemme(3.1f);
                    Check(GetObjProp<int32>(FmT, TEXT("BackroomState")) == 2 &&
                          !GetObjProp<bool>(FmT, TEXT("bCombatMode")),
                          TEXT("Overkill departs automatically after full clip and drunk hold"));
                } else {
                    Check(false, TEXT("Overkill clip has a playable full timeline"));
                }
            }
        }

        // Item 3: Triple (0002) + MadnessBell (2 drinks) -> FamRuleGauge += 6 (not hardcoded 3)
        {
            SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
            SetSSOTHand({}, {}, {});
            SetSSOTPenalties(0, 0, false);
            SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 30);
            SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0);
            SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 30);
            SetObjProp<int32>(Core, TEXT("ActiveFamTrickA"), 2);
            SetObjProp<int32>(Core, TEXT("ActiveFamTrickB"), 0);
            SetObjProp<int32>(Core, TEXT("FamRuleGauge"), 0);
            SetObjProp<int32>(Core, TEXT("FamRuleGaugeOverflow"), 0);
            SetObjBool(Core, TEXT("bMadnessBellProc"), true);
            if (TArray<int32>* IDs = GetIntArrayPtr(Core, TEXT("BoardDrinkIDs"))) { *IDs = { 20, 20, 20 }; }
            if (TArray<int32>* Alcs = GetIntArrayPtr(Core, TEXT("BoardDrinkAlcohols"))) { *Alcs = { 1, 1, 1 }; }
            if (TArray<bool>* Brk = GetBoolArrayPtr(Core, TEXT("BoardGlassBroken"))) { *Brk = { false, false, false }; }
            if (TArray<bool>* Opn = GetBoolArrayPtr(Core, TEXT("BoardGlassOpened"))) { *Opn = { false, false, false }; }
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);
            FBPFuncCall CheerTrip(Core, TEXT("RunBartenderSelectAndCheer"));
            CheerTrip.Execute();
            const int32 GotG = GetObjProp<int32>(Core, TEXT("FamRuleGauge"), 0);
            const int32 GotO = GetObjProp<int32>(Core, TEXT("FamRuleGaugeOverflow"), 0);
            Check(GotG + GotO == 6,
                  FString::Printf(TEXT("snap11 Item 3: Triple + MadnessBell (2 drinks) adds +6 gauge (gauge=%d overflow=%d)"), GotG, GotO));
            SetObjBool(Core, TEXT("bMadnessBellProc"), false);
        }

        // Item 6: Stop confirmation warning includes draw/reset notice
        {
            UClass* LocC = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
            if (LocC) {
                FBPFuncCall LCall(LocC->GetDefaultObject(), TEXT("GetBarMenuStrings"));
                LCall.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                LCall.Execute();
                const FString Title = LCall.GetParam<FString>(TEXT("ConfirmStopTitle"));
                Check(Title.Contains(TEXT("Будет объявлена ничья")),
                      FString::Printf(TEXT("snap11 Item 6: RU ConfirmStopTitle has draw/reset notice ('%s')"), *Title));
            }
        }

        // Item 7: Exact max alcohol (==) busts BOTH Femme and Player
        {
            const float SavedCheerHold7 = GetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 4.85f);
            SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 0.0f);
            // Femme 6/6 bust -> LastRoundOutcome == 2
            SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
            SetSSOTHand({}, {}, {});
            SetSSOTPenalties(0, 0, false);
            SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 15);
            SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 4);
            SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 6);
            SetObjProp<int32>(Core, TEXT("ActiveFamTrickA"), 0);
            SetObjProp<int32>(Core, TEXT("ActiveFamTrickB"), 0);
            if (TArray<int32>* IDs = GetIntArrayPtr(Core, TEXT("BoardDrinkIDs"))) { *IDs = { 20, 20, 20 }; }
            if (TArray<int32>* Alcs = GetIntArrayPtr(Core, TEXT("BoardDrinkAlcohols"))) { *Alcs = { 2, 2, 2 }; }
            if (TArray<bool>* Brk = GetBoolArrayPtr(Core, TEXT("BoardGlassBroken"))) { *Brk = { false, false, false }; }
            if (TArray<bool>* Opn = GetBoolArrayPtr(Core, TEXT("BoardGlassOpened"))) { *Opn = { false, false, false }; }
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);
            FBPFuncCall FB6(Core, TEXT("RunBartenderSelectAndCheer"));
            FB6.Execute();
            Check(GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0) == 2 && GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0) == 6,
                  FString::Printf(TEXT("snap11 Item 7: Femme 6/6 busts (outcome=%d, famAlc=%d)"),
                                  GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0), GetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0)));

            // Player 15/15 bust -> LastRoundOutcome == 3
            SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
            SetSSOTHand({}, {}, {});
            SetSSOTPenalties(0, 0, false);
            SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 13);
            SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 15);
            SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0);
            SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 20);
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);
            FBPFuncCall PB15(Core, TEXT("RunBartenderSelectAndCheer"));
            PB15.Execute();
            Check(GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0) == 3 && GetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 0) == 15,
                  FString::Printf(TEXT("snap11 Item 7: Player 15/15 busts (outcome=%d, plAlc=%d)"),
                                  GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0), GetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 0)));
            SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), SavedCheerHold7);
        }

        // Item 9 + Bug #4: Cut-in banner queued on AcceptRule (delayed 0.33s via TriggerDelayedTrickCutIn), NOT SuggestRule
        {
            SetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner"), FName(TEXT("None")));
            SetObjProp<FName>(GM, TEXT("PendingTrickVfxRow"), FName(TEXT("None")));
            FBPFuncCall Sug(GM, TEXT("NotifyBattlePhaseAV"));
            Sug.SetParam<FName>(TEXT("EventCode"), FName(TEXT("SuggestRule")));
            Sug.SetParam<int32>(TEXT("ParamA"), 1);
            Sug.SetParam<int32>(TEXT("ParamB"), 0);
            Sug.Execute();
            Check(GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")) == FName(TEXT("None")) &&
                  GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")) == FName(TEXT("None")),
                  FString::Printf(TEXT("snap11 Item 9: SuggestRule does NOT show cut-in (got '%s' pending '%s')"),
                                  *GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")).ToString(),
                                  *GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")).ToString()));

            FBPFuncCall Acc(GM, TEXT("NotifyBattlePhaseAV"));
            Acc.SetParam<FName>(TEXT("EventCode"), FName(TEXT("AcceptRule")));
            Acc.SetParam<int32>(TEXT("ParamA"), 1);
            Acc.SetParam<int32>(TEXT("ParamB"), 0);
            Acc.Execute();
            Check(GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")) == FName(TEXT("PF_FAM_TRICK_TYPE_RULE")),
                  FString::Printf(TEXT("Bug #4: AcceptRule(1,0) queues PF_FAM_TRICK_TYPE_RULE (got '%s')"),
                                  *GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")).ToString()));
            FBPFuncCall FireCut(GM, TEXT("TriggerDelayedTrickCutIn"));
            FireCut.Execute();
            Check(GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")) == FName(TEXT("PF_FAM_TRICK_TYPE_RULE")),
                  FString::Printf(TEXT("snap11 Item 9: TriggerDelayedTrickCutIn plays PF_FAM_TRICK_TYPE_RULE (got '%s')"),
                                  *GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")).ToString()));

            FBPFuncCall AccB(GM, TEXT("NotifyBattlePhaseAV"));
            AccB.SetParam<FName>(TEXT("EventCode"), FName(TEXT("AcceptRule")));
            AccB.SetParam<int32>(TEXT("ParamA"), 3);
            AccB.SetParam<int32>(TEXT("ParamB"), 0);
            AccB.Execute();
            Check(GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")) == FName(TEXT("PF_FAM_TRICK_TYPE_BOTTLE")),
                  FString::Printf(TEXT("Bug #4: AcceptRule(3,0) queues PF_FAM_TRICK_TYPE_BOTTLE (got '%s')"),
                                  *GetObjProp<FName>(GM, TEXT("PendingTrickVfxRow")).ToString()));
            FBPFuncCall FireCutB(GM, TEXT("TriggerDelayedTrickCutIn"));
            FireCutB.Execute();
            Check(GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")) == FName(TEXT("PF_FAM_TRICK_TYPE_BOTTLE")),
                  FString::Printf(TEXT("snap11 Item 9: TriggerDelayedTrickCutIn plays PF_FAM_TRICK_TYPE_BOTTLE (got '%s')"),
                                  *GetObjProp<FName>(GM, TEXT("LastPlayedVfxBanner")).ToString()));
        }

        // Item 11: Pre-round snapshot & rollback on premature stop
        {
            const FString RK = TEXT("RollbackTest_K");
            FBPFuncCall SetC0(GM, TEXT("SetPlayerCoins"));
            SetC0.SetParam<FString>(TEXT("PlayerKey"), RK); SetC0.SetParam<int32>(TEXT("NewCoins"), 120); SetC0.Execute();
            FBPFuncCall Snap(GM, TEXT("SnapshotAllPlayersPreRoundProgress"));
            Snap.Execute();
            FBPFuncCall SetC1(GM, TEXT("SetPlayerCoins"));
            SetC1.SetParam<FString>(TEXT("PlayerKey"), RK); SetC1.SetParam<int32>(TEXT("NewCoins"), 77); SetC1.Execute();
            FBPFuncCall AddXP(GM, TEXT("AddPlayerLiverXP"));
            AddXP.SetParam<FString>(TEXT("PlayerKey"), RK); AddXP.SetParam<int32>(TEXT("DeltaXP"), 250); AddXP.SetBool(TEXT("bInHardMode"), false); AddXP.Execute();
            FBPFuncCall Roll(GM, TEXT("RollbackAllParticipantsToRoundStart"));
            Roll.Execute();
            FBPFuncCall GetC(GM, TEXT("GetPlayerCoins"));
            GetC.SetParam<FString>(TEXT("PlayerKey"), RK); GetC.Execute();
            FBPFuncCall GetXP(GM, TEXT("GetPlayerLiverXP"));
            GetXP.SetParam<FString>(TEXT("PlayerKey"), RK); GetXP.Execute();
            Check(GetC.GetParam<int32>(TEXT("Coins")) == 120 && GetXP.GetParam<int32>(TEXT("TotalXP")) == 0,
                  FString::Printf(TEXT("snap11 Item 11: Rollback restored coins=%d (exp 120) xp=%d (exp 0)"),
                                  GetC.GetParam<int32>(TEXT("Coins")), GetXP.GetParam<int32>(TEXT("TotalXP"))));
        }

        // Item 13: Anti-cheese flags & GM helpers declared
        {
            UClass* IntC = LoadObject<UClass>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"));
            Check(IntC && IntC->FindPropertyByName(TEXT("bDGRRoundActive")) != nullptr &&
                  IntC->FindFunctionByName(TEXT("SetDGRRoundActive")) != nullptr,
                  TEXT("snap11 Item 13: BP_IntoxicationComponent has bDGRRoundActive & SetDGRRoundActive"));
            Check(GMClass->FindFunctionByName(TEXT("PrepareAllDwarfsForNewRound")) != nullptr &&
                  GMClass->FindFunctionByName(TEXT("TrackAllPlayersIntoxication")) != nullptr &&
                  GMClass->FindFunctionByName(TEXT("RestorePlayerIntoxAfterPossess")) != nullptr &&
                  GMClass->FindFunctionByName(TEXT("ClearAllDwarfsRoundActiveFlag")) != nullptr,
                  TEXT("snap11 Item 13/14: GM declares round-prep & intox-restore helpers"));
        }

        // === snap12 Item 1: Animation timing, deferral & anti-flicker guards ===
        {
            Check(FemmeClass->FindPropertyByName(FName(TEXT("LastAppliedClipRowName"))) != nullptr,
                  TEXT("snap12 Item 1: FemmeBillboard has LastAppliedClipRowName guard"));
            Check(CoreClass->FindFunctionByName(FName(TEXT("DelayedEnterPlayDrinkToBoard"))) != nullptr &&
                  CoreClass->FindFunctionByName(FName(TEXT("CompleteAcceptSuggestedRule"))) != nullptr,
                  TEXT("snap12 Item 1: BattleCore has deferred timer helpers"));
            Check(GMClass->FindFunctionByName(FName(TEXT("TriggerRunDefeat"))) != nullptr &&
                  GMClass->FindFunctionByName(FName(TEXT("Server_HandleDiscardCards"))) != nullptr,
                  TEXT("snap12 Item 1/4: GM has TriggerRunDefeat & Server_HandleDiscardCards"));

            // With CheerHoldSeconds > 0, BustCheck MUST be deferred (not fired synchronously)
            SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 4.85f);
            SetObjProp<int32>(Core, TEXT("BattlePhase"), 5);
            SetObjProp<int32>(Core, TEXT("LastRoundOutcome"), 0);
            SetObjProp<float>(Core, TEXT("LastComputedCheerHoldSec"), 0.0f);
            SetSSOTHand({}, {}, {});
            SetSSOTPenalties(0, 0, false);
            SetObjProp<int32>(Core, TEXT("PlayerCurrentAlcohol"), 14);
            SetObjProp<int32>(Core, TEXT("PlayerAlcoholMax"), 15);
            SetObjProp<int32>(Core, TEXT("FamCurrentAlcohol"), 0);
            SetObjProp<int32>(Core, TEXT("FamAlcoholMax"), 20);
            if (TArray<int32>* IDs = GetIntArrayPtr(Core, TEXT("BoardDrinkIDs"))) { *IDs = { 20, 20, 20 }; }
            if (TArray<int32>* Alcs = GetIntArrayPtr(Core, TEXT("BoardDrinkAlcohols"))) { *Alcs = { 5, 5, 5 }; }
            if (TArray<bool>* Brk = GetBoolArrayPtr(Core, TEXT("BoardGlassBroken"))) { *Brk = { false, false, false }; }
            if (TArray<bool>* Opn = GetBoolArrayPtr(Core, TEXT("BoardGlassOpened"))) { *Opn = { false, false, false }; }
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass0"), 0);
            SetObjProp<int32>(Core, TEXT("PlayerPickedGlass1"), -1);
            FBPFuncCall DefCheer(Core, TEXT("RunBartenderSelectAndCheer"));
            DefCheer.Execute();
            const float CompHold = GetObjProp<float>(Core, TEXT("LastComputedCheerHoldSec"), 0.0f);
            const int32 OutDef = GetObjProp<int32>(Core, TEXT("LastRoundOutcome"), -1);
            Check(CompHold >= 4.1f && OutDef == 0,
                  FString::Printf(TEXT("snap12 Item 1: Cheer defers BustCheck (computedHold=%.2f, syncOutcome=%d)"), CompHold, OutDef));
            SetObjProp<float>(Core, TEXT("CheerHoldSeconds"), 0.0f);
        }

        // === snap12 Item 2 & 3: Cool Off AlcPenalty persistence + CurrentLP/AlcPenalty rollback ===
        {
            const FString CK = TEXT("CoolOffPersist_K");
            FBPFuncCall SetCoinsCK(GM, TEXT("SetPlayerCoins"));
            SetCoinsCK.SetParam<FString>(TEXT("PlayerKey"), CK);
            SetCoinsCK.SetParam<int32>(TEXT("NewCoins"), 100);
            SetCoinsCK.Execute();
            auto UpsertStrIntMap = [&](const TCHAR* MapName, const FString& K, int32 Val) {
                if (FMapProperty* MP = FindFProperty<FMapProperty>(GMClass, MapName)) {
                    FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
                    for (int32 i = 0; i < H.GetMaxIndex(); ++i) {
                        if (H.IsValidIndex(i) && *reinterpret_cast<FString*>(H.GetKeyPtr(i)) == K) {
                            *reinterpret_cast<int32*>(H.GetValuePtr(i)) = Val;
                            return;
                        }
                    }
                    int32 idx = H.AddDefaultValue_Invalid_NeedsRehash();
                    *reinterpret_cast<FString*>(H.GetKeyPtr(idx)) = K;
                    *reinterpret_cast<int32*>(H.GetValuePtr(idx)) = Val;
                    H.Rehash();
                }
            };
            UpsertStrIntMap(TEXT("PlayerCurrentLPByKey"), CK, 3);
            UpsertStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK, 2);
            UpsertStrIntMap(TEXT("PlayerRoundAlcPenaltyByKey"), CK, 10);
            auto ReadStrIntMap = [&](const TCHAR* MapName, const FString& K) -> int32 {
                if (FMapProperty* MP = FindFProperty<FMapProperty>(GMClass, MapName)) {
                    FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
                    for (int32 i = 0; i < H.GetMaxIndex(); ++i) {
                        if (!H.IsValidIndex(i)) continue;
                        if (*reinterpret_cast<FString*>(H.GetKeyPtr(i)) == K) {
                            return *reinterpret_cast<int32*>(H.GetValuePtr(i));
                        }
                    }
                }
                return -999;
            };

            // Snapshot pre-round (LP=3, RunAlcPenalty=2, RoundAlcPenalty=10)
            FBPFuncCall SnapC(GM, TEXT("SnapshotAllPlayersPreRoundProgress"));
            SnapC.Execute();

            // ClearAllPlayersRoundPenalties MUST preserve PlayerRunAlcPenaltyByKey (CoolOff) and clear PlayerRoundAlcPenaltyByKey (0017)!
            FBPFuncCall ClrP(GM, TEXT("ClearAllPlayersRoundPenalties"));
            ClrP.Execute();
            Check(ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK) == 2 &&
                  (ReadStrIntMap(TEXT("PlayerRoundAlcPenaltyByKey"), CK) == -999 ||
                   ReadStrIntMap(TEXT("PlayerRoundAlcPenaltyByKey"), CK) == 0),
                  FString::Printf(TEXT("snap12/v24s3 Bug #7: ClearAllPlayersRoundPenalties preserves RunPen=2 (got %d) & clears RoundPen (got %d)"),
                                  ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK),
                                  ReadStrIntMap(TEXT("PlayerRoundAlcPenaltyByKey"), CK)));

            // Mutate LP & RunAlcPenalty during round, then RollbackAllParticipantsToRoundStart -> must restore LP=3 & RunAlcPenalty=2
            if (FMapProperty* LPM = FindFProperty<FMapProperty>(GMClass, TEXT("PlayerCurrentLPByKey"))) {
                FScriptMapHelper H(LPM, LPM->ContainerPtrToValuePtr<void>(GM));
                for (int32 i = 0; i < H.GetMaxIndex(); ++i) {
                    if (H.IsValidIndex(i) && *reinterpret_cast<FString*>(H.GetKeyPtr(i)) == CK) {
                        *reinterpret_cast<int32*>(H.GetValuePtr(i)) = 1;
                    }
                }
            }
            if (FMapProperty* PenM = FindFProperty<FMapProperty>(GMClass, TEXT("PlayerRunAlcPenaltyByKey"))) {
                FScriptMapHelper H(PenM, PenM->ContainerPtrToValuePtr<void>(GM));
                for (int32 i = 0; i < H.GetMaxIndex(); ++i) {
                    if (H.IsValidIndex(i) && *reinterpret_cast<FString*>(H.GetKeyPtr(i)) == CK) {
                        *reinterpret_cast<int32*>(H.GetValuePtr(i)) = 6;
                    }
                }
            }
            FBPFuncCall RollC(GM, TEXT("RollbackAllParticipantsToRoundStart"));
            RollC.Execute();
            Check(ReadStrIntMap(TEXT("PlayerCurrentLPByKey"), CK) == 1 &&
                  ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK) == 2,
                  FString::Printf(TEXT("v1.0.0 #9 / snap12 Item 2/3: Rollback keeps spent LP=%d (exp 1) & restores RunAlcPenalty=%d (exp 2)"),
                                  ReadStrIntMap(TEXT("PlayerCurrentLPByKey"), CK),
                                  ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK)));

            // Full run reset MUST clear Cool Off RunAlcPenalty
            FBPFuncCall ResetRun(GM, TEXT("ResetRunProgressPreserveMeta"));
            ResetRun.Execute();
            Check(ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK) == -999 ||
                  ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK) == 0,
                  FString::Printf(TEXT("snap12 Item 3: ResetRunProgressPreserveMeta clears CoolOff RunAlcPenalty (got %d)"),
                                  ReadStrIntMap(TEXT("PlayerRunAlcPenaltyByKey"), CK)));
        }

        // === snap12 Item 4: Over-limit card draw & mandatory discard in Phase 3 ===
        {
            SetObjProp<int32>(Core, TEXT("BattlePhase"), 3);
            SetObjProp<int32>(Core, TEXT("PlayerHandLimit"), 4);
            SetObjProp<float>(Core, TEXT("PlayerCoinMultSoul"), 1.0f);
            SetObjProp<int32>(Core, TEXT("ActiveCoinMultTurns"), 0);
            SetObjProp<float>(Core, TEXT("ActiveCoinMult"), 1.0f);
            SetSSOTHand({ 1, 2, 3, 101 }, { false, false, false, false }, { 0, 0, 0, 0 });
            FBPFuncCall SetC(GM, TEXT("SetPlayerCoins"));
            if (SetC.IsValid()) {
                SetC.SetParam<FString>(TEXT("PlayerKey"), GetObjProp<FString>(Core, TEXT("ActivePlayerKey"), TEXT("")));
                SetC.SetParam<int32>(TEXT("NewCoins"), 100);
                SetC.Execute();
            }

            // Draw card #5 over limit -> kept in hand, 0 coins awarded
            FBPFuncCall Add5(Core, TEXT("AddCardToHandOrCoins"));
            Add5.SetParam<int32>(TEXT("SkillID"), 4);
            Add5.SetParam<int32>(TEXT("RemainTurns"), 0);
            Add5.Execute();
            Check(Add5.GetBool(TEXT("bAdded")) && Add5.GetParam<int32>(TEXT("CoinsAdded")) == 0 && GetSSOTHandCards().Num() == 5,
                  FString::Printf(TEXT("snap12 Item 4: AddCardToHandOrCoins allows over-limit draw (added=%d coins=%d len=%d)"),
                                  Add5.GetBool(TEXT("bAdded")) ? 1 : 0, Add5.GetParam<int32>(TEXT("CoinsAdded")), GetSSOTHandCards().Num()));

            // Phase 3 UseTrickCard & ProceedToSelectGlass MUST be blocked while Hand.Num() > PlayerHandLimit
            FBPFuncCall UseBlk(Core, TEXT("UseTrickCard"));
            UseBlk.SetParam<int32>(TEXT("HandIndex"), 0);
            UseBlk.SetParam<int32>(TEXT("TargetGlassIdx"), 0);
            UseBlk.Execute();
            FBPFuncCall ProcBlk(Core, TEXT("ProceedToSelectGlass"));
            ProcBlk.Execute();
            Check(!UseBlk.GetBool(TEXT("bSuccess")) && GetObjProp<int32>(Core, TEXT("BattlePhase"), 0) == 3,
                  FString::Printf(TEXT("snap12 Item 4: Over-limit blocks UseTrickCard & ProceedToSelectGlass (use=%d phase=%d)"),
                                  UseBlk.GetBool(TEXT("bSuccess")) ? 1 : 0, GetObjProp<int32>(Core, TEXT("BattlePhase"), 0)));

            // Draw card #6 -> Overflow = 2; test invalid discards first
            FBPFuncCall Add6(Core, TEXT("AddCardToHandOrCoins"));
            Add6.SetParam<int32>(TEXT("SkillID"), 5);
            Add6.SetParam<int32>(TEXT("RemainTurns"), 0);
            Add6.Execute();
            auto TryDiscard = [&](const TArray<int32>& Idxs, int32& OutCoins) -> bool {
                FBPFuncCall DC(Core, TEXT("DiscardCardsFromHand"));
                DC.SetParam<TArray<int32>>(TEXT("DiscardIndices"), Idxs);
                DC.Execute();
                OutCoins = DC.GetParam<int32>(TEXT("CoinsAwarded"));
                return DC.GetBool(TEXT("bSuccess"));
            };
            int32 C0 = 0;
            const bool BadEmpty = TryDiscard({}, C0);
            const bool BadCnt   = TryDiscard({ 0 }, C0);
            const bool BadOOB   = TryDiscard({ 0, 99 }, C0);
            const bool BadDup   = TryDiscard({ 1, 1 }, C0);
            Check(!BadEmpty && !BadCnt && !BadOOB && !BadDup,
                  FString::Printf(TEXT("snap12 Item 4: Invalid discards rejected (empty=%d cnt=%d oob=%d dup=%d)"),
                                  BadEmpty ? 1 : 0, BadCnt ? 1 : 0, BadOOB ? 1 : 0, BadDup ? 1 : 0));

            // Valid discard of 2 cards including passive card 101 (index 3) with CoinMultSoul = 1.5 -> floor(2*20*1.5) = 60
            SetObjProp<float>(Core, TEXT("PlayerCoinMultSoul"), 1.5f);
            int32 Awarded = 0;
            const bool OkDisc = TryDiscard({ 5, 3 }, Awarded);
            Check(OkDisc && Awarded == 60 && GetSSOTHandCards().Num() == 4,
                  FString::Printf(TEXT("snap12 Item 4: DiscardCardsFromHand accepts passive & applies mult (ok=%d coins=%d len=%d)"),
                                  OkDisc ? 1 : 0, Awarded, GetSSOTHandCards().Num()));

            // After discarding down to HandLimit, ProceedToSelectGlass unblocks (3 -> 5)
            FBPFuncCall ProcOk(Core, TEXT("ProceedToSelectGlass"));
            ProcOk.Execute();
            Check(GetObjProp<int32>(Core, TEXT("BattlePhase"), 0) == 5,
                  FString::Printf(TEXT("snap12 Item 4: ProceedToSelectGlass unblocks after discard (phase=%d)"),
                                  GetObjProp<int32>(Core, TEXT("BattlePhase"), 0)));
        }

        // === v0.24.0-snap.3 Bugs #1–#7 checks ===
        {
            UClass* FmCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
            UClass* BrCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
            UClass* VfxCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DrinkVFXController.BP_DGR_DrinkVFXController_C"));
            UClass* IntCls = LoadObject<UClass>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"));
            UClass* ToastCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_LevelUpToast.W_DGR_LevelUpToast_C"));

            // Bug #1 & #4: SetCombatMode(false) blocked while bDefeatSequenceActive; SuggestRule holds last frame
            if (FmCls) {
                AActor* FmS3 = World->SpawnActor<AActor>(FmCls, FVector::ZeroVector, FRotator::ZeroRotator);
                if (FmS3) {
                    SetObjProp<bool>(FmS3, TEXT("bCombatMode"), true);
                    SetObjProp<bool>(FmS3, TEXT("bDefeatSequenceActive"), true);
                    FBPFuncCall ExitBlk(FmS3, TEXT("SetCombatMode"));
                    ExitBlk.SetBool(TEXT("bInCombat"), false);
                    ExitBlk.Execute();
                    Check(GetObjProp<bool>(FmS3, TEXT("bCombatMode")),
                          TEXT("v24s3 Bug #1: SetCombatMode(false) blocked while bDefeatSequenceActive=true"));
                    FBPFuncCall FinDef(FmS3, TEXT("FinishDefeatSequence"));
                    FinDef.Execute();
                    Check(!GetObjProp<bool>(FmS3, TEXT("bDefeatSequenceActive")) && !GetObjProp<bool>(FmS3, TEXT("bCombatMode")),
                          TEXT("v24s3 Bug #1: FinishDefeatSequence clears flag and exits combat cleanly"));

                    // Bug #3: VfxWorldPivot & GetVfxFlipbookInfo OrigWidth/OrigHeight
                    FBPFuncCall InfoFB(FmS3, TEXT("GetVfxFlipbookInfo"));
                    InfoFB.SetParam<FName>(TEXT("FlipbookRowName"), FName(TEXT("PF_FAM_TRICK_TYPE_RULE")));
                    InfoFB.Execute();
                    Check(FmCls->FindPropertyByName(TEXT("VfxWorldPivot")) != nullptr &&
                          InfoFB.GetParam<int32>(TEXT("OrigWidth")) > 0 &&
                          InfoFB.GetParam<int32>(TEXT("OrigHeight")) > 0,
                          FString::Printf(TEXT("v24s3 Bug #3: VfxWorldPivot exists & GetVfxFlipbookInfo returns %dx%d"),
                                          InfoFB.GetParam<int32>(TEXT("OrigWidth")),
                                          InfoFB.GetParam<int32>(TEXT("OrigHeight"))));

                    // Bug #4: SuggestRule sets bHoldLastFrame=true
                    SetObjProp<bool>(FmS3, TEXT("bCombatMode"), true);
                    SetObjProp<bool>(FmS3, TEXT("bHoldLastFrame"), false);
                    AActor* PrevFm = GetObjProp<AActor*>(GM, TEXT("FemmeBillboard"));
                    SetObjProp<AActor*>(GM, TEXT("FemmeBillboard"), FmS3);
                    FBPFuncCall SugHold(GM, TEXT("NotifyBattlePhaseAV"));
                    SugHold.SetParam<FName>(TEXT("EventCode"), FName(TEXT("SuggestRule")));
                    SugHold.SetParam<int32>(TEXT("ParamA"), 1);
                    SugHold.SetParam<int32>(TEXT("ParamB"), 0);
                    SugHold.Execute();
                    Check(GetObjProp<bool>(FmS3, TEXT("bHoldLastFrame")),
                          TEXT("v24s3 Bug #4: SuggestRule enables bHoldLastFrame=true"));
                    const FName OfferClip = GetObjProp<FName>(FmS3, TEXT("CurrentClipRowName"));
                    const int32 OfferFrames = GetObjProp<int32>(FmS3, TEXT("TotalFrames"));
                    const float OfferFPS = GetObjProp<float>(FmS3, TEXT("CurrentFPS"));
                    if (OfferFrames > 1 && OfferFPS > 0) {
                        FBPFuncCall OfferTick(FmS3, TEXT("ReceiveTick"));
                        OfferTick.SetParam<float>(TEXT("DeltaSeconds"), OfferFrames / OfferFPS + 2.0f);
                        OfferTick.Execute();
                        Check(GetObjProp<FName>(FmS3, TEXT("CurrentClipRowName")) == OfferClip &&
                              GetObjProp<int32>(FmS3, TEXT("CurrentFrameIdx")) == OfferFrames - 1,
                              TEXT("Trick offer plays full timeline and holds final pose while awaiting a choice"));
                    } else {
                        Check(false, TEXT("Trick offer has a playable full timeline"));
                    }
                    SetObjProp<AActor*>(GM, TEXT("FemmeBillboard"), PrevFm);
                    FmS3->Destroy();
                }
            }

            // Exercise XP -> SSOT -> owning bridge notification; never call the toast RPC directly.
            if (BrCls) {
                auto* NotifyPS = World->SpawnActor<APlayerState>();
                auto* NotifyBridge = World->SpawnActor<AActor>(BrCls);
                Check(NotifyPS && NotifyBridge, TEXT("Spawn liver notification delivery fixtures"));
                if (NotifyPS && NotifyBridge) {
                    NotifyPS->SetPlayerName(TEXT("ToastPlayer"));
                    SetObjProp<UObject*>(NotifyBridge, TEXT("OwnerPlayerState"), NotifyPS);
                    FBPFuncCall Register(GM, TEXT("RegisterPlayerClientId"));
                    Register.SetParam<UObject*>(TEXT("InPlayerState"), NotifyPS);
                    Register.SetParam<FString>(TEXT("InClientGuid"), TEXT("TOAST"));
                    Register.Execute();
                    auto* BridgesProp = CastField<FMapProperty>(GMClass->FindPropertyByName(TEXT("PlayerBridges")));
                    Check(BridgesProp != nullptr, TEXT("Notification owner bridge map exists"));
                    if (BridgesProp) {
                        FScriptMapHelper Bridges(BridgesProp, BridgesProp->ContainerPtrToValuePtr<void>(GM));
                        Bridges.AddPair(&NotifyPS, &NotifyBridge);
                        FBPFuncCall Gain(GM, TEXT("AddPlayerLiverXP"));
                        Gain.SetParam<FString>(TEXT("PlayerKey"), TEXT("ToastPlayer_TOAST"));
                        Gain.SetParam<int32>(TEXT("DeltaXP"), 100);
                        Gain.SetBool(TEXT("bInHardMode"), false);
                        SetObjBool(GM,TEXT("bRoundActive"),false);
                        Gain.Execute();
                        const int32 Level = Gain.GetParam<int32>(TEXT("NewLevel"));
                        Check(Level > 1 && GetObjProp<int32>(NotifyBridge, TEXT("LastNotifiedLiverLevel")) == Level,
                              TEXT("XP gain crossing a liver level delivers notification through the owning bridge"));
                        SetObjProp<int32>(NotifyBridge, TEXT("LastNotifiedLiverLevel"), 0);
                        Gain.SetParam<int32>(TEXT("DeltaXP"), 0);
                        Gain.Execute();
                        Check(GetObjProp<int32>(NotifyBridge, TEXT("LastNotifiedLiverLevel")) == 0,
                              TEXT("XP update without a level increase does not repeat the notification"));
                        FBPFuncCall Before(GM,TEXT("GetPlayerLiverXP"));Before.SetParam<FString>(TEXT("PlayerKey"),TEXT("ToastPlayer_TOAST"));Before.Execute();const int32 BeforeXP=Before.GetParam<int32>(TEXT("TotalXP"));
                        SetObjBool(GM,TEXT("bRoundActive"),true);Gain.SetParam<int32>(TEXT("DeltaXP"),100);Gain.Execute();
                        FBPFuncCall During(GM,TEXT("GetPlayerLiverXP"));During.SetParam<FString>(TEXT("PlayerKey"),TEXT("ToastPlayer_TOAST"));During.Execute();
                        Check(During.GetParam<int32>(TEXT("TotalXP"))==BeforeXP && GetObjProp<int32>(NotifyBridge,TEXT("LastNotifiedLiverLevel"))==0,TEXT("Active round queues XP without changing level or notifying"));
                        FBPFuncCall RoundEnd(GM,TEXT("HandleBattleRoundEnded"));RoundEnd.SetParam<int32>(TEXT("Outcome"),2);RoundEnd.SetParam<int32>(TEXT("WonLevel"),1);RoundEnd.Execute();
                        FBPFuncCall After(GM,TEXT("GetPlayerLiverXP"));After.SetParam<FString>(TEXT("PlayerKey"),TEXT("ToastPlayer_TOAST"));After.Execute();
                        Check(After.GetParam<int32>(TEXT("TotalXP"))==BeforeXP+100,TEXT("Round completion commits all pending player XP exactly once"));

                    }
                }
            }

            {
                FBPFuncCall DrinkDuration(Core,TEXT("GetFullDrinkSequenceDuration"));DrinkDuration.Execute();
                const float End=DrinkDuration.GetParam<float>(TEXT("DrinkEndDuration"));
                const float Total=DrinkDuration.GetParam<float>(TEXT("Duration"));
                Check(End>0.f && End<Total,TEXT("Drink speech starts after drinking and before the result reaction ends"));
            }
            if (FmCls) {
                AActor* Reaction = World->SpawnActor<AActor>(FmCls);
                Check(Reaction != nullptr, TEXT("Spawn complete reaction timeline fixture"));
                if (Reaction) {
                    SetObjBool(Reaction, TEXT("bCombatMode"), true);
                    SetObjProp<FName>(Reaction, TEXT("CurrentIdleRowName"), FName(TEXT("DA_FamAnim_Idle_A_00")));
                    FBPFuncCall Apply(Reaction, TEXT("ApplyClipByRowName"));
                    Apply.SetParam<FName>(TEXT("InRowName"), FName(TEXT("DA_FamAnim_Result_B_01")));
                    Apply.Execute();
                    const float Duration = GetObjProp<int32>(Reaction, TEXT("TotalFrames")) / GetObjProp<float>(Reaction, TEXT("CurrentFPS"));
                    FBPFuncCall Tick(Reaction, TEXT("ReceiveTick"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), Duration * 0.65f); Tick.Execute();
                    FBPFuncCall Idle(Reaction, TEXT("SetIdleClipSoft"));
                    Idle.SetParam<FName>(TEXT("NewIdleClip"), FName(TEXT("DA_FamAnim_Idle_A_00"))); Idle.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Result_B_01")),
                          TEXT("Soft idle request preserves the unfinished post-shot reaction"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), Duration * 0.40f); Tick.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Result_B_01")),
                          TEXT("Post-shot Result reaction holds beyond 1 short cycle until minimum reaction time (>=1.50s)"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), Duration + 0.05f); Tick.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Idle_A_00")),
                          TEXT("Post-shot reaction returns to idle at cycle boundary after minimum reaction hold"));
                    FBPFuncCall Sequence(Reaction, TEXT("Multicast_PlayCombatClipSeqEx"));
                    Sequence.SetParam<FName>(TEXT("FirstClip"), FName(TEXT("DA_FamAnim_Bow_A_01")));
                    Sequence.SetParam<FName>(TEXT("QueuedClip"), FName(TEXT("DA_FamAnim_Result_B_01")));
                    Sequence.SetParam<FName>(TEXT("QueuedClip2"), NAME_None);
                    Sequence.SetParam<FName>(TEXT("IdleFallback"), FName(TEXT("DA_FamAnim_Idle_A_00")));
                    Sequence.SetBool(TEXT("bHoldFinal"), true); Sequence.Execute();
                    const float FirstDuration = GetObjProp<int32>(Reaction, TEXT("TotalFrames")) / GetObjProp<float>(Reaction, TEXT("CurrentFPS"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), FirstDuration + 0.05f); Tick.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Result_B_01")),
                          TEXT("Holding the final pose does not freeze the first clip or skip its queued animation"));

                    // v24s8: Per-clip counter heights match user-calibrated 16-clip preview offsets (base 134.0)
                    auto CheckClipZ = [&](const TCHAR* ClipName, float ExpectedZ) {
                        FBPFuncCall AppZ(Reaction, TEXT("ApplyClipByRowName"));
                        AppZ.SetParam<FName>(TEXT("InRowName"), FName(ClipName));
                        AppZ.Execute();
                        USceneComponent* MeshComp = GetObjProp<USceneComponent*>(Reaction, TEXT("BillboardMesh"));
                        const float ActualZ = MeshComp ? MeshComp->GetRelativeLocation().Z : -1.0f;
                        Check(FMath::IsNearlyEqual(ActualZ, ExpectedZ, 0.05f),
                              FString::Printf(TEXT("v24s8 height %s = %.2f (exp %.2f)"), ClipName, ActualZ, ExpectedZ));
                    };
                    CheckClipZ(TEXT("DA_FamAnim_Result_A_01"), 125.5f);
                    CheckClipZ(TEXT("DA_FamAnim_Idle_C_01"), 143.5f);
                    CheckClipZ(TEXT("DA_FamAnim_Idle_C_02"), 127.7f);
                    CheckClipZ(TEXT("DA_FamAnim_Puke_00"), 131.5f);
                    CheckClipZ(TEXT("DA_FamAnim_Drink_Strong_C_00"), 138.5f);
                    CheckClipZ(TEXT("DA_FamAnim_Puke_02"), 134.0f);

                    // v24s8: ReleaseHoldAndSetIdle unsticks SuggestYes hold and switches straight to dance Idle_B_01
                    FBPFuncCall HoldSug(Reaction, TEXT("Multicast_PlayCombatClipSeqEx"));
                    HoldSug.SetParam<FName>(TEXT("FirstClip"), FName(TEXT("DA_FamAnim_Suggest_Yes_A_00")));
                    HoldSug.SetParam<FName>(TEXT("QueuedClip"), NAME_None);
                    HoldSug.SetParam<FName>(TEXT("QueuedClip2"), NAME_None);
                    HoldSug.SetParam<FName>(TEXT("IdleFallback"), FName(TEXT("DA_FamAnim_Idle_B_01")));
                    HoldSug.SetBool(TEXT("bHoldFinal"), true); HoldSug.Execute();
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), 0.50f); Tick.Execute();
                    Check(GetObjBool(Reaction, TEXT("bHoldLastFrame")) &&
                          GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Suggest_Yes_A_00")),
                          TEXT("v24s8: SuggestYes stays held until ReleaseHoldAndSetIdle"));
                    FBPFuncCall RelIdle(Reaction, TEXT("ReleaseHoldAndSetIdle"));
                    RelIdle.SetParam<FName>(TEXT("NewIdleClip"), FName(TEXT("DA_FamAnim_Idle_B_01")));
                    RelIdle.Execute();
                    Check(!GetObjBool(Reaction, TEXT("bHoldLastFrame")) &&
                          GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Idle_B_01")),
                          TEXT("v24s8: ReleaseHoldAndSetIdle clears hold and enters live Idle_B_01 dance"));

                    // v24s8: Puke_02 (1.0s) holds down-behind-counter frame for 2.5s with 0.96s sparks before rising to Idle_A_03
                    FBPFuncCall StartP2(Reaction, TEXT("StartNormalDefeatPuke"));
                    StartP2.SetParam<int32>(TEXT("WonLevel"), 3);
                    StartP2.SetParam<int32>(TEXT("WonRound"), 1);
                    StartP2.Execute();
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), 1.05f); Tick.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_Puke_02")) &&
                          GetObjBool(Reaction, TEXT("bPukeSparkSpawned")) &&
                          GetObjProp<float>(Reaction, TEXT("PukeHoldRemaining")) > 1.0f,
                          TEXT("v24s8: Puke_02 spawns sparks at 0.96s and holds last frame after 1.0s clip end"));
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), 2.60f); Tick.Execute();
                    Tick.SetParam<float>(TEXT("DeltaSeconds"), 0.10f); Tick.Execute();
                    Check(GetObjProp<FName>(Reaction, TEXT("CurrentClipRowName")) == FName(TEXT("DA_FamAnim_STANDBY_A_TYPEA_04")),
                          TEXT("v1.2: Puke_02 transitions to exhausted STANDBY_A_TYPEA_04 after 2.5s hold"));
                }
            }

            // v24s8: Original DGR battle dialogue pools (ComputeFemmePhase, PickBottleWaitLine, PickSuggestTrickLine, PickWinPukeLine)
            {
                FBPFuncCall Ph2_26(GM, TEXT("ComputeFemmePhase"));
                Ph2_26.SetParam<int32>(TEXT("Level"), 2); Ph2_26.SetParam<int32>(TEXT("Round"), 1); Ph2_26.SetParam<int32>(TEXT("FamAlcohol"), 26);
                Ph2_26.Execute();
                FBPFuncCall Ph2_27(GM, TEXT("ComputeFemmePhase"));
                Ph2_27.SetParam<int32>(TEXT("Level"), 2); Ph2_27.SetParam<int32>(TEXT("Round"), 1); Ph2_27.SetParam<int32>(TEXT("FamAlcohol"), 27);
                Ph2_27.Execute();
                FBPFuncCall Ph4(GM, TEXT("ComputeFemmePhase"));
                Ph4.SetParam<int32>(TEXT("Level"), 4); Ph4.SetParam<int32>(TEXT("Round"), 1); Ph4.SetParam<int32>(TEXT("FamAlcohol"), 0);
                Ph4.Execute();
                Check(Ph2_26.GetParam<int32>(TEXT("Phase")) == 1 &&
                      Ph2_27.GetParam<int32>(TEXT("Phase")) == 2 &&
                      Ph4.GetParam<int32>(TEXT("Phase")) == 4,
                      TEXT("v24s8: ComputeFemmePhase matches CT_MovieSource_Fam_V3 (L2:26->P1, L2:27->P2, L4->P4)"));

                FBPFuncCall SugTax(GM, TEXT("PickSuggestTrickLine"));
                SugTax.SetParam<int32>(TEXT("TrickA"), 19); SugTax.SetParam<int32>(TEXT("TrickB"), 0);
                SugTax.Execute();
                const FString TaxLine = SugTax.GetParam<FName>(TEXT("LocRowName")).ToString();
                Check(TaxLine == TEXT("BATTLE_F-TRICK_TAX_000") || TaxLine == TEXT("BATTLE_F-TRICK_TAX_010"),
                      FString::Printf(TEXT("v24s8: PickSuggestTrickLine(19) selects TAX pool (got '%s')"), *TaxLine));

                FBPFuncCall BwL2(GM, TEXT("PickBottleWaitLine"));
                BwL2.SetParam<int32>(TEXT("Level"), 2); BwL2.SetParam<int32>(TEXT("Phase"), 2);
                BwL2.SetParam<int32>(TEXT("FamAlcohol"), 28); BwL2.SetParam<int32>(TEXT("FamAlcoholMax"), 36);
                BwL2.Execute();
                const FString BwStr = BwL2.GetParam<FName>(TEXT("LocRowName")).ToString();
                Check(BwStr.StartsWith(TEXT("BATTLE_BOTTLE_PHASE020_")),
                      FString::Printf(TEXT("v24s8: PickBottleWaitLine(L2,P2) uses PHASE020 pool (got '%s')"), *BwStr));
            }

            UClass* ChoiceHUDClass = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
            Check(ChoiceHUDClass != nullptr, TEXT("Load HUD for deferred confirmation input checks"));
            if (ChoiceHUDClass) {
                UUserWidget* ChoiceHUD = NewObject<UUserWidget>(World, ChoiceHUDClass);
                Check(ChoiceHUD && ChoiceHUD->Initialize(), TEXT("Initialize deferred confirmation input fixture"));
                if (ChoiceHUD) {
                    SetObjProp<int32>(ChoiceHUD, TEXT("ActiveChoiceMode"), 1);
                    SetObjBool(ChoiceHUD, TEXT("bHandRightEnabled"), true);
                    SetObjBool(ChoiceHUD, TEXT("bLastVisible"), true);
                    SetObjBool(ChoiceHUD, TEXT("bConfirmStopOpen"), true);
                    FBPFuncCall Click(ChoiceHUD, TEXT("HandleHandRightClicked")); Click.Execute();
                    Check(GetObjBool(ChoiceHUD, TEXT("bHandChoicePending")) && GetObjBool(ChoiceHUD, TEXT("bConfirmStopOpen")),
                          TEXT("Confirmation click keeps the menu action pending while the entire gesture plays"));
                    FBPFuncCall Hover(ChoiceHUD, TEXT("HandleHandRightUnhovered")); Hover.Execute();
                    Check(GetObjBool(ChoiceHUD, TEXT("bHandChoicePending")), TEXT("Leaving the hand during confirmation cannot cancel its gesture"));
                    FBPFuncCall Finish(ChoiceHUD, TEXT("FinishHandRightChoice")); Finish.Execute();
                    Check(!GetObjBool(ChoiceHUD, TEXT("bHandChoicePending")) && !GetObjBool(ChoiceHUD, TEXT("bConfirmStopOpen")),
                          TEXT("Completing the confirmation gesture commits the pending menu action"));
                }
            }

            {
                auto* HoldClass=LoadObject<UClass>(nullptr,TEXT("/Game/UI/MainOnscreenHUD/HUD_Hold_Activation.HUD_Hold_Activation_C"));
                auto* CountFn=HoldClass?HoldClass->FindFunctionByName(TEXT("SetCountDown")):nullptr;
                auto* Finished=CountFn?CountFn->FindPropertyByName(TEXT("Finished")):nullptr;
                Check(CountFn && Finished && Finished->HasAnyPropertyFlags(CPF_OutParm),TEXT("Vanilla countdown adapter preserves Finished output ABI"));
            }
            // Bug #2: W_DGR_LevelUpToast + Client_NotifyLiverLevelUp
            Check(ToastCls != nullptr &&
                  ToastCls->FindPropertyByName(TEXT("Line0")) != nullptr &&
                  ToastCls->FindPropertyByName(TEXT("Line5")) != nullptr &&
                  BrCls != nullptr && BrCls->FindFunctionByName(TEXT("Client_NotifyLiverLevelUp")) != nullptr,
                  TEXT("v24s3 Bug #2: W_DGR_LevelUpToast has Line0..Line5 and Bridge has Client_NotifyLiverLevelUp"));
            if (ToastCls) {
                UUserWidget* Toast = NewObject<UUserWidget>(World, ToastCls);
                Check(Toast && Toast->Initialize(), TEXT("Initialize level-up notification widget"));
                if (Toast) {
                    FBPFuncCall Show(Toast, TEXT("ShowLevelUpToast"));
                    Show.SetParam<int32>(TEXT("OldLevel"), 1);
                    Show.SetParam<int32>(TEXT("NewLevel"), 2);
                    Show.SetParam<int32>(TEXT("OldAlcMax"), 15);
                    Show.SetParam<int32>(TEXT("NewAlcMax"), 16);
                    Show.Execute();
                    Check(GetObjProp<bool>(Toast, TEXT("bToastActive")) &&
                          GetObjProp<int32>(Toast, TEXT("ActiveLineCount")) == 2,
                          TEXT("Level-up notification shows header and changed alcohol limit"));
                    const float ToastDuration = GetObjProp<float>(Toast, TEXT("TotalDuration"));
                    FBPFuncCall TickToast(Toast, TEXT("Tick"));
                    TickToast.SetParam<float>(TEXT("InDeltaTime"), ToastDuration - 0.1f);
                    TickToast.Execute();
                    Check(GetObjProp<bool>(Toast, TEXT("bToastActive")), TEXT("Level-up notification remains active through fade-out"));
                    TickToast.SetParam<float>(TEXT("InDeltaTime"), 0.2f);
                    TickToast.Execute();
                    Check(!GetObjProp<bool>(Toast, TEXT("bToastActive")), TEXT("Level-up notification hides at the end of its full duration"));
                }
            }

            // Bug #5: Draw offer RPCs on GM & Bridge
            Check(GMClass->FindFunctionByName(TEXT("Server_HandleDrawRestartRound")) != nullptr &&
                  GMClass->FindFunctionByName(TEXT("Server_HandleDrawContinueLater")) != nullptr &&
                  BrCls != nullptr &&
                  BrCls->FindFunctionByName(TEXT("Server_DrawRestartRound")) != nullptr &&
                  BrCls->FindFunctionByName(TEXT("Server_DrawContinueLater")) != nullptr,
                  TEXT("v24s3 Bug #5: DrawRestartRound / DrawContinueLater exist on GM & Bridge"));

            // Bug #6: VFX controller tracks ActiveAudioComp and exposes Multicast_ClearShotVFX
            Check(VfxCls != nullptr &&
                  VfxCls->FindPropertyByName(TEXT("ActiveAudioComp")) != nullptr &&
                  VfxCls->FindFunctionByName(TEXT("Multicast_ClearShotVFX")) != nullptr,
                  TEXT("v24s3 Bug #6: DrinkVFXController has ActiveAudioComp & Multicast_ClearShotVFX"));

            // Bug #7: CalcSyncedCurrentAlcohol(99, 15) == 14; SyncDGRAlcohol preserves base max; SetDGRBaseAlcoholMax updates it
            if (IntCls) {
                UObject* IntObj = NewObject<UObject>(GetTransientPackage(), IntCls);
                if (IntObj) {
                    FBPFuncCall Calc99(IntObj, TEXT("CalcSyncedCurrentAlcohol"));
                    FStructProperty* IntoxProp = FindFProperty<FStructProperty>(IntCls, TEXT("IntoxicationPercent"));
                    FByteProperty* TargetPct = IntoxProp ? FindFProperty<FByteProperty>(IntoxProp->Struct, TEXT("TargetPercent")) : nullptr;
                    Check(TargetPct != nullptr, TEXT("IntoxicationPercent.TargetPercent is available for real sync input"));
                    if (TargetPct) {
                        TargetPct->SetPropertyValue_InContainer(IntoxProp->ContainerPtrToValuePtr<void>(IntObj), 99);
                    }
                    Calc99.SetParam<int32>(TEXT("AlcoholMax"), 15);
                    Calc99.Execute();
                    SetObjProp<int32>(IntObj, TEXT("DGRPlayerAlcoholMax"), 15);
                    FBPFuncCall SyncPen(IntObj, TEXT("SyncDGRAlcohol"));
                    SyncPen.SetParam<int32>(TEXT("CurrentAlcohol"), 5);
                    SyncPen.SetParam<int32>(TEXT("AlcoholMax"), 10);
                    SyncPen.SetBool(TEXT("bIsBust"), false);
                    SyncPen.Execute();
                    const int32 BaseAfterSync = GetObjProp<int32>(IntObj, TEXT("DGRPlayerAlcoholMax"), -1);
                    FBPFuncCall SetBase(IntObj, TEXT("SetDGRBaseAlcoholMax"));
                    SetBase.SetParam<int32>(TEXT("BaseAlcoholMax"), 20);
                    SetBase.Execute();
                    const int32 BaseAfterSet = GetObjProp<int32>(IntObj, TEXT("DGRPlayerAlcoholMax"), -1);
                    Check(Calc99.GetParam<int32>(TEXT("CurrentAlcohol")) == 14 && BaseAfterSync == 15 && BaseAfterSet == 20,
                          FString::Printf(TEXT("v24s3 Bug #7: Calc99=%d (exp 14) BaseAfterSync=%d (exp 15) BaseAfterSet=%d (exp 20)"),
                                          Calc99.GetParam<int32>(TEXT("CurrentAlcohol")), BaseAfterSync, BaseAfterSet));
                }
            }

            // === v0.24.0-snap.9 regressions (Items 1..7) ===
            // Item 1: W_DGR_BarMenuPanel wide horizontal layout
            if (UClass* BarMenu9 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"))) {
                UUserWidget* BM9 = NewObject<UUserWidget>(World, BarMenu9);
                if (BM9 && BM9->Initialize()) {
                    Check(BM9->WidgetTree &&
                          BM9->WidgetTree->FindWidget(TEXT("HeaderRow")) != nullptr &&
                          BM9->WidgetTree->FindWidget(TEXT("ButtonsRow")) != nullptr &&
                          BM9->WidgetTree->FindWidget(TEXT("MetaStatsRow")) != nullptr,
                          TEXT("v24s9 Item 1: W_DGR_BarMenuPanel has horizontal HeaderRow, ButtonsRow, MetaStatsRow"));
                }
            }
            // Item 2: BATTLE_TRICK_CHECK_020 RU is not all-caps "ПОЖАР"
            if (UClass* Loc9 = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"))) {
                FBPFuncCall GetFire(Loc9->GetDefaultObject(), TEXT("GetBattleOrBarText"));
                GetFire.SetParam<FName>(TEXT("RowName"), FName(TEXT("BATTLE_TRICK_CHECK_020")));
                GetFire.SetParam<FString>(TEXT("CultureOverride"), TEXT("ru"));
                GetFire.Execute();
                const FString FireRu = GetFire.GetParam<FString>(TEXT("LocalizedText"));
                Check(FireRu == TEXT("Огонь."),
                      FString::Printf(TEXT("v24s9 Item 2: BATTLE_TRICK_CHECK_020 RU='%s' (expected 'Огонь.')"), *FireRu));
            }
            // v24s15 Item 4: Real 3D Left-Hand Card Fan on ITM_DGR_ShotGlass_Item (1P UFirstPersonStaticMeshComponent + 3P UStaticMeshComponent, real depth test!)
            Check(BrCls && BrCls->FindPropertyByName(TEXT("RepTrickUseCoinCost")) != nullptr,
                  TEXT("v24s15: BP_DGR_PlayerBridge declares RepTrickUseCoinCost"));
            UMaterial* CardMat15 = LoadObject<UMaterial>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_CardMesh.M_DGR_CardMesh"));
            Check(CardMat15 != nullptr && CardMat15->BlendMode == BLEND_Masked && !CardMat15->bDisableDepthTest,
                  TEXT("v24s15 Item 4: M_DGR_CardMesh is Masked with bDisableDepthTest=false (thumb occludes lower front of fan)"));
            UClass* Shot15Cls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.ITM_DGR_ShotGlass_Item_C"));
            Check(Shot15Cls != nullptr, TEXT("v24s15 Item 4: Loaded ITM_DGR_ShotGlass_Item_C"));
            if (Shot15Cls) {
                Check(Shot15Cls->FindFunctionByName(TEXT("RefreshHandCards")) != nullptr &&
                      Shot15Cls->FindFunctionByName(TEXT("UpdateCardFanHighlights")) != nullptr &&
                      Shot15Cls->FindFunctionByName(TEXT("TriggerCardLaunch")) != nullptr &&
                      Shot15Cls->FindFunctionByName(TEXT("SetCardFanForceHidden")) != nullptr &&
                      Shot15Cls->FindFunctionByName(TEXT("SetCardDiscardMask")) != nullptr &&
                      Shot15Cls->FindPropertyByName(TEXT("bCardFanForceHidden")) != nullptr &&
                      Shot15Cls->FindPropertyByName(TEXT("CardFanRevealAlpha")) != nullptr,
                      TEXT("v24s15 Item 4: ITM_DGR_ShotGlass_Item declares full 1P/3P left-hand card fan API"));
                FActorSpawnParameters SP15;
                SP15.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if (AActor* ShotA = World->SpawnActor<AActor>(Shot15Cls, FVector::ZeroVector, FRotator::ZeroRotator, SP15)) {
                    USceneComponent* FPRoot = nullptr;
                    USceneComponent* TPRoot = nullptr;
                    USceneComponent* FP0 = nullptr;
                    USceneComponent* FP1 = nullptr;
                    USceneComponent* TP0 = nullptr;
                    USceneComponent* TP1 = nullptr;
                    int32 FPCount = 0, TPCount = 0;
                    for (UActorComponent* AC : ShotA->GetComponents()) {
                        if (!AC) continue;
                        const FString N = AC->GetName();
                        if (N.Contains(TEXT("FPCardFanRoot"))) FPRoot = Cast<USceneComponent>(AC);
                        else if (N.Contains(TEXT("TPCardFanRoot"))) TPRoot = Cast<USceneComponent>(AC);
                        else if (N.StartsWith(TEXT("FPCard"))) {
                            ++FPCount;
                            if (N == TEXT("FPCard0")) FP0 = Cast<USceneComponent>(AC);
                            else if (N == TEXT("FPCard1")) FP1 = Cast<USceneComponent>(AC);
                        } else if (N.StartsWith(TEXT("TPCard"))) {
                            ++TPCount;
                            if (N == TEXT("TPCard0")) TP0 = Cast<USceneComponent>(AC);
                            else if (N == TEXT("TPCard1")) TP1 = Cast<USceneComponent>(AC);
                        }
                    }
                    Check(FPRoot != nullptr && TPRoot != nullptr && FPCount == 10 && TPCount == 10,
                          FString::Printf(TEXT("v24s15 Item 4: ITM_DGR_ShotGlass_Item has FPCard0..9 (%d) & TPCard0..9 (%d)"), FPCount, TPCount));
                    if (FP0 && FP1 && TP0 && TP1) {
                        UPrimitiveComponent* FP0P = Cast<UPrimitiveComponent>(FP0);
                        UPrimitiveComponent* TP0P = Cast<UPrimitiveComponent>(TP0);
                        Check(FP0P && FP0P->bOnlyOwnerSee && !FP0P->bOwnerNoSee && TP0P && !TP0P->bOnlyOwnerSee && TP0P->bOwnerNoSee,
                              TEXT("v24s15 Item 4: FPCard0 is OnlyOwnerSee and TPCard0 is OwnerNoSee (3P multiplayer visible!)"));
                        // Tick fan open with 2 cards (AttachedCharacter simulated via transient concrete APlayerCharacter subclass so ShowFan=true)
                        UBlueprint* DummyCharBP15 = FKismetEditorUtilities::CreateBlueprint(
                            APlayerCharacter::StaticClass(), GetTransientPackage(), TEXT("BP_DGR_VerifyCardFanChar15"),
                            BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
                        if (DummyCharBP15) FKismetEditorUtilities::CompileBlueprint(DummyCharBP15);
                        UClass* DummyCharCls15 = DummyCharBP15 ? DummyCharBP15->GeneratedClass.Get() : nullptr;
                        APlayerCharacter* DummyChar = DummyCharCls15
                            ? World->SpawnActor<APlayerCharacter>(DummyCharCls15, FVector::ZeroVector, FRotator::ZeroRotator, SP15)
                            : nullptr;
                        Check(DummyChar != nullptr, TEXT("v24s15 Item 4: Spawn transient APlayerCharacter for card fan tick verification"));
                        if (DummyChar) {
                            SetObjProp<UObject*>(ShotA, TEXT("AttachedCharacter"), DummyChar);
                            SetObjBool(ShotA, TEXT("FanHasSeated"), true);
                            SetObjProp<int32>(ShotA, TEXT("FanBattlePhase"), 3);
                            SetObjProp<int32>(ShotA, TEXT("FanHandCount"), 2);
                            SetObjProp<float>(ShotA, TEXT("CardFanRevealAlpha"), 1.0f);
                            FBPFuncCall TickFan(ShotA, TEXT("ReceiveTick"));
                            TickFan.SetParam<float>(TEXT("DeltaSeconds"), 0.016f);
                            TickFan.Execute();
                            const FVector L0 = FP0->GetRelativeLocation();
                            const FVector L1 = FP1->GetRelativeLocation();
                            const FRotator R0 = FP0->GetRelativeRotation();
                            const FRotator R1 = FP1->GetRelativeRotation();
                            const FVector T0 = TP0->GetRelativeLocation();
                            // Inside FPCardFanRoot (+X=Right, +Y=Down, +Z=Front): Card0 left (X<0, Yaw<0), Card1 right (X>0, Yaw>0)
                            Check(L0.X < -1.0f && L1.X > 1.0f && R0.Yaw < -2.0f && R1.Yaw > 2.0f &&
                                  L0.Equals(T0, 0.05f),
                                  FString::Printf(TEXT("v24s15 Item 4: In-hand \\/ fan synced FP==TP (L0.X=%.2f R0.Yaw=%.2f L1.X=%.2f R1.Yaw=%.2f)"),
                                                  L0.X, R0.Yaw, L1.X, R1.Yaw));
                            const float OpenY0 = L0.Y;
                            FBPFuncCall HideFan(ShotA, TEXT("SetCardFanForceHidden"));
                            HideFan.SetBool(TEXT("bHidden"), true);
                            HideFan.Execute();
                            for (int32 s = 0; s < 5; ++s) {
                                FBPFuncCall TStep(ShotA, TEXT("ReceiveTick"));
                                TStep.SetParam<float>(TEXT("DeltaSeconds"), 0.04f);
                                TStep.Execute();
                            }
                            const float RetractAlpha = GetObjProp<float>(ShotA, TEXT("CardFanRevealAlpha"), 1.0f);
                            const float RetY0 = FP0->GetRelativeLocation().Y;
                            Check(RetractAlpha < 0.25f && (RetY0 - OpenY0) > 8.0f,
                                  FString::Printf(TEXT("v24s15 Item 4: Force-hide retracts fan into left wrist (+Y) (alpha=%.2f dY=%.2f)"),
                                                  RetractAlpha, RetY0 - OpenY0));
                            DummyChar->Destroy();
                        }
                    }
                }
            }
            if (UClass* Hud10 = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"))) {
                Check(Hud10->FindFunctionByName(TEXT("PlayRightHandSnapConfirm")) != nullptr,
                      TEXT("v24s10: W_DGR_PlayerHUD declares PlayRightHandSnapConfirm for pre-snap card hide"));
            }
            // Item 5: Iron Will wrapper vars + CancelCountDown(HideCountDown) ABI + reset on hide
            if (UClass* IW9Cls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_IronWillHUD.W_DGR_IronWillHUD_C"))) {
                Check(IW9Cls->FindPropertyByName(TEXT("LocalHoldElapsed")) != nullptr &&
                      IW9Cls->FindPropertyByName(TEXT("bWasHolding")) != nullptr &&
                      IW9Cls->FindPropertyByName(TEXT("bActivationSent")) != nullptr,
                      TEXT("v24s9 Item 5: W_DGR_IronWillHUD has LocalHoldElapsed, bWasHolding, bActivationSent"));
                if (UUserWidget* IW9 = NewObject<UUserWidget>(World, IW9Cls)) {
                    if (IW9->Initialize()) {
                        SetObjBool(IW9, TEXT("bActivationSent"), true);
                        SetObjProp<float>(IW9, TEXT("LocalHoldElapsed"), 0.4f);
                        FBPFuncCall HideIW(IW9, TEXT("RefreshIronWillState"));
                        HideIW.SetBool(TEXT("bInVisible"), false);
                        HideIW.SetParam<int32>(TEXT("InRemainingLP"), 1);
                        HideIW.SetBool(TEXT("bWipeActive"), false);
                        HideIW.SetParam<float>(TEXT("InWipeRemaining"), 0.0f);
                        HideIW.Execute();
                        Check(!GetObjProp<bool>(IW9, TEXT("bActivationSent")) &&
                              FMath::IsNearlyZero(GetObjProp<float>(IW9, TEXT("LocalHoldElapsed"))),
                              TEXT("v24s9 Item 5: RefreshIronWillState(false) resets hold latch & timer"));
                    }
                }
            }
            if (UClass* NativeHoldCls = LoadClass<UObject>(nullptr, TEXT("/Game/UI/MainOnscreenHUD/HUD_Hold_Activation.HUD_Hold_Activation_C"))) {
                UFunction* CancelFn = NativeHoldCls->FindFunctionByName(TEXT("CancelCountDown"));
                Check(CancelFn && CancelFn->FindPropertyByName(TEXT("HideCountDown")) != nullptr,
                      TEXT("v24s9 Item 5: HUD_Hold_Activation::CancelCountDown has HideCountDown ABI param"));
            }

            // v0.24.0-snap.11 checks: Native DRG subtitles, Femme voice & BGM SoundClass/volume, Jukebox dancing restore, Intox IgnoreMovement restore, SFX SoundClass
            {
                FActorSpawnParameters SP11;
                SP11.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

                // 1. Femme VoiceAudio: SpeakDwarf + SpeakAttenation + bOverrideAttenuation=false + VolumeMultiplier=1.0
                if (UClass* Fem11Cls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"))) {
                    if (AActor* Fem11 = World->SpawnActor<AActor>(Fem11Cls, FVector::ZeroVector, FRotator::ZeroRotator, SP11)) {
                        UAudioComponent* VoiceAC = nullptr;
                        for (UActorComponent* C : Fem11->GetComponents()) {
                            if (C && C->GetName().Contains(TEXT("VoiceAudio"))) VoiceAC = Cast<UAudioComponent>(C);
                        }
                        const FString ScName = (VoiceAC && VoiceAC->SoundClassOverride) ? VoiceAC->SoundClassOverride->GetName() : TEXT("None");
                        const FString AttName = (VoiceAC && VoiceAC->AttenuationSettings) ? VoiceAC->AttenuationSettings->GetName() : TEXT("None");
                        Check(VoiceAC != nullptr && ScName == TEXT("SpeakDwarf") && AttName == TEXT("SpeakAttenation") &&
                              !VoiceAC->bOverrideAttenuation && FMath::IsNearlyEqual(VoiceAC->VolumeMultiplier, 1.0f, 0.001f),
                              FString::Printf(TEXT("v24s11 Item 2: Femme VoiceAudio SC=%s Att=%s Ovr=%d Vol=%.2f"),
                                              *ScName, *AttName, (VoiceAC && VoiceAC->bOverrideAttenuation) ? 1 : 0,
                                              VoiceAC ? VoiceAC->VolumeMultiplier : -1.0f));
                    }
                }

                // 2. JukeboxController BgmAudioA/B: Music SoundClass (Music slider!), Vol=1.0, NaturalSound 500 + DanceSphere overlap restore
                if (UClass* JbCtrl11Cls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"))) {
                    if (AActor* JbCtrl11 = World->SpawnActor<AActor>(JbCtrl11Cls, FVector::ZeroVector, FRotator::ZeroRotator, SP11)) {
                        UAudioComponent* BgmA = nullptr;
                        UAudioComponent* BgmB = nullptr;
                        for (UActorComponent* C : JbCtrl11->GetComponents()) {
                            if (!C) continue;
                            if (C->GetName().Contains(TEXT("BgmAudioA"))) BgmA = Cast<UAudioComponent>(C);
                            else if (C->GetName().Contains(TEXT("BgmAudioB"))) BgmB = Cast<UAudioComponent>(C);
                        }
                        const FString ScA = (BgmA && BgmA->SoundClassOverride) ? BgmA->SoundClassOverride->GetName() : TEXT("None");
                        const FString ScB = (BgmB && BgmB->SoundClassOverride) ? BgmB->SoundClassOverride->GetName() : TEXT("None");
                        Check(BgmA && BgmB && ScA == TEXT("Music_JukeBox") && ScB == TEXT("Music_JukeBox") &&
                              JbCtrl11Cls->FindFunctionByName(TEXT("ApplyMusicSliderVolume")) != nullptr &&
                              JbCtrl11Cls->FindFunctionByName(TEXT("HandleAudioSettingsChanged")) != nullptr &&
                              FMath::IsNearlyEqual(BgmA->VolumeMultiplier, 5.0f, 0.05f) &&
                              FMath::IsNearlyEqual(BgmB->VolumeMultiplier, 5.0f, 0.05f) &&
                              BgmA->AttenuationOverrides.DistanceAlgorithm == EAttenuationDistanceModel::Logarithmic &&
                              FMath::IsNearlyEqual(BgmA->AttenuationOverrides.AttenuationShapeExtents.X, 1600.0f, 1.0f) &&
                              !BgmA->AttenuationOverrides.bAttenuateWithLPF,
                              FString::Printf(TEXT("v24s13 Item 1: BgmAudio SC=%s/%s Vol=%.2f/%.2f Rad=%.1f LPF=%d + ApplyMusicSliderVolume"),
                                              *ScA, *ScB, BgmA ? BgmA->VolumeMultiplier : -1.0f, BgmB ? BgmB->VolumeMultiplier : -1.0f,
                                              BgmA ? BgmA->AttenuationOverrides.AttenuationShapeExtents.X : -1.0f,
                                              BgmA && BgmA->AttenuationOverrides.bAttenuateWithLPF ? 1 : 0));

                        // Test ApplyVanillaJukeboxLock(true) -> (false) while silent restores DanceSphere overlap generation!
                        if (UClass* VanJbCls = LoadClass<AActor>(nullptr, TEXT("/Game/Art/Environments/ShipTesting/BP_JukeBox.BP_JukeBox_C"))) {
                            if (AActor* VanJb = World->SpawnActor<AActor>(VanJbCls, FVector::ZeroVector, FRotator::ZeroRotator, SP11)) {
                                UInstantUsable* IU = NewObject<UInstantUsable>(VanJb, TEXT("TestIU"));
                                USphereComponent* DS = NewObject<USphereComponent>(VanJb, TEXT("TestDS"));
                                UAudioComponent* JCue = NewObject<UAudioComponent>(VanJb, TEXT("TestCue"));
                                DS->SetGenerateOverlapEvents(true);
                                DS->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                                SetObjProp<UObject*>(VanJb, TEXT("InstantUsable"), IU);
                                SetObjProp<UObject*>(VanJb, TEXT("DanceSphere"), DS);
                                SetObjProp<UObject*>(VanJb, TEXT("JukeBox_Random_Cue"), JCue);
                                SetObjProp<int32>(VanJb, TEXT("MusicIndex"), -1);
                                SetObjProp<UObject*>(JbCtrl11, TEXT("VanillaJukebox"), VanJb);

                                FBPFuncCall LockOn(JbCtrl11, TEXT("ApplyVanillaJukeboxLock"));
                                LockOn.SetBool(TEXT("bLock"), true);
                                LockOn.Execute();
                                const bool bLockedOff = !DS->GetGenerateOverlapEvents() &&
                                                        DS->GetCollisionEnabled() == ECollisionEnabled::NoCollision;

                                FBPFuncCall LockOff(JbCtrl11, TEXT("ApplyVanillaJukeboxLock"));
                                LockOff.SetBool(TEXT("bLock"), false);
                                LockOff.Execute();
                                const bool bUnlockedOverlap = DS->GetGenerateOverlapEvents() &&
                                                              DS->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
                                Check(bLockedOff && bUnlockedOverlap,
                                      FString::Printf(TEXT("v24s11 Item 4: Jukebox unlock restores DanceSphere overlap generation while silent (lockedOff=%d unlockedOverlap=%d)"),
                                                      bLockedOff ? 1 : 0, bUnlockedOverlap ? 1 : 0));
                            }
                        }
                    }
                }

                // 3. GameManager native subtitles + CombatSfxAudioA/B SFX SoundClass
                if (UClass* GM11Cls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"))) {
                    Check(GM11Cls->FindFunctionByName(TEXT("DispatchNativeFemmeSubtitle")) != nullptr &&
                          GM11Cls->FindFunctionByName(TEXT("ClearNativeFemmeSubtitle")) != nullptr,
                          TEXT("v24s11 Item 1: BP_DGR_GameManager declares DispatchNativeFemmeSubtitle & ClearNativeFemmeSubtitle"));
                    if (AActor* GM11 = World->SpawnActor<AActor>(GM11Cls, FVector::ZeroVector, FRotator::ZeroRotator, SP11)) {
                        UAudioComponent* SfxA = nullptr;
                        UAudioComponent* SfxB = nullptr;
                        for (UActorComponent* C : GM11->GetComponents()) {
                            if (!C) continue;
                            if (C->GetName().Contains(TEXT("CombatSfxAudioA"))) SfxA = Cast<UAudioComponent>(C);
                            else if (C->GetName().Contains(TEXT("CombatSfxAudioB"))) SfxB = Cast<UAudioComponent>(C);
                        }
                        const FString ScSA = (SfxA && SfxA->SoundClassOverride) ? SfxA->SoundClassOverride->GetName() : TEXT("None");
                        const FString ScSB = (SfxB && SfxB->SoundClassOverride) ? SfxB->SoundClassOverride->GetName() : TEXT("None");
                        Check(SfxA && SfxB && ScSA == TEXT("SFX") && ScSB == TEXT("SFX") &&
                              FMath::IsNearlyEqual(SfxA->VolumeMultiplier, 2.0f, 0.05f) &&
                              SfxA->bOverrideAttenuation &&
                              FMath::IsNearlyEqual(SfxA->AttenuationOverrides.AttenuationShapeExtents.X, 1200.0f, 1.0f) &&
                              !SfxA->AttenuationOverrides.bAttenuateWithLPF,
                              FString::Printf(TEXT("v24s15 Item 5: GM CombatSfxAudioA/B SC=%s/%s Vol=%.2f Rad=%.1f LPF=%d"),
                                              *ScSA, *ScSB, SfxA ? SfxA->VolumeMultiplier : -1.0f,
                                              SfxA ? SfxA->AttenuationOverrides.AttenuationShapeExtents.X : -1.0f,
                                              SfxA && SfxA->AttenuationOverrides.bAttenuateWithLPF ? 1 : 0));
                        if (USoundBase* LvlSe = LoadObject<USoundBase>(nullptr, TEXT("/Game/DGR_Mod/Audio/SE/SW_DGR_LevelUp.SW_DGR_LevelUp"))) {
                            const FString SeSc = LvlSe->SoundClassObject ? LvlSe->SoundClassObject->GetName() : TEXT("None");
                            Check(SeSc == TEXT("SFX"),
                                  FString::Printf(TEXT("v24s11 Audit: SW_DGR_LevelUp SoundClassObject=%s (expected SFX)"), *SeSc));
                        }

                        // Safe headless invocation (zero Accessed None, and legacy custom SubtitlesWidget stays null!)
                        FBPFuncCall DispSub(GM11, TEXT("DispatchNativeFemmeSubtitle"));
                        DispSub.SetParam<FString>(TEXT("InSpeaker"), FString(TEXT("Фамм")));
                        DispSub.SetParam<FString>(TEXT("InText"), FString(TEXT("Тест субтитров")));
                        DispSub.SetParam<float>(TEXT("InDuration"), 3.0f);
                        DispSub.Execute();
                        FBPFuncCall ClrSub(GM11, TEXT("ClearNativeFemmeSubtitle"));
                        ClrSub.Execute();
                        Check(GM11->GetClass()->FindPropertyByName(TEXT("SubtitlesWidget")) == nullptr,
                              TEXT("v24s11 Item 1: Legacy custom SubtitlesWidget property removed from GameManager"));
                    }
                }
                if (UClass* HUDSubCls = LoadClass<UObject>(nullptr, TEXT("/Game/UI/MainOnscreenHUD/Subtitles/HUD_Subtitles.HUD_Subtitles_C"))) {
                    Check(HUDSubCls->FindPropertyByName(TEXT("SubtitleShout")) != nullptr &&
                          HUDSubCls->FindFunctionByName(TEXT("OnSubtitleShoutStart")) != nullptr,
                          TEXT("v24s11 Item 1: Vanilla HUD_Subtitles stub has SubtitleShout & OnSubtitleShoutStart"));
                }
                if (UClass* UISubCls = LoadClass<UObject>(nullptr, TEXT("/Game/UI/MainOnscreenHUD/Subtitles/UI_Subtitle.UI_Subtitle_C"))) {
                    Check(UISubCls->FindPropertyByName(TEXT("SubtitleSender")) != nullptr &&
                          UISubCls->FindPropertyByName(TEXT("SubtitleText")) != nullptr &&
                          UISubCls->FindFunctionByName(TEXT("ShoutStart")) != nullptr,
                          TEXT("v24s11 Item 1: Vanilla UI_Subtitle stub has SubtitleSender, SubtitleText & ShoutStart"));
                }

                // 4. Audit fix: BP_IntoxicationComponent::OnRep_bAtDGRCounter(false) restores IgnoreMovement=false
                if (UClass* Intox11Cls = LoadClass<UActorComponent>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"))) {
                    if (AActor* Host11 = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP11)) {
                        if (UActorComponent* IC11 = NewObject<UActorComponent>(Host11, Intox11Cls)) {
                            SetObjBool(IC11, TEXT("bAtDGRCounter"), true);
                            FBPFuncCall RepOn(IC11, TEXT("OnRep_bAtDGRCounter"));
                            RepOn.Execute();
                            const bool bIgnOn = GetObjProp<bool>(IC11, TEXT("IgnoreMovement"), false);
                            SetObjBool(IC11, TEXT("bAtDGRCounter"), false);
                            FBPFuncCall RepOff(IC11, TEXT("OnRep_bAtDGRCounter"));
                            RepOff.Execute();
                            const bool bIgnOff = GetObjProp<bool>(IC11, TEXT("IgnoreMovement"), true);
                            Check(bIgnOn && !bIgnOff,
                                  FString::Printf(TEXT("v24s11 Audit: OnRep_bAtDGRCounter restores IgnoreMovement (atCounter=%d offCounter=%d)"),
                                                  bIgnOn ? 1 : 0, bIgnOff ? 1 : 0));
                        }
                    }
                }

                // 5. v24s15: Separate top-center FemmeNativeSubtitle + bottom-center DwarfNativeSubtitle (direct CommunicationComponent binding),
                //    bLastHandHasCards, bNoGestureLock, 512px FamTrickBanner, LeftHand_Cards montage, LastVoiceDuration, and seamless subtitle resume API
                if (UClass* Hud15Cls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"))) {
                    Check(Hud15Cls->FindPropertyByName(TEXT("NativeHUDSubtitles")) == nullptr &&
                          Hud15Cls->FindPropertyByName(TEXT("FemmeNativeSubtitle")) != nullptr &&
                          Hud15Cls->FindPropertyByName(TEXT("RoundVanillaHUDSubtitles")) != nullptr &&
                          Hud15Cls->FindPropertyByName(TEXT("bLastHandHasCards")) != nullptr &&
                          Hud15Cls->FindFunctionByName(TEXT("SyncShotGlassCardHighlights")) != nullptr &&
                          Hud15Cls->FindPropertyByName(TEXT("bNoGestureLock")) != nullptr,
                          TEXT("v1.0.0 #5: W_DGR_PlayerHUD has top FemmeNativeSubtitle + vanilla RoundVanillaHUDSubtitles & bLastHandHasCards"));
                }
                if (UClass* GM14Cls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"))) {
                    Check(GM14Cls->FindFunctionByName(TEXT("ResumeActiveFemmeSubtitle")) != nullptr &&
                          GM14Cls->FindFunctionByName(TEXT("ScheduleResumeFemmeSubtitle")) != nullptr &&
                          GM14Cls->FindPropertyByName(TEXT("ActiveFemmeSubEndTime")) != nullptr &&
                          GM14Cls->FindPropertyByName(TEXT("ActiveFemmeSubText")) != nullptr,
                          TEXT("v24s14 Item 6: GameManager declares ResumeActiveFemmeSubtitle/ScheduleResumeFemmeSubtitle & ActiveFemmeSub state"));
                }
                if (UClass* FB14Cls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"))) {
                    Check(FB14Cls->FindPropertyByName(TEXT("LastVoiceDuration")) != nullptr,
                          TEXT("v24s14 Item 3: BP_DGR_FemmeBillboard declares LastVoiceDuration for audio-matched subtitle length"));
                }
                {
                    UObject* LeftCardsM = LoadObject<UObject>(nullptr, TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_LeftHand_Cards_Montage.1P_DGR_LeftHand_Cards_Montage"));
                    Check(LeftCardsM != nullptr,
                          TEXT("v24s14 Item 2: Imported 1P_DGR_LeftHand_Cards_Montage from Codex 1P_LeftHand_Cards_Pose.fbx"));
                }
                if (UTexture2D* BannerTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Media/SubUV/VfxPF/T_DGR_SubUV_PF_FAM_TRICK_TYPE_BOTTLE.T_DGR_SubUV_PF_FAM_TRICK_TYPE_BOTTLE"))) {
                    const int32 BW = BannerTex->Source.IsValid() ? BannerTex->Source.GetSizeX() : BannerTex->GetSizeX();
                    const int32 BH = BannerTex->Source.IsValid() ? BannerTex->Source.GetSizeY() : BannerTex->GetSizeY();
                    Check(BW >= 3584 && BH >= 3072,
                          FString::Printf(TEXT("v24s12 Item 5: FamTrickBanner restored to 512px tiles (%dx%d)"), BW, BH));
                }
            }
        }
    }

    // Step 2: 54 Souls, Stage-3 Localization, World Actors, SoulAndRabbitManager & Co-op (fast standalone TU)
    Failures += DGRVerifyStep2::RunAll(World, GMissingFuncCalls);

    // Phase 2 (v1.0.0): All 14 bugfixes (#1-#14) + canonical RU "Фамм"
    Failures += DGRVerifyV1Fixes::RunAll(World, GMissingFuncCalls);

    // v1.2.0: Boris mask, Class Tricks, 3P SlotGroups, PukeyKiss SubUV, Discard counter, Breakthrough/Bell/Lust
    Failures += DGRVerifyV12::RunAll(World, GMissingFuncCalls);

    // v1.3.0: Level 5+, BGM phases, Backroom/MC, Scout/Engineer aim+laser, PukeyKiss 12.25s, Coop, Flashback Mist
    Failures += DGRVerifyV13::RunAll(World, GMissingFuncCalls);

    Check(ArrayCap.AccessedNoneWarnings == 0,
          FString::Printf(TEXT("Zero LogScript Accessed None warnings (got %d)"), ArrayCap.AccessedNoneWarnings));
    Check(GMissingFuncCalls == 0,
          FString::Printf(TEXT("Zero missing FBPFuncCall lookups (got %d)"), GMissingFuncCalls));

    World->DestroyWorld(false);
    GLog->RemoveOutputDevice(&ArrayCap);

    if (Failures > 0) {
        UE_LOG(LogDGRVerifyCombat, Error, TEXT("DGR_VERIFY_COMBAT_FAIL (failures=%d)"), Failures);
        return 1;
    }
    UE_LOG(LogDGRVerifyCombat, Display, TEXT("DGR_VERIFY_COMBAT_PASS (all runtime combat assertions passed)"));
    return 0;
}
