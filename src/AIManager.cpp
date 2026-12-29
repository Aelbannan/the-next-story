#include "AIManager.h"

#include "AI/Script/CharaAi.h"
#include "AI/Script/ScriptLibrary.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "FriendManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "SkillEffectManager.h"
#include "TacView.h"
#include "TeamAIManager.h"
#include "atn/ColliUtil.h"
#include "atn/DrawHelper.h"
#include "atn/Keyboard.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "db/CharaParam.h"
#include "db/Skill.h"

#include <boost/lexical_cast.hpp>  // not used here; inferred from ~std::exception, the first weak function of the file
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Unused table, the compiler dropped it. Known only from the three texts at 0x8072FA00 in front of all others: they are
// the ones that later tables use again. Entries with other texts would leave no trace, so the list may be incomplete.
static const char* const sUnusedNames[] = {"ワープ", "ポイント移動", "隠れる"};

// Texts of the debug window: CharaAIData::mState, CharaAIData::mActMode and AIManager::mDebugKind.
static const char* const sStateName[] = {
    "初期状態", "待機", "ワープ", "ポイント移動", "隠れ移動", "バトル移動", "追跡", "隠れる",
    "近距離攻撃", "遠距離攻撃", "逃げる", "アイドリング", "回復", "防御体勢", 0,
};
static const char* const sActionName[] = {
    "待機", "目的地移動", "隠れる移動", "キャラ移動", "バトル移動", "近距離攻撃", "遠距離攻撃", "スキル",
    "ポイントガード", "キャラガード", "ダイブ", "ワープ", "ワープポイント移動", "キャラ追跡", "回復サークル移動",
    "回復サークルガード", "拠点エリア移動", "防御体勢", "キャラ移動+ROT", "元の位置に戻る", "1モーション",
    "2モーション", "3モーション", 0,
};
static const char* const sKindName[] = {"[TPC]", "[Enemy]", "[Friend]", "[Player]", "[NPC]", 0};

AIManager* AIManager::instance_;

// One bit for each HidePoint that AIManager::FindHidePoint has tested.
static unsigned int sTestedPoints[128];

AIManager* AIManager::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) AIManager(parent);
    }
    return instance_;
}

AIManager::AIManager(atn::Task* parent)
    : atn::Task(parent),
      mUnk48(0),
      mUnk4C(0),
      mDebugMode(0),
      mDrawHate(0),
      mDrawGlobalVar(0),
      mDebugKind(DEBUG_KIND_TPC),
      mDebugPlayer(0),
      mDebugFriend(0),
      mDebugNpc(0),
      mDebugTpc(0),
      mDebugEnemy(0),
      mUpdateGroup(0),
      mStepTime(0.0f),
      mStepNum(1),
      mUnkDC(0),
      mAttackTargetFrame(-1),
      mSupportTargetFrame(450),
      mOffensiveWithTarget(1) {
    CreateScriptLibrary();
    atn::MindowsFolder* folder = mFolder.CreateFolder("AIManager");
    folder->AddBool("DebugMode", &mDebugMode, 0, 0);
    folder->AddBool("DrawHate", &mDrawHate, 0, 0);
    atn::MindowsFolder* target = folder->AddFolder("Target");
    target->AddInt("AttackTargetFrame", &mAttackTargetFrame, -1, 9999, 1, 0, 0);
    target->AddInt("SupportTargetFrame", &mSupportTargetFrame, -1, 9999, 1, 0, 0);
    target->AddBool("OffensiveWithTarget", &mOffensiveWithTarget, 0, 0);
    memset(mGlobalVar, 0, sizeof(mGlobalVar));
    TeamAIManager::SetTask(this);
}

AIManager::~AIManager() {
    instance_ = 0;
    DeleteScriptLibrary();
}

bool AIManager::Query() {
    if (IsChildTaskAllQueried() == 0) {
        return false;
    }
    SetTaskPause(1);
    return true;
}

void AIManager::Execute() {
    mStepTime += atn::RenderConfig::Order()->GetFrameStep();
    mStepNum = 0;
    while (mStepTime >= 1.0f) {
        mStepTime -= 1.0f;
        mStepNum++;
    }
    mUnkDC = 300;
    mUpdateGroup = (mUpdateGroup + 1) % 4;
    UpdateTargets();
}

