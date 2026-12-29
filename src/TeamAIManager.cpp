#include "TeamAIManager.h"

#include <stdio.h>

#include "CharaTask.h"
#include "EnemyManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/DrawHelper.h"
#include "atn/Pad.h"
#include "gs/EventScript.h"

namespace {

// Arguments of the commands of the event scripts. The names of the members are descriptive.
struct Com028 : gs::Command {
    int mSide;            // +0x08
    int mTeamId;          // +0x0C
    int mPointType;       // +0x10
    int mGroupId;         // +0x14
    int mWait;            // +0x18
    int mSelect;          // +0x1C
    unsigned int mFlags;  // +0x20
};

struct Com030 : gs::Command {
    int mSide;        // +0x08
    int mTeamId;      // +0x0C
    int mTargetSide;  // +0x10
    int mTargetId;    // +0x14
};

struct Com031 : gs::Command {
    int mSide;    // +0x08
    int mTeamId;  // +0x0C
};

struct Com032 : gs::Command {
    int mSide;       // +0x08
    int mTeamId;     // +0x0C
    int mFlagType;   // +0x10
    int mIndex;      // +0x14
    int mValueType;  // +0x18
    int mValue;      // +0x1C
    int mOperator;   // +0x20
};

struct Com033 : gs::Command {
    int mSide;       // +0x08
    int mTeamId;     // +0x0C
    int mGimmickId;  // +0x10
    int mNo;         // +0x14
    int mType;       // +0x18
};

struct Com034 : gs::Command {
    int mSide;        // +0x08
    int mTeamId;      // +0x0C
    int mTargetType;  // +0x10
    int mTargetId;    // +0x14
    int mType;        // +0x18
};

struct Com036 : gs::Command {
    int mSide;       // +0x08
    int mTeamId;     // +0x0C
    int mInfo;       // +0x10
    int mValueType;  // +0x14
    int mValue;      // +0x18
};

// Unused table, the compiler dropped it. Known only from the text at 0x80763C98 in front of all others: it is the one
// that a later table uses again. Entries with other texts would leave no trace, so the list may be incomplete.
static const char* const sUnusedNames[] = {"待機"};

// 0x80763CD8, name descriptive: names of mState for the debug text
static const char* const sStateNames[] = {
    "初期",
    "待機",
    "バトル：通常",
    "バトル：攻撃",
    "バトル：守備",
    0,
};

// Inlined in TeamAIManager::AddMoveCommand and AddHideCommand, the name is descriptive.
// Like FindPointById of GameScene.h, but with a signed index:
// the code of the loop differs.
template <typename T>
inline const T* FindGroupById(const atn::SimpleArray<T>& list, int id) {
    for (int i = 0; i < (int)list.size(); i++) {
        if (id == list[i].mId) {
            return &list[i];
        }
    }
    return 0;
}

}  // namespace

TeamAIManager* TeamAIManager::instance_;
int TeamAIManager::mUnk8087FA04;

bool TeamAIManager::Query() {
    return true;
}

TeamAIManager::~TeamAIManager() {
    instance_ = 0;
}

TeamAIManager::TeamAIManager(atn::Task* parent)
    : atn::Task(parent), mUnk60(0), mDebugMode(0), mIndex(0) {
    mUnk8087FA04 = 0;
    mMindows.CreateFolder("TeamAI")->AddBool("DebugMode", &mDebugMode, 0, 0);
}

TeamAIManager* TeamAIManager::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) TeamAIManager(parent);
    }
    return instance_;
}

// Removed by the linker. Reconstructed from the strings "team_default" and "ai_team%03d" at 0x80763D12; the name and
// body are not proven. Both end with a second 0.
void TeamAIManager::GetScriptName(char* name, int id) {
    if (id == 0) {
        sprintf(name, "team_default\0");
    } else {
        sprintf(name, "ai_team%03d\0", id);
    }
}

