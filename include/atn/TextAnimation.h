#ifndef ATN_TEXTANIMATION_H
#define ATN_TEXTANIMATION_H

#include "atn/Color.h"
#include "atn/Task.h"
#include "atn/Vector2.h"
#include "std/basic_string.h"
#include "std/vector.h"

namespace atn {

// Shows texts character by character, sizeof 0xB0 (0x800D94F8). The names of the members and of the nested types are
// descriptive.
class TextAnimation : public Task {
public:
    // How a character that appears is drawn, sizeof 0x0C.
    struct Param {
        Param() : mOffset(0.0f, 0.0f), mAlpha(1.0f) {}  // 0x800D98DC

        Vector2 mOffset;  // +0x00
        float mAlpha;     // +0x08
    };
    // Gets the progress of the character, 0 to 1.
    typedef Param (*Effect)(float rate);

    enum { NUM_EFFECTS = 4 };
    enum Align { ALIGN_CENTER, ALIGN_LEFT, ALIGN_RIGHT };
    enum Flags { FLAG_OUTLINE = 1, FLAG_SHADOW = 2, FLAG_BOLD = 4 };

    // One text, sizeof 0x48.
    struct Text {
        void ResetTimer() { mTimer = 0.0f; }  // 0x800DAD3C, name descriptive

        unsigned int mId;     // +0x00: texts with the same id can wait for each other
        float mTimerMax;      // +0x04
        std::wstring mText;   // +0x08
        Vector2 mPosition;    // +0x14
        int mEffect;          // +0x1C: number of the function in mEffects
        int mAlign;           // +0x20
        unsigned int mFlags;  // +0x24
        Color mColor;         // +0x28: the alpha comes from the effect
        float mSize;          // +0x38
        float mSpeed;         // +0x3C
        int mWait;            // +0x40: starts after the texts with the same id
        float mTimer;         // +0x44
    };

    explicit TextAnimation(Task* parent);  // 0x800D9410
    virtual ~TextAnimation();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    static TextAnimation* SetTask(Task* parent);  // 0x800D94F8, name descriptive

    void Update();                     // 0x800D9560, name descriptive: next frame
    void FadeOut(int frame);           // 0x800DAA3C, name descriptive: fades all texts out, 0 removes them at once
    void AddText(const Text& text);  // 0x800DAB68, name descriptive
    void ShowAll();                    // 0x800DBC1C, name descriptive: shows all texts completely
    bool IsShownAll();                 // 0x800DBCC8, name descriptive: whether all texts are shown completely
    int GetFade() const { return mFade; }  // inlined in Event::Dialog (0x802291BC, 0x80229414)

    static TextAnimation* instance_;  // 0x8087F008

private:
    static Param EffectFade(float rate);   // 0x800D98C8, name descriptive: appears in its place
    static Param EffectFromLeft(float rate);  // 0x800D98F4, name descriptive
    static Param EffectFromRight(float rate);  // 0x800D9918, name descriptive
    static Param EffectFromBelow(float rate);  // 0x800D993C, name descriptive

    // 0x800D9960, name descriptive: draws the first characters of a text
    void DrawText(const Text& text, int count, int index) const;

    // The next six have one element for each text.
    std::vector<Text> mTexts;                   // +0x48
    std::vector<int> mCurrent;                  // +0x54: last character that is shown
    std::vector<std::vector<float> > mTimers;   // +0x60: time of each character
    std::vector<float> mInterval;               // +0x6C: time from one character to the next
    std::vector<float> mDuration;               // +0x78: time in which a character appears
    std::vector<int> mWait;                     // +0x84: frames until the text starts
    Effect mEffects[NUM_EFFECTS];               // +0x90
    int mFadeMax;                               // +0xA0
    int mFade;                                  // +0xA4: frames until all texts are removed, -1 for never
    float mCharTime;                            // +0xA8
    float mIntervalRate;                        // +0xAC
};

}  // namespace atn

#endif  // ATN_TEXTANIMATION_H
