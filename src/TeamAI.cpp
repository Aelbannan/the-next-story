#include "TeamAI.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AIManager.h"
#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "Random.h"
#include "TeamAIManager.h"
#include "atn/ErrorMessage.h"
#include "db/CharaParam.h"
#include "std/map.h"

namespace {

// Operators of a FlagCommand, the same numbers as in GameEventScript. The names are descriptive.
enum {
    OPERATOR_SET = 0,
    OPERATOR_ADD = 1,
    OPERATOR_SUBTRACT = 2,
    OPERATOR_MULTIPLY = 3,
    OPERATOR_DIVIDE = 4,
    OPERATOR_EQUAL = 5,
    OPERATOR_NOT_EQUAL = 6,
    OPERATOR_LESS = 7,
    OPERATOR_LESS_EQUAL = 8,
    OPERATOR_GREATER = 9,
    OPERATOR_GREATER_EQUAL = 10,
    OPERATOR_AND = 11,
    OPERATOR_OR = 12
};

// How the points of a group are given to the members.
enum {
    SELECT_ORDER = 0,    // in the order of the lists
    SELECT_RANDOM = 1,
    SELECT_NEAREST = 2,
    SELECT_SIDE = 3,     // sorted on a line across the way
    SELECT_FORWARD = 4   // sorted on a line along the way
};

}  // namespace

// Is the character there, and is it no dead enemy. Always inlined, the names are descriptive.
static inline bool IsPresent(const CharaTask* chara) {
    bool isAlive;
    bool present = false;
    if (!chara->IsFreezeTask()) {
        isAlive = true;
        if (chara->IsEnemy() && chara->IsDead()) {
            isAlive = false;
        }
        if (isAlive) {
            present = true;
        }
    }
    return present;
}
static inline bool IsAbsent(const CharaTask* chara) {
    return chara->IsFreezeTask() || (chara->IsEnemy() && chara->IsDead());
}

inline CharaTask* TeamAI::GetMagician() const {
    for (int i = 0; i < mMemberNum; i++) {
        CharaTask* chara = mMembers[i];
        if (chara->GetParam()->mJob == CharaParam::JOB_MAGIC) {
            return chara;
        }
    }
    return mMembers[0];
}

// 0x805AE270
void TeamAI::SetTeam(int side, const gs::CharaTeam* team) {
    mSide = side;
    mCharaTeam = team;
    if (team->mAIType == 0) {
        SetAIType(GetCharaTeamAIType());
        SetAIType(0);
    } else {
        SetAIType(team->mAIType);
    }
    mTargetMode = 0;
    mTargetType = TARGET_TYPE_ANY;
    mIsChanged = 1;
    mTgtCtrlMode.push_back(0);
    mIsChanged = 1;
    memset(mUnk2D0, 0, sizeof(mUnk2D0));
    FindMembers();
}

// 0x805AE3C8
void TeamAI::FindMembers() {
    memset(mMembers, 0, sizeof(mMembers));
    mMemberNum = 0;
    if (TeamAIManager::instance_->IsRootTeam(this)) {
        // BUG: ListMembers returns -1 if there are more than 32; mMemberNum is then 255.
        mMemberNum = ListMembers(mMembers, 0);
    }
    for (int i = 0; i < mMemberNum; i++) {
        mMembers[i]->GetAIData()->mTeamAI = this;
    }
}

// 0x805AE458
float TeamAI::GetHpRate() {
    int maximum = 0;
    float hp = 0.0f;
    for (int i = 0; i < mMemberNum; i++) {
        const CharaStatus* status = mMembers[i]->GetStatus();
        hp += status->mHP;
        maximum += status->GetMaxHP();
    }
    if (maximum == 0) {
        return 0.0f;
    }
    return 100.0f * hp / maximum;
}

// 0x805AE5EC
float TeamAI::GetMemberRate() {
    int count = 0;
    if (mSide == CharaTask::TYPE_ENEMY) {
        for (int i = 0; i < mMemberNum; i++) {
            if (mMembers[i]->IsRunning()) {
                count++;
            }
        }
    } else {
        for (int i = 0; i < mMemberNum; i++) {
            const CharaTask* chara = mMembers[i];
            if (chara->IsFreezeTask()) {
                continue;
            }
            if (chara->IsAlive() || chara->mStatus.mLife > 0) {
                count++;
            }
        }
    }
    if (mMemberNum == 0) {
        return 0.0f;
    }
    return 100.0f * count / mMemberNum;
}

