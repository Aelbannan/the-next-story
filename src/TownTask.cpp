#include "TownTask.h"

#include "Config.h"
#include "GameTask.h"
#include "MapPartsRain.h"
#include "MiniMapTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "TownTpcLoader.h"
#include "atn/File.h"
#include "atn/MemoryManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

TownTask* TownTask::instance_;

// Removed by the linker. Reconstructed from the empty text at 0x80763DFC, which stands in front of that of the
// constructor. The name and the parameters are in LastWorld_tools.rso, where ViewTown starts a town with a file name.
// The body is not proven; the model is MapTask::SetTask.
TownTask* TownTask::SetTask(atn::Task* parent, const char* fileName) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) TownTask(parent, fileName);
    }
    return 0;
}

// Removed by the linker with SetTask, its only user; not proven. MapTask has the same two constructors in this order.
TownTask::TownTask(atn::Task* parent, const char* fileName)
    : MapTask(parent, fileName), mIsMapRead(0), mIsFirst(1), mIsWaiting(0), mWaitFrame(2), mPositionKind(0),
      mBlockSize(50.0f), mWidth(0), mHeight(0), mOrigin(0.0f, 0.0f, 0.0f), mBlockScale(1.1f),
      mPosition(0.0f, 0.0f, 0.0f), mBlockX(0), mBlockY(0), mLoadWidth(3), mLoadHeight(3) {
    instance_ = this;
    mIsTown = 1;
    mMiniMap = MiniMapTask::SetTask(this, "boot/minimap_town.csv");
}

// 0x805B6C60
TownTask::TownTask(atn::Task* parent, int type, int id, int subId)
    : MapTask(parent, type, id, subId), mIsMapRead(0), mIsFirst(1), mIsWaiting(0), mWaitFrame(2), mPositionKind(0),
      mBlockSize(50.0f), mWidth(0), mHeight(0), mOrigin(0.0f, 0.0f, 0.0f), mBlockScale(1.1f),
      mPosition(0.0f, 0.0f, 0.0f), mBlockX(0), mBlockY(0), mLoadWidth(3), mLoadHeight(3) {
    instance_ = this;
    mIsTown = 1;
    mMiniMap = MiniMapTask::SetTask(this, "boot/minimap_town.csv");
}

// 0x805B6EB0
TownTask::~TownTask() {
    instance_ = 0;
}

// 0x805B7220
bool TownTask::Query() {
    if (mMapFile.IsLoading()) {
        return false;
    }
    if (mIsMapRead == 0) {
        mIsMapRead = 1;
        ReadTownFile();
        atn::MindowsFolder* folder = mTownMindows.CreateFolder("Town");
        folder->AddInt("Width", &mLoadWidth, 1, 3, 1, 0, 0);
        folder->AddInt("Height", &mLoadHeight, 1, 3, 1, 0, 0);
    }
    if (mIsWaiting != 0) {
        return false;
    }
    if (mIsFirst != 0) {
        UpdateBlocks(1);
        mIsFirst = 0;
    }
    if (MapTask::Query()) {
        for (MapPartsBase* part = mParts; part != 0; part = part->GetNext()) {
            if (part->GetType() == MapPartsBase::TYPE_LOCATOR_SET) {
                static_cast<MapPartsLocatorSet*>(part)->SetScene(atn::RenderManager::instance_->GetMainScene());
            }
        }
        return true;
    }
    return false;
}

