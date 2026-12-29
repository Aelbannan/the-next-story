#pragma once
#ifndef ATN_EFFECTMANAGER_H
#define ATN_EFFECTMANAGER_H

#include "atn/Color.h"
#include "atn/EffSystem.h"
#include "atn/IRender.h"
#include "atn/SimpleVector.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

namespace std {
template <class charT>
struct char_traits;
template <class charT, class traits>
class basic_ostream;
}  // namespace std

// Sets the key and group of the effects that the next Play calls create. The key can be any address: it is
// only stored here and compared by EffectManager::GroupCheck and GroupClear.
namespace atn {
namespace eff {
void nbEffGroup(const void* key, int group);  // 0x80232B7C
}
}  // namespace atn

namespace atn {

class EffFile;
class EfpFile;
class ModelBase;
class ModelInstance;

// Is told about every effect that starts or ends (0x8023A680, 0x80239DAC). The class name is in the type information at
// 0x80795848, the other names are descriptive.
class EffectManagerCallback {
public:
    // sizeof 0x64.
    struct Param {
        // Values of mType. Names descriptive.
        enum {
            TYPE_PLAY = 0,  // PlayEx
            TYPE_STOP = 1   // effects are ended
        };
        Param() {}

        int mType;            // +0x00
        const EffFile* mEff;  // +0x04
        int mIndex;           // +0x08, arguments of PlayEx up to +0x44
        int mSourceType;      // +0x0C
        const void* mSource;  // +0x10
        Vector3 mPosition;    // +0x14
        Vector3 mRotation;    // +0x20
        float mScale;         // +0x2C
        Color mColor;         // +0x30
        unsigned int mLocatorFlags;  // +0x40
        unsigned int mLife;   // +0x44
        unsigned int mNumber;  // +0x48, result of PlayEx
        const void* mKey;     // +0x4C
        int mGroup;           // +0x50, eff::GROUP_ANY: any
        int mInfoFlags;       // +0x54, EffectManager::mInfoFlags
        unsigned int mInfoId;  // +0x58, result of eff::GetEffectId
        int mStop;            // +0x5C
        int mKind;            // +0x60, for EffectManager::SetKind
    };

    virtual void OnEffect(const Param& param) = 0;  // slot 0, name descriptive
};

// sizeof 0xF8 (0x802397D4), constructor 0x80239828.
// Member names without a source in their comment are descriptive.
class EffectManager : public atn::Task, public IRender {
public:
    // One running .efp file, sizeof 0x64, constructor 0x80239AB4. The name is in LastWorld_tools.rso, those of the
    // members are descriptive.
    struct EfpInfo {
        EfpInfo() {}

        const EfpFile* mFile;    // +0x00
        union {                  // +0x04: see FLAG_INSTANCE
            const ModelBase* mModel;
            const ModelInstance* mInstance;
        };
        const void* mKey;        // +0x08
        int mGroup;              // +0x0C
        unsigned int mFlags;     // +0x10
        int mFrame;              // +0x14, -1 once it is ended
        Vector3 mPosition;       // +0x18
        Vector3 mRotation;       // +0x24
        float mScale;            // +0x30
        Vector3 mSpeed;          // +0x34
        unsigned int mId;        // +0x40: number in the upper half
        short mIndex;            // +0x44: the only effect that is played, negative for all
        short mEffIndex;         // +0x46, effect of the file, second argument of PlayEx
        short mKind;             // +0x48, NB_EFF_DIRECTOR::mKind
        short mDrawGroup;        // +0x4A, NB_EFF_DIRECTOR::mDrawGroup
        Color mColor;            // +0x4C
        float mStep;             // +0x5C: frames in each frame
        float mTime;             // +0x60: 0 to 1, the part of the next frame
    };
    // The other bits are those of eff::NB_EMIT.
    enum { FLAG_STOPPED = 2, FLAG_INSTANCE = 0x10000 };

    EffectManager(atn::Task* parent, int emitterNum, int particleNum, int lightNum, int efpInfoNum);  // 0x80239828
    virtual ~EffectManager();
    virtual void Execute();
    virtual void Draw();
    virtual void Render(RenderManager* renderManager);  // 0x80239D1C

