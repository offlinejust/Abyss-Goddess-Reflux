#pragma once

#include "DGRBlueprintBuilder.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "FSDGameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "PlayerCharacter.h"
#include "WidgetBlueprint.h"

namespace DGRNativeSubtitles {

// Unified native DRG subtitle router on BP_DGR_GameManager:
// - During rounds (when W_DGR_PlayerHUD is open & visible): writes Femme lines into W_DGR_PlayerHUD::FemmeNativeSubtitle
//   (a dedicated native UI_Subtitle_C stacked one line above NativeHUDSubtitles at vanilla DRG HUD_Main height),
//   so Femme and dwarf subtitles display line-by-line together and NEVER overwrite each other.
// - Outside rounds: writes Femme lines into Space Rig's vanilla HUD_Subtitles_C::SubtitleShout.
// - Tracks ActiveFemmeSubEndTime so transitioning into/out of the round menu (e.g. defeat voice lines) seamlessly
//   resumes the active Femme subtitle for its remaining duration via ScheduleResumeFemmeSubtitle / ResumeActiveFemmeSubtitle.
inline bool AddNativeSubtitleHelpers(UBlueprint* GMBP, UWidgetBlueprint* PlayerHUDWBP,
                                     UWidgetBlueprint* HUDSubtitlesStub, UWidgetBlueprint* UISubtitleStub,
                                     FString& OutErr) {
    if (!GMBP || !PlayerHUDWBP || !PlayerHUDWBP->GeneratedClass ||
        !HUDSubtitlesStub || !HUDSubtitlesStub->GeneratedClass ||
        !UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Missing GMBP, PlayerHUDWBP, or vanilla HUD_Subtitles/UI_Subtitle stubs");
        return false;
    }

    UClass* PHUDClass   = PlayerHUDWBP->GeneratedClass;
    UClass* HUDSubClass = HUDSubtitlesStub->GeneratedClass;
    UClass* UISubClass  = UISubtitleStub->GeneratedClass;

    DGRBP::AddVariable(GMBP, TEXT("LastNativeSubtitleSpeaker"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("LastNativeSubtitleText"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("NativeSubtitleDispatchCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
    DGRBP::AddVariable(GMBP, TEXT("ActiveFemmeSubSpeaker"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("ActiveFemmeSubText"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("ActiveFemmeSubEndTime"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), TEXT("0.0"));

    // --- Function: DispatchNativeFemmeSubtitle(InSpeaker: FString, InText: FString, InDuration: float) ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("DispatchNativeFemmeSubtitle"), Entry);
        UEdGraphPin* InSpk = Entry->CreateUserDefinedPin(
            TEXT("InSpeaker"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* InTxt = Entry->CreateUserDefinedPin(
            TEXT("InText"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), EGPD_Output);
        UEdGraphPin* InDur = Entry->CreateUserDefinedPin(
            TEXT("InDuration"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Float), EGPD_Output);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundPHUDs"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundWidgets"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_DispatchedRound"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Boolean), TEXT("false"));

        // 1. Guard: UFSDGameUserSettings valid && GetShowSubtitles() == true && Len(InText) > 0
        UK2Node_CallFunction* GetSet = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 200, 140);
        UK2Node_CallFunction* ValSet = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ValSet->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSet = DGRBP::AddBranch(G, 600, 0);
        if (!DGRBP::RequireExec(Entry, BrSet, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrSet"))) return false;
        DGRBP::Connect(ValSet->GetReturnValuePin(), BrSet->GetConditionPin());

        UK2Node_CallFunction* ShowSub = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"), 800, 140);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ShowSub->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 1020, 0);
        if (!DGRBP::RequireExec(BrSet, BrShow, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrShow"))) return false;
        DGRBP::Connect(ShowSub->GetReturnValuePin(), BrShow->GetConditionPin());

        UK2Node_CallFunction* TxtLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 1220, 140);
        DGRBP::Connect(InTxt, TxtLen->FindPin(TEXT("S")));
        UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1380, 140);
        DGRBP::Connect(TxtLen->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
        Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrNonEmpty = DGRBP::AddBranch(G, 1560, 0);
        if (!DGRBP::RequireExec(BrShow, BrNonEmpty, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrNonEmpty"))) return false;
        DGRBP::Connect(Gt0->GetReturnValuePin(), BrNonEmpty->GetConditionPin());

        // Precompute Text, SafeDuration, Uppercase Speaker, and ActiveFemmeSubEndTime = GetTimeSeconds() + SafeDur
        UK2Node_CallFunction* TxtToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1700, 320);
        DGRBP::Connect(InTxt, TxtToText->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SafeDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 1700, 400);
        DGRBP::Connect(InDur, SafeDur->FindPin(TEXT("A")));
        SafeDur->FindPin(TEXT("B"))->DefaultValue = TEXT("1.5");
        UK2Node_CallFunction* UpSpk = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), 1700, 480);
        DGRBP::Connect(InSpk, UpSpk->FindPin(TEXT("SourceString")));
        UK2Node_CallFunction* SpkToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 1920, 480);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SpkToText->FindPin(TEXT("InString")));

        UK2Node_CallFunction* NowSec = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 1700, 220);
        UK2Node_CallFunction* EndSec = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_FloatFloat"), 1920, 220);
        DGRBP::Connect(NowSec->GetReturnValuePin(), EndSec->FindPin(TEXT("A")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), EndSec->FindPin(TEXT("B")));

        // Store active subtitle state for seamless handoff on round menu open/close
        UK2Node_VariableSet* SetActSpk = DGRBP::AddVarSet(G, TEXT("ActiveFemmeSubSpeaker"), 1820, 0);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SetActSpk->FindPin(TEXT("ActiveFemmeSubSpeaker")));
        if (!DGRBP::RequireExec(BrNonEmpty, SetActSpk, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetActSpk"))) return false;

        UK2Node_VariableSet* SetActTxt = DGRBP::AddVarSet(G, TEXT("ActiveFemmeSubText"), 2100, 0);
        DGRBP::Connect(InTxt, SetActTxt->FindPin(TEXT("ActiveFemmeSubText")));
        if (!DGRBP::RequireExec(SetActSpk, SetActTxt, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetActTxt"))) return false;

        UK2Node_VariableSet* SetActEnd = DGRBP::AddVarSet(G, TEXT("ActiveFemmeSubEndTime"), 2380, 0);
        DGRBP::Connect(EndSec->GetReturnValuePin(), SetActEnd->FindPin(TEXT("ActiveFemmeSubEndTime")));
        if (!DGRBP::RequireExec(SetActTxt, SetActEnd, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetActEnd"))) return false;

        // Get local APlayerCharacter (valid InSender for UI_Subtitle::ShoutStart)
        UK2Node_CallFunction* GetPawn = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 2560, 180);
        GetPawn->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_DynamicCast* CastChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 2680, 0);
        DGRBP::Connect(GetPawn->GetReturnValuePin(), CastChar->GetCastSourcePin());
        if (!DGRBP::RequireExec(SetActEnd, CastChar, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_CastChar"))) return false;

        // --- PASS A: Check active/visible W_DGR_PlayerHUD -> dispatch ONLY to FemmeNativeSubtitle (stacked above dwarf!) ---
        UK2Node_VariableSet* InitFlag = DGRBP::AddLocalVarSet(G, G, TEXT("L_DispatchedRound"), 2980, 0);
        InitFlag->FindPin(TEXT("L_DispatchedRound"))->DefaultValue = TEXT("false");
        if (!DGRBP::RequireExec(CastChar, InitFlag, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_InitFlag"))) return false;

        UK2Node_CallFunction* GetPHUDs = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 3240, 0);
        GetPHUDs->FindPin(TEXT("WidgetClass"))->DefaultObject = PHUDClass;
        GetPHUDs->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        if (!DGRBP::RequireExec(InitFlag, GetPHUDs, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_GetPHUDs"))) return false;

        UK2Node_VariableSet* StorePHUDs = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundPHUDs"), 3560, 0);
        DGRBP::Connect(GetPHUDs->FindPin(TEXT("FoundWidgets")), StorePHUDs->FindPin(TEXT("L_FoundPHUDs")));
        if (!DGRBP::RequireExec(GetPHUDs, StorePHUDs, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_StorePHUDs"))) return false;

        UK2Node_VariableSet* InitIdxA = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3820, 0);
        InitIdxA->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        if (!DGRBP::RequireExec(StorePHUDs, InitIdxA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_InitIdxA"))) return false;

        UK2Node_VariableGet* GetPArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundPHUDs"), 3960, 160);
        UK2Node_CallArrayFunction* LenA = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 4160, 160);
        DGRBP::Connect(GetPArr->FindPin(TEXT("L_FoundPHUDs")), LenA->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdxA = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 4160, 100);
        UK2Node_CallFunction* LessA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 4360, 120);
        DGRBP::Connect(GetIdxA->FindPin(TEXT("L_Idx")), LessA->FindPin(TEXT("A")));
        DGRBP::Connect(LenA->GetReturnValuePin(), LessA->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoopA = DGRBP::AddBranch(G, 4540, 0);
        if (!DGRBP::RequireExec(InitIdxA, BrLoopA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrLoopA"))) return false;
        DGRBP::Connect(LessA->GetReturnValuePin(), BrLoopA->GetConditionPin());

        UK2Node_CallArrayFunction* GetItemA = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 4740, 160);
        DGRBP::Connect(GetPArr->FindPin(TEXT("L_FoundPHUDs")), GetItemA->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxA->FindPin(TEXT("L_Idx")), GetItemA->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastPH = DGRBP::AddCast(G, PHUDClass, 4960, 0);
        DGRBP::Connect(GetItemA->FindPin(TEXT("Item")), CastPH->GetCastSourcePin());
        if (!DGRBP::RequireExec(BrLoopA, CastPH, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_CastPH"))) return false;

        // Only use W_DGR_PlayerHUD when it is actually active (in viewport AND visible)
        UK2Node_CallFunction* InVpA = DGRBP::AddCall(G, UUserWidget::StaticClass(), TEXT("IsInViewport"), 5200, 140);
        DGRBP::Connect(CastPH->GetCastResultPin(), InVpA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* IsVisA = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("IsVisible"), 5200, 200);
        DGRBP::Connect(CastPH->GetCastResultPin(), IsVisA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ActPH = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 5400, 160);
        DGRBP::Connect(InVpA->GetReturnValuePin(), ActPH->FindPin(TEXT("A")));
        DGRBP::Connect(IsVisA->GetReturnValuePin(), ActPH->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrActPH = DGRBP::AddBranch(G, 5580, 0);
        if (!DGRBP::RequireExec(CastPH, BrActPH, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrActPH"))) return false;
        DGRBP::Connect(ActPH->GetReturnValuePin(), BrActPH->GetConditionPin());

        UK2Node_VariableGet* GetFSub = DGRBP::AddVarGet(G, TEXT("FemmeNativeSubtitle"), 5780, 160, PHUDClass);
        DGRBP::Connect(CastPH->GetCastResultPin(), GetFSub->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFSub = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5980, 160);
        DGRBP::Connect(GetFSub->FindPin(TEXT("FemmeNativeSubtitle")), ValFSub->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFSub = DGRBP::AddBranch(G, 6160, 0);
        if (!DGRBP::RequireExec(BrActPH, BrFSub, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrFSub"))) return false;
        DGRBP::Connect(ValFSub->GetReturnValuePin(), BrFSub->GetConditionPin());

        UK2Node_CallFunction* StartA = DGRBP::AddCall(G, UISubClass, TEXT("ShoutStart"), 6420, 0);
        DGRBP::Connect(GetFSub->FindPin(TEXT("FemmeNativeSubtitle")), StartA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastChar->GetCastResultPin(), StartA->FindPin(TEXT("InSender")));
        DGRBP::Connect(TxtToText->GetReturnValuePin(), StartA->FindPin(TEXT("InText")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), StartA->FindPin(TEXT("InDuration")));
        if (!DGRBP::RequireExec(BrFSub, StartA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_StartA"))) return false;

        UK2Node_VariableGet* GetSpkA = DGRBP::AddVarGet(G, TEXT("SubtitleSender"), 6680, 160, UISubClass);
        DGRBP::Connect(GetFSub->FindPin(TEXT("FemmeNativeSubtitle")), GetSpkA->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSpkA = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 6880, 160);
        DGRBP::Connect(GetSpkA->FindPin(TEXT("SubtitleSender")), ValSpkA->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSpkA = DGRBP::AddBranch(G, 7060, 0);
        if (!DGRBP::RequireExec(StartA, BrSpkA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrSpkA"))) return false;
        DGRBP::Connect(ValSpkA->GetReturnValuePin(), BrSpkA->GetConditionPin());

        UK2Node_CallFunction* SetSpkA = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 7300, 0);
        DGRBP::Connect(GetSpkA->FindPin(TEXT("SubtitleSender")), SetSpkA->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpkToText->GetReturnValuePin(), SetSpkA->FindPin(TEXT("InText")));
        if (!DGRBP::RequireExec(BrSpkA, SetSpkA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetSpkA"))) return false;

        UK2Node_VariableSet* MarkRound = DGRBP::AddLocalVarSet(G, G, TEXT("L_DispatchedRound"), 7580, 0);
        MarkRound->FindPin(TEXT("L_DispatchedRound"))->DefaultValue = TEXT("true");
        if (!DGRBP::RequireExec(SetSpkA, MarkRound, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_MarkRound1"))) return false;
        if (!DGRBP::RequireExec(BrSpkA, MarkRound, OutErr, UEdGraphSchema_K2::PN_Else, TEXT("Sub_MarkRound2"))) return false;

        UK2Node_VariableSet* SetLastSpkA = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleSpeaker"), 7860, 0);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SetLastSpkA->FindPin(TEXT("LastNativeSubtitleSpeaker")));
        if (!DGRBP::RequireExec(MarkRound, SetLastSpkA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetLastSpkA"))) return false;
        UK2Node_VariableSet* SetLastTxtA = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleText"), 8140, 0);
        DGRBP::Connect(InTxt, SetLastTxtA->FindPin(TEXT("LastNativeSubtitleText")));
        if (!DGRBP::RequireExec(SetLastSpkA, SetLastTxtA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetLastTxtA"))) return false;
        UK2Node_VariableGet* GetCntA = DGRBP::AddVarGet(G, TEXT("NativeSubtitleDispatchCount"), 8340, 140);
        UK2Node_CallFunction* IncCntA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 8500, 140);
        DGRBP::Connect(GetCntA->FindPin(TEXT("NativeSubtitleDispatchCount")), IncCntA->FindPin(TEXT("A")));
        IncCntA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCntA = DGRBP::AddVarSet(G, TEXT("NativeSubtitleDispatchCount"), 8500, 0);
        DGRBP::Connect(IncCntA->GetReturnValuePin(), SetCntA->FindPin(TEXT("NativeSubtitleDispatchCount")));
        if (!DGRBP::RequireExec(SetLastTxtA, SetCntA, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetCntA"))) return false;

        UK2Node_CallFunction* AddIA = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 8740, 140);
        DGRBP::Connect(GetIdxA->FindPin(TEXT("L_Idx")), AddIA->FindPin(TEXT("A")));
        AddIA->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIA = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 8820, 0);
        DGRBP::Connect(AddIA->GetReturnValuePin(), IncIA->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetCntA, IncIA);
        DGRBP::Exec(BrFSub, IncIA, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(BrActPH, IncIA, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastPH, IncIA, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncIA, BrLoopA);

        // --- PASS B: Outside round (!L_DispatchedRound) -> dispatch to Space Rig's vanilla HUD_Subtitles_C::SubtitleShout ---
        UK2Node_VariableGet* GetDisRnd = DGRBP::AddLocalVarGet(G, G, TEXT("L_DispatchedRound"), 4540, 720);
        UK2Node_CallFunction* NotDisRnd = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), 4740, 720);
        DGRBP::Connect(GetDisRnd->FindPin(TEXT("L_DispatchedRound")), NotDisRnd->FindPin(TEXT("A")));
        UK2Node_IfThenElse* BrDoSpaceRig = DGRBP::AddBranch(G, 4920, 620);
        if (!DGRBP::RequireExec(BrLoopA, BrDoSpaceRig, OutErr, UEdGraphSchema_K2::PN_Else, TEXT("Sub_BrDoSpaceRig"))) return false;
        DGRBP::Connect(NotDisRnd->GetReturnValuePin(), BrDoSpaceRig->GetConditionPin());

        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 5200, 620);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        if (!DGRBP::RequireExec(BrDoSpaceRig, GetAllW, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_GetAllW"))) return false;

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 5520, 620);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        if (!DGRBP::RequireExec(GetAllW, StoreW, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_StoreW"))) return false;

        UK2Node_VariableSet* InitIdxB = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 5780, 620);
        InitIdxB->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        if (!DGRBP::RequireExec(StoreW, InitIdxB, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_InitIdxB"))) return false;

        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 5960, 780);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 6160, 780);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdxB = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 6160, 720);
        UK2Node_CallFunction* LessB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 6360, 740);
        DGRBP::Connect(GetIdxB->FindPin(TEXT("L_Idx")), LessB->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessB->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoopB = DGRBP::AddBranch(G, 6540, 620);
        if (!DGRBP::RequireExec(InitIdxB, BrLoopB, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrLoopB"))) return false;
        DGRBP::Connect(LessB->GetReturnValuePin(), BrLoopB->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 6740, 780);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdxB->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 6980, 620);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        if (!DGRBP::RequireExec(BrLoopB, CastHUD, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_CastHUD"))) return false;

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 7260, 760, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 7460, 760);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 7640, 620);
        if (!DGRBP::RequireExec(CastHUD, BrSubW, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrSubW"))) return false;
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        UK2Node_CallFunction* CallStart = DGRBP::AddCall(G, UISubClass, TEXT("ShoutStart"), 7900, 620);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), CallStart->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastChar->GetCastResultPin(), CallStart->FindPin(TEXT("InSender")));
        DGRBP::Connect(TxtToText->GetReturnValuePin(), CallStart->FindPin(TEXT("InText")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), CallStart->FindPin(TEXT("InDuration")));
        if (!DGRBP::RequireExec(BrSubW, CallStart, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_CallStart"))) return false;

        UK2Node_VariableGet* GetSenderTB = DGRBP::AddVarGet(G, TEXT("SubtitleSender"), 8180, 760, UISubClass);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), GetSenderTB->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTB = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 8380, 760);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), ValTB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTB = DGRBP::AddBranch(G, 8560, 620);
        if (!DGRBP::RequireExec(CallStart, BrTB, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_BrTB"))) return false;
        DGRBP::Connect(ValTB->GetReturnValuePin(), BrTB->GetConditionPin());

        UK2Node_CallFunction* SetSenderTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 8820, 620);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), SetSenderTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpkToText->GetReturnValuePin(), SetSenderTxt->FindPin(TEXT("InText")));
        if (!DGRBP::RequireExec(BrTB, SetSenderTxt, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sub_SetSenderTxt"))) return false;

        UK2Node_VariableSet* SetLastSpk = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleSpeaker"), 9120, 620);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SetLastSpk->FindPin(TEXT("LastNativeSubtitleSpeaker")));
        DGRBP::Exec(SetSenderTxt, SetLastSpk);
        DGRBP::Exec(BrTB, SetLastSpk, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetLastTxt = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleText"), 9400, 620);
        DGRBP::Connect(InTxt, SetLastTxt->FindPin(TEXT("LastNativeSubtitleText")));
        DGRBP::Exec(SetLastSpk, SetLastTxt);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("NativeSubtitleDispatchCount"), 9620, 760);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 9780, 760);
        DGRBP::Connect(GetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("NativeSubtitleDispatchCount"), 9780, 620);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")));
        DGRBP::Exec(SetLastTxt, SetCnt);

        UK2Node_CallFunction* AddIB = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 10020, 760);
        DGRBP::Connect(GetIdxB->FindPin(TEXT("L_Idx")), AddIB->FindPin(TEXT("A")));
        AddIB->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncIB = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 10100, 620);
        DGRBP::Connect(AddIB->GetReturnValuePin(), IncIB->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetCnt, IncIB);
        DGRBP::Exec(BrSubW, IncIB, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastHUD, IncIB, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncIB, BrLoopB);
    }

    // --- Function: ResumeActiveFemmeSubtitle() ---
    // Seamless handoff across round HUD open/close: replays unfinished Femme subtitle with remaining time!
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ResumeActiveFemmeSubtitle"), Entry);

        UK2Node_VariableGet* GetEnd = DGRBP::AddVarGet(G, TEXT("ActiveFemmeSubEndTime"), 200, 140);
        UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 200, 220);
        UK2Node_CallFunction* Rem = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 420, 160);
        DGRBP::Connect(GetEnd->FindPin(TEXT("ActiveFemmeSubEndTime")), Rem->FindPin(TEXT("A")));
        DGRBP::Connect(NowT->GetReturnValuePin(), Rem->FindPin(TEXT("B")));

        UK2Node_CallFunction* HasRem = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 600, 160);
        DGRBP::Connect(Rem->GetReturnValuePin(), HasRem->FindPin(TEXT("A")));
        HasRem->FindPin(TEXT("B"))->DefaultValue = TEXT("0.15");

        UK2Node_VariableGet* GetTxt = DGRBP::AddVarGet(G, TEXT("ActiveFemmeSubText"), 420, 280);
        UK2Node_CallFunction* LenT = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 600, 280);
        DGRBP::Connect(GetTxt->FindPin(TEXT("ActiveFemmeSubText")), LenT->FindPin(TEXT("S")));
        UK2Node_CallFunction* HasTxt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 760, 280);
        DGRBP::Connect(LenT->GetReturnValuePin(), HasTxt->FindPin(TEXT("A")));
        HasTxt->FindPin(TEXT("B"))->DefaultValue = TEXT("0");

        UK2Node_CallFunction* Ok = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), 920, 200);
        DGRBP::Connect(HasRem->GetReturnValuePin(), Ok->FindPin(TEXT("A")));
        DGRBP::Connect(HasTxt->GetReturnValuePin(), Ok->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrOk = DGRBP::AddBranch(G, 1080, 0);
        if (!DGRBP::RequireExec(Entry, BrOk, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Res_BrOk"))) return false;
        DGRBP::Connect(Ok->GetReturnValuePin(), BrOk->GetConditionPin());

        UK2Node_VariableGet* GetSpk = DGRBP::AddVarGet(G, TEXT("ActiveFemmeSubSpeaker"), 1180, 180);
        UK2Node_CallFunction* CallDisp = DGRBP::AddSelfCall(G, TEXT("DispatchNativeFemmeSubtitle"), 1380, 0);
        DGRBP::Connect(GetSpk->FindPin(TEXT("ActiveFemmeSubSpeaker")), CallDisp->FindPin(TEXT("InSpeaker")));
        DGRBP::Connect(GetTxt->FindPin(TEXT("ActiveFemmeSubText")), CallDisp->FindPin(TEXT("InText")));
        DGRBP::Connect(Rem->GetReturnValuePin(), CallDisp->FindPin(TEXT("InDuration")));
        if (!DGRBP::RequireExec(BrOk, CallDisp, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Res_CallDisp"))) return false;
    }

    // --- Function: ScheduleResumeFemmeSubtitle() ---
    // Fires ResumeActiveFemmeSubtitle after 0.10s so UWindowManager visibility transitions complete first.
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ScheduleResumeFemmeSubtitle"), Entry);

        UK2Node_VariableGet* GetEnd = DGRBP::AddVarGet(G, TEXT("ActiveFemmeSubEndTime"), 200, 140);
        UK2Node_CallFunction* NowT = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds"), 200, 220);
        UK2Node_CallFunction* Rem = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Subtract_FloatFloat"), 420, 160);
        DGRBP::Connect(GetEnd->FindPin(TEXT("ActiveFemmeSubEndTime")), Rem->FindPin(TEXT("A")));
        DGRBP::Connect(NowT->GetReturnValuePin(), Rem->FindPin(TEXT("B")));
        UK2Node_CallFunction* HasRem = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_FloatFloat"), 600, 160);
        DGRBP::Connect(Rem->GetReturnValuePin(), HasRem->FindPin(TEXT("A")));
        HasRem->FindPin(TEXT("B"))->DefaultValue = TEXT("0.15");

        UK2Node_IfThenElse* BrRem = DGRBP::AddBranch(G, 780, 0);
        if (!DGRBP::RequireExec(Entry, BrRem, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sched_BrRem"))) return false;
        DGRBP::Connect(HasRem->GetReturnValuePin(), BrRem->GetConditionPin());

        UK2Node_CallFunction* SetTmr = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), 1020, 0);
        SetTmr->FindPin(TEXT("FunctionName"))->DefaultValue = TEXT("ResumeActiveFemmeSubtitle");
        SetTmr->FindPin(TEXT("Time"))->DefaultValue = TEXT("0.10");
        SetTmr->FindPin(TEXT("bLooping"))->DefaultValue = TEXT("false");
        if (!DGRBP::RequireExec(BrRem, SetTmr, OutErr, UEdGraphSchema_K2::PN_Then, TEXT("Sched_SetTmr"))) return false;
    }

    // --- Function: ClearNativeFemmeSubtitle() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearNativeFemmeSubtitle"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundPHUDs"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundWidgets"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_VariableSet* ClrEnd = DGRBP::AddVarSet(G, TEXT("ActiveFemmeSubEndTime"), 200, 0);
        ClrEnd->FindPin(TEXT("ActiveFemmeSubEndTime"))->DefaultValue = TEXT("0.0");
        DGRBP::Exec(Entry, ClrEnd);
        UK2Node_VariableSet* ClrTxt = DGRBP::AddVarSet(G, TEXT("ActiveFemmeSubText"), 460, 0);
        ClrTxt->FindPin(TEXT("ActiveFemmeSubText"))->DefaultValue = TEXT("");
        DGRBP::Exec(ClrEnd, ClrTxt);

        // Hide W_DGR_PlayerHUD::FemmeNativeSubtitle on all instances
        UK2Node_CallFunction* GetPHUDs = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 740, 0);
        GetPHUDs->FindPin(TEXT("WidgetClass"))->DefaultObject = PHUDClass;
        GetPHUDs->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(ClrTxt, GetPHUDs);

        UK2Node_VariableSet* StorePH = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundPHUDs"), 1060, 0);
        DGRBP::Connect(GetPHUDs->FindPin(TEXT("FoundWidgets")), StorePH->FindPin(TEXT("L_FoundPHUDs")));
        DGRBP::Exec(GetPHUDs, StorePH);

        UK2Node_VariableSet* InitIdx1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 1300, 0);
        InitIdx1->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(StorePH, InitIdx1);

        UK2Node_VariableGet* GetPA = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundPHUDs"), 1480, 160);
        UK2Node_CallArrayFunction* Len1 = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1680, 160);
        DGRBP::Connect(GetPA->FindPin(TEXT("L_FoundPHUDs")), Len1->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx1 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1680, 100);
        UK2Node_CallFunction* Less1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1880, 140);
        DGRBP::Connect(GetIdx1->FindPin(TEXT("L_Idx")), Less1->FindPin(TEXT("A")));
        DGRBP::Connect(Len1->GetReturnValuePin(), Less1->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop1 = DGRBP::AddBranch(G, 2060, 0);
        DGRBP::Exec(InitIdx1, BrLoop1);
        DGRBP::Connect(Less1->GetReturnValuePin(), BrLoop1->GetConditionPin());

        UK2Node_CallArrayFunction* Get1 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 2260, 160);
        DGRBP::Connect(GetPA->FindPin(TEXT("L_FoundPHUDs")), Get1->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx1->FindPin(TEXT("L_Idx")), Get1->FindPin(TEXT("Index")));
        UK2Node_DynamicCast* CastPH = DGRBP::AddCast(G, PHUDClass, 2480, 0);
        DGRBP::Connect(Get1->FindPin(TEXT("Item")), CastPH->GetCastSourcePin());
        DGRBP::Exec(BrLoop1, CastPH, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetFS = DGRBP::AddVarGet(G, TEXT("FemmeNativeSubtitle"), 2760, 160, PHUDClass);
        DGRBP::Connect(CastPH->GetCastResultPin(), GetFS->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValFS = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2960, 160);
        DGRBP::Connect(GetFS->FindPin(TEXT("FemmeNativeSubtitle")), ValFS->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrFS = DGRBP::AddBranch(G, 3140, 0);
        DGRBP::Exec(CastPH, BrFS);
        DGRBP::Connect(ValFS->GetReturnValuePin(), BrFS->GetConditionPin());

        UK2Node_CallFunction* HideFS = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3380, 0);
        DGRBP::Connect(GetFS->FindPin(TEXT("FemmeNativeSubtitle")), HideFS->FindPin(UEdGraphSchema_K2::PN_Self));
        HideFS->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrFS, HideFS, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Add1 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3600, 140);
        DGRBP::Connect(GetIdx1->FindPin(TEXT("L_Idx")), Add1->FindPin(TEXT("A")));
        Add1->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* Inc1 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3680, 0);
        DGRBP::Connect(Add1->GetReturnValuePin(), Inc1->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(HideFS, Inc1);
        DGRBP::Exec(BrFS, Inc1, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastPH, Inc1, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(Inc1, BrLoop1);

        // Hide Space Rig HUD_Subtitles_C::SubtitleShout
        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 2260, 560);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrLoop1, GetAllW, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 2580, 560);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        DGRBP::Exec(GetAllW, StoreW);

        UK2Node_VariableSet* InitIdx2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2820, 560);
        InitIdx2->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(StoreW, InitIdx2);

        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 3000, 720);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3200, 720);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx2 = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 3200, 660);
        UK2Node_CallFunction* Less2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3400, 700);
        DGRBP::Connect(GetIdx2->FindPin(TEXT("L_Idx")), Less2->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), Less2->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop2 = DGRBP::AddBranch(G, 3580, 560);
        DGRBP::Exec(InitIdx2, BrLoop2);
        DGRBP::Connect(Less2->GetReturnValuePin(), BrLoop2->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3780, 720);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx2->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 4020, 560);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        DGRBP::Exec(BrLoop2, CastHUD, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 4320, 720, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4520, 720);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 4700, 560);
        DGRBP::Exec(CastHUD, BrSubW);
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        UK2Node_CallFunction* HideSub = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 4960, 560);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), HideSub->FindPin(UEdGraphSchema_K2::PN_Self));
        HideSub->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrSubW, HideSub, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* Add2 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 5180, 700);
        DGRBP::Connect(GetIdx2->FindPin(TEXT("L_Idx")), Add2->FindPin(TEXT("A")));
        Add2->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* Inc2 = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 5280, 560);
        DGRBP::Connect(Add2->GetReturnValuePin(), Inc2->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(HideSub, Inc2);
        DGRBP::Exec(BrSubW, Inc2, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastHUD, Inc2, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(Inc2, BrLoop2);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRNativeSubtitles
