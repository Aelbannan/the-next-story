#include "gmk/FloatingBox.h"

#include <math.h>
#include <string.h>

#include "Config.h"
#include "GimmickManager.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/MindowsFolder.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

namespace gmk {

FloatingBox* FloatingBox::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) FloatingBox(parent, id, no);
    }
    return 0;
}

FloatingBox::FloatingBox(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(8, 0x20),
      mMaxAmplitude(1.0f),
      mAmplitude(0.0f),
      mWaveAngle(0.0f),
      mHasMindows(0.0f) {
    mState = 0;
    mRidingCharas.clear();
}

FloatingBox::~FloatingBox() {}

bool FloatingBox::Query() {
    if (CheckCommonState() == 0) {
        atn::AABB box;
        box.mMin = mModel.GetChunk()->GetMin();
        box.mMax = mModel.GetChunk()->GetMax();
        atn::Vector3 halfSize;
        float dx = box.mMax.x - box.mMin.x;
        if (dx < 0.0f) {
            dx = -dx;
        }
        halfSize.x = dx / 2.0f;
        float dy = box.mMax.y - box.mMin.y;
        if (dy < 0.0f) {
            dy = -dy;
        }
        halfSize.y = dy / 2.0f;
        float dz = box.mMax.z - box.mMin.z;
        if (dz < 0.0f) {
            dz = -dz;
        }
        halfSize.z = dz / 2.0f;

        ApplyLightMap(&mModel);
        mColli.SetOwner(this);
        mColli.SetBox(mPosition, mRotation, halfSize);
        return true;
    }
    return false;
}

void FloatingBox::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 0.0f, 0, 1, 0.1f, 1);
    mModel.SetMotionSpeed(0, 0.0f);
    mModel.SetMotionFrame(0, 0.0f);
    mBasePosition = mPosition;
    ScriptParam param(1);
    ScriptTrigger(&param);
}

void FloatingBox::Execute() {
    if (mState == 0) {
        Start();
    }
    if (PlayerManager::instance_ == 0) {
        return;
    }

    atn::AABB box;
    box.mMin = mModel.GetChunk()->GetMin();
    box.mMax = mModel.GetChunk()->GetMax();
    atn::Vector3 halfSize;
    float dx = box.mMax.x - box.mMin.x;
    if (dx < 0.0f) {
        dx = -dx;
    }
    halfSize.x = 1.1f * (dx / 2.0f);
    float dy = box.mMax.y - box.mMin.y;
    if (dy < 0.0f) {
        dy = -dy;
    }
    halfSize.y = dy / 2.0f;
    float dz = box.mMax.z - box.mMin.z;
    if (dz < 0.0f) {
        dz = -dz;
    }
    halfSize.z = 1.1f * (dz / 2.0f);

    if (mAmplitude > 0.0f) {
        mAmplitude -= 0.01f;
    }
    mWaveAngle -= atn::math::DegreeToRadian(10.0f);

    for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
        bool hit = false;
        atn::Vector3 diff = mPosition - player->GetPosition();
        if (diff.GetSquareLength() < 1.5f * (halfSize.z * halfSize.z)) {
            atn::Sphere sphere = player->GetColliSphere(player->GetPosition());
            sphere.mCenter.y -= 5.0f;
            if (atn::IsOverlap(sphere, mColli.GetShape())) {
                hit = true;
            }
        }
        bool found = false;
        for (CharaTask** it = mRidingCharas.begin(); it != mRidingCharas.end(); it++) {
            if (*it == player) {
                found = true;
                if (!hit) {
                    mRidingCharas.erase(it);
                }
                break;
            }
        }
        if (hit) {
            if (!found) {
                mAmplitude = mMaxAmplitude;
                mRidingCharas.push_back(player);
            }
            if (player->GetInertia() > 0.5f) {
                mAmplitude = mMaxAmplitude;
            }
        }
    }

    if (mAmplitude <= 0.0f) {
        mWaveAngle = 0.0f;
    }
    mPosition = mBasePosition;
    mPosition.y += mAmplitude * atn::math::Sin(mWaveAngle);
    mColli.SetBox(mPosition, mRotation, halfSize);

    if (GetCurrentModel() != 0) {
        UpdateMotion(GetCurrentModel());
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    if (mHasMindows) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0;
             gimmick = gimmick->GetNext()) {
        }
    }
}

void FloatingBox::Draw() {
    if (Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool FloatingBox::IsLoadingResource() {
    return mModel.IsLoading() != 0;
}

void FloatingBox::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL") == 0) {
            mModel.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModel, &csv);
        } else if (strcmp(token, "MODEL_LOD") == 0) {
            strcpy(name, csv.GetNextCell());
            float dist = atn::atof(csv.GetNextCell());
            mModel.AddLod(name, 0, dist);
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            int motionId = db::GetMotionIdFromMotionName(csv.GetNextCell());
            mModel.LoadMotion(motionId, name);
        }
    } while (csv.NextLine());
}

int FloatingBox::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < 0 || mState > 2) {
        mState = 0;
    }
    return mState;
}

void FloatingBox::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool FloatingBox::IsActive() {
    return mState == 2;
}

void FloatingBox::SetMindows(atn::MindowsFolder* folder) {
    static int sIsMade = 0;  // 0x8087F4E0, name descriptive: only one box makes the window
    if (sIsMade != 0) {
        return;
    }
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    child->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(child);
    mHasMindows = 1.0f;
    sIsMade = 1;
}

atn::Model* FloatingBox::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
