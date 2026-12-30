#include "DGRK2ChatCommands.h"
#include "K2CommonOps.h"

#include "EChatMessageType.h"
#include "EChatSenderType.h"
#include "FSDChatMessage.h"
#include "FSDGameState.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetStringLibrary.h"
#include "MessagingSubSystem.h"
#include "Subsystems/SubsystemBlueprintLibrary.h"

namespace DGRK2 {

using namespace K2Ops;

void AddChatCommandsOnGM(UBlueprint* GMBP, UClass* CoreClass, UClass* SeatClass, UClass* BridgeClass, UClass* SoulMgrClass, FK2Diag& Diag) {
    (void)CoreClass;
    (void)SeatClass;
    const FEdGraphPinType StrT = FK2Emitter::PinString();
    FEdGraphPinType MsgRefT = FK2Emitter::PinStruct(FFSDChatMessage::StaticStruct());
    MsgRefT.bIsReference = true;
    MsgRefT.bIsConst = true;

    // 1. SendGreenChat(Text) — broadcasts green system/modder chat message via AFSDGameState::ClientNewMessage
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SendGreenChat"), Diag, {
            FK2ParamSpec::In(TEXT("Text"), StrT),
        });
        FK2Val GS = F.Call(UGameFunctionLibrary::StaticClass(), TEXT("GetFSDGameState"));
        F.If(GS.IsValidObj(), [&] {
            FK2Val Msg = F.MakeStruct(FFSDChatMessage::StaticStruct(), {
                { TEXT("MsgType"),    F.Enum(StaticEnum<EChatMessageType>(), static_cast<int64>(EChatMessageType::ES_Game)) },
                { TEXT("Sender"),     F.Str(TEXT("[AGR]")) },
                { TEXT("SenderType"), F.Enum(StaticEnum<EChatSenderType>(), static_cast<int64>(EChatSenderType::Modder)) },
                { TEXT("Msg"),        F.Param(TEXT("Text")) },
            });
            F.CallOn(GS, AFSDGameState::StaticClass(), TEXT("ClientNewMessage"), {
                FK2Arg::Named(TEXT("Msg"), Msg),
            });
        });
        F.End();
    }

    // 2. SyncDevModeToAllBridges() — replicates bDevModeEnabled to every PlayerBridge and updates host UI immediately
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("SyncDevModeToAllBridges"), Diag);
        FK2Val Enabled = F.Var(TEXT("bDevModeEnabled"));
        F.ForEach(F.MapValues(F.Var(TEXT("PlayerBridges"))), [&](const FK2Val&, const FK2Val& Br) {
            F.If(Br.IsValidObj(), [&] {
                F.ExtSet(Br, BridgeClass, TEXT("bRepDevModeEnabled"), Enabled);
                F.CallOn(Br, BridgeClass, TEXT("OnRep_bRepDevModeEnabled"));
            });
        });
        F.End();
    }

    // 3. HandleAgrChatMessage(Message) — parses /agr help, /agr dev (host-only), and cheat commands
    {
        FK2Builder Ev = FK2Builder::BeginCustomEvent(GMBP, TEXT("HandleAgrChatMessage"), Diag, {
            FK2ParamSpec::Ref(TEXT("Message"), MsgRefT),
        });
        Ev.If(Ev.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val Msg  = Ev.Param(TEXT("Message"));
            FK2Val Type = Msg.Field(TEXT("MsgType"));
            FK2Val IsPlayerChat = (Type == Ev.Enum(StaticEnum<EChatMessageType>(), static_cast<int64>(EChatMessageType::ES_Chat)));
            Ev.If(IsPlayerChat, [&] {
                FK2Val T1 = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("Trim"),         { Msg.Field(TEXT("Msg")) });
                FK2Val T2 = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("TrimTrailing"), { T1 });
                Ev.Local(TEXT("L_Cmd"),        Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("ToLower"), { T2 }));
                Ev.Local(TEXT("L_SenderName"), Msg.Field(TEXT("Sender")));
                FK2Val Cmd = Ev.Var(TEXT("L_Cmd"));

                FK2Val IsHelp = Ev.BoolOr(Cmd == Ev.Str(TEXT("/agr")), Cmd == Ev.Str(TEXT("/agr help")));
                FK2Val IsAgrCmd = Ev.Call(UKismetStringLibrary::StaticClass(), TEXT("StartsWith"), {
                    FK2Arg::Named(TEXT("SourceString"), Cmd),
                    FK2Arg::Named(TEXT("InPrefix"),     Ev.Str(TEXT("/agr "))),
                    FK2Arg::Named(TEXT("SearchCase"),   Ev.Enum(StaticEnum<ESearchCase::Type>(), static_cast<int64>(ESearchCase::IgnoreCase))),
                });
                Ev.If(Ev.BoolOr(IsHelp, IsAgrCmd), [&] {
                    // Wait 0.05s so the player's own chat line appears in the HUD BEFORE the [AGR] response
                    Ev.Delay(Ev.Float(0.05f));
                });
                Ev.IfElse(IsHelp, [&] {
                    Ev.SelfCall(TEXT("SendGreenChat"), {
                        FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(
                            u8"Команды AGR: /agr help | /agr dev | /agr card <1-10> | /agr coins | /agr fam99 | /agr alc5 | /agr liver"))),
                    });
                    Ev.SelfCall(TEXT("SendGreenChat"), {
                        FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(
                            u8"Спавн душ (/agr soul <тип>): lust (похоть) | silver (серебро) | gold (золото) | cursed (проклятая) | beer (пиво) | max (предел) | rank (ранг) | common (обычная) | clear (очистить)"))),
                    });
                }, [&] {
                    Ev.If(IsAgrCmd, [&] {
                        // Resolve SenderPS from GameState->PlayerArray by Sender name & check if sender is host
                        Ev.Local(TEXT("L_SenderPS"), Ev.NullObj(APlayerState::StaticClass()));
                        Ev.Local(TEXT("L_IsHost"),   Ev.Bool(false));
                        FK2Val SenderName = Ev.Var(TEXT("L_SenderName"));
                        FK2Val GS = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetGameState"));
                        Ev.If(GS.IsValidObj(), [&] {
                            Ev.ForEach(Ev.ExtGet(GS, AGameStateBase::StaticClass(), TEXT("PlayerArray")), [&](const FK2Val&, const FK2Val& PS) {
                                Ev.If(PS.IsValidObj(), [&] {
                                    FK2Val PName = Ev.CallOn(PS, APlayerState::StaticClass(), TEXT("GetPlayerName"));
                                    Ev.If(StringEqualsIgnoreCase(Ev, PName, SenderName), [&] {
                                        Ev.Set(TEXT("L_SenderPS"), PS);
                                    });
                                });
                            });
                        });
                        FK2Val HostPC = Ev.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), { Ev.Int(0) });
                        Ev.If(HostPC.IsValidObj(), [&] {
                            FK2Val HostPS = Ev.ExtGet(HostPC, AController::StaticClass(), TEXT("PlayerState"));
                            Ev.If(Ev.BoolAnd(HostPS.IsValidObj(), Ev.Var(TEXT("L_SenderPS")) == HostPS), [&] {
                                Ev.Set(TEXT("L_IsHost"), true);
                            });
                        });
                        FK2Val SPS = Ev.Var(TEXT("L_SenderPS"));

                        Ev.IfElse(Cmd == Ev.Str(TEXT("/agr dev")), [&] {
                            Ev.IfElse(Ev.Var(TEXT("L_IsHost")), [&] {
                                Ev.Local(TEXT("L_NewDev"), !Ev.Var(TEXT("bDevModeEnabled")));
                                Ev.Set(TEXT("bDevModeEnabled"), Ev.Var(TEXT("L_NewDev")));
                                Ev.SelfCall(TEXT("SyncDevModeToAllBridges"));
                                Ev.SelfCall(TEXT("SendGreenChat"), {
                                    FK2Arg::Named(TEXT("Text"), SelectString(Ev, Ev.Var(TEXT("L_NewDev")),
                                        Ev.Str(UTF8_TO_TCHAR(u8"DEV-режим: ВКЛ (DEV-кнопки и чит-команды активны у всех)")),
                                        Ev.Str(UTF8_TO_TCHAR(u8"DEV-режим: ВЫКЛ (DEV-кнопки скрыты у всех)")))),
                                });
                            }, [&] {
                                Ev.SelfCall(TEXT("SendGreenChat"), {
                                    FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда /agr dev доступна только хосту."))),
                                });
                            });
                        }, [&] {
                            Ev.IfElse(Ev.Var(TEXT("bDevModeEnabled")), [&] {
                                Ev.Local(TEXT("L_Handled"), Ev.Bool(false));
                                Ev.If(Cmd == Ev.Str(TEXT("/agr coins")), [&] {
                                    Ev.Set(TEXT("L_Handled"), true);
                                    Ev.IfElse(Ev.Var(TEXT("bRoundActive")), [&] {
                                        Ev.SelfCall(TEXT("Server_HandleDevSetCoins999"), { FK2Arg::Named(TEXT("RequesterPS"), SPS) });
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Чит выполнен: 999 монет ада."))) });
                                    }, [&] {
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда доступна только во время раунда за стойкой."))) });
                                    });
                                });
                                Ev.If(Cmd == Ev.Str(TEXT("/agr fam99")), [&] {
                                    Ev.Set(TEXT("L_Handled"), true);
                                    Ev.IfElse(Ev.Var(TEXT("bRoundActive")), [&] {
                                        Ev.SelfCall(TEXT("Server_HandleDevAddFamAlcohol99"), { FK2Arg::Named(TEXT("RequesterPS"), SPS) });
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Чит выполнен: Фамм +99 опьянения."))) });
                                    }, [&] {
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда доступна только во время раунда за стойкой."))) });
                                    });
                                });
                                Ev.If(Cmd == Ev.Str(TEXT("/agr alc5")), [&] {
                                    Ev.Set(TEXT("L_Handled"), true);
                                    Ev.IfElse(Ev.Var(TEXT("bRoundActive")), [&] {
                                        Ev.SelfCall(TEXT("Server_HandleDevAddPlayerAlcohol5"), { FK2Arg::Named(TEXT("RequesterPS"), SPS) });
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Чит выполнен: Игрок +5 опьянения."))) });
                                    }, [&] {
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда доступна только во время раунда за стойкой."))) });
                                    });
                                });
                                Ev.If(Cmd == Ev.Str(TEXT("/agr liver")), [&] {
                                    Ev.Set(TEXT("L_Handled"), true);
                                    Ev.IfElse(!Ev.Var(TEXT("bRoundActive")), [&] {
                                        Ev.SelfCall(TEXT("Server_HandleDevMaxLiver"), { FK2Arg::Named(TEXT("RequesterPS"), SPS) });
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Чит выполнен: Макс. уровень печени."))) });
                                    }, [&] {
                                        Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда /agr liver доступна только вне раунда."))) });
                                    });
                                });
                                for (int32 SkillId = 1; SkillId <= 10; ++SkillId) {
                                    Ev.If(Cmd == Ev.Str(FString::Printf(TEXT("/agr card %d"), SkillId)), [&] {
                                        Ev.Set(TEXT("L_Handled"), true);
                                        Ev.IfElse(Ev.Var(TEXT("bRoundActive")), [&] {
                                            Ev.SelfCall(TEXT("Server_HandleDevGiveCard"), {
                                                FK2Arg::Named(TEXT("RequesterPS"), SPS),
                                                FK2Arg::Named(TEXT("SkillID"),     Ev.Int(SkillId)),
                                            });
                                            Ev.SelfCall(TEXT("SendGreenChat"), {
                                                FK2Arg::Named(TEXT("Text"), Ev.Str(FString::Printf(TEXT("%s #%d."), UTF8_TO_TCHAR(u8"Чит выполнен: выдана карта"), SkillId))),
                                            });
                                        }, [&] {
                                            Ev.SelfCall(TEXT("SendGreenChat"), { FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Команда доступна только во время раунда за стойкой."))) });
                                        });
                                    });
                                }
                                struct FDevSoulAlias { const TCHAR* En; const char* RuUtf8; const TCHAR* Row; const char* LabelUtf8; };
                                static const FDevSoulAlias DevSouls[] = {
                                    { TEXT("/agr soul lust"),   u8"/agr soul похоть",    TEXT("DA_Soul_Unique_Lust01"),    u8"Душа Похоти" },
                                    { TEXT("/agr soul silver"), u8"/agr soul серебро",   TEXT("DA_Soul_Special_Silver01"), u8"Серебряный ключ" },
                                    { TEXT("/agr soul gold"),   u8"/agr soul золото",    TEXT("DA_Soul_Special_Gold01"),   u8"Золотой ключ" },
                                    { TEXT("/agr soul cursed"), u8"/agr soul проклятая", TEXT("DA_Soul_Unique_Ice01"),     u8"Проклятая душа" },
                                    { TEXT("/agr soul beer"),   u8"/agr soul пиво",      TEXT("DA_Soul_Unique_Pride01"),   u8"Душа нового пива" },
                                    { TEXT("/agr soul max"),    u8"/agr soul предел",    TEXT("DA_Soul_Unique_Charity01"), u8"Душа предела опьянения (+5)" },
                                    { TEXT("/agr soul rank"),   u8"/agr soul ранг",      TEXT("DA_Soul_Unique_Dareka01"),  u8"Душа ранга карт" },
                                    { TEXT("/agr soul common"), u8"/agr soul обычная",   TEXT("DA_Soul_Common_Blessed01"), u8"Обычная душа (Благословение)" },
                                };
                                for (const FDevSoulAlias& DS : DevSouls) {
                                    Ev.If(Ev.BoolOr(Cmd == Ev.Str(DS.En), Cmd == Ev.Str(UTF8_TO_TCHAR(DS.RuUtf8))), [&] {
                                        Ev.Set(TEXT("L_Handled"), true);
                                        FK2Val SM = Ev.Var(TEXT("SoulAndRabbitManager"));
                                        Ev.IfElse(SM.IsValidObj(), [&] {
                                            FK2Val Sp;
                                            Ev.CallOn(SM, SoulMgrClass, TEXT("SpawnSpecificSoulDev"), {
                                                FK2Arg::Named(TEXT("RowName"), Ev.Name(DS.Row)),
                                                FK2Arg::Out(Sp, TEXT("AssignedSpot")),
                                            });
                                            Ev.IfElse(Sp >= 0, [&] {
                                                Ev.SelfCall(TEXT("SendGreenChat"), {
                                                    FK2Arg::Named(TEXT("Text"), Ev.Str(FString::Printf(TEXT("%s: %s (%s #"),
                                                        UTF8_TO_TCHAR(u8"Чит выполнен: заспавнена"), UTF8_TO_TCHAR(DS.LabelUtf8), UTF8_TO_TCHAR(u8"спот"))) + IntToString(Ev, Sp) + Ev.Str(TEXT(")."))),
                                                });
                                            }, [&] {
                                                Ev.SelfCall(TEXT("SendGreenChat"), {
                                                    FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Нет свободных спотов для душ. Очистите их: /agr soul clear"))),
                                                });
                                            });
                                        }, [&] {
                                            Ev.SelfCall(TEXT("SendGreenChat"), {
                                                FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Менеджер душ ещё не инициализирован."))),
                                            });
                                        });
                                    });
                                }
                                Ev.If(Ev.BoolOr(Cmd == Ev.Str(TEXT("/agr soul clear")), Cmd == Ev.Str(UTF8_TO_TCHAR(u8"/agr soul очистить"))), [&] {
                                    Ev.Set(TEXT("L_Handled"), true);
                                    FK2Val SM = Ev.Var(TEXT("SoulAndRabbitManager"));
                                    Ev.IfElse(SM.IsValidObj(), [&] {
                                        Ev.CallOn(SM, SoulMgrClass, TEXT("DespawnAllSoulsAndRabbit"));
                                        Ev.SelfCall(TEXT("SendGreenChat"), {
                                            FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Чит выполнен: все заспавненные души удалены."))),
                                        });
                                    }, [&] {
                                        Ev.SelfCall(TEXT("SendGreenChat"), {
                                            FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Менеджер душ ещё не инициализирован."))),
                                        });
                                    });
                                });
                                Ev.If(!Ev.Var(TEXT("L_Handled")), [&] {
                                    Ev.SelfCall(TEXT("SendGreenChat"), {
                                        FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"Неизвестная команда. Введите /agr help"))),
                                    });
                                });
                            }, [&] {
                                Ev.SelfCall(TEXT("SendGreenChat"), {
                                    FK2Arg::Named(TEXT("Text"), Ev.Str(UTF8_TO_TCHAR(u8"DEV-режим выключен. Хост может включить его командой /agr dev"))),
                                });
                            });
                        });
                    });
                });
            });
        });
        Ev.End();
    }

    // 4. BindChatCommandsOnServer() — binds UMessagingSubSystem::OnNewMessage -> HandleAgrChatMessage
    {
        FK2Builder F = FK2Builder::BeginFunction(GMBP, TEXT("BindChatCommandsOnServer"), Diag);
        F.If(F.Call(AActor::StaticClass(), TEXT("HasAuthority")), [&] {
            FK2Val Sub = F.Call(USubsystemBlueprintLibrary::StaticClass(), TEXT("GetGameInstanceSubsystem"), {
                FK2Arg::Named(TEXT("ContextObject"), F.Self()),
                FK2Arg::Named(TEXT("Class"),         F.Cls(UMessagingSubSystem::StaticClass())),
            });
            F.TryCast(Sub, UMessagingSubSystem::StaticClass(), [&](const FK2Val& MS) {
                F.BindDelegate(MS, UMessagingSubSystem::StaticClass(), TEXT("OnNewMessage"), TEXT("HandleAgrChatMessage"));
            });
        });
        F.End();
    }
}

} // namespace DGRK2
