#include "atn/Loader.h"

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/D2A_Task.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/LH_Binary.h"
#include "atn/MemoryManager.h"
#include "atn/NandManager.h"
#include "atn/PackFile.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"

#include <algorithm>
#include <revolution/DVD.h>
#include <stdio.h>
#include <string.h>

namespace atn {

Loader* Loader::sInstance;

bool Loader::ExistsOnDVD(const char* name) {
    std::string path = name;
    ConvertPathChar(path);
    return DVDConvertPathToEntrynum(path.c_str()) != -1;
}

std::string FindFilePath(const std::string& name) {
    std::string path = name[0] == '/' ? std::string(name.c_str() + 1) : name;
    if (Loader::Order() != 0 && !Loader::Order()->IsAddTypeDirectory()) {
        return path;
    }

    std::string extension = FileGetExtension(path);
    if (Loader::Order() != 0 && Loader::Order()->IsUseTestDirectory()) {
        std::string leaf = FileGetLeaf(path);
        FileList list;
        GetFileList(list, Loader::Order()->GetTestDirectory(), extension.c_str(),
                    FileList::LIST_RECURSIVE | FileList::LIST_FULL_PATH);
        int index = list.Find(leaf.c_str(), 0);
        if (index >= 0) {
            return list.GetStrings(index);
        }
    }
    if (Loader::Order() != 0 && !Loader::Order()->GetOverrideDirectory().empty()) {
        char localName[0x100];
        Loader::Order()->ReplaceLanguage(localName, path.c_str());
        std::string overridePath = Loader::Order()->GetOverrideDirectory() + "/" + localName;
        if (Loader::ExistsOnDVD(overridePath.c_str())) {
            return overridePath;
        }
    }

    const char* directory = 0;
    if (extension == "model") {
        directory = "data/model/";
    } else if (extension == "texture") {
        directory = "data/texture/";
    } else if (extension == "shader") {
        directory = "data/shader/";
    } else if (extension == "efp") {
        directory = "data/efp/";
    } else if (extension == "eff") {
        directory = "data/eff/";
    } else if (extension == "effconfig") {
        directory = "data/effectconfig/";
    } else if (extension == "hocb" || extension == "hcb") {
        directory = "data/collision/";
    } else if (extension == "building") {
        directory = "data/building/";
    } else if (extension == "locator") {
        directory = "data/locator/";
    } else if (extension == "gmk") {
        directory = "data/gimmick/";
    } else if (extension == "motion") {
        directory = "data/motion/";
    } else if (extension == "area") {
        directory = "data/area/";
    } else if (extension == "map" || extension == "twn") {
        directory = "data/map/";
    } else if (extension == "chr") {
        directory = "data/character/";
    } else if (extension == "d2b") {
        directory = "data/d2anime/";
    } else if (extension == "material") {
        directory = "data/material/";
    }
    if (directory != 0) {
        return directory + FileGetLeaf(path);
    }
    return path;
}

void GetOpenPath(char* path, const char* name) {
    name = name[0] == '/' ? name + 1 : name;
    Loader* loader = Loader::Order();
    if (loader != 0 && !loader->IsAddTypeDirectory()) {
        strcpy(path, name);
        return;
    }
    const char* extension = strrchr(name, '.');
    if (extension == 0) {
        strcpy(path, name);
        return;
    }

    if (loader != 0 && Loader::Order()->IsUseTestDirectory()) {
        std::string leaf = FileGetLeaf(name);
        FileList list;
        GetFileList(list, Loader::Order()->GetTestDirectory(), extension + 1,
                    FileList::LIST_RECURSIVE | FileList::LIST_FULL_PATH);
        int index = list.Find(leaf.c_str(), 0);
        if (index >= 0) {
            strcpy(path, list.GetStrings(index));
            return;
        }
    }
    if (Loader::Order() != 0 && !Loader::Order()->GetOverrideDirectory().empty()) {
        char localName[0x100];
        Loader::Order()->ReplaceLanguage(localName, name);
        std::string overridePath = Loader::Order()->GetOverrideDirectory() + "/" + localName;
        if (Loader::ExistsOnDVD(overridePath.c_str())) {
            strcpy(path, overridePath.c_str());
            return;
        }
    }

    const char* directory = 0;
    if (strcmp(extension + 1, "model") == 0) {
        directory = "data/model/";
    } else if (strcmp(extension + 1, "texture") == 0) {
        directory = "data/texture/";
    } else if (strcmp(extension + 1, "shader") == 0) {
        directory = "data/shader/";
    } else if (strcmp(extension + 1, "efp") == 0) {
        directory = "data/efp/";
    } else if (strcmp(extension + 1, "eff") == 0) {
        directory = "data/eff/";
    } else if (strcmp(extension + 1, "effconfig") == 0) {
        directory = "data/effectconfig/";
    } else if (strcmp(extension + 1, "hocb") == 0 || strcmp(extension + 1, "hcb") == 0) {
        directory = "data/collision/";
    } else if (strcmp(extension + 1, "building") == 0) {
        directory = "data/building/";
    } else if (strcmp(extension + 1, "locator") == 0) {
        directory = "data/locator/";
    } else if (strcmp(extension + 1, "gmk") == 0) {
        directory = "data/gimmick/";
    } else if (strcmp(extension + 1, "motion") == 0) {
        directory = "data/motion/";
    } else if (strcmp(extension + 1, "area") == 0) {
        directory = "data/area/";
    } else if (strcmp(extension + 1, "map") == 0 || strcmp(extension + 1, "twn") == 0) {
        directory = "data/map/";
    } else if (strcmp(extension + 1, "chr") == 0) {
        directory = "data/character/";
    } else if (strcmp(extension + 1, "d2b") == 0) {
        directory = "data/d2anime/";
    } else if (strcmp(extension + 1, "material") == 0) {
        directory = "data/material/";
    }
    if (directory != 0) {
        const char* slash = strrchr(name, '/');
        const char* backslash = strrchr(name, '\\');
        if (slash < backslash) {
            slash = backslash;
        }
        sprintf(path, "%s%s", directory, slash != 0 ? slash + 1 : name);
    } else {
        strcpy(path, name);
    }
}

Loader* Loader::SetTask(Task* parent) {
    if (sInstance == 0 && parent != 0) {
        sInstance = new (MEMORY_TAG_1, "", "", 0) Loader(parent);
    }
    return sInstance;
}

Loader::Loader(Task* parent)
    : Task(parent),
      mDiscFirst(0),
      mCoreReleased(0),
      mLoadingTask(0),
      mLoadingScreenTime(0),
      mLoadingSpeedUpWait(60),
      mBatteryTested(0),
      mBatteryLow(0),
      mLoadingScreenEnabled(1),
      mUnk3EF8(1),
      mUnk3EFC("/"),
      mTestDirectory("/test"),
      mUseTestDirectory(0),
      mAddTypeDirectory(1) {
    InitDVD();
}

Loader::~Loader() {
    ShutdownDVD();
    sInstance = 0;
}

void Loader::ReplaceLanguage(char* dest, const char* name) {
    strcpy(dest, name);
    char* language = strstr(dest, "_xx.");
    if (language != 0) {
        strncpy(language, "_jp.", 4);
    }
}

char* Loader::ReadFile(const char* name, int* size, int align) {
    LH_Binary file;
    file.LoadRequestWait(name);
    *size = file.GetSize();
    char* buffer = (char*)MemoryManager::Instance()->Alloc(*size, MEMORY_TAG_2, "", "", 0);
    memcpy(buffer, file.GetBuffer(), file.GetSize());
    file.Release();
    return buffer;
}

void Loader::FreeFile(void* buffer) {
    if (buffer != 0) {
        MemoryManager::Instance()->Free(buffer);
    }
}

bool Loader::Query() {
    return IsChildTaskAllQueried();
}

void Loader::Execute() {
    UpdateDVD();
    std::list<LoadCore*>::iterator it = mRequests.begin();
    if (it != mRequests.end()) {
        while (it != mRequests.end()) {
            LoadCore* core = *it;
            if (core->GetState() == LoadHandle::STATE_READ) {
                core->Setup();
            }
            bool waiting = IsWaiting(core);
            if (!waiting &&
                (core->GetState() == LoadHandle::STATE_READY || core->GetState() == LoadHandle::STATE_ERROR)) {
                if (core->mRefCount == 0) {
                    delete core;
                } else {
                    AddCore(core);
                }
                it = mRequests.erase(it);
            } else if (!waiting && core->GetState() == LoadHandle::STATE_DELETED) {
                delete core;
                it = mRequests.erase(it);
            } else {
                ++it;
            }
        }
    }

    int count = 0;
    for (std::list<PreloadWaitFile>::iterator it = mWaitFiles.begin(); it != mWaitFiles.end();) {
        if (it->GetPack()->IsLoaded()) {
            LoadFromPack(it->GetPack(), it->mCore, it->mName.c_str(), it->mIndex);
            it = mWaitFiles.erase(it);
            count++;
            if (count > 0x30) {
                break;
            }
        } else if (it->mCore->mRefCount <= 0) {
            mRequests.erase(std::find_if(mRequests.begin(), mRequests.end(), NameCrcEqual(it->mCore->mNameCrc)));
            delete it->mCore;
            it = mWaitFiles.erase(it);
        } else {
            ++it;
        }
    }
}

void Loader::Draw() {
    if (mLoadingTask != 0 && mLoadingTask->IsQueriedTask()) {
        if (mLoadingScreenEnabled == 0) {
            HideLoading();
        }
        if (mLoadingScreenTime > 0) {
            mLoadingTask->SetTimerStep(1.0f);
            if (--mLoadingSpeedUpWait < 0 && Pad::instance_ != 0 && Pad::instance_->On(Pad::PORT_0, Pad::KEY_A)) {
                mLoadingTask->SetTimerStep(3.0f);
            }
            mLoadingScreenTime--;
            if (mLoadingTask->IsFreezeTask() &&
                (NandManager::instance_ == 0 || !NandManager::instance_->IsActive())) {
                mLoadingTask->MeltTask();
                mLoadingTask->SetLayer(RenderManager::LAYER_DEBUG);
                if (GraphicsDevice::instance_ != 0) {
                    if (GraphicsDevice::instance_->mIsWide) {
                        mLoadingTask->GetVars().SetVariableFloat("ofsX", 0.0f);
                        mLoadingTask->GetVars().SetVariableFloat("ofsY", 0.0f);
                    } else {
                        mLoadingTask->GetVars().SetVariableFloat("ofsX", 5.0f);
                        mLoadingTask->GetVars().SetVariableFloat("ofsY", -10.0f);
                    }
                }
            }
        } else if (!mLoadingTask->IsFreezeTask()) {
            float timer = mLoadingTask->GetTimer();
            if (timer < 3.0f || 80.0f <= timer) {
                mLoadingTask->FreezeTask();
                mLoadingTask->SetTimer(0.0f);
                mLoadingSpeedUpWait = 60;
                mBatteryTested = 0;
                mBatteryLow = 0;
            }
            mLoadingTask->GetVars().SetVariableFloat("batteryMsg", 0.0f);
        }
    }

    while (mCoreReleased != 0) {
        mCoreReleased = 0;
        DeleteUnusedCores();
    }

    for (std::list<PackFile*>::iterator it = mPreloadPacks.begin(); it != mPreloadPacks.end();) {
        PackFile* pack = *it;
        if (pack->mRefCount <= 0) {
            bool waiting = false;
            for (std::list<PreloadWaitFile>::iterator wait = mWaitFiles.begin(); wait != mWaitFiles.end(); ++wait) {
                if (wait->GetPack() == pack) {
                    waiting = true;
                    break;
                }
            }
            if (!waiting) {
                if (pack->mAutoDelete != 0) {
                    it = mPreloadPacks.erase(it);
                    delete pack;
                } else {
                    if (pack->IsLoaded()) {
                        pack->mData.Release();
                    }
                    ++it;
                }
            } else {
                pack->UpdateHeader();
                ++it;
            }
        } else {
            pack->UpdateHeader();
            ++it;
        }
    }
}

void Loader::DeleteUnusedCores() {
    if (mCores.empty()) {
        return;
    }
    unsigned int last = mCores.size() - 1;
    unsigned int index = 0;
    // BUG: the last file is not tested, it stays even without a reference.
    while (index < last) {
        LoadCore* core = mCores[index];
        if (core->mRefCount == 0) {
            std::swap(mCores[last], mCores[index]);
            delete core;
            last--;
        } else {
            index++;
        }
    }
    if (last < mCores.size() - 1) {
        mCores.erase(mCores.begin() + (last + 1), mCores.end());
    }
    std::sort(mCores.begin(), mCores.end(), NameCrcLess());
}

void Loader::CreateLoadingTask() {
    if (mLoadingTask == 0) {
        mLoadingTask = D2A_Task::SetTask(this, "data/d2anime/ui_loading.d2a", 0);
    }
}

bool Loader::IsLoadingTaskNotReady() {
    return !mLoadingTask->IsQueriedTask();
}

void Loader::SetNowLoading(int showBattery) {
    mLoadingTask->GetVars().SetVariableFloat("batteryMsg", 0.0f);
    d2a::VarString* message = mLoadingTask->GetVariableString("string0011");
    if (message != 0) {
        D2ARect rect = mLoadingTask->GetRect("message_0011");
        float width = Font::instance_->GetFontSizeUnicode(rect.mWidth, message->GetValue(0, 0).c_str(), true, 4, 0.0f);
        mLoadingTask->GetVars().SetVariablePos("dotpos", 35.0f + width, 0);
    }
    if (showBattery) {
        if (mBatteryTested == 0) {
            mBatteryLow = 0;
            if (Pad::instance_ != 0 && Pad::instance_->GetBatteryLevel() <= 1) {
                mLoadingTask->GetVars().SetVariableFloat("batteryMsg", 1.0f);
                mBatteryLow = 1;
            }
            mBatteryTested = 1;
            mLoadingSpeedUpWait = 60;
        } else {
            mLoadingTask->GetVars().SetVariableFloat("batteryMsg", mBatteryLow != 0 ? 1.0f : 0.0f);
        }
    }
    if (mLoadingScreenEnabled != 0) {
        mLoadingScreenTime = 10;
    }
}

void Loader::HideLoading() {
    mLoadingScreenTime = 0;
    mLoadingTask->FreezeTask();
    mLoadingTask->SetTimer(0.0f);
    mBatteryTested = 0;
    mBatteryLow = 0;
}

PackFile* Loader::LoadPreloadPack(const char* name, const char* headerName, int wait) {
    int flags = PackFile::FLAG_PRELOAD;
    if (!wait) {
        flags |= PackFile::FLAG_ASYNC;
    }
    PackFile* pack = new (MEMORY_TAG_2, "", "", 0) PackFile(name, headerName, flags);
    mPreloadPacks.push_back(pack);
    return pack;
}

void Loader::AddFileSystemPack(const char* name, const char* headerName) {
    mFileSystemPacks.push_back(new (MEMORY_TAG_2, "", "", 0) PackFile(name, headerName, 0));
}

void Loader::LoadFileSystem() {
    AddFileSystemPack("pack/filesystem.pk", "pack/filesystem.pkh");
    AddFileSystemPack("pack/eventpacks.pk", "pack/eventpacks.pkh");
    AddFileSystemPack("pack/levels.pk", "pack/levels.pkh");
}

void Loader::LoadPreloadPacks() {
    LoadPreloadPack("preload/boot.pk", "preload/boot.pkh", 1);
    LoadPreloadPack("preload/camp.pk", "preload/camp.pkh", 1);
    LoadPreloadPack("preload/change_dg.pk", "preload/change_dg.pkh", 1);
    LoadPreloadPack("preload/change_dg_cache.pk", "preload/change_dg_cache.pkh", 1);
    LoadPreloadPack("preload/game_start_dg.pk", "preload/game_start_dg.pkh", 1);
    LoadPreloadPack("preload/na000_00.pk", "preload/na000_00.pkh", 1);
    LoadPreloadPack("preload/na000_00_town.pk", "preload/na000_00_town.pkh", 1);
    LoadPreloadPack("preload/saveload.pk", "preload/saveload.pkh", 1);
    LoadPreloadPack("preload/shop.pk", "preload/shop.pkh", 1);
    LoadPreloadPack("preload/title00.pk", "preload/title00.pkh", 1);
    LoadPreloadPack("preload/title01.pk", "preload/title01.pkh", 1);
    LoadPreloadPack("preload/title02.pk", "preload/title02.pkh", 1);
    LoadPreloadPack("preload/title03.pk", "preload/title03.pkh", 1);
    LoadPreloadPack("preload/title04.pk", "preload/title04.pkh", 1);
    LoadPreloadPack("preload/title05.pk", "preload/title05.pkh", 1);
    LoadPreloadPack("preload/title06.pk", "preload/title06.pkh", 1);
    LoadPreloadPack("preload/title07.pk", "preload/title07.pkh", 1);
    LoadPreloadPack("preload/title08.pk", "preload/title08.pkh", 1);
}

PackFile* Loader::FindPreloadPack(const char* name) {
    if (name[0] == '/') {
        name++;
    }
    unsigned int nameCrc = crc32(name);
    for (std::list<PackFile*>::iterator it = mPreloadPacks.begin(); it != mPreloadPacks.end(); ++it) {
        if (nameCrc == (*it)->mNameCrc) {
            return *it;
        }
    }
    return 0;
}

bool Loader::ExistsInFileSystem(const char* name) {
    for (std::list<PackFile*>::iterator it = mFileSystemPacks.begin(); it != mFileSystemPacks.end(); ++it) {
        if ((*it)->FindEntry(name) != -1) {
            return true;
        }
    }
    return false;
}

int Loader::ListFileSystem(FileList* list, const char* path, const char* extension, unsigned int flags) {
    int count = 0;
    for (std::list<PackFile*>::iterator it = mFileSystemPacks.begin(); it != mFileSystemPacks.end(); ++it) {
        count += (*it)->ListFiles(list, path, extension, flags);
    }
    return count;
}

// Removed by the linker. Reconstructed from the strings "wt" at 0x80755B0F and "%08x %s ref=%d %s pack=%d\n" after it
// and from LoadCore::GetInfoText at 0x8046F5B4. The name and the parameter are in LastWorld_tools.rso, the body is not
// proven.
void Loader::OutputLog(const char* path) {
    FILE* file = fopen(path, "wt");
    if (file != 0) {
        for (unsigned int i = 0; i < mCores.size(); i++) {
            LoadCore* core = mCores[i];
            char info[0x100];
            core->GetInfoText(info);
            fprintf(file, "%08x %s ref=%d %s pack=%d\n", core->mNameCrc, core->mName, core->mRefCount, info,
                    core->mPack != 0);
        }
        fclose(file);
    }
}

void Loader::AddCore(LoadCore* core) {
    if (mCores.empty()) {
        mCores.push_back(core);
        return;
    }
    unsigned int nameCrc = core->mNameCrc;
    int first = 0;
    int last = mCores.size() - 1;
    while (first < last) {
        int middle = (first + last) / 2;
        if (nameCrc > (*(mCores.begin() + middle))->mNameCrc) {
            first = middle + 1;
        }
        if (nameCrc <= mCores[middle]->mNameCrc) {
            last = middle - 1;
        }
    }
    if (nameCrc < mCores[first]->mNameCrc) {
        mCores.insert(mCores.begin() + first, core);
    } else {
        mCores.insert(mCores.begin() + first + 1, core);
    }
}

LoadCore* Loader::FindCore(const CoreList& list, unsigned int nameCrc) {
    int first = 0;
    int last = list.size() - 1;
    while (first <= last) {
        int middle = (first + last) / 2;
        if (nameCrc > list[middle]->mNameCrc) {
            first = middle + 1;
        } else if (nameCrc < list[middle]->mNameCrc) {
            last = middle - 1;
        } else {
            if (list[middle]->mPack != 0 && list[middle]->mRefCount == 0) {
                return 0;
            }
            return list[middle];
        }
    }
    return 0;
}

void Loader::AddRefs(unsigned int* nameCrcs, unsigned int count) {
    unsigned int index = 0;
    for (unsigned int i = 0; i < count; i++, nameCrcs++) {
        while (index < mCores.size() && *nameCrcs > mCores[index]->mNameCrc) {
            index++;
        }
        unsigned int nameCrc = *nameCrcs;
        if (index < mCores.size() && nameCrc == mCores[index]->mNameCrc && mCores[index]->mPack == 0) {
            mCores[index]->AddRef();
        } else {
            *nameCrcs = 0;
        }
    }
}

void Loader::ReleaseRefs(unsigned int* nameCrcs, unsigned int count) {
    unsigned int index = 0;
    for (unsigned int i = 0; i < count; i++, nameCrcs++) {
        if (*nameCrcs != 0) {
            while (index < mCores.size() && *nameCrcs > mCores[index]->mNameCrc) {
                index++;
            }
            if (index >= mCores.size()) {
                break;
            }
            if (*nameCrcs == mCores[index]->mNameCrc && mCores[index]->mPack == 0) {
                mCores[index]->Release();
            }
        }
    }
}

}  // namespace atn