void TeamAIManager::CreateTeams() {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    mTeams.Destroy();
    mRoot.Clear();
    int total = scene->mFriendTeamList.size() + scene->mEnemyTeamList.size();
    if (total == 0) {
        return;
    }
    mTeams.Create(total, MEMORY_TAG_3);
    for (int i = 0; i < total; i++) {
        AddChild(&mTeams[i], 0);
    }
    for (int i = 0; i < (int)scene->mFriendTeamList.size(); i++) {
        mTeams[i].SetTeam(CharaTask::TYPE_FRIEND, &scene->mFriendTeamList[i]);
    }
    int offset = scene->mFriendTeamList.size();
    for (int i = 0; i < (int)scene->mEnemyTeamList.size(); i++) {
        mTeams[offset + i].SetTeam(CharaTask::TYPE_ENEMY, &scene->mEnemyTeamList[i]);
    }
}

void TeamAIManager::Execute() {
    for (TeamNode* team = mRoot.mFirstChild; team != 0; team = team->mNext) {
        static_cast<TeamAI*>(team)->ExecCommands();
    }
}

bool TeamAIManager::IsRootTeam(const TeamAI* team) const {
    return team->mParent == &mRoot;
}

void TeamAIManager::AddMoveCommand(const gs::Command* command) {
    const Com028* com = static_cast<const Com028*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_MOVE;
    cmd.mData.mMove.mPointType = com->mPointType;
    cmd.mData.mMove.mWait = com->mWait;
    cmd.mData.mMove.mFlags = com->mFlags;
    cmd.mData.mMove.mSelect = com->mSelect;
    switch (com->mPointType) {
    case TeamAI::MoveCommand::POINT_MOVE:
        cmd.mData.mMove.mMovePoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mMovePointGroupList, com->mGroupId);
        break;
    case TeamAI::MoveCommand::POINT_HIDE:
        cmd.mData.mMove.mHidePoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mHidePointGroupList, com->mGroupId);
        break;
    case TeamAI::MoveCommand::POINT_WARP:
        cmd.mData.mMove.mWarpPoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mWarpPointGroupList, com->mGroupId);
        break;
    }
    team->AddCommand(cmd);
}

void TeamAIManager::AddHideCommand(const gs::Command* command) {
    const Com028* com = static_cast<const Com028*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_HIDE;
    cmd.mData.mMove.mPointType = com->mPointType;
    cmd.mData.mMove.mWait = com->mWait;
    cmd.mData.mMove.mFlags = com->mFlags;
    cmd.mData.mMove.mSelect = com->mSelect;
    switch (com->mPointType) {
    case TeamAI::MoveCommand::POINT_MOVE:
        cmd.mData.mMove.mMovePoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mMovePointGroupList, com->mGroupId);
        break;
    case TeamAI::MoveCommand::POINT_HIDE:
        cmd.mData.mMove.mHidePoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mHidePointGroupList, com->mGroupId);
        break;
    case TeamAI::MoveCommand::POINT_WARP:
        cmd.mData.mMove.mWarpPoints =
            FindGroupById(GameTask::instance_->GetCurrentScene()->mWarpPointGroupList, com->mGroupId);
        break;
    }
    team->AddCommand(cmd);
}

void TeamAIManager::AddFlagCommand(const gs::Command* command) {
    const Com032* com = static_cast<const Com032*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_FLAG;
    cmd.mData.mFlag.mFlagType = com->mFlagType;
    cmd.mData.mFlag.mIndex = com->mIndex;
    cmd.mData.mFlag.mValueType = com->mValueType;
    cmd.mData.mFlag.mValue = com->mValue;
    cmd.mData.mFlag.mOperator = com->mOperator;
    team->AddCommand(cmd);
}