void AIManager::Draw() {
    if (mDebugMode != 0) {
        if (atn::Mindows::instance_ == 0 || atn::Mindows::instance_->IsOpen() == 0) {
            // Up and down change the kind, left and right the character.
            if (atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0xF1B8) ||
                atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0xF1B2)) {
                if (atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0xF1B8)) {
                    mDebugKind--;
                    if (mDebugKind < 0) {
                        mDebugKind = DEBUG_KIND_NPC;
                    }
                } else if (atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0xF1B2)) {
                    mDebugKind++;
                    if (mDebugKind >= 5) {
                        mDebugKind = DEBUG_KIND_TPC;
                    }
                }
            } else if (atn::Keyboard::instance_->Repeat(atn::Keyboard::PORT_0, 0xF1B4)) {
                switch (mDebugKind) {
                case DEBUG_KIND_TPC:
                    if (mDebugTpc != 0) {
                        NpcTask* npc = mDebugTpc->GetPrev();
                        while (npc != 0 && npc->mIsTpc == 0) {
                            npc = npc->GetPrev();
                        }
                        if (npc == 0) {
                            npc = NpcManager::instance_->GetCharaBottom();
                            // BUG: ends only at the present character, so the first one has no way to the last one.
                            while (npc != mDebugTpc || npc->mIsTpc == 0) {
                                npc = npc->GetPrev();
                            }
                        }
                        mDebugTpc = npc;
                    }
                    break;
                case DEBUG_KIND_ENEMY:
                    if (mDebugEnemy != 0) {
                        if (mDebugEnemy->GetPrev() != 0) {
                            mDebugEnemy = mDebugEnemy->GetPrev();
                        } else {
                            mDebugEnemy = EnemyManager::instance_->GetCharaBottom();
                        }
                    }
                    break;
                case DEBUG_KIND_FRIEND:
                    if (mDebugFriend != 0) {
                        if (mDebugFriend->GetPrev() != 0) {
                            mDebugFriend = mDebugFriend->GetPrev();
                        } else {
                            mDebugFriend = PlayerManager::instance_->GetCharaBottom();
                        }
                    }
                    break;
                case DEBUG_KIND_NPC:
                    if (mDebugNpc != 0) {
                        NpcTask* npc = mDebugNpc->GetPrev();
                        while (npc != 0 && npc->mIsTpc != 0) {
                            npc = npc->GetPrev();
                        }
                        if (npc == 0) {
                            npc = NpcManager::instance_->GetCharaBottom();
                            // BUG: the same as for mDebugTpc above.
                            while ((npc != 0 && npc != mDebugNpc) || npc->mIsTpc != 0) {
                                npc = npc->GetPrev();
                            }
                        }
                        mDebugNpc = npc;
                    }
                    break;
                }
            } else if (atn::Keyboard::instance_->Repeat(atn::Keyboard::PORT_0, 0xF1B6)) {
                switch (mDebugKind) {
                case DEBUG_KIND_TPC:
                    if (mDebugTpc != 0) {
                        NpcTask* npc = mDebugTpc->GetNext();
                        while (npc != 0 && npc->mIsTpc == 0) {
                            npc = npc->GetNext();
                        }
                        if (npc == 0) {
                            npc = NpcManager::instance_->GetCharaTop();
                            while (npc->mIsTpc == 0) {
                                npc = npc->GetNext();
                            }
                        }
                        mDebugTpc = npc;
                    }
                    break;
                case DEBUG_KIND_ENEMY:
                    if (mDebugEnemy != 0) {
                        if (mDebugEnemy->GetNext() != 0) {
                            mDebugEnemy = mDebugEnemy->GetNext();
                        } else {
                            mDebugEnemy = EnemyManager::instance_->GetCharaTop();
                        }
                    }
                    break;
                case DEBUG_KIND_FRIEND:
                    if (mDebugFriend != 0) {
                        if (mDebugFriend->GetNext() != 0) {
                            mDebugFriend = mDebugFriend->GetNext();
                        } else {
                            mDebugFriend = FriendManager::instance_->GetFriendTop();
                        }
                    }
                    break;
                case DEBUG_KIND_NPC:
                    if (mDebugNpc != 0) {
                        NpcTask* npc = mDebugNpc->GetNext();
                        while (npc != 0 && npc->mIsTpc != 0) {
                            npc = npc->GetNext();
                        }
                        if (npc == 0) {
                            npc = NpcManager::instance_->GetCharaTop();
                            while (npc != 0 && npc->mIsTpc != 0) {
                                npc = npc->GetNext();
                            }
                        }
                        mDebugNpc = npc;
                    }
                    break;
                }
            }
        }
    }

    if (mDebugMode != 0) {
        atn::DrawHelper* helper = atn::DrawHelper::instance_;
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        if (helper == 0 || scene == 0) {
            return;
        }

        float z = -100.0f;
        float x = 10.0f;
        float y = 10.0f;
        float width = 250.0f;
        float height = 430.0f;
        float lineHeight = 15.0f;
        float fontSize = 12.0f;
        helper->DrawD2Rect(x, y, z, width, height, 0x90000000);

        float nameX = x + 5.0f;
        float nameX2 = x + width * 0.5f + 5.0f;
        float textY = lineHeight;
        float valueX = x + 82.0f;
        float valueX2 = x + width * 0.5f + 82.0f;
        unsigned int nameColor = 0xD0FFFFAA;
        CharaTask* chara = 0;
        switch (mDebugKind) {
        case DEBUG_KIND_TPC:
            chara = mDebugTpc;
            break;
        case DEBUG_KIND_ENEMY:
            chara = mDebugEnemy;
            break;
        case DEBUG_KIND_FRIEND:
            chara = mDebugFriend;
            break;
        case DEBUG_KIND_PLAYER:
            chara = mDebugPlayer;
            break;
        case DEBUG_KIND_NPC:
            chara = mDebugNpc;
            break;
        }
        helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, sKindName[mDebugKind], 0xFFFFFFFF, true, 1, 0.0f,
                         false);
        textY += lineHeight;

        if (chara != 0) {
            char text[0x100];
            const CharaAIData* data = chara->GetAIData();
            const CharaParam* param = chara->GetParam();
            const db::AITable* aiTable = chara->GetAITable();

            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "CharaID", nameColor, true, 1, 0.0f, false);
            // The formats end with a second zero in the original data (0x8072FDF5 and following).
            sprintf(text, "%s\0", chara->GetCharaIdName());
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Name", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%s\0", chara->GetCharaIdTable()->mDebugName);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "ScriptID", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", chara->GetScriptId());
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "Unique", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", chara->mUnique);
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "AI", nameColor, true, 1, 0.0f, false);
            if (aiTable != 0) {
                sprintf(text, "%04d_%02d (%s)\0", aiTable->mNumber / 100, aiTable->mNumber % 100, aiTable->mName);
                helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            }
            textY += lineHeight;
            textY += 5.0f;

            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "State", nameColor, true, 1, 0.0f, false);
            if (0 <= data->mState && data->mState < 14) {
                sprintf(text, "%s\0", sStateName[data->mState]);
            } else {
                sprintf(text, "%d\0", data->mState);
            }
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "ActMode", nameColor, true, 1, 0.0f, false);
            if (0 <= data->mActMode && data->mActMode < 23 && 0 <= data->mOldActMode && data->mOldActMode < 23) {
                sprintf(text, "Now:%s Old:%s Sub:%d\0", sActionName[data->mActMode], sActionName[data->mOldActMode],
                        data->mActModeSub);
            } else {
                sprintf(text, "Now:%d Old:%d Sub:%d\0", data->mActMode, data->mOldActMode, data->mActModeSub);
            }
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "ActCount", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", data->mActCount);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "ActEndFlg", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", data->mActEndFlg);
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Now", nameColor, true, 1, 0.0f, false);
            if (data->mPointMove.mNow > 0) {
                sprintf(text, "%d\0", scene->mMovePointList[data->mPointMove.mNow - 1].mId);
            } else {
                sprintf(text, "%d\0", 0);
            }
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "Next", nameColor, true, 1, 0.0f, false);
            if (data->mPointMove.mNext > 0) {
                sprintf(text, "%d\0", scene->mMovePointList[data->mPointMove.mNext - 1].mId);
            } else {
                sprintf(text, "%d\0", 0);
            }
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Dest", nameColor, true, 1, 0.0f, false);
            if (data->mPointMove.mDest > 0) {
                sprintf(text, "%d\0", scene->mMovePointList[data->mPointMove.mDest - 1].mId);
            } else {
                sprintf(text, "%d\0", 0);
            }
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "Hide", nameColor, true, 1, 0.0f, false);
            if (data->mPointMove.mHide > 0) {
                sprintf(text, "%d\0", scene->mHidePointList[data->mPointMove.mHide - 1].mId);
            } else {
                sprintf(text, "%d\0", 0);
            }
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Time", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", data->mTime);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "StateTimer", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", data->mStateTimer);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "AreaID", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d / %d\0", data->mAreaID, data->mBaseAreaID);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "ShootAreaID", nameColor, true, 1, 0.0f,
                             false);
            if (scene->FindAiArea(data->mAreaID) != 0) {
                sprintf(text, "%d\0", scene->FindAiArea(data->mAreaID)->mShootAreaID);
            } else {
                sprintf(text, "0\0");
            }
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "ArmsNo", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", chara->mArmsNo + 1);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "GroupID", nameColor, true, 1, 0.0f, false);
            if (data->mTeamAI != 0) {
                sprintf(text, "%d\0", data->mTeamAI->GetTeamId());
                helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            }
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "BattleMode", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%d\0", data->mBattleMode);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            helper->DrawFont(nameX2, textY, z - 1.0f, fontSize, fontSize, "ActionFlag", nameColor, true, 1, 0.0f,
                             false);
            sprintf(text, "%d\0", data->mActionFlag);
            helper->DrawFont(valueX2, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            textY += 5.0f;

            for (unsigned int i = 0; i < 8; i++) {
                sprintf(text, "L%02d=%.1f\0", i + 1, data->mVar[i]);
                helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
                sprintf(text, "L%02d=%.1f\0", i + 9, data->mVar[i + 8]);
                helper->DrawFont(75.0f + nameX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f,
                                 false);
                sprintf(text, "L%02d=%.1f\0", i + 17, data->mVar[i + 16]);
                helper->DrawFont(150.0f + nameX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f,
                                 false);
                textY += lineHeight;
            }
            textY += 5.0f;

            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Task", nameColor, true, 1, 0.0f, false);
            sprintf(text, "Q:%d P:%d F:%d\0", chara->IsQueriedTask() ? 1 : 0, chara->IsPausedTask() ? 1 : 0,
                    chara->IsFreezeTask() ? 1 : 0);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "CtrlMode", nameColor, true, 1, 0.0f, false);
            sprintf(text, "Now:%d Old:%d Sub:%d\0", chara->GetCtrlMode(), chara->GetPrevCtrlMode(),
                    chara->GetCtrlModeSub());
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Action", nameColor, true, 1, 0.0f, false);
            sprintf(text, "Hide:%d Crouch:%d Guard:%d\0", chara->GetHide(), chara->GetCrouch(), chara->GetGuard());
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);
            textY += lineHeight;
            helper->DrawFont(nameX, textY, z - 1.0f, fontSize, fontSize, "Comment", nameColor, true, 1, 0.0f, false);
            sprintf(text, "%s\0", data->mComment);
            helper->DrawFont(valueX, textY, z - 1.0f, fontSize, fontSize, text, 0xD0FFFFFF, true, 1, 0.0f, false);

            if (data->mPointMove.mNow > 0 && data->mPointMove.mNow <= scene->mMovePointNum) {
                const gs::MovePoint& point = scene->mMovePointList[data->mPointMove.mNow - 1];
                helper->DrawCylinder(point.mPosition.x, 4.0f + point.mPosition.y, point.mPosition.z, 0.0f,
                                     point.mRadius, 1.0f, 12, 0xFF99FF99);
            }
            if (data->mPointMove.mNext > 0 && data->mPointMove.mNext <= scene->mMovePointNum) {
                const gs::MovePoint& point = scene->mMovePointList[data->mPointMove.mNext - 1];
                helper->DrawCylinder(point.mPosition.x, 3.0f + point.mPosition.y, point.mPosition.z, 0.0f,
                                     point.mRadius, 1.0f, 12, 0xFF9999FF);
            }
            if (data->mPointMove.mDest > 0 && data->mPointMove.mDest <= scene->mMovePointNum) {
                const gs::MovePoint& point = scene->mMovePointList[data->mPointMove.mDest - 1];
                helper->DrawCylinder(point.mPosition.x, 2.0f + point.mPosition.y, point.mPosition.z, 0.0f,
                                     point.mRadius, 1.0f, 12, 0xFFFF9999);
            }
            if (data->mPointMove.mHide > 0 && data->mPointMove.mHide <= scene->mHidePointNum) {
                const gs::HidePoint& point = scene->mHidePointList[data->mPointMove.mHide - 1];
                helper->DrawCylinder(point.mPosition.x, 2.0f + point.mPosition.y, point.mPosition.z, 0.0f, 3.0f, 1.0f,
                                     12, 0xFFFFFF99);
            }

            atn::Vector3 head = chara->GetPosition();
            float offsetY = 17.0f;
            head.y += offsetY;
            helper->DrawArrow(head + atn::Vector3(0.0f, 15.0f, 0.0f), head, 0.0f, 7.0f, 0xFF00FFFF);

            if (param != 0 && aiTable != 0) {
                atn::Vector3 position = chara->GetPosition();
                atn::Vector3 rotation = chara->GetRotation();
                helper->DrawFan(position.x, position.y + 3.0f, position.z, rotation.y, z, aiTable->mSightRange,
                                atn::math::DegreeToRadian(aiTable->mSightAngle), 12, 0xFFFFFF00);
                helper->DrawCircle(position.x, 3.0f + position.y, position.z, z, aiTable->mNearRange, 12, 0xFFFF9900);
            }
            if (data->mPointMove.mHide > 0) {
                const atn::Vector3& target = data->mPointMove.mHidePosition;
                helper->DrawCylinder(target.x, target.y, target.z, 0.0f, 1.0f, 10.0f, 12, 0xFF88FFFF);
            }

            if (mDrawHate != 0) {
                helper->DrawD2Rect(x + width, y, z, 180.0f, height, 0x90000000);
                nameX += width;
                helper->DrawFont(nameX, lineHeight, z, fontSize, fontSize, "Hate", nameColor, true, 1, 0.0f, false);
                float hateY = lineHeight + lineHeight;
                const BattleTask::HateStruct* hates = BattleTask::instance_->GetHate();
                int index = BattleTask::instance_->GetCharaIndex(chara);
                if (index >= 0) {
                    for (int i = 0; i < BattleTask::instance_->mCharaNum; i++) {
                        sprintf(text, "%s: %d, %.2f, %.2f\0", hates[i].mChara->GetCharaIdName(),
                                hates[index].CalcHate(i), hates[index].mHateRate[i], hates[i].mHatedRate);
                        const CharaTask* other = hates[i].mChara;
                        if (other->IsLiving() &&
                            (other->IsPlayer() || other->mAIData.mBattleMode != 0)) {
                            unsigned int color = 0xFFFFFFFF;
                            if (chara->IsSameSide(hates[i].mChara, 1)) {
                                color = 0x80FFFFFF;
                            }
                            if (data->mTarget == other) {
                                color = 0xFFFFB0B0;
                            }
                            helper->DrawFont(nameX, hateY, z, fontSize, fontSize, text, color, true, 1, 0.0f, false);
                            hateY += lineHeight;
                        }
                    }
                }
            }
        }
    }

    if (mDrawGlobalVar != 0) {
        atn::DrawHelper* helper = atn::DrawHelper::instance_;
        if (helper != 0) {
            float z = -100.0f;
            float lineHeight = 14.0f;
            float fontSize = 13.0f;
            float x = 10.0f;
            float y = 330.0f;
            helper->DrawD2Rect(x, y, z, 320.0f, 120.0f, 0x44000000);
            x += 5.0f;
            y += 5.0f;
            for (int i = 0; i < 4; i++) {
                char text[0x100];
                sprintf(text, "G%02d=%.1f\0", i + 1, mGlobalVar[i]);
                helper->DrawFont(x, y, z - 1.0f, fontSize, fontSize, text, 0xFFFFFFFF, true, 1, 0.0f, false);
                sprintf(text, "G%02d=%.1f\0", i + 5, mGlobalVar[i + 4]);
                helper->DrawFont(75.0f + x, y, z - 1.0f, fontSize, fontSize, text, 0xFFFFFFFF, true, 1, 0.0f, false);
                sprintf(text, "G%02d=%.1f\0", i + 9, mGlobalVar[i + 8]);
                helper->DrawFont(150.0f + x, y, z - 1.0f, fontSize, fontSize, text, 0xFFFFFFFF, true, 1, 0.0f, false);
                sprintf(text, "G%02d=%.1f\0", i + 13, mGlobalVar[i + 12]);
                helper->DrawFont(225.0f + x, y, z - 1.0f, fontSize, fontSize, text, 0xFFFFFFFF, true, 1, 0.0f, false);
                y += lineHeight;
            }
        }
    }
}

