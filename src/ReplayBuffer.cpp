#include "ReplayBuffer.h"

#include <math.h>
#include <string.h>

#include "BattleTask.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "FriendManager.h"
#include "GameCamera.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "atn/ErrorMessage.h"
#include "atn/LoadEfp.h"
#include "atn/MatrixUtil.h"
#include "atn/NodeChunk.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "boost/bind.hpp"

// Motion values between two recorded frames. The names are descriptive.
struct ReplayBlend {
    ReplayBlend() : mIsSet(0) {}

    int mIsSet;        // +0x00, 0: those of the recorded frame are used
    float mFrame[4];   // +0x04
    float mBlend[4];   // +0x14
};

// Inlined in SetRecordedPose, the name is descriptive.
inline float ByteToFloat(unsigned char value) {
    return value / 255.0f;
}

inline unsigned char FloatToByte(float value) {
    return MAX(0.0f, MIN(255.0f, 255.0f * value));
}

// Turns the spine and the hips, 54 degrees at most for the spine.
void TurnSpineAndHips(float angle, atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                      const atn::ModelNodeCallbackContext& context) {  // 0x8056A850, name descriptive
    const float limit = 54.0f / 180.0f * (float)M_PI;
    const char* name = node.mName;
    if (strcmp(name, "spine") == 0) {
        if (fabsf(angle) > limit) {
            angle = angle > 0.0f ? limit : -limit;
        }
        atn::Vector3 position = matrix->GetTranslation();
        matrix->ClearTranslation();
        matrix->PreMultiply(atn::RotMatrix('y', angle));
        matrix->SetTranslation(position);
    } else if (strcmp(name, "hips") == 0) {
        if (fabsf(angle) > limit) {
            angle = angle > 0.0f ? angle - limit : limit + angle;
            atn::Vector3 position = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrix('y', angle));
            matrix->SetTranslation(position);
        }
    }
}

// Sets a recorded pose. chara is 0 for a gimmick.
void SetRecordedPose(atn::Model* model, const ReplayMotion* motions, int num, const atn::Matrix3x4& matrix,
                     const ReplayBlend& blend, float angle, ReplayChara* chara) {  // 0x8056A9E8, name descriptive
    atn::Model::NodeCallback nodeCallback = model->mNodeCallback;
    atn::Model::MotionCallback motionCallback = model->mMotionCallback;
    if (chara != 0 && chara->mIsTwist != 0) {
        model->SetNodeCallback(boost::bind(TurnSpineAndHips, angle, _1, _2, _3));
    } else {
        model->SetNodeCallback(0);
    }
    model->SetMotionCallback(0);
    model->SetMatrix(matrix);
    for (int i = 0; i < num; i++) {
        const ReplayMotion& motion = motions[i];
        atn::Model::MotionSet set;
        set.mMotionNo = motion.mMotionNo;
        set.mMotion = motion.mMotion;
        set.mFrame = HalfToFloat(motion.mFrame);
        set.mSpeed = 0.0f;
        set.mLoop = motion.mLoop != 0;
        set.mBlend = ByteToFloat(motion.mBlend);
        set.mBlendSpeed = 0.0f;
        set.mBlendMax = ByteToFloat(motion.mBlendMax);
        set.mWeight = ByteToFloat(motion.mWeight);
        set.mPrevMotion = motion.mPrevMotion;
        set.mPrevFrame = HalfToFloat(motion.mPrevFrame);
        set.mPrevBlend = ByteToFloat(motion.mPrevBlend);
        if (blend.mIsSet != 0) {
            set.mFrame = blend.mFrame[i];
            set.mBlend = blend.mBlend[i];
        }
        model->mMotionSets[i] = set;
    }
    model->ClearAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
    model->UpdateMotion(1);
    if (chara != 0) {
        atn::MotionBuffer* buffer = &model->mMotionBuffers[0];
        atn::MotionBuffer& reference = buffer[model->GetNodeNoByName("reference", 0)];
        reference.mFlags = chara->mFlags;
        reference.mTranslation = chara->mReference;
    }
    model->CalcMatrixStack(0);
    for (int i = 0; i < num; i++) {
        model->SetMotionSpeed(i, HalfToFloat(motions[i].mSpeed));
        model->mMotionSets[i].mBlendSpeed = ByteToFloat(motions[i].mBlendSpeed);
    }
    model->SetNodeCallback(nodeCallback);
    model->SetMotionCallback(motionCallback);
}

