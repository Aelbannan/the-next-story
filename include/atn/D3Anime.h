#ifndef ATN_D3ANIME_H
#define ATN_D3ANIME_H

#include "atn/D2A_Task.h"
#include "atn/Matrix3x4.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

namespace atn {

// State of D3Anime and of D3AnimeInstance.
struct D3AnimeFlags {
    // Values of mState. Names descriptive.
    enum { STATE_NONE = 0, STATE_LOADING = 1, STATE_READY = 2 };

    int mState : 8;
    int mVisible : 1;  // tested in Draw (0x80202460, 0x80203328), set by the camp menu (0x8051D868)
    int mIsCentered : 1;  // draws the picture around the position and not from it on; never set
    int mFlag10 : 1;  // never read
    int mDrawEnabled : 1;  // name descriptive, always set
    unsigned int mRest : 20;
};

class D3Anime : public Task {
public:
    // 0x80201E78. start: calls Start(0) at once, else the layout is not loaded before Start.
    static D3Anime* SetTask(Task* parent, const char* name, int start);
    D3Anime(Task* parent, const char* name, int start);
    virtual ~D3Anime();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    void DrawLayout();  // 0x80202460, name descriptive
    int Start(int noWait);  // creates the layout, the argument is that of D2A_Task::SetTask
    D2A_Task* GetModel();
    // Inlined in NewCampPartsMapSelect::Draw; the names are descriptive.
    void SetVisible(int visible) { mAnimeFlags.bits.mVisible = visible; }
    bool IsLoading() const { return mAnimeFlags.bits.mState == D3AnimeFlags::STATE_LOADING; }  // inlined in 0x80517660
    const Matrix3x4& GetMatrix() const { return mMtx; }
    // Inlined in NewCampPartsBase::SetPartRotation and SetAnimePlace; the names are those of D3AnimeInstance.
    void SetPosition(const Vector3& position) { mTrans = position; }
    void SetRotation(const Matrix3x4& rotation) { mRotMtx = rotation; }
    void SetScale(const Vector3& scale) { mScale = scale; }

private:
    int CheckState();

    D2A_Task* mModel;    // +0x48
    char mName[0x40];       // +0x4C
    Matrix3x4 mMtx;             // +0x8C
    Vector3 mTrans;         // +0xBC
    Matrix3x4 mRotMtx;      // +0xC8
    Vector3 mScale;         // +0xF8
    union {
        int raw;
        D3AnimeFlags bits;
    } mAnimeFlags;          // +0x104
};

} // namespace atn

#endif // ATN_D3ANIME_H