    // 0x80239794, name descriptive: creates the lists for drawing, see 0x80234A8C.
    static void CreateDrawLists(int stripNum, int modelNum, int screenNum, int vertexNum);
    // 0x80239798: creates the instance if there is none.
    static EffectManager* SetTask(atn::Task* parent, int emitterNum, int particleNum, int lightNum, int efpInfoNum);

    // The key and group number identify the caller; they are set by eff::nbEffGroup before Play*.
    // eff::GROUP_ANY means any.
    int GroupCheck(const void* key, int group);                        // 0x80239D58
    void GroupClear(const void* key, int group, unsigned int stop);    // 0x80239DAC
    void GroupSetFlag(const void* key, int group, unsigned int flag);  // 0x8023A02C
    void GroupClrFlag(const void* key, int group, unsigned int flag);  // 0x8023A098
    void UpdateEfpInfo(const void* key, int group, int kind);          // 0x8023AE34, all without a key
    void UpdateEff();                                                  // 0x80239C14
    void RemoveEndedAndCount();                                        // 0x80239C20, name descriptive
    void GroupSetSpeed(const void* key, int group, const Vector3* speed);  // 0x8023A1F4, name descriptive
    void StopFile(const EffFile* eff);                                 // 0x8023A2A8, name descriptive, ends the effects of a file
    void StopFile(const EfpFile* efp);                                 // 0x8023A340, name descriptive, the same
    void StopAll(int clearEfp);                                        // 0x8023A5A8, name descriptive, ends all effects
    void KillKind(int kind);                                           // 0x8023A60C, name descriptive
    void DrawGroup(int drawGroup);                                     // 0x8023A664, name descriptive
    void CreateTrails(unsigned int trailNum);                          // 0x8023A678, name descriptive
    void SetEffectId(unsigned int id);                                 // 0x8023B71C, name descriptive
    unsigned int PlayParam(const EffectManagerCallback::Param& param);  // 0x8023B724, name descriptive, repeats a recorded call
    void GroupSetColor(const void* key, int group, const Color* color);  // 0x8023A184, name descriptive
    void GroupSkip(const void* key, int group, int count);              // 0x8023A108, name descriptive
    void GroupSetStepScale(const void* key, int group, float scale);    // 0x8023A254, name descriptive
    void StepKind(int kind);                                            // 0x8023A614, name descriptive
    unsigned int PlayEx(const EffFile* eff, int index, int type, const void* source, const Vector3* position,
                        const Vector3* rotation, float scale, const Color* color, unsigned int locatorFlags,
                        unsigned int life, int unused);  // 0x8023A680
    // 0x8023A8B4
    int PlayEfp(const EfpFile& efp, const ModelBase* model, const ModelInstance* instance, const Vector3& position,
                const Vector3& rotation, float scale, const Color& color, int index, int effIndex, int unused);

    // Written out at every call in the game: the white color is built after the other arguments, which an
    // inline function explains. The name of that function is descriptive.
    void PlayEfp(const EfpFile& efp, const Vector3& position, const Vector3& rotation, float scale) {
        PlayEfp(efp, 0, 0, position, rotation, scale, Color(1.0f, 1.0f, 1.0f, 1.0f), -1, -1, 1);
    }
    // Inlined at 0x80259D2C, where the manager is loaded before the color.
    void PlayEfp(const EfpFile& efp, const Vector3& position, const Vector3& rotation, float scale, const Color& color) {
        PlayEfp(efp, 0, 0, position, rotation, scale, color, -1, -1, 1);
    }
    // 0x80276AE4
    void PlayEfp(const EfpFile& efp, const ModelBase* model, const Vector3& position, const Vector3& rotation,
                 float scale, int index = -1, int effIndex = -1, int unused = 1) {
        PlayEfp(efp, model, position, rotation, scale, Color(1.0f, 1.0f, 1.0f, 1.0f), index, effIndex, unused);
    }
    // Inlined at 0x80599580 and 0x80599608, where the manager is loaded before the color.
    void PlayEfp(const EfpFile& efp, const ModelBase* model, const Vector3& position, const Vector3& rotation,
                 float scale, const Color& color, int index = -1, int effIndex = -1, int unused = 1) {
        PlayEfp(efp, model, 0, position, rotation, scale, color, index, effIndex, unused);
    }
    // Inlined in gmk::SwingObjectInstance::QuerySwing, where the manager is loaded before the color.
    void PlayEfp(const EfpFile& efp, const ModelInstance* instance, const Vector3& position, const Vector3& rotation,
                 float scale, const Color& color) {
        PlayEfp(efp, 0, instance, position, rotation, scale, color, -1, -1, 1);
    }
    // The order in which callers build the zero vectors shows this extra level.
    void PlayEfp(const EfpFile& efp, const ModelBase* model, float scale) {
        PlayEfp(efp, model, Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f), scale);
    }

