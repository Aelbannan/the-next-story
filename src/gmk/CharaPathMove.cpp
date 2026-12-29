#include "gmk/CharaPathMove.h"
#include "Config.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace gmk {

CharaPathMove* CharaPathMove::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) CharaPathMove(parent, id, no);
    }
    return 0;
}

CharaPathMove::CharaPathMove(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mIsLoop(0), mStartInterval(0), mStartTimer(0), mMoveSpeed(0.2f), mNextChara(0),
      mShowPath(0) {
    mState = STATE_INIT;
    mChara.clear();
    mPathPoint.clear();
}

CharaPathMove::~CharaPathMove() {
    for (unsigned int i = 0; i < mChara.size(); i++) {
        delete mChara[i];
    }
    mChara.clear();
    mPathPoint.clear();
}

bool CharaPathMove::Query() {
    if (CheckCommonState() == 0) {
        for (unsigned int i = 0; i < mChara.size(); i++) {
            if (mChara[i]->IsLoading()) {
                return false;
            }
        }
        return true;
    }
    return false;
}

inline void CharaPathMove::UpdateCharas(int isPreMove) {
    if (mNextChara < (int)mChara.size() && mChara[mNextChara]->mIsMoving == 0) {
        mStartTimer--;
        if (mStartTimer < 0) {
            mChara[mNextChara]->Start();
            mStartTimer = mStartInterval + rand() % 15;
            mNextChara++;
            if ((int)mChara.size() <= mNextChara) {
                mNextChara = 0;
            }
        }
    }
    for (unsigned int i = 0; i < mChara.size(); i++) {
        mChara[i]->Update(isPreMove);
    }
}

void CharaPathMove::Start() {
    ClearCommands();
    ScriptParam param(STATE_ACTIVE);
    ScriptTrigger(&param);
    mStartTimer = rand() % 60;
    mNextChara = 0;
    if (mNoPreMove == 0) {
        for (int i = 0; i < 1500; i++) {
            UpdateCharas(1);
        }
    }
}

void CharaPathMove::Execute() {
    if (mState == STATE_INIT) {
        Start();
    }
    UpdateCharas(0);
}

void CharaPathMove::Draw() {
    if (mVisible != 0) {
        if (Config::instance_->mDrawGimmickName != 0) {
            DrawName();
        }
        if (mShowPath != 0) {
            for (unsigned int i = 0; i < mPathPoint.size(); i++) {
                atn::DrawHelper::instance_->DrawCircle(
                    mPathPoint[i].x, mPathPoint[i].y + 0.2f, mPathPoint[i].z,
                    0.0f, 10.0f, 12, 0xFF0000FF);
            }
        }
    }
}

bool CharaPathMove::IsLoadingResource() {
    return false;
}

void CharaPathMove::ParseFile() {
    mPath.Clear();
    mPathPoint.clear();
    mUpperMotion.clear();
    atn::Vector3 point;
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "CHARA") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            if (atn::FileExist(name)) {
                PathChara* entry = new (MEMORY_TAG_12, "", "", 0) PathChara(this);
                entry->mChara = GmkChara::SetTask(this, name);
                entry->mChara->SetTaskPause(1);
                mChara.push_back(entry);
            }
        } else if (strcmp(token, "MOTION") == 0) {
            mMotion = csv.GetNextCell();
        } else if (strcmp(token, "UPPER_MOTION") == 0) {
            mUpperMotion.push_back(csv.GetNextCell());
        } else if (strcmp(token, "UPPER_MOTION_INTERVAL") == 0) {
            mUpperMotionInterval = atn::atoi(csv.GetNextCell());
        } else if (strcmp(token, "PATH_POINT") == 0) {
            point.x = atn::atof(csv.GetNextCell());
            point.y = atn::atof(csv.GetNextCell());
            point.z = atn::atof(csv.GetNextCell());
            mPathPoint.push_back(point);
        } else if (strcmp(token, "MOVE_SPEED") == 0) {
            mMoveSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "PARAM") == 0) {
            mIsLoop = atn::atoi(csv.GetNextCell());
            mStartInterval = atn::atoi(csv.GetNextCell());
            mNoPreMove = atn::atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());

    mPath.Create(mPathPoint);
    for (unsigned int i = 0; i < mChara.size(); i++) {
        mChara[i]->LoadMotions(mMotion.c_str(), mUpperMotion, mMoveSpeed);
    }
}

int CharaPathMove::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    if (mState < STATE_INIT || mState > STATE_ACTIVE) {
        mState = STATE_INIT;
    }
    return mState;
}

