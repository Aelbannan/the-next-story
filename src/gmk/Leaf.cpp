#include "gmk/Leaf.h"
#include "CharaTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "FriendManager.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelInstance.h"
#include "atn/StringUtil.h"
#include "atn/Vector2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace gmk {

Leaf* Leaf::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Leaf(parent, id, no);
    }
    return 0;
}

Leaf::~Leaf() {
    for (unsigned int i = 0; i < mPieces.size(); i++) {
        if (mPieces[i].mInstance != 0) {
            delete mPieces[i].mInstance;
        }
    }
}

bool Leaf::Query() {
    if (CheckCommonState() == 0) {
        for (int i = 0; i < mNumLeaf; i++) {
            if (mPieces[i].mInstance->mEntry->IsLoading()) {
                return false;
            }
        }
        InitPieces();
        return true;
    }
    return false;
}

inline void Leaf::UpdateInstance(int index) {
    mPieces[index].mInstance->UpdateLod();
    atn::Matrix3x4 rotation = atn::EulerMatrix(mPieces[index].mRotation);
    atn::Matrix3x4 scale = atn::ScaleMatrix(atn::Vector3(2.0f, 2.0f, 2.0f));
    atn::Matrix3x4 world = rotation * scale;
    world.SetTranslation(mPosition.x + mPieces[index].mOffset.x, mPosition.y + mPieces[index].mOffset.y,
                         mPosition.z + mPieces[index].mOffset.z);
    mPieces[index].mInstance->SetMatrix(world);
}

void Leaf::Execute() {
    switch (mLeafState) {
    case 0:
        InitPieces();
        break;
    case 1: {
        typedef void (Leaf::*TypeFunc)();
        static const TypeFunc sTypeFuncs[3] = {
            &Leaf::UpdateWind,
            &Leaf::UpdateFalling,
            &Leaf::UpdateChara,
        };
        if (0 <= mType && mType < 3) {
            (this->*sTypeFuncs[mType])();
        }
        float vel = mCurrentWindVel - 0.03f;
        mCurrentWindVel = vel < mWindVel ? mWindVel : vel;
        break;
    }
    default:
        break;
    }

    for (int i = 0; i < mNumLeaf; i++) {
        static int sEnableUpdate = 1;  // 0x8087DF58, name descriptive: switch of UpdateInstance, always 1
        if (sEnableUpdate) {
            UpdateInstance(i);
        }
    }
}

void Leaf::Draw() {
    for (int i = 0; i < mNumLeaf; i++) {
        if (Config::instance_->mDrawMap) {
            atn::ModelInstance* inst = mPieces[i].mInstance;
            if (mVisible) {
                inst->mScene = 0;
                inst->AddRender(1);
            }
        }
    }
}

void Leaf::InitPieces() {
    atn::Matrix3x4 mtx;
    mtx.SetIdentity();
    mtx.Rotate(mRotation);
    mWindDir.Transform(mtx);

    int i;
    for (i = 0; i < mNumLeaf; i++) {
        float angle = atn::math::DegreeToRadian((float)(rand() % 361));
        mPieces[i].mOffset = atn::Vector3(
            atn::math::Cos(angle) * (mSize * RANDOM_RATE()),
            (float)(rand() % (int)mSize) - mSize / 2.0f,
            atn::math::Sin(angle) * (mSize * RANDOM_RATE()));
        mPieces[i].mRotation = atn::Vector3(0.0f, 0.0f, 0.0f);
        mPieces[i].mBlowDirX = 0.0f;
        mPieces[i].mBlowDirZ = 0.0f;
        mPieces[i].mBlowSpeed = 0.0f;
    }

    if (mType != TYPE_CHARA) {
        for (i = 0; i < mNumLeaf; i++) {
            float angle = atn::math::DegreeToRadian((float)(rand() % 361));
            mPieces[i].mOffset.x =
                atn::math::Cos(angle) * (mSize * RANDOM_RATE()) +
                mWindDir.x * (mFlowLength * RANDOM_RATE());
            mPieces[i].mOffset.y = mWindDir.y * (mFlowLength * RANDOM_RATE());
            mPieces[i].mOffset.z =
                atn::math::Sin(angle) * (mSize * RANDOM_RATE()) +
                mWindDir.z * (mFlowLength * RANDOM_RATE());
        }
    }

    mLeafState = 1;
}

