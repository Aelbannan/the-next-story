#include "GimmickCommon.h"

#include "Config.h"
#include "GameUI.h"
#include "GimmickManager.h"
#include "TownTask.h"
#include "atn/MathConstant.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/LocatorFile.h"
#include "atn/Material.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "atn/Texture.h"
#include "gmk/ArenaFloor.h"
#include "gmk/AttractHatePoint.h"
#include "gmk/Augur.h"
#include "gmk/AutomaticDoor.h"
#include "gmk/Banana.h"
#include "gmk/Bat.h"
#include "gmk/Brazier.h"
#include "gmk/BulletPoint.h"
#include "gmk/Cannon.h"
#include "gmk/Cannonball.h"
#include "gmk/Chain.h"
#include "gmk/CharaLight.h"
#include "gmk/CharaObj.h"
#include "gmk/CharaPathMove.h"
#include "gmk/ChickenManager.h"
#include "gmk/Coffin.h"
#include "gmk/Courtyard.h"
#include "gmk/DoorSeal.h"
#include "gmk/DropItem.h"
#include "gmk/FallingTower.h"
#include "gmk/Fireworks.h"
#include "gmk/FlamingArrow.h"
#include "gmk/FloatingBox.h"
#include "gmk/FlyObjManager.h"
#include "gmk/FragileObject.h"
#include "gmk/HealPoint.h"
#include "gmk/InteractionSpot.h"
#include "gmk/Item.h"
#include "gmk/LandMine.h"
#include "gmk/Leaf.h"
#include "gmk/Lemon.h"
#include "gmk/LemonBucket.h"
#include "gmk/LottaSummon.h"
#include "gmk/MapLift.h"
#include "gmk/MeetingSpot.h"
#include "gmk/ModelAnimeRow.h"
#include "gmk/MotionObject.h"
#include "gmk/Ocean.h"
#include "gmk/OnOff.h"
#include "gmk/OpenBoard.h"
#include "gmk/PassBoard.h"
#include "gmk/PigeonManager.h"
#include "gmk/PlayEffect.h"
#include "gmk/RainDrops.h"
#include "gmk/RandomItem.h"
#include "gmk/RandomMerchant.h"
#include "gmk/ReinforcePoint.h"
#include "gmk/RoomLight.h"
#include "gmk/RotaryRoom.h"
#include "gmk/SavePoint.h"
#include "gmk/ShakeCamera.h"
#include "gmk/SkeltonsMirror.h"
#include "gmk/SparkCube.h"
#include "gmk/SwingObject.h"
#include "gmk/TodomeCountUp.h"
#include "gmk/Trap.h"
#include "gmk/TreasureBox.h"
#include "gmk/WaitObject.h"
#include "gmk/WaterLevel.h"
#include "gmk/WindyItem.h"
#include "gs/GimmickPoint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace gmk {

void MaterialAlphaRow::ReadRow(atn::CsvTab* csv, atn::Model* model) {
    mMaterial = model->FindMaterial(csv->GetNextCell());
    if (mMaterial != 0) {
        mStart = atoi(csv->GetNextCell());
        mDuration = atoi(csv->GetNextCell());
        mStartAlpha = atn::Color(mMaterial->GetMatColor()).a;
        mEndAlpha = atn::atof(csv->GetNextCell());
        mPixelMode = mMaterial->mMode;
    }
}

void MaterialAlphaRow::SetMaterial(atn::Model* model, const char* name, int start, int duration, float alpha) {
    mMaterial = model->FindMaterial(name);
    if (mMaterial != 0) {
        mStart = start;
        mDuration = duration;
        mStartAlpha = atn::Color(mMaterial->GetMatColor()).a;
        mEndAlpha = alpha;
        mPixelMode = mMaterial->mMode;
    }
}

