#include "MiniMapTask.h"

#include "CharaTask.h"
#include "Config.h"
#include "GameTask.h"
#include "PlayerManager.h"
#include "atn/MathConstant.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRenderLayer.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "tns/hud_scale.hpp"
#include "tns/widescreen.hpp"

#include <macros.h>
#include <math.h>
#include <revolution/GX.h>
#include <string.h>

MiniMapTask* MiniMapTask::SetTask(atn::Task* parent, const char* name) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MiniMapTask(parent, name);
    }
    return 0;
}

MiniMapTask::MiniMapTask(atn::Task* parent, const char* name)
    : atn::Task(parent), mEnable(1), mModel(0xA00001, 0x20), mCameraLength(3000.0f), mDrawAll(0) {
    mTable.LoadRequest(name);
    mBaseMask.LoadRequest("common/mmap_base_mask.texture");
    mPointTexture.LoadRequest("common/mmap_circle01.texture");
    mPointMask.LoadRequest("common/mmap_circle01_mask.texture");
    mArrowTexture.LoadRequest("common/mmap_triangle01.texture");
    mArrowMask.LoadRequest("common/mmap_triangle01_mask.texture");
    mPointShine.LoadRequest("common/mmap_shine_circle.texture");
    mArrowShine.LoadRequest("common/mmap_shine_triangle.texture");
    mPlayerTexture.LoadRequest("data/texture/mmap_arrow.texture");
    mModel.LoadRequest("data/model/radar.model", 0);
    mLayout = atn::D2A_Task::SetTask(this, "mmap_arrow.d2a", 0);
    mLayout->SetTaskPause(1);

    atn::MindowsFolder* folder = mFolder.CreateFolder("Minimap");
    folder->AddBool("Enable", &mEnable, 0, 0);
    folder->AddFloat("CamLength", &mCameraLength, 0.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddBool("DrawAll", &mDrawAll, 0, 0);
}

MiniMapTask::~MiniMapTask() {}

bool MiniMapTask::Query() {
    bool loading = false;
    if (mTable.IsLoading() || mUnk58.IsLoading() || mArrowTexture.IsLoading() || mPointTexture.IsLoading() ||
        mBaseMask.IsLoading() || mArrowMask.IsLoading() || mPointMask.IsLoading() || mArrowShine.IsLoading() ||
        mPointShine.IsLoading() || mPlayerTexture.IsLoading() || !IsChildTaskAllQueried() || mModel.IsLoading()) {
        loading = true;
    }
    if (!loading) {
        mLayout->SetTaskPause(0);
        mLayout->SetLoop(1);
        mLayout->FreezeTask();
        ParseTable();
        return true;
    }
    return false;
}

void MiniMapTask::Execute() {
    for (unsigned int i = 0; i < mCharaIcons.size(); i++) {
        int iconNo = mCharaIcons[i].mIconNo;
        mIcons[iconNo].mPosition = mCharaIcons[i].mChara->GetPosition();
        if (mCharaIcons[i].mChara->IsLiving()) {
            mIcons[iconNo].mVisible = 1;
        } else {
            mIcons[iconNo].mVisible = 0;
        }
    }
    mModel.SetMatrix(atn::constant::MTX34_IDENTITY);
    mModel.CalcMatrixStack(0);
}

// Fades one material of the map.
void SetMaterialAlpha(atn::ModelBase& model, const char* name, float alpha) {
    atn::Material* material = model.FindMaterial(name);
    if (material != 0) {
        atn::Color color(material->GetMatColor());
        color.a = alpha;
        material->SetMatColor(color);
        if (alpha < 0.99f) {
            material->SetPixelMode(atn::Material::MODE_SEMI);
            model.SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
        } else {
            material->SetPixelMode(atn::Material::MODE_OPACITY);
        }
    }
}

void MiniMapTask::Draw() {
    mLayout->Freeze();
    if (!mEnable) {
        return;
    }
    if (PlayerManager::instance_ == 0 || PlayerManager::instance_->GetCharaTop() == 0) {
        return;
    }
    atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();

    mLowerLayer.mAlpha = mLowerLayer.IsInside(position) ? MAX(0.2f, mLowerLayer.mAlpha - 0.05f)
                                                        : MIN(1.0f, mLowerLayer.mAlpha + 0.05f);
    mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
    SetMaterialAlpha(mModel, "m_house_alpha", mLowerLayer.mAlpha);
    SetMaterialAlpha(mModel, "m_line_alpha", mLowerLayer.mAlpha);
    SetMaterialAlpha(mModel, "m_road_alpha", mLowerLayer.mAlpha);

    if (GetDrawAll()) {
        DrawWholeMap();
        return;
    }

    float scale = mParam.mWidth / 128.0f;
    float arrowSize = mParam.mArrowSize;
    float pointSize = mParam.mPointSize;
    float arrowShineSize = mParam.mArrowShineSize;
    float pointShineSize = mParam.mPointShineSize;
    float radius = mParam.mRadius * scale;
    const atn::Vector3 center(mParam.mX + 0.5f * mParam.mWidth, mParam.mY + 0.5f * mParam.mHeight, 0.0f);

    for (unsigned int i = 0; i < mOffAreas.size(); i++) {
        if (position.x > mOffAreas[i].mPosition.x && position.x < mOffAreas[i].mPosition.x + mOffAreas[i].mSize.x &&
            position.z > mOffAreas[i].mPosition.y && position.z < mOffAreas[i].mPosition.y + mOffAreas[i].mSize.y) {
            return;
        }
    }

    position.y = 0.0f;
    float angle = 0.0f;
    switch (Config::instance_->mMiniMapRotationMode) {
    case Config::MINI_MAP_ROTATION_PLAYER:
        angle = PlayerManager::instance_->GetCharaTop()->GetRotation().y - M_PI;
        break;
    case Config::MINI_MAP_ROTATION_CAMERA: {
        angle = -atn::GetRotationFromDirection(atn::RenderManager::Order()->GetCamera().GetDirection()).y - M_PI;
        break;
    }
    }
    atn::Matrix3x4 matrix = atn::RotMatrix('y', angle);
    atn::Vector3 front(0.0f, 0.0f, -1.0f);
    front.Transform(matrix);
    atn::Vector3 rotation(front.x, 0.0f, -front.z);
    atn::DirectionToRotation(rotation);

    // hud_scale: the upper right corner stays
    const float hudScale = tns::hud::getScale();
    const atn::Matrix3x4 drawMatrix = atn::DrawHelper::instance_->mMatrix;
    const tns::hud::Offset offset = tns::hud::getEdgeOffset(mParam.mX + mParam.mWidth, mParam.mY);
    if (hudScale != 1.0f || offset.x != 0.0f || offset.y != 0.0f) {
        const atn::Vector3 corner(mParam.mX + mParam.mWidth, mParam.mY, 0.0f);
        const atn::Vector3 place(corner.x + offset.x, corner.y + offset.y, 0.0f);
        atn::DrawHelper::instance_->mMatrix =
            drawMatrix * (atn::TransMatrix(place) *
                          (atn::ScaleMatrix(hudScale, hudScale, 1.0f) * atn::TransMatrix(corner * -1.0f)));
    }

    atn::DrawHelper::instance_->DrawD2UVRotateMaskCenter(
        mParam.mX + 0.5f * mParam.mWidth, mParam.mY + 0.5f * mParam.mHeight, 10.0f, 12.0f, 12.0f,
        -(PlayerManager::instance_->GetCharaTop()->GetRotation().y - M_PI), 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
        1.0f, 0xFF395A83, &atn::DrawHelper::instance_->mWhite, &mPlayerTexture, 0);

    for (unsigned int i = 0; i < ICON_MAX; i++) {
        const Icon& icon = mIcons[i];
        if (icon.mVisible == 1 &&
            (icon.mGlobalFlag == -1 || GameTask::instance_->GetGlobalFlag(icon.mGlobalFlag))) {
            atn::Vector3 iconPosition(icon.mPosition.x, 0.0f, icon.mPosition.z);
            atn::Vector3 distance = iconPosition - position;
            // Nobody reads this. The original calculates the length; the comparison is inferred from the circle.
            bool isInCircle = false;
            if (distance.GetLength() < mParam.mRange) {
                isInCircle = true;
            }
            atn::Vector3 point = distance / mParam.mRange * radius;
            point.Transform(matrix);
            bool inside = false;
            if (point.x > 0.5f * -mParam.mWidth + 3.0f && point.x < 0.5f * mParam.mWidth - 3.0f &&
                point.z > 0.5f * -mParam.mHeight + 3.0f && point.z < 0.5f * mParam.mHeight - 3.0f) {
                inside = true;
            }
            if (!inside) {
                if (!icon.mShowOutside) {
                    continue;
                }
                point.x = MAX(0.5f * -mParam.mWidth + 3.0f, MIN(0.5f * mParam.mWidth - 3.0f, point.x));
                point.z = MAX(0.5f * -mParam.mHeight + 3.0f, MIN(0.5f * mParam.mHeight - 3.0f, point.z));
                atn::Vector3 edge = distance.GetNormalize() * radius;
                edge.Transform(matrix);
                atn::Vector3 arrow(edge.x, 0.0f, -edge.z);
                atn::DirectionToRotation(arrow);
                float arrowAngle = arrow.y;
                atn::DrawHelper::instance_->DrawD2UVRotate(center.x + point.x, center.y + point.z, 10.0f,
                                                           arrowShineSize * icon.mScale,
                                                           arrowShineSize * icon.mScale, arrowAngle, 0.0f, 0.0f,
                                                           1.0f, 1.0f, mParam.mArrowColor.ToArgb(), &mArrowShine, 1, 1);
                atn::DrawHelper::instance_->DrawD2UVRotateMaskCenter(
                    center.x + point.x, center.y + point.z, 10.0f, arrowSize * icon.mScale, arrowSize * icon.mScale,
                    arrowAngle, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, icon.mColor.ToArgb(), &mArrowTexture,
                    &mArrowMask, 0);
            } else {
                atn::DrawHelper::instance_->DrawD2UV(center.x + point.x - 0.5f * pointShineSize * icon.mScale,
                                                     center.y + point.z - 0.5f * pointShineSize * icon.mScale,
                                                     10.0f, pointShineSize * icon.mScale,
                                                     pointShineSize * icon.mScale, 0.0f, 0.0f, 1.0f, 1.0f,
                                                     mParam.mPointColor.ToArgb(), &mPointShine, 1, 1);
                atn::DrawHelper::instance_->DrawD2UVWholeMask(center.x + point.x - 0.5f * pointSize * icon.mScale,
                                                              center.y + point.z - 0.5f * pointSize * icon.mScale,
                                                              10.0f, pointSize * icon.mScale,
                                                              pointSize * icon.mScale, 0.0f, 0.0f, 1.0f, 1.0f,
                                                              icon.mColor.ToArgb(), &mPointTexture, &mPointMask);
            }
        }
    }

    atn::DrawHelper::instance_->mMatrix = drawMatrix;

    mCamera.SetProjection(atn::Camera::CAM_PROJECTION_ORTHO);
    mCamera.SetPosition(position.x, 100.0f, position.z);
    mCamera.SetTarget(position.x, 0.0f, position.z);
    mCamera.SetUpVector(0.0f, 0.0f, -1.0f);
    int width = atn::GraphicsDevice::instance_->GetWidth();
    int height = atn::GraphicsDevice::instance_->GetHeight();
    float range = mParam.mRange * height / radius;
    float size = range * (mParam.mHeight / 256.0f);
    float aspect = (float)width / height;
    mCamera.SetTop(0.5f * size);
    mCamera.SetBottom(0.5f * -size);
    mCamera.SetLeft(0.5f * -size * aspect);
    mCamera.SetRight(0.5f * size * aspect);
    mCamera.CalcMatrix();

    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_PRERENDER, 0.0f);
    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_2D_3D, 0.0f);
}

