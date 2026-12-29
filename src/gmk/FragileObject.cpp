#include "gmk/FragileObject.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/MapTable.h"
#include "db/Skill.h"


namespace gmk {

FragileObject* FragileObject::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) FragileObject(parent, id, no);
    }
    return 0;
}

FragileObject::FragileObject(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mCollisionBeforeFrame(0.0f),
      mCollisionAfterFrame(0.0f),
      mHasCollisionBefore(0),
      mHasCollisionAfter(0),
      mHasTarget(0),
      mModelAfter(8, 32),
      mModelBefore(8, 32),
      mExplodeSkill(0),
      mExplodeRadius(0.01f),
      mExplodeByElza(0),
      mCrushParam(0),
      mCrushTimer(0),
      mDrawOffTimer(0.0f),
      mFlags(0) {
    mState = STATE_INIT;
    memset(&mTarget, 0, sizeof(mTarget));
    unsigned int attribute = atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT |
                             atn::ColliAttribute::FLAG_PASS_PLAYER | atn::ColliAttribute::FLAG_PASS_FRIEND |
                             atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliAttribute::FLAG_PASS_NPC |
                             atn::ColliAttribute::FLAG_PASS_CIRCLE;
    if (mId == 1110) {
        attribute |= 6;
    }
    if (MP::Manager2::instance_ != 0) {
        attribute |= atn::ColliAttribute::FLAG_PASS_SHOT;
    }
    mTargetCollision.SetAttributeFlags(attribute);
}

FragileObject::~FragileObject() {}

bool FragileObject::Query() {
    if (CheckCommonState() == 0) {
        mTargetCollision.SetOwner(this);
        mTargetCollision.SetFlags(atn::ColliBase::FLAG_GIMMICK);
        if (mTarget.mIsNoneActive != 0) {
            mTargetCollision.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        }
        ApplyLightMap(&mModelBefore);
        ApplyLightMap(&mModelAfter);
        if (!mBoundCenterNode.empty() && mModelAfter.mBoundNodeNo < 0) {
            mModelAfter.SetBoundNodes(mModelAfter.GetNodeNoByName(mBoundCenterNode.c_str(), 0), -1);
            if (mId == 1010) {
                mModelAfter.mBoundScale = 10.0f;
            }
        }
        return true;
    }
    return false;
}

inline void FragileObject::UpdateCollision() {
    atn::Matrix3x4 matrix = mModelBefore.GetMatrix();
    mCollisionBefore.SetMatrix(matrix);
    mCollisionAfter.SetMatrix(matrix);
    atn::Sphere sphere;
    atn::Vector3 position = matrix.GetTranslation();
    sphere.mCenter = position + mTarget.mOffset.GetTransformed(atn::RotMatrixY(mRotation.y));
    sphere.mRadius = mTarget.mSize;
    mTargetCollision.SetShape(sphere);
}

inline void FragileObject::LightMapBlend::Update() {
    if (mModel == 0) {
        return;
    }
    bool isChanged = false;
    if (mIsActive != 0) {
        if (mTimer < mDuration) {
            mTimer++;
            isChanged = true;
        }
    } else if (mTimer > 0) {
        mTimer--;
        isChanged = true;
    }
    if (isChanged) {
        mModel->SetReflectivity(1.0f - static_cast<float>(mTimer) / static_cast<float>(mDuration));
    }
}

inline void FragileObject::UpdateGlow() {
    for (unsigned int i = 0; i < mMatGlow.size(); i++) {
        mMatGlow[i].Update(&mModelBefore);
    }
}

inline void FragileObject::UpdateAnime() {
    for (unsigned int i = 0; i < mMatAlpha.size(); i++) {
        mMatAlpha[i].Update(&mModelAfter);
    }
    for (unsigned int i = 0; i < mNodeVis.size(); i++) {
        mNodeVis[i].Update(&mModelAfter);
    }
}

void FragileObject::Start() {
    ClearCommands();
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
    ScriptParam param(STATE_NORMAL);
    if (mLocData == 1) {
        param.mState = STATE_REMOVED;
    } else if (mLocData == 2) {
        param.mState = STATE_NORMAL_2;
    } else if (mLocData == 3) {
        param.mState = STATE_CRUSHED;
    }
    ScriptTrigger(&param);
}

void FragileObject::Execute() {
    if (mState == STATE_REMOVED) {
        return;
    }
    if (mState == STATE_INIT) {
        Start();
        mTarget.mHP++;
        mCrushTimer = 0;
        ScriptParam param(COMMAND_STOP_BLEND_LIGHT_MAP);
        ScriptTrigger(&param);
    }
    if (mState == STATE_CRACK_REQUEST) {
        ScriptParam param(STATE_CRACKED);
        ScriptTrigger(&param);
        param.mState = COMMAND_BLEND_LIGHT_MAP;
        ScriptTrigger(&param);
    }
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    UpdateCollision();
    mLightMapBlendAfter.Update();
    mLightMapBlendBefore.Update();
    if (mState == STATE_NORMAL || mState == STATE_NORMAL_2) {
        if (mModelBefore.GetMotion(GIMMICK_MOTION_ID::GM_ACT03) != 0 && GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        UpdateGlow();
    } else if (mState == STATE_CRACKED) {
        if (mModelBefore.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0 && GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        UpdateGlow();
        if ((mFlags & FLAG_NO_AUTO_CRUSH) != FLAG_NO_AUTO_CRUSH) {
            mCrushTimer++;
            if (mCrushTimer >= mCrushParam) {
                ScriptParam param(STATE_CRUSHING);
                ScriptTrigger(&param);
            }
        }
    } else if (STATE_CRUSHING <= mState && mState < STATE_CRUSHED) {
        float frame = mModelAfter.GetMotionFrame(0);
        if ((mCollisionBefore.GetFlags() & atn::ColliBase::FLAG_ACTIVE) == atn::ColliBase::FLAG_ACTIVE &&
            mCollisionBeforeFrame < frame) {
            mCollisionBefore.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            mState = STATE_CRUSHING_OPEN;
            atn::Vector3 position = mModelBefore.GetMatrix().GetTranslation();
            position.y += 15.0f;
            if (BattleTask::instance_ != 0 && mExplodeSkill > 0) {
                CharaTask* attacker = 0;
                if (mExplodeByElza == 1) {
                    attacker = PlayerManager::instance_->GetCharaTop();
                }
                BattleTask::instance_->SetDisableSP(1);
                BattleTask* battle = BattleTask::instance_;
                battle->Explode(attacker, db::GetSkill(mExplodeSkill), battle->GetHitId(), position, mRotation,
                                mExplodeRadius, 0, 30, -1, -1, 1.0f);
                BattleTask::instance_->SetDisableSP(0);
            }
        }
        if ((mCollisionAfter.GetFlags() & atn::ColliBase::FLAG_ACTIVE) != atn::ColliBase::FLAG_ACTIVE &&
            mCollisionAfterFrame < frame) {
            mCollisionAfter.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionAfter);
        }
        if (frame >= mModelAfter.GetMotionEndFrame(0)) {
            mState = STATE_CRUSHED;
            if ((mFlags & FLAG_AUTO_DRAW_OFF) == FLAG_AUTO_DRAW_OFF) {
                mDrawOffTimer = 150.0f;
            }
        }
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        UpdateAnime();
    } else if (mState == STATE_CRUSHED) {
        UpdateAnime();
        if ((mFlags & FLAG_AUTO_DRAW_OFF) == FLAG_AUTO_DRAW_OFF) {
            if (mDrawOffTimer > 0.0f) {
                mDrawOffTimer -= 1.0f;
            } else if (mModelAfter.mIsVisible == 0 && mVisible != 0) {
                mVisible = 0;
            }
        }
    }
}

void FragileObject::Draw() {
    if (mState != STATE_REMOVED && Config::instance_->mDrawMap != 0) {
        if (GetCurrentModel() != 0) {
            DrawModel(GetCurrentModel());
        }
    }
}

bool FragileObject::IsLoadingResource() {
    if (mModelAfter.IsLoading() || mModelBefore.IsLoading()) {
        return true;
    }
    if (mEfpWait.IsLoading() || mEfp.IsLoading() || mEfpBefore.IsLoading()) {
        return true;
    }
    if (mCollisionBefore.IsLoading() || mCollisionAfter.IsLoading()) {
        return true;
    }
    return false;
}

void FragileObject::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int alphaNum = 0;
    int visibleNum = 0;
    int glowNum = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        char name[256];
        if (strcmp(token, "MODEL_BEFORE") == 0) {
            mModelBefore.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModelBefore, &csv);
        } else if (strcmp(token, "MODEL_LOD_BEFORE") == 0) {
            strcpy(name, csv.GetNextCell());
            mModelBefore.AddLod(name, 0, atn::atof(csv.GetNextCell()));
        } else if (strcmp(token, "MODEL_AFTER") == 0) {
            mModelAfter.LoadRequest(csv.GetNextCell(), 0);
            ReadModelAttributes(&mModelAfter, &csv);
        } else if (strcmp(token, "MODEL_LOD_AFTER") == 0) {
            strcpy(name, csv.GetNextCell());
            mModelAfter.AddLod(name, 0, atn::atof(csv.GetNextCell()));
        } else if (strcmp(token, "MOTION") == 0) {
            strcpy(name, csv.GetNextCell());
            mModelAfter.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "MOTION_BEFORE") == 0) {
            strcpy(name, csv.GetNextCell());
            mModelBefore.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "MOTION_WAIT") == 0) {
            strcpy(name, csv.GetNextCell());
            mModelBefore.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(token, "COLLISION_BEFORE") == 0) {
            mCollisionBeforeFrame = atn::atof(csv.GetNextCell());
            mCollisionBefore.LoadRequest(csv.GetNextCell());
            mHasCollisionBefore = 1;
        } else if (strcmp(token, "COLLISION_AFTER") == 0) {
            mCollisionAfterFrame = atn::atof(csv.GetNextCell());
            mCollisionAfter.LoadRequest(csv.GetNextCell());
            mHasCollisionAfter = 1;
        } else if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_BEFORE") == 0) {
            mEfpBefore.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_WAIT") == 0) {
            mEfpWait.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "TARGET_COLLISION") == 0) {
            mTarget.mOffset.x = atn::atof(csv.GetNextCell());
            mTarget.mOffset.y = atn::atof(csv.GetNextCell());
            mTarget.mOffset.z = atn::atof(csv.GetNextCell());
            mTarget.mSize = atn::atof(csv.GetNextCell());
            mTarget.mHP = atoi(csv.GetNextCell());
            mTarget.mValidDamage = atoi(csv.GetNextCell());
            mTarget.mIsNoneActive = strcmp(csv.GetNextCell(), "NONE_ACTIVE") == 0;
            mTargetCollision.Set(mTarget.mOffset, mTarget.mSize);
            mHasTarget = 1;
        } else if (strcmp(token, "BOUND_CENTER_NODE") == 0) {
            mBoundCenterNode = csv.GetNextCell();
        } else if (strcmp(token, "MATALPHA") == 0) {
            alphaNum++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            visibleNum++;
        } else if (strcmp(token, "MATGLOW") == 0) {
            glowNum++;
        }
    } while (csv.NextLine());
    mMatAlpha.Create(alphaNum, MEMORY_TAG_1, "");
    mNodeVis.Create(visibleNum, MEMORY_TAG_1, "");
    mMatGlow.Create(glowNum, MEMORY_TAG_1, "");
}

