#include "gmk/FlamingArrow.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Config.h"
#include "EnemyManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/SoundHandle.h"
#include "atn/SoundManager.h"
#include "atn/static_vector.h"
#include "db/Database.h"

namespace gmk {

template <typename T>
void ListAliveCharas(atn::static_vector<CharaTask*, 16>& charas, T* manager) {  // 0x80417F40, name descriptive
    for (typename T::Chara* chara = manager->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsAlive()) {
            charas.push_back(chara);
            if (charas.size() >= 16) {
                break;
            }
        }
    }
}

FlamingArrow* FlamingArrow::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) FlamingArrow(parent, point);
    }
    return 0;
}

FlamingArrow::~FlamingArrow() {}

bool FlamingArrow::Query() {
    if (CheckCommonState() == 0) {
        mState = 2;
        return true;
    }
    return false;
}

void FlamingArrow::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL_BASE") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
            } else if (strcmp(token, "MODEL_ARROW") == 0) {
                char* name = csv.GetNextCell();
                for (unsigned int i = 0; i < 8; i++) {
                    mArrows[i].mModel.LoadRequest(name, 0);
                }
            } else if (strcmp(token, "MOTION_BASE") == 0) {
                mModel.LoadMotion(0, csv.GetNextCell());
            } else if (strcmp(token, "MOTION_ARROW") == 0) {
                char* name = csv.GetNextCell();
                for (unsigned int i = 0; i < 8; i++) {
                    mArrows[i].mModel.LoadMotion(0, name);
                }
            } else if (strcmp(token, "EFP_SHOOT") == 0) {
                mEfpShoot.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP_ARROW") == 0) {
                mEfpArrow.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP_BURNOUT") == 0) {
                for (unsigned int i = 0; i < 3; i++) {
                    mEfpBurnout[i].LoadRequest(csv.GetNextCell());
                }
            } else if (strcmp(token, "EFF_HIT") == 0) {
                for (unsigned int i = 0; i < 3; i++) {
                    mEffHit[i].LoadRequest(csv.GetNextCell());
                }
            } else if (strcmp(token, "PARAM") == 0) {
            }
        }
    } while (csv.NextLine());
}

bool FlamingArrow::IsLoadingResource() {
    bool loading = false;
    if (mModel.IsLoading()) {
        loading = true;
    }
    for (unsigned int i = 0; i < 8; i++) {
        if (mArrows[i].mModel.IsLoading()) {
            loading = true;
        }
    }
    if (mEfpShoot.IsLoading()) {
        loading = true;
    }
    if (mEfpArrow.IsLoading()) {
        loading = true;
    }
    for (unsigned int i = 0; i < 3; i++) {
        if (mEfpBurnout[i].IsLoading()) {
            loading = true;
        }
        if (mEffHit[i].IsLoading()) {
            loading = true;
        }
    }
    return loading;
}

void FlamingArrow::Start() {}

FlamingArrow::Arrow* FlamingArrow::FindFreeArrow() {
    for (unsigned int i = 0; i < 8; i++) {
        if (mArrows[i].mState == Arrow::STATE_FREE) {
            return &mArrows[i];
        }
    }
    return 0;
}