// 0x805AE750
float TeamAI::GetLeaderHpRate() {
    const CharaTask* leader = GetLeader();
    if (leader == 0) {
        return 0.0f;
    }
    const CharaStatus& status = leader->mStatus;
    return 100.0f * status.mHP / status.GetMaxHP();
}

// 0x805AE7B8
int TeamAI::GetActiveMemberNum() const {
    int count = 0;
    for (int i = 0; i < mMemberNum; i++) {
        const CharaTask* chara = mMembers[i];
        if (chara->IsLiving()) {
            count++;
        }
    }
    return count;
}

// 0x805AE868
void TeamAI::SetHpRate(int value) {
    for (int i = 0; i < mMemberNum; i++) {
        CharaTask* chara = mMembers[i];
        chara->GetStatus()->mHP = value * chara->GetStatus()->GetMaxHP() / 100.0f;
        chara->GetStatus()->ClampHpMp();
        if (value <= 0 && BattleTask::instance_ != 0) {
            BattleTask::instance_->ExecDeadDamage(0, chara, -chara->GetDirection());
        }
    }
}

// 0x805AE9BC
void TeamAI::SetAIType(unsigned int value) {
    if (value <= 2) {
        mAIType = value;
        mIsChanged = 1;
    }
}

// 0x805AE9D4
void TeamAI::SetBattleMode(int value) {
    mBattleMode = value;
    mIsChanged = 1;
    for (int i = 0; i < mMemberNum; i++) {
        mMembers[i]->GetAIData()->mBattleMode = value;
    }
}

// 0x805AEA0C
void TeamAI::SetAreaID(int value) {
    mAreaID = value;
    mIsChanged = 1;
    for (int i = 0; i < mMemberNum; i++) {
        mMembers[i]->GetAIData()->mAreaID = value;
    }
}

// 0x805AEA44
void TeamAI::SetBaseAreaID(int value) {
    mBaseAreaID = value;
    for (int i = 0; i < mMemberNum; i++) {
        mMembers[i]->GetAIData()->mBaseAreaID = value;
    }
}

// 0x805AEA74
void TeamAI::AddCommand(Command& command) {
    mCommands.push_front(command);
}

// 0x805AEAC4
void TeamAI::ClearCommands() {
    mCommands.clear();
    mWaitFlags = 0;
    for (int i = 0; i < mMemberNum; i++) {
        mMembers[i]->StopPointMove();
    }
}

// 0x805AEB38
int TeamAI::IsMoveFinished(int wait) const {
    switch (wait) {
        case 0:
        case 1:
            for (int i = 0; i < mMemberNum; i++) {
                const CharaTask* chara = mMembers[i];
                if ((chara->IsLiving() || wait == 0) && chara->mPointMove.IsStopped() == 0) {
                    return 0;
                }
            }
            return 1;
        case 2:
            for (int i = 0; i < mMemberNum; i++) {
                if (mMembers[i]->mPointMove.IsStopped() != 0) {
                    return 1;
                }
            }
            return 0;
    }
    return 1;
}

// 0x805AEC50
int TeamAI::ListMembers(CharaTask** list, int count) const {
    if (count == -1) {
        return -1;
    }
    CharaTask** end = &list[count];
    for (int i = 0; i < 32; i++) {
        CharaTask* chara = mCharaTeam->mMembers[i];
        if (chara == 0) {
            continue;
        }
        if (count >= 32) {
            return -1;
        }
        bool found = false;
        for (int j = 0; j < count; j++) {
            if (list[j] == chara) {
                found = true;
                break;
            }
        }
        if (!found) {
            *end++ = chara;
            count++;
        }
    }
    if (mFirstChild != 0) {
        count = static_cast<TeamAI*>(mFirstChild)->ListMembers(list, count);
    }
    if (!TeamAIManager::instance_->IsRootTeam(this) && mNext != 0) {
        count = static_cast<TeamAI*>(mNext)->ListMembers(list, count);
    }
    return count;
}

