#include "GimmickMotionCommand.h"

#include "BattleTask.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "GimmickStateCommand.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SoundStreamLimit.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderConfig.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"
#include "db/MotionTable.h"
#include "db/Skill.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "std/basic_string.h"
#include "std/vector.h"

// Words of the column that sets MotcmdData::mType.
static const char* const sTypeNames[] = {
    "EFF_PLAY", "EFP_PLAY", "EFP_LOOP", "SE_PLAY", "SE_LOOP", "CAM_SHAKE", "EXPLODE", 0};

// The name is descriptive: index of a type, -1 if there is none.
int FindCommandType(const char* name) {  // 0x803EF590
    for (int i = 0; sTypeNames[i] != 0; i++) {
        if (strcmp(name, sTypeNames[i]) == 0) {
            return i;
        }
    }
    return -1;
}

GimmickMotionCommand::GimmickMotionCommand() : mMotionNo(-1), mEnabled(1), mSeEnabled(1) {
}

GimmickMotionCommand::~GimmickMotionCommand() {
    Stop(0);
}

void GimmickMotionCommand::ParseFile(const char* data, unsigned int size) {
    atn::CsvTab csv(data, size);
    std::vector<std::string> names;
    std::vector<MotcmdData> commands;
    int nameNum, efpNum, effNum;
    nameNum = efpNum = effNum = 0;
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strncmp(cell, "MOTCMD", 6) == 0) {
            MotcmdData command;
            command.mMotionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
            command.mFrame = atoi(csv.GetNextCell());
            command.mType = FindCommandType(csv.GetNextCell());
            if (command.mType == TYPE_EFF_PLAY) {
                effNum++;
            } else if (command.mType == TYPE_EFP_PLAY || command.mType == TYPE_EFP_LOOP) {
                efpNum++;
            } else if (command.mType == TYPE_SE_PLAY || command.mType == TYPE_SE_LOOP ||
                       command.mType == TYPE_EXPLODE) {
                nameNum++;
            }
            command.mIndex = commands.size();
            names.push_back(std::string(csv.GetNextCell()));
            command.mOffset.x = atn::atof(csv.GetNextCell());
            command.mOffset.y = atn::atof(csv.GetNextCell());
            command.mOffset.z = atn::atof(csv.GetNextCell());
            command.mScale = atn::atof(csv.GetNextCell());
            command.mNodeCrc = atn::crc32(csv.GetNextCell());
            commands.push_back(command);
        } else if (strcmp(cell, "IF") == 0) {
            // The rows up to ELSE or ENDIF are only for one map.
            int mapType;
            int mapId;
            int mapSubId;
            if (db::GetMapIdFromName(csv.GetNextCell(), mapType, mapId, mapSubId) && GameTask::Order() != 0 &&
                GameTask::Order()->GetCurrentMap() != 0) {
                MapTask* map = GameTask::Order()->GetCurrentMap();
                if (mapType != map->GetMapType() || mapId != map->GetMapId() || mapSubId != map->GetMapSubId()) {
                    while (csv.NextLine()) {
                        cell = csv.GetNextCell();
                        if (cell[0] != ';' && (strcmp(cell, "ENDIF") == 0 || strcmp(cell, "ELSE") == 0)) {
                            break;
                        }
                    }
                }
            }
        } else if (strcmp(cell, "ELSE") == 0) {
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] != ';' && strcmp(cell, "ENDIF") == 0) {
                    break;
                }
            }
        }
    } while (csv.NextLine());

    mCommands.Create(commands.size(), MEMORY_TAG_3, "MotionCommand");
    mEffs.Create(effNum, MEMORY_TAG_3, "MotionCommand");
    mEfps.Create(efpNum, MEMORY_TAG_3, "MotionCommand");
    mSounds.Create(nameNum, MEMORY_TAG_3, "MotionCommand");
    mNames.Create(nameNum, MEMORY_TAG_3, "MotionCommand");
    int nameNo, efpNo, effNo, no;
    nameNo = efpNo = effNo = no = 0;
    for (std::vector<MotcmdData>::iterator it = commands.begin(); it != commands.end(); it++) {
        if (it->mType == TYPE_EFF_PLAY) {
            mEffs[effNo].LoadRequest(names[it->mIndex].c_str());
            it->mIndex = effNo;
            effNo++;
        } else if (it->mType == TYPE_EFP_PLAY || it->mType == TYPE_EFP_LOOP) {
            mEfps[efpNo].LoadRequest(names[it->mIndex].c_str());
            it->mIndex = efpNo;
            efpNo++;
        } else if (it->mType == TYPE_SE_PLAY || it->mType == TYPE_SE_LOOP || it->mType == TYPE_EXPLODE) {
            mNames[nameNo] = names[it->mIndex].c_str();
            it->mIndex = nameNo;
            nameNo++;
        }
        mCommands[no] = *it;
        no++;
    }
}

