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

// Adds DispatchNativeFemmeSubtitle(InSpeaker, InText, InDuration) and ClearNativeFemmeSubtitle()
// to BP_DGR_GameManager. Loops over ALL active vanilla HUD_Subtitles_C instances (both Space Rig's
// HUD_Subtitles outside rounds AND W_DGR_PlayerHUD's embedded NativeHUDSubtitles during rounds)
// so Femme and dwarf lines stack cleanly in DRG's native subtitle system at all times.
inline bool AddNativeSubtitleHelpers(UBlueprint* GMBP, UWidgetBlueprint* HUDSubtitlesStub,
                                     UWidgetBlueprint* UISubtitleStub, FString& OutErr) {
    if (!GMBP || !HUDSubtitlesStub || !HUDSubtitlesStub->GeneratedClass ||
        !UISubtitleStub || !UISubtitleStub->GeneratedClass) {
        OutErr = TEXT("Missing GMBP or vanilla HUD_Subtitles/UI_Subtitle stubs");
        return false;
    }

    UClass* HUDSubClass = HUDSubtitlesStub->GeneratedClass;
    UClass* UISubClass = UISubtitleStub->GeneratedClass;

    DGRBP::AddVariable(GMBP, TEXT("LastNativeSubtitleSpeaker"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("LastNativeSubtitleText"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_String), TEXT(""));
    DGRBP::AddVariable(GMBP, TEXT("NativeSubtitleDispatchCount"),
                       DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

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

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundWidgets"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        // 1. Guard: UFSDGameUserSettings valid && GetShowSubtitles() == true
        UK2Node_CallFunction* GetSet = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetFSDGameUserSettings"), 200, 140);
        UK2Node_CallFunction* ValSet = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 420, 140);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ValSet->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSet = DGRBP::AddBranch(G, 600, 0);
        DGRBP::Exec(Entry, BrSet);
        DGRBP::Connect(ValSet->GetReturnValuePin(), BrSet->GetConditionPin());

        UK2Node_CallFunction* ShowSub = DGRBP::AddCall(G, UFSDGameUserSettings::StaticClass(), TEXT("GetShowSubtitles"), 800, 140);
        DGRBP::Connect(GetSet->GetReturnValuePin(), ShowSub->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_IfThenElse* BrShow = DGRBP::AddBranch(G, 1020, 0);
        DGRBP::Exec(BrSet, BrShow, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(ShowSub->GetReturnValuePin(), BrShow->GetConditionPin());

        // 2. Guard: Len(InText) > 0
        UK2Node_CallFunction* TxtLen = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("Len"), 1220, 140);
        DGRBP::Connect(InTxt, TxtLen->FindPin(TEXT("S")));
        UK2Node_CallFunction* Gt0 = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1380, 140);
        DGRBP::Connect(TxtLen->GetReturnValuePin(), Gt0->FindPin(TEXT("A")));
        Gt0->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrNonEmpty = DGRBP::AddBranch(G, 1560, 0);
        DGRBP::Exec(BrShow, BrNonEmpty, UEdGraphSchema_K2::PN_Then);
        DGRBP::Connect(Gt0->GetReturnValuePin(), BrNonEmpty->GetConditionPin());

        // 3. Get local APlayerCharacter once (valid InSender for UI_Subtitle::ShoutStart)
        UK2Node_CallFunction* GetPawn = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 1760, 180);
        GetPawn->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_DynamicCast* CastChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 1960, 0);
        DGRBP::Connect(GetPawn->GetReturnValuePin(), CastChar->GetCastSourcePin());
        DGRBP::Exec(BrNonEmpty, CastChar, UEdGraphSchema_K2::PN_Then);

        // 4. Find ALL native HUD_Subtitles_C instances (Space Rig HUD + W_DGR_PlayerHUD embedded instance)
        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 2280, 0);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(CastChar, GetAllW);

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 2620, 0);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        DGRBP::Exec(GetAllW, StoreW);

        UK2Node_VariableSet* InitIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 2860, 0);
        InitIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(StoreW, InitIdx);

        // Precompute Text, Duration, Uppercase Speaker
        UK2Node_CallFunction* TxtToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 3080, 260);
        DGRBP::Connect(InTxt, TxtToText->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SafeDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 3080, 340);
        DGRBP::Connect(InDur, SafeDur->FindPin(TEXT("A")));
        SafeDur->FindPin(TEXT("B"))->DefaultValue = TEXT("1.5");
        UK2Node_CallFunction* UpSpk = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), 3080, 420);
        DGRBP::Connect(InSpk, UpSpk->FindPin(TEXT("SourceString")));
        UK2Node_CallFunction* SpkToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 3300, 420);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SpkToText->FindPin(TEXT("InString")));

        // Loop: while L_Idx < L_FoundWidgets.Length()
        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 3040, 140);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 3240, 140);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 3240, 80);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 3440, 120);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));

        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 3620, 0);
        DGRBP::Exec(InitIdx, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3840, 140);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 4080, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastHUD, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 4380, 140, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 4580, 140);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 4760, 0);
        DGRBP::Exec(CastHUD, BrSubW);
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        UK2Node_CallFunction* CallStart = DGRBP::AddCall(G, UISubClass, TEXT("ShoutStart"), 5020, 0);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), CallStart->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastChar->GetCastResultPin(), CallStart->FindPin(TEXT("InSender")));
        DGRBP::Connect(TxtToText->GetReturnValuePin(), CallStart->FindPin(TEXT("InText")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), CallStart->FindPin(TEXT("InDuration")));
        DGRBP::Exec(BrSubW, CallStart, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSenderTB = DGRBP::AddVarGet(G, TEXT("SubtitleSender"), 5300, 140, UISubClass);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), GetSenderTB->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTB = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5520, 140);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), ValTB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTB = DGRBP::AddBranch(G, 5700, 0);
        DGRBP::Exec(CallStart, BrTB);
        DGRBP::Connect(ValTB->GetReturnValuePin(), BrTB->GetConditionPin());

        UK2Node_CallFunction* SetSenderTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 5960, 0);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), SetSenderTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpkToText->GetReturnValuePin(), SetSenderTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(BrTB, SetSenderTxt, UEdGraphSchema_K2::PN_Then);

        // Diagnostics + Next iteration
        UK2Node_VariableSet* SetLastSpk = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleSpeaker"), 6260, 0);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SetLastSpk->FindPin(TEXT("LastNativeSubtitleSpeaker")));
        DGRBP::Exec(SetSenderTxt, SetLastSpk);
        DGRBP::Exec(BrTB, SetLastSpk, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetLastTxt = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleText"), 6560, 0);
        DGRBP::Connect(InTxt, SetLastTxt->FindPin(TEXT("LastNativeSubtitleText")));
        DGRBP::Exec(SetLastSpk, SetLastTxt);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("NativeSubtitleDispatchCount"), 6780, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 6960, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("NativeSubtitleDispatchCount"), 6960, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")));
        DGRBP::Exec(SetLastTxt, SetCnt);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 7180, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 7260, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(SetCnt, IncI);
        DGRBP::Exec(BrSubW, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastHUD, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
    }

    // --- Function: ClearNativeFemmeSubtitle() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearNativeFemmeSubtitle"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundWidgets"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));
        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_Idx"), DGRBP::MakePinType(UEdGraphSchema_K2::PC_Int), TEXT("0"));

        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 260, 0);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, GetAllW);

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 600, 0);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        DGRBP::Exec(GetAllW, StoreW);

        UK2Node_VariableSet* InitIdx = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 840, 0);
        InitIdx->FindPin(TEXT("L_Idx"))->DefaultValue = TEXT("0");
        DGRBP::Exec(StoreW, InitIdx);

        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 1020, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1220, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_VariableGet* GetIdx = DGRBP::AddLocalVarGet(G, G, TEXT("L_Idx"), 1220, 100);
        UK2Node_CallFunction* LessCond = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Less_IntInt"), 1420, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), LessCond->FindPin(TEXT("A")));
        DGRBP::Connect(ArrLen->GetReturnValuePin(), LessCond->FindPin(TEXT("B")));
        UK2Node_IfThenElse* BrLoop = DGRBP::AddBranch(G, 1600, 0);
        DGRBP::Exec(InitIdx, BrLoop);
        DGRBP::Connect(LessCond->GetReturnValuePin(), BrLoop->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1820, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet->FindPin(TEXT("TargetArray")));
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), ArrGet->FindPin(TEXT("Index")));

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 2060, 0);
        DGRBP::Connect(ArrGet->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        DGRBP::Exec(BrLoop, CastHUD, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 2360, 160, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2580, 160);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 2760, 0);
        DGRBP::Exec(CastHUD, BrSubW);
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        UK2Node_CallFunction* HideSub = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 3020, 0);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), HideSub->FindPin(UEdGraphSchema_K2::PN_Self));
        HideSub->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrSubW, HideSub, UEdGraphSchema_K2::PN_Then);

        UK2Node_CallFunction* AddI = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 3240, 140);
        DGRBP::Connect(GetIdx->FindPin(TEXT("L_Idx")), AddI->FindPin(TEXT("A")));
        AddI->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* IncI = DGRBP::AddLocalVarSet(G, G, TEXT("L_Idx"), 3340, 0);
        DGRBP::Connect(AddI->GetReturnValuePin(), IncI->FindPin(TEXT("L_Idx")));
        DGRBP::Exec(HideSub, IncI);
        DGRBP::Exec(BrSubW, IncI, UEdGraphSchema_K2::PN_Else);
        DGRBP::Exec(CastHUD, IncI, UEdGraphSchema_K2::PN_CastFailed);
        DGRBP::Exec(IncI, BrLoop);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRNativeSubtitles
