#include "Event/ActionCamera.h"

#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "MapManager.h"
#include "atn/MathConstant.h"
#include "atn/MatrixUtil.h"
#include "atn/Model.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/SoundManager.h"
#include "db/EventTable.h"

#include <boost/bind.hpp>

namespace Event {

int ActionCameraMode::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int type = action->GetParamInt(0);
        int transitionType = action->GetParamInt(1);
        int transitionCurve = action->GetParamInt(2);
        Camera* camera = Manager::s_Instance->GetCamera(section->GetId());
        camera->SetTransition(transitionType, action->GetFadeIn(), transitionCurve);
        if (type != TYPE_FIRST_PERSON) {
            Manager::s_Instance->StartFlashEnd();
        }
        if (type == TYPE_TARGET) {
            Actor* actor = sequence->GetActors().Find(action->GetParamInt(3));
            int node = action->GetParamInt(4);
            atn::Vector3 position;
            position.x = action->GetParamFloat(5);
            position.y = action->GetParamFloat(6);
            position.z = action->GetParamFloat(7);
            if (actor->IsWorld()) {
                position = sequence->ToWorldPosition(position);
            }
            Actor* targetActor = sequence->GetActors().Find(action->GetParamInt(8));
            int targetNode = action->GetParamInt(9);
            atn::Vector3 target;
            target.x = action->GetParamFloat(10);
            target.y = action->GetParamFloat(11);
            target.z = action->GetParamFloat(12);
            if (targetActor->IsWorld()) {
                target = sequence->ToWorldPosition(target);
            }
            float angle = atn::math::DegreeToRadian(action->GetParamFloat(13));
            int noReset = action->GetParamInt(14);
            int movement = action->GetParamInt(15);
            bool isFading = action->GetFadeIn() > 0;
            camera->SetTargetMode(Camera::Localisation(actor, node, position, 0),
                        Camera::Localisation(targetActor, targetNode, target, 0), noReset == 0, isFading, movement,
                        angle);
        } else if (type == TYPE_FIRST_PERSON) {
            Actor* actor = sequence->GetActors().Find(action->GetParamInt(3));
            int node = action->GetParamInt(4);
            atn::Vector3 position;
            position.x = action->GetParamFloat(5);
            position.y = action->GetParamFloat(6);
            position.z = action->GetParamFloat(7);
            if (actor->IsWorld()) {
                position = sequence->ToWorldPosition(position);
            }
            float limitX = atn::math::DegreeToRadian(action->GetParamFloat(8));
            float limitZ = atn::math::DegreeToRadian(action->GetParamFloat(9));
            int noFlash = action->GetParamInt(10);
            action->GetParamInt(11);
            int noReset = action->GetParamInt(12);
            int apHead = action->GetParamInt(13);
            camera->SetFirstPersonMode(Camera::Localisation(actor, node, position, 0), noReset == 0, limitX, limitZ,
                                       0.035f);
            camera->mApHead = apHead;
            if (apHead) {
                atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                direction.Transform(atn::GetRotationMatrix(*actor->GetModel()->GetNodeMatrix("head")));
                camera->SetBaseDirection(direction);
            } else {
                camera->SetBaseDirection(actor->GetDirection());
            }
            if (noFlash == 0) {
                Manager::s_Instance->StartFlash();
            }
        } else if (type == TYPE_ZOOM) {
            Actor* actor = sequence->GetActors().Find(action->GetParamInt(3));
            int node = action->GetParamInt(4);
            atn::Vector3 position;
            position.x = action->GetParamFloat(5);
            position.y = action->GetParamFloat(6);
            position.z = action->GetParamFloat(7);
            if (actor->IsWorld()) {
                position = sequence->ToWorldPosition(position);
            }
            float angle = atn::math::DegreeToRadian(action->GetParamFloat(8));
            float distance = action->GetParamFloat(9);
            if (distance < 0.01f) {
                distance = 0.01f;
            }
            int noReset = action->GetParamInt(10);
            camera->SetZoomMode(Camera::Localisation(actor, node, position, 0), noReset == 0, distance, angle);
        } else if (type == TYPE_GAMEPLAY) {
            camera->SetGameplayMode();
        } else if (type == TYPE_PATH) {
            Path* path = sequence->GetPaths().Find(action->GetParamInt(3));
            if (path == 0) {
                break;
            }
            Path* targetPath = sequence->GetPaths().Find(action->GetParamInt(4));
            if (targetPath == 0) {
                break;
            }
            Actor* actor = sequence->GetActors().Find(action->GetParamInt(5));
            int node = action->GetParamInt(6);
            atn::Vector3 position;
            position.x = action->GetParamFloat(7);
            position.y = action->GetParamFloat(8);
            position.z = action->GetParamFloat(9);
            if (actor->IsWorld()) {
                position = sequence->ToWorldPosition(position);
            }
            float angle = atn::math::DegreeToRadian(action->GetParamFloat(10));
            int movement = action->GetParamInt(11);
            int noReset = action->GetParamInt(12);
            camera->SetPathMode(Camera::Localisation(0, 0, atn::constant::VEC3_ZERO, path),
                        Camera::Localisation(actor, node, position, targetPath), movement, noReset == 0, angle);
        } else if (type == TYPE_MOVABLE) {
            Path* path = sequence->GetPaths().Find(action->GetParamInt(3));
            if (path == 0) {
                break;
            }
            Path* targetPath = sequence->GetPaths().Find(action->GetParamInt(4));
            if (targetPath == 0) {
                break;
            }
            Actor* actor = sequence->GetActors().Find(action->GetParamInt(5));
            int node = action->GetParamInt(6);
            atn::Vector3 position;
            position.x = action->GetParamFloat(7);
            position.y = action->GetParamFloat(8);
            position.z = action->GetParamFloat(9);
            if (actor->IsWorld()) {
                position = sequence->ToWorldPosition(position);
            }
            float angle = atn::math::DegreeToRadian(action->GetParamFloat(10));
            int movement = action->GetParamInt(11);
            float speed = action->GetParamFloat(12) / action->GetLength();
            float start = action->GetParamFloat(13);
            int noReset = action->GetParamInt(14);
            camera->SetMovableMode(path, Camera::Localisation(actor, node, position, targetPath), movement,
                                   noReset == 0, speed, start, angle);
        }
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Camera& camera = Manager::s_Instance->mCameras[section->GetId()];
        Manager::s_Instance->RemoveTransCurve(camera.mInterpolationCurve);
        int type = action->GetParamInt(0);
        if (type == TYPE_FIRST_PERSON) {
            if (action->GetParamInt(11) == 0) {
                Manager::s_Instance->EndFlash();
            }
        } else if (type == TYPE_TARGET || type == TYPE_PATH || type == TYPE_MOVABLE) {
            Manager::s_Instance->RemoveMoveCurve(camera.mPathCurve);
        }
        break;
    }
    case MODE_IMPORT: {
        Sequence* sequence = action->GetSequence();
        int type = action->GetParamInt(0);
        if (type == TYPE_TARGET) {
            if (sequence->GetActors().Find(action->GetParamInt(3))->IsWorld()) {
                action->ParamToWorld(5);
            }
            if (sequence->GetActors().Find(action->GetParamInt(8))->IsWorld()) {
                action->ParamToWorld(10);
            }
        } else if (type == TYPE_FIRST_PERSON) {
            if (sequence->GetActors().Find(action->GetParamInt(3))->IsWorld()) {
                action->ParamToWorld(5);
            }
        } else if (type == TYPE_ZOOM) {
            if (sequence->GetActors().Find(action->GetParamInt(3))->IsWorld()) {
                action->ParamToWorld(5);
            }
        }
        break;
    }
    }
    return 0;
}