inline void MaterialGlowRow::Load(atn::CsvTab* csv, atn::Model* model) {
    mMaterial = model->FindMaterial(csv->GetNextCell());
    if (mMaterial != 0) {
        mFarAlpha = atn::atof(csv->GetNextCell());
        mNearAlpha = atn::atof(csv->GetNextCell());
        mDistance = atn::atof(csv->GetNextCell());
        const char* name = csv->GetNextCell();
        if (name != 0 && strlen(name) >= 5) {
            mCharaKind = GetCharaTypeFromName(name);
            mCharaNumber = atoi(name + 2);
            mPixelMode = mMaterial->mMode;
        }
    }
}

void FragileObject::ParseFileAfterLoad() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    unsigned int alphaNo = 0;
    unsigned int visibleNo = 0;
    unsigned int glowNo = 0;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "EXPLODE_PARAM") == 0) {
            mExplodeSkill = atoi(csv.GetNextCell());
            mExplodeRadius = atn::atof(csv.GetNextCell());
            if (strcmp(csv.GetNextCell(), "ELZA") == 0) {
                mExplodeByElza = 1;
            }
        } else if (strcmp(token, "CRUSH_PARAM") == 0) {
            mCrushParam = atoi(csv.GetNextCell());
            csv.GetNextCell();
            csv.GetNextCell();
            while (strlen(csv.GetNextCell()) != 0) {
                const char* cell = csv.GetCurrentCell();
                if (strcmp(cell, "NO_AUTO_CRUSH") == 0) {
                    mFlags |= FLAG_NO_AUTO_CRUSH;
                } else if (strcmp(cell, "AUTO_DRAW_OFF") == 0) {
                    mFlags |= FLAG_AUTO_DRAW_OFF;
                } else if (strcmp(cell, "LOOP_CRUSH") == 0) {
                    mFlags |= FLAG_LOOP_CRUSH;
                }
            }
        } else if (strcmp(token, "MATALPHA") == 0) {
            mMatAlpha[alphaNo].ReadRow(&csv, &mModelAfter);
            alphaNo++;
        } else if (strcmp(token, "NODEVIS") == 0) {
            mNodeVis[visibleNo].ReadRow(&csv, &mModelAfter);
            visibleNo++;
        } else if (strcmp(token, "MATGLOW") == 0) {
            mMatGlow[glowNo].Load(&csv, &mModelBefore);
            glowNo++;
        } else if (strcmp(token, "LIGHTMAP_BLEND") == 0) {
            int duration = atoi(csv.GetNextCell());
            mLightMapBlendAfter.Set(&mModelAfter, duration);
            mLightMapBlendBefore.Set(&mModelBefore, duration);
        } else if (strcmp(token, "IF") == 0) {
            int mapType;
            int mapNo;
            int subNo;
            if (db::GetMapIdFromName(csv.GetNextCell(), mapType, mapNo, subNo) && GameTask::instance_ != 0 &&
                GameTask::instance_->GetCurrentMap() != 0) {
                MapTask* map = GameTask::instance_->GetCurrentMap();
                if (mapType != map->GetMapType() || mapNo != map->GetMapId() || subNo != map->GetMapSubId()) {
                    while (csv.NextLine()) {
                        const char* text = csv.GetNextCell();
                        if (text[0] == ';') {
                            continue;
                        }
                        if (strcmp(text, "ENDIF") == 0 || strcmp(text, "ELSE") == 0) {
                            break;
                        }
                    }
                }
            }
        } else if (strcmp(token, "ELSE") == 0) {
            while (csv.NextLine()) {
                const char* text = csv.GetNextCell();
                if (text[0] == ';') {
                    continue;
                }
                if (strcmp(text, "ENDIF") == 0) {
                    break;
                }
            }
        }
    } while (csv.NextLine());
}