void MaterialAlphaRow::Update(atn::Model* model) {
    if (mMaterial != 0) {
        float frame = model->GetMotionFrame(0);
        float rate;
        if (mDuration > 0) {
            rate = (frame - mStart) / mDuration;
        } else {
            rate = frame < mStart ? 0.0f : 1.0f;
        }
        rate = MIN(MAX(rate, 0.0f), 1.0f);
        if (mIsInverse != 0) {
            rate = 1.0f - rate;
        }
        float alpha = mStartAlpha + (mEndAlpha - mStartAlpha) * rate;
        atn::Color color(mMaterial->GetMatColor());
        color.a = alpha;
        mMaterial->SetMatColor(atn::ToGXColor(color));
        if (rate > 0.0f) {
            mMaterial->SetPixelMode(atn::Material::MODE_SEMI);
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
        } else {
            mMaterial->SetPixelMode(mPixelMode);
            model->ClearAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
        }
    }
}

// The caller passes the model as well (0x803F35CC), it is not used.
void NodeVisibleRow::ReadRow(atn::CsvTab* csv, atn::Model* model) {
    mNodeCrc = atn::crc32(csv->GetNextCell());
    mLastFrame = atoi(csv->GetNextCell());
}

void NodeVisibleRow::Update(atn::Model* model) {
    if (mNodeCrc != 0) {
        model->SetNodeTreeVisibleCrc(mNodeCrc, model->GetMotionFrame(0) <= mLastFrame, 1, 0);
    }
}

}  // namespace gmk

GimmickCommon* GimmickCommon::SetTask(atn::Task* parent, int id, int no) {
    GimmickCommon* gimmick = 0;
    int kind = id / 1000;
    if (kind == 0) {
        kind = id;
        id *= 1000;
    }
    switch (kind) {
    case KIND_FRAGILE_OBJECT:
        gimmick = gmk::FragileObject::SetTask(parent, id, no);
        break;
    case KIND_AUTOMATIC_DOOR:
        gimmick = gmk::AutomaticDoor::SetTask(parent, id, no);
        break;
    case KIND_PLAY_EFFECT:
        gimmick = gmk::PlayEffect::SetTask(parent, id, no);
        break;
    case KIND_ON_OFF:
        gimmick = gmk::OnOff::SetTask(parent, id, no);
        break;
    case KIND_SWING_OBJECT:
        gimmick = gmk::SwingObject::SetTask(parent, id, no);
        break;
    case KIND_LEAF:
        gimmick = gmk::Leaf::SetTask(parent, id, no);
        break;
    case KIND_BRAZIER:
        gimmick = gmk::Brazier::SetTask(parent, id, no);
        break;
    case KIND_CANNON:
        gimmick = gmk::Cannon::SetTask(parent, id, no);
        break;
    case KIND_DROP_ITEM:
        gimmick = gmk::DropItem::SetTask(parent, id, no);
        break;
    case KIND_SWING_OBJECT_2:
        gimmick = gmk::SwingObject::SetTask(parent, id, no);
        break;
    case KIND_TREASURE_BOX:
        gimmick = gmk::TreasureBox::SetTask(parent, id, no);
        break;
    case KIND_HEAL_POINT:
        gimmick = gmk::HealPoint::SetTask(parent, id, no);
        break;
    case KIND_FALLING_TOWER:
        gimmick = gmk::FallingTower::SetTask(parent, id, no);
        break;
    case KIND_MOTION_OBJECT:
        gimmick = gmk::MotionObject::SetTask(parent, id, no);
        break;
    case KIND_OCEAN:
        gimmick = gmk::Ocean::SetTask(parent, id, no);
        break;
    case KIND_WAIT_OBJECT:
        gimmick = gmk::WaitObject::SetTask(parent, id, no);
        break;
    case KIND_COURTYARD:
        gimmick = gmk::Courtyard::SetTask(parent, id, no);
        break;
    case KIND_FIREWORKS:
        gimmick = gmk::Fireworks::SetTask(parent, id, no);
        break;
    case KIND_ARENA_FLOOR:
        gimmick = gmk::ArenaFloor::SetTask(parent, id, no);
        break;
    case KIND_ROOM_LIGHT:
        gimmick = gmk::RoomLight::SetTask(parent, id, no);
        break;
    case KIND_DOOR_SEAL:
        gimmick = gmk::DoorSeal::SetTask(parent, id, no);
        break;
    case KIND_ROTARY_ROOM:
        gimmick = gmk::RotaryRoom::SetTask(parent, id, no);
        break;
    case KIND_SPARK_CUBE:
        gimmick = gmk::SparkCube::SetTask(parent, id, no);
        break;
    case KIND_RAIN_DROPS:
        gimmick = gmk::RainDrops::SetTask(parent, id, no);
        break;
    case KIND_OPEN_BOARD:
        gimmick = gmk::OpenBoard::SetTask(parent, id, no);
        break;
    case KIND_FLOATING_BOX:
        gimmick = gmk::FloatingBox::SetTask(parent, id, no);
        break;
    case KIND_CHARA_OBJ:
        gimmick = gmk::CharaObj::SetTask(parent, id, no);
        break;
    case KIND_PASS_BOARD:
        gimmick = gmk::PassBoard::SetTask(parent, id, no);
        break;
    case KIND_WATER_LEVEL:
        gimmick = gmk::WaterLevel::SetTask(parent, id, no);
        break;
    case KIND_RANDOM_MERCHANT:
        gimmick = gmk::RandomMerchant::SetTask(parent, id, no);
        break;
    case KIND_RANDOM_ITEM:
        gimmick = gmk::RandomItem::SetTask(parent, id, no);
        break;
    case KIND_SAVE_POINT:
        gimmick = gmk::SavePoint::SetTask(parent, id, no);
        break;
    case KIND_WINDY_ITEM:
        gimmick = gmk::WindyItem::SetTask(parent, id, no);
        break;
    case KIND_LOTTA_SUMMON:
        gimmick = gmk::LottaSummon::SetTask(parent, id, no);
        break;
    case KIND_CHARA_PATH_MOVE:
        gimmick = gmk::CharaPathMove::SetTask(parent, id, no);
        break;
    }
    return gimmick;
}