int ActionCameraMode::Update(Action* action) {
    Sequence* sequence = action->GetSequence();
    Section* section = action->GetSection();
    float frame = sequence->mFrame;
    int start = action->mStartFrame;
    int type = action->GetParamInt(0);
    int length;
    if (type == TYPE_TARGET) {
        length = action->GetFadeIn();
        if (length <= 0) {
            return 0;
        }
        Manager::s_Instance->mCameras[section->GetId()].SetPathRate((frame - start) / length);
    } else if (type == TYPE_PATH) {
        length = action->GetEndFrame() - start;
        if (length <= 0) {
            return 0;
        }
        Manager::s_Instance->mCameras[section->GetId()].SetPathRate((frame - start) / length);
    }
    return 0;
}

int ActionCameraShake::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Manager::s_Instance->StartFlashEnd();
        Section* section = action->GetSection();
        action->GetSequence();
        atn::Vector3 amplitude;
        amplitude.x = action->GetParamFloat(0);
        amplitude.y = action->GetParamFloat(1);
        amplitude.z = action->GetParamFloat(2);
        float amplitudeRandom = action->GetParamFloat(3);
        atn::Vector3 frequency;
        frequency.x = action->GetParamFloat(4);
        frequency.y = action->GetParamFloat(5);
        frequency.z = action->GetParamFloat(6);
        float frequencyRandom = action->GetParamFloat(7);
        Manager::s_Instance->mCameras[section->GetId()].SetShake(1, amplitude, frequency, amplitudeRandom,
                                                                 frequencyRandom);
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Manager::s_Instance->mCameras[section->GetId()].SetShake(0, atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                                                 0.0f, 0.0f);
        break;
    }
    }
    return 0;
}