int FragileObject::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case STATE_INIT:
    case STATE_NORMAL:
    case STATE_NORMAL_2:
        mState = param->mState;
        if (mModelBefore.GetMotion(GIMMICK_MOTION_ID::GM_ACT03) != 0) {
            mModelBefore.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT03, 1.0f, 1, 1, 0.1f, 1);
            UpdateMotion(&mModelBefore);
            Update(mModelBefore, 1);
        } else if (mModelBefore.GetMotion(GIMMICK_MOTION_ID::GM_ACT02) != 0) {
            mModelBefore.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 1.0f, 1, 1, 0.1f, 1);
            UpdateMotion(&mModelBefore);
            Update(mModelBefore, 1);
        }
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, (mFlags & FLAG_LOOP_CRUSH) != 0, 1, 0.1f, 1);
        UpdateMotion(&mModelAfter);
        Update(mModelAfter, 1);
        mModelAfter.SetMotionFrame(0, 0.0f);
        mCollisionBefore.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasCollisionBefore);
        mCollisionAfter.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mTargetCollision.SetFlag(atn::ColliBase::FLAG_ACTIVE, mHasTarget != 0 && mTarget.mIsNoneActive == 0);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        if (mEfpWait.mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfpWait, &mModelBefore, 1.0f);
        }
        if (mVisible == 0) {
            mVisible = 1;
        }
        break;
    case STATE_CRACK_REQUEST:
    case STATE_CRACKED:
        mState = param->mState;
        mTarget.mHP = 0;
        mTargetCollision.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        mModelBefore.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT02, 0.0f, 1, 0, 0.1f, 1);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        if (mEfpBefore.mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfpBefore, &mModelBefore, 1.0f);
        }
        break;
    case STATE_CRUSHING:
        mState = param->mState;
        mCrushTimer = 0;
        mTarget.mHP = 0;
        mTargetCollision.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, (mFlags & FLAG_LOOP_CRUSH) != 0, 1, 0.1f, 1);
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        if (mEfp.mCore != 0) {
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfp, &mModelAfter, 1.0f);
        }
        break;
    case STATE_CRUSHING_OPEN:
    case STATE_CRUSHED:
    case STATE_REMOVED:
        mState = param->mState;
        mTargetCollision.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mCollisionBefore.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        mCollisionAfter.SetFlag(atn::ColliBase::FLAG_ACTIVE, mState != STATE_REMOVED ? mHasCollisionAfter : 0);
        mModelAfter.SetMotion(0, GIMMICK_MOTION_ID::GM_ACT01, 1.0f, (mFlags & FLAG_LOOP_CRUSH) != 0, 0, 0.1f, 1);
        mModelAfter.SetMotionFrame(0, mModelAfter.GetMotionEndFrame(0));
        if (GetCurrentModel() != 0) {
            UpdateMotion(GetCurrentModel());
        }
        if (GetCurrentModel() != 0) {
            Update(*GetCurrentModel(), 1);
        }
        atn::EffectManager::instance_->GroupClear(this, 0, 1);
        break;
    case COMMAND_BLEND_LIGHT_MAP:
        mLightMapBlendAfter.mIsActive = 1;
        mLightMapBlendBefore.mIsActive = 1;
        break;
    case COMMAND_STOP_BLEND_LIGHT_MAP:
        mLightMapBlendAfter.mIsActive = 0;
        mLightMapBlendBefore.mIsActive = 0;
        break;
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