void AIManager::StartScene() {
    TeamAIManager::instance_->CreateTeams();
    mStepNum = 1;
    ExecuteScript(PlayerManager::instance_->GetCharaTop());
    for (PlayerTask* player = FriendManager::instance_->GetFriendTop(); player != 0; player = player->GetNext()) {
        if (!player->GetAIData()->mIsAssigned) {
            WarpToRandomPoint(player, 0);
        }
        ExecuteScript(player);
        player->GetAIData()->mStartMovePoint = player->GetAIData()->mPointMove.mNow;
    }
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        ExecuteScript(npc);
        npc->GetAIData()->mStartMovePoint = npc->GetAIData()->mPointMove.mNow;
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (!enemy->GetAIData()->mIsAssigned) {
            WarpToRandomPoint(enemy, 0);
        }
        ExecuteScript(enemy);
        enemy->GetAIData()->mStartMovePoint = enemy->GetAIData()->mPointMove.mNow;
    }
    fn_8001C1BC();
    SetTaskPause(0);

    mDebugEnemy = EnemyManager::instance_->GetCharaTop();
    mDebugFriend = FriendManager::instance_->GetFriendTop();
    mDebugPlayer = PlayerManager::instance_->GetCharaTop();
    mDebugNpc = NpcManager::instance_->GetCharaTop();
    while (mDebugNpc != 0 && mDebugNpc->mIsTpc != 0) {
        mDebugNpc = mDebugNpc->GetNext();
    }
}

