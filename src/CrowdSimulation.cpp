#include "CrowdSimulation.h"

#include "AIManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "NpcTask.h"
#include "Random.h"
#include "atn/File.h"

#include <revolution/OS.h>
#include <stdlib.h>
#include <string.h>

CrowdSimulation* CrowdSimulation::sInstance;

CrowdSimulation* CrowdSimulation::SetTask(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types) {
    if (parent != 0) {
        sInstance = new (MEMORY_TAG_3, "", "", 0) CrowdSimulation(parent, types);
    }
    return sInstance;
}

CrowdSimulation::CrowdSimulation(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types)
    : atn::Task(parent), mFileSize(0), mTypes(types) {
    unsigned int count = 0;
    int chapterNo = -1;
    if (GameTask::instance_ != 0) {
        chapterNo = GameTask::instance_->GetChapterNo();
    }

    for (unsigned int i = 0; i < mTypes->size(); i++) {
        if (chapterNo >= 0 && (*mTypes)[i].mChapterMin >= 0 && (*mTypes)[i].mChapterMax > 0 &&
            (*mTypes)[i].mChapterMin <= (*mTypes)[i].mChapterMax) {
            if (chapterNo < (*mTypes)[i].mChapterMin || (*mTypes)[i].mChapterMax < chapterNo) {
                continue;
            }
        }
        count += (*mTypes)[i].mNum;
    }

    mPersons.Create(count, MEMORY_TAG_3);

    int index = 0;
    for (unsigned int i = 0; i < mTypes->size(); i++) {
        if (chapterNo >= 0 && (*mTypes)[i].mChapterMin >= 0 && (*mTypes)[i].mChapterMax > 0 &&
            (*mTypes)[i].mChapterMin <= (*mTypes)[i].mChapterMax) {
            if (chapterNo < (*mTypes)[i].mChapterMin || (*mTypes)[i].mChapterMax < chapterNo) {
                continue;
            }
        }
        for (unsigned int j = 0; j < (*mTypes)[i].mNum; j++) {
            int point = AIManager::instance_->GetRandomMovePoint((*mTypes)[i].mAreaID, 0);
            mPersons[index].mTypeNo = i;
            mPersons[index].mPoint = point;
            mPersons[index].mDestPoint = point;
            mPersons[index].mNpc = 0;
            mPersons[index].mDirection = atn::Vector3(0.0f, RANDOM_RATE() * 2.0f - 1.0f, 0.0f);
            mPersons[index].mPosition = GameTask::instance_->GetCurrentScene()->GetRandomMovePosition(point);
            mPersons[index].mDPos = atn::Vector3(0.0f, 0.0f, 0.0f);
            index++;
        }
    }
}

CrowdSimulation::~CrowdSimulation() {
    sInstance = 0;
}

bool CrowdSimulation::Query() {
    return IsChildTaskAllQueried();
}

void CrowdSimulation::Execute() {
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (!scene->IsQueriedTask()) {
        return;
    }

    for (unsigned int i = 0; i < mPersons.size(); i++) {
        Person& person = mPersons[i];
        if (person.mPoint <= 0) {
            continue;
        }

        if (person.mNpc == 0) {
            if (person.mPoint == person.mDestPoint || person.mPoint <= 0 || person.mDestPoint <= 0) {
                person.mDestPoint = AIManager::instance_->FindMovePointInDirection(
                    person.mPoint, person.mPosition, person.mDirection.y, (*mTypes)[person.mTypeNo].mAreaID, 360.0f,
                    100.0f, 10000.0f, 0, 1);
                if (person.mDestPoint != 0 && person.mPoint != person.mDestPoint) {
                    int next = scene->GetNextPoint(person.mPoint, person.mDestPoint);
                    person.mDPos = scene->GetRandomMovePosition(next);
                    person.mDirection = (person.mDPos - person.mPosition).GetNormalize();
                }
            } else {
                float radius = scene->GetMovePointByNo(person.mDestPoint)->mRadius;
                float radiusSq = radius * radius;
                if ((person.mDPos - person.mPosition).GetSquareLength() < radiusSq) {
                    person.mPoint = scene->GetNextPoint(person.mPoint, person.mDestPoint);
                    person.mDPos = scene->GetRandomMovePosition(person.mPoint);
                    person.mDirection = (person.mDPos - person.mPosition).GetNormalize();
                } else {
                    person.mPosition += person.mDirection * (*mTypes)[person.mTypeNo].mMoveSpeed;
                }
            }
        } else {
            person.mPosition = person.mNpc->GetPosition();
        }
    }
}

void CrowdSimulation::Draw() {}

// Removed by the linker. Reconstructed from the text at 0x8073CD39 and the unused members at +0x48 and +0x4C; the name
// and body are not proven.
bool CrowdSimulation::LoadFile(const char* name) {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(name, size, false);
    if (data == 0 || size > sizeof(mFileData)) {
        OSReport("Error reading crowd file '%s'", name);
        atn::FileFreeBuffer(data, false);
        return false;
    }
    memcpy(mFileData, data, size);
    mFileSize = size;
    atn::FileFreeBuffer(data, false);
    return true;
}