// Sets the pose of a character of a PlayersFrameBuffer or a ReplayFrame. Inlined in PlayersFrameBuffer::Restore and
// ReplayBuffer::RestoreCurrent, the name is descriptive. ReplayBuffer::SetFrameModels has the same code, but its
// temporaries are placed as if it was written there.
inline void SetCharaPose(ReplayChara& entry, const atn::Matrix3x4& base) {
    atn::Model& model = *entry.mChara->GetModel();
    model.SetLodNo(entry.mLodNo);
    model.SetActiveSetNum(entry.mMotionNum);
    SetRecordedPose(&model, entry.mMotions, 4, static_cast<atn::Matrix3x4>(entry.mMatrix).GetPreMultiplied(base),
                    ReplayBlend(), HalfToFloat(entry.mAngle), &entry);
    float squareDistance =
        (atn::RenderManager::instance_->GetCamera().GetPosition() - model.GetMatrix().GetTranslation())
            .GetSquareLength();
    if (entry.mArmsNo >= 0) {
        entry.mChara->ChangeArms(entry.mArmsNo, 1, 0);
    } else {
        entry.mChara->RemoveArms(1);
    }
    entry.mChara->UpdateEquipModels(squareDistance);
}

PlayersFrameBuffer::PlayersFrameBuffer() : mCharaNum(0) {}

PlayersFrameBuffer::~PlayersFrameBuffer() {}

void PlayersFrameBuffer::Save() {
    mMatrix = atn::TransMatrix(PlayerManager::instance_->GetCharaTop()->GetPosition());
    mCharaNum = 0;
    atn::Matrix3x4 inverse = atn::GetInverse(mMatrix);
    for (PlayerTask* chara = PlayerManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsFreezeTask() || (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
            continue;
        }
        AddChara(chara, inverse);
    }
    for (NpcTask* chara = NpcManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsFreezeTask() || (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
            continue;
        }
        if (chara->IsMainChara()) {
            AddChara(chara, inverse);
        }
    }
}

void PlayersFrameBuffer::AddChara(CharaTask* chara, const atn::Matrix3x4& inverse) {
    if (mCharaNum < 8 && chara->IsQueriedTask()) {
        atn::Model* model = chara->GetModel();
        ReplayChara& entry = mCharas[mCharaNum];
        entry.mChara = chara;
        entry.mLodNo = model->GetLodNo();
        entry.mArmsNo = chara->mArmsNo;
        entry.mMotionNum = model->GetActiveSetNum();
        entry.mMatrix = inverse * model->GetMatrix();
        entry.SetMotions(*model);
        atn::MotionBuffer* buffer = &model->mMotionBuffers[0];
        const atn::MotionBuffer& reference = buffer[model->GetNodeNoByName("reference", 0)];
        entry.mReference = reference.mTranslation;
        entry.mFlags = reference.mFlags;
        entry.mAngle = FloatToHalf(
            atn::NormalizeAngle(atn::GetRotationFromDirection(chara->GetAimDirection()).y - chara->GetRotation().y));
        entry.mIsTwist = chara->IsHidingAtSide();
        mCharaNum++;
    }
}

void ReplayChara::SetMotions(const atn::Model& model) {
    for (int i = 0; i < 4; i++) {
        const atn::Model::MotionSet& set = model.mMotionSets[i];
        mMotions[i].mMotionNo = set.mMotionNo;
        mMotions[i].mMotion = set.mMotion;
        mMotions[i].mFrame = FloatToHalf(set.mFrame);
        mMotions[i].mSpeed = FloatToHalf(set.mSpeed);
        mMotions[i].mLoop = set.mLoop;
        mMotions[i].mBlend = FloatToByte(set.mBlend);
        mMotions[i].mBlendSpeed = FloatToByte(set.mBlendSpeed);
        mMotions[i].mBlendMax = FloatToByte(set.mBlendMax);
        mMotions[i].mWeight = FloatToByte(set.mWeight);
        mMotions[i].mPrevMotion = set.mPrevMotion;
        mMotions[i].mPrevFrame = FloatToHalf(set.mPrevFrame);
        mMotions[i].mPrevBlend = FloatToByte(set.mPrevBlend);
    }
}

void PlayersFrameBuffer::Restore() {
    for (int i = 0; i < mCharaNum; i++) {
        ReplayChara& entry = mCharas[i];
        SetCharaPose(entry, mMatrix);
    }
}

inline void ReplayFrame::SetBullets() {
    for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
        ReplayBullet& entry = mBullets[i];
        const HomingBullet& bullet = BattleTask::instance_->mHomingBullet[i];
        entry.mPosition = bullet.GetPosition();
        if (bullet.GetVelocity().IsZero()) {
            entry.mRotation = atn::Vector3(0.0f, 0.0f, 0.0f);
        } else {
            entry.mRotation = atn::GetRotationFromDirection(bullet.GetVelocity().GetNormalize());
        }
    }
}

ReplayBuffer::ReplayBuffer()
    : mFrame(0), mFrameNo(0), mFrameNum(0), mIsRecord(1), mEffectNo(0), mUnk5298C(0), mEffectStart(0), mBulletNo(0),
      mUnk5BD9C(0), mBulletStart(0), mIsReplayBullet(0), mIsPause(0), mPauseFrame(0), mIsDisable(0), mIsCurrent(0),
      mTime(0.0f) {}