GimmickCommon* GimmickCommon::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    GimmickCommon* gimmick = 0;
    int kind = point->mGimmickId / 1000;
    if (kind == 0) {
        kind = point->mGimmickId;
    }
    switch (kind) {
    case KIND_ON_OFF:
        gimmick = gmk::OnOff::SetTask(parent, point);
        break;
    case KIND_REINFORCE_POINT:
        gimmick = gmk::ReinforcePoint::SetTask(parent, point);
        break;
    case KIND_CANNONBALL:
        gimmick = gmk::Cannonball::SetTask(parent, point);
        break;
    case KIND_ITEM:
        gimmick = gmk::Item::SetTask(parent, point);
        break;
    case KIND_MEETING_SPOT:
        gimmick = gmk::MeetingSpot::SetTask(parent, point);
        break;
    case KIND_SWING_OBJECT:
        gimmick = gmk::SwingObject::SetTask(parent, point);
        break;
    case KIND_BAT:
        gimmick = gmk::Bat::SetTask(parent, point);
        break;
    case KIND_PIGEON_MANAGER:
        gimmick = gmk::PigeonManager::SetTask(parent, point);
        break;
    case KIND_PIGEON_MANAGER_2:
        gimmick = gmk::PigeonManager::SetTask(parent, point);
        break;
    case KIND_BRAZIER:
        gimmick = gmk::Brazier::SetTask(parent, point);
        break;
    case KIND_CHICKEN_MANAGER:
        gimmick = gmk::ChickenManager::SetTask(parent, point);
        break;
    case KIND_HEAL_POINT:
        gimmick = gmk::HealPoint::SetTask(parent, point);
        break;
    case KIND_TRAP:
        gimmick = gmk::Trap::SetTask(parent, point);
        break;
    case KIND_COFFIN:
        gimmick = gmk::Coffin::SetTask(parent, point);
        break;
    case KIND_SKELTONS_MIRROR:
        gimmick = gmk::SkeltonsMirror::SetTask(parent, point);
        break;
    case KIND_LEMON:
        gimmick = gmk::Lemon::SetTask(parent, point);
        break;
    case KIND_BANANA:
        gimmick = gmk::Banana::SetTask(parent, point);
        break;
    case KIND_FLAMING_ARROW:
        gimmick = gmk::FlamingArrow::SetTask(parent, point);
        break;
    case KIND_WAIT_OBJECT:
        gimmick = gmk::WaitObject::SetTask(parent, point);
        break;
    case KIND_BULLET_POINT:
        gimmick = gmk::BulletPoint::SetTask(parent, point);
        break;
    case KIND_AUGUR:
        gimmick = gmk::Augur::SetTask(parent, point);
        break;
    case KIND_LAND_MINE:
        gimmick = gmk::LandMine::SetTask(parent, point);
        break;
    case KIND_SHAKE_CAMERA:
        gimmick = gmk::ShakeCamera::SetTask(parent, point);
        break;
    case KIND_ATTRACT_HATE_POINT:
        gimmick = gmk::AttractHatePoint::SetTask(parent, point);
        break;
    case KIND_CHARA_LIGHT:
        gimmick = gmk::CharaLight::SetTask(parent, point);
        break;
    case KIND_FLY_OBJ_MANAGER:
        gimmick = gmk::FlyObjManager::SetTask(parent, point);
        break;
    case KIND_INTERACTION_SPOT:
        gimmick = gmk::InteractionSpot::SetTask(parent, point);
        break;
    case KIND_MAP_LIFT:
        gimmick = gmk::MapLift::SetTask(parent, point);
        break;
    case KIND_TODOME_COUNT_UP:
        gimmick = gmk::TodomeCountUp::SetTask(parent, point);
        break;
    case KIND_LEMON_BUCKET:
        gimmick = gmk::LemonBucket::SetTask(parent, point);
        break;
    case KIND_SAVE_POINT:
        gimmick = gmk::SavePoint::SetTask(parent, point);
        break;
    case KIND_LOTTA_SUMMON:
        gimmick = gmk::LottaSummon::SetTask(parent, point);
        break;
    case KIND_CHAIN:
        gimmick = gmk::Chain::SetTask(parent, point);
        break;
    }
    return gimmick;
}

