#include "DGRK2DevCheats.h"

#include "K2CommonOps.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "WidgetBlueprint.h"

namespace DGRK2 {

using namespace K2Ops;
using namespace Infra;

#if DGR_ENABLE_DEV_CHEATS

namespace {

constexpr uint32 kDevServerRel = FUNC_Net | FUNC_NetServer | FUNC_NetReliable;

static const TCHAR* kDevCardLabels[10] = {
    TEXT("1 Проверка"),
    TEXT("2 В две руки"),
    TEXT("3 Охлаждение"),
    TEXT("4 Благослов."),
    TEXT("5 Колокол"),
    TEXT("6 Прорыв"),
    TEXT("7 Допинг"),
    TEXT("8 Рай и ад"),
    TEXT("9 Поцелуй"),
    TEXT("10 Сброс-шот"),
};

} // namespace

void AddDevCheatServerHandlersOnGM(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatClass, UClass* BridgeClass, FK2Diag& Diag) {
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    const FEdGraphPinType PST  = FK2Emitter::PinObject(APlayerState::StaticClass());

    // 1. Server_HandleDevGiveCard(RequesterPS, SkillID) — adds chosen card 1..10 to seated player's hand
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDevGiveCard"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
            FK2ParamSpec::In(TEXT("SkillID"),     IntT),
        });
        FK2Val PS  = F.Param(TEXT("RequesterPS"));
        FK2Val SID = F.Param(TEXT("SkillID"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bDevModeEnabled")); },
            [&] { return F.Var(TEXT("bRoundActive")); },
            [&] { return F.BoolAnd(SID >= 1, SID <= 10); },
            [&] { return PS.IsValidObj(); },
            [&] { return F.Var(TEXT("SeatController")).IsValidObj(); },
            [&] { return F.Var(TEXT("BattleCore")).IsValidObj(); },
        }, [&] {
            FK2Val Seated = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
            F.If(Seated.IsValidObj(), [&] {
                FK2Val SeatPS = F.ExtGet(Seated, APawn::StaticClass(), TEXT("PlayerState"));
                FK2Val RegK;
                FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
                F.IfAnd({ [&] { return SeatPS == PS; }, [&] { return HasK; } }, [&] {
                    FK2Val BC = F.Var(TEXT("BattleCore"));
                    F.ExtSet(BC, CoreClass, TEXT("ActivePlayerKey"), RegK);
                    F.CallOn(BC, CoreClass, TEXT("AddCardToHandOrCoins"), {
                        FK2Arg::Named(TEXT("SkillID"),     SID),
                        FK2Arg::Named(TEXT("RemainTurns"), F.Int(0)),
                    });
                    F.CallOn(BC, CoreClass, TEXT("BumpTableStateRevision"));
                    F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                    F.SelfCall(TEXT("SyncDiegeticScreenState"));
                });
            });
        });
        F.End();
    }

    // 2. Server_HandleDevSetCoins999(RequesterPS) — sets seated player's HellCoins to 999 during a round
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDevSetCoins999"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bDevModeEnabled")); },
            [&] { return F.Var(TEXT("bRoundActive")); },
            [&] { return PS.IsValidObj(); },
            [&] { return F.Var(TEXT("SeatController")).IsValidObj(); },
        }, [&] {
            FK2Val Seated = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
            F.If(Seated.IsValidObj(), [&] {
                FK2Val SeatPS = F.ExtGet(Seated, APawn::StaticClass(), TEXT("PlayerState"));
                FK2Val RegK;
                FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
                F.IfAnd({ [&] { return SeatPS == PS; }, [&] { return HasK; } }, [&] {
                    F.SelfCall(TEXT("SetPlayerCoins"), {
                        FK2Arg::Named(TEXT("PlayerKey"), RegK),
                        FK2Arg::Named(TEXT("NewCoins"),  F.Int(999)),
                    });
                    F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                    F.SelfCall(TEXT("SyncDiegeticScreenState"));
                });
            });
        });
        F.End();
    }

    // 3b. Server_HandleDevAddFamAlcohol99(RequesterPS) — adds +99 alcohol to Femme and runs natural RunPostCheerPhases defeat flow
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDevAddFamAlcohol99"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bDevModeEnabled")); },
            [&] { return F.Var(TEXT("bRoundActive")); },
            [&] { return PS.IsValidObj(); },
            [&] { return F.Var(TEXT("SeatController")).IsValidObj(); },
            [&] { return F.Var(TEXT("BattleCore")).IsValidObj(); },
        }, [&] {
            FK2Val Seated = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
            F.If(Seated.IsValidObj(), [&] {
                FK2Val SeatPS = F.ExtGet(Seated, APawn::StaticClass(), TEXT("PlayerState"));
                FK2Val RegK;
                FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
                F.IfAnd({ [&] { return SeatPS == PS; }, [&] { return HasK; } }, [&] {
                    FK2Val BC = F.Var(TEXT("BattleCore"));
                    F.ExtSet(BC, CoreClass, TEXT("ActivePlayerKey"), RegK);
                    F.CallOn(BC, CoreClass, TEXT("SSOT_MarkParticipated"));
                    FK2Val CurA = F.ExtGet(BC, CoreClass, TEXT("FamCurrentAlcohol"));
                    F.ExtSet(BC, CoreClass, TEXT("FamCurrentAlcohol"), CurA + 99);
                    F.CallOn(BC, CoreClass, TEXT("BumpTableStateRevision"));
                    F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                    F.SelfCall(TEXT("SyncDiegeticScreenState"));
                    F.CallOn(BC, CoreClass, TEXT("RunPostCheerPhases"));
                });
            });
        });
        F.End();
    }

    // 3c. Server_HandleDevAddPlayerAlcohol5(RequesterPS) — adds +5 alcohol to seated player for quick card testing
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDevAddPlayerAlcohol5"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bDevModeEnabled")); },
            [&] { return F.Var(TEXT("bRoundActive")); },
            [&] { return PS.IsValidObj(); },
            [&] { return F.Var(TEXT("SeatController")).IsValidObj(); },
            [&] { return F.Var(TEXT("BattleCore")).IsValidObj(); },
        }, [&] {
            FK2Val Seated = F.ExtGet(F.Var(TEXT("SeatController")), SeatClass, TEXT("SeatedCharacter"));
            F.If(Seated.IsValidObj(), [&] {
                FK2Val SeatPS = F.ExtGet(Seated, APawn::StaticClass(), TEXT("PlayerState"));
                FK2Val RegK;
                FK2Val HasK = F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK);
                F.IfAnd({ [&] { return SeatPS == PS; }, [&] { return HasK; } }, [&] {
                    FK2Val BC = F.Var(TEXT("BattleCore"));
                    F.ExtSet(BC, CoreClass, TEXT("ActivePlayerKey"), RegK);
                    F.CallOn(BC, CoreClass, TEXT("SSOT_MarkParticipated"));
                    FK2Val MaxA;
                    F.CallOn(BC, CoreClass, TEXT("GetEffectivePlayerAlcoholMax"), { FK2Arg::Out(MaxA, TEXT("MaxAlc")) });
                    FK2Val CurA = F.ExtGet(BC, CoreClass, TEXT("PlayerCurrentAlcohol"));
                    FK2Val SafeCap = MaxInt(F, MaxA - 1, F.Int(0));
                    FK2Val NewA = ClampInt(F, CurA + 5, F.Int(0), SafeCap);
                    F.ExtSet(BC, CoreClass, TEXT("PlayerCurrentAlcohol"), NewA);
                    F.CallOn(BC, CoreClass, TEXT("SSOT_SyncIntox"), {
                        FK2Arg::Named(TEXT("CurrentAlcohol"), NewA),
                        FK2Arg::Named(TEXT("AlcoholMax"),     MaxA),
                        FK2Arg::Named(TEXT("bIsBust"),        F.Bool(false)),
                    });
                    F.CallOn(BC, CoreClass, TEXT("BumpTableStateRevision"));
                    F.SelfCall(TEXT("SyncActivePlayerHUDState"));
                    F.SelfCall(TEXT("SyncDiegeticScreenState"));
                });
            });
        });
        F.End();
    }

    // 3. Server_HandleDevMaxLiver(RequesterPS) — raises requester's Liver XP to max level (out-of-round) via SSOT AddPlayerLiverXP
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("Server_HandleDevMaxLiver"), Diag, {
            FK2ParamSpec::In(TEXT("RequesterPS"), PST),
        });
        FK2Val PS = F.Param(TEXT("RequesterPS"));
        F.IfAnd({
            [&] { return F.Var(TEXT("bDevModeEnabled")); },
            [&] { return !F.Var(TEXT("bRoundActive")); },
            [&] { return PS.IsValidObj(); },
        }, [&] {
            FK2Val RegK;
            F.If(F.MapTryGet(F.Var(TEXT("PlayerKeysByState")), PS, RegK), [&] {
                F.SelfCall(TEXT("AddPlayerLiverXP"), {
                    FK2Arg::Named(TEXT("PlayerKey"),   RegK),
                    FK2Arg::Named(TEXT("DeltaXP"),     F.Int(50000)),
                    FK2Arg::Named(TEXT("bInHardMode"), F.Var(TEXT("bHardMode"))),
                });
                FK2Val Br;
                F.IfAnd({ [&] { return F.MapTryGet(F.Var(TEXT("PlayerBridges")), PS, Br); }, [&] { return Br.IsValidObj(); } }, [&] {
                    F.CallOn(Br, BridgeClass, TEXT("Client_RefreshBarMenuPanel"));
                });
            });
        });
        F.End();
    }
}

