#include "DGRVerifyStep2Fixes.h"

#include "CharacterIntoxicationComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InstantUsable.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "PlayerCharacter.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyStep2Fixes, Log, All);

namespace {

struct FFixCall {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    FString FuncNameStr;
    TArray<uint8> ParamsBuf;
    int32* MissingCounter = nullptr;

    FFixCall(UObject* InTarget, const TCHAR* FuncName, int32& InMissing)
        : Target(InTarget), FuncNameStr(FuncName ? FuncName : TEXT("")), MissingCounter(&InMissing) {
        if (Target) Func = Target->FindFunction(FName(FuncName));
        if (Func) {
            ParamsBuf.SetNumZeroed(Func->ParmsSize);
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->InitializeValue_InContainer(ParamsBuf.GetData());
            }
        }
    }
    ~FFixCall() {
        if (Func && ParamsBuf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Func); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) It->DestroyValue_InContainer(ParamsBuf.GetData());
            }
        }
    }
    bool IsValid() const { return Target != nullptr && Func != nullptr; }
    bool HasParam(const TCHAR* Name) const { return Func && Func->FindPropertyByName(FName(Name)) != nullptr; }

    template <typename T>
    bool Set(const TCHAR* Name, const T& Val) {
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
    void Exec() {
        if (Target && Func) {
            Target->ProcessEvent(Func, ParamsBuf.GetData());
        } else if (Target && !Func) {
            if (MissingCounter) ++(*MissingCounter);
            UE_LOG(LogDGRVerifyStep2Fixes, Error, TEXT("[FAIL] FFixCall: function '%s' not found on '%s'"),
                   *FuncNameStr, *Target->GetClass()->GetName());
        }
    }
    template <typename T>
    T Get(const TCHAR* Name, T DefaultVal = T()) const {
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

void SetObjProp(UObject* Obj, const TCHAR* Name, UObject* Val) {
    if (!Obj) return;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name))) {
        P->SetObjectPropertyValue_InContainer(Obj, Val);
    }
}
void SetBoolProp(UObject* Obj, const TCHAR* Name, bool Val) {
    if (!Obj) return;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        P->SetPropertyValue_InContainer(Obj, Val);
    }
}
int32 GetIntProp(UObject* Obj, const TCHAR* Name, int32 Def = -1) {
    if (!Obj) return Def;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

} // namespace