void TeamAIManager::JoinTeam(const gs::Command* command) {
    const Com030* com = static_cast<const Com030*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI* target = FindTeam(com->mTargetSide, com->mTargetId);
    if (target == 0) {
        return;
    }
    if (team->mParent != 0 && team->mParent->mFirstChild == team) {
        team->mParent->mFirstChild = team->mNext;
        team->mParent = 0;
    }
    if (team->mPrev != 0) {
        team->mPrev->mNext = team->mNext;
    }
    if (team->mNext != 0) {
        team->mNext->mPrev = team->mPrev;
    }
    AddChild(team, target);
    team->FindMembers();
    target->FindMembers();
}

void TeamAIManager::ResetTeam(const gs::Command* command) {
    const Com031* com = static_cast<const Com031*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    team->ClearCommands();
    for (int i = 0; i < team->mMemberNum; i++) {
        team->mMembers[i]->GetAIData()->mTeamAI = team;
    }
}

void TeamAIManager::AddAimGimmickCommand(const gs::Command* command) {
    const Com033* com = static_cast<const Com033*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_AIM_GIMMICK;
    cmd.mData.mAimGimmick.mGimmickId = com->mGimmickId;
    cmd.mData.mAimGimmick.mNo = com->mNo;
    cmd.mData.mAimGimmick.mType = com->mType;
    team->AddCommand(cmd);
}

void TeamAIManager::AddAimCharaCommand(const gs::Command* command) {
    const Com034* com = static_cast<const Com034*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_AIM_CHARA;
    switch (com->mTargetType) {
    case CharaTask::TYPE_PLAYER:
        cmd.mData.mAimChara.mTarget = PlayerManager::instance_->GetCharaTop();
        break;
    case CharaTask::TYPE_NPC:
        cmd.mData.mAimChara.mTarget = NpcManager::instance_->FindByScriptId(com->mTargetId);
        break;
    case CharaTask::TYPE_ENEMY:
        cmd.mData.mAimChara.mTarget = EnemyManager::instance_->FindByScriptId(com->mTargetId);
        break;
    case CharaTask::TYPE_FRIEND:
        cmd.mData.mAimChara.mTarget = PlayerManager::instance_->FindByScriptId(com->mTargetId);
        break;
    }
    cmd.mData.mAimChara.mType = com->mType;
    team->AddCommand(cmd);
}

void TeamAIManager::ExecSetInfoCommand(const gs::Command* command) {
    const Com036* com = static_cast<const Com036*>(command);
    TeamAI* team = FindTeam(com->mSide, com->mTeamId);
    if (team == 0) {
        return;
    }
    TeamAI::Command cmd;
    cmd.mType = TeamAI::COMMAND_SET_INFO;
    cmd.mData.mInfo.mInfo = com->mInfo;
    cmd.mData.mInfo.mValue = com->mValue;
    cmd.mData.mInfo.mType = com->mValueType;
    team->ExecSetInfoCommand(cmd.mData.mInfo);
}

