#include "DGRVerifyV12.h"
#include "DGRTestHarness.h"

#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Blueprint/UserWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HeadVanityItem.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Reward.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogDGRVerifyV12, Log, All);

namespace DGRVerifyV12 {
namespace {

bool GetBoolProp(UObject* Obj, FName Name, bool Def = false) {
    if (!Obj) return Def;
    if (FBoolProperty* P = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

int32 GetIntProp(UObject* Obj, FName Name, int32 Def = 0) {
    if (!Obj) return Def;
    if (FIntProperty* P = CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return Def;
}

FString GetStrProp(UObject* Obj, FName Name) {
    if (!Obj) return FString();
    if (FStrProperty* P = CastField<FStrProperty>(Obj->GetClass()->FindPropertyByName(Name))) {
        return P->GetPropertyValue_InContainer(Obj);
    }
    return FString();
}

} // namespace

int32 RunAll(UWorld* World, int32& OutMissingFuncCalls) {
    int32 Failures = 0;
    auto Check = [&](bool bCond, const FString& Msg) {
        if (bCond) {
            UE_LOG(LogDGRVerifyV12, Display, TEXT("[PASS] %s"), *Msg);
        } else {
            UE_LOG(LogDGRVerifyV12, Error, TEXT("[FAIL] %s"), *Msg);
            ++Failures;
        }
    };

    // 1. Boris permanent headwear asset & deterministic SavegameID
    {
        USkeletalMesh* BorisMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Vanity/SK_DGR_Headwear_Boris.SK_DGR_Headwear_Boris"));
        UHeadVanityItem* BorisItem = LoadObject<UHeadVanityItem>(nullptr, TEXT("/Game/DGR_Mod/Data/Vanity/VAN_DGR_Headwear_Boris.VAN_DGR_Headwear_Boris"));
        UReward* BorisReward = LoadObject<UReward>(nullptr, TEXT("/Game/DGR_Mod/Data/Vanity/REW_DGR_Headwear_Boris.REW_DGR_Headwear_Boris"));
        Check(BorisMesh != nullptr && BorisMesh->Materials.Num() >= 2, TEXT("v1.2 Boris: SK_DGR_Headwear_Boris loaded with face+hair materials"));
        Check(BorisItem != nullptr, TEXT("v1.2 Boris: VAN_DGR_Headwear_Boris UHeadVanityItem loaded"));
        Check(BorisReward != nullptr, TEXT("v1.2 Boris: REW_DGR_Headwear_Boris UVanityReward loaded for ClaimableRewards popup"));
        if (BorisItem) {
            FGuid SavedId;
            if (FProperty* P = BorisItem->GetClass()->FindPropertyByName(TEXT("SavegameID"))) {
                SavedId = *P->ContainerPtrToValuePtr<FGuid>(BorisItem);
            }
            Check(SavedId == FGuid(0xD68B0815, 0x19910710, 0xB0815001, 0x00001200), TEXT("v1.2 Boris: deterministic non-zero SavegameID"));
            Check(GetBoolProp(BorisItem, TEXT("HideHead")) && GetBoolProp(BorisItem, TEXT("HideBeard")) && GetBoolProp(BorisItem, TEXT("HideAll")),
                  TEXT("v1.2 Boris: HideHead/HideBeard/HideAll match Mission Control mask"));
            FText Desc;
            if (FProperty* DP = BorisItem->GetClass()->FindPropertyByName(TEXT("ItemDescription"))) {
                Desc = *DP->ContainerPtrToValuePtr<FText>(BorisItem);
            }
            Check(Desc.ToString().Contains(UTF8_TO_TCHAR(u8"президентского калибра")) && Desc.ToString().Contains(UTF8_TO_TCHAR(u8"дирижировать музыкальным автоматом")),
                  FString::Printf(TEXT("v1.2 Boris: exact Variant B description applied (got '%s')"), *Desc.ToString()));
        }
    }

    // 2. 4 Class Trick montages + 3P SlotGroup separation (UpperBodyGroup vs DefaultGroup)
    {
        UAnimMontage* SitM = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Sit_Montage.3P_DGR_Sit_Montage"));
        Check(SitM != nullptr && SitM->SlotAnimTracks.Num() > 0 && SitM->SlotAnimTracks[0].SlotName == FName(TEXT("Idle")),
              TEXT("v1.2 3P: 3P_DGR_Sit_Montage uses Idle slot (upstream of LayeredBoneBlend)"));
        if (SitM && SitM->GetSkeleton()) {
            const FName UpperGrp = SitM->GetSkeleton()->GetSlotGroupName(FName(TEXT("UpperBody_WithAim")));
            Check(UpperGrp == FName(TEXT("UpperBodyGroup")),
                  FString::Printf(TEXT("v1.2 3P: UpperBody_WithAim registered in UpperBodyGroup (got '%s')"), *UpperGrp.ToString()));
        }

        for (const TCHAR* Cls : { TEXT("Driller"), TEXT("Engineer"), TEXT("Engineer_L"), TEXT("Engineer_C"), TEXT("Engineer_R"), TEXT("Gunner"), TEXT("Scout") }) {
            const FString P1 = FString::Printf(TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Class_%s_Montage.1P_DGR_Class_%s_Montage"), Cls, Cls);
            const FString P3 = FString::Printf(TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_Class_%s_Montage.3P_DGR_Class_%s_Montage"), Cls, Cls);
            UAnimMontage* M1 = LoadObject<UAnimMontage>(nullptr, *P1);
            UAnimMontage* M3 = LoadObject<UAnimMontage>(nullptr, *P3);
            Check(M1 != nullptr && M3 != nullptr, FString::Printf(TEXT("v1.2 ClassTricks: 1P & 3P montages loaded for %s"), Cls));
        }
        UClass* ScanCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_ScannerScreen.W_DGR_ScannerScreen_C"));
        Check(ScanCls && ScanCls->FindFunctionByName(TEXT("SetScannerState")) != nullptr,
              TEXT("v1.2 Engineer: W_DGR_ScannerScreen loaded with SetScannerState"));
    }

    // 3. 6 updated Props & fixed Doping montage
    {
        for (const TCHAR* Prop : { TEXT("Bell"), TEXT("Hammer"), TEXT("Icepick"), TEXT("Lighter"), TEXT("Pistol"), TEXT("Syringe") }) {
            const FString Path = FString::Printf(TEXT("/Game/DGR_Mod/Art/Meshes/Props/SM_DGR_Prop_%s.SM_DGR_Prop_%s"), Prop, Prop);
            Check(LoadObject<UStaticMesh>(nullptr, *Path) != nullptr, FString::Printf(TEXT("v1.2 Props: SM_DGR_Prop_%s loaded"), Prop));
        }
        Check(LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/FP/1P_DGR_Trick_Doping_Montage.1P_DGR_Trick_Doping_Montage")) != nullptr,
              TEXT("v1.2 Doping: 1P_DGR_Trick_Doping_Montage loaded"));
    }

    // 4. Pukey Kiss 3P CountertopKiss montage, native-texture CanvasPanel overlay & PlayerHUD Discard counter
    {
        UAnimMontage* Pk3PM = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/DGR_Mod/Animations/TP/3P_DGR_ChainBreak_CountertopKiss_Montage.3P_DGR_ChainBreak_CountertopKiss_Montage"));
        const bool bPk3POk = Pk3PM != nullptr && Pk3PM->SlotAnimTracks.Num() > 0 &&
                             Pk3PM->SlotAnimTracks[0].SlotName == FName(TEXT("DefaultSlot"));
        Check(bPk3POk, TEXT("v1.2 PukeyKiss: 3P_DGR_ChainBreak_CountertopKiss_Montage loaded on DefaultSlot"));
        Check(LoadObject<UAnimSequence>(nullptr, TEXT("/Game/DGR_Mod/Animations/Props/A_DGR_FlowerChains_Break.A_DGR_FlowerChains_Break")) != nullptr,
              TEXT("v1.2 PukeyKiss: A_DGR_FlowerChains_Break loaded"));
        Check(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/DGR_Mod/Art/Meshes/SM_DGR_PowerLightning.SM_DGR_PowerLightning")) != nullptr,
              TEXT("v1.2 PukeyKiss: SM_DGR_PowerLightning loaded"));
        UClass* GMClsV12 = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        UClass* FBClsV12 = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        Check(GMClsV12 && GMClsV12->FindFunctionByName(TEXT("AutoUnseatIfMultipleDwarvesInBar")) != nullptr &&
              FBClsV12 && FBClsV12->FindFunctionByName(TEXT("Multicast_SetKissContactOffset")) != nullptr,
              TEXT("v1.2 Bar/Kiss: AutoUnseatIfMultipleDwarvesInBar & Multicast_SetKissContactOffset present"));

        UClass* HUDCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
        Check(HUDCls != nullptr, TEXT("v1.2 HUD: W_DGR_PlayerHUD class loaded"));
        if (HUDCls) {
            Check(HUDCls->FindPropertyByName(TEXT("PukeyKissOverlay")) != nullptr && HUDCls->FindPropertyByName(TEXT("ImgPukeyKissFrame")) != nullptr,
                  TEXT("v1.2 PukeyKiss: W_DGR_PlayerHUD has PukeyKissOverlay & ImgPukeyKissFrame"));
            Check(HUDCls->FindPropertyByName(TEXT("CachedDiscardBaseLabel")) != nullptr, TEXT("v1.2 Discard: W_DGR_PlayerHUD has CachedDiscardBaseLabel"));
        }
        UClass* CoreCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        Check(CoreCls && CoreCls->FindFunctionByName(TEXT("ResolveUsableSkillRank")) != nullptr &&
              CoreCls->FindFunctionByName(TEXT("CommitPendingEngineerReveal")) != nullptr,
              TEXT("v1.2 Cards: BP_DGR_BattleCore has ResolveUsableSkillRank & CommitPendingEngineerReveal"));
        int32 PkHDLoaded = 0;
        for (int32 p = 0; p < 8; ++p) {
            const FString Path = FString::Printf(TEXT("/Game/DGR_Mod/UI/Common/T_DGR_PukeyKiss_HD_%d.T_DGR_PukeyKiss_HD_%d"), p, p);
            if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path)) {
                const int32 TW = T->Source.IsValid() ? T->Source.GetSizeX() : T->GetSizeX();
                const int32 TH = T->Source.IsValid() ? T->Source.GetSizeY() : T->GetSizeY();
                if (TW >= 4096 && TH >= 2304) ++PkHDLoaded;
            }
        }
        Check(PkHDLoaded == 8, FString::Printf(TEXT("v1.2 PukeyKiss HD: all 8 4x4 4096x2304 atlas pages loaded (%d/8)"), PkHDLoaded));
    }

    // 5. SeatController, ShotGlass, Bridge & GameManager v1.2 functions
    {
        UClass* SeatCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_SeatController.BP_DGR_SeatController_C"));
        UClass* ShotCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Items/ITM_DGR_ShotGlass_Item.ITM_DGR_ShotGlass_Item_C"));
        UClass* BrCls   = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        UClass* GMCls   = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));

        Check(SeatCls && SeatCls->FindFunctionByName(TEXT("ResolveClassGesture")) != nullptr, TEXT("v1.2 Seat: ResolveClassGesture exists"));
        Check(SeatCls && SeatCls->FindFunctionByName(TEXT("GetBreakthroughStrikeDelay")) != nullptr, TEXT("v1.2 Seat: GetBreakthroughStrikeDelay exists"));
        Check(ShotCls && ShotCls->FindPropertyByName(TEXT("FPSkelPropMesh")) != nullptr && ShotCls->FindPropertyByName(TEXT("TPSkelPropMesh")) != nullptr &&
              ShotCls->FindFunctionByName(TEXT("TriggerClassTrickVFX")) != nullptr &&
              ShotCls->FindFunctionByName(TEXT("SetScannerScreenState")) != nullptr &&
              ShotCls->FindFunctionByName(TEXT("StartScoutGlassFlight")) != nullptr,
              TEXT("v1.2 ShotGlass: FPSkelPropMesh, TPSkelPropMesh, VFX, ScannerScreen & ScoutFlight exist"));
        Check(BrCls && BrCls->FindFunctionByName(TEXT("Client_GrantBorisMaskReward")) != nullptr &&
              BrCls->FindPropertyByName(TEXT("RepUnlockedDrinkIDsCsv")) != nullptr,
              TEXT("v1.2 Bridge: Client_GrantBorisMaskReward & RepUnlockedDrinkIDsCsv exist"));
        Check(GMCls && GMCls->FindFunctionByName(TEXT("TriggerBreakthroughShatter")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("TriggerBellSecondGlassTake")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("TriggerEngineerScannerReveal")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("TriggerEngineerRevealCommit")) != nullptr &&
              GMCls->FindFunctionByName(TEXT("TriggerScoutTakeAndFly")) != nullptr,
              TEXT("v1.2 GM: Breakthrough, Bell, EngineerScanner/Commit & ScoutFlight events exist"));
        UClass* FemCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_FemmeBillboard.BP_DGR_FemmeBillboard_C"));
        Check(FemCls && FemCls->FindFunctionByName(TEXT("SetDarkStandPose")) != nullptr &&
              FemCls->FindPropertyByName(TEXT("bUseDarkStandPose")) != nullptr &&
              FemCls->FindPropertyByName(TEXT("BarSwayElapsed")) != nullptr,
              TEXT("v1.2 Femme: SetDarkStandPose (L4 dark stand) & BarSwayElapsed (Idle_C_01 sway) exist"));
    }

    // 6. Runtime Breakthrough no-drink & Bell stagger check on BP_DGR_BattleCore
    if (World) {
        UClass* CoreCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_BattleCore.BP_DGR_BattleCore_C"));
        UClass* DeckCls = LoadObject<UClass>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_DeckAndRules.BP_DGR_DeckAndRules_C"));
        if (CoreCls) {
            FActorSpawnParameters SP;
            SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Core = World->SpawnActor<AActor>(CoreCls, FVector::ZeroVector, FRotator::ZeroRotator, SP);
            AActor* Deck = DeckCls ? World->SpawnActor<AActor>(DeckCls, FVector::ZeroVector, FRotator::ZeroRotator, SP) : nullptr;
            if (Core) {
                if (Deck) {
                    if (FObjectProperty* DP = CastField<FObjectProperty>(CoreCls->FindPropertyByName(TEXT("DeckAndRules")))) {
                        DP->SetObjectPropertyValue_InContainer(Core, Deck);
                    }
                }
                auto SetBoolArr3 = [&](const TCHAR* Name, bool Val) {
                    if (FArrayProperty* AP = CastField<FArrayProperty>(CoreCls->FindPropertyByName(Name))) {
                        FScriptArrayHelper H(AP, AP->ContainerPtrToValuePtr<void>(Core));
                        H.Resize(3);
                        if (FBoolProperty* IP = CastField<FBoolProperty>(AP->Inner)) {
                            for (int32 i = 0; i < 3; ++i) IP->SetPropertyValue(H.GetRawPtr(i), Val);
                        }
                    }
                };
                auto SetIntArr3 = [&](const TCHAR* Name, int32 Val) {
                    if (FArrayProperty* AP = CastField<FArrayProperty>(CoreCls->FindPropertyByName(Name))) {
                        FScriptArrayHelper H(AP, AP->ContainerPtrToValuePtr<void>(Core));
                        H.Resize(3);
                        if (FIntProperty* IP = CastField<FIntProperty>(AP->Inner)) {
                            for (int32 i = 0; i < 3; ++i) IP->SetPropertyValue(H.GetRawPtr(i), Val);
                        }
                    }
                };
                auto SetFloatArr3 = [&](const TCHAR* Name, float Val) {
                    if (FArrayProperty* AP = CastField<FArrayProperty>(CoreCls->FindPropertyByName(Name))) {
                        FScriptArrayHelper H(AP, AP->ContainerPtrToValuePtr<void>(Core));
                        H.Resize(3);
                        if (FFloatProperty* IP = CastField<FFloatProperty>(AP->Inner)) {
                            for (int32 i = 0; i < 3; ++i) IP->SetPropertyValue(H.GetRawPtr(i), Val);
                        }
                    }
                };
                SetBoolArr3(TEXT("BoardGlassBroken"), false);
                SetBoolArr3(TEXT("BoardGlassOpened"), false);
                SetIntArr3(TEXT("BoardDrinkIDs"), 1);
                SetIntArr3(TEXT("BoardDrinkAlcohols"), 3);
                SetFloatArr3(TEXT("BoardGlassMultipliers"), 1.0f);
                if (FIntProperty* LP = CastField<FIntProperty>(CoreCls->FindPropertyByName(TEXT("LastPlayerDrinkCount")))) {
                    LP->SetPropertyValue_InContainer(Core, 1);
                }
                if (FFloatProperty* HP = CastField<FFloatProperty>(CoreCls->FindPropertyByName(TEXT("CheerHoldSeconds")))) {
                    HP->SetPropertyValue_InContainer(Core, 0.0f);
                }
                if (FIntProperty* PP = CastField<FIntProperty>(CoreCls->FindPropertyByName(TEXT("BattlePhase")))) {
                    PP->SetPropertyValue_InContainer(Core, 5);
                }
                if (FBoolProperty* BP = CastField<FBoolProperty>(CoreCls->FindPropertyByName(TEXT("bBreakthroughActive")))) {
                    BP->SetPropertyValue_InContainer(Core, true);
                }
                DGRK2::FDGRFunctionCall Sub(Core, TEXT("SubmitPlayerGlassChoice"));
                if (!Sub.IsValid()) {
                    ++OutMissingFuncCalls;
                } else {
                    Sub.Set<int32>(TEXT("GlassIdx0"), 1);
                    Sub.Set<int32>(TEXT("GlassIdx1"), -1);
                    Sub.Exec();
                }
                const bool bSubOk = Sub.Get<bool>(TEXT("bSuccess"), false);
                Check(bSubOk, TEXT("v1.2 Breakthrough: SubmitPlayerGlassChoice returned bSuccess=true"));
                Check(GetIntProp(Core, TEXT("LastPlayerDrinkCount"), -1) == 0,
                      FString::Printf(TEXT("v1.2 Breakthrough: LastPlayerDrinkCount == 0 (got %d)"), GetIntProp(Core, TEXT("LastPlayerDrinkCount"), -1)));
                Core->Destroy();
            }
            if (Deck) { Deck->Destroy(); }
        }
    }

    // 7. AGR rename + W_DGR_DrinkCardInfo hover-expand/collapse verification
    if (World) {
        auto GetObjProp = [](UObject* Obj, FName PropName) -> UObject* {
            if (!Obj) return nullptr;
            if (FObjectProperty* P = CastField<FObjectProperty>(Obj->GetClass()->FindPropertyByName(PropName))) {
                return P->GetObjectPropertyValue_InContainer(Obj);
            }
            return nullptr;
        };

        bool bBarTitleAGR = false;
        if (UClass* BarCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"))) {
            if (UUserWidget* BW = CreateWidget<UUserWidget>(World, BarCls)) {
                BW->Initialize();
                if (UTextBlock* T = Cast<UTextBlock>(GetObjProp(BW, TEXT("TitleText")))) {
                    bBarTitleAGR = T->GetText().ToString().Contains(TEXT("ABYSS GODDESS REFLUX"));
                }
            }
        }
        bool bEscTitleAGR = false;
        if (UClass* EscCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_EscapeStatsPanel.W_DGR_EscapeStatsPanel_C"))) {
            if (UUserWidget* EW = CreateWidget<UUserWidget>(World, EscCls)) {
                EW->Initialize();
                UTextBlock* H = Cast<UTextBlock>(GetObjProp(EW, TEXT("TxtHeader")));
                UTextBlock* L = Cast<UTextBlock>(GetObjProp(EW, TEXT("TxtToggleLabel")));
                bEscTitleAGR = H && H->GetText().ToString().Contains(TEXT("ABYSS GODDESS REFLUX")) &&
                               L && L->GetText().ToString().Contains(TEXT("AGR"));
            }
        }
        Check(bBarTitleAGR && bEscTitleAGR, TEXT("v1.2 AGR Rename: BarMenuPanel & EscapeStatsPanel show ABYSS GODDESS REFLUX / AGR"));

        bool bHoverExpandOk = false;
        if (UClass* DCCls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_DrinkCardInfo.W_DGR_DrinkCardInfo_C"))) {
            if (UUserWidget* DCW = CreateWidget<UUserWidget>(World, DCCls)) {
                DCW->Initialize();
                DGRK2::FDGRFunctionCall Ref(DCW, TEXT("RefreshFromDrinkAsset"));
                if (!Ref.IsValid()) ++OutMissingFuncCalls;
                Ref.Set<FString>(TEXT("DrinkAssetName"), TEXT("DA_Drink_GlyphidSlammer"));
                Ref.Set<FString>(TEXT("UnlockedDrinksCsv"), TEXT(""));
                Ref.Set<FString>(TEXT("CardRanksCsv"), TEXT("R1,R1,R1"));
                Ref.Exec();
                UTextBlock* DescTB = Cast<UTextBlock>(GetObjProp(DCW, TEXT("TxtCardDesc")));
                const FString CompactS = GetStrProp(DCW, TEXT("CompactDescText"));
                const FString FullS    = GetStrProp(DCW, TEXT("FullDescText"));
                const bool bInitCompact = DescTB && !CompactS.IsEmpty() && FullS.Len() > CompactS.Len() &&
                                          DescTB->GetText().ToString() == CompactS;
                if (FBoolProperty* HP = CastField<FBoolProperty>(DCCls->FindPropertyByName(TEXT("bCardHovered")))) {
                    HP->SetPropertyValue_InContainer(DCW, true);
                }
                DGRK2::FDGRFunctionCall Ap1(DCW, TEXT("ApplyHoverDescState"));
                if (!Ap1.IsValid()) ++OutMissingFuncCalls;
                Ap1.Exec();
                const bool bExpanded = DescTB && DescTB->GetText().ToString() == FullS;
                if (FBoolProperty* HP = CastField<FBoolProperty>(DCCls->FindPropertyByName(TEXT("bCardHovered")))) {
                    HP->SetPropertyValue_InContainer(DCW, false);
                }
                DGRK2::FDGRFunctionCall Ap2(DCW, TEXT("ApplyHoverDescState"));
                Ap2.Exec();
                const bool bCollapsed = DescTB && DescTB->GetText().ToString() == CompactS;
                bHoverExpandOk = bInitCompact && bExpanded && bCollapsed;
            }
        }
        Check(bHoverExpandOk, TEXT("v1.2 W_DGR_DrinkCardInfo: starts compact, expands to full R1..R4 on hover, collapses back on leave"));

        // 8. Chat commands (/agr dev, /agr help, cheats) + default Collapsed DEV buttons
        UClass* GMCls8 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_GameManager.BP_DGR_GameManager_C"));
        UClass* BrCls8 = LoadClass<AActor>(nullptr, TEXT("/Game/DGR_Mod/Core/BP_DGR_PlayerBridge.BP_DGR_PlayerBridge_C"));
        UClass* HudCls8 = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_PlayerHUD.W_DGR_PlayerHUD_C"));
        UClass* BarCls8 = LoadClass<UUserWidget>(nullptr, TEXT("/Game/DGR_Mod/UI/W_DGR_BarMenuPanel.W_DGR_BarMenuPanel_C"));
        bool bChatCmdsOk = false;
        if (GMCls8 && BrCls8) {
            bool bGmDevDefFalse = false;
            if (FBoolProperty* P = CastField<FBoolProperty>(GMCls8->FindPropertyByName(TEXT("bDevModeEnabled")))) {
                bGmDevDefFalse = !P->GetPropertyValue_InContainer(GMCls8->GetDefaultObject());
            }
            bool bBrDevDefFalse = false;
            if (FBoolProperty* P = CastField<FBoolProperty>(BrCls8->FindPropertyByName(TEXT("bRepDevModeEnabled")))) {
                bBrDevDefFalse = !P->GetPropertyValue_InContainer(BrCls8->GetDefaultObject());
            }
            bChatCmdsOk = bGmDevDefFalse && bBrDevDefFalse &&
                GMCls8->FindFunctionByName(TEXT("SendGreenChat")) != nullptr &&
                GMCls8->FindFunctionByName(TEXT("SyncDevModeToAllBridges")) != nullptr &&
                GMCls8->FindFunctionByName(TEXT("HandleAgrChatMessage")) != nullptr &&
                GMCls8->FindFunctionByName(TEXT("BindChatCommandsOnServer")) != nullptr &&
                BrCls8->FindFunctionByName(TEXT("OnRep_bRepDevModeEnabled")) != nullptr;
        }
        Check(bChatCmdsOk, TEXT("v1.2 ChatCommands: GM/Bridge bDevModeEnabled default=false + /agr chat functions exist"));

        bool bDevUiCollapsedOk = false;
        if (HudCls8 && BarCls8) {
            UUserWidget* HW8 = CreateWidget<UUserWidget>(World, HudCls8);
            UUserWidget* BW8 = CreateWidget<UUserWidget>(World, BarCls8);
            if (HW8 && BW8) {
                HW8->Initialize();
                BW8->Initialize();
                UWidget* BtnDev = Cast<UWidget>(GetObjProp(HW8, TEXT("BtnDevCardsToggle")));
                UWidget* BoxDev = Cast<UWidget>(GetObjProp(HW8, TEXT("BoxDevCards")));
                UWidget* BtnLiv = Cast<UWidget>(GetObjProp(BW8, TEXT("BtnDevMaxLiver")));
                const bool bDefCol = BtnDev && BoxDev && BtnLiv &&
                    BtnDev->GetVisibility() == ESlateVisibility::Collapsed &&
                    BoxDev->GetVisibility() == ESlateVisibility::Collapsed &&
                    BtnLiv->GetVisibility() == ESlateVisibility::Collapsed;
                DGRK2::FDGRFunctionCall OnH(HW8, TEXT("SetDevModeVisible")); OnH.Set<bool>(TEXT("bEnabled"), true);  OnH.Exec();
                DGRK2::FDGRFunctionCall OnB(BW8, TEXT("SetDevModeVisible")); OnB.Set<bool>(TEXT("bEnabled"), true);  OnB.Exec();
                const bool bShown = BtnDev && BtnLiv &&
                    BtnDev->GetVisibility() == ESlateVisibility::Visible &&
                    BtnLiv->GetVisibility() == ESlateVisibility::Visible;
                DGRK2::FDGRFunctionCall OffH(HW8, TEXT("SetDevModeVisible")); OffH.Set<bool>(TEXT("bEnabled"), false); OffH.Exec();
                DGRK2::FDGRFunctionCall OffB(BW8, TEXT("SetDevModeVisible")); OffB.Set<bool>(TEXT("bEnabled"), false); OffB.Exec();
                const bool bHiddenAgain = BtnDev && BoxDev && BtnLiv &&
                    BtnDev->GetVisibility() == ESlateVisibility::Collapsed &&
                    BoxDev->GetVisibility() == ESlateVisibility::Collapsed &&
                    BtnLiv->GetVisibility() == ESlateVisibility::Collapsed;
                bDevUiCollapsedOk = bDefCol && bShown && bHiddenAgain;
            }
        }
        Check(bDevUiCollapsedOk, TEXT("v1.2 DevMode UI: DEV buttons Collapsed by default and toggle cleanly via SetDevModeVisible"));
    }

    return Failures;
}

} // namespace DGRVerifyV12
