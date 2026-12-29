#include "CopyRobotTask.h"

#include <math.h>
#include <string.h>

#include "Config.h"
#include "Inventory.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "db/CharaParam.h"
#include "db/MapTable.h"
#include "gs/NpcSetPoint.h"
#include "std/basic_string.h"

static const atn::Vector3 sForward(0.0f, 0.0f, 1.0f);  // 0x807C7CA0, name descriptive: direction z
static const atn::Vector3 sMirrorPosition(0.0f, 0.0f, 26.81f);  // 0x807C7CAC, name descriptive

static inline int ResolveCharaId(int charaId) {
    if (charaId >= db::CHARA_ID_FALSE_FRIEND_FIRST && charaId <= db::CHARA_ID_FALSE_FRIEND_LAST) {
        return db::GetCharaIdFromPlayerType(Inventory::instance_->GetPlayerOrder(charaId % 10));
    }
    switch (charaId) {
    case db::CHARA_ID_FALSE_ELZA:
        return db::CHARA_ID_ELZA;
    case db::CHARA_ID_FALSE_QUARK:
        return db::CHARA_ID_QUARK;
    case db::CHARA_ID_FALSE_MANAMIA:
        return db::CHARA_ID_MANAMIA;
    case db::CHARA_ID_FALSE_YURIS:
        return db::CHARA_ID_YURIS;
    case db::CHARA_ID_YURIS_2:
        return db::CHARA_ID_YURIS;
    case db::CHARA_ID_MANAMIA_2:
        return db::CHARA_ID_MANAMIA;
    case db::CHARA_ID_JACKAL_2:
        return db::CHARA_ID_JACKAL;
    }
    return charaId;
}

CopyRobotTask::CopyRobotTask(atn::Task* parent, const gs::NpcSetPoint* point)
    : EnemyTask(parent, ResolveCharaId(point->mCharaId)),
      mCopyMode(COPY_CHARA),
      mCopyChara(0),
      mDoppelGanger(0),
      mExtraMotionSet(db::GetMotionIdFromMotionName) {
    mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
    mBu016Efp.LoadRequest("/effect/ef_bu016.efp");
    mBu017Efp.LoadRequest("/effect/ef_bu017.efp");
    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(point->mCharaId);
    std::string path("/database/chara/motion/");
    path += table->mMotionName;
    atn::FileChangeExtension(path, "mchr");
    mExtraMotionSet.LoadRequest(path.c_str());
}

CopyRobotTask::~CopyRobotTask() {}

bool CopyRobotTask::Query() {
    bool ready = true;
    if (IsLoading() || mExtraMotionSet.IsLoading() || mBu016Efp.IsLoading() || mBu017Efp.IsLoading()) {
        ready = false;
    }
    if (ready) {
        mExtraMotionSet.LoadMotion(mModel);
        return true;
    }
    return false;
}

