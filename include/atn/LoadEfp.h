#ifndef ATN_LOADEFP_H
#define ATN_LOADEFP_H

#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/LoadCore.h"
#include "atn/SimpleArray.h"
#include "atn/Vector3.h"

namespace atn {

// Contents of an effect set file, sizeof 0x14. The name is in LastWorld_tools.rso, whose debug symbols have it as the
// type of the first member of EfpFile; those of the members are descriptive.
class EfpCore {
public:
    // Values of mState. Names descriptive.
    enum {
        STATE_NONE = 0,
        STATE_PARSE = 1,    // the file has to be parsed
        STATE_LOADING = 2,  // the effects are loading
        STATE_READY = 3
    };
    // sizeof 0x54.
    struct Entry {
        // 0x8024405C, weak
        Entry()
            : mEnabled(1), mStart(0), mEnd(2000), mPosition(0.0f, 0.0f, 0.0f), mRotation(0.0f, 0.0f, 0.0f),
              mScale(1.0f), mColor(1.0f, 1.0f, 1.0f, 1.0f), mType(0), mNodeId(0), mLocatorFlags(0), mLife(-1) {}

        int mEnabled;           // +0x00: 0 if it is not used (EffectManager::UpdateEfpInfo)
        int mStart;             // +0x04: frame in which the effect begins
        int mEnd;               // +0x08: frame in which it ends, 0 for never
        Vector3 mPosition;      // +0x0C
        Vector3 mRotation;      // +0x18
        float mScale;           // +0x24
        Color mColor;           // +0x28
        unsigned int mType;     // +0x38: eff::Locator::Type, 4 for a node of a model
        unsigned int mNodeId;   // +0x3C: CRC of its name
        unsigned int mLocatorFlags;  // +0x40: argument of EffectManager::PlayEx
        int mLife;              // +0x44: the same, -1 for none
        EffFile mFile;          // +0x48
    };

    EfpCore();  // 0x8024373C
    ~EfpCore() { Release(); }

    // 0x802437B4, name descriptive: sets mState to STATE_PARSE; the name is not used
    void StartLoad(const char* name);
    void Release();                                    // 0x802437C0, name descriptive: frees the entries
    int UpdateLoad(char* buffer, unsigned int size);   // 0x80243814, name descriptive: 0 once everything is loaded
    Entry& GetEntry(unsigned int no);                  // 0x802438C4, name descriptive
    void Parse(const char* text, unsigned int size);        // 0x802438D4, name descriptive: reads the text of the file
    void CalcLength();                                      // 0x802440F0, name descriptive: calculates mLength

    SimpleArray<Entry> mEntries;  // +0x00
    int mState;                   // +0x08: STATE_
    int mLength;                   // +0x0C
    int mLastFrame;                // +0x10
};

class LoadEfp : public LoadCore {
public:
    explicit LoadEfp(const char* name) : LoadCore(name) { mData.StartLoad(mName); }
    virtual ~LoadEfp();
    virtual void Setup();

    EfpCore mData;  // +0x5C
};

} // namespace atn

#endif // ATN_LOADEFP_H
