#include "Event/DialogHead.h"

#include "EquipItemData.h"
#include "GameCamera.h"
#include "MemoryTag.h"
#include "Protector.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/ModelNodeVariation.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/MapTable.h"
#include "Event/ActionMisc.h"
#include "tns/widescreen.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Event {

static float sFadeFrame = 30.0f;

// 0x802251F8
DialogHead* DialogHead::SetTask(atn::Task* parent, const CharaTask* chara) {
    if (parent != 0) {
        return new (MEMORY_TAG_4, "", "", 0) DialogHead(parent, chara);
    }
    return 0;
}

// 0x8022526C
DialogHead::DialogHead(atn::Task* parent, const CharaTask* chara)
    : CharaTask(parent, chara->mType == TYPE_GIMMICK ? TYPE_GIMMICK : TYPE_NPC, chara->GetCharaId()), mChara(chara),
      mSettings(0), mFadeRate(0.0f),
      mHeadNodeNo(-1), mCameraOffset(0.0f, 0.0f, 0.0f), mBlinkTime(0), mUnk1A14(0) {
    mUnk12A9_80 = 1;
    if (chara->mType == TYPE_GIMMICK) {
        LoadRequest(chara->mModelFile.GetName());
    }
    mCamera.SetPosition(0.0f, 0.0f, 40.0f);
    mCamera.CalcMatrix();
    mFadeParam.mFlags = atn::TextureProjectEffect::FLAG_REPLACE_COLOR;
    mFadeParam.mTexture = &atn::DrawHelper::instance_->mFadeTexture;
    memset(mFaces, 0, sizeof(mFaces));
    mModel.mScene = &Config::instance_->mDialog.mScenes[0][0];
}

// 0x802254B0
void DialogHead::SetFadeCamera(float top, float bottom) {
    atn::Camera camera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_ORTHO);
    camera.SetUpVector(0.0f, 1.0f, 0.0f);
    camera.SetPosition(0.0f, (bottom + top) * 0.5f, -100.0f);
    camera.SetTarget(0.0f, (bottom + top) * 0.5f, 0.0f);
    camera.SetTop(top - bottom);
    camera.SetBottom(0.0f);
    camera.SetLeft(-10.0f);
    camera.SetRight(10.0f);
    camera.CalcMatrix();
    mFadeParam.mCamera = camera;
    mModel.SetTextureProjectEffect(mFadeParam);
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0 && part->mKind < EquipParam::CATEGORY_SHIELD) {
            part->GetModel()->SetTextureProjectEffect(mFadeParam);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->GetModel()->SetTextureProjectEffect(mFadeParam);
        }
    }
}

// 0x8022589C
bool DialogHead::Query() {
    bool loading = false;
    for (int i = 0; i < 7; i++) {
        for (int j = 0; j < 8; j++) {
            for (int k = 0; k < 2; k++) {
                if (mFaces[i][j][k] && mFaces[i][j][k]->IsLoading()) {
                    loading = true;
                }
            }
        }
    }
    if (!IsLoading() && !loading) {
        mModel.CreateTextureProjectEffect();
        mModel.SetMotion(0, MOTION_ID::CH_C_EVENT, 1.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, Config::instance_->mDialog.mUseWaitMotion ? 1.0f : 0.0f);
        mModel.UpdateMotion(1);
        mModel.CalcMatrixStack(0);
        for (unsigned int i = 0; i < mProtectors.size(); i++) {
            mProtectors[i]->SetVisible(mChara->GetProtectorItem(i)->IsVisible());
        }
        mModel.SetPixelMode(atn::Material::MODE_SEMI_Z_PRE_PASS);
        for (unsigned int i = 0; i < 8; i++) {
            Protector*& part = mProtectorParts[i];
            if (part != 0 && part->mKind < EquipParam::CATEGORY_SHIELD) {
                part->GetModel()->SetPixelMode(atn::Material::MODE_SEMI_Z_PRE_PASS);
            }
        }
        for (unsigned int i = 0; i < mProtectors.size(); i++) {
            if (mProtectors[i]->IsVisible()) {
                mProtectors[i]->GetModel()->SetPixelMode(atn::Material::MODE_SEMI_Z_PRE_PASS);
            }
        }
        mHeadNodeNo = mModel.GetNodeNoByName("head", 0);
        mHeadPosition = atn::GetTranslation(*mModel.GetNodeMatrix(mHeadNodeNo));
        mCameraOffset.y = MIN(1.6f, -(mHeadPosition.y - 15.771023f) * 0.3f);
        SetSide(0);
        mBlinkTime = rand() % 90;
        mFaceControl.mHeadWeight = 0.5f;
        return true;
    }
    return false;
}

