#ifndef ATN_D2A_TASKINSTANCE_H
#define ATN_D2A_TASKINSTANCE_H

#include "atn/D2A_Task.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"

namespace atn {

// Base of the instances; the name is in the type information.
class ID2A_TaskInstance : public Task {
public:
    explicit ID2A_TaskInstance(Task* parent) : Task(parent) {}
};

// The methods are defined in D2A_TaskInstance.cpp, which instantiates the three classes.
// Draws a shared layout with its own time and its own values for VAR_MAX variables and TEXT_MAX texts. The class
// names are in the type information (<8, 2>, <32, 8> and <64, 8>); the names of the methods and members are
// descriptive. sizeof of <32, 8> is 0x260.
template <int VAR_MAX, int TEXT_MAX>
class D2A_TaskInstanceBase : public ID2A_TaskInstance {
    friend class D3AnimeInstance;  // Start clears mVisible, CheckState reads mFlags (0x80202CA4, 0x80202D20)

public:
    // Creates an instance. 0x801F4FF4 <64, 8>, 0x801F64D0 <32, 8>, 0x801F8994 <8, 2>
    static D2A_TaskInstanceBase* SetTask(Task* parent, const char* name);

    D2A_TaskInstanceBase(Task* parent, const char* name);
    virtual ~D2A_TaskInstanceBase();

    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    // 0x801F69A8 <32, 8>
    void AdvanceTimer();

    // 0x801F6A38 <32, 8>
    void DrawTask();

    // Passes time and variables on to the layout. 0x801F54CC <64, 8>, 0x801F6A98 <32, 8>, 0x801F8E6C <8, 2>
    void Apply();

    // 0x801F6C10 <32, 8>
    D2A_Data* GetData();
    // 0x801F6C2C <32, 8>
    float GetLastFrame() const;
    // 0x801F6C38 <32, 8>
    d2a::VarFloat* GetVariableFloat(const char* name);

    // Keep a value until the layout is drawn.
    // 0x801F5644 <64, 8>, 0x801F6C80 <32, 8>, 0x801F8FE4 <8, 2>
    void SetVariableFloat(const char* name, float value);
    // 0x801F5740 <64, 8>, 0x801F6D7C <32, 8>, 0x801F90E0 <8, 2>
    void SetVariablePos(const char* name, float value, int index);
    // 0x801F6E78 <32, 8>
    void SetVariableRect(const char* name, D2ARect& rect);
    // 0x801F72D4 <32, 8>: without the size
    void SetVariablePosNoSize(const char* name, D2ARect& rect);
    void SetVariableUv(const char* name, float value, int index);
    // 0x801F583C <64, 8>, 0x801F7590 <32, 8>
    void SetVariableUv(const char* name, Vector4 uv);
    // 0x801F791C <32, 8>: component 0 is alpha, 1 to 3 are the colors; 0.0 to 255.0
    void SetVariableColor(const char* name, float value, int index);
    // 0x801F7A18 <32, 8>
    void SetVariableColor(const char* name, unsigned int argb);
    // 0x801F7DF0 <32, 8>
    void SetVariableColor(const char* name, float r, float g, float b);
    // 0x801F5BC8 <64, 8>, 0x801F80A8 <32, 8>: 0.0 to 1.0
    void SetVariableColor(const char* name, Color color);
    // 0x801F5E9C <64, 8>, 0x801F837C <32, 8>
    void SetVariableString(const char* name, const wchar_t* text);
    // 0x801F60B8 <64, 8>, 0x801F8598 <32, 8>, 0x801F91DC <8, 2>: the same as D2A_Task::SetVInt
    void SetVariableNumber(const char* name, int value, int width);
    void SetVariableNumber(const char* name, float value);  // removed by the linker, the name is descriptive
    // 0x801F6350 <64, 8>
    void SetVariableInt(const char* name, int value);

    // 0x801F8830 <32, 8>: placement of a part of the layout
    D2ARect GetRect(const char* name);

