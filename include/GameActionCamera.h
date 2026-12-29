#pragma once
#ifndef GAMEACTIONCAMERA_H
#define GAMEACTIONCAMERA_H

#include "GameCamera.h"
#include "atn/Camera.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

class CharaTask;
namespace atn {
class XSCAObject;
class XSCameraAnimation;
}  // namespace atn

// Camera for the last hit of a battle, some skills and the scene after the battle, sizeof 0x3B8, embedded in GameTask
// at +0xD18. The names of the class and of CharaInfo are in LastWorld_tools.rso (static_vector<, 7>). The debug folder
// "FinishCamera" (0x80378474) names mLength, mTargetRatio, mOffsetY and mAngleOfView; the other names are descriptive.
class GameActionCamera {
public:
    // The names are descriptive; types 2 and 3 are only numbered.
    enum Type {
        TYPE_HIT = 0,           // a place that was hit
        TYPE_CHARA = 1,         // turns around a character with the stick
        TYPE_2 = 2,             // camera animation of a skill, the second one is at the target
        TYPE_3 = 3,             // camera animation of a skill
        TYPE_RESULT = 5,        // the characters one after another, after a battle
        TYPE_RESULT_GROUP = 6   // all characters together
    };

    // One character of the scene after a battle, sizeof 0x20.
    struct CharaInfo {
        CharaTask* mChara;       // +0x00
        atn::Vector3 mPosition;  // +0x04
        atn::Vector3 mRotation;  // +0x10
        int mSkillNum;           // +0x1C, new skills: 30 frames more for each
    };

    GameActionCamera();  // 0x80378474

    void SetTarget(int type, CharaTask* chara, const atn::Vector3& position);  // 0x80378610, name descriptive
    // 0x8037865C, name descriptive
    void AddChara(CharaTask* chara, const atn::Vector3& position, const atn::Vector3& rotation, int skillNum);
    void ClearCharas();           // 0x803786F0, name descriptive: removes the characters
    // 0x803786FC, name descriptive: starts; the other camera is left within this number of frames
    void Start(int frame);
    void SaveCameraMode();        // 0x80378CAC, name descriptive: saves the mode of the GameCamera
    void Stop();                  // 0x80378CCC, name descriptive
    void Update();                // 0x803792F0, name descriptive: moves the camera, every frame
    void SetAnimations(atn::XSCAObject* xsca, atn::XSCAObject* nextXsca);  // 0x8037C690, name descriptive
    void Draw();  // 0x8037C69C, name descriptive: draws the characters

    int mIsRunning;                             // +0x000, 1 while it runs (GameActionCamera::Start, Stop)
    int mType;                                  // +0x004, Type
    atn::Camera mCamera;                        // +0x008
    atn::MindowsScopePtr mMindows;              // +0x1FC
    float mLength;                              // +0x200, 25
    float mAngleOfView;                         // +0x204
    float mTargetRatio;                         // +0x208, 0.5
    float mOffsetY;                             // +0x20C, 12
    CharaTask* mChara;                          // +0x210 (0x8037328C): character that is shown
    atn::static_vector<CharaInfo, 7> mCharaInfos;  // +0x214
    int mCharaInfoIndex;                        // +0x2F8, index in mCharaInfos
    void SetTargetPosition(const atn::Vector3& position) { mTargetPosition = position; }
    // Inlined in GameActionCamera::Update; the name is descriptive.
    const atn::Vector3& GetPosition() const;
    atn::Vector3 mTargetPosition;        // +0x2FC (0x803731C4): goal of a skill
    atn::Vector3 mCharaPosition;         // +0x308, position of mChara at the start
    atn::Vector3 mCharaRotation;         // +0x314
    atn::Vector3 mMovePosition;          // +0x320, the movement of the camera begins here
    atn::Vector3 mStartPosition;         // +0x32C, it ends here; first position of the type
    atn::Vector3 mMoveTarget;            // +0x338, target where the movement begins
    atn::Vector3 mStartTarget;           // +0x344, target where it ends
    int mMoveRestFrame;                  // +0x350, frames that are left (0x80373DC8)
    int mMoveFrame;                      // +0x354, frames of the movement
    int mFrame;                          // +0x358, frame (0x80373198)
    atn::XSCAObject* mXsca;              // +0x35C, camera animation
    atn::XSCAObject* mNextXsca;          // +0x360, follows after mXsca
    int mUnk364;                         // +0x364, only cleared
    GameCamera* mGameCamera;             // +0x368, set by the constructor of GameTask (0x80366148)
    GameCamera::BackupMode mBackupMode;  // +0x36C, mode of mGameCamera before the start
    int mIsBirdView;                     // +0x394, 1 (0x80373288): mGameCamera is changed too
    int mIsBirdViewRotationSet;          // +0x398, mBirdViewRotation is set
    float mBirdViewRotation;             // +0x39C
    float mRewindRate;                   // +0x3A0, 1 at the start, 0 when the replay is rewound
    int mIsMessageStarted;               // +0x3A4, the message of the character was started
    CharaTask* mMotionChara;             // +0x3A8
    float mDistanceOffset;               // +0x3AC, moves the camera away
    float mMinFrame;                     // +0x3B0, shortest time in frames
    int mCheckCollision;                 // +0x3B4, turns until nothing is in the way
};

#endif  // GAMEACTIONCAMERA_H
