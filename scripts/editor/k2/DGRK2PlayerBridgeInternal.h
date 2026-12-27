#pragma once

#include "CoreMinimal.h"

class UBlueprint;
struct FK2Diag;

namespace DGRK2 {

bool AddPlayerBridgeRPCsAndOnReps(
    UBlueprint* BP, UClass* GMClass, UClass* SoulRepClass,
    UClass* ToastClass, UClass* SoulCatalogClass, UClass* PHUDClass, FK2Diag& Diag);

bool AddPlayerBridgeSpaceRigExtensions(
    UBlueprint* BP, UClass* OrderMenuClass, UClass* PreviewClass, UClass* TopBarResClass,
    UClass* DrinkCardInfoClass, UClass* TopBarCoinsClass, UClass* InfoDrawerClass,
    UClass* PHUDClass, FK2Diag& Diag);

} // namespace DGRK2