// Puts a character at a position and turns it at random. Inlined in AIManager::WarpToRandomPoint: the locals lie below
// the result of the call, and the position is copied. The name is descriptive.
inline void WarpToPoint(CharaTask* chara, const atn::Vector3& point) {
    atn::Vector3 position = point;
    atn::Vector3 rotation = chara->GetRotation();
    rotation.y = 2.0f * (float)M_PI * RANDOM_RATE() - (float)M_PI;
    chara->SetPosition(position);
    chara->SetRotation(rotation);
}

void AIManager::WarpToRandomPoint(CharaTask* chara, boost::function<bool(const gs::MovePoint&)> function) {
    int no = GetRandomMovePoint(chara->GetAIData()->mAreaID, function);
    WarpToPoint(chara, GameTask::instance_->GetCurrentScene()->GetRandomMovePosition(no));
}

int AIManager::GetRandomMovePoint(int area, boost::function<bool(const gs::MovePoint&)> function) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int total = 0;
    atn::SimpleArray<int> weights;
    weights.Create(scene->mMovePointNum);
    memset(weights.GetData(), 0, sizeof(int) * weights.size());
    if (area > 0) {
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            if (scene->mMovePointList[no - 1].mEnable != 0) {
                const gs::MovePoint& point = *scene->GetMovePointByNo(no);
                weights[no - 1] = 0;
                if (function.empty()) {
                    if (area == point.mAreaID) {
                        weights[no - 1] = (int)point.mRadius + (point.mPopular < 100 ? point.mPopular : 100) * 5;
                    }
                } else if (function(point)) {
                    weights[no - 1] = (int)point.mRadius + (point.mPopular < 100 ? point.mPopular : 100) * 5;
                }
            }
        }
    } else {
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            if (scene->mMovePointList[no - 1].mEnable != 0) {
                const gs::MovePoint& point = *scene->GetMovePointByNo(no);
                if (function.empty() || function(point)) {
                    weights[no - 1] = (int)point.mRadius + (point.mPopular < 100 ? point.mPopular : 100) * 5;
                }
            }
        }
    }

    for (int no = 1; no <= scene->GetMovePointNum(); no++) {
        if (scene->mMovePointList[no - 1].mEnable != 0) {
            total += weights[no - 1];
        }
    }
    if (total == 0) {
        return -1;
    }
    int value = rand() % total;
    int result;
    for (int no = 1; no <= scene->GetMovePointNum(); no++) {
        if (scene->mMovePointList[no - 1].mEnable != 0) {
            if (value < weights[no - 1]) {
                result = no;
                break;
            }
            value -= weights[no - 1];
        }
    }
    return result;
}

void AIManager::ClearTargets() {
    mTargets.clear();
    mMagicCircleTarget.Clear();
    mCharaTargets.clear();
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            player->mPrevTeam = player->mTeam;
            player->mTeam = 0;
            player->GetAIData()->mBaseAreaID = 0;
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            enemy->mPrevTeam = enemy->mTeam;
            enemy->mTeam = 1;
            enemy->GetAIData()->mBaseAreaID = 0;
        }
    }
}

void AIManager::ResetTargets() { ClearTargets(); }

int AIManager::ExecuteScript(CharaTask* chara) {
    if (chara->GetCtrlMode() != CharaTask::CONTROL_MODE_AI) {
        return 0;
    }
    if (chara->IsUntargetable() || chara->GetAiNo() == 0) {
        return 0;
    }
    int result = 0;
    for (int i = 0; i < mStepNum; i++) {
        if (chara->mType == CharaTask::TYPE_NPC && chara->mAiType == 1) {
            result = RunTownScript(chara);
        } else {
            result = RunBattleScript(chara);
        }
    }
    return result;
}

