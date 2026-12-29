#include "EnvSeBase.h"

#include "Config.h"
#include "EnvSePoint.h"
#include "EnvSeLine.h"
#include "EnvSeSphere.h"
#include "EnvSeBox.h"
#include "EnvSeGlobal.h"
#include "EnvSeManager.h"
#include "Event/Manager.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "atn/AudioDevice.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/SoundManager.h"
#include "atn/Sphere.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"
#include "std/vector.h"

#include <boost/tokenizer.hpp>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 0x8074B658, name descriptive: names of mType for the debug text
static const char* const sTypeNames[] = {
    "Point",
    "Line",
    "Sphere",
    "Box",
    "Global",
    "Area",
};

void EnvSeParam::Load(atn::Csv* csv) {
    strncpy(mName, csv->GetNextCell(), sizeof(mName));
    if (atn::AudioDevice::instance_ != 0) {
        mSoundId = atn::AudioDevice::instance_->GetSoundId(mName);
    }
    mVolume = atn::atof(csv->GetNextCell());
    mDistance = atn::atof(csv->GetNextCell());
    mLpf = atn::atof(csv->GetNextCell());
    csv->GetNextCell();
    csv->GetNextCell();
    mIsVoice = atoi(csv->GetNextCell());
    csv->GetNextCell();
    csv->GetNextCell();
    mCondition.mIsUsed = atoi(csv->GetNextCell());
    mCondition.mIsGlobal = atoi(csv->GetNextCell());
    mCondition.mIndex = atoi(csv->GetNextCell());
    mCondition.mValue = atoi(csv->GetNextCell());
    csv->GetNextCell();
    csv->GetNextCell();
    csv->GetNextCell();
}

EnvSeBase::~EnvSeBase() {}

void EnvSeBase::Load(atn::Csv* csv) {
    mNumber = atoi(csv->GetNextCell());
    csv->GetNextCell();
    mParam->Load(csv);
    ParseParam(csv);
    if (EnvSeManager::instance_ != 0 && Config::instance_->GetEnableMindows() != 0) {
        atn::MindowsFolder* folder = EnvSeManager::instance_->mFolder;
        if (folder != 0) {
            char name[0x100];
            sprintf(name, "%s[%d] %s\0", sTypeNames[mParam->mType], mNumber, mParam->mName);
            folder = mMindows.CreateFolder(folder, name);
            folder->AddVector3("Position", &mParam->mPosition, -9999.0f, 9999.0f, 1.0f, OnChangeParam,
                               this);
            folder->AddFloat("Distance", &mParam->mDistance, 1.0f, 9999.0f, 1.0f, OnChangeParam,
                             this);
            folder->AddFloat("Volume", &mParam->mVolume, 0.0f, 2.0f, 0.1f, OnChangeParam,
                             this);
            folder->AddFloat("LPF", &mParam->mLpf, 0.0f, 1.0f, 0.1f, OnChangeParam,
                             this);
        }
    }
}

void EnvSeBase::ParseParam(atn::Csv* csv) {}

void EnvSeBase::UpdatePlaying() {
    if (EnvSeManager::instance_ == 0) {
        return;
    }
    if (EnvSeManager::instance_->IsLoading() || EnvSeManager::instance_->mSoundStopFlags != 0) {
        return;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY &&
        GameTask::instance_->GetState() != GameTask::STATE_EVENT) {
        return;
    }
    mActive = 1;
    if (EnvSeManager::instance_->mState != EnvSeManager::STATE_RUNNING) {
        mActive = 0;
    } else if (!IsHearable()) {
        mActive = 0;
    }
    if (mActive != 0 && mParam->mCondition.mIsUsed != 0 && GameTask::instance_ != 0) {
        int value;
        if (mParam->mCondition.mIsGlobal == 1) {
            value = GameTask::instance_->GetGlobalFlag(mParam->mCondition.mIndex);
        } else {
            value = GameTask::instance_->GetLocalFlag(mParam->mCondition.mIndex);
        }
        if (value == mParam->mCondition.mValue) {
            mActive = 1;
        } else {
            mActive = 0;
        }
    }
    if (mWait <= 0) {
        if (mActive != 0) {
            if (mPlaying == 0) {
                EnvSeManager::instance_->Play(mIndex);
            }
        } else {
            if (mPlaying != 0) {
                EnvSeManager::instance_->Stop(mIndex, 60);
            }
        }
    } else {
        mWait--;
    }
}

