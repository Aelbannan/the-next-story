#pragma once
#ifndef ATN_D2A_MANAGER_H
#define ATN_D2A_MANAGER_H

#include "atn/D2A_Task.h"
#include "atn/Texture.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "std/vector.h"

namespace atn {

// Owner of the window textures and of the common 2D layouts. sizeof 0x1B0 (allocation in D2A_Manager::SetTask),
// constructor 0x801F0DF0, primary vtable 0x80782B10, instance pointer 0x8087F138.
// The names of the members without another source are descriptive.
class D2A_Manager : public Task {
public:
    // Element of TextTable (0x801F36C8). The name is descriptive.
    struct Text {
        int mId;         // +0x00
        wchar_t* mText;  // +0x04: inside of TextTable::mBuffer
    };

    // Texts of the layouts, read from /data/d2anime/d2a_text_xx.u16. sizeof 0x18, constructor 0x801F3490,
    // destructor 0x801F34F8. The name is descriptive.
    class TextTable : public SimpleArray<Text> {
    public:
        // Values of mState. Names descriptive.
        enum { STATE_NONE = 0, STATE_LOADING = 1, STATE_READY = 2 };
        TextTable();
        ~TextTable();
        void LoadRequest(const char* name, int wait);  // 0x801F35B4, name descriptive
        int IsLoading();                               // 0x801F362C, name descriptive
        // 0x801F36C8, name descriptive: splits the lines of the file
        void Parse(const wchar_t* text, unsigned int length);
        // 0x801F3E20, name descriptive: sets the text with that number
        int FindText(std::wstring& text, unsigned int id);

        // Inlined in the destructor and in D2A_Manager::TextTable::Parse; the name is descriptive.
        void Clear() {
            Destroy();
            if (mBuffer != 0) {
                delete[] mBuffer;
                mBuffer = 0;
            }
        }

        int mState;        // +0x08: STATE_
        LH_Binary mFile;   // +0x0C
        wchar_t* mBuffer;  // +0x14: owned array
    };

    // Element of the text split produced by SplitText. sizeof 0x10. The name is descriptive.
    struct TextPart {
        std::wstring mText;  // +0x00
        int mIconId;         // +0x0C: -1 for plain text, else index in sInlineIcons
    };

    static D2A_Manager* SetTask(Task* parent);  // 0x801F0D80, creates the instance when needed

    explicit D2A_Manager(Task* parent);
    virtual ~D2A_Manager();      // slot 0, 0x801F0EF4
    virtual bool Query();        // slot 1, 0x801F0F74
    virtual void Execute();  // slot 2, 0x801F1048
    virtual void Draw();         // slot 3, 0x801F1094, empty

    Texture* GetWindowTexture(int resource, int part);  // 0x801F1098, name descriptive
    void DrawIcon(int iconId, const D2ARect* rect, float alpha);  // 0x801F10E0, name descriptive
    static float GetInlineIconWidth(wchar_t c, const wchar_t** text, float size);  // 0x801F1418, name descriptive
    // 0x801F14FC, name descriptive
    static float GetTextWidth(const wchar_t* text, float size, bool proportional, int lang, float spacing);
    static void SplitText(std::vector<TextPart>& out, const std::wstring& text);  // 0x801F1658, name descriptive
    static float GetIconWidth(int iconId, float size);  // 0x801F1E7C, name descriptive

    static D2A_Manager* instance_;  // 0x8087F138

    // +0x048: wd_01_02.texture, wd_01_01.texture and two more pairs that are never loaded
    Texture mWindowTextures[3][2];
    TextTable mTexts;                         // +0x168
    D2A_Task* mLayouts[10];                   // +0x180: names at 0x8073CE68, frozen; Execute and DrawIcon do the work
    Task* mDrawTask;                          // +0x1A8: the D2A_Task that is drawn, else 0
    Task* mDrawInstance;                      // +0x1AC: the D2A_TaskInstanceBase that is drawn, else 0
};

// 0x801FFA04, name descriptive: reads a layout file into the object.
int ReadLayout(const char* file, unsigned int size, D2A_Data* data, D2A_Manager::TextTable* texts, int loadTexture);

}  // namespace atn

#endif  // ATN_D2A_MANAGER_H
