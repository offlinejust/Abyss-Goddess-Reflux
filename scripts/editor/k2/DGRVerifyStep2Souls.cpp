#include "DGRVerifyStep2Souls.h"
#include "DGRVerifyStep2Fixes.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InstantUsable.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyStep2, Log, All);

namespace {

struct FStep2Call {
    UObject* Target = nullptr;
    UFunction* Func = nullptr;
    FString FuncNameStr;
    TArray<uint8> ParamsBuf;
    int32* MissingCounter = nullptr;

    FStep2Call(UObject* InTarget, const TCHAR* FuncName, int32& InMissing)
        : Target(InTarget), FuncNameStr(FuncName ? FuncName : TEXT("")), MissingCounter(&InMissing) {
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

    ~FStep2Call() {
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
            UE_LOG(LogDGRVerifyStep2, Error, TEXT("[FAIL] FStep2Call: function '%s' not found on '%s'"),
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

} // namespace

namespace DGRVerifyStep2 {

int32 RunAll(UWorld* World, int32& InOutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool Cond, const FString& Msg) {
        if (!Cond) {
            ++Failures;
            UE_LOG(LogDGRVerifyStep2, Error, TEXT("[FAIL] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyStep2, Display, TEXT("[PASS] %s"), *Msg);
        }
    };

    // =========================================================================
    // Task 1: Stage-3 Localization (4 new tables) & 54-Soul Catalog (BPFL_DGR_SoulCatalog)
    // =========================================================================
    UClass* LocCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_Localization.BPFL_DGR_Localization_C"));
    Check(LocCls != nullptr, TEXT("Task 1: BPFL_DGR_Localization loads"));
    if (LocCls) {
        UObject* LocCDO = LocCls->GetDefaultObject();
        auto CheckLoc = [&](const TCHAR* Tbl, const TCHAR* Row, const TCHAR* Cult, const TCHAR* Sub) {
            FStep2Call C(LocCDO, TEXT("GetLocalizedRowFromTable"), InOutMissingFuncCalls);
            C.Set<FName>(TEXT("TableCode"), FName(Tbl));
            C.Set<FName>(TEXT("RowName"), FName(Row));
            C.Set<FString>(TEXT("CultureOverride"), Cult);
            C.Exec();
            const bool bF = C.GetBool(TEXT("bFound"));
            const FString Txt = C.Get<FString>(TEXT("LocalizedText"));
            Check(bF && Txt.Contains(Sub),
                  FString::Printf(TEXT("Stage3 Loc %s/%s (%s): found=%d text='%s'"),
                                  Tbl, Row, Cult, bF ? 1 : 0, *Txt.Left(48)));
        };
        CheckLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_SILVER01_000"), TEXT("ru"), TEXT("Серебряная"));
        CheckLoc(TEXT("Bar_Souls"),  TEXT("SOULS_SPECIAL_SILVER01_000"), TEXT("en"), TEXT("Silver"));
        CheckLoc(TEXT("SoulsSkill"), TEXT("SOULS_UNIQUE_PRIDE01_NAME"),  TEXT("ru"), TEXT("гордын"));
        CheckLoc(TEXT("SoulsSkill"), TEXT("SOULS_UNIQUE_PRIDE01_NAME"),  TEXT("en"), TEXT("Pride"));
        CheckLoc(TEXT("Item"),       TEXT("SYS_00KEY_01_00"),            TEXT("en"), TEXT("Silver"));
        CheckLoc(TEXT("BarTalk"),    TEXT("BAR_TALK_PHASE000_000_000"),  TEXT("ru"), TEXT("кролик"));
    }

    UClass* CatalogCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_SoulCatalog.BPFL_DGR_SoulCatalog_C"));
    Check(CatalogCls != nullptr, TEXT("Task 1: BPFL_DGR_SoulCatalog loads"));
    if (!CatalogCls) {
        return Failures;
    }
    UObject* CatalogCDO = CatalogCls->GetDefaultObject();

    {
        FStep2Call GetAll(CatalogCDO, TEXT("GetAllCatalogSoulRows"), InOutMissingFuncCalls);
        GetAll.Exec();
        TArray<FName> AllRows = GetAll.Get<TArray<FName>>(TEXT("ReturnValue"));
        Check(AllRows.Num() == 54,
              FString::Printf(TEXT("Task 1: GetAllCatalogSoulRows returns 54 rows (got %d)"), AllRows.Num()));

        int32 ValidCount = 0;
        for (const FName& RN : AllRows) {
            FStep2Call Spec(CatalogCDO, TEXT("GetSoulSpec"), InOutMissingFuncCalls);
            Spec.Set<FName>(TEXT("SoulRowName"), RN);
            Spec.Exec();
            if (Spec.GetBool(TEXT("bFound")) &&
                Spec.Get<int32>(TEXT("Category")) >= 1 && Spec.Get<int32>(TEXT("Category")) <= 8 &&
                !Spec.Get<FString>(TEXT("IconFlipbookID")).IsEmpty()) {
                ++ValidCount;
            }
        }
        Check(ValidCount == 54,
              FString::Printf(TEXT("Task 1: All 54 souls resolve with Category [1..8] and IconFlipbookID (%d/54)"), ValidCount));
    }

    auto CheckSpec = [&](const TCHAR* Row, int32 ExpCat, int32 ExpPrice, int32 ExpDrink, int32 ExpSkill,
                         int32 ExpAlc, int32 ExpHand, int32 ExpFree, int32 ExpOff, float ExpMult, int32 ExpDraw,
                         bool ExpSG, bool ExpCur, bool ExpLust) {
        FStep2Call S(CatalogCDO, TEXT("GetSoulSpec"), InOutMissingFuncCalls);
        S.Set<FName>(TEXT("SoulRowName"), FName(Row));
        S.Exec();
        const bool Ok = S.GetBool(TEXT("bFound"))
            && S.Get<int32>(TEXT("Category")) == ExpCat
            && S.Get<int32>(TEXT("Price")) == ExpPrice
            && S.Get<int32>(TEXT("TargetDrinkID")) == ExpDrink
            && S.Get<int32>(TEXT("TargetSkillID")) == ExpSkill
            && S.Get<int32>(TEXT("AlcoholMaxBonus")) == ExpAlc
            && S.Get<int32>(TEXT("HandLimitBonus")) == ExpHand
            && S.Get<int32>(TEXT("FreeChangeBonus")) == ExpFree
            && S.Get<int32>(TEXT("ReqAlcoholOffset")) == ExpOff
            && FMath::IsNearlyEqual(S.Get<float>(TEXT("CoinMult")), ExpMult, 0.01f)
            && S.Get<int32>(TEXT("BlessedDrawBonus")) == ExpDraw
            && S.GetBool(TEXT("bIsSilverOrGold")) == ExpSG
            && S.GetBool(TEXT("bIsCursed")) == ExpCur
            && S.GetBool(TEXT("bIsLust")) == ExpLust;
        Check(Ok, FString::Printf(TEXT("Task 1: GetSoulSpec(%s) cat=%d p=%d d=%d sk=%d alc=%d h=%d f=%d off=%d m=%.1f dr=%d"),
                                  Row, S.Get<int32>(TEXT("Category")), S.Get<int32>(TEXT("Price")),
                                  S.Get<int32>(TEXT("TargetDrinkID")), S.Get<int32>(TEXT("TargetSkillID")),
                                  S.Get<int32>(TEXT("AlcoholMaxBonus")), S.Get<int32>(TEXT("HandLimitBonus")),
                                  S.Get<int32>(TEXT("FreeChangeBonus")), S.Get<int32>(TEXT("ReqAlcoholOffset")),
                                  S.Get<float>(TEXT("CoinMult")), S.Get<int32>(TEXT("BlessedDrawBonus"))));
    };

    CheckSpec(TEXT("DA_Soul_Unique_Pride01"),     1, 50,  50, 8,  0, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Unique_Lust01"),      1, 50,  70, 9,  0, 0, 0,  0, 1.0f, 0, false, false, true);
    CheckSpec(TEXT("DA_Soul_Unique_Pride02"),     2, 50,  50, 8,  0, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Unique_Dareka01"),    3, 50,   0, 1,  0, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Common_Pride05"),     4, 50,  50, 8,  0, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Common_Miser01"),     5, 50,   0, 0,  0, 0, 0,  0, 2.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Common_Blessed01"),   5, 50,   0, 0,  0, 0, 0, -3, 1.0f, 1, false, false, false);
    CheckSpec(TEXT("DA_Soul_Common_Drunkard01"),  5, 50,   0, 0,  6, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Common_Rejection01"), 5, 50,   0, 0,  0, 0, 1,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Unique_Charity01"),   6, 50,   0, 0,  5, 0, 0,  0, 1.0f, 0, false, false, false);
    CheckSpec(TEXT("DA_Soul_Special_Silver01"),   7,  0,   0, 0,  0, 1, 0,  0, 1.0f, 0, true,  false, false);
    CheckSpec(TEXT("DA_Soul_Special_Gold01"),     7,  0,   0, 0,  0, 1, 0,  0, 1.0f, 0, true,  false, false);
    CheckSpec(TEXT("DA_Soul_Unique_Ice01"),       8, 10,   0, 0,  5, 0, 1,  0, 1.0f, 0, false, true,  false);
    CheckSpec(TEXT("DA_Soul_Unique_Ice02"),       8, 10,   0, 0,  8, 0, 1,  0, 1.0f, 0, false, true,  false);
    CheckSpec(TEXT("DA_Soul_Unique_Ice03"),       8, 10,   0, 0, 12, 0, 1,  0, 1.0f, 0, false, true,  false);

    {
        FStep2Call Spot0(CatalogCDO, TEXT("GetSoulSpotLocation"), InOutMissingFuncCalls);
        Spot0.Set<int32>(TEXT("SpotIndex"), 0);
        Spot0.Exec();
        const FVector S0 = Spot0.Get<FVector>(TEXT("ReturnValue"));
        Check(FMath::IsNearlyEqual(S0.X, 2693.4f, 1.0f) && FMath::IsNearlyEqual(S0.Y, -688.9f, 1.0f),
              FString::Printf(TEXT("Task 1: Soul spot 0 = (%.1f, %.1f, %.1f)"), S0.X, S0.Y, S0.Z));

        FStep2Call RSpot0(CatalogCDO, TEXT("GetRabbitSpotLocation"), InOutMissingFuncCalls);
        RSpot0.Set<int32>(TEXT("SpotIndex"), 0);
        RSpot0.Exec();
        const FVector R0 = RSpot0.Get<FVector>(TEXT("ReturnValue"));
        Check(FMath::IsNearlyEqual(R0.X, 2526.4f, 1.0f) && FMath::IsNearlyEqual(R0.Z, -585.0f, 1.0f),
              FString::Printf(TEXT("Task 1: Rabbit spot 0 = (%.1f, %.1f, %.1f)"), R0.X, R0.Y, R0.Z));

        FStep2Call SpotName0(CatalogCDO, TEXT("GetSoulSpotActorName"), InOutMissingFuncCalls);
        SpotName0.Set<int32>(TEXT("SpotIndex"), 0);
        SpotName0.Exec();
        Check(SpotName0.Get<FString>(TEXT("ReturnValue")) == TEXT("SM_Refrigerator01_2"),
              FString::Printf(TEXT("Task 1: Soul spot 0 actor name = '%s'"), *SpotName0.Get<FString>(TEXT("ReturnValue"))));

        FStep2Call Disp(CatalogCDO, TEXT("GetSoulDisplayStrings"), InOutMissingFuncCalls);
        Disp.Set<FName>(TEXT("SoulRowName"), FName(TEXT("DA_Soul_Unique_Pride01")));
        Disp.Set<FString>(TEXT("CultureOverride"), TEXT("ru"));
        Disp.Exec();
        const FString Nm = Disp.Get<FString>(TEXT("SoulName"));
        const FString Sub = Disp.Get<FString>(TEXT("DescSub"));
        const FString Acc = Disp.Get<FString>(TEXT("AcceptText"));
        Check(!Nm.IsEmpty() && !Sub.IsEmpty() && !Acc.IsEmpty(),
              FString::Printf(TEXT("Task 1: DisplayStrings(Pride01, ru): name='%s' sub='%s' acc='%s'"),
                              *Nm, *Sub.Left(32), *Acc.Left(32)));
    }

    // =========================================================================
    // Task 2: World Actors (BP_DGR_SoulActor, BP_DGR_RabbitActor) & W_DGR_SoulReplaceHUD
    // =========================================================================
    UClass* SoulActorCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulActor.BP_DGR_SoulActor_C"));
    Check(SoulActorCls != nullptr, TEXT("Task 2: BP_DGR_SoulActor loads"));
    if (SoulActorCls && World) {
        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // Spawn decoy SM_PosItNote_54 right beside fridge + exact-name host SM_Refrigerator01_2 (Bugs #1/#4 regression test!)
        FActorSpawnParameters DecoySP = SP; DecoySP.Name = FName(TEXT("SM_PosItNote_54"));
        AStaticMeshActor* DecoyObj = World->SpawnActor<AStaticMeshActor>(
            AStaticMeshActor::StaticClass(), FVector(2717.6f, -644.8f, -699.1f), FRotator::ZeroRotator, DecoySP);
        UStaticMeshComponent* DecoySMC = DecoyObj ? DecoyObj->GetStaticMeshComponent() : nullptr;
        FActorSpawnParameters HostSP = SP; HostSP.Name = FName(TEXT("SM_Refrigerator01_2"));
        AStaticMeshActor* HostObj = World->SpawnActor<AStaticMeshActor>(
            AStaticMeshActor::StaticClass(), FVector(2693.4f, -688.9f, -701.0f), FRotator::ZeroRotator, HostSP);
        UStaticMeshComponent* HostSMC = HostObj ? HostObj->GetStaticMeshComponent() : nullptr;
        if (UStaticMesh* CubeM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))) {
            if (DecoySMC) DecoySMC->SetStaticMesh(CubeM);
            if (HostSMC)  HostSMC->SetStaticMesh(CubeM);
        }
        AActor* SoulA = World->SpawnActor<AActor>(SoulActorCls, FVector(2693.4f, -688.9f, -701.0f), FRotator::ZeroRotator, SP);
        Check(SoulA != nullptr, TEXT("Task 2: BP_DGR_SoulActor spawns cleanly"));
        if (SoulA) {
            TArray<UStaticMeshComponent*> OwnMeshes;
            SoulA->GetComponents<UStaticMeshComponent>(OwnMeshes);
            Check(OwnMeshes.Num() == 0,
                  FString::Printf(TEXT("Task 2: BP_DGR_SoulActor has NO floating world mesh (count=%d)"), OwnMeshes.Num()));

            UBoxComponent* UseCol = SoulA->FindComponentByClass<UBoxComponent>();
            UInstantUsable* SoulUse = SoulA->FindComponentByClass<UInstantUsable>();
            FBoolProperty* UsableP = SoulUse ? CastField<FBoolProperty>(UInstantUsable::StaticClass()->FindPropertyByName(TEXT("Usable"))) : nullptr;
            const bool bUseFlag = (SoulUse && UsableP) ? UsableP->GetPropertyValue_InContainer(SoulUse) : false;
            Check(UseCol != nullptr && UseCol->GetCollisionEnabled() == ECollisionEnabled::QueryOnly && bUseFlag,
                  FString::Printf(TEXT("Task 2: SoulActor has QueryOnly BoxCollider & Usable=true (col=%d, usable=%d)"),
                                  UseCol ? (int32)UseCol->GetCollisionEnabled() : -1, bUseFlag ? 1 : 0));

            FStep2Call InitNormal(SoulA, TEXT("InitSoulActor"), InOutMissingFuncCalls);
            InitNormal.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_Soul_Unique_Pride01")));
            InitNormal.Set<int32>(TEXT("InPrice"), 50);
            InitNormal.Set<int32>(TEXT("InSpotIndex"), 0);
            InitNormal.SetBool(TEXT("bInCursed"), false);
            InitNormal.SetBool(TEXT("bInSilverOrGold"), false);
            InitNormal.Exec();

            FProperty* SpotP = SoulA->GetClass()->FindPropertyByName(TEXT("SpotIndex"));
            FProperty* PriceP = SoulA->GetClass()->FindPropertyByName(TEXT("SoulPrice"));
            const int32 GotSpot = SpotP ? *SpotP->ContainerPtrToValuePtr<int32>(SoulA) : -1;
            const int32 GotPrice = PriceP ? *PriceP->ContainerPtrToValuePtr<int32>(SoulA) : -1;
            Check(GotSpot == 0 && GotPrice == 50,
                  FString::Printf(TEXT("Task 2: SoulActor normal init Spot=%d Price=%d"), GotSpot, GotPrice));
            Check(HostSMC != nullptr && HostSMC->bRenderCustomDepth && HostSMC->CustomDepthStencilValue == 252 &&
                  DecoySMC != nullptr && !DecoySMC->bRenderCustomDepth,
                  FString::Printf(TEXT("Task 2: Exact-name host SM_Refrigerator01_2 highlighted (252) & decoy SM_PosItNote_54 untouched (host=%d/%d decoy=%d)"),
                                  HostSMC ? (HostSMC->bRenderCustomDepth ? 1 : 0) : -1, HostSMC ? HostSMC->CustomDepthStencilValue : -1,
                                  DecoySMC ? (DecoySMC->bRenderCustomDepth ? 1 : 0) : -1));

            FStep2Call InitSG(SoulA, TEXT("InitSoulActor"), InOutMissingFuncCalls);
            InitSG.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_Soul_Special_Silver01")));
            InitSG.Set<int32>(TEXT("InPrice"), 0);
            InitSG.Set<int32>(TEXT("InSpotIndex"), 0);
            InitSG.SetBool(TEXT("bInCursed"), false);
            InitSG.SetBool(TEXT("bInSilverOrGold"), true);
            InitSG.Exec();
            Check(HostSMC != nullptr && HostSMC->CustomDepthStencilValue == 254,
                  FString::Printf(TEXT("Task 2: Host object Silver/Gold Stencil=%d (expected 254)"),
                                  HostSMC ? HostSMC->CustomDepthStencilValue : -1));

            FStep2Call InitCur(SoulA, TEXT("InitSoulActor"), InOutMissingFuncCalls);
            InitCur.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_Soul_Unique_Ice01")));
            InitCur.Set<int32>(TEXT("InPrice"), 10);
            InitCur.Set<int32>(TEXT("InSpotIndex"), 0);
            InitCur.SetBool(TEXT("bInCursed"), true);
            InitCur.SetBool(TEXT("bInSilverOrGold"), false);
            InitCur.Exec();
            Check(HostSMC != nullptr && HostSMC->CustomDepthStencilValue == 253,
                  FString::Printf(TEXT("Task 2: Host object Cursed Stencil=%d (expected 253)"),
                                  HostSMC ? HostSMC->CustomDepthStencilValue : -1));

            SoulA->Destroy();
            Check(HostSMC != nullptr && !HostSMC->bRenderCustomDepth,
                  FString::Printf(TEXT("Task 2: Host object CustomDepth cleared after SoulActor Destroy (got %d)"),
                                  HostSMC ? (HostSMC->bRenderCustomDepth ? 1 : 0) : -1));
        }
        if (DecoyObj) DecoyObj->Destroy();
        if (HostObj) HostObj->Destroy();
    }

    UClass* RabbitCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_RabbitActor.BP_DGR_RabbitActor_C"));
    Check(RabbitCls != nullptr, TEXT("Task 2: BP_DGR_RabbitActor loads"));
    if (RabbitCls && World) {
        FActorSpawnParameters SP;
        AActor* Rab = World->SpawnActor<AActor>(RabbitCls, FVector(2693.4f, -688.9f, -515.0f), FRotator::ZeroRotator, SP);
        Check(Rab != nullptr, TEXT("Task 2: BP_DGR_RabbitActor spawns cleanly"));
        if (Rab) {
            FStep2Call Trig(Rab, TEXT("TriggerCollectVisuals"), InOutMissingFuncCalls);
            Trig.Exec();
            FBoolProperty* ColP = CastField<FBoolProperty>(Rab->GetClass()->FindPropertyByName(TEXT("bCollected")));
            const bool bCol = ColP ? ColP->GetPropertyValue_InContainer(Rab) : false;
            Check(bCol, TEXT("Task 2: RabbitActor TriggerCollectVisuals sets bCollected=true"));
            Rab->Destroy();
        }
    }

    UClass* ReplaceCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"));
    Check(ReplaceCls != nullptr, TEXT("Task 2: W_DGR_SoulReplaceHUD loads"));
    if (ReplaceCls) {
        Check(ReplaceCls->FindFunctionByName(TEXT("OpenReplaceModal")) != nullptr &&
              ReplaceCls->FindFunctionByName(TEXT("CloseReplaceModal")) != nullptr &&
              ReplaceCls->FindPropertyByName(TEXT("PendingSpotIndex")) != nullptr &&
              ReplaceCls->FindPropertyByName(TEXT("CurrentSlotCount")) != nullptr &&
              ReplaceCls->FindPropertyByName(TEXT("BtnConfirmAbsorb")) != nullptr,
              TEXT("Task 2: W_DGR_SoulReplaceHUD exposes OpenReplaceModal, CloseReplaceModal, PendingSpotIndex, CurrentSlotCount, BtnConfirmAbsorb"));
    }

    // =========================================================================
    // Task 3: BP_DGR_SoulAndRabbitManager (54-soul pool, co-op rules, SoulCap, Cursed, NextRound, Rabbit)
    // =========================================================================
    UClass* MgrCls  = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"));
    UClass* GMCls   = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    UClass* DeckCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
    UClass* CoreCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
    Check(MgrCls != nullptr, TEXT("Task 3: BP_DGR_SoulAndRabbitManager loads"));
    if (MgrCls && GMCls && DeckCls && CoreCls && World) {
        FActorSpawnParameters SP;
        AActor* GM   = World->SpawnActor<AActor>(GMCls,   FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Deck = World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Mgr  = World->SpawnActor<AActor>(MgrCls,  FVector::ZeroVector, FRotator::ZeroRotator, SP);
        Check(GM && Deck && Core && Mgr, TEXT("Task 3: Spawned GM, Deck, Core, SoulAndRabbitManager"));

        if (GM && Deck && Core && Mgr) {
            auto SetBoolP = [](UObject* Obj, const TCHAR* Name, bool V) {
                if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name)))
                    P->SetPropertyValue_InContainer(Obj, V);
            };
            auto GetIntP = [](UObject* Obj, const TCHAR* Name, int32 Def = 0) -> int32 {
                if (FProperty* P = Obj->GetClass()->FindPropertyByName(Name))
                    return *P->ContainerPtrToValuePtr<int32>(Obj);
                return Def;
            };
            auto GetFloatP = [](UObject* Obj, const TCHAR* Name, float Def = 0.0f) -> float {
                if (FProperty* P = Obj->GetClass()->FindPropertyByName(Name))
                    return *P->ContainerPtrToValuePtr<float>(Obj);
                return Def;
            };
            auto SetObjP = [](UObject* Obj, const TCHAR* Name, UObject* Val) {
                if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name)))
                    P->SetObjectPropertyValue_InContainer(Obj, Val);
            };

            SetObjP(GM, TEXT("DeckAndRules"), Deck);
            SetObjP(GM, TEXT("BattleCore"), Core);
            SetObjP(Core, TEXT("OwnerGameManager"), GM);
            SetObjP(Core, TEXT("DeckAndRules"), Deck);

            {
                FStep2Call InitM(Mgr, TEXT("InitManager"), InOutMissingFuncCalls);
                InitM.Set<AActor*>(TEXT("InGM"), GM);
                InitM.Set<AActor*>(TEXT("InDeck"), Deck);
                InitM.Set<AActor*>(TEXT("InCore"), Core);
                InitM.Exec();
            }

            // Initialize two co-op players: KeyA (paid, 500 coins) & KeyB (paid, 500 coins) & KeyUnpaid (unpaid, 500 coins)
            const FString KeyA = TEXT("SoulTest_A");
            const FString KeyB = TEXT("SoulTest_B");
            const FString KeyU = TEXT("SoulTest_Unpaid");
            auto SetupPlayer = [&](const FString& K, bool bPaid, int32 Coins) {
                FStep2Call Ens(GM, TEXT("EnsurePlayerProgressInitialized"), InOutMissingFuncCalls);
                Ens.Set<FString>(TEXT("PlayerKey"), K);
                Ens.Exec();
                FStep2Call SetC(GM, TEXT("SetPlayerCoins"), InOutMissingFuncCalls);
                SetC.Set<FString>(TEXT("PlayerKey"), K);
                SetC.Set<int32>(TEXT("NewCoins"), Coins);
                SetC.Exec();
                if (FMapProperty* MP = CastField<FMapProperty>(GM->GetClass()->FindPropertyByName(TEXT("PlayerHasPaidEntryByKey")))) {
                    FScriptMapHelper MH(MP, MP->ContainerPtrToValuePtr<void>(GM));
                    const int32 Idx = MH.FindMapIndexWithKey(&K);
                    if (Idx != INDEX_NONE) {
                        *reinterpret_cast<bool*>(MH.GetValuePtr(Idx)) = bPaid;
                    }
                }
            };
            SetupPlayer(KeyA, true, 500);
            SetupPlayer(KeyB, true, 500);
            SetupPlayer(KeyU, false, 500);

            auto GetCoins = [&](const FString& K) -> int32 {
                FStep2Call C(GM, TEXT("GetPlayerCoins"), InOutMissingFuncCalls);
                C.Set<FString>(TEXT("PlayerKey"), K);
                C.Exec();
                return C.Get<int32>(TEXT("Coins"));
            };
            auto GetRank = [&](const FString& K, int32 SkillID) -> int32 {
                FStep2Call C(GM, TEXT("GetPlayerSkillRank"), InOutMissingFuncCalls);
                C.Set<FString>(TEXT("PlayerKey"), K);
                C.Set<int32>(TEXT("SkillID"), SkillID);
                C.Exec();
                return C.Get<int32>(TEXT("Rank"));
            };
            auto SpawnFixed = [&](const TCHAR* Row, int32 Price, int32 Spot, bool bCur, bool bSG) {
                FStep2Call S(Mgr, TEXT("SpawnSoulAtSpot"), InOutMissingFuncCalls);
                S.Set<FName>(TEXT("RowName"), FName(Row));
                S.Set<int32>(TEXT("Price"), Price);
                S.Set<int32>(TEXT("SpotIndex"), Spot);
                S.SetBool(TEXT("bIsCursed"), bCur);
                S.SetBool(TEXT("bIsSilverOrGold"), bSG);
                S.Exec();
            };
            auto Buy = [&](const FString& K, int32 Spot, int32 ReplaceSlot, bool& OutOk, int32& OutCode) {
                FStep2Call P(Mgr, TEXT("TryPurchaseSoul"), InOutMissingFuncCalls);
                P.Set<FString>(TEXT("PlayerKey"), K);
                P.Set<AActor*>(TEXT("RequesterPS"), nullptr);
                P.Set<AActor*>(TEXT("RequesterChar"), nullptr);
                P.Set<int32>(TEXT("SpotIndex"), Spot);
                P.Set<int32>(TEXT("ReplaceSlotIndex"), ReplaceSlot);
                P.Exec();
                OutOk = P.GetBool(TEXT("bSuccess"));
                OutCode = P.Get<int32>(TEXT("FailCode"));
            };

            // 1. Pool filtering: Virtues present, Silver/Gold gated by Level (L1->none, L2->Silver, L3+Silver->Gold), Lust gated, Ice excluded
            {
                SetBoolP(GM, TEXT("bLustSoulUnlocked"), false);
                FStep2Call Pool1(Mgr, TEXT("BuildEligibleIntermissionPool"), InOutMissingFuncCalls);
                Pool1.Exec();
                TArray<FName> Rows1 = Pool1.Get<TArray<FName>>(TEXT("RowNames"));
                Check(Rows1.Contains(FName(TEXT("DA_Soul_Unique_Courage01"))) &&
                      Rows1.Contains(FName(TEXT("DA_Soul_Unique_Envy01"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Special_Silver01"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Special_Gold01"))) &&
                      Rows1.Contains(FName(TEXT("DA_Soul_Unique_Pride01"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Unique_Lust01"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Unique_Ice01"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Unique_Pride02"))) &&
                      !Rows1.Contains(FName(TEXT("DA_Soul_Common_Pride05"))),
                      FString::Printf(TEXT("Task 3: Pool L1R1 (no Overkill) gates Silver/Gold/Lust/Ice/RankUp/Boost (size=%d)"), Rows1.Num()));

                // At CurrentLevel=2 (after finishing L1), ONLY Silver01 unlocks (NEVER Gold01!)
                if (FIntProperty* PLv = CastField<FIntProperty>(GMCls->FindPropertyByName(TEXT("CurrentLevel")))) {
                    PLv->SetPropertyValue_InContainer(GM, 2);
                }
                FStep2Call PoolL2(Mgr, TEXT("BuildEligibleIntermissionPool"), InOutMissingFuncCalls);
                PoolL2.Exec();
                TArray<FName> RowsL2 = PoolL2.Get<TArray<FName>>(TEXT("RowNames"));
                Check(RowsL2.Contains(FName(TEXT("DA_Soul_Special_Silver01"))) &&
                      !RowsL2.Contains(FName(TEXT("DA_Soul_Special_Gold01"))),
                      TEXT("Task 3: Pool L2 unlocks Silver01 only (Gold01 gated until L3 + Silver owned)"));
                if (FIntProperty* PLv = CastField<FIntProperty>(GMCls->FindPropertyByName(TEXT("CurrentLevel")))) {
                    PLv->SetPropertyValue_InContainer(GM, 1);
                }

                SetBoolP(GM, TEXT("bLustSoulUnlocked"), true);
                FStep2Call Pool2(Mgr, TEXT("BuildEligibleIntermissionPool"), InOutMissingFuncCalls);
                Pool2.Exec();
                TArray<FName> Rows2 = Pool2.Get<TArray<FName>>(TEXT("RowNames"));
                Check(Rows2.Contains(FName(TEXT("DA_Soul_Unique_Lust01"))),
                      TEXT("Task 3: Lust01 unlocked in pool after bLustSoulUnlocked=true"));
            }

            // 2. Intermission spawns 3 unique souls + unpaid player rejected
            {
                FStep2Call Inter(Mgr, TEXT("OnIntermissionStarted"), InOutMissingFuncCalls);
                Inter.Exec();
                const int32 Cnt = GetIntP(Mgr, TEXT("LastIntermissionSpawnCount"));
                Check(Cnt == 3, FString::Printf(TEXT("Task 3: OnIntermissionStarted spawns 3 souls (got %d)"), Cnt));

                int32 FirstSpawnedSpot = 0;
                if (FArrayProperty* SpP = CastField<FArrayProperty>(Mgr->GetClass()->FindPropertyByName(TEXT("SpawnedSoulSpots")))) {
                    const TArray<int32>* SpArr = SpP->ContainerPtrToValuePtr<TArray<int32>>(Mgr);
                    if (SpArr && SpArr->Num() > 0) FirstSpawnedSpot = (*SpArr)[0];
                }
                bool bOk = false; int32 Code = -1;
                Buy(KeyU, FirstSpawnedSpot, -1, bOk, Code);
                Check(!bOk && Code == 2, FString::Printf(TEXT("Task 3: Unpaid player purchase rejected (ok=%d code=%d)"), bOk ? 1 : 0, Code));
            }

            // 3. Co-op Tier I (Pride01 unlocks Drink 50 globally) & Tier II-IV (personal rank 0->1->2->3, R4 cap, teammate 0->1, Common Pride05 unlocks)
            {
                FStep2Call ClearR(Mgr, TEXT("ResetForNewRun"), InOutMissingFuncCalls);
                ClearR.Exec();
                SpawnFixed(TEXT("DA_Soul_Unique_Pride01"), 50, 0, false, false);
                bool bOk = false; int32 Code = -1;
                Buy(KeyA, 0, -1, bOk, Code);
                FStep2Call IsUnl(Deck, TEXT("IsDrinkUnlocked"), InOutMissingFuncCalls);
                IsUnl.Set<int32>(TEXT("DrinkID"), 50);
                IsUnl.Exec();
                Check(bOk && Code == 0 && IsUnl.GetBool(TEXT("bUnlocked")) && GetCoins(KeyA) == 450,
                      FString::Printf(TEXT("Task 3: Pride01 bought by A, Drink 50 unlocked globally, coins=%d"), GetCoins(KeyA)));

                // Co-op race: Player B tries buying same spot 0 after A already bought it
                Buy(KeyB, 0, -1, bOk, Code);
                Check(!bOk && Code == 1 && GetCoins(KeyB) == 500,
                      FString::Printf(TEXT("Task 3: Co-op stale spot rejected cleanly without charging B (code=%d coins=%d)"), Code, GetCoins(KeyB)));

                // Rank up A to R4 (rank 3), verify 4th rejected and soul stays for B (rank 0->1)
                for (int32 r = 0; r < 3; ++r) {
                    SpawnFixed(TEXT("DA_Soul_Unique_Pride02"), 50, 1, false, false);
                    Buy(KeyA, 1, -1, bOk, Code);
                    Check(bOk && GetRank(KeyA, 8) == r + 1,
                          FString::Printf(TEXT("Task 3: Pride rank-up A -> %d (ok=%d)"), GetRank(KeyA, 8), bOk ? 1 : 0));
                }
                SpawnFixed(TEXT("DA_Soul_Unique_Pride02"), 50, 1, false, false);
                Buy(KeyA, 1, -1, bOk, Code);
                Check(!bOk && Code == 4 && GetRank(KeyA, 8) == 3,
                      FString::Printf(TEXT("Task 3: Pride rank-up blocked at R4 for A (code=%d)"), Code));
                Buy(KeyB, 1, -1, bOk, Code);
                Check(bOk && GetRank(KeyB, 8) == 1,
                      FString::Printf(TEXT("Task 3: Remaining Pride rank-up bought by teammate B -> rank %d"), GetRank(KeyB, 8)));

                // Now Common_Pride05 must be eligible in pool because A reached R4!
                FStep2Call Pool3(Mgr, TEXT("BuildEligibleIntermissionPool"), InOutMissingFuncCalls);
                Pool3.Exec();
                TArray<FName> Rows3 = Pool3.Get<TArray<FName>>(TEXT("RowNames"));
                Check(Rows3.Contains(FName(TEXT("DA_Soul_Common_Pride05"))) &&
                      !Rows3.Contains(FName(TEXT("DA_Soul_Unique_Pride01"))),
                      TEXT("Task 3: Pride01 omitted after unlock & Common_Pride05 eligible once A reached R4"));
            }

            // 4. Dareka raises basic cards 1, 2, 3
            {
                SpawnFixed(TEXT("DA_Soul_Unique_Dareka01"), 50, 2, false, false);
                bool bOk = false; int32 Code = -1;
                Buy(KeyA, 2, -1, bOk, Code);
                Check(bOk && GetRank(KeyA, 1) == 1 && GetRank(KeyA, 2) == 1 && GetRank(KeyA, 3) == 1,
                      TEXT("Task 3: Dareka raises basic cards 1, 2, 3 by +1"));
            }

            // 5. Silver01 + Gold01 (price 0, +1 HandLimit each, 0 soul slots!) + 3 Virtues fill 3/3 L1 SoulCap -> ReplaceSlot flow
            {
                bool bOk = false; int32 Code = -1;
                SpawnFixed(TEXT("DA_Soul_Special_Silver01"), 0, 3, false, true);
                Buy(KeyA, 3, -1, bOk, Code);
                Check(bOk, TEXT("Task 3: Silver01 bought for 0 coins (0 slots used)"));

                SpawnFixed(TEXT("DA_Soul_Special_Gold01"), 0, 4, false, true);
                Buy(KeyA, 4, -1, bOk, Code);
                Check(bOk, TEXT("Task 3: Gold01 bought for 0 coins (0 slots used)"));

                SpawnFixed(TEXT("DA_Soul_Unique_Charity01"), 50, 5, false, false);
                Buy(KeyA, 5, -1, bOk, Code);
                SpawnFixed(TEXT("DA_Soul_Unique_Hope01"), 50, 6, false, false);
                Buy(KeyA, 6, -1, bOk, Code);
                SpawnFixed(TEXT("DA_Soul_Unique_Faith01"), 50, 7, false, false);
                Buy(KeyA, 7, -1, bOk, Code);
                Check(bOk, TEXT("Task 3: 3 Virtues fill 3/3 L1 SoulCap even with Silver01+Gold01 owned"));

                // 4th slotted passive soul with ReplaceSlotIndex=-1 must return FailCode=10 (NeedReplace)
                SpawnFixed(TEXT("DA_Soul_Unique_Justice01"), 50, 6, false, false);
                Buy(KeyA, 6, -1, bOk, Code);
                Check(!bOk && Code == 10,
                      FString::Printf(TEXT("Task 3: 4th slotted passive soul triggers SoulCap replace modal (code=%d)"), Code));

                // Replace slotted index 2 (Faith01) with Justice01 -> succeeds, Silver01+Gold01 preserved, still 3 slotted souls
                Buy(KeyA, 6, 2, bOk, Code);
                Check(bOk && Code == 0,
                      FString::Printf(TEXT("Task 3: Replacing slotted index 2 succeeded (ok=%d code=%d)"), bOk ? 1 : 0, Code));

                FStep2Call Bon(Mgr, TEXT("GetPlayerSoulStatBonuses"), InOutMissingFuncCalls);
                Bon.Set<FString>(TEXT("PlayerKey"), KeyA);
                Bon.Exec();
                Check(Bon.Get<int32>(TEXT("AlcoholMaxBonus")) == 15 &&
                      Bon.Get<int32>(TEXT("HandLimitBonus")) == 2 &&
                      Bon.Get<int32>(TEXT("ActivePassiveCount")) == 3,
                      FString::Printf(TEXT("Task 3: Passive bonuses A: alc=%d hand=%d count=%d"),
                                      Bon.Get<int32>(TEXT("AlcoholMaxBonus")), Bon.Get<int32>(TEXT("HandLimitBonus")),
                                      Bon.Get<int32>(TEXT("ActivePassiveCount"))));
            }

            // 6. Cursed Souls (Iron Will queue when 8 spots full + personal Ice01->Ice02->Ice03 progression)
            {
                FStep2Call Clr(Mgr, TEXT("ResetForNewRun"), InOutMissingFuncCalls);
                Clr.Exec();
                for (int32 s = 0; s < 8; ++s) {
                    FStep2Call SpC(Mgr, TEXT("SpawnOrQueueCursedSoul"), InOutMissingFuncCalls);
                    SpC.Exec();
                    Check(SpC.Get<int32>(TEXT("AssignedSpot")) == s,
                          FString::Printf(TEXT("Task 3: Cursed Soul spot %d assigned"), s));
                }
                FStep2Call SpQ(Mgr, TEXT("SpawnOrQueueCursedSoul"), InOutMissingFuncCalls);
                SpQ.Exec();
                Check(SpQ.Get<int32>(TEXT("AssignedSpot")) == -1 && GetIntP(Mgr, TEXT("PendingCursedQueue")) == 1,
                      TEXT("Task 3: 9th Cursed Soul queued cleanly (AssignedSpot=-1, Queue=1)"));

                bool bOk = false; int32 Code = -1;
                Buy(KeyB, 0, -1, bOk, Code); // B gets Ice01 (+5 alc, +1 free); frees spot 0 -> pops queued Cursed Soul!
                Check(bOk && GetIntP(Mgr, TEXT("PendingCursedQueue")) == 0,
                      TEXT("Task 3: Buying Cursed Soul popped PendingCursedQueue -> 0"));
                Buy(KeyB, 1, -1, bOk, Code); // B gets Ice02 (+8 alc, +1 free)
                Buy(KeyB, 2, -1, bOk, Code); // B gets Ice03 (+12 alc, +1 free)
                Check(bOk, TEXT("Task 3: B progressed Ice01->Ice02->Ice03"));
                Buy(KeyB, 3, -1, bOk, Code); // 4th Cursed Soul rejected for B
                Check(!bOk && Code == 4, TEXT("Task 3: 4th Cursed Soul rejected (max 3 per player)"));

                FStep2Call BonB(Mgr, TEXT("GetPlayerSoulStatBonuses"), InOutMissingFuncCalls);
                BonB.Set<FString>(TEXT("PlayerKey"), KeyB);
                BonB.Exec();
                Check(BonB.Get<int32>(TEXT("AlcoholMaxBonus")) == 25 && BonB.Get<int32>(TEXT("FreeChangeBonus")) == 3,
                      FString::Printf(TEXT("Task 3: Ice01+02+03 totals B: alc=%d free=%d"),
                                      BonB.Get<int32>(TEXT("AlcoholMaxBonus")), BonB.Get<int32>(TEXT("FreeChangeBonus"))));
            }

            // 7. NextRoundEffect (Drunkard01, Blessed01, Miser01, Rejection01, Common_Pride05) + BattleCore sync + Expiry
            {
                FStep2Call Clr(Mgr, TEXT("ResetForNewRun"), InOutMissingFuncCalls);
                Clr.Exec();
                SetupPlayer(KeyA, true, 500);
                SpawnFixed(TEXT("DA_Soul_Common_Drunkard01"),  50, 0, false, false);
                SpawnFixed(TEXT("DA_Soul_Common_Blessed01"),   50, 1, false, false);
                SpawnFixed(TEXT("DA_Soul_Common_Miser01"),     50, 2, false, false);
                SpawnFixed(TEXT("DA_Soul_Common_Rejection01"), 50, 3, false, false);
                SpawnFixed(TEXT("DA_Soul_Common_Pride05"),     50, 4, false, false);
                bool bOk = false; int32 Code = -1;
                for (int32 s = 0; s < 5; ++s) { Buy(KeyA, s, -1, bOk, Code); Check(bOk, FString::Printf(TEXT("Task 3: Bought NextRound soul %d"), s)); }

                // Before round starts: NextRound effects are pending, not active yet
                FStep2Call BonPre(Mgr, TEXT("GetPlayerSoulStatBonuses"), InOutMissingFuncCalls);
                BonPre.Set<FString>(TEXT("PlayerKey"), KeyA);
                BonPre.Exec();
                Check(BonPre.Get<int32>(TEXT("AlcoholMaxBonus")) == 0 && FMath::IsNearlyEqual(BonPre.Get<float>(TEXT("CoinMult")), 1.0f, 0.01f),
                      TEXT("Task 3: Pending NextRound souls inactive until OnNewRoundStarting"));

                FStep2Call StartR(Mgr, TEXT("OnNewRoundStarting"), InOutMissingFuncCalls);
                StartR.Exec();
                FStep2Call ApplyBC(Mgr, TEXT("ApplyActivePlayerBonusesToBattleCore"), InOutMissingFuncCalls);
                ApplyBC.Set<FString>(TEXT("PlayerKey"), KeyA);
                ApplyBC.Exec();

                Check(GetIntP(Core, TEXT("PlayerAlcoholMax")) == 21 &&
                      GetIntP(Core, TEXT("PlayerFreeChangeCount")) == 1 &&
                      GetIntP(Core, TEXT("PlayerSoulAlcoholOffset")) == -3 &&
                      FMath::IsNearlyEqual(GetFloatP(Core, TEXT("PlayerCoinMultSoul")), 2.0f, 0.01f),
                      FString::Printf(TEXT("Task 3: Active NextRound applied to BattleCore (alcMax=%d free=%d off=%d mult=%.1f)"),
                                      GetIntP(Core, TEXT("PlayerAlcoholMax")), GetIntP(Core, TEXT("PlayerFreeChangeCount")),
                                      GetIntP(Core, TEXT("PlayerSoulAlcoholOffset")), GetFloatP(Core, TEXT("PlayerCoinMultSoul"))));

                // Verify DeckAndRules->BoostedSpecialDrinkIDs contains 50 (Pride05)
                FArrayProperty* BoostP = CastField<FArrayProperty>(Deck->GetClass()->FindPropertyByName(TEXT("BoostedSpecialDrinkIDs")));
                const TArray<int32>* BoostArr = BoostP ? BoostP->ContainerPtrToValuePtr<TArray<int32>>(Deck) : nullptr;
                Check(BoostArr != nullptr && BoostArr->Contains(50),
                      TEXT("Task 3: Common_Pride05 populated DeckAndRules->BoostedSpecialDrinkIDs with Drink 50"));

                // Expiry after round ends
                FStep2Call EndC(Mgr, TEXT("OnRoundEndedCleanup"), InOutMissingFuncCalls);
                EndC.Exec();
                FStep2Call MultPost(Mgr, TEXT("GetPlayerVictoryCoinMult"), InOutMissingFuncCalls);
                MultPost.Set<FString>(TEXT("PlayerKey"), KeyA);
                MultPost.Exec();
                Check(FMath::IsNearlyEqual(MultPost.Get<float>(TEXT("ReturnValue")), 1.0f, 0.01f) &&
                      BoostArr != nullptr && BoostArr->Num() == 0,
                      TEXT("Task 3: OnRoundEndedCleanup expired NextRound buffs & cleared BoostedSpecialDrinkIDs"));
            }

            // 8. Rabbit +50 coins (capped at 999) + double-collect guard
            {
                SetupPlayer(KeyA, true, 970);
                FStep2Call SpR(Mgr, TEXT("SpawnRabbitAtSpot"), InOutMissingFuncCalls);
                SpR.Set<int32>(TEXT("SpotIndex"), 0);
                SpR.Exec();

                FStep2Call Col1(Mgr, TEXT("TryCollectRabbit"), InOutMissingFuncCalls);
                Col1.Set<FString>(TEXT("PlayerKey"), KeyA);
                Col1.Set<AActor*>(TEXT("RequesterChar"), nullptr);
                Col1.Exec();
                Check(Col1.GetBool(TEXT("ReturnValue")) && GetCoins(KeyA) == 999,
                      FString::Printf(TEXT("Task 3: Rabbit grants +50 coins clamped at 999 (got %d)"), GetCoins(KeyA)));

                FStep2Call Col2(Mgr, TEXT("TryCollectRabbit"), InOutMissingFuncCalls);
                Col2.Set<FString>(TEXT("PlayerKey"), KeyB);
                Col2.Set<AActor*>(TEXT("RequesterChar"), nullptr);
                Col2.Exec();
                Check(!Col2.GetBool(TEXT("ReturnValue")), TEXT("Task 3: Double-collect on Rabbit rejected cleanly"));
            }

            // =====================================================================
            // Task 4: End-to-End Integration (GM, PlayerBridge, BattleCore, SSOT)
            // =====================================================================
            {
                UClass* BridgeCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
                Check(GMCls->FindPropertyByName(TEXT("SoulAndRabbitManager")) != nullptr &&
                      GMCls->FindFunctionByName(TEXT("Server_HandleReplaceSoulSlot")) != nullptr,
                      TEXT("Task 4: GameManager exposes SoulAndRabbitManager & Server_HandleReplaceSoulSlot"));
                Check(BridgeCls != nullptr &&
                      BridgeCls->FindFunctionByName(TEXT("Server_ReplaceSoulSlot")) != nullptr &&
                      BridgeCls->FindFunctionByName(TEXT("Client_OpenSoulReplaceModal")) != nullptr,
                      TEXT("Task 4: PlayerBridge exposes Server_ReplaceSoulSlot & Client_OpenSoulReplaceModal"));
                Check(CoreCls->FindPropertyByName(TEXT("LastBaseVictoryReward")) != nullptr,
                      TEXT("Task 4: BattleCore exposes LastBaseVictoryReward"));

                // Wire GM->SoulAndRabbitManager = Mgr and verify co-op Miser01 x2 isolation in AwardVictoryToParticipants
                SetObjP(GM, TEXT("SoulAndRabbitManager"), Mgr);
                FStep2Call Clr4(Mgr, TEXT("ResetForNewRun"), InOutMissingFuncCalls);
                Clr4.Exec();
                SetupPlayer(KeyA, true, 100);
                SetupPlayer(KeyB, true, 100);

                // Only Player B buys Miser01 -> OnNewRoundStarting promotes it for B only
                SpawnFixed(TEXT("DA_Soul_Common_Miser01"), 50, 0, false, false);
                bool bOkM = false; int32 CodeM = -1;
                Buy(KeyB, 0, -1, bOkM, CodeM); // B coins: 100 -> 50
                FStep2Call StartM(Mgr, TEXT("OnNewRoundStarting"), InOutMissingFuncCalls);
                StartM.Exec();

                // Both A and B participate in round, then AwardVictoryToParticipants(50, 1)
                for (const FString& PK : { KeyA, KeyB }) {
                    FStep2Call MkP(GM, TEXT("MarkPlayerParticipatedInRound"), InOutMissingFuncCalls);
                    MkP.Set<FString>(TEXT("PlayerKey"), PK);
                    MkP.Exec();
                }
                FStep2Call AwV(GM, TEXT("AwardVictoryToParticipants"), InOutMissingFuncCalls);
                AwV.Set<int32>(TEXT("RewardCoins"), 50);
                AwV.Set<int32>(TEXT("WonLevel"), 1);
                AwV.Exec();
                Check(GetCoins(KeyA) == 150 && GetCoins(KeyB) == 150,
                      FString::Printf(TEXT("Task 4: Co-op Miser01 isolation: A=100+50=%d, B=50+100=%d"),
                                      GetCoins(KeyA), GetCoins(KeyB)));

                // Verify TrySpawnOrQueueCursedSoul on GM spawns real soul actor via SoulAndRabbitManager
                FStep2Call SpCS(GM, TEXT("TrySpawnOrQueueCursedSoul"), InOutMissingFuncCalls);
                SpCS.Exec();
                FArrayProperty* ActArrP = CastField<FArrayProperty>(Mgr->GetClass()->FindPropertyByName(TEXT("SpawnedSoulActors")));
                const TArray<AActor*>* SpawnedArr = ActArrP ? ActArrP->ContainerPtrToValuePtr<TArray<AActor*>>(Mgr) : nullptr;
                Check(SpawnedArr != nullptr && SpawnedArr->Num() == 1,
                      FString::Printf(TEXT("Task 4: GM->TrySpawnOrQueueCursedSoul spawned 1 real SoulActor (got %d)"),
                                      SpawnedArr ? SpawnedArr->Num() : -1));

                // Verify ResetRunProgressPreserveMeta resets SoulAndRabbitManager & clears actors
                FStep2Call RstGM(GM, TEXT("ResetRunProgressPreserveMeta"), InOutMissingFuncCalls);
                RstGM.Exec();
                Check(SpawnedArr != nullptr && SpawnedArr->Num() == 0,
                      FString::Printf(TEXT("Task 4: ResetRunProgressPreserveMeta cleared SoulAndRabbitManager actors (got %d)"),
                                      SpawnedArr ? SpawnedArr->Num() : -1));
            }

            Mgr->Destroy();
            Core->Destroy();
            Deck->Destroy();
            GM->Destroy();
        }
    }

    Failures += DGRVerifyStep2Fixes::RunAll(World, InOutMissingFuncCalls);
    return Failures;
}

} // namespace DGRVerifyStep2