void CopyRobotTask::Execute() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres.clear();
    }
    if (mAIData.mBattleMode == 0) {
        Update();
        return;
    }
    UpdateStatus();
    switch (mCopyMode) {
    case COPY_CHARA:
        if (mCopyChara != 0) {
            if (mCopyChara->mArmsNo != mArmsNo) {
                ChangeArms(mCopyChara->mArmsNo, 0, 0);
            }
            mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
            mModel.CopyMatrix(*mCopyChara->GetModel());
            mPosition = mCopyChara->GetPosition();
            mRotation = mCopyChara->GetRotation();
            mModel.SetMotion(0, mCopyChara->GetModel()->GetMotionNo(0), 0.0f, 1, 0, 0.1f, 1);
            memcpy(mModel.GetMotionBuffers(), mCopyChara->GetModel()->GetMotionBuffers(),
                   mModel.GetChunk()->mNodeCount * sizeof(atn::MotionBuffer));
            mModel.CalcMatrixStack(0);
            UpdateEquipModels((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength());
            UpdateCollision();
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            UpdateDamageSphere();
        }
        break;
    case COPY_MIRROR:
        if (mDoppelGanger != 0) {
            if (mArmsNo == 1) {
                ChangeArms(0, 0, 0);
            }
            mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
            atn::Model* model = mDoppelGanger->GetModel();
            int count = model->GetActiveSetNum();
            mModel.SetActiveSetNum(count);
            for (int i = 0; i < count; i++) {
                mModel.SetMotionWeight(i, model->GetMotionWeight(i));
                mModel.SetMotionSpeed(i, model->GetMotionSpeed(i));
                mModel.SetMotionFrame(i, model->GetMotionFrame(i));
                mModel.SetMotion(i, model->GetMotionNo(i), 1.0f, model->IsMotionLoop(i), 0, 0.1f, 1);
            }
            mPosition = mDoppelGanger->GetPosition();
            mPosition.z = 2.0f * sMirrorPosition.z - mPosition.z;
            atn::Vector3 dir(0.0f, 0.0f, 1.0f);
            dir.Transform(atn::RotMatrixY(mDoppelGanger->GetRotation().y));
            float angle = (float)acos(-1.0f * dir.Dot(sForward));
            if (dir.x < 0.0f) {
                angle *= -1.0f;
            }
            atn::Matrix3x4 rot = atn::RotMatrixY(angle);
            dir = atn::Vector3(0.0f, 0.0f, 1.0f) * rot;
            mRotation = atn::GetRotationFromDirection(dir);
            Update();
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        break;
    case COPY_DOPPEL_GANGER:
    case COPY_DOPPEL_GANGER_NO_EFFECT:
        if (mDoppelGanger != 0) {
            if (mArmsNo == 1) {
                ChangeArms(0, 0, 0);
            }
            mCharaFlags |= CHARA_FLAG_UNTARGETABLE;
            atn::Model* model = mDoppelGanger->GetModel();
            int count = model->GetActiveSetNum();
            mModel.SetActiveSetNum(count);
            for (int i = 0; i < count; i++) {
                mModel.SetMotionWeight(i, model->GetMotionWeight(i));
                mModel.SetMotionSpeed(i, model->GetMotionSpeed(i));
                mModel.SetMotionFrame(i, model->GetMotionFrame(i));
                mModel.SetMotion(i, model->GetMotionNo(i), 0.0f, model->IsMotionLoop(i), 0, 0.1f, 1);
            }
            mPosition = mDoppelGanger->GetPosition();
            mRotation = mDoppelGanger->GetRotation();
            Update();
            mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        break;
    }
}

void CopyRobotTask::Draw() {
    DrawRegister();
    if (Config::instance_->mDrawCharaColli != 0) {
        atn::DrawHelper::instance_->DrawFan(mPosition.x, mPosition.y + 3.0f, mPosition.z, mRotation.y, 0.0f, 12.0f,
                                            (float)(M_PI / 2), 20, 0xFFFF0000);
    }
}

void CopyRobotTask::Damaged(AttackInfo& info, int unused) {}

void CopyRobotTask::SetCopyMode(int mode) {
    if (mode == mCopyMode) {
        return;
    }
    mCopyMode = mode;
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::EffectManager::instance_->GroupClear(this, 100, 1);
    if (mCopyMode == COPY_MIRROR || mCopyMode == COPY_DOPPEL_GANGER) {
        atn::eff::nbEffGroup(this, 100);
        atn::EffectManager::instance_->PlayEfp(mBu016Efp, &mModel, 1.0f);
        if (mCopyMode == COPY_MIRROR) {
            atn::EffectManager::instance_->GroupSetFlag(this, 100, atn::eff::NB_EMIT::FLAG_REFLECT_ONLY);
            atn::EffectManager::instance_->GroupSetFlag(this, 100, atn::eff::NB_EMIT::FLAG_REFLECT);
        }
    }
    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
}