// 0x80225C80
void DialogHead::SetSide(int isRight) {
    const Config::DialogConfig& config = Config::instance_->mDialog;
    int playerType = db::GetPlayerTypeFromCharaId(mChara->GetCharaId());
    SetSettings(isRight ? config.mRight : config.mLeft);
    if (strstr(mModel.GetName(), "pc107_") != 0) {
        SetSettings(isRight ? config.mRightPc107 : config.mLeft);
    } else if (strstr(mModel.GetName(), "pc011_") != 0) {
        mCameraOffset.x = 0.3f;
        mCameraOffset.z = 0.0f;
    } else {
        if (playerType < 0 || playerType == db::PLAYER_TYPE_LOTTA) {
            mCameraOffset.x = isRight ? 0.9f : -0.9f;
            mCameraOffset.z = 1.1f;
        } else if (playerType == db::PLAYER_TYPE_SEIREN) {
            mCameraOffset.x = isRight ? 0.7f : -0.7f;
            mCameraOffset.z = 0.7f;
        } else if (playerType == db::PLAYER_TYPE_MANAMIA) {
            mCameraOffset.x = isRight ? 0.3f : -0.3f;
            mCameraOffset.z = 0.4f;
        }
    }
}

// 0x80225DDC
void DialogHead::Execute() {
    mModel.SetMotionSpeed(0, Config::instance_->mDialog.mUseWaitMotion ? 1.0f : 0.0f);
    mModel.SetMatrix(atn::TransMatrix(GetSettings().mPos));
    for (int i = 0; i < mModel.GetChunk()->mNodeCount; i++) {
        mModel.GetMotionBuffers()[i].mFlags = 0;
    }
    mLipSyncControl.Update(&mModel);
    if (--mBlinkTime <= 0) {
        mFaceControl.StartBlink(1.0f, 1.0f, 0.0f, 3.0f, 4.0f);
        mBlinkTime = rand() % 90 + 30;
    }
    mModel.UpdateMotion(1);
    mModel.CalcMatrixStack(0);
    UpdateEquipModels(1.0f);
    mModel.GetNodeMatrix(mReferenceNodeNo);
    mCamera.SetAspectRate(atn::GraphicsDevice::instance_->GetAspect());
    mCamera.SetAngleOfView(GetSettings().mCamAngleOfView);
    mCamera.SetTarget(mHeadPosition + mCameraOffset + GetSettings().mCamTarget);
    mCamera.SetPosition(mHeadPosition + mCameraOffset + GetSettings().mCamPos);
    mCamera.CalcMatrix();
    mFadeRate = MAX(mFadeRate, 0.01f);
    float height = 50.0f * mFadeRate;
    float bottom = GetSettings().mPos.y;
    SetFadeCamera(bottom + height, bottom);
    mFadeRate += 1.0f / sFadeFrame;
    int pixelMode = mFadeRate >= 0.9f ? atn::Material::MODE_OPACITY : atn::Material::MODE_SEMI_Z_PRE_PASS;
    mModel.SetPixelMode(pixelMode);
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0 && part->mKind < EquipParam::CATEGORY_SHIELD) {
            part->GetModel()->SetPixelMode(pixelMode);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->GetModel()->SetPixelMode(pixelMode);
        }
    }
}

// 0x802262B8
void DialogHead::Draw() {
    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_PRERENDER, 10.0f);
    atn::RenderManager::instance_->AddRender(this, atn::RenderManager::LAYER_2D_3D, 10.0f);
}

// 0x80226320
void DialogHead::Prerender(atn::RenderManager* render) {
    atn::Camera camera = render->GetCamera();
    render->SetCamera(mCamera);
    GetModel()->Prerender(render);
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0 && IsPartVisible(i) && part->mKind < EquipParam::CATEGORY_SHIELD) {
            part->GetModel()->Prerender(render);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->GetModel()->Prerender(render);
        }
    }
    render->SetCamera(camera);
}

// 0x80226B28
void DialogHead::SetScene(int scene, int side) {
    mModel.mScene = &Config::instance_->mDialog.mScenes[scene][side];
}

