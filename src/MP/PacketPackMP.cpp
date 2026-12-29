#include "MP/PacketPackMP.h"

#include "std/ios_base/Init.h"

#include "MP/func_player_update_loc.h"
#include "MP/func_player_status.h"
#include "MP/func_player_sync.h"
#include "MP/func_player_update_loc_mot1.h"
#include "MP/func_bullet_register.h"
#include "MP/func_homing_bullet_register.h"
#include "MP/func_gimmick_trigger.h"
#include "MP/func_hit_force.h"
#include "MP/func_explode_fx.h"
#include "MP/func_explode_fx_reliable.h"
#include "MP/func_play_message.h"
#include "MP/func_apply_skill.h"
#include "MP/func_apply_item.h"
#include "MP/func_rule_stage.h"
#include "MP/func_rule_time_limit.h"
#include "MP/func_rule_score_limit.h"
#include "MP/func_rule_gamestart.h"
#include "MP/func_player_ready.h"
#include "MP/func_player_notready.h"
#include "MP/func_player_team.h"
#include "MP/func_player_info.h"
#include "MP/func_player_info_for_host.h"
#include "MP/func_player_info_protector.h"
#include "MP/func_player_info_weapon.h"
#include "MP/func_player_info_status.h"
#include "MP/func_player_load_end.h"
#include "MP/func_player_play_end.h"
#include "MP/func_enemy_status.h"
#include "MP/func_enemy_status_sp.h"
#include "MP/func_enemy_sync.h"
#include "MP/func_enemy_update_loc.h"
#include "MP/func_enemy_update_loc_mot1.h"
#include "MP/func_damaged_enemy_sp.h"
#include "MP/func_player_weapon_temp.h"
#include "MP/func_resolve_team_balance.h"
#include "MP/func_client_update.h"
#include "MP/func_game_start.h"
#include "MP/func_game_end.h"
#include "MP/func_client_timeout.h"
#include "MP/func_game_close.h"
#include "MP/func_game_open.h"
#include "MP/func_rule_player_number.h"
#include "MP/func_bot_on_team.h"
#include "MP/func_ack.h"
#include "MP/func_query_team_request.h"
#include "MP/func_request_character.h"
#include "MP/func_notify_character.h"
#include "MP/func_player_beatable.h"
#include "MP/func_player_life.h"
#include "MP/func_rule_match_type.h"
#include "MP/func_player_warp.h"
#include "MP/func_chat.h"
#include "MP/func_enemy_reinforce.h"
#include "MP/func_player_score.h"
#include "MP/func_player_result_item_id.h"
#include "MP/func_syncallmessage_host.h"
#include "MP/func_syncallmessage_lobby_host.h"
#include "MP/func_sync_dummy.h"
#include "MP/func_sync_complete.h"
#include "MP/func_start_result.h"
#include "MP/func_request_game_start.h"
#include "MP/func_responce_game_start.h"
#include "MP/func_request_time.h"
#include "MP/func_enter_setting.h"