ReplayBuffer::~ReplayBuffer() {}

void ReplayBuffer::RecordFrame() {
    mTime += atn::RenderConfig::Order()->GetFrameStep();
    if (mTime < 0.9999f) {
        return;
    }
    mTime -= 1.0f;
    if (mIsPause == 0) {
        if (mIsRecord != 0) {
            ReplayFrame* frame = &mFrames[mFrameNo];
            frame->mMatrix = atn::TransMatrix(PlayerManager::instance_->GetCharaTop()->GetPosition());
            atn::Matrix3x4 inverse = atn::GetInverse(frame->mMatrix);
            frame->AddChara(PlayerManager::instance_->GetCharaTop(), inverse);
            for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
                if (chara->IsFreezeTask() ||
                    (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
                    continue;
                }
                frame->AddChara(chara, inverse);
            }
            for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                if (chara->IsFreezeTask() ||
                    (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
                    continue;
                }
                frame->AddChara(chara, inverse);
            }
            RecordGimmicks(frame, inverse);
            frame->SetBullets();
            mFrameNo = (mFrameNo + 1) % FRAME_MAX;
            mFrames[mFrameNo].mCharaNum = 0;
            mFrames[mFrameNo].mGimmickNum = 0;
            if (mFrameNum < FRAME_MAX) {
                mFrameNum++;
            }
        }
        mIsRecord = !mIsRecord;
    }
    mFrame++;
    if (mIsPause == 0) {
        FreeEffectEntries();
        FreeBulletEntries();
        mPauseFrame = mFrame;
    }
}

void ReplayFrame::AddChara(CharaTask* chara, const atn::Matrix3x4& inverse) {
    if (mCharaNum < 15 && chara->IsQueriedTask()) {
        atn::Model* model = chara->GetModel();
        ReplayChara& entry = mCharas[mCharaNum];
        entry.mChara = chara;
        entry.mLodNo = model->GetLodNo();
        entry.mArmsNo = chara->mArmsNo;
        entry.mMotionNum = model->GetActiveSetNum();
        entry.mMatrix = inverse * model->GetMatrix();
        entry.SetMotions(*model);
        atn::MotionBuffer* buffer = &model->mMotionBuffers[0];
        const atn::MotionBuffer& reference = buffer[model->GetNodeNoByName("reference", 0)];
        entry.mReference = reference.mTranslation;
        entry.mFlags = reference.mFlags;
        entry.mAngle = FloatToHalf(
            atn::NormalizeAngle(atn::GetRotationFromDirection(chara->GetAimDirection()).y - chara->GetRotation().y));
        entry.mIsTwist = chara->IsHidingAtSide();
        mCharaNum++;
    }
}

void ReplayBuffer::FreeEffectEntries() {
    atn::static_vector<EffectEntry*, EFFECT_MAX> list;
    for (EffectEntry** it = mEffectList.begin(); it != mEffectList.end();) {
        EffectEntry* entry = *it;
        switch (entry->mParam.mType) {
        case atn::EffectManagerCallback::Param::TYPE_PLAY:
            if (entry->mParam.mEff->GetEndFrame() != 0 &&
                entry->mFrame + entry->mParam.mEff->GetEndFrame() < mFrame - FRAME_MAX * 2) {
                entry->mFrame = -1;
                mEffectList.erase(it);
                continue;
            }
            list.push_back(entry);
            break;
        case atn::EffectManagerCallback::Param::TYPE_STOP:
            if (entry->mFrame < mFrame - FRAME_MAX * 2) {
                int isUnused = 1;
                for (EffectEntry** target = list.begin(); target != list.end();) {
                    EffectEntry* other = *target;
                    if (other->mFrame < 0) {  // BUG: would never end, target does not move on
                        continue;
                    }
                    int isSame;
                    if (entry->mParam.mEff != 0) {
                        isSame = other->mParam.mEff == entry->mParam.mEff;
                    } else if (entry->mParam.mInfoId != 0) {
                        isSame = other->mParam.mInfoId == entry->mParam.mInfoId;
                    } else if (entry->mParam.mNumber != 0) {
                        isSame = other->mParam.mNumber == entry->mParam.mNumber;
                    } else {
                        isSame = other->mParam.mKey == entry->mParam.mKey &&
                                 (other->mParam.mGroup == entry->mParam.mGroup ||
                                  entry->mParam.mGroup == atn::eff::GROUP_ANY);
                    }
                    if (isSame) {
                        isUnused = 0;
                        if (entry->mParam.mStop == 0 ||
                            other->mFrame + other->mParam.mEff->GetEndFrame(entry->mFrame - other->mFrame) <
                                mFrame - FRAME_MAX * 2) {
                            list.erase(target);
                            other->mFrame = -1;
                            continue;
                        }
                    }
                    ++target;
                }
                if (isUnused) {
                    entry->mFrame = -1;
                }
            }
            break;
        }
        ++it;
    }
    mEffectStart = mFrame;
    for (EffectEntry** it = mEffectList.begin(); it != mEffectList.end();) {
        EffectEntry* entry = *it;
        if (entry->mFrame < 0) {
            mEffectList.erase(it);
            continue;
        }
        if (entry->mParam.mType == atn::EffectManagerCallback::Param::TYPE_PLAY) {
            if (entry->mParam.mEff->GetEndFrame() == 0) {
                mEffectStart = MIN(MAX(entry->mFrame, mFrame - 60), mEffectStart);
            } else {
                mEffectStart = MIN(entry->mFrame, mEffectStart);
            }
        }
        ++it;
    }
    if (mFrame - mEffectStart > 300) {
        mEffectStart = mFrame - 300;
    }
}

