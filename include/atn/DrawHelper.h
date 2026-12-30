#pragma once
#ifndef ATN_DRAWHELPER_H
#define ATN_DRAWHELPER_H

#include "atn/CommandBuffer.h"
#include "atn/Font.h"
#include "atn/IRender.h"
#include "atn/Matrix3x4.h"
#include "atn/Sphere.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "std/basic_string.h"

namespace atn {
class ColliObject;
class ColliTree;

// Draws text and simple shapes, sizeof 0x504 (0x8005DD60). The nested classes are the queued commands; their
// vtables follow that of DrawHelper (0x807777C0), so they are defined inside of it.
// Member names without a source in their comment are descriptive.
class DrawHelper {
public:
    // Values of ComDrawFont::mShadowKind. Names after the flags of Font that they set.
    enum { SHADOW_NONE = 0, SHADOW_DROP = 1, SHADOW_OUTLINE4 = 2, SHADOW_OUTLINE8 = 3 };
    // Blend modes of the commands. Names descriptive, after the modes of Material with the same factors.
    enum { BLEND_ALPHA = 0, BLEND_ADD = 1, BLEND_SCREEN = 2, BLEND_SUBTRACT = 3, BLEND_SUBTRACT2 = 4 };
    DrawHelper() : mLayer(18) {
        mMatrix.SetIdentity();
        mTextMatrix.SetIdentity();
    }  // RenderManager::LAYER_2D_OBJECT; inlined in CreateInstance
    virtual ~DrawHelper();                                // 0x8005DE30

    static void CreateInstance();  // 0x8005DD60, name descriptive: creates the instance
    // 0x8005DED8, name descriptive: size of the memory for the commands of a frame
    void Create(int size, const std::string& fontName);

    void DrawFont(float x, float y, float z, float w, float h, const char* text, unsigned int color, bool proportional,
                  int lang, float spacing, bool add);  // 0x800616C0
    void DrawFont(float x, float y, float z, float w, float h, const char* text, unsigned int color,
                  bool proportional) {
        DrawFont(x, y, z, w, h, text, color, proportional, 0, 0.0f, false);  // weak at 0x80221CAC
    }
    // 0x80061824
    void DrawFontU(float x, float y, float z, float w, float h, const wchar_t* text, unsigned int color,
                   bool proportional, int lang, float spacing, bool add, int shadowKind, float shadowOffsetX,
                   float shadowOffsetY, unsigned int shadowColor);
    // 0x80061AE4, name descriptive: the same with soft edges on the left and right. The last three are the left edge of
    // the visible area, its width and the part of the width that fades.
    void DrawFontSideFade(float x, float y, float z, float w, float h, const wchar_t* text, unsigned int color,
                          bool proportional, int lang, float spacing, bool add, int shadowKind, float shadowOffsetX,
                          float shadowOffsetY, unsigned int shadowColor, float left, float width, float fade);

    // Vertex of the shapes without a texture, sizeof 0x10. The names are descriptive.
    struct LineVertex {
        LineVertex() {}  // 0x800610A0
        void Set(const Vector3& position, unsigned int color) {
            mPosition = position;
            mColor = color;
        }

        Vector3 mPosition;    // +0x00
        unsigned int mColor;  // +0x0C, 0xAARRGGBB
    };

    // A whole texture; the bool turns the blending on. The name is in LastWorld_tools.rso with the arguments of
    // 0x8005DFC8.
    void DrawD2(float x, float y, float z, float w, float h, unsigned int color, GXTexObj* texture,
                bool blend);  // 0x8005DF90
    void DrawD2(float x, float y, float z, float w, float h, unsigned int color, Texture* texture,
                bool blend);  // 0x8005DFC8
    // A part of a texture, with u and v of two opposite corners.
    void DrawTexture(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                     unsigned int color, GXTexObj* texture, int is2D, bool blend);  // 0x8005E000, name descriptive
    // Fills the screen with a texture.
    void DrawFullScreen(float z, unsigned int color, GXTexObj* texture);  // 0x8005ED6C, name descriptive

    void DrawD2Rect(float x, float y, float z, float w, float h, unsigned int color);  // 0x80060D58
    void DrawLine(const Vector3& start, const Vector3& end, float depth, unsigned int color);  // 0x80063764

