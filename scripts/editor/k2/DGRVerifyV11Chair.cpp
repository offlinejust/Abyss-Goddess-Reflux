#include "DGRVerifyV11Chair.h"
#include "DGRTestHarness.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV11Chair, Log, All);

namespace DGRVerifyV11Chair {
namespace {

UObject* GetObj(UObject* Obj, FName Name) {
    if (!Obj) return nullptr;
    if (FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetObjectPropertyValue_InContainer(Obj);
    }
    return nullptr;
}

bool GetBool(UObject* Obj, FName Name, bool Def = false) {
    if (!Obj) return Def;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

float GetFloat(UObject* Obj, FName Name, float Def = 0.0f) {
    if (!Obj) return Def;
    if (FFloatProperty* P = CastField<FFloatProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

int32 GetInt(UObject* Obj, FName Name, int32 Def = 0) {
    if (!Obj) return Def;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV11Chair, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyV11Chair, Error, TEXT("[FAIL] %s"), *Msg);
            ++Failures;
        }
    };

    // 1. Codex assets imported: Restraint Stool, Flower Chains (781 bones + fixed bounds), Bind Anim (3s), 3P Sit Montage (2.4s, DefaultSlot, no auto-blend-out)
    {
        UStaticMesh* StoolSM      = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_RestraintStool.SM_DGR_RestraintStool"));
        USkeletalMesh* ChainsSK   = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SK_DGR_FlowerChains.SK_DGR_FlowerChains"));
        UAnimSequence* ChainsAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/DGR_Mod/Animations/Props/A_DGR_FlowerChains_Bind.A_DGR_FlowerChains_Bind"));
        UAnimMontage* SitMontage  = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Sit_Montage.3P_DGR_Sit_Montage"));

        const bool bStoolOk = StoolSM != nullptr && StoolSM->GetStaticMaterials().Num() >= 4 &&
                              StoolSM->GetNumVertices(0) > 1000 &&
                              StoolSM->GetBodySetup() != nullptr &&
                              StoolSM->GetBodySetup()->AggGeom.GetElementCount() > 0;
        const float ChainsMinZ = ChainsSK ? (ChainsSK->GetBounds().Origin.Z - ChainsSK->GetBounds().BoxExtent.Z) : 0.0f;
        const bool bChainsOk = ChainsSK != nullptr && ChainsSK->RefSkeleton.GetNum() >= 780 &&
                               ChainsSK->Materials.Num() >= 1 && ChainsSK->Materials[0].MaterialInterface != nullptr &&
                               ChainsSK->Materials[0].MaterialInterface->GetName() == TEXT("M_DGR_Chains_Platinum") &&
                               ChainsMinZ <= -700.0f;
        const bool bBindAnimOk = ChainsAnim != nullptr && FMath::IsNearlyEqual(ChainsAnim->GetPlayLength(), 3.0f, 0.15f);
        const bool bSitOk = SitMontage != nullptr &&
                            FMath::IsNearlyEqual(SitMontage->SequenceLength, 1.0f, 0.15f) &&
                            !SitMontage->bEnableAutoBlendOut &&
                            SitMontage->SlotAnimTracks.Num() >= 1 &&
                            SitMontage->SlotAnimTracks[0].SlotName == FName(TEXT("Idle")) &&
                            SitMontage->CompositeSections.Num() == 1 &&
                            SitMontage->CompositeSections[0].NextSectionName == FName(TEXT("Default"));

        Check(bStoolOk && bChainsOk && bBindAnimOk && bSitOk,
              FString::Printf(TEXT("V11 Chair/Chains/Sit assets (stool=%d chains=%d[bones=%d minZ=%.0f] bindAnim=%d sitMontage=%d)"),
                              bStoolOk ? 1 : 0, bChainsOk ? 1 : 0,
                              ChainsSK ? ChainsSK->RefSkeleton.GetNum() : 0, ChainsMinZ,
                              bBindAnimOk ? 1 : 0, bSitOk ? 1 : 0));

        // 1b. Guard against DLC14 bone-index shift: 3P_Dwarf_Rig_Skeleton MUST match live DRG 181-bone layout (Dwarf_LegL1=81..Dwarf_LegRToe=88)
        USkeleton* Skel3P = LoadObject<USkeleton>(nullptr, TEXT("/Game/CharacterStructure/Rig/3P_Dwarf_Rig_Skeleton.3P_Dwarf_Rig_Skeleton"));
        const int32 SkelBones = Skel3P ? Skel3P->GetReferenceSkeleton().GetNum() : 0;
        const int32 LegL1Idx  = Skel3P ? Skel3P->GetReferenceSkeleton().FindBoneIndex(FName(TEXT("Dwarf_LegL1"))) : INDEX_NONE;
        const int32 LegRToeIdx = Skel3P ? Skel3P->GetReferenceSkeleton().FindBoneIndex(FName(TEXT("Dwarf_LegRToe"))) : INDEX_NONE;
        Check(SkelBones == 181 && LegL1Idx == 81 && LegRToeIdx == 88,
              FString::Printf(TEXT("3P_Dwarf_Rig_Skeleton matches live DRG 181-bone layout (bones=%d LegL1=%d LegRToe=%d)"),
                              SkelBones, LegL1Idx, LegRToeIdx));

        auto HasAllLiveLegTracks = [](const TCHAR* AnimPath) -> bool {
            UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, AnimPath);
            if (!Seq) return false;
            const TArray<FTrackToSkeletonMap>& Map = Seq->GetRawTrackToSkeletonMapTable();
            TSet<int32> Mapped;
            for (const FTrackToSkeletonMap& E : Map) Mapped.Add(E.BoneTreeIndex);
            for (int32 Idx = 81; Idx <= 88; ++Idx) {
                if (!Mapped.Contains(Idx)) return false;
            }
            return true;
        };
        Check(HasAllLiveLegTracks(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Sit.3P_DGR_Sit")),
              TEXT("3P_DGR_Sit maps all 8 leg tracks to live DRG indices 81..88"));
        Check(HasAllLiveLegTracks(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChainBreak_CountertopKiss.3P_DGR_ChainBreak_CountertopKiss")),
              TEXT("3P_DGR_ChainBreak_CountertopKiss maps all 8 leg tracks to live DRG indices 81..88"));
    }

    // 2. BP_DGR_BarCounter Chair (active round only) & Chains (locked while seated && Phase != 1) + NoCollision
    UClass* CounterCls = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BarCounter.BP_DGR_BarCounter_C"));
    UClass* SeatCls    = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
    UClass* GMCls      = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
    if (!CounterCls || !SeatCls || !GMCls) {
        Check(false, TEXT("V11 Chair core classes loaded"));
        return Failures;
    }

    {
        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* BC = World->SpawnActor<AActor>(CounterCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        UStaticMeshComponent* StoolC    = BC ? Cast<UStaticMeshComponent>(GetObj(BC, TEXT("RestraintStoolMesh"))) : nullptr;
        USkeletalMeshComponent* ChainsC = BC ? Cast<USkeletalMeshComponent>(GetObj(BC, TEXT("FlowerChainsMesh"))) : nullptr;

        const bool bNoColOk = StoolC && ChainsC &&
                              StoolC->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                              ChainsC->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                              !StoolC->IsVisible() && !ChainsC->IsVisible();
        Check(bNoColOk, TEXT("V11 Chair & Chains SCS components start hidden with NoCollision"));

        bool bChairCycleOk = false;
        bool bChainsCycleOk = false;
        if (BC && StoolC && ChainsC) {
            auto TickCC = [&](float Dt) {
                DGRK2::FDGRFunctionCall Fn(BC, TEXT("TickChairAndChains"));
                if (!Fn.IsValid()) ++OutMissingFuncCalls;
                Fn.Set<float>(TEXT("DeltaSeconds"), Dt);
                Fn.Exec();
            };
            auto CallRefresh = [&](int32 Phase, bool bSeated) {
                DGRK2::FDGRFunctionCall Fn(BC, TEXT("RefreshDiegeticScreens"));
                if (!Fn.IsValid()) ++OutMissingFuncCalls;
                Fn.Set<int32>(TEXT("Level"), 1);
                Fn.Set<int32>(TEXT("Round"), 1);
                Fn.Set<bool>(TEXT("bHardMode"), false);
                Fn.Set<int32>(TEXT("FamAlcohol"), 0);
                Fn.Set<int32>(TEXT("FamAlcoholMax"), 6);
                Fn.Set<int32>(TEXT("FamRuleGauge"), 0);
                Fn.Set<int32>(TEXT("TrickA"), 0);
                Fn.Set<int32>(TEXT("TrickB"), 0);
                Fn.Set<int32>(TEXT("BattlePhase"), Phase);
                Fn.Set<int32>(TEXT("CoinPhase"), 0);
                Fn.Set<bool>(TEXT("bCoinActive"), false);
                Fn.Set<FString>(TEXT("PlayerName"), TEXT("Tester"));
                Fn.Set<bool>(TEXT("bHasSeatedPlayer"), bSeated);
                Fn.Set<int32>(TEXT("PlayerAlcohol"), 0);
                Fn.Set<int32>(TEXT("PlayerAlcoholMax"), 15);
                Fn.Set<int32>(TEXT("HellCoins"), 0);
                Fn.Set<int32>(TEXT("CurrentLP"), 1);
                Fn.Set<int32>(TEXT("ActiveSoulsCount"), 0);
                Fn.Exec();
            };

            // Round active (Side B) -> chair rises out of floor to Z=0 and enables UCX collision
            DGRK2::FDGRFunctionCall FlipB(BC, TEXT("FlipToSideB"));
            FlipB.Exec();
            TickCC(1.0f);
            const bool bChairUp = GetFloat(BC, TEXT("ChairAlpha")) >= 0.99f &&
                                  StoolC->IsVisible() &&
                                  StoolC->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics &&
                                  FMath::IsNearlyEqual(StoolC->GetRelativeLocation().Z, 0.0f, 0.5f);

            // Phase 0, 1, 12 seated -> Stand Up allowed -> chains MUST stay unlocked/hidden
            CallRefresh(0, true);
            TickCC(0.5f);
            const bool bP0Unlocked = !GetBool(BC, TEXT("bChainsLocked")) && GetFloat(BC, TEXT("ChainsAlpha")) <= 0.01f;
            CallRefresh(12, true);
            TickCC(0.5f);
            const bool bP12Unlocked = !GetBool(BC, TEXT("bChainsLocked")) && GetFloat(BC, TEXT("ChainsAlpha")) <= 0.01f;
            CallRefresh(1, true);
            TickCC(0.5f);
            const bool bP1Unlocked = bP0Unlocked && bP12Unlocked &&
                                     !GetBool(BC, TEXT("bChainsLocked")) &&
                                     GetFloat(BC, TEXT("ChainsAlpha")) <= 0.01f &&
                                     !ChainsC->IsVisible();

            // Phase 3 seated -> Stand Up blocked -> chains lock fast (~0.74s) and survive ClearTray
            CallRefresh(3, true);
            TickCC(0.85f);
            const int32 ScrubAtFull = GetInt(BC, TEXT("ChainsAnimScrubCount"));
            TickCC(0.016f);
            TickCC(0.016f);
            const bool bNoIdleScrub = (GetInt(BC, TEXT("ChainsAnimScrubCount")) == ScrubAtFull);
            DGRK2::FDGRFunctionCall ClearFn(BC, TEXT("ClearTray"));
            ClearFn.Exec();
            const bool bP3Locked = GetBool(BC, TEXT("bChainsLocked")) &&
                                   GetFloat(BC, TEXT("ChainsAlpha")) >= 0.99f &&
                                   ChainsC->IsVisible() && bNoIdleScrub;

            // Return to Phase 1 -> chains retract fast (~0.53s) to 0
            CallRefresh(1, true);
            TickCC(0.65f);
            const bool bP1Retracted = !GetBool(BC, TEXT("bChainsLocked")) &&
                                      GetFloat(BC, TEXT("ChainsAlpha")) <= 0.01f &&
                                      !ChainsC->IsVisible();

            // Re-lock chains in Phase 5, then end round via FlipToSideA:
            // Chair MUST stay raised while chains are still retracting, then retract + disable collision!
            CallRefresh(5, true);
            TickCC(0.85f);
            DGRK2::FDGRFunctionCall FlipA(BC, TEXT("FlipToSideA"));
            FlipA.Exec();
            TickCC(0.25f);
            const bool bChairWaitsForChains = GetFloat(BC, TEXT("ChainsAlpha")) > 0.05f &&
                                              GetFloat(BC, TEXT("ChairAlpha")) >= 0.99f;
            TickCC(0.40f);
            TickCC(0.65f);
            const bool bRoundEndRetracted = !GetBool(BC, TEXT("bChainsLocked")) &&
                                            GetFloat(BC, TEXT("ChairAlpha")) <= 0.01f &&
                                            !StoolC->IsVisible() &&
                                            StoolC->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                                            FMath::IsNearlyEqual(StoolC->GetRelativeLocation().Z, -95.0f, 0.5f) &&
                                            GetFloat(BC, TEXT("ChainsAlpha")) <= 0.01f &&
                                            !ChainsC->IsVisible();
            ACharacter* TestChar = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
            DGRK2::FDGRFunctionCall SetIgn(BC, TEXT("SetStoolIgnoredActor"));
            SetIgn.Set<UObject*>(TEXT("InActor"), TestChar);
            SetIgn.Exec();
            const bool bIgnSet = TestChar && (GetObj(BC, TEXT("RepIgnoredSeatActor")) == TestChar) &&
                                 TestChar->GetCapsuleComponent() &&
                                 TestChar->GetCapsuleComponent()->MoveIgnoreComponents.Contains(StoolC);
            SetIgn.Set<UObject*>(TEXT("InActor"), nullptr);
            SetIgn.Exec();
            const bool bIgnClr = TestChar && (GetObj(BC, TEXT("RepIgnoredSeatActor")) == nullptr) &&
                                 TestChar->GetCapsuleComponent() &&
                                 !TestChar->GetCapsuleComponent()->MoveIgnoreComponents.Contains(StoolC);
            if (TestChar) TestChar->Destroy();
            DGRK2::FDGRFunctionCall StopSpk(BC, TEXT("StopChainSparks"));
            StopSpk.Exec();
            const bool bIgnoreApiOk = bIgnSet && bIgnClr &&
                                      (GetObj(BC, TEXT("ActiveChainSparkComp")) == nullptr);

            bChairCycleOk  = bChairUp && bChairWaitsForChains && bRoundEndRetracted && bIgnoreApiOk;
            bChainsCycleOk = bP1Unlocked && bP3Locked && bP1Retracted && bRoundEndRetracted;
            BC->Destroy();
        }
        Check(bChairCycleOk && bChainsCycleOk,
              FString::Printf(TEXT("V11 Chair active-round lift/retract & Chains Phase1/3/5/FlipA lifecycle (chair=%d chains=%d)"),
                              bChairCycleOk ? 1 : 0, bChainsCycleOk ? 1 : 0));
    }

    // 3. SeatController 3P Sit API & GameManager HandlePlayerStateDestroyed unseat cleanup
    {
        const bool bSeatApiOk = SeatCls->FindFunctionByName(TEXT("Play3PSitPoseLocal")) != nullptr &&
                                SeatCls->FindPropertyByName(TEXT("SitMontagePath")) != nullptr &&
                                SeatCls->FindPropertyByName(TEXT("LastSeatedCharacter")) != nullptr;

        FActorSpawnParameters SP;
        SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AActor* GM   = World->SpawnActor<AActor>(GMCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        AActor* Seat = World->SpawnActor<AActor>(SeatCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
        APlayerState* PS = World->SpawnActor<APlayerState>(APlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
        bool bDisconnectUnseatOk = false;
        if (GM && Seat && PS) {
            if (FObjectPropertyBase* PSC = CastField<FObjectPropertyBase>(GMCls->FindPropertyByName(TEXT("SeatController")))) {
                PSC->SetObjectPropertyValue_InContainer(GM, Seat);
            }
            if (FObjectPropertyBase* PSPS = CastField<FObjectPropertyBase>(SeatCls->FindPropertyByName(TEXT("SeatedPlayerState")))) {
                PSPS->SetObjectPropertyValue_InContainer(Seat, PS);
            }
            if (FBoolProperty* PIsS = CastField<FBoolProperty>(SeatCls->FindPropertyByName(TEXT("bIsSeated")))) {
                PIsS->SetPropertyValue_InContainer(Seat, true);
            }
            // Note: UnseatCurrentPlayer clears SeatedPlayerState/bIsSeated when SeatedCharacter is valid OR even if null —
            // let's check both SeatedPlayerState cleared via HandlePlayerStateDestroyed!
            DGRK2::FDGRFunctionCall OnDest(GM, TEXT("HandlePlayerStateDestroyed"));
            if (!OnDest.IsValid()) ++OutMissingFuncCalls;
            OnDest.Set<UObject*>(TEXT("DestroyedActor"), PS);
            OnDest.Exec();
            bDisconnectUnseatOk = (GetObj(Seat, TEXT("SeatedPlayerState")) == nullptr) && !GetBool(Seat, TEXT("bIsSeated"));
            GM->Destroy();
            Seat->Destroy();
            PS->Destroy();
        }
        Check(bSeatApiOk && bDisconnectUnseatOk,
              FString::Printf(TEXT("V11 SeatController 3P Sit API & HandlePlayerStateDestroyed unseat cleanup (seatApi=%d disconnect=%d)"),
                              bSeatApiOk ? 1 : 0, bDisconnectUnseatOk ? 1 : 0));
    }

    return Failures;
}

} // namespace DGRVerifyV11Chair
