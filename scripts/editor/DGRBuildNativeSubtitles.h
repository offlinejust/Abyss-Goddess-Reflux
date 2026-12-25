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
// to BP_DGR_GameManager, routing Femme's subtitles directly into vanilla DRG's HUD_Subtitles / UI_Subtitle
// widget so Femme lines stack cleanly with dwarf shouts without overlapping custom overlays.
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

        // 3. Find native HUD_Subtitles_C instance (TopLevelOnly = false, since HUD_Subtitles is nested inside HUD_Main/SpaceRig HUD)
        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 1820, 0);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(BrNonEmpty, GetAllW, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 2160, 0);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        DGRBP::Exec(GetAllW, StoreW);

        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 2380, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 2580, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 2760, 160);
        DGRBP::Connect(ArrLen->GetReturnValuePin(), HasW->FindPin(TEXT("A")));
        HasW->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrHasW = DGRBP::AddBranch(G, 2940, 0);
        DGRBP::Exec(StoreW, BrHasW);
        DGRBP::Connect(HasW->GetReturnValuePin(), BrHasW->GetConditionPin());

        // 4. Cast FoundWidgets[0] -> HUD_Subtitles_C -> get SubtitleShout (UI_Subtitle_C)
        UK2Node_CallArrayFunction* ArrGet0 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 3160, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet0->FindPin(TEXT("TargetArray")));
        ArrGet0->FindPin(TEXT("Index"))->DefaultValue = TEXT("0");

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 3380, 0);
        DGRBP::Connect(ArrGet0->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        DGRBP::Exec(BrHasW, CastHUD, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 3680, 160, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 3900, 160);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 4080, 0);
        DGRBP::Exec(CastHUD, BrSubW);
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        // 5. Get local APlayerCharacter to pass as valid InSender (UI_Subtitle::ShoutStart calls InSender->IsLocallyControlled & GetHeroName)
        UK2Node_CallFunction* GetPawn = DGRBP::AddCall(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn"), 4280, 180);
        GetPawn->FindPin(TEXT("PlayerIndex"))->DefaultValue = TEXT("0");
        UK2Node_DynamicCast* CastChar = DGRBP::AddCast(G, APlayerCharacter::StaticClass(), 4520, 0);
        DGRBP::Connect(GetPawn->GetReturnValuePin(), CastChar->GetCastSourcePin());
        DGRBP::Exec(BrSubW, CastChar, UEdGraphSchema_K2::PN_Then);

        // 6. Call SubtitleShout->ShoutStart(LocalChar, Conv_StringToText(InText), FMax(InDuration, 1.5))
        UK2Node_CallFunction* TxtToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 4800, 160);
        DGRBP::Connect(InTxt, TxtToText->FindPin(TEXT("InString")));
        UK2Node_CallFunction* SafeDur = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("FMax"), 4800, 240);
        DGRBP::Connect(InDur, SafeDur->FindPin(TEXT("A")));
        SafeDur->FindPin(TEXT("B"))->DefaultValue = TEXT("1.5");

        UK2Node_CallFunction* CallStart = DGRBP::AddCall(G, UISubClass, TEXT("ShoutStart"), 5080, 0);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), CallStart->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(CastChar->GetCastResultPin(), CallStart->FindPin(TEXT("InSender")));
        DGRBP::Connect(TxtToText->GetReturnValuePin(), CallStart->FindPin(TEXT("InText")));
        DGRBP::Connect(SafeDur->GetReturnValuePin(), CallStart->FindPin(TEXT("InDuration")));
        DGRBP::Exec(CastChar, CallStart);

        // 7. Immediately override SubtitleSender with Femme's uppercase localized speaker name (matches DRG SetTextCased)
        UK2Node_CallFunction* UpSpk = DGRBP::AddCall(G, UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), 5360, 220);
        DGRBP::Connect(InSpk, UpSpk->FindPin(TEXT("SourceString")));
        UK2Node_CallFunction* SpkToText = DGRBP::AddCall(G, UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), 5560, 220);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SpkToText->FindPin(TEXT("InString")));

        UK2Node_VariableGet* GetSenderTB = DGRBP::AddVarGet(G, TEXT("SubtitleSender"), 5360, 140, UISubClass);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), GetSenderTB->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValTB = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 5600, 140);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), ValTB->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrTB = DGRBP::AddBranch(G, 5780, 0);
        DGRBP::Exec(CallStart, BrTB);
        DGRBP::Connect(ValTB->GetReturnValuePin(), BrTB->GetConditionPin());

        UK2Node_CallFunction* SetSenderTxt = DGRBP::AddCall(G, UTextBlock::StaticClass(), TEXT("SetText"), 6020, 0);
        DGRBP::Connect(GetSenderTB->FindPin(TEXT("SubtitleSender")), SetSenderTxt->FindPin(UEdGraphSchema_K2::PN_Self));
        DGRBP::Connect(SpkToText->GetReturnValuePin(), SetSenderTxt->FindPin(TEXT("InText")));
        DGRBP::Exec(BrTB, SetSenderTxt, UEdGraphSchema_K2::PN_Then);

        // 8. Record diagnostics
        UK2Node_VariableSet* SetLastSpk = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleSpeaker"), 6320, 0);
        DGRBP::Connect(UpSpk->GetReturnValuePin(), SetLastSpk->FindPin(TEXT("LastNativeSubtitleSpeaker")));
        DGRBP::Exec(SetSenderTxt, SetLastSpk);
        DGRBP::Exec(BrTB, SetLastSpk, UEdGraphSchema_K2::PN_Else);

        UK2Node_VariableSet* SetLastTxt = DGRBP::AddVarSet(G, TEXT("LastNativeSubtitleText"), 6620, 0);
        DGRBP::Connect(InTxt, SetLastTxt->FindPin(TEXT("LastNativeSubtitleText")));
        DGRBP::Exec(SetLastSpk, SetLastTxt);

        UK2Node_VariableGet* GetCnt = DGRBP::AddVarGet(G, TEXT("NativeSubtitleDispatchCount"), 6840, 140);
        UK2Node_CallFunction* IncCnt = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), 7020, 140);
        DGRBP::Connect(GetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")), IncCnt->FindPin(TEXT("A")));
        IncCnt->FindPin(TEXT("B"))->DefaultValue = TEXT("1");
        UK2Node_VariableSet* SetCnt = DGRBP::AddVarSet(G, TEXT("NativeSubtitleDispatchCount"), 7020, 0);
        DGRBP::Connect(IncCnt->GetReturnValuePin(), SetCnt->FindPin(TEXT("NativeSubtitleDispatchCount")));
        DGRBP::Exec(SetLastTxt, SetCnt);
    }

    // --- Function: ClearNativeFemmeSubtitle() ---
    {
        UK2Node_FunctionEntry* Entry = nullptr;
        UEdGraph* G = DGRBP::AddFunctionGraph(GMBP, TEXT("ClearNativeFemmeSubtitle"), Entry);

        DGRBP::AddLocalVariable(GMBP, G, TEXT("L_FoundWidgets"),
                                DGRBP::MakePinType(UEdGraphSchema_K2::PC_Object, UUserWidget::StaticClass(),
                                                   EPinContainerType::Array));

        UK2Node_CallFunction* GetAllW = DGRBP::AddCall(G, UWidgetBlueprintLibrary::StaticClass(), TEXT("GetAllWidgetsOfClass"), 260, 0);
        GetAllW->FindPin(TEXT("WidgetClass"))->DefaultObject = HUDSubClass;
        GetAllW->FindPin(TEXT("TopLevelOnly"))->DefaultValue = TEXT("false");
        DGRBP::Exec(Entry, GetAllW);

        UK2Node_VariableSet* StoreW = DGRBP::AddLocalVarSet(G, G, TEXT("L_FoundWidgets"), 600, 0);
        DGRBP::Connect(GetAllW->FindPin(TEXT("FoundWidgets")), StoreW->FindPin(TEXT("L_FoundWidgets")));
        DGRBP::Exec(GetAllW, StoreW);

        UK2Node_VariableGet* GetWArr = DGRBP::AddLocalVarGet(G, G, TEXT("L_FoundWidgets"), 820, 160);
        UK2Node_CallArrayFunction* ArrLen = DGRBP::AddArrayCall(G, TEXT("Array_Length"), 1020, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrLen->FindPin(TEXT("TargetArray")));
        UK2Node_CallFunction* HasW = DGRBP::AddCall(G, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"), 1200, 160);
        DGRBP::Connect(ArrLen->GetReturnValuePin(), HasW->FindPin(TEXT("A")));
        HasW->FindPin(TEXT("B"))->DefaultValue = TEXT("0");
        UK2Node_IfThenElse* BrHasW = DGRBP::AddBranch(G, 1380, 0);
        DGRBP::Exec(StoreW, BrHasW);
        DGRBP::Connect(HasW->GetReturnValuePin(), BrHasW->GetConditionPin());

        UK2Node_CallArrayFunction* ArrGet0 = DGRBP::AddArrayCall(G, TEXT("Array_Get"), 1600, 160);
        DGRBP::Connect(GetWArr->FindPin(TEXT("L_FoundWidgets")), ArrGet0->FindPin(TEXT("TargetArray")));
        ArrGet0->FindPin(TEXT("Index"))->DefaultValue = TEXT("0");

        UK2Node_DynamicCast* CastHUD = DGRBP::AddCast(G, HUDSubClass, 1820, 0);
        DGRBP::Connect(ArrGet0->FindPin(TEXT("Item")), CastHUD->GetCastSourcePin());
        DGRBP::Exec(BrHasW, CastHUD, UEdGraphSchema_K2::PN_Then);

        UK2Node_VariableGet* GetSubW = DGRBP::AddVarGet(G, TEXT("SubtitleShout"), 2120, 160, HUDSubClass);
        DGRBP::Connect(CastHUD->GetCastResultPin(), GetSubW->FindPin(UEdGraphSchema_K2::PN_Self));
        UK2Node_CallFunction* ValSubW = DGRBP::AddCall(G, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), 2340, 160);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), ValSubW->FindPin(TEXT("Object")));
        UK2Node_IfThenElse* BrSubW = DGRBP::AddBranch(G, 2520, 0);
        DGRBP::Exec(CastHUD, BrSubW);
        DGRBP::Connect(ValSubW->GetReturnValuePin(), BrSubW->GetConditionPin());

        UK2Node_CallFunction* HideSub = DGRBP::AddCall(G, UWidget::StaticClass(), TEXT("SetVisibility"), 2780, 0);
        DGRBP::Connect(GetSubW->FindPin(TEXT("SubtitleShout")), HideSub->FindPin(UEdGraphSchema_K2::PN_Self));
        HideSub->FindPin(TEXT("InVisibility"))->DefaultValue = TEXT("Collapsed");
        DGRBP::Exec(BrSubW, HideSub, UEdGraphSchema_K2::PN_Then);
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GMBP);
    return true;
}

} // namespace DGRNativeSubtitles