namespace DGRVerifyStep2Fixes {

int32 RunAll(UWorld* World, int32& InOutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool Cond, const FString& Msg) {
        if (!Cond) {
            ++Failures;
            UE_LOG(LogDGRVerifyStep2Fixes, Error, TEXT("[FAIL] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyStep2Fixes, Display, TEXT("[PASS] %s"), *Msg);
        }
    };

    UClass* GMCls      = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    UClass* DeckCls    = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
    UClass* CoreCls    = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
    UClass* MgrCls     = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
    UClass* CounterCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
    UClass* BridgeCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
    UClass* CatalogCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog.BPFL_DGR_SoulCatalog_C"));
    UClass* RabbitCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_RabbitActor.BP_DGR_RabbitActor_C"));
    UClass* ReplaceCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"));
    UClass* IntoxCls   = LoadClass<UCharacterIntoxicationComponent>(nullptr, TEXT("/Game/GameElements/Bar/BP_IntoxicationComponent.BP_IntoxicationComponent_C"));
    if (!World || !GMCls || !DeckCls || !CoreCls || !MgrCls || !CounterCls || !BridgeCls || !CatalogCls || !RabbitCls || !ReplaceCls || !IntoxCls) {
        Check(false, TEXT("Step2Fixes: Required Blueprint classes failed to load"));
        return Failures;
    }

    UBlueprint* VerifyCharBP = FKismetEditorUtilities::CreateBlueprint(
        APlayerCharacter::StaticClass(), GetTransientPackage(), FName(TEXT("BP_DGR_VerifyStep2FixChar")),
        BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (VerifyCharBP) FKismetEditorUtilities::CompileBlueprint(VerifyCharBP);
    UClass* ConcreteCharCls = VerifyCharBP ? VerifyCharBP->GeneratedClass.Get() : nullptr;

    FActorSpawnParameters Sp;
    Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // -------------------------------------------------------------------------
    // Fix #1: Seated requester starting a round receives Blessed01 (+1 draw) & Silver01 (+1 HandLimit)
    // -------------------------------------------------------------------------
    {
        AActor* GM      = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Deck    = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Core    = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Mgr     = World->SpawnActor<AActor>(MgrCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Counter = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        APlayerController* PC = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        APlayerCharacter* Ch = ConcreteCharCls ? World->SpawnActor<APlayerCharacter>(ConcreteCharCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp) : nullptr;
        if (PC && PS) { PS->SetOwner(PC); PC->PlayerState = PS; }
        if (PC && Ch) { PC->Possess(Ch); Ch->SetPlayerState(PS); }
        if (Ch) {
            UCharacterIntoxicationComponent* Intox1 = NewObject<UCharacterIntoxicationComponent>(Ch, IntoxCls);
            Intox1->RegisterComponent();
            SetObjProp(Ch, TEXT("IntoxicationComponent"), Intox1);
        }

        SetObjProp(GM, TEXT("DeckAndRules"), Deck);
        SetObjProp(GM, TEXT("BattleCore"), Core);
        SetObjProp(GM, TEXT("SoulAndRabbitManager"), Mgr);
        SetObjProp(GM, TEXT("BarCounter"), Counter);
        SetObjProp(Core, TEXT("OwnerGameManager"), GM);
        SetObjProp(Core, TEXT("DeckAndRules"), Deck);
        {
            FFixCall InitM(Mgr, TEXT("InitManager"), InOutMissingFuncCalls);
            InitM.Set<AActor*>(TEXT("InGM"), GM);
            InitM.Set<AActor*>(TEXT("InDeck"), Deck);
            InitM.Set<AActor*>(TEXT("InCore"), Core);
            InitM.Exec();
        }
        const FString KeyA(TEXT("FIX1_HOST"));
        if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerKeysByState")))) {
            FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
            H.AddPair(&PS, &KeyA);
        }
        {
            FFixCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"), InOutMissingFuncCalls);
            Ens.Set<FString>(TEXT("PlayerKey"), KeyA);
            Ens.Exec();
        }
        if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerHasPaidEntryByKey")))) {
            FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
            bool bTrue = true;
            H.AddPair(&KeyA, &bTrue);
        }
        {
            FFixCall SetC(GM, TEXT("SetPlayerCoins"), InOutMissingFuncCalls);
            SetC.Set<FString>(TEXT("PlayerKey"), KeyA);
            SetC.Set<int32>(TEXT("NewCoins"), 500);
            SetC.Exec();
        }
        auto BuyFixed = [&](const TCHAR* Row, int32 Price, int32 Spot, bool bSG) {
            FFixCall SpS(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
            SpS.Set<FName>(TEXT("RowName"), FName(Row));
            SpS.Set<int32>(TEXT("Price"), Price);
            SpS.Set<int32>(TEXT("SpotIndex"), Spot);
            SpS.SetBool(TEXT("bIsCursed"), false);
            SpS.SetBool(TEXT("bIsSilverOrGold"), bSG);
            SpS.Exec();
            FFixCall Buy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
            Buy.Set<FString>(TEXT("PlayerKey"), KeyA);
            Buy.Set<APlayerState*>(TEXT("RequesterPS"), PS);
            Buy.Set<APlayerCharacter*>(TEXT("RequesterChar"), nullptr);
            Buy.Set<int32>(TEXT("SpotIndex"), Spot);
            Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
            if (Buy.HasParam(TEXT("ExpectedSoulRow"))) Buy.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
            Buy.Exec();
        };
        // Silver01 (+1 HandLimit -> Lv1 2+1=3) + Blessed01 (+1 draw -> Lv1 0+1=1 card)
        BuyFixed(TEXT("DA_Soul_Special_Silver01"), 0, 0, true);
        BuyFixed(TEXT("DA_Soul_Common_Blessed01"), 50, 1, false);

        FFixCall StartReq(GM, TEXT("Server_HandleStartOrContinueRequest"), InOutMissingFuncCalls);
        StartReq.Set<APlayerState*>(TEXT("RequesterPS"), PS);
        StartReq.Exec();

        FFixCall GetH(GM, TEXT("GetPlayerHandArrays"), InOutMissingFuncCalls);
        GetH.Set<FString>(TEXT("PlayerKey"), KeyA);
        GetH.Exec();
        const TArray<int32> Cards = GetH.Get<TArray<int32>>(TEXT("Cards"));
        const int32 CoreHLim = GetIntProp(Core, TEXT("PlayerHandLimit"), 0);
        Check(Cards.Num() == 1 && CoreHLim == 3,
              FString::Printf(TEXT("Fix1: Seated requester gets Blessed01+Silver01 initial hand (Cards=%d, CoreHandLimit=%d, expected 1/3)"),
                              Cards.Num(), CoreHLim));

        if (Ch) Ch->Destroy();
        if (PC) PC->Destroy();
        Counter->Destroy(); PS->Destroy(); Mgr->Destroy(); Core->Destroy(); Deck->Destroy(); GM->Destroy();
    }

    // -------------------------------------------------------------------------
    // Fix #2 & #7: AddPlayerLiverXP preserves passive soul AlcoholMaxBonus,
    //              and Drunkard01 expiry on round end runs <=99% clamp via resolved APlayerCharacter*
    // -------------------------------------------------------------------------
    if (ConcreteCharCls) {
        AActor* GM   = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Mgr  = World->SpawnActor<AActor>(MgrCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        APlayerCharacter* Ch = World->SpawnActor<APlayerCharacter>(ConcreteCharCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        UCharacterIntoxicationComponent* Intox = NewObject<UCharacterIntoxicationComponent>(Ch, IntoxCls);
        Intox->RegisterComponent();
        SetObjProp(Ch, TEXT("IntoxicationComponent"), Intox);
        Ch->SetPlayerState(PS);

        SetObjProp(GM, TEXT("DeckAndRules"), Deck);
        SetObjProp(GM, TEXT("BattleCore"), Core);
        SetObjProp(GM, TEXT("SoulAndRabbitManager"), Mgr);
        SetObjProp(Core, TEXT("OwnerGameManager"), GM);
        SetObjProp(Core, TEXT("DeckAndRules"), Deck);
        {
            FFixCall InitM(Mgr, TEXT("InitManager"), InOutMissingFuncCalls);
            InitM.Set<AActor*>(TEXT("InGM"), GM);
            InitM.Set<AActor*>(TEXT("InDeck"), Deck);
            InitM.Set<AActor*>(TEXT("InCore"), Core);
            InitM.Exec();
        }
        const FString KeyA(TEXT("FIX2_DWARF"));
        if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerKeysByState")))) {
            FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
            H.AddPair(&PS, &KeyA);
        }
        {
            FFixCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"), InOutMissingFuncCalls);
            Ens.Set<FString>(TEXT("PlayerKey"), KeyA);
            Ens.Exec();
        }
        if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerHasPaidEntryByKey")))) {
            FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
            bool bTrue = true;
            H.AddPair(&KeyA, &bTrue);
        }
        {
            FFixCall SetC(GM, TEXT("SetPlayerCoins"), InOutMissingFuncCalls);
            SetC.Set<FString>(TEXT("PlayerKey"), KeyA);
            SetC.Set<int32>(TEXT("NewCoins"), 500);
            SetC.Exec();
        }
        // Buy Charity01 (+5 AlcoholMax: Lv1 15 -> 20)
        {
            FFixCall SpS(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
            SpS.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_Unique_Charity01")));
            SpS.Set<int32>(TEXT("Price"), 50); SpS.Set<int32>(TEXT("SpotIndex"), 0);
            SpS.SetBool(TEXT("bIsCursed"), false); SpS.SetBool(TEXT("bIsSilverOrGold"), false);
            SpS.Exec();
            FFixCall Buy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
            Buy.Set<FString>(TEXT("PlayerKey"), KeyA); Buy.Set<APlayerState*>(TEXT("RequesterPS"), PS);
            Buy.Set<APlayerCharacter*>(TEXT("RequesterChar"), Ch); Buy.Set<int32>(TEXT("SpotIndex"), 0);
            Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
            if (Buy.HasParam(TEXT("ExpectedSoulRow"))) Buy.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
            Buy.Exec();
        }
        // Fix #7 check: AddPlayerLiverXP must preserve +5 AlcoholMax bonus in PlayerAlcoholMaxByKey (20, not 15)
        {
            FFixCall AddXP(GM, TEXT("AddPlayerLiverXP"), InOutMissingFuncCalls);
            AddXP.Set<FString>(TEXT("PlayerKey"), KeyA);
            AddXP.Set<int32>(TEXT("DeltaXP"), 5);
            AddXP.SetBool(TEXT("bInHardMode"), false);
            AddXP.Exec();
        }
        int32 StoredMax = -1;
        if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerAlcoholMaxByKey")))) {
            FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
            if (uint8* V = H.FindValueFromHash(&KeyA)) StoredMax = *reinterpret_cast<int32*>(V);
        }
        Check(StoredMax == 20, FString::Printf(TEXT("Fix7: AddPlayerLiverXP preserves Charity01 AlcoholMaxBonus (got %d, expected 20)"), StoredMax));

        // Buy Drunkard01 (+6 AlcoholMax for next round: 20 -> 26), start round, set dwarf drunk to 25/26 (96%)
        {
            FFixCall SpS(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
            SpS.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_Common_Drunkard01")));
            SpS.Set<int32>(TEXT("Price"), 50); SpS.Set<int32>(TEXT("SpotIndex"), 1);
            SpS.SetBool(TEXT("bIsCursed"), false); SpS.SetBool(TEXT("bIsSilverOrGold"), false);
            SpS.Exec();
            FFixCall Buy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
            Buy.Set<FString>(TEXT("PlayerKey"), KeyA); Buy.Set<APlayerState*>(TEXT("RequesterPS"), PS);
            Buy.Set<APlayerCharacter*>(TEXT("RequesterChar"), Ch); Buy.Set<int32>(TEXT("SpotIndex"), 1);
            Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
            if (Buy.HasParam(TEXT("ExpectedSoulRow"))) Buy.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
            Buy.Exec();
        }
        {
            FFixCall StartR(Mgr, TEXT("OnNewRoundStarting"), InOutMissingFuncCalls);
            StartR.Exec();
        }
        SetBoolProp(GM, TEXT("bRoundActive"), true);
        // Simulate 25/26 intoxicated (96%) in real DRG FLerpingPercent::TargetPercent while Drunkard01 is active
        if (FStructProperty* SP = CastField<FStructProperty>(Intox->GetClass()->FindPropertyByName(TEXT("IntoxicationPercent")))) {
            if (void* StructPtr = SP->ContainerPtrToValuePtr<void>(Intox)) {
                if (FByteProperty* TP = CastField<FByteProperty>(SP->Struct->FindPropertyByName(TEXT("TargetPercent")))) {
                    TP->SetPropertyValue_InContainer(StructPtr, 96);
                }
            }
        }
        if (FIntProperty* P = CastField<FIntProperty>(Intox->GetClass()->FindPropertyByName(TEXT("DGRLastKnownPct")))) {
            P->SetPropertyValue_InContainer(Intox, 96);
        }
        // Trigger round victory end -> EndRoundToSideA sets bRoundActive=false BEFORE OnRoundEndedCleanup!
        {
            FFixCall EndV(GM, TEXT("HandleBattleRoundEnded"), InOutMissingFuncCalls);
            EndV.Set<int32>(TEXT("Outcome"), 2);
            EndV.Set<int32>(TEXT("WonLevel"), 1);
            EndV.Exec();
        }
        const int32 BaseMaxAfter = GetIntProp(Intox, TEXT("DGRPlayerAlcoholMax"), -1);
        const int32 LastPctAfter = GetIntProp(Intox, TEXT("DGRLastKnownPct"), -1);
        // With OldMax=26, CurAlc=25 -> NewMax=20 -> ClampNonCombat(25,20)=19 -> SyncDGRAlcohol(19,20)=95% (<=99%, !=96%)
        Check(BaseMaxAfter == 20 && LastPctAfter >= 0 && LastPctAfter <= 99 && LastPctAfter != 96,
              FString::Printf(TEXT("Fix2: Drunkard01 expiry on round end clamps intoxicated dwarf <=99%% & updates BaseMax (BaseMax=%d, LastPct=%d)"),
                              BaseMaxAfter, LastPctAfter));

        Ch->Destroy(); PS->Destroy(); Mgr->Destroy(); Core->Destroy(); Deck->Destroy(); GM->Destroy();
    }

    // -------------------------------------------------------------------------
    // Fix #3: GM->TrySpawnOrQueueCursedSoul delegates cleanly without 8-activation split-brain stall
    // -------------------------------------------------------------------------
    {
        AActor* GM   = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Mgr  = World->SpawnActor<AActor>(MgrCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        SetObjProp(GM, TEXT("DeckAndRules"), Deck);
        SetObjProp(GM, TEXT("BattleCore"), Core);
        SetObjProp(GM, TEXT("SoulAndRabbitManager"), Mgr);
        {
            FFixCall InitM(Mgr, TEXT("InitManager"), InOutMissingFuncCalls);
            InitM.Set<AActor*>(TEXT("InGM"), GM); InitM.Set<AActor*>(TEXT("InDeck"), Deck); InitM.Set<AActor*>(TEXT("InCore"), Core);
            InitM.Exec();
        }
        // Register 4 players so we can buy 10 cursed souls (3 tiers each = up to 12)
        TArray<FString> PKeys = { TEXT("CS_P1"), TEXT("CS_P2"), TEXT("CS_P3"), TEXT("CS_P4") };
        for (const FString& PK : PKeys) {
            FFixCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"), InOutMissingFuncCalls);
            Ens.Set<FString>(TEXT("PlayerKey"), PK); Ens.Exec();
            if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerHasPaidEntryByKey")))) {
                FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
                bool bTrue = true; H.AddPair(&PK, &bTrue);
            }
            FFixCall SetC(GM, TEXT("SetPlayerCoins"), InOutMissingFuncCalls);
            SetC.Set<FString>(TEXT("PlayerKey"), PK); SetC.Set<int32>(TEXT("NewCoins"), 999); SetC.Exec();
        }
        int32 SpawnedOk = 0;
        for (int32 i = 0; i < 10; ++i) {
            FFixCall SpC(GM, TEXT("TrySpawnOrQueueCursedSoul"), InOutMissingFuncCalls);
            SpC.Exec();
            const int32 Spot = SpC.Get<int32>(TEXT("AssignedSpot"), -1);
            if (Spot >= 0) {
                ++SpawnedOk;
                FFixCall Buy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
                Buy.Set<FString>(TEXT("PlayerKey"), PKeys[i / 3]);
                Buy.Set<APlayerState*>(TEXT("RequesterPS"), nullptr);
                Buy.Set<APlayerCharacter*>(TEXT("RequesterChar"), nullptr);
                Buy.Set<int32>(TEXT("SpotIndex"), Spot);
                Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
                if (Buy.HasParam(TEXT("ExpectedSoulRow"))) Buy.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
                Buy.Exec();
            }
        }
        Check(SpawnedOk == 10, FString::Printf(TEXT("Fix3: GM->TrySpawnOrQueueCursedSoul works past 8 activations (got %d/10)"), SpawnedOk));
        Mgr->Destroy(); Core->Destroy(); Deck->Destroy(); GM->Destroy();
    }

    // -------------------------------------------------------------------------
    // Fix #4: Stale-spot replacement race rejected when ExpectedSoulRow mismatches
    // -------------------------------------------------------------------------
    {
        AActor* GM   = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        AActor* Mgr  = World->SpawnActor<AActor>(MgrCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        SetObjProp(GM, TEXT("DeckAndRules"), Deck); SetObjProp(GM, TEXT("BattleCore"), Core); SetObjProp(GM, TEXT("SoulAndRabbitManager"), Mgr);
        {
            FFixCall InitM(Mgr, TEXT("InitManager"), InOutMissingFuncCalls);
            InitM.Set<AActor*>(TEXT("InGM"), GM); InitM.Set<AActor*>(TEXT("InDeck"), Deck); InitM.Set<AActor*>(TEXT("InCore"), Core);
            InitM.Exec();
        }
        const FString KeyA(TEXT("STALE_A")), KeyB(TEXT("STALE_B"));
        for (const FString& PK : { KeyA, KeyB }) {
            FFixCall Ens(GM, TEXT("EnsurePlayerProgressInitialized"), InOutMissingFuncCalls);
            Ens.Set<FString>(TEXT("PlayerKey"), PK); Ens.Exec();
            if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerHasPaidEntryByKey")))) {
                FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(GM));
                bool bTrue = true; H.AddPair(&PK, &bTrue);
            }
            FFixCall SetC(GM, TEXT("SetPlayerCoins"), InOutMissingFuncCalls);
            SetC.Set<FString>(TEXT("PlayerKey"), PK); SetC.Set<int32>(TEXT("NewCoins"), 500); SetC.Exec();
        }
        // Fill KeyA SoulCap (3 passive souls)
        for (const TCHAR* R : { TEXT("DA_Soul_Unique_Charity01"), TEXT("DA_Soul_Unique_Courage01"), TEXT("DA_Soul_Unique_Faith01") }) {
            FFixCall SpS(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
            SpS.Set<FName>(TEXT("RowName"), FName(R)); SpS.Set<int32>(TEXT("Price"), 50); SpS.Set<int32>(TEXT("SpotIndex"), 0);
            SpS.SetBool(TEXT("bIsCursed"), false); SpS.SetBool(TEXT("bIsSilverOrGold"), false); SpS.Exec();
            FFixCall Buy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
            Buy.Set<FString>(TEXT("PlayerKey"), KeyA); Buy.Set<int32>(TEXT("SpotIndex"), 0); Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
            if (Buy.HasParam(TEXT("ExpectedSoulRow"))) Buy.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
            Buy.Exec();
        }
        // Spawn Gold01 at spot 0, queue 1 pending cursed soul; KeyB buys Gold01 -> Ice01 pops onto spot 0
        {
            FFixCall SpG(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
            SpG.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_Special_Gold01"))); SpG.Set<int32>(TEXT("Price"), 0);
            SpG.Set<int32>(TEXT("SpotIndex"), 0); SpG.SetBool(TEXT("bIsCursed"), false); SpG.SetBool(TEXT("bIsSilverOrGold"), true); SpG.Exec();
            if (FIntProperty* QP = CastField<FIntProperty>(Mgr->GetClass()->FindPropertyByName(TEXT("PendingCursedQueue")))) {
                QP->SetPropertyValue_InContainer(Mgr, 1);
            }
            FFixCall BuyB(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
            BuyB.Set<FString>(TEXT("PlayerKey"), KeyB); BuyB.Set<int32>(TEXT("SpotIndex"), 0); BuyB.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
            if (BuyB.HasParam(TEXT("ExpectedSoulRow"))) BuyB.Set<FName>(TEXT("ExpectedSoulRow"), NAME_None);
            BuyB.Exec();
        }
        // Now KeyA submits stale replace modal expecting Gold01 on spot 0 -> MUST reject with FailCode == 1
        FFixCall StaleBuy(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
        const bool bHasExpParam = StaleBuy.HasParam(TEXT("ExpectedSoulRow"));
        StaleBuy.Set<FString>(TEXT("PlayerKey"), KeyA);
        StaleBuy.Set<int32>(TEXT("SpotIndex"), 0);
        StaleBuy.Set<int32>(TEXT("ReplaceSlotIndex"), 0);
        if (bHasExpParam) StaleBuy.Set<FName>(TEXT("ExpectedSoulRow"), FName(TEXT("DA_Soul_Special_Gold01")));
        StaleBuy.Exec();
        Check(bHasExpParam && !StaleBuy.GetBool(TEXT("bSuccess")) && StaleBuy.Get<int32>(TEXT("FailCode"), -1) == 1,
              FString::Printf(TEXT("Fix4: Stale-spot replacement rejected via ExpectedSoulRow (hasParam=%d, ok=%d, code=%d)"),
                              bHasExpParam ? 1 : 0, StaleBuy.GetBool(TEXT("bSuccess")) ? 1 : 0, StaleBuy.Get<int32>(TEXT("FailCode"), -1)));
        Mgr->Destroy(); Core->Destroy(); Deck->Destroy(); GM->Destroy();
    }

    // -------------------------------------------------------------------------
    // Fix #5: CloseReplaceModal cursor guard & Client_CloseSoulReplaceModal on Bridge
    // -------------------------------------------------------------------------
    {
        Check(BridgeCls->FindFunctionByName(TEXT("Client_CloseSoulReplaceModal")) != nullptr,
              TEXT("Fix5: BP_DGR_PlayerBridge exposes Client_CloseSoulReplaceModal for round-transition cleanup"));
        Check(ReplaceCls->FindPropertyByName(TEXT("PendingSoulRow")) != nullptr,
              TEXT("Fix5/4: W_DGR_SoulReplaceHUD tracks PendingSoulRow for stale-spot validation"));
    }

    // -------------------------------------------------------------------------
    // Fix #6: Localized UI strings (RU & EN) for W_DGR_SoulReplaceHUD & BP_DGR_RabbitActor
    // -------------------------------------------------------------------------
    {
        UObject* CatCDO = CatalogCls->GetDefaultObject();
        UFunction* UiStrFn = CatalogCls->FindFunctionByName(TEXT("GetSoulUIStrings"));
        if (!UiStrFn) {
            Check(false, TEXT("Fix6: BPFL_DGR_SoulCatalog::GetSoulUIStrings missing"));
        } else {
            FFixCall RuCall(CatCDO, TEXT("GetSoulUIStrings"), InOutMissingFuncCalls);
            RuCall.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
            RuCall.Exec();
            FFixCall EnCall(CatCDO, TEXT("GetSoulUIStrings"), InOutMissingFuncCalls);
            EnCall.Set<FString>(TEXT("CultureOverride"), TEXT("en"));
            EnCall.Exec();
            const FString RuRab = RuCall.Get<FString>(TEXT("RabbitUsePrompt"));
            const FString EnRab = EnCall.Get<FString>(TEXT("RabbitUsePrompt"));
            const FString RuTit = RuCall.Get<FString>(TEXT("ReplaceModalTitle"));
            const FString RuCan = RuCall.Get<FString>(TEXT("CancelLabel"));
            Check(RuRab.Contains(TEXT("Кролик")) && EnRab.Contains(TEXT("Rabbit")) &&
                  RuTit.Len() > 8 && RuCan.Contains(TEXT("ОТМЕНА")),
                  FString::Printf(TEXT("Fix6: GetSoulUIStrings localizes RU/EN (RuRab='%s', EnRab='%s', RuCan='%s')"),
                                  *RuRab, *EnRab, *RuCan));
        }
        AActor* Rab = World->SpawnActor<AActor>(RabbitCls, FVector::ZeroVector, FRotator::ZeroRotator, Sp);
        UFunction* RefFn = RabbitCls->FindFunctionByName(TEXT("RefreshLocalizedPrompt"));
        if (!RefFn) {
            Check(false, TEXT("Fix6: BP_DGR_RabbitActor::RefreshLocalizedPrompt missing"));
        } else {
            FFixCall RefRu(Rab, TEXT("RefreshLocalizedPrompt"), InOutMissingFuncCalls);
            RefRu.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
            RefRu.Exec();
            UInstantUsable* Usable = Rab->FindComponentByClass<UInstantUsable>();
            FText UseTxt;
            if (Usable) {
                if (FTextProperty* PT = FindFProperty<FTextProperty>(UUsableComponent::StaticClass(), TEXT("UseText"))) {
                    UseTxt = PT->GetPropertyValue_InContainer(Usable);
                }
            }
            Check(UseTxt.ToString().Contains(TEXT("Кролик")),
                  FString::Printf(TEXT("Fix6: BP_DGR_RabbitActor UseText localized to RU (got '%s')"), *UseTxt.ToString()));
        }
        if (Rab) Rab->Destroy();
    }

    return Failures;
}

} // namespace DGRVerifyStep2Fixes
