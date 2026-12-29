#include "GameSoundControl.h"

#include "BattleTask.h"
#include "Config.h"
#include "EnvSeManager.h"
#include "Event/Manager.h"
#include "GameBgm.h"
#include "GameTask.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/AudioDevice.h"
#include "atn/FadeCapture.h"
#include "atn/FadeColor.h"
#include "atn/SoundManager.h"

GameSoundControl* GameSoundControl::instance_;

GameSoundControl* GameSoundControl::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_10, "", "", 0) GameSoundControl(parent);
    }
    return instance_;
}

GameSoundControl::~GameSoundControl() {
    instance_ = 0;
}

void GameSoundControl::StartBirdViewBgm() {
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattleBgmEnabled() && GameBgm::instance_ != 0) {
        int bgmNo = GameBgm::instance_->GetNumber();
        if (bgmNo <= 0 || bgmNo == 103) {
            GameBgm::instance_->ChangeBgm(101, 1.0f, 0, 1, 0);
        }
    }
}

void GameSoundControl::EndBirdViewBgm() {}

void GameSoundControl::StartBattleBgm() {
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattleBgmEnabled() && GameBgm::instance_ != 0) {
        BattleTask::BattlePower& power = BattleTask::instance_->mBattlePower;
        if (!power.mHasBoss) {
            if (power.mEnemyNum >= 3) {
                if (power.mPlayerPower * 2 <= power.mEnemyPower) {
                    GameBgm::instance_->ChangeBgm(107, 1.0f, 0, 1, 0);
                } else {
                    GameBgm::instance_->ChangeBgm(102, 1.0f, 0, 1, 0);
                }
            } else {
                GameBgm::instance_->ChangeBgm(101, 1.0f, 0, 1, 0);
            }
        } else {
            GameBgm::instance_->ChangeBgm(201, 1.0f, 0, 1, 0);
        }
    }
}

void GameSoundControl::StartBattleEndBgm() {
    if (GameTask::instance_ != 0 && GameTask::instance_->IsBattleBgmEnabled() && GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(103, 1.0f, 0, 1, 0);
    }
}

void GameSoundControl::Execute() {
    UpdateSituationBgm();

    int isSpecialMap = 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map->GetMapType() == MapTask::MAP_TYPE_DUNGEON && map->GetMapId() == db::DUNGEON_STAR_TOWER_3 &&
            map->GetMapSubId() == 1) {
            isSpecialMap = 1;
        }
    }

    int mute = 0;
    GameTask* game = GameTask::instance_;
    if (game != 0) {
        if (game->GetState() == GameTask::STATE_EVENT && Event::Manager::s_Instance != 0 &&
            Event::Manager::s_Instance->GetCurrentSequence() != 0 &&
            Event::Manager::s_Instance->GetCurrentSequence()->GetState() != Event::Sequence::STATE_PLAYING) {
            atn::FadeColor* fadeColor = game->GetFadeColor();
            if (fadeColor->mActive != 0) {
                if ((fadeColor->IsFadeIn() && fadeColor->mTime - fadeColor->mStart <= 0) ||
                    (fadeColor->IsFadeOut() && fadeColor->mTime - fadeColor->mDuration - fadeColor->mStart >= 0)) {
                    mute = 1;
                }
            }
            atn::FadeCapture* fadeCapture = game->GetFadeCapture();
            if (fadeCapture->mActive != 0) {
                if ((fadeCapture->IsFadeIn() && fadeCapture->mTime - fadeCapture->mStart <= 0) ||
                    (fadeCapture->IsFadeOut() &&
                     fadeCapture->mTime - fadeCapture->mDuration - fadeCapture->mStart >= 0)) {
                    mute = 1;
                }
            }
        }
        if (!game->IsQueriedTask() || game->GetNextSceneInfo().mStep != GameTask::NextSceneInfo::STEP_NONE) {
            mute = 1;
        }
        if (Config::instance_->GetKeyInput().IsPadDisable() != 0) {
            atn::FadeColor* fadeColor = GameTask::instance_->GetFadeColor();
            if (fadeColor->mActive != 0 && (fadeColor->mDepth < -1.0f || isSpecialMap != 0)) {
                if ((fadeColor->IsFadeIn() && fadeColor->mTime - fadeColor->mStart <= 0) ||
                    (fadeColor->IsFadeOut() && fadeColor->mTime - fadeColor->mDuration - fadeColor->mStart >= 0)) {
                    mute = 1;
                }
            }
        }
    }

    if (atn::SoundManager::instance_ != 0) {
        if (mute != 0) {
            for (int i = 0; i < 9; i++) {
                switch (i) {
                case atn::SoundManager::CATEGORY_BGM:
                case atn::SoundManager::CATEGORY_ENV:
                case atn::SoundManager::CATEGORY_EVENT_MULTI:
                case atn::SoundManager::CATEGORY_SYSTEM:
                case atn::SoundManager::CATEGORY_GIMMICK:
                    continue;
                }
                atn::SoundManager::instance_->SetCategoryVolume(i, 0.0f, 5);
            }
        } else {
            for (int i = 0; i < 9; i++) {
                switch (i) {
                case atn::SoundManager::CATEGORY_BGM:
                case atn::SoundManager::CATEGORY_ENV:
                case atn::SoundManager::CATEGORY_EVENT_MULTI:
                case atn::SoundManager::CATEGORY_SYSTEM:
                case atn::SoundManager::CATEGORY_GIMMICK:
                    continue;
                }
                atn::SoundManager::instance_->SetCategoryVolume(i, 1.0f, 5);
            }
        }
    }
}

