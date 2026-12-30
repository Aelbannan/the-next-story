#ifndef ATN_D2A_TASK_H
#define ATN_D2A_TASK_H

#include "atn/Crc.h"
#include "atn/D2ARect.h"
#include "atn/D2A_Data.h"
#include "atn/LH_Binary.h"
#include "atn/Task.h"
#include "atn/Vector4.h"
#include "tns/hud_scale.hpp"

namespace atn {

// Plays one 2D layout file (.d2b). sizeof 0x110, constructor 0x801F407C, vtable 0x80782C08.
class D2A_Task : public Task {
    friend class D3Anime;  // Start clears mVisible, CheckState reads mFlags (0x802020B4, 0x80202138)

public:
    // Values of mState. Names descriptive.
    enum {
        STATE_START = 0,
        STATE_FILE = 1,   // the file is loading
        STATE_PARTS = 2,  // the pictures are loading
        STATE_READY = 3,
        STATE_ERROR = 4
    };
    // Creates a layout task; the name is that of the layout file.
    static D2A_Task* SetTask(Task* parent, const char* name, int noWait);  // 0x801F3FF8

    D2A_Task(Task* parent, const char* name, int noWait);  // 0x801F407C
    virtual ~D2A_Task();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    void AdvanceTimer();
    void UpdateParts();  // 0x801F45F4, name descriptive: moves the parts to the current frame
    // Draws the layout. asDrawTask: it is D2A_Manager::mDrawTask meanwhile; 0 for the icons that stand in a text of
    // another layout. The name is descriptive.
    void DrawLayout(int asDrawTask);  // 0x801F465C

    // Set a variable of the layout.
    // 0x801F4728, name descriptive, all five components of a position
    void SetVRect(const char* name, D2ARect& rect);
    // 0x801F4818, name descriptive, without the size (components 2 and 3)
    void SetVariablePosRect(const char* name, D2ARect& rect);
    void SetVariableUv(const char* name, Vector4 uv);  // 0x801F48C8, name from D2A_TaskInstanceBase (0x801D7AC0)
    void SetVColor(const char* name, unsigned int argb);                 // 0x801F4998
    void SetVColorRGB(const char* name, float r, float g, float b);      // 0x801F4AA0
    void SetVColorRGB(const char* name, Color color);  // 0x801F4B4C, name descriptive, 0.0 to 1.0
    void SetVString(const char* name, const char* text);                 // 0x801F4C14
    // 0x801F4CB4, name descriptive: a string variable to a number.
    // A positive width pads it with spaces, a negative one with zeros.
    void SetVInt(const char* name, int value, int width);
    void SetVariableNumber(const char* name, float value);  // removed by the linker, the name is descriptive

    // Change or read a part of the layout. The text is the path of a texture.
    void SetTexture(const char* name, const char* texture);  // 0x801F4D80, name descriptive
    void SetLineSpace(const char* name, float value);  // 0x801F4DDC, name descriptive
    void SetMaskTexture(const char* name, const char* texture);  // 0x801F4E30, name descriptive
    D2ARect GetRect(unsigned int crc);  // 0x801F4E8C, name descriptive, placement of the part
    Color GetColor(unsigned int crc);  // 0x801F4F08, name descriptive
    // 0x801F4F84, name descriptive: both, with the other results of D2A_Common::CalcPlacement
    void GetPlacement(unsigned int crc, D2ARect* rect, Color* color, D2AParam* param, D2AOutTransform* transform);