    // All of these draw a part of a texture: position and size, then u and v of two opposite corners of the part. The
    // command they queue tells them apart: ComDrawTextureMono has no colors, ComDrawTextureMask a second texture.
    // With a rotation x and y are the center of the rectangle; the three values before the part are the point
    // around which it is turned, relative to that center, and the angle.
    void DrawD2UV(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                  unsigned int color, Texture* texture, int blendMode, bool blend);  // 0x8005E3E4, name descriptive
    // 0x8005E40C, name descriptive
    void DrawTextureAdd(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                        unsigned int color, GXTexObj* texture, int blendMode, bool blend);
    // 0x8005E7F4, name descriptive: with a whole mask
    void DrawD2UVWholeMask(float x, float y, float z, float w, float h, float left, float top, float right,
                           float bottom, unsigned int color, Texture* texture, Texture* mask);
    void DrawD2UVMask(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                      float maskLeft, float maskTop, float maskRight, float maskBottom, unsigned int color,
                      Texture* texture, Texture* mask, int blendMode);  // 0x8005E838, name descriptive
    // The next two turn the texture around its center.
    // 0x8005EDF0, name descriptive
    void DrawD2UVRotate(float x, float y, float z, float w, float h, float angle, float left, float top, float right,
                        float bottom, unsigned int color, Texture* texture, int blendMode, bool blend);
    // 0x8005EE38, name descriptive
    void DrawD2UVRotateMaskCenter(float x, float y, float z, float w, float h, float angle, float left, float top,
                                  float right, float bottom, float maskLeft, float maskTop, float maskRight,
                                  float maskBottom, unsigned int color, Texture* texture, Texture* mask, int blendMode);
    void DrawD2UVRotate(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                        float left, float top, float right, float bottom, unsigned int color, Texture* texture,
                        int blendMode, bool blend);  // 0x8005EEA0, name descriptive
    void DrawTextureRotate(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                           float left, float top, float right, float bottom, unsigned int color, GXTexObj* texture,
                           int blendMode, bool blend);  // 0x8005EEE0, name descriptive
    // 0x8005F36C, name descriptive
    void DrawD2UVRotateMask(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                            float left, float top, float right, float bottom, float maskLeft, float maskTop,
                            float maskRight, float maskBottom, unsigned int color, Texture* texture, Texture* mask,
                            int blendMode);
    void DrawD2MonoUV(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                      unsigned int color, Texture* texture);  // 0x8005F90C
    void DrawD2MonoUVMask(float x, float y, float z, float w, float h, float left, float top, float right, float bottom,
                          float maskLeft, float maskTop, float maskRight, float maskBottom, unsigned int color,
                          Texture* texture, Texture* mask);  // 0x8005FD80, name descriptive
    // 0x800602E8, name descriptive
    void DrawD2MonoUVRotate(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                            float left, float top, float right, float bottom, unsigned int color, Texture* texture);
    // 0x800607C0, name descriptive
    void DrawD2MonoUVRotateMask(float x, float y, float z, float w, float h, float centerX, float centerY, float angle,
                                float left, float top, float right, float bottom, float maskLeft, float maskTop,
                                float maskRight, float maskBottom, unsigned int color, Texture* texture, Texture* mask);

    // Outline of a rectangle.
    void DrawD2LineRect(float x, float y, float z, float w, float h, unsigned int color);  // 0x800610A4
    // 0x8006144C, name descriptive: line
    void DrawD2Line(float startX, float startY, float endX, float endY, float z, unsigned int color);

    // Frame of a window: four corners of the first texture, sides of the second one. The scale is that of the corners.
    // 0x80061E2C, name descriptive
    void DrawWindow(float x, float y, float z, float w, float h, float marginX, float marginY, float scaleX,
                    float scaleY, unsigned int color, Texture* corner, Texture* side, int blendMode);

    // Both queue a draw command.
    // 0x80062908, name descriptive
    void DrawColliObject(ColliObject* object, int unused1, int color, int attrColor, int unused2, float depth);
    // 0x8006297C, name descriptive
    void DrawColliTree(ColliTree* tree, int unused1, int color, int attrColor, int unused2, float depth);

    void DrawBox(const Vector3& center, const Vector3& halfSize, float depth, unsigned int color,
                 const Matrix3x4* matrix);  // 0x800629F0, name descriptive: box, turned by the matrix if there is one

    // Vertex of the shapes with a texture, sizeof 0x18. The names are descriptive.
    struct Vertex {
        Vertex() {}  // 0x8005E3E0
        void Set(const Vector3& position, unsigned int color, const Vector2& uv) {  // 0x800F831C
            mPosition = position;
            mColor = color;
            mUV = uv;
        }

