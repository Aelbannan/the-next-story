#pragma once
#ifndef CHASEMANAGER_H
#define CHASEMANAGER_H

#include "CharaManager.h"
#include "ChaserGuard.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/Matrix3x4.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

// Runs the chase game of the town: the player walks to a target while guards search for him.
// sizeof 0x1E8 (allocation in ChaseManager::SetTask). Primary vtable 0x8077CC10, instance pointer 0x8087F098.
//
// SetDirectionDraw, State and sInstance are RSO names. The other method and member names are
// descriptive.
class ChaseManager : public atn::Task {
public:
    // The names of the values are descriptive.
    enum State {
        STATE_STOPPED = 0,  // not running
        STATE_RUNNING = 1,  // running, no guard has found a player
        STATE_FOUND = 2,  // a guard has found a player
        STATE_PAUSED = 3  // the guards stand still: an event has started (0x80183930)
    };

    explicit ChaseManager(atn::Task* parent);  // 0x80182418
    virtual ~ChaseManager();                   // 0x801825F0
    virtual bool Query();                      // 0x80182918
    virtual void Execute();                    // 0x801829B4
    virtual void Draw();                       // 0x80183584, empty

    static ChaseManager* SetTask(atn::Task* parent);  // 0x801823A8, creates and returns sInstance

    void Start();                                           // 0x801826E0
    void FoundPlayer(ChaserGuard* guard, PlayerTask* player);  // 0x80182788
    void ResetFound();                                      // 0x80182874
    void End();                                             // 0x80182890
    void AddPlayer(int id);                                 // 0x80183588, 0 adds the first player
    void SetTarget(int pointId);                            // 0x80183618
    void SetDirectionDraw(int enable);                      // 0x80183774
    PlayerTask* GetTargetPlayer(const atn::Vector3& position);  // 0x80183860
    void Pause();                                           // 0x80183930, name descriptive
    void Restart();                                         // 0x80183948

    // The names of these are descriptive, the values are read by ChaserGuard and ChaserNpc.
    int GetDirectionType() const { return mDirectionType; }
    State GetState() const { return mState; }
    int GetFrame() const { return mFrame; }
    // Inlined in GameEventScript::ExecComGetChaseInfo, the names are descriptive.
    int GetLostGuardNum() const { return mLostGuardNum; }
    int GetChaseGuardNum() const { return mChaseGuardNum; }
    int GetTargetPointId() const { return mTargetPointId; }
    int GetDirectionDraw() const { return mDirectionDraw; }
    ChaserGuard* GetFoundGuard() const { return mFoundGuard; }
    PlayerTask* GetFoundPlayer() const { return mFoundPlayer; }
    int GetGuardCount() const { return mGuards.size(); }
    static ChaseManager* GetInstance() { return sInstance; }     // 0x803903C4
    int IsChasing() const { return mState != STATE_STOPPED; }  // 0x803903CC, name descriptive: is a chase running

    static ChaseManager* sInstance;  // 0x8087F098

private:
    void SetDirectionType(int type);
    void AddMiniMapIcon();
    void RemoveMiniMapIcon();
    void PlayDirectionEff(const atn::EffFile& eff, const atn::Matrix3x4& matrix);
    void StopDirectionEff();

    State mState;                                   // +0x048
    int mLostGuardNum;                              // +0x04C, number of guards in ChaserGuard::STATE_LOST
    int mChaseGuardNum;                             // +0x050, number of guards in STATE_CHASE to STATE_CAUGHT
    int mCaughtGuardNum;                            // +0x054, number of guards in STATE_CAUGHT
    int mFrame;                                     // +0x058, frames since Start
    int mTargetPointId;                             // +0x05C, 0 if none
    atn::Vector3 mTargetPosition;                   // +0x060
    int mFoundFrame;                                // +0x06C, frames spent in STATE_FOUND
    ChaserGuard* mFoundGuard;                       // +0x070, first guard that found a player
    atn::static_vector<ChaserGuard*, 32> mGuards;   // +0x074, every guard that found a player
    PlayerTask* mFoundPlayer;                       // +0x0F8, player found by mFoundGuard
    atn::EffFile mMarkEffs[2];                      // +0x0FC, played with mMarkMatrix for type 1
    atn::EffFile mArrowEffs[2];                     // +0x114, direction arrow
    atn::EffFile mNearEffs[2];                      // +0x12C, played when the target is near
    atn::Matrix3x4 mMarkMatrix;                     // +0x144, place of the arrow without its direction
    atn::Matrix3x4 mArrowMatrix;                    // +0x174, matrix of mArrowEffs and mNearEffs
    atn::Color mUnk1A4;                             // +0x1A4, only set by the constructor
    float mEffFrame;                                // +0x1B4, frames since the arrow started
    int mDirectionDraw;                             // +0x1B8, set by SetDirectionDraw
    int mDirectionType;                             // +0x1BC, index into the effect pairs
    int mMiniMapIconNo;                             // +0x1C0, -1 if none
    atn::static_vector<PlayerTask*, 8> mPlayers;    // +0x1C4
};

#endif  // CHASEMANAGER_H
