#include "ArenaTask.h"

#include <stdlib.h>
#include <wchar.h>

#include <macros.h>

#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "GameScene.h"
#include "GameTextMessageWindow.h"
#include "GameUI.h"
#include "MapTask.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/SE.h"
#include "db/MapTable.h"

static const char* const sLayoutNames[4] = {
    "/data/d2anime/arena_ready_go_xx.d2a",
    "/data/d2anime/arena_draw_xx.d2a",
    "/data/d2anime/arena_win_xx.d2a",
    "/data/d2anime/arena_lose_xx.d2a",
};

// 0x80730DF0, name descriptive: sounds by mKillSe
static const char* const sKillSe[4] = {
    0,
    "SE_DG009_007",
    "SE_DG009_007",
    0,
};

ArenaTask* ArenaTask::instance_;

ArenaTask* ArenaTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) ArenaTask(parent);
    }
    return instance_;
}

int ArenaTask::IsArenaMap(int mapType, int mapId, int mapSubId) {
    if (mapType == MapTask::MAP_TYPE_DUNGEON && mapId == db::DUNGEON_ARENA) {
        return 1;
    }
    return 0;
}

ArenaTask::ArenaTask(atn::Task* parent)
    : atn::Task(parent), mState(STATE_WAIT), mScene(0), mUnk50(0), mUnk54(0), mRule(RULE_POINTS), mUnk5C(0),
      mEnemyDeathNum(0),
      mAllyDeathNum(0), mFlashTimer(0), mResult(0), mStartLayout(1), mKillSe(1), mEnableMessage(1) {
    for (int i = 0; i < 4; i++) {
        if (sLayoutNames[i] != 0) {
            mLayouts[i] = atn::D2A_Task::SetTask(this, sLayoutNames[i], 0);
            mLayouts[i]->SetLoop(0);
        } else {
            mLayouts[i] = 0;
        }
    }
}

ArenaTask::~ArenaTask() {
    instance_ = 0;
}

bool ArenaTask::Query() {
    return IsChildTaskAllQueried();
}

void ArenaTask::Execute() {
    if (mState == STATE_MATCH) {
        mEnemyDeathNum = 0;
        mAllyDeathNum = 0;
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            Member& member = mMembers[i];
            if (member.mTask->GetType() == CharaTask::TYPE_ENEMY) {
                mEnemyDeathNum += member.mDeathNum;
            } else {
                mAllyDeathNum += member.mDeathNum;
            }
        }
    }

    if (mFlashTimer > 0) {
        mFlashTimer--;
    }

    if (mRule == RULE_POINTS) {
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            Member& member = mMembers[i];
            if ((member.mFlag & Member::FLAG_NEEDS_START_POINT) == Member::FLAG_NEEDS_START_POINT) {
                if (member.mTask->IsReviving()) {
                    if (mStartPoints.size() != 0) {
                        const gs::WarpPoint** pointIt = &mStartPoints[rand() % mStartPoints.size()];
                        const gs::WarpPoint* point = *pointIt;
                        atn::Vector3 rot = member.mTask->GetRotation();
                        rot.y = point->mRotationY;
                        member.mTask->SetPosition(point->mPosition);
                        member.mTask->SetRotation(rot);
                        member.mStartPoint = point;
                        mStartPoints.erase(pointIt);
                    }
                    member.mFlag &= ~Member::FLAG_NEEDS_START_POINT;
                }
            }

            if (member.mTask->IsLiving() && member.mStartPoint != 0) {
                mStartPoints.push_back(member.mStartPoint);
                member.mStartPoint = 0;
            }
        }
    }
}