// The member that is nearest to a character.
// Removed by the linker. Reconstructed from the place of FLT_MAX before the 32767.0f of SelectPoint in the constants of
// the game (0x80888374) and from the code inlined in 0x805B1E60; the name and body are not proven.
CharaTask* TeamAI::GetNearestChara(const CharaTask* target) const {
    CharaTask* nearestChara = mMembers[0];
    float nearest = FLT_MAX;
    for (int i = 0; i < mMemberNum; i++) {
        CharaTask* chara = mMembers[i];
        float squareLength = (target->GetPosition() - chara->GetPosition()).GetSquareLength();
        if (squareLength < nearest) {
            nearestChara = chara;
            nearest = squareLength;
        }
    }
    return nearestChara;
}

// 0x805AEFA0, 0x805AF1C8, 0x805AF3F0: the id of a point for the member with this index, -1 if there is none
template <typename T>
int TeamAI::SelectPoint(int index, T* const* points, int select) {
    int count = 0;
    while (count < 32 && points[count] != 0) {
        count++;
    }
    switch (select) {
        case SELECT_ORDER:
            return points[index % count]->mId;
        case SELECT_RANDOM: {
            int start = count * (rand() / 32767.0f);
            for (int i = 0; i < count; i++) {
                int no = (start + i) % count;
                if (mPointMemberNums[no] <= mPointMemberSum / count) {
                    mPointMemberNums[no]++;
                    mPointMemberSum++;
                    return points[no]->mId;
                }
            }
            break;
        }
        case SELECT_NEAREST: {
            float nearest = FLT_MAX;
            int no = -1;
            for (int i = 0; i < count; i++) {
                if (mPointMemberNums[i] <= mPointMemberSum / count) {
                    const T* point = points[i];
                    float squareLength = (point->mPosition - mMembers[index]->GetPosition()).GetSquareLength();
                    if (squareLength < nearest) {
                        no = i;
                        nearest = squareLength;
                    }
                }
            }
            mPointMemberNums[no]++;
            mPointMemberSum++;
            return points[no]->mId;
        }
        default:
            return -1;
    }
    return -1;
}

// 0x805AF618, 0x805B01C4, 0x805B0D70: the members and the points are sorted on the same line
template <typename T>
void TeamAI::MoveToPoints(int pointType, const gs::PointGroup<T>* group, unsigned int flags, int select) {
    atn::Vector3 start;
    atn::Vector3 end;
    atn::Vector3 center(0.0f, 0.0f, 0.0f);
    int count = 0;
    for (unsigned int i = 0; i < mMemberNum; i++) {
        const CharaTask* chara = mMembers[i];
        if ((flags & MoveCommand::FLAG_NO_LEADER) == MoveCommand::FLAG_NO_LEADER && chara == GetLeader()) {
            continue;
        }
        if (IsPresent(chara)) {
            center += chara->GetPosition();
            count++;
        }
    }
    if (count > 0) {
        float scale = 1.0f / count;
        center *= scale;
    }
    atn::Vector3 goal(0.0f, 0.0f, 0.0f);
    int pointCount = 0;
    for (int i = 0; group->mPoints[i] != 0; i++) {
        goal += group->mPoints[i]->mPosition;
        pointCount++;
    }
    if (pointCount > 0) {
        float scale = 1.0f / pointCount;
        goal *= scale;
    }

    atn::Vector3 direction = goal - center;
    atn::Vector3 line;
    if (select == SELECT_SIDE) {
        atn::Vector3 side = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        end = (goal + center) / 2.0f - side;
        start = (goal + center) / 2.0f + side;
        line = side * 2.0f;
    } else if (select == SELECT_FORWARD) {
        end = goal;
        start = center;
        line = goal - center;
    }

    std::map<float, CharaTask*> charas;
    std::map<float, int> points;
    for (unsigned int i = 0; i < mMemberNum; i++) {
        CharaTask* chara = mMembers[i];
        if ((flags & MoveCommand::FLAG_NO_LEADER) == MoveCommand::FLAG_NO_LEADER && chara == GetLeader()) {
            continue;
        }
        if (IsAbsent(chara)) {
            continue;
        }
        float squareLength = line.GetSquareLength();
        float key = -line.Dot(end - chara->GetPosition()) / squareLength;
        if (charas.find(key) != charas.end()) {
            key += 0.001f * RANDOM_RATE();
        }
        charas.insert(std::map<float, CharaTask*>::value_type(key, chara));
    }
    for (int i = 0; i < pointCount; i++) {
        float squareLength = line.GetSquareLength();
        float key = -line.Dot(end - group->mPoints[i]->mPosition) / squareLength;
        if (points.find(key) != points.end()) {
            key += 0.001f * RANDOM_RATE();
        }
        points.insert(std::map<float, int>::value_type(key, group->mPoints[i]->mId));
    }

    unsigned int number = points.size();
    unsigned int charaCount = charas.size();
    if (charaCount < number) {
        number = charaCount;
    }
    std::map<float, CharaTask*>::const_iterator chara = charas.begin();
    std::map<float, int>::const_iterator point = points.begin();
    for (unsigned int i = 0; i < number; i++) {
        if (pointType == MoveCommand::POINT_MOVE) {
            chara->second->MoveToMovePoint(point->second, 0);
        } else if (pointType == MoveCommand::POINT_HIDE) {
            chara->second->MoveToHidePoint(point->second, 0);
        } else if (pointType == MoveCommand::POINT_WARP) {
            chara->second->MoveToWarpPoint(point->second, 0);
        }
        ++chara;
        ++point;
    }
}

