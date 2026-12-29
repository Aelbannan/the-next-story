// The seven kinds of event data share one string pool (0x8073E780), so they are one file. The file name is descriptive.
// The order of the vtables shows the order of the classes.
#include "Event/MotionData.h"
#include "Event/Actor.h"
#include "Event/AnimationData.h"
#include "Event/ModelData.h"
#include "Event/EffectData.h"
#include "Event/CameraData.h"
#include "Event/PoseData.h"
#include "Event/MovieData.h"
#include "Event/Sequence.h"

#include "MemoryTag.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Model.h"

#include <stdio.h>
#include <string.h>

namespace Event {

void MotionData::load() {
    mMotion = new (MEMORY_TAG_4, "", "", 0) atn::Motion;
    mMotion->LoadRequest(GetName().c_str());
}

void MotionData::release() {
    if (mMotion != 0) {
        mMotion->Release();
        delete mMotion;
        mMotion = 0;
    }
}

int MotionData::check() const {
    return mMotion->IsLoading() == 0;
}

void AnimationData::load() {
    Sequence* owner = mOwner;
    String name = mName;
    atn::FileChangeExtension(name, "d2a");
    mObject = atn::D2A_Task::SetTask(owner, name.c_str(), 0);
    mType = TYPE_D2A;
    mObject->SetTaskPause(1);
}

void AnimationData::release() {
    bool deleteTasks = mOwner->mFlag.mDeleteTasks;
    if (mObject != 0) {
        if (deleteTasks && mType == TYPE_D2A) {
            mObject->DeleteTask();
            mObject = 0;
        }
        mObject = 0;
    }
}

int AnimationData::check() const {
    if (mType == TYPE_D2A && mObject->IsQueriedTask()) {
        mObject->SetTaskPause(0);
        mObject->FreezeTask();
        return 1;
    }
    return 0;
}

void ModelData::load() {
    mModel = new (MEMORY_TAG_4, "", "", 0) atn::Model(0x100, 0x28);
    mModel->LoadRequest(GetName().c_str(), 0);
}

void ModelData::release() {
    if (mModel != 0) {
        delete mModel;
        mModel = 0;
    }
}

int ModelData::check() const {
    return mModel->IsLoading() == 0;
}

void EffectData::load() {
    const char* name = mName.c_str();
    const char* efp = strstr(name, ".efp");
    const char* eff = strstr(name, ".eff");
    if (efp > eff) {
        mEfp = new (MEMORY_TAG_4, "", "", 0) atn::EfpFile;
        mEfp->LoadRequest(name);
        mType = TYPE_EFP;
    } else if (efp < eff) {
        mEff = new (MEMORY_TAG_4, "", "", 0) atn::EffFile;
        mEff->LoadRequest(name);
        mType = TYPE_EFF;
    }
}

void EffectData::release() {
    if (mEfp != 0) {
        if (mType == TYPE_EFP) {
            mEfp->Destroy();
            delete mEfp;
        } else if (mType == TYPE_EFF) {
            mEff->Destroy();
            delete mEff;
        }
        mEfp = 0;
    }
}

int EffectData::check() const {
    if (mType == TYPE_EFP) {
        if (mEfp->IsLoading() != 0) {
            return 0;
        }
    }
    if (mType == TYPE_EFF) {
        if (mEff->IsLoading() != 0) {
            return 0;
        }
    }
    return 1;
}

void CameraData::load() {
    mCamera = new (MEMORY_TAG_4, "", "", 0) atn::LH_Xsca;
    mCamera->LoadRequest(GetName().c_str());
}

void CameraData::release() {
    if (mCamera != 0) {
        mCamera->Release();
        delete mCamera;
        mCamera = 0;
    }
}

int CameraData::check() const {
    return mCamera->IsLoading() == 0;
}

void PoseData::load() {
    mPose = new (MEMORY_TAG_4, "", "", 0) atn::LH_Binary;
    mPose->LoadRequest(GetName().c_str());
}

void PoseData::release() {
    if (mPose != 0) {
        mPose->Release();
        delete mPose;
        mPose = 0;
        delete mElements;
        mElements = 0;
    }
}

int PoseData::check() const {
    if (mElements != 0) {
        return 1;
    }
    return mPose->IsLoading() == 0;
}

void PoseData::CreateElements() {
    if (mElements == 0) {
        mElements = new (MEMORY_TAG_4, "", "", 0) atn::SimpleVector<atn::ModelNodeVariation>;
        atn::ModelNodeVariationList list;
        list.Parse(mPose->GetBuffer(), mPose->GetSize());
        *mElements = list.GetVariations();
    }
}

MovieTask* MovieTask::SetTask(atn::Task* parent, const String& name) {
    return parent != 0 ? new (MEMORY_TAG_1, "", "", 0) MovieTask(parent, name) : 0;
}

MovieTask::MovieTask(atn::Task* parent, const String& name) : atn::Task(parent), mQueryWait(2), mVideo(0) {
    mName = atn::FileGetLeaf(name).c_str();
    if (atn::FileExist(name.c_str())) {
        mVideo = new (MEMORY_TAG_6, "", "", 0) atn::VideoTHP(name.c_str());
        if (name.find("RTMV") != std::string::npos) {
            mVideo->mLayout =
                name.find("ev5407") != std::string::npos ? atn::Video::LAYOUT_FULL : atn::Video::LAYOUT_FIT;
        } else {
            mVideo->mLayout = atn::Video::LAYOUT_LETTERBOX;
        }
    }
}

MovieTask::~MovieTask() {
    if (mVideo != 0) {
        delete mVideo;
    }
}

bool MovieTask::Query() {
    return --mQueryWait <= 0;
}

void MovieTask::Draw() {
    if (mVideo != 0) {
        if (mVideo->mState != atn::Video::STATE_CLOSED) {
            mVideo->DrawRegister();
        }
    } else {
        char text[0x100];
        sprintf(text, "Movie : %s", mName.c_str());
        atn::DrawHelper::instance_->DrawFont(100.0f, 200.0f, 0.0f, 20.0f, 20.0f, text, 0xFFFFFFFF, 1, 1, 0.0f, 0);
    }
}

void MovieData::load() {
    for (int i = 0; i < (int)mName.length(); i++) {
        if (mName[i] == '\\') {
            mName[i] = '/';
        }
    }
    mObject = MovieTask::SetTask(mOwner, mName);
}

void MovieData::release() {
    bool deleteTasks = mOwner->mFlag.mDeleteTasks;
    if (mObject != 0) {
        if (deleteTasks) {
            mObject->DeleteTask();
        }
        mObject = 0;
    }
}

int MovieData::check() const {
    return 1;
}

void MovieTask::Execute() {}

}  // namespace Event
