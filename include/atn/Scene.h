#pragma once
#ifndef ATN_SCENE_H
#define ATN_SCENE_H

#include "atn/CoverageMap.h"
#include "atn/Color.h"
#include "atn/Frustum.h"
#include "atn/LH_Scene.h"
#include "atn/Light.h"
#include "atn/Matrix3x4.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"
#include "atn/Vector4.h"
#include "std/vector.h"

namespace atn {

class Camera;  // sizeof 0x1F4, destructor 0x8004B338

// Lights, cameras and fog of a scene, sizeof 0x2B4 (0x800BCBB0). Layout from the constructor and the destructor; a gap
// says that nothing is known about these bytes. The RSO also has GetAmbientLight() and GetFog().
// Member names without a source in their comment are descriptive.
class Scene {
public:
    // Bits of mCloudTargets. Names descriptive: what the shadow of the clouds falls on.
    enum {
        CLOUD_TARGET_CHARA = 1,  // models with ATTRIBUTE_COVERAGE_RECEIVER
        CLOUD_TARGET_MAP = 2     // models with ATTRIBUTE_SHADOW_RECEIVER
    };
    Scene();                                    // 0x800C1A1C
    ~Scene();                                   // 0x800C1FB4
    Light* GetLight(int index);                 // 0x800C2448: first the lights of the file, then mLights
    const Light* GetLight(int index) const;     // 0x800C24B4: the same
    // 0x800C289C, name descriptive: loads the texture of mCloudMap, null removes it
    void SetCloudTexture(const char* texture);
    void SetReflectPlane(const Plane2& plane);  // 0x800C2C20, name descriptive: sets the plane of the reflection
    int IsLoading();                            // 0x800C2108, name descriptive: is a file of the scene loading
    void InitFromFile();                        // 0x800C2274, name descriptive: takes the ambient light from the file
    // 0x800C23E8, name descriptive: number of lights, those of the file included
    int GetLightNum() const;
    int GetCameraNum() const;                   // 0x800C2418, name descriptive: the same for the cameras
    // 0x800C2520, name descriptive: first the cameras of the file, then mCameras
    Camera* GetCamera(int index);
    // 0x800C258C, name descriptive: mCoverageMap if the center is over it, else 0
    CoverageMap* GetCoverageMap(const Sphere& sphere);
    // 0x800C2634, name descriptive: makes room for the textures of an animated mCloudMap
    void CreateCloudTextures(int count);
    // 0x800C2B24, name descriptive: loads the texture of mCoverageMap, which covers the size around the center.
    void SetCoverageTexture(const Vector2& center, const Vector2& size, const char* texture);
    // inlined in ModelBase::Render, the name is descriptive
    const Matrix3x4& GetReflectMatrix() const { return mReflectMatrix; }
    void DrawLights();  // 0x800C2D88, name descriptive: draws the lights for the debug menu
    // 0x80185188, inlined at 0x800BCC4C; the name is descriptive.
    void AddLight(Light light) { mLights.push_back(light); }

    void AddReflectMindows(MindowsFolder* folder);  // 0x800C2E30, name descriptive: adds the "Reflection" debug folder
    // 0x800C2EE0, name descriptive: the plane has been changed
    static void OnChangeReflectPlane(void* listener, void* value);

    // Replaces mCloudMap; null puts it back. Inlined in 0x8041CF94, 0x803665D4 and 0x8049ED90.
    void SetCloudMap(CoverageMap* data) {
        mCloudMapOverride = data;
        mCloudsEnabled = mCloudMapOverride != 0 || mCloudsEnabled != 0;
    }
    // Inlined in 0x8049ECE8 and 0x8049248C.
    CoverageMap* GetCloudMap() {
        return mCloudsEnabled != 0 ? (mCloudMapOverride != 0 ? mCloudMapOverride : &mCloudMap) : 0;
    }

    // Inlined in MapPartsArea::SetMindows.
    CoverageMap* GetCoverageMap() {
        if (mHasCoverageMap != 0) {
            return &mCoverageMap;
        }
        return 0;
    }

    // Colour matrix of the scene, or the common one. Inlined in MapTask::UpdateArea; the name is descriptive.
    RenderConfig::ColorMatrix& GetColorMatrix() {  // 0x8047C7DC
        return mHasColorMatrix != 0 ? mColorMatrix : RenderConfig::instance_->GetColorMatrix();
    }
    const RenderConfig::ColorMatrix& GetColorMatrix() const {
        return mHasColorMatrix != 0 ? mColorMatrix : RenderConfig::instance_->GetColorMatrix();
    }