void CharaPathMove::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool CharaPathMove::IsActive() {
    return mState == STATE_ACTIVE;
}

void CharaPathMove::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("ShowPath", &mShowPath, 0, 0);
}

void CharaPathMove::PathChara::LoadMotions(const char* motionName, const std::vector<Event::String>& upperMotions,
                                        float speed) {
    if (mChara != 0) {
        mChara->GetModel()->LoadMotion(MOTION_ID::CH_SK01A, motionName);
        for (unsigned int i = 0; i < upperMotions.size(); i++) {
            mChara->GetModel()->LoadMotion(MOTION_ID::CH_EV01 + i, upperMotions[i].c_str());
        }
    }
    mSpeed = speed;
}

void CharaPathMove::PathChara::Start() {
    CharaPathMove* owner = mOwner;
    if (owner == 0) {
        return;
    }
    GmkChara* chara = mChara;
    if (chara == 0) {
        return;
    }
    if (owner->mPathPoint.size() >= 2) {
        chara->SetPosition(owner->mPathPoint[0]);
        mNextPoint++;
        atn::Vector3 dir = owner->mPathPoint[1] - owner->mPathPoint[0];
        mChara->SetRotation(atn::GetRotationFromDirection(dir));
    }
    int interval = mOwner->mUpperMotionInterval;
    // The interval can be 0, in the titles 5 and 7. A division by 0 gives 0 on the Wii, and so the whole number as the
    // remainder, but ends the program on a PC.
    int random = rand();
    mUpperMotionTimer = interval != 0 ? random % interval : random;
    mChara->GetModel()->SetActiveSetNum(1);
    mChara->GetModel()->SetMotionWeight(0, 1.0f);
    mChara->GetModel()->SetMotionSpeed(0, 1.0f);
    mChara->GetModel()->SetMotion(0, MOTION_ID::CH_SK01A, 0.0f, 1, 0, 0.1f, 1);
    mIsMoving = 1;
}

void CharaPathMove::PathChara::Update(int isPreMove) {
    CharaPathMove* owner = mOwner;
    if (owner == 0) {
        return;
    }
    if (mIsMoving == 1) {
        if (mChara != 0) {
            if (owner->mPathPoint.size() >= 2) {
                atn::Vector3 target = owner->mPathPoint[mNextPoint];
                atn::Vector3 diff = target - mChara->GetPosition();
                atn::Vector3 rot = mChara->GetRotation();
                float dist = diff.GetLength();
                float targetY = atn::GetRotationFromDirection(diff).y;
                float angleDiff = atn::NormalizeAngle(targetY - rot.y);
                if (atn::Abs(angleDiff) > atn::math::DegreeToRadian(2.0f)) {
                    angleDiff = angleDiff > 0.0f ? atn::math::DegreeToRadian(2.0f) : -atn::math::DegreeToRadian(2.0f);
                }
                rot.y += angleDiff;
                mChara->SetRotation(rot);
                atn::Vector3 pos = mChara->GetPosition();
                float speed = mSpeed;
                pos += mChara->GetDirection() * speed;
                mChara->SetPosition(pos);
                if (dist < 10.0f) {
                    mNextPoint++;
                    if (mNextPoint >= (int)owner->mPathPoint.size()) {
                        mNextPoint = 0;
                        if (mOwner->mIsLoop == 0) {
                            mIsMoving = 0;
                        }
                    }
                }
            } else {
                mChara->SetPosition(atn::Vector3(0.0f, -1000.0f, 0.0f));
                mChara->SetRotation(atn::constant::VEC3_ZERO);
            }
        }
        if (isPreMove == 0 && mOwner->mUpperMotion.size() != 0) {
            atn::Model* model = mChara->GetModel();
            mUpperMotionTimer++;
            int interval = mOwner->mUpperMotionInterval;
            if (mUpperMotionTimer >= interval + rand() % 100) {
                mUpperMotionTimer = 0;
                model->SetMotion(3, MOTION_ID::CH_EV01 + (rand() % mOwner->mUpperMotion.size()), 0.0f, 0, 0, 0.1f, 1);
            }
            if (model->GetMotionFrame(3) >= model->GetMotionEndFrame(3)) {
                model->ClearMotion(3, 0.0f);
            }
        }
    } else {
        mChara->SetPosition(atn::Vector3(0.0f, -1000.0f, 0.0f));
        mChara->SetRotation(atn::constant::VEC3_ZERO);
        mChara->GetModel()->ClearMotion(3, 0.0f);
        mUpperMotionTimer = 0;
    }
}

}  // namespace gmk