namespace MP {

unsigned char PacketPackMP::GetMessageIndex(int messageId) {
    switch (messageId) {
    case MESSAGE_PLAYER_UPDATE_LOC: return FUNC_PLAYER_UPDATE_LOC;
    case MESSAGE_PLAYER_STATUS: return FUNC_PLAYER_STATUS;
    case MESSAGE_PLAYER_SYNC: return FUNC_PLAYER_SYNC;
    case MESSAGE_PLAYER_UPDATE_LOC_MOT1: return FUNC_PLAYER_UPDATE_LOC_MOT1;
    case MESSAGE_BULLET_REGISTER: return FUNC_BULLET_REGISTER;
    case MESSAGE_HOMING_BULLET_REGISTER: return FUNC_HOMING_BULLET_REGISTER;
    case MESSAGE_GIMMICK_TRIGGER: return FUNC_GIMMICK_TRIGGER;
    case MESSAGE_HIT_FORCE: return FUNC_HIT_FORCE;
    case MESSAGE_EXPLODE_FX: return FUNC_EXPLODE_FX;
    case MESSAGE_EXPLODE_FX_RELIABLE: return FUNC_EXPLODE_FX_RELIABLE;
    case MESSAGE_PLAY_MESSAGE: return FUNC_PLAY_MESSAGE;
    case MESSAGE_APPLY_SKILL: return FUNC_APPLY_SKILL;
    case MESSAGE_APPLY_ITEM: return FUNC_APPLY_ITEM;
    case MESSAGE_RULE_STAGE: return FUNC_RULE_STAGE;
    case MESSAGE_RULE_TIME_LIMIT: return FUNC_RULE_TIME_LIMIT;
    case MESSAGE_RULE_SCORE_LIMIT: return FUNC_RULE_SCORE_LIMIT;
    case MESSAGE_RULE_GAMESTART: return FUNC_RULE_GAMESTART;
    case MESSAGE_PLAYER_READY: return FUNC_PLAYER_READY;
    case MESSAGE_PLAYER_NOTREADY: return FUNC_PLAYER_NOTREADY;
    case MESSAGE_PLAYER_TEAM: return FUNC_PLAYER_TEAM;
    case MESSAGE_PLAYER_INFO: return FUNC_PLAYER_INFO;
    case MESSAGE_PLAYER_INFO_PROTECTOR: return FUNC_PLAYER_INFO_PROTECTOR;
    case MESSAGE_PLAYER_INFO_WEAPON: return FUNC_PLAYER_INFO_WEAPON;
    case MESSAGE_PLAYER_INFO_STATUS: return FUNC_PLAYER_INFO_STATUS;
    case MESSAGE_PLAYER_LOAD_END: return FUNC_PLAYER_LOAD_END;
    case MESSAGE_PLAYER_PLAY_END: return FUNC_PLAYER_PLAY_END;
    case MESSAGE_ENEMY_STATUS: return FUNC_ENEMY_STATUS;
    case MESSAGE_ENEMY_STATUS_SP: return FUNC_ENEMY_STATUS_SP;
    case MESSAGE_ENEMY_SYNC: return FUNC_ENEMY_SYNC;
    case MESSAGE_ENEMY_UPDATE_LOC: return FUNC_ENEMY_UPDATE_LOC;
    case MESSAGE_ENEMY_UPDATE_LOC_MOT1: return FUNC_ENEMY_UPDATE_LOC_MOT1;
    case MESSAGE_DAMAGED_ENEMY_SP: return FUNC_DAMAGED_ENEMY_SP;
    case MESSAGE_PLAYER_WEAPON_TEMP: return FUNC_PLAYER_WEAPON_TEMP;
    case MESSAGE_RESOLVE_TEAM_BALANCE: return FUNC_RESOLVE_TEAM_BALANCE;
    case atn::net::MESSAGE_CLIENT_UPDATE: return FUNC_CLIENT_UPDATE;
    case atn::net::MESSAGE_GAME_START: return FUNC_GAME_START;
    case atn::net::MESSAGE_GAME_END: return FUNC_GAME_END;
    case atn::net::MESSAGE_CLIENT_TIMEOUT: return FUNC_CLIENT_TIMEOUT;
    case atn::net::MESSAGE_GAME_CLOSE: return FUNC_GAME_CLOSE;
    case atn::net::MESSAGE_GAME_OPEN: return FUNC_GAME_OPEN;
    case MESSAGE_RULE_PLAYER_NUMBER: return FUNC_RULE_PLAYER_NUMBER;
    case MESSAGE_BOT_ON_TEAM: return FUNC_BOT_ON_TEAM;
    case MESSAGE_ACK: return FUNC_ACK;
    case MESSAGE_QUERY_TEAM_REQUEST: return FUNC_QUERY_TEAM_REQUEST;
    case MESSAGE_REQUEST_CHARACTER: return FUNC_REQUEST_CHARACTER;
    case MESSAGE_PLAYER_INFO_FOR_HOST: return FUNC_PLAYER_INFO_FOR_HOST;
    case MESSAGE_NOTIFY_CHARACTER: return FUNC_NOTIFY_CHARACTER;
    case MESSAGE_PLAYER_BEATABLE: return FUNC_PLAYER_BEATABLE;
    case MESSAGE_PLAYER_LIFE: return FUNC_PLAYER_LIFE;
    case MESSAGE_RULE_MATCH_TYPE: return FUNC_RULE_MATCH_TYPE;
    case MESSAGE_PLAYER_WARP: return FUNC_PLAYER_WARP;
    case MESSAGE_CHAT: return FUNC_CHAT;
    case MESSAGE_ENEMY_REINFORCE: return FUNC_ENEMY_REINFORCE;
    case MESSAGE_PLAYER_SCORE: return FUNC_PLAYER_SCORE;
    case MESSAGE_PLAYER_RESULT_ITEM_ID: return FUNC_PLAYER_RESULT_ITEM_ID;
    case MESSAGE_SYNCALLMESSAGE_HOST: return FUNC_SYNCALLMESSAGE_HOST;
    case MESSAGE_SYNC_DUMMY: return FUNC_SYNC_DUMMY;
    case MESSAGE_SYNC_COMPLETE: return FUNC_SYNC_COMPLETE;
    case MESSAGE_START_RESULT: return FUNC_START_RESULT;
    case MESSAGE_REQUEST_GAME_START: return FUNC_REQUEST_GAME_START;
    case MESSAGE_RESPONCE_GAME_START: return FUNC_RESPONCE_GAME_START;
    case MESSAGE_REQUEST_TIME: return FUNC_REQUEST_TIME;
    case MESSAGE_ENTER_SETTING: return FUNC_ENTER_SETTING;
    case MESSAGE_SYNCALLMESSAGE_LOBBY_HOST: return FUNC_SYNCALLMESSAGE_LOBBY_HOST;
    default:
        break;
    }
    DebugPrint(0, "invalid messageID\n");
    return 0;
}

atn::net::FuncMessage* PacketPackMP::GetMessage(unsigned char index) {
    static func_player_update_loc sPlayerUpdateLoc;
    static func_player_status sPlayerStatus;
    static func_player_sync sPlayerSync;
    static func_player_update_loc_mot1 sPlayerUpdateLocMot1;
    static func_bullet_register sBulletRegister;
    static func_gimmick_trigger sGimmickTrigger;
    static func_hit_force sHitForce;
    static func_explode_fx sExplodeFx;
    static func_play_message sPlayMessage;
    static func_apply_skill sApplySkill;
    static func_apply_item sApplyItem;
    static func_rule_stage sRuleStage;
    static func_rule_time_limit sRuleTimeLimit;
    static func_rule_score_limit sRuleScoreLimit;
    static func_rule_gamestart sRuleGamestart;
    static func_player_ready sPlayerReady;
    static func_player_notready sPlayerNotready;
    static func_player_team sPlayerTeam;
    static func_player_info sPlayerInfo;
    static func_player_info_protector sPlayerInfoProtector;
    static func_player_info_weapon sPlayerInfoWeapon;
    static func_player_info_status sPlayerInfoStatus;
    static func_player_load_end sPlayerLoadEnd;
    static func_player_play_end sPlayerPlayEnd;
    static func_enemy_status sEnemyStatus;
    static func_enemy_status_sp sEnemyStatusSp;
    static func_enemy_sync sEnemySync;
    static func_enemy_update_loc sEnemyUpdateLoc;
    static func_enemy_update_loc_mot1 sEnemyUpdateLocMot1;
    static func_damaged_enemy_sp sDamagedEnemySp;
    static func_player_weapon_temp sPlayerWeaponTemp;
    static func_resolve_team_balance sResolveTeamBalance;
    static func_client_update sClientUpdate;
    static func_game_start sGameStart;
    static func_game_end sGameEnd;
    static func_client_timeout sClientTimeout;
    static func_game_close sGameClose;
    static func_game_open sGameOpen;
    static func_rule_player_number sRulePlayerNumber;
    static func_bot_on_team sBotOnTeam;
    static func_ack sAck;
    static func_query_team_request sQueryTeamRequest;
    static func_request_character sRequestCharacter;
    static func_player_info_for_host sPlayerInfoForHost;
    static func_notify_character sNotifyCharacter;
    static func_player_beatable sPlayerBeatable;
    static func_player_life sPlayerLife;
    static func_rule_match_type sRuleMatchType;
    static func_player_warp sPlayerWarp;
    static func_chat sChat;
    static func_enemy_reinforce sEnemyReinforce;
    static func_player_score sPlayerScore;
    static func_player_result_item_id sPlayerResultItemId;
    static func_syncallmessage_host sSyncallmessageHost;
    static func_sync_dummy sSyncDummy;
    static func_sync_complete sSyncComplete;
    static func_start_result sStartResult;
    static func_homing_bullet_register sHomingBulletRegister;
    static func_request_game_start sRequestGameStart;
    static func_responce_game_start sResponceGameStart;
    static func_request_time sRequestTime;
    static func_enter_setting sEnterSetting;
    static func_syncallmessage_lobby_host sSyncallmessageLobbyHost;
    static func_explode_fx_reliable sExplodeFxReliable;
    static atn::net::FuncMessage* sMessages[FUNC_MESSAGE_COUNT] = {
        0,
        &sPlayerUpdateLoc,
        &sPlayerStatus,
        &sPlayerSync,
        &sPlayerUpdateLocMot1,
        &sBulletRegister,
        &sGimmickTrigger,
        &sHitForce,
        &sExplodeFx,
        &sPlayMessage,
        &sApplySkill,
        &sApplyItem,
        &sRuleStage,
        &sRuleTimeLimit,
        &sRuleScoreLimit,
        &sRuleGamestart,
        &sPlayerReady,
        &sPlayerNotready,
        &sPlayerTeam,
        &sPlayerInfo,
        &sPlayerInfoProtector,
        &sPlayerInfoWeapon,
        &sPlayerInfoStatus,
        &sPlayerLoadEnd,
        &sPlayerPlayEnd,
        &sEnemyStatus,
        &sEnemyStatusSp,
        &sEnemySync,
        &sEnemyUpdateLoc,
        &sEnemyUpdateLocMot1,
        &sDamagedEnemySp,
        &sPlayerWeaponTemp,
        &sResolveTeamBalance,
        &sClientUpdate,
        &sGameStart,
        &sGameEnd,
        &sClientTimeout,
        &sGameClose,
        &sGameOpen,
        &sRulePlayerNumber,
        &sBotOnTeam,
        &sAck,
        &sQueryTeamRequest,
        &sRequestCharacter,
        &sPlayerInfoForHost,
        &sNotifyCharacter,
        &sPlayerBeatable,
        &sPlayerLife,
        &sRuleMatchType,
        &sPlayerWarp,
        &sChat,
        &sEnemyReinforce,
        &sPlayerScore,
        &sPlayerResultItemId,
        &sSyncallmessageHost,
        &sSyncDummy,
        &sSyncComplete,
        &sStartResult,
        &sHomingBulletRegister,
        &sRequestGameStart,
        &sResponceGameStart,
        &sRequestTime,
        &sEnterSetting,
        &sSyncallmessageLobbyHost,
        &sExplodeFxReliable,
    };

    if (index >= FUNC_MESSAGE_COUNT) {
        index = 0;
    }
    return sMessages[index];
}

}  // namespace MP
