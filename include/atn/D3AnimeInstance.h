#ifndef ATN_D3ANIMEINSTANCE_H
#define ATN_D3ANIMEINSTANCE_H

#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/Matrix3x4.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

namespace atn {

class D3AnimeInstance : public Task {
public:
    static D3AnimeInstance* SetTask(Task* parent, const char* name, int start);  // 0x80202A6C
    D3AnimeInstance(Task* parent, const char* name, int start);
    virtual ~D3AnimeInstance();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    int Start(int noWait);  // the argument is not used; NewCampPartsOption::NewCampPartsOption passes 1
    D2A_TaskInstanceBase<32, 8>* GetModel();
    // 0x8020303C, name descriptive: takes scale, rotation and position from a matrix
    void SetMatrix(const Matrix3x4& matrix);
    void CalcMatrix();                          // 0x80203260, name descriptive
    void DrawLayout();                          // 0x80203328, name descriptive
    // Inlined in NewCampPartsMapSelect::Draw; the names are descriptive.
    void SetVisible(int visible) { mAnimeFlags.bits.mVisible = visible; }
    bool IsLoading() const { return mAnimeFlags.bits.mState == D3AnimeFlags::STATE_LOADING; }  // inlined in 0x80517660
    const Matrix3x4& GetMatrix() const { return mMtx; }
    const Matrix3x4& GetRotation() const { return mRotMtx; }
    // Inlined in GameUI::SetHateMarkPosition; the names are descriptive.
    void SetPosition(const Vector3& position) { mTrans = position; }
    void SetRotation(const Matrix3x4& rotation) { mRotMtx = rotation; }
    void SetScale(const Vector3& scale) { mScale = scale; }

private:
    int CheckState();

    D2A_TaskInstanceBase<32, 8>* mModel;    // +0x48
    char mName[0x40];       // +0x4C
    Matrix3x4 mMtx;             // +0x8C
    Vector3 mTrans;             // +0xBC
    Matrix3x4 mRotMtx;          // +0xC8
    Vector3 mScale;             // +0xF8
    union {
        int raw;
        D3AnimeFlags bits;
    } mAnimeFlags;          // +0x104
};

} // namespace atn

#endif // ATN_D3ANIMEINSTANCE_H