void EnvSeBase::SetPlaying(int playing) {
    mPlaying = playing;
    mWait = 30;
}

bool EnvSeBase::IsHearable() {
    if (atn::SoundManager::instance_ != 0) {
        if (mParam->mIsVoice == 1 && Event::Manager::s_Instance != 0 &&
            Event::Manager::s_Instance->GetCurrentSequence() != 0) {
            return false;
        }
        if (atn::SoundManager::instance_->GetListener().mPosition.GetSquareDistance(mParam->mPosition) <=
            mParam->mDistance * mParam->mDistance) {
            return true;
        }
    }
    return false;
}

void EnvSeBase::OnChangeParam(void* listener, void* value) {
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->UpdateSound(((EnvSeBase*)listener)->mIndex);
    }
}

void EnvSeBase::DrawName(const atn::Vector3& position) {
    atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
    if (0.0f < screen.z && screen.z < 1.0f) {
        char text[0x100];
        sprintf(text, "%s[%d] %s\0", sTypeNames[mParam->mType], mNumber, mParam->mName);
        atn::DrawHelper::instance_->DrawFont(screen.x, screen.y, 0.0f, 12.0f, 12.0f, text,
                                             mPlaying ? 0xFFFFFFFF : 0xFF7F7F7F, true, 1, 0.0f, false);
    }
}

EnvSePoint* EnvSePoint::SetTask(atn::Task* parent, int index) {
    return new (MEMORY_TAG_12, "", "", 0) EnvSePoint(parent, index);
}

EnvSePoint::~EnvSePoint() {}

void EnvSePoint::ParseParam(atn::Csv* csv) {
    mParam->mPosition.x = atn::atof(csv->GetNextCell());
    mParam->mPosition.y = atn::atof(csv->GetNextCell());
    mParam->mPosition.z = atn::atof(csv->GetNextCell());
}

bool EnvSePoint::Query() {
    return IsChildTaskAllQueried();
}

void EnvSePoint::Execute() {
    if (mIsLinePoint == 0) {
        UpdatePlaying();
    }
}

void EnvSePoint::Draw() {
    if (mIsLinePoint != 0) {
        return;
    }
    if (EnvSeManager::instance_->mDebugLevel < 1) {
        return;
    }
    atn::DrawHelper::instance_->DrawLineSphere(mParam->mPosition, 3.0f, 0.0f,
                                               mPlaying ? 0xFFFF8080 : 0xFF7F4040);
    DrawName(mParam->mPosition);
}

EnvSeLine* EnvSeLine::SetTask(atn::Task* parent, int index) {
    return new (MEMORY_TAG_12, "", "", 0) EnvSeLine(parent, index);
}

void EnvSeLine::ParseParam(atn::Csv* csv) {
    std::string text(csv->GetNextCell());
    std::vector<int> lines;
    typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
    Tokenizer tokens(text, boost::char_separator<char>(":"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); it++) {
        lines.push_back(atoi(it->c_str()));
    }
    mLines.Create(lines.size(), MEMORY_TAG_0, "");
    for (unsigned int i = 0; i < lines.size(); i++) {
        mLines[i] = lines[i];
    }
}

EnvSeLine::~EnvSeLine() {}

bool EnvSeLine::Query() {
    return IsChildTaskAllQueried();
}

void EnvSeLine::Execute() {
    if (atn::SoundManager::instance_ == 0) {
        return;
    }
    atn::Vector3 listener;
    listener = atn::SoundManager::instance_->mListener.mPosition;
    atn::Vector3 nearest(0.0f, 0.0f, 0.0f);
    float minDistSq = 10000000000000000.0f;
    atn::SimpleArray<EnvSeConnection>& lines = EnvSeManager::instance_->mLines;
    for (unsigned int i = 0; i < mLines.size(); i++) {
        EnvSeConnection& line = lines[mLines[i]];
        EnvSePoint* startPoint = EnvSeManager::instance_->FindPoint(line.mStart);
        EnvSePoint* endPoint = EnvSeManager::instance_->FindPoint(line.mEnd);
        if (startPoint != 0 && endPoint != 0) {
            atn::Vector3 pos[2];
            pos[0] = startPoint->GetParam()->mPosition;
            pos[1] = endPoint->GetParam()->mPosition;
            atn::Vector3 point = atn::GetNearestPoint(pos[0], pos[1], listener);
            float distSq = (point - listener).GetSquareLength();
            if (minDistSq > distSq) {
                minDistSq = distSq;
                nearest = point;
            }
        }
    }
    mParam->mPosition = nearest;
    if (mPlaying != 0) {
        EnvSeManager::instance_->UpdatePosition(mIndex);
    }
    UpdatePlaying();
}