void ReplayBuffer::RecordGimmicks(ReplayFrame* frame, const atn::Matrix3x4& inverse) {
    for (GimmickCommon* gimmick = GimmickManager::Order()->GetHead(); gimmick != 0;
         gimmick = gimmick->GetNext()) {
        if (frame->mGimmickNum >= 60) {
            return;
        }
        atn::Model* model = gimmick->GetCurrentModel();
        if (model != 0 && gimmick->GetVisible() != 0) {
            ReplayGimmick& entry = frame->mGimmicks[frame->mGimmickNum];
            entry.mGimmick = gimmick;
            entry.mModel = model;
            frame->mGimmickNum++;
            entry.mMatrix = inverse * model->GetMatrix();
            entry.SetMotions(*model);
        }
    }
}

void ReplayGimmick::SetMotions(const atn::Model& model) {
    for (int i = 0; i < 1; i++) {
        const atn::Model::MotionSet& set = model.mMotionSets[i];
        mMotions[i].mMotionNo = set.mMotionNo;
        mMotions[i].mMotion = set.mMotion;
        mMotions[i].mFrame = FloatToHalf(set.mFrame);
        mMotions[i].mSpeed = FloatToHalf(set.mSpeed);
        mMotions[i].mLoop = set.mLoop;
        mMotions[i].mBlend = FloatToByte(set.mBlend);
        mMotions[i].mBlendSpeed = FloatToByte(set.mBlendSpeed);
        mMotions[i].mBlendMax = FloatToByte(set.mBlendMax);
        mMotions[i].mWeight = FloatToByte(set.mWeight);
        mMotions[i].mPrevMotion = set.mPrevMotion;
        mMotions[i].mPrevFrame = FloatToHalf(set.mPrevFrame);
        mMotions[i].mPrevBlend = FloatToByte(set.mPrevBlend);
    }
}

