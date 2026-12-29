#include "gmk/Coffin.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Database.h"

#include <math.h>
#include <string.h>

namespace gmk {

namespace {

// Local flag that holds the character for each coffin number; the type and field names are descriptive.
struct CoffinFlagEntry {
    int mNo;
    int mFlag;
};

// 0x80752CC0, name descriptive: local flag by the number of the coffin
const CoffinFlagEntry sCoffinFlags[] = {
    {0, 0},
    {1, 200},
    {2, 201},
    {3, 202},
    {4, 203},
    {5, 204},
    {6, 205},
    {-1, -1},
};

// Inlined in FindChara; the name is descriptive.
int FindFlagNo(int no) {
    for (int i = 0; sCoffinFlags[i].mNo >= 0; i++) {
        if (no == sCoffinFlags[i].mNo) {
            return sCoffinFlags[i].mFlag;
        }
    }
    return -1;
}

}  // namespace

// Inlined twice in ScriptTrigger; the name is descriptive.
inline void Coffin::WakeUpChara() {
    if (mChara != 0) {
        atn::Vector3 pos(mPosition);
        pos.y += 3.0f;
        atn::Vector3 rot(0.0f, mRotation.y, 0.0f);
        if (mOpenSide == 0) {
            rot.y += (float)M_PI;
        }
        mChara->StartCoffinGetUp(pos, rot);
    }
}

Coffin* Coffin::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) Coffin(parent, point);
    }
    return 0;
}

Coffin::Coffin(atn::Task* parent, const gs::GimmickPoint* point)
    : GimmickCommon(parent, point->mGimmickId, point->mNo),
      mModel(8, 0x20),
      mPoint(point),
      mEfpTimer(0),
      mOpenSide(0),
      mOpenTimer(0),
      mCharaKind(CHARA_KIND_NONE),
      mChara(0) {
    mState = STATE_INIT;
}

Coffin::~Coffin() {}

bool Coffin::IsLoadingResource() {
    if (mModel.IsLoading() || mColli.IsLoading() || mColliAfter[0].IsLoading() || mColliAfter[1].IsLoading() ||
        mOpenEfp[0].IsLoading() || mOpenEfp[1].IsLoading() || mEfp.IsLoading()) {
        return true;
    }
    return false;
}

void Coffin::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());

    do {
        char* token = csv.GetNextCell();
        if (token[0] != ';') {
            if (strcmp(token, "MODEL") == 0) {
                mModel.LoadRequest(csv.GetNextCell(), 0);
            } else if (strcmp(token, "MODEL_LOD") == 0) {
                char name[256];
                strcpy(name, csv.GetNextCell());
                float distance = atn::atof(csv.GetNextCell());
                mModel.AddLod(name, 0, distance);
            } else if (strcmp(token, "MOTION") == 0) {
                char name[256];
                strcpy(name, csv.GetNextCell());
                int motionNo = db::GetMotionIdFromMotionName(csv.GetNextCell());
                mModel.LoadMotion(motionNo, name);
            } else if (strcmp(token, "COLLI_BEFORE") == 0) {
                mColli.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "COLLI_AFTER_LEFT") == 0) {
                mColliAfter[0].LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "COLLI_AFTER_RIGHT") == 0) {
                mColliAfter[1].LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "EFP") == 0) {
                mEfp.LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "OPEN_EFP_LEFT") == 0) {
                mOpenEfp[0].LoadRequest(csv.GetNextCell());
            } else if (strcmp(token, "OPEN_EFP_RIGHT") == 0) {
                mOpenEfp[1].LoadRequest(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
}

void Coffin::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        csv.GetNextCell();
    } while (csv.NextLine());
}

bool Coffin::Query() {
    if (CheckCommonState() == 0) {
        ApplyLightMap(&mModel);
        return true;
    }
    return false;
}

void Coffin::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    mRotation.x = 0.0f;
    mRotation.z = 0.0f;

    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    ScriptParam param(STATE_CLOSED);
    ScriptTrigger(&param);
}

void Coffin::Execute() {
    if (mState == STATE_INIT) {
        Start();
    } else if (mState == STATE_OPEN_REQUEST) {
        ScriptParam param(STATE_OPEN_START);
        ScriptTrigger(&param);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
    }

    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }

    mColli.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mColliAfter[0].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    mColliAfter[1].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    if (mState >= STATE_OPEN_START && mState <= STATE_OPENED_RIGHT) {
        mColliAfter[mOpenSide].SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColliAfter[mOpenSide].SetMatrix(mModel.GetMatrix());
    } else {
        mColli.SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mColli.SetMatrix(mModel.GetMatrix());
    }

    switch (mState) {
    case STATE_OPEN_START: {
        int openNum = GameTask::instance_->GetLocalFlag(3);
        if (--mOpenTimer < 0) {
            GameTask::instance_->SetLocalFlag(3, openNum + 1);
            ScriptParam param(STATE_OPENING);
            ScriptTrigger(&param);
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    }
    case STATE_OPENING: {
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (mCharaKind == CHARA_KIND_NONE && mEfpTimer > 0) {
            if (--mEfpTimer == 0) {
                atn::eff::nbEffGroup(0, 0);
                atn::EffectManager::instance_->PlayEfp(mEfp, &mModel, 1.0f);
            }
        }
        if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
            bool done = false;
            if (mCharaKind == CHARA_KIND_NONE) {
                const db::Skill* skill = db::GetSkill(db::SKILL_ID_COFFIN_EXPLOSION);
                if (skill != 0) {
                    atn::SE::Play("SE_MB003_003", mPosition, 1.0f, 0, -1);
                    int hitId = BattleTask::instance_->GetHitId();
                    atn::Vector3 pos(mPosition);
                    pos.y += 20.0f;
                    BattleTask::instance_->Explode(0, skill, hitId, pos, mRotation, 3.0f, 0, 30, -1, 2, 1.0f);
                }
                done = true;
            } else {
                if (mChara != 0 && mChara->IsCoffinGetUpEnd()) {
                    done = true;
                }
            }
            if (done) {
                ScriptParam param;
                param.mState = (mOpenSide == 0) ? 5 : 6;  // STATE_OPENED_LEFT, STATE_OPENED_RIGHT
                ScriptTrigger(&param);
                mChara = 0;
            }
        }
        break;
    }
    }
}

