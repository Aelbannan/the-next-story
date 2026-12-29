#pragma once
#ifndef MINIMAPTASK_H
#define MINIMAPTASK_H

#include "atn/Camera.h"
#include "atn/Color.h"
#include "atn/D2A_Task.h"
#include "atn/IRender.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Model.h"
#include "atn/Task.h"
#include "atn/Texture.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "atn/static_vector.h"

class CharaTask;

// The radar in the corner of the screen, or the whole map of a town. sizeof 0x1610 (operator new in
// MiniMapTask::SetTask), constructor 0x804A7F18, vtable 0x80790818. The names of the members and of the
// nested types are descriptive.
class MiniMapTask : public atn::Task, public atn::IRender {
public:
    MiniMapTask(atn::Task* parent, const char* name);  // 0x804A7F18
    virtual ~MiniMapTask();                            // 0x804A83E4
    virtual bool Query();                              // 0x804A8504
    virtual void Execute();                            // 0x804A8644
    virtual void Draw();                               // 0x804A894C
    virtual int GetRenderType();                       // 0x804AC3E8, calls the same method of mModel
    virtual void VFunc05();                            // 0x804AC3F8, calls the same method of mModel
    virtual void Prerender(atn::RenderManager* render);  // 0x804AB060
    virtual void Render(atn::RenderManager* render);   // 0x804ABA2C

    // 0x804A7EA4, name descriptive: creates the task, 0 without a parent
    static MiniMapTask* SetTask(atn::Task* parent, const char* name);

    // 0x804AABA8, name descriptive: adds an icon, returns its number or -1
    int AddIcon(atn::Vector3 position, atn::Color color, float scale);
    void RemoveIcon(int iconNo);                                        // 0x804AAD54, name descriptive: removes an icon
    // 0x804AAD68, name descriptive: adds an icon that follows a character
    void AddCharaIcon(CharaTask* chara, const atn::Color& color);
    void RemoveCharaIcon(CharaTask* chara);  // 0x804AAFCC, name descriptive: removes it

    // Inlined in 0x8036A8C0 and by the event scripts; the names are descriptive.
    void SetEnable(int enable) { mEnable = enable; }
    void ToggleDrawAll() { mDrawAll = !mDrawAll; }

private:
    enum {
        ICON_MAX = 64,
        OFF_AREA_MAX = 8
    };

    // sizeof 0x2C
    struct Icon {
        Icon() : mVisible(-1), mGlobalFlag(-1), mShowOutside(1) {}
        Icon(atn::Vector3 position, atn::Color color, float scale, int showOutside = 1)
            : mVisible(1), mGlobalFlag(-1), mColor(color), mPosition(position), mShowOutside(showOutside),
              mScale(scale) {}

        int mVisible;            // +0x00, -1 if the entry is free
        int mGlobalFlag;         // +0x04, the icon needs this flag; -1 if none
        atn::Color mColor;       // +0x08
        atn::Vector3 mPosition;  // +0x18
        int mShowOutside;        // +0x24, draws an arrow at the edge while the position is outside of the radar
        float mScale;            // +0x28
    };

    // Icon of a character, sizeof 8.
    struct CharaIcon {
        CharaIcon() : mChara(0), mIconNo(-1) {}
        CharaIcon(CharaTask* chara, int iconNo) : mChara(chara), mIconNo(iconNo) {}

        CharaTask* mChara;  // +0x0
        int mIconNo;        // +0x4
    };

    // Values of the table that belongs to the map (0x804AA490). sizeof 0x64
    struct Param {
        Param()
            : mX(0.0f), mY(0.0f), mWidth(0.0f), mHeight(0.0f), mOffsetX(0.0f), mOffsetY(0.0f), mRadius(0.0f),
              mInnerRadius(0.0f), mRange(500.0f), mColor(1.0f, 1.0f, 1.0f, 0.0f), mArrowColor(1.0f, 1.0f, 1.0f, 1.0f),
              mPointColor(1.0f, 1.0f, 1.0f, 1.0f), mArrowSize(16.0f), mArrowShineSize(20.0f), mPointSize(8.0f),
              mPointShineSize(12.0f) {}