int AIManager::RunBattleScript(CharaTask* chara) {
    const db::AITable* aiTable = chara->GetAITable();
    CharaAIData* data = chara->GetAIData();
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (scene == 0 || aiTable == 0) {
        return 0;
    }

    int oldState = data->mState;
    float targetDistance = 9999.0f;
    if (data->mTarget != 0) {
        targetDistance = (chara->GetPosition() - data->mTarget->GetPosition()).GetLength() -
                         data->mTarget->GetCollisionRadius();
    }
    float distance = 9999.0f;
    if (data->mGuardTarget != 0) {
        distance = (chara->GetPosition() - data->mGuardTarget->GetPosition()).GetLength();
    }
    float hp = 0.0f;
    float mp = 0.0f;
    if (!chara->IsDead()) {
        if (chara->GetStatus()->GetMaxHP() > 0) {
            hp = 100.0f * chara->GetStatus()->mHP / chara->GetStatus()->GetMaxHP();
        }
        if (chara->GetStatus()->mBaseParam.mMaxMP > 0) {
            mp = 100.0f * chara->GetStatus()->mMP / chara->GetStatus()->mBaseParam.mMaxMP;
        }
    }
    if (data->mState == CharaAIData::STATE_INIT) {
        int movePointType = data->mPointMove.mMovePointType;
        data->mPointMove.mNow = scene->FindMovePoint(chara->GetPosition(), chara->GetColliMask(), data->mAreaID,
                                                    movePointType, -1.0f, 1);
    }

    ScriptInput* input = GetScriptInput();
    input->mSelf = chara;
    input->mState = data->mState;
    input->mOrderDone = data->mActEndFlg;
    input->mStateTime = data->mStateTimer;
    input->mPosition = chara->GetPosition();
    input->mTargetDistance = targetDistance;
    input->mTarget = data->mTarget;
    input->mGuardTargetDistance = distance;
    input->mGuardTarget = data->mGuardTarget;
    input->mHasTargetGimmick = data->mTargetGimmick != 0;
    input->mNearRange = aiTable->mNearRange;
    input->mMiddleRange = aiTable->mMiddleRange;
    input->mFarRange = aiTable->mFarRange;
    input->mBattleMoveRange = aiTable->mBattleMoveRange;
    input->mBattleMoveRange1 = aiTable->mBattleMoveRange1;
    input->mBattleMoveRange2 = aiTable->mBattleMoveRange2;
    if (chara->IsFriend() && GameTask::instance_ != 0 &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_GATHERING_FAR) > 0) {
        input->mBattleMoveRange1 *= 3;
        input->mBattleMoveRange2 *= 3;
    }
    input->mHideFrameMean = aiTable->mHideFrameMean;
    input->mHideFrameWidth = aiTable->mHideFrameWidth;
    input->mBattleMoveWaitMean = aiTable->mBattleMoveWaitMean;
    input->mBattleMoveWaitWidth = aiTable->mBattleMoveWaitWidth;
    for (int i = 0; i < 9; i++) {
        input->mParam[i + 1] = aiTable->mParams[i];
    }
    input->mHpPercent = hp;
    input->mMpPercent = mp;
    input->mStartMovePoint = data->mStartMovePoint;
    input->mHidePoint = data->mPointMove.mHide;
    input->mArmsNo = chara->mArmsNo;
    input->mBattleMode = data->mBattleMode;
    // The limits of these two loops are unsigned, as the way they are unrolled shows;
    // that they are the sizes of the arrays is inferred.
    for (int i = 0; i < sizeof(data->mVar) / sizeof(data->mVar[0]); i++) {
        input->mVar[i + 1] = data->mVar[i];
    }
    for (int i = 0; i < sizeof(mGlobalVar) / sizeof(mGlobalVar[0]); i++) {
        input->mGlobalVar[i + 1] = mGlobalVar[i];
    }
    for (int i = 0; i < 4; i++) {
        input->mChara[i + 1] = data->mChara[i];
    }

    SetScriptChara(chara);
    SetScriptTeam(data->mTeamAI);
    RunScript(aiTable->mName);
    SetScriptChara(0);
    SetScriptTeam(0);

    ScriptOutput* output = GetScriptOutput();
    if (output->mChanged > 0) {
        data->mState = output->mState;
        if (output->mArmsNo != chara->mArmsNo) {
            if (output->mArmsNo >= 0) {
                if (output->mArmsNo < static_cast<int>(chara->GetArmsList().size())) {
                    chara->ChangeArms(output->mArmsNo, 0, 0);
                }
            } else {
                chara->RemoveArms(0);
            }
        }
        data->mBattleMode = output->mBattleMode;
        for (int i = 0; i < sizeof(data->mVar) / sizeof(data->mVar[0]); i++) {
            data->mVar[i] = output->mVar[i + 1];
        }
        for (int i = 0; i < sizeof(mGlobalVar) / sizeof(mGlobalVar[0]); i++) {
            mGlobalVar[i] = output->mGlobalVar[i + 1];
        }
        for (int i = 0; i < 4; i++) {
            data->mChara[i] = output->mChara[i + 1];
        }
    }
    if (oldState != data->mState) {
        data->mStateTimer = 0;
        data->mActEndFlg = 0;
    } else {
        data->mStateTimer++;
    }
    if (data->mTargetGimmick != 0 && data->mTargetGimmick->IsDamageable() == 0) {
        data->mTargetGimmick = 0;
    }
    return 1;
}

int AIManager::RunTownScript(CharaTask* chara) {
    if (mUpdateGroup != chara->GetUnique() % 4) {
        chara->GetAIData()->mStateTimer++;
        return 0;
    }

    const db::AITable* aiTable = chara->GetAITable();
    CharaAIData* data = chara->GetAIData();
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (scene == 0 || aiTable == 0) {
        return 0;
    }
    int oldState = data->mState;
    if (data->mState == CharaAIData::STATE_INIT) {
        int movePointType = data->mPointMove.mMovePointType;
        data->mPointMove.mNow = scene->FindMovePoint(chara->GetPosition(), chara->GetColliMask(), data->mAreaID,
                                                    movePointType, -1.0f, 1);
    }

    ScriptInput* input = GetScriptInput();
    input->mSelf = chara;
    input->mState = data->mState;
    input->mOrderDone = data->mActEndFlg;
    input->mStateTime = data->mStateTimer;
    input->mPosition = chara->GetPosition();
    input->mNearRange = aiTable->mNearRange;
    input->mMiddleRange = aiTable->mMiddleRange;
    input->mFarRange = aiTable->mFarRange;
    for (int i = 0; i < 9; i++) {
        input->mParam[i + 1] = aiTable->mParams[i];
    }
    input->mStartMovePoint = data->mStartMovePoint;
    for (int i = 0; i < sizeof(data->mVar) / sizeof(data->mVar[0]); i++) {
        input->mVar[i + 1] = data->mVar[i];
    }
    for (int i = 0; i < sizeof(mGlobalVar) / sizeof(mGlobalVar[0]); i++) {
        input->mGlobalVar[i + 1] = mGlobalVar[i];
    }

    SetScriptChara(chara);
    SetScriptTeam(data->mTeamAI);
    RunScript(aiTable->mName);
    SetScriptChara(0);
    SetScriptTeam(0);

    ScriptOutput* output = GetScriptOutput();
    if (output->mChanged > 0) {
        data->mState = output->mState;
        for (int i = 0; i < sizeof(data->mVar) / sizeof(data->mVar[0]); i++) {
            data->mVar[i] = output->mVar[i + 1];
        }
        for (int i = 0; i < sizeof(mGlobalVar) / sizeof(mGlobalVar[0]); i++) {
            mGlobalVar[i] = output->mGlobalVar[i + 1];
        }
    }
    if (oldState != data->mState) {
        data->mStateTimer = 0;
        data->mActEndFlg = 0;
    } else {
        data->mStateTimer++;
    }
    return 1;
}

void AIManager::AddMaxHate(const CharaTask* chara, const CharaTask* target) {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->AddAttractHate(chara, target, 100000, -1);
    }
}

