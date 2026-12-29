#pragma once
#ifndef ATN_LOADER_H
#define ATN_LOADER_H

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/LoadCore.h"
#include "atn/MindowsScopePtr.h"
#include "atn/PackFile.h"
#include "atn/Task.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"
#include "std/list.h"

#include <algorithm>
#include <revolution/DVD.h>

namespace atn {

class D2A_Task;
class FileList;

// Writes the path under which the file is opened. The name is descriptive.
void GetOpenPath(char* path, const char* name);  // 0x8046D1EC

// Loads the files of the game, sizeof 0x4048. Primary vtable 0x8078FB70.
// Member names without a source in their comment are descriptive.
class Loader : public Task {
public:
    static Loader* SetTask(Task* parent);  // 0x8046D7D8
    explicit Loader(Task* parent);         // 0x8046D84C
    virtual ~Loader();           // slot 0 0x8046D9B0
    virtual bool Query();        // slot 1 0x8046DD5C
    virtual void Execute();  // slot 2 0x8046DD60
    virtual void Draw();         // slot 3 0x8046E058

    // 0x8046DBF8, name descriptive: copies the name with "_jp" for "_xx"
    void ReplaceLanguage(char* dest, const char* name);
    char* ReadFile(const char* name, int* size, int align);  // 0x8046DC5C
    void FreeFile(void* buffer);                            // 0x8046DD20
    // 0x8046F4D4, name descriptive: is the file in one of the loaded archives
    bool ExistsInFileSystem(const char* name);

    // Predicate for the search in mRequests. The name is descriptive.
    class NameCrcEqual {
    public:
        explicit NameCrcEqual(unsigned int nameCrc) : mNameCrc(nameCrc) {}
        bool operator()(const LoadCore* core) const { return mNameCrc == core->mNameCrc; }

    private:
        unsigned int mNameCrc;  // +0x00
    };

    // Sorted by the CRC of the name. The capacity follows from the next member. The name is descriptive.
    typedef static_vector<LoadCore*, 0xFA0> CoreList;

    // Order of mCores. The name is descriptive.
    struct NameCrcLess {
        bool operator()(const LoadCore* a, const LoadCore* b) const { return a->mNameCrc < b->mNameCrc; }
    };

    void OutputLog(const char* path);  // not in the game; the name is in LastWorld_tools.rso
    // 0x8046F834, name descriptive: null if there is none
    LoadCore* FindCore(const CoreList& list, unsigned int nameCrc);
    // 0x8046C3FC, name descriptive: starts reading the file
    bool LoadFromDVD(LoadCore* core);
    void AddCore(LoadCore* core);                                    // 0x8046F5CC, name descriptive: adds it to mCores

    // File that has to wait until the archive with it is loaded. The name is in LastWorld_tools.rso.
    struct PreloadWaitFile {
        PreloadWaitFile(PackFile* pack, LoadCore* core, const char* name, int index)
            : mPack(pack), mCore(core), mName(name), mIndex(index) {}

        PackFile* GetPack() const { return mPack; }  // inlined in Loader::Execute, the name is descriptive

        PackFile* mPack;                  // +0x00
        LoadCore* mCore;                  // +0x04
        static_string<0x40, char> mName;  // +0x08
        int mIndex;                       // +0x48: number of the file in the archive
    };

    // Is a file in mWaitFiles? Inlined in Loader::Execute, the name is descriptive.
    bool IsWaiting(const LoadCore* core) {
        for (std::list<PreloadWaitFile>::iterator it = mWaitFiles.begin(); it != mWaitFiles.end(); ++it) {
            if (it->mCore == core) {
                return true;
            }
        }
        return false;
    }

    // The part for the disc drive, in LoaderDVD.cpp.
    void UpdateDVD();  // 0x8046C1C8, name descriptive: ends the reads
    // 0x8046C2D4, name descriptive: from a loaded archive
    void LoadFromPack(PackFile* pack, LoadCore* core, const char* name, int index);
    void InitDVD();      // 0x8046CBB0, name descriptive: for the constructor
    void ShutdownDVD();  // 0x8046CBBC, name descriptive: for the destructor
    static bool ExistsOnDVD(const char* name);  // 0x8046CBC0, name descriptive: is the file on the disc

    // Out of line once for each type of file (0x80470604, 0x80472A9C, 0x80478518 and others). With share, a file
    // that is already loaded or loading is used again. The name is descriptive.
    template <class T>
    T* Request(const char* name, int share);
    void HideLoading();  // 0x8046EED8, name descriptive: hides the loading screen

    void DeleteUnusedCores();  // 0x8046E410, name descriptive: deletes the files without a reference and sorts mCores

    // The loading screen.
    void CreateLoadingTask();  // 0x8046EC7C, name descriptive: creates it
    bool IsLoadingTaskNotReady();  // 0x8046ECC8, name descriptive: is it not ready yet
    // 0x8046ECDC: shows it for the next frames; the argument adds the message for low batteries. The name is in
    // LastWorld_tools.rso.
    void SetNowLoading(int showBattery);