void EnvSeLine::Draw() {
    if (EnvSeManager::instance_->mDebugLevel < 1) {
        return;
    }
    atn::SimpleArray<EnvSeConnection>& lines = EnvSeManager::instance_->mLines;
    for (unsigned int i = 0; i < mLines.size(); i++) {
        EnvSeConnection& line = lines[mLines[i]];
        EnvSePoint* startPoint = EnvSeManager::instance_->FindPoint(line.mStart);
        EnvSePoint* endPoint = EnvSeManager::instance_->FindPoint(line.mEnd);
        if (startPoint != 0 && endPoint != 0) {
            atn::Vector3 pos[2];
            pos[0] = startPoint->GetParam()->mPosition;
            pos[1] = endPoint->GetParam()->mPosition;
            atn::DrawHelper::instance_->DrawLine(pos[0], pos[1], 0.0f, mPlaying ? 0xFFFFFF80 : 0xFF7F7F40);
            DrawName((pos[0] + pos[1]) * 0.5f);
        }
    }
}

EnvSeSphere* EnvSeSphere::SetTask(atn::Task* parent, int index) {
    return new (MEMORY_TAG_12, "", "", 0) EnvSeSphere(parent, index);
}

EnvSeSphere::~EnvSeSphere() {}

void EnvSeSphere::ParseParam(atn::Csv* csv) {
    mCenter.x = atn::atof(csv->GetNextCell());
    mCenter.y = atn::atof(csv->GetNextCell());
    mCenter.z = atn::atof(csv->GetNextCell());
    mRadius = atn::atof(csv->GetNextCell());
}

bool EnvSeSphere::Query() {
    return IsChildTaskAllQueried();
}

void EnvSeSphere::Execute() {
    if (atn::SoundManager::instance_ == 0) {
        return;
    }
    atn::Vector3 listener;
    listener = atn::SoundManager::instance_->mListener.mPosition;
    atn::Vector3 diff = listener - mCenter;
    if (diff.GetSquareLength() > mRadius * mRadius) {
        if (!(fabsf(diff.GetSquareLength()) < FLT_EPSILON)) {
            diff.Normalize();
        }
        diff *= mRadius;
        mParam->mPosition = mCenter + diff;
    } else {
        mParam->mPosition = listener;
    }
    if (mPlaying != 0) {
        EnvSeManager::instance_->UpdatePosition(mIndex);
    }
    UpdatePlaying();
}

void EnvSeSphere::Draw() {
    if (EnvSeManager::instance_->mDebugLevel < 1) {
        return;
    }
    atn::DrawHelper::instance_->DrawLineSphere(mCenter, mRadius, 0.0f,
                                               mPlaying ? 0xFF80FF80 : 0xFF407F40);
    DrawName(mCenter);
}

EnvSeBox* EnvSeBox::SetTask(atn::Task* parent, int index) {
    return new (MEMORY_TAG_12, "", "", 0) EnvSeBox(parent, index);
}

EnvSeBox::~EnvSeBox() {}

void EnvSeBox::ParseParam(atn::Csv* csv) {
    atn::Vector3 pos;
    pos.x = atn::atof(csv->GetNextCell());
    pos.y = atn::atof(csv->GetNextCell());
    pos.z = atn::atof(csv->GetNextCell());
    float rotY = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.x = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.y = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.z = atn::atof(csv->GetNextCell());
    pos.y += mBox.mHalfSize.y;
    mBox.mMatrix = atn::RotMatrixY(rotY);
    mBox.mMatrix.SetTranslation(pos);
    mRadius = mBox.mHalfSize.GetLength();
}

bool EnvSeBox::Query() {
    return IsChildTaskAllQueried();
}