// 0x805AED78
void TeamAI::ExecMoveCommand(MoveCommand& command) {
    if (!(mWaitFlags & WAIT_FLAG_MOVE)) {
        if (command.mSelect == SELECT_SIDE || command.mSelect == SELECT_FORWARD) {
            if (command.mPointType == MoveCommand::POINT_MOVE) {
                MoveToPoints(command.mPointType, command.mMovePoints, command.mFlags, command.mSelect);
            } else if (command.mPointType == MoveCommand::POINT_HIDE) {
                MoveToPoints(command.mPointType, command.mHidePoints, command.mFlags, command.mSelect);
            } else if (command.mPointType == MoveCommand::POINT_WARP) {
                MoveToPoints(command.mPointType, command.mWarpPoints, command.mFlags, command.mSelect);
            }
        } else {
            mPointMemberSum = 0;
            memset(mPointMemberNums, 0, sizeof(mPointMemberNums));
            for (int i = 0; i < mMemberNum; i++) {
                CharaTask* chara = mMembers[i];
                if ((command.mFlags & MoveCommand::FLAG_NO_LEADER) == MoveCommand::FLAG_NO_LEADER &&
                    chara == GetLeader()) {
                    continue;
                }
                if (IsAbsent(chara)) {
                    continue;
                }
                switch (command.mPointType) {
                    case MoveCommand::POINT_MOVE:
                        chara->MoveToMovePoint(SelectPoint(i, command.mMovePoints->mPoints, SELECT_NEAREST), 0);
                        break;
                    case MoveCommand::POINT_HIDE:
                        chara->MoveToHidePoint(SelectPoint(i, command.mHidePoints->mPoints, SELECT_NEAREST), 0);
                        break;
                    case MoveCommand::POINT_WARP:
                        chara->MoveToWarpPoint(SelectPoint(i, command.mWarpPoints->mPoints, SELECT_NEAREST), 0);
                        break;
                    default:
                        return;
                }
                if (command.mWait == 2 && mPointMemberSum != 0) {
                    break;
                }
            }
        }
        mWaitFlags |= WAIT_FLAG_MOVE;
    } else if (IsMoveFinished(command.mWait)) {
        mWaitFlags = 0;
    }
}

