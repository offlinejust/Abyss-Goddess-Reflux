#include "DGRVerifyStep2Souls.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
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
        Check(FMath::IsNearlyEqual(R0.X, 2693.4f, 1.0f) && FMath::IsNearlyEqual(R0.Z, -515.0f, 1.0f),
              FString::Printf(TEXT("Task 1: Rabbit spot 0 = (%.1f, %.1f, %.1f)"), R0.X, R0.Y, R0.Z));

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
        AActor* SoulA = World->SpawnActor<AActor>(SoulActorCls, FVector(2693.4f, -688.9f, -620.0f), FRotator::ZeroRotator, SP);
        Check(SoulA != nullptr, TEXT("Task 2: BP_DGR_SoulActor spawns cleanly"));
        if (SoulA) {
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

            UStaticMeshComponent* BM = nullptr;
            TArray<UStaticMeshComponent*> Meshes;
            SoulA->GetComponents<UStaticMeshComponent>(Meshes);
            if (Meshes.Num() > 0) BM = Meshes[0];
            Check(BM != nullptr && BM->bRenderCustomDepth && BM->CustomDepthStencilValue == 252,
                  FString::Printf(TEXT("Task 2: SoulActor normal CustomDepth=%d Stencil=%d (expected 252)"),
                                  BM ? (BM->bRenderCustomDepth ? 1 : 0) : -1, BM ? BM->CustomDepthStencilValue : -1));

            FStep2Call InitSG(SoulA, TEXT("InitSoulActor"), InOutMissingFuncCalls);
            InitSG.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_Soul_Special_Silver01")));
            InitSG.Set<int32>(TEXT("InPrice"), 0);
            InitSG.Set<int32>(TEXT("InSpotIndex"), 1);
            InitSG.SetBool(TEXT("bInCursed"), false);
            InitSG.SetBool(TEXT("bInSilverOrGold"), true);
            InitSG.Exec();
            Check(BM != nullptr && BM->CustomDepthStencilValue == 253,
                  FString::Printf(TEXT("Task 2: SoulActor Silver/Gold Stencil=%d (expected 253)"),
                                  BM ? BM->CustomDepthStencilValue : -1));

            FStep2Call InitCur(SoulA, TEXT("InitSoulActor"), InOutMissingFuncCalls);
            InitCur.Set<FName>(TEXT("InRowName"), FName(TEXT("DA_Soul_Unique_Ice01")));
            InitCur.Set<int32>(TEXT("InPrice"), 10);
            InitCur.Set<int32>(TEXT("InSpotIndex"), 2);
            InitCur.SetBool(TEXT("bInCursed"), true);
            InitCur.SetBool(TEXT("bInSilverOrGold"), false);
            InitCur.Exec();
            Check(BM != nullptr && BM->CustomDepthStencilValue == 254,
                  FString::Printf(TEXT("Task 2: SoulActor Cursed Stencil=%d (expected 254)"),
                                  BM ? BM->CustomDepthStencilValue : -1));

            SoulA->Destroy();
        }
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
              ReplaceCls->FindPropertyByName(TEXT("CurrentSlotCount")) != nullptr,
              TEXT("Task 2: W_DGR_SoulReplaceHUD exposes OpenReplaceModal, CloseReplaceModal, PendingSpotIndex, CurrentSlotCount"));
    }

    return Failures;
}

} // namespace DGRVerifyStep2