int FragileObject::Damaged(GimmickDamageParam* param) {
    if (param == 0) {
        return 0;
    }
    if (mHasTarget == 0) {
        return 0;
    }
    if (mId == 1051 && param->mAttacker != 0 && param->mAttacker->IsEnemy()) {
        return 0;
    }
    if (mState < STATE_CRUSHING) {
        if (mTarget.mValidDamage <= param->mDamage) {
            mTarget.mHP -= param->mDamage;
        }
        if (mTarget.mHP <= 0) {
            ScriptParam crush(STATE_CRUSHING);
            ScriptTrigger(&crush);
            return 1;
        }
    }
    return 0;
}

void FragileObject::SetMindows(atn::MindowsFolder* folder) {
    char name[32];
    MakeNameKey(name);
    atn::MindowsFolder* child = mFolder.CreateFolder(folder, name);
    child->AddInt("state", &mState, 0, 99, 1, 0, 0);
    child->AddVector3("pos", &mPosition, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddVector3Radian("rot", &mRotation, -M_PI, M_PI, M_PI / 60.0f, 0, 0);
    child->AddVector3("scl", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    child->AddBool("isShow", &mVisible, 0, 0);
    atn::MindowsFolder* target = child->AddFolder("targetCollision");
    target->AddVector3("offset", &mTarget.mOffset, -9999.0f, 9999.0f, 1.0f, 0, 0);
    target->AddFloat("size", &mTarget.mSize, 0.0f, 9999.0f, 1.0f, 0, 0);
    target->AddInt("HP", &mTarget.mHP, 0, 9999, 1, 0, 0);
    target->AddInt("ValidDamage", &mTarget.mValidDamage, 0, 9999, 1, 0, 0);
    mMotionCommand.SetMindows(child);
}

void FragileObject::SetGimmickState(int state) {
    mState = state;
    switch (state) {
    case 0:
    case 1:
    case 8: {
        ScriptParam param(state);
        ScriptTrigger(&param);
        break;
    }
    case 2:
    case 3:
    case 4:
    case 5:
    case 6: {
        ScriptParam param(STATE_CRUSHED);
        ScriptTrigger(&param);
        break;
    }
    case 7: {
        ScriptParam param(state);
        ScriptTrigger(&param);
        break;
    }
    }
    if (mStateCommand != 0) {
        mStateCommand->mForceFrame = 1;
    }
}

void MaterialGlowRow::Update(atn::Model* model) {
    float minSquareDistance = 1.0e16f;
    CharaTask* nearest = 0;
    if (PlayerManager::instance_ != 0) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (player->IsFreezeTask() && player->GetCtrlMode() != CharaTask::CONTROL_MODE_EVENT) {
                continue;
            }
            if (player->GetIdNameType() == mCharaKind && player->GetIdNameNumber() / 10000 == mCharaNumber) {
                float squareDistance = (model->GetMatrix().GetTranslation() - player->GetPosition()).GetSquareLength();
                if (squareDistance < minSquareDistance) {
                    minSquareDistance = squareDistance;
                    nearest = player;
                }
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsFreezeTask() && enemy->GetCtrlMode() != CharaTask::CONTROL_MODE_EVENT) {
                continue;
            }
            if (enemy->GetIdNameType() == mCharaKind && enemy->GetIdNameNumber() / 10000 == mCharaNumber) {
                float squareDistance = (model->GetMatrix().GetTranslation() - enemy->GetPosition()).GetSquareLength();
                if (squareDistance < minSquareDistance) {
                    minSquareDistance = squareDistance;
                    nearest = enemy;
                }
            }
        }
    }
    float rate = 0.0f;
    if (nearest != 0) {
        float length = sqrt(minSquareDistance);
        float radius = nearest->mCollisionRadius;
        float distance = length - radius;
        if (mDistance > 0.0f) {
            rate = MIN(MAX(1.0f - distance / mDistance, 0.0f), 1.0f);
        }
    }
    float alpha = atn::Lerp(mFarAlpha, mNearAlpha, rate);
    atn::Color color = mMaterial->GetMatColor();
    color.a = alpha;
    mMaterial->SetMatColor(color);
    if (color.a < 0.99f) {
        mMaterial->SetPixelMode(atn::Material::MODE_SEMI);
        model->SetAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
    } else {
        mMaterial->SetPixelMode(mPixelMode);
        model->ClearAttribute(atn::ModelBase::ATTRIBUTE_TRANSPARENT);
    }
}

void FragileObject::SetScene(atn::Scene* scene) {
    mModelAfter.SetAttribute(atn::ModelBase::ATTRIBUTE_OWN_SCENE);
    mModelAfter.mScene = scene;
    mModelBefore.SetAttribute(atn::ModelBase::ATTRIBUTE_OWN_SCENE);
    mModelBefore.mScene = scene;
}

atn::Model* FragileObject::GetCurrentModel() {
    if (mState == STATE_REMOVED) {
        return 0;
    }
    if (IsBroken(mState)) {
        return &mModelAfter;
    }
    return &mModelBefore;
}

int FragileObject::IsDamageable() const {
    return mState < STATE_CRUSHING;
}

float FragileObject::GetRadius() const {
    return mTargetCollision.GetRadius();
}

atn::Vector3 FragileObject::GetCenterPosition() const {
    return mTargetCollision.GetCenter();
}

const atn::ColliBase* FragileObject::GetDamageColli() const {
    return &mTargetCollision;
}

}  // namespace gmk