GimmickCommon::GimmickCommon(atn::Task* parent, int id, int no)
    : atn::Task(parent),
      mId(id),
      mNo(no),
      mKind(id / 1000),
      mState(0),
      mLocData(0),
      mNext(0),
      mLoadState(LOAD_STATE_REQUEST),
      mPosition(0.0f, 0.0f, 0.0f),
      mRotation(0.0f, 0.0f, 0.0f),
      mRotOffset(0.0f, 0.0f, 0.0f),
      mScale(1.0f, 1.0f, 1.0f),
      mVisible(1),
      mWasFrozen(0),
      mReflect(0),
      mLightMap(0),
      mLocator(0),
      mStateCommand(0),
      mHelpAction(-1),
      mHelpGimmickAction(-1) {
    if (mId < 1000) {
        mKind = mId;
        mId *= 1000;
    }
    if (GimmickManager::instance_ != 0) {
        GimmickManager::instance_->AddGimmick(this);
    }
}

GimmickCommon::~GimmickCommon() {
    if (GimmickManager::instance_ != 0) {
        GimmickManager::instance_->RemoveGimmick(this);
    }
}

void GimmickCommon::MakeNameKey(char* buf) {
    sprintf(buf, "gm%03d_%03d_%04d\0", mId / 1000, mId % 1000, mNo);
}

void GimmickCommon::ReadModelAttributes(atn::ModelBase* model, atn::CsvTab* csv) {
    const char* cell = csv->GetNextCell();
    while (cell != 0 && strcmp("", cell) != 0) {
        if (strcmp(cell, "REFLECT") == 0) {
            mReflect = 1;
        } else if (strcmp(cell, "REFRACT") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_REFRACT | atn::ModelBase::ATTRIBUTE_FORCE_REFLECT);
        } else if (strcmp(cell, "SHADOW_CASTER") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        } else if (strcmp(cell, "SHADOW_CASTER_OFF") == 0) {
            model->ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        } else if (strcmp(cell, "SHADOW_RECEIVER") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        } else if (strcmp(cell, "SHADOW_RECEIVER_OFF") == 0) {
            model->ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        } else if (strcmp(cell, "CLOUDMAP") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_CLOUD_MAP);
        }
        cell = csv->GetNextCell();
    }
    if (mReflect != 0) {
        model->SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT | atn::ModelBase::ATTRIBUTE_FORCE_REFLECT);
    }
}