    float GetTimer() const { return mTimer; }
    void SetTimer(float timer) { mTimer = timer; }
    float GetStep() const { return mStep; }
    void SetStep(float step) { mStep = step; }
    void SetLoop(int loop) { mLoop = loop != 0; }      // 0x803D2148, weak
    void SetPlaying(int playing) { mPlaying = playing != 0; }  // inlined in gmk::ItemSlot::IsLoading, name descriptive
    void ResetTimer() { mTimer = 0.0f; }  // 0x803D2A60, name descriptive, weak
    void SetTimerEnd() { mTimer = GetLastFrame(); }  // 0x803D215C, name descriptive, weak: goes to the end
    bool IsFinished() const {  // inlined in NewCampPartsOption::Execute, like D2A_Task::IsFinished
        float last = GetLastFrame();
        return mTimer >= last;
    }
    // Of the port, see D2A_Task::SetHudAnchor.
    void SetHudAnchor(const tns::hud::HudAnchor& anchor) { mHudAnchor = anchor; }
    void SetVisible(bool visible) { mVisible = visible; }  // inlined in CosEditProtector::Open, name descriptive

private:
    enum { VAR_FLOAT = 0, VAR_POS = 1, VAR_UV = 2, VAR_COLOR = 3, VAR_INT = 5 };

    union Value {
        float mFloat;
        int mInt;
    };

    struct Var {
        signed char mType;   // +0x00
        signed char mIndex;  // +0x01
        float GetFloat() const { return mValue.mFloat; }
        unsigned int mCrc;   // +0x04, of the name
        Value mValue;        // +0x08
    };

    struct Text {
        unsigned int mCrc;   // +0x00
        std::wstring mText;  // +0x04
    };

    // Replaces the value of the same variable or adds a new one. Inlined everywhere; the names are descriptive.
    void SetVar(const Var& var) {
        for (unsigned int i = 0; i < mVars.size(); i++) {
            if (var.mType == mVars[i].mType && var.mIndex == mVars[i].mIndex && var.mCrc == mVars[i].mCrc) {
                mVars[i].mValue.mInt = var.mValue.mInt;
                return;
            }
        }
        mVars.push_back(var);
    }
    void SetText(const Text& text) {
        for (unsigned int i = 0; i < mTexts.size(); i++) {
            if (text.mCrc == mTexts[i].mCrc) {
                mTexts[i].mText = text.mText;
                return;
            }
        }
        mTexts.push_back(text);
    }

    D2A_Task* mTask;                       // +0x48
    unsigned char mPlaying;                // +0x4C
    unsigned char mLoop;                   // +0x4D
    unsigned char mVisible;                // +0x4E
    float mTimer;                          // +0x50
    float mStep;                           // +0x54
    static_vector<Var, VAR_MAX> mVars;     // +0x58
    static_vector<Text, TEXT_MAX> mTexts;  // +0x1DC for <32, 8>
    tns::hud::HudAnchor mHudAnchor;        // of the port
};

// The names of the big and the little one are in LastWorld_tools.rso; the sizes are inferred from them. The loops of
// 0x803D0B20 show that the calls go through a function.
class D2A_TaskInstanceFBig : public D2A_TaskInstanceBase<64, 8> {
public:
    static D2A_TaskInstanceFBig* SetTask(Task* parent, const char* name) {
        return static_cast<D2A_TaskInstanceFBig*>(D2A_TaskInstanceBase<64, 8>::SetTask(parent, name));
    }
};

// The usual size. The name is in LastWorld_tools.rso; there is no type information of its own because SetTask creates
// the base class.
class D2A_TaskInstance : public D2A_TaskInstanceBase<32, 8> {
public:
    static D2A_TaskInstance* SetTask(Task* parent, const char* name) {
        return static_cast<D2A_TaskInstance*>(D2A_TaskInstanceBase<32, 8>::SetTask(parent, name));
    }
};

class D2A_TaskInstanceLittle : public D2A_TaskInstanceBase<8, 2> {
public:
    static D2A_TaskInstanceLittle* SetTask(Task* parent, const char* name) {
        return static_cast<D2A_TaskInstanceLittle*>(D2A_TaskInstanceBase<8, 2>::SetTask(parent, name));
    }
};

}  // namespace atn

#endif  // ATN_D2A_TASKINSTANCE_H