void Coffin::Draw() {
    mModel.DrawRegister();
}

int Coffin::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }

    switch (param->mState) {
    case STATE_CLOSED:
        mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, 0, 1, 0.1f, 1);
        mModel.SetMotionFrame(0, 0.0f);
        mModel.SetMotionSpeed(0, 0.0f);
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        break;
    case STATE_OPEN_START: {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player == 0) {
            return 0;
        }
        atn::Vector3 dir = (player->GetPosition() - mPosition).GetNormalize();
        float diff = atn::NormalizeAngle(atn::GetRotationFromDirection(dir).y - mRotation.y);
        if (diff < 0.0f) {
            mOpenSide = 0;
        } else {
            mOpenSide = 1;
        }

        atn::Vector3 offset(0.0f, 0.0f, 17.0f);
        float angle = mRotation.y;
        if (mOpenSide == 0) {
            angle -= (float)(M_PI / 2.0);
        } else {
            angle += (float)(M_PI / 2.0);
        }
        offset.Transform(atn::RotMatrixY(angle));
        player->EndHide();
        player->StartCoffinOpening(mPosition + offset, angle - (float)M_PI);
        mOpenTimer = 4;
        FindChara();
        break;
    }
    case STATE_OPENING: {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player == 0) {
            return 0;
        }
        atn::Vector3 offset(0.0f, 0.0f, 17.0f);
        float angle = mRotation.y;
        if (mOpenSide == 0) {
            angle -= (float)(M_PI / 2.0);
        } else {
            angle += (float)(M_PI / 2.0);
        }
        offset.Transform(atn::RotMatrixY(angle));
        player->StartCoffinOpen(mPosition + offset, angle - (float)M_PI, mCharaKind == CHARA_KIND_ENEMY);

        if (mOpenSide == 0) {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 0, 1, 0.1f, 1);
        } else {
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 0.0f, 0, 1, 0.1f, 1);
        }
        mModel.SetMotionSpeed(0, 1.0f);
        atn::EffectManager::instance_->PlayEfp(mOpenEfp[mOpenSide], &mModel, 1.0f);

        switch (mCharaKind) {
        case CHARA_KIND_ENEMY:
            WakeUpChara();
            break;
        case CHARA_KIND_PLAYER:
            WakeUpChara();
            break;
        }
        mEfpTimer = 40;
        break;
    }
    case STATE_OPENED_LEFT:
        if (mState != STATE_OPENING) {
            mOpenSide = 0;
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 1.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
            mModel.SetMotionSpeed(0, 1.0f);
            if (GetCurrentModel() != 0) {
                UpdateMotion(GetCurrentModel());
            }
        }
        break;
    case STATE_OPENED_RIGHT:
        if (mState != STATE_OPENING) {
            mOpenSide = 1;
            mModel.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 1.0f, 0, 1, 0.1f, 1);
            mModel.SetMotionFrame(0, mModel.GetMotionEndFrame(0));
            mModel.SetMotionSpeed(0, 1.0f);
            if (GetCurrentModel() != 0) {
                UpdateMotion(GetCurrentModel());
            }
        }
        break;
    }

    mState = param->mState;
    return mState;
}

void Coffin::SetGimmickState(int state) {
    ScriptParam param;
    switch (state) {
    case 0:
    case 1:
    case 2:
        param.mState = STATE_CLOSED;
        ScriptTrigger(&param);
        break;
    case 3:
    case 4:
    case 5:
        param.mState = STATE_OPENED_LEFT;
        ScriptTrigger(&param);
        break;
    case 6:
        param.mState = STATE_OPENED_RIGHT;
        ScriptTrigger(&param);
        break;
    }
}

void Coffin::FindChara() {
    mChara = 0;

    int flagNo = FindFlagNo(mNo);
    if (flagNo < 0) {
        return;
    }

    int charaId = GameTask::instance_->GetLocalFlag(flagNo);
    int playerType = db::GetPlayerTypeFromCharaId(charaId);
    if (playerType < 0) {
        mChara = EnemyManager::instance_->FindByScriptId(charaId);
        if (mChara == 0) {
            mCharaKind = CHARA_KIND_NONE;
        } else {
            mCharaKind = CHARA_KIND_ENEMY;
            GameTask::instance_->SetLocalFlag(111, 1);
        }
    } else {
        mChara = PlayerManager::instance_->FindByCharaId(charaId);
        if (mChara != 0) {
            mCharaKind = CHARA_KIND_PLAYER;
            switch (playerType) {
            case db::PLAYER_TYPE_QUARK:
                GameTask::instance_->SetLocalFlag(30, 0);
                break;
            case db::PLAYER_TYPE_JACKAL:
                GameTask::instance_->SetLocalFlag(31, 0);
                break;
            case db::PLAYER_TYPE_YURIS:
                GameTask::instance_->SetLocalFlag(32, 0);
                break;
            case db::PLAYER_TYPE_LOTTA:
                GameTask::instance_->SetLocalFlag(33, 0);
                break;
            }
        } else {
            mCharaKind = CHARA_KIND_NONE;
        }
    }
}

atn::Model* Coffin::GetCurrentModel() {
    return &mModel;
}

}  // namespace gmk