int GimmickCommon::CheckCommonState() {
    int isLoading = 0;
    switch (mLoadState) {
    case LOAD_STATE_REQUEST: {
        char name[256];
        sprintf(name, "/database/gimmick/gm%03d_%03d.gmk\0", mId / 1000, mId % 1000);
        mLoadState = LOAD_STATE_FILE;
        mFile.LoadRequest(name);
        isLoading = 1;
        break;
    }
    case LOAD_STATE_FILE:
        if (mFile.IsLoading()) {
            isLoading = 1;
        }
        if (!isLoading) {
            if (mFile.GetState() == atn::LoadHandle::STATE_READY) {
                ParseFile();
                mMotionCommand.ParseFile(mFile.GetBuffer(), mFile.GetSize());
                switch (mKind) {
                case KIND_FRAGILE_OBJECT:
                case KIND_AUTOMATIC_DOOR:
                case KIND_PLAY_EFFECT:
                case KIND_ON_OFF:
                case KIND_BRAZIER:
                case KIND_CANNON:
                case KIND_TREASURE_BOX:
                case KIND_FALLING_TOWER:
                case KIND_COFFIN:
                case KIND_MOTION_OBJECT:
                case KIND_WAIT_OBJECT:
                case KIND_COURTYARD:
                case KIND_ARENA_FLOOR:
                case KIND_DOOR_SEAL:
                case KIND_ROTARY_ROOM:
                case KIND_SPARK_CUBE:
                case KIND_MAP_LIFT:
                case KIND_SAVE_POINT:
                    mStateCommand = GimmickStateCommand::SetTask(this);
                    break;
                }
                if (mStateCommand != 0) {
                    mStateCommand->SetTaskPause(1);
                }
                mLoadState = LOAD_STATE_RESOURCES;
            } else {
                mLoadState = LOAD_STATE_DONE;
            }
        }
        // no break
    case LOAD_STATE_RESOURCES:
        if (IsLoadingResource()) {
            isLoading = 1;
        }
        if (mMotionCommand.IsLoading()) {
            isLoading = 1;
        }
        if (mStateCommand != 0 && !mStateCommand->IsQueriedTask()) {
            isLoading = 1;
        }
        if (!isLoading) {
            ParseFileAfterLoad();
            mLoadState = LOAD_STATE_DONE;
            if (GimmickManager::instance_ != 0 && Config::instance_->GetEnableMindows() != 0 &&
                TownTask::instance_ == 0) {
                SetMindows(GimmickManager::instance_->GetMindowsFolder(mKind));
            }
            if (mStateCommand != 0) {
                mStateCommand->SetTaskPause(0);
            }
        }
        break;
    }
    return isLoading;
}

bool GimmickCommon::IsLoadingResource() {
    return false;
}

void GimmickCommon::ClearCommands() {
    mMotionCommand.Stop(1);
    if (mStateCommand != 0) {
        mStateCommand->StopSounds(1);
    }
}

void GimmickCommon::ParseFile() {
}

void GimmickCommon::ParseFileAfterLoad() {
}

void GimmickCommon::UpdateModelBase(atn::ModelBase& model, int calcMatrix) {
    model.UpdateLod();
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    atn::Matrix3x4 rotation = atn::EulerMatrix(mRotation);
    matrix.PreMultiply(atn::ScaleMatrix(mScale));
    matrix.PreMultiply(rotation);
    matrix.PreMultiply(atn::EulerMatrix(mRotOffset));
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    model.SetMatrix(matrix);
    if (calcMatrix) {
        model.CalcMatrixStack(0, 0);
    }
}

void GimmickCommon::Update(atn::Model& model, int calcMatrix) {
    model.UpdateLod();
    atn::Matrix3x4 matrix;
    matrix = atn::constant::MTX34_IDENTITY;
    atn::Matrix3x4 rotation = atn::EulerMatrix(mRotation);
    matrix.PreMultiply(atn::ScaleMatrix(mScale));
    matrix.PreMultiply(rotation);
    matrix.PreMultiply(atn::EulerMatrix(mRotOffset));
    matrix.SetTranslation(mPosition.x, mPosition.y, mPosition.z);
    model.SetMatrix(matrix);
    if (calcMatrix) {
        model.CalcMatrixStack(0);
    }
}

