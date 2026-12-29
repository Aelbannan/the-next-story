#include "GimmickManager.h"
#include "CharaTask.h"
#include "GimmickCommon.h"
#include "LoadSeTableTask.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/File.h"
#include "gmk/DropItem.h"
#include "gmk/SavePoint.h"

#include <boost/bind.hpp>
#include <stdio.h>
#include <string.h>

GimmickManager* GimmickManager::instance_;

GimmickManager* GimmickManager::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) GimmickManager(parent);
    }
    return instance_;
}

GimmickManager::GimmickManager(atn::Task* parent)
    : atn::Task(parent),
      mHead(0),
      mCount(0),
      mSeTableMapType(2),
      mSeTableMapId(0),
      mSeTableMapSubId(0),
      mLoadSeTableTask(0),
      mSeTableLoading(0),
      mState(0) {
    mMindowsFolder = mFolder.CreateFolder("GimmickManager");
    mKindFolders.Create(68, MEMORY_TAG_1);
    memset(&mKindFolders[0], 0, mKindFolders.size() * sizeof(atn::MindowsFolder*));
}

GimmickManager::~GimmickManager() {
    GimmickManager::instance_ = 0;
}

bool GimmickManager::Query() {
    if (mState == 0) {
        mState = 1;
        mSavePoint = gmk::SavePoint::SetTask(this, 63000, -1);
        mSavePoint->SetTaskPause(1);
        RemoveGimmick(mSavePoint);
        mDropItem = gmk::DropItem::SetTask(this, 18000, -1);
        mDropItem->SetTaskPause(1);
        RemoveGimmick(mDropItem);
    } else if (IsChildTaskAllQueried() != 0) {
        mSavePoint->FreezeTask();
        mDropItem->FreezeTask();
        return true;
    }
    return false;
}

void GimmickManager::Execute() {
    if (mSeTableLoading != 0) {
        if (mLoadSeTableTask->IsQueriedTask()) {
            mLoadSeTableTask->DeleteTask();
            mLoadSeTableTask = 0;
            mSeTableLoading = 0;
        }
    }
}

void GimmickManager::Draw() {
}

void GimmickManager::Start(const atn::Task* parent) {
    for (GimmickCommon* p = mHead; p != 0; p = p->GetNext()) {
        if (p->IsQueriedTask()) {
            if (parent == 0 || p->GetParent() == parent) {
                p->Start();
            }
        }
    }
}

void GimmickManager::AddGimmick(GimmickCommon* gimmick) {
    mCount++;
    if (mHead == 0) {
        mHead = gimmick;
    } else {
        mHead->AppendToList(gimmick);
    }
}

void GimmickManager::RemoveGimmick(GimmickCommon* gimmick) {
    if (mHead != 0) {
        if (mHead == gimmick) {
            GimmickCommon* next = mHead->GetNext();
            if (next != 0) {
                mHead = next;
            } else {
                mHead = 0;
            }
        } else {
            mHead->RemoveFromList(gimmick);
        }
    }
}

bool GimmickManager::HasReinforcePoint(const CharaTask* chara) {
    if (chara == 0 || !chara->IsSummoned()) {
        return false;
    }
    for (GimmickCommon* p = mHead; p != 0; p = p->mNext) {
        if (p->GetKind() == GimmickCommon::KIND_REINFORCE_POINT && p->GetState() != 1) {
            if (chara->GetScriptId() == p->GetInfo(9)) {
                return true;
            }
        }
    }
    return false;
}

void GimmickManager::PauseAll() {
    for (GimmickCommon* p = mHead; p != 0; p = p->GetNext()) {
        p->Pause();
    }
}

void GimmickManager::ResumeAll() {
    for (GimmickCommon* p = mHead; p != 0; p = p->GetNext()) {
        p->Resume();
    }
}

static inline bool MakeSeTableFileName(char* fileName, int mapType, int mapId, int mapSubId) {
    char groupName[32];
    if (MapTask::GetMapGroupName(groupName, mapType, mapId, mapSubId) != 0) {
        sprintf(fileName, "/database/gimmick/%s_se.csv\0", groupName);
        return true;
    }
    return false;
}

void GimmickManager::LoadSeTable(int mapType, int mapId, int mapSubId) {
    if (mSeTableMapType == mapType && mSeTableMapId == mapId && mSeTableMapSubId == mapSubId) {
        return;
    }
    char fileName[256];
    if (MakeSeTableFileName(fileName, mapType, mapId, mapSubId)) {
        if (atn::FileExist(fileName)) {
            mSeTable.clear();
            mSeTableLoading = 0;
            mLoadSeTableTask = LoadSeTableTask::SetTask(
                this, fileName, boost::bind(&GimmickManager::AddSeTable, this, _1));
            mSeTableMapType = mapType;
            mSeTableMapId = mapId;
            mSeTableMapSubId = mapSubId;
            mSeTableLoading = 1;
        }
    }
}

GimmickCommon* GimmickManager::FindGimmick(int id, int no) {
    for (GimmickCommon* p = mHead; p != 0; p = p->GetNext()) {
        if (id == p->GetId() && no == p->GetNo()) {
            return p;
        }
    }
    return 0;
}

atn::MindowsFolder* GimmickManager::GetMindowsFolder(int kind) {
    if (mMindowsFolder == 0) {
        return 0;
    }
    if (mKindFolders[kind] == 0) {
        char name[32];
        sprintf(name, "gm%03d\0", kind);
        mKindFolders[kind] = mMindowsFolder->AddFolder(name);
    }
    return mKindFolders[kind];
}