    // Archives.
    // 0x8046EF08, name descriptive: adds one to mPreloadPacks
    PackFile* LoadPreloadPack(const char* name, const char* headerName, int wait);
    void AddFileSystemPack(const char* name, const char* headerName);  // inlined in LoadFileSystem, name descriptive
    void LoadFileSystem();                         // 0x8046F014; the name is in LastWorld_tools.rso
    // 0x8046F2C4, name descriptive: adds the ones of the directory "preload"
    void LoadPreloadPacks();
    PackFile* FindPreloadPack(const char* name);   // 0x8046F460, name descriptive: searches mPreloadPacks
    // 0x8046F544, name descriptive: adds the names in a directory of the archives to the list and returns their number.
    int ListFileSystem(FileList* list, const char* path, const char* extension, unsigned int flags);

    // Both take sorted CRCs of names. The first adds a reference to each file and sets the CRC to 0 if it is not
    // loaded, the second one releases them.
    void AddRefs(unsigned int* nameCrcs, unsigned int count);      // 0x8046F8B8, name descriptive
    void ReleaseRefs(unsigned int* nameCrcs, unsigned int count);  // 0x8046F96C, name descriptive

    // Out of line in atn::FindFilePath; the names are descriptive.
    int IsAddTypeDirectory() const { return mAddTypeDirectory; }  // 0x8046D184, name descriptive
    int IsUseTestDirectory() const { return mUseTestDirectory; }  // 0x8046D18C, name descriptive
    const char* GetTestDirectory() const { return mTestDirectory.c_str(); }  // 0x8046D194, name descriptive
    const std::string& GetOverrideDirectory() const { return mOverrideDirectory; }  // 0x8046D1C4, name descriptive

    static Loader* Order() { return sInstance; }  // 0x8020A3E4, name in LastWorld_tools.rso, assigned by elimination
    static Loader* sInstance;  // 0x8087F518

    CoreList mCores;                 // +0x0048
    std::list<LoadCore*> mRequests;  // +0x3ECC: files that are being read
    int mDiscFirst;                  // +0x3ED8: files on the disc come before those in the archives
    int mCoreReleased;               // +0x3EDC: set when a core file is no longer referenced
    D2A_Task* mLoadingTask;          // +0x3EE0: layout of the loading screen (Loader::CreateLoadingTask)
    int mLoadingScreenTime;          // +0x3EE4: frames for which the loading screen is shown
    int mLoadingSpeedUpWait;         // +0x3EE8: frames until the speed of the loading screen can be raised
    int mBatteryTested;              // +0x3EEC: the batteries were tested
    int mBatteryLow;                 // +0x3EF0: and are low
    int mLoadingScreenEnabled;       // +0x3EF4: 0 keeps the loading screen hidden
    int mUnk3EF8;                    // +0x3EF8, only set by the constructor
    std::string mUnk3EFC;            // +0x3EFC, only set by the constructor
    static_string<0x100, char> mTestDirectory;  // +0x3F08: directory whose files replace the others, "/test"
    int mUseTestDirectory;           // +0x4008: look in that directory
    int mAddTypeDirectory;           // +0x400C: add the directory of the file type to a name (atn::FindFilePath)
    std::string mOverrideDirectory;  // +0x4010: another directory whose files replace the others
    MindowsScopePtr mMindows;        // +0x401C
    std::list<PackFile*> mPreloadPacks;     // +0x4020: archives that are loaded as a whole
    std::list<PackFile*> mFileSystemPacks;  // +0x402C: archives that are read in parts
    std::list<PreloadWaitFile> mWaitFiles;  // +0x4038
    int mUnk4044;                    // +0x4044, only cleared
};

template <class T>
T* Loader::Request(const char* name, int share) {
    char path[0x100];
    GetOpenPath(path, name);
    ReplaceBackslashes(path);
    ReplaceLanguageName(path);
    unsigned int nameCrc = crc32(path);
    LoadCore* core = 0;
    if (share != 0) {
        std::list<LoadCore*>::iterator it =
            std::find_if(mRequests.begin(), mRequests.end(), NameCrcEqual(nameCrc));
        std::list<LoadCore*>::iterator last = mRequests.end();
        if (it != last && (*it)->mReadSkipped == 0) {
            core = *it;
        } else {
            core = FindCore(mCores, nameCrc);
        }
    }
    if (core == 0) {
        core = new (MEMORY_TAG_2, "", "", 0) T(path);
        if (LoadFromDVD(core)) {
            mRequests.push_back(core);
        } else {
            core->SetState(LoadHandle::STATE_ERROR);
            AddCore(core);
        }
    } else {
        core->AddRef();
    }
    return (T*)core;
}

}  // namespace atn

#endif  // ATN_LOADER_H