// Inlined in AIManager::SetAimGimmick, the name is descriptive.
static inline GimmickCommon* FindGimmick(int gimmickId, int no) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (scene != 0 && scene->GetMap() != 0) {
        if (gimmickId < 1000) {
            gimmickId *= 1000;
        }
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
            if (gimmickId == gimmick->GetId() && no == gimmick->GetNo()) {
                return gimmick;
            }
        }
    }
    return 0;
}

void AIManager::SetAimGimmick(CharaTask* chara, int gimmickId, int no) {
    chara->GetAIData()->mTargetGimmick = FindGimmick(gimmickId, no);
}

int AIManager::FindBaseArea(const CharaTask* chara, atn::Vector3* position) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene != 0) {
        float minSquareDistance = 1.0e16f;
        int index = -1;
        for (unsigned int i = 0; i < scene->GetAiAreaList().size(); i++) {
            const gs::AiArea& area = scene->GetAiAreaList()[i];
            if (area.mIsBaseArea != 0 && area.mAreaID == chara->mAIData.mBaseAreaID) {
                float squareDistance = (area.mPosition - chara->GetPosition()).GetSquareLength();
                if (minSquareDistance > squareDistance) {
                    minSquareDistance = squareDistance;
                    index = i;
                }
            }
        }
        if (index >= 0) {
            const gs::AiArea& area = scene->GetAiAreaList()[index];
            *position = area.mPosition + atn::Vector3(0.0f, area.mSize.y, 0.0f);
            return 1;
        }
    }
    return 0;
}

int AIManager::IsOutOfAiArea(const CharaTask* chara) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int result = 0;
    if (scene != 0 && chara->mAIData.mBaseAreaID > 0) {
        atn::Segment segment;
        segment.mStart = chara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f);
        segment.mEnd = chara->GetPosition() + atn::Vector3(0.0f, -20.0f, 0.0f);
        for (unsigned int i = 0; i < scene->GetAiAreaList().size(); i++) {
            const gs::AiArea& area = scene->GetAiAreaList()[i];
            if (area.mIsBaseArea != 0 && area.mAreaID == chara->mAIData.mBaseAreaID) {
                atn::Box box;
                box.mHalfSize = area.mSize;
                box.mMatrix = atn::RotMatrixY(area.mRotationY);
                result = 1;
                atn::Vector3 center = area.mPosition;
                center.y += area.mSize.y;
                box.mMatrix.SetTranslation(center);
                if (atn::IsOverlap(segment, box)) {
                    result = 0;
                    break;
                }
            }
        }
    }
    return result;
}

int AIManager::FindNearestRecoverCircle(const CharaTask* chara, atn::Vector3* position, float* radius) {
    float minSquareDistance = 1.0e16f;
    const SkillEffect* nearest = 0;
    for (unsigned int i = 0; i < 32; i++) {
        const SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        if (effect != 0 && effect->IsActive() && effect->IsTarget(chara) && IsRecoverCircle(effect->mSkill)) {
            float squareDistance = (chara->GetPosition() - effect->GetPosition()).GetSquareLength();
            if (squareDistance < minSquareDistance) {
                minSquareDistance = squareDistance;
                nearest = effect;
            }
        }
    }
    if (nearest != 0) {
        *position = nearest->GetPosition();
        *radius = nearest->GetRadius();
        return 1;
    }
    return 0;
}

AiTarget* AIManager::FindTargetByChara(const CharaTask* chara) {
    for (AiTarget* target = mTargets.begin(); target != mTargets.end(); target++) {
        if (target->mType == AiTarget::TYPE_CHARA && target->mChara == chara) {
            return target;
        }
    }
    return 0;
}

void AIManager::AddTarget(CharaTask* chara, CharaTask* target, const db::Skill* skill, int time) {
    AiTarget aiTarget;
    aiTarget.mType = AiTarget::TYPE_CHARA;
    aiTarget.mChara = target;
    aiTarget.mOwner = chara;
    aiTarget.mSkill = skill;
    aiTarget.mTime = time > 0 ? time : mAttackTargetFrame;
    AddTarget(aiTarget);
}

void AIManager::AddTarget(const AiTarget& target) {
    RemoveTarget(target.mOwner, 0);
    mCharaTargets.push_back(target);
}

AiTarget* AIManager::FindTarget(const CharaTask* chara, const db::Skill* skill) {
    for (AiTarget* target = mCharaTargets.begin(); target != mCharaTargets.end(); target++) {
        if (target->mOwner == chara && (skill == 0 || target->mSkill == skill)) {
            return target;
        }
    }
    return 0;
}

void AIManager::RemoveTarget(CharaTask* chara, const db::Skill* skill) {
    AiTarget* target = mCharaTargets.begin();
    while (target != mCharaTargets.end()) {
        if (target->mOwner == chara) {
            if (skill == 0) {
                if (TacView::instance_ != 0) {
                    TacView::instance_->SetCommandAiTargetTable(target->mOwner, 6);
                }
                mCharaTargets.erase(target);
            } else {
                const db::Skill* weakSkill = skill->mWeakSkillId > 0 ? db::GetSkill(skill->mWeakSkillId) : 0;
                if (target->mSkill == skill || (weakSkill != 0 && target->mSkill == weakSkill)) {
                    if (TacView::instance_ != 0) {
                        TacView::instance_->SetCommandAiTargetTable(target->mOwner, 6);
                    }
                    mCharaTargets.erase(target);
                } else {
                    target++;
                }
            }
        } else {
            target++;
        }
    }
}

void AIManager::UpdateTargets() {
    AiTarget* target = mTargets.begin();
    while (target != mTargets.end()) {
        bool remove = false;
        if (target->mType == AiTarget::TYPE_CHARA && target->mChara != 0 && !target->mChara->IsLiving()) {
            remove = true;
        }
        if (target->mTime >= 0 && --target->mTime == 0) {
            remove = true;
        }
        if (remove) {
            mTargets.erase(target);
        } else {
            target++;
        }
    }

    if (mUnk424.mType != AiTarget::TYPE_NONE && mUnk424.mTime >= 0 && --mUnk424.mTime < 0) {
        mUnk424.Clear();
    }
    if (mMagicCircleTarget.mType != AiTarget::TYPE_NONE) {
        SkillEffect* effect = mMagicCircleTarget.mSkillEffect;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            player->MoveToMagicCircle(effect);
        }
        mMagicCircleTarget.Clear();
    }

    target = mCharaTargets.begin();
    while (target != mCharaTargets.end()) {
        bool remove = false;
        if (target->mOwner != 0 && target->mOwner->IsFreezeTask()) {
            remove = true;
        }
        if (target->mTime >= 0 && --target->mTime == 0) {
            remove = true;
        }
        if (remove) {
            if (target->mOwner != 0) {
                if (TacView::instance_ != 0) {
                    TacView::instance_->SetCommandAiTargetTable(target->mOwner, 6);
                }
                mCharaTargets.erase(target);
            } else {
                target++;
            }
        } else {
            target++;
        }
    }
}