void EnvSeBox::Execute() {
    if (atn::SoundManager::instance_ == 0) {
        return;
    }
    atn::Vector3 listener;
    listener = atn::SoundManager::instance_->mListener.mPosition;
    atn::Vector3 diff = listener - mBox.mMatrix.GetTranslation();
    if (diff.GetSquareLength() < (mParam->mDistance + mRadius) * (mParam->mDistance + mRadius)) {
        atn::Sphere sphere;
        sphere.mCenter = listener;
        sphere.mRadius = 0.0f;
        if (atn::IsOverlap(sphere, mBox)) {
            mParam->mPosition = listener;
        } else {
            if (!(fabsf(diff.GetSquareLength()) < FLT_EPSILON)) {
                diff.Normalize();
            }
            diff *= mRadius;
            atn::Segment segment;
            segment.mStart = mBox.mMatrix.GetTranslation() + diff;
            segment.mEnd = mBox.mMatrix.GetTranslation();
            atn::ColliResult entry;
            if (atn::HitSegmentBox(&entry, segment, mBox)) {
                mParam->mPosition = entry.mPosition;
            } else {
                mParam->mPosition = mBox.mMatrix.GetTranslation();
            }
        }
    } else {
        mParam->mPosition = mBox.mMatrix.GetTranslation();
    }
    if (mPlaying != 0) {
        EnvSeManager::instance_->UpdatePosition(mIndex);
    }
    UpdatePlaying();
}

void EnvSeBox::Draw() {
    if (EnvSeManager::instance_->mDebugLevel < 1) {
        return;
    }
    atn::DrawHelper::instance_->DrawBox(atn::constant::VEC3_ZERO, mBox.mHalfSize, 0.0f,
                                        mPlaying ? 0xFF80FFFF : 0xFF407F7F, &mBox.mMatrix);
    DrawName(mBox.mMatrix.GetTranslation());
}

EnvSeGlobal* EnvSeGlobal::SetTask(atn::Task* parent, int index) {
    return new (MEMORY_TAG_12, "", "", 0) EnvSeGlobal(parent, index);
}

EnvSeGlobal::~EnvSeGlobal() {}

void EnvSeGlobal::ParseParam(atn::Csv* csv) {
    mParam->mPosition.x = atn::atof(csv->GetNextCell());
    mParam->mPosition.y = atn::atof(csv->GetNextCell());
    mParam->mPosition.z = atn::atof(csv->GetNextCell());
}

bool EnvSeGlobal::Query() {
    return IsChildTaskAllQueried();
}

void EnvSeGlobal::Execute() {
    UpdatePlaying();
}

void EnvSeGlobal::Draw() {
    if (EnvSeManager::instance_->mDebugLevel < 1) {
        return;
    }
    atn::DrawHelper::instance_->DrawLineSphere(mParam->mPosition, 3.0f, 0.0f,
                                               mPlaying ? 0xFF8080FF : 0xFF40407F);
    DrawName(mParam->mPosition);
}

void EnvSeArea::Load(atn::Csv* csv) {
    mId = atoi(csv->GetNextCell());
    csv->GetNextCell();
    mParam.Load(csv);
    atn::Vector3 pos;
    pos.x = atn::atof(csv->GetNextCell());
    pos.y = atn::atof(csv->GetNextCell());
    pos.z = atn::atof(csv->GetNextCell());
    float rotY = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.x = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.y = atn::atof(csv->GetNextCell());
    mBox.mHalfSize.z = atn::atof(csv->GetNextCell());
    pos.y += mBox.mHalfSize.y;
    mBox.mMatrix = atn::RotMatrixY(rotY);
    mBox.mMatrix.SetTranslation(pos);
    mReverbParamId = atoi(csv->GetNextCell());
    mReverbArg = atn::atof(csv->GetNextCell());
}

void EnvSeArea::CreateMindows(atn::MindowsFolder* parent) {
    if (parent != 0) {
        char name[0x100];
        sprintf(name, "Area[%d] %s\0", mId, mParam.mName);
        atn::MindowsFolder* folder = mMindows.CreateFolder(parent, name);
        folder->AddVector3("Position", &mParam.mPosition, -9999.0f, 9999.0f, 1.0f, OnChangeArea,
                           this);
        folder->AddFloat("Volume", &mParam.mVolume, 0.0f, 2.0f, 0.1f, OnChangeArea,
                         this);
        folder->AddFloat("LPF", &mParam.mLpf, 0.0f, 1.0f, 0.1f, OnChangeArea,
                         this);
        folder->AddInt("ReverbParamId", &mReverbParamId, 0, 20, 1, OnChangeArea,
                       this);
    }
}

void EnvSeArea::OnChangeArea(void* listener, void* value) {
    if (EnvSeManager::instance_ != 0) {
        EnvSeArea* self = (EnvSeArea*)listener;
        if (self->mId == EnvSeManager::instance_->mAreaId) {
            EnvSeManager::instance_->SetMusic(self->mId, 0, 1);
        }
    }
}

bool EnvSeGlobal::IsHearable() {
    return true;
}