void Leaf::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    char modelName[256];
    memset(modelName, 0, sizeof(modelName));
    int i;

    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "MODEL_INSTANCE") == 0) {
            char* name = csv.GetNextCell();
            memcpy(modelName, name, strlen(name) + 1);
        } else if (strcmp(token, "PARAM") == 0) {
            mType = atoi(csv.GetNextCell());
            mNumLeaf = atoi(csv.GetNextCell());
            mWindVel = mCurrentWindVel = atn::atof(csv.GetNextCell());
            if (mType == TYPE_FALLING) {
                mWindVel = mCurrentWindVel = 2.0f;
            }
            mFlowLength = atn::atof(csv.GetNextCell());
            mSize = atn::atof(csv.GetNextCell());
            mSize = mSize > 0.1f ? mSize : 0.1f;
        }
    } while (csv.NextLine());

    mPieces.Create(mNumLeaf);
    for (i = 0; i < mNumLeaf; i++) {
        mPieces[i].mInstance =
            new (MEMORY_TAG_12, "", "", 0) atn::ModelInstance(atn::ModelInstanceEntry::GetEntry(modelName));
    }
}

void Leaf::UpdateWind() {
    static unsigned int sEnableWind = 1;  // 0x8087DF5C, name descriptive: switch of the wind, always 1
    if (sEnableWind != 1) {
        return;
    }

    for (int i = 0; i < mNumLeaf; i++) {
        float speed = 10.0f * (mCurrentWindVel / 30.0f) * (0.8f * RANDOM_RATE()) + mGustVel;
        mPieces[i].mOffset += mWindDir * speed;

        atn::Vector3 diff = mPosition - (mPosition + mPieces[i].mOffset);
        if (diff.GetSquareLength() > mFlowLength * mFlowLength) {
            float angle = atn::math::DegreeToRadian((float)(rand() % 361));
            mPieces[i].mOffset.x = atn::math::Cos(angle) * (mSize * RANDOM_RATE());
            mPieces[i].mOffset.y = mSize * RANDOM_RATE();
            mPieces[i].mOffset.z = atn::math::Sin(angle) * (mSize * RANDOM_RATE());
        }

        if (mType == TYPE_FALLING || mPieces[i].mOffset.y > 0.0f) {
            mPieces[i].mOffset.y += -0.1f * (float)(rand() % 10);
        }
        if (mType != TYPE_FALLING) {
            mPieces[i].mOffset.y += speed * (0.5f * RANDOM_RATE());
        }

        mPieces[i].mRotation.x += 0.1f * (float)(rand() % 20) + mCurrentWindVel;
        mPieces[i].mRotation.y += 0.1f * (float)(rand() % 20) + mCurrentWindVel;
        mPieces[i].mRotation.z += 0.1f * (float)(rand() % 20) + mCurrentWindVel;
    }

    if (rand() % 100 == 0) {
        mCurrentWindVel += 0.1f;
    }

    if (mGustTimer > 0) {
        mGustTimer--;
        if (mGustVel < mGustVelMax) {
            mGustVel += mGustVelMax / 30.0f;
        }
    } else if (mGustVel > 0.0f) {
        mGustVel *= 0.95f;
        if (mGustVel < 0.01f) {
            mGustVel = 0.0f;
        }
    }
}

void Leaf::UpdateChara() {
    if (PlayerManager::instance_ != 0) {
        BlowPieces(PlayerManager::instance_->GetCharaTop());
    }
    if (FriendManager::instance_ != 0) {
        for (PlayerTask* player = FriendManager::instance_->GetFriendTop(); player != 0; player = player->GetNext()) {
            if (player->IsLiving()) {
                BlowPieces(player);
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving()) {
                BlowPieces(enemy);
            }
        }
    }
    if (NpcManager::instance_ != 0) {
        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
            if (npc->IsLiving()) {
                BlowPieces(npc);
            }
        }
    }
    MovePieces();
}

