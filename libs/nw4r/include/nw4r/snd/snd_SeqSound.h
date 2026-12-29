#ifndef NW4R_SND_SEQ_SOUND_H
#define NW4R_SND_SEQ_SOUND_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_BasicSound.h>
#include <nw4r/snd/snd_SeqPlayer.h>
#include <nw4r/snd/snd_debug.h>
#include <nw4r/snd/snd_Task.h>

#include <nw4r/ut.h>

#include <revolution/OS.h>

namespace nw4r {
namespace snd {

// Forward declarations
class SeqSoundHandle;

namespace detail {
class NoteOnCallback;
class SeqTrackAllocator;
template <typename T> class SoundInstanceManager;
} // namespace detail

namespace detail {

class SeqSound : public BasicSound {
    friend class nw4r::snd::SeqSoundHandle;

public:
    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const {
        return &typeInfo;
    }

    static ut::detail::RuntimeTypeInfo typeInfo;

public:
    SeqSound(SoundInstanceManager<SeqSound>* pManager, int priority,
             int ambientPriority);

    virtual void Shutdown(); // at 0x28
    virtual bool IsPrepared() const {
        return mPreparedFlag;
    } // at 0x2C

    virtual void OnUpdatePlayerPriority();

    virtual bool IsAttachedTempSpecialHandle(); // at 0x5C
    virtual void DetachTempSpecialHandle();     // at 0x60

    virtual void InitParam(); // at 0x64

    virtual BasicPlayer& GetBasicPlayer() {
        return mSeqPlayer;
    } // at 0x68
    virtual const BasicPlayer& GetBasicPlayer() const {
        return mSeqPlayer;
    } // at 0x6C

    SeqPlayer::SetupResult Setup(SeqTrackAllocator* pAllocator,
                                 u32 allocTrackFlags,
                                 NoteOnCallback* pCallback);

    void Prepare(const void* pBase, s32 seqOffset,
                 SeqPlayer::OffsetType startType, int startOffset);

    void Prepare(ut::FileStream* pStream, s32 seqOffset,
                 SeqPlayer::OffsetType startType, int startOffset);

    void Skip(SeqPlayer::OffsetType offsetType, int offset);

    void SetTempoRatio(f32 tempo) {
        mSeqPlayer.SetTempoRatio(tempo);
    }
    void SetChannelPriority(int priority);
    void SetReleasePriorityFix(bool flag);
    void SetSeqUserprocCallback(SeqUserprocCallback callback, void* arg);

    void SetTrackVolume(u32 trackFlags, f32 volume) {
        mSeqPlayer.SetTrackVolume(trackFlags, volume);
    }
    void SetTrackPitch(u32 trackFlags, f32 pitch) {
        mSeqPlayer.SetTrackPitch(trackFlags, pitch);
    }

    bool WriteVariable(int idx, s16 value) {
        mSeqPlayer.SetLocalVariable(idx, value);
        return true;
    }
    static bool WriteGlobalVariable(int idx, s16 value) {
        SeqPlayer::SetGlobalVariable(idx, value);
        return true;
    }

    char* GetFileStreamBuffer() {
        return mFileStreamBuffer;
    }
    s32 GetFileStreamBufferSize() {
        return sizeof(mFileStreamBuffer);
    }

    static DebugSoundType GetSoundType() {
        return DEBUG_SOUND_TYPE_SEQSOUND;
    }

private:
    typedef void (*SeqLoadCallback)(bool success, const void* pBase,
                                    void* pCallbackArg);

    /******************************************************************************
     * SeqLoadTask
     ******************************************************************************/
    struct SeqLoadTask : public Task {
        SeqLoadTask();

        virtual void Execute();  // at 0xC
        virtual void Cancel();   // at 0x10
        virtual void OnCancel(); // at 0x14

        ut::FileStream* fileStream; // at 0x10
        void* buffer;               // at 0x14
        int bufferSize;             // at 0x18
        SeqLoadCallback callback;   // at 0x1C
        void* callbackData;         // at 0x20
    };

    static const int FILE_STREAM_BUFFER_SIZE = 512;

private:
    bool LoadData(SeqLoadCallback pCalllback, void* pCallbackArg);

    static void NotifyLoadAsyncEndSeqData(bool success, const void* pBase,
                                          void* pCallbackArg);

private:
    SeqPlayer mSeqPlayer;                     // at 0x110, ends 0x274
    SeqSoundHandle* mTempSpecialHandle;       // at 0x274
    SoundInstanceManager<SeqSound>* mManager; // at 0x278

    s32 mSeqOffset;                         // at 0x27C
    SeqPlayer::OffsetType mStartOffsetType; // at 0x280
    int mStartOffset;                       // at 0x284

    volatile bool mLoadingFlag;  // at 0x288
    volatile bool mPreparedFlag; // at 0x289

    ut::FileStream* mFileStream;                     // at 0x28C
    char mFileStreamBuffer[FILE_STREAM_BUFFER_SIZE]; // at 0x290

    SeqLoadTask mSeqLoadTask; // at 0x490
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
