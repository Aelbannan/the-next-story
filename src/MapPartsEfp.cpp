#include "MapPartsEfp.h"

#include <macros.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/EffectManager.h"

MapPartsEfp* MapPartsEfp::SetTask(atn::Task* parent, int type, atn::CsvTab& csv) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) MapPartsEfp(parent, type, csv);
    }
    return 0;
}

MapPartsEfp::MapPartsEfp(atn::Task* parent, int type, atn::CsvTab& csv)
    : MapPartsBase(parent, type), mModel(0), mPlayMode(PLAY_MODE_ONCE), mRandomRange(0), mPlayed(0) {
    mEfp.LoadRequest(csv.GetNextCell());
    const char* mode = csv.GetNextCell();
    if (strcmp(mode, "ONCE") == 0) {
        mPlayMode = PLAY_MODE_ONCE;
    } else if (strcmp(mode, "RANDOM") == 0) {
        mPlayMode = PLAY_MODE_RANDOM;
        mRandomRange = MAX(1, atoi(csv.GetNextCell()));
    } else if (strcmp(mode, "LOOP") == 0) {
        mPlayMode = PLAY_MODE_LOOP;
    }
}

MapPartsEfp::~MapPartsEfp() {}

bool MapPartsEfp::Query() {
    return !mEfp.IsLoading();
}

void MapPartsEfp::Execute() {
    switch (mPlayMode) {
    case PLAY_MODE_ONCE:
        if (mPlayed != 0) {
            return;
        }
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
        atn::EffectManager::instance_->PlayEfp(mEfp, mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mPlayed = 1;
        break;
    case PLAY_MODE_RANDOM:
        if (rand() % mRandomRange != 0) {
            return;
        }
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEfp, mModel, 1.0f);
        break;
    case PLAY_MODE_LOOP:
        if (atn::EffectManager::instance_->GroupCheck(this, 0) != 0) {
            return;
        }
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEfp, mModel, 1.0f);
        break;
    default:
        break;
    }
}

void MapPartsEfp::Draw() {}