void GameSoundControl::UpdateSituationBgm() {
    if (atn::AudioDevice::instance_ == 0 || atn::SoundManager::instance_ == 0) {
        return;
    }
    if (GameTask::instance_ == 0 || GameBgm::instance_ == 0 || EnvSeManager::instance_ == 0) {
        return;
    }
    if (GameTask::instance_->IsBattle() && GameTask::instance_->IsBattleBgmEnabled() && BattleTask::instance_ != 0) {
        BattleTask::SITUATION_TYPE situation = BattleTask::instance_->mSituation;
        BattleTask::SITUATION_TYPE prevSituation = BattleTask::instance_->mPrevSituation;
        if (situation != prevSituation) {
            switch (situation) {
            case BattleTask::SITUATION_ADVANTAGE:
                GameBgm::instance_->ChangeBgm(108, 1.0f, 0, 1, 0);
                break;
            case BattleTask::SITUATION_DISADVANTAGE:
                GameBgm::instance_->ChangeBgm(107, 1.0f, 0, 1, 0);
                break;
            }
        }
    }
}

void GameSoundControl::fn_803CE070() {}

int GameSoundControl::GetBgmPosition(unsigned int sound) const {
    for (const BgmPosition* it = mBgmPositions.begin(); it != mBgmPositions.end(); ++it) {
        if (it->mSoundId == sound) {
            return it->mPosition;
        }
    }
    return -1;
}

int GameSoundControl::SaveBgmPosition(unsigned int sound, int position) {
    // BUG: a full list does not even update a sound that it has.
    if (mBgmPositions.full()) {
        return 0;
    }
    if (position >= 0) {
        for (BgmPosition* it = mBgmPositions.begin(); it != mBgmPositions.end(); ++it) {
            if (it->mSoundId == sound) {
                it->mPosition = position;
                return 1;
            }
        }
        BgmPosition entry;
        entry.mSoundId = sound;
        entry.mPosition = position;
        mBgmPositions.push_back(entry);
        return 1;
    }
    return 0;
}

unsigned int GameSoundControl::GetSoundHeapSizeDungeon() {
    return 0x2D5000;
}

unsigned int GameSoundControl::GetSoundHeapSizeTown() {
    return 0x2D5000;
}

int IsTownLikeMap(int mapType, int mapId, int mapSubId) {
    int result = 0;
    if (mapType <= 0 || mapId <= 0) {
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
            mapType = GameTask::instance_->GetCurrentMap()->GetMapType();
            mapId = GameTask::instance_->GetCurrentMap()->GetMapId();
            mapSubId = GameTask::instance_->GetCurrentMap()->GetMapSubId();
        } else if (Event::Manager::s_Instance != 0) {
            Event::Sequence* seq = Event::Manager::s_Instance->GetCurrentSequence();
            if (seq != 0) {
                mapType = seq->GetMapInfo().mType;
                mapId = seq->GetMapInfo().mId;
                mapSubId = seq->GetMapInfo().mSub;
            } else {
                return 0;
            }
        }
    }
    if (mapType == MapTask::MAP_TYPE_TOWN) {
        result = 1;
    }
    if (mapType == MapTask::MAP_TYPE_DUNGEON) {
        if (mapId == db::DUNGEON_GURG_SHIP_2) {
            result = 1;
        } else if (mapId == db::DUNGEON_NORTH_GATE_SQUARE && mapSubId == 1) {
            result = 1;
        }
    }
    return result;
}

int IsEnvSeKeptMap(int mapType, int mapId, int mapSubId) {
    int result = 1;
    if (mapType <= 0 || mapId <= 0) {
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
            mapType = GameTask::instance_->GetCurrentMap()->GetMapType();
            mapId = GameTask::instance_->GetCurrentMap()->GetMapId();
            mapSubId = GameTask::instance_->GetCurrentMap()->GetMapSubId();
        } else if (Event::Manager::s_Instance != 0) {
            Event::Sequence* seq = Event::Manager::s_Instance->mSequence;
            if (seq != 0) {
                mapType = seq->GetMapInfo().mType;
                mapId = seq->GetMapInfo().mId;
                mapSubId = seq->GetMapInfo().mSub;
            } else {
                return 1;
            }
        }
    }
    if (mapType == MapTask::MAP_TYPE_TOWN) {
        result = 0;
    }
    if (mapType == MapTask::MAP_TYPE_DUNGEON) {
        switch (mapId) {
        case db::DUNGEON_CASTLE_BALL:
        case db::DUNGEON_CLIFF_ROAD:
        case db::DUNGEON_MANSION:
        case db::DUNGEON_HARBOR:
        case db::DUNGEON_CASTLE_4:
        case db::DUNGEON_CASTLE_BOMBARDMENT:
            break;
        case db::DUNGEON_LAST:
            if (mapSubId < 9 || mapSubId > 12) {
                result = 0;
            }
            break;
        case db::DUNGEON_CASTLE_2:
        case db::DUNGEON_CASTLE_ESCAPE:
        case db::DUNGEON_CASTLE_INFILTRATION:
        case db::DUNGEON_CASTLE_MOVING:
        case db::DUNGEON_CASTLE_VICTORY:
        case db::DUNGEON_CASTLE_BEFORE_WEDDING:
        case db::DUNGEON_CASTLE_TO_WATCHTOWER:
        case db::DUNGEON_CASTLE_BEFORE_GUARD:
        case db::DUNGEON_CASTLE_14_TEMP:
        case db::DUNGEON_QUARK_GRAVE:
            if (mapSubId != 9) {
                result = 0;
            }
            break;
        default:
            result = 0;
            break;
        }
    }
    return result;
}