    // Resumes a layout at the given speed. Inlined everywhere (0x804AC96C has the same code).
    static void Play(D2A_Task* task, float step, int loop) {
        if (task != 0) {
            task->SetTaskPause(0);
            task->SetTimerStep(step);
            task->SetLoop(loop);
        }
    }
    // Stops a layout at a frame, usually the first one; the counterpart of Play, inlined in MP::D2ACommonDialog::Close,
    // MP::D2AMpMenuSetMessage::EndPrevState and 0x804C21E4. The name is descriptive.
    static void Stop(D2A_Task* task, float timer = 0.0f) {
        if (task != 0) {
            task->SetTaskPause(1);
            task->SetTimerStep(-1.0f);
            task->SetTimer(timer);
        }
    }
    // Inlined in NewCampPartsMapSelect::Draw and ResetFrameOn; the names are descriptive.
    void SetVariableFloat(const char* name, float value) { mData.mVars.SetVariableFloat(name, value); }
    // Weak at 0x803D6EF0, the name is descriptive.
    d2a::VarFloat* GetVariableFloat(const char* name) { return mData.mVars.GetVariableFloat(name); }
    // Inlined in MP::D2AMpMenu::UpdateMatch and MP::D2AMpMenuSetRule::Query, the names are descriptive.
    d2a::VarString* GetVariableString(const char* name) { return mData.mVars.GetVariableString(name); }
    d2a::VarPos* GetVariablePos(const char* name) { return mData.mVars.GetVariablePos(name); }
    d2a::VarManager& GetVars() { return mData.mVars; }
    // Inlined in CosEditProtector::DrawContents, the first one is weak at 0x803D70B4; the names are descriptive.
    void SetVariableString(const char* name, const wchar_t* text) { mData.mVars.SetVariableString(name, text); }
    void SetVariableColor(const char* name, float value, int index) {
        mData.mVars.SetVariableColor(name, value, index);
    }
    void SetVariableInt(const char* name, int value) { mData.mVars.SetVariableInt(name, value); }
    D2ARect GetRect(const char* name) { return GetRect(atn::crc32(name)); }
    // The same as 0x801F4F84 for a name. Inlined in NewTitleTask::Draw, the name is descriptive.
    void GetPlacement(const char* name, D2ARect* rect, Color* color, D2AParam* param, D2AOutTransform* transform) {
        GetPlacement(atn::crc32(name), rect, color, param, transform);
    }
    Color GetColor(const char* name) { return GetColor(atn::crc32(name)); }
    // The same flag as Task::FreezeTask and MeltTask. Not the same functions: the loop of D2A_TaskGroup over these two
    // is not that of TaskGroup::FreezeTask. The names are descriptive.
    void Freeze() { mFlags |= 4; }
    void Melt() { mFlags &= ~4; }
    // Weak at 0x803D6EF8 and 0x803D6F78; the names are those of D2A_TaskInstance.
    void SetVariablePos(const char* name, float value, int index) {
        mData.mVars.SetVariablePos(name, value, index);
    }
    void ResetTimer() { mTimer = 0.0f; }  // 0x803D2A54, name descriptive, back to the first frame
    float GetTimer() const { return mTimer; }  // 0x803CFC64
    void SetTimer(float timer) { mTimer = timer; }
    float GetTimerStep() const { return mTimerStep; }
    void SetTimerStep(float step) { mTimerStep = step; }
    void SetLoop(int loop) { mLoop = loop; }
    void SetPlaying(int playing) { mPlaying = playing; }  // inlined in Em208Queen::Draw, name descriptive
    void SetLayer(int value) { mLayer = value; }        // inlined in MenuCommonTask::AddButtonHint
    float GetLastFrame() const { return mData.mLastFrame; }
    void SetTimerEnd() { mTimer = GetLastFrame(); }  // 0x803D213C, name descriptive, goes to the end
    // Of the port, for a layout whose shapes cover the picture: they cover the window then, also with the setting
    // aspect. The layout must not have texts.
    void SetCoversWindow(bool covers) { mCoversWindow = covers; }
    // Of the port, for the displays over the field and the battle: they follow the setting hud_scale.
    void SetHudAnchor(const tns::hud::HudAnchor& anchor) { mHudAnchor = anchor; }
    void SetVisible(int visible) { mVisible = visible; }  // inlined in 0x803D022C, the name is descriptive
    bool IsFinished() const {  // inlined in ShopUpGrade::DrawUpgradePage, the name is descriptive
        float last = mData.mLastFrame;
        return mTimer >= last;
    }

    D2A_Data mData;              // +0x48

private:
    void DrawParts();  // of the port, in the size of hud_scale

    LH_Binary mHandle;           // +0xF0
    int mState;                  // +0xF8
    // Names of the flags are descriptive.
    int mNoWait : 1;             // +0xFC, bit 31: Query does not wait for the textures
    int mVisible : 1;            // bit 30
    int mPlaying : 1;            // bit 29
    int mLoop : 1;               // bit 28
    int mLoaded : 1;             // bit 27
    int mRequested : 1;          // bit 26
    float mTimer;                // +0x100
    float mTimerStep;            // +0x104
    int mLayer;                  // +0x108
    int mField10C;               // +0x10C, never used
    bool mCoversWindow;          // of the port
    tns::hud::HudAnchor mHudAnchor;  // of the port
};

}  // namespace atn

#endif  // ATN_D2A_TASK_H
