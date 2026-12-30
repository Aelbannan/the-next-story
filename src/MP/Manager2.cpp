#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MP/PacketPackMP.h"

#include <algorithm>
#include <extras.h>
#include <revolution/os/OSTime.h>
#include <revolution/SC.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "AIManager.h"
#include "ApplySkill.h"
#include "Arms.h"
#include "AttackInfo.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "ErrorManager.h"
#include "EventHookList.h"
#include "GameBgm.h"
#include "GameScene.h"
#include "GameSaveData.h"
#include "GameTask.h"
#include "Protector.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "GimmickManager.h"
#include "HomeButtonMenu.h"
#include "HomingBullet.h"
#include "Inventory.h"
#include "LogMessageTask.h"
#include "BattleEffSe.h"
#include "MP/Chara.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenu.h"
#include "MP/D2AMpMenuCockpit.h"
#include "MP/D2AMpMenuFriend.h"
#include "MP/D2AMpMenuFriendRoom.h"
#include "MP/D2AMpMenuLobby.h"
#include "MP/D2AMpMenuMessageList.h"
#include "MP/D2AMpMenuResult.h"
#include "MP/D2AMpMenuSetRule.h"
#include "MP/Popup.h"
#include "MP/ProfileData.h"
#include "MP/SaveLoad.h"
#include "MP/Text.h"
#include "MapManager.h"
#include "MapTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "PopupTask.h"
#include "Random.h"
#include "ReplayBuffer.h"
#include "SetConfig.h"
#include "SpecialEnemyBase.h"
#include "atn/AudioDevice.h"
#include "atn/ColliUtil.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/FadeColor.h"
#include "atn/Font.h"
#include "atn/Keyboard.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/Pad.h"
#include "atn/net/FuncMessage.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/CubePad.h"
#include "atn/WiiPad.h"
#include "boost/array.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/Skill.h"
#include "gmk/Cannonball.h"
#include "gmk/DropItem.h"
#include "gmk/Item.h"
#include "revoex/net_startup.h"
#include "std/ios_base/Init.h"

MP::Manager2* MP::Manager2::instance_;
int gMatchVersion = 1;  // version, sent as ManagerMP::GetVersionKey() when the consoles look for each other

namespace MP {
int CheckUserSetting(atn::net::UserSetting* data, int write);
int EvaluateMatch(int server, void* param);
int AcceptMember(const unsigned char* data, void* param);
int OnReceive(unsigned int id, const unsigned char* data, unsigned int size);
void OnRankingLoaded(int error, Ranking::Entry* rankingEntries);
}

// Callbacks of the network thread (atn::net::Manager::Callbacks).
int LoadUserList(atn::net::UserData* list, int size);  // 0x804F7ECC, name descriptive
int GetSaveError();

namespace MP {

typedef atn::static_vector<const gs::WarpPoint*, 32> StartPoints;

}  // namespace MP

namespace MP {

// Maps of the three modes by number (MatchRule::mPlayStage).
static const GameTask::Option sStageOptions[3][10] = {
    {GameTask::Option(4, 1, 3), GameTask::Option(4, 1, 1), GameTask::Option(4, 1, 9),
     GameTask::Option(4, 1, 8), GameTask::Option(4, 1, 2), GameTask::Option(4, 1, 7),
     GameTask::Option(4, 1, 4), GameTask::Option(4, 1, 5), GameTask::Option(4, 1, 6),
     GameTask::Option(4, 1, 1)},
    {GameTask::Option(4, 1, 3), GameTask::Option(4, 1, 1), GameTask::Option(4, 1, 9),
     GameTask::Option(4, 1, 8), GameTask::Option(4, 1, 2), GameTask::Option(4, 1, 7),
     GameTask::Option(4, 1, 4), GameTask::Option(4, 1, 5), GameTask::Option(4, 1, 6),
     GameTask::Option(4, 1, 1)},
    {GameTask::Option(3, 3, 7), GameTask::Option(3, 3, 2), GameTask::Option(3, 3, 6),
     GameTask::Option(3, 3, 1), GameTask::Option(3, 3, 3), GameTask::Option(3, 3, 4),
     GameTask::Option(3, 3, 5), GameTask::Option(3, 3, 3), GameTask::Option(3, 3, 1),
     GameTask::Option(3, 3, 1)},
};

// Fields of the status text that the friends see.
enum { FIELD_STATUS, FIELD_MODE, FIELD_NAME, FIELD_NUM, FIELD_MAX, FIELD_KEY, FIELD_NUM_OF };

// What is sent has no padding: PlayerMoveData has 0x35 bytes (0x804E81D0), LobbyData 0x6D (0x804D8250).
#pragma pack(push, 1)

// State of one motion set of a model as it is sent, sizeof 0x0A. Descriptive name.
struct MotionPacket {
    unsigned short mMotionNo;     // +0x00
    unsigned short mFrame;        // +0x02, 63 steps for one frame
    unsigned char mBlend;         // +0x04, 255 for 1.0
    unsigned char mBlendSpeed;    // +0x05
    unsigned char mWeight;        // +0x06
    unsigned char mLoop : 1;      // +0x07
    unsigned char mUnk07_7F : 7;  // never used
    signed char mSpeed;           // +0x08, 127 for 10.0
};

// State of a character as it is sent, sizeof 0x14. Descriptive name.
struct CharaPacket {
    int mArms;                         // +0x00
    unsigned short mCtrlMode;          // +0x04
    unsigned short mCtrlModeSub;       // +0x06
    unsigned short mChantFrame;        // +0x08
    unsigned short mChantTime;         // +0x0A
    int mSkill;                        // +0x0C
    TargetId mTarget;                  // +0x10
    unsigned char mGuard : 1;          // +0x12
    unsigned char mCrouch : 1;
    unsigned char mHide : 1;
    unsigned char mSurrounded : 1;
    unsigned char mHasChanted : 1;
    unsigned char mTransparent : 1;
    unsigned char mIsEntry : 1;  // an enemy of mEntries, else a computer player
    unsigned char mHasHideSide : 1;
    unsigned char mCondition80000 : 1;    // +0x13, one bit of CharaStatus::mCondition each
    unsigned char mCondition4 : 1;
    unsigned char mCondition2000000 : 1;
    unsigned char mCondition400000 : 1;
    unsigned char mCondition1 : 1;
    unsigned char mCondition8000 : 1;
    unsigned char mCondition20 : 1;
    unsigned char mCondition80 : 1;
};

#pragma pack(pop)

// 0x804CF194, name descriptive: returns the current time
s64 GetCurrentTime() {
    return OSGetTime();
}

// 0x804CF198, name descriptive: writes the motions of a MotionPacket to a model
void ApplyMotionPacket(const MotionPacket* packet, atn::Model* model, int set) {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_MP_RESULT) {
        return;
    }
    int motionNo = model->GetMotionNo(set);
    model->SetMotion(set, packet->mMotionNo, 0.0f, packet->mLoop, 0, 0.1f, 1);
    float frame = packet->mFrame / 63.0f;
    float speed = packet->mSpeed / 12.7f;
    if (packet->mMotionNo != motionNo ||
        (packet->mLoop == 0 && fabsf(frame - model->GetMotionFrame(set)) > 8.0f * speed)) {
        model->SetMotionFrame(set, frame);
    } else if (packet->mLoop == 0) {
        if (fabsf(frame - model->GetMotionFrame(set)) > 4.0f * speed) {
            if (frame - model->GetMotionFrame(set) > 4.0f * speed) {
                model->SetMotionFrame(set, model->GetMotionFrame(set) + 2.0f * speed);
            } else {
                model->SetMotionFrame(set, model->GetMotionFrame(set) - 2.0f * speed);
            }
        }
    }
    model->SetMotionSpeed(set, speed);
    model->SetMotionBlend(set, packet->mBlend / 255.0f);
    model->mMotionSets[set].mBlendSpeed = packet->mBlendSpeed / 255.0f;
    model->SetMotionWeight(set, packet->mWeight / 255.0f);
}

// 0x804CF374, name descriptive: fills a MotionPacket from a model
void MakeMotionPacket(MotionPacket* packet, const atn::Model* model, int set) {
    const atn::Model::MotionSet& motion = model->mMotionSets[set];
    packet->mMotionNo = model->GetMotionNo(set);
    packet->mFrame = model->GetMotionFrame(set) * 63.0f;
    packet->mSpeed = model->GetMotionSpeed(set) * 12.7f;
    packet->mBlend = motion.mBlend * 255.0f;
    packet->mBlendSpeed = motion.mBlendSpeed * 255.0f;
    packet->mWeight = model->GetMotionWeight(set) * 255.0f;
    packet->mLoop = model->IsMotionLoop(set);
}

// Motion set with the largest weight.
// 0x804CF424, name descriptive.
int GetMainMotionSet(const atn::Model* model) {
    int result = 0;
    float weight = 0.0f;
    for (int i = 0; i < model->GetActiveSetNum(); i++) {
        if (weight < model->GetMotionWeight(i)) {
            weight = model->GetMotionWeight(i);
            result = i;
        }
    }
    return result;
}

// 0x804CF468, name descriptive: fills a CharaPacket from a character
void MakeCharaPacket(CharaPacket* packet, const CharaTask* chara) {
    packet->mArms = chara->mArmsNo;
    packet->mCtrlMode = chara->GetCtrlMode();
    packet->mCtrlModeSub = chara->GetCtrlModeSub();
    packet->mChantFrame = chara->IsChanting() ? (unsigned short)chara->GetChantFrame() : 0;
    packet->mChantTime = chara->IsChanting() ? (unsigned short)chara->GetChantTime() : 0;
    packet->mSkill = chara->GetSkill() != 0 ? chara->GetSkill()->mId : 0;
    packet->mGuard = chara->GetGuard();
    packet->mCrouch = chara->GetCrouch();
    packet->mHide = chara->GetHide();
    packet->mSurrounded = chara->mSurrounded;
    packet->mHasChanted = chara->mHasChanted;
    packet->mTransparent = chara->mTransparent;
    packet->mHasHideSide = chara->GetHide() && chara->GetHideSide() != CharaPointMove::HIDE_SIDE_NONE;
    packet->mIsEntry = 0;
    packet->mTarget = Manager2::instance_->GetTargetId(chara->mAIData.mTarget);
    packet->mCondition80000 = chara->mStatus.CheckCondition(CharaStatus::COND_GUARD_BREAK);
    packet->mCondition4 = chara->mStatus.CheckCondition(CharaStatus::COND_SILENCE);
    packet->mCondition2000000 = chara->mStatus.CheckCondition(CharaStatus::COND_SLIP);
    packet->mCondition400000 = chara->mStatus.CheckCondition(CharaStatus::COND_WEAK_POISON);
    packet->mCondition1 = chara->mStatus.CheckCondition(CharaStatus::COND_POISON);
    packet->mCondition8000 = chara->mStatus.CheckCondition(CharaStatus::COND_BETOBETO);
    packet->mCondition20 = chara->mStatus.CheckCondition(CharaStatus::COND_DEAD);
    packet->mCondition80 = chara->mStatus.CheckCondition(CharaStatus::COND_PARALYSIS);
}

// 0x804CF634, name descriptive: reads mTransparent
int IsTransparent(const CharaTask* chara) {
    return chara->mTransparent;
}

// 0x804CF640, name descriptive: writes a CharaPacket to a character
void ApplyCharaPacket(const CharaPacket* packet, CharaTask* chara) {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_MP_RESULT) {
        return;
    }
    if (packet->mArms != chara->mArmsNo) {
        if (packet->mArms == -1) {
            chara->RemoveArms(0);
        } else {
            chara->ChangeArms(packet->mArms, 0, 0);
        }
    }
    chara->SetControlMode(packet->mCtrlMode);
    chara->SetCtrlModeSub(packet->mCtrlModeSub);
    chara->SetChantFrame(packet->mChantFrame);
    chara->SetChantTime(packet->mChantTime);
    const db::Skill* skill = packet->mSkill > 0 ? db::GetSkill(packet->mSkill) : 0;
    chara->mPrevSkill = chara->GetSkill();
    chara->mSkill = skill;
    if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        chara->SetGuard(packet->mGuard == 1);
        chara->SetCrouch(packet->mCrouch == 1);
        chara->mHide = packet->mHide == 1;
        chara->mSurrounded = packet->mSurrounded == 1;
        chara->mHasChanted = packet->mHasChanted == 1;
        if (packet->mTransparent != 1) {
            chara->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        } else {
            chara->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        int hide = 0;
        if (packet->mHasHideSide == 1) {
            hide = 3;
        }
        chara->mHideSide = hide;

        if (packet->mCondition80000 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_GUARD_BREAK)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_GUARD_BREAK, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopGuardBreakEfp(chara->GetModel());
                BattleTask* battle = BattleTask::Order();
                atn::Vector3 offset = chara->GetConditionEffOffset();
                battle->PlayGuardBreakEfp(chara->GetModel(), chara->GetModel(), offset, chara->GetConditionEffScale());
            }
        } else if (!packet->mCondition80000 && chara->GetStatus()->CheckCondition(CharaStatus::COND_GUARD_BREAK)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_GUARD_BREAK);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopGuardBreakEfp(chara->GetModel());
            }
        }
        if (packet->mCondition4 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_SILENCE, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopSilenceEfp(chara->GetModel());
                BattleTask::Order()->PlaySilenceEfp(chara->GetModel(), chara->GetModel(),
                                                    chara->GetConditionEffScale());
            }
        } else if (!packet->mCondition4 && chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_SILENCE);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopSilenceEfp(chara->GetModel());
            }
        }
        if (packet->mCondition2000000 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_SLIP)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_SLIP, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopSlipEfp(chara->GetModel());
                BattleTask::Order()->PlaySlipEfp(chara->GetModel(), chara->GetModel(), chara->GetConditionEffScale());
            }
        } else if (!packet->mCondition2000000 && chara->GetStatus()->CheckCondition(CharaStatus::COND_SLIP)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_SLIP);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopSlipEfp(chara->GetModel());
            }
        }
        if (packet->mCondition400000 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_WEAK_POISON)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_WEAK_POISON, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopWeakPoisonEfp(chara->GetModel());
                BattleTask::Order()->PlayWeakPoisonEfp(chara->GetModel(), chara->GetModel());
            }
        } else if (!packet->mCondition400000 && chara->GetStatus()->CheckCondition(CharaStatus::COND_WEAK_POISON)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_WEAK_POISON);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopWeakPoisonEfp(chara->GetModel());
            }
        }
        if (packet->mCondition1 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_POISON)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_POISON, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopPoisonEfp(chara->GetModel());
                BattleTask::Order()->PlayPoisonEfp(chara->GetModel(), chara->GetModel());
            }
        } else if (!packet->mCondition1 && chara->GetStatus()->CheckCondition(CharaStatus::COND_POISON)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_POISON);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopPoisonEfp(chara->GetModel());
            }
        }
        if (packet->mCondition8000 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_BETOBETO)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_BETOBETO, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopBetoEfp(chara->GetModel());
                BattleTask::Order()->RemoveBetoModel(chara);
                BattleTask::Order()->PlayBetoEfp(chara->GetModel(), chara->GetModel());
                BattleTask::Order()->AddBetoModel(chara);
            }
        } else if (!packet->mCondition8000 && chara->GetStatus()->CheckCondition(CharaStatus::COND_BETOBETO)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_BETOBETO);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopBetoEfp(chara->GetModel());
                BattleTask::Order()->RemoveBetoModel(chara);
            }
        }
        if (packet->mCondition80 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_PARALYSIS)) {
            chara->GetStatus()->SetConditionWithTime(CharaStatus::COND_PARALYSIS, 100000, 0);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopParalyzedEfp(chara->GetModel(), 1);
                BattleTask::Order()->PlayParalyzedEfp(chara->GetModel(), chara->GetModel());
            }
        } else if (!packet->mCondition80 && chara->GetStatus()->CheckCondition(CharaStatus::COND_PARALYSIS)) {
            chara->GetStatus()->ClearCondition(CharaStatus::COND_PARALYSIS);
            if (BattleTask::instance_ != 0) {
                BattleTask::Order()->StopParalyzedEfp(chara->GetModel(), 1);
            }
        }
    } else {
        chara->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
    chara->SetTransparent(packet->mTransparent);
    if (packet->mTransparent == 1) {
        chara->SetFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
    } else {
        chara->ClearFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
    }
    chara->GetAIData()->mBattleMode = packet->mTransparent != 1;
    if (packet->mIsEntry && packet->mCondition20 && !chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        if (chara->IsBoss() == 1) {
            chara->GetStatus()->SetCondition(CharaStatus::COND_DEAD, 0);
        } else {
            chara->SetDead();
        }
    }
    if (MP::Manager2::Instance()->FindPlayerByChara(chara) != 0) {
        PlayerInfo* player = MP::Manager2::Instance()->FindPlayerByChara(chara);
        if (player->mChara != 0 &&
            ((BattleCharaTask*)player->mChara)->mTargetMode != BattleCharaTask::TARGET_MODE_AUTO) {
            player->mChara->GetAIData()->mPrevTarget = player->mChara->GetAIData()->mTarget;
            player->mChara->GetAIData()->mTarget = MP::Manager2::Instance()->GetTarget(packet->mTarget);
        }
    }
    if (MP::Manager2::Instance()->FindEntryByChara(chara) != 0) {
        ListEntry* entry = MP::Manager2::Instance()->FindEntryByChara(chara);
        if (entry->mChara != 0 && ((BattleCharaTask*)entry->mChara)->mTargetMode != BattleCharaTask::TARGET_MODE_AUTO) {
            entry->mChara->GetAIData()->mPrevTarget = entry->mChara->GetAIData()->mTarget;
            entry->mChara->GetAIData()->mTarget = MP::Manager2::Instance()->GetTarget(packet->mTarget);
        }
    }
}

// 0x804D0090, name descriptive: sets or clears the flag 0x80000000 of a collision object
void SetColliEnabled(atn::ColliBase* colli, int enable) {
    if (enable) {
        colli->SetFlags(atn::ColliBase::FLAG_ACTIVE);
    } else {
        colli->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
}

// 0x804D00B8, name descriptive: calls the local flags of GameTask
void SetGameLocalFlag(int flag, int value) {
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetLocalFlag(flag, value);
    }
}

// 0x804D00DC, name descriptive: state of a key of the keyboard
bool IsKeyboardOn(unsigned short key) {
    if (atn::Keyboard::Order() != 0) {
        return atn::Keyboard::Order()->On(atn::Keyboard::PORT_0, key);
    }
    return false;
}

// 0x804D0140, name descriptive: state of a key of CubePad
int IsCubePadOn(atn::CubePad::Key key) {
    if (atn::CubePad::instance_ != 0) {
        return atn::CubePad::instance_->On(atn::CubePad::PORT_0, key);
    }
    return 0;
}

// Files and sounds.
static const char* const sSettingPath = "/database/online/setting.csv";
static const char* const sWaveTablePath = "/database/online/wave_table.csv";
static const char* const sItemTablePath = "/database/online/item_table.csv";
static const char* const sVoiceTablePath = "/database/online/voice_table_xx.u16";
static const char* const sMs001eEfpFile = "/data/effect/ef_ms001e.efp";  // 0x808875A4, name descriptive
static const char* const sMw003fEffFile = "/data/effect/ef_mw003f_01.eff";  // 0x808875A8, name descriptive

// What is sent in which frame: 2 the positions, 4 the characters, 8 the status.
static int sSendSchedule[30] = {14, 0, 2, 0, 2, 0, 14, 0, 2, 0, 2, 0, 14, 0, 2,
                               0,  2, 0, 14, 0, 2, 0, 2, 0, 14, 0, 2, 0, 2, 0};
static const char* sDownVoices[10] = {
    "VO_ARCOM_010", "VO_ARCOM_020", "VO_ARCOM_030", "VO_ARCOM_040", "VO_ARCOM_050",
    "VO_ARCOM_060", "VO_ARCOM_070", "VO_ARCOM_071", "VO_ARCOM_080", "VO_ARCOM_090",
};
static const char* sCommentVoices[36] = {
    "VO_AR001_040", "VO_AR001_050", "VO_AR001_100", "VO_AR001_120", "VO_AR001_150", "VO_AR001_160",
    "VO_AR001_170", "VO_AR001_180", "VO_AR001_200", "VO_AR001_230", "VO_AR002_020", "VO_AR002_040",
    "VO_AR002_080", "VO_AR002_150", "VO_AR002_160", "VO_AR002_230", "VO_AR002_270", "VO_AR002_280",
    "VO_AR002_290", "VO_AR002_310", "VO_AR002_320", "VO_AR002_350", "VO_AR002_430", "VO_AR002_450",
    "VO_AR003_012", "VO_AR003_030", "VO_AR003_120", "VO_AR003_230", "VO_AR003_360", "VO_AR003_490",
    "VO_AR003_580", "VO_AR003_630", "VO_AR003_640", "VO_AR003_650", "VO_AR003_670", "VO_AR003_680",
};
static const char sOtherVoice0[] = "VO_AR001_210";
static const char sOtherVoice1[] = "VO_AR003_620";
static const char* sCheerSe[2] = {"SE_DG009_007_MP", "SE_DG009_012_MP"};  // 0x807910A8, name descriptive
static const char* const sStartSe = "SE_DG009_003_MP";

// Says one of the two other comments of the arena.
// Removed by the linker. Reconstructed from the texts 0x80759AF0 and 0x80759B00, which nothing else uses; the name and
// body are not proven. Compare Manager2::PlayRandomVoice().
void PlayOtherVoice() {
    GameVoice* voice = GameVoice::instance_;
    voice->Play((rand() & 1) == 0 ? sOtherVoice0 : sOtherVoice1, 1.0f, 0, 1);
}

void SetConfigClearColor(atn::RenderConfig* config, const atn::Color& color);

// Colors of the menus, used while there is no GameTask.
// 0x804D0164, name descriptive.
void SetMenuRenderConfig() {
    atn::RenderConfig::ColorMatrix matrix;
    matrix.mEnabled = 1;
    matrix.mRow[0].Set(0.9f, 0.1f, 0.1f, 0.0f);
    matrix.mRow[1].Set(0.1f, 0.9f, 0.1f, 0.0f);
    matrix.mRow[2].Set(0.1f, 0.1f, 0.9f, 0.0f);
    matrix.mRow[3].Set(0.0f, 0.0f, 0.0f, 0.0f);
    atn::RenderConfig::Order()->SetColorMatrix(matrix);
    atn::RenderConfig::Order()->mDof.mEnabled = 0;
    atn::RenderConfig::Order()->mBloom.mEnabled = 0;
    SetConfigClearColor(atn::RenderConfig::Order(), atn::Color(0.8627f, 0.8627f, 0.8627f, 1.0f));
}

// Clear color of the renderer.
// 0x804D0304, name descriptive.
void SetConfigClearColor(atn::RenderConfig* config, const atn::Color& color) {
    config->SetClearColor(color);
}

#pragma pack(push, 1)

// Messages with one number (0x804EA538 to 0x804EA814).
struct NumberData : atn::net::FuncMessagePayload {
    int mValue;  // +0x00
};
struct ByteData : atn::net::FuncMessagePayload {
    signed char mValue;  // +0x00
};

// MESSAGE_SYNCALLMESSAGE_HOST and MESSAGE_SYNCALLMESSAGE_LOBBY_HOST (0x804D8250): the rules and the players in the
// lobby.
struct LobbyData : atn::net::FuncMessagePayload {
    int mStage;                     // +0x00
    int mTimeLimit;                 // +0x04
    unsigned char mUseHealer;       // +0x08
    PlayerSetting mSetting;         // +0x09
    PlayerFlags mFlags;             // +0x25
    unsigned char mTeams[8];        // +0x29
    signed char mCharas[8];         // +0x31
    unsigned char mPrevTeams[8];    // +0x39
    unsigned char mUnk41;           // +0x41, never used
    int mPrevCharas[8];             // +0x42
    short mUnk62;                   // +0x62, never used
    short mLobbyTimer;              // +0x64
    signed char mPlayerNumber;      // +0x66, MatchRule::mPlayerNumber
    unsigned char mLifeRule;        // +0x67
    unsigned char mSequence;        // +0x68
    unsigned char mCharaRule;       // +0x69
    unsigned char mMode;            // +0x6A
    unsigned char mComPlayerMax;    // +0x6B
    unsigned char mType;            // +0x6C
};

#pragma pack(pop)

Manager2::Manager2(atn::Task* parent) : atn::Task(parent) {
    if (HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->mIsEnabled == 1) {
        HomeButtonMenu::instance_->mIsEnabled = 0;
    }
    ManagerMP::CreateInstances();
    if (gLanPlayerNum > 0) {
        ManagerMP::Instance()->SetLanPlayerNum(gLanPlayerNum);
    }
    ManagerMP::Instance()->SetInternet(!gLanPlayerNum);
    Ranking::Create();
    mState = STATE_INIT;
    mRespawnTime = 450;
    mPlayStep = 0;
    mUnk9974 = 0;
    mGameInfo = 1;
    mDebugInfo = 0;
    mClientsInfo = 1;
    mPlayersInfo = 0;
    mControlInfo = 0;
    mUnk530 = 1;
    mPropagateSetting = 1;
    mIsTimeUp = 0;
    mUnk538 = 0;
    mLobbyTimerWait = 0;
    mFrame = 0;
    mLobbyUpdateTimer = 30;
    mVisualUpdateTimer = 1;
    mStatusUpdateTimer = 10;
    mSyncUpdateTimer = 30;
    mStartWait = 0;
    mGameTask = 0;
    mPrevMode = GAME_MODE_PLAYER;
    mPlayedMode = 0;
    mGameMode = GAME_MODE_PLAYER;
    mMatchGroup = 2;
    mIsGameStarting = 0;
    mLobbyDataSent = 0;
    mPlayerLevel = 0;
    mUnk554 = 0;
    mStartTime = 0;
    mUnk60C = 0;
    mUnk5C0 = 1;
    mRankingCategory = 0;
    mErrorNextState = -1;
    mLobbyLocked = 0;
    mCharaSpeedInterpK = 0.95f;
    mErrorMessage = -1;
    mUnk600 = 30;
    mMustSetLevels = 1;
    mLastStartPoint = -1;
    mSaveLoad = 0;
    mButtonUsed = 0;
    mStickUsed = 0;
    mStickMoved = 0;
    mStatusTextSent = 0;
    mCheatDetected = 0;
    mRetryWithoutFriends = 0;
    mRaidHelpPending = 1;
    mIsLastMinuteBgm = 0;
    mConnectionLost = 0;
    memset(mUnk96CC, 0, sizeof(mUnk96CC));
    memset(mUnk96EC, 0, sizeof(mUnk96EC));
    memset(mUnk970C, 0, sizeof(mUnk970C));
    memset(mUnk972C, 0, sizeof(mUnk972C));
    memset(mSlotIds, 0, sizeof(mSlotIds));
    memset(mSlotCharas, PLAYER_ID_NONE, sizeof(mSlotCharas));
    EventHookList::GetInstance()->Clear();
    EventHookList::GetInstance()->Add(-1, OnEvent);

    atn::MindowsFolder* folder = mMindows.CreateFolder("Multiplayer");
    folder->AddInt("MatchGroup", &mMatchGroup, 2, 999, 1, 0, 0);
    folder->AddBool("Game info", &mGameInfo, 0, 0);
    folder->AddBool("Debug info", &mDebugInfo, 0, 0);
    folder->AddBool("Clients info", &mClientsInfo, 0, 0);
    folder->AddBool("Players info", &mPlayersInfo, 0, 0);
    folder->AddBool("Control info", &mControlInfo, 0, 0);
    atn::MindowsFolder* rules = folder->AddFolder("Rules");
    rules->AddInt("Time limit", &mRule.mTimeLimit, -1, 6000, 60, 0, 0);
    rules->AddInt("Score limit", &mRule.mScoreLimit, -1, 1000, 10, 0, 0);
    atn::MindowsFolder* setting = folder->AddFolder("Setting");
    folder->AddBool("Propagate Setting", &mPropagateSetting, 0, 0);
    setting->AddInt("Lobby update timer", &mLobbyUpdateTimer, 0, 10000, 1, 0, 0);
    setting->AddInt("Visual update timer", &mVisualUpdateTimer, 0, 10000, 1, 0, 0);
    setting->AddInt("Status update timer", &mStatusUpdateTimer, 0, 10000, 1, 0, 0);
    setting->AddInt("Sync update timer", &mSyncUpdateTimer, 0, 10000, 1, 0, 0);
    setting->AddInt("Profiler timer", ManagerMP::Instance()->GetProfilerTimer(), 0, 10000, 1, OnProfilerTimer, 0);
    setting->AddInt("Host update timer", (int*)ManagerMP::Instance()->GetHostUpdateTimer(), 0, 10000, 1,
                    OnHostUpdateTimer, 0);
    setting->AddInt("Host ping timer", (int*)ManagerMP::Instance()->GetHostPingTimer(), 0, 10000, 1, OnHostPingTimer,
                    0);
    atn::MindowsFolder* gameplay = folder->AddFolder("Gameplay");
    gameplay->AddInt("Respawn time", &mRespawnTime, 0, 10000, 30, 0, 0);
    gameplay->AddFloat("CharaSpeedInterpK", &mCharaSpeedInterpK, 0.0f, 1.0f, 0.02f, 0, 0);
    atn::MindowsFolder* schedule = folder->AddFolder("Schedule");
    for (int i = 0; i < sizeof(sSendSchedule) / sizeof(sSendSchedule[0]); i++) {
        char name[256];
        sprintf(name, "%d\0", i);
        schedule->AddInt(name, &sSendSchedule[i], 0, 255, 1, 0, 0);
    }

    SetConfig::instance_->mEventUI.mShowTutorial = 0;
    mIsOwnDamage = 0;
    D2AMpMenu::CreateInstance(this);
    D2AMpMenu::GetInstance()->SetTaskPause(1);
    D2AMpMenuCockpit::CreateInstance(this);
    D2AMpMenuCockpit::GetInstance()->SetTaskPause(1);
    D2ACommonDialog::CreateInstance(this);
    D2ACommonDialog::GetInstance()->SetTaskPause(1);
    MapManager::SetTask(this);
    mBackgroundMap = 0;
    atn::SoundManager::instance_->Start();
    const char* groups[3] = {"GROUP_SYSTEM", "GROUP_PC001", "GROUP_MP_EM003"};
    atn::AudioDevice::Order()->LoadBankStatic(groups, 3);
    if (GameBgm::instance_ == 0) {
        GameBgm::SetTask(this);
    }
    if (GameVoice::instance_ == 0) {
        GameVoice::SetTask(this);
        GameVoice::instance_->mVoiceNum = 3;
    }
    mCamera.SetPosition(atn::Vector3(0.0f, -99500.0f, 0.0f));
    mCamera.SetTarget(atn::Vector3(0.0f, -99500.0f, 10.0f));
    mCamera.SetAngleOfView(1.0471976f);
    atn::EffectManager::SetTask(this, 576, 1152, 8, 384);
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    mMenuEfp.LoadRequest("be010_008.efp");
    for (int i = 0; i < PENDING_MAX; i++) {
        mPending[i].mUsed = 0;
    }
    ManagerMP::Instance()->GetNetThread()->Create((OSThreadFunc)atn::net::Manager::ThreadMain, 17);
    ErrorManager::GetInstance()->mCheckPad = 1;
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mRequireFreestyle[0] = 1;
    }
    mFadeColor = atn::FadeColor::SetTask(this, 15, 0xFF000000, 0);
    mFadeColor->mDeleteAtEnd = 1;
    mFadeColor->mStart = 99999;
    mFadeColor->mActive = 1;
}

// The characters in the order of the menu.
static const int sCharaMenuOrder[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 21, 11, 13, 14, 15, 17, 18, 22, 23, 19, 20, 12};

// The choices for the computer players and their numbers. Three tables are one entry longer than what is used of them.
static const int sVersusCharas[] = {0, 6, 1, 2, 3, 5, 4, 8, 7, 10, 9, 11, 13, 19, 20, 14, 15, 23, 17, 18, 22};
static const int sVersusWarriors[16] = {0, 1, 2, 7, 8, 9, 10, 11, 13, 14, 17, 18, 22, 23, 19};
static const int sVersusWizards[] = {3, 4, 5, 6, 15, 20};
static const int sRaidCharas[] = {0, 6, 1, 2, 3, 5, 4, 21};
static const int sRaidWarriors[4] = {0, 1, 2};
static const int sRaidWizards[] = {3, 4, 5, 6};

Manager2::~Manager2() {
    atn::AudioDevice::Order()->ReleaseBankAll();
    atn::AudioDevice::Order()->ReleaseBankStatic();
    atn::SoundManager::instance_->End();
    SetConfig::instance_->mEventUI.mShowTutorial = 1;
    while (ManagerMP::Instance()->GetNetThread()->GetIdle() == 0) {
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)100));
    }
    ManagerMP::Instance()->GetNetThread()->Terminate();
    while (!ManagerMP::Instance()->GetNetThread()->IsTerminated()) {
        OSSleepTicks(OS_MSEC_TO_TICKS((s64)100));
    }
    Ranking::Delete();
    ManagerMP::Instance()->Shutdown();
    ManagerMP::Delete();
    gPacketPack = 0;
    gNetManager = 0;
    EventHookList::GetInstance()->Clear();
    instance_ = 0;
    if (mUnk9974 != 0) {
        mUnk9974 = 0;
    }
    // BUG: the test is the wrong way round, so this does nothing.
    if (mBackgroundMap == 0) {
        mBackgroundMap = 0;
    }
    ErrorManager::GetInstance()->mCheckPad = 0;
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mRequireFreestyle[0] = 0;
    }
    if (HomeButtonMenu::instance_ != 0 && HomeButtonMenu::instance_->mIsEnabled == 0) {
        HomeButtonMenu::instance_->mIsEnabled = 1;
    }
}

bool Manager2::Query() {
    mFadeColor->mStart = 99999;
    if (!atn::SE::IsLoadingBank(0) && !mMenuEfp.IsLoading() && IsChildTaskAllQueried()) {
        atn::eff::nbEffGroup(this, 0);
        D2AMpMenu::instance_->SetTaskPause(0);
        D2AMpMenu::instance_->StartFadeOut(0);
        D2ACommonDialog::instance_->SetTaskPause(0);
        mFadeColor->mStart = 0;
        return true;
    }
    return false;
}

#pragma pack(push, 1)

// MESSAGE_PLAYER_RESULT_ITEM_ID: the item that a player has won.
struct ResultItemData : atn::net::FuncMessagePayload {
    int mId;    // +0x00
    int mItem;  // +0x04
};

// MESSAGE_BOT_ON_TEAM: the computer players.
struct SlotData : atn::net::FuncMessagePayload {
    unsigned char mIds[8];     // +0x00
    unsigned char mCharas[8];  // +0x08
};

// MESSAGE_PLAYER_BEATABLE and MESSAGE_PLAYER_LIFE: a player gets or loses the protection, dies or comes back.
struct PlayerFlagData : atn::net::FuncMessagePayload {
    unsigned char mId;  // +0x00
    unsigned char mOn;  // +0x01
};
struct PlayerLifeData : atn::net::FuncMessagePayload {
    unsigned char mId;      // +0x00
    unsigned char mDead;    // +0x01
    unsigned char mLife;    // +0x02, CharaStatus::mLife
};

// MESSAGE_RULE_GAMESTART: the rules that the host has chosen.
struct RuleData : atn::net::FuncMessagePayload {
    int mStage;           // +0x00
    int mTimeLimit;       // +0x04
    int mScoreLimit;      // +0x08
    int mStartPoints[8];  // +0x0C
    int mItemIndices[3];  // +0x2C
    int mRandom;          // +0x38
};

// MESSAGE_PLAYER_SYNC (own player) and MESSAGE_ENEMY_SYNC (computer player or enemy).
struct StatusData : atn::net::FuncMessagePayload {
    int mHP;                       // +0x00
    short mScore;                  // +0x04
    unsigned char mDefeatNum;      // +0x06
    unsigned char mDeathNum;       // +0x07
    unsigned char mAlive : 1;      // +0x08
    unsigned char mUnk08_40 : 1;  // PlayerInfo::mUnk0D0_00002000
    unsigned char mIsEndPhase : 1;  // PlayerInfo::mIsEndPhase
    unsigned char mIsEntry : 1;  // an enemy of mEntries, else a computer player
    unsigned char mUnk08_0F : 4;  // never used
    unsigned char mId;             // +0x09, player or index of the enemy
};

// MESSAGE_PLAYER_STATUS (own player), MESSAGE_ENEMY_STATUS and MESSAGE_ENEMY_STATUS_SP (computer player or enemy).
struct CharaData : atn::net::FuncMessagePayload {
    CharaPacket mChara;  // +0x00
    unsigned char mId;   // +0x14
};
struct EnemyData : atn::net::FuncMessagePayload {
    CharaPacket mChara;        // +0x00
    unsigned char mId;         // +0x14
    unsigned char mSync[16];   // +0x15, written by SpecialEnemyBase::GetSyncState, already
                               // big-endian
};

// MESSAGE_PLAYER_UPDATE_LOC_MOT1 (own player) and MESSAGE_ENEMY_UPDATE_LOC_MOT1 (computer player or enemy).
struct MoveData : atn::net::FuncMessagePayload {
    atn::Vector3 mPosition;            // +0x00
    atn::Vector3 mMove;                // +0x0C
    HalfVector mReferenceTranslation;  // +0x18
    HalfVector mAimDirection;          // +0x1E
    float mAngle;                      // +0x24
    float mTurn;                       // +0x28
};
struct PlayerMoveData : MoveData {
    MotionPacket mMotion;  // +0x2C
};
struct CharaMoveData : MoveData {
    int mId;                 // +0x2C, player or index of the enemy
    unsigned char mIsEntry;  // +0x30, an enemy of mEntries, else a computer player
    MotionPacket mMotion;    // +0x31
};

// MESSAGE_PLAY_MESSAGE and MESSAGE_CHAT: a player speaks.
struct VoiceData : atn::net::FuncMessagePayload {
    int mVoice;  // +0x00
    int mStartOffset;  // +0x04, start of the voice
};
struct VoiceNoData : atn::net::FuncMessagePayload {
    unsigned short mChara;  // +0x00, from 22 on the kind of a message, see ShowMessage
    unsigned short mNo;     // +0x02
};

// MESSAGE_PLAYER_INFO: the state of a player in the lobby.
struct PlayerStateData : atn::net::FuncMessagePayload {
    PlayerSetting mSetting;  // +0x00, not set by MP::Manager2::SendPlayerState
    PlayerFlags mFlags;      // +0x1C
};

// MESSAGE_QUERY_TEAM_REQUEST: a player wants to change the team.
struct TeamData : atn::net::FuncMessagePayload {
    unsigned char mSequence;  // +0x00
    unsigned char mTeam;      // +0x01
};

// MESSAGE_SYNC_DUMMY and others that only have a number.
struct SequenceData : atn::net::FuncMessagePayload {
    unsigned char mSequence;
};

#pragma pack(pop)

#pragma pack(push, 1)

// MESSAGE_START_RESULT: the points of all players when the match is over.
struct ScoreData : atn::net::FuncMessagePayload {
    short mScores[8];  // +0x00
    int mResult;       // +0x10
};

#pragma pack(pop)

void Manager2::Execute() {
    if (mState == STATE_PLAY && !GetPlayStep()) {
        for (int i = 0; i < GetPlayerNum(); i++) {
            PlayerInfo* player = GetPlayer(i);
            if (player != 0 && player->mValid == 1 && player->mChara != 0) {
                if (player->mChara->IsPausedTask() == 1) {
                    player->mChara->SetTaskPause(0);
                }
                if (player->mChara->IsFreezeTask() == 1) {
                    player->mChara->Activate();
                    player->mChara->SetDeadDone(0);
                    player->mChara->SetTaskPause(0);
                }
            }
        }
    }
    for (int i = 0; i < GetPlayerNum(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (player != 0 && player->mValid == 1 && player->mChara != 0) {
            if (player->mChara->GetStatus()->IsDead() == 1 || IsTransparent(player->mChara)) {
                SetColliEnabled(player->mChara->GetColliCapsule(), 0);
            } else {
                SetColliEnabled(player->mChara->GetColliCapsule(), 1);
            }
        }
    }
    CountDownTimeout();
    UpdatePending();
    ManagerMP::Instance()->Update();
    Ranking::GetInstance()->Update();
    if (ManagerMP::Instance()->IsConnected() == 1) {
        if (mStatusTextSent == 0 && MP::Manager2::Instance()->SendFirstStatus() == 1) {
            mStatusTextSent = 1;
        }
        // While the thread of the network joins a room, it may add messages itself (Manager::OnConnect).
        if (!tns::dwc::isActive() || ManagerMP::Instance()->GetNetThread()->GetIdle() == 1) {
            ManagerMP::Instance()->GetPacketPack()->Update();
        }
        fn_804F5A98();
    } else {
        mStatusTextSent = 0;
    }
    if ((ManagerMP::Instance()->GetConnectionState() == atn::net::Manager::STATE_ERROR ||
         Ranking::GetInstance()->GetState() == atn::net::Ranking::STATE_ERROR) &&
        mState.GetState() != -1 && mState.GetState() != STATE_ERROR && mState.GetState() != -2 &&
        mState.GetState() != -3) {
        SetError(-2, 22);
    }
    mUnk4F8 = 0;
    if (mState == STATE_LOBBY && mSaveLoad != 0) {
        mSaveLoad->IsProcessing();
    }
    if (mGameTask == 0) {
        SetMenuRenderConfig();
    }

    switch (mState) {
    case STATE_ERROR: {
        if (mErrorTextNo != ID_ERROR_MESSAGE_01) {
            SendStatus(FRIEND_STATUS_NONE);
        }
        if (mErrorMessage >= 0) {
            ShowErrorMessage(mErrorMessage);
        }
        mErrorMessage = -1;
        D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_CLOSE);
        bool lost = false;
        int error = ManagerMP::Instance()->GetErrorKind();
        if (error == 2 || error == 3) {
            lost = true;
            if (mErrorNextState != 22) {
                mErrorNextState = 22;
            }
        }
        if (mErrorNextState == 22) {
            if (D2AMpMenuCockpit::GetInstance() != 0) {
                D2AMpMenuCockpit::GetInstance()->End();
            }
            if (D2AMpMenuFriend::GetInstance() != 0) {
                D2AMpMenuFriend::GetInstance()->End();
            }
            if (D2AMpMenuFriendRoom::GetInstance() != 0) {
                D2AMpMenuFriendRoom::GetInstance()->End();
            }
            if (D2AMpMenuLobby::GetInstance() != 0) {
                D2AMpMenuLobby::GetInstance()->End();
            }
            if (D2AMpMenuMessageList::GetInstance() != 0) {
                D2AMpMenuMessageList::GetInstance()->End();
            }
            if (D2AMpMenuResult::GetInstance() != 0) {
                D2AMpMenuResult::GetInstance()->End();
            }
            if (D2AMpMenuSetRule::GetInstance() != 0) {
                D2AMpMenuSetRule::GetInstance()->End();
            }
        }
        if (ManagerMP::Instance()->GetNetThread() != 0) {
            ManagerMP::Instance()->GetNetThread()->CancelCommand();
            while (!ManagerMP::Instance()->GetNetThread()->GetIdle()) {
                OSSleepTicks(OS_MSEC_TO_TICKS((s64)100));
            }
        }
        mState = -1;
        int kind = 1;
        if (ManagerMP::Instance()->GetLastErrorType() == 3) {
            kind = 3;
        }
        ManagerMP::Instance()->ClearErrors();
        ManagerMP::Instance()->ClearError();
        LeaveSession(kind);
        if (lost || (mErrorNextState == 22 && mErrorTextNo != ID_ERROR_MESSAGE_10001 &&
                     mErrorTextNo != ID_ERROR_MESSAGE_10002)) {
            ManagerMP::Instance()->Logout();
        }
        break;
    }
    case -1: {
        bool closed = false;
        if (!D2ACommonDialog::GetInstance()->IsClosed()) {
            if (D2ACommonDialog::GetInstance()->IsAnswered()) {
                closed = true;
            }
        } else {
            closed = true;
        }
        if (closed == true) {
            LeaveSession(2);
            DeleteGameTask(true);
            if (mErrorNextState == 22) {
                mState = -2;
            } else {
                mState = -3;
            }
            SetPlayStep(0);
        }
        break;
    }
    case -3:
        mState = STATE_MENU;
        D2AMpMenu::GetInstance()->SetState(mErrorNextState);
        mErrorNextState = -1;
        PrepareMenu();
        break;
    case -2:
        if (ManagerMP::Instance()->GetNetThread()->GetIdle() == 1) {
            mState = STATE_OFFLINE;
            mErrorNextState = -1;
            if (mErrorTextNo == ID_ERROR_MESSAGE_01) {
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_NAME);
            } else {
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_TITLE);
                PrepareMenu();
            }
            D2AMpMenu::GetInstance()->RequestSkip();
        }
        break;
    case STATE_INIT:
        mSaveLoad = SaveLoad::SetTask(this);
        mSaveLoad->TakeSaveData();
        LoadUserList(ManagerMP::Instance()->GetUserData()->GetSaveData(), atn::net::UserData::SAVE_SIZE);
        SetState(1);
        break;
    case 1:
        if (!IsProcessingUserList()) {
            if (ManagerMP::Instance()->GetUserData()->IsBroken()) {
                if (ErrorManager::GetInstance() != 0) {
                    ErrorManager::GetInstance()->ShowSaveError(12);
                }
                SetState(2);
            } else {
                SetState(STATE_INIT3);
            }
        }
        break;
    case 2:
        if (ErrorManager::GetInstance() != 0) {
            ErrorManager::GetInstance()->UpdateCursor();
        }
        if (atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            if (!ErrorManager::GetInstance()->GetChoice()) {
                if (ErrorManager::GetInstance() != 0) {
                    ErrorManager::GetInstance()->CloseMessage();
                }
                mRetryWithoutFriends = 1;
                atn::SE::Play("SE_UICOM_001", 1.0f, 0, -1);
                SetState(STATE_INIT3);
            } else {
                if (ErrorManager::GetInstance() != 0) {
                    ErrorManager::GetInstance()->CloseMessage();
                }
                atn::SE::Play("SE_UICOM_002", 1.0f, 0, -1);
                DeleteTask();
            }
        } else if (atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            if (ErrorManager::GetInstance() != 0) {
                ErrorManager::GetInstance()->CloseMessage();
            }
            atn::SE::Play("SE_UICOM_002", 1.0f, 0, -1);
            DeleteTask();
        }
        break;
    case STATE_INIT3:
        Text::SetTask(this);
        mBackgroundMap = MapTask::SetTask(this, "titlle_white.map");
        mBackgroundMap->SetTaskPause(1);
        mWaveTableFile.LoadRequest(sWaveTablePath);
        mItemTableFile.LoadRequest(sItemTablePath);
        mVoiceTableFile.LoadRequest(sVoiceTablePath);
        mSettingFile.LoadRequest(sSettingPath);
        mCallbacks.mWithoutFriends = 0;
        // Both buttons of the controller or Z of the keyboard: without the friends.
        if ((IsCubePadOn(atn::CubePad::KEY_L) && IsCubePadOn(atn::CubePad::KEY_R)) || IsKeyboardOn('Z')) {
            mCallbacks.mWithoutFriends = 1;
        }
        if (mRetryWithoutFriends != 0) {
            mCallbacks.mWithoutFriends = 1;
            mRetryWithoutFriends = 0;
        }
        mCallbacks.mUnk04 = 0;
        mCallbacks.mReceive = OnReceive;
        mCallbacks.mSetting = CheckUserSetting;
        mCallbacks.mEvaluate = EvaluateMatch;
        mCallbacks.mAccept = AcceptMember;
        mCallbacks.mLoadFriends = LoadUserList;
        mCallbacks.mSaveFriends = SaveUserList;
        mCallbacks.mIsSaveBusy = IsProcessingUserList;
        mCallbacks.mGetSaveError = GetSaveError;
        ManagerMP::Instance()->GetNetThread()->StartCommand(atn::net::SessionThread::COMMAND_START_SDK, &mCallbacks);
        mState = 4;
        break;
    case 4:
        atn::Loader::Order()->SetNowLoading(0);
        if (ManagerMP::Instance()->GetNetThread()->GetIdle() == 1) {
            mState = STATE_WAIT_INIT;
            SetOwnDamage(0);
            SetPlayStep(0);
            atn::net::UserData* list = ManagerMP::Instance()->GetUserData();
            const atn::net::UserSetting* setting = list->GetSetting();
            list->SetExp(setting->mExp);
            fn_804D605C();
        }
        break;
    case STATE_WAIT_INIT: {
        bool ready = true;
        if (mWaveTableFile.IsLoading() || mItemTableFile.IsLoading() || mVoiceTableFile.IsLoading() ||
            mSettingFile.IsLoading()) {
            ready = false;
        }
        if (!IsChildTaskAllQueried()) {
            ready = false;
        }
        if (ready) {
            mItemTable.Parse(mItemTableFile.GetBuffer(), mItemTableFile.GetSize());
            mMessages.Parse(mVoiceTableFile.GetBuffer(), mVoiceTableFile.GetSize());
            mSettingTable.Parse(mSettingFile.GetBuffer(), mSettingFile.GetSize());
            mWaveTableFile.Release();
            mItemTableFile.Release();
            mVoiceTableFile.Release();
            mSettingFile.Release();
            mState = STATE_OFFLINE;
            if (wcslen(ManagerMP::Instance()->GetUserData()->GetName())) {
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_TITLE);
            } else {
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_NAME);
            }
            D2AMpMenu::GetInstance()->StartFadeIn(15);
            mBackgroundMap->SetTaskPause(0);
            atn::EffectManager::GetInstance()->PlayEfp(mMenuEfp, 0, 1);
            if (mSaveLoad->GetSaveData() != 0) {
                if (mSaveLoad->GetSaveData()->GetStatusInfo()->GetStatus(0) != 0) {
                    mPlayerLevel = mSaveLoad->GetSaveData()->GetStatusInfo()->GetStatus(0)->mNakedParam.mLv;
                }
                mSaveLoad->GetSaveData()->LoadCommon();
            }
            if (mCallbacks.mWithoutFriends != 0) {
                ManagerMP::Instance()->GetUserData()->UpdateCheckSum();
                SaveUserList(ManagerMP::Instance()->GetUserData()->GetSaveData(), atn::net::UserData::SAVE_SIZE);
            }
            if (GameBgm::GetInstance() != 0) {
                GameBgm::GetInstance()->ChangeBgm(1352, 0.7f, 0, 1, 0);
            }
        }
        atn::Loader::Order()->SetNowLoading(0);
        break;
    }
    case STATE_OFFLINE:
        if (D2AMpMenu::GetInstance()->GetState() == D2AMpMenu::STATE_CONNECT) {
            SetState(STATE_REGISTER);
        } else if (D2AMpMenu::GetInstance()->IsEnd()) {
            SetConfigClearColor(atn::RenderConfig::Order(), atn::Color(0.0f, 0.0f, 0.0f, 1.0f));
            DeleteTask();
        }
        break;
    case STATE_REGISTER:
        ManagerMP::Instance()->Login();
        mState = STATE_WAIT_REG;
        mConnectionLost = 0;
        break;
    case STATE_WAIT_REG:
        if (ManagerMP::Instance()->IsConnected() && !mWaveTableFile.IsLoading() && !mItemTableFile.IsLoading()) {
            mState = STATE_MENU;
            mLobbyLocked = 0;
            ManagerMP::Instance()->SetJoinLocked(0);
            D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_MATCH);
        }
        break;
    case STATE_MENU:
        mLobbyLocked = 0;
        ManagerMP::Instance()->SetJoinLocked(1);
        ManagerMP::Instance()->RequestSuspendMatch(0);
        break;
    case STATE_WAIT_JOIN: {
        mLobbyLocked = 0;
        ManagerMP::Instance()->SetJoinLocked(1);
        ManagerMP::Instance()->RequestSuspendMatch(0);
        for (int i = 0; i < sizeof(mStepDone) / sizeof(mStepDone[0]); i++) {
            mStepDone[i] = 0;
        }
        for (int i = 0; i < sizeof(mLoadSequences) / sizeof(mLoadSequences[0]); i++) {
            mLoadSequences[i] = -1;
        }
        for (int i = 0; i < sizeof(mSyncFlags) / sizeof(mSyncFlags[0]); i++) {
            mSyncFlags[i] = -1;
        }
        for (int i = 0; i < sizeof(mReadyFlags) / sizeof(mReadyFlags[0]); i++) {
            mReadyFlags[i] = -1;
        }
        bool joined = false;
        if (ManagerMP::Instance()->HasJoined()) {
            joined = true;
        } else if (ManagerMP::Instance()->IsGameServer() == 1 && ManagerMP::Instance()->GetMyId() == 0) {
            joined = true;
            ManagerMP::Instance()->GetNetThread()->CancelCommand();
        }
        bool waitEnded = false;
        bool canceled = false;
        if (joined == true) {
            mPlayers.resize(ManagerMP::Instance()->GetPlayerMax());
            InitSlots();
            ClearComPlayerMax();
            SetUseHealer(0);
            waitEnded = true;
            unsigned char id = ManagerMP::Instance()->GetMyId();
            if (id >= mPlayers.size()) {
                SetError(ID_ERROR_MESSAGE_20, 9);
            } else {
                mPlayers[id].mId = id;
                mPlayers[id].mValid = 1;
                mPlayers[id].mIsOwn = 1;
                mPlayers[id].mAnsweredMask = 0;
                mState = STATE_LOBBY;
                MP::Manager2::Instance()->mLobbyHostId = PLAYER_ID_NONE;
                mPlayedMode = 0;
                if (ManagerMP::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                    SendRoomStatus();
                    if (ManagerMP::Instance()->IsGameServer() == 1) {
                        ManagerMP::Instance()->SendPlayerInfo();
                    }
                    D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_LOBBY);
                } else if (D2AMpMenu::GetInstance()->GetState() == D2AMpMenu::STATE_MATCHING) {
                    D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_LOBBY);
                }
                mFrame = 0;
            }
        } else if (--mJoinWait <= 0) {
            if ((ManagerMP::Instance()->GetNetThread()->GetCommand() ==
                atn::net::SessionThread::COMMAND_PROCESS_MATCH ||
                 ManagerMP::Instance()->GetNetThread()->GetIdle() == 1) &&
                atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_B) &&
                !ManagerMP::Instance()->GetIsProcessing()) {
                if (ManagerMP::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                    MP::Manager2::Instance()->SendStatus(FRIEND_STATUS_NONE);
                }
                ManagerMP::Instance()->GetNetThread()->CancelCommand();
                if (MP::Manager2::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                    canceled = true;
                } else {
                    D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_GAME);
                }
                D2AMpMenu::GetInstance()->RequestSkip();
                atn::SE::Play("SE_UICOM_002", 1.0f, 0, -1);
                LeaveSession(0);
                mState = STATE_MENU;
                waitEnded = true;
            }
        }
        if (waitEnded && ManagerMP::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
            if (canceled) {
                D2AMpMenuFriendRoom::GetInstance()->SetState(D2AMpMenuFriendRoom::STATE_START);
            } else {
                D2AMpMenuFriendRoom::GetInstance()->SetState(D2AMpMenuFriendRoom::STATE_CONNECT_END);
            }
        }
        break;
    }
    case STATE_LOBBY: {
        PlayerInfo* player = GetMyPlayerInfo();
        if (player != 0) {
            if (mPrevMode != mGameMode) {
                SendRoomStatus();
            }
            if (ManagerMP::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                unsigned char hostId = ManagerMP::Instance()->GetHostId();
                if (MP::Manager2::Instance()->mLobbyHostId != PLAYER_ID_NONE &&
                    !ManagerMP::Instance()->IsGameServer()) {
                    if (hostId != mLobbyHostId || ManagerMP::Instance()->IsHost(player->mId) == 1) {
                        SetError(ID_ERROR_MESSAGE_10000, 9);
                        break;
                    }
                }
                mLobbyHostId = hostId;
            } else if (tns::dwc::isActive()) {
                // Here the room ends with its host, also that of a search: nobody else takes it over.
                unsigned char hostId = ManagerMP::Instance()->GetHostId();
                if (mLobbyHostId != PLAYER_ID_NONE && hostId != mLobbyHostId) {
                    SetError(ID_ERROR_MESSAGE_10000, 9);
                    break;
                }
                mLobbyHostId = hostId;
            }
            if (mFrame % mLobbyUpdateTimer == 1 ||
                ManagerMP::Instance()->GetConnectionState() == atn::net::Manager::STATE_PLAYING) {
                if (player != 0) {
                    if (ManagerMP::Instance()->IsHost(player->mId) == 1) {
                        SendLobbyData(player, 2);
                    } else {
                        SendPlayerState(0, player);
                    }
                }
                for (unsigned int i = 0; i < mPlayers.size(); i++) {
                    PlayerInfo* host = &mPlayers[i];
                    if (host->mValid && ManagerMP::Instance()->IsHost(host->mId)) {
                        mRule.mHostId = host->mId;
                        break;
                    }
                }
            }
            if (ManagerMP::Instance()->GetConnectionState() == atn::net::Manager::STATE_PLAYING) {
                if (D2AMpMenuLobby::GetInstance() != 0) {
                    if (D2AMpMenuLobby::GetInstance()->IsClosing()) {
                        mState = 14;
                        mCountdown = 120;
                        SendStatus(FRIEND_STATUS_PLAYING);
                        break;
                    }
                    D2AMpMenuLobby::GetInstance()->SetMapDecided(1);
                }
            } else if (ManagerMP::Instance()->IsHost(player->mId) == 1) {
                int num = ManagerMP::Instance()->GetMemberNum();
                if (num != mLastMemberNum) {
                    if (num <= 1) {
                        if (!ManagerMP::Instance()->GetIsLanSecond() && D2AMpMenuLobby::GetInstance() != 0 &&
                            D2AMpMenuLobby::GetInstance()->GetState() >= D2AMpMenuLobby::STATE_CHOOSE_MAP) {
                            SetError(ID_ERROR_MESSAGE_20, 9);
                        }
                        mLobbyTimer = -1;
                    } else if (mLastMemberNum < num) {
                        mLobbyTimer = 3629;
                        mLobbyTimerWait = 0;
                        SetStartLocked(0);
                    }
                    if (ManagerMP::Instance()->IsGameServer() == 1) {
                        SendStatus(FRIEND_STATUS_RECRUITING);
                    }
                }
                mLastMemberNum = num;
            }
            if (D2AMpMenuLobby::GetInstance() != 0) {
                int time = mLobbyTimer;
                if (time != -1) {
                    D2AMpMenuLobby::GetInstance()->SetRaidTime(time / 30);
                }
            }
            if (!ManagerMP::Instance()->fn_804D6360() &&
                ((D2AMpMenuLobby::GetInstance() != 0 && D2AMpMenuLobby::GetInstance()->IsStartDecided()) ||
                 (mLobbyTimer >= 0 && mLobbyTimer < 900))) {
                mLobbyLocked = 1;
            } else {
                mLobbyLocked = 0;
            }
            if (ManagerMP::Instance()->IsHost(player->mId) == 1 &&
                ManagerMP::Instance()->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                int screen = D2AMpMenuLobby::GetInstance() != 0 ? D2AMpMenuLobby::GetInstance()->GetState() : 0;
                if (screen != 8 && screen != 9 && ManagerMP::Instance()->IsGameServer() == 1) {
                    UpdateServerStatus(mLobbyLocked == 1 ? FRIEND_STATUS_CLOSED : FRIEND_STATUS_RECRUITING);
                }
            }
            static unsigned char sCountdown = 0;  // 0x8087F614: the countdown runs
            int locked = mLobbyLocked;
            if (locked) {
                ManagerMP::Instance()->SetJoinLocked(locked);
                ManagerMP::Instance()->RequestSuspendMatch(mLobbyLocked);
            } else {
                ManagerMP::Instance()->SetJoinLocked(1);
                ManagerMP::Instance()->RequestSuspendMatch(0);
            }
            if (mLobbyTimer > 0) {
                sCountdown = 1;
                if (MP::Manager2::Instance()->IsHost() == 1 && !ManagerMP::Instance()->fn_804D6360()) {
                    if (mLobbyTimerWait > 0) {
                        mLobbyTimerWait--;
                    } else {
                        SetStartLocked(0);
                        mLobbyTimer--;
                    }
                }
                if (mLobbyTimer < 900) {
                    int state = D2AMpMenuSetRule::GetInstance()->GetState();
                    if (state != 4 && state != 5) {
                        D2AMpMenuSetRule::GetInstance()->SetState(D2AMpMenuSetRule::STATE_CLOSE);
                    }
                }
            } else if (mLobbyTimer == 0) {
                if (MP::Manager2::Instance()->IsHost() && sCountdown == 1) {
                    if (D2AMpMenuLobby::GetInstance()->GetState() < D2AMpMenuLobby::STATE_READY) {
                        D2AMpMenuLobby::GetInstance()->SetState(D2AMpMenuLobby::STATE_READY);
                    }
                    sCountdown = 0;
                }
                if (--mLobbyTimeout <= 0) {
                    SetError(ID_ERROR_MESSAGE_20, 9);
                }
            }
        }
        mReturnToLobby = 0;
        mPrevMode = mGameMode;
        RemoveLeftPlayers();
        UpdateInputUsed();
        break;
    }
    case 14:
        if (D2AMpMenuLobby::GetInstance() != 0) {
            D2AMpMenuLobby::GetInstance()->GetFade()->SetHold(D2AMpMenuLobby::GetInstance()->GetFade()->GetHold() + 1);
        }
        UpdateCountdown(1);
        RemoveLeftPlayers();
        SendFinalLobbyData();
        mState = 15;
        if (GameBgm::GetInstance() != 0) {
            GameBgm::GetInstance()->ChangeBgm(7003, 1.0f, 10, 1, 0);
        }
        break;
    case 15:
        if (D2AMpMenuLobby::GetInstance() != 0) {
            D2AMpMenuLobby::GetInstance()->GetFade()->SetHold(D2AMpMenuLobby::GetInstance()->GetFade()->GetHold() + 1);
        }
        UpdateCountdown(1);
        RemoveLeftPlayers();
        if (mStepDone[0] == 1) {
            SendOwnEquip();
            mState = 16;
        } else {
            WaitFinalLobbyData();
        }
        break;
    case 16:
        if (D2AMpMenuLobby::GetInstance() != 0) {
            D2AMpMenuLobby::GetInstance()->GetFade()->SetHold(D2AMpMenuLobby::GetInstance()->GetFade()->GetHold() + 1);
        }
        UpdateCountdown(1);
        RemoveLeftPlayers();
        if (mStepDone[1] == 1) {
            SendSync();
            mState = 17;
        } else {
            WaitEquipAnswers();
        }
        break;
    case 17:
        if (D2AMpMenuLobby::GetInstance() != 0) {
            D2AMpMenuLobby::GetInstance()->GetFade()->SetHold(D2AMpMenuLobby::GetInstance()->GetFade()->GetHold() + 1);
        }
        UpdateCountdown(1);
        RemoveLeftPlayers();
        if (mStepDone[2] == 1) {
            unsigned char id = ManagerMP::Instance()->GetMyId();
            if (ManagerMP::Instance()->IsHost(id)) {
                SetTimeoutTime(300);
                DecidePlayRule();
            }
            mState = 13;
        } else {
            WaitSync();
        }
        break;
    case 13:
        if (D2AMpMenuLobby::GetInstance() != 0) {
            D2AMpMenuLobby::GetInstance()->GetFade()->SetHold(D2AMpMenuLobby::GetInstance()->GetFade()->GetHold() + 1);
        }
        if (UpdateCountdown(0) == 1) {
            atn::Loader::Order()->SetNowLoading(0);
        }
        RemoveLeftPlayers();
        if (mRule.mIsDecided != 0) {
            mState = STATE_LOAD;
            if (atn::EffectManager::GetInstance() != 0) {
                atn::EffectManager::GetInstance()->GroupClear(this, 0, 0);
                atn::EffectManager::GetInstance()->DeleteTask();
            }
        } else if (IsTimeoutOver() == 1) {
            SetError(ID_ERROR_MESSAGE_20, 9);
        }
        break;
    case STATE_LOAD: {
        RemoveLeftPlayers();
        PlayerInfo* player = GetMyPlayerInfo();
        if (UpdateCountdown(0) == 1 && atn::EffectManager::GetInstance() == 0) {
            if (!CreateGameTask()) {
                SetError(ID_ERROR_MESSAGE_21, 22);
                break;
            }
            if (mState.GetState() != STATE_ERROR) {
                mState = STATE_WAIT_LOAD;
                D2AMpMenu::GetInstance()->SetState(21);
                SetTimeoutTime(1800);
            }
        }
        if (player->mSetting.mChara == -1) {
            SetError(ID_ERROR_MESSAGE_20, 9);
        }
        break;
    }
    case STATE_WAIT_LOAD:
        atn::Loader::Order()->SetNowLoading(0);
        RemoveLeftPlayers();
        if (!IsGameTaskLoading()) {
            PlayerInfo* own = GetMyPlayerInfo();
            if (own != 0) {
                own->mChara = PlayerManager::Order()->GetLeader();
                own->mChara->SetControlLock(1);
                own->mLoaded = 1;
            }
            mLastStartPoint = -1;
            for (unsigned int i = 0; i < mPlayers.size(); i++) {
                PlayerInfo* player = &mPlayers[i];
                if (player->mValid == 1) {
                    SetStartPosition(player->mChara, 1, 0);
                    if (player->mEquip.mEquip0.mHasColors) {
                        if (GetMode() != GAME_MODE_RAID && player->mChara->GetParam() != 0) {
                            for (int j = 0; j < 4; j++) {
                                if (player->mChara->GetParam()->mArmsNumbers[j] > 0) {
                                    ArmsParam* arms = GetArmsParam(player->mChara->GetParam()->mArmsCategories[j],
                                                                   player->mChara->GetParam()->mArmsNumbers[j]);
                                    player->mChara->GetArmsList()[j]->SetParam(arms);
                                }
                            }
                            for (int j = 0; j < 5; j++) {
                                if (player->mChara->GetParam()->mProtectorNumbers[j] >= 0 &&
                                    player->mChara->GetProtector(j) != 0) {
                                    player->mChara->GetProtector(j)->SetParam(
                                        db::GetEquipParam(j, player->mChara->GetParam()->mProtectorNumbers[j]));
                                }
                            }
                        }
                        player->mChara->GetStatus()->SetArmorEffect(player->mEquip.mEquip0.mArmorEffect);
                    }
                }
            }
            if (mGameTask != 0) {
                mGameTask->GetCamera().StartRollBack(1, 1, -1.0f);
            }
            if (GameBgm::GetInstance() != 0) {
                if (mGameMode != GAME_MODE_RAID) {
                    GameBgm::GetInstance()->ChangeBgm(102, 0.7f, 0, 1, 0);
                } else if (mRule.mPlayStage == 1) {
                    GameBgm::GetInstance()->ChangeBgm(201, 0.7f, 0, 1, 0);
                } else {
                    GameBgm::GetInstance()->ChangeBgm(2221, 0.7f, 0, 1, 0);
                }
            }
            if (Popup::GetInstance() != 0) {
                Popup::GetInstance()->SetTaskPause(0);
            }
            mState = STATE_WAIT_SYNC;
            atn::net::PacketHeader packet(MESSAGE_PLAYER_LOAD_END);
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_LOAD_END, 0, 1);
        } else if (IsTimeoutOver() == 1) {
            SetError(ID_ERROR_MESSAGE_20, 9);
        } else if (mGameTask != 0 && mGameTask->IsQueriedTask()) {
            mGameTask->DelayFade();
        }
        break;
    case STATE_WAIT_SYNC:
        atn::Loader::Order()->SetNowLoading(0);
        D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_LOAD);
        RemoveLeftPlayers();
        UpdateSync();
        if (IsTimeoutOver() == 1) {
            SetError(ID_ERROR_MESSAGE_20, 9);
        } else if (IsAllPlayersLoaded()) {
            PlayerInfo* player = GetMyPlayerInfo();
            if (!ManagerMP::Instance()->IsHost(player->mId)) {
                ManagerMP::Instance()->GetPacketPack()->AddMessage(ManagerMP::Instance()->GetHostId(),
                                                                   MESSAGE_REQUEST_GAME_START, 0, 1);
                ManagerMP::Instance()->GetPacketPack()->Flush(ManagerMP::Instance()->GetHostId(), 1);
            }
            SetTimeoutTime(900);
            mState = 27;
        }
        break;
    case 27: {
        atn::Loader::Order()->SetNowLoading(0);
        RemoveLeftPlayers();
        if (IsTimeoutOver() == 1) {
            SetError(ID_ERROR_MESSAGE_20, 9);
            break;
        }
        PlayerInfo* player = GetMyPlayerInfo();
        if (ManagerMP::Instance()->IsHost(player->mId) == 1) {
            int ready = 0;
            int num = 0;
            for (unsigned int i = 0; i < mPlayers.size(); i++) {
                if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId && !IsComPlayerIndex(i)) {
                    num++;
                    if (mReadyFlags[mPlayers[i].mId] == 1) {
                        ready++;
                    }
                }
            }
            if (num == ready) {
                mState = 29;
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_PLAY);
                D2AMpMenuCockpit::GetInstance()->SetTaskPause(0);
                D2AMpMenuCockpit::GetInstance()->SetState(D2AMpMenuCockpit::STATE_START);
                D2AMpMenuCockpit::GetInstance()->SetTime(mRule.mTimeLimit);
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RESPONCE_GAME_START, 0, 1);
                ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
            }
        }
        break;
    }
    case 29:
        RemoveLeftPlayers();
        if (mStartWait >= 50) {
            mState = 28;
            mStartWait = 0;
            PlayStartSe();
        } else {
            mStartWait++;
        }
        break;
    case 28: {
        RemoveLeftPlayers();
        for (int i = 0; i < sizeof(mLoadSequences) / sizeof(mLoadSequences[0]); i++) {
            mLoadSequences[i] = 0;
        }
        for (int i = 0; i < sizeof(mSyncFlags) / sizeof(mSyncFlags[0]); i++) {
            mSyncFlags[i] = 0;
        }
        mStartTime = GetCurrentTime();
        mIsTimeUp = 0;
        mState = STATE_PLAY;
        mPlayedMode = mGameMode;
        ManagerMP::Instance()->GetUserData()->UpdatePenalty(1);
        ManagerMP::Instance()->GetUserData()->UpdateCheckSum();
        SaveUserList(ManagerMP::Instance()->GetUserData()->GetSaveData(), atn::net::UserData::SAVE_SIZE);
        SetGameLocalFlag(251, 2);
        AssignEnemies();
        PlayerInfo* own = GetMyPlayerInfo();
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            if (player->mValid == 1 && player->mChara != 0) {
                int life = GetStartLife();
                player->mChara->GetStatus()->mLife = life;
                if (mMustSetLevels != 0) {
                    int level = player->mChara->GetStatus()->mBaseParam.mLv;
                    if (mGameMode == GAME_MODE_PLAYER || mGameMode == GAME_MODE_TEAM || mGameMode == GAME_MODE_RAID) {
                        if (mGameMode == GAME_MODE_RAID) {
                            level = 80 - level;
                        } else {
                            level = 60 - level;
                        }
                        player->mChara->GetStatus()->mGrowth.mLv = level;
                    }
                    const atn::net::Manager::Player* console =
                        ManagerMP::Instance()->GetPlayer(player->mId);
                    if (console != 0 && !IsComPlayerIndex(i)) {
                        player->mIdTable = *player->mChara->GetCharaIdTable();
                        player->mIdTable.mName = console->mName;
                        player->mIdTable.mShortName = console->mName;
                        player->mChara->SetIdTable(&player->mIdTable);
                    }
                    const CharaParam* own = player->mChara->GetParam();
                    if (own != 0 && own->mGrowthCurveId >= 0) {
                        char name[256];
                        sprintf(name, "%s\0", player->mChara->GetCharaIdTable()->mParamName);
                        int length = strlen(name);
                        if (mGameMode == GAME_MODE_TEAM) {
                            name[length - 3] += 1;
                        } else if (mGameMode == GAME_MODE_PLAYER) {
                            name[length - 3] += 2;
                        }
                        CharaParam* param = db::GetCharaParam(name);
                        if (param != 0) {
                            player->mChara->SetParam(param);
                        }
                    }
                    for (int j = 0; j < 4; j++) {
                        player->mChara->GetStatus()->SetSkillPack(j, player->mChara->GetParam()->mSkillPacks[j]);
                    }
                    player->mChara->GetStatus()->CalcNakedParam();
                    player->mChara->GetStatus()->CalcBaseParam();
                    player->mChara->GetStatus()->ResetHpMp();
                }
                player->mChara->GetAIData()->mBattleMode = 1;
                player->mChara->GetAIData()->mAreaID = 0;
                ((BattleCharaTask*)player->mChara)->SetShowHateLine(0);
                player->mChara->SetTeam(player->mTeam);
                if (player->mSetting.mChara == 12 || player->mSetting.mChara == 21) {
                    GameScene* scene = mGameTask->GetCurrentScene();
                    if (scene != 0) {
                        const atn::SimpleArray<gs::AiArea>& entries = scene->GetAiAreaList();
                        for (unsigned int j = 0; j < entries.size(); j++) {
                            const gs::AiArea& entry = entries[j];
                            if (entry.mIsBaseArea != 0 && ((player->mTeam == TEAM_RED && entry.mAreaID > 50) ||
                                                      (player->mTeam == TEAM_BLUE && entry.mAreaID < 50))) {
                                player->mChara->GetAIData()->mBaseAreaID = entry.mAreaID;
                                break;
                            }
                        }
                    }
                }
            }
        }
        if (GetMode() == GAME_MODE_RAID && mGameTask != 0 && mGameTask->GetCurrentMap() != 0 &&
            mGameTask->GetCurrentMap()->GetMapSubId() == 6) {
            SetComPlayerAiTargets(1);
        }
        if (GetMode() == GAME_MODE_RAID && mGameTask != 0 && mGameTask->GetCurrentMap() != 0 &&
            mGameTask->GetCurrentMap()->GetMapSubId() == 7) {
            atn::net::PacketPack::SetDataUType(4);
        } else {
            atn::net::PacketPack::SetDataUType(3);
        }
        if (own != 0 && own->mChara != 0) {
            own->mChara->SetControlLock(0);
        }
        for (int i = 0; i < (int)mEntries.size(); i++) {
            ListEntry* entry = &mEntries[i];
            if (entry->mChara != 0) {
                if (entry->mChara->GetParam()->mGrowthCurveId >= 0) {
                    int level = 56;
                    entry->mChara->GetStatus()->mGrowth.mLv = level;
                }
                entry->mChara->GetStatus()->CalcNakedParam();
                entry->mChara->GetStatus()->CalcBaseParam();
                entry->mChara->GetStatus()->ResetHpMp();
                entry->mChara->GetAIData()->mBattleMode = 1;
                entry->mChara->GetAIData()->mAreaID = 0;
                entry->mChara->ChangeArms(0, 0, 0);
                if (!entry->mChara->IsFreezeTask()) {
                    entry->mChara->SetVisible(1);
                }
            }
        }
        mMustSetLevels = 0;
        mRule.mIsDecided = 0;
        mClockSynced = 0;
        RemoveLeftPlayers();
        if (ManagerMP::Instance()->IsHost(own->mId) != 1) {
            atn::net::Packet<SequenceData> packet(MESSAGE_REQUEST_TIME);
            SequenceData* data = packet.GetData();
            data->mSequence = own->GetNextSequence();
            ManagerMP::Instance()->GetPacketPack()->AddMessage(ManagerMP::Instance()->GetHostId(), MESSAGE_REQUEST_TIME,
                                                               data, 1);
            MP::Manager2::Instance()->AddPending(own->mId, 150, data->mSequence);
            mClockRequestTime = GetCurrentTime();
            mClockSequence = data->mSequence;
        }
        break;
    }
    case STATE_PLAY: {
        RemoveLeftPlayers();
        PlayerInfo* player = GetMyPlayerInfo();
        // The clock of the host: half of the time until the answer came is subtracted.
        if (mClockSynced == 0 && player != 0 && ManagerMP::Instance()->IsHost(player->mId) != 1) {
            int state = MP::Manager2::Instance()->GetPendingState(mClockSequence);
            if (state == PendingMessage::UNKNOWN || state == PendingMessage::FAILED) {
                MP::Manager2::Instance()->ReleasePending(mClockSequence);
            } else if (state == PendingMessage::ANSWERED) {
                s64 now = GetCurrentTime();
                s64 delay = (now - mClockRequestTime) / 2;
                const int* answer = GetPendingData(mClockSequence);
                s64 time = (s64)((u64)(u32)answer[0] << 32 | (u32)answer[1]);
                mStartTime = now - (time + delay);
                MP::Manager2::Instance()->ReleasePending(mClockSequence);
                mClockSynced = 1;
            }
        }
        switch (GetPlayStep()) {
        case 0:
            if (mGameTask != 0) {
                mGameTask->SetLocalFlag(255, GetPlayTime() * 30);
            }
            if (GetMode() != GAME_MODE_RAID && IsLastMinute() && GameBgm::GetInstance() != 0 && mIsLastMinuteBgm == 0) {
                GameBgm::GetInstance()->ChangeBgm(2232, 1.0f, 15, 1, 0);
                ShowNotice(NOTICE_PVP_POINTUP);
                mIsLastMinuteBgm = 1;
            }
            if (PlayerManager::Order() != 0 && IsCheating(PlayerManager::Order()->GetLeader())) {
                mCheatDetected = 1;
            }
            break;
        case 1:
            if (PopupTask::GetInstance() != 0 && !PopupTask::GetInstance()->IsFreezeTask()) {
                PopupTask::GetInstance()->FreezeTask();
            }
            if (!player->mPlayEnd) {
                EndOwnPlay(0);
                SetGameLocalFlag(251, 3);
                mCountdown = 900;
                SetTimeoutTime(300);
            } else if (IsTimeoutOver() == 1) {
                SetPlayStep(3);
            } else {
                int ready = 0;
                int num = 0;
                for (unsigned int i = 0; i < mPlayers.size(); i++) {
                    if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId && !IsComPlayerIndex(i)) {
                        num++;
                        if (mLoadSequences[i] == 1) {
                            ready++;
                        }
                    }
                }
                if (num == ready) {
                    if (ManagerMP::Instance()->IsHost(player->mId) != 1) {
                        ManagerMP::Instance()->GetPacketPack()->AddMessage(ManagerMP::Instance()->GetHostId(),
                                                                           MESSAGE_SYNC_COMPLETE, 0, 1);
                        ManagerMP::Instance()->GetPacketPack()->Flush(ManagerMP::Instance()->GetHostId(), 1);
                    }
                    SetPlayStep(2);
                    SetTimeoutTime(300);
                }
            }
            break;
        case 2:
            if (IsTimeoutOver() == 1) {
                SetPlayStep(3);
            } else if (ManagerMP::Instance()->IsHost(player->mId) == 1) {
                int ready = 0;
                int num = 0;
                for (unsigned int i = 0; i < mPlayers.size(); i++) {
                    if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId && !IsComPlayerIndex(i)) {
                        num++;
                        if (mSyncFlags[i] == 1) {
                            ready++;
                        }
                    }
                }
                if (num == ready) {
                    atn::net::Packet<ScoreData> packet(MESSAGE_START_RESULT);
                    ScoreData* data = packet.GetData();
                    for (int i = 0; i < 8; i++) {
                        PlayerInfo* other = GetPlayer(i);
                        if (other != 0 && other->mValid == 1) {
                            data->mScores[i] = other->mScore.GetScore();
                        } else {
                            data->mScores[i] = 0;
                        }
                    }
                    data->mResult = mResult.mResult;
                    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_START_RESULT, data, 1);
                    ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
                    SetPlayStep(3);
                }
            }
            break;
        case 3:
            ManagerMP::Instance()->GetUserData()->UpdatePenalty(0);
            mMustMakeResult = 0;
            mResultPrepared = 0;
            if (mGameMode == GAME_MODE_PLAYER || mGameMode == GAME_MODE_TEAM) {
                mMustMakeResult = 1;
                SetPlayStep(4);
                D2AMpMenuResult::GetInstance()->SetHideHelp(1);
                mCountdown = 900;
            } else if (mGameMode == GAME_MODE_RAID) {
                mMustMakeResult = 1;
                SetPlayStep(4);
                D2AMpMenuResult::GetInstance()->SetHideHelp(1);
                mCountdown = 450;
                D2AMpMenuCockpit::GetInstance()->SetState(D2AMpMenuCockpit::STATE_CLOSE);
            }
            StopVoices();
            if (D2AMpMenuMessageList::GetInstance() != 0 && !D2AMpMenuMessageList::GetInstance()->IsEnd()) {
                D2AMpMenuMessageList::GetInstance()->SetState(D2AMpMenuMessageList::STATE_CLOSE);
            }
            SetTimeoutTime(150);
            break;
        case 4:
            if (IsTimeoutOver() == 1) {
                if (mResultPrepared == 0) {
                    mResultPrepared = 1;
                    if (mMustMakeResult == 1) {
                        MakeResult();
                    } else {
                        ManagerMP::Instance()->GetUserData()->UpdateCheckSum();
                        SaveUserList(ManagerMP::Instance()->GetUserData()->GetSaveData(),
                                     atn::net::UserData::SAVE_SIZE);
                    }
                    if (GameBgm::GetInstance() != 0) {
                        if (mResult.mOutcome == MatchResult::OUTCOME_WIN ||
                            mResult.mOutcome == MatchResult::OUTCOME_CLEAR) {
                            GameBgm::GetInstance()->ChangeBgm(2251, 0.8f, 15, 1, 0);
                        } else if (mResult.mOutcome == MatchResult::OUTCOME_LOSE ||
                                   mResult.mOutcome == MatchResult::OUTCOME_FAILED) {
                            GameBgm::GetInstance()->ChangeBgm(1013, 0.8f, 15, 1, 0);
                        } else {
                            GameBgm::GetInstance()->ChangeBgm(502, 0.8f, 15, 1, 8700);
                        }
                    }
                    D2AMpMenuResult::GetInstance()->Start();
                    D2AMpMenuResult::GetInstance()->ClearRaidText(mCountdown / 30 + 1);
                }
                SetPlayStep(5);
            }
            break;
        case 5:
            MP::Manager2::Instance()->mIsGameStarting = 0;
            if (D2AMpMenuResult::GetInstance()->IsFinished() == 1) {
                int screen = D2AMpMenuResult::GetInstance()->GetState();
                mCountdown--;
                D2AMpMenuResult::GetInstance()->ClearRaidText(mCountdown / 30 + 1);
                if (mCountdown < 750) {
                    if (screen != 7 && (screen == 5 || screen == 6)) {
                        D2AMpMenuResult::GetInstance()->SetHideHelp(0);
                        bool next = false;
                        if (atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                            next = true;
                        } else if (mCountdown < 450) {
                            next = true;
                        }
                        if (next == true) {
                            mCountdown = 450;
                            D2AMpMenuResult::GetInstance()->SetState(D2AMpMenuResult::STATE_ITEM);
                            D2AMpMenuResult::GetInstance()->SetHideHelp(1);
                        }
                    } else if (mCountdown < 360) {
                        if ((D2AMpMenuMessageList::GetInstance() == 0 ||
                             D2AMpMenuMessageList::GetInstance()->IsEnd()) &&
                            screen != 6 && screen != 5 &&
                            (mCountdown <= 0 || atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, atn::Pad::KEY_A))) {
                            MatchResult* result = GetResult();
                            if (result->mIsRankUp != 0) {
                                SetPlayStep(6);
                                StartRankUp(result->mTotalExp, result->mRankItemId, result->mRankItemNum);
                                D2AMpMenuResult::GetInstance()->SetState(D2AMpMenuResult::STATE_RANKUP);
                                D2AMpMenuResult::GetInstance()->SetNewTitle(result->mTotalExp, -1, 0);
                            } else {
                                SetPlayStep(7);
                                GiveResultItem();
                                D2AMpMenuResult::GetInstance()->SetState(D2AMpMenuResult::STATE_CONNECT);
                            }
                        }
                        D2AMpMenuResult::GetInstance()->SetHideHelp(0);
                    }
                }
            }
            break;
        case 6:
            if (D2AMpMenuResult::GetInstance()->IsRankUpEnd() == 1) {
                SetPlayStep(7);
                GiveResultItem();
                D2AMpMenuResult::GetInstance()->SetState(D2AMpMenuResult::STATE_CONNECT);
            }
            break;
        case 7:
            if (!mSaveLoad->IsProcessing()) {
                int screen = D2AMpMenuResult::GetInstance()->GetState();
                if (screen == 9) {
                    D2AMpMenuResult::GetInstance()->SetState(D2AMpMenuResult::STATE_CONNECT_END);
                } else if (screen == 12) {
                    mState = STATE_PLAY_END;
                    mReturnToLobby = 1;
                    SetPlayStep(0);
                    if (D2AMpMenuResult::GetInstance() != 0) {
                        D2AMpMenuResult::GetInstance()->DeleteTask();
                    }
                }
            }
            break;
        }
        UpdatePlay();
        UpdateInputUsed();
        break;
    }
    case STATE_PLAY_END:
        mState = STATE_FINISH;
        D2AMpMenuCockpit::GetInstance()->SetState(D2AMpMenuCockpit::STATE_END);
        D2AMpMenuCockpit::GetInstance()->SkipNotices();
        D2AMpMenuCockpit::GetInstance()->SetTaskPause(1);
        break;
    case STATE_FINISH:
        if (mUnk9974 != 0) {
            mUnk9974->DeleteTask();
            mUnk9974 = 0;
        }
        ManagerMP::Instance()->EndGame();
        if (mReturnToLobby == 0) {
            DeleteGameTask(true);
        } else {
            DeleteGameTask(false);
        }
        if (mGameMode == GAME_MODE_RAID) {
            SetTimeLimit(-1, 0);
        }
        SetMenuRenderConfig();
        if (mReturnToLobby == 0) {
            LeaveSession(0);
        }
        mState = 34;
        break;
    case 34:
        if (atn::EffectManager::GetInstance() == 0 && !mMenuEfp.IsLoading()) {
            atn::EffectManager::SetTask(this, 576, 1152, 8, 384);
            atn::EffectManager::GetInstance()->SetGroup(this, 0);
            atn::EffectManager::GetInstance()->PlayEfp(mMenuEfp, 0, 1);
            int nextState;
            if (mReturnToLobby == 0) {
                SendStatus(FRIEND_STATUS_NONE);
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_MATCH);
                D2AMpMenu::GetInstance()->RequestSkip();
                D2AMpMenu::GetInstance()->StartFadeIn(15);
                nextState = STATE_MENU;
            } else {
                nextState = STATE_LOBBY;
                SetPlayStep(0);
                SendRoomStatus();
                D2AMpMenu::GetInstance()->RequestSkip();
                D2AMpMenu::GetInstance()->StartFadeIn(15);
                for (int i = 0; i < sizeof(mStepDone) / sizeof(mStepDone[0]); i++) {
                    mStepDone[i] = 0;
                }
                for (int i = 0; i < sizeof(mLoadSequences) / sizeof(mLoadSequences[0]); i++) {
                    mLoadSequences[i] = -1;
                }
                for (int i = 0; i < sizeof(mSyncFlags) / sizeof(mSyncFlags[0]); i++) {
                    mSyncFlags[i] = -1;
                }
                for (int i = 0; i < sizeof(mReadyFlags) / sizeof(mReadyFlags[0]); i++) {
                    mReadyFlags[i] = -1;
                }
                for (int i = 0; i < (int)mPlayers.size(); i++) {
                    mPlayers[i].mReady = 0;
                    mPlayers[i].mAnsweredMask = 0;
                    if (IsComPlayerIndex(i) == 1) {
                        mPlayers[i].Clear();
                    }
                    mPlayers[i].mLobbyState = PlayerInfo::LOBBY_NONE;
                    if (GetMode() == GAME_MODE_TEAM && !ManagerMP::Instance()->GetConnectType()) {
                        mPlayers[i].mTeam = 0;
                    }
                }
                PlayerInfo* player = GetMyPlayerInfo();
                player->mTeam = player->mPrevTeam;
                player->mSetting.mChara = player->mPrevChara;
                if (!IsHost()) {
                    SendChara(player->mPrevChara, 0);
                    SendTeam(player->mTeam, player, 0, 1);
                }
                memset(mSlotIds, 0, sizeof(mSlotIds));
                memset(mSlotCharas, PLAYER_ID_NONE, sizeof(mSlotCharas));
                ManagerMP::Instance()->OpenSession(0);
                D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_LOBBY);
            }
            mCamera.SetPosition(atn::Vector3(0.0f, -99500.0f, 0.0f));
            mCamera.SetTarget(atn::Vector3(0.0f, -99500.0f, 10.0f));
            mCamera.SetAngleOfView(atn::math::DegreeToRadian(60.0f));
            if (GameBgm::GetInstance() != 0) {
                GameBgm::GetInstance()->ChangeBgm(1352, 0.7f, 15, 1, 0);
            }
            if ((mButtonUsed == 0 || mStickUsed == 0 || mStickMoved == 0) && GetValidPlayerNum() > 1) {
                SetError(ID_ERROR_MESSAGE_19, 22);
                if (D2AMpMenu::GetInstance() != 0) {
                    D2AMpMenu::GetInstance()->SetNextCursor(4);
                }
            } else if (mCheatDetected != 0) {
                SetError(ID_ERROR_MESSAGE_21, 22);
                if (D2AMpMenu::GetInstance() != 0) {
                    D2AMpMenu::GetInstance()->SetNextCursor(4);
                }
            } else {
                mState = nextState;
            }
        }
        RemoveLeftPlayers();
        break;
    case 35:
        if (Ranking::GetInstance()->CanRequest(Ranking::KIND_SEND) == 1) {
            atn::net::UserData* list = ManagerMP::Instance()->GetUserData();
            const atn::net::UserSetting& record = *list->GetSetting();
            Ranking::GetInstance()->SendScore(0, record.mExp, list->GetName(), 32);
        } else {
            Ranking::GetInstance()->SetState(atn::net::Ranking::STATE_SENT);
        }
        mState = 36;
        break;
    case 36:
        if (Ranking::GetInstance()->GetState() == atn::net::Ranking::STATE_SENT) {
            mState = 37;
        }
        break;
    case 37:
        mState = STATE_RANK_LOAD_NEARRANKING;
        if (D2AMpMenu::GetInstance() != 0) {
            if (D2AMpMenu::GetInstance()->GetTab() == 0) {
                mState = STATE_RANK_LOAD_NEARRANKING;
            } else if (D2AMpMenu::GetInstance()->GetTab() == 2) {
                mState = STATE_RANK_LOAD_FRIENDRANKING;
            } else {
                mState = STATE_RANK_LOAD_TOPRANKING;
            }
        }
        break;
    case STATE_RANK_LOAD_TOPRANKING:
    case STATE_RANK_LOAD_NEARRANKING:
    case STATE_RANK_LOAD_FRIENDRANKING:
        if (mState == STATE_RANK_LOAD_TOPRANKING) {
            Ranking::GetInstance()->RequestTop(mRankingCategory, 30, 0, OnRankingLoaded);
        } else if (mState == STATE_RANK_LOAD_FRIENDRANKING) {
            Ranking::GetInstance()->RequestFriends(mRankingCategory, 65, 0, OnRankingLoaded);
        } else {
            Ranking::GetInstance()->RequestNear(mRankingCategory, 30, 0, OnRankingLoaded);
        }
        mState = STATE_RANK_WAIT_LOAD_RANKING;
        break;
    case STATE_RANK_WAIT_LOAD_RANKING:
        if (Ranking::GetInstance()->GetState() == atn::net::Ranking::STATE_RECEIVED) {
            mState = STATE_RANK_SHOW;
            D2AMpMenu::GetInstance()->SetState(D2AMpMenu::STATE_RANKING);
        }
        break;
    }

    if (mConnectionLost != 0 && !IsJoinWaiting()) {
        mConnectionLost = 0;
        SetError(ID_CHECK_MESSAGE_01, 22);
    }
    if (!mMessageVoice.IsAttachedSound()) {
        mMessageVoice.Stop(0, 0);
    }
    if (mFrame % 300 == 0 && GameBgm::GetInstance() != 0 && !GameBgm::GetInstance()->GetNumber()) {
        if ((mState.GetState() >= STATE_OFFLINE && mState.GetState() <= STATE_WAIT_JOIN) ||
            (mState.GetState() == STATE_LOBBY && D2AMpMenuLobby::GetInstance() != 0 &&
             D2AMpMenuLobby::GetInstance()->GetState() < D2AMpMenuLobby::STATE_CHOOSE_MAP) ||
            (mState.GetState() >= 35 && mState.GetState() <= STATE_RANK_SHOW)) {
            GameBgm::GetInstance()->ChangeBgm(1352, 0.7f, 30, 1, 0);
        } else if (mState.GetState() == STATE_PLAY && GetMode() != GAME_MODE_RAID) {
            if (!GetPlayStep()) {
                if (mIsLastMinuteBgm == 0) {
                    GameBgm::GetInstance()->ChangeBgm(102, 0.7f, 30, 1, 0);
                } else {
                    GameBgm::GetInstance()->ChangeBgm(2232, 1.0f, 30, 1, 0);
                }
            } else if (GetPlayStep() == 5) {
                if (mResult.mOutcome == MatchResult::OUTCOME_WIN || mResult.mOutcome == MatchResult::OUTCOME_CLEAR) {
                    GameBgm::GetInstance()->ChangeBgm(2251, 0.8f, 30, 1, 0);
                } else if (mResult.mOutcome == MatchResult::OUTCOME_LOSE ||
                           mResult.mOutcome == MatchResult::OUTCOME_FAILED) {
                    GameBgm::GetInstance()->ChangeBgm(1013, 0.8f, 30, 1, 0);
                } else {
                    GameBgm::GetInstance()->ChangeBgm(502, 0.8f, 30, 1, 8700);
                }
            }
        }
    }
    mFrame++;
}

void Manager2::SendLobbyData(PlayerInfo* player, int type) {
    if (type == 2 && mLobbyDataSent == 1) {
        return;
    }
    atn::net::Packet<LobbyData> packet(type == 2 ? MESSAGE_SYNCALLMESSAGE_LOBBY_HOST : MESSAGE_SYNCALLMESSAGE_HOST);
    LobbyData* data = packet.GetData();
    data->mSetting = player->mSetting;
    data->mFlags.mValue = player->mFlags;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        data->mTeams[i] = mPlayers[i].mTeam;
        data->mCharas[i] = mPlayers[i].mSetting.mChara;
        data->mPrevCharas[i] = mPlayers[i].mPrevChara;
        data->mPrevTeams[i] = mPlayers[i].mPrevTeam;
    }
    data->mStage = mRule.mStage;
    data->mTimeLimit = mRule.mTimeLimit;
    data->mPlayerNumber = mRule.mPlayerNumber;
    data->mLifeRule = mRule.mLifeRule;
    data->mCharaRule = mRule.mCharaRule;
    data->mType = type;
    data->mMode = mGameMode;
    data->mComPlayerMax = mRule.mComPlayerMax;
    data->mUseHealer = mRule.mUseHealer != 0;
    data->mLobbyTimer = mLobbyTimer;
    switch (type) {
    case 0:
        for (int i = 0; i < sizeof(mLobbySequences) / sizeof(mLobbySequences[0]); i++) {
            instance_->SetLobbySequence(i, -1);
        }
        for (int i = 0; i < mPlayers.size(); i++) {
            if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId) {
                mLobbySequences[mPlayers[i].mId] = data->mSequence = player->GetNextSequence();
                ManagerMP::Instance()->GetPacketPack()->AddMessage(mPlayers[i].mId, MESSAGE_SYNCALLMESSAGE_HOST, data,
                                                                   1);
                instance_->AddPending(mPlayers[i].mId, 300, mLobbySequences[mPlayers[i].mId]);
            }
        }
        break;
    case 1:
        mLobbyDataSent = 1;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_SYNCALLMESSAGE_HOST, data, 1);
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
        break;
    case 2:
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_SYNCALLMESSAGE_LOBBY_HOST, data, 1);
        break;
    }
}

void Manager2::SendFinalLobbyData() {
    ManagerMP::Instance()->GetPacketPack()->ClearMessages();
    PlayerInfo* player = GetMyPlayerInfo();
    if (IsHost() == 1) {
        SendLobbyData(player, 1);
    } else {
        mTimeout = 300;
    }
}

void Manager2::WaitFinalLobbyData() {
    if (IsHost() == 1) {
        mStepDone[0] = 1;
    } else if (mTimeout <= 0) {
        SetError(ID_ERROR_MESSAGE_20, 9);
    }
}

// Reads a piece of the equipment from the save file and sends it.
inline void SendEquip(GameSaveData* save, EquipBase& equip, int chara, int slot, EquipData* data) {
    bool found = save->mInventoryInfo.GetEquipData(*data, chara, slot);
    if (found) {
        found &= save->GetStatusInfo()->GetEquipData(*data, chara, slot);
    }
    if (found) {
        equip = data->mBase;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_INFO_PROTECTOR, data, 1);
    }
}

inline void SendWeapon(GameSaveData* save, PlayerInfo* player, int chara, int slot, WeaponData* data) {
    if (save->mInventoryInfo.GetWeaponData(*data, chara, slot)) {
        player->mEquip.mWeapon[slot] = data->mWeapon;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_INFO_WEAPON, data, 1);
    }
}

void Manager2::SendOwnEquip() {
    PlayerInfo* player = instance_->GetMyPlayerInfo();
    if (instance_->mSaveLoad != 0) {
        GameSaveData* save = instance_->mSaveLoad->GetSaveData();
        if (save != 0) {
            int chara = db::CHARA_ID_MP_ELZA + player->mSetting.mChara;
            atn::net::Packet<EquipData> equip(MESSAGE_PLAYER_INFO_PROTECTOR);
            EquipData* equipData = equip.GetData();
            SendEquip(save, player->mEquip.mEquip0, chara, 0, equipData);
            SendEquip(save, player->mEquip.mEquip1, chara, 1, equipData);
            SendEquip(save, player->mEquip.mEquip2, chara, 2, equipData);
            SendEquip(save, player->mEquip.mEquip3, chara, 3, equipData);
            atn::net::Packet<WeaponData> weapon(MESSAGE_PLAYER_INFO_WEAPON);
            WeaponData* weaponData = weapon.GetData();
            SendWeapon(save, player, chara, 0, weaponData);
            SendWeapon(save, player, chara, 1, weaponData);
        }
    }
    atn::net::Packet<SequenceData> packet(MESSAGE_SYNC_DUMMY);
    SequenceData* data = packet.GetData();
    for (int i = 0; i < mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId) {
            mLoadSequences[mPlayers[i].mId] = data->mSequence = player->GetNextSequence();
            ManagerMP::Instance()->GetPacketPack()->AddMessage(mPlayers[i].mId, MESSAGE_SYNC_DUMMY, data, 1);
            instance_->AddPending(mPlayers[i].mId, 300, mLoadSequences[mPlayers[i].mId]);
        }
    }
    ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
}

void Manager2::WaitEquipAnswers() {
    int done = 0;
    int num = 0;
    PlayerInfo* player = GetMyPlayerInfo();
    for (int i = 0; i < mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId) {
            num++;
            unsigned char id = mPlayers[i].mId;
            if (mLoadSequences[id] >= 0) {
                int state = MP::Manager2::Instance()->GetPendingState(mLoadSequences[id]);
                if (state == PendingMessage::UNKNOWN) {
                    mLoadSequences[id] = -3;
                    SetError(ID_ERROR_MESSAGE_20, 9);
                } else if (state == PendingMessage::FAILED) {
                    MP::Manager2::Instance()->ReleasePending(mLoadSequences[id]);
                    mLoadSequences[id] = -3;
                    SetError(ID_ERROR_MESSAGE_20, 9);
                } else if (state == PendingMessage::ANSWERED) {
                    MP::Manager2::Instance()->ReleasePending(mLoadSequences[id]);
                    mLoadSequences[id] = -2;
                }
            }
            if (mLoadSequences[id] == -2) {
                done++;
            }
        }
    }
    if (num == done) {
        mStepDone[1] = 1;
    }
}

void Manager2::SendSync() {
    if (IsHost() == 1) {
        mTimeout = 300;
    } else {
        ManagerMP::Instance()->GetPacketPack()->AddMessage(gNetManager->GetHostId(), MESSAGE_SYNC_COMPLETE, 0, 1);
        ManagerMP::Instance()->GetPacketPack()->Flush(gNetManager->GetHostId(), 1);
    }
}

void Manager2::WaitSync() {
    PlayerInfo* player = GetMyPlayerInfo();
    if (IsHost() == 1) {
        if (mTimeout <= 0) {
            SetError(ID_ERROR_MESSAGE_20, 9);
        } else {
            int done = 0;
            int num = 0;
            for (int i = 0; i < mPlayers.size(); i++) {
                if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId) {
                    num++;
                    if (mSyncFlags[mPlayers[i].mId] == 1) {
                        done++;
                    }
                }
            }
            if (num == done) {
                mStepDone[2] = 1;
            }
        }
    } else {
        mStepDone[2] = 1;
    }
}

int Manager2::StartRankUp(int totalExp, int rankItemId, int rankItemNum) {
    mRankUpTotalExp = totalExp;
    mRankUpItemId = rankItemId;
    mRankUpItemNum = rankItemNum;
    mCountdown = 90;
    return 1;
}

unsigned int Manager2::UpdateLobbyAnswers(PlayerInfo* player, int) {
    for (int i = 0; i < mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1 && player->mId != mPlayers[i].mId) {
            unsigned char id = mPlayers[i].mId;
            if (mLobbySequences[id] >= 0) {
                int state = MP::Manager2::Instance()->GetPendingState(mLobbySequences[id]);
                if (state == PendingMessage::UNKNOWN) {
                    mLobbySequences[id] = -3;
                    SetError(ID_ERROR_MESSAGE_20, 9);
                } else if (state == PendingMessage::FAILED) {
                    MP::Manager2::Instance()->ReleasePending(mLobbySequences[id]);
                    mLobbySequences[id] = -3;
                    SetError(ID_ERROR_MESSAGE_20, 9);
                } else {
                    bool answered = false;
                    if (state == PendingMessage::ANSWERED) {
                        answered = true;
                    } else if (gNetManager->GetMemberNum() <= 1) {
                        answered = true;
                    }
                    if (answered == true) {
                        MP::Manager2::Instance()->ReleasePending(mLobbySequences[id]);
                        mLobbySequences[id] = -2;
                    }
                }
            }
        }
    }
    return 1;
}

bool Manager2::UpdateCountdown(int updateAtEnd) {
    if (--mCountdown < 0) {
        mCountdown = 0;
        if (updateAtEnd == 0) {
            return 1;
        }
    }
    if (D2AMpMenuLobby::instance_ != 0) {
        D2AMpMenuLobby::instance_->SetMapTime(mCountdown);
    }
    return mCountdown == 0;
}

void Manager2::PlayStartSe() {
    if (mGameMode != GAME_MODE_RAID) {
        atn::SE::Play(sStartSe, 1.0f, 0, -1);
    }
}

void Manager2::StopVoices() {
    if (mGameMode != GAME_MODE_RAID) {
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->StopAll(15, 0);
        }
        mCommentVoice.Stop(15, 0);
    }
}

void Manager2::PlayCheerSound() {
    mCheerSound.Stop(15, 0);
    mCheerSound = atn::SE::Play(sCheerSe[rand() % (sizeof(sCheerSe) / sizeof(sCheerSe[0]))], 1.0f, 0, -1);
    mCheerSound.FadeIn(45);
}

void Manager2::SkipNotices() {
    if (D2AMpMenuCockpit::instance_ != 0) {
        D2AMpMenuCockpit::instance_->SkipNotices();
    }
}

void Manager2::ShowNotice(int no) {
    if (D2AMpMenuCockpit::instance_ != 0) {
        D2AMpMenuCockpit::instance_->ShowNotice(no);
    }
}

void Manager2::SetComPlayerAiTargets(int enableAiTarget) {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = &mPlayers[i];
        if (player->mValid && player->mChara != 0 && MP::Manager2::Instance()->IsOwnComPlayer(player)) {
            CharaTask* chara = player->mChara;
            if (chara != GetHealerComPlayer()) {
                if (enableAiTarget != 0) {
                    player->mChara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
                    AIManager::Instance()->AddTarget(player->mChara, player->mChara, 0, 0);
                } else {
                    chara->SetAiTargetTable(0);
                    AIManager::Instance()->RemoveTarget(player->mChara, 0);
                }
            }
        }
    }
}

// Gives an item when a player gets up again, by the present place; in the last minute from other tables.
void Manager2::GivePlaceItem() {
    if (GameUI::instance_ == 0 || Inventory::instance_ == 0 || GetMyPlayerInfo() == 0) {
        return;
    }
    StoreResult();
    int place = GetPlace(GetMyPlayerInfo());
    int item = 0;
    int num = 0;
    if (!IsLastMinute()) {
        if (0 <= place && place < 2) {
            Inventory::instance_->AddTreasureBoxItem(7801, 0, -1, 0, 1, &item, &num, 0);
        }
        if (2 <= place && place < 4) {
            Inventory::instance_->AddTreasureBoxItem(7802, 0, -1, 0, 1, &item, &num, 0);
        } else if (place == 4) {
            Inventory::instance_->AddTreasureBoxItem(7803, 0, -1, 0, 1, &item, &num, 0);
        } else if (place >= 5) {
            Inventory::instance_->AddTreasureBoxItem(7804, 0, -1, 0, 1, &item, &num, 0);
        }
    } else {
        if (0 <= place && place < 2) {
            Inventory::instance_->AddTreasureBoxItem(7805, 0, -1, 0, 1, &item, &num, 0);
        }
        if (2 <= place && place < 4) {
            Inventory::instance_->AddTreasureBoxItem(7806, 0, -1, 0, 1, &item, &num, 0);
        } else if (place == 4) {
            Inventory::instance_->AddTreasureBoxItem(7807, 0, -1, 0, 1, &item, &num, 0);
        } else if (place >= 5) {
            Inventory::instance_->AddTreasureBoxItem(7808, 0, -1, 0, 1, &item, &num, 0);
        }
    }
    if (item > 0 && num > 0) {
        atn::SE::Play("SE_UICOM_008", 1.0f, 0, -1);
        GameUI::instance_->StartItemGet(item, num, 1);
    }
    if (mGameMode == GAME_MODE_TEAM) {
        if (GetTeamNum(GetMyTeam()) < GetTeamNum(GetOtherTeam())) {
            int score = GetTeamScore(GetMyTeam());
            if (GetTeamScore(GetOtherTeam()) - score >= 40) {
                Inventory::instance_->AddTreasureBoxItem(7203, 0, -1, 0, 0, 0, 0, 0);
                Inventory::instance_->AddTreasureBoxItem(7206, 0, -1, 0, 0, 0, 0, 0);
            }
        }
    }
}

// Adds to the score of a character and shows it if it is the own one.
void Manager2::AddScore(CharaTask* chara, int score) {
    if (mPlayStep != 0) {
        return;
    }
    PlayerInfo* player = FindPlayerByChara(chara);
    if (player != 0 && player->mChara != 0) {
        int old = player->mScore.GetScore();
        player->mScore.Add(score);
        if (mGameMode != GAME_MODE_RAID && player == GetMyPlayerInfo()) {
            if (old != player->mScore.GetScore()) {
                PopupTask* popup = PopupTask::instance_;
                if (popup != 0) {
                    popup->AddPopup(PopupTask::TYPE_SCORE, L"", player->mChara->GetChantCountPos(),
                                    player->mScore.GetScore() - old,
                                    0, 1, 0, 0, 0, PopupTask::SIZE_NORMAL, -1, -1);
                }
            }
        }
    }
}

int Manager2::GetPlayTime() const {
    s64 time = OSGetTime() - mStartTime;
    return time / OS_TIME_SPEED;
}

int Manager2::GetRestTime() const {
    if (GetTimeLimit() >= 0) {
        return GetTimeLimit() - GetPlayTime();
    }
    return -1;
}

// Starts the search for other players with the same rules.
int Manager2::StartMatching() {
    atn::net::UserData* list = ManagerMP::Instance()->GetUserData();
    ManagerMP::Instance()->ClearKeys();
    ManagerMP::Instance()->SetKey(0, list->GetKeyName(0), mGameMode, 0);
    ManagerMP::Instance()->SetKey(1, list->GetKeyName(1), mMatchGroup, 0);
    ManagerMP::Instance()->SetKey(2, list->GetKeyName(2), mPlayerLevel, atn::net::Manager::SessionKey::FLAG_NO_SEARCH);
    ManagerMP::Instance()->SetKey(3, list->GetKeyName(3), list->GetPenalty(),
                                  atn::net::Manager::SessionKey::FLAG_NO_SEARCH);
    int result = ManagerMP::Instance()->RequestJoin(0);
    SetState(STATE_WAIT_JOIN);
    return result;
}

int Manager2::LeaveSession(int kind) {
    if (kind == 0 || kind == 2) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            mPlayers[i].Clear();
        }
        memset(mSlotIds, 0, sizeof(mSlotIds));
        memset(mSlotCharas, 0, sizeof(mSlotCharas));
        if (mState.GetState() > STATE_MENU) {
            SetState(STATE_MENU);
        }
    }
    if (kind == 3) {
        return gNetManager->CloseConnection();
    }
    if (!kind || kind == 1) {
        return gNetManager->LeaveSession();
    }
    return 1;
}

static const char* sStatusTexts[] = {"0", "1", "2", "3", "4", "5"};
static const char* sMatchModeTexts[] = {"0", "1", "2"};

static const char* GetStatusText(int status) {
    if (status < 0 || status >= sizeof(sStatusTexts) / sizeof(sStatusTexts[0])) {
        return 0;
    }
    return sStatusTexts[status];
}

const char* GetMatchModeText(int mode) {
    if (mode >= 3) {
        return 0;
    }
    if (mode < 0) {
        return "9";
    }
    return sMatchModeTexts[mode];
}

// Splits the status text of a friend.
int Manager2::SplitFields(char* text, char** fields) {
    char* start = text;
    for (int i = 0; i < FIELD_NUM_OF; i++) {
        char* end;
        if (i == FIELD_NUM_OF - 1) {
            end = start + strlen(start);
        } else {
            end = strstr(text, ",");
            if (end == 0) {
                return 0;
            }
        }
        if (text == end) {
            fields[i] = 0;
        } else {
            fields[i] = text;
        }
        *end = 0;
        text = end + 1;
    }
    return 1;
}

int Manager2::GetFriendFields(int no, char* text, char** fields, int* state) {
    // The native multiplayer has rooms instead of friends.
    if (tns::dwc::isActive()) {
        tns::dwc::Room room;
        if (!tns::dwc::getRoom(no, room)) {
            return 0;
        }
        sprintf(text, "%d,%d,,%d,%d,", room.status, room.mode, room.members, room.maxMembers);
        if (state != 0) {
            *state = 1;
        }
        return SplitFields(text, fields);
    }
    atn::net::UserData list = *gNetManager->GetUserData();
    if (list.GetFriendStatus(no, text, state)) {
        return SplitFields(text, fields);
    }
    return 0;
}

inline const char* Manager2::GetModeText() {
    int mode = mGameMode;
    switch (mode) {
    default:
        return 0;
    case GAME_MODE_PLAYER:
    case GAME_MODE_TEAM:
    case GAME_MODE_RAID:
        break;
    }
    if (gNetManager->GetConnectType() != atn::net::Manager::CONNECT_TYPE_FRIEND) {
        mode = -1;
    }
    return GetMatchModeText(mode);
}

// Status of a friend, -1 if a match with him is not possible.
int Manager2::GetFriendStatus(int no) {
    char text[256];
    char* fields[FIELD_NUM_OF];
    int state;
    if (!GetFriendFields(no, text, fields, &state)) {
        return -1;
    }
    if (state == 0) {
        return -1;
    }
    const char* own = GetModeText();
    const char* mode = fields[FIELD_MODE];
    if (mode == 0 || own == 0 || fields[FIELD_STATUS] == 0) {
        return -1;
    }
    if (strcmp(mode, "9") == 0 || strcmp(own, "9") == 0) {
        return -1;
    }
    if (strcmp(mode, sMatchModeTexts[GAME_MODE_RAID]) == 0) {
        if (strcmp(mode, own) != 0) {
            return -1;
        }
    } else if (strcmp(mode, sMatchModeTexts[GAME_MODE_PLAYER]) == 0 ||
               strcmp(mode, sMatchModeTexts[GAME_MODE_TEAM]) == 0) {
        if (strcmp(own, sMatchModeTexts[GAME_MODE_PLAYER]) != 0 && strcmp(own, sMatchModeTexts[GAME_MODE_TEAM]) != 0) {
            return -1;
        }
    }
    if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_RECRUITING]) == 0) {
        return FRIEND_STATUS_RECRUITING;
    }
    if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_JOINED]) == 0) {
        return FRIEND_STATUS_JOINED;
    }
    if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_PLAYING]) == 0) {
        return FRIEND_STATUS_PLAYING;
    }
    if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_STANDBY]) == 0) {
        return FRIEND_STATUS_STANDBY;
    }
    if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_CLOSED]) != 0) {
        return -1;
    }
    return FRIEND_STATUS_CLOSED;
}

int Manager2::SendRoomStatus() {
    int status = FRIEND_STATUS_JOINED;
    if (gNetManager->IsGameServer() == 1) {
        status = FRIEND_STATUS_RECRUITING;
    }
    return SendStatus(status);
}

int Manager2::UpdateServerStatus(int status) {
    if (!gNetManager->IsGameServer()) {
        return 0;
    }
    char text[256];
    char* fields[FIELD_NUM_OF];
    tns::dwc::GetOwnStatusString(text);
    if (!SplitFields(text, fields) || fields[FIELD_STATUS] == 0) {
        return 0;
    }
    if (status == FRIEND_STATUS_RECRUITING) {
        if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_RECRUITING]) != 0) {
            SendStatus(FRIEND_STATUS_RECRUITING);
        }
    } else if (status == FRIEND_STATUS_CLOSED) {
        if (strcmp(fields[FIELD_STATUS], sStatusTexts[FRIEND_STATUS_CLOSED]) != 0) {
            SendStatus(FRIEND_STATUS_CLOSED);
        }
    }
    return 1;
}

// Sends the own status to the friends.
int Manager2::SendStatus(int status) {
    if (mState.GetState() == -1) {
        return 0;
    }
    const char* statusText = GetStatusText(status);
    const char* modeText = GetModeText();
    atn::net::UserData* list = gNetManager->GetUserData();
    char name[17];
    char numText[8];
    char max[8];
    char key[32];
    char text[256];
    atn::Font::instance_->ConvertSjis(name, list->GetName(), sizeof(name));
    int memberNum = gNetManager->GetMemberNum();
    atn::itoa(memberNum, numText, 10);
    atn::itoa(6, max, 10);
    atn::Font::instance_->ConvertSjis(key, list->GetFriendKeyText().c_str(),
                                      list->GetFriendKeyText().size() * sizeof(wchar_t));
    sprintf(text, "%s,%s,%s,%s,%s,%s", statusText != 0 ? statusText : "", modeText != 0 ? modeText : "", name, numText,
            max, key);
    return tns::dwc::SetOwnStatusString(text);
}

bool Manager2::SendFirstStatus() {
    if (mState.mState == -1) {
        return 0;
    }
    atn::net::UserData* list = gNetManager->GetUserData();
    char name[17];
    char key[32];
    char text[256];
    if (mErrorTextNo != ID_ERROR_MESSAGE_01) {
        atn::Font::instance_->ConvertSjis(name, list->GetName(), sizeof(name));
    } else {
        name[0] = 0;
    }
    atn::Font::instance_->ConvertSjis(key, list->GetFriendKeyText().c_str(),
                                      list->GetFriendKeyText().size() * sizeof(wchar_t));
    const char* mode = "9";
    sprintf(text, "%s,%s,%s,%s,%s,%s", sStatusTexts[FRIEND_STATUS_NONE], mode, name, "", "", key);
    return tns::dwc::SetOwnStatusString(text) != 0;
}

int Manager2::GetFriendPlayerNum(int no) {
    char text[256];
    char* fields[FIELD_NUM_OF];
    if (!GetFriendFields(no, text, fields, 0) || fields[FIELD_NUM] == 0) {
        return 0;
    }
    return atoi(fields[FIELD_NUM]);
}

int Manager2::GetFriendPlayerMax(int no) {
    char text[256];
    char* fields[FIELD_NUM_OF];
    if (!GetFriendFields(no, text, fields, 0) || fields[FIELD_MAX] == 0) {
        return 0;
    }
    return atoi(fields[FIELD_MAX]);
}

// Whether the status text of a friend has the key that we know.
inline bool Manager2::CheckFriendKey(int no) {
    char text[256];
    char* fields[FIELD_NUM_OF];
    if (!GetFriendFields(no, text, fields, 0) || fields[FIELD_KEY] == 0) {
        return false;
    }
    u64 friendKey = gNetManager->GetUserData()->GetFriendKey(no);
    char key[24];
    atn::Font::instance_->ConvertSjis(key, atn::net::UserData::MakeFriendKeyText(friendKey).c_str(),
                atn::net::UserData::MakeFriendKeyText(friendKey).size() * sizeof(wchar_t));
    return strcmp(key, fields[FIELD_KEY]) == 0;
}

// Takes over the names that the friends have now.
void Manager2::UpdateFriendNames() {
    if (tns::dwc::isActive()) {
        return;
    }
    atn::net::UserData* list = gNetManager->GetUserData();
    bool changed = false;
    for (int i = list->GetFirstFriend(0); i != -1; i = list->GetNextFriend(0)) {
        if (CheckFriendKey(i) == true) {
            char text[256];
            char* fields[FIELD_NUM_OF];
            int state;
            if (GetFriendFields(i, text, fields, &state)) {
                wchar_t name[256];
                atn::Font::instance_->ConvertUnicode(name, fields[FIELD_NAME], sizeof(name) / sizeof(name[0]));
                if (wcscmp(name, list->GetFriendName(i)) != 0) {
                    list->SetFriendName(i, name);
                    changed = true;
                }
            }
        }
    }
    if (changed) {
        gNetManager->GetUserData()->UpdateCheckSum();
        SaveUserList(list, atn::net::UserData::SAVE_SIZE);
    }
}

int Manager2::IsFriendInMode(int friendNo, int mode) {
    return 0;
}

// Random number below num.
// BUG: rand() can be 32767, then the result is num itself.
inline int GetRandom(int num) {
    return (int)(num * (rand() / 32767.0f));
}

// Number of players of each team.
inline void CountTeams(int* counts) {
    memset(counts, 0, 3 * sizeof(int));
    for (int i = 0; i < Manager2::instance_->GetPlayerNum(); i++) {
        PlayerInfo* player = Manager2::instance_->GetPlayer(i);
        if (player->mValid == 1) {
            counts[player->mTeam]++;
        }
    }
}

// Adds the computer players and sends them to the others. In a team match a console moves those of the other team.
void Manager2::AddComPlayers() {
    int consoleNum = gNetManager->GetMemberNum();
    int comNum;
    switch (mGameMode) {
    case GAME_MODE_RAID:
        comNum = 7;
        break;
    case GAME_MODE_TEAM:
        comNum = 8;
        break;
    case GAME_MODE_PLAYER:
        comNum = 6;
        break;
    }
    comNum -= consoleNum;
    if (comNum > mRule.mComPlayerMax) {
        comNum = mRule.mComPlayerMax;
    }
    memset(mSlotIds, 0, sizeof(mSlotIds));
    memset(mSlotCharas, PLAYER_ID_NONE, sizeof(mSlotCharas));
    memset(mSlotTeams, 0, sizeof(mSlotTeams));
    atn::net::Packet<SlotData> packet(MESSAGE_BOT_ON_TEAM);
    SlotData* data = packet.GetData();
    int healerNum1 = 0;
    int healerNum2 = 0;
    if (comNum > 0) {
        int teamNum[3];
        CountTeams(teamNum);
        for (int i = 0; i < comNum; i++) {
            bool first;
            if (teamNum[1] < teamNum[2]) {
                first = true;
            } else if (teamNum[1] > teamNum[2]) {
                first = false;
            } else {
                first = GetRandom(2) != 0;
            }
            unsigned int consoleTeam;
            if (mGameMode == GAME_MODE_TEAM) {
                if (first == true) {
                    teamNum[1]++;
                    consoleTeam = 2;
                    mSlotTeams[i] = 1;
                } else {
                    teamNum[2]++;
                    consoleTeam = 1;
                    mSlotTeams[i] = 2;
                }
                if (gNetManager->GetIsLan() == 1 && gNetManager->GetLanPlayerNum() == 1) {
                    consoleTeam = FindPlayerById(0)->mTeam;
                }
            } else {
                consoleTeam = 2;
                mSlotTeams[i] = 2;
            }
            bool found = false;
            for (int j = 0; j < consoleNum; j++) {
                unsigned int id = gNetManager->GetMemberId(j);
                PlayerInfo* player = FindPlayerById(id);
                if (player != 0 && player->mTeam == consoleTeam) {
                    bool used = false;
                    for (int k = 0; k < 8; k++) {
                        const unsigned char slot = mSlotIds[k];
                        if ((slot & 0xF0) != 0 && (slot & 0xF) == id) {
                            used = true;
                            break;
                        }
                    }
                    if (!used) {
                        found = true;
                        mSlotIds[i] = ((i + 1) << 4) | id;
                        break;
                    }
                }
            }
            if (!found) {
                unsigned char counts[8];
                memset(counts, 0, sizeof(counts));
                for (int j = 0; j < 8; j++) {
                    if ((mSlotIds[j] & 0xF0) != 0) {
                        int id = mSlotIds[j] & 0xF;
                        PlayerInfo* player = FindPlayerById(id);
                        if (player->mTeam == consoleTeam) {
                            counts[id]++;
                        }
                    }
                }
                int least = 255;
                int console = -1;
                for (int j = 0; j < 8; j++) {
                    if (counts[j] != 0 && least > counts[j]) {
                        least = counts[j];
                        console = j;
                    }
                }
                if (console < 0) {
                    // Nobody is in that team. The number of no player would follow, and nobody would move this one.
                    console = gNetManager->GetHostId();
                }
                mSlotIds[i] = ((i + 1) << 4) | console;
            }
            int healer = 0;
            if (mGameMode != GAME_MODE_PLAYER) {
                if (first == true) {
                    if (healerNum1 == 0) {
                        healer = 1;
                        healerNum1++;
                    }
                } else if (healerNum2 == 0) {
                    healer = 1;
                    healerNum2++;
                }
            }
            if (mRule.mUseHealer == 0) {
                healer = 0;
            }
            mSlotCharas[i] = ChooseComChara(mSlotIds[i], healer);
        }
    }
    memcpy(data->mIds, mSlotIds, sizeof(mSlotIds));
    memcpy(data->mCharas, mSlotCharas, sizeof(mSlotCharas));
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_BOT_ON_TEAM, data, 1);
}

PlayerInfo* Manager2::FindPlayerById(unsigned int id) {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1 && mPlayers[i].mId == id) {
            return &mPlayers[i];
        }
    }
    return 0;
}

// Team of a computer player: in a team match not that of the player on whose console it runs.
int Manager2::GetSlotTeam(int id) {
    PlayerInfo* player = FindPlayerById(id & 0xF);
    if (mGameMode == GAME_MODE_TEAM) {
        if (gNetManager->GetIsLan() == 1 && gNetManager->GetLanPlayerNum() == 1) {
            for (int i = 0; i < 8; i++) {
                if (id == mSlotIds[i]) {
                    return mSlotTeams[i];
                }
            }
        } else {
            int number = 1;
            if (player != 0 && player->mTeam == TEAM_RED) {
                number = 2;
            }
            return number;
        }
    }
    return 2;
}

int Manager2::GetHealerChara(int mode) {
    return mode == GAME_MODE_RAID ? 21 : 12;
}

// The next character in the order of the menu, -1 after the last one.
void Manager2::GetNextChara(int, int* chara) {
    const int* table;
    int charaNum;
    if (mGameMode == GAME_MODE_RAID) {
        table = sRaidCharas;
        charaNum = 7;
    } else {
        table = sVersusCharas;
        charaNum = sizeof(sVersusCharas) / sizeof(sVersusCharas[0]);
    }
    bool found = false;
    bool done = false;
    for (int i = 0; i < charaNum; i++) {
        if (found == true) {
            done = true;
            *chara = table[i];
            break;
        }
        if (*chara == table[i]) {
            found = true;
        }
    }
    if (!done) {
        if (found) {
            *chara = -1;
        } else {
            *chara = table[0];
        }
    }
}

// The previous one.
void Manager2::GetPrevChara(int, int* chara) {
    int charaNum;
    const int* table;
    if (mGameMode == GAME_MODE_RAID) {
        table = sRaidCharas;
        charaNum = 7;
    } else {
        table = sVersusCharas;
        charaNum = sizeof(sVersusCharas) / sizeof(sVersusCharas[0]);
    }
    bool found = false;
    bool done = false;
    for (int i = charaNum - 1; i >= 0; i--) {
        if (found == true) {
            done = true;
            *chara = table[i];
            break;
        }
        if (*chara == table[i]) {
            found = true;
        }
    }
    if (!done) {
        if (found) {
            *chara = -1;
        } else {
            *chara = *(table + charaNum - 1);
        }
    }
}

// Place of a character in the order of the menu, -1 if it has none.
// Removed by the linker. Reconstructed from the table 0x80759B78, which nothing else uses; the name and body are not
// proven.
int GetCharaMenuIndex(int chara) {
    for (int i = 0; i < sizeof(sCharaMenuOrder) / sizeof(sCharaMenuOrder[0]); i++) {
        if (chara == sCharaMenuOrder[i]) {
            return i;
        }
    }
    return -1;
}

// Computer player on the side of this console that can heal.
CharaTask* Manager2::GetHealerComPlayer() {
    PlayerInfo* own = GetMyPlayerInfo();
    if (own == 0 || own->mChara == 0) {
        return 0;
    }
    for (unsigned int i = 0; i < mPlayers.size(); i++) {
        PlayerInfo* player = &mPlayers[i];
        if (player->mValid && player->mChara != 0 && IsComPlayer(player) &&
            player->mChara->IsSameSide(own->mChara, 1)) {
            if (player->mSetting.mChara == 12 || player->mSetting.mChara == 21) {
                return player->mChara;
            }
        }
    }
    return 0;
}

// One of the characters of a table, if possible one that nobody has.
inline int GetRandomChara(const int* table, int num) {
    int counts[22];
    for (int i = 0; i < num; i++) {
        counts[i] = 0;
        for (int j = 0; j < Manager2::instance_->GetPlayerNum(); j++) {
            PlayerInfo* player = Manager2::instance_->GetPlayer(j);
            if (player->mValid == 1 && player->mSetting.mChara == table[i]) {
                counts[i]++;
            }
        }
        for (int j = 0; j < 8; j++) {
            if (table[i] == Manager2::instance_->mSlotCharas[j]) {
                counts[i]++;
            }
        }
    }
    int freeNum = 0;
    for (int i = 0; i < num; i++) {
        if (counts[i] == 0) {
            freeNum++;
        }
    }
    if (freeNum != 0) {
        int no = GetRandom(freeNum);
        int count = 0;
        for (int i = 0; i < num; i++) {
            if (counts[i] == 0) {
                if (no == count) {
                    return table[i];
                }
                count++;
            }
        }
    } else {
        return table[GetRandom(num)];
    }
    return -1;
}

// Chooses the character of a computer player.
int Manager2::ChooseComChara(int id, int healer) {
    int console = id & 0xF;
    PlayerInfo* player = FindPlayerById(console);
    if (player == 0) {
        return -1;
    }
    int team = player->mTeam;
    if (team != TEAM_RED && team != TEAM_BLUE) {
        return -1;
    }
    int computer = id & 0xF0;
    if (computer != 0) {
        GetSlotTeam(id);
    }
    int chara;
    if (!healer) {
        int charaNum;
        const int* table;
        if (computer != 0) {
            if (mGameMode == GAME_MODE_RAID) {
                if (mRule.mCharaRule & MatchRule::CHARA_RULE_WARRIORS) {
                    table = sRaidWarriors;
                    charaNum = 3;
                } else if (mRule.mCharaRule & MatchRule::CHARA_RULE_WIZARDS) {
                    table = sRaidWizards;
                    charaNum = sizeof(sRaidWizards) / sizeof(sRaidWizards[0]);
                } else {
                    table = sRaidCharas;
                    charaNum = 7;
                }
            } else if (mRule.mCharaRule & MatchRule::CHARA_RULE_WARRIORS) {
                table = sVersusWarriors;
                charaNum = 15;
            } else if (mRule.mCharaRule & MatchRule::CHARA_RULE_WIZARDS) {
                table = sVersusWizards;
                charaNum = sizeof(sVersusWizards) / sizeof(sVersusWizards[0]);
            } else {
                table = sVersusCharas;
                charaNum = sizeof(sVersusCharas) / sizeof(sVersusCharas[0]);
            }
        } else if (mGameMode == GAME_MODE_RAID) {
            table = sRaidCharas;
            charaNum = 7;
        } else {
            table = sVersusCharas;
            charaNum = sizeof(sVersusCharas) / sizeof(sVersusCharas[0]);
        }
        chara = GetRandomChara(table, charaNum);
    } else if (mGameMode == GAME_MODE_RAID) {
        chara = 21;
    } else {
        chara = GetRandom(2) == 0 ? 21 : 12;
    }
    if (computer == 0) {
        player->mSetting.mChara = chara;
    }
    return chara;
}

int Manager2::SetPlayerTeam(PlayerInfo* player, int team) {
    if (player == 0) {
        return 0;
    }
    if (player->mTeam == team) {
        return 0;
    }
    player->mTeam = team;
    return team;
}

// Puts the players into the teams, in a random order.
void Manager2::ShuffleTeams() {
    atn::static_vector<int, 16> order;
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        order.push_back(i);
    }
    for (int i = 0; i < (int)order.size(); i++) {
        int other = rand() % (i + 1);
        int no = order[i];
        order[i] = order[other];
        order[other] = no;
    }
    for (int i = 0; i < (int)order.size(); i++) {
        PlayerInfo* player = FindPlayerById(gNetManager->GetMemberId(order[i]));
        if (player != 0) {
            if (mGameMode == GAME_MODE_TEAM) {
                int teamNum[3];
                CountTeams(teamNum);
                if (player->mTeam == 0) {
                    bool first;
                    if (teamNum[2] < teamNum[1]) {
                        first = false;
                    } else if (teamNum[1] < teamNum[2]) {
                        first = true;
                    } else {
                        first = GetRandom(2) != 0;
                    }
                    if (first == true) {
                        teamNum[1]++;
                        player->mTeam = TEAM_RED;
                    } else {
                        teamNum[2]++;
                        player->mTeam = TEAM_BLUE;
                    }
                }
            } else {
                player->mTeam = TEAM_BLUE;
            }
        }
    }
}

void Manager2::SendEnterSetting() {
    if (IsHost()) {
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENTER_SETTING, 0, 1);
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    }
}

int Manager2::AnnounceStart(int) {
    if (IsHost() == 1) {
        RemoveLeftPlayers();
        PlayerInfo* player = GetMyPlayerInfo();
        if (!AreAllAnswered(0, 0)) {
            return 0;
        }
        player->mLobbyState = PlayerInfo::LOBBY_STARTS;
        SendLobbyData(player, 2);
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    }
    return 1;
}

// Chooses the characters of the players that left it open.
inline void Manager2::ChooseRandomCharas() {
    for (int i = 0; i < gNetManager->GetMemberNum(); i++) {
        PlayerInfo* player = FindPlayerById(gNetManager->GetMemberId(i));
        if (player != 0 && player->mValid == 1 && player->mSetting.mChara == -1) {
            ChooseComChara(player->mId, 0);
        }
    }
}

int Manager2::PrepareTeams() {
    if (IsHost() == 1) {
        RemoveLeftPlayers();
        PlayerInfo* own = GetMyPlayerInfo();
        for (int i = 0; i < mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            player->mPrevFlags = player->mFlags;
            player->mPrevChara = player->mSetting.mChara;
        }
        ShuffleTeams();
        ChooseRandomCharas();
        AddComPlayers();
        SendLobbyData(own, 2);
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    }
    return 1;
}

inline bool HasBothTeams() {
    int teamNum[3];
    CountTeams(teamNum);
    if (teamNum[1] == 0 || teamNum[2] == 0) {
        return false;
    }
    return true;
}

int Manager2::StartGame(int menuMode) {
    if (IsHost() == 1) {
        if (menuMode != 2 && menuMode != 3 && !HasBothTeams()) {
            return 0;
        }
        GetMyPlayerInfo();
        if (!AreAllAnswered(0, 0)) {
            return 0;
        }
        gNetManager->StartGame(0);
    }
    return 1;
}

// Whether all other players have answered, and how many.
int Manager2::AreAllAnswered(int* num, unsigned char* found) {
    if (!IsHost()) {
        return 0;
    }
    PlayerInfo* own = GetMyPlayerInfo();
    if (own == 0) {
        return 0;
    }
    bool any = false;
    bool result = true;
    int count = 0;
    int consoleNum = gNetManager->GetMemberNum();
    for (int i = 0; i < consoleNum; i++) {
        int id = gNetManager->GetMemberId(i);
        if (own->mId != id) {
            PlayerInfo* player = FindPlayerById(id);
            if (player != 0) {
                any = true;
                int answered = own->mAnsweredMask & (1 << player->mId);
                if (answered == 0) {
                    result = false;
                }
                if (answered != 0) {
                    count++;
                }
            }
        }
    }
    if (num != 0) {
        *num = count;
    }
    if (found != 0) {
        *found = any;
    }
    if (result == true && count + 1 != gNetManager->GetMemberNum()) {
        result = false;
    }
    return result;
}

// Creates the game and the characters of the other players.
int Manager2::CreateGameTask() {
    mGameTask = static_cast<GameTask*>(GameTask::SetTask(this, sStageOptions[mGameMode][mRule.mPlayStage]));
    mGameTask->SetBattleState(GameTask::BATTLE_RUNNING);
    mGameTask->SetEnableTension(false);
    mGameTask->SetLocalFlag(252, mRule.mRandom % 10);
    mGameTask->SetLocalFlag(253, mRule.mRandom / 10 % 10);
    mGameTask->SetLocalFlag(254, mRule.mRandom / 100 % 10);
    mGameTask->SetLocalFlag(255, 0);
    SetConfig::instance_->mEventUI.mShowTutorial = 0;
    mUnk60C = 0;
    ClearResult();
    D2AMpMenuResult::CreateInstance(this);
    D2AMpMenuResult::instance_->SetTaskPause(1);
    mHostId = gNetManager->GetHostId();
    mMustSetLevels = 1;
    mRaidHelpPending = 1;
    mIsLastMinuteBgm = 0;
    for (int i = 0; i < 8; i++) {
        if (mSlotIds[i] != 0 && FindPlayerById(mSlotIds[i] & 0xF) != 0) {
            for (int j = 0; j < (int)mPlayers.size(); j++) {
                PlayerInfo* player = GetPlayer(j);
                if (!player->mValid) {
                    player->mValid = 1;
                    player->mId = mSlotIds[i];
                    player->mSetting.mChara = (signed char)mSlotCharas[i];
                    player->mTeam = instance_->GetSlotTeam(mSlotIds[i]);
                    player->mLevel = mGameMode == GAME_MODE_RAID ? 80 : 60;
                    break;
                }
            }
        }
    }
    PlayerInfo* own = GetMyPlayerInfo();
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (player->mValid == 1) {
            player->mScore.SetScore(0);
            player->mDefeatNum = 0;
            player->mDeathNum = 0;
            player->mReady = 0;
            player->mLoaded = 0;
            player->mPlayEnd = 0;
            player->mUnk0D0_00002000 = 0;
            player->mIsEndPhase = 0;
            if (player != own && player->mChara == 0) {
                mSetupPlayer = player;
                player->mChara = Chara<EnemyTask>::SetTask(instance_, 700000 + player->mSetting.mChara);
                if (player->mTeam == 0) {
                    return 0;
                }
                if (mGameMode == GAME_MODE_TEAM) {
                    if (player->mTeam == own->mTeam) {
                        player->mChara->SetType(CharaTask::TYPE_FRIEND);
                    } else {
                        player->mChara->SetType(CharaTask::TYPE_ENEMY);
                    }
                } else if (mGameMode == GAME_MODE_PLAYER) {
                    player->mChara->SetType(CharaTask::TYPE_ENEMY);
                } else {
                    player->mChara->SetType(CharaTask::TYPE_FRIEND);
                }
                if (player->mChara == 0) {
                    return 0;
                }
                if (IsComPlayerIndex(i) == 1) {
                    ((BattleCharaTask*)player->mChara)->SetIsComPlayer(1);
                    if ((player->mId & 0xF) == gNetManager->GetMyId()) {
                        player->mChara->SetControlMode(CharaTask::CONTROL_MODE_AI);
                        player->mChara->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
                        player->mChara->ResetStrategyAi(0, atn::constant::VEC3_ZERO, 0.0f);
                        player->mChara->ClearAiAction(0, 1, 1, 1);
                        player->mChara->mRemote = 0;
                    }
                }
            }
        }
    }
    mSetupPlayer = GetMyPlayerInfo();
    Popup::SetTask(this);
    Popup::instance_->SetTaskPause(1);
    mMs001eEfp.LoadRequest(sMs001eEfpFile);
    mMw003fEff.LoadRequest(sMw003fEffFile);
    int em001Num = 0;
    int em102Num = 0;
    int em002Num = 0;
    int em003Num = 0;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (player->mValid == 1) {
            switch (player->mSetting.mChara) {
            case 11:
            case 12:
            case 13:
                em001Num++;
                break;
            case 14:
            case 15:
            case 16:
                em102Num++;
                break;
            case 19:
            case 20:
                em002Num++;
                break;
            case 23:
                em003Num++;
                break;
            }
        }
    }
    if (em001Num > 0) {
        atn::SE::LoadBank("GROUP_MP_EM001");
    }
    if (em102Num > 0) {
        atn::SE::LoadBank("GROUP_MP_EM102");
    }
    if (em002Num > 0) {
        atn::SE::LoadBank("GROUP_MP_EM002");
    }
    if (em003Num > 0) {
        atn::SE::LoadBank("GROUP_MP_EM003");
    }
    return 1;
}

// Deletes the game and the characters.
void Manager2::DeleteGameTask(bool initSlots) {
    if (mGameTask != 0) {
        mGameTask->DeleteTask();
        mGameTask = 0;
        mEntries.clear();
        PlayerInfo* own = GetMyPlayerInfo();
        if (own != 0) {
            own->mChara = 0;
        }
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = GetPlayer(i);
            if (player->mChara != 0) {
                player->mChara->DeleteTask();
                player->mChara = 0;
                if (IsComPlayerIndex(i) == 1) {
                    player->mValid = 0;
                    player->mTeam = 0;
                }
            }
        }
    }
    if (Popup::instance_ != 0) {
        Popup::instance_->DeleteTask();
    }
    mMs001eEfp.Destroy();
    mMw003fEff.Destroy();
    if (initSlots == true) {
        InitSlots();
    }
    atn::SE::ReleaseBank("GROUP_MP_EM001");
    atn::SE::ReleaseBank("GROUP_MP_EM102");
    atn::SE::ReleaseBank("GROUP_MP_EM002");
    atn::SE::ReleaseBank("GROUP_MP_EM003");
}

void Manager2::InitSlots() {
    memset(mSlotIds, 0, sizeof(mSlotIds));
    memset(mSlotCharas, PLAYER_ID_NONE, sizeof(mSlotCharas));
    for (int i = 0; i < instance_->GetPlayerNum(); i++) {
        PlayerInfo* player = instance_->GetPlayer(i);
        player->mSetting.mChara = 0;
        player->mId = PLAYER_ID_NONE;
        player->mValid = 0;
        player->mUnk0D0_20000000 = 0;
        player->mPlayEnd = 1;
        player->mTeam = 0;
        player->mLobbyState = PlayerInfo::LOBBY_NONE;
        player->mMapVote = 15;
        player->mIsOwn = 0;
        player->mProtectionTime = -1;
        player->mProtectionFlags = 0;
        if (player->mChara != 0) {
            player->mChara->GetStatus()->mLife = 0;
        }
    }
}

// Whether something is still loading.
int Manager2::IsGameTaskLoading() {
    if (mGameTask->IsQueriedTask() && !mMs001eEfp.IsLoading() && !mMw003fEff.IsLoading()) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            if (mPlayers[i].mChara != 0 && !mPlayers[i].mChara->IsQueriedTask()) {
                return 1;
            }
        }
        return 0;
    }
    return 1;
}

struct CompareResult {
    bool operator()(const PlayerInfo& a, const PlayerInfo& b) const { return a.mSortScore > b.mSortScore; }
};

// Makes the list of the result, the best player first.
void Manager2::StoreResult() {
    mResult.mPlayers.clear();
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (player->mValid == 1) {
            mResult.mPlayers.push_back(*player);
        }
    }
    if (mGameMode != GAME_MODE_RAID) {
        for (int i = 0; i < (int)mResult.mPlayers.size(); i++) {
            mResult.mPlayers[i].mSortScore = mResult.mPlayers[i].mScore.GetScore();
        }
        if (mGameMode == GAME_MODE_TEAM) {
            unsigned int team = GetWinnerTeam();
            for (int i = 0; i < (int)mResult.mPlayers.size(); i++) {
                PlayerInfo& player = mResult.mPlayers[i];
                if (player.mTeam == team) {
                    player.mSortScore += 1000;
                }
            }
        }
        std::sort(mResult.mPlayers.begin(), mResult.mPlayers.end(), CompareResult());
    }
}

// Works out the experience and the item for the own player.
void Manager2::MakeResult() {
    StoreResult();
    PlayerInfo* player = GetMyPlayerInfo();
    int place = GetPlace(player);
    if (place == GetLastPlace() && mGameMode != GAME_MODE_RAID) {
        place = 5;
    }
    int result;
    if (mGameMode == GAME_MODE_PLAYER) {
        if (place == 0) {
            result = MatchResult::OUTCOME_WIN;
        } else if (GetLastPlace() != 0) {
            result = MatchResult::OUTCOME_LOSE;
        } else {
            result = MatchResult::OUTCOME_DRAW;
        }
    } else if (mGameMode == GAME_MODE_TEAM) {
        if (GetWinnerTeam() != 3) {
            if (player->mTeam == GetWinnerTeam()) {
                result = MatchResult::OUTCOME_WIN;
            } else {
                result = MatchResult::OUTCOME_LOSE;
            }
        } else {
            result = MatchResult::OUTCOME_DRAW;
        }
    } else {
        result = place == 0 ? 3 : 4;  // OUTCOME_CLEAR or OUTCOME_FAILED
    }
    atn::net::UserData* list = gNetManager->GetUserData();
    mResult.mOutcome = result;
    mResult.mRank = place;
    mResult.mPlaceKind = CalcPlaceKind(player);
    mResult.mExp = mSettingTable.GetPoint(mGameMode, mRule.mStage, mResult.mPlaceKind);
    mResult.mTotalExp = list->mSetting.mExp + mResult.mExp;
    mResult.mIsRankUp = mSettingTable.IsRankChanged(list->mSetting.mExp, mResult.mTotalExp);
    if (mResult.mIsRankUp != 0) {
        const SettingTable::Rank* rank = mSettingTable.FindRankByPoint(mResult.mTotalExp);
        mResult.mRankItemId = rank->mItemId;
        mResult.mRankItemNum = rank->mItemNum;
    }
    mResult.mRankData = mSettingTable.FindRankByPoint(mResult.mTotalExp);
    int max = mSettingTable.LimitPoint(mResult.mTotalExp);
    if (mResult.mTotalExp > max) {
        int over = mResult.mTotalExp - max;
        mResult.mTotalExp = max;
        mResult.mExp -= over;
    }
    list->mSetting.mExp += mResult.mExp;
    list->SetExp(list->mSetting.mExp);
    gNetManager->GetUserData()->UpdateCheckSum();
    SaveUserList(list, atn::net::UserData::SAVE_SIZE);
    mResult.mItemId = mItemTable.ChooseItem(mGameMode, mRule.mPlayStage, place);
    mResult.mItemNum = 1;
    if (db::IsWeaponItemId(mResult.mItemId) || db::IsArmorItemId(mResult.mItemId)) {
        // Ten of the same piece of equipment are enough.
        if (mSaveLoad->GetSaveData() != 0 &&
            mSaveLoad->GetSaveData()->GetInventoryInfo()->GetItemNumAll(mResult.mItemId) >= 10) {
            switch (mResult.mItemId) {
            case ITEM_DULL_SWORD_TRUE:
                mResult.mItemId = ITEM_DIAMOND;
                break;
            case ITEM_DULL_SWORD_DIAMOND:
                mResult.mItemId = ITEM_FUR;
                break;
            case ITEM_DULL_SWORD_GOLD:
                mResult.mItemId = ITEM_SILK;
                break;
            case ITEM_DULL_SWORD_SILVER:
                mResult.mItemId = ITEM_IRON;
                break;
            case ITEM_DULL_SWORD_COPPER:
                mResult.mItemId = ITEM_COPPER;
                break;
            default:
                mResult.mItemId = ITEM_COPPER;
                break;
            }
        }
    }
    mResultConsoles.resize(PLAYER_MAX);
    for (int i = 0; i < mResultConsoles.size(); i++) {
        mResultConsoles[i] = gNetManager->GetPlayerData(i);
    }
    atn::net::Packet<ResultItemData> packet(MESSAGE_PLAYER_RESULT_ITEM_ID);
    ResultItemData* data = packet.GetData();
    data->mId = player->mId;
    data->mItem = mResult.mItemId;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_RESULT_ITEM_ID, data, 1);
    ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
}

// Gives the item of the result to the player.
void Manager2::GiveResultItem() {
    if (mResult.mItemId > 0 && db::GetItem(mResult.mItemId) != 0) {
        if (mSaveLoad->GetSaveData() != 0) {
            if (mSaveLoad->GetSaveData()->GetInventoryInfo()->AddItem(mResult.mItemId, mResult.mItemNum)) {
                mSaveLoad->WriteSaveData();
            }
        }
    }
}

int Manager2::GetSavedChapterNo() {
    bool loaded = mSaveLoad != 0 && mSaveLoad->GetSaveData() != 0;
    if (loaded) {
        return mSaveLoad->GetSaveData()->mMap.mChapterNo;
    }
    return 0x19640;
}

int Manager2::CalcPlaceKind(const PlayerInfo* player) {
    int result;
    if (mGameMode == GAME_MODE_PLAYER) {
        if (mResult.mOutcome == MatchResult::OUTCOME_WIN) {
            result = 0;
        } else if (mResult.mOutcome == MatchResult::OUTCOME_LOSE && mResult.mRank == 5 && GetLastPlace() != 0) {
            result = 2;
        } else {
            result = 1;
        }
    } else if (mGameMode == GAME_MODE_TEAM) {
        if (mResult.mOutcome == MatchResult::OUTCOME_WIN) {
            result = 0;
        } else if (mResult.mOutcome == MatchResult::OUTCOME_LOSE) {
            result = 2;
        } else {
            result = 1;
        }
    } else {
        result = mResult.mOutcome == MatchResult::OUTCOME_CLEAR ? 0 : 2;
    }
    return result;
}

int Manager2::GetPlace(const PlayerInfo* player) {
    int result = 0;
    if (mGameMode != GAME_MODE_RAID) {
        if (mGameMode != GAME_MODE_TEAM || GetWinnerTeam() != 3) {
            int place = 0;
            int same = 0;
            for (int i = 0; i < (int)mResult.mPlayers.size(); i++) {
                const PlayerInfo& other = mResult.mPlayers[i];
                if (i > 0 && other.mSortScore != mResult.mPlayers[i - 1].mSortScore) {
                    place += same;
                    same = 0;
                }
                if (other.mChara == player->mChara) {
                    result = place;
                }
                same++;
            }
        }
    } else {
        result = mResult.mResult != MatchResult::RESULT_RAID_WON;
    }
    return result;
}

// Place of the last player.
int Manager2::GetLastPlace() {
    if (mResult.mPlayers.size() != 0) {
        return GetPlace(&mResult.mPlayers[mResult.mPlayers.size() - 1]);
    }
    return -1;
}

int Manager2::GetWinnerTeam() const {
    if (mGameMode != GAME_MODE_PLAYER) {
        if (mGameMode == GAME_MODE_TEAM) {
            int scores[3];
            for (int i = 0; i < 3; i++) {
                scores[i] = GetTeamScore(i);
            }
            int best = -1;
            int team = TEAM_NONE;
            for (int i = 1; i < 3; i++) {
                if (scores[i] > best) {
                    team = i;
                    best = scores[i];
                }
            }
            if (team != TEAM_NONE && scores[TEAM_RED] != scores[TEAM_BLUE]) {
                return team;
            }
        } else {
            return mResult.mResult == MatchResult::RESULT_RAID_WON ? 2 : 1;
        }
    }
    return TEAM_NONE;
}

// Experience that a player gets.
int Manager2::GetGainedExp(const PlayerInfo* player) {
    if (player != 0 && player->mIsOwn) {
        return mResult.mExp;
    }
    return mSettingTable.GetPoint(mGameMode, mRule.mStage, CalcPlaceKind(player));
}

int Manager2::RequestRanking(int type, bool isFirst) {
    if (gNetManager->GetIsLan() == 1 && gNetManager->GetLanPlayerNum() == 1) {
        return 0;
    }
    if (!Ranking::instance_->CanRequest(type)) {
        return 0;
    }
    Ranking::instance_->Start(gNetManager->GetUserData());
    SetState(isFirst == true ? 35 : 37);
    return 1;
}

void Manager2::EndRanking() {
    Ranking::instance_->End();
    SetState(STATE_MENU);
}

// Shows an explanation, at most two times for each player.
inline void ShowHelp(int helpFlag, int index) {
    const unsigned int once = 1 << (index * 2);
    const unsigned int twice = 2 << (index * 2);
    atn::net::UserData* list = gNetManager->GetUserData();
    if ((list->GetSetting()->mHelpFlags & once) == once && (list->GetSetting()->mHelpFlags & twice) == twice) {
        return;
    }
    if ((list->GetSetting()->mHelpFlags & once) != once) {
        list->GetSetting()->mHelpFlags |= once;
    } else if ((list->GetSetting()->mHelpFlags & twice) != twice) {
        list->GetSetting()->mHelpFlags |= twice;
    }
    if (GameTask::instance_ != 0) {
        SetConfig::instance_->mEventUI.mShowTutorial = 1;
        GameTask::instance_->SetGlobalFlagOnce(helpFlag);
        SetConfig::instance_->mEventUI.mShowTutorial = 0;
    }
}

inline void SendProtection(const PlayerInfo* player, int on) {
    if (player != 0) {
        atn::net::Packet<PlayerFlagData> packet(MESSAGE_PLAYER_BEATABLE);
        PlayerFlagData* data = packet.GetData();
        data->mId = player->mId;
        data->mOn = on;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_BEATABLE, data, 1);
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    }
}

// Characters that have been defeated come back after some time.
void Manager2::UpdateRespawns() {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (!player->mValid) {
            continue;
        }
        if (player != GetMyPlayerInfo() && MP::Manager2::Instance()->IsOwnComPlayer(&mPlayers[i]) != 1) {
            continue;
        }
        if (!player->mChara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) || player->mRespawnTime <= 0) {
            continue;
        }
        int touched = 0;
        if (player->mRespawnTime == MP::Manager2::Instance()->GetRespawnTime()) {
            if (mGameMode != GAME_MODE_RAID && player->mChara != 0 && !GetLifeRule()) {
                player->mChara->GetStatus()->mLife = player->mChara->GetStatus()->mBaseParam.mMaxLife;
            }
            atn::net::Packet<PlayerLifeData> packet(MESSAGE_PLAYER_LIFE);
            packet.GetData()->mId = player->mId;
            packet.GetData()->mDead = 1;
            packet.GetData()->mLife = player->mChara == 0 ? 0 : player->mChara->GetStatus()->mLife;
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_LIFE, packet.GetData(), 1);
            player->mDeathNum++;
            int score = -5;
            if (MP::Manager2::Instance()->IsLastMinute()) {
                score = -10;
            }
            AddScore(player->mChara, score);
            if (mGameMode == GAME_MODE_RAID && mRule.mTimeLimit < 0 && player == GetMyPlayerInfo() &&
                player->mChara != 0 && player->mChara->GetStatus()->mLife <= 0) {
                SetTimeLimit(GetPlayTime() + 120, 1);
                if (GameBgm::instance_ != 0) {
                    GameBgm::instance_->ChangeBgm(1341, 0.7f, 15, 1, 0);
                }
                ShowHelp(432, 0);
            }
        } else if (mGameMode == GAME_MODE_RAID) {
            for (int j = 0; j < (int)mPlayers.size(); j++) {
                PlayerInfo* other = GetPlayer(j);
                if (other->mValid && other != player && other->mChara != 0 &&
                    player->mChara->IsSameSide(other->mChara, 1) &&
                    atn::IsOverlap(player->mChara->GetColliCapsule()->GetShape(),
                                   other->mChara->GetColliCapsule()->GetShape())) {
                    player->mRespawnTime = 0;
                    touched = 1;
                    break;
                }
            }
        }
        if (--player->mRespawnTime <= 0) {
            if (!GetLifeRule() || player->mChara->GetStatus()->mLife > 0) {
                player->mProtectionTime = 150;
                if (player != 0 && player->mChara != 0) {
                    player->mProtectionFlags |= CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE |
                                                CharaParamBase::FLAG_NO_MAGIC_DAMAGE;
                    CharaTask* chara = player->mChara;
                    if (chara != 0) {
                        player->mChara->AddBufferedSkill(db::GetSkill(db::SKILL_ID_ONLINE_INVINCIBLE), 0, 9999, chara,
                                                         0);
                    }
                }
                SendProtection(player, 1);
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
                Battle::ApplyResult result;
                Battle::ApplySkillChara(&result, skill, player->mChara, player->mChara, 0, Battle::gNullFactor, 0, 0);
                player->mChara->StartRevival(10);
                SetStartPosition(player->mChara, 0, touched);
                atn::net::Packet<PlayerLifeData> packet(MESSAGE_PLAYER_LIFE);
                packet.GetData()->mId = player->mId;
                packet.GetData()->mDead = 0;
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_LIFE, packet.GetData(), 1);
            } else if (player->mChara->IsPlayer()) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
                Battle::ApplyResult result;
                EventHookList::GetInstance()->SetEnabled(0);
                Battle::ApplySkillChara(&result, skill, player->mChara, player->mChara, 0, Battle::gNullFactor, 0, 0);
                EventHookList::GetInstance()->SetEnabled(1);
                player->mChara->StartRevival(10);
                player->mChara->SetFlag(CharaTask::CHARA_FLAG_INVINCIBLE);
                player->mChara->RemoveArms(0);
                player->mChara->GetAIData()->mBattleMode = 0;
                player->mChara->SetUntargetable(1);
                mGameTask->EndBirdView(1);
                mGameTask->SetGlobalFlag(GLOBAL_FLAG_WALL_CLING_AND_GIMMICKS_OFF, 1, 0);
                mGameTask->SetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE, 1, 0);
                mGameTask->SetGlobalFlag(GLOBAL_FLAG_ARROW_SET, 7, 0);
                player->mChara->SetTransparent(1);
                Inventory::instance_->AddItem(ITEM_HEAL_ARROW, 99, 0, 0, 0, 1, 1);
                Inventory::instance_->AddItem(ITEM_PRANK_BANANA, 99, 0, 0, 0, 1, 1);
                if (MP::Manager2::Instance()->mPlayStep == 0) {
                    ShowHelp(447, 2);
                }
            }
        }
        if (!GetLifeRule() || player->mChara->GetStatus()->mLife > 0) {
            GetMyPlayerInfo();
        }
    }
}

// One of the comments of the arena.
inline void Manager2::PlayRandomVoice() {
    GameVoice* voice = GameVoice::instance_;
    mCommentVoice =
        voice->Play(sCommentVoices[rand() % (sizeof(sCommentVoices) / sizeof(sCommentVoices[0]))], 1.0f, 0, 1);
}

// Update during a match: looks for the end and shows the score.
void Manager2::UpdatePlay() {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = GetPlayer(i);
        if (player != 0 && player->mProtectionTime > 0) {
            if (--player->mProtectionTime == 0) {
                if (player != 0 && player->mChara != 0) {
                    player->mProtectionFlags &= ~(CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE |
                                                  CharaParamBase::FLAG_NO_MAGIC_DAMAGE);
                    CharaTask* chara = player->mChara;
                    if (chara != 0) {
                        player->mChara->RemoveBufferedSkill(db::GetSkill(db::SKILL_ID_ONLINE_INVINCIBLE), chara);
                    }
                }
                if (player->mValid == 1) {
                    SendProtection(player, 0);
                }
                player->mProtectionTime = -1;
            }
        }
    }
    PlayerInfo* own = GetMyPlayerInfo();
    if (own == 0) {
        return;
    }
    if (IsPlayState() && mPlayStep == 0 && mRule.mScoreLimit != -1) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = GetPlayer(i);
            if (player->mValid == 1 && player->mScore.GetScore() >= mRule.mScoreLimit) {
                mResult.mResult = MatchResult::RESULT_END;
                mPlayStep = 1;
            }
        }
    }
    int time = -1;
    if (IsPlayState() && mPlayStep == 0) {
        if (mRule.mTimeLimit != -1) {
            time = GetRestTime();
            if (time <= 0) {
                time = 0;
                if (!own->mPlayEnd) {
                    mResult.mResult = MatchResult::RESULT_END;
                    mPlayStep = 1;
                    mIsTimeUp = 1;
                }
            }
        }
        if (mGameMode == GAME_MODE_TEAM) {
            int teamNum[3];
            memset(teamNum, 0, sizeof(teamNum));
            for (int i = 0; i < Instance()->GetPlayerNum(); i++) {
                PlayerInfo* player = Instance()->GetPlayer(i);
                if (player->mValid == 1 && player->mChara != 0 && player->mChara->GetStatus()->mLife > 0) {
                    teamNum[player->mTeam]++;
                }
            }
            if (teamNum[2] == 0 || teamNum[1] == 0) {
                mResult.mResult = MatchResult::RESULT_END;
                mPlayStep = 1;
            }
        } else if (mGameMode == GAME_MODE_PLAYER) {
            int num = 0;
            for (int i = 0; i < Instance()->GetPlayerNum(); i++) {
                PlayerInfo* player = Instance()->GetPlayer(i);
                if (player->mValid == 1 && player->mChara != 0 && player->mChara->GetStatus()->mLife > 0) {
                    num++;
                }
            }
            if (num <= 1) {
                mResult.mResult = MatchResult::RESULT_END;
                mPlayStep = 1;
            }
        } else if (mGameMode == GAME_MODE_RAID) {
            int lost = 1;
            int won = 1;
            for (int i = 0; i < (int)mPlayers.size(); i++) {
                PlayerInfo* player = &mPlayers[i];
                if (player->mValid && !IsComPlayer(player)) {
                    CharaTask* chara = player->mChara;
                    if (chara != 0 && !chara->mTransparent) {
                        if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) || !chara->IsControlEnd() ||
                            chara->GetStatus()->mLife > 0) {
                            lost = 0;
                            break;
                        }
                    }
                }
            }
            int phase = GameTask::instance_ != 0 ? GameTask::instance_->GetLocalFlag(251) : 0;
            if (phase == 2) {
                for (int i = 0; i < (int)mEntries.size(); i++) {
                    CharaTask* chara = mEntries[i].mChara;
                    if (chara != 0 && !chara->IsFreezeTask() && chara->IsBoss() == 1) {
                        if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) ||
                            (!chara->GetDeadDone() && (!chara->IsRevivable() || chara->GetStatus()->mLife > 0))) {
                            won = 0;
                            break;
                        }
                    }
                }
            }
            if (lost) {
                mResult.mResult = MatchResult::RESULT_END;
                mPlayStep = 1;
            } else if (won) {
                mResult.mResult = MatchResult::RESULT_RAID_WON;
                mPlayStep = 1;
            }
        }
    }
    if (mGameInfo != 0) {
        D2AMpMenuCockpit::instance_->SetTime(time);
        if (mGameMode != GAME_MODE_RAID && mPlayStep == 0 && mState.GetState() != STATE_PLAY_END) {
            int blueScore = 0;
            int redScore = 0;
            for (int i = 0; i < (int)mPlayers.size(); i++) {
                PlayerInfo* player = GetPlayer(i);
                if (player->mValid == 1) {
                    if (player->mTeam == TEAM_BLUE) {
                        blueScore += player->mScore.GetScore();
                    } else if (player->mTeam == TEAM_RED) {
                        redScore += player->mScore.GetScore();
                    }
                }
            }
            D2AMpMenuCockpit::instance_->SetTeamScore(blueScore, 0);
            D2AMpMenuCockpit::instance_->SetTeamScore(redScore, 1);
        }
    }
    UpdateRespawns();
    UpdateSync();
    if (mGameMode != GAME_MODE_RAID && mPlayStep == 0 && GameVoice::instance_ != 0 &&
        GameVoice::instance_->HasFreeVoice() && !mCommentVoice.IsAttachedSound() && rand() % 90 == 0) {
        PlayRandomVoice();
    }
    if (IsPlayState() && mPlayStep == 0) {
        StoreResult();
    }
    if (mGameMode == GAME_MODE_RAID && mPlayStep == 0 && mRaidHelpPending != 0) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            if (player->mValid && player->mIsOwn != 1 && !IsComPlayer(player) &&
                player->mChara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                ShowHelp(446, 1);
                mRaidHelpPending = 0;
                break;
            }
        }
    }
}

// Sends what is due in this frame and lets the player speak with the cross pad.
void Manager2::UpdateSync() {
    PlayerInfo* player = GetMyPlayerInfo();
    int phase = GameTask::instance_ != 0 ? GameTask::instance_->GetLocalFlag(251) : 0;
    player->mIsEndPhase = phase == 3;
    int schedule = sSendSchedule[mFrame % (sizeof(sSendSchedule) / sizeof(sSendSchedule[0]))];
    if ((schedule & 2) == 2) {
        SendMoveData();
    }
    if ((schedule & 4) == 4) {
        SendCharaData();
    }
    if ((schedule & 8) == 8) {
        SendStatusData();
    }
    if (D2AMpMenuMessageList::instance_ != 0 &&
        D2AMpMenuMessageList::instance_->GetState() == D2AMpMenuMessageList::STATE_END) {
        CharaTask* chara = player->mChara;
        if (chara != 0 && !chara->GetCrouch() && (!chara->GetHide() || !chara->IsHidingAtSide())) {
            int key = -1;
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
                if (SetConfig::instance_->GetController().mInTacviewType == SetConfig::IN_TACVIEW_TYPE_UP) {
                    key = 0;
                }
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
                if (SetConfig::instance_->GetController().mInTacviewType == SetConfig::IN_TACVIEW_TYPE_DOWN) {
                    key = 0;
                }
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
                key = 1;
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
                key = 2;
            }
            if (key >= 0 && key < 5) {
                SayMessage(gNetManager->GetUserData()->GetSetting()->mVoiceNos[key]);
            }
        }
    }
}

typedef atn::static_vector<int, 10> NumberList;

inline int TakeNumber(NumberList& list) {
    if (list.size() != 0) {
        int number = list.back();
        list.pop_back();
        return number;
    }
    return 0;
}

// The host chooses the stage, the start positions and the items and sends them.
void Manager2::DecidePlayRule() {
    mRule.mIsDecided = 1;
    if (mRule.mStage >= GetStageNum(mGameMode)) {
        mRule.mPlayStage = rand() % GetStageNum(mGameMode);
    } else {
        mRule.mPlayStage = mRule.mStage;
    }
    NumberList rest;
    NumberList bluePlaces;
    NumberList redPlaces;
    unsigned int num = 5;
    if (mGameMode != GAME_MODE_TEAM) {
        num = 6;
    }
    for (unsigned int i = 0; i < num; i++) {
        rest.push_back(i);
    }
    for (unsigned int i = 0; i < num; i++) {
        int no = rand() % rest.size();
        bluePlaces.push_back(rest[no]);
        rest.erase(rest.begin() + no);
    }
    for (unsigned int i = 0; i < num; i++) {
        rest.push_back(i);
    }
    for (unsigned int i = 0; i < num; i++) {
        int no = rand() % rest.size();
        redPlaces.push_back(rest[no]);
        rest.erase(rest.begin() + no);
    }
    for (int i = 0; i < 3; i++) {
        mRule.mItemIndices[i] = 0;
        const ItemTable::Group* entry = mItemTable.GetGroup(i);
        if (entry != 0) {
            int sum = 0;
            for (int j = 0; j < 32; j++) {
                if (entry->mItemIds[j] == 0) {
                    break;
                }
                sum += entry->mWeights[j];
            }
            if (sum > 0) {
                int number = rand() % sum;
                for (int j = 0; j < 32; j++) {
                    if (entry->mItemIds[j] == 0) {
                        break;
                    }
                    if (number < entry->mWeights[j]) {
                        mRule.mItemIndices[i] = j;
                        break;
                    }
                    number -= entry->mWeights[j];
                }
            }
        }
    }
    mRule.mRandom = rand();
    int slot = 0;
    for (unsigned int i = 0; i < mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1) {
            if (mPlayers[i].mTeam == TEAM_BLUE) {
                mRule.mStartPoints[i] = TakeNumber(bluePlaces);
            } else {
                mRule.mStartPoints[i] = TakeNumber(redPlaces);
            }
        } else if (mSlotIds[slot] != 0) {
            if (GetSlotTeam(mSlotIds[slot]) == 0 || GetSlotTeam(mSlotIds[slot]) == 2) {
                mRule.mStartPoints[i] = TakeNumber(bluePlaces);
            } else {
                mRule.mStartPoints[i] = TakeNumber(redPlaces);
            }
            slot++;
        }
    }
    atn::net::Packet<RuleData> packet(MESSAGE_RULE_GAMESTART);
    RuleData* data = packet.GetData();
    data->mStage = mRule.mPlayStage;
    data->mTimeLimit = mRule.mTimeLimit;
    data->mScoreLimit = mRule.mScoreLimit;
    memcpy(data->mStartPoints, mRule.mStartPoints, sizeof(mRule.mStartPoints));
    memcpy(data->mItemIndices, mRule.mItemIndices, sizeof(mRule.mItemIndices));
    data->mRandom = mRule.mRandom;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_GAMESTART, data, 1);
}

// Sends the points of life and the score.
void Manager2::SendStatusData() {
    PlayerInfo* own = GetMyPlayerInfo();
    PlayerTask* chara = PlayerManager::Order()->GetLeader();
    {
        atn::net::Packet<StatusData> packet(MESSAGE_PLAYER_SYNC);
        StatusData* data = packet.GetData();
        data->mId = gNetManager->GetMyId();
        data->mHP = chara->GetStatus()->mHP;
        data->mScore = own->mScore.GetScore();
        data->mDefeatNum = own->mDefeatNum;
        data->mDeathNum = own->mDeathNum;
        data->mAlive = !chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD);
        data->mUnk08_40 = own->mUnk0D0_00002000;
        data->mIsEndPhase = own->mIsEndPhase;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_SYNC, data, 0);
    }
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (IsComPlayerIndex(i)) {
            PlayerInfo* player = GetPlayer(i);
            if (player->mValid && (player->mId & 0xF) == gNetManager->GetMyId() && player->mChara != 0 &&
                !player->mChara->IsFreezeTask()) {
                atn::net::Packet<StatusData> packet(MESSAGE_ENEMY_SYNC);
                StatusData* data = packet.GetData();
                data->mId = player->mId;
                data->mHP = player->mChara->GetStatus()->mHP;
                data->mScore = player->mScore.GetScore();
                data->mDefeatNum = player->mDefeatNum;
                data->mDeathNum = player->mDeathNum;
                data->mAlive = !player->mChara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD);
                data->mIsEntry = 0;
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_SYNC, data, 0);
            }
        }
    }
    for (int i = 0; i < (int)mEntries.size(); i++) {
        ListEntry entry = mEntries[i];
        if (entry.mIsLocal && entry.mChara != 0 && (!entry.mChara->IsFreezeTask() || entry.mChara->GetDeadDone())) {
            atn::net::Packet<StatusData> packet(MESSAGE_ENEMY_SYNC);
            StatusData* data = packet.GetData();
            data->mId = i;
            data->mHP = entry.mChara->GetStatus()->mHP;
            data->mAlive = !entry.mChara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD);
            data->mIsEntry = 1;
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_SYNC, data, 0);
        }
    }
}

// Sends the state of the characters.
void Manager2::SendCharaData() {
    GetMyPlayerInfo();
    PlayerTask* chara = PlayerManager::Order()->GetLeader();
    {
        atn::net::Packet<CharaData> packet(MESSAGE_PLAYER_STATUS);
        CharaData* data = packet.GetData();
        data->mId = gNetManager->GetMyId();
        MakeCharaPacket(&data->mChara, chara);
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_STATUS, data, 0);
    }
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (IsComPlayerIndex(i)) {
            PlayerInfo* player = GetPlayer(i);
            if (player->mValid && (player->mId & 0xF) == gNetManager->GetMyId() && player->mChara != 0 &&
                !player->mChara->IsFreezeTask()) {
                atn::net::Packet<CharaData> packet(MESSAGE_ENEMY_STATUS);
                CharaData* data = packet.GetData();
                data->mId = player->mId;
                MakeCharaPacket(&data->mChara, player->mChara);
                data->mChara.mIsEntry = 0;
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_STATUS, data, 0);
            }
        }
    }
    for (int i = 0; i < (int)mEntries.size(); i++) {
        ListEntry* entry = &mEntries[i];
        if (!entry->mIsLocal) {
            continue;
        }
        BattleCharaTask* chara = (BattleCharaTask*)entry->mChara;
        if (chara == 0) {
            continue;
        }
        if (chara->IsFreezeTask() && !chara->GetDeadDone()) {
            continue;
        }
        switch (chara->GetSpecialType()) {
        case SpecialEnemyBase::TYPE_EM203_RED_MP:
        case SpecialEnemyBase::TYPE_EM204_BIG:
        case SpecialEnemyBase::TYPE_EM204_MP:
        case SpecialEnemyBase::TYPE_EM205:
        case SpecialEnemyBase::TYPE_EM206_MP:
        case SpecialEnemyBase::TYPE_EM302_MP:
        case SpecialEnemyBase::TYPE_EM303_MP:
        case SpecialEnemyBase::TYPE_EM305_MP:
        case SpecialEnemyBase::TYPE_EM306:
        case SpecialEnemyBase::TYPE_EM309_SIMPLE: {
            atn::net::Packet<EnemyData> packet(MESSAGE_ENEMY_STATUS_SP);
            EnemyData* data = packet.GetData();
            data->mId = i;
            MakeCharaPacket(&data->mChara, entry->mChara);
            data->mChara.mIsEntry = 1;
            SpecialEnemyBase* special = (SpecialEnemyBase*)chara;
            // Its layout depends on the enemy, so func_enemy_status_sp cannot convert it.
            ALIGN(8) char state[sizeof(data->mSync)] = {};
            special->GetSyncState((SpecialEnemyBase::SyncState*)state);
            atn::net::ToWire(special->GetSyncLayout(), data->mSync, state);
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_STATUS_SP, data, 0);
            break;
        }
        default: {
            atn::net::Packet<CharaData> packet(MESSAGE_ENEMY_STATUS);
            CharaData* data = packet.GetData();
            data->mId = i;
            MakeCharaPacket(&data->mChara, entry->mChara);
            data->mChara.mIsEntry = 1;
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_STATUS, data, 0);
            break;
        }
        }
    }
}

// Sends the positions and the motions.
void Manager2::SendMoveData() {
    GetMyPlayerInfo();
    PlayerTask* chara = PlayerManager::Order()->GetLeader();
    int set = GetMainMotionSet(chara->GetModel());
    if (chara->GetModel()->GetMotionNo(set) >= 0) {
        atn::net::Packet<PlayerMoveData> packet(MESSAGE_PLAYER_UPDATE_LOC_MOT1);
        PlayerMoveData* data = packet.GetData();
        data->mPosition = chara->GetPosition();
        data->mMove = chara->GetPrevPositions(0) - chara->GetPrevPositions(1);
        if (chara->GetHide() && chara->GetHideFrame() < 3) {
            data->mMove *= 0.1f;
        }
        data->mAngle = chara->GetRotation().y;
        data->mTurn = atn::NormalizeAngle(chara->GetPrevRotationsY(0) - chara->GetPrevRotationsY(1));
        atn::Vector3 position = chara->GetModel()->GetMotionBuffers()[chara->GetReferenceNodeNo()].mTranslation;
        position.z -= chara->GetWallPushBack();
        data->mReferenceTranslation = position;
        data->mAimDirection = chara->GetAimDirection();
        MakeMotionPacket(&data->mMotion, chara->GetModel(), set);
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_UPDATE_LOC_MOT1, data, 0);
    }
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (!IsComPlayerIndex(i)) {
            continue;
        }
        PlayerInfo* player = GetPlayer(i);
        if (!player->mValid || (player->mId & 0xF) != ManagerMP::Instance()->GetMyId() || player->mChara == 0 ||
            player->mChara->IsFreezeTask()) {
            continue;
        }
        int set = GetMainMotionSet(player->mChara->GetModel());
        if (player->mChara->GetModel()->GetMotionNo(set) < 0) {
            continue;
        }
        atn::net::Packet<CharaMoveData> packet(MESSAGE_ENEMY_UPDATE_LOC_MOT1);
        CharaMoveData* data = packet.GetData();
        data->mPosition = player->mChara->GetPosition();
        data->mMove = player->mChara->GetPrevPositions(0) - player->mChara->GetPrevPositions(1);
        if (player->mChara->GetHide() && player->mChara->GetHideFrame() < 3) {
            data->mMove *= 0.1f;
        }
        data->mAngle = player->mChara->GetRotation().y;
        data->mTurn = atn::NormalizeAngle(player->mChara->GetPrevRotationsY(0) - player->mChara->GetPrevRotationsY(1));
        atn::Vector3 position =
            player->mChara->GetModel()->GetMotionBuffers()[player->mChara->GetReferenceNodeNo()].mTranslation;
        position.z -= player->mChara->GetWallPushBack();
        data->mReferenceTranslation = position;
        data->mAimDirection = player->mChara->GetAimDirection();
        MakeMotionPacket(&data->mMotion, player->mChara->GetModel(), set);
        data->mId = player->mId;
        data->mIsEntry = 0;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_UPDATE_LOC_MOT1, data, 0);
    }
    for (int i = 0; i < (int)mEntries.size(); i++) {
        ListEntry entry = mEntries[i];
        if (!entry.mIsLocal || entry.mChara == 0) {
            continue;
        }
        if (entry.mChara->IsFreezeTask() && !entry.mChara->GetDeadDone()) {
            continue;
        }
        int set = GetMainMotionSet(entry.mChara->GetModel());
        if (entry.mChara->GetModel()->GetMotionNo(set) < 0) {
            continue;
        }
        atn::net::Packet<CharaMoveData> packet(MESSAGE_ENEMY_UPDATE_LOC_MOT1);
        CharaMoveData* data = packet.GetData();
        data->mPosition = entry.mChara->GetPosition();
        data->mMove = entry.mChara->GetPrevPositions(0) - entry.mChara->GetPrevPositions(1);
        if (entry.mChara->GetHide() && entry.mChara->GetHideFrame() < 3) {
            data->mMove *= 0.1f;
        }
        data->mAngle = entry.mChara->GetRotation().y;
        data->mTurn = atn::NormalizeAngle(entry.mChara->GetPrevRotationsY(0) - entry.mChara->GetPrevRotationsY(1));
        atn::Vector3 position =
            entry.mChara->GetModel()->GetMotionBuffers()[entry.mChara->GetReferenceNodeNo()].mTranslation;
        position.z -= entry.mChara->GetWallPushBack();
        data->mReferenceTranslation = position;
        data->mAimDirection = entry.mChara->GetAimDirection();
        MakeMotionPacket(&data->mMotion, entry.mChara->GetModel(), set);
        data->mId = i;
        data->mIsEntry = 1;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_UPDATE_LOC_MOT1, data, 0);
    }
}

// Says one of the sentences that the player has chosen.
int Manager2::SayMessage(int no) {
    if (no < 0 || 10 <= no) {
        return 0;
    }
    if (atn::AudioDevice::Order() == 0 || GameVoice::instance_ == 0) {
        return 0;
    }
    if (mMessageVoice.IsAttachedSound()) {
        return 0;
    }
    if (!GameVoice::instance_->HasFreeVoice()) {
        return 0;
    }
    const atn::net::MessageSlot* voice =
        &gNetManager->GetUserData()->GetSetting()->mMessages[gMessagePage * 10 + no];
    int chara = voice->mCategory;
    int textNo = voice->mIndex;
    PlayMessage* text = mMessages.Get(chara, textNo);
    if (chara == 20) {
        // The same sentence of the own character.
        // Voices of the characters, by the number of the character.
        const int table[26] = {
            0, 2, 3, 4, 6, 5, 1, 8, 7, 9, 14, 17, 17, 17, 16, 16, 16, 11, 12, 18, 18, 0, 13, 19, 0, 0};
        PlayerInfo* player = GetMyPlayerInfo();
        if (player != 0) {
            PlayMessage* found = 0;
            chara = table[player->mSetting.mChara];
            for (unsigned int i = 0; i < mMessages.GetCount(chara); i++) {
                PlayMessage* other = mMessages.Get(chara, i);
                if (other != 0 && other->mInfo.mSentenceId == text->mInfo.mSentenceId) {
                    found = other;
                    textNo = i;
                    break;
                }
            }
            text = found;
        }
    }
    if (text == 0) {
        return 0;
    }
    mMessageVoice = GameVoice::instance_->Play(text->mSound, 1.0f, 0, 1);
    PlayerInfo* own = GetMyPlayerInfo();
    if (own == 0) {
        return 1;
    }
    {
        atn::net::Packet<VoiceData> packet(MESSAGE_PLAY_MESSAGE);
        VoiceData* data = packet.GetData();
        data->mVoice = text->mSound;
        data->mStartOffset = 0;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAY_MESSAGE, data, 0);
    }
    ShowMessage(GetMyPlayerInfo(), chara, textNo);
    atn::net::Packet<VoiceNoData> packet(MESSAGE_CHAT);
    VoiceNoData* data = packet.GetData();
    data->mChara = chara;
    data->mNo = textNo;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_CHAT, data, 0);
    return 1;
}

// Says one of the texts of the menu.
int Manager2::SayMenuText(int no) {
    if (!ShowMessage(GetMyPlayerInfo(), 0xFFFF, no)) {
        return 0;
    }
    atn::net::Packet<VoiceNoData> packet(MESSAGE_CHAT);
    VoiceNoData* data = packet.GetData();
    data->mChara = 0xFFFF;
    data->mNo = no;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_CHAT, data, 0);
    return 1;
}

// Tells all players who has defeated whom.
int Manager2::NotifyDefeat(const CharaTask* attacker, const CharaTask* target) {
    unsigned short type = 0;
    unsigned short ids = 0;
    if (FindPlayerByChara(attacker) != 0) {
        PlayerInfo* player = FindPlayerByChara(attacker);
        if (FindPlayerByChara(target) != 0) {
            PlayerInfo* other = FindPlayerByChara(target);
            if (other->mIsOwn == 1 || IsOwnComPlayer(other)) {
                type = 22;
                ids = player->mId << 8 | other->mId;
            }
        } else if (FindEntryByChara(target) != 0) {
            if (FindEntryByChara(target)->mIsLocal == 1) {
                ids = player->mId << 8 | GetEntryIndex(target);
                type = 23;
            }
        }
    } else if (FindEntryByChara(attacker) != 0) {
        FindEntryByChara(attacker);
        if (FindPlayerByChara(target) != 0) {
            PlayerInfo* other = FindPlayerByChara(target);
            if (other->mIsOwn == 1 || IsOwnComPlayer(other)) {
                ids = GetEntryIndex(attacker) << 8 | other->mId;
                type = 24;
            }
        } else {
            FindEntryByChara(target);
        }
    }
    if (type != 0) {
        ShowMessage(instance_->GetMyPlayerInfo(), type, ids);
        atn::net::Packet<VoiceNoData> packet(MESSAGE_CHAT);
        VoiceNoData* data = packet.GetData();
        data->mChara = type;
        data->mNo = ids;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_CHAT, data, 0);
        return 1;
    }
    return 0;
}

// Drops the players whose console has left, and takes back the balls and the items they held.
void Manager2::RemoveLeftPlayers() {
    bool left = false;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = &mPlayers[i];
        unsigned char id = IsComPlayerIndex(i) == 1 ? player->mId & 0xF : player->mId;
        const atn::net::Manager::Player* console = ManagerMP::Instance()->GetPlayer(id);
        if (console == 0 || console->mConnected == 0) {
            if (player->mValid == 1) {
                player->Clear();
                player->mLobbyState = PlayerInfo::LOBBY_NONE;
                left = true;
            }
            if (player->mChara != 0 && player->mChara->IsQueriedTask()) {
                if (!player->mChara->IsFreezeTask()) {
                    player->mChara->Deactivate();
                }
                if (IsHost()) {
                    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                         gimmick = gimmick->GetNext()) {
                        if (gimmick->GetKind() == GimmickCommon::KIND_CANNONBALL) {
                            gmk::Cannonball* ball = (gmk::Cannonball*)gimmick;
                            if (i == ball->GetUserPlayerId()) {
                                gmk::ScriptParam param;
                                param.mState = 3;
                                param.mChara = player->mChara;
                                param.mValue1 = 0;
                                param.mPosition = ball->GetPosition();
                                param.mPosition.y += 2.0f;
                                param.mIsRemote = 1;
                                ball->SetUserPlayerId(0xFF);
                                int enabled = EventHookList::GetInstance()->GetEnabled();
                                EventHookList::GetInstance()->SetEnabled(1);
                                ball->ScriptTrigger(&param);
                                EventHookList::GetInstance()->SetEnabled(enabled);
                            }
                        } else if (gimmick->GetKind() == GimmickCommon::KIND_ITEM) {
                            gmk::Item* item = (gmk::Item*)gimmick;
                            if (item->GetDropItem() != 0 && i == item->GetDropItem()->mOwnerPlayerId) {
                                int enabled = EventHookList::GetInstance()->GetEnabled();
                                EventHookList::GetInstance()->SetEnabled(1);
                                gmk::ScriptParam dropParam(6);
                                item->GetDropItem()->ScriptTrigger(&dropParam);
                                item->GetDropItem()->mOwnerPlayerId = 0xFF;
                                gmk::ScriptParam param(1);
                                item->ScriptTrigger(&param);
                                item->SetupDropItem();
                                EventHookList::GetInstance()->SetEnabled(enabled);
                            }
                        }
                    }
                }
            }
        } else {
            player->mValid = 1;
        }
    }
    if (IsPlayState() && mPlayStep == 0) {
        unsigned char host = gNetManager->GetHostId();
        if (host != mHostId) {
            for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
                 gimmick = gimmick->GetNext()) {
                if (gimmick->GetKind() == GimmickCommon::KIND_CANNONBALL) {
                    gmk::Cannonball* ball = (gmk::Cannonball*)gimmick;
                    if (ball->GetUserPlayerId() != 0xFF &&
                        (ball->GetState() == gmk::Cannonball::STATE_SET ||
                         ball->GetState() == gmk::Cannonball::STATE_ON_GROUND)) {
                        gmk::ScriptParam param;
                        param.mState = 3;
                        param.mChara = 0;
                        param.mValue1 = 0;
                        param.mPosition = ball->GetPosition();
                        param.mPosition.y += 2.0f;
                        param.mIsRemote = 1;
                        ball->SetUserPlayerId(0xFF);
                        int enabled = EventHookList::GetInstance()->GetEnabled();
                        EventHookList::GetInstance()->SetEnabled(1);
                        ball->ScriptTrigger(&param);
                        EventHookList::GetInstance()->SetEnabled(enabled);
                    }
                } else if (gimmick->GetKind() == GimmickCommon::KIND_ITEM) {
                    gmk::Item* item = (gmk::Item*)gimmick;
                    item->SetupDropItem();
                    if (item->GetDropItem() != 0 && item->GetDropItem()->mOwnerPlayerId != 0xFF &&
                        item->GetState() == 2 && item->GetDropItem()->GetState() >= 5) {
                        int enabled = EventHookList::GetInstance()->GetEnabled();
                        EventHookList::GetInstance()->SetEnabled(1);
                        gmk::ScriptParam dropParam(6);
                        item->GetDropItem()->ScriptTrigger(&dropParam);
                        item->GetDropItem()->mOwnerPlayerId = 0xFF;
                        gmk::ScriptParam param(1);
                        item->ScriptTrigger(&param);
                        EventHookList::GetInstance()->SetEnabled(enabled);
                    }
                }
            }
        }
        mHostId = host;
    }
    if (left) {
        if (mState.GetState() == STATE_LOBBY && mGameMode == GAME_MODE_TEAM &&
            gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_ANYBODY &&
            D2AMpMenuLobby::instance_ != 0 &&
            D2AMpMenuLobby::instance_->GetState() < D2AMpMenuLobby::STATE_CHOOSE_MAP) {
            for (int i = 0; i < (int)mPlayers.size(); i++) {
                PlayerInfo* player = &mPlayers[i];
                if (player->mValid) {
                    player->mTeam = 0;
                }
            }
        }
        if (IsPlayState() && mPlayStep == 0) {
            AssignEnemies();
        }
    }
}

// Shares the enemies out among the consoles: each console moves every n-th enemy.
void Manager2::AssignEnemies() {
    int own = gNetManager->GetMemberIndex(gNetManager->GetMyId());
    int consoleNum = gNetManager->GetMemberNum();
    if (consoleNum < 1) {
        // The room has just been left. PowerPC does not mind a division by 0, other processors do.
        consoleNum = 1;
        own = 0;
    }
    int num = 0;
    mEntries.clear();
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (FindPlayerByChara(enemy) != 0) {
            continue;
        }
        // The characters of the players.
        int charaId = enemy->GetCharaId();
        if (db::CHARA_ID_MP_ELZA <= charaId && charaId < db::CHARA_ID_MP_END) {
            continue;
        }
        int mine = num++ % consoleNum == own;
        ListEntry entry;
        entry.mChara = enemy;
        entry.mIsLocal = mine != 0;
        mEntries.push_back(entry);
        if (enemy->IsDead() && enemy->IsBoss() == 1) {
            continue;
        }
        if (mine && enemy->GetRemote()) {
            enemy->mRemote = 0;
            enemy->SetTargetMode(BattleCharaTask::TARGET_MODE_AUTO);
            if (enemy->IsLiving()) {
                enemy->SetControlMode(CharaTask::CONTROL_MODE_AI);
                enemy->ClearAiAction(0, 1, 1, 1);
                if (enemy->GetHide()) {
                    enemy->EndHide();
                }
                if (enemy->GetGuard()) {
                    enemy->SetGuard(0);
                }
                if (enemy->GetCrouch()) {
                    enemy->SetCrouch(0);
                }
                switch (enemy->GetSpecialType()) {
                case SpecialEnemyBase::TYPE_NONE:
                case SpecialEnemyBase::TYPE_EM002:
                    enemy->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
                    break;
                case SpecialEnemyBase::TYPE_EM203_RED_MP:
                case SpecialEnemyBase::TYPE_EM204_BIG:
                case SpecialEnemyBase::TYPE_EM204_MP:
                case SpecialEnemyBase::TYPE_EM205:
                case SpecialEnemyBase::TYPE_EM206_MP:
                case SpecialEnemyBase::TYPE_EM302_MP:
                case SpecialEnemyBase::TYPE_EM303_MP:
                case SpecialEnemyBase::TYPE_EM305_MP:
                case SpecialEnemyBase::TYPE_EM306:
                case SpecialEnemyBase::TYPE_EM309_SIMPLE:
                    ((SpecialEnemyBase*)enemy)->StartIdle();
                    break;
                }
            }
        } else if (!mine) {
            enemy->mRemote = 1;
            enemy->SetTargetMode(BattleCharaTask::TARGET_MODE_NETWORK);
        }
    }
}

int Manager2::IsPlayState() {
    return mState.GetState() == STATE_PLAY;
}

void Manager2::SetStage(int stage, int send) {
    if (send) {
        atn::net::Packet<NumberData> packet(MESSAGE_RULE_STAGE);
        packet.GetData()->mValue = stage;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_STAGE, packet.GetData(), 0);
    }
    mRule.mStage = stage;
}

int Manager2::GetStageNum(int mode) {
    switch (mode) {
    case GAME_MODE_PLAYER:
    case GAME_MODE_TEAM:
        return 9;
    case GAME_MODE_RAID:
        return 5;
    }
    return 10;
}

void Manager2::SetTimeLimit(int seconds, int send) {
    if (send) {
        atn::net::Packet<NumberData> packet(MESSAGE_RULE_TIME_LIMIT);
        packet.GetData()->mValue = seconds;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_TIME_LIMIT, packet.GetData(), 1);
    }
    mRule.mTimeLimit = seconds;
}

void Manager2::SetPlayerNumber(signed char value, int send) {
    if (send) {
        atn::net::Packet<ByteData> packet(MESSAGE_RULE_PLAYER_NUMBER);
        packet.GetData()->mValue = value;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_PLAYER_NUMBER, packet.GetData(), 0);
    }
    mRule.mPlayerNumber = value;
}

void Manager2::SetScoreLimit(int score, int send) {
    if (send && mRule.mScoreLimit != score) {
        atn::net::Packet<NumberData> packet(MESSAGE_RULE_SCORE_LIMIT);
        packet.GetData()->mValue = score;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_SCORE_LIMIT, packet.GetData(), 0);
    }
    mRule.mScoreLimit = score;
}

void Manager2::SetLifeRule(int lifeRule, int send) {
    if (send) {
        atn::net::Packet<ByteData> packet(MESSAGE_RULE_MATCH_TYPE);
        packet.GetData()->mValue = lifeRule;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_RULE_MATCH_TYPE, packet.GetData(), 0);
    }
    mRule.mLifeRule = lifeRule;
}

// Ends the match for the characters of this console.
void Manager2::EndOwnPlay(int pause) {
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_PLAY_END, 0, 1);
    ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    PlayerInfo* own = GetMyPlayerInfo();
    own->mPlayEnd = 1;
    if (own->mChara != 0) {
        own->mChara->SetTaskPause(pause);
    }
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = &mPlayers[i];
        if (IsComPlayer(player) && (unsigned char)(player->mId & 0xF) == own->mId) {
            player->mPlayEnd = 1;
            if (player->mChara != 0) {
                player->mChara->SetTaskPause(pause);
            }
        }
    }
}

int Manager2::GetConnectType() {
    return gNetManager->GetConnectType();
}

void Manager2::SetConnectType(int value) {
    gNetManager->SetConnectType(value);
}

void Manager2::SetPlayerMax(int num) {
    gNetManager->SetPlayerMax(num < PLAYER_MAX ? num : PLAYER_MAX);
}

// The two helpers of the debug text stand here and not in front of Draw(): their numbers 16.0f and 15.0f (0x80887604,
// 0x80887608) come before those of MP::Manager2::SetStartPosition. They are not in the game because they are inlined.
// The names are descriptive.

// Debug text with a shadow.
void DrawDebugText(const atn::Vector3& position, const char* text, unsigned int color) {
    atn::DrawHelper::instance_->DrawFont(1.0f + position.x, 1.0f + position.y, 0.0f, 16.0f, 16.0f, text, 0xFF000000,
                                         true, 1, 0.0f, false);
    atn::DrawHelper::instance_->DrawFont(position.x, position.y, 0.0f, 16.0f, 16.0f, text, color, true, 1, 0.0f,
                                         false);
}

// Height of a line on the page of the session.
float GetDebugLineY(int line) {
    return 15.0f * line + 60.0f;
}

// Its place is behind the weak functions, see MP/Manager2.h.
template <typename Points>
int StartPointCollector<Points>::Collect(Manager2* manager, Points& points, int team) {
    if (manager->mGameTask == 0 || manager->mGameTask->GetCurrentScene() == 0 ||
        !manager->mGameTask->GetCurrentScene()->IsQueriedTask()) {
        return 0;
    }
    GameScene* scene = manager->mGameTask->GetCurrentScene();
    for (unsigned int i = 0; i < scene->mWarpPointList.size(); i++) {
        const gs::WarpPoint* point = &scene->mWarpPointList[i];
        if (manager->GetMode() == GAME_MODE_PLAYER) {
            if (point->mId < 100 || point->mId > 120) {
                continue;
            }
        } else {
            if (point->mId >= 100) {
                continue;
            }
            if (manager->GetMode() == GAME_MODE_TEAM) {
                if (team == TEAM_BLUE && point->mId >= 50) {
                    continue;
                }
                if (team == TEAM_RED && point->mId < 50) {
                    continue;
                }
            }
            if (manager->GetMode() == GAME_MODE_RAID && point->mId >= 10) {
                continue;
            }
        }
        points.push_back(point);
    }
    return 1;
}

// Up to 2.5 in both directions.
inline float GetRandomOffset() {
    return 5.0f * RANDOM_RATE() - 2.5f;
}

void Manager2::SetStartPosition(CharaTask* chara, int fixed, int random) {
    PlayerInfo* player = 0;
    int index = -1;
    for (unsigned int i = 0; i < mPlayers.size(); i++) {
        PlayerInfo* other = &mPlayers[i];
        if (other->mValid == 1 && other->mChara == chara) {
            player = other;
            index = i;
            break;
        }
    }
    if (chara == 0 || player == 0 || index < 0) {
        return;
    }
    atn::Vector3 position = chara->GetPosition();
    atn::Vector3 rotation(0.0f, chara->GetRotation().y, 0.0f);
    StartPoints points;
    if (StartPointCollector<StartPoints>::Collect(this, points, player->mTeam)) {
        int no = -1;
        if (fixed) {
            no = mRule.mStartPoints[index];
        } else if (mGameMode != GAME_MODE_RAID && (mGameMode == GAME_MODE_PLAYER || !random)) {
            if (mLastStartPoint >= 0 && points.size() > 2) {
                no = (mLastStartPoint + rand() % (points.size() - 2) + 1) % points.size();
                const gs::WarpPoint* point = points[no];
                bool free = true;
                for (int i = 0; i < (int)mPlayers.size(); i++) {
                    PlayerInfo* other = &mPlayers[i];
                    if (other->mValid && other->mChara != 0 && !other->mChara->IsSameSide(player->mChara, 1)) {
                        if ((point->mPosition - other->mChara->GetPosition()).GetSquareLength() < 2500.0f) {
                            free = false;
                            break;
                        }
                    }
                }
                if (!free) {
                    no = (no + 1) % points.size();
                }
            } else {
                no = rand() % points.size();
            }
        }
        if (no >= 0 && no < (int)points.size()) {
            const gs::WarpPoint* point = points[no];
            position = point->mPosition;
            if (!fixed) {
                position += atn::Vector3(GetRandomOffset(), GetRandomOffset(), GetRandomOffset());
            }
            rotation = atn::Vector3(0.0f, point->mRotationY, 0.0f);
            if (player->mIsOwn == 1) {
                mLastStartPoint = no;
            }
        }
    }
    chara->SetPosition(position);
    chara->SetRotation(rotation);
    chara->ClearAiAction(1, 1, 1, 1);
}

TargetId Manager2::GetTargetId(const CharaTask* chara) {
    TargetId target;
    target.mType = 0;
    target.mId = 0;
    if (chara == 0) {
        target.mType = TargetId::NONE;
        return target;
    }
    PlayerInfo* player = FindPlayerByChara(chara);
    if (player != 0) {
        target.mType = TargetId::PLAYER;
        target.mId = player->mId;
        return target;
    }
    for (int i = 0; i < (int)mEntries.size(); i++) {
        if (mEntries[i].mChara == chara) {
            target.mType = TargetId::ENTRY;
            target.mId = i;
            return target;
        }
    }
    return target;
}

// Index of a character in mEntries, -1 if it is not there. Only inlined, so its place in the file is a guess.
int Manager2::GetEntryIndex(const CharaTask* chara) {
    for (int i = 0; i < (int)mEntries.size(); i++) {
        if (mEntries[i].mChara == chara) {
            return i;
        }
    }
    return -1;
}

// The opposite of GetTargetId. Only inlined, so its place in the file is a guess.
CharaTask* Manager2::GetTarget(const TargetId& target) {
    switch (target.mType) {
    case TargetId::NONE:
        return 0;
    case TargetId::PLAYER:
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            if (mPlayers[i].mValid == 1 && mPlayers[i].mId == target.mId) {
                return mPlayers[i].mChara;
            }
        }
        return 0;
    case TargetId::ENTRY:
        if (mEntries.size() > target.mId) {
            return mEntries[target.mId].mChara;
        }
        return 0;
    }
    return 0;
}

// Number of players.
int Manager2::GetValidPlayerNum() {
    int num = 0;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (mPlayers[i].mValid) {
            num++;
        }
    }
    return num;
}

// Whether a character is on the side of the player of this console.
int Manager2::IsOwnSide(const CharaTask* chara) {
    PlayerInfo* player = GetMyPlayerInfo();
    if (player == 0) {
        return 0;
    }
    PlayerInfo* other = FindPlayerByChara(chara);
    FindEntryByChara(chara);
    if (mGameMode == GAME_MODE_PLAYER) {
        return player->mChara == chara;
    }
    if (other != 0) {
        return player->mTeam == other->mTeam;
    }
    return 0;
}

// Whether this console is the host.
int Manager2::IsHost() {
    return gNetManager->IsHost(gNetManager->GetMyId());
}

// Whether all players are ready, and how many.
int Manager2::AreAllReady(int* num) {
    int result = 1;
    int count = 0;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        PlayerInfo* player = &mPlayers[i];
        if (player->mValid == 1) {
            if (!player->mReady) {
                result = 0;
            }
            if (player->GetReady()) {
                count++;
            }
        }
    }
    if (num != 0) {
        *num = count;
    }
    return result;
}

// Whether both teams have players.
int Manager2::AreTeamsFilled() {
    if (mGameMode != GAME_MODE_TEAM) {
        return 1;
    }
    PlayerInfo* first = 0;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1) {
            first = &mPlayers[i];
            break;
        }
    }
    if (first == 0) {
        return 1;
    }
    if (first->mValid == 1 && first->mTeam == 0) {
        return 1;
    }
    unsigned int num = 0;
    unsigned int team = first->mTeam;
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1) {
            num++;
            if (team != mPlayers[i].mTeam) {
                return 1;
            }
        }
    }
    return num <= 1;
}

int Manager2::IsComPlayerIndex(int index) {
    return IsComPlayer(&mPlayers[index]);
}

int Manager2::IsComChara(const CharaTask* chara) const {
    const PlayerInfo* player = FindPlayerByChara(chara);
    if (player != 0) {
        return IsComPlayer(player);
    }
    return 0;
}

// Whether a player is moved by the computer.
int Manager2::IsComPlayer(const PlayerInfo* player) const {
    if (player != 0 && player->mId != PLAYER_ID_NONE) {
        if ((player->mId & 0xF0) != 0) {
            return 1;
        }
    }
    return 0;
}

// Whether a player is a computer player of this console.
int Manager2::IsOwnComPlayer(const PlayerInfo* player) const {
    PlayerInfo* own = MP::Manager2::Instance()->GetMyPlayerInfo();
    if (own == 0 || player == 0 || !IsComPlayer(player)) {
        return 0;
    }
    return own->mId == (player->mId & 0xF);
}

// Whether all players have loaded the match.
int Manager2::IsAllPlayersLoaded() {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (IsComPlayerIndex(i) != 1 && mPlayers[i].mValid == 1 && !mPlayers[i].mLoaded) {
            return 0;
        }
    }
    return 1;
}

Equip* Manager2::GetPlayerProtector(const CharaTask* chara, int slot) {
    PlayerInfo* player = FindPlayerByChara(chara);
    if (player == 0) {
        player = mSetupPlayer;
        if (player == 0) {
            return 0;
        }
    }
    switch (slot) {
    case 0:
        if (player->mEquip.mEquip0.mNumber != -1) {
            return &player->mEquip.mEquip0;
        }
        return 0;
    case 1:
        if (player->mEquip.mEquip1.mNumber != -1) {
            return &player->mEquip.mEquip1;
        }
        return 0;
    case 2:
        if (player->mEquip.mEquip2.mNumber != -1) {
            return &player->mEquip.mEquip2;
        }
        return 0;
    case 3:
        if (player->mEquip.mEquip3.mNumber != -1) {
            return &player->mEquip.mEquip3;
        }
        return 0;
    }
    return 0;
}

int Manager2::GetPlayerWeapon(const CharaTask* chara, int slot) {
    PlayerInfo* player = FindPlayerByChara(chara);
    if (player == 0) {
        player = mSetupPlayer;
        if (player == 0) {
            return -1;
        }
    }
    return player->mEquip.mWeapon[slot];
}

PlayerInfo* Manager2::FindPlayerByChara(const CharaTask* chara) {
    for (int i = 0; i < (int)mPlayers.size(); i++) {
        if (mPlayers[i].mValid == 1 && mPlayers[i].mChara == chara) {
            return &mPlayers[i];
        }
    }
    return 0;
}

ListEntry* Manager2::FindEntryByChara(const CharaTask* chara) {
    int index = GetEntryIndex(chara);
    if (index >= 0) {
        return GetEntry(index);
    }
    return 0;
}

PlayerInfo* Manager2::GetMyPlayerInfo() {
    return FindPlayerById(gNetManager->GetMyId());
}

#pragma pack(push, 1)

struct BulletData : atn::net::FuncMessagePayload {
    int mSkill;               // +0x00
    atn::Vector3 mPosition;   // +0x04
    atn::Vector3 mDirection;  // +0x10
    float mSpeed;             // +0x1C, never set or read
    unsigned int mFlags;      // +0x20
    TargetId mOwner;          // +0x24
};

struct HomingBulletData : BulletData {
    TargetId mTarget;     // +0x26
    float mAcceleration;  // +0x28, the members of the HomingParam
    float mSpeed;         // +0x2C
    float mSpeedAddMax;   // +0x30
    float mTurnAngleMax;  // +0x34
    float mHomingTime;    // +0x38
    float mStraightTime;         // +0x3C, never read
    int mTargetNode;      // +0x40
};

// MESSAGE_EXPLODE_FX and MESSAGE_EXPLODE_FX_RELIABLE: a skill explodes.
struct SkillEffectData : atn::net::FuncMessagePayload {
    int mSkill;                 // +0x00
    atn::Vector3 mPosition;     // +0x04
    atn::Vector3 mDirection;    // +0x10
    unsigned char mUseOwnSkill : 1;  // +0x1C, the effect is that of mSkill, not that of its sub skill
    TargetId mChara;            // +0x1D
};

// MESSAGE_HIT_FORCE: a character reacts to a hit (CharaTask::StartHitReaction).
struct DamageData : atn::net::FuncMessagePayload {
    atn::Vector3 mDirection;  // +0x00
    atn::Vector3 mPosition;   // +0x0C
    unsigned int mFlags;      // +0x18
    int mHitId;               // +0x1C
    int mTime;                // +0x20
    TargetId mTarget;         // +0x24
};

// MESSAGE_DAMAGED_ENEMY_SP: an enemy is hit.
struct EnemyHitData : atn::net::FuncMessagePayload {
    int mSkill;                // +0x00
    int mResultFlags;          // +0x04
    // Bytes: with int the bit fields have 4 bytes here, and 3 with the Wii compiler.
    unsigned char mKind : 4;  // +0x08
    unsigned char mArmsCategory : 4;
    unsigned char mDamageSphereNo;  // +0x09
    unsigned char mIsGuarded : 1;  // +0x0A
    TargetId mAttacker;        // +0x0B
    TargetId mTarget;          // +0x0D
};

#pragma pack(pop)

// What the functions of EventHookList get for EVENT_DEFEAT to EVENT_EXPLOSION besides the gimmicks; ApplySkillEvent is
// in ApplySkill.h. Descriptive names.
struct SpecialArmsEvent {
    int mArmsId;  // +0x00
};
struct DamageEvent {
    int mHitId;               // +0x00
    atn::Vector3 mDirection;  // +0x04
    atn::Vector3 mPosition;   // +0x10
    int mTime;                // +0x1C
    unsigned int mFlags;      // +0x20
};
struct SkillEffectEvent {
    int mSkill;               // +0x00
    atn::Vector3 mPosition;   // +0x04
    atn::Vector3 mDirection;  // +0x10
    int mUseOwnSkill;         // +0x1C, the effect is that of mSkill, not that of its sub skill
};

#pragma pack(push, 1)

// MESSAGE_APPLY_ITEM and MESSAGE_APPLY_SKILL: an item or a skill is applied to a character.
struct HitData : atn::net::FuncMessagePayload {
    HitData() : mTarget(), mAttacker() {}

    int mSkill;              // +0x00, or the item
    unsigned int mFlags;     // +0x04
    float mAttackPowerRate;  // +0x08
    int mComboCount;         // +0x0C, CharaTask::mComboCount of the target
    db::wp::SP mSPs[6];  // +0x10
    TargetId mAttacker;      // +0x88
    TargetId mTarget;        // +0x8A
};

// MESSAGE_GIMMICK_TRIGGER: a gimmick changes its state.
struct GimmickData : atn::net::FuncMessagePayload {
    unsigned int mGimmick;             // +0x00
    int mValue0;              // +0x04, ScriptParam::mValue0
    int mValue1;              // +0x08, ScriptParam::mValue1
    unsigned short mNo;       // +0x0C
    unsigned short mState;    // +0x0E
    atn::Vector3 mPosition;   // +0x10
    TargetId mChara;          // +0x1C
    unsigned char mSequence;  // +0x1E
};

// Answers of the host.
struct AnswerData : atn::net::FuncMessagePayload {
    unsigned char mSequence;  // +0x00
    int mValues[2];           // +0x01, the team or the time
};

struct DamagedData : atn::net::FuncMessagePayload {
    unsigned char mAttacker;  // +0x00
    unsigned char mTarget;    // +0x01
};

// MESSAGE_PLAYER_WEAPON_TEMP: a character gets or loses its special arms.
struct SpecialArmsData : atn::net::FuncMessagePayload {
    int mArmsId;         // +0x00, 0: loses them
    unsigned char mIsEquipped : 1;  // +0x04, never read
};

#pragma pack(pop)

// Called when something happens in the game; tells it to the other players.
void Manager2::OnEvent(int type, void* target, void* param) {
    if (instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    switch (type) {
    case EventHookList::EVENT_DEFEAT: {
        PlayerInfo* player = MP::Manager2::Instance()->FindPlayerByChara((const CharaTask*)target);
        if (player == 0) {
            break;
        }
        if (player == instance_->GetMyPlayerInfo() || instance_->IsOwnComPlayer(player) == 1) {
            player->mRespawnTime = instance_->GetRespawnTime();
            if (player == instance_->GetMyPlayerInfo()) {
                instance_->SayMessage(gNetManager->GetUserData()->GetSetting()->mVoiceNos[4]);
            }
        }
        if (instance_->mGameMode != GAME_MODE_RAID) {
            if (GameVoice::instance_ != 0 && GameVoice::instance_->HasFreeVoice() &&
                !instance_->mCommentVoice.IsAttachedSound()) {
                GameVoice* voice = GameVoice::instance_;
                instance_->mCommentVoice =
                    voice->Play(sDownVoices[rand() % (sizeof(sDownVoices) / sizeof(sDownVoices[0]))], 1.0f, 0, 1);
            }
            instance_->mCheerSound.Stop(15, 0);
            instance_->mCheerSound =
                atn::SE::Play(sCheerSe[rand() % (sizeof(sCheerSe) / sizeof(sCheerSe[0]))], 1.0f, 0, -1);
            instance_->mCheerSound.FadeIn(10);
        }
        break;
    }
    case EventHookList::EVENT_ITEM_APPLIED:
    case EventHookList::EVENT_SKILL_APPLIED: {
        const ApplySkillEvent* event = (const ApplySkillEvent*)param;
        if (event->mDefeated != 0) {
            PlayerInfo* own = MP::Manager2::Instance()->GetMyPlayerInfo();
            for (int i = 0; i < MP::Manager2::Instance()->GetPlayerNum(); i++) {
                PlayerInfo* attacker = MP::Manager2::Instance()->GetPlayer(i);
                if (attacker->mChara != 0 &&
                    (attacker->mIsOwn == 1 || MP::Manager2::Instance()->IsOwnComPlayerIndex(i)) &&
                    attacker->mChara == event->mAttacker && event->mAttacker != 0 &&
                    !event->mAttacker->IsSameSide(event->mTarget, 1)) {
                    int score = 10;
                    if (MP::Manager2::Instance()->IsComChara(event->mTarget)) {
                        score /= 2;
                    }
                    if (MP::Manager2::Instance()->IsLastMinute()) {
                        score *= 2;
                    }
                    score += MAX(MP::Manager2::Instance()->GetTeamNum(event->mTarget) -
                                     MP::Manager2::Instance()->GetTeamNum(event->mAttacker),
                                 0) *
                             5;
                    CharaTask* chara = attacker->mChara;
                    int old = attacker->mScore.GetScore();
                    MP::Manager2::Instance()->AddScore(chara, score);
                    if (old < attacker->mScore.GetScore()) {
                        attacker->mDefeatNum++;
                    }
                    if (attacker == own) {
                        MP::Manager2::Instance()->SayMessage(gNetManager->GetUserData()->GetSetting()->mVoiceNos[3]);
                    }
                    break;
                }
            }
            for (int i = 0; i < MP::Manager2::Instance()->GetPlayerNum(); i++) {
                PlayerInfo* player = MP::Manager2::Instance()->GetPlayer(i);
                if (player->mValid && player->mChara != 0 &&
                    (player->mIsOwn == 1 || MP::Manager2::Instance()->IsOwnComPlayerIndex(i)) &&
                    (player->mChara == event->mAttacker || player->mChara == event->mTarget) &&
                    event->mAttacker != 0 && !event->mAttacker->IsSameSide(event->mTarget, 1)) {
                    MP::Manager2::Instance()->NotifyDefeat(event->mAttacker, event->mTarget);
                    break;
                }
            }
        }
        if (BattleTask::instance_ != 0 && IsDirectAttack(db::GetSkill(event->mSkill))) {
            BattleTask::instance_->AddHate(event->mTarget, event->mAttacker, 90, -1);
            BattleTask::instance_->RemoveDamageHate(event->mAttacker, event->mTarget, 0);
        }
        MP::Manager2::Instance()->GetMyPlayerInfo();
        atn::net::Packet<HitData> packet;
        int id;
        if (type == EventHookList::EVENT_SKILL_APPLIED) {
            id = MESSAGE_APPLY_SKILL;
        } else if (type == EventHookList::EVENT_ITEM_APPLIED) {
            id = MESSAGE_APPLY_ITEM;
        }
        packet.mId = id;
        packet.GetData()->mSkill = event->mSkill;
        packet.GetData()->mFlags = event->mFlags | AttackInfo::FLAG_REMOTE;
        packet.GetData()->mAttackPowerRate = event->mAttackPowerRate;
        packet.GetData()->mComboCount = event->mTarget != 0 ? event->mTarget->mComboCount : 1;
        if (event->mAttacker != 0) {
            for (unsigned int i = 0; i < event->mAttacker->GetStatus()->mSPs.size(); i++) {
                packet.GetData()->mSPs[i] = event->mAttacker->GetStatus()->mSPs[i];
            }
        }
        packet.GetData()->mAttacker = instance_->GetTargetId(event->mAttacker);
        packet.GetData()->mTarget = instance_->GetTargetId(event->mTarget);
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, id, packet.GetData(), 1);
        break;
    }
    case EventHookList::EVENT_SPECIAL_ENEMY_DAMAGED: {
        const AttackInfo* info = (const AttackInfo*)param;
        TargetId attacker = instance_->GetTargetId(info->mAttacker);
        TargetId target = instance_->GetTargetId(info->mTarget);
        atn::net::Packet<EnemyHitData> packet(MESSAGE_DAMAGED_ENEMY_SP);
        EnemyHitData* data = packet.GetData();
        data->mSkill = info->mSkill->mId;
        data->mResultFlags = info->mResultFlags | AttackInfo::FLAG_REMOTE;
        data->mKind = info->mKind;
        data->mArmsCategory = info->mArmsCategory;
        data->mDamageSphereNo = info->mDamageSphereNo;
        data->mIsGuarded = info->mIsGuarded;
        data->mAttacker = attacker;
        data->mTarget = target;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_DAMAGED_ENEMY_SP, data, 1);
        break;
    }
    case EventHookList::EVENT_SPECIAL_ARMS: {
        const SpecialArmsEvent* event = (const SpecialArmsEvent*)param;
        atn::net::Packet<SpecialArmsData> packet(MESSAGE_PLAYER_WEAPON_TEMP);
        SpecialArmsData* data = packet.GetData();
        data->mArmsId = event != 0 ? event->mArmsId : 0;
        data->mIsEquipped = event != 0;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_WEAPON_TEMP, data, 1);
        break;
    }
    case EventHookList::EVENT_REINFORCE: {
        atn::net::Packet<NumberData> packet(MESSAGE_ENEMY_REINFORCE);
        NumberData* data = packet.GetData();
        data->mValue = -1;
        for (int i = 0; i < instance_->mEntries.size(); i++) {
            if (instance_->mEntries[i].mChara == (CharaTask*)param) {
                data->mValue = i;
                break;
            }
        }
        if (data->mValue >= 0) {
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_ENEMY_REINFORCE, data, 1);
        }
        break;
    }
    case EventHookList::EVENT_SHOT: {
        const BulletEvent* event = (const BulletEvent*)param;
        if (event->mHoming == 0) {
            atn::net::Packet<BulletData> packet(MESSAGE_BULLET_REGISTER);
            BulletData* data = packet.GetData();
            data->mOwner = instance_->GetTargetId(event->mOwner);
            data->mSkill = event->mSkill;
            data->mPosition = event->mPosition;
            data->mDirection = event->mDirection;
            data->mFlags = event->mFlags;
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_BULLET_REGISTER, data, 0);
        } else {
            atn::net::Packet<HomingBulletData> packet(MESSAGE_HOMING_BULLET_REGISTER);
            HomingBulletData* data = packet.GetData();
            data->mOwner = instance_->GetTargetId(event->mOwner);
            data->mSkill = event->mSkill;
            data->mPosition = event->mPosition;
            data->mDirection = event->mDirection;
            data->mFlags = event->mFlags;
            data->mTarget = instance_->GetTargetId(event->mHoming->mTarget);
            data->mAcceleration = event->mHoming->mAcceleration;
            data->mSpeed = event->mHoming->mSpeed;
            data->mSpeedAddMax = event->mHoming->mSpeedAddMax;
            data->mTurnAngleMax = event->mHoming->mTurnAngleMax;
            data->mHomingTime = event->mHoming->mHomingTime;
            data->mStraightTime = event->mHoming->mStraightTime;
            data->mTargetNode = event->mHoming->mTargetNode;
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_HOMING_BULLET_REGISTER, data, 0);
        }
        break;
    }
    case EventHookList::EVENT_HIT_FORCE: {
        const DamageEvent* event = (const DamageEvent*)param;
        atn::net::Packet<DamageData> packet(MESSAGE_HIT_FORCE);
        DamageData* data = packet.GetData();
        data->mTarget = instance_->GetTargetId((const CharaTask*)target);
        data->mHitId = event->mHitId;
        data->mDirection = event->mDirection;
        data->mPosition = event->mPosition;
        data->mTime = event->mTime;
        data->mFlags = event->mFlags | AttackInfo::FLAG_REMOTE;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_HIT_FORCE, data, 0);
        break;
    }
    case EventHookList::EVENT_EXPLOSION: {
        const SkillEffectEvent* event = (const SkillEffectEvent*)param;
        int reliable = 0;
        const db::Skill* skill = db::GetSkill(event->mSkill);
        if (skill != 0) {
            // A skill that heals or helps has to arrive.
            if ((skill->mType != db::Skill::TYPE_MAGIC && skill->mType != db::Skill::TYPE_ATTACK) ||
                skill->mEffect.mSubSkillId > 0 || skill->mEffect.mLinkSkillId > 0) {
                reliable = 1;
            }
        }
        int messageId = MESSAGE_EXPLODE_FX;
        if (reliable == 1) {
            messageId = MESSAGE_EXPLODE_FX_RELIABLE;
        }
        atn::net::Packet<SkillEffectData> packet(messageId);
        SkillEffectData* data = packet.GetData();
        data->mChara = instance_->GetTargetId((const CharaTask*)target);
        data->mSkill = event->mSkill;
        data->mPosition = event->mPosition;
        data->mDirection = event->mDirection;
        data->mUseOwnSkill = event->mUseOwnSkill;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, messageId, data, reliable);
        break;
    }
    case EventHookList::EVENT_GIMMICK_STATE: {
        GimmickCommon* gimmick = (GimmickCommon*)target;
        const gmk::ScriptParam* scriptParam = (const gmk::ScriptParam*)param;
        atn::net::Packet<GimmickData> packet(MESSAGE_GIMMICK_TRIGGER);
        GimmickData* data = packet.GetData();
        data->mGimmick = gimmick->GetId();
        data->mNo = gimmick->GetNo();
        data->mState = scriptParam->mState;
        data->mValue0 = scriptParam->mValue0;
        data->mValue1 = scriptParam->mValue1;
        data->mPosition = scriptParam->mPosition;
        data->mChara = instance_->GetTargetId(scriptParam->mChara);
        if (gimmick->GetKind() == GimmickCommon::KIND_DROP_ITEM && scriptParam->mState == 5) {
            gmk::DropItem* item = (gmk::DropItem*)gimmick;
            if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
                item->mPendingMessage = -2;
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_GIMMICK_TRIGGER, data, 1);
            } else {
                data->mSequence = instance_->GetMyPlayerInfo()->GetNextSequence();
                if (instance_->AddPending(gNetManager->GetHostId(), 150, data->mSequence) == 1) {
                    item->mPendingMessage = data->mSequence;
                    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_GIMMICK_TRIGGER, data, 1);
                    ManagerMP::Instance()->GetPacketPack()->Flush(gNetManager->GetHostId(), 1);
                }
            }
        } else if (gimmick->GetKind() == GimmickCommon::KIND_CANNONBALL) {
            gmk::Cannonball* ball = (gmk::Cannonball*)gimmick;
            if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
                ball->SetPendingMessage(-2);
                if (scriptParam->mState == 3 && scriptParam->mValue1 == -1 &&
                    ball->GetUserPlayerId() == gNetManager->GetMyId()) {
                    ball->SetUserPlayerId(PLAYER_ID_NONE);
                }
                ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_GIMMICK_TRIGGER, data, 1);
            } else {
                data->mSequence = instance_->GetMyPlayerInfo()->GetNextSequence();
                if (instance_->AddPending(gNetManager->GetHostId(), 150, data->mSequence) == 1) {
                    ball->SetPendingMessage(data->mSequence);
                    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_GIMMICK_TRIGGER, data, 1);
                    ManagerMP::Instance()->GetPacketPack()->Flush(gNetManager->GetHostId(), 1);
                }
            }
        } else {
            ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_GIMMICK_TRIGGER, data, 1);
        }
        break;
    }
    }
}

// Checks what was read; with write it puts in the setting of a new player instead.
// 0x804ED76C, name descriptive.
int CheckUserSetting(atn::net::UserSetting* data, int write) {
    int valid = IsValid(data);
    if (write == 0) {
        return valid;
    }
    ProfileData profile;
    profile.SetFirstPage();
    profile.SetSecondPage();
    for (int i = 20; i < 40; i++) {
        profile.mMessages[i].mCategory = -1;
        profile.mMessages[i].mIndex = 0;
    }
    profile.mVoiceNos[0] = 0;
    profile.mVoiceNos[2] = 1;
    profile.mVoiceNos[1] = 2;
    profile.mVoiceNos[3] = 8;
    profile.mVoiceNos[4] = 9;
    memcpy(data, &profile, sizeof(profile));
    return 1;
}

// How well a match of the matchmaking service fits, -1 if it does not.
// 0x804EDB10, name descriptive.
int EvaluateMatch(int server, void* param) {
    int result = 128 << 16;
    const atn::net::UserData* list = gNetManager->GetUserData();
    int version = tns::dwc::GetMatchIntValue(server, ManagerMP::GetVersionKey(), 66666);
    if (version == 66666 || version != gMatchVersion) {
        goto error;
    }
    for (int i = 0; i < 8; i++) {
        const atn::net::Manager::SessionKey& key = gNetManager->GetKey(i);
        if (key.mType == atn::net::Manager::SessionKey::TYPE_STRING) {
            if ((key.mFlags & atn::net::Manager::SessionKey::FLAG_NO_SEARCH) !=
                atn::net::Manager::SessionKey::FLAG_NO_SEARCH) {
                const char* none = "notexiststring";
                const char* value = tns::dwc::GetMatchStringValue(server, key.mKey.c_str(), none);
                if (strcmp(none, value) == 0 || strcmp(key.mString.c_str(), value) != 0) {
                    goto error;
                }
            }
        } else if (key.mType == atn::net::Manager::SessionKey::TYPE_NUMBER) {
            if ((key.mFlags & atn::net::Manager::SessionKey::FLAG_NO_SEARCH) !=
                atn::net::Manager::SessionKey::FLAG_NO_SEARCH) {
                int value = tns::dwc::GetMatchIntValue(server, key.mKey.c_str(), 66666);
                if (value == 66666 || value != key.mNumber) {
                    goto error;
                }
            }
        } else {
            break;
        }
    }
    if (gNetManager->GetConnectType() != atn::net::Manager::CONNECT_TYPE_FRIEND) {
        int value = tns::dwc::GetMatchIntValue(server, list->GetKeyName(3), 66666);
        if (value == 66666) {
            goto error;
        }
        result = (128 - abs(list->mPenalty - value)) << 16;
    }
    return result;
error:
    return -1;
}

// Whether another console may join.
// 0x804EDCD0, name descriptive.
int AcceptMember(const unsigned char* data, void* param) {
    if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
        if (gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND &&
            Manager2::instance_->mState.GetState() != STATE_LOBBY) {
            return 0;
        }
        if (data != 0) {
            if (data[0] != gNetManager->GetConnectType()) {
                return 0;
            }
            if (gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND) {
                unsigned char mode = data[1];
                if (mode != Manager2::instance_->GetMode() &&
                    (mode == GAME_MODE_RAID || Manager2::instance_->GetMode() == GAME_MODE_RAID)) {
                    return 0;
                }
            }
        }
    }
    if (Manager2::instance_->mLobbyLocked == 1) {
        return 0;
    }
    gNetManager->BeginJoining(5400);
    if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
        Manager2::instance_->SetLobbyTimerWait(450);
        Manager2::instance_->SetStartLocked(1);
    }
    return 1;
}

int Manager2::GetState() const {
    return mState.GetState();
}

void Manager2::SetLobbyTimerWait(short frames) {
    mLobbyTimerWait = frames;
}

// The messages.
void OnPlayerMove(PlayerInfo* player);
void OnCharaData(PlayerInfo* player);
void OnStatusData(PlayerInfo* player);
void OnBullet();
void OnHomingBullet();
void OnGimmick(unsigned int id);
void OnDamage();
void OnExplosion();
void OnVoice(PlayerInfo* player);
void OnHit(PlayerInfo* player, unsigned char type);
void OnStage();
void OnTimeLimit();
void OnScoreLimit();
void OnRule();
void OnReady(PlayerInfo* player);
void OnNotReady(PlayerInfo* player);
void OnTeam(PlayerInfo* player);
void OnPlayerState(PlayerInfo* player, unsigned char type);
void OnEquip(PlayerInfo* player);
void OnWeapon(PlayerInfo* player);
void OnPlayerStatus(PlayerInfo* player);
void OnLoaded(PlayerInfo* player);
void OnPlayEnd(PlayerInfo* player);
void OnEnemyStatus(unsigned char type);
void OnEnemySync();
void OnEnemyUpdateLoc(unsigned char type);
void OnEnemyHit();
void OnSpecialArms(PlayerInfo* player);
void OnResolveTeamBalance();
void OnNetPlayer(unsigned int id);
void OnNetPlay(unsigned int id);
void OnNetJoined(unsigned int id);
void OnNetKick(unsigned int id);
void OnNetClose(unsigned int id);
void OnNetOpen(unsigned int id);
void OnPlayerNumber();
void OnSlots();
void OnAnswer();
void OnTeamRequest(PlayerInfo* player, unsigned int id);
void OnRequestCharacter(PlayerInfo* player, unsigned int id);
void OnNotifyCharacter(PlayerInfo* player);
void OnProtection();
void OnPlayerLife();
void OnLifeRule();
void OnResetPositions();
void OnMessage(PlayerInfo* player);
void OnEnemyRevive();
void OnDefeat();
void OnResultItem();
void OnLobbyData(PlayerInfo* player, unsigned int id);
void OnEquipEnd(unsigned int id);
void OnSync(unsigned int id);
void OnScores();
void OnReadyFlag(unsigned int id);
void OnStart();
void OnTimeRequest(unsigned int id);
void OnEnterSetting(unsigned int id);
// Only of the port: whether the message in the buffer has contents that a console can send.
bool IsValidMessage(unsigned int id, unsigned char message);

// 0x804EE4E4 to 0x804EE4F0: four places in OnReceive that do nothing. They get the data that arrives, the data before
// it is decrypted, data that is damaged and the decrypted data. What they did is unknown.
inline void fn_804EE4E4(atn::net::PacketPack* pack, unsigned int id, unsigned short size) {
}

inline const unsigned char* fn_804EE4E8(const unsigned char* data) {
    return data;
}
inline void fn_804EE4EC(atn::net::PacketPack* pack, unsigned int id, unsigned short size) {
}
inline void fn_804EE4F0(atn::net::PacketPack* pack, const char* data, unsigned short size) {
}

// The network thread has received data.
// 0x804EE044, name descriptive.
int OnReceive(unsigned int id, const unsigned char* data, unsigned int size) {
    fn_804EE4E4(ManagerMP::Instance()->GetPacketPack(), id, size);
    PlayerInfo* player = MP::Manager2::Instance()->FindPlayerById(id);
    if (player == 0 && MP::Manager2::Instance()->GetState() <= STATE_LOBBY &&
        id < MP::Manager2::Instance()->mPlayers.size()) {
        player = &MP::Manager2::Instance()->mPlayers[id];
        player->mId = id;
        player->mValid = 1;
        player->mIsOwn = 0;
        player->mReady = 0;
        if (MP::Manager2::Instance()->IsHost() == 1) {
            MP::Manager2::Instance()->SetLobbyTimerWait(90);
            MP::Manager2::Instance()->SetStartLocked(1);
        }
    }
    const unsigned char* received = fn_804EE4E8(data);
    char* cursor = ManagerMP::Instance()->GetPacketPack()->Decrypt(received, size);
    if (cursor == 0) {
        fn_804EE4EC(ManagerMP::Instance()->GetPacketPack(), id, size);
        return 0;
    }
    fn_804EE4F0(ManagerMP::Instance()->GetPacketPack(), cursor, size);
    unsigned char message = 0;
    MP::Manager2::Instance()->mFlushRequest = message;
    for (;;) {
        const char* start = cursor;
        message = ManagerMP::Instance()->GetPacketPack()->ReadMessage(&cursor, 1);
        if (message == 0) {
            break;
        }
        if (!ManagerMP::Instance()->GetIsLanSecond() && message != FUNC_EXPLODE_FX &&
            message != FUNC_EXPLODE_FX_RELIABLE && message != FUNC_APPLY_SKILL && message != FUNC_DAMAGED_ENEMY_SP) {
            if (ManagerMP::Instance()->GetPacketPack()->IsOldMessage(id, start) == 1) {
                continue;
            }
        }
        if (player == 0 || !IsValidMessage(id, message)) {
            continue;
        }
        switch (message) {
        case FUNC_PLAYER_UPDATE_LOC:
            ManagerMP::Instance()->GetPacketPack()->DebugPrint(0, "update loc\n");
            break;
        case FUNC_PLAYER_STATUS:
            OnCharaData(player);
            break;
        case FUNC_PLAYER_SYNC:
            OnStatusData(player);
            break;
        case FUNC_PLAYER_UPDATE_LOC_MOT1:
            OnPlayerMove(player);
            break;
        case FUNC_BULLET_REGISTER:
            OnBullet();
            break;
        case FUNC_HOMING_BULLET_REGISTER:
            OnHomingBullet();
            break;
        case FUNC_GIMMICK_TRIGGER:
            OnGimmick(id);
            break;
        case FUNC_HIT_FORCE:
            OnDamage();
            break;
        case FUNC_EXPLODE_FX:
        case FUNC_EXPLODE_FX_RELIABLE:
            OnExplosion();
            break;
        case FUNC_PLAY_MESSAGE:
            OnVoice(player);
            break;
        case FUNC_APPLY_SKILL:
        case FUNC_APPLY_ITEM:
            OnHit(player, message);
            break;
        case FUNC_RULE_STAGE:
            OnStage();
            break;
        case FUNC_RULE_TIME_LIMIT:
            OnTimeLimit();
            break;
        case FUNC_RULE_SCORE_LIMIT:
            OnScoreLimit();
            break;
        case FUNC_RULE_GAMESTART:
            OnRule();
            break;
        case FUNC_PLAYER_READY:
            OnReady(player);
            break;
        case FUNC_PLAYER_NOTREADY:
            OnNotReady(player);
            break;
        case FUNC_PLAYER_TEAM:
            OnTeam(player);
            break;
        case FUNC_PLAYER_INFO:
        case FUNC_PLAYER_INFO_FOR_HOST:
            OnPlayerState(player, message);
            break;
        case FUNC_PLAYER_INFO_PROTECTOR:
            OnEquip(player);
            break;
        case FUNC_PLAYER_INFO_WEAPON:
            OnWeapon(player);
            break;
        case FUNC_PLAYER_INFO_STATUS:
            OnPlayerStatus(player);
            break;
        case FUNC_PLAYER_LOAD_END:
            OnLoaded(player);
            break;
        case FUNC_PLAYER_PLAY_END:
            OnPlayEnd(player);
            break;
        case FUNC_ENEMY_STATUS:
        case FUNC_ENEMY_STATUS_SP:
            OnEnemyStatus(message);
            break;
        case FUNC_ENEMY_SYNC:
            OnEnemySync();
            break;
        case FUNC_ENEMY_UPDATE_LOC:
        case FUNC_ENEMY_UPDATE_LOC_MOT1:
            OnEnemyUpdateLoc(message);
            break;
        case FUNC_DAMAGED_ENEMY_SP:
            OnEnemyHit();
            break;
        case FUNC_PLAYER_WEAPON_TEMP:
            OnSpecialArms(player);
            break;
        case FUNC_RESOLVE_TEAM_BALANCE:
            OnResolveTeamBalance();
            break;
        case FUNC_CLIENT_UPDATE:
            OnNetPlayer(id);
            break;
        case FUNC_GAME_START:
            OnNetPlay(id);
            break;
        case FUNC_GAME_END:
            OnNetJoined(id);
            break;
        case FUNC_CLIENT_TIMEOUT:
            OnNetKick(id);
            break;
        case FUNC_GAME_CLOSE:
            OnNetClose(id);
            break;
        case FUNC_GAME_OPEN:
            OnNetOpen(id);
            break;
        case FUNC_RULE_PLAYER_NUMBER:
            OnPlayerNumber();
            break;
        case FUNC_BOT_ON_TEAM:
            OnSlots();
            break;
        case FUNC_ACK:
            OnAnswer();
            break;
        case FUNC_QUERY_TEAM_REQUEST:
            OnTeamRequest(player, id);
            break;
        case FUNC_REQUEST_CHARACTER:
            OnRequestCharacter(player, id);
            break;
        case FUNC_NOTIFY_CHARACTER:
            OnNotifyCharacter(player);
            break;
        case FUNC_PLAYER_BEATABLE:
            OnProtection();
            break;
        case FUNC_PLAYER_LIFE:
            OnPlayerLife();
            break;
        case FUNC_RULE_MATCH_TYPE:
            OnLifeRule();
            break;
        case FUNC_PLAYER_WARP:
            OnResetPositions();
            break;
        case FUNC_CHAT:
            OnMessage(player);
            break;
        case FUNC_ENEMY_REINFORCE:
            OnEnemyRevive();
            break;
        case FUNC_PLAYER_SCORE:
            OnDefeat();
            break;
        case FUNC_PLAYER_RESULT_ITEM_ID:
            OnResultItem();
            break;
        case FUNC_SYNCALLMESSAGE_HOST:
        case FUNC_SYNCALLMESSAGE_LOBBY_HOST:
            OnLobbyData(player, id);
            break;
        case FUNC_SYNC_DUMMY:
            OnEquipEnd(id);
            break;
        case FUNC_SYNC_COMPLETE:
            OnSync(id);
            break;
        case FUNC_START_RESULT:
            OnScores();
            break;
        case FUNC_REQUEST_GAME_START:
            OnReadyFlag(id);
            break;
        case FUNC_RESPONCE_GAME_START:
            OnStart();
            break;
        case FUNC_REQUEST_TIME:
            OnTimeRequest(id);
            break;
        case FUNC_ENTER_SETTING:
            OnEnterSetting(id);
            break;
        }
    }
    if (MP::Manager2::Instance()->mFlushRequest == 1) {
        ManagerMP::Instance()->GetPacketPack()->Flush(MP::Manager2::Instance()->mFlushId,
                                                      MP::Manager2::Instance()->mFlushReliable);
    }
    return 0;
}

// ResultItemData as OnResultItem reads it. The name is descriptive.
struct ReceivedResultItem {
    unsigned int mId;  // +0x00
    int mItem;       // +0x04
};

// MESSAGE_PLAYER_INFO_FOR_HOST: the state of a player, the teams and characters of all.
struct LobbyStateData : PlayerStateData {
    unsigned char mTeams[8];  // +0x20
    signed char mCharas[8];   // +0x28
};

// Takes over a position that the console of the character has sent.
// 0x804EE4F4, name descriptive.
bool ApplyMoveData(CharaSlot* slot, const MoveData* data) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return false;
    }
    CharaTask* chara = slot->mChara;
    if (chara == 0) {
        return false;
    }
    if (!chara->IsQueriedTask()) {
        return false;
    }
    if (chara->IsLoadingArms()) {
        return false;
    }
    if (!chara->GetRemote()) {
        return false;
    }
    chara->SetPosition(data->mPosition);
    atn::Vector3 move = data->mMove;
    if (move.GetSquareLength() > 900.0f) {
        chara->SetNetMove(atn::constant::VEC3_ZERO);
    } else {
        chara->SetNetMove(move);
    }
    chara->SetRotation(atn::Vector3(0.0f, data->mAngle, 0.0f));
    chara->mNetTurn = data->mTurn;
    chara->SetNetReferenceTranslation(data->mReferenceTranslation);
    atn::Vector3 direction = data->mAimDirection;
    if (direction.Dot(chara->GetAimDirection()) > 0.70710677f) {
        direction = atn::Lerp(chara->GetAimDirection(), direction, 0.5f);
    }
    chara->SetAimDirection(direction);
    chara->mNetMoved = 1;
    return true;
}

// MESSAGE_PLAYER_UPDATE_LOC_MOT1.
// 0x804EE838, name descriptive.
void OnPlayerMove(PlayerInfo* player) {
    if (ApplyMoveData(player, (const PlayerMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer()) == true) {
        const PlayerMoveData* data = (const PlayerMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
        if (player->mChara != 0) {
            ApplyMotionPacket(&data->mMotion, player->mChara->GetModel(), 0);
            player->mChara->GetModel()->SetActiveSetNum(1);
        }
    }
}

// MESSAGE_PLAYER_STATUS.
// 0x804EE908, name descriptive.
void OnCharaData(PlayerInfo* player) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const CharaData* data = (const CharaData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (data->mId != gNetManager->GetMyId() && player->mChara != 0) {
        ApplyCharaPacket(&data->mChara, player->mChara);
    }
}

// MESSAGE_PLAYER_SYNC.
// 0x804EE9F4, name descriptive.
void OnStatusData(PlayerInfo* player) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const StatusData* data = (const StatusData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (data->mId == gNetManager->GetMyId()) {
        return;
    }
    if (player->mChara != 0) {
        player->mChara->GetStatus()->mHP = data->mHP;
    }
    player->mScore.SetScore(data->mScore);
    player->mDefeatNum = data->mDefeatNum;
    player->mDeathNum = data->mDeathNum;
    player->mUnk0D0_00002000 = data->mUnk08_40;
    player->mIsEndPhase = data->mIsEndPhase;
}

// A character fires a bullet.
// 0x804EEB38, name descriptive.
void OnBullet() {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const BulletData* data = (const BulletData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    CharaTask* owner = MP::Manager2::Instance()->GetTarget(data->mOwner);
    if (owner == 0) {
        return;
    }
    const db::Skill* skill = db::GetSkill(data->mSkill);
    if (skill == 0) {
        return;
    }
    BulletParam param;
    param.mEff = BattleEffSe::GetBulletEff(skill->mEffectId);
    param.mSkill = skill;
    Bullet* bullet = BattleTask::instance_->GetFreeBullet();
    if (bullet == 0) {
        return;
    }
    EventHookList::GetInstance()->SetEnabled(0);
    bullet->Shoot(param, data->mPosition, data->mDirection, owner, -1, data->mFlags | Bullet::FLAG_NO_DAMAGE, -1.0f);
    EventHookList::GetInstance()->SetEnabled(1);
}

// The same with a target.
// 0x804EED80, name descriptive.
void OnHomingBullet() {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const HomingBulletData* data = (const HomingBulletData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    CharaTask* owner = MP::Manager2::Instance()->GetTarget(data->mOwner);
    const db::Skill* skill = db::GetSkill(data->mSkill);
    if (owner == 0 || skill == 0) {
        return;
    }
    BulletParam param;
    param.mEff = BattleEffSe::GetBulletEff(skill->mEffectId);
    param.mSkill = skill;
    HomingParam homing;
    homing.mTarget = MP::Manager2::Instance()->GetTarget(data->mTarget);
    homing.mAcceleration = data->mAcceleration;
    homing.mSpeed = data->mSpeed;
    homing.mSpeedAddMax = data->mSpeedAddMax;
    homing.mTurnAngleMax = data->mTurnAngleMax;
    homing.mHomingTime = data->mHomingTime;
    homing.mTargetNode = data->mTargetNode;
    HomingBullet* bullet = BattleTask::instance_->GetFreeHomingBullet();
    if (bullet != 0) {
        EventHookList::GetInstance()->SetEnabled(0);
        bullet->Fire(param, data->mPosition, data->mDirection, owner, homing, data->mFlags | Bullet::FLAG_NO_DAMAGE);
        EventHookList::GetInstance()->SetEnabled(1);
    }
}

// MESSAGE_GIMMICK_TRIGGER.
// 0x804EF0F4, name descriptive.
void OnGimmick(unsigned int id) {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const GimmickData* data = (const GimmickData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (data->mGimmick != gimmick->GetId() || data->mNo != gimmick->GetNo()) {
            continue;
        }
        gimmick->MeltTask();
        EventHookList::GetInstance()->SetEnabled(0);
        gmk::ScriptParam param(data->mState);
        param.mValue0 = data->mValue0;
        param.mValue1 = data->mValue1;
        param.mIsRemote = 1;
        param.mPosition = data->mPosition;
        param.mChara = MP::Manager2::Instance()->GetTarget(data->mChara);
        // The host decides who gets the ball.
        bool request = 0;
        if (gimmick->GetKind() == GimmickCommon::KIND_CANNONBALL) {
            int start = 1;
            if (param.mValue1 <= 0) {
                gmk::Cannonball* ball = dynamic_cast<gmk::Cannonball*>(gimmick);
                if (data->mState == 2) {
                    request = 1;
                    start = param.mValue1 != -1;
                    if (id == gNetManager->GetHostId() && ball != 0) {
                        ball->SetUserPlayerId(id);
                    }
                } else if (data->mState == 3) {
                    if (param.mValue1 == -1) {
                        start = 0;
                        if (gNetManager->IsHost(gNetManager->GetMyId())) {
                            CharaTask* chara = param.mChara;
                            if (chara != 0 && chara->HasCannonball()) {
                                chara->mCannonball = 0;
                            }
                            if (ball != 0 && id == ball->GetUserPlayerId()) {
                                ball->SetUserPlayerId(0xFF);
                                param.mValue1 = 0;
                                EventHookList::GetInstance()->SetEnabled(1);
                                gimmick->ScriptTrigger(&param);
                                EventHookList::GetInstance()->SetEnabled(0);
                                param.mValue1 = -1;
                            }
                        }
                    } else {
                        CharaTask* chara = param.mChara;
                        if (chara != 0) {
                            chara->mCannonball = 0;
                        }
                        if (ball != 0) {
                            ball->SetUserPlayerId(0xFF);
                        }
                    }
                } else if (data->mState == 5) {
                    CharaTask* chara = param.mChara;
                    if (chara != 0) {
                        chara->mCannonball = 0;
                    }
                    if (ball != 0) {
                        ball->SetUserPlayerId(0xFF);
                    }
                }
            }
            if (!(request && gNetManager->IsHost(gNetManager->GetMyId())) && start) {
                gimmick->ScriptTrigger(&param);
            }
        } else {
            gimmick->ScriptTrigger(&param);
        }
        if (gNetManager->IsHost(gNetManager->GetMyId()) == 1) {
            if (request == 1) {
                gmk::Cannonball* ball = dynamic_cast<gmk::Cannonball*>(gimmick);
                if (ball != 0) {
                    atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
                    AnswerData* answer = packet.GetData();
                    answer->mSequence = data->mSequence;
                    if (ball->GetUserPlayerId() == 0xFF) {
                        answer->mValues[0] = data->mGimmick;
                        answer->mValues[1] = data->mNo;
                        ball->SetUserPlayerId(id);
                        gimmick->ScriptTrigger(&param);
                    } else {
                        answer->mValues[0] = -1;
                        answer->mValues[1] = -1;
                    }
                    ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
                    MP::Manager2::Instance()->mFlushRequest = 1;
                    MP::Manager2::Instance()->mFlushId = id;
                    MP::Manager2::Instance()->mFlushReliable = 1;
                }
            } else if (gimmick->GetKind() == GimmickCommon::KIND_DROP_ITEM && data->mState == 5) {
                gmk::DropItem* item = dynamic_cast<gmk::DropItem*>(gimmick);
                if (item != 0) {
                    atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
                    AnswerData* answer = packet.GetData();
                    answer->mSequence = data->mSequence;
                    if (item->mOwnerPlayerId == 0xFF) {
                        answer->mValues[0] = data->mGimmick;
                        answer->mValues[1] = data->mNo;
                        item->mOwnerPlayerId = id;
                    } else {
                        answer->mValues[0] = -1;
                        answer->mValues[1] = -1;
                    }
                    ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
                    MP::Manager2::Instance()->mFlushRequest = 1;
                    MP::Manager2::Instance()->mFlushId = id;
                    MP::Manager2::Instance()->mFlushReliable = 1;
                }
            }
        }
        EventHookList::GetInstance()->SetEnabled(1);
        break;
    }
}

// 0x804EF9B8, name descriptive: message handler, reaction to a hit
void OnDamage() {
    CharaTask* chara;
    gmk::Cannonball* ball;
    unsigned int flags;
    const DamageData* data;
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    data = (const DamageData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    chara = MP::Manager2::Instance()->GetTarget(data->mTarget);
    if (chara == 0) {
        return;
    }
    flags = data->mFlags;
    ball = chara->mCannonball;
    if (chara != 0 && chara->IsPlayer()) {
        if ((flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED && chara->GetGuard()) {
            if (!chara->GetStatus()->IsDefenseDown() &&
                (flags & AttackInfo::FLAG_IGNORE_GUARD) != AttackInfo::FLAG_IGNORE_GUARD) {
                flags |= AttackInfo::FLAG_GUARDED;
            }
        }
        if ((flags & AttackInfo::FLAG_DIVING) != AttackInfo::FLAG_DIVING &&
            chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            (chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_COVER_SLIP ||
             chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_DIVE)) {
            flags |= AttackInfo::FLAG_DIVING;
        }
    }
    EventHookList::GetInstance()->SetEnabled(0);
    chara->StartHitReaction(data->mHitId, data->mDirection, data->mPosition, data->mTime, flags, 0);
    EventHookList::GetInstance()->SetEnabled(1);
    if (ball != 0 && !chara->HasCannonball()) {
        gmk::ScriptParam param;
        param.mState = 3;
        param.mChara = chara;
        ball->ScriptTrigger(&param);
    }
}

// 0x804EFC98, name descriptive: message handler, explosion
void OnExplosion() {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const SkillEffectData* data = (const SkillEffectData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    CharaTask* chara = MP::Manager2::Instance()->GetTarget(data->mChara);
    if (BattleTask::instance_ == 0) {
        return;
    }
    const db::Skill* skill = db::GetSkill(data->mSkill);
    if (skill == 0) {
        return;
    }
    EventHookList::GetInstance()->SetEnabled(0);
    BattleTask::Order()->PlayExplosion(chara, skill, data->mPosition, data->mDirection, 0, data->mUseOwnSkill, 1.0f);
    EventHookList::GetInstance()->SetEnabled(1);
}

// MESSAGE_PLAY_MESSAGE.
// 0x804EFE9C, name descriptive.
void OnVoice(PlayerInfo* player) {
    if (gNetManager != 0 && ManagerMP::Instance()->GetPacketPack() != 0 &&
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() != 0) {
        const VoiceData* data = (const VoiceData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->Play(data->mVoice, 1.0f, data->mStartOffset, 1);
        }
    }
}

// MESSAGE_APPLY_ITEM and MESSAGE_APPLY_SKILL.
// 0x804EFF78, name descriptive.
void OnHit(PlayerInfo* player, unsigned char type) {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_MP_RESULT) {
        return;
    }
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const HitData* data = (const HitData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    CharaTask* attacker = MP::Manager2::Instance()->GetTarget(data->mAttacker);
    CharaTask* target = MP::Manager2::Instance()->GetTarget(data->mTarget);
    if (target == 0) {
        return;
    }
    if (BattleTask::instance_ != 0 && IsDirectAttack(db::GetSkill(data->mSkill))) {
        BattleTask::instance_->AddHate(target, attacker, 90, -1);
        BattleTask::instance_->RemoveDamageHate(attacker, target, 0);
    }
    EventHookList::GetInstance()->SetEnabled(0);
    if (attacker != 0) {
        attacker->GetStatus()->mSPs.clear();
        for (int i = 0; i < MP::Manager2::Instance()->GetWeaponSPNum(); i++) {
            if (data->mSPs[i].mType != db::wp::SP_TYPE_NONE) {
                attacker->GetStatus()->AddSP(data->mSPs[i]);
                BattleTask::instance_->AddWeaponSPLog(&data->mSPs[i], attacker);
            }
        }
    }
    Battle::ApplyResult result;
    if (type == FUNC_APPLY_SKILL) {
        const db::Skill* skill = db::GetSkill(data->mSkill);
        if (skill != 0) {
            unsigned int flags = data->mFlags;
            if (target != 0 && target->IsPlayer()) {
                if ((flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED && target->GetGuard()) {
                    if (!target->GetStatus()->IsDefenseDown() &&
                        (flags & AttackInfo::FLAG_IGNORE_GUARD) != AttackInfo::FLAG_IGNORE_GUARD) {
                        flags |= AttackInfo::FLAG_GUARDED;
                    }
                }
                if ((flags & AttackInfo::FLAG_DIVING) != AttackInfo::FLAG_DIVING &&
                    target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                    (target->GetCtrlModeSub() == CharaTask::CTRL_SUB_DIVE ||
                     target->GetCtrlModeSub() == CharaTask::CTRL_SUB_COVER_SLIP)) {
                    flags |= AttackInfo::FLAG_DIVING;
                }
            }
            if ((skill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP &&
                !target->CheckFlag(CharaTask::CHARA_FLAG_NO_SLIP)) {
                if (target->HasCannonball()) {
                    EventHookList::GetInstance()->SetEnabled(1);
                    target->ReleaseCannonball();
                    EventHookList::GetInstance()->SetEnabled(0);
                }
                target->StartSlip(1);
            }
            int damage = 1;
            if (skill->mId != db::SKILL_ID_PRANK_ARROW) {
                if (attacker != 0) {
                    target->SetComboAttacker(attacker, data->mComboCount);
                }
                result.mComboCount = target->mComboCount;
                Battle::ApplyFactor option;
                option.mComboCount = target->mComboCount;
                option.mAttackPowerRate = data->mAttackPowerRate;
                if (target->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) && skill->mId != db::SKILL_ID_REVIVAL) {
                    damage = 0;
                }
                if ((target->GetStatus()->mSkillFlags & db::Skill::FLAG_NO_DAMAGE) == db::Skill::FLAG_NO_DAMAGE &&
                    !IsHealMagic(skill) &&
                    (skill->mId == db::SKILL_ID_STICKY_ARROW_ENEMY ||
                     skill->mId == db::SKILL_ID_PARALYSIS_ARROW_ENEMY)) {
                    damage = 0;
                }
                if (damage) {
                    Battle::ApplySkillChara(&result, skill, attacker, target, flags, option, 0, 0);
                    if (MP::Manager2::Instance()->GetMode() == GAME_MODE_RAID && attacker != 0 &&
                        attacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_HP_REC) != 0 &&
                        !target->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                        Battle::ApplyResult extra;
                        extra.mKind = Battle::ApplyResult::KIND_HIT;
                        int percent = attacker->GetStatus()->CalcWeaponSPTotal(db::wp::SP_TYPE_HP_REC, -1);
                        float rate = percent > 0 ? percent / 100.0f : 2.0f;
                        extra.mAmount -= (int)(result.mAmount * rate);
                        target->GetStatus()->ApplyDamage(extra.mAmount, 0, 0);
                        atn::Vector3 position = target->GetPosition();
                        position += atn::Vector3(0.0f, 10.0f, 0.0f);
                        BattleTask::instance_->PopupDamage(extra, position, target, target, 0, 0);
                    }
                }
                if (attacker != 0 && IsAttackSkill(skill)) {
                    AttackInfo info;
                    atn::Vector3 direction = attacker->GetPosition() - target->GetDamagePosition(0);
                    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                        direction.Normalize();
                        direction *= target->GetCollisionRadius();
                    } else {
                        direction.Set(0.0f, 0.0f, target->GetCollisionRadius());
                        direction.Transform(atn::EulerMatrix(target->GetRotation()));
                    }
                    info.mHitPosition = direction + target->GetDamagePosition(0);
                    info.mDirection = -direction.GetNormalize();
                    info.mAttacker = attacker;
                    info.mTarget = target;
                    info.mSkill = skill;
                    info.mKind = AttackInfo::KIND_ATTACK;
                    info.mFlags = flags;
                    info.mResultFlags = flags;
                    if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
                        info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
                    } else {
                        info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
                    }
                    if (BattleTask::instance_ != 0) {
                        BattleTask::instance_->PlayAttackHitEff(info);
                        BattleTask::instance_->PlayAttackHitSe(info);
                    }
                    if (result.mAmount > 0) {
                        target->mHideFrame = 0;
                    }
                }
            }
            if (skill->mCondition.Check(CharaStatus::COND_DIZZY) &&
                target->GetStatus()->CheckCondition(CharaStatus::COND_DIZZY)) {
                target->StartPiyo(-target->GetDirection(), 0,
                                  (skill->mFlags & db::Skill::FLAG_PERMANENT_CONDITION) != 0);
            }
            if (damage) {
                BattleTask* battle = BattleTask::instance_;
                if (battle != 0 &&
                    (skill->mFlags & db::Skill::FLAG_NO_DAMAGE_POPUP) != db::Skill::FLAG_NO_DAMAGE_POPUP &&
                    skill->mType != db::Skill::TYPE_SUPPORT_CIRCLE && skill->mType != db::Skill::TYPE_RECOVER_CIRCLE &&
                    skill->mType != db::Skill::TYPE_SUPPORT && skill->mId != db::SKILL_ID_ACCELERATE &&
                    skill->mId != db::SKILL_ID_ONLINE_ANCIENT_BARRIER) {
                    battle->PopupDamage(result, target->GetPopupDefaultPos(), attacker, 0, flags, 0);
                }
            }
        }
    } else if (type == FUNC_APPLY_ITEM) {
        const db::Item* item = db::GetItem(data->mSkill);
        if (item != 0) {
            ApplyItem(&result, item, attacker, target, data->mFlags);
        }
    }
    EventHookList::GetInstance()->SetEnabled(1);
    if (target->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
        if (!(target->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
              (target->GetCtrlModeSub() == CharaTask::CTRL_SUB_KNOCKDOWN ||
               target->GetCtrlModeSub() == CharaTask::CTRL_SUB_FALL_DEAD))) {
            target->StartKnockdown(atn::Vector3(0.0f, 0.1f, 0.0f), -1, 0);
        }
        target->SetDead();
    }
    PlayerInfo* targetPlayer = MP::Manager2::Instance()->FindPlayerByChara(target);
    ListEntry* entry = MP::Manager2::Instance()->FindEntryByChara(target);
    // The console that moves the target counts the defeat.
    if ((targetPlayer != 0 && (targetPlayer->mIsOwn == 1 || MP::Manager2::Instance()->IsOwnComPlayer(targetPlayer))) ||
        (entry != 0 && entry->mIsLocal == 1)) {
        if (result.mDefeated) {
            MP::Manager2::Instance()->NotifyDefeat(attacker, target);
            if (MP::Manager2::Instance()->FindPlayerByChara(attacker) != 0 &&
                MP::Manager2::Instance()->FindPlayerByChara(target) != 0) {
                atn::net::Packet<DamagedData> packet(MESSAGE_PLAYER_SCORE);
                DamagedData* defeat = packet.GetData();
                defeat->mAttacker = data->mAttacker.mId;
                defeat->mTarget = data->mTarget.mId;
                ManagerMP::Instance()->GetPacketPack()->AddMessage(data->mAttacker.mId & 0xF, MESSAGE_PLAYER_SCORE,
                                                                   defeat, 1);
            }
        }
    }
}

// MESSAGE_RULE_STAGE.
// 0x804F106C, name descriptive.
void OnStage() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mStage = *data;
}

// MESSAGE_RULE_TIME_LIMIT.
// 0x804F1128, name descriptive.
void OnTimeLimit() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mTimeLimit = *data;
    if (Manager2::instance_->mState.GetState() == STATE_PLAY && Manager2::instance_->GetMode() == GAME_MODE_RAID) {
        if (GameBgm::instance_ != 0) {
            GameBgm::instance_->ChangeBgm(1341, 0.7f, 15, 1, 0);
        }
        if ((gNetManager->GetUserData()->GetSetting()->mHelpFlags & 1) == 1 &&
            (gNetManager->GetUserData()->GetSetting()->mHelpFlags & 2) == 2) {
            return;
        }
        if ((gNetManager->GetUserData()->GetSetting()->mHelpFlags & 1) != 1) {
            gNetManager->GetUserData()->GetSetting()->mHelpFlags |= 1;
        } else if ((gNetManager->GetUserData()->GetSetting()->mHelpFlags & 2) != 2) {
            gNetManager->GetUserData()->GetSetting()->mHelpFlags |= 2;
        }
        if (GameTask::instance_ != 0) {
            SetConfig::instance_->mEventUI.mShowTutorial = 1;
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_ONLINE_RAID_RULE);
            SetConfig::instance_->mEventUI.mShowTutorial = 0;
        }
    }
}

// MESSAGE_RULE_SCORE_LIMIT.
// 0x804F12A4, name descriptive.
void OnScoreLimit() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mScoreLimit = *data;
}

// MESSAGE_RULE_GAMESTART.
// 0x804F1360, name descriptive.
void OnRule() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const RuleData* data = (const RuleData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mPlayStage = data->mStage;
    Manager2::instance_->mRule.mTimeLimit = data->mTimeLimit;
    Manager2::instance_->mRule.mScoreLimit = data->mScoreLimit;
    memcpy(Manager2::instance_->mRule.mStartPoints, data->mStartPoints, sizeof(data->mStartPoints));
    memcpy(Manager2::instance_->mRule.mItemIndices, data->mItemIndices, sizeof(data->mItemIndices));
    Manager2::instance_->mRule.mRandom = data->mRandom;
    Manager2::instance_->mRule.mIsDecided = 1;
}

// 0x804F147C, name descriptive: message handler, player is ready
void OnReady(PlayerInfo* player) {
    player->mReady = 1;
}

// 0x804F148C, name descriptive: message handler, player is not ready
void OnNotReady(PlayerInfo* player) {
    player->mReady = 0;
}

// 0x804F149C, name descriptive: message handler, team
void OnTeam(PlayerInfo* player) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    player->mTeam = *data;
}

// Takes over the teams and characters that the host has sent.
inline void SetPlayers(const unsigned char* teams, const signed char* charas) {
    for (int i = 0; i < MP::Manager2::Instance()->GetPlayerNum(); i++) {
        PlayerInfo* other = Manager2::instance_->GetPlayer(i);
        if (other != 0) {
            other->mTeam = teams[i];
            other->mSetting.mChara = charas[i];
        }
    }
}

// MESSAGE_PLAYER_INFO and MESSAGE_PLAYER_INFO_FOR_HOST.
// 0x804F1568, name descriptive.
void OnPlayerState(PlayerInfo* player, unsigned char type) {
    if (MP::Manager2::Instance()->mIsGameStarting == 1) {
        return;
    }
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const PlayerStateData* data = (const PlayerStateData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    player->mReady = data->mFlags.mReady;
    player->mMapVote = data->mFlags.mMapVote;
    player->mMapNumber = data->mFlags.mMapNumber;
    player->mIsStartLocked = data->mFlags.mIsStartLocked;
    if (gNetManager->IsHost(player->mId) == 1) {
        player->mSetting = data->mSetting;
        player->mTeam = data->mFlags.mTeam;
        player->mLobbyState = data->mFlags.mLobbyState;
    }
    if (type == FUNC_PLAYER_INFO_FOR_HOST) {
        const LobbyStateData* data = (const LobbyStateData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
        if (MP::Manager2::Instance()->GetMyPlayerInfo() != 0) {
            SetPlayers(data->mTeams, data->mCharas);
        }
    } else {
        PlayerInfo* own = MP::Manager2::Instance()->GetMyPlayerInfo();
        if (own != 0) {
            own->mAnsweredMask |= 1 << player->mId;
        }
    }
}

// MESSAGE_PLAYER_INFO_PROTECTOR.
// 0x804F1954, name descriptive.
void OnEquip(PlayerInfo* player) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const EquipData* data = (const EquipData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    switch (data->mSlot) {
    case 0:
        (EquipBase&)player->mEquip.mEquip0 = data->mBase;
        break;
    case 1:
        (EquipBase&)player->mEquip.mEquip1 = data->mBase;
        break;
    case 2:
        (EquipBase&)player->mEquip.mEquip2 = data->mBase;
        break;
    case 3:
        (EquipBase&)player->mEquip.mEquip3 = data->mBase;
        break;
    }
}

// MESSAGE_PLAYER_INFO_WEAPON.
// 0x804F1CA4, name descriptive.
void OnWeapon(PlayerInfo* player) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const WeaponData* data = (const WeaponData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    player->mEquip.mWeapon[data->mSlot] = data->mWeapon;
}

// MESSAGE_PLAYER_INFO_STATUS.
// 0x804F1D74, name descriptive.
void OnPlayerStatus(PlayerInfo* player) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const PlayerStatus* data = (const PlayerStatus*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    player->mStatus = *data;
}

// 0x804F1F28, name descriptive: message handler, player has loaded
void OnLoaded(PlayerInfo* player) {
    player->mLoaded = 1;
}

// MESSAGE_PLAYER_PLAY_END: the match is over for a player.
// 0x804F1F38, name descriptive.
void OnPlayEnd(PlayerInfo* player) {
    int i;
    Manager2* manager = Manager2::instance_;
    player->mPlayEnd = 1;
    if (player->mChara != 0) {
        player->mChara->SetTaskPause(0);
    }
    for (i = 0; i < (int)manager->mPlayers.size(); i++) {
        PlayerInfo* other = &manager->mPlayers[i];
        if (manager->IsComPlayer(other) && (unsigned char)(other->mId & 0xF) == player->mId) {
            other->mPlayEnd = 1;
            if (other->mChara != 0) {
                other->mChara->SetTaskPause(0);
            }
        }
    }
    Manager2::instance_->mLoadSequences[player->mId & 0xF] = 1;
}

// MESSAGE_ENEMY_STATUS and MESSAGE_ENEMY_STATUS_SP.
// 0x804F2044, name descriptive.
void OnEnemyStatus(unsigned char type) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const CharaData* data = (const CharaData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (!data->mChara.mIsEntry) {
        Manager2* manager = Manager2::instance_;
        PlayerInfo* player = manager->FindComputerPlayer(data->mId);
        ManagerMP::Instance()->GetPacketPack()->DebugPrint(player != 0, "enemy_status\n");
        if (data->mId != ManagerMP::Instance()->GetMyId() && player->mChara != 0) {
            ApplyCharaPacket(&data->mChara, player->mChara);
        }
    } else {
        BattleCharaTask* chara = (BattleCharaTask*)Manager2::instance_->mEntries[data->mId].mChara;
        if (chara != 0) {
            ApplyCharaPacket(&data->mChara, chara);
            if (type == FUNC_ENEMY_STATUS_SP) {
                switch (chara->GetSpecialType()) {
                case SpecialEnemyBase::TYPE_EM203_RED_MP:
                case SpecialEnemyBase::TYPE_EM204_BIG:
                case SpecialEnemyBase::TYPE_EM204_MP:
                case SpecialEnemyBase::TYPE_EM205:
                case SpecialEnemyBase::TYPE_EM206_MP:
                case SpecialEnemyBase::TYPE_EM302_MP:
                case SpecialEnemyBase::TYPE_EM303_MP:
                case SpecialEnemyBase::TYPE_EM305_MP:
                case SpecialEnemyBase::TYPE_EM306:
                case SpecialEnemyBase::TYPE_EM309_SIMPLE: {
                    const EnemyData* enemy = (const EnemyData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
                    SpecialEnemyBase* special = (SpecialEnemyBase*)chara;
                    ALIGN(8) char state[sizeof(enemy->mSync)] = {};
                    atn::net::FromWire(special->GetSyncLayout(), state, enemy->mSync);
                    special->SetSyncState((const SpecialEnemyBase::SyncState*)state);
                    break;
                }
                }
            }
        }
    }
}

// MESSAGE_ENEMY_SYNC.
// 0x804F225C, name descriptive.
void OnEnemySync() {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const StatusData* data = (const StatusData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (!data->mIsEntry) {
        Manager2* manager = Manager2::instance_;
        PlayerInfo* player = manager->FindComputerPlayer(data->mId);
        ManagerMP::Instance()->GetPacketPack()->DebugPrint(player != 0, "enemy_sync\n");
        if (player->mChara != 0) {
            player->mChara->GetStatus()->mHP = data->mHP;
        }
        player->mScore.SetScore(data->mScore);
        player->mDefeatNum = data->mDefeatNum;
        player->mDeathNum = data->mDeathNum;
        player->mUnk0D0_00002000 = data->mUnk08_40;
        player->mIsEndPhase = data->mIsEndPhase;
    } else {
        ListEntry* entry = &Manager2::instance_->mEntries[data->mId];
        CharaTask* chara = entry->mChara;
        if (chara != 0) {
            Manager2::instance_->SetOwnDamage(1);
            if (chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) && data->mHP > 0) {
                ReviveSlotChara(entry);
            } else if (!chara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD) && data->mHP <= 0) {
                KillSlotChara(entry);
            }
            Manager2::instance_->SetOwnDamage(0);
            chara->GetStatus()->mHP = data->mHP;
        }
    }
}

// MESSAGE_ENEMY_UPDATE_LOC and MESSAGE_ENEMY_UPDATE_LOC_MOT1.
// 0x804F2454, name descriptive.
void OnEnemyUpdateLoc(unsigned char type) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const CharaMoveData* data = (const CharaMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (!data->mIsEntry) {
        CharaSlot* player = Manager2::instance_->FindComputerPlayer(data->mId);
        ManagerMP::Instance()->GetPacketPack()->DebugPrint(player != 0, "enemy_update_loc(%x)(%x)(%x)\n", data->mId,
                    Manager2::instance_->mUnk5C0, Manager2::instance_->mState);
        if (ApplyMoveData(player, (const CharaMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer()) == true) {
            const CharaMoveData* move = (const CharaMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
            ApplyMotionPacket(&move->mMotion, player->mChara->GetModel(), 0);
            player->mChara->GetModel()->SetActiveSetNum(1);
        }
    } else {
        CharaTask* chara = Manager2::instance_->mEntries[data->mId].mChara;
        if (chara != 0) {
            chara->SetPosition(data->mPosition);
            atn::Vector3 move = data->mMove;
            if (move.GetSquareLength() > 900.0f) {
                chara->SetNetMove(atn::constant::VEC3_ZERO);
            } else {
                chara->SetNetMove(move);
            }
            chara->SetRotation(atn::Vector3(0.0f, data->mAngle, 0.0f));
            chara->mNetTurn = data->mTurn;
            chara->SetNetReferenceTranslation(data->mReferenceTranslation);
            atn::Vector3 direction = data->mAimDirection;
            if (direction.Dot(chara->GetAimDirection()) > 0.70710677f) {
                direction = atn::Lerp(chara->GetAimDirection(), direction, 0.5f);
            }
            chara->SetAimDirection(direction);
            chara->mNetMoved = 1;
            if (type == FUNC_ENEMY_UPDATE_LOC_MOT1) {
                const CharaMoveData* move = (const CharaMoveData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
                ApplyMotionPacket(&move->mMotion, chara->GetModel(), 0);
                chara->GetModel()->SetActiveSetNum(1);
                if (!chara->GetModel()->mMotionSets[0].mLoop &&
                    chara->GetModel()->GetMotionNo(0) != chara->mMotionCommand.GetMotionNo() &&
                    chara->GetModel()->GetMotionFrame(0) > 0.0f) {
                    // The commands of the frames that were left out.
                    float frame = chara->GetModel()->GetMotionFrame(0);
                    float speed = chara->GetModel()->GetMotionSpeed(0);
                    chara->GetModel()->SetMotionFrame(0, 0.0f);
                    chara->GetModel()->SetMotionSpeed(0, frame);
                    chara->mMotionCommand.Update();
                    chara->GetModel()->SetMotionFrame(0, frame);
                    chara->GetModel()->SetMotionSpeed(0, speed);
                }
            }
        }
    }
}

// 0x804F2998, name descriptive: message handler, hit on an enemy
void OnEnemyHit() {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    const EnemyHitData* data = (const EnemyHitData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    CharaTask* attacker = MP::Manager2::Instance()->GetTarget(data->mAttacker);
    BattleCharaTask* target = (BattleCharaTask*)MP::Manager2::Instance()->GetTarget(data->mTarget);
    if (target != 0 && !target->GetRemote()) {
        switch (target->GetSpecialType()) {
        case SpecialEnemyBase::TYPE_EM203_RED_MP:
        case SpecialEnemyBase::TYPE_EM204_BIG:
        case SpecialEnemyBase::TYPE_EM204_MP:
        case SpecialEnemyBase::TYPE_EM205:
        case SpecialEnemyBase::TYPE_EM206_MP:
        case SpecialEnemyBase::TYPE_EM302_MP:
        case SpecialEnemyBase::TYPE_EM303_MP:
        case SpecialEnemyBase::TYPE_EM305_MP:
        case SpecialEnemyBase::TYPE_EM306:
        case SpecialEnemyBase::TYPE_EM309_SIMPLE: {
            AttackInfo info;
            info.mSkill = db::GetSkill(data->mSkill);
            info.mAttacker = attacker;
            info.mTarget = target;
            info.mResultFlags = data->mResultFlags;
            info.mKind = data->mKind;
            info.mArmsCategory = data->mArmsCategory;
            info.mDamageSphereNo = data->mDamageSphereNo;
            info.mIsGuarded = data->mIsGuarded;
            ((SpecialEnemyBase*)target)->DamagedSub(info);
            break;
        }
        }
    }
}

// MESSAGE_PLAYER_WEAPON_TEMP.
// 0x804F2C48, name descriptive.
void OnSpecialArms(PlayerInfo* player) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (player->mChara != 0) {
        if (*data > 0) {
            player->mChara->EquipSpecialArms(0, *data, 0);
        } else {
            player->mChara->RemoveSpecialArms(0);
        }
    }
}

// 0x804F2CE8, name descriptive: message FUNC_RESOLVE_TEAM_BALANCE, does nothing.
void OnResolveTeamBalance() {
}

// 0x804F2CEC, name descriptive: message handler, passes the message to the network
void OnNetPlayer(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnPlayerInfo(
        id, (const atn::net::Manager::Player*)ManagerMP::Instance()->GetPacketPack()->GetBuffer());
}

// 0x804F2DB0, name descriptive: message handler, passes the message to the network
void OnNetPlay(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnPlay(id, 0);
}

// 0x804F2E40, name descriptive: message handler, passes the message to the network
void OnNetJoined(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnJoined(id, 0);
}

// 0x804F2ED0, name descriptive: message handler, passes the message to the network
void OnNetKick(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnCloseConnection(id, ManagerMP::Instance()->GetPacketPack()->GetBuffer());
}

// 0x804F2F94, name descriptive: message handler, passes the message to the network
void OnNetClose(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnClose(id, 0);
}

// 0x804F3024, name descriptive: message handler, passes the message to the network
void OnNetOpen(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    atn::net::Manager::OnOpen(id, 0);
}

// MESSAGE_RULE_PLAYER_NUMBER.
// 0x804F30B4, name descriptive.
void OnPlayerNumber() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const signed char* data = (const signed char*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mPlayerNumber = *data;
}

// MESSAGE_BOT_ON_TEAM.
// 0x804F3174, name descriptive.
void OnSlots() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const SlotData* data = (const SlotData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    memcpy(Manager2::instance_->mSlotIds, data->mIds, sizeof(data->mIds));
    memcpy(Manager2::instance_->mSlotCharas, data->mCharas, sizeof(data->mCharas));
}

// MESSAGE_ACK: the answer to a message.
// 0x804F325C, name descriptive.
void OnAnswer() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const AnswerData* data = (const AnswerData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    PendingMessage* pending = Manager2::instance_->FindPending(data->mSequence);
    if (pending != 0) {
        pending->mState = PendingMessage::ANSWERED;
        pending->mTime = 300;
        memcpy(pending->mValues, data->mValues, sizeof(pending->mValues));
    }
}

// MESSAGE_QUERY_TEAM_REQUEST: a player wants to change the team.
// 0x804F34B8, name descriptive.
void OnTeamRequest(PlayerInfo* player, unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    if (gNetManager->IsHost(gNetManager->GetMyId())) {
        const TeamData* data = (const TeamData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
        atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
        AnswerData* answer = packet.GetData();
        answer->mSequence = data->mSequence;
        answer->mValues[0] = Manager2::instance_->SetPlayerTeam(player, data->mTeam);
        ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
        Manager2::instance_->mFlushRequest = 1;
        Manager2::instance_->mFlushId = id;
        Manager2::instance_->mFlushReliable = 1;
    }
}

// 0x804F36F8, name descriptive: message FUNC_REQUEST_CHARACTER, does nothing.
void OnRequestCharacter(PlayerInfo* player, unsigned int id) {
}

// Message FUNC_NOTIFY_CHARACTER: a player has chosen a character.
// 0x804F36FC, name descriptive.
void OnNotifyCharacter(PlayerInfo* player) {
    if (Manager2::instance_->mIsGameStarting == 1) {
        return;
    }
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    if (gNetManager->IsHost(gNetManager->GetMyId())) {
        const signed char* data = (const signed char*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
        player->mSetting.mChara = *data;
        player->mPrevChara = *data;
    }
}

// MESSAGE_PLAYER_BEATABLE: a player gets or loses the protection.
// 0x804F3884, name descriptive.
void OnProtection() {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const PlayerFlagData* data = (const PlayerFlagData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    PlayerInfo* player = Manager2::instance_->FindPlayerById(data->mId);
    unsigned char on = data->mOn;
    if (player != 0 && player->mChara != 0) {
        if (on) {
            player->mProtectionFlags |= CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE | CharaParamBase::FLAG_NO_MAGIC_DAMAGE;
            CharaTask* chara = player->mChara;
            if (chara != 0) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_ONLINE_INVINCIBLE);
                player->mChara->AddBufferedSkill(skill, 0, 9999, chara, 0);
            }
        } else {
            player->mProtectionFlags &= ~(CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE |
                                          CharaParamBase::FLAG_NO_MAGIC_DAMAGE);
            CharaTask* chara = player->mChara;
            if (chara != 0) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_ONLINE_INVINCIBLE);
                player->mChara->RemoveBufferedSkill(skill, chara);
            }
        }
    }
}

// MESSAGE_PLAYER_LIFE: a player dies or comes back.
// 0x804F39D8, name descriptive.
void OnPlayerLife() {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const PlayerLifeData* data = (const PlayerLifeData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    PlayerInfo* player = Manager2::instance_->FindPlayerById(data->mId);
    if (player == 0) {
        return;
    }
    if (data->mDead) {
        if (player->mChara != 0) {
            player->mChara->GetStatus()->mLife = data->mLife;
            player->mChara->GetStatus()->mCondition |= CharaStatus::COND_DEAD;
        }
    } else if (player->mChara != 0) {
        ReviveSlotChara(player);
        player->mChara->GetStatus()->mCondition &= ~CharaStatus::COND_DEAD;
    }
}

// MESSAGE_RULE_MATCH_TYPE.
// 0x804F3AF4, name descriptive.
void OnLifeRule() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const unsigned char* data = ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->mRule.mLifeRule = *data;
}

// MESSAGE_PLAYER_WARP: the characters go back to their start positions.
// 0x804F3BB0, name descriptive.
void OnResetPositions() {
    if (MP::Manager2::Instance()->mState.GetState() != STATE_PLAY) {
        return;
    }
    for (int i = 0; i < MP::Manager2::Instance()->GetPlayerNum(); i++) {
        PlayerInfo* player = Manager2::instance_->GetPlayer(i);
        if (player->mValid && player->mChara != 0 &&
            (player->mIsOwn == 1 || MP::Manager2::Instance()->IsOwnComPlayer(player))) {
            MP::Manager2::Instance()->SetStartPosition(player->mChara, 1, 0);
        }
    }
}

// MESSAGE_CHAT.
// 0x804F3D84, name descriptive.
void OnMessage(PlayerInfo* player) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const VoiceNoData* data = (const VoiceNoData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2::instance_->ShowMessage(player, data->mChara, data->mNo);
}

// MESSAGE_ENEMY_REINFORCE: an enemy comes back.
// 0x804F3E54, name descriptive.
void OnEnemyRevive() {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const int* data = (const int*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    int entryNo = *data;
    if (entryNo < 0 || (int)Manager2::instance_->mEntries.size() <= entryNo) {
        return;
    }
    ListEntry* entry = &Manager2::instance_->mEntries[entryNo];
    if (entry->mChara != 0) {
        ReviveSlotChara(entry);
    }
}

// A player has defeated another one.
// 0x804F3EF0, name descriptive.
void OnDefeat() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const DamagedData* data = (const DamagedData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    PlayerInfo* attacker = MP::Manager2::Instance()->FindPlayerById(data->mAttacker);
    PlayerInfo* target = MP::Manager2::Instance()->FindPlayerById(data->mTarget);
    if (attacker != 0 && target != 0 && attacker->mChara != 0 && target->mChara != 0 &&
        !attacker->mChara->IsSameSide(target->mChara, 1)) {
        int score = 10;
        if (MP::Manager2::Instance()->IsComPlayer(target)) {
            score /= 2;
        }
        if (MP::Manager2::Instance()->IsLastMinute()) {
            score *= 2;
        }
        score += MAX(MP::Manager2::Instance()->GetTeamNum(target->mChara) -
                         MP::Manager2::Instance()->GetTeamNum(attacker->mChara),
                     0) *
                 5;
        int old = attacker->mScore.GetScore();
        MP::Manager2::Instance()->AddScore(attacker->mChara, score);
        if (old < attacker->mScore.GetScore()) {
            attacker->mDefeatNum++;
        }
        if (attacker == MP::Manager2::Instance()->GetMyPlayerInfo()) {
            MP::Manager2::Instance()->SayMessage(gNetManager->GetUserData()->GetSetting()->mVoiceNos[3]);
        }
    }
}

// MESSAGE_PLAYER_RESULT_ITEM_ID: the item that a player has won.
// 0x804F472C, name descriptive.
void OnResultItem() {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const ReceivedResultItem* data = (const ReceivedResultItem*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    if (data->mId <= 7) {
        Manager2::instance_->GetResult()->mPlayerItemIds[data->mId] = data->mItem;
    }
}

// MESSAGE_SYNCALLMESSAGE_HOST and MESSAGE_SYNCALLMESSAGE_LOBBY_HOST.
// 0x804F4800, name descriptive.
void OnLobbyData(PlayerInfo* player, unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    if (Manager2::instance_->mState.GetState() == STATE_PLAY && Manager2::instance_->GetPlayStep() != 0) {
        return;
    }
    const LobbyData* data = (const LobbyData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    for (int i = 0; i < Manager2::instance_->GetPlayerNum(); i++) {
        PlayerInfo* other = MP::Manager2::Instance()->GetPlayer(i);
        other->mPrevChara = data->mPrevCharas[i];
        other->mPrevTeam = data->mPrevTeams[i];
    }
    if (data->mType != 2) {
        Manager2::instance_->mRule.mStage = data->mStage;
    }
    Manager2::instance_->mRule.mTimeLimit = data->mTimeLimit;
    Manager2::instance_->mRule.mPlayerNumber = data->mPlayerNumber;
    Manager2::instance_->mRule.mLifeRule = data->mLifeRule;
    Manager2::instance_->mGameMode = data->mMode;
    Manager2::instance_->SetComPlayerMax(data->mComPlayerMax);
    Manager2::instance_->SetUseHealer(data->mUseHealer);
    Manager2::instance_->mLobbyTimer = data->mLobbyTimer;
    player->mReady = data->mFlags.mReady;
    player->mMapVote = data->mFlags.mMapVote;
    player->mMapNumber = data->mFlags.mMapNumber;
    player->mIsStartLocked = data->mFlags.mIsStartLocked;
    if (gNetManager->IsHost(player->mId) == 1) {
        player->mSetting = data->mSetting;
        player->mTeam = data->mFlags.mTeam;
        player->mLobbyState = data->mFlags.mLobbyState;
    }
    if (Manager2::instance_->GetMyPlayerInfo() != 0) {
        SetPlayers(data->mTeams, data->mCharas);
    }
    Manager2::instance_->mRule.mCharaRule = data->mCharaRule;
    switch (data->mType) {
    case 0: {
        atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
        AnswerData* answer = packet.GetData();
        answer->mSequence = data->mSequence;
        ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
        Manager2::instance_->mFlushRequest = 1;
        Manager2::instance_->mFlushId = id;
        Manager2::instance_->mFlushReliable = 1;
        if (D2AMpMenuLobby::instance_ != 0) {
            D2AMpMenuLobby::instance_->SetRuleState(2);
        }
        break;
    }
    case 1:
        Manager2::instance_->mStepDone[0] = 1;
        break;
    }
}

// MESSAGE_SYNC_DUMMY.
// 0x804F4CBC, name descriptive.
void OnEquipEnd(unsigned int id) {
    if (gNetManager == 0 || ManagerMP::Instance()->GetPacketPack() == 0 ||
        ManagerMP::Instance()->GetPacketPack()->GetBuffer() == 0) {
        return;
    }
    const SequenceData* data = (const SequenceData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
    AnswerData* answer = packet.GetData();
    answer->mSequence = data->mSequence;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
    Manager2::instance_->mFlushRequest = 1;
    Manager2::instance_->mFlushId = id;
    Manager2::instance_->mFlushReliable = 1;
}

// MESSAGE_SYNC_COMPLETE.
// 0x804F4E20, name descriptive.
void OnSync(unsigned int id) {
    if (id < PLAYER_MAX) {
        Manager2::instance_->SetSyncFlag(id, 1);
    }
}

// MESSAGE_START_RESULT.
// 0x804F4E44, name descriptive.
void OnScores() {
    const ScoreData* data = (const ScoreData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    for (int i = 0; i < PLAYER_MAX; i++) {
        PlayerInfo* player = Manager2::instance_->GetPlayer(i);
        if (player != 0) {
            player->mScore.SetScore(data->mScores[i]);
        }
    }
    Manager2::instance_->GetResult()->mResult = data->mResult;
    Manager2::instance_->mIsTimeUp = data->mResult == 1;
    Manager2::instance_->SetPlayStep(3);
}

// MESSAGE_REQUEST_GAME_START.
// 0x804F4F44, name descriptive.
void OnReadyFlag(unsigned int id) {
    if (id < PLAYER_MAX) {
        Manager2::instance_->SetReadyFlag(id, 1);
    }
}

// MESSAGE_RESPONCE_GAME_START: the match starts.
// 0x804F4F68, name descriptive.
void OnStart() {
    Manager2::instance_->mState = 29;
    D2AMpMenu::instance_->SetState(D2AMpMenu::STATE_PLAY);
    D2AMpMenuCockpit::instance_->SetTaskPause(0);
    D2AMpMenuCockpit::instance_->SetState(D2AMpMenuCockpit::STATE_START);
    D2AMpMenuCockpit::instance_->SetTime(Manager2::instance_->mRule.mTimeLimit);
}

// MESSAGE_REQUEST_TIME: a player asks for the time.
// 0x804F4FC8, name descriptive.
void OnTimeRequest(unsigned int id) {
    if (Manager2::instance_->mState.GetState() != STATE_PLAY) {
        return;
    }
    const SequenceData* data = (const SequenceData*)ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    s64 time = OSGetTime() - Manager2::instance_->mStartTime;
    atn::net::Packet<AnswerData> packet(MESSAGE_ACK);
    AnswerData* answer = packet.GetData();
    // The high half comes first, as in an s64 of the Wii.
    answer->mValues[0] = (int)(u32)((u64)time >> 32);
    answer->mValues[1] = (int)(u32)time;
    answer->mSequence = data->mSequence;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(id, MESSAGE_ACK, answer, 1);
}

static_assert(sizeof(NumberData) == 4 && sizeof(ByteData) == 1 && sizeof(SequenceData) == 1, "message size");
static_assert(sizeof(LobbyData) == 109 && sizeof(PlayerStateData) == 32 && sizeof(LobbyStateData) == 48, "message size");
static_assert(sizeof(EquipData) == 80 && sizeof(WeaponData) == 8 && sizeof(PlayerStatus) == 124, "message size");
static_assert(sizeof(PlayerMoveData) == 53 && sizeof(CharaMoveData) == 58, "message size");
static_assert(sizeof(CharaData) == 21 && sizeof(EnemyData) == 37 && sizeof(StatusData) == 10, "message size");
static_assert(sizeof(HitData) == 140 && sizeof(GimmickData) == 31 && sizeof(DamageData) == 38, "message size");
static_assert(sizeof(BulletData) == 38 && sizeof(HomingBulletData) == 68, "message size");
static_assert(sizeof(SkillEffectData) == 31 && sizeof(EnemyHitData) == 15, "message size");
static_assert(sizeof(RuleData) == 60 && sizeof(SlotData) == 16 && sizeof(ScoreData) == 20, "message size");
static_assert(sizeof(AnswerData) == 9 && sizeof(TeamData) == 2, "message size");
static_assert(sizeof(VoiceData) == 8 && sizeof(VoiceNoData) == 4 && sizeof(ResultItemData) == 8, "message size");
static_assert(sizeof(PlayerFlagData) == 2 && sizeof(PlayerLifeData) == 3 && sizeof(DamagedData) == 2, "message size");
static_assert(sizeof(SpecialArmsData) == 5, "message size");

// Neither infinite nor NaN, and inside of any map.
static bool IsUsable(float value) {
    return value > -1.0e6f && value < 1.0e6f;
}

static bool IsUsable(const atn::Vector3& vector) {
    return IsUsable(vector.x) && IsUsable(vector.y) && IsUsable(vector.z);
}

static bool IsUsable(const MoveData& data) {
    return IsUsable(data.mPosition) && IsUsable(data.mMove) && IsUsable(data.mAngle) && IsUsable(data.mTurn) &&
           IsUsable(atn::Vector3(data.mReferenceTranslation)) && IsUsable(atn::Vector3(data.mAimDirection));
}

// Whether a computer player or an enemy with this number is there.
static bool HasNetChara(int id, int isEntry) {
    if (isEntry) {
        return id >= 0 && id < (int)Manager2::instance_->mEntries.size();
    }
    return Manager2::instance_->FindComputerPlayer(id) != 0;
}

static bool IsCharaNumber(int chara) {
    return chara >= -1 && chara <= 23;
}

static bool IsTeamNumber(int team) {
    return team >= 0 && team <= TEAM_BLUE;
}

// The contents come from another console, which may be damaged or hostile. The handlers use many of them as indices.
bool IsValidMessage(unsigned int id, unsigned char message) {
    const unsigned char* buffer = ManagerMP::Instance()->GetPacketPack()->GetBuffer();
    Manager2* manager = Manager2::instance_;
    const bool isFromHost = id == gNetManager->GetHostId();
    switch (message) {
    case FUNC_GAME_START:
    case FUNC_GAME_END:
    case FUNC_GAME_CLOSE:
    case FUNC_GAME_OPEN:
    case FUNC_ENTER_SETTING:
    case FUNC_RULE_SCORE_LIMIT:
    case FUNC_RULE_PLAYER_NUMBER:
        return isFromHost;
    case FUNC_RULE_MATCH_TYPE:
        return isFromHost && *buffer <= 5;
    case FUNC_RESPONCE_GAME_START:
        return isFromHost && (manager->mState.GetState() == STATE_WAIT_SYNC || manager->mState.GetState() == 27);
    case FUNC_CLIENT_TIMEOUT:
        // The native multiplayer notices itself who is gone.
        return !tns::dwc::isActive();
    case FUNC_RULE_STAGE: {
        const int stage = ((const NumberData*)buffer)->mValue;
        return isFromHost && stage >= 0 && stage <= 10;
    }
    case FUNC_RULE_TIME_LIMIT: {
        const int seconds = ((const NumberData*)buffer)->mValue;
        return seconds >= -1 && seconds <= 36000;
    }
    case FUNC_RULE_GAMESTART: {
        const RuleData* data = (const RuleData*)buffer;
        for (int i = 0; i < 8; i++) {
            if (data->mStartPoints[i] < -1 || data->mStartPoints[i] >= 32) {
                return false;
            }
        }
        for (int i = 0; i < 3; i++) {
            if (data->mItemIndices[i] < 0 || data->mItemIndices[i] >= 32) {
                return false;
            }
        }
        return isFromHost && data->mStage >= 0 && data->mStage <= 9 && data->mTimeLimit >= -1 &&
               data->mTimeLimit <= 36000;
    }
    case FUNC_START_RESULT: {
        const int result = ((const ScoreData*)buffer)->mResult;
        return isFromHost && result >= MatchResult::RESULT_NONE && result <= MatchResult::RESULT_RAID_WON;
    }
    case FUNC_BOT_ON_TEAM: {
        const SlotData* data = (const SlotData*)buffer;
        for (int i = 0; i < 8; i++) {
            // The console in the low half, the number of the computer player from 1 on in the high one. 0: none.
            const int computer = data->mIds[i] >> 4;
            if (data->mIds[i] != 0 &&
                (computer < 1 || computer > 8 || (data->mIds[i] & 0x0F) >= tns::dwc::MAX_MEMBERS)) {
                return false;
            }
            if (!IsCharaNumber((signed char)data->mCharas[i])) {
                return false;
            }
        }
        return isFromHost;
    }
    case FUNC_SYNCALLMESSAGE_HOST:
    case FUNC_SYNCALLMESSAGE_LOBBY_HOST: {
        const LobbyData* data = (const LobbyData*)buffer;
        for (int i = 0; i < 8; i++) {
            if (!IsTeamNumber(data->mTeams[i]) || !IsTeamNumber(data->mPrevTeams[i]) ||
                !IsCharaNumber(data->mCharas[i]) || !IsCharaNumber(data->mPrevCharas[i])) {
                return false;
            }
        }
        return isFromHost && data->mStage >= 0 && data->mStage <= 10 && data->mTimeLimit >= -1 &&
               data->mTimeLimit <= 36000 && data->mMode <= GAME_MODE_RAID && data->mLifeRule <= 5 &&
               IsCharaNumber(data->mSetting.mChara) && IsTeamNumber(data->mFlags.mTeam);
    }
    case FUNC_PLAYER_INFO:
    case FUNC_PLAYER_INFO_FOR_HOST: {
        const LobbyStateData* data = (const LobbyStateData*)buffer;
        if (message == FUNC_PLAYER_INFO_FOR_HOST) {
            for (int i = 0; i < 8; i++) {
                if (!IsTeamNumber(data->mTeams[i]) || !IsCharaNumber(data->mCharas[i])) {
                    return false;
                }
            }
            if (!isFromHost) {
                return false;
            }
        }
        // Of the others the character and the team are not read.
        return !isFromHost || (IsCharaNumber(data->mSetting.mChara) && IsTeamNumber(data->mFlags.mTeam));
    }
    case FUNC_PLAYER_TEAM:
        return IsTeamNumber(((const NumberData*)buffer)->mValue);
    case FUNC_QUERY_TEAM_REQUEST:
        return IsTeamNumber(((const TeamData*)buffer)->mTeam);
    case FUNC_NOTIFY_CHARACTER:
        return IsCharaNumber(((const ByteData*)buffer)->mValue);
    case FUNC_PLAYER_INFO_WEAPON: {
        const int slot = ((const WeaponData*)buffer)->mSlot;
        return slot >= 0 && slot < 4;
    }
    case FUNC_PLAYER_UPDATE_LOC_MOT1:
        return IsUsable(*(const PlayerMoveData*)buffer);
    case FUNC_PLAYER_STATUS:
        return ((const CharaData*)buffer)->mChara.mArms >= -1;
    case FUNC_ENEMY_STATUS:
    case FUNC_ENEMY_STATUS_SP: {
        const CharaData* data = (const CharaData*)buffer;
        return data->mChara.mArms >= -1 && HasNetChara(data->mId, data->mChara.mIsEntry);
    }
    case FUNC_ENEMY_SYNC: {
        const StatusData* data = (const StatusData*)buffer;
        return HasNetChara(data->mId, data->mIsEntry);
    }
    // FUNC_ENEMY_UPDATE_LOC is shorter than what its handler reads, and nothing sends it.
    case FUNC_ENEMY_UPDATE_LOC:
        return false;
    case FUNC_ENEMY_UPDATE_LOC_MOT1: {
        const CharaMoveData* data = (const CharaMoveData*)buffer;
        return IsUsable(*data) && HasNetChara(data->mId, data->mIsEntry);
    }
    case FUNC_BULLET_REGISTER: {
        const BulletData* data = (const BulletData*)buffer;
        return IsUsable(data->mPosition) && IsUsable(data->mDirection);
    }
    case FUNC_HOMING_BULLET_REGISTER: {
        const HomingBulletData* data = (const HomingBulletData*)buffer;
        return IsUsable(data->mPosition) && IsUsable(data->mDirection) && IsUsable(data->mAcceleration) &&
               IsUsable(data->mSpeed) && IsUsable(data->mSpeedAddMax) && IsUsable(data->mTurnAngleMax) &&
               IsUsable(data->mHomingTime);
    }
    case FUNC_GIMMICK_TRIGGER:
        return IsUsable(((const GimmickData*)buffer)->mPosition);
    case FUNC_HIT_FORCE: {
        const DamageData* data = (const DamageData*)buffer;
        return IsUsable(data->mPosition) && IsUsable(data->mDirection);
    }
    case FUNC_EXPLODE_FX:
    case FUNC_EXPLODE_FX_RELIABLE: {
        const SkillEffectData* data = (const SkillEffectData*)buffer;
        return IsUsable(data->mPosition) && IsUsable(data->mDirection);
    }
    case FUNC_PLAY_MESSAGE: {
        const VoiceData* data = (const VoiceData*)buffer;
        // GetSoundName() knows no names while the game has its own table of sounds, so it cannot tell. The offset is in
        // milliseconds.
        return data->mVoice > 0 && (unsigned int)data->mVoice <= atn::AudioDevice::Order()->GetSoundCount() &&
               data->mStartOffset >= 0 && data->mStartOffset <= 60000;
    }
    case FUNC_APPLY_SKILL:
    case FUNC_APPLY_ITEM: {
        const HitData* data = (const HitData*)buffer;
        for (int i = 0; i < 6; i++) {
            const int type = data->mSPs[i].mType;
            if (type < db::wp::SP_TYPE_NONE || type > db::wp::SP_TYPE_PIERCING) {
                return false;
            }
        }
        return IsUsable(data->mAttackPowerRate) && data->mComboCount >= 0;
    }
    }
    return true;
}

// 0x804F50C8, name descriptive: message FUNC_ENTER_SETTING.
void OnEnterSetting(unsigned int id) {
    if (D2AMpMenuLobby::instance_ != 0) {
        D2AMpMenuLobby::instance_->SetRuleState(1);
    }
}

// Shows a text that a player has said or that tells who has defeated whom. The numbers from 22 on are no characters:
// both players are in no.
int Manager2::ShowMessage(PlayerInfo* player, unsigned short chara, unsigned short no) {
    if (mState.GetState() != STATE_LOBBY) {
        // BUG: chara is unsigned, the comparison is never true. Probably 0xFFFF of SayMenuText was meant.
        if (chara == -1 || player == 0) {
            return 0;
        }
        if (LogMessageTask::instance_ == 0) {
            return 0;
        }
        wchar_t text[256];
        text[0] = 0;
        PlayMessage* voice = mMessages.Get(chara, no);
        if (voice != 0) {
            const atn::net::Manager::Player* console = gNetManager->GetPlayer(player->mId);
            if (console != 0) {
                atn::swprintf(text, L"%s: %s\0", console->mName, voice->GetText());
                text[63] = 0;
                // BUG: the colour of the own player has two digits too many (inferred). Cut to 32 bits it is
                // 0xAAFFFFAA, the only log colour whose alpha is not FF; probably 0xFFFFFFAA was meant. The code shows
                // that the constant is wider than 32 bits (both arms stay at 0x804F538C);
                // the first two digits are lost and not proven.
                LogMessageTask::instance_->AddMessage(text, player == GetMyPlayerInfo() ? 0xFFAAFFFFAA : 0xFFFFFFFF, 0,
                                                      9);
            }
        } else {
            int own = 0;
            int type = chara - 22;
            if (type == 0) {
                PlayerInfo* attacker = FindPlayerById(no >> 8);
                PlayerInfo* target = FindPlayerById(no & 0xFF);
                if (attacker != 0 && target != 0 && attacker->mChara != 0 && target->mChara != 0) {
                    if (!IsEnemy(target)) {
                        own = 1;
                        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_FRIEND_DEAD),
                                      attacker->mChara->GetCharaIdTable()->mName,
                                      target->mChara->GetCharaIdTable()->mName);
                    } else {
                        atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENEMY_DEAD),
                                      attacker->mChara->GetCharaIdTable()->mName,
                                      target->mChara->GetCharaIdTable()->mName);
                    }
                }
            } else if (type == 1) {
                PlayerInfo* attacker = FindPlayerById(no >> 8);
                ListEntry* target = (no & 0xFF) < (int)mEntries.size() ? &mEntries[no & 0xFF] : 0;
                if (attacker != 0 && target != 0 && attacker->mChara != 0 && target->mChara != 0) {
                    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_ENEMY_DEAD),
                                  attacker->mChara->GetCharaIdTable()->mName,
                                  target->mChara->GetCharaIdTable()->mName);
                }
            } else if (type == 2) {
                ListEntry* attacker = (no >> 8) < (int)mEntries.size() ? &mEntries[no >> 8] : 0;
                PlayerInfo* target = FindPlayerById(no & 0xFF);
                own = 1;
                if (attacker != 0 && target != 0 && attacker->mChara != 0 && target->mChara != 0) {
                    atn::swprintf(text, GameTextList::instance_->GetText(ID_LOG_FRIEND_DEAD),
                                  attacker->mChara->GetCharaIdTable()->mName,
                                  target->mChara->GetCharaIdTable()->mName);
                }
            }
            if (text[0] != 0) {
                LogMessageTask::instance_->AddMessage(text, -1, own, 9);
            }
        }
    } else {
        D2AMpMenuLobby* lobby = D2AMpMenuLobby::instance_;
        if (lobby == 0) {
            return 0;
        }
        int screen = lobby->GetState();
        if (!(screen == 2 || (screen >= 3 && screen < 7))) {
            return 0;
        }
        if (chara != 0xFFFF) {
            PlayMessage* voice = mMessages.Get(chara, no);
            if (voice == 0) {
                return 0;
            }
            D2AMpMenuLobby::instance_->OpenBalloon(player, voice->GetText(), voice->mTime + 10, 0);
        } else {
            if (Text::instance_ == 0) {
                return 0;
            }
            // The texts of the menu.
            if (no < ID_LOBBY_REQUEST_RULE_MESSAGE_01 || no > ID_LOBBY_REQUEST_RULE_MESSAGE_07) {
                return 0;
            }
            const wchar_t* text = Text::instance_->GetText(no);
            if (text == 0) {
                return 0;
            }
            lobby->OpenBalloon(player, text, wcslen(text) + 10, 1);
        }
    }
    return 1;
}

void Manager2::fn_804F5A98() {}

unsigned int Manager2::AddPending(unsigned char player, int time, unsigned char sequence) {
    PendingMessage* pending = FindFreePending();
    if (pending == 0) {
        return 0;
    }
    pending->mUsed = 1;
    pending->mState = PendingMessage::WAIT;
    pending->mPlayer = player;
    pending->mTime = time;
    pending->mSequence = sequence;
    return 1;
}

int* Manager2::GetPendingData(unsigned char sequence) {
    PendingMessage* pending = FindPending(sequence);
    if (pending == 0) {
        return 0;
    }
    return pending->mValues;
}

int Manager2::ReleasePending(unsigned char sequence) {
    PendingMessage* pending = FindPending(sequence);
    if (pending == 0) {
        return 0;
    }
    pending->mUsed = 0;
    return 1;
}

int Manager2::GetPendingState(unsigned char sequence) {
    PendingMessage* pending = FindPending(sequence);
    if (pending == 0) {
        return PendingMessage::UNKNOWN;
    }
    return pending->mState;
}

void Manager2::UpdatePending() {
    for (int i = 0; i < PENDING_MAX; i++) {
        if (mPending[i].mUsed != 0 && --mPending[i].mTime < 0) {
            if (mPending[i].mState == PendingMessage::WAIT) {
                mPending[i].mState = PendingMessage::FAILED;
                mPending[i].mTime = 150;
            } else {
                mPending[i].mUsed = 0;
            }
        }
    }
}

void Manager2::OnProfilerTimer(void* listener, void* value) {}

void Manager2::OnHostUpdateTimer(void* listener, void* value) {}

void Manager2::OnHostPingTimer(void* listener, void* value) {}

struct CompareRanking {
    bool operator()(const Ranking::Entry& a, const Ranking::Entry& b) const { return a < b; }
};

// The scores have arrived: sorts them and numbers the places. The service gives the place of the first entry, the
// own one, among all players.
// 0x804F60E4, name descriptive.
void OnRankingLoaded(int error, Ranking::Entry* rankingEntries) {
    atn::static_vector<Ranking::Entry, 65>& entries = Ranking::instance_->mEntries;
    if (entries.size() == 0) {
        return;
    }
    int id = entries[0].mPlayerId;
    int place = entries[0].mPlace;
    std::sort(entries.begin(), entries.end(), CompareRanking());
    int next = 1;
    int same = 0;
    const Ranking::Entry* previous = 0;
    for (unsigned int i = 0; i < entries.size(); i++) {
        Ranking::Entry& entry = entries[i];
        if (previous == 0) {
            entry.mPlace = next;
        } else {
            if (previous->mScore > entry.mScore) {
                next += same + 1;
                same = 0;
            } else {
                same++;
            }
            entry.mPlace = next;
        }
        previous = &entry;
    }
    int own = -1;
    for (unsigned int i = 0; i < entries.size(); i++) {
        const Ranking::Entry& entry = entries[i];
        if (entry.mPlayerId == id) {
            own = i;
            break;
        }
    }
    if (place > 0 && own >= 0) {
        int offset = place - entries[own].mPlace;
        for (unsigned int i = 0; i < entries.size(); i++) {
            Ranking::Entry& entry = entries[i];
            entry.mPlace = MIN(MAX(entry.mPlace + offset, 1), 99999);
        }
    } else {
        for (unsigned int i = 0; i < entries.size(); i++) {
            Ranking::Entry& entry = entries[i];
            entry.mPlace = MIN(MAX(entry.mPlace, 1), 99999);
        }
    }
}

}  // namespace MP

int LoadUserList(atn::net::UserData* list, int size) {
    if (MP::Manager2::instance_->mSaveLoad != 0) {
        return MP::Manager2::instance_->mSaveLoad->AddRequest(MP::SaveLoad::REQUEST_LOAD, list, size);
    }
    return 0;
}

int SaveUserList(atn::net::UserData* list, int size) {
    if (MP::Manager2::instance_->mSaveLoad != 0) {
        return MP::Manager2::instance_->mSaveLoad->AddRequest(MP::SaveLoad::REQUEST_SAVE, list, size);
    }
    return 0;
}

int IsProcessingUserList() {
    if (MP::Manager2::instance_->mSaveLoad != 0) {
        return MP::Manager2::instance_->mSaveLoad->IsProcessing();
    }
    return 0;
}

// 0x804F7F38, name descriptive: error of the save
int GetSaveError() {
    if (MP::Manager2::instance_->mSaveLoad != 0) {
        return MP::Manager2::instance_->mSaveLoad->mLastError;
    }
    return 0;
}

namespace MP {

void Manager2::Draw() {
    if (gNetManager->IsDebugConnection()) {
        atn::DrawHelper::instance_->DrawFontU(450.0f, 30.0f, 0.0f, 16.0f, 16.0f, L"DEBUG CONNECTION", 0x88FFFFFF, true,
                                              1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
    }
    if (IsPlayState()) {
        GetMyPlayerInfo();
    }
    if (gNetManager->GetConnectionState() >= atn::net::Manager::STATE_JOINED) {
        DrawDebugInfo();
    }
    if (mControlInfo) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            if (player->mChara != 0 && player->mValid) {
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(
                    player->mChara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f));
                if (0.0f <= position.z && position.z <= 1.0f) {
                    char text[256];
                    sprintf(text, "HostID:%d Score:%d\0", player->mId, player->mScore.GetScore());
                    DrawDebugText(position, text, 0xFFFFAA00);
                    position.y += 16.0f;
                    // BUG: the text ends with the digit 0 instead of \0, here and below.
                    sprintf(text, "Team:%d Ctrl:%c%c0", player->mChara->mTeam,
                            player->mChara->GetRemote() ? 'N' : 'L', IsComPlayer(player) ? 'B' : ' ');
                    DrawDebugText(position, text, 0xFFFFAA00);
                    position.y += 16.0f;
                }
            }
        }
        for (int i = 0; i < (int)mEntries.size(); i++) {
            ListEntry* entry = &mEntries[i];
            if (entry->mChara != 0) {
                atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(
                    entry->mChara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f));
                if (0.0f <= position.z && position.z <= 1.0f) {
                    char text[256];
                    // BUG: the argument for the last %c is missing.
                    sprintf(text, "Local:%d Ctrl:%c%c0", entry->mIsLocal, entry->mChara->GetRemote() ? 'N' : 'L');
                    DrawDebugText(position, text, 0xFFAA00FF);
                    position.y += 16.0f;
                }
            }
        }
    }
}

// Labels of the debug text. The names of the functions are descriptive.

// Name of a value of StateMachine::mState.
inline const wchar_t* GetStateName(int state) {
    switch (state) {
    case -1:
        return L"ERROR";
    case STATE_INIT:
        return L"INIT";
    case STATE_INIT3:
        return L"INIT3";
    case STATE_WAIT_INIT:
        return L"WAIT_INIT";
    case STATE_OFFLINE:
        return L"OFFLINE";
    case STATE_REGISTER:
        return L"REGISTER";
    case STATE_WAIT_REG:
        return L"WAIT_REG";
    case STATE_MENU:
        return L"MENU";
    case STATE_WAIT_JOIN:
        return L"WAIT_JOIN";
    case STATE_LOBBY:
        return L"LOBBY";
    case STATE_LOAD:
        return L"LOAD";
    case STATE_WAIT_LOAD:
        return L"WAIT_LOAD";
    case STATE_WAIT_SYNC:
        return L"WAIT_SYNC";
    case STATE_PLAY:
        return L"PLAY";
    case STATE_PLAY_END:
        return L"PLAY_END";
    case STATE_FINISH:
        return L"FINISH";
    case STATE_RANK_LOAD_TOPRANKING:
        return L"RANK_LOAD_TOPRANKING";
    case STATE_RANK_LOAD_NEARRANKING:
        return L"RANK_LOAD_NEARRANKING";
    case STATE_RANK_LOAD_FRIENDRANKING:
        return L"RANK_LOAD_FRIENDRANKING";
    case STATE_RANK_WAIT_LOAD_RANKING:
        return L"RANK_WAIT_LOAD_RANKING";
    case STATE_RANK_SHOW:
        return L"RANK_SHOW";
    default:
        return L"UNSUPPORTED";
    }
}

// Name of a stage of the rules.
inline const wchar_t* GetStageName(int stage) {
    switch (stage) {
    case 0:
        return L"STAGE_01";
    case 1:
        return L"STAGE_02";
    case 2:
        return L"STAGE_03";
    case 3:
        return L"STAGE_04";
    case 4:
        return L"STAGE_05";
    case 5:
        return L"STAGE_06";
    case 6:
        return L"STAGE_07";
    case 7:
        return L"STAGE_08";
    case 8:
        return L"STAGE_09";
    case 9:
        return L"STAGE_10";
    case 10:
        return L"RANDOM";
    default:
        return L"UNSUPPORTED";
    }
}

// Name of a GameMode.
inline const wchar_t* GetGameModeName(int mode) {
    switch (mode) {
    case GAME_MODE_PLAYER:
        return L"PVP_PLAYER";
    case GAME_MODE_TEAM:
        return L"PVP_TEAM";
    case GAME_MODE_RAID:
        return L"RAID";
    default:
        return L"UNSUPPORTED";
    }
}

inline const wchar_t* GetConnectTypeName(int type) {
    switch (type) {
    case atn::net::Manager::CONNECT_TYPE_ANYBODY:
        return L"ANYBODY";
    case atn::net::Manager::CONNECT_TYPE_FRIEND:
        return L"FRIEND";
    default:
        return L"UNSUPPORTED";
    }
}

inline void DrawDebugLine(int line, const wchar_t* text, unsigned int color) {
    atn::DrawHelper::instance_->DrawFontU(30.0f, GetDebugLineY(line), -1000.0f, 15.0f, 15.0f, text, color, true, 1,
                                          0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
}

// The page of the debug menu with the state of the session.
void Manager2::DrawDebugInfo() {
    int line = 0;
    if (mDebugInfo == 0) {
        return;
    }
    atn::DrawHelper::GetInstance()->DrawD2Rect(0.0f, 0.0f, 0.0f, 640.0f, 480.0f, 0x80000000);
    DrawDebugLine(line++, L"DebugInfo:", 0xFFFFFFFF);

    wchar_t number[256];
    std::wstring net = L"Net: state=";
    // BUG: this appends the length instead of the text.
    wchar_t length = atn::Font::Order()->ConvertUnicode(
        number, gNetManager->GetStateName(gNetManager->GetConnectionState()), 256);
    net.append(&length, 1);
    net += L", connect=";
    net += L", type=";
    net += GetConnectTypeName(gNetManager->GetConnectType());
    DrawDebugLine(line++, net.c_str(), 0xFFFFFFFF);

    char profile[256];
    sprintf(profile, "Profiler: up=%.2f Kb/s (max=%.2f), down=%.2f Kb/s (max=%.2f)",
            gNetManager->GetUpRate() / 1024.0f, gNetManager->GetUpRateMax() / 1024.0f,
            gNetManager->GetDownRate() / 1024.0f, gNetManager->GetDownRateMax() / 1024.0f);
    atn::DrawHelper::GetInstance()->DrawFont(30.0f, GetDebugLineY(line++), -1000.0f, 15.0f, 15.0f, profile, 0xFFFFFFFF,
                                             true, 0, 0.0f, false);

    std::wstring text = L"Mp: state=";
    text += GetStateName(mState.GetState());
    text += L", mode=";
    text += GetGameModeName(mGameMode);
    text += L", stage=";
    text += GetStageName(mRule.mPlayStage);
    itow(mRule.mTimeLimit, number, 10);
    text += L", time=";
    text += number;
    itow(mRule.mScoreLimit, number, 10);
    text += L", score=";
    text += number;
    DrawDebugLine(line++, text.c_str(), 0xFFFFFFFF);

    text = L"Mp: startpos=";
    for (int i = 0; i < 8; i++) {
        itow(mRule.mStartPoints[i], number, 10);
        text += number;
        text += L",";
    }
    DrawDebugLine(line++, text.c_str(), 0xFFFFFFFF);

    text = L"Mp: item=";
    for (int i = 0; i < 3; i++) {
        itow(mRule.mItemIndices[i], number, 10);
        text += number;
        text += L",";
    }
    text += L", random=";
    itow(mRule.mRandom, number, 10);
    text += number;
    DrawDebugLine(line++, text.c_str(), 0xFFFFFFFF);

    if (mClientsInfo) {
        wchar_t number[256];
        std::wstring text = L"Hosts: num=";
        itow(gNetManager->GetMemberNum(), number, 10);
        text += number;
        DrawDebugLine(line++, text.c_str(), 0xFFFFFFFF);
        for (int i = 0; i < gNetManager->GetPlayerMax(); i++) {
            const atn::net::Manager* manager = gNetManager;
            const atn::net::Manager::Player& host = manager->GetPlayerData(i);
            unsigned int color = 0xFFFFFFFF;
            if (host.mConnected == 0) {
                color = 0xFF808080;
            } else if (host.mId == gNetManager->GetMyId()) {
                color = 0xFFFFFF40;
            }
            itow(i, number, 10);
            text = L" ";
            text += number;
            text += L": id=";
            itow(host.mId, number, 10);
            text += number;
            text += L", PId=";
            itow(host.mProfile, number, 10);
            text += number;
            text += L", flag=";
            if (host.mIsHost) {
                text += L"S ";
            }
            if (host.mIsOpen) {
                text += L"O ";
            }
            if (host.mUnk0C_4) {
                text += L"G";
            }
            text += L", name=";
            text += host.mName;
            text += L", ping=";
            itow(host.mLatency, number, 10);
            text += number;
            DrawDebugLine(line++, text.c_str(), color);
        }
    }

    if (mPlayersInfo) {
        wchar_t number[256];
        std::wstring text = L"Players: num=";
        itow(mPlayers.size(), number, 10);
        text += number;
        DrawDebugLine(line++, text.c_str(), 0xFFFFFFFF);
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            const PlayerInfo& player = mPlayers[i];
            unsigned int color = 0xFFFFFFFF;
            if (!player.mValid) {
                color = 0xFF808080;
            } else if (player.mId == gNetManager->GetMyId()) {
                color = 0xFFFFFF40;
            } else if (player.mChara != 0 && player.mChara->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                color = 0xFF800000;
            }
            text = L" ";
            itow(i, number, 10);
            text += number;
            text += L": id=";
            itow(player.mId, number, 10);
            text += number;
            text += L", flags=";
            if (player.mValid) {
                text += L"U ";
            }
            if (player.mUnk0D0_20000000) {
                text += L"C ";
            }
            if (player.mReady) {
                text += L"R ";
            }
            if (player.mLoaded) {
                text += L"L ";
            }
            if (player.mPlayEnd) {
                text += L"E ";
            }
            if (player.mTeam) {
                text += L"Team";
                itow(player.mTeam, number, 10);
                text += number;
                text += L" ";
            }
            if (player.mLevel) {
                text += L"Level";
                itow(player.mLevel, number, 10);
                text += number;
                text += L" ";
            }
            text += L", chara=";
            if (player.mChara == 0) {
                text += L"NULL ";
            } else {
                if (player.mChara->IsPausedTask()) {
                    text += L"P";
                } else {
                    text += L" ";
                }
                if (player.mChara->IsFreezeTask()) {
                    text += L"F";
                } else {
                    text += L" ";
                }
                if (player.mChara->GetRemote()) {
                    text += L"Net";
                }
                if (player.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
                    text += L"Pro";
                } else if (player.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PLAYER) {
                    text += L"Pad";
                } else if (player.mChara->GetCtrlMode() == CharaTask::CONTROL_MODE_AI) {
                    text += L"Ai";
                } else {
                    text += L"???";
                }
            }
            text += L", score=";
            itow(player.mScore.GetScore(), number, 10);
            text += number;
            DrawDebugLine(line++, text.c_str(), color);
        }
    }
}

const wchar_t* Manager2::GetStageText(int mode, int no) {
    if (mode == GAME_MODE_PLAYER || mode == GAME_MODE_TEAM) {
        if (0 <= no && no < 9) {
            return Text::instance_->GetText(no + ID_STAGE_PVP_01);
        }
        if (no == 9) {
            return Text::instance_->GetText(ID_STAGE_RANDOM);
        }
    } else if (mode == GAME_MODE_RAID) {
        if (0 <= no && no < 5) {
            return Text::instance_->GetText(no + ID_STAGE_RAID_01);
        }
        if (no == 5) {
            return Text::instance_->GetText(ID_STAGE_RANDOM);
        }
    }
    return L"UNSUPPORTED";
}

const wchar_t* Manager2::GetRankName(int exp) {
    const SettingTable::Rank* rank = mSettingTable.FindRankByPoint(exp);
    if (rank != 0) {
        return Text::instance_->GetText(rank->mNo);
    }
    return L"UNSUPPORTED";
}

const wchar_t* Manager2::GetRankNameByPoint(int exp) {
    const SettingTable::Rank* rank = mSettingTable.FindRankByPoint(exp);
    if (rank != 0) {
        return Text::instance_->GetText(rank->mNo + ID_TITLE_01_S);
    }
    return L"UNSUPPORTED";
}

// Tells the host which character the player has chosen.
void Manager2::SendChara(int chara, bool now) {
    atn::net::Packet<SequenceData> packet(MESSAGE_NOTIFY_CHARACTER);
    SequenceData* data = packet.GetData();
    data->mSequence = chara;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(gNetManager->GetHostId(), MESSAGE_NOTIFY_CHARACTER, data, 1);
    if (now == true) {
        ManagerMP::Instance()->GetPacketPack()->Flush(gNetManager->GetHostId(), 1);
    }
}

// Sends the state of the own player in the lobby.
void Manager2::SendPlayerState(bool now, PlayerInfo* player) {
    atn::net::Packet<PlayerStateData> packet(MESSAGE_PLAYER_INFO);
    PlayerStateData* data = packet.GetData();
    data->mFlags.mValue = player->mFlags;
    ManagerMP::Instance()->GetPacketPack()->AddMessage(-1, MESSAGE_PLAYER_INFO, data, 1);
    if (now == true) {
        ManagerMP::Instance()->GetPacketPack()->Flush(-1, 1);
    }
}

// Asks the host for a team; false if too many messages wait for their answer.
bool Manager2::SendTeam(int team, PlayerInfo* player, int* sequence, bool now) {
    atn::net::Packet<TeamData> packet(MESSAGE_QUERY_TEAM_REQUEST);
    TeamData* data = packet.GetData();
    data->mSequence = player->GetNextSequence();
    data->mTeam = team;
    if (sequence != 0) {
        if (!instance_->AddPending(gNetManager->GetHostId(), 150, data->mSequence)) {
            return false;
        }
        *sequence = data->mSequence;
    }
    ManagerMP::Instance()->GetPacketPack()->AddMessage(gNetManager->GetHostId(), MESSAGE_QUERY_TEAM_REQUEST, data, 1);
    if (now == true) {
        ManagerMP::Instance()->GetPacketPack()->Flush(gNetManager->GetHostId(), 1);
    }
    return true;
}

// Shows a message; -1 for the last error of the network.
void Manager2::ShowErrorMessage(int message) {
    if (gNetManager == 0 || D2ACommonDialog::instance_ == 0) {
        return;
    }
    if (D2ACommonDialog::instance_ != 0) {
        const wchar_t* text = 0;
        wchar_t buffer[512];
        if (message != -1) {
            text = Text::instance_->GetText(message);
        } else if (SCCheckPCMessageRestriction()) {
            text = Text::instance_->GetText(ID_ERROR_MESSAGE_03);
        } else if (gNetManager->HasServiceError()) {
            int code = gNetManager->GetLastErrorCode();
            const wchar_t* format = GameTextList::instance_->GetText(ID_ERROR_CODE);
            const wchar_t* reason = GetErrorReason(&code, 0);
            atn::swprintf(buffer, format, code, reason);
            text = buffer;
        } else if (gNetManager->GetErrorNum()) {
            int errorValue;
            int code = gNetManager->PopError(&errorValue);
            const wchar_t* reason = GetErrorReason(&code, errorValue);
            if (code >= 10000) {
                atn::swprintf(buffer, GameTextList::instance_->GetText(ID_ERROR_CODE), code, reason);
            } else {
                atn::swprintf(buffer, L"%s", reason);
            }
            text = buffer;
        }
        if (text == 0) {
            text = Text::instance_->GetText(ID_ERROR_MESSAGE_16);
        }
        if (text != 0) {
            D2ACommonDialog::instance_->OpenNotice(0, 1.0f, 2);
            D2ACommonDialog::instance_->ClearTexts();
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetText(text);
        }
        if (Ranking::instance_->GetState() == atn::net::Ranking::STATE_ERROR) {
            Ranking::instance_->End();
        }
    }
}

// Text for an error code of the network. Codes below 10000 are errors of the service.
const wchar_t* Manager2::GetErrorReason(int* code, int value) {
    bool known = false;
    int error = gNetManager->GetErrorKind();
    mErrorTextNo = -1;
    if (*code < 10000) {
        if (*code == 5) {
            *code = -NETGetStartupErrorCode(value);
        } else if (*code == 7) {
            mErrorTextNo = ID_ERROR_MESSAGE_01;
        } else if (*code == 15) {
            mErrorTextNo = ID_ERROR_MESSAGE_10001;
        } else if (*code == 13) {
            mErrorTextNo = ID_ERROR_MESSAGE_10002;
        } else {
            mErrorTextNo = ID_ERROR_MESSAGE_15;
        }
        known = true;
    }
    int no = *code;
    if (no == 20110) {
        mErrorTextNo = ID_ERROR_MESSAGE_08;
    } else if (no == 20101 || (no >= 23000 && no <= 23999)) {
        mErrorTextNo = ID_ERROR_MESSAGE_07;
    } else if (no >= 20102 && no <= 20999) {
        mErrorTextNo = ID_ERROR_MESSAGE_06;
    } else if (no == 29000) {
        mErrorTextNo = ID_ERROR_MESSAGE_09;
    } else if (no == 29001) {
        mErrorTextNo = ID_ERROR_MESSAGE_10;
    } else if (no == 20100 || (no >= 50000 && no <= 59999)) {
        mErrorTextNo = ID_ERROR_MESSAGE_11;
    } else if (no == 80430) {
        mErrorTextNo = ID_ERROR_MESSAGE_12;
    } else if (no == 80431) {
        mErrorTextNo = ID_ERROR_MESSAGE_13;
    } else if (no == 80432) {
        mErrorTextNo = ID_ERROR_MESSAGE_14;
    } else if ((no >= 24000 && no <= 25999) || (no >= 70000 && no <= 99999)) {
        mErrorTextNo = ID_ERROR_MESSAGE_15;
        if (error == 4) {
            mErrorTextNo = ID_ERROR_MESSAGE_18;
        } else if (error <= 1) {
            mErrorTextNo = ID_ERROR_MESSAGE_16;
        }
    } else if ((no >= 31000 && no <= 31999) || (no >= 60000 && no <= 69999)) {
        mErrorTextNo = ID_ERROR_MESSAGE_15;
    } else if (!known) {
        mErrorTextNo = ID_ERROR_MESSAGE_15;
    }
    if (mErrorTextNo == -1) {
        return L"";
    }
    return Text::instance_->GetText(mErrorTextNo);
}

void StateMachine::SetState(int state) {
    if (state == STATE_LOBBY && mPrevState != STATE_LOBBY) {
        MP::Manager2::Instance()->mLastMemberNum = -1;
        MP::Manager2::Instance()->mLobbyTimer = 3629;
        MP::Manager2::Instance()->mLobbyTimerWait = 0;
        MP::Manager2::Instance()->SetStartLocked(0);
        MP::Manager2::Instance()->mLobbyTimeout = 300;
        MP::Manager2::Instance()->mButtonUsed = 0;
        MP::Manager2::Instance()->mStickUsed = 0;
        MP::Manager2::Instance()->mStickMoved = 0;
        MP::Manager2::Instance()->mCheatDetected = 0;
        MP::Manager2::Instance()->mIsGameStarting = 0;
        MP::Manager2::Instance()->mLobbyDataSent = 0;
        gNetManager->ResetSuspendMatch();
    }
    if (state == STATE_WAIT_JOIN) {
        MP::Manager2::Instance()->mJoinWait = mPrevState != STATE_WAIT_JOIN ? 60 : 0;
    }
    if (mPrevState != state) {
        mPrevState = state;
    }
    mState = state;
}

// Shows an error and goes to another state afterwards.
void Manager2::SetError(int message, int nextState) {
    if (gNetManager->GetConnectType() == atn::net::Manager::CONNECT_TYPE_FRIEND &&
        D2AMpMenuFriendRoom::instance_ != 0 &&
        D2AMpMenuFriendRoom::instance_->GetState() == D2AMpMenuFriendRoom::STATE_CONNECT) {
        D2AMpMenuFriendRoom::instance_->SetState(D2AMpMenuFriendRoom::STATE_CONNECT_END);
    }
    mErrorTextNo = -1;
    if (message == -2) {
        ShowErrorMessage(-1);
    }
    if (mErrorTextNo >= ID_ERROR_MESSAGE_10001 && mErrorTextNo <= ID_ERROR_MESSAGE_10002) {
        nextState = 9;
    }
    SetState(STATE_ERROR);
    mErrorMessage = message;
    mErrorNextState = nextState;
}

void Manager2::OnDvdError() {
    if (gNetManager->GetConnectionState() >= atn::net::Manager::STATE_REGISTERED) {
        mConnectionLost = 1;
    }
}

void Manager2::UpdateInputUsed() {
    if (mButtonUsed == 0) {
        if (atn::Pad::instance_->IsAnyKeyPressed(atn::Pad::PORT_0, 0) ||
            atn::Pad::instance_->IsAnyStickOn(atn::Pad::PORT_0)) {
            mButtonUsed = 1;
        }
    }
    if (mStickUsed == 0) {
        if (atn::Pad::instance_->IsAnyStickOn(atn::Pad::PORT_0)) {
            mStickUsed = 1;
        }
    }
    if (mStickMoved == 0) {
        if (atn::Pad::instance_->IsAnyStickMoved(atn::Pad::PORT_0)) {
            mStickMoved = 1;
        }
    }
}

// Largest number of computer players.
int Manager2::GetComPlayerLimit(int mode) {
    if (mode == -1) {
        mode = instance_ != 0 ? instance_->mGameMode : 0;
    }
    int playerMax;
    if (mode == GAME_MODE_RAID) {
        playerMax = 7;
    } else {
        playerMax = 6;
        if (mode == GAME_MODE_TEAM) {
            playerMax = 8;
        }
    }
    return playerMax - 2;
}

void Manager2::ClearComPlayerMax() {
    mRule.mComPlayerMax = 0;
}

// Prepares the picture and the music of the menus after an error.
void Manager2::PrepareMenu() {
    SetMenuRenderConfig();
    mCamera.SetPosition(atn::Vector3(0.0f, -99500.0f, 0.0f));
    mCamera.SetTarget(atn::Vector3(0.0f, -99500.0f, 10.0f));
    mCamera.SetAngleOfView(1.0471976f);
    if (atn::EffectManager::GetInstance() == 0) {
        atn::EffectManager::SetTask(this, 576, 1152, 8, 384);
    }
    atn::EffectManager::GetInstance()->GroupClear(this, 0, 1);
    atn::eff::nbEffGroup(this, 0);
    atn::EffectManager::GetInstance()->PlayEfp(mMenuEfp, 0, 1.0f);
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(1352, 0.7f, 15, 1, 0);
    }
}

// Are the values of the own player too good.
bool Manager2::IsCheating(PlayerTask* player) const {
    const CharaStatus* status = player->GetStatus();
    bool cheat = false;
    if (mGameMode == GAME_MODE_RAID) {
        if (mGameTask->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) == 1) {
            return false;
        }
        cheat = cheat || status->mNakedParam.mMaxHP > 10000;
        cheat = cheat || status->mNakedParam.mAtk > 2000.0f;
        cheat = cheat || status->mNakedParam.mMAtk > 7000.0f;
        cheat = cheat || status->mNakedParam.mDef > 2000.0f;
        cheat = cheat || status->mNakedParam.mMDef > 800.0f;
        cheat = cheat || status->mNakedParam.mAgi > 200;
        cheat = cheat || status->mNakedParam.mKnockBackResist > 1;
        cheat = cheat || status->mNakedParam.mMaxLife > 5;
        cheat = cheat || status->mGrowth.mLv > 80.0f;
    } else {
        if (mGameMode == GAME_MODE_TEAM) {
            cheat = cheat || status->mNakedParam.mMaxHP > 5500;
        } else {
            cheat = cheat || status->mNakedParam.mMaxHP > 4000;
        }
        cheat = cheat || status->mNakedParam.mAtk > 2000.0f;
        cheat = cheat || status->mNakedParam.mMAtk > 5000.0f;
        cheat = cheat || status->mNakedParam.mDef > 1500.0f;
        cheat = cheat || status->mNakedParam.mMDef > 800.0f;
        cheat = cheat || status->mNakedParam.mAgi > 250;
        cheat = cheat || status->mNakedParam.mKnockBackResist > 3;
        cheat = cheat || status->mGrowth.mLv > 60.0f;
    }
    cheat = cheat || status->mBaseParam.mRange > 50.0f;
    cheat = cheat || player->GetMoveSpeed() > 1.5f;
    cheat = cheat || status->mNakedParam.mCriticalRate > 0.2f;
    cheat = cheat || status->mNakedParam.mHPRecovery > 0.01f;
    cheat = cheat || status->mNakedParam.CheckParamFlag(CharaParamBase::FLAG_NO_PHYSICAL_DAMAGE);
    cheat = cheat || status->mNakedParam.CheckParamFlag(CharaParamBase::FLAG_NO_MAGIC_DAMAGE);
    cheat = cheat || status->mNakedParam.CheckParamFlag(0x2000);
    cheat = cheat || status->mNakedParam.CheckParamFlag(CharaParamBase::FLAG_POISON_ATTACKER);
    cheat = cheat || status->mNakedParam.CheckParamFlag(CharaParamBase::FLAG_RESIST_CIRCLE);
    cheat = cheat || status->mNakedParam.CheckParamFlag(CharaParamBase::FLAG_NO_SILENCE);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_POISON);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_SILENCE);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_SLEEP);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_DEAD);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_STONE);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_PARALYSIS);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_DIZZY);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_BETOBETO);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_GUARD_BREAK);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_WEAK_POISON);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_STOP);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_SLIP);
    cheat = cheat || status->HasImmuneCondition(CharaStatus::COND_NO_SKILL_GAUGE);
    cheat = cheat || status->CheckCondition(CharaStatus::COND_INVINCIBLE);
    cheat = cheat || status->CheckCondition(CharaStatus::COND_FRIENDLY_FIRE);
    cheat = cheat || player->CheckFlag(CharaTask::CHARA_FLAG_INVINCIBLE);
    cheat = cheat || player->mTransparent;
    cheat = cheat || status->mGrowth.mMaxHP > 0.1f;
    cheat = cheat || status->mGrowth.mAtk > 0.1f;
    cheat = cheat || status->mGrowth.mMAtk > 0.1f;
    cheat = cheat || status->mGrowth.mDef > 0.1f;
    cheat = cheat || status->mGrowth.mMDef > 0.1f;
    cheat = cheat || status->mGrowth.mAgi > 0;
    return cheat;
}

int Manager2::IsStartLocked() {
    PlayerInfo* host = FindPlayerById(gNetManager->GetHostId());
    if (host != 0) {
        return host->mIsStartLocked;
    }
    return 0;
}

// Written by the host only.
void Manager2::SetStartLocked(int locked) {
    if (IsHost()) {
        PlayerInfo* host = FindPlayerById(gNetManager->GetHostId());
        if (host != 0) {
            host->mIsStartLocked = locked;
        }
    }
}

ManagerMP* ManagerMP::instance_;
PacketPackMP* PacketPackMP::instance_;

}  // namespace MP