int ActionCameraSetting::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Manager::s_Instance->StartFlashEnd();
        Section* section = action->GetSection();
        if (action->GetParamInt(0) != 0) {
            Manager::s_Instance->mCameras[section->GetId()].ResetSetting();
        }
    }
    return 0;
}

int ActionCameraSetting::Update(Action* action) {
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    float frame = sequence->mFrame;
    float remaining = action->GetStartFrame() + action->GetFadeIn() - frame;
    float rate;
    if (remaining > 0.0f) {
        rate = Manager::s_Instance->mFrameStep / remaining;
        if (rate > 1.0f) {
            rate = 1.0f;
        }
    } else {
        rate = 1.0f;
    }
    Camera* camera = &Manager::s_Instance->mCameras[section->GetId()];
    float angle = action->GetParamFloat(1);
    if (0.0f != angle) {
        camera->SetFov(atn::Lerp(camera->GetAngleOfView(), atn::math::DegreeToRadian(angle), rate));
    }
    float aspectRate = action->GetParamFloat(2);
    if (0.0f != aspectRate) {
        float current = camera->mAspectRate;
        camera->SetAspectRate(rate * (aspectRate - current) + current);
    }
    // The game reads the two last parameters and compares them, but it stores no result.
    float nearClip = action->GetParamFloat(3);
    if (0.0f != nearClip) {
        float result = rate * nearClip;
    }
    float farClip = action->GetParamFloat(4);
    if (0.0f != farClip) {
        float result = rate * farClip;
    }
    return 0;
}

// Fog of a scene, with the parameters of the action. Inlined in Event::ActionCameraEffect::SetAreaFog and Notify;
// the name is descriptive.
static inline void SetFog(atn::Scene* scene, const Action* action) {
    if (action->GetParamInt(1) != 0) {
        scene->GetFog().mMode = action->GetParamInt(2) + 1;
        scene->GetFog().mStart = action->GetParamFloat(3);
        scene->GetFog().mEnd = action->GetParamFloat(4);
        scene->GetFog().mColor = atn::Color((unsigned int)action->GetParamInt(5));
    } else {
        scene->GetFog().mMode = atn::FogSettings::MODE_NONE;
    }
}

// The fog of the area, with the parameters of the action.
void ActionCameraEffect::SetAreaFog(MapArea* area, const void* data) {
    const Action* action = (const Action*)data;
    SetFog(&area->mScene, action);
}

void ActionCameraEffect::SetAreaHaze(MapArea* area, void* param) {
    area->mScene.mHaze = *(atn::RenderConfig::Haze*)param;
}

