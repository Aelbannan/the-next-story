#include "EnemyTask.h"

#include <stdlib.h>

#include "ApplySkill.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "SpecialEnemyBase.h"
#include "chr/ControlDamage.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "gs/NpcSetPoint.h"

EnemyTask* EnemyTask::SetTask(atn::Task* parent, const gs::NpcSetPoint* point, int isPlain) {
    if (parent == 0) {
        return 0;
    }
    if (isPlain == 0) {
        EnemyTask* task = SpecialEnemyBase::CreateEnemy(parent, point);
        if (task != 0) {
            return task;
        }
    }
    return new (MEMORY_TAG_3, "", "", 0) EnemyTask(parent, point->mCharaId);
}

EnemyTask::EnemyTask(atn::Task* parent, int charaId) : BattleCharaTask(parent, TYPE_ENEMY, charaId), mNext(0) {
    mUnique = EnemyManager::instance_->GetNewId();
    EnemyManager::instance_->AddChara(this);
    mIsRevivable = 0;
    SetTeam(1);
    if (mParam->mTreasureId > 0) {
        mGimmick = GimmickCommon::SetTask(GimmickManager::instance_, 0x4650, mUnique);
        mGimmick->Slot24(mParam->mTreasureId, 1);
        mGimmick->SetTaskPause(1);
    }
}

EnemyTask::~EnemyTask() {
    if (EnemyManager::instance_ != 0) {
        EnemyManager::instance_->RemoveChara(this);
    }
}

void EnemyTask::LinkTail(EnemyTask* task) {
    EnemyTask* last = this;
    while (last->mNext != 0) {
        last = last->mNext;
    }
    last->mNext = task;
}

void EnemyTask::Unlink(EnemyTask* task) {
    EnemyTask* prev = 0;
    EnemyTask* current = this;
    while (current != task) {
        prev = current;
        current = current->mNext;
    }
    if (current == task && prev != 0) {
        prev->mNext = current->mNext;
    }
}

EnemyTask* EnemyTask::GetPrev() {
    if (EnemyManager::instance_ != 0) {
        EnemyTask* task = EnemyManager::instance_->GetCharaTop();
        if (task != 0) {
            if (this == task) {
                while (task->mNext != 0) {
                    task = task->mNext;
                }
            } else {
                while (task->mNext != this) {
                    task = task->mNext;
                }
            }
            return task;
        }
    }
    return 0;
}

int EnemyTask::GetAttackedSpecialType(CharaTask* attacker) {
    if (mUseAttackedSpecial && MP::Manager2::instance_ == 0) {
        bool enable = false;
        int count = 0;
        EnemyTask* last = 0;
        for (EnemyTask* task = EnemyManager::instance_->GetCharaTop(); task != 0; task = task->mNext) {
            if (task->IsLiving() && task->GetAIData()->mBattleMode == 1) {
                last = task;
                count++;
            }
        }
        if (Config::instance_->GetPlayerConfig().mAlwaysAttackedSpecial && IsLiving()) {
            count = 1;
            last = this;
        }
        if (count == 1 && last == this) {
            enable = true;
            if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                switch (mCtrlModeSub) {
                case CTRL_SUB_KNOCKDOWN:
                case CTRL_SUB_GET_UP:
                case CTRL_SUB_REVIVAL:
                case CTRL_SUB_APPEAR:
                case CTRL_SUB_APPEAR_END:
                case CTRL_SUB_FALL_DEAD:
                case CTRL_SUB_THROWN:
                case CTRL_SUB_JUMP_AT:
                case CTRL_SUB_GRAPPLE:
                case CTRL_SUB_GRAPPLED:
                case CTRL_SUB_GRAPPLE_THROWN:
                case CTRL_SUB_GRAPPLED_THROW:
                case CTRL_SUB_DAMAGE_LAST_ONE:
                    enable = false;
                    break;
                }
            }
            if ((mActionMode < ACTION_MODE_NORMAL || mActionMode > ACTION_MODE_ATTACK) &&
                mActionMode != ACTION_MODE_ATTACK_SETUP) {
                enable = false;
            }
            if (mStatus.CheckCondition(CharaStatus::COND_STONE) ||
                mStatus.CheckCondition(CharaStatus::COND_PARALYSIS)) {
                enable = false;
            }
            if (last->GetStatus()->mLife >= 1) {
                enable = false;
            }
        }
        if (enable) {
            int damage = CalcDamage(db::GetSkill(db::SKILL_ID_MELEE), attacker->GetStatus(), &mStatus, 0x80,
                                    &Battle::gNullFactor);
            if (mStatus.mHP - damage <= 0.0f || Config::instance_->GetPlayerConfig().mAlwaysAttackedSpecial) {
                return rand() % 3 + 9;
            }
        }
    }
    return 0;
}

void EnemyTask::StartAttackedSpecialType(int type, CharaTask* attacker) {
    atn::Vector3 direction = mPosition - attacker->GetPosition();
    direction.y = 0.0f;
    direction.Normalize();
    switch (type) {
    case 9:
    case 10:
    case ATTACKED_SPECIAL_THROWN_AWAY:
    case 12:
        SetProgramControl(new (MEMORY_TAG_3, "", "", 0) chr::ControlDamageLastOne(this, direction, type));
        break;
    }
}
