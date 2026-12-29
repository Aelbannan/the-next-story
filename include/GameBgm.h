#pragma once
#ifndef GAMEBGM_H
#define GAMEBGM_H

#include "atn/Bgm.h"
#include "atn/Task.h"

// Plays the background music, sizeof 0xE8. Creator 0x8037C8C4, constructor 0x8037C934, vtable 0x8078A4F0.
// The names of the members are descriptive, unless a comment says something else.
class GameBgm : public atn::Task {
public:
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_START = 1, STATE_LOADING = 2, STATE_FADE_OUT = 3, STATE_FADE_IN = 4, STATE_CROSS_FADE = 5,
        STATE_PLAYING = 6, STATE_SILENT = 7
    };
    // One piece of music, sizeof 0x1C. The name is from LastWorld_tools.rso; that it is this type is an inference.
    struct BgmData {
        BgmData() : mNumber(0), mName(0), mVolume(1.0f), mFrame(0), mStartTime(0), mCrossFade(0), mKeepsPosition(0) {}

        int mNumber;         // +0x00, first argument of ChangeBgm
        const char* mName;   // +0x04, result of GetMusicName
        float mVolume;       // +0x08
        int mFrame;          // +0x0C, length of the fades
        int mStartTime;      // +0x10, fifth argument of ChangeBgm
        int mCrossFade;      // +0x14, fourth argument of ChangeBgm: starts before the other music has stopped
        int mKeepsPosition;  // +0x18, result of KeepsBgmPosition: if not 0, the position is kept when the music stops
    };

    explicit GameBgm(atn::Task* parent);
    virtual ~GameBgm();
    virtual bool Query();
    virtual void Execute();

    static GameBgm* SetTask(atn::Task* parent);  // 0x8037C8C4, creates instance_ when needed

    int ChangeBgm(int number, float volume, int frame, int crossFade, int startTime);  // 0x8037D4C0, 1 if it changes
    void LoadBgm(atn::Bgm* player, const char* name);               // 0x8037D274, name descriptive, loads the music
    bool IsPaused() const;                                          // 0x8037D34C, name descriptive
    void SetPause(int pause, unsigned int flags, int fadeFrames);   // 0x8037D3E8, name descriptive, pauses both players
    void SetVolume(float volume, int frame);                        // 0x8037D49C, name descriptive
    // 0x8037D684, name descriptive, stops the town music on other maps
    void StopTownBgm(int mapType, int mapId, int mapSubId);
    // 0x8037D758, name descriptive, plays the music of the global flags
    void LoadFromFlags();
    // 0x8037D808, name descriptive, saves the music in the global flags
    void SaveToFlags();

    // Inlined in 0x80368864, name descriptive.
    bool IsChanging() const {
        bool changing = false;
        if (STATE_FADE_OUT <= mState && mState <= STATE_CROSS_FADE) {
            changing = true;
        }
        return changing;
    }
    float GetVolume() const { return mCurrent.mVolume; }  // inlined in 0x80374190, name descriptive
    int GetNumber() const { return mHasNext != 0 ? mNext.mNumber : mCurrent.mNumber; }

    int GetState() const { return mState; }  // inlined at 0x803C0500; the name is descriptive
    static GameBgm* GetInstance() { return instance_; }  // weak at 0x804814F0

    static GameBgm* instance_;  // 0x8087F448

private:
    // Fades a player out and keeps its position. Inlined twice in Execute; the name is descriptive.
    void StopPlayer(atn::Bgm* player, int frame);

    // +0x48, STATE_
    int mState;
    atn::Bgm mPlayers[2];  // +0x4C

public:
    atn::Bgm* mActivePlayers[2];  // +0x74, the players in +0x4C, swapped when the music changes (0x8037CC08)
    int mPlayerIndex;             // +0x7C, index of the player in mActivePlayers[0], starts as 1
    int mIsRequested;             // +0x80, set once music was requested
    int mHasNext;                 // +0x84, set while the music in mNext waits (0x8037D620)
    int mSwapPlayers;             // +0x88, set until the players are swapped
    BgmData mCurrent;             // +0x8C
    BgmData mPrevious;            // +0xA8
    BgmData mNext;                // +0xC4
    float mPreviousVolume;        // +0xE0, the volume before the last change
    int mUnkE4;                   // +0xE4, never used
};

#endif  // GAMEBGM_H