void FlamingArrow::Execute() {
    if (!IsActive()) {
        return;
    }
    for (unsigned int i = 0; i < 8; i++) {
        if (mArrows[i].mState == Arrow::STATE_FLY) {
            mArrows[i].mVelocity.y += Config::Order()->GetGravity();
            atn::Vector3 start(mArrows[i].mPosition);
            atn::Vector3 end(mArrows[i].mPosition + mArrows[i].mVelocity);
            atn::ColliResult entry;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                              atn::ColliAttribute::FLAG_PASS_SHOT |
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
                mArrows[i].mPosition = entry.mContact;
                mArrows[i].mState = Arrow::STATE_STUCK;
                mArrows[i].mModel.SetMotion(0, 0, 1.0f, 0, 1, 0.1f, 1);
                mArrows[i].mModel.SetMotionSpeed(0, 1.0f);
                atn::Vector3 hitPos(entry.mContact);
                atn::Vector3 hitRot(0.0f, atn::GetRotationFromDirection(entry.mNormal).y, 0.0f);
                int type = 1;
                if (entry.mOwner != 0 && entry.mOwner->IsCharaColli() != 0) {
                    type = 2;
                } else if (entry.mNormal.Dot(atn::Vector3(0.0f, 1.0f, 0.0f)) > 0.8660254f) {
                    type = 0;
                }
                atn::EffectManager::GetInstance()->GroupClear(&mArrows[i].mModel, 0, 1);
                atn::EffectManager::GetInstance()->SetGroup(&mArrows[i].mModel, 1);
                atn::EffectManager::GetInstance()->PlayEfp(mEfpBurnout[type], &mArrows[i].mModel, 1);
                atn::EffectManager::GetInstance()->SetGroup(&mArrows[i].mModel, 2);
                atn::EffectManager::GetInstance()->PlayEfp(mEffHit[type], 0, hitPos, hitRot, 1.0f, -1, -1, 1);
                // 0x80752F18, name descriptive: sounds of a hit
                static const char* const sHitSe[3] = {
                    "SE_DG013_001_1",
                    "SE_DG013_001_2",
                    "SE_DG013_001_3",
                };
                atn::SoundHandle se = atn::SE::Play(sHitSe[rand() % 3], mArrows[i].mPosition, 1.0f, 0, -1);
                if (atn::SoundManager::Order() != 0) {
                    se.SetPitch(atn::SoundManager::Order()->GetRandomPitch(), 0);
                }
            } else {
                mArrows[i].mPosition = end;
            }
            atn::Vector3 rot = atn::GetRotationFromDirection(mArrows[i].mVelocity);
            atn::Matrix3x4 mtx = atn::TransMatrix(mArrows[i].mPosition);
            mtx.Rotate(rot);
            mArrows[i].mModel.SetMatrix(mtx);
            mArrows[i].mModel.CalcMatrixStack(0);
        } else if (mArrows[i].mState == Arrow::STATE_STUCK) {
            mArrows[i].mModel.UpdateMotion(1);
            mArrows[i].mModel.CalcMatrixStack(0);
            if (mArrows[i].mModel.GetMotionFrame(0) >= mArrows[i].mModel.GetMotionEndFrame(0)) {
                atn::EffectManager::GetInstance()->GroupClear(&mArrows[i].mModel, 1, 1);
                mArrows[i].mState = Arrow::STATE_FADE;
            }
        } else if (mArrows[i].mState == Arrow::STATE_FADE) {
            atn::Color color = mArrows[i].mModel.GetColor();
            color.r = MAX(0.0f, color.r - 0.02f);
            color.g = MAX(0.0f, color.g - 0.02f);
            color.b = MAX(0.0f, color.b - 0.02f);
            mArrows[i].mModel.SetColor(color);
            if (color.r <= 0.001f) {
                mArrows[i].mState = Arrow::STATE_FREE;
            }
        }
    }
    mShootTimer++;
    if (mShootTimer <= mPoint->mIntParams[2]) {
        return;
    }
    mShootTimer = 0;
    Arrow* arrow = FindFreeArrow();
    if (arrow == 0) {
        return;
    }
    const db::Skill* skill = db::GetSkill(mPoint->mIntParams[0]);
    const gs::WarpPoint* point = GameTask::Order()->GetCurrentScene()->FindPoint(mPoint->mIntParams[1]);
    atn::Vector3 target;
    if (point != 0) {
        target = point->mPosition;
    } else {
        atn::static_vector<CharaTask*, 16> charas;
        if (mPoint->mIntParams[3] == 2) {
            ListAliveCharas(charas, EnemyManager::Order());
        } else {
            ListAliveCharas(charas, PlayerManager::Order());
        }
        if (charas.empty()) {
            return;
        }
        target = charas[rand() % charas.size()]->GetPosition();
    }
    atn::Vector3 offset(0.0f, 0.0f, mPoint->mFloatParams[0] * RANDOM_RATE());
    offset.Transform(atn::RotMatrixY(2.0f * (float)M_PI * RANDOM_RATE()));
    target += offset;
    atn::Vector3 direction;
    float speed = skill->mEffect.mBulletSpeed;
    if (skill->mLaunchKind == db::SkillBase::LAUNCH_THROW) {
        direction = target - mPoint->mPosition;
        direction.y = 0.0f;
        float time = direction.GetLength() / speed;
        float height = mPoint->mPosition.y - target.y;
        float y = time * (-0.5f * Config::Order()->GetGravity()) - height / time;
        direction.Normalize();
        direction *= speed;
        direction.y = y;
        speed = direction.GetLength();
        direction.Normalize();
    } else {
        direction = target - mPoint->mPosition;
        direction.Normalize();
    }
    arrow->mState = Arrow::STATE_FLY;
    arrow->mPosition = mPoint->mPosition;
    arrow->mVelocity = direction * speed;
    arrow->mModel.SetMotion(0, 0, 1.0f, 0, 1, 0.1f, 1);
    arrow->mModel.SetMotionSpeed(0, 0.0f);
    arrow->mModel.UpdateMotion(1);
    atn::Vector3 rot = atn::GetRotationFromDirection(arrow->mVelocity);
    atn::Matrix3x4 mtx = atn::TransMatrix(arrow->mPosition);
    mtx.Rotate(rot);
    arrow->mModel.SetMatrix(mtx);
    arrow->mModel.CalcMatrixStack(0);
    arrow->mModel.SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
    atn::EffectManager::GetInstance()->SetGroup(&arrow->mModel, 0);
    atn::EffectManager::GetInstance()->PlayEfp(mEfpArrow, &arrow->mModel, 1);
}

void FlamingArrow::Draw() {
    if (IsActive()) {
        for (unsigned int i = 0; i < 8; i++) {
            if (mArrows[i].mState != Arrow::STATE_FREE) {
                mArrows[i].mModel.DrawRegister();
            }
        }
    }
}

int FlamingArrow::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    return mState;
}

bool FlamingArrow::IsActive() {
    return mState == 2 && mPoint->mEnable != 0;
}

}  // namespace gmk