// 0x805B739C
void TownTask::Execute() {
    mWaitFrame--;
    switch (mPositionKind) {
    case 0:
        mPosition = atn::RenderManager::instance_->GetCamera().GetTarget();
        break;
    case 1:
        mPosition = atn::RenderManager::instance_->GetCamera().GetPosition();
        break;
    }
    if (GameTask::instance_ != 0 &&
        (GameTask::instance_->mCamera.mMode == GameCamera::MODE_SHOOT ||
         GameTask::instance_->mCamera.mMode == GameCamera::MODE_CROUCH)) {
        mPosition = PlayerManager::instance_->GetCharaTop()->GetPosition();
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_EVENT && mWaitFrame < 0) {
        UpdateBlocks(0);
    }
    MapTask::Execute();

    // The blocks use the scene of this map.
    MapPartsArea* area = GetCurrentArea();
    if (area != 0) {
        for (unsigned int i = 0; i < 9; i++) {
            // There is no map for these blocks.
            if ((mBlocks[i].mX == 0 && mBlocks[i].mY == 3) || (mBlocks[i].mX == 0 && mBlocks[i].mY == 4) ||
                (mBlocks[i].mX == 1 && mBlocks[i].mY == 4)) {
                continue;
            }
            MapTask* map = mBlocks[i].mMap;
            if (map == 0 || !map->IsQueriedTask()) {
                continue;
            }
            MapPartsArea* blockArea = map->GetCurrentArea();
            for (unsigned int j = 0; j < (blockArea->GetAreas().size() > 1 ? 1 : blockArea->GetAreas().size()); j++) {
                const MapArea* from = area->GetArea(j);
                MapArea* to = blockArea->GetAreas()[j];
                to->mScene.mAmbient = from->mScene.GetAmbientLight();
                to->mScene.mLightSurround = from->mScene.GetLightSurround();
                *to->mScene.GetLight(0) = *from->mScene.GetLight(0);
                to->mScene.mFog = from->mScene.GetFog();
                to->mScene.SetShadowParams(from->mScene.GetShadow());
                to->mScene.SetGodRay(from->mScene.GetGodRay());
                to->mScene.SetColorMatrix(from->mScene.GetColorMatrix());
                to->mScene.mHasRain = 1;
                to->mScene.mRain = from->mScene.mRain;
                to->mScene.mHasHaze = 1;
                to->mScene.mHaze = from->mScene.GetHaze();
            }
        }
        // The rain stays around the position.
        if (mBlendArea != 0) {
            for (unsigned int i = 0; i < mBlendArea->GetAreas().size(); i++) {
                atn::AABB box = mBlendArea->GetAreas()[i]->mRain->mRain.mBox;
                atn::AABB old = box;
                atn::Vector3 size = box.mMax - box.mMin;
                box.mMin = mPosition - size * 0.5f;
                box.mMax = mPosition + size * 0.5f;
                box.mMin.y = old.mMin.y;
                box.mMax.y = old.mMax.y;
                mBlendArea->GetArea(i)->mRain->mRain.mBox = box;
            }
        }
    }
    if (atn::RenderManager::instance_->GetScene()->mCloudMapOverride == 0) {
        if (atn::RenderManager::instance_->GetMainScene()->GetCloudMap() != 0) {
            atn::RenderManager::instance_->GetMainScene()->GetCloudMap()->Update();
        }
    }
}

// 0x805B7B08
void TownTask::StartLoad(atn::Vector3 position) {
    mIsWaiting = 0;
    mPosition = position;
}

// 0x805B7B24
void TownTask::Draw() {
    MapTask::Draw();
}

// Reads the blocks of one line. Inlined in TownTask::ReadTownFile, the name is descriptive.
static inline void ReadVisibleSet(const TownTask* town, atn::CsvTab& csv, std::map<int, TownTask::VisibleSet>& map) {
    const char* cell = csv.GetNextCell();
    int x = -1;
    int y = -1;
    int count = 0;
    TownTask::VisibleSet set;
    do {
        sscanf(cell, "%02d_%02d", &x, &y);
        set.mCells[count++] = y * town->mWidth + x;
        cell = csv.GetNextCell();
    } while (strcmp("", cell) != 0);
    map[set.mCells[0]] = set;
}

// 0x805B7B28
void TownTask::ReadTownFile() {
    atn::CsvTab csv(mMapFile.GetBuffer(), mMapFile.GetSize());
    do {
        const char* word = csv.GetNextCell();
        if (strcmp(word, "MAPS") == 0) {
            mPath = csv.GetNextCell();
        } else if (strcmp(word, "PATTERN") == 0) {
            mPattern = csv.GetNextCell();
        } else if (strcmp(word, "SIZE") == 0) {
            mWidth = atoi(csv.GetNextCell());
            mHeight = atoi(csv.GetNextCell());
            mBlockSize = atof(csv.GetNextCell());
        } else if (strcmp(word, "ORIGIN") == 0) {
            mOrigin.x = atof(csv.GetNextCell());
            mOrigin.y = atof(csv.GetNextCell());
            mOrigin.z = atof(csv.GetNextCell());
        } else if (strcmp(word, "BLOCKVIS") == 0) {
            ReadVisibleSet(this, csv, mVisible);
        } else if (strcmp(word, "BLOCKSHOW") == 0) {
            ReadVisibleSet(this, csv, mShow);
        }
    } while (csv.NextLine() != 0);
}

// 0x805B8114
void TownTask::GetBlockIndex(const atn::Vector3& position, int* x, int* y) {
    atn::Vector3 offset = position - mOrigin;
    atn::Vector3 block = offset / mBlockSize;
    *x = block.x;
    *y = block.z;
    // BUG: the last block is mWidth - 1 and mHeight - 1.
    *x = atn::Clamp(*x, 0, mWidth);
    *y = atn::Clamp(*y, 0, mHeight);
}