int GimmickMotionCommand::IsLoading() {
    for (unsigned int i = 0; i < mEffs.size(); i++) {
        if (mEffs[i].IsLoading()) {
            return 1;
        }
    }
    for (unsigned int i = 0; i < mEfps.size(); i++) {
        if (mEfps[i].IsLoading()) {
            return 1;
        }
    }
    return 0;
}

void GimmickMotionCommand::Update(GimmickCommon* gimmick) {
    if (gimmick == 0 || gimmick->GetCurrentModel() == 0) {
        return;
    }
    if (mEnabled == 0) {
        Stop(1);
        return;
    }
    atn::Model* model = gimmick->GetCurrentModel();
    int motionNo = model->GetMotionNo(0);
    float frame = model->GetMotionFrame(0);
    float endFrame = model->GetMotionEndFrame(0);
    float step = model->GetMotionSpeed(0);
    step *= atn::RenderConfig::instance_->GetFrameStep();
    bool isLoop = model->IsMotionLoop(0);
    if (step <= 0.0f) {
        return;
    }
    if (mMotionNo != motionNo) {
        Stop(0);
        mMotionNo = motionNo;
    }
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        MotcmdData& command = mCommands[i];
        if (command.mMotionNo != motionNo) {
            continue;
        }
        // Is the frame reached now, also after the end of a loop.
        if (fabsf(command.mFrame - frame) < FLT_EPSILON ||
            (frame < command.mFrame && frame + step > command.mFrame && (!isLoop || frame + step < endFrame)) ||
            (frame >= 0.0f && frame - step < 0.0f &&
             (endFrame + (frame - step) < command.mFrame || command.mFrame < frame))) {
            switch (command.mType) {
            case TYPE_EFF_PLAY: {
                const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                if (matrix != 0) {
                    atn::eff::nbEffGroup(this, motionNo);
                    atn::EffectManager::GetInstance()->PlayEx(&mEffs[command.mIndex], -1, 5, matrix, &command.mOffset,
                                                              0, command.mScale, 0, 0, -1, 1);
                } else {
                    atn::Vector3 position = gimmick->GetPosition() + command.mOffset;
                    atn::Vector3 rotation = gimmick->mRotation;
                    atn::eff::nbEffGroup(this, motionNo);
                    atn::EffectManager::GetInstance()->PlayEx(&mEffs[command.mIndex], -1, 0, 0, &position, &rotation,
                                                          command.mScale, 0, 0, -1, 1);
                }
                command.mPlayed = 1;
                break;
            }
            case TYPE_EFP_PLAY:
            case TYPE_EFP_LOOP:
                if (command.mType == TYPE_EFP_PLAY || command.mPlayed == 0) {
                    atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
                    if (command.mType == TYPE_EFP_LOOP) {
                        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                    }
                    atn::eff::nbEffGroup(this, motionNo);
                    atn::EffectManager::instance_->PlayEfp(mEfps[command.mIndex], model, command.mOffset, rotation,
                                                           command.mScale);
                    if (command.mType == TYPE_EFP_LOOP) {
                        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
                    }
                    command.mPlayed = 1;
                }
                break;
            case TYPE_SE_PLAY:
            case TYPE_SE_LOOP:
                if (mSeEnabled != 0 && atn::SoundManager::instance_ != 0 &&
                    (command.mType == TYPE_SE_PLAY || command.mPlayed == 0)) {
                    atn::Vector3 position = command.mOffset;
                    position.Transform(atn::RotMatrixY(gimmick->mRotation.y));
                    const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                    if (matrix != 0) {
                        position += matrix->GetTranslation();
                    } else {
                        position += gimmick->GetPosition();
                    }
                    if (CanPlaySound(mNames[command.mIndex].c_str(), atn::SoundManager::CATEGORY_GIMMICK, 0) != 0) {
                        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_GIMMICK;
                        atn::SoundHandle handle =
                            atn::SE::Play(mNames[command.mIndex].c_str(), position, command.mScale, 0, -1);
                        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
                        if (command.mType == TYPE_SE_LOOP) {
                            mSounds[command.mIndex] = handle;
                        }
                    }
                    command.mPlayed = 1;
                }
                break;
            case TYPE_CAM_SHAKE:
                if (GameTask::instance_ != 0 && PlayerManager::instance_ != 0) {
                    atn::Vector3 position = command.mOffset;
                    position.Transform(atn::RotMatrixY(gimmick->mRotation.y));
                    const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                    if (matrix != 0) {
                        position += matrix->GetTranslation();
                    } else {
                        position += gimmick->GetPosition();
                    }
                    atn::Vector3 playerPosition = PlayerManager::instance_->GetCharaTop()->GetPosition();
                    int shakeFrame = command.mOffset.z;
                    float distance = (position - playerPosition).GetLength();
                    // Weaker the farther the player is away.
                    float rate = command.mScale > 0.0f ? 1.0f - MIN(MAX(distance / command.mScale, 0.0f), 1.0f) : 1.0f;
                    if (rate > 0.0f) {
                        GameTask::instance_->SetShake(shakeFrame, command.mOffset.x * rate, command.mOffset.y * rate);
                    }
                    command.mPlayed = 1;
                }
                break;
            case TYPE_EXPLODE: {
                atn::Vector3 position = command.mOffset;
                position.Transform(atn::RotMatrixY(gimmick->mRotation.y));
                const atn::Matrix3x4* matrix = model->GetNodeMatrixByCrc(command.mNodeCrc);
                if (matrix != 0) {
                    position += matrix->GetTranslation();
                } else {
                    position += gimmick->GetPosition();
                }
                int skillId = atoi(mNames[command.mIndex].c_str());
                BattleTask* battle = BattleTask::instance_;
                if (battle != 0 && skillId > 0) {
                    battle->Explode(0, db::GetSkill(skillId), battle->GetHitId(), position, gimmick->mRotation,
                                    command.mScale, 0, 30, -1, -1, 1.0f);
                }
                command.mPlayed = 1;
                break;
            }
            }
        }
    }
}