        Vector3 mPosition;    // +0x00
        unsigned int mColor;  // +0x0C, 0xAARRGGBB
        Vector2 mUV;          // +0x10
    };

    // Rectangle of the size 1 in 3D, with a mask, that is scaled, turned and moved.
    void DrawD3RectMask(const Vector3& position, const Vector3& rotation, const Vector3& scale, float depth,
                        const Vector2& uvMin, const Vector2& uvMax, unsigned int color, Texture* texture, Texture* mask,
                        int zTest);  // 0x80064AC4, name descriptive
    // 0x80064F00, name descriptive: copies the vertices and queues them.
    void DrawD3Vertices(const Vertex* vertices, int num, GXPrimitive primitive, Texture* texture, Texture* mask,
                        float depth);

    static DrawHelper* GetInstance() { return instance_; }  // 0x800F7250, name descriptive
    // 0x80062C8C: the wall of a cylinder around a point. The names are descriptive.
    void DrawCylinder(float x, float y, float z, float depth, float radius, float height,
                      unsigned int num, unsigned int color);
    // 0x80062F7C, name descriptive: the same with an arrow at its upper end that shows a direction.
    void DrawCylinderArrow(float x, float y, float z, float depth, float radius, float height, float rotationY,
                           unsigned int num, unsigned int color);
    // 0x80063200, name descriptive: circle on the ground
    void DrawCircle(float x, float y, float z, float depth, float radius, unsigned int num, unsigned int color);
    // 0x80063484: sector of a circle with its center direction and angle. The names are descriptive.
    void DrawFan(float x, float y, float z, float rotationY, float depth, float radius, float angle,
                 unsigned int num, unsigned int color);
    // 0x800638B0, name descriptive: line with an arrow head at its end;
    // a length of 0 or less gives a part of that of the line.
    void DrawArrow(const Vector3& start, const Vector3& end, float depth, float headLength, unsigned int color);
    void DrawLineSphere(const Vector3& center, float radius, float depth, unsigned int color);  // 0x80063D3C
    void DrawLineSphere(const Sphere& sphere, float depth, unsigned int color) {
        DrawLineSphere(sphere.mCenter, sphere.mRadius, depth, color);
    }
    // 0x800641CC, name descriptive: cone around a direction, the angle between the two is in degrees.
    void DrawCone(const Vector3& position, const Vector3& direction, float length, float angle, float depth,
                  unsigned int color);
    // 0x8006471C, name descriptive: capsule.
    void DrawCapsule(const Vector3& start, const Vector3& end, float radius, float depth, unsigned int color);

    Texture* GetWhiteTexture() { return &mWhite; }  // inlined in D2A_Texture::Draw, the name is descriptive

    // Base of the queued commands, sizeof 0x08. The class name is in the RTTI at 0x80777B00.
    class DrawCommand : public IRender {
    public:
        int mIs2D;  // +0x04: screen coordinates, otherwise the view matrix is used. The name is descriptive.
    };

    // Vertices without a texture: lines and filled shapes, sizeof 0x1C. The member names are descriptive.
    class ComDrawLine : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80065060

        LineVertex* mVertices;   // +0x08
        GXPrimitive mPrimitive;  // +0x0C
        int mNumPrimitives;      // +0x10
        int mNumVertices;        // +0x14
        bool mZWrite;            // +0x18
    };

    // Textured rectangle, sizeof 0x14. The member names are descriptive.
    class ComDrawTexture : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x8006533C