// 0x805B191C
void TeamAI::ExecHideCommand(MoveCommand& command) {
    if (!(mWaitFlags & WAIT_FLAG_MOVE)) {
        if (command.mSelect == SELECT_SIDE || command.mSelect == SELECT_FORWARD) {
            MoveToPoints(command.mPointType, command.mHidePoints, command.mFlags, command.mSelect);
        } else {
            mPointMemberSum = 0;
            memset(mPointMemberNums, 0, sizeof(mPointMemberNums));
            for (int i = 0; i < mMemberNum; i++) {
                CharaTask* chara = mMembers[i];
                if ((command.mFlags & MoveCommand::FLAG_NO_LEADER) == MoveCommand::FLAG_NO_LEADER &&
                    chara == GetLeader()) {
                    continue;
                }
                if (IsAbsent(chara)) {
                    continue;
                }
                switch (command.mPointType) {
                    case MoveCommand::POINT_HIDE:
                        chara->MoveToHidePoint(SelectPoint(i, command.mHidePoints->mPoints, SELECT_NEAREST), 0);
                        break;
                    default:
                        return;
                }
                if (command.mWait == 2 && mPointMemberSum != 0) {
                    break;
                }
            }
        }
        mWaitFlags |= WAIT_FLAG_MOVE;
    } else if (IsMoveFinished(command.mWait)) {
        mWaitFlags = 0;
    }
}

// 0x805B1AA0
void TeamAI::ExecFlagCommand(FlagCommand& command) {
    int flagValue;
    switch (command.mFlagType) {
        case FlagCommand::FLAG_LOCAL:
            flagValue = GameTask::instance_->GetLocalFlag(command.mIndex);
            break;
        case FlagCommand::FLAG_GLOBAL:
            flagValue = GameTask::instance_->GetGlobalFlag(command.mIndex);
            break;
        default:
            return;
    }
    int value;
    switch (command.mValueType) {
        case FlagCommand::VALUE_NUMBER:
            value = command.mValue;
            break;
        case FlagCommand::VALUE_LOCAL:
            value = GameTask::instance_->GetLocalFlag(command.mValue);
            break;
        case FlagCommand::VALUE_GLOBAL:
            value = GameTask::instance_->GetGlobalFlag(command.mValue);
            break;
        case FlagCommand::VALUE_RANDOM:
            value = rand();  // BUG: no break, the command does nothing
        default:
            return;
    }
    switch (command.mOperator) {
        case OPERATOR_SET:
            flagValue = value;
            break;
        case OPERATOR_ADD:
            flagValue += value;
            break;
        case OPERATOR_SUBTRACT:
            flagValue -= value;
            break;
        case OPERATOR_MULTIPLY:
            flagValue *= value;
            break;
        case OPERATOR_DIVIDE:
            flagValue /= value;
            break;
        case OPERATOR_EQUAL:
            flagValue = flagValue == value;
            break;
        case OPERATOR_NOT_EQUAL:
            flagValue = flagValue != value;
            break;
        case OPERATOR_LESS:
            flagValue = flagValue < value;
            break;
        case OPERATOR_LESS_EQUAL:
            flagValue = flagValue <= value;
            break;
        case OPERATOR_GREATER:
            flagValue = flagValue > value;
            break;
        case OPERATOR_GREATER_EQUAL:
            flagValue = flagValue >= value;
            break;
        case OPERATOR_AND:
            flagValue &= value;
            break;
        case OPERATOR_OR:
            flagValue |= value;
            break;
        default:
            return;
    }
    switch (command.mFlagType) {
        case FlagCommand::FLAG_LOCAL:
            GameTask::instance_->SetLocalFlag(command.mIndex, flagValue);
            break;
        case FlagCommand::FLAG_GLOBAL:
            GameTask::instance_->SetGlobalFlag(command.mIndex, flagValue, 0);
            break;
    }
}

// 0x805B1C88
void TeamAI::ExecuteAimGimmick(AimGimmickCommand& command) {
    switch (command.mType) {
        case AimGimmickCommand::MEMBERS_ALL:
        case AimGimmickCommand::MEMBERS_LIVING:
            for (int i = 0; i < mMemberNum; i++) {
                CharaTask* chara = mMembers[i];
                if (chara->IsLiving() || command.mType == AimGimmickCommand::MEMBERS_ALL) {
                    AIManager::instance_->SetAimGimmick(chara, command.mGimmickId, command.mNo);
                }
            }
            break;
        case AimGimmickCommand::MEMBERS_MAGICIAN: {
            CharaTask* chara = GetMagician();
            if (chara != 0) {
                AIManager::instance_->SetAimGimmick(chara, command.mGimmickId, command.mNo);
            } else if (atn::ErrorMessage::instance_ != 0) {
                char text[0x100];
                sprintf(text, "[TeamAI] Error: ExecuteAimGimmick chara not found [gm%03d_%03d_%04d]\0",
                        command.mGimmickId / 1000, command.mGimmickId % 1000, command.mNo);
                atn::ErrorMessage::instance_->AddError(text);
            }
            break;
        }
    }
}

