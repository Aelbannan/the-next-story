#ifndef ATN_LOADHANDLE_H
#define ATN_LOADHANDLE_H

namespace atn {

class LoadCore;

// Abstract base of the 13 atn::LH_* asset load handle classes.
// Confirmed RSO methods (docs/lastworld_tools_symbols.txt):
//   LoadHandle(), ~LoadHandle(), IsLoading() const, GetName() const,
//   Copy(LoadHandle*), Release(), GetState() const
// The base slot-1 entry is null (pure): each derived class implements
// the request that creates its LoadCore-series counterpart.
class LoadHandle {
public:
    // Values of GetState and of LoadCore::mState. Names descriptive.
    enum {
        STATE_NONE = 0,     // a handle without a core
        STATE_LOADING = 1,
        STATE_READ = 2,     // Setup has to use the data
        STATE_READY = 3,
        STATE_ERROR = 4,
        STATE_DELETED = 5   // Loader deletes the core
    };
    LoadHandle();
    virtual ~LoadHandle();
    virtual void LoadRequest(const char* name) = 0;  // name descriptive

    int IsLoading() const;
    const char* GetName() const;
    // 0x80473F34, name descriptive: CRC of the name (LoadCore +0x48), 0 without a file
    unsigned int GetFileNameCrc() const;
    // 0x80473FCC, name descriptive: requests the file and waits until it is loaded
    void LoadRequestWait(const char* name);
    // The operators of the classes with a handle call Copy in LastWorld_tools.rso,
    // so this one is inline; the cast is inferred.
    void operator=(const LoadHandle& other) { Copy(const_cast<LoadHandle*>(&other)); }
    void Copy(LoadHandle* other);  // 0x804741C0: releases the file and shares the other one
    void Release();
    int GetState() const;

protected:
    LoadCore* mCore; // +0x04
};

} // namespace atn

#endif // ATN_LOADHANDLE_H
