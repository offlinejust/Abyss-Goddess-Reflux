#pragma once

#include "K2Builder.h"
#include "infra/DGRWidgetBuilder.h"

class UBlueprint;
class UClass;
class UHorizontalBox;
class UVerticalBox;
class UWidgetBlueprint;

// Flip to 0 before public release to strip all temporary DEV cheat UI and RPCs cleanly in one place.
#define DGR_ENABLE_DEV_CHEATS 1

namespace DGRK2 {

void AddDevCheatServerHandlersOnGM(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatClass, UClass* BridgeClass, FK2Diag& Diag);
void AddDevCheatRPCsOnBridge(UBlueprint* BP, UClass* GMClass, FK2Diag& Diag);

void AddDevCheatWidgetsOnPlayerHUD(Infra::FWidgetTreeBuilder& UI, UHorizontalBox* RowActions, UVerticalBox* TopLeftVBox, UBlueprint* WBP, FK2Diag& Diag);
void AddDevCheatEventsOnPlayerHUD(UWidgetBlueprint* WBP, UClass* BridgeClass, FK2Diag& Diag);
void BindDevCheatEventsInHUDConstruct(FK2Builder& Ev);

void AddDevCheatWidgetOnBarMenu(Infra::FWidgetTreeBuilder& UI, UVerticalBox* MainVBox);
void AddDevCheatEventsOnBarMenu(UWidgetBlueprint* PanelWBP, UClass* BridgeClass, FK2Diag& Diag);
void BindDevCheatInBarMenuConstruct(FK2Builder& Ev);

} // namespace DGRK2
