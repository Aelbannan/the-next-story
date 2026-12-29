#include "gmk/BulletPoint.h"

#include <math.h>
#include <stdlib.h>

#include "BattleTask.h"
#include "Bullet.h"
#include "Config.h"
#include "EnemyManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "Random.h"
#include "BattleEffSe.h"
#include "atn/MatrixUtil.h"
#include "atn/static_vector.h"
#include "db/Database.h"

namespace gmk {

BulletPoint* BulletPoint::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) BulletPoint(parent, point);
    }
    return 0;
}

BulletPoint::~BulletPoint() {}

bool BulletPoint::Query() {
    if (CheckCommonState() == 0) {
        mState = 2;
        return true;
    }
    return false;
}

void BulletPoint::Start() {}

void BulletPoint::Execute() {
    if (!IsActive()) {
        return;
    }
    mShootTimer++;
    if (mShootTimer <= mPoint->mIntParams[2]) {
        return;
    }
    mShootTimer = 0;
    Bullet* bullet = BattleTask::instance_->GetFreeBullet();
    if (bullet == 0) {
        return;
    }
    const db::Skill* skill = db::GetSkill(mPoint->mIntParams[0]);
    atn::Vector3 target;
    const gs::WarpPoint* point = GameTask::instance_->FindPoint(mPoint->mIntParams[1]);
    if (point != 0) {
        target = point->mPosition;
    } else {
        atn::static_vector<CharaTask*, 16> charas;
        if (mPoint->mIntParams[3] == 2) {
            for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                if (chara->IsAlive()) {
                    charas.push_back(chara);
                    if (charas.size() >= 16) {
                        break;
                    }
                }
            }
        } else {
            for (PlayerTask* chara = PlayerManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                if (chara->IsAlive()) {
                    charas.push_back(chara);
                    if (charas.size() >= 16) {
                        break;
                    }
                }
            }
        }
        if (charas.empty()) {
            return;
        }
        target = charas[rand() % charas.size()]->GetPosition();
    }
    atn::Vector3 offset(0.0f, 0.0f, mPoint->mFloatParams[0] * RANDOM_RATE());
    offset.Transform(atn::RotMatrix('y', 2.0f * (float)M_PI * RANDOM_RATE()));
    target += offset;
    float speed = skill->mEffect.mBulletSpeed;
    atn::Vector3 direction;
    if (skill->mLaunchKind == db::SkillBase::LAUNCH_THROW) {
        // Thrown: the bullet falls on the target.
        direction = target - mPoint->mPosition;
        direction.y = 0.0f;
        float time = direction.GetLength() / speed;
        float height = mPoint->mPosition.y - target.y;
        float y = time * (-0.5f * Config::instance_->GetGravity()) - height / time;
        direction.Normalize();
        direction.x *= speed;
        direction.y = y;
        direction.z *= speed;
        speed = direction.GetLength();
        direction.Normalize();
    } else {
        direction = target - mPoint->mPosition;
        direction.Normalize();
    }
    BulletParam param;
    param.mForce = 0.1f;
    param.mEff = BattleEffSe::GetBulletEff(skill->mEffectId);
    param.mExplodeEfp = BattleEffSe::GetExplodeEfp(skill->mEffectId);
    param.mSkill = skill;
    bullet->ShootFromType(param, mPoint->mPosition, direction, mPoint->mIntParams[3], -1, 0, speed);
}

void BulletPoint::Draw() {}

int BulletPoint::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    return mState;
}

bool BulletPoint::IsActive() {
    return mState == 2 && mPoint->mEnable != 0;
}

}  // namespace gmk