void ArenaTask::Draw() {
    if (mState == STATE_MATCH && mRule == RULE_POINTS) {
        float rate = MIN((float)mFlashTimer / 5.0f, 1.0f);
        float fontSize = 36.0f * (1.0f + rate);
        wchar_t text[256];
        swprintf(text, 256, L"%d - %d\0", mEnemyDeathNum, mAllyDeathNum);
        float width = atn::Font::instance_->GetFontSizeUnicode(fontSize, text, true, 1, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(320.0f - width / 2.0f, 50.0f, 0.0f, fontSize, fontSize, text,
                                              0xFFFFFFAA, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
    }

    for (int i = 0; i < 4; i++) {
        if (mLayouts[i] != 0) {
            mLayouts[i]->FreezeTask();
        }
    }

    if (0 <= mResult && mResult < 5) {
        atn::D2A_Task* layout = 0;
        int resultIndex = 0;
        switch (mResult) {
        case RESULT_START:
            layout = mLayouts[0];
            resultIndex = -1;
            break;
        case RESULT_WIN:
            layout = mLayouts[2];
            resultIndex = 0;
            break;
        case RESULT_LOSE:
            layout = mLayouts[3];
            resultIndex = 2;
            break;
        case RESULT_DRAW:
            layout = mLayouts[1];
            resultIndex = 1;
            break;
        }
        if (layout != 0) {
            layout->MeltTask();
            layout->SetVariableFloat("resultIndex", (float)resultIndex);
            if (mStartLayout != 0) {
                layout->SetTimer(0.0f);
                mStartLayout = 0;
            }
        }
    }
}

void ArenaTask::InitMembers() {
    mScene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (mScene == 0) {
        return;
    }
    BattleTask* battle = BattleTask::instance_;
    if (battle == 0) {
        return;
    }
    int charaNum = battle->mCharaNum;
    BattleTask::HateStruct* hate = battle->GetHate();
    for (int i = 0; i < charaNum && !mMembers.full(); i++) {
        Member member;
        member.mTask = hate[i].mChara;
        mMembers.push_back(member);
    }
    mStartPoints.clear();
    const atn::SimpleArray<gs::WarpPoint>& points = mScene->mWarpPointList;
    for (unsigned int i = 0; i < points.size(); i++) {
        const gs::WarpPoint* point = &points[i];
        if (point->mId >= 50000) {
            mStartPoints.push_back(point);
        }
    }
}

void ArenaTask::Start() {
    if (mState == STATE_MATCH) {
        return;
    }
    mState = STATE_MATCH;
    if (mRule == RULE_POINTS) {
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            Member& member = mMembers[i];
            if (member.mTask->GetType() == CharaTask::TYPE_ENEMY) {
                member.mTask->mIsRevivable = 1;
            }
        }
    } else if (mRule == RULE_NO_REVIVAL) {
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            Member& member = mMembers[i];
            if (member.mTask->GetType() == CharaTask::TYPE_ENEMY) {
                member.mTask->mIsRevivable = 0;
            }
        }
    }
}

void ArenaTask::Finish() {
    if (mState == STATE_MATCH) {
        mState = STATE_END;
    }
}

void ArenaTask::NotifyDefeat(int type, CharaTask* attacker, CharaTask* target) {
    Member* attackerMember = FindMember(attacker);
    Member* targetMember = FindMember(target);

    if (type == 1) {
        if (mKillSe != 0) {
            atn::SE::Play(sKillSe[mKillSe], 1.0f, 0, -1);
        }
        if (attackerMember != 0) {
            attackerMember->mKillNum++;
        }
        if (targetMember != 0) {
            targetMember->mDeathNum++;
            if (mRule == RULE_POINTS) {
                targetMember->mFlag |= Member::FLAG_NEEDS_START_POINT;
            }
        }
        mFlashTimer = 15;
    }

    if (target->GetType() == CharaTask::TYPE_PLAYER || target->GetType() == CharaTask::TYPE_FRIEND) {
        OpenMessage(0);
    } else if (target->GetType() == CharaTask::TYPE_ENEMY) {
        OpenMessage(1);
    }
}

void ArenaTask::OpenMessage(int index) {
    if (mEnableMessage == 0) {
        return;
    }
    GameTextMessageWindow* window = GameUI::instance_->GetTextMessageWindow();
    if (window == 0 || !window->IsReady(6.0f)) {
        return;
    }
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return;
    }
    atn::static_vector<MessageRange, 8>& list = mMessages[index];
    if (list.size() == 0) {
        return;
    }
    const MessageRange* range = &list[rand() % list.size()];
    const GameMessage* message = scene->GetMessage(range->mFirst);
    if (message != 0) {
        window->Open(*message, 0, 6.0f);
    }
    window->mNextMessages.clear();
    if (range->mLast > 0) {
        for (int id = range->mFirst + 1; id <= range->mLast; id++) {
            const GameMessage* next = scene->GetMessage(id);
            if (next != 0) {
                window->PushNext(*next);
            }
        }
    }
}