// Stops the effects and the sounds, at once or faded out.
void GimmickMotionCommand::Stop(int atOnce) {
    if (atOnce) {
        if (mEffs.size() != 0 || mEfps.size() != 0) {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, mMotionNo, 0);
            }
        }
        for (unsigned int i = 0; i < mSounds.size(); i++) {
            mSounds[i].Stop(0, 0);
        }
    } else {
        if (mEffs.size() != 0 || mEfps.size() != 0) {
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->GroupClear(this, mMotionNo, 1);
            }
        }
        for (unsigned int i = 0; i < mSounds.size(); i++) {
            mSounds[i].Stop(15, 0);
        }
    }
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        mCommands[i].mPlayed = 0;
    }
    mMotionNo = -1;
}

void GimmickMotionCommand::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = parent->AddFolder("Motcmd");
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        MotcmdData& command = mCommands[i];
        char name[256];
        sprintf(name, "%s %s\0", GetGimmickMotionName(command.mMotionNo), sTypeNames[command.mType]);
        atn::MindowsFolder* commandFolder = folder->AddFolder(name);
        commandFolder->AddInt("Frame", &command.mFrame, 0, 9999, 1, 0, 0);
        commandFolder->AddVector3("Offset", &command.mOffset, -9999.0f, 9999.0f, 1.0f, 0, 0);
        commandFolder->AddFloat("Scale", &command.mScale, 0.0f, 9999.0f, 0.5f, 0, 0);
    }
}

inline GimmickStateCommand::GimmickStateCommand(GimmickCommon* gimmick)
    : atn::Task(gimmick), mGimmick(gimmick), mState(0), mEnabled(1), mSeEnabled(1), mForceFrame(0) {
}

GimmickStateCommand* GimmickStateCommand::SetTask(GimmickCommon* gimmick) {
    if (gimmick != 0) {
        return new (MEMORY_TAG_12, "", "", 0) GimmickStateCommand(gimmick);
    }
    return 0;
}

GimmickStateCommand::~GimmickStateCommand() {
    StopSounds(0);
}