void AddDevCheatRPCsOnBridge(UBlueprint* BP, UClass* GMClass, FK2Diag& Diag) {
    const FEdGraphPinType IntT = FK2Emitter::PinInt();
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DevGiveCard"), Diag, {
            FK2ParamSpec::In(TEXT("SkillID"), IntT),
        }, kDevServerRel);
        Ev.TryCast(GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDevGiveCard"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
                FK2Arg::Named(TEXT("SkillID"),     Ev.Param(TEXT("SkillID"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DevSetCoins999"), Diag, {}, kDevServerRel);
        Ev.TryCast(GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDevSetCoins999"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DevAddFamAlcohol99"), Diag, {}, kDevServerRel);
        Ev.TryCast(GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDevAddFamAlcohol99"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DevAddPlayerAlcohol5"), Diag, {}, kDevServerRel);
        Ev.TryCast(GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDevAddPlayerAlcohol5"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(BP, TEXT("Server_DevMaxLiver"), Diag, {}, kDevServerRel);
        Ev.TryCast(GetActorOfClass(Ev, GMClass), GMClass, [&](const FK2Val& GM) {
            Ev.CallOn(GM, GMClass, TEXT("Server_HandleDevMaxLiver"), {
                FK2Arg::Named(TEXT("RequesterPS"), Ev.Var(TEXT("OwnerPlayerState"))),
            });
        });
        Ev.End();
    }
}

void AddDevCheatWidgetsOnPlayerHUD(FWidgetTreeBuilder& UI, UHorizontalBox* RowActions, UVerticalBox* TopLeftVBox, UBlueprint* WBP, FK2Diag& Diag) {
    if (!RowActions || !TopLeftVBox) return;

    UButton* BtnDev = UI.AddStandardButton(TEXT("BtnDevCardsToggle"), TEXT("TxtDevCardsToggle"), TEXT("DEV"), 13, FMargin(8.0f, 3.0f));
    BtnDev->IsFocusable = false;
    BtnDev->SetVisibility(ESlateVisibility::Collapsed);
    if (UHorizontalBoxSlot* HS = RowActions->AddChildToHorizontalBox(BtnDev)) {
        HS->SetPadding(FMargin(6.0f, 0.0f));
        HS->SetVerticalAlignment(VAlign_Center);
    }

    UBorder* DevBox = UI.Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoxDevCards"));
    DevBox->SetBrushColor(FLinearColor(0.06f, 0.04f, 0.10f, 0.94f));
    DevBox->SetPadding(FMargin(10.0f, 8.0f));
    DevBox->SetVisibility(ESlateVisibility::Collapsed);

    USizeBox* DevSB = UI.Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DevCardsSizeBox"));
    DevSB->SetWidthOverride(330.0f);
    DevBox->SetContent(DevSB);

    UVerticalBox* DevV = UI.Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DevCardsVBox"));
    DevSB->SetContent(DevV);

    UTextBlock* DevTitle = UI.AddTextBlock(TEXT("TxtDevCardsTitle"), TEXT("DEV: ВЫДАТЬ КАРТУ В РУКУ"), 12, UI.Theme.Gold, true);
    if (UVerticalBoxSlot* VS = DevV->AddChildToVerticalBox(DevTitle)) {
        VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }

    for (int32 Row = 0; Row < 5; ++Row) {
        UHorizontalBox* HRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("DevCardRow%d"), Row));
        for (int32 Col = 0; Col < 2; ++Col) {
            const int32 SkillId = Row * 2 + Col + 1;
            UButton* B = UI.AddStandardButton(
                *FString::Printf(TEXT("BtnDevCard%d"), SkillId),
                *FString::Printf(TEXT("TxtDevCard%d"), SkillId),
                kDevCardLabels[SkillId - 1], 11, FMargin(6.0f, 3.0f));
            B->IsFocusable = false;
            if (UHorizontalBoxSlot* HS = HRow->AddChildToHorizontalBox(B)) {
                HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                HS->SetPadding(FMargin(Col == 0 ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f));
            }
        }
        if (UVerticalBoxSlot* VS = DevV->AddChildToVerticalBox(HRow)) {
            VS->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
            VS->SetHorizontalAlignment(HAlign_Fill);
        }
    }

    UButton* BtnCoins = UI.AddStandardButton(TEXT("BtnDevCoins999"), TEXT("TxtDevCoins999"), TEXT("DEV: 999 монет"), 12, FMargin(8.0f, 4.0f));
    BtnCoins->IsFocusable = false;
    if (UVerticalBoxSlot* VS = DevV->AddChildToVerticalBox(BtnCoins)) {
        VS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    UHorizontalBox* AlcCheatRow = UI.Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DevAlcCheatRow"));
    UButton* BtnFam99 = UI.AddStandardButton(TEXT("BtnDevFam99"), TEXT("TxtDevFam99"), UTF8_TO_TCHAR(u8"DEV: Фамм +99"), 11, FMargin(6.0f, 4.0f));
    BtnFam99->IsFocusable = false;
    if (UHorizontalBoxSlot* HS = AlcCheatRow->AddChildToHorizontalBox(BtnFam99)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    UButton* BtnPl5 = UI.AddStandardButton(TEXT("BtnDevPlayer5"), TEXT("TxtDevPlayer5"), UTF8_TO_TCHAR(u8"DEV: Игрок +5"), 11, FMargin(6.0f, 4.0f));
    BtnPl5->IsFocusable = false;
    if (UHorizontalBoxSlot* HS = AlcCheatRow->AddChildToHorizontalBox(BtnPl5)) {
        HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        HS->SetPadding(FMargin(4.0f, 0.0f, 0.0f, 0.0f));
    }
    if (UVerticalBoxSlot* VS = DevV->AddChildToVerticalBox(AlcCheatRow)) {
        VS->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
        VS->SetHorizontalAlignment(HAlign_Fill);
    }

    if (UVerticalBoxSlot* DS = TopLeftVBox->AddChildToVerticalBox(DevBox)) {
        DS->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
        DS->SetHorizontalAlignment(HAlign_Left);
    }

    FK2VarSpec Sp;
    Sp.DefaultValue = TEXT("false");
    FK2Emitter::AddVariable(WBP, TEXT("bDevCardsOpen"), FK2Emitter::PinBool(), Sp, Diag);
}

void AddDevCheatEventsOnPlayerHUD(UWidgetBlueprint* WBP, UClass* BridgeClass, FK2Diag& Diag) {
    {
        FK2Builder F = FK2Builder::BeginFunction(WBP, TEXT("SetDevModeVisible"), Diag, {
            FK2ParamSpec::In(TEXT("bEnabled"), FK2Emitter::PinBool()),
        });
        FK2Val En = F.Param(TEXT("bEnabled"));
        SetWidgetVisibilityIf(F, TEXT("BtnDevCardsToggle"), En, ESlateVisibility::Visible);
        F.If(!En, [&] {
            F.Set(TEXT("bDevCardsOpen"), false);
            SetWidgetVisibility(F, TEXT("BoxDevCards"), ESlateVisibility::Collapsed);
        });
        F.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnClick_DevCardsToggle"), Diag);
        Ev.Set(TEXT("bDevCardsOpen"), !Ev.Var(TEXT("bDevCardsOpen")));
        SetWidgetVisibilityIf(Ev, TEXT("BoxDevCards"), Ev.Var(TEXT("bDevCardsOpen")), ESlateVisibility::Visible);
        Ev.End();
    }
    for (int32 SkillId = 1; SkillId <= 10; ++SkillId) {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, *FString::Printf(TEXT("OnClick_DevCard%d"), SkillId), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_DevGiveCard"), {
                FK2Arg::Named(TEXT("SkillID"), Ev.Int(SkillId)),
            });
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnClick_DevCoins999"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_DevSetCoins999"));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnClick_DevFam99"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_DevAddFamAlcohol99"));
        });
        Ev.End();
    }
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(WBP, TEXT("OnClick_DevPlayer5"), Diag);
        Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
            Ev.CallOn(Br, BridgeClass, TEXT("Server_DevAddPlayerAlcohol5"));
        });
        Ev.End();
    }
}