    // Weak functions of Event::Manager, called by large functions.
    Color& GetAmbientLight() { return mAmbient; }  // 0x801856A4
    Color& GetLightSurround() { return mLightSurround; }  // 0x801856AC, name descriptive
    Color& GetEffectColor() { return mEffectColor; }  // 0x8047C778, name descriptive
    FogSettings& GetFog() { return mFog; }                       // 0x8047C770
    RenderConfig::GodRay& GetGodRay() { return mGodRay; }      // 0x8047C780
    RenderConfig::Haze& GetHaze() { return mHaze; }            // 0x8047C848, name descriptive
    RenderConfig::Rain& GetRain() { return mRain; }        // inlined in 0x80495788, the name is descriptive
    RenderConfig::ShadowParam& GetShadow() { return mShadow; }      // 0x8047C7D4
    // The same for a const scene, inlined in MapTask::UpdateArea.
    const Color& GetAmbientLight() const { return mAmbient; }
    const Color& GetLightSurround() const { return mLightSurround; }
    const FogSettings& GetFog() const { return mFog; }
    const RenderConfig::GodRay& GetGodRay() const { return mGodRay; }
    const RenderConfig::Haze& GetHaze() const { return mHaze; }
    const RenderConfig::Rain& GetRain() const { return mRain; }
    const RenderConfig::ShadowParam& GetShadow() const { return mShadow; }
    void SetReflect(int value) { mReflect = value; }  // 0x8047CB6C, name descriptive
    // Inlined in TownTask::Execute; the names are descriptive.
    void SetShadowParams(const RenderConfig::ShadowParam& param) {
        mHasShadow = 1;
        mShadow = param;
    }
    void SetGodRay(const RenderConfig::GodRay& godRay) {
        mHasGodRay = 1;
        mGodRay = godRay;
    }
    void SetRain(const RenderConfig::Rain& rain) {
        mHasRain = 1;
        mRain = rain;
    }
    void SetHaze(const RenderConfig::Haze& haze) {
        mHasHaze = 1;
        mHaze = haze;
    }
    // Changes the matrix that is used now. Inlined in Event::ActionColorMatrix::Update, the name is descriptive.
    void ChangeColorMatrix(const RenderConfig::ColorMatrix& matrix) { GetColorMatrix() = matrix; }
    // The same for the haze, inlined in Event::ActionCameraEffect::Notify; the name is descriptive.
    void ChangeHaze(const RenderConfig::Haze& haze) { mHaze = haze; }
    void SetColorMatrix(const RenderConfig::ColorMatrix& matrix) {
        mHasColorMatrix = 1;
        mColorMatrix = matrix;
    }

    LH_Scene mHandle;              // +0x000: the scene file; the constructor
                                   // (0x800C1A1C) only sets the vtable of LH_Scene
    int mAmbientLoaded;            // +0x008: 0, set once the ambient light has been read from the file
    Color mAmbient;                // +0x00C: "Ambient" in the debug menu (Scene::GetAmbientLight)
    Color mLightSurround;          // +0x01C: "LS" in the debug menu
    Color mEffectColor;            // +0x02C: colour given to effects (ColliAttrManager::PlayEff)
    FogSettings mFog;              // +0x03C
    std::vector<Light> mLights;    // +0x058
    std::vector<Camera> mCameras;  // +0x064: the destructor destroys elements of 0x1F4 bytes
    int mCloudsEnabled;            // +0x070: 0, set while mCloudMapOverride or mCloudMap is used
    CoverageMap* mCloudMapOverride;  // +0x074: 0, used instead of mCloudMap if set
    CoverageMap mCloudMap;         // +0x078: shadow of the clouds, word CLOUDMAP of the map file
    int mCloudTargets;             // +0x0C8: CLOUD_TARGET_, -1: both
    int mHasCoverageMap;           // +0x0CC: 0, set while mCoverageMap is used (Scene::SetCoverageTexture)
    CoverageMap mCoverageMap;      // +0x0D0: "Coverage" in the debug menu, word COVERAGEMAP of the map file
    int mReflect;                  // +0x120: word REFLECT of the map file
    Matrix3x4 mReflectMatrix;      // +0x124: matrix of the reflection (0x8008E304); mirrors the effects at the plane of
                                   // the reflection (0x8022D5D4), copied as a matrix in NewTitleTask::Query
    Plane2 mReflectPlane;          // +0x154: plane of the reflection; -distance * y is the height of water effects
                                   // (0x80184188)
    Texture mWhiteTexture;         // +0x164
    int mHasGodRay;                       // +0x194: set when mGodRay is copied
    RenderConfig::GodRay mGodRay;         // +0x198
    int mHasRain;                         // +0x1E0: set when mRain is copied (MapPartsArea::ParseScene)
    RenderConfig::Rain mRain;             // +0x1E4
    int mHasHaze;                         // +0x1F4: set when mHaze is copied (TownTask::Execute)
    RenderConfig::Haze mHaze;             // +0x1F8
    int mHasShadow;                       // +0x234: set when mShadow is copied
    RenderConfig::ShadowParam mShadow;    // +0x238
    int mHasColorMatrix;                  // +0x260: mColorMatrix is used
    RenderConfig::ColorMatrix mColorMatrix;  // +0x264
};

}  // namespace atn

#endif  // ATN_SCENE_H