// The next two are inlined in ReplayBuffer::ShowFrame, their names are descriptive.
inline void ReplayBuffer::PlayEffects(int frame) {
    int time = mPauseFrame + frame;
    atn::EffectManager::instance_->SetDisableCallback(1);
    for (unsigned int i = 0; i < mEffectList.size(); i++) {
        const EffectEntry* entry = mEffectList[i];
        if (entry->mFrame == time) {
            atn::EffectManager::instance_->PlayParam(entry->mParam);
        }
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->SetEffectId(0);
    atn::EffectManager::instance_->SetDisableCallback(0);
}

inline void ReplayBuffer::PlayBullets(int frame) {
    int time = mPauseFrame + frame;
    mIsReplayBullet = 1;
    for (unsigned int i = 0; i < mBulletList.size(); i++) {
        const BulletEntry* entry = mBulletList[i];
        if (entry->mFrame == time) {
            const ReplayBulletCommand& command = entry->mCommand;
            switch (command.mType) {
            case ReplayBulletCommand::TYPE_FIRE:
                if (command.mOwner != 0) {
                    command.mBullet->Shoot(command.mParam, command.mPosition, command.mDirection,
                                           command.mOwner, -1, 0, -1.0f);
                } else if (command.mOwnerEffect != 0) {
                    command.mBullet->ShootFromEffect(command.mParam, command.mPosition, command.mDirection,
                                                     command.mOwnerEffect, -1, 0, -1.0f);
                }
                break;
            case ReplayBulletCommand::TYPE_END:
                command.mBullet->End(1, 0);
                break;
            case ReplayBulletCommand::TYPE_FIRE_HOMING:
                command.mBullet->PlayBulletEffect(command.mParam);
                break;
            case ReplayBulletCommand::TYPE_END_HOMING:
                command.mBullet->StopBulletEffect();
                break;
            }
        }
    }
    mIsReplayBullet = 0;
}

void ReplayBuffer::ShowFrame(int frame, int chara, int effect) {
    if (effect != 0) {
        PlayEffects(frame);
        PlayBullets(frame);
        PlayHomingBullets(frame);
    }
    if (chara != 0) {
        SetFrameModels(frame);
    }
    if (effect != 0) {
        BattleTask::instance_->MoveBullets();
    }
}

void ReplayBuffer::SetFrameModels(int frame) {
    int isEven = frame % 2 == 0;
    int offset = frame / 2;
    offset = MIN(-1, MAX(offset, 1 - mFrameNum));
    int index = mFrameNo + offset;
    if (index < 0) {
        index += FRAME_MAX;
    }
    // offset is never 0 here.
    if (!isEven || offset == 0) {
        ReplayFrame& current = mFrames[index];
        for (int i = 0; i < current.mCharaNum; i++) {
            ReplayChara& entry = current.mCharas[i];
            atn::Model& model = *entry.mChara->GetModel();
            model.SetLodNo(entry.mLodNo);
            model.SetActiveSetNum(entry.mMotionNum);
            SetRecordedPose(&model, entry.mMotions, 4,
                            static_cast<atn::Matrix3x4>(entry.mMatrix).GetPreMultiplied(current.mMatrix), ReplayBlend(),
                            HalfToFloat(entry.mAngle), &entry);
            float squareDistance =
                (atn::RenderManager::instance_->GetCamera().GetPosition() - model.GetMatrix().GetTranslation())
                    .GetSquareLength();
            if (entry.mArmsNo >= 0) {
                entry.mChara->ChangeArms(entry.mArmsNo, 1, 0);
            } else {
                entry.mChara->RemoveArms(1);
            }
            entry.mChara->UpdateEquipModels(squareDistance);
        }
        for (int i = 0; i < current.mGimmickNum; i++) {
            const ReplayGimmick& entry = current.mGimmicks[i];
            atn::Model* model = entry.mModel;
            SetRecordedPose(model, entry.mMotions, 1, current.mMatrix * entry.mMatrix, ReplayBlend(), 0.0f, 0);
        }
    } else {
        ReplayFrame& current = mFrames[index];
        const ReplayFrame& next = mFrames[(index + 1) % FRAME_MAX];
        for (int i = 0; i < current.mCharaNum; i++) {
            ReplayChara& entry = current.mCharas[i];
            CharaTask* chara = entry.mChara;
            atn::Model& model = *chara->GetModel();
            const ReplayChara* nextEntry = 0;
            for (int j = 0; j < next.mCharaNum; j++) {
                const ReplayChara* other = &next.mCharas[j];
                if (other->mChara == chara) {
                    nextEntry = other;
                    break;
                }
            }
            atn::Matrix3x4 matrix = current.mMatrix * entry.mMatrix;
            float angle = HalfToFloat(entry.mAngle);
            ReplayBlend blend;
            if (nextEntry != 0) {
                matrix += next.mMatrix * nextEntry->mMatrix;
                matrix *= 0.5f;
                angle = atn::NormalizeAngle(0.5f * (HalfToFloat(nextEntry->mAngle) - angle) + angle);
                blend.mIsSet = 1;
                for (int j = 0; j < 4; j++) {
                    blend.mFrame[j] = HalfToFloat(entry.mMotions[j].mFrame);
                    blend.mBlend[j] = ByteToFloat(entry.mMotions[j].mBlend);
                    if (entry.mMotions[j].mMotion == nextEntry->mMotions[j].mMotion) {
                        blend.mFrame[j] += HalfToFloat(nextEntry->mMotions[j].mFrame);
                        blend.mBlend[j] += ByteToFloat(nextEntry->mMotions[j].mBlend);
                        blend.mFrame[j] *= 0.5f;
                        blend.mBlend[j] *= 0.5f;
                    }
                }
            }
            model.SetLodNo(entry.mLodNo);
            model.SetActiveSetNum(entry.mMotionNum);
            SetRecordedPose(&model, entry.mMotions, 4, matrix, blend, angle, &entry);
            float squareDistance =
                (atn::RenderManager::instance_->GetCamera().GetPosition() - model.GetMatrix().GetTranslation())
                    .GetSquareLength();
            if (entry.mArmsNo >= 0) {
                entry.mChara->ChangeArms(entry.mArmsNo, 1, 0);
            } else {
                entry.mChara->RemoveArms(1);
            }
            entry.mChara->UpdateEquipModels(squareDistance);
        }
        for (int i = 0; i < current.mGimmickNum; i++) {
            const ReplayGimmick& entry = current.mGimmicks[i];
            const ReplayGimmick* nextEntry = 0;
            atn::Model* model = entry.mModel;
            for (int j = 0; j < next.mGimmickNum; j++) {
                const ReplayGimmick* other = &next.mGimmicks[j];
                if (other->mModel == model) {
                    nextEntry = other;
                    break;
                }
            }
            atn::Matrix3x4 matrix = current.mMatrix * entry.mMatrix;
            ReplayBlend blend;
            if (nextEntry != 0) {
                matrix += next.mMatrix * nextEntry->mMatrix;
                matrix *= 0.5f;
                blend.mIsSet = 1;
                for (int j = 0; j < 1; j++) {
                    blend.mFrame[j] = HalfToFloat(entry.mMotions[j].mFrame);
                    blend.mBlend[j] = ByteToFloat(entry.mMotions[j].mBlend);
                    if (entry.mMotions[j].mMotion == nextEntry->mMotions[j].mMotion) {
                        blend.mFrame[j] += HalfToFloat(nextEntry->mMotions[j].mFrame);
                        blend.mBlend[j] += ByteToFloat(nextEntry->mMotions[j].mBlend);
                        blend.mFrame[j] *= 0.5f;
                        blend.mBlend[j] *= 0.5f;
                    }
                }
            }
            SetRecordedPose(model, entry.mMotions, 1, matrix, blend, 0.0f, 0);
        }
    }
}

void ReplayBuffer::PlayHomingBullets(int frame) {
    int isEven = frame % 2 == 0;
    int offset = frame / 2;
    offset = MIN(-1, MAX(offset, 1 - mFrameNum));
    int index = mFrameNo + offset;
    if (index < 0) {
        index += FRAME_MAX;
    }
    if (!isEven || offset >= -1) {
        const ReplayFrame& current = mFrames[index];
        for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
            const ReplayBullet& entry = current.mBullets[i];
            atn::Matrix3x4 matrix = atn::TransMatrix(entry.mPosition);
            matrix.Rotate(entry.mRotation);
            BattleTask::instance_->GetHomingBullet(i).Move(&matrix);
        }
    } else {
        const ReplayFrame& current = mFrames[index];
        const ReplayFrame& next = mFrames[(index + 1) % FRAME_MAX];
        for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
            const ReplayBullet& entry = current.mBullets[i];
            const ReplayBullet& nextEntry = next.mBullets[i];
            atn::Matrix3x4 matrix = atn::TransMatrix(entry.mPosition);
            matrix.Rotate(entry.mRotation);
            atn::Matrix3x4 nextMatrix = atn::TransMatrix(nextEntry.mPosition);
            nextMatrix.Rotate(nextEntry.mRotation);
            atn::Matrix3x4 middle = matrix + nextMatrix;
            middle *= 0.5f;
            BattleTask::instance_->GetHomingBullet(i).Move(&middle);
        }
    }
}