void BindDevCheatEventsInHUDConstruct(FK2Builder& Ev) {
    Ev.BindDelegate(Ev.Var(TEXT("BtnDevCardsToggle")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnClick_DevCardsToggle"));
    for (int32 SkillId = 1; SkillId <= 10; ++SkillId) {
        Ev.BindDelegate(
            Ev.Var(*FString::Printf(TEXT("BtnDevCard%d"), SkillId)),
            UButton::StaticClass(), TEXT("OnClicked"),
            *FString::Printf(TEXT("OnClick_DevCard%d"), SkillId));
    }
    Ev.BindDelegate(Ev.Var(TEXT("BtnDevCoins999")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnClick_DevCoins999"));
    Ev.BindDelegate(Ev.Var(TEXT("BtnDevFam99")),    UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnClick_DevFam99"));
    Ev.BindDelegate(Ev.Var(TEXT("BtnDevPlayer5")),  UButton::StaticClass(), TEXT("OnClicked"), TEXT("OnClick_DevPlayer5"));
}

void AddDevCheatWidgetOnBarMenu(FWidgetTreeBuilder& UI, UVerticalBox* MainVBox) {
    if (!MainVBox) return;
    UButton* BtnMax = UI.AddStandardButton(TEXT("BtnDevMaxLiver"), TEXT("TxtDevMaxLiver"), TEXT("DEV: Макс. печень"), 11, FMargin(10.0f, 3.0f));
    BtnMax->IsFocusable = false;
    BtnMax->SetVisibility(ESlateVisibility::Collapsed);
    if (UVerticalBoxSlot* VS = MainVBox->AddChildToVerticalBox(BtnMax)) {
        VS->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
        VS->SetHorizontalAlignment(HAlign_Center);
    }
}

void AddDevCheatEventsOnBarMenu(UWidgetBlueprint* PanelWBP, UClass* BridgeClass, FK2Diag& Diag) {
    {
        FK2Builder F = FK2Builder::BeginFunction(PanelWBP, TEXT("SetDevModeVisible"), Diag, {
            FK2ParamSpec::In(TEXT("bEnabled"), FK2Emitter::PinBool()),
        });
        SetWidgetVisibilityIf(F, TEXT("BtnDevMaxLiver"), F.Param(TEXT("bEnabled")), ESlateVisibility::Visible);
        F.End();
    }
    FK2Builder Ev = FK2Builder::BeginCustomEvent(PanelWBP, TEXT("HandleDevMaxLiverClicked"), Diag);
    Ev.TryCast(Ev.Var(TEXT("OwningBridge")), BridgeClass, [&](const FK2Val& Br) {
        Ev.CallOn(Br, BridgeClass, TEXT("Server_DevMaxLiver"));
    });
    Ev.End();
}

void BindDevCheatInBarMenuConstruct(FK2Builder& Ev) {
    Ev.BindDelegate(Ev.Var(TEXT("BtnDevMaxLiver")), UButton::StaticClass(), TEXT("OnClicked"), TEXT("HandleDevMaxLiverClicked"));
    EmitConstructFonts(Ev, { { TEXT("TxtDevMaxLiver"), 11 } });
}

#else

void AddDevCheatServerHandlersOnGM(UBlueprint*, UClass*, UClass*, UClass*, FK2Diag&) {}
void AddDevCheatRPCsOnBridge(UBlueprint*, UClass*, FK2Diag&) {}
void AddDevCheatWidgetsOnPlayerHUD(FWidgetTreeBuilder&, UHorizontalBox*, UVerticalBox*, UBlueprint*, FK2Diag&) {}
void AddDevCheatEventsOnPlayerHUD(UWidgetBlueprint*, UClass*, FK2Diag&) {}
void BindDevCheatEventsInHUDConstruct(FK2Builder&) {}
void AddDevCheatWidgetOnBarMenu(FWidgetTreeBuilder&, UVerticalBox*) {}
void AddDevCheatEventsOnBarMenu(UWidgetBlueprint*, UClass*, FK2Diag&) {}
void BindDevCheatInBarMenuConstruct(FK2Builder&) {}

#endif

} // namespace DGRK2