int ActionCameraEffect::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START:
        Manager::s_Instance->StartFlashEnd();
        action->GetSection();
        switch (action->GetParam(0)->GetInt()) {
        case TYPE_BLOOM: {
            int enabled = action->GetParam(1)->GetFlag();
            if (enabled != 0) {
                atn::RenderConfig::Bloom bloom = atn::RenderConfig::instance_->GetBloom();
                bloom.mEnabled = enabled;
                bloom.mColor[0] = atn::Color((unsigned int)action->GetParam(2)->GetInt());
                for (int i = 0; i < 3; i++) {
                    bloom.mBias[i] = action->GetParam(i + 3)->GetInt();
                }
                for (int i = 0; i < 3; i++) {
                    bloom.mScale[i] = action->GetParam(i + 6)->GetInt();
                }
                bloom.mStrength = action->GetParam(9)->GetInt();
                if (bloom.mStrength < 0) {
                    bloom.mStrength = 0;
                }
                if (bloom.mStrength > 128) {
                    bloom.mStrength = 128;
                }
                atn::RenderConfig::instance_->SetBloom(bloom);
            } else {
                atn::RenderConfig::instance_->mBloom.mEnabled = enabled;
            }
            break;
        }
        case TYPE_FOG: {
            atn::Scene* scene = atn::RenderManager::instance_->GetMainScene();
            SetFog(scene, action);
            MapManager::instance_->ForEachArea(boost::bind(&ActionCameraEffect::SetAreaFog, this, _1, _2), action);
            break;
        }
        case TYPE_CAPTURE_FADE:
            action->mWork.mInt = 0;
            break;
        case TYPE_DAMAGE: {
            atn::RenderConfig::DamageEffect param;
            param.mEnabled = 1;
            param.mColor = atn::Color((unsigned int)action->GetParam(1)->GetInt());
            param.mAngle = action->GetParamFloat(2);
            param.mScale = action->GetParamFloat(3);
            param.mZoom = MIN(MAX(action->GetParamFloat(4), -1.0f), 0.05f);
            atn::RenderConfig::instance_->SetDamage(param);
            break;
        }
        case TYPE_RAIN: {
            atn::RenderConfig::Rain param;
            param.mEnabled = action->GetParam(1)->GetInt();
            param.mRate = action->GetParamFloat(2);
            param.mWarp = action->GetParamFloat(3);
            atn::RenderConfig::instance_->mRain = param;
            break;
        }
        case TYPE_HAZE: {
            atn::RenderConfig::Haze param;
            param.mEnabled = action->GetParam(1)->GetInt();
            param.mWarp = action->GetParamFloat(2);
            atn::Vector2 value;
            value.x = action->GetParamFloat(3);
            value.y = action->GetParamFloat(4);
            if (value.x <= 0.0f) {
                value.x = 0.01f;
            }
            if (value.y <= 0.0f) {
                value.y = 0.01f;
            }
            param.mScale = value;
            value.x = action->GetParamFloat(5);
            value.y = action->GetParamFloat(6);
            param.mScroll = value;
            value.x = action->GetParamFloat(7);
            value.y = action->GetParamFloat(8);
            param.mPosition = value;
            value.x = action->GetParamFloat(9);
            value.y = action->GetParamFloat(10);
            param.mSize = value;
            atn::Vector4 fade;
            fade.x = action->GetParamFloat(11);
            fade.y = action->GetParamFloat(12);
            fade.z = action->GetParamFloat(13);
            fade.w = action->GetParamFloat(14);
            param.mFade = fade;
            atn::RenderManager::instance_->GetMainScene()->ChangeHaze(param);
            MapManager::instance_->ForEachArea(boost::bind(&ActionCameraEffect::SetAreaHaze, this, _1, _2), &param);
            break;
        }
        case TYPE_COLOR_FADE: {
            action->mWork.mInt = 0;
            unsigned int color = action->GetParam(1)->GetInt();
            Manager::s_Instance->SetFadeColorDepth(-1.0f);
            Manager::s_Instance->StartFadeColor(action->mFadeIn, color & 0x00FFFFFF, color | 0xFF000000);
            if (action->GetSequence()->mId == db::EVENT_STAFF_ROLL && action->mFadeIn > 0 &&
                atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->SetPauseAll(1, atn::SoundManager::PAUSE_EVENT, action->mFadeIn - 30);
            }
            break;
        }
        }
        break;
    case MODE_FADE_OUT:
        if (action->GetParam(0)->GetInt() == TYPE_COLOR_FADE) {
            unsigned int color = action->GetParam(1)->GetInt();
            Manager::s_Instance->SetFadeColorDepth(-1.0f);
            Manager::s_Instance->StartFadeColor(action->GetFadeOut(), color | 0xFF000000, color & 0x00FFFFFF);
        }
        break;
    case MODE_END:
        switch (action->GetParam(0)->GetInt()) {
        case TYPE_BLUR:
            Manager::s_Instance->SaveMotionBlur();
            break;
        case TYPE_DAMAGE: {
            atn::RenderConfig::DamageEffect param;
            param.mEnabled = 0;
            atn::RenderConfig::instance_->SetDamage(param);
            break;
        }
        case TYPE_COLOR_FADE: {
            Sequence* sequence = action->GetSequence();
            if (sequence == 0 || (sequence->GetId() != db::EVENT_GURG_CASTLE &&
                                  (sequence->GetId() != db::EVENT_LAST_COMBO || sequence->GetCurrentCut() == 0 ||
                                   sequence->GetCurrentCut()->GetId() != Cut::CUT_LAST_COMBO_15))) {
                Manager::s_Instance->SetFadeColorDepth(-100.0f);
            }
            if (action->GetSequence()->mId == db::EVENT_STAFF_ROLL && action->mFadeIn > 0 &&
                atn::SoundManager::instance_ != 0) {
                atn::SoundManager::instance_->StopAll(0, 0);
            }
            break;
        }
        }
        break;
    }
    return 0;
}