void ReplayBuffer::DrawFrame(int frame) {
    int offset = frame / 2;
    offset = MIN(-1, MAX(offset, 1 - mFrameNum));
    int index = mFrameNo + offset;
    if (index < 0) {
        index += FRAME_MAX;
    }
    const ReplayFrame* current = mIsCurrent != 0 ? &mCurrent : &mFrames[index];
    for (int i = 0; i < current->mCharaNum; i++) {
        current->mCharas[i].mChara->DrawRegister();
    }
    for (int i = 0; i < current->mGimmickNum; i++) {
        current->mGimmicks[i].mModel->DrawRegister();
    }
}

void ReplayBuffer::OnEffect(const atn::EffectManagerCallback::Param& param) {
    if (mIsDisable != 0) {
        return;
    }
    if (param.mKind == atn::eff::NB_EMIT::KIND_BULLET || param.mKind == atn::eff::NB_EMIT::KIND_EVENT ||
        param.mKind == atn::eff::NB_EMIT::KIND_SKILL || param.mKind == atn::eff::NB_EMIT::KIND_GIMMICK) {
        return;
    }
    EffectEntry* entry = 0;
    for (int i = 0; i < EFFECT_MAX; i++) {
        int index = (mEffectNo + i) % EFFECT_MAX;
        if (mEffects[index].mFrame < 0) {
            entry = &mEffects[index];
            mEffectNo = (index + 1) % EFFECT_MAX;
            break;
        }
    }
    if (entry != 0) {
        entry->mFrame = mFrame;
        entry->mParam = param;
        mEffectList.push_back(entry);
    } else {
        atn::ErrorMessage::instance_->AddError("[Replay] eff buffer over!");
    }
}

void ReplayBuffer::RecordCurrent(int charaOnly) {
    mCurrent.mCharaNum = 0;
    mCurrent.mGimmickNum = 0;
    mCurrent.mMatrix = atn::TransMatrix(PlayerManager::instance_->GetCharaTop()->GetPosition());
    atn::Matrix3x4 inverse = atn::GetInverse(mCurrent.mMatrix);
    mCurrent.AddChara(PlayerManager::instance_->GetCharaTop(), inverse);
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsFreezeTask() || (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
            continue;
        }
        mCurrent.AddChara(chara, inverse);
    }
    for (EnemyTask* chara = EnemyManager::instance_->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsFreezeTask() || (chara->IsEnemy() && chara->IsFrozenOrPaused())) {
            continue;
        }
        mCurrent.AddChara(chara, inverse);
    }
    if (charaOnly == 0) {
        RecordGimmicks(&mCurrent, inverse);
        mCurrent.SetBullets();
    }
}