// 0x80226B48
void DialogHead::Render(atn::RenderManager* render) {
    mCamera.CalcMatrix();
    atn::GraphicsDevice::instance_->SetLight(0, 0);
    atn::Camera camera = render->GetCamera();
    render->SetCamera(mCamera);
    atn::GraphicsDevice::instance_->SetProjectionMatrixPerspective(render->GetDrawCamera().GetProjectionMtx());
    float x = GetSettings().mViewPos.x, y = GetSettings().mViewPos.y;
    float width = GetSettings().mViewSize.x, height = GetSettings().mViewSize.y;
    tns::widescreen::toFrameBuffer(x, y, width, height, atn::GraphicsDevice::instance_->GetWidth(),
                                   atn::GraphicsDevice::instance_->GetHeight());
    atn::GraphicsDevice::instance_->SetScissor(x, y, width, height);
    GetModel()->Render(render);
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0 && IsPartVisible(i) && part->mKind < EquipParam::CATEGORY_SHIELD) {
            part->GetModel()->Render(render);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->GetModel()->Render(render);
        }
    }
    atn::GraphicsDevice::instance_->ResetScissor();
    render->SetCamera(camera);
    atn::GraphicsDevice::instance_->SetProjectionMatrixPerspective(render->GetDrawCamera().GetProjectionMtx());
}

// Inlined in Event::DialogHead::SetFace, where the text is destroyed before the number is used.
// The name is descriptive.
static int GetFaceMotionNo(int mood, int moodId) {
    std::string name = "CH_FACE_";
    switch (mood) {
        case ActionDialogSpeaker::MOOD_DEFAULT:
            name += "DFN";
            break;
        case ActionDialogSpeaker::MOOD_ANGRY:
            name += "ANG";
            break;
        case ActionDialogSpeaker::MOOD_SAD:
            name += "SAD";
            break;
        case ActionDialogSpeaker::MOOD_HAPPY:
            name += "SML";
            break;
    }
    name += atn::Format("%02d", moodId);
    return db::GetMotionIdFromMotionName(name.c_str());
}

// 0x80227434
void DialogHead::SetFace(int mood, int moodId, int isRight) {
    float blend = Config::instance_->mDialog.mUseWaitMotion ? 0.0f : 1.0f;
    if (mFaces[mood][moodId][isRight]) {
        mFaceControl.SetMotionParts(mFaces[mood][moodId][isRight]->GetMotionParts(), true, true, 1.0f, blend);
        mFaceControl.SetNodeVariationList(mFaces[mood][moodId][isRight]->GetNodeVariationList());
    } else {
        int motionNo = GetFaceMotionNo(mood, moodId);
        if (motionNo < 0 || mModel.GetMotion(motionNo) == 0) {
            motionNo = MOTION_ID::CH_FACE_SML00;
        }
        if (mChara->GetCharaId() == db::CHARA_ID_ELZA && motionNo == MOTION_ID::CH_FACE_DFN00) {
            motionNo = MOTION_ID::CH_FACE_DFT00;
        }
        mFaceControl.SetMotion(motionNo, true, true, true, 1.0f, blend);
    }
    SetSide(isRight);
}

// 0x80227A94
bool DialogHead::GetFacePath(char* path, int mood, int moodId, int isRight) const {
    std::string chara = "";
    if (mChara != 0 && mChara->GetModel()->GetChunk() != 0) {
        chara = atn::FileGetLeaf(mChara->GetModel()->GetName()).substr(0, 5);
    }
    const char* moodName = "";
    switch (mood) {
        case ActionDialogSpeaker::MOOD_DEFAULT:
            moodName = "dfn";
            break;
        case ActionDialogSpeaker::MOOD_ANGRY:
            moodName = "ang";
            break;
        case ActionDialogSpeaker::MOOD_SAD:
            moodName = "sad";
            break;
        case ActionDialogSpeaker::MOOD_HAPPY:
            moodName = "sml";
            break;
    }
    sprintf(path, "/database/chara/face/ce_%s_%s%02d_%s.face", chara.c_str(), moodName, moodId,
            isRight ? "r" : "l");
    return atn::FileExist(path);
}

// 0x80227D2C
void DialogHead::LoadFace(int mood, int moodId) {
    if (!mFaces[mood][moodId][0] && !mFaces[mood][moodId][1]) {
        char path[256];
        if (GetFacePath(path, mood, moodId, 0)) {
            mFaces[mood][moodId][0].reset(new (MEMORY_TAG_4, "", "", 0) CharaFaceData);
            mFaces[mood][moodId][0]->LoadRequest(path);
        }
        if (GetFacePath(path, mood, moodId, 1)) {
            mFaces[mood][moodId][1].reset(new (MEMORY_TAG_4, "", "", 0) CharaFaceData);
            mFaces[mood][moodId][1]->LoadRequest(path);
        }
    }
}

// 0x80227F78
void DialogHead::SetLipSync(const atn::LipSyncData* data) {
    if (Config::instance_->mDialog.mUseLipSync) {
        mLipSyncControl.SetData(data);
    }
}

// 0x80227F98
int DialogHead::GetRenderType() {
    return GetModel()->GetRenderType();
}

// 0x80227FA8
void DialogHead::VFunc05() {
    GetModel()->VFunc05();
}

}  // namespace Event