// 0x805B1E60
void TeamAI::ExecAimCharaCommand(AimCharaCommand& command) {
    switch (command.mType) {
        case AimCharaCommand::MEMBERS_ALL:
        case AimCharaCommand::MEMBERS_LIVING:
            for (int i = 0; i < mMemberNum; i++) {
                CharaTask* chara = mMembers[i];
                if (chara->IsLiving() || command.mType == AimCharaCommand::MEMBERS_ALL) {
                    BattleTask* battle = BattleTask::instance_;
                    battle->AddAttractHate(chara, command.mTarget, 100000, -1);
                }
            }
            break;
        case AimCharaCommand::MEMBERS_NEAREST: {
            CharaTask* chara = GetNearestChara(command.mTarget);
            BattleTask* battle = BattleTask::instance_;
            battle->AddAttractHate(chara, command.mTarget, 100000, -1);
            break;
        }
    }
}

// 0x805B202C
void TeamAI::ExecSetInfoCommand(InfoCommand& command) {
    int value;
    switch (command.mType) {
        case FlagCommand::VALUE_NUMBER:
            value = command.mValue;
            break;
        case FlagCommand::VALUE_LOCAL:
            value = GameTask::instance_->GetLocalFlag(command.mValue);
            break;
        case FlagCommand::VALUE_GLOBAL:
            value = GameTask::instance_->GetGlobalFlag(command.mValue);
            break;
        case FlagCommand::VALUE_RANDOM:
            value = rand();  // BUG: no break, the command does nothing
        default:
            return;
    }
    switch (command.mInfo) {
        case INFO_HP_RATE:
            SetHpRate(value);
            break;
        case INFO_AI_TYPE:
            SetAIType(value);
            break;
        case INFO_BATTLE_MODE:
            SetBattleMode(value);
            break;
        case INFO_AREA_ID:
            SetAreaID(value);
            break;
    }
}

// 0x805B2290
void TeamAI::ExecGetInfoCommand(InfoCommand& command) {
    int value;
    switch (command.mInfo) {
        case INFO_HP_RATE:
            value = GetHpRate();
            break;
        case INFO_MEMBER_RATE:
            value = GetMemberRate();
            break;
        case INFO_LEADER_HP_RATE:
            value = GetLeaderHpRate();
            break;
        case INFO_AI_TYPE:
            value = mAIType;
            break;
        case INFO_BATTLE_MODE:
            value = mBattleMode;
            break;
        case INFO_AREA_ID:
            value = mAreaID;
            break;
        default:
            return;
    }
    switch (command.mType) {
        case FlagCommand::FLAG_LOCAL:
            GameTask::instance_->SetLocalFlag(command.mValue, value);
            break;
        case FlagCommand::FLAG_GLOBAL:
            GameTask::instance_->SetGlobalFlag(command.mValue, value, 0);
            break;
    }
}

// 0x805B2564
void TeamAI::ExecCommands() {
    for (Command* command = mCommands.GetNext(); command != 0; command = mCommands.GetNext()) {
        switch (command->mType) {
            case COMMAND_MOVE:
                ExecMoveCommand(command->mData.mMove);
                break;
            case COMMAND_HIDE:
                ExecHideCommand(command->mData.mMove);
                break;
            case COMMAND_FLAG:
                ExecFlagCommand(command->mData.mFlag);
                break;
            case COMMAND_AIM_GIMMICK:
                ExecuteAimGimmick(command->mData.mAimGimmick);
                break;
            case COMMAND_AIM_CHARA:
                ExecAimCharaCommand(command->mData.mAimChara);
                break;
            case COMMAND_SET_INFO:
                ExecSetInfoCommand(command->mData.mInfo);
                break;
            case COMMAND_GET_INFO:
                ExecGetInfoCommand(command->mData.mInfo);
                break;
        }
        if (mWaitFlags & WAIT_FLAG_MOVE) {
            break;
        }
        mCommands.pop_back();
    }
    if (GetActiveMemberNum() > 0) {
        UpdateHate();
    }
}