void GimmickStateCommand::Execute() {
    if (mForceFrame > 0) {
        mForceFrame--;
        mState = mGimmick->GetState();
    } else {
        int oldState = mState;
        int state = mGimmick->GetState();
        if (oldState != state) {
            StopSounds(0);
            GimmickManager* manager = GimmickManager::Order();
            for (unsigned int i = 0; i < manager->GetSeTable().size(); i++) {
                const gmk::SeTable& table = manager->GetSeTable()[i];
                if (table.mGimmickId == mGimmick->GetId() && table.mState == state &&
                    (table.mOldState == 0 || table.mOldState == oldState) && !mCommands.full()) {
                    Command command;
                    command.mSeTable = &table;
                    mCommands.push_back(command);
                }
            }
            mState = state;
        }
    }
    if (mEnabled == 0) {
        StopSounds(1);
        return;
    }
    for (Command* command = mCommands.begin(); command != mCommands.end(); ++command) {
        if (command->mPlayed != 0) {
            continue;
        }
        if (command->mSeTable != 0 && command->mSeTable->mState != mState) {
            continue;
        }
        const gmk::SeTable* table = command->mSeTable;
        if (mSeEnabled != 0 && atn::SoundManager::instance_ != 0 && table != 0 && table->mFrame <= command->mFrame) {
            atn::SoundHandle handle;
            if (CanPlaySound(table->mName.c_str(), atn::SoundManager::CATEGORY_GIMMICK, 0) != 0) {
                // The sound of the last state goes on.
                for (Command* other = mCommands.begin(); other != mCommands.end(); ++other) {
                    if (command != other &&
                        (other->mSeTable->mFlags & gmk::SeTable::FLAG_KEEP) == gmk::SeTable::FLAG_KEEP) {
                        handle = other->mSound;
                        other->mSound.Release();
                        break;
                    }
                }
                if (handle.GetCore() == 0) {
                    for (Command* other = mCommands.begin(); other != mCommands.end(); ++other) {
                        if ((other->mSeTable->mFlags & gmk::SeTable::FLAG_LOOP) == gmk::SeTable::FLAG_LOOP) {
                            other->mSound.Stop(15, 0);
                        }
                    }
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_GIMMICK;
                    if ((table->mFlags & gmk::SeTable::FLAG_2D) != gmk::SeTable::FLAG_2D) {
                        atn::Vector3 position = table->mOffset;
                        position.Transform(atn::RotMatrixY(mGimmick->mRotation.y));
                        const atn::Matrix3x4* matrix = 0;
                        if (mGimmick->GetCurrentModel() != 0) {
                            matrix = mGimmick->GetCurrentModel()->GetNodeMatrixByCrc(table->mNodeCrc);
                        }
                        if (matrix != 0) {
                            position += matrix->GetTranslation();
                        } else {
                            position += mGimmick->GetPosition();
                        }
                        handle = atn::SE::Play(table->mName.c_str(), position, table->mVolume, 0, -1);
                        if (table->mDistance != 0) {
                            handle.SetSoundRange(table->mDistance, 1);
                        }
                    } else {
                        handle = atn::SE::Play(table->mName.c_str(), table->mVolume, 0, -1);
                    }
                }
                if ((table->mFlags & gmk::SeTable::FLAG_FADE_IN) == gmk::SeTable::FLAG_FADE_IN) {
                    handle.FadeIn(30);
                }
                if ((table->mFlags & gmk::SeTable::FLAG_PITCH_UP) == gmk::SeTable::FLAG_PITCH_UP) {
                    handle.SetPitch(2.0f, 240);
                }
                if ((table->mFlags & gmk::SeTable::FLAG_PITCH_DOWN) == gmk::SeTable::FLAG_PITCH_DOWN) {
                    handle.SetPitch(0.5f, 240);
                }
                atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
            }
            if ((table->mFlags & gmk::SeTable::FLAG_LOOP) == gmk::SeTable::FLAG_LOOP) {
                command->mSound = handle;
            }
            command->mPlayed = 1;
        }
        command->mFrame++;
    }
}

// Stops the sounds, at once or faded out except those that go on in the next state.
void GimmickStateCommand::StopSounds(int atOnce) {
    if (atOnce) {
        for (Command* command = mCommands.begin(); command != mCommands.end(); ++command) {
            command->mSound.Stop(0, 0);
        }
        mCommands.clear();
    } else {
        Command* command = mCommands.begin();
        while (command != mCommands.end()) {
            if ((command->mSeTable->mFlags & gmk::SeTable::FLAG_KEEP) != gmk::SeTable::FLAG_KEEP ||
                command->mSound.GetCore() == 0) {
                command->mSound.Stop(15, 0);
                mCommands.erase(command);
                // Balances the references that the copies have added.
                for (Command* other = command; other != mCommands.end(); ++other) {
                    if (other->mSound.GetCore() != 0) {
                        other->mSound.GetCore()->mRefCount--;
                    }
                }
            } else {
                ++command;
            }
        }
    }
    mState = 0;
}