void MiniMapTask::DrawWholeMap() {
    float scale = 52.0f / mParam.mRange;
    float aspect = atn::GraphicsDevice::instance_->GetAspect();
    int height = atn::GraphicsDevice::instance_->GetHeight();
    int width = atn::GraphicsDevice::instance_->GetWidth();
    aspect = 1.0f / (aspect / ((float)width / height));
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();

    atn::Vector3 position = player->GetPosition();
    float rotation = player->GetRotation().y - M_PI;
    position.y = 0.0f;
    position.x += -50.0f;
    position.x *= aspect;
    position.z += 70.0f;
    position *= scale;
    position.x = 0.5f * width + position.x;
    position.z = 0.5f * height + position.z;
    mLayout->Melt();
    atn::D2ARect rect;
    rect.mX = position.x;
    rect.mY = position.z;
    rect.mWidth = 1.0f;
    rect.mHeight = 1.0f;
    rect.mZ = 10.0f;
    mLayout->SetVRect("basePos", rect);
    mLayout->GetVars().SetVariableFloat("rot01", atn::RadToDeg(-rotation));
    mLayout->GetVars().SetVariableFloat("rot02", atn::RadToDeg(-rotation));
    mLayout->GetVars().SetVariableFloat("rot03", atn::RadToDeg(-rotation));

    for (unsigned int i = 0; i < ICON_MAX; i++) {
        const Icon& icon = mIcons[i];
        if (icon.mVisible == 1 &&
            (icon.mGlobalFlag == -1 || GameTask::instance_->GetGlobalFlag(icon.mGlobalFlag))) {
            atn::Vector3 point(icon.mPosition.x, 0.0f, icon.mPosition.z);
            point.x += -50.0f;
            point.x *= aspect;
            point.z += 70.0f;
            point *= scale;
            point.x = 0.5f * atn::GraphicsDevice::instance_->GetWidth() + point.x;
            point.z = 0.5f * atn::GraphicsDevice::instance_->GetHeight() + point.z;
            atn::DrawHelper::instance_->DrawD2UV(point.x - 0.5f * mParam.mPointShineSize * icon.mScale,
                                                 point.z - 0.5f * mParam.mPointShineSize * icon.mScale, 10.0f,
                                                 mParam.mPointShineSize * icon.mScale,
                                                 mParam.mPointShineSize * icon.mScale, 0.0f, 0.0f, 1.0f, 1.0f,
                                                 mParam.mPointColor.ToArgb(), &mPointShine, 1, 1);
            atn::DrawHelper::instance_->DrawD2UVWholeMask(
                point.x - 0.5f * mParam.mPointSize * icon.mScale, point.z - 0.5f * mParam.mPointSize * icon.mScale,
                10.0f, mParam.mPointSize * icon.mScale, mParam.mPointSize * icon.mScale, 0.0f, 0.0f, 1.0f, 1.0f,
                icon.mColor.ToArgb(), &mPointTexture, &mPointMask);
        }
    }

    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_PRERENDER, 0.0f);
    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_2D_3D, 0.0f);
}