// 0x805B27A4
void TeamAI::UpdateHate() {
    if (mIsChanged == 0) {
        return;
    }
    mIsChanged = 0;
    const BattleTask::HateStruct* hates = BattleTask::instance_->mHate;
    if (hates == 0) {
        return;
    }
    float rates[BattleTask::CHARA_MAX];
    int others[BattleTask::CHARA_MAX];  // is it a character of another team
    for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
        rates[i] = 1.0f;
        others[i] = 0;
    }
    const atn::SimpleArray<TeamAI>& teams = TeamAIManager::instance_->GetTeams();
    for (int i = 0; i < (int)teams.size(); i++) {
        const TeamAI& team = teams[i];
        if (GetSide() != team.GetSide() && team.GetActiveMemberNum() > 0) {
            CharaTask* const* member = team.mMembers;
            for (int j = 0; j < team.mMemberNum; member++, j++) {
                int index = BattleTask::instance_->GetCharaIndex(*member);
                if (index >= 0) {
                    others[index] = 1;
                }
            }
        }
    }

    const unsigned char* ctrlMode = mTgtCtrlMode.GetLast();
    if (*ctrlMode == 0) {
        switch (mTargetMode) {
            case 0:
                mAttackerMax = 2;
                break;
            case 1:
                mAttackerMax = 1;
                break;
            case 2:
                mAttackerMax = 4;
                break;
        }
        switch (mTargetType) {
            case TARGET_TYPE_LEAST_HP: {
                float minimum = 1e16f;
                int no = -1;
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        const CharaTask* chara = hates[i].mChara;
                        if (chara->mStatus.mHP < minimum) {
                            minimum = chara->mStatus.mHP;
                            no = i;
                        }
                    }
                }
                if (no >= 0) {
                    for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                        if (others[i] != 0) {
                            if (i == no) {
                                rates[i] = 2.0f;
                            } else {
                                rates[i] = 0.5f;
                            }
                        }
                    }
                }
                break;
            }
            case TARGET_TYPE_MOST_HP: {
                float maximum = 0.0f;
                int no = -1;
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        const CharaTask* chara = hates[i].mChara;
                        if (chara->mStatus.mHP > maximum) {
                            maximum = chara->mStatus.mHP;
                            no = i;
                        }
                    }
                }
                if (no >= 0) {
                    for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                        if (others[i] != 0) {
                            if (i == no) {
                                rates[i] = 2.0f;
                            } else {
                                rates[i] = 0.5f;
                            }
                        }
                    }
                }
                break;
            }
            case TARGET_TYPE_LEADERS:
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        const CharaTask* chara = hates[i].mChara;
                        rates[i] = 0.5f;
                        for (int j = 0; j < (int)teams.size(); j++) {
                            if (chara == teams[j].GetLeader()) {
                                rates[i] = 2.0f;
                                break;
                            }
                        }
                    }
                }
                break;
            case TARGET_TYPE_SWORDS:
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        if (hates[i].mChara->HasSwordArms()) {
                            rates[i] = 2.0f;
                        } else {
                            rates[i] = 0.5f;
                        }
                    }
                }
                break;
            case TARGET_TYPE_CROSSBOWS:
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        if (hates[i].mChara->HasCrossbow()) {
                            rates[i] = 2.0f;
                        } else {
                            rates[i] = 0.5f;
                        }
                    }
                }
                break;
            case TARGET_TYPE_MAGIC_ARMS:
                for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
                    if (others[i] != 0) {
                        if (hates[i].mChara->HasMagicArms()) {
                            rates[i] = 2.0f;
                        } else {
                            rates[i] = 0.5f;
                        }
                    }
                }
                break;
        }
    } else if (*ctrlMode == 1) {
        int index = BattleTask::instance_->GetCharaIndex(PlayerManager::instance_->GetCharaTop());
        if (index >= 0) {
            rates[index] = 0.0f;
        }
    }
    for (int i = 0; i < mMemberNum; i++) {
        BattleTask::HateStruct* hate = BattleTask::instance_->GetHateStruct(mMembers[i]);
        if (hate != 0) {
            for (int j = 0; j < BattleTask::CHARA_MAX; j++) {
                if (others[j] != 0) {
                    hate->mHateRate[j] = rates[j];
                }
            }
        }
    }
}