void TeamAIManager::Draw() {
    if (mDebugMode != 0) {
        if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
            mIndex--;
            if (mIndex < 0) {
                mIndex = mTeams.size() - 1;
            }
        } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
            mIndex++;
            if (mIndex >= (int)mTeams.size()) {
                mIndex = 0;
            }
        }
    }
    if (mDebugMode == 0) {
        return;
    }
    atn::DrawHelper* draw = atn::DrawHelper::instance_;
    if (draw == 0) {
        return;
    }

    float z = -100.0f;
    float x = 10.0f;
    float y = 10.0f;
    float w = 250.0f;
    float h = 200.0f;
    float lineH = 15.0f;
    float fontSize = 12.0f;
    draw->DrawD2Rect(x, y, z, w, h, 0x30000000);

    float curY = lineH;
    float col1 = x + 5.0f;
    float col2 = x + w * 0.5f + 5.0f;
    float val1 = x + 82.0f;
    float val2 = x + w * 0.5f + 82.0f;
    TeamAI* team = &mTeams[mIndex];
    char buf[256];

    draw->DrawFont(col1, curY, z, fontSize, fontSize, "[Team]", 0xFFFFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "Index", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", mIndex);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "Type", 0xD0FFFFAA, true, 1, 0.0f, false);
    if (team->GetSide() == CharaTask::TYPE_NPC) {
        draw->DrawFont(val1, curY, z, fontSize, fontSize, "NPC", 0xD0FFFFFF, true, 1, 0.0f, false);
    } else if (team->GetSide() == CharaTask::TYPE_ENEMY) {
        draw->DrawFont(val1, curY, z, fontSize, fontSize, "Enemy", 0xD0FFFFFF, true, 1, 0.0f, false);
    } else if (team->GetSide() == CharaTask::TYPE_FRIEND) {
        draw->DrawFont(val1, curY, z, fontSize, fontSize, "Friend", 0xD0FFFFFF, true, 1, 0.0f, false);
    }
    draw->DrawFont(col2, curY, z, fontSize, fontSize, "ID", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->GetTeamId());
    draw->DrawFont(val2, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "State", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%s", sStateNames[team->mState]);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "AIType", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mAIType);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "MemberNum", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mMemberNum);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "BattleMode", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mBattleMode);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);
    draw->DrawFont(col2, curY, z, fontSize, fontSize, "AreaID", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mAreaID);
    draw->DrawFont(val2, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "TgtCtrlMode", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", *team->mTgtCtrlMode.GetLast());
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "TargetMode", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mTargetMode);
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);
    draw->DrawFont(col2, curY, z, fontSize, fontSize, "TargetType", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%d", team->mTargetType);
    draw->DrawFont(val2, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    curY += 5.0f;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "HPRatio", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%.2f", team->GetHpRate());
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "LdrHPRatio", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%.2f", team->GetLeaderHpRate());
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    curY += lineH;
    draw->DrawFont(col1, curY, z, fontSize, fontSize, "MbrRatio", 0xD0FFFFAA, true, 1, 0.0f, false);
    sprintf(buf, "%.2f", team->GetMemberRate());
    draw->DrawFont(val1, curY, z, fontSize, fontSize, buf, 0xD0FFFFFF, true, 1, 0.0f, false);

    float offsetY = 17.0f;
    CharaTask* const* members = team->mMembers;
    for (int i = 0; i < team->mMemberNum; i++) {
        CharaTask* chara = members[i];
        atn::Vector3 pos = chara->GetPosition();
        pos.y += offsetY;
        if (chara == team->GetLeader()) {
            draw->DrawArrow(pos + atn::Vector3(0.0f, 15.0f, 0.0f), pos, 0.0f, 7.0f, 0xFFFFFF00);
        } else {
            draw->DrawArrow(pos + atn::Vector3(0.0f, 15.0f, 0.0f), pos, 0.0f, 7.0f, 0xFF00FFFF);
        }
    }

    if (team->GetActiveMemberNum() > 0) {
        for (int i = 0; i < (int)mTeams.size(); i++) {
            TeamAI* other = &mTeams[i];
            if (team->GetSide() != other->GetSide() && other->GetActiveMemberNum() > 0) {
                CharaTask* const* otherMembers = other->mMembers;
                for (int j = 0; j < other->mMemberNum; j++) {
                    atn::Vector3 pos = otherMembers[j]->GetPosition();
                    pos.y += offsetY;
                    draw->DrawArrow(pos + atn::Vector3(0.0f, 15.0f, 0.0f), pos, 0.0f, 7.0f, 0xFFFF00FF);
                }
            }
        }
    }
}

TeamAI* TeamAIManager::FindTeam(int side, int id) {
    for (int i = 0; i < (int)mTeams.size(); i++) {
        TeamAI* team = &mTeams[i];
        if (side == team->mSide && (team->mCharaTeam != 0 ? team->mCharaTeam->mId : 0) == id) {
            return team;
        }
    }
    return 0;
}