        Vertex* mVertices;    // +0x08: four
        GXTexObj* mTexture;   // +0x0C
        bool mBlend;          // +0x10
        bool mZWrite;         // +0x11
    };

    // The same with a blend mode, sizeof 0x18. The member names are descriptive.
    class ComDrawTextureAdd : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x800656C8

        Vertex* mVertices;    // +0x08: four
        GXTexObj* mTexture;   // +0x0C
        bool mBlend;          // +0x10
        bool mZWrite;         // +0x11
        int mBlendMode;       // +0x14
    };

    // Textured rectangle, a second texture is its alpha, sizeof 0x1C. The member names are descriptive.
    class ComDrawTextureMask : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80065B34

        Font::VertexPosColorUV2* mVertices;  // +0x08: four
        GXTexObj* mTexture;        // +0x0C
        GXTexObj* mMask;           // +0x10
        bool mZWrite;              // +0x14
        int mBlendMode;            // +0x18
    };

    // The same in shades of gray, sizeof 0x14.
    class ComDrawTextureMono : public ComDrawTexture {
    public:
        virtual void Render(RenderManager* render);  // 0x80066098
    };

    // The same in shades of gray without a blend mode, sizeof 0x1C.
    class ComDrawTextureMaskMono : public ComDrawTextureMask {
    public:
        virtual void Render(RenderManager* render);  // 0x80066A74
    };

    // Text, sizeof 0x70. The member names are descriptive.
    class ComDrawFont : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80067480

        int mLang;                  // +0x08: language of the font (Font::DrawText)
        unsigned int mFlags;        // +0x0C: argument of Font, Font::DRAW_ bits; three of
                                    // them are the values of mShadowKind
        wchar_t* mText;             // +0x10
        float mX;                   // +0x14
        float mY;                   // +0x18
        float mWidth;               // +0x1C: size of a character
        float mHeight;              // +0x20
        unsigned int mColor;        // +0x24
        float mSpacing;             // +0x28, space between the characters
        bool mZWrite;               // +0x2C
        bool mAdd;                  // +0x2D: adds to the picture
        Matrix3x4 mMatrix;          // +0x30: the one of DrawHelper; for 2D mTextMatrix, which the original has not
        int mShadowKind;            // +0x60: SHADOW_
        Vector2 mShadowOffset;      // +0x64
        unsigned int mShadowColor;  // +0x6C: a second color
    };

    // Text that fades at the left and the right side, sizeof 0x7C. The member names are descriptive.
    class ComDrawFontSideFade : public ComDrawFont {
    public:
        virtual void Render(RenderManager* render);  // 0x800678BC

        float mLeft;       // +0x70: visible area
        float mAreaWidth;  // +0x74
        float mFade;       // +0x78: part of the width that fades
    };

    // Collision shapes, sizeof 0x18. The member names are descriptive.
    class ComDrawColliObject : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80067EB8

        int mUnk08;    // +0x08: never read
        int mColor;    // +0x0C
        int mAttrColor;  // +0x10
        ColliObject* mObject;  // +0x14
    };

    // Collision mesh, sizeof 0x18. The member names are descriptive.
    class ComDrawColliTree : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80067FFC

        int mUnk08;    // +0x08: never read
        int mColor;    // +0x0C
        int mAttrColor;  // +0x10
        ColliTree* mTree;  // +0x14
    };

    // Textured shape in 3D, a second texture is its alpha, sizeof 0x24. The member names are descriptive.
    class ComDrawD3TextureMask : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x80068164

        Vertex* mVertices;       // +0x08
        GXPrimitive mPrimitive;  // +0x0C
        int mNumPrimitives;      // +0x10
        int mNumVertices;        // +0x14
        Texture* mTexture;       // +0x18: can be null
        Texture* mMask;          // +0x1C
        int mZTest;              // +0x20
    };

    // Frame of a window, first the four corners, then the four sides, sizeof 0x38. The member names are descriptive.
    class ComDrawWindow : public DrawCommand {
    public:
        virtual void Render(RenderManager* render);  // 0x800685E4

        Font::VertexPosColorUV2* mVertices[8];  // +0x08
        GXTexObj* mCornerTexture;     // +0x28
        GXTexObj* mSideTexture;       // +0x2C
        bool mZWrite;                 // +0x30
        int mBlendMode;               // +0x34
    };

    static DrawHelper* instance_;  // 0x8087EEB0

    CommandBuffer mCommands;     // +0x04: memory for the commands of one frame (DrawHelper::Create)
    Texture mWhite;              // +0x10: name descriptive; used for shapes without a texture (0x801EFB90, 0x804A894C)
    Texture mGray;               // +0x40: "common/sys_gray.texture"
    Texture mFadeTexture;        // +0x70: "common/sys_fade.texture"
    int mLayer;                  // +0xA0: layer of the commands, set by atn::D2A_Task::Draw. 6, 8 and 13 are 3D
    Matrix3x4 mMatrix;           // +0xA4: applied to the corners of the 2D shapes
    Matrix3x4 mViewMtx;          // +0xD4: view matrix, saved and set by D3AnimeInstance (0x80203328)
    wchar_t mTextBuffer[512];    // +0x104: converted text of DrawFont
    // Of the port: the same for 2D texts, to which mMatrix does not apply. The identity but for hud_scale.
    Matrix3x4 mTextMatrix;
};

}  // namespace atn

#endif  // ATN_DRAWHELPER_H
