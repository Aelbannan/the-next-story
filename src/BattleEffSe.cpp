// The files of battle_eff_se_table.csv. The class name BattleEffSe is in LastWorld_tools.rso
// (GetApplyEfp__11BattleEffSeFi), and the file stands between BattleCharaTask.cpp and BattleResult.cpp in the link
// order, where that name belongs.
#include "BattleEffSe.h"
#include "MapTask.h"

#include <stdio.h>
#include <string.h>

#include "MemoryTag.h"

static BattleEffSeFiles* sFiles;  // 0x8087F030, name descriptive: the files
static unsigned int sFileNum;  // 0x8087F034, name descriptive: number of elements
static int sMapType = MapTask::MAP_TYPE_DUNGEON;       // 0x8087D968, name descriptive: map type
static int sMapId;           // 0x8087F038, name descriptive: map id

void BattleEffSeFiles::LoadRequest() {
    if (mLoaded != 0) {
        return;
    }
    mLoaded = 1;

    const char* applyEfp = mData->mApplyEfp;
    if (strcmp(applyEfp, "") != 0) {
        mApplyEfp.LoadRequest(applyEfp);
    }
    const char* loopEfp = mData->mLoopEfp;
    if (strcmp(loopEfp, "") != 0) {
        mLoopEfp.LoadRequest(loopEfp);
    }
    const char* bulletEff = mData->mBulletEff;
    if (strcmp(bulletEff, "") != 0) {
        mBulletEff.LoadRequest(bulletEff);
    }
    const char* explodeEfp = mData->mExplodeEfp;
    if (strcmp(explodeEfp, "") != 0) {
        mExplodeEfp.LoadRequest(explodeEfp);
    }
    const char* applyCamera = mData->mApplyCamera;
    if (strcmp(applyCamera, "") != 0) {
        char path[256];
        sprintf(path, "/camera/battle/%s.xsca", applyCamera);
        mApplyCamera.LoadRequest(path);
    }
    const char* hitCamera = mData->mHitCamera;
    if (strcmp(hitCamera, "") != 0) {
        char path[256];
        sprintf(path, "/camera/battle/%s.xsca", hitCamera);
        mHitCamera.LoadRequest(path);
    }
}

void CreateBattleEffSe(int mapType, int mapId) {
    if (sFiles != 0) {
        delete[] sFiles;
        sFiles = 0;
        sFileNum = 0;
    }
    sMapType = mapType;
    sMapId = mapId;
    sFileNum = GetBattleEffSeNum();
    sFiles = new (MEMORY_TAG_1, "", "", 0) BattleEffSeFiles[sFileNum];
    for (unsigned int i = 0; i < sFileNum; i++) {
        BattleEffSeFiles& file = sFiles[i];
        file.mData = GetBattleEffSeByIndex(i);
        if (sMapType == MapTask::MAP_TYPE_TOWN && file.mData->mUsedInTown == 0) {
            continue;
        }
        if (sMapType == MapTask::MAP_TYPE_DUNGEON && sMapId < 255 && !IsEffSeOfMap(file.mData, sMapId)) {
            continue;
        }
        file.LoadRequest();
    }
}

void DeleteBattleEffSe() {
    if (sFiles != 0) {
        delete[] sFiles;
        sFiles = 0;
        sFileNum = 0;
    }
}

int IsLoadingBattleEffSe() {
    for (unsigned int i = 0; i < sFileNum; i++) {
        BattleEffSeFiles& file = sFiles[i];
        if (file.IsLoading()) {
            return 1;
        }
    }
    return 0;
}

void ChangeBattleEffSeMap(int mapType, int mapId) {
    if (sMapType == mapType && sMapId == mapId) {
        return;
    }
    if (sMapType == mapType && sMapType == MapTask::MAP_TYPE_TOWN) {
        return;
    }
    sMapType = mapType;
    sMapId = mapId;
    for (unsigned int i = 0; i < sFileNum; i++) {
        BattleEffSeFiles& file = sFiles[i];
        if (sMapType == MapTask::MAP_TYPE_TOWN) {
            // BUG: the other files are not requested, unlike in CreateBattleEffSe.
            if (file.mData->mUsedInTown == 0) {
                file.Release();
            }
        } else if (sMapId < 255 && !IsEffSeOfMap(file.mData, sMapId)) {
            file.Release();
        } else {
            file.LoadRequest();
        }
    }
}

BattleEffSeFiles* FindBattleEffSe(int id) {
    for (unsigned int i = 0; i < sFileNum; i++) {
        if (id == sFiles[i].mData->mId) {
            return &sFiles[i];
        }
    }
    return 0;
}

const atn::EfpFile* BattleEffSe::GetApplyEfp(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0 && !file->mApplyEfp.IsLoading() && file->mApplyEfp.mHandle.GetName() != 0) {
        return &file->mApplyEfp;
    }
    return 0;
}

const atn::EfpFile* BattleEffSe::GetLoopEfp(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0 && !file->mLoopEfp.IsLoading() && file->mLoopEfp.mHandle.GetName() != 0) {
        return &file->mLoopEfp;
    }
    return 0;
}

const atn::EffFile* BattleEffSe::GetBulletEff(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0 && !file->mBulletEff.IsLoading() && file->mBulletEff.mData != 0) {
        return &file->mBulletEff;
    }
    return 0;
}

const atn::EfpFile* BattleEffSe::GetExplodeEfp(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0 && !file->mExplodeEfp.IsLoading() && file->mExplodeEfp.mCore != 0) {
        return &file->mExplodeEfp;
    }
    return 0;
}

const char* GetApplySe(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0) {
        return file->mData->mApplySe;
    }
    return 0;
}

const char* GetLoopSe(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0) {
        return file->mData->mLoopSe;
    }
    return 0;
}

const char* GetShotSe(int id) {
    BattleEffSeFiles* file = FindBattleEffSe(id);
    if (file != 0) {
        return file->mData->mBulletSe;
    }
    return 0;
}
