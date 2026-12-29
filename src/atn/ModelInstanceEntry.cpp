#include "atn/ModelInstance.h"

#include <stdio.h>
#include <string.h>

#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/MemoryManager.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"
#include "std/vector.h"

namespace atn {

namespace {

typedef std::vector<ModelInstanceEntry*> EntryList;

// The name is descriptive.
EntryList& GetEntryList() {
    static EntryList list;
    return list;
}

}  // namespace

inline ModelInstanceEntry::ModelInstanceEntry(const char* name) : mIsProcessed(0), mIsLoaded(0), mRefCount(0) {
    std::string leaf = FileGetLeaf(name);
    mHandle.LoadRequest(leaf.c_str());
    mNameCrc = crc32(leaf.c_str());
    mModel.mPriority = 0.00001f * (float)(mNameCrc & 0xFFFF);
}

ModelInstanceEntry* ModelInstanceEntry::GetEntry(const char* name) {
    std::string leaf = FileGetLeaf(name);
    unsigned int nameCrc = crc32(leaf.c_str());
    for (EntryList::iterator it = GetEntryList().begin(); it != GetEntryList().end(); it++) {
        if (*it != 0 && nameCrc == (*it)->mNameCrc) {
            return *it;
        }
    }
    ModelInstanceEntry* entry = new (MEMORY_TAG_6, "", "", 0) ModelInstanceEntry(name);
    bool isStored = false;
    for (EntryList::iterator it = GetEntryList().begin(); it != GetEntryList().end(); it++) {
        if (*it == 0) {
            *it = entry;
            isStored = true;
            break;
        }
    }
    if (!isStored) {
        GetEntryList().push_back(entry);
    }
    return entry;
}

void ModelInstanceEntry::UpdateInstances() {
    for (EntryList::iterator it = GetEntryList().begin(); it != GetEntryList().end(); ++it) {
        if (*it != 0 && (*it)->mRefCount == 0) {
            delete *it;
            *it = 0;
        } else if (*it != 0) {
            if (!(*it)->IsLoading() && (*it)->mModel.mHasMaterialAnimation) {
                (*it)->mModel.UpdateMaterialAnimations();
            }
        }
    }
}

int ModelInstanceEntry::IsLoading() {
    if (mIsProcessed == 0) {
        if (mHandle.IsLoading()) {
            return 1;
        }
        ReadListFile();
        mHandle.Release();
        mIsProcessed = 1;
    }
    if (mIsLoaded == 0) {
        if (mModel.IsLoading()) {
            return 1;
        }
        mIsLoaded = 1;
    }
    return 0;
}

void ModelInstanceEntry::ReadListFile() {
    CsvTab csv(mHandle.GetBuffer(), mHandle.GetSize());
    std::string folder = FileGetBranchPath(mHandle.GetName());
    do {
        const char* word = csv.GetNextCell();
        if (strcmp(word, "FOLDER") == 0) {
            folder = csv.GetNextCell();
        } else if (strcmp(word, "MODEL") == 0) {
            const char* first = csv.GetNextCell();
            char path[256];
            sprintf(path, "%s/%s", folder.c_str(), first);
            const char* second = csv.GetNextCell();
            if (strcmp(second, "") == 0) {
                mModel.LoadRequest(path, 0);
            } else {
                char secondPath[256];
                sprintf(secondPath, "%s/%s", folder.c_str(), second);
                mModel.LoadRequest(path, secondPath);
            }
        } else if (strcmp(word, "MODEL_LOD") == 0) {
            const char* first = csv.GetNextCell();
            char path[256];
            sprintf(path, "%s/%s", folder.c_str(), first);
            const char* second = csv.GetNextCell();
            char secondPath[256];
            sprintf(secondPath, "%s/%s", folder.c_str(), second);
            mModel.AddLod(path, secondPath, 0.6f * atof(csv.GetNextCell()));
        }
    } while (csv.NextLine());
}

}  // namespace atn