void ReplayBuffer::RestoreCurrent(int charaOnly) {
    ReplayFrame& frame = mCurrent;
    for (int i = 0; i < frame.mCharaNum; i++) {
        ReplayChara& entry = frame.mCharas[i];
        SetCharaPose(entry, frame.mMatrix);
    }
    if (charaOnly == 0) {
        for (int i = 0; i < frame.mGimmickNum; i++) {
            const ReplayGimmick& entry = frame.mGimmicks[i];
            atn::Model* model = entry.mModel;
            SetRecordedPose(model, entry.mMotions, 1, frame.mMatrix * entry.mMatrix, ReplayBlend(), 0.0f, 0);
        }
        for (int i = 0; i < BattleTask::HOMING_BULLET_MAX; i++) {
            const ReplayBullet& entry = frame.mBullets[i];
            atn::Matrix3x4 matrix = atn::TransMatrix(entry.mPosition);
            matrix.Rotate(entry.mRotation);
            BattleTask::instance_->GetHomingBullet(i).Move(&matrix);
        }
    }
}

void ReplayBuffer::StartReplay(int frame) {
    mIsCurrent = 0;
    SetFrameModels(frame);
    int end = mPauseFrame + frame;
    atn::EffectManager::instance_->SetDisableCallback(1);
    for (unsigned int i = 0; i < mEffectList.size(); i++) {
        const EffectEntry* entry = mEffectList[i];
        if (entry->mFrame < mEffectStart) {
            atn::EffectManager::instance_->PlayParam(entry->mParam);
        }
    }
    for (int time = mEffectStart; time < end; time++) {
        for (unsigned int i = 0; i < mEffectList.size(); i++) {
            const EffectEntry* entry = mEffectList[i];
            if (entry->mFrame == time) {
                atn::EffectManager::instance_->PlayParam(entry->mParam);
            }
        }
        atn::EffectManager::instance_->UpdateEff();
        atn::EffectManager::instance_->RemoveEndedAndCount();
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->SetEffectId(0);
    atn::EffectManager::instance_->SetDisableCallback(0);
    mIsReplayBullet = 1;
    for (int time = mBulletStart; time < end; time++) {
        for (unsigned int i = 0; i < mBulletList.size(); i++) {
            const BulletEntry* entry = mBulletList[i];
            if (entry->mFrame == time) {
                const ReplayBulletCommand& command = entry->mCommand;
                switch (command.mType) {
                case ReplayBulletCommand::TYPE_FIRE:
                    if (command.mOwner != 0) {
                        command.mBullet->Shoot(command.mParam, command.mPosition, command.mDirection,
                                               command.mOwner, -1, 0, -1.0f);
                    } else if (command.mOwnerEffect != 0) {
                        command.mBullet->ShootFromEffect(command.mParam, command.mPosition, command.mDirection,
                                                         command.mOwnerEffect, -1, 0, -1.0f);
                    }
                    break;
                case ReplayBulletCommand::TYPE_END:
                    command.mBullet->End(1, 0);
                    break;
                case ReplayBulletCommand::TYPE_FIRE_HOMING:
                    command.mBullet->PlayBulletEffect(command.mParam);
                    break;
                case ReplayBulletCommand::TYPE_END_HOMING:
                    command.mBullet->StopBulletEffect();
                    break;
                }
            }
        }
        BattleTask::instance_->MoveBullets();
    }
    mIsReplayBullet = 0;
}

void ReplayBuffer::EndReplay() {
    mIsCurrent = 1;
    int end = mFrame + 1;
    RestoreCurrent(0);
    atn::EffectManager::instance_->SetDisableCallback(1);
    for (int time = mPauseFrame + 1; time < end; time++) {
        for (unsigned int i = 0; i < mEffectList.size(); i++) {
            const EffectEntry* entry = mEffectList[i];
            if (entry->mFrame == time) {
                atn::EffectManager::instance_->PlayParam(entry->mParam);
            }
        }
        atn::EffectManager::instance_->UpdateEff();
        atn::EffectManager::instance_->RemoveEndedAndCount();
    }
    atn::eff::nbEffGroup(0, 0);
    atn::EffectManager::instance_->SetEffectId(0);
    atn::EffectManager::instance_->SetDisableCallback(0);
    mIsReplayBullet = 1;
    for (int time = mPauseFrame + 1; time < end; time++) {
        for (unsigned int i = 0; i < mBulletList.size(); i++) {
            const BulletEntry* entry = mBulletList[i];
            if (entry->mFrame == time) {
                const ReplayBulletCommand& command = entry->mCommand;
                switch (command.mType) {
                case ReplayBulletCommand::TYPE_FIRE:
                    if (command.mOwner != 0) {
                        command.mBullet->Shoot(command.mParam, command.mPosition, command.mDirection,
                                               command.mOwner, -1, 0, -1.0f);
                    } else if (command.mOwnerEffect != 0) {
                        command.mBullet->ShootFromEffect(command.mParam, command.mPosition, command.mDirection,
                                                         command.mOwnerEffect, -1, 0, -1.0f);
                    }
                    break;
                case ReplayBulletCommand::TYPE_END:
                    command.mBullet->End(1, 0);
                    break;
                case ReplayBulletCommand::TYPE_FIRE_HOMING:
                    command.mBullet->PlayBulletEffect(command.mParam);
                    break;
                case ReplayBulletCommand::TYPE_END_HOMING:
                    command.mBullet->StopBulletEffect();
                    break;
                }
            }
        }
        BattleTask::instance_->MoveBullets();
    }
    mIsReplayBullet = 0;
}

void ReplayBuffer::AddBulletCommand(const ReplayBulletCommand& command) {
    if (mIsReplayBullet != 0 || mIsDisable != 0) {
        return;
    }
    BulletEntry* entry = 0;
    for (int i = 0; i < BULLET_MAX; i++) {
        int index = (mBulletNo + i) % BULLET_MAX;
        if (mBullets[index].mFrame < 0) {
            entry = &mBullets[index];
            mBulletNo = (index + 1) % BULLET_MAX;
            break;
        }
    }
    if (entry != 0) {
        entry->mFrame = mFrame;
        entry->mCommand = command;
        mBulletList.push_back(entry);
    }
}

void ReplayBuffer::FreeBulletEntries() {
    atn::static_vector<BulletEntry*, BULLET_MAX> list;
    for (BulletEntry** it = mBulletList.begin(); it != mBulletList.end(); ++it) {
        BulletEntry* entry = *it;
        switch (entry->mCommand.mType) {
        case ReplayBulletCommand::TYPE_FIRE:
        case ReplayBulletCommand::TYPE_FIRE_HOMING:
            list.push_back(entry);
            break;
        case ReplayBulletCommand::TYPE_END:
        case ReplayBulletCommand::TYPE_END_HOMING:
            if (entry->mFrame < mFrame - FRAME_MAX * 2) {
                if (list.empty()) {
                    entry->mFrame = -1;
                } else {
                    BulletEntry** target = list.begin();
                    while (target != list.end()) {
                        BulletEntry* other = *target;
                        if (other->mFrame < 0) {  // BUG: would never end, target does not move on
                            continue;
                        }
                        if (entry->mCommand.mBullet == other->mCommand.mBullet) {
                            list.erase(target);
                            entry->mFrame = -1;
                            other->mFrame = -1;
                            break;
                        }
                        ++target;
                    }
                }
            }
            break;
        }
    }
    mBulletStart = mFrame;
    for (BulletEntry** it = mBulletList.begin(); it != mBulletList.end();) {
        const BulletEntry* entry = *it;
        if (entry->mFrame < 0) {
            mBulletList.erase(it);
            continue;
        }
        if (entry->mCommand.mType == ReplayBulletCommand::TYPE_FIRE ||
            entry->mCommand.mType == ReplayBulletCommand::TYPE_FIRE_HOMING) {
            mBulletStart = MIN(entry->mFrame, mBulletStart);
        }
        ++it;
    }
}

void ReplayBuffer::SetPause(int pause) {
    mIsPause = pause;
    if (pause != 0) {
        mPauseFrame = mFrame;
    } else {
        mFrameNum = 0;
    }
}

void ReplayBuffer::SetDisable(int disable) {
    mIsDisable = disable;
}

int ReplayBuffer::IsFull() {
    return mFrameNum == FRAME_MAX;
}

void ReplayBuffer::ClearFrames() {
    mFrameNum = 0;
}

// Inlined in the next function, the name is descriptive.
inline void ReplayBuffer::EraseEffect(const atn::EffFile* file) {
    for (EffectEntry** it = mEffectList.begin(); it != mEffectList.end();) {
        if ((*it)->mParam.mEff == file) {
            // BUG: mFrame stays, so the place in mEffects is never free again.
            mEffectList.erase(it);
            continue;
        }
        ++it;
    }
}

void ReplayBuffer::RemoveEffects(const atn::EfpFile& efp) {
    const atn::EfpCore* data = efp.GetCore();
    if (data != 0) {
        for (unsigned int i = 0; i < data->mEntries.size(); i++) {
            const atn::EfpCore::Entry& entry = data->mEntries[i];
            EraseEffect(&entry.mFile);
        }
    }
}
