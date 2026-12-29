#pragma once
#ifndef ATN_VIDEOTHP_H
#define ATN_VIDEOTHP_H

#include "THPSimple.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Video.h"
#include "atn/static_string.h"

namespace atn {

// Player of a THP movie, sizeof 0x98 (allocated in Event::MovieData::load). Vtable 0x807798D8.
class VideoTHP : public Video {
public:
    VideoTHP(const char* name);  // 0x800DCA70
    virtual ~VideoTHP();         // 0x800DCC54

    virtual void Render(RenderManager* render);  // 0x800DCE20
    // 0x800DD1E4
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
        return 1;
    }
    virtual void Prerender(RenderManager* render);  // 0x800DD178
    virtual void Open();                            // 0x800DCCE0
    virtual void Close();                           // 0x800DCDA0
    virtual void DrawRegister();                    // 0x800DCE0C
    virtual float GetFrameRate();                   // 0x800DD1E0
    virtual int GetFrame();                         // 0x800DD1D4
    virtual int GetFrameNum();                      // 0x800DD1DC
    virtual int GetVolume();                        // 0x800DD1D0
    virtual void SetVolume(int frame, float volume);  // 0x800DD17C

    // Weak functions, the names are descriptive.
    void Start() { mState = STATE_START; }        // 0x805BB55C, name descriptive
    int IsEnded() const { return mEnded; }        // 0x805BB568, name descriptive
    int GetState() const { return mState; }       // 0x805BB570, name descriptive
    void Pause() { mState = STATE_PAUSE; }        // 0x805BB578, name descriptive
    void Resume() { mState = STATE_PLAY; }        // 0x805BB584, name descriptive

private:
    // The names are descriptive.
    THPVideoInfo mVideoInfo;         // +0x20
    THPAudioInfo mAudioInfo;         // +0x2C
    unsigned char* mBuffer;          // +0x3C: work memory of the THP player
    static_string<0x40, char> mName;  // +0x40: path of the movie
    int mFrame;                      // +0x80: frame drawn last
    Vector2 mScale;                  // +0x84: only shown in the debug menu
    Vector2 mOffset;                 // +0x8C: only shown in the debug menu
    MindowsScopePtr mMindows;        // +0x94
};

}  // namespace atn

extern atn::VideoTHP* gVideoTHP;     // 0x8087F010: the movie that is open

#endif  // ATN_VIDEOTHP_H