int AIManager::IsOutOfRecoverCircles(const CharaTask* chara) {
    for (unsigned int i = 0; i < 32; i++) {
        const SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        if (effect != 0 && effect->IsActive() && IsRecoverCircle(effect->mSkill) && effect->IsInside(chara, 1)) {
            return 0;
        }
    }
    return 1;
}

int AIManager::FindMovePointInDirection(const CharaTask* chara, float angle, float minLength, float maxLength,
                                        int minWeight, int flag) {
    if (chara != 0) {
        int baseAreaId = 0;
        if ((chara->mAIData.mActionFlag & CharaAIData::ACTION_FLAG_BASE_AREA) == CharaAIData::ACTION_FLAG_BASE_AREA) {
            baseAreaId = chara->mAIData.mBaseAreaID;
        }
        return FindMovePointInDirection(chara->GetPosition(), chara->GetRotation().y, chara->mAIData.mAreaID, angle,
                                        minLength, maxLength, baseAreaId, minWeight, flag, chara->GetColliMask(), 1);
    }
    return 0;
}

int AIManager::FindMovePointInDirection(const atn::Vector3& position, float rotationY, int areaId, float angle,
                                        float minLength, float maxLength, int baseAreaId, int minWeight, int flag,
                                        unsigned int colliMask, int checkWay) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int result = 0;
    if (scene != 0) {
        int start = scene->FindMovePoint(position, colliMask, 0, 0, -1.0f, checkWay);
        atn::Vector3 center = scene->mMovePointList[start - 1].mPosition;
        atn::Matrix3x4 matrix = atn::RotMatrixY(rotationY);
        atn::Vector3 direction;
        direction = atn::Vector3(0.0f, 0.0f, 1.0f);
        direction.Transform(matrix);
        float minDot = cos(atn::math::DegreeToRadian(0.5f * angle));

        // Without any weight all points have the same chance.
        int weight = 0;
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            const gs::MovePoint& point = scene->mMovePointList[no - 1];
            if (point.mEnable != 0 && (areaId <= 0 || point.mAreaID == areaId)) {
                weight += point.mPopular;
                if (weight > 0) {
                    break;
                }
            }
        }
        if (weight <= 0) {
            minWeight = -1;
        }

        int points[256];
        int count = 0;
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            const gs::MovePoint& point = scene->mMovePointList[no - 1];
            if (point.mEnable == 0) {
                continue;
            }
            if (start == no || start == 0) {
                continue;
            }
            if (scene->GetNextPoint(start, no) <= 0) {
                continue;
            }
            if (point.mPopular < minWeight) {
                continue;
            }
            if (flag >= 0 && point.mFlag != flag) {
                continue;
            }
            if (areaId > 0 && point.mAreaID != areaId) {
                continue;
            }
            if (baseAreaId > 0 && point.mBaseAreaID != baseAreaId) {
                continue;
            }
            atn::Vector3 pointDirection;
            pointDirection = point.mPosition - center;
            float squareLength = pointDirection.GetSquareLength();
            pointDirection.Normalize();
            if (squareLength < minLength * minLength) {
                continue;
            }
            if (maxLength * maxLength < squareLength) {
                continue;
            }
            if (pointDirection.Dot(direction) >= minDot && count < 255) {
                points[count++] = no;
            }
        }

        if (count > 0) {
            if (minWeight >= 0) {
                int total = 0;
                for (int i = 0; i < count; i++) {
                    total += scene->mMovePointList[points[i] - 1].mPopular;
                }
                int value = rand() % total;
                for (int i = 0; i < count; i++) {
                    int pointWeight = scene->mMovePointList[points[i] - 1].mPopular;
                    if (value < pointWeight) {
                        result = points[i];
                        break;
                    }
                    value -= pointWeight;
                }
            } else {
                result = points[rand() % count];
            }
        }
    }
    return result;
}

int AIManager::FindMovePointInDirection(int start, const atn::Vector3& position, float rotationY, int areaId,
                                        float angle, float minLength, float maxLength, int baseAreaId, int minWeight) {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int result = 0;
    if (scene != 0) {
        if (start == 0) {
            start = scene->FindMovePoint(position, 0, 0, 0, -1.0f, 0);
        }
        atn::Vector3 center = scene->mMovePointList[start - 1].mPosition;
        atn::Matrix3x4 matrix = atn::RotMatrixY(rotationY);
        atn::Vector3 direction;
        direction = atn::Vector3(0.0f, 0.0f, 1.0f);
        direction.Transform(matrix);
        float minDot = cos(atn::math::DegreeToRadian(0.5f * angle));

        int weight = 0;
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            const gs::MovePoint& point = scene->mMovePointList[no - 1];
            if (point.mEnable != 0 && (areaId <= 0 || point.mAreaID == areaId)) {
                weight += point.mPopular;
                if (weight > 0) {
                    break;
                }
            }
        }
        if (weight <= 0) {
            minWeight = -1;
        }

        int points[256];
        int nearPoints[256];  // near enough, in any direction
        int count = 0;
        int nearCount = 0;
        for (int no = 1; no <= scene->GetMovePointNum(); no++) {
            const gs::MovePoint& point = scene->mMovePointList[no - 1];
            if (point.mEnable == 0) {
                continue;
            }
            if (start == no || start == 0) {
                continue;
            }
            if (scene->GetNextPoint(start, no) <= 0) {
                continue;
            }
            if (point.mPopular < minWeight) {
                continue;
            }
            if (areaId > 0 && point.mAreaID != areaId) {
                continue;
            }
            if (baseAreaId > 0 && point.mBaseAreaID != baseAreaId) {
                continue;
            }
            atn::Vector3 pointDirection;
            pointDirection = point.mPosition - center;
            float squareLength = pointDirection.GetSquareLength();
            pointDirection.Normalize();
            if (maxLength * maxLength < squareLength) {
                continue;
            }
            if (nearCount < 255) {
                nearPoints[nearCount++] = no;
            }
            if (squareLength < minLength * minLength) {
                continue;
            }
            if (pointDirection.Dot(direction) >= minDot && count < 255) {
                points[count++] = no;
            }
        }
        if (count == 0) {
            memcpy(points, nearPoints, sizeof(points));
            count = nearCount;
        }

        if (count > 0) {
            if (minWeight >= 0) {
                result = points[0];
                int total = 0;
                for (int i = 0; i < count; i++) {
                    total += scene->mMovePointList[points[i] - 1].mPopular;
                }
                int value = rand() % total;
                for (int i = 0; i < count; i++) {
                    int pointWeight = scene->mMovePointList[points[i] - 1].mPopular;
                    if (value < pointWeight) {
                        result = points[i];
                        break;
                    }
                    value -= pointWeight;
                }
            } else {
                result = points[rand() % count];
            }
        }
    }
    return result;
}

