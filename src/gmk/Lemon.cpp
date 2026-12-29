#include "gmk/Lemon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CharaTask.h"
#include "Config.h"
#include "MemoryTag.h"
#include "Random.h"
#include "atn/MathConstant.h"
#include "atn/ColliBase.h"
#include "atn/Csv.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"

namespace gmk {

namespace {

// Descriptive name; inlined in the constructor, which both SetTask functions inline (0x8041524C).
inline const char* GetModelName(int id) {
    static char sName[64];  // 0x807C88A0, name descriptive: result of GetModelName
    sprintf(sName, "gm%03d_%03d.building", id / 1000, id % 1000);
    return sName;
}

}  // namespace

Lemon* Lemon::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Lemon(parent, id, no);
    }
    return 0;
}

Lemon::Lemon(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mModel(atn::ModelInstanceEntry::GetEntry(GetModelName(id))),
      mVelocity(0.0f, 0.0f, 0.0f),
      mRadius(3.0f),
      mBounceRate(0.3f),
      mSlideRate(0.8f),
      mUnk194(0),
      mUnk198(-1) {
    mState = STATE_INIT;
    mModel.mEntry->mModel.mBoundScale = 2.0f;
}

Lemon* Lemon::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Lemon(parent, point->mGimmickId, point->mNo);
    }
    return 0;
}

Lemon::~Lemon() {}

bool Lemon::Query() {
    return CheckCommonState() == 0;
}

void Lemon::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    mPosition.y += 0.5f;
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    atn::Matrix3x4 rotation = atn::EulerMatrix(mRotation);
    matrix.PreMultiply(atn::ScaleMatrix(mScale));
    matrix.PreMultiply(rotation);
    matrix.PreMultiply(atn::EulerMatrix(mRotOffset));
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    mModel.SetMatrix(matrix);
    mPosition.y -= 0.5f;
    if (mState == STATE_ON_GROUND) {
        Move();
    }
}

void Lemon::Draw() {
    if (mState == STATE_HIDDEN) {
        return;
    }
    mModel.mScene = 0;
    mModel.AddRender(1);
}

bool Lemon::IsLoadingResource() {
    bool isLoading = false;
    if (mModel.mEntry->IsLoading() != 0) {
        isLoading = true;
    }
    return isLoading;
}

void Lemon::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "PARAM") == 0) {
            mRadius = atn::atof(csv.GetNextCell());
            mBounceRate = atn::atof(csv.GetNextCell());
            mSlideRate = atn::atof(csv.GetNextCell());
            mUnk194 = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

void Lemon::Start() {
    mState = STATE_ON_GROUND;
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    atn::Matrix3x4 rotation = atn::EulerMatrix(mRotation);
    matrix.PreMultiply(atn::ScaleMatrix(mScale));
    matrix.PreMultiply(rotation);
    matrix.PreMultiply(atn::EulerMatrix(mRotOffset));
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    mModel.SetMatrix(matrix);
}

int Lemon::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_INIT:
        Start();
        break;
    case STATE_HIDDEN:
    case STATE_ON_GROUND:
    case STATE_STOPPED:
        mState = param->mState;
        break;
    case STATE_KICK:
        mState = STATE_ON_GROUND;
        mVelocity = param->mChara->GetVelocity();
        mVelocity.y = 2.0f;
        mVelocity *= 1.0f + 0.2f * RANDOM_RATE() - 0.1f;
        break;
    }
    return mState;
}

void Lemon::Move() {
    if (mState != STATE_ON_GROUND) {
        return;
    }
    int isHit = 0;
    atn::Segment segment;
    segment.mStart = mPosition;
    segment.mEnd = mPosition + atn::Vector3(0.0f, mRadius, 0.0f);
    mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    atn::ColliResult entry;
    atn::Sphere sphere;
    sphere.mCenter = mPosition;
    sphere.mCenter.y += mRadius;
    sphere.mRadius = mRadius;
    isHit = CheckHit(&entry, sphere.mCenter, mVelocity, sphere.mRadius);
    if (isHit != 0) {
        atn::Vector3 newPos = entry.mPosition - atn::Vector3(0.0f, mRadius, 0.0f);
        atn::Vector3 normal = newPos - (mPosition + mVelocity);
        if (normal.GetSquareLength() > 0.0f) {
            normal.Normalize();
        }
        atn::Vector3 normalVelocity = normal.Dot(mVelocity) * normal;
        atn::Vector3 slideVelocity = mVelocity - normalVelocity;
        mVelocity = (-normalVelocity) * mBounceRate + slideVelocity * mSlideRate;
        mPosition = newPos;
    } else {
        mPosition += mVelocity;
    }
}

int Lemon::CheckHit(atn::ColliResult* result, const atn::Vector3& start, const atn::Vector3& move, float radius) {
    atn::Sphere sphere;
    atn::Vector3 velocity = move;
    int isHit = 0;
    int hitCount = 0;
    atn::ColliResult* entries = atn::ColliList::instance_->GetEntries();
    atn::ColliAttribute* colliAttribute = 0;
    unsigned int flags = 0;
    sphere.mCenter = start;
    sphere.mRadius = radius;
    atn::Vector3 up(0.0f, 1.0f, 0.0f);

    if (velocity.GetSquareLength() > 0.25f * (radius * radius)) {
        atn::ColliResult entry;
        atn::Vector3 end = velocity + start;
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_SHOT |
                                                      atn::ColliAttribute::FLAG_PASS_CAMERA | 2, 0, 0) != 0) {
            velocity = entry.mContact - start;
            velocity += (entry.mContactNormal * radius) * 0.5f;
        }
    }

    while (hitCount <= 1) {
        atn::Vector3 last;
        last = sphere.mCenter;
        sphere.mCenter += velocity;
        int count = atn::ColliList::instance_->FindSphereHits(entries, 0x100, &sphere,
                                                              atn::ColliAttribute::FLAG_PASS_SHOT |
                                                              atn::ColliAttribute::FLAG_PASS_CAMERA | 2, 0, 0);
        if (count == 0) {
            break;
        }
        float nearest = 1e16f;
        int index = -1;
        for (int i = 0; i < count; i++) {
            float squareDistance = last.GetSquareDistance(entries[i].mContact);
            if (nearest > squareDistance) {
                nearest = squareDistance;
                index = i;
            }
        }
        if (index < 0) {
            break;
        }
        hitCount++;
        isHit = 1;
        velocity = sphere.mCenter - entries[index].mPosition;
        atn::Vector3 offset = entries[index].mContactNormal * 0.001f;
        sphere.mCenter = entries[index].mPosition + offset;
        float dot = velocity.Dot(entries[index].mContactNormal);
        atn::Vector3 proj = entries[index].mContactNormal * dot;
        velocity -= proj;
    }

    if (result != 0) {
        result->mPosition = sphere.mCenter;
        result->mContact = sphere.mCenter;
        result->mAttribute = colliAttribute;
        result->mFlags = flags;
    }
    return isHit;
}

void Lemon::SetMindows(atn::MindowsFolder* folder) {}

bool Lemon::IsActive() {
    return mState == STATE_ON_GROUND;
}

}  // namespace gmk