void MiniMapTask::ParseTable() {
    atn::Csv csv(mTable.GetBuffer(), mTable.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "LOCATION") == 0) {
            csv.GetNextCell();
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            float z = atn::atof(csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            int iconNo = AddIcon(atn::Vector3(x, y, z), atn::Color(r, g, b, a), 1.0f);
            mIcons[iconNo].mShowOutside = 0;
            const char* flagText = csv.GetNextCell();
            if (strcmp(flagText, "") != 0) {
                mIcons[iconNo].mGlobalFlag = atn::atoi(flagText);
            }
        } else if (strcmp(cell, "RADAR") == 0) {
            mParam.mRange = atn::atof(csv.GetNextCell());
            mParam.mX = atn::atof(csv.GetNextCell());
            mParam.mY = atn::atof(csv.GetNextCell());
            mParam.mWidth = atn::atof(csv.GetNextCell());
            mParam.mHeight = atn::atof(csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            mParam.mColor = atn::Color(r, g, b, a);
            mParam.mOffsetX = atn::atof(csv.GetNextCell());
            mParam.mOffsetY = atn::atof(csv.GetNextCell());
            mParam.mRadius = atn::atof(csv.GetNextCell());
            mParam.mInnerRadius = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "POINT") == 0) {
            mParam.mPointSize = atn::atof(csv.GetNextCell());
            mParam.mPointShineSize = atn::atof(csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            mParam.mPointColor = atn::Color(r, g, b, a);
        } else if (strcmp(cell, "ARROW") == 0) {
            mParam.mArrowSize = atn::atof(csv.GetNextCell());
            mParam.mArrowShineSize = atn::atof(csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            mParam.mArrowColor = atn::Color(r, g, b, a);
        } else if (strcmp(cell, "OFF_AREA") == 0) {
            OffArea area;
            area.mPosition.x = atn::atof(csv.GetNextCell());
            area.mPosition.y = atn::atof(csv.GetNextCell());
            area.mSize.x = atn::atof(csv.GetNextCell());
            area.mSize.y = atn::atof(csv.GetNextCell());
            mOffAreas.push_back(area);
        } else if (strcmp(cell, "LOWER_LAYER") == 0) {
            mLowerLayer.mX = atn::atof(csv.GetNextCell());
            mLowerLayer.mZ = atn::atof(csv.GetNextCell());
            mLowerLayer.mWidth = atn::atof(csv.GetNextCell());
            mLowerLayer.mDepth = atn::atof(csv.GetNextCell());
            mLowerLayer.mTop = atn::atof(csv.GetNextCell());
            mLowerLayer.mAlpha = 1.0f;
        }
    } while (csv.NextLine());
}

int MiniMapTask::AddIcon(atn::Vector3 position, atn::Color color, float scale) {
    int iconNo = -1;
    for (int i = 0; i < ICON_MAX; i++) {
        if (mIcons[i].mVisible == -1) {
            iconNo = i;
            break;
        }
    }
    if (iconNo != -1) {
        mIcons[iconNo] = Icon(position, color, scale);
    }
    return iconNo;
}

void MiniMapTask::RemoveIcon(int iconNo) {
    mIcons[iconNo].mVisible = -1;
}

void MiniMapTask::AddCharaIcon(CharaTask* chara, const atn::Color& color) {
    if (chara == 0) {
        return;
    }
    for (unsigned int i = 0; i < mCharaIcons.size(); i++) {
        if (mCharaIcons[i].mChara == chara) {
            return;
        }
    }
    int iconNo = AddIcon(chara->GetPosition(), color, 0.5f);
    if (iconNo != -1 && !mCharaIcons.full()) {
        mCharaIcons.push_back(CharaIcon(chara, iconNo));
        mIcons[iconNo].mShowOutside = 0;
    }
}

void MiniMapTask::RemoveCharaIcon(CharaTask* chara) {
    for (CharaIcon* it = mCharaIcons.begin(); it != mCharaIcons.end(); ++it) {
        if (it->mChara == chara) {
            mIcons[it->mIconNo].mVisible = -1;
            mCharaIcons.erase(it);
            return;
        }
    }
}

void MiniMapTask::Prerender(atn::RenderManager* render) {
    atn::Camera camera(render->GetCamera());
    render->SetCamera(mCamera);
    mModel.Prerender(render);
    render->SetCamera(camera);
}

// Draws the map in the middle of the frame buffer, copies it and draws it again through the mask.
void MiniMapTask::Render(atn::RenderManager* render) {
    if (GetDrawAll()) {
        RenderWholeMap(render);
        return;
    }

    atn::Camera camera(render->GetCamera());
    render->SetCamera(mCamera);
    atn::GraphicsDevice::Order()->SetProjectionMatrixOrtho(mCamera.GetProjectionMtx());
    int width = atn::GraphicsDevice::Order()->GetWidth();
    int height = atn::GraphicsDevice::Order()->GetHeight();
    atn::IRenderLayer* layer = atn::RenderManager::Order()->GetLayer(atn::RenderManager::LAYER_2D_3D);
    int flags = layer->GetPassMask();
    render->CopyFrameBuffer(1);
    atn::GraphicsDevice::Order()->SetScissor((width - 0x100) / 2, (height - 0x100) / 2, 0x100, 0x100);
    layer->SetPassMask(flags & ~atn::Material::PASS_TRANSPARENT);
    mModel.Render(render);
    if (mModel.HasTransparent()) {
        layer->SetPassMask(flags & ~atn::Material::PASS_OPAQUE);
        mModel.Render(render);
    }
    atn::GraphicsDevice::Order()->ResetViewport();
    atn::GraphicsDevice::Order()->ResetScissor();

    atn::PostFxManager::GetInstance()->FreeBuffers();
    unsigned char* buffer = atn::PostFxManager::GetInstance()->AllocTextureBuffer(0x100, 0x100, GX_TF_RGB565);
    GXTexObj texObj;
    GXInitTexObj(&texObj, buffer, 0x100, 0x100, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXSetTexCopySrc((u16)(width - 0x100) / 2, (u16)(height - 0x100) / 2, 0x100, 0x100);
    GXSetTexCopyDst(0x100, 0x100, GX_TF_RGB565, GX_FALSE);
    GXCopyTex(buffer, GX_FALSE);
    GXPixModeSync();

    atn::GraphicsDevice::Order()->SetDefaultState();
    atn::GraphicsDevice::Order()->SetBlendEnabled(0);
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    atn::GraphicsDevice::Order()->LoadTexObj(render->GetFrameBuffer().GetTexObj(), 0);
    render->DrawFullScreen();

    atn::Font::VertexPosColorUV2 vertices[4];
    float min = 0.0f;
    float max = 1.0f;
    tns::hud::Rect rect = {mParam.mX, mParam.mY, mParam.mWidth, mParam.mHeight};
    if (tns::hud::getScale() != 1.0f) {
        rect = tns::hud::scaleRect(rect, mParam.mX + mParam.mWidth, mParam.mY, tns::hud::getScale()); // as in Draw
    }
    const tns::hud::Offset offset = tns::hud::getEdgeOffset(mParam.mX + mParam.mWidth, mParam.mY);
    rect.x += offset.x;
    rect.y += offset.y;
    vertices[0].Set(atn::Vector3(rect.x, rect.y, 0.0f), 0xFFFFFFFF, atn::Vector4(min, min, 0.0f, 0.0f));
    vertices[1].Set(atn::Vector3(rect.x + rect.width, rect.y, 0.0f), 0xFFFFFFFF,
                    atn::Vector4(max, min, 1.0f, 0.0f));
    vertices[2].Set(atn::Vector3(rect.x + rect.width, rect.y + rect.height, 0.0f), 0xFFFFFFFF,
                    atn::Vector4(max, max, 1.0f, 1.0f));
    vertices[3].Set(atn::Vector3(rect.x, rect.y + rect.height, 0.0f), 0xFFFFFFFF,
                    atn::Vector4(min, max, 0.0f, 1.0f));
    atn::GraphicsDevice::Order()->SetBlendEnabled(1);
    atn::DrawHelper::ComDrawTextureMask command;
    command.mIs2D = 1;
    command.mVertices = vertices;
    command.mTexture = &texObj;
    command.mMask = mBaseMask.GetTexObj();
    command.mZWrite = false;
    command.mBlendMode = 0;
    if (tns::widescreen::isExtended()) {
        // DrawFullScreen has left the projection of the frame buffer
        const tns::widescreen::Edges edges = tns::widescreen::getWindowEdges((float)width, (float)height);
        atn::GraphicsDevice::Order()->SetProjectionMatrixOrtho(
            atn::OrthoMatrix(edges.left, edges.right, edges.top, edges.bottom, 0.0f, -100.0f));
    }
    command.Render(render);

    atn::PostFxManager::GetInstance()->FreeBuffers();
    atn::GraphicsDevice::Order()->SetDefaultState();
    layer->SetPassMask(flags);
    render->SetCamera(camera);
    atn::GraphicsDevice::Order()->SetProjectionMatrixPerspective(render->GetDrawCamera().GetProjectionMtx());
}

void MiniMapTask::RenderWholeMap(atn::RenderManager* manager) {
    atn::Camera oldCamera(manager->GetCamera());
    atn::Camera camera(mCamera);
    float size = mParam.mRange * atn::GraphicsDevice::Order()->GetScreenHeight() / 52.0f;
    float aspect = atn::GraphicsDevice::Order()->GetAspect();
    const tns::config::ViewExtent extent = tns::config::getViewExtent();
    camera.SetTop(0.5f * size * extent.y);
    camera.SetBottom(0.5f * -size * extent.y);
    camera.SetLeft(0.5f * -size * aspect * extent.x);
    camera.SetRight(0.5f * size * aspect * extent.x);
    camera.SetProjection(atn::Camera::CAM_PROJECTION_ORTHO);
    camera.SetPosition(50.0f, 100.0f, -70.0f);
    camera.SetTarget(50.0f, 0.0f, -70.0f);
    camera.SetUpVector(0.0f, 0.0f, -1.0f);
    camera.CalcMatrix();
    manager->SetCamera(camera);
    atn::GraphicsDevice::Order()->SetProjectionMatrixOrtho(camera.GetProjectionMtx());
    // The original does not use the results.
    atn::GraphicsDevice::Order()->GetWidth();
    atn::GraphicsDevice::Order()->GetHeight();

    atn::IRenderLayer* layer = atn::RenderManager::Order()->GetLayer(atn::RenderManager::LAYER_2D_3D);
    int flags = layer->GetPassMask();
    layer->SetPassMask(flags & ~atn::Material::PASS_OPAQUE);
    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
    for (unsigned int i = 0; i < mModel.GetMaterialSet().mMaterials.size(); i++) {
        atn::Material* material = mModel.GetMaterialSet().mMaterials[i];
        atn::Color color(material->GetMatColor());
        color.a *= 0.6f;
        material->SetMatColor(color);
        material->SetPixelMode(atn::Material::MODE_SEMI_Z);
    }
    mModel.SetMaterialVisible("m_house_alpha", 0);
    mModel.SetMaterialVisible("m_line_alpha", 0);
    mModel.SetMaterialVisible("m_road_alpha", 0);
    atn::GraphicsDevice::Order()->SetRenderState(atn::STATE_TYPE_UPDATE, 0);
    mModel.Render(manager);
    atn::GraphicsDevice::Order()->SetRenderState(
        atn::STATE_TYPE_UPDATE, atn::StateBlock::UPDATE_COLOR | atn::StateBlock::UPDATE_ALPHA);
    mModel.Render(manager);

    for (unsigned int i = 0; i < mModel.GetMaterialSet().mMaterials.size(); i++) {
        mModel.SetMaterialVisibleCrc(mModel.GetMaterialSet().mMaterials[i]->GetNameCrc(), 0);
    }
    mModel.SetMaterialVisible("m_house_alpha", 1);
    mModel.SetMaterialVisible("m_line_alpha", 1);
    mModel.SetMaterialVisible("m_road_alpha", 1);
    mModel.Render(manager);

    for (unsigned int i = 0; i < mModel.GetMaterialSet().mMaterials.size(); i++) {
        atn::Material* material = mModel.GetMaterialSet().mMaterials[i];
        atn::Color color(material->GetMatColor());
        color.a = 1.0f;
        material->SetMatColor(color);
        material->SetPixelMode(atn::Material::MODE_OPACITY);
        mModel.SetMaterialVisibleCrc(material->GetNameCrc(), 1);
    }
    atn::GraphicsDevice::Order()->ResetViewport();
    atn::GraphicsDevice::Order()->ResetScissor();
    layer->SetPassMask(flags);
    manager->SetCamera(oldCamera);
    atn::GraphicsDevice::Order()->SetProjectionMatrixPerspective(manager->GetDrawCamera().GetProjectionMtx());
}

int MiniMapTask::GetRenderType() {
    return mModel.GetRenderType();
}

void MiniMapTask::VFunc05() {
    mModel.VFunc05();
}
