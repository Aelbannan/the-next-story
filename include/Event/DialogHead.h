#pragma once
#ifndef EVENT_DIALOGHEAD_H
#define EVENT_DIALOGHEAD_H

#include "CharaFaceControl.h"
#include "CharaTask.h"
#include "Config.h"
#include "atn/Camera.h"
#include "atn/IRender.h"
#include "atn/LipSyncControl.h"
#include "atn/ModelBase.h"
#include "atn/Vector3.h"
#include <boost/scoped_ptr.hpp>

namespace Event {

// Head of a character inside of the dialog window: a second CharaTask that is drawn with its own camera. sizeof
// 0x1A18 (allocation in 0x802251F8), constructor 0x8022526C, primary vtable 0x807838A0, IRender part at +0x1424
// with the vtable 0x80783984.
class DialogHead : public CharaTask, public atn::IRender {
public:
    // 0x802251F8, the names of this function and of SetSettings are in LastWorld_tools.rso.
    static DialogHead* SetTask(atn::Task* parent, const CharaTask* chara);

    DialogHead(atn::Task* parent, const CharaTask* chara);
    // The destructor (slot 0, 0x80227FC0) is not written out: it stands behind the weak functions.
    virtual bool Query();        // slot 1, 0x8022589C
    virtual void Execute();  // slot 2, 0x80225DDC
    virtual void Draw();         // slot 3, 0x802262B8

    virtual int GetRenderType();                      // IRender slot 1, 0x80227F98, that of the model
    virtual void VFunc05();                           // IRender slot 5, 0x80227FA8, that of the model
    virtual void Prerender(atn::RenderManager* render); // IRender slot 4, 0x80226320
    virtual void Render(atn::RenderManager* render);  // IRender slot 2, 0x80226B48

    void SetSettings(const Config::DialogHeadConfig& settings) { mSettings = &settings; }
    // Loads the two files with an expression of the face, one for each side.
    void LoadFace(int mood, int moodId);  // 0x80227D2C, name descriptive
    void SetFace(int mood, int moodId, int isRight);  // 0x80227434, name descriptive: shows an expression
    void SetScene(int scene, int side);  // 0x80226B28, name descriptive: selects the scene of the configuration
    void SetLipSync(const atn::LipSyncData* data);              // 0x80227F78, name descriptive: starts to move the lips
    const CharaTask* GetChara() const { return mChara; }        // inlined in Event::Dialog::GetSpeaker

private:
    // Inlined everywhere, the name is descriptive.
    const Config::DialogHeadConfig& GetSettings() const {
        return mSettings != 0 ? *mSettings : Config::Order()->mDialog.mLeft;
    }
    // 0x802254B0, name descriptive: gives the camera of the fading to all models
    void SetFadeCamera(float top, float bottom);
    void SetSide(int isRight);              // 0x80225C80, name descriptive: position and camera for this side
    // Makes the name of a file with an expression; tells whether it exists.
    bool GetFacePath(char* path, int mood, int moodId, int isRight) const;  // 0x80227A94, name descriptive

    const CharaTask* mChara;                      // +0x1428: the character that speaks
    atn::Camera mCamera;                          // +0x142C
    const Config::DialogHeadConfig* mSettings;    // +0x1620
    atn::TextureProjectEffect mFadeParam;         // +0x1624: with the texture of DrawHelper +0x70
    float mFadeRate;                              // +0x1820: from 0 up
    int mHeadNodeNo;                              // +0x1824: node "head"
    atn::Vector3 mHeadPosition;                   // +0x1828: set by Query
    atn::Vector3 mCameraOffset;                   // +0x1834
    boost::scoped_ptr<CharaFaceData> mFaces[7][8][2];  // +0x1840: mood, mood_id, left and right
    atn::LipSyncData mLipSyncData;                // +0x1A00
    int mUnk1A0C;                                 // +0x1A0C
    int mBlinkTime;                               // +0x1A10: frames until the eyes blink
    int mUnk1A14;                                 // +0x1A14: 0
};

}  // namespace Event

#endif  // EVENT_DIALOGHEAD_H