// 0x805B81F4
atn::Vector3 TownTask::GetBlockCenter(int x, int y) const {
    atn::Vector3 center;
    center.x = x * mBlockSize + 0.5f * mBlockSize;
    center.y = 0.0f;
    center.z = y * mBlockSize + 0.5f * mBlockSize;
    return center + mOrigin;
}

// 0x805B8280
TownTask::VisibleSet TownTask::GetVisibleBlocks(int x, int y, int first) {
    VisibleSet set;
    if (first != 0 && GameTask::instance_ != 0 && GameTask::instance_->IsQueriedTask() &&
        GameTask::instance_->GetNextSceneInfo().mSaveData == 0) {
        atn::Vector3 difference = mPosition - atn::Vector3(104.0f, 0.0f, 235.0f);
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 900.0f && GameTask::instance_ != 0 &&
            GameTask::instance_->GetGlobalFlag(0x713) != 0) {
            set.mCells[0] = 2 * mWidth + 3;
            set.mCells[1] = 2 * mWidth + 2;
            set.mCells[2] = 2 * mWidth + 4;
            set.mCells[3] = 3 * mWidth + 2;
            set.mCells[4] = 3 * mWidth + 3;
            set.mCells[5] = -1;
            set.mCells[6] = -1;
            set.mCells[7] = -1;
            set.mCells[8] = -1;
            return set;
        }
        difference = mPosition - atn::Vector3(186.0f, 0.0f, -893.0f);
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 2500.0f) {
            set.mCells[0] = 0 * mWidth + 3;
            set.mCells[1] = 1 * mWidth + 2;
            set.mCells[2] = 1 * mWidth + 3;
            set.mCells[3] = 1 * mWidth + 4;
            set.mCells[4] = 2 * mWidth + 3;
            set.mCells[5] = -1;
            set.mCells[6] = -1;
            set.mCells[7] = -1;
            set.mCells[8] = -1;
            return set;
        }
        difference = mPosition - atn::Vector3(-751.0f, 0.0f, -213.0f);
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 3600.0f) {
            set.mCells[0] = 2 * mWidth + 1;
            set.mCells[1] = 1 * mWidth + 0;
            set.mCells[2] = 1 * mWidth + 1;
            set.mCells[3] = 2 * mWidth + 0;
            // The block of mCells[0] again.
            set.mCells[4] = 2 * mWidth + 1;
            set.mCells[5] = 2 * mWidth + 2;
            set.mCells[6] = -1;
            set.mCells[7] = -1;
            set.mCells[8] = -1;
            return set;
        }
        difference = mPosition - atn::Vector3(964.0f, 0.0f, 189.0f);
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 900.0f) {
            set.mCells[0] = 2 * mWidth + 4;
            set.mCells[1] = 1 * mWidth + 4;
            set.mCells[2] = 3 * mWidth + 4;
            set.mCells[3] = 1 * mWidth + 5;
            set.mCells[4] = 2 * mWidth + 5;
            set.mCells[5] = 3 * mWidth + 5;
            set.mCells[6] = -1;
            set.mCells[7] = -1;
            set.mCells[8] = -1;
            return set;
        }
        difference = mPosition - atn::Vector3(698.0f, 0.0f, -409.0f);
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 900.0f) {
            set.mCells[0] = 1 * mWidth + 4;
            set.mCells[1] = 1 * mWidth + 3;
            set.mCells[2] = 2 * mWidth + 3;
            set.mCells[3] = 2 * mWidth + 4;
            set.mCells[4] = 1 * mWidth + 5;
            set.mCells[5] = 2 * mWidth + 5;
            set.mCells[6] = -1;
            set.mCells[7] = -1;
            set.mCells[8] = -1;
            return set;
        }
    }
    if (mPosition.y < 45.0f) {
        if (x == 4 && y == 2) {
            set.mCells[0] = 2 * mWidth + 4;
            set.mCells[1] = 1 * mWidth + 3;
            set.mCells[2] = 2 * mWidth + 3;
            set.mCells[3] = 3 * mWidth + 3;
            set.mCells[4] = 1 * mWidth + 4;
            set.mCells[5] = 3 * mWidth + 4;
            set.mCells[6] = 1 * mWidth + 5;
            set.mCells[7] = 2 * mWidth + 5;
            set.mCells[8] = 2 * mWidth + 2;
            return set;
        }
    } else {
        if (x == 4 && y == 2) {
            atn::Vector3 center = GetBlockCenter(x, y);
            if (mPosition.x < center.x && mPosition.z > center.z) {
                set.mCells[0] = 2 * mWidth + 4;
                set.mCells[1] = 2 * mWidth + 2;
                set.mCells[2] = 2 * mWidth + 3;
                set.mCells[3] = 3 * mWidth + 3;
                set.mCells[4] = 1 * mWidth + 4;
                set.mCells[5] = 3 * mWidth + 4;
                set.mCells[6] = 3 * mWidth + 2;
                set.mCells[7] = 2 * mWidth + 5;
                set.mCells[8] = 3 * mWidth + 5;
                return set;
            }
        }
        if (x == 2 && y == 2) {
            atn::Vector3 center = GetBlockCenter(x, y);
            if (mPosition.x > center.x && mPosition.z < center.z) {
                set.mCells[0] = 2 * mWidth + 2;
                set.mCells[1] = 0 * mWidth + 3;
                set.mCells[2] = 1 * mWidth + 1;
                set.mCells[3] = 2 * mWidth + 1;
                set.mCells[4] = 1 * mWidth + 2;
                set.mCells[5] = 3 * mWidth + 2;
                set.mCells[6] = 1 * mWidth + 3;
                set.mCells[7] = 2 * mWidth + 3;
                set.mCells[8] = 3 * mWidth + 3;
                return set;
            }
        }
        if (x == 3 && y == 1) {
            atn::Vector3 difference(480.0f, 0.0f, -521.0f);
            difference -= mPosition;
            difference.y = 0.0f;
            if (difference.GetSquareLength() < 22500.0f) {
                set.mCells[0] = 1 * mWidth + 3;
                set.mCells[1] = 2 * mWidth + 5;
                set.mCells[2] = 1 * mWidth + 2;
                set.mCells[3] = 2 * mWidth + 2;
                set.mCells[4] = 0 * mWidth + 3;
                set.mCells[5] = 2 * mWidth + 3;
                set.mCells[6] = 1 * mWidth + 4;
                set.mCells[7] = 2 * mWidth + 4;
                set.mCells[8] = 1 * mWidth + 5;
                return set;
            }
        }
        if (x == 4 && y == 3) {
            atn::Vector3 difference(535.0f, 0.0f, 245.0f);
            difference -= mPosition;
            difference.y = 0.0f;
            if (difference.GetSquareLength() < 4900.0f) {
                set.mCells[0] = 3 * mWidth + 4;
                set.mCells[1] = 2 * mWidth + 2;
                set.mCells[2] = 2 * mWidth + 3;
                set.mCells[3] = 3 * mWidth + 3;
                set.mCells[4] = 1 * mWidth + 4;
                set.mCells[5] = 2 * mWidth + 4;
                set.mCells[6] = 3 * mWidth + 2;
                set.mCells[7] = 2 * mWidth + 5;
                set.mCells[8] = 3 * mWidth + 5;
                return set;
            }
        }
    }
    std::map<int, VisibleSet>::iterator it = mVisible.find(y * mWidth + x);
    if (it != mVisible.end()) {
        return it->second;
    }
    int* cell = set.mCells;
    *cell++ = y * mWidth + x;
    for (int i = x - mLoadWidth / 2; i <= x + mLoadWidth / 2; i++) {
        if (i < 0 || i >= mWidth) {
            continue;
        }
        for (int j = y - mLoadHeight / 2; j <= y + mLoadHeight / 2; j++) {
            if (j < 0 || j >= mHeight) {
                continue;
            }
            if (i == x && j == y) {
                continue;
            }
            *cell++ = j * mWidth + i;
        }
    }
    return set;
}