    // The order of the arguments at 0x802F68C8 shows an inline function here too.
    void PlayEx(const EffFile* eff, const Vector3* position, const Vector3* rotation, float scale) {
        PlayEx(eff, -1, 0, 0, position, rotation, scale, 0, 0, -1, 1);
    }

    void ClearInfoFlags(int flags) { mInfoFlags &= ~flags; }  // inlined at 0x80250DCC, the name is descriptive
    // 0x8026607C; the last argument of the call above is given by the caller.
    void PlayEfp(const EfpFile& efp, const ModelBase* model, int unused) {
        PlayEfp(efp, model, Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f), 1.0f, -1, -1, unused);
    }

    // Removed by the linker, see EffectManager.cpp.
    void WriteEffCounts(std::basic_ostream<char, std::char_traits<char> >& stream) const;

    static EffectManager* GetInstance() { return instance_; }                // 0x800F7FA0
    void SetFadeNear(int fadeNear) { mDirector.mFadeNear = fadeNear; }  // 0x8031564C, weak function, name descriptive
    void SetStopInfoUpdate(int stop) { mStopInfoUpdate = stop; }  // 0x80373084, name descriptive, weak function
    void SetGroup(const void* key, int group) { eff::nbEffGroup(key, group); }  // 0x800F7FA8, name descriptive
    // Weak functions in the game, the names are descriptive.
    void SetDisableCallback(int disable) { mDisableCallback = disable; }  // 0x800F7F98
    void SetKind(int kind) { mDirector.mKind = kind; }  // 0x800F84D0

    static EffectManager* instance_;  // 0x8087F3C0

private:
    // What is running of one .eff file. The names are descriptive.
    struct EffCount {
        EffCount() : mEmitterNum(0), mParticleNum(0), mModelNum(0), mTrailNum(0), mVertexNum(0) {}

        int mEmitterNum;   // +0x00
        int mParticleNum;  // +0x04
        int mModelNum;     // +0x08
        int mTrailNum;     // +0x0C
        int mVertexNum;    // +0x10
    };

    // Ends one effect and tells the callback. The names are descriptive.
    void StopById(unsigned int id, int stop);
    void StopByNumber(unsigned int number, int stop);

public:
    eff::NB_EFF_DIRECTOR mDirector;  // +0x4C
    EffectManagerCallback* mCallback;  // +0xCC, GameTask::mReplayBuffer (0x8036CBBC)
    int mDisableCallback;            // +0xD0, set around one PlayEx call (BattleTask::PlayAimEff)
    unsigned int mEfpInfoMax;        // +0xD4, largest number of elements in mEfpInfos
    SimpleVector<EfpInfo> mEfpInfos;  // +0xD8
    unsigned int mLastInfoNo;        // +0xE4, number of the last EfpInfo
    int mStopInfoUpdate;             // +0xE8, stops UpdateEfpInfo
    int mInfoFlags;                  // +0xEC
    int mInGame;                     // +0xF0, set by the GameTask: the effects "ef_mr" are only reflected
    int mDrawGroup;                  // +0xF4, argument for drawing
};

}  // namespace atn

#endif  // ATN_EFFECTMANAGER_H