        float mX;                // +0x00, the radar on the screen
        float mY;                // +0x04
        float mWidth;            // +0x08
        float mHeight;           // +0x0C
        float mOffsetX;          // +0x10, column 「offX」, never read
        float mOffsetY;          // +0x14, column 「offY」, never read
        float mRadius;           // +0x18, radius of the radar for a width of 128
        float mInnerRadius;      // +0x1C, column 「innerRadius」, never read
        float mRange;            // +0x20, column 「scale」 of the line
        atn::Color mColor;       // +0x24
        atn::Color mArrowColor;  // +0x34, of the shine around the arrow at the edge
        atn::Color mPointColor;  // +0x44, of the shine around the point
        float mArrowSize;        // +0x54
        float mArrowShineSize;   // +0x58
        float mPointSize;        // +0x5C
        float mPointShineSize;   // +0x60
    };

    // Part of the map with a lower floor. sizeof 0x18
    struct LowerLayer {
        bool IsInside(const atn::Vector3& position) const {
            return position.y <= mTop && position.x > mX && position.x < mX + mWidth && position.z > mZ &&
                   position.z < mZ + mDepth;
        }

        float mX;      // +0x00
        float mZ;      // +0x04
        float mWidth;  // +0x08
        float mDepth;  // +0x0C
        float mTop;    // +0x10
        float mAlpha;  // +0x14, of the parts of the upper floor
    };

    int GetDrawAll() const { return mDrawAll; }  // 0x804A9E44
    void DrawWholeMap();                            // 0x804A9EB4, name descriptive: Draw for the whole map
    void ParseTable();                              // 0x804AA490, name descriptive: reads the table
    void RenderWholeMap(atn::RenderManager* manager);  // 0x804ABF84, name descriptive: Render for the whole map

    int mEnable;                                               // +0x004C
    atn::LH_Binary mTable;                                     // +0x0050
    atn::Texture mUnk58;                                       // +0x0058, never loaded
    atn::Texture mArrowTexture;                                // +0x0088, mmap_triangle01
    atn::Texture mPointTexture;                                // +0x00B8, mmap_circle01
    atn::Texture mBaseMask;                                    // +0x00E8, mmap_base_mask
    atn::Texture mArrowMask;                                   // +0x0118, mmap_triangle01_mask
    atn::Texture mPointMask;                                   // +0x0148, mmap_circle01_mask
    atn::Texture mArrowShine;                                  // +0x0178, mmap_shine_triangle
    atn::Texture mPointShine;                                  // +0x01A8, mmap_shine_circle
    atn::Texture mPlayerTexture;                               // +0x01D8, mmap_arrow
    atn::Model mModel;                                         // +0x0208
    atn::D2A_Task* mLayout;                                    // +0x05D8
    Param mParam;                                              // +0x05DC
    atn::Camera mCamera;                                       // +0x0640
    Icon mIcons[ICON_MAX];                                     // +0x0834
    atn::static_vector<CharaIcon, ICON_MAX> mCharaIcons;       // +0x1334
    // Area without radar. The two halves are copied one after the other (0x804AA490), so they are vectors of their own.
    struct OffArea {
        atn::Vector2 mPosition;
        atn::Vector2 mSize;
    };
    atn::static_vector<OffArea, OFF_AREA_MAX> mOffAreas;         // +0x1538, no radar in these (x, z, width, depth)
    atn::MindowsScopePtr mFolder;                              // +0x15BC
    float mCameraLength;                                       // +0x15C0
    atn::Texture mUnk15C4;                                     // +0x15C4, never used
    LowerLayer mLowerLayer;                                    // +0x15F4
    int mDrawAll;                                              // +0x160C, changed with a button (0x8036A8C0)
};

#endif  // MINIMAPTASK_H