int ActionCameraEffect::Update(Action* action) {
    Sequence* sequence = action->GetSequence();
    float frame = sequence->mFrame;
    int fadeIn = action->GetFadeIn();
    int fadeOut = action->GetFadeOut();
    int start = action->GetStartFrame();
    int end = action->GetEndFrame();
    switch (action->GetParamInt(0)) {
    case TYPE_BLUR: {
        const atn::RenderConfig::MBlur& last = Manager::s_Instance->mLastMotionBlur;
        atn::RenderConfig::MBlur blur;
        blur.mEnabled = action->GetParamInt(1);
        float remaining = start + fadeIn - frame;
        float rate = remaining > 0.0f ? 1.0f - remaining / fadeIn : 1.0f;
        blur.mScale = action->GetParamFloat(2);
        blur.mShift = action->GetParamFloat(3);
        blur.mScale = rate * (blur.mScale - last.mScale) + last.mScale;
        blur.mShift = rate * (blur.mShift - last.mShift) + last.mShift;
        atn::RenderConfig::instance_->SetMotionBlur(blur);
        break;
    }
    case TYPE_CAPTURE_FADE:
        if (action->mWork.mInt == 0) {
            if (fadeIn == 0) {
                fadeIn = end - start;
            }
            if (Manager::s_Instance->AdvanceFadeCapture(fadeIn) == 3) {
                action->mWork.mInt = 1;
            }
        }
        break;
    case TYPE_DAMAGE: {
        atn::RenderConfig::DamageEffect param;
        param.mEnabled = 1;
        param.mColor = atn::Color((unsigned int)action->GetParamInt(1));
        param.mAngle = action->GetParamFloat(2);
        param.mScale = action->GetParamFloat(3);
        float zoom = action->GetFadeRate(frame, start, end) * (1.0f + action->GetParamFloat(4));
        param.mZoom = MIN(MAX(zoom - 1.0f, -1.0f), 0.05f);
        atn::RenderConfig::instance_->SetDamage(param);
        break;
    }
    case TYPE_COLOR_FADE:
        if (fadeIn >= frame - start || fadeOut >= end - frame) {
            break;
        }
        if (action->mWork.mInt == 0) {
            unsigned int color = action->GetParamInt(1);
            color |= 0xFF000000;
            Manager::s_Instance->SetFadeColorDepth(-1.0f);
            Manager::s_Instance->StartFadeColor(end - fadeOut - (start + fadeIn), color, color);
            action->mWork.mInt = 1;
        }
        break;
    }
    return 0;
}

