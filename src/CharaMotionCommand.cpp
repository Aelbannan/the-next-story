#include "CharaMotionCommand.h"

#include "Arms.h"
#include "CharaTask.h"
#include "ColliAttrManager.h"
#include "GameTask.h"
#include "MapTask.h"
#include "MotionId.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/MotionCommandCommon.h"
#include "db/MotionTable.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "std/basic_string.h"
#include "std/vector.h"

// Words of the columns that set mType and mPlace.
static const char* const sTypeNames[] = {"EFF_ATR", "EFF", "EFP", "EFP_LOOP", "SE_ATR", "SE", "SE_LOOP", "SHAKE"};
static const char* const sPlaceNames[] = {"ALL", "TOWN", "DUNGEON"};

static const unsigned int sLeftFootCrc = atn::crc32("leftfoot");
static const unsigned int sRightFootCrc = atn::crc32("rightfoot");
static const unsigned int sWeaponCrcs[] = {atn::crc32("$weapon")};

// The name is descriptive: index of a name, -1 if there is none.
int FindNameIndex(const char* name, const char* const* names, int num) {  // 0x8011FF78
    for (int i = 0; i < num; i++) {
        if (strcmp(name, names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

namespace atn {

void ReadMotionCommands(MotionCommandData* sub, char* buffer, unsigned int size) {
    Csv csv(buffer, size);
    int no;
    const char* name;
    int num = 0;
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == ';') {
            continue;
        }
        if (csv.GetNextCell()[0] == '\0') {
            continue;
        }
        num++;
    }
    sub->mCommands.resize(num);

    std::vector<std::string> effNames;
    std::vector<std::string> efpNames;
    std::vector<std::string> seNames;
    csv.SetData(buffer, size);
    no = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        int byMotion = ::atoi(cell);
        name = csv.GetNextCell();
        if (name[0] == '\0') {
            continue;
        }
        MotionCommandData::Command& command = sub->mCommands[no++];
        command.mByMotion = byMotion;
        command.mNameCrc = crc32(name);
        command.mFrame = ::atoi(csv.GetNextCell());
        command.mType = FindNameIndex(csv.GetNextCell(), sTypeNames, 8);
        command.mPlace = FindNameIndex(csv.GetNextCell(), sPlaceNames, 3);
        const char* fileName = csv.GetNextCell();
        switch (command.mType) {
        case MotionCommandData::TYPE_EFF:
            command.mIndex = effNames.size();
            effNames.push_back(std::string(fileName));
            break;
        case MotionCommandData::TYPE_EFP:
        case MotionCommandData::TYPE_EFP_LOOP:
            command.mIndex = efpNames.size();
            efpNames.push_back(std::string(fileName));
            break;
        case MotionCommandData::TYPE_EFF_ATR:
        case MotionCommandData::TYPE_SE_ATR:
        case MotionCommandData::TYPE_SE:
        case MotionCommandData::TYPE_SE_LOOP:
            command.mIndex = seNames.size();
            seNames.push_back(std::string(fileName));
            break;
        case MotionCommandData::TYPE_SHAKE:
            command.mIndex = 0;
            break;
        default:
            command.mIndex = -1;
            break;
        }
        command.mOffset.x = atn::atof(csv.GetNextCell());
        command.mOffset.y = atn::atof(csv.GetNextCell());
        command.mOffset.z = atn::atof(csv.GetNextCell());
        command.mScale = atn::atof(csv.GetNextCell());
        command.mUseNode = ::atoi(csv.GetNextCell());
        command.mNodeCrc = crc32(csv.GetNextCell());
        command.mArgument = atn::atoi(csv.GetNextCell());
    }

    if (!effNames.empty()) {
        sub->mEffs.resize(effNames.size());
        for (unsigned int i = 0; i < effNames.size(); i++) {
            sub->mEffs[i].LoadRequest(effNames[i].c_str());
        }
    }
    if (!efpNames.empty()) {
        sub->mEfps.resize(efpNames.size());
        for (unsigned int i = 0; i < efpNames.size(); i++) {
            sub->mEfps[i].LoadRequest(efpNames[i].c_str());
        }
    }
    if (!seNames.empty()) {
        sub->mSeNames.resize(seNames.size());
        for (unsigned int i = 0; i < seNames.size(); i++) {
            sub->mSeNames[i] = seNames[i].c_str();
        }
    }
}

}  // namespace atn

CharaMotionCommand::CharaMotionCommand()
    : mOwner(0), mUnk0C(0), mEnabled(1), mSeEnabled(1), mHasCommands(1), mData(0), mLoopEfp(0), mLoopSoundMtx(0),
      mMotionCrc(0) {}

CharaMotionCommand::~CharaMotionCommand() {
}

void CharaMotionCommand::LoadRequest(const char* name) {
    mFile.LoadRequest(name);
}

int CharaMotionCommand::IsLoading() {
    if (!mFile.IsLoading()) {
        mData = mFile.GetData();
        return 0;
    }
    return 1;
}

void CharaMotionCommand::SetOwner(CharaTask* owner) {
    mOwner = owner;
}

void CharaMotionCommand::Update() {
    if (!mEnabled) {
        return;
    }
    const atn::Model* model = mOwner->GetModel();
    int setNum = model->GetActiveSetNum();
    mMotionSetNo = 0;
    if (setNum > 1) {
        float weight = 0.0f;
        for (int i = 0; i < setNum; i++) {
            if (model->GetMotionWeight(i) > weight) {
                weight = model->GetMotionWeight(i);
                mMotionSetNo = i;
            }
        }
    }
    int motionNo = model->GetMotionNo(mMotionSetNo);
    if (motionNo != mMotionNo) {
        StopLoop(0);
        mMotionNo = motionNo;
    }
    if (mOwner->IsPlayer() && atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mRefuseSilent = 0;
    }
    const atn::Motion* motion = model->mMotionSets[mMotionSetNo].mMotion;
    if (motion != 0) {
        unsigned int crc = motion->mHandle.GetNameCrc();
        if (mMotionCrc != crc || mMotionNo == MOTION_ID::CH_IMN10_03 || mHasCommands) {
            int found = 0;
            int played = ExecCommands(mData, &found);
            if (db::MotionCommandCommon::instance_ != 0 && played == 0) {
                ExecCommands(db::MotionCommandCommon::instance_->GetData(), &found);
            }
            mMotionCrc = crc;
            mHasCommands = found != 0;
        }
    }
    if (mOwner->IsPlayer() && atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mRefuseSilent = 1;
    }
    if (mLoopSound.GetCore() != 0 && mLoopSoundMtx != 0) {
        mLoopSound.SetPosition(mLoopSoundMtx->GetTranslation());
    }
}

// Number of the weapon that a node name stands for, -1 if it is a node of the character. The name is descriptive.
static inline int GetWeaponNo(unsigned int nodeCrc) {
    for (unsigned int i = 0; i < sizeof(sWeaponCrcs) / sizeof(sWeaponCrcs[0]); i++) {
        if (nodeCrc == sWeaponCrcs[i]) {
            return i;
        }
    }
    return -1;
}

int CharaMotionCommand::ExecCommands(const atn::MotionCommandData* data, int* found) {
    if (data == 0 || data->mCommands.empty()) {
        return 0;
    }
    atn::Model* model = mOwner->GetModel();
    if (model->mMotionSets[mMotionSetNo].mMotion == 0) {
        return 0;
    }
    unsigned int fileCrc = model->mMotionSets[mMotionSetNo].mMotion->mHandle.GetNameCrc();
    unsigned int motionCrc = atn::crc32(db::GetMotionNameFromMotionId(mMotionNo));
    float frame = model->GetMotionFrame(mMotionSetNo);
    float endFrame = model->GetMotionEndFrame(mMotionSetNo);
    float step = model->GetMotionSpeed(mMotionSetNo) * atn::RenderConfig::instance_->GetFrameStep();
    bool isLoop = model->IsMotionLoop(mMotionSetNo);
    int motionNo = mMotionNo;
    if (motionNo == MOTION_ID::CH_IMN10_03) {
        // Only this motion is followed while it runs backwards.
        if (step < 0.0f) {
            step = fabsf(step);
            frame -= step;
        }
        if (step <= 0.0001f) {
            return 0;
        }
    } else if (step <= 0.0f) {
        return 0;
    }

    int place = atn::MotionCommandData::PLACE_ALL;
    int isMysticForest = 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        switch (map->GetMapType()) {
        case MapTask::MAP_TYPE_TOWN:
            place = atn::MotionCommandData::PLACE_TOWN;
            break;
        case MapTask::MAP_TYPE_DUNGEON:
        case MapTask::MAP_TYPE_MP_COOP:
        case MapTask::MAP_TYPE_MP_PVP:
            place = atn::MotionCommandData::PLACE_DUNGEON;
            if (map->GetMapId() == db::DUNGEON_MYSTIC_FOREST) {
                isMysticForest = 1;
            }
            break;
        }
    }

    int played = 0;
    for (unsigned int i = 0; i < data->mCommands.size(); i++) {
        const atn::MotionCommandData::Command& command = data->mCommands[i];
        if (command.mByMotion == 0) {
            if (fileCrc != command.mNameCrc) {
                continue;
            }
        } else if (motionCrc != command.mNameCrc) {
            continue;
        }
        *found = 1;
        if (command.mPlace != atn::MotionCommandData::PLACE_ALL && place != atn::MotionCommandData::PLACE_ALL &&
            command.mPlace != place) {
            continue;
        }
        // Is the frame reached now, also after the end of a loop.
        if (fabsf(frame - command.mFrame) < FLT_EPSILON ||
            (frame < command.mFrame && frame + step > command.mFrame && (!isLoop || frame + step < endFrame)) ||
            (frame >= 0.0f && frame - step < 0.0f &&
             (endFrame + (frame - step) < command.mFrame || command.mFrame < frame))) {
            switch (command.mType) {
            case atn::MotionCommandData::TYPE_EFF_ATR:
                ColliAttrManager::instance_->PlayEffByName(data->mSeNames[command.mIndex].c_str(), mOwner,
                                                           command.mUseNode, command.mNodeCrc, command.mOffset);
                played = 1;
                break;
            case atn::MotionCommandData::TYPE_EFF:
                atn::eff::nbEffGroup(this, mMotionNo);
                if (command.mUseNode != 0) {
                    const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                    if (matrix != 0) {
                        atn::EffectManager::GetInstance()->PlayEx(&data->mEffs[command.mIndex], -1, 5, matrix,
                                                                  &command.mOffset, 0, command.mScale, 0, 0, -1, 1);
                    }
                } else {
                    atn::Vector3 position = mOwner->GetPosition() + command.mOffset;
                    atn::Vector3 rotation = mOwner->GetRotation();
                    atn::EffectManager::GetInstance()->PlayEx(&data->mEffs[command.mIndex], -1, 0, 0, &position,
                                                              &rotation, command.mScale, 0, 0, -1, 1);
                }
                played = 1;
                break;
            case atn::MotionCommandData::TYPE_EFP:
            case atn::MotionCommandData::TYPE_EFP_LOOP:
                if (command.mType == atn::MotionCommandData::TYPE_EFP_LOOP && mLoopEfp != 0) {
                    break;
                }
                if (command.mType == atn::MotionCommandData::TYPE_EFP_LOOP) {
                    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
                }
                if ((command.mArgument & atn::MotionCommandData::ARGUMENT_FADE_NEAR) ==
                    atn::MotionCommandData::ARGUMENT_FADE_NEAR) {
                    atn::EffectManager::instance_->SetFadeNear(1);
                } else if ((command.mArgument & atn::MotionCommandData::ARGUMENT_FADE_NEAR_FAR) ==
                           atn::MotionCommandData::ARGUMENT_FADE_NEAR_FAR) {
                    atn::EffectManager::instance_->SetFadeNear(1);
                    atn::EffectManager::instance_->mDirector.mFadeFar = 1;
                }
                atn::eff::nbEffGroup(&data->mEfps[command.mIndex], mMotionNo);
                if (command.mUseNode != 0) {
                    atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
                    const atn::ModelBase* target;
                    if (GetWeaponNo(command.mNodeCrc) == 0) {
                        target = mOwner->GetMainArms() != 0 ? mOwner->GetMainArms()->GetModelBase() : 0;
                    } else {
                        target = mOwner->GetModel();
                    }
                    if (target != 0) {
                        atn::EffectManager::instance_->PlayEfp(data->mEfps[command.mIndex], target, command.mOffset,
                                                               rotation, command.mScale);
                    }
                } else {
                    atn::Vector3 position =
                        mOwner->GetPosition() + command.mOffset * atn::RotMatrixY(mOwner->GetRotation().y);
                    atn::Vector3 rotation = mOwner->GetRotation();
                    atn::EffectManager::instance_->PlayEfp(data->mEfps[command.mIndex], position, rotation,
                                                           command.mScale);
                }
                if ((command.mArgument & atn::MotionCommandData::ARGUMENT_FADE_NEAR) ==
                    atn::MotionCommandData::ARGUMENT_FADE_NEAR) {
                    atn::EffectManager::instance_->SetFadeNear(0);
                } else if ((command.mArgument & atn::MotionCommandData::ARGUMENT_FADE_NEAR_FAR) ==
                           atn::MotionCommandData::ARGUMENT_FADE_NEAR_FAR) {
                    atn::EffectManager::instance_->SetFadeNear(0);
                    atn::EffectManager::instance_->mDirector.mFadeFar = 0;
                }
                if (command.mType == atn::MotionCommandData::TYPE_EFP_LOOP) {
                    atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
                    mLoopEfp = &data->mEfps[command.mIndex];
                }
                played = 1;
                break;
            case atn::MotionCommandData::TYPE_SE_ATR:
                if (mSeEnabled) {
                    float volume = 1.0f;
                    if (mOwner->GetCtrlMode() != CharaTask::CONTROL_MODE_EVENT) {
                        if (mOwner->IsNpc()) {
                            volume = 0.0f;
                        } else if (mOwner->IsFriend() ||
                                   (mOwner->IsEnemy() && mOwner->IsBoss() != 1)) {
                            volume = 0.7f;
                        }
                    }
                    volume *= command.mScale;
                    if (volume > 0.1f && step <= 5.0f) {
                        int side = 1;
                        if (command.mNodeCrc == sRightFootCrc) {
                            side = 2;
                        }
                        ColliAttrManager::instance_->PlaySe(data->mSeNames[command.mIndex].c_str(), mOwner,
                                                            command.mUseNode, command.mNodeCrc, command.mOffset, side,
                                                            volume);
                    }
                }
                played = 1;
                break;
            case atn::MotionCommandData::TYPE_SE:
            case atn::MotionCommandData::TYPE_SE_LOOP:
                if (mSeEnabled &&
                    (command.mType != atn::MotionCommandData::TYPE_SE_LOOP || mLoopSound.GetCore() == 0)) {
                    const atn::Matrix3x4* matrix = 0;
                    atn::SoundHandle handle;
                    if (step <= 5.0f) {
                        const char* name = data->mSeNames[command.mIndex].c_str();
                        if (isMysticForest && MOTION_ID::CH_IMN10_00 <= mMotionNo &&
                            mMotionNo <= MOTION_ID::CH_IMN10_05) {
                            if (strncmp(name, "SE_ATTR100_L", 12) == 0) {
                                name = "SE_ATTR102_L";
                            } else if (strncmp(name, "SE_ATTR100_R", 12) == 0) {
                                name = "SE_ATTR102_R";
                            }
                        }
                        if (command.mUseNode != 0) {
                            matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                            if (matrix != 0) {
                                handle = atn::SE::Play(name, matrix->GetTranslation(), command.mScale, 0, -1);
                            }
                        } else {
                            atn::Vector3 offset = command.mOffset * atn::RotMatrixY(mOwner->GetRotation().y);
                            handle = atn::SE::Play(name, mOwner->GetPosition() + offset, command.mScale, 0, -1);
                        }
                    }
                    if (command.mArgument != 0) {
                        handle.SetSoundRange(command.mArgument, 1);
                    }
                    if (command.mType == atn::MotionCommandData::TYPE_SE_LOOP) {
                        mLoopSound = handle;
                        mLoopSoundMtx = matrix;
                    }
                    played = 1;
                }
                break;
            case atn::MotionCommandData::TYPE_SHAKE:
                if (GameTask::instance_ != 0) {
                    GameTask::instance_->SetShake(command.mOffset.z, command.mOffset.x, command.mOffset.y);
                }
                played = 1;
                break;
            }
        }
    }
    return played;
}

void CharaMotionCommand::StopLoop(int atOnce) {
    if (mLoopEfp != 0) {
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(mLoopEfp, mMotionNo, atOnce == 0);
        }
        mLoopEfp = 0;
    }
    if (mLoopSound.GetCore() != 0) {
        mLoopSound.Stop(atOnce ? 0 : 15, 0);
        mLoopSoundMtx = 0;
    }
}