// 0x805B8DB8
void TownTask::UpdateBlocks(int first) {
    if (Config::instance_->mTownAllLoad != 0) {
        if (mIsFirst != 0) {
            for (int x = 0; x < 6; x++) {
                for (int y = 0; y < 5; y++) {
                    char name[256];
                    char path[256];
                    sprintf(name, mPattern.c_str(), x, y);
                    sprintf(path, "%s/%s.map", mPath.c_str(), name);
                    if (atn::FileExist(path)) {
                        MapTask* map = MapTask::SetTask(this, path);
                        if (map != 0) {
                            map->mIsRenderLocked = 1;
                        }
                        if (GameTask::instance_ != 0) {
                            TownTpcLoader::SetTask(this, x, y, 0);
                        }
                    }
                }
            }
        }
        return;
    }

    int x;
    int y;
    GetBlockIndex(mPosition, &x, &y);
    if ((mBlockX != x || mBlockY != y) && !IsInBlock(mBlockX, mBlockY, mBlockScale)) {
        mBlockX = x;
        mBlockY = y;
    }

    for (int i = 0; i < 9; i++) {
        mBlocks[i].mActive = 0;
    }
    VisibleSet set = GetVisibleBlocks(mBlockX, mBlockY, first);
    for (int i = 0; i < 9; i++) {
        const Block& block = mBlocks[i];
        int cell = block.mY * mWidth + block.mX;
        for (int j = 0; j < 9; j++) {
            if (set.mCells[j] == -1) {
                break;
            }
            if (cell == set.mCells[j]) {
                mBlocks[i].mActive = 1;
            }
        }
    }
    for (int i = 0; i < 9; i++) {
        Block& block = mBlocks[i];
        if (block.mActive == 0 && block.mMap != 0) {
            block.mMap->DeleteTask();
            block.mMap = 0;
            if (block.mLoader != 0) {
                block.mLoader->DeleteNpcs();
                block.mLoader = 0;
            }
        }
    }
    for (int i = 0; i < 9; i++) {
        if (set.mCells[i] < 0) {
            continue;
        }
        int blockY = set.mCells[i] / mWidth;
        int blockX = set.mCells[i] - blockY * mWidth;
        if ((blockX == 0 && blockY == 3) || (blockX == 0 && blockY == 4) || (blockX == 1 && blockY == 4)) {
            continue;
        }
        int loaded = 0;
        for (int j = 0; j < 9; j++) {
            const Block& block = mBlocks[j];
            if (block.mActive != 0 && block.mY == blockY && block.mX == blockX && block.mMap != 0) {
                loaded = 1;
                break;
            }
        }
        if (loaded != 0) {
            continue;
        }
        for (int j = 0; j < 9; j++) {
            Block& block = mBlocks[j];
            if (block.mActive != 0) {
                continue;
            }
            char name[256];
            char path[256];
            sprintf(name, mPattern.c_str(), blockX, blockY);
            sprintf(path, "%s/%s.map", mPath.c_str(), name);
            if (atn::FileExist(path)) {
                block.mX = blockX;
                block.mY = blockY;
                block.mActive = 1;
                block.mMap = MapTask::SetTask(this, path);
                if (block.mMap != 0) {
                    block.mMap->mIsRenderLocked = 1;
                }
                if (GameTask::instance_ != 0) {
                    block.mLoader = TownTpcLoader::SetTask(this, blockX, blockY, first != 0 ? 0 : block.mMap);
                }
            }
            break;
        }
    }

    // Freezes the blocks that cannot be seen.
    std::map<int, VisibleSet>::iterator it = mShow.find(mBlockY * mWidth + mBlockX);
    if (mBlockX == 4 && mBlockY == 3) {
        atn::Vector3 difference(535.0f, 0.0f, 245.0f);
        difference -= mPosition;
        difference.y = 0.0f;
        if (difference.GetSquareLength() < 4900.0f) {
            it = mShow.end();
        }
    }
    if (it != mShow.end()) {
        const VisibleSet& show = it->second;
        for (int i = 0; i < 9; i++) {
            Block& block = mBlocks[i];
            if (block.mMap != 0 && block.mMap->IsQueriedTask()) {
                block.mMap->FreezeTask();
            }
        }
        for (int i = 0; i < 9; i++) {
            int cell = show.mCells[i];
            if (cell < 0) {
                continue;
            }
            int blockY = cell / mWidth;
            int blockX = cell - blockY * mWidth;
            for (int j = 0; j < 9; j++) {
                Block& block = mBlocks[j];
                if (block.mActive != 0 && block.mY == blockY && block.mX == blockX && block.mMap != 0) {
                    block.mMap->MeltTask();
                    break;
                }
            }
        }
    } else {
        for (int i = 0; i < 9; i++) {
            Block& block = mBlocks[i];
            if (block.mMap != 0) {
                block.mMap->MeltTask();
            }
        }
    }
}

// 0x805B96AC
int TownTask::IsBlockReady(const atn::Vector3& position) {
    int x;
    int y;
    const MapTask* map;
    GetBlockIndex(position, &x, &y);
    if (x == 2 && y == 0) {
        return 1;
    }
    for (int i = 0; i < 9; i++) {
        const Block& block = mBlocks[i];
        map = block.mMap;
        if (map != 0 && block.mX == x && block.mY == y) {
            return map->IsQueriedTask();
        }
    }
    return 0;
}