// Settings of the focus types.
struct FocusType {
    float mBlurWidth;   // +0x00
    float mBlurHeight;  // +0x04
};

static FocusType sFocusTypes[5] = {
    {0.5f, 0.5f}, {1.0f, 1.0f}, {1.5f, 1.5f}, {0.1f, 0.1f}, {0.01f, 0.01f},
};

int ActionCameraFocus::Notify(Action* action, int mode) {
    if (mode == MODE_START) {
        Manager::s_Instance->StartFlashEnd();
        Section* section = action->GetSection();
        if (action->GetParamInt(0) != 0) {
            float farStart = action->GetParamFloat(1);
            float farEnd = action->GetParamFloat(2);
            float nearStart = action->GetParamFloat(3);
            float nearEnd = action->GetParamFloat(4);
            int blur = action->GetParamInt(5);
            int clearFar = action->GetParamInt(6);
            float blurWidth = sFocusTypes[blur].mBlurWidth;
            float blurHeight = sFocusTypes[blur].mBlurHeight;
            Manager::s_Instance->mCameras[section->GetId()].StartFocus(action->GetFadeIn(), clearFar, farStart, farEnd,
                        nearStart, nearEnd, blurHeight, blurWidth);
        } else {
            Manager::s_Instance->mCameras[section->GetId()].EndFocus();
        }
    }
    return 0;
}

int ActionCameraMotion::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Manager::s_Instance->StartFlashEnd();
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        int id = action->GetParamInt(0);
        float speed = action->GetParamFloat(1);
        float positionScale = action->GetParamFloat(2);
        float rotationScale = action->GetParamFloat(3);
        int startFrame = action->GetParamInt(4);
        atn::XSCAObject* motion = sequence->mCameras.Find(id)->GetXsca();
        Manager::s_Instance->mCameras[section->GetId()].SetMotion(motion, speed, positionScale, rotationScale,
                                                                  startFrame);
        float frame = sequence->mFrame;
        Manager::s_Instance->mCameras[section->GetId()].SetMotionFade(
            action->GetFadeIn() + (action->GetStartFrame() - frame));
        break;
    }
    case MODE_FADE_OUT: {
        Section* section = action->GetSection();
        Sequence* sequence = action->GetSequence();
        float frame = sequence->mFrame;
        // BUG: this should be GetFadeOut().
        float frames = action->GetFadeIn() + (action->GetEndFrame() - action->GetFadeOut() - frame);
        Manager::s_Instance->mCameras[section->GetId()].SetMotionFade(-frames);
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Manager::s_Instance->mCameras[section->GetId()].SetMotion(0, 1.0f, 1.0f, 1.0f, 0.0f);
        break;
    }
    }
    return 0;
}

int ActionCameraInertia::Notify(Action* action, int mode) {
    switch (mode) {
    case MODE_START: {
        Manager::s_Instance->StartFlashEnd();
        Section* section = action->GetSection();
        float accel = action->GetParamFloat(0);
        float decel = action->GetParamFloat(1);
        Manager::s_Instance->mCameras[section->GetId()].SetInertia(accel, decel, 1);
        break;
    }
    case MODE_END:
    case MODE_STOP: {
        Section* section = action->GetSection();
        Manager::s_Instance->mCameras[section->GetId()].SetInertia(1.0f, 1.0f, 0);
        break;
    }
    }
    return 0;
}

int ActionCameraInertia::Update(Action* action) {
    return 0;
}

}  // namespace Event