void Leaf::BlowPieces(CharaTask* chara) {
    bool isAttack = (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                     chara->GetCtrlModeSub() >= CharaTask::CTRL_SUB_ATTACK &&
                     chara->GetCtrlModeSub() < CharaTask::CTRL_SUB_ATTACK_SETUP);
    isAttack &= (chara->GetActionMode() == CharaTask::ACTION_MODE_ATTACK);
    isAttack &= chara->IsHitFrame();

    for (int i = 0; i < mNumLeaf; i++) {
        atn::Vector2 diff((mPosition.x + mPieces[i].mOffset.x) - chara->GetPosition().x,
                          (mPosition.z + mPieces[i].mOffset.z) - chara->GetPosition().z);
        float lenSq = diff.x * diff.x + diff.y * diff.y;
        if (lenSq < 9.0f) {
            float dist = (float)sqrt(lenSq);
            mPieces[i].mBlowDirX = (mPosition.x + mPieces[i].mOffset.x) - chara->GetPosition().x;
            mPieces[i].mBlowDirZ = (mPosition.z + mPieces[i].mOffset.z) - chara->GetPosition().z;
            Piece& piece = mPieces[i];
            float inv = 1.0f / (float)sqrt(piece.mBlowDirX * piece.mBlowDirX + piece.mBlowDirZ * piece.mBlowDirZ);
            piece.mBlowDirX *= inv;
            piece.mBlowDirZ *= inv;
            mPieces[i].mBlowSpeed = (1.0f - dist / 3.0f) * (1.9f * RANDOM_RATE());
        } else if (isAttack) {
            diff.x = (mPosition.x + mPieces[i].mOffset.x) -
                     (chara->GetPosition().x +
                      chara->GetDirection().x * (10.0f + 5.0f * RANDOM_RATE() - 2.5f));
            diff.y = (mPosition.z + mPieces[i].mOffset.z) -
                     (chara->GetPosition().z +
                      chara->GetDirection().z * (10.0f + 5.0f * RANDOM_RATE() - 2.5f));
            float lenSq = diff.x * diff.x + diff.y * diff.y;
            if (lenSq < 225.0f) {
                float dist = (float)sqrt(lenSq);
                mPieces[i].mBlowDirX = (mPosition.x + mPieces[i].mOffset.x) - chara->GetPosition().x;
                mPieces[i].mBlowDirZ = (mPosition.z + mPieces[i].mOffset.z) - chara->GetPosition().z;
                float inv = 1.0f / (float)sqrt(mPieces[i].mBlowDirX * mPieces[i].mBlowDirX +
                                               mPieces[i].mBlowDirZ * mPieces[i].mBlowDirZ);
                mPieces[i].mBlowDirX = (inv * mPieces[i].mBlowDirX) *
                                       (2.5f * RANDOM_RATE() - 1.0f);
                mPieces[i].mBlowDirZ = (inv * mPieces[i].mBlowDirZ) *
                                       (2.5f * RANDOM_RATE() - 1.0f);
                mPieces[i].mBlowSpeed = (1.0f - dist / 15.0f) * (2.5f * RANDOM_RATE());
            }
        }
    }
}

void Leaf::MovePieces() {
    for (int i = 0; i < mNumLeaf; i++) {
        if (mPieces[i].mBlowSpeed > 0.1f || mPieces[i].mOffset.y > 0.01f) {
            mPieces[i].mOffset.x +=
                (mPieces[i].mBlowDirX * mPieces[i].mBlowSpeed) * (4.0f * RANDOM_RATE() - 1.5f);
            mPieces[i].mOffset.z +=
                (mPieces[i].mBlowDirZ * mPieces[i].mBlowSpeed) * (4.0f * RANDOM_RATE() - 1.5f);
            mPieces[i].mOffset.y += mPieces[i].mBlowSpeed;
            float blowSpeed = mPieces[i].mBlowSpeed - 0.1f;
            mPieces[i].mBlowSpeed = blowSpeed < 0.0f ? 0.01f : blowSpeed;
            mPieces[i].mRotation.x += mPieces[i].mOffset.y;
            mPieces[i].mRotation.y += mPieces[i].mOffset.y;
            mPieces[i].mRotation.z += mPieces[i].mOffset.y;
        }
        if (mType == TYPE_CHARA) {
            mPieces[i].mOffset.y += -0.1f * (float)(rand() % 10);
        }
        if (mType != TYPE_FALLING && mPieces[i].mOffset.y <= 0.0f) {
            mPieces[i].mOffset.y = 0.0f;
        } else {
            mPieces[i].mOffset.x += mPieces[i].mBlowDirX * (0.5f * RANDOM_RATE());
            mPieces[i].mOffset.z += mPieces[i].mBlowDirZ * (0.5f * RANDOM_RATE());
        }
    }
}

void Leaf::UpdateFalling() {
    UpdateWind();
}

void Leaf::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", (int*)&mLeafState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("type", &mType, 0, 99, 1, 0, 0);
    child->AddInt("numleaf", &mNumLeaf, 0, mNumLeaf, 1, 0, 0);
    child->AddVector3("winddir", &mWindDir, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddFloat("windvel", &mWindVel, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddFloat("flowlength", &mFlowLength, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddFloat("size", &mSize, 0.1f, 9999.0f, 0.1f, 0, 0);
}

float Leaf::GetRadius() const {
    return mSize;
}

}  // namespace gmk
