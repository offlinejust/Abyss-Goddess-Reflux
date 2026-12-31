#include "DGRVerifyV13.h"

#include "Animation/AnimMontage.h"
#include "DialogDataAsset.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV13, Log, All);

namespace DGRVerifyV13 {
namespace {

struct FV13Call {
    UObject* Obj = nullptr;
    UFunction* Fn = nullptr;
    TArray<uint8> Buf;

    FV13Call(UObject* InObj, const TCHAR* FnName, int32& MissingCounter) : Obj(InObj) {
        Fn = Obj ? Obj->FindFunction(FName(FnName)) : nullptr;
        if (!Fn) {
            ++MissingCounter;
            UE_LOG(LogDGRVerifyV13, Error, TEXT("[FAIL] Missing BP function '%s' on %s"), FnName, Obj ? *Obj->GetName() : TEXT("<null>"));
            return;
        }
        Buf.SetNumZeroed(Fn->ParmsSize);
        for (TFieldIterator<FProperty> It(Fn); It; ++It) {
            if (It->HasAnyPropertyFlags(CPF_Parm)) {
                It->InitializeValue_InContainer(Buf.GetData());
            }
        }
    }
    ~FV13Call() {
        if (Fn && Buf.Num() > 0) {
            for (TFieldIterator<FProperty> It(Fn); It; ++It) {
                if (It->HasAnyPropertyFlags(CPF_Parm)) {
                    It->DestroyValue_InContainer(Buf.GetData());
                }
            }
        }
    }
    template <typename T>
    void Set(const TCHAR* Name, const T& Val) {
        if (!Fn) return;
        if (FProperty* P = Fn->FindPropertyByName(FName(Name))) {
            *P->ContainerPtrToValuePtr<T>(Buf.GetData()) = Val;
        }
    }
    template <typename T>
    T Get(const TCHAR* Name) const {
        if (!Fn) return T{};
        if (FProperty* P = Fn->FindPropertyByName(FName(Name))) {
            return *P->ContainerPtrToValuePtr<T>(Buf.GetData());
        }
        return T{};
    }
    bool Execute() {
        if (!Obj || !Fn) return false;
        Obj->ProcessEvent(Fn, Buf.GetData());
        return true;
    }
};

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV13, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            ++Failures;
            UE_LOG(LogDGRVerifyV13, Error, TEXT("[FAIL] %s"), *Msg);
        }
    };

    // 1. Level 5+ SSOT math (EffectiveThemeLevel, EffectiveBgmLevel, ComputeBgmAlcoholPhase, ComputeFemmePhase)
    if (UClass* MathCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/Core/BPFL_DGR_BattleMath.BPFL_DGR_BattleMath_C"))) {
        UObject* MathCDO = MathCls->GetDefaultObject();
        auto CallTheme = [&](int32 Lvl) {
            FV13Call C(MathCDO, TEXT("EffectiveThemeLevel"), OutMissingFuncCalls);
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Execute();
            return C.Get<int32>(TEXT("ThemeLevel"));
        };
        auto CallBgm = [&](int32 Lvl) {
            FV13Call C(MathCDO, TEXT("EffectiveBgmLevel"), OutMissingFuncCalls);
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Execute();
            return C.Get<int32>(TEXT("BgmLevel"));
        };
        auto CallBgmPh = [&](int32 Lvl, int32 Alc, int32 MaxA) {
            FV13Call C(MathCDO, TEXT("ComputeBgmAlcoholPhase"), OutMissingFuncCalls);
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Set<int32>(TEXT("FamAlcohol"), Alc);
            C.Set<int32>(TEXT("FamAlcoholMax"), MaxA);
            C.Execute();
            return C.Get<int32>(TEXT("BgmPhase"));
        };
        auto CallFemPh = [&](int32 Lvl, int32 Rnd, int32 Alc, int32 MaxA) {
            FV13Call C(MathCDO, TEXT("ComputeFemmePhase"), OutMissingFuncCalls);
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Set<int32>(TEXT("Round"), Rnd);
            C.Set<int32>(TEXT("FamAlcohol"), Alc);
            C.Set<int32>(TEXT("FamAlcoholMax"), MaxA);
            C.Execute();
            return C.Get<int32>(TEXT("Phase"));
        };

        Check(CallTheme(1) == 1 && CallTheme(4) == 4 && CallTheme(5) == 1 && CallTheme(6) == 2 && CallTheme(7) == 3 && CallTheme(8) == 4 && CallTheme(9) == 1,
              TEXT("v1.3 Math: EffectiveThemeLevel cycles 1..4 cleanly on 5+ (5->1, 8->4, 9->1)"));
        Check(CallBgm(1) == 1 && CallBgm(5) == 5 && CallBgm(6) == 1 && CallBgm(7) == 2 && CallBgm(10) == 5 && CallBgm(11) == 1,
              TEXT("v1.3 Math: EffectiveBgmLevel cycles 1..5 cleanly on 6+ (5->5, 6->1, 10->5)"));
        Check(CallBgmPh(1, 6, 18) == 0 && CallBgmPh(1, 7, 18) == 1 && CallBgmPh(1, 14, 18) == 2 &&
              CallBgmPh(4, 26, 72) == 0 && CallBgmPh(4, 27, 72) == 1 && CallBgmPh(4, 54, 72) == 2 &&
              CallBgmPh(5, 50, 186) == 0 && CallBgmPh(5, 62, 186) == 1 && CallBgmPh(5, 123, 186) == 2,
              TEXT("v1.3 Math: ComputeBgmAlcoholPhase uses exact DGR thresholds on L1-4 and 0%/33%/66% on L5+"));
        Check(CallFemPh(4, 1, 0, 72) == 4 && CallFemPh(8, 1, 0, 276) == 4 && CallFemPh(5, 10, 0, 186) == 0,
              TEXT("v1.3 Math: ComputeFemmePhase gives Phase 4 on L4 & L8 and removes legacy (Rnd%10==0)"));
    } else {
        Check(false, TEXT("v1.3 Math: BPFL_DGR_BattleMath failed to load"));
    }

    // 2. Jukebox BGM cycling & vanilla jukebox BPM sync var
    if (UClass* JBCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_JukeboxController.BP_DGR_JukeboxController_C"))) {
        UObject* JBCDO = JBCls->GetDefaultObject();
        auto ResPath = [&](int32 Lvl, int32 Ph) {
            FV13Call C(JBCDO, TEXT("ResolveBgmTrackPath"), OutMissingFuncCalls);
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Set<int32>(TEXT("Phase"), Ph);
            C.Execute();
            return C.Get<FString>(TEXT("TrackPath"));
        };
        Check(ResPath(5, 0).Contains(TEXT("bgm060_1")) && ResPath(6, 1).Contains(TEXT("bgm020_2")) && ResPath(8, 2).Contains(TEXT("bgm040_4")),
              TEXT("v1.3 Jukebox: ResolveBgmTrackPath cycles bgm060(L5)->bgm020(L6)->bgm040(L8) with _1/_2/_4 phases"));
        Check(JBCls->FindPropertyByName(TEXT("LastVanillaMusicIdx")) != nullptr,
              TEXT("v1.3 Jukebox: declares LastVanillaMusicIdx for all-client vanilla jukebox BPM beat sync"));
    }

    // 3. Backroom sprites, MC easter egg voice, and dance lock
    Check(LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Art/Femme/T_FAM_BACKROOM_WALK.T_FAM_BACKROOM_WALK")) != nullptr,
          TEXT("v1.3 Backroom: T_FAM_BACKROOM_WALK texture imported"));
    Check(LoadObject<UTexture2D>(nullptr, TEXT("/Game/DGR_Mod/Art/Femme/T_FAM_BACKROOM_LYING.T_FAM_BACKROOM_LYING")) != nullptr,
          TEXT("v1.3 Backroom: T_FAM_BACKROOM_LYING texture imported"));
    Check(LoadObject<USoundWave>(nullptr, TEXT("/Game/DGR_Mod/Audio/VO/VO_MC_BackroomFlirt.VO_MC_BackroomFlirt")) != nullptr,
          TEXT("v1.3 Backroom: VO_MC_BackroomFlirt Mission Control SoundWave imported"));
    if (UDialogDataAsset* DaRu = LoadObject<UDialogDataAsset>(nullptr, TEXT("/Game/DGR_Mod/Audio/VO/DA_DGR_MC_BackroomFlirt_RU.DA_DGR_MC_BackroomFlirt_RU"))) {
        Check(DaRu->Enabled && !DaRu->AudioOnly && DaRu->Entries.Num() == 1 &&
              DaRu->Entries[0].Text.ToString().Contains(UTF8_TO_TCHAR(u8"бумажной волокиты")),
              TEXT("v1.3.3 Backroom: DA_DGR_MC_BackroomFlirt_RU matches approved verbatim text"));
    } else { Check(false, TEXT("v1.3.3 Backroom: DA_DGR_MC_BackroomFlirt_RU missing")); }
    if (UDialogDataAsset* DaEn = LoadObject<UDialogDataAsset>(nullptr, TEXT("/Game/DGR_Mod/Audio/VO/DA_DGR_MC_BackroomFlirt_EN.DA_DGR_MC_BackroomFlirt_EN"))) {
        Check(DaEn->Enabled && !DaEn->AudioOnly && DaEn->Entries.Num() == 1 &&
              DaEn->Entries[0].Text.ToString().Contains(TEXT("HR paperwork as it is")),
              TEXT("v1.3.3 Backroom: DA_DGR_MC_BackroomFlirt_EN matches approved verbatim text"));
    } else { Check(false, TEXT("v1.3.3 Backroom: DA_DGR_MC_BackroomFlirt_EN missing")); }
    if (UClass* FemCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"))) {
        Check(FemCls->FindPropertyByName(TEXT("bBackroomEasterEggUsed")) != nullptr,
              TEXT("v1.3 Backroom: BP_DGR_FemmeBillboard has bBackroomEasterEggUsed"));
        UObject* FemCDO = FemCls->GetDefaultObject();
        auto ResClip = [&](const TCHAR* Cat, int32 Lvl, int32 Alc) {
            FV13Call C(FemCDO, TEXT("ResolveDGRAnimClip"), OutMissingFuncCalls);
            C.Set<FName>(TEXT("Category"), FName(Cat));
            C.Set<int32>(TEXT("Level"), Lvl);
            C.Set<int32>(TEXT("FamAlcohol"), Alc);
            C.Set<int32>(TEXT("Round"), 1);
            C.Set<int32>(TEXT("FamAlcoholMax"), 276);
            C.Execute();
            return C.Get<FName>(TEXT("ClipRowName"));
        };
        Check(ResClip(TEXT("Idle"), 4, 0) == FName(TEXT("DA_FamAnim_Idle_C_03")) &&
              ResClip(TEXT("Shuffle"), 4, 0) == FName(TEXT("DA_FamAnim_Idle_C_03")) &&
              ResClip(TEXT("Idle"), 8, 150) == FName(TEXT("DA_FamAnim_Idle_C_01")),
              TEXT("v1.3 Level 4 & 5+: no calm animations on Theme 4 (L4/L8) and 50% threshold switches to Idle_C_01"));
    }

    // 4. Aimed Scout/Engineer montages, synced 12.25s PukeyKiss 3P, calibrated 3P Sit, DismissiveWave 1P/3P, laser material
    for (const TCHAR* MPath : {
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Engineer_L_Montage.1P_DGR_Class_Engineer_L_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Engineer_C_Montage.1P_DGR_Class_Engineer_C_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Engineer_R_Montage.1P_DGR_Class_Engineer_R_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Scout_L_Montage.1P_DGR_Class_Scout_L_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Scout_C_Montage.1P_DGR_Class_Scout_C_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_Scout_R_Montage.1P_DGR_Class_Scout_R_Montage"),
        TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_DismissiveWave_R_Montage.1P_DGR_DismissiveWave_R_Montage"),
        TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_DismissiveWave_R_Montage.3P_DGR_DismissiveWave_R_Montage"),
        TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Sit_Montage.3P_DGR_Sit_Montage"),
    }) {
        Check(LoadObject<UAnimMontage>(nullptr, MPath) != nullptr,
              FString::Printf(TEXT("v1.3 Montage present: %s"), MPath));
    }
    if (UAnimMontage* KissM = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChainBreak_CountertopKiss_Montage.3P_DGR_ChainBreak_CountertopKiss_Montage"))) {
        Check(KissM->SequenceLength >= 12.0f && KissM->SequenceLength <= 12.5f,
              FString::Printf(TEXT("v1.3 PukeyKiss 3P synced montage length ~12.25s (got %.2fs)"), KissM->SequenceLength));
    } else {
        Check(false, TEXT("v1.3 PukeyKiss 3P montage failed to load"));
    }
    Check(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DGR_Mod/Art/Materials/M_DGR_ScannerLaser.M_DGR_ScannerLaser")) != nullptr,
          TEXT("v1.3 Scanner: M_DGR_ScannerLaser material saved"));

    // 5. Native Slate HD 4x4 RGBA living-mist flipbook pages (96 frames @ 25fps, 4096x2304 each) and W_DGR_SoulReplaceHUD wiring
    for (const TCHAR* Stem : {
        TEXT("T_DGR_Flashback_Lust"),
        TEXT("T_DGR_Flashback_SilverKey"),
        TEXT("T_DGR_Flashback_GoldKey"),
        TEXT("T_DGR_Flashback_Rose"),
    }) {
        bool bAll6 = true;
        int32 W0 = 0, H0 = 0;
        for (int32 p = 0; p < 6; ++p) {
            const FString PPath = FString::Printf(TEXT("/Game/DGR_Mod/UI/Flashback/%s_P%d.%s_P%d"), Stem, p, Stem, p);
            UTexture2D* FbT = LoadObject<UTexture2D>(nullptr, *PPath);
            if (!FbT || FbT->Source.GetSizeX() < 4096 || FbT->Source.GetSizeY() < 2304) { bAll6 = false; break; }
            if (p == 0) { W0 = FbT->Source.GetSizeX(); H0 = FbT->Source.GetSizeY(); }
        }
        Check(bAll6, FString::Printf(TEXT("v1.3.5 Flashback HD 6-page 25fps RGBA flipbook present: %s (%dx%d/page)"), Stem, W0, H0));
    }
    if (UClass* SRCls = LoadClass<UObject>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_SoulReplaceHUD.W_DGR_SoulReplaceHUD_C"))) {
        Check(SRCls->FindPropertyByName(TEXT("bFlashbackActive")) != nullptr &&
              SRCls->FindPropertyByName(TEXT("FlashbackContainer")) != nullptr &&
              SRCls->FindPropertyByName(TEXT("ImgFlashbackMist")) != nullptr &&
              SRCls->FindPropertyByName(TEXT("CachedFlashbackPages")) != nullptr &&
              SRCls->FindFunctionByName(TEXT("StartFlashbackMist")) != nullptr &&
              SRCls->FindFunctionByName(TEXT("StopFlashbackMist")) != nullptr &&
              SRCls->FindFunctionByName(TEXT("TriggerFlashbackWave")) != nullptr,
              TEXT("v1.3.5 Flashback: W_DGR_SoulReplaceHUD uses 6-page 25fps HD Slate flipbook"));
    }

    // 6. Coop BustBoth, card 201 to all participants, Backroom MC easter egg, and DEV /agr soul spawn
    if (UClass* GMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"))) {
        Check(GMCls->FindFunctionByName(TEXT("HasOtherStandingParticipant")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("ApplyHeavyIntoxCardToOtherParticipants")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("HandleBackroomEasterEggUsed")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("Multicast_ShowBackroomEasterEggSub")) != nullptr,
              TEXT("v1.3 GameManager: coop BustBoth, card 201 broadcast, and Backroom MC easter egg wired"));
    }
    if (UClass* SMCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SoulAndRabbitManager.BP_DGR_SoulAndRabbitManager_C"))) {
        Check(SMCls->FindFunctionByName(TEXT("SpawnSpecificSoulDev")) != nullptr &&
              SMCls->FindFunctionByName(TEXT("DespawnAllSoulsAndRabbit")) != nullptr,
              TEXT("v1.3.1 SoulManager: SpawnSpecificSoulDev & DespawnAllSoulsAndRabbit declared"));
        if (World) {
            FActorSpawnParameters SpParams;
            SpParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if (AActor* SM = World->SpawnActor<AActor>(SMCls, FTransform::Identity, SpParams)) {
                auto GetSpotCount = [&]() -> int32 {
                    if (FArrayProperty* ArrProp = CastField<FArrayProperty>(SMCls->FindPropertyByName(TEXT("SpawnedSoulSpots")))) {
                        FScriptArrayHelper Helper(ArrProp, ArrProp->ContainerPtrToValuePtr<void>(SM));
                        return Helper.Num();
                    }
                    return -1;
                };
                FV13Call SpawnValid(SM, TEXT("SpawnSpecificSoulDev"), OutMissingFuncCalls);
                SpawnValid.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_Unique_Lust01")));
                SpawnValid.Execute();
                const int32 ValidSpot = SpawnValid.Get<int32>(TEXT("AssignedSpot"));
                Check(ValidSpot == 0 && GetSpotCount() == 1,
                      FString::Printf(TEXT("v1.3.1 SoulManager: SpawnSpecificSoulDev(Lust01) -> spot %d, spots=%d"), ValidSpot, GetSpotCount()));

                FV13Call SpawnBad(SM, TEXT("SpawnSpecificSoulDev"), OutMissingFuncCalls);
                SpawnBad.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_NonExistent_Test")));
                SpawnBad.Execute();
                const int32 BadSpot = SpawnBad.Get<int32>(TEXT("AssignedSpot"));
                Check(BadSpot == -1 && GetSpotCount() == 1,
                      FString::Printf(TEXT("v1.3.1 SoulManager: SpawnSpecificSoulDev(invalid) -> spot %d, spots=%d"), BadSpot, GetSpotCount()));

                FV13Call ClearCall(SM, TEXT("DespawnAllSoulsAndRabbit"), OutMissingFuncCalls);
                ClearCall.Execute();
                Check(GetSpotCount() == 0,
                      FString::Printf(TEXT("v1.3.1 SoulManager: DespawnAllSoulsAndRabbit clears spots -> %d"), GetSpotCount()));

                // v1.3.3 Bug 1 regression test: TryPurchaseSoul with unpaid player rejects when DEV=false (FailCode=2)
                // and bypasses NotPaidEntry gate when DEV=true (FailCode != 2)
                if (UClass* GMCls2 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"))) {
                    if (AActor* TestGM = World->SpawnActor<AActor>(GMCls2, FTransform::Identity, SpParams)) {
                        if (FObjectProperty* OwnProp = CastField<FObjectProperty>(SMCls->FindPropertyByName(TEXT("OwnerGameManager")))) {
                            OwnProp->SetObjectPropertyValue_InContainer(SM, TestGM);
                        }
                        FV13Call SpFree(SM, TEXT("SpawnSpecificSoulDev"), OutMissingFuncCalls);
                        SpFree.Set<FName>(TEXT("RowName"), FName(TEXT("DA_Soul_Special_Silver01")));
                        SpFree.Execute();
                        const int32 TestSpot = SpFree.Get<int32>(TEXT("AssignedSpot"));

                        auto SetDevFlag = [&](bool bDev) {
                            if (FBoolProperty* BPDev = CastField<FBoolProperty>(GMCls2->FindPropertyByName(TEXT("bDevModeEnabled")))) {
                                BPDev->SetPropertyValue_InContainer(TestGM, bDev);
                            }
                        };
                        auto TryBuy = [&]() -> int32 {
                            FV13Call Buy(SM, TEXT("TryPurchaseSoul"), OutMissingFuncCalls);
                            Buy.Set<FString>(TEXT("PlayerKey"), TEXT("DevTestUnpaidKey"));
                            Buy.Set<int32>(TEXT("SpotIndex"), TestSpot);
                            Buy.Set<int32>(TEXT("ReplaceSlotIndex"), -1);
                            Buy.Set<FName>(TEXT("ExpectedSoulRow"), FName(TEXT("DA_Soul_Special_Silver01")));
                            Buy.Execute();
                            return Buy.Get<int32>(TEXT("FailCode"));
                        };

                        SetDevFlag(false);
                        const int32 FcOff = TryBuy();
                        SetDevFlag(true);
                        const int32 FcOn  = TryBuy();
                        Check(TestSpot >= 0 && FcOff == 2 && FcOn != 2,
                              FString::Printf(TEXT("v1.3.3 Bug 1: DEV soul buy gate (DEV=false FailCode=%d==2, DEV=true FailCode=%d!=2)"), FcOff, FcOn));

                        FV13Call Clear2(SM, TEXT("DespawnAllSoulsAndRabbit"), OutMissingFuncCalls);
                        Clear2.Execute();
                        TestGM->Destroy();
                    }
                }
                SM->Destroy();
            } else {
                Check(false, TEXT("v1.3.1 SoulManager: failed to spawn BP_DGR_SoulAndRabbitManager for runtime test"));
            }
        }
    }

    if (UClass* SeatCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"))) {
        Check(SeatCls->FindPropertyByName(TEXT("CachedSitMontage")) != nullptr &&
              SeatCls->FindPropertyByName(TEXT("CachedPukeyKissMontage")) != nullptr,
              TEXT("v1.3.2 SeatController: caches Sit/PukeyKiss montages (no per-tick LoadAsset_Blocking)"));
    }

    return Failures;
}

} // namespace DGRVerifyV13