void GimmickCommon::UpdateMotion(atn::Model* model) {
    mMotionCommand.Update(this);
    model->UpdateMotion(1);
}

void GimmickCommon::DrawModelBase(atn::ModelBase* model) {
    if (mVisible != 0) {
        model->DrawRegister();
        if (Config::instance_->mDrawGimmickName != 0) {
            DrawName();
        }
    }
}

void GimmickCommon::DrawModel(atn::Model* model) {
    DrawModelBase(model);
}

void GimmickCommon::AppendToList(GimmickCommon* gimmick) {
    GimmickCommon* last = this;
    while (last->mNext != 0) {
        last = last->mNext;
    }
    last->mNext = gimmick;
}

void GimmickCommon::RemoveFromList(GimmickCommon* gimmick) {
    GimmickCommon* prev = this;
    while (prev->mNext != 0 && prev->mNext != gimmick) {
        prev = prev->mNext;
    }
    if (prev->mNext != 0) {
        prev->mNext = gimmick->mNext;
        gimmick->mNext = 0;
    }
}

void GimmickCommon::SetMindows(atn::MindowsFolder* parent) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* folder = mFolder.CreateFolder(parent, name);
    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddVector3Radian("rot", &mRotation, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3Radian("rotOffset", &mRotOffset, -(float)M_PI, (float)M_PI, (float)M_PI / 60.0f, 0, 0);
    folder->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    folder->AddBool("isShow", &mVisible, 0, 0);
    folder->AddInt("locData", &mLocData, 0, 99, 1, 0, 0);
    mMotionCommand.SetMindows(folder);
}

void GimmickCommon::SetGimmickState(int state) {
    mState = state;
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

void GimmickCommon::SetLightMap(atn::Texture* lightMap, const atn::LocatorNode* locator) {
    mLightMap = lightMap;
    mLocator = locator;
}

void GimmickCommon::ApplyLightMap(atn::ModelBase* model) {
    if (mLightMap != 0 && mLightMap->IsValid()) {
        if (mLocator == 0 || model->GetName() == 0) {
            return;
        }
        for (int i = 0; i < mLocator->mParamNum; i++) {
            const atn::LocatorInstance& param = mLocator->mParam[i];
            if (param.mText != 0 && strlen(param.mText) != 0) {
                // The first value is the part of the model that has the light map.
                atn::Csv csv(param.mText, strlen(param.mText));
                if (strstr(model->GetName(), csv.GetNextCell()) != 0) {
                    atn::Vector2 offset(-1.0f * param.mLightMapOffset.x / param.mLightMapScale,
                                        1.0f - (param.mLightMapOffset.y + param.mLightMapScale) / param.mLightMapScale);
                    model->SetProjectedTexture(mLightMap, offset, param.mLightMapScale);
                    return;
                }
            }
        }
    }
}

void GimmickCommon::DrawName() {
    if ((atn::RenderManager::instance_->GetCamera().GetPosition() - mPosition).GetSquareLength() < 300.0f * 300.0f) {
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(mPosition);
        if (0.0f < screen.z && screen.z < 1.0f) {
            char text[32];
            char name[32];
            MakeNameKey(name);
            sprintf(text, "%s state:%d\0", name, mState);
            atn::DrawHelper::instance_->DrawFont(screen.x, screen.y - 12.0f, 0.0f, 12.0f, 12.0f, text, 0xFFFFFFFF, true,
                                                 1, 0.0f, false);
        }
    }
}

bool GimmickCommon::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive() && isDisabled == 0) {
        atn::Vector3 difference = mPosition - position;
        if (difference.GetSquareLength() > 20.0f * 20.0f) {
            return false;
        }
        difference.Normalize();
        return difference.Dot(direction) > 0.5f;
    }
    return false;
}

void GimmickCommon::Operate(CharaTask* chara) {}