int AIManager::FindHidePoint(atn::Vector3* position, int* edgeSide, const CharaTask* chara,
                             const atn::Vector3& direction, float angle, int ignoreTarget) {
    atn::Vector3 start = chara->GetPosition();
    atn::Vector3 target = chara->GetPosition();
    if (ignoreTarget == 0) {
        const CharaTask* targetChara = chara->mAIData.mTarget;
        if (targetChara == 0) {
            ignoreTarget = 1;
        } else {
            target = targetChara->GetPosition();
            int charaArea = chara->mAIData.mAreaID;
            if (charaArea > 0) {
                int targetArea = targetChara->mAIData.mAreaID;
                if (targetArea > 0 && charaArea != targetArea) {
                    ignoreTarget = 1;
                }
            }
        }
    }

    int area = chara->mAIData.mAreaID;
    int baseArea = chara->mAIData.mBaseAreaID;
    int result = 0;
    int connectIndex = 0;
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    float minSquareLength = 1.0e16f;
    float minDot = cosf(atn::math::DegreeToRadian(angle));

    atn::Vector3 targetDirection = target - start;
    float targetSquareLength = targetDirection.GetSquareLength();
    if (!(fabsf(targetSquareLength) < 1.1920929e-07f)) {
        targetDirection.Normalize();
    }

    memset(sTestedPoints, 0, sizeof(sTestedPoints));
    for (unsigned int i = 0; i < scene->mHideWallList.size(); i++) {
        const gs::HidePointConnectCenter& connect = scene->mHideWallList[i];
        if (connect.mEnable == 0) {
            continue;
        }
        if (chara->GetHide() && connect.mFrom + 1 == chara->mHideStartNo && connect.mTo + 1 == chara->mHideEndNo) {
            continue;
        }
        if (fabsf(connect.mCenter.y - start.y) > 15.0f) {
            continue;
        }
        const gs::HidePoint* points[2];
        points[0] = &scene->mHidePointList[connect.mFrom];
        points[1] = &scene->mHidePointList[connect.mTo];
        atn::Vector3 wall = points[1]->mPosition - points[0]->mPosition;
        float wallSquareLength = wall.GetSquareLength();
        if (!(fabsf(wall.GetSquareLength()) < 1.1920929e-07f)) {
            wall.Normalize();
        }
        if (ignoreTarget == 0) {
            // The wall must stand between the point and the target.
            atn::Vector3 view = target - connect.mCenter;
            if (!(fabsf(view.GetSquareLength()) < 1.1920929e-07f)) {
                view.Normalize();
            }
            atn::Vector3 side = atn::Vector3(0.0f, 1.0f, 0.0f).Cross(view);
            if (!(fabsf(side.GetSquareLength()) < 1.1920929e-07f)) {
                side.Normalize();
            }
            if (side.Dot(wall) < 0.707106769f) {
                continue;
            }
        }
        if (wallSquareLength < chara->GetCollisionRadius() * chara->GetCollisionRadius()) {
            continue;
        }
        if (points[0]->mIsUsed != 0 && points[1]->mIsUsed != 0) {
            continue;
        }

        for (unsigned int j = 0; j < 2; j++) {
            int no = points[j]->mNumber;
            if ((sTestedPoints[no / 32] & (1 << no % 32)) == (1 << no % 32)) {
                continue;
            }
            sTestedPoints[no / 32] |= 1 << no % 32;
            if (points[j]->mEnable == 0) {
                continue;
            }
            if (GetHidePosition(0, 0, points[j]->mNumber, &connect) == 0) {
                continue;
            }
            if (area > 0 && area != points[j]->mAreaID) {
                continue;
            }
            if (baseArea > 0 && baseArea != points[j]->mBaseAreaID) {
                continue;
            }
            if (points[j]->mIsPlayerOnly != 0 && !chara->IsPlayer()) {
                continue;
            }
            atn::Vector3 pointDirection = points[j]->mPosition - start;
            float squareLength = pointDirection.GetSquareLength();
            if (squareLength > 0.0f) {
                pointDirection.Normalize();
            }
            if ((chara->mAIData.mActionFlag & CharaAIData::ACTION_FLAG_NEAR_HIDE) !=
                    CharaAIData::ACTION_FLAG_NEAR_HIDE &&
                squareLength < 100.0f) {
                continue;
            }
            if (squareLength > 400.0f && pointDirection.Dot(direction) < minDot) {
                continue;
            }
            if (ignoreTarget == 0) {
                atn::Vector3 startDirection = target - start;
                if (startDirection.GetSquareLength() > 0.0f) {
                    startDirection.Normalize();
                }
                atn::Vector3 view = target - points[j]->mPosition;
                float viewSquareLength = view.GetSquareLength();
                if (viewSquareLength > 0.0f) {
                    view.Normalize();
                }
                if (viewSquareLength < 900.0f && targetSquareLength > viewSquareLength) {
                    continue;
                }
                if (targetSquareLength > 6400.0f && 2.0f * (2.0f * targetSquareLength) < viewSquareLength) {
                    continue;
                }
                if (targetDirection.Dot(view) < 0.0f) {
                    continue;
                }
            }
            if (minSquareLength > squareLength) {
                minSquareLength = squareLength;
                connectIndex = i;
                result = points[j]->mNumber;
            }
        }
    }
    if (result > 0) {
        GetHidePosition(position, edgeSide, result, &scene->mHideWallList[connectIndex]);
    }
    return result;
}

int AIManager::GetHidePosition(atn::Vector3* position, int* edgeSide, int no,
                               const gs::HidePointConnectCenter* connect) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return 0;
    }
    if (connect == 0) {
        for (unsigned int i = 0; i < scene->mHideWallList.size(); i++) {
            const gs::HidePointConnectCenter& center = scene->mHideWallList[i];
            if (center.mFrom + 1 == no || center.mTo + 1 == no) {
                connect = &center;
                break;
            }
        }
    }
    if (connect == 0) {
        return 0;
    }
    const gs::HidePoint& from = scene->mHidePointList[connect->mFrom];
    const gs::HidePoint& to = scene->mHidePointList[connect->mTo];
    if (from.mIsUsed != 0 || to.mIsUsed != 0) {
        return 0;
    }
    atn::Vector3 direction = to.mPosition - from.mPosition;
    float length = direction.GetLength();
    if (length > 0.0f) {
        direction.Normalize();
    }
    const gs::HidePoint& point = scene->mHidePointList[no - 1];
    if (point.mCrouch == 1 || point.mCrouch == 2) {
        if (position != 0) {
            float distance = 0.2f * length;
            if (connect->mFrom + 1 == no) {
                *position = point.mPosition + direction * distance;
            } else {
                *position = point.mPosition - direction * distance;
            }
        }
        if (edgeSide != 0) {
            *edgeSide = 3;
        }
        return 1;
    }
    if (point.mPeekAt != 0) {
        if (position != 0) {
            float distance = length / 2.0f < 4.0f ? length / 2.0f : 4.0f;
            if (connect->mFrom + 1 == no) {
                *position = point.mPosition + direction * distance;
            } else {
                *position = point.mPosition - direction * distance;
            }
        }
        if (edgeSide != 0) {
            if (connect->mFrom + 1 == no) {
                *edgeSide = 1;
            } else {
                *edgeSide = 2;
            }
        }
        return 1;
    }
    return 0;
}
