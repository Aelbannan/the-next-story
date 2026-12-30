#include "Event/Actor.h"

#include "Arms.h"
#include "CharaTask.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "Event/Action.h"
#include "Event/Manager.h"
#include "Event/Puppeteer.h"
#include "Event/Sequence.h"
#include "FriendManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "GimmickStateCommand.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Protector.h"
#include "atn/Crc.h"
#include "atn/ErrorMessage.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/PBoneInterface.h"
#include "db/CharaParam.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Numbers of the motions that a sequence brings along (Sequence::mMotions). A model that is no character has slots for
// them from 0 on, a gimmick from 10 on.
static const int MOTION_EVENT_FIRST = MOTION_ID::CH_EV01;
static const int MOTION_EVENT_LAST = MOTION_ID::CH_EV80;

namespace Event {

template <>
bool Puppeteer<CharaTask>::Query() {
    return true;
}

template <>
void Puppeteer<CharaTask>::Execute() {
    Sequence* sequence = mSequence;
    if (sequence != 0 && (sequence->GetState() == Event::Sequence::STATE_PLAYING || sequence->IsPaused()) &&
        mObject != 0 &&
        mObject->GetCtrlMode() == CharaTask::CONTROL_MODE_EVENT && mObject->IsFreezeTask()) {
        if (mParentMatrix != 0) {
            atn::Matrix3x4 matrix(*mParentMatrix);
            if (!mUseTranslation) {
                matrix.SetTranslation(mObject->GetPosition());
                mLocalMatrix.ClearTranslation();
            }
            if (!mUseRotation) {
                atn::Vector3 translation = matrix.GetTranslation();
                matrix = atn::EulerMatrixYXZ(mObject->GetRotation());
                matrix.SetTranslation(translation);
                translation = mLocalMatrix.GetTranslation();
                mLocalMatrix = atn::EulerMatrixYXZ(atn::constant::VEC3_ZERO);
                mLocalMatrix.SetTranslation(translation);
            }
            mMatrix = matrix * mLocalMatrix;
            mObject->SetAttachMatrix(&mMatrix);
        }
        mObject->Update();
        if (mParentMatrix != 0) {
            mObject->SetAttachMatrix(0);
        }
    }
}

template <>
void Puppeteer<CharaTask>::Draw() {
    Sequence* sequence = mSequence;
    if (sequence != 0 && (sequence->GetState() == Event::Sequence::STATE_PLAYING || sequence->IsPaused()) &&
        mObject != 0 &&
        mObject->GetCtrlMode() == CharaTask::CONTROL_MODE_EVENT && mObject->IsFreezeTask()) {
        mObject->DrawRegister();
    }
}

template <>
bool Puppeteer<atn::Model>::Query() {
    return true;
}

template <>
void Puppeteer<atn::Model>::Execute() {
    Sequence* sequence = mSequence;
    if (sequence != 0 && (sequence->GetState() == Event::Sequence::STATE_PLAYING || sequence->IsPaused())) {
        if (mParentMatrix != 0) {
            GetObject()->SetMatrix(*mParentMatrix * GetObject()->GetMatrix());
        }
        GetObject()->UpdateMotion(1);
        GetObject()->CalcMatrixStack(0);
        mParentMatrix = 0;
    }
}

template <>
void Puppeteer<atn::Model>::Draw() {
    if (mVisible == 1) {
        Sequence* sequence = mSequence;
        if (sequence != 0 && (sequence->GetState() == Event::Sequence::STATE_PLAYING || sequence->IsPaused())) {
            GetObject()->DrawRegister();
        }
    }
}

Actor::Actor(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mState(STATE_NONE),
    mReturnMotionNo(-1) {
    memset(&mEyesBlur, 0, sizeof(mEyesBlur));
    mData.mCharaPuppeteer = 0;
    mFlag.mAll = 0;
    for (int i = 0; i < 3; i++) {
        mMotionActions[i] = 0;
    }
    mStartRotation = atn::constant::VEC3_ZERO;
    mStartPosition = atn::constant::VEC3_ZERO;
    mHeadingRotation = atn::constant::VEC3_ZERO;
    mHeadingPosition = atn::constant::VEC3_ZERO;
    mEyesRotation = atn::constant::VEC3_ZERO;
    mEyesPosition = atn::constant::VEC3_ZERO;
    mUnk10C = atn::constant::VEC3_ZERO;
    mPositionTransCurve = -1;
    mHeadingTransCurve = -1;
    mResetHeading = 1;
    mResetEyes = 1;
    mResetNodes = 1;
    mResetMaterials = 1;
    mUnk154 = 0;
}

// Finds a character by its kind and its model. The names of these three are descriptive.
CharaTask* FindCharaByCharaId(int type, int charaId) {
    if (PlayerManager::Order() != 0) {
        CharaTask* player = PlayerManager::Order()->GetFirstPlayer();
        if (player != 0 && type == player->GetType() && charaId == player->GetCharaId()) {
            return player;
        }
    }
    if (NpcManager::instance_ != 0) {
        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
            if (type == npc->GetType() && charaId == npc->GetCharaId()) {
                return npc;
            }
        }
    }
    if (FriendManager::instance_ != 0) {
        for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
            if (type == chara->GetType() && charaId == chara->GetCharaId()) {
                return chara;
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (type == enemy->GetType() && charaId == enemy->GetCharaId()) {
                return enemy;
            }
        }
    }
    return 0;
}

// Finds a character of the map by its kind and its number.
CharaTask* FindCharaByScriptID(int type, int no) {
    if (NpcManager::instance_ != 0) {
        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
            if (type == npc->GetType() && no == npc->GetScriptId()) {
                return npc;
            }
        }
    }
    if (FriendManager::instance_ != 0) {
        for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
            if (type == chara->GetType() && no == chara->GetScriptId()) {
                return chara;
            }
        }
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (type == enemy->GetType() && no == enemy->GetScriptId()) {
                return enemy;
            }
        }
    }
    return 0;
}

// Model of the character with this kind and number in the scene, -1 if there is none.
int GetSceneCharaId(int type, int no) {
    GameScene* scene =
        GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : Manager::GetInstance()->mScene;
    return scene->GetNpcCharaId(type, no);
}

void Actor::SetMapChara(Sequence* owner, int type, int no) {
    int charaId = GetSceneCharaId(type, no);
    if (charaId == -1) {
        mState = STATE_NONE;
        return;
    }
    mState = STATE_CHARA;
    mFlag.mIsFromMap = 1;
    CharaTask* chara = FindCharaByScriptID(type, no);
    if (chara == 0) {
        CharaTask* player = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetLeader() : 0;
        if (player != 0 && charaId == player->GetCharaId()) {
            chara = player;
        } else {
            chara = Manager::GetInstance()->CreateChara(type, charaId, atn::constant::VEC3_ZERO, 0.0f);
            if (chara != 0) {
                chara->SetScriptId(no);
            }
        }
    }
    if (chara == 0) {
        mState = STATE_NONE;
        return;
    }
    mData.mCharaPuppeteer = Puppeteer<CharaTask>::SetTask(owner, chara);
    atn::ModelChunk* chunk = mData.mCharaPuppeteer->GetObject()->GetModel()->GetChunk();
    if (chunk == 0) {
        return;
    }
    for (int i = 0; i < chunk->mMaterialCount; i++) {
        unsigned int crc = atn::crc32(chunk->mMaterialNames[i].name);
        atn::Color color(mData.mCharaPuppeteer->GetObject()->GetModel()->FindMaterialByCrc(crc)->GetMatColor());
        mOriginalColors.push_back(color);
        mStartColors.push_back(color);
        int visible = mData.mCharaPuppeteer->GetObject()->GetModel()->IsMaterialVisible(crc);
        mOriginalVisibles.push_back(visible);
        mStartVisibles.push_back(visible);
    }
}

void Actor::SetEventChara(Sequence* owner, int type, int charaId) {
    mFlag.mIsFromMap = 0;
    mState = STATE_CHARA;
    CharaTask* chara = FindCharaByCharaId(type, charaId);
    if (chara == 0) {
        chara = Manager::GetInstance()->CreateChara(type, charaId, atn::constant::VEC3_ZERO, 0.0f);
    }
    if (chara == 0) {
        mState = STATE_NONE;
        return;
    }
    mData.mCharaPuppeteer = Puppeteer<CharaTask>::SetTask(owner, chara);
    atn::ModelChunk* chunk = mData.mCharaPuppeteer->GetObject()->GetModel()->GetChunk();
    if (chunk == 0) {
        return;
    }
    for (int i = 0; i < chunk->mMaterialCount; i++) {
        unsigned int crc = atn::crc32(chunk->mMaterialNames[i].name);
        atn::Color color(mData.mCharaPuppeteer->GetObject()->GetModel()->FindMaterialByCrc(crc)->GetMatColor());
        mOriginalColors.push_back(color);
        mStartColors.push_back(color);
        int visible = mData.mCharaPuppeteer->GetObject()->GetModel()->IsMaterialVisible(crc);
        mOriginalVisibles.push_back(visible);
        mStartVisibles.push_back(visible);
    }
}

void Actor::SetGimmick(int id, int no) {
    if (GimmickManager::instance_ == 0) {
        mState = STATE_NONE;
        return;
    }
    mFlag.mIsFromMap = 1;
    mState = STATE_GIMMICK;
    mData.mGimmick = 0;
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (id == gimmick->GetId() && no == gimmick->GetNo()) {
            mData.mGimmick = gimmick;
            break;
        }
    }
    if (mData.mGimmick == 0) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[256];
            sprintf(text, "Gimmick not found! (id=%d, usbId=%d)", id, no);
            atn::ErrorMessage::instance_->AddError(text);
        }
        mState = STATE_NONE;
    }
}

void Actor::SetModel(Sequence* owner, int id) {
    ModelData* data = owner->mModels.Find(id);
    if (data == 0) {
        mState = STATE_NONE;
        return;
    }
    mFlag.mIsFromMap = 0;
    mState = STATE_MODEL;
    mData.mModelPuppeteer = Puppeteer<atn::Model>::SetTask(owner, data->GetModel());
}

void Actor::SetDummy(Sequence* owner, int id) {
    DummyData* data = owner->mDummies.Find(id);
    if (data == 0) {
        mState = STATE_NONE;
        return;
    }
    mFlag.mIsFromMap = 0;
    mState = STATE_DUMMY;
    mData.mDummy = data;
}

// The name tells what the actor is: two letters for the kind and one or two numbers.
void Actor::load() {
    Sequence* owner = GetOwner();
    if (mName.length() == 0 || mName == "!world") {
        mState = STATE_WORLD;
        return;
    }
    if (mName == "!player") {
        mState = STATE_PLAYER;
        mData.mCharaPuppeteer = Puppeteer<CharaTask>::SetTask(owner, PlayerManager::Order()->GetFirstPlayer());
        atn::ModelChunk* chunk = mData.mCharaPuppeteer->GetObject()->GetModel()->GetChunk();
        if (chunk == 0) {
            return;
        }
        for (int i = 0; i < chunk->mMaterialCount; i++) {
            unsigned int crc = atn::crc32(chunk->mMaterialNames[i].name);
            atn::Color color(mData.mCharaPuppeteer->GetObject()->GetModel()->FindMaterialByCrc(crc)->GetMatColor());
            mOriginalColors.push_back(color);
            mStartColors.push_back(color);
            int visible = mData.mCharaPuppeteer->GetObject()->GetModel()->IsMaterialVisible(crc);
            mOriginalVisibles.push_back(visible);
            mStartVisibles.push_back(visible);
        }
        return;
    }
    unsigned short prefix = (mName[0] << 8) | mName[1];
    char idText[0x20];
    char subIdText[0x20];
    memset(idText, 0, 0x20);
    memset(subIdText, 0, 0x20);
    int dstIndex = 0;
    char* dst = idText;
    for (int i = 2; i < (int)mName.length(); i++) {
        if (mName[i] >= '0' && mName[i] <= '9') {
            dst[dstIndex++] = mName[i];
        } else if (mName[i] == '.') {
            dst[dstIndex] = 0;
            dst = subIdText;
            dstIndex = 0;
        } else if (mName[i] != '_') {
            return;
        }
    }
    dst[dstIndex] = 0;
    int id = atoi(idText);
    int subId = atoi(subIdText);
    switch (prefix) {
    case 'em':
        SetMapChara(owner, CharaTask::TYPE_ENEMY, id);
        break;
    case 'fr':
        SetMapChara(owner, CharaTask::TYPE_FRIEND, id);
        break;
    case 'np':
        SetMapChara(owner, CharaTask::TYPE_NPC, id);
        break;
    case 'ev':
        SetEventChara(owner, 4, id);
        break;
    case 'gm':
        SetGimmick(id, subId);
        break;
    case 'md':
        SetModel(owner, id);
        break;
    case 'dm':
        SetDummy(owner, id);
        break;
    }
    for (int i = 0; i < 3; i++) {
        mMotionActions[i] = 0;
    }
}

void Actor::release() {
    int deleteTasks = mOwner->mFlag.mDeleteTasks;
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        if (deleteTasks != 0) {
            for (int i = 0; i < (int)mEquipment.size(); i++) {
                mData.mCharaPuppeteer->GetObject()->RemoveArmsById(mEquipment[i].mCategory, mEquipment[i].mNumber);
            }
            mData.mCharaPuppeteer->DeleteTask();
            mData.mCharaPuppeteer = 0;
        }
        break;
    case STATE_MODEL:
        if (deleteTasks != 0) {
            mData.mModelPuppeteer->DeleteTask();
            mData.mModelPuppeteer = 0;
        }
        break;
    default:
        break;
    }
    mData.mCharaPuppeteer = 0;
    mState = STATE_NONE;
}

int Actor::check() const {
    if (mState == STATE_WORLD) {
        return 1;
    }
    if (mData.mCharaPuppeteer == 0) {
        return 1;
    }
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        if (!mData.mCharaPuppeteer->GetObject()->IsQueriedTask()) {
            return 0;
        }
        if (mData.mCharaPuppeteer->GetObject()->IsLoadingArms() != 0) {
            return 0;
        }
        if (mData.mCharaPuppeteer->GetObject()->mLoadState != CharaTask::LOAD_STATE_READY) {
            return 0;
        }
        break;
    case STATE_MODEL:
        if (mData.mModelPuppeteer->GetObject()->IsLoading() != 0) {
            return 0;
        }
        break;
    case STATE_DUMMY:
        return 1;
    }
    return 1;
}

inline CharaTask* Actor::GetCharaObject() const {
    return mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject() : 0;
}

// The first test is inferred: the caller has done it already, so the game shows it only in the registers of
// 0x8000EE8C.
inline int Actor::IsLoadingProtector() const {
    if (mLoadingProtectors.empty()) {
        return 0;
    }
    for (unsigned int i = 0; i < mLoadingProtectors.size(); i++) {
        if (mLoadingProtectors[i]->IsLoading()) {
            return 1;
        }
    }
    return 0;
}

void Actor::Update() {
    if (mData.mCharaPuppeteer == 0) {
        return;
    }
    if (GetState() == STATE_WORLD) {
        return;
    }
    if (GetIsUnused() == 1) {
        return;
    }
    CharaTask* chara = GetChara();
    if (chara != 0 && mOwner->GetState() == Event::Sequence::STATE_PLAYING) {
        int frame = mOwner->mFrame;
        float sum = 0.0f;
        int count = 0;
        for (int i = 0; i < 3; i++) {
            if (mMotionActions[i] != 0) {
                sum += mMotionActions[i]->GetForce(mMotionActions[i]->GetRate(frame));
                count++;
            }
        }
        if (count >= 2) {
            atn::Model* model = GetModel();
            model->SetActiveSetNum(3);
            for (int i = 0; i < 3; i++) {
                if (mMotionActions[i] == 0) {
                    model->SetMotionWeight(i, 0.0f);
                } else {
                    model->SetMotionWeight(i, mMotionActions[i]->GetForce(mMotionActions[i]->GetRate(frame)) / sum);
                }
            }
        }
    }
    if (GameTask::instance_ == 0 && chara != 0) {
        if (Manager::s_Instance->mSimulateWave) {
            if (mOwner->GetState() == Event::Sequence::STATE_PLAYING) {
                if (!chara->CheckFlag(CharaTask::CHARA_FLAG_SWIM)) {
                    chara->SetFlag(CharaTask::CHARA_FLAG_SWIM);
                }
            } else if (chara->CheckFlag(CharaTask::CHARA_FLAG_SWIM)) {
                chara->ClearFlag(CharaTask::CHARA_FLAG_SWIM);
            }
        } else if (chara->CheckFlag(CharaTask::CHARA_FLAG_SWIM)) {
            chara->ClearFlag(CharaTask::CHARA_FLAG_SWIM);
        }
    }
    if (!mLoadingProtectors.empty() && !IsLoadingProtector()) {
        chara = mData.mCharaPuppeteer->GetObject();
        for (unsigned int i = 0; i < mLoadingProtectors.size(); i++) {
            chara->SetProtector(mLoadingProtectors[i]->mKind, mLoadingProtectors[i]);
            mLoadingProtectors[i]->CreateMatrixMap();
        }
        mLoadingProtectors.clear();
    }
}

void Actor::SaveState() {
    if (mFlag.mIsSaved == 1) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        mMotionActions[i] = 0;
    }
    mStartRotation = atn::constant::VEC3_ZERO;
    mHeadingRotation = atn::constant::VEC3_ZERO;
    mHeadingPosition = atn::constant::VEC3_ZERO;
    mEyesRotation = atn::constant::VEC3_ZERO;
    mEyesPosition = atn::constant::VEC3_ZERO;
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA: {
        if (GetIsUnused() == 1) {
            break;
        }
        mFlag.mSavedCtrlMode = mData.mCharaPuppeteer->GetObject()->GetCtrlMode();
        if (mFlag.mSavedCtrlMode == CharaTask::CONTROL_MODE_PROGRAM) {
            mData.mCharaPuppeteer->GetObject()->SetProgramControl(0);
        }
        mFlag.mSavedFreeze = mData.mCharaPuppeteer->GetObject()->IsFreezeTask();
        mFlag.mSavedPause = (mData.mCharaPuppeteer->GetObject()->GetFlags() & atn::Task::TASK_FLAG_PAUSE) ==
            atn::Task::TASK_FLAG_PAUSE;
        mFlag.mSavedVisible = mData.mCharaPuppeteer->GetObject()->IsVisible() ? 1 : 0;
        mFlag.mSavedColli = !mData.mCharaPuppeteer->GetObject()->IsFreezeTask() &&
                      (mData.mCharaPuppeteer->GetObject()->GetColliCapsule()->GetFlags() & atn::ColliBase::FLAG_ACTIVE);
        mFlag.mSavedNoGravity =
            mData.mCharaPuppeteer->GetObject()->GetStatus()->mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY);
        mFlag.mSavedModelEffect = mData.mCharaPuppeteer->GetObject()->GetModelEfpPlaying() != 0;
        mFlag.mSavedMotionEffect = mData.mCharaPuppeteer->GetObject()->mMotionCommand.IsEnabled() != 0;
        mSavedState.mNodeVars = mData.mCharaPuppeteer->GetObject()->GetModel()->mNodeVariations;
        mSavedState.mArms = mData.mCharaPuppeteer->GetObject()->mArmsNo;
        mSavedState.mPosition = mData.mCharaPuppeteer->GetObject()->GetPosition();
        mSavedState.mRotation = mData.mCharaPuppeteer->GetObject()->GetRotation();
        atn::static_vector<atn::PBoneInterface*, 8>& bones = mData.mCharaPuppeteer->GetObject()->GetModel()->mPBones;
        mSavedState.mBoneEnabled.clear();
        for (int i = 0; i < (int)bones.size(); i++) {
            mSavedState.mBoneEnabled.push_back(bones[i]->IsEnabled());
        }
        mData.mCharaPuppeteer->GetObject()->SetControlMode(CharaTask::CONTROL_MODE_EVENT);
        mData.mCharaPuppeteer->GetObject()->FreezeTask();
        mData.mCharaPuppeteer->GetObject()->SetTaskPause(1);
        mData.mCharaPuppeteer->GetObject()->SetBodyVisible(1);
        mData.mCharaPuppeteer->GetObject()->GetColliCapsule()->SetFlags(atn::ColliBase::FLAG_ACTIVE);
        mData.mCharaPuppeteer->GetObject()->GetStatus()->mBaseParam.ClearFlag(CharaParamBase::FLAG_NO_GRAVITY);
        mData.mCharaPuppeteer->GetObject()->StopMove();
        mData.mCharaPuppeteer->GetObject()->GetSightControl().ClearTarget(0.3f);
        mData.mCharaPuppeteer->GetObject()->GetFaceControl().ClearMotion(false);
        if (mData.mCharaPuppeteer->GetObject()->GetInWater()) {
            mData.mCharaPuppeteer->GetObject()->mInWater = 0;
        }
        if (mData.mCharaPuppeteer->GetObject()->GetGuard()) {
            mData.mCharaPuppeteer->GetObject()->SetGuard(0);
        }
        mData.mCharaPuppeteer->GetObject()->SetLookTarget(0);
        if (mData.mCharaPuppeteer->GetObject()->GetHide()) {
            mData.mCharaPuppeteer->GetObject()->EndHide();
            if (mData.mCharaPuppeteer->GetObject()->mType == CharaTask::TYPE_PLAYER) {
                mSavedState.mArms = mData.mCharaPuppeteer->GetObject()->mArmsNo;
            }
        }
        if (mData.mCharaPuppeteer->GetObject()->GetCrouch()) {
            mData.mCharaPuppeteer->GetObject()->SetCrouch(0);
            if (mData.mCharaPuppeteer->GetObject()->mType == CharaTask::TYPE_PLAYER) {
                mSavedState.mArms = mData.mCharaPuppeteer->GetObject()->mArmsNo;
            }
        }
        if (mData.mCharaPuppeteer->GetObject()->mCarriedChara != 0) {
            mData.mCharaPuppeteer->GetObject()->SetCarriedChara(0, 1);
        }
        mData.mCharaPuppeteer->GetObject()->EndAttractHate(0);
        if (mData.mCharaPuppeteer->GetObject()->HasCannonball()) {
            mData.mCharaPuppeteer->GetObject()->ReleaseCannonball();
        }
        CharaTask* chara = mData.mCharaPuppeteer->GetObject();
        if (chara->mSeatChara != 0) {
            chara->LeaveSeat(0);
            chara->mSeatChara->Deactivate();
        }
        mReturnMotionNo = -1;
        break;
    }
    case STATE_GIMMICK:
        mFlag.mSavedFreeze = mData.mGimmick->IsFreezeTask();
        mFlag.mSavedPause = mData.mGimmick->IsPausedTask();
        mFlag.mSavedVisible = mData.mGimmick->GetVisible() != 0;
        break;
    }
    mFlag.mIsSaved = 1;
}

// Moves the camera of the game up, inlined in Event::Actor::RestoreState.
static inline void SetCameraHeight(float height) {
    GameCamera::ProgramOffset offset;
    offset.mPosition.y = height;
    GameTask::instance_->GetCamera().SetProgramOffset(offset);
}

void Actor::RestoreState() {
    if (!mFlag.mIsSaved) {
        return;
    }
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA: {
        if (mFlag.mIsUnused == 1) {
            break;
        }
        atn::Task* task = mData.mCharaPuppeteer->GetObject();
        if (GetSavedFreeze() == 1) {
            task->FreezeTask();
        } else {
            task->MeltTask();
        }
        mData.mCharaPuppeteer->GetObject()->SetTaskPause(mFlag.mSavedPause);
        mData.mCharaPuppeteer->GetObject()->SetVisible(mFlag.mSavedVisible);
        mData.mCharaPuppeteer->GetObject()->GetColliCapsule()->SetFlag(atn::ColliBase::FLAG_ACTIVE,
                                                                  mFlag.mSavedColli == 1);
        if (mFlag.mSavedNoGravity == 1) {
            mData.mCharaPuppeteer->GetObject()->GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GRAVITY);
        } else {
            mData.mCharaPuppeteer->GetObject()->GetStatus()->mBaseParam.ClearFlag(CharaParamBase::FLAG_NO_GRAVITY);
        }
        if (mFlag.mSavedModelEffect == 1) {
            mData.mCharaPuppeteer->GetObject()->PlayModelEfp();
        } else {
            mData.mCharaPuppeteer->GetObject()->StopModelEfp(0);
        }
        mData.mCharaPuppeteer->GetObject()->mMotionCommand.mEnabled = GetSavedMotionEffect() == 1;
        if (mFlag.mSavedCtrlMode == CharaTask::CONTROL_MODE_PROGRAM) {
            mData.mCharaPuppeteer->GetObject()->SetControlMode(mFlag.mSavedCtrlMode);
            mData.mCharaPuppeteer->GetObject()->ResetControl(1, 1, 1);
        } else {
            mData.mCharaPuppeteer->GetObject()->SetControlMode(mFlag.mSavedCtrlMode);
        }

        atn::Model* model = mData.mCharaPuppeteer->GetObject()->GetModel();
        for (int i = 0; i < 6; i++) {
            if (model->GetMotionNo(i) >= MOTION_EVENT_FIRST && model->GetMotionNo(i) <= MOTION_EVENT_LAST) {
                model->SetMotion(i, mData.mCharaPuppeteer->GetObject()->GetBaseMotions(CharaTask::BASE_MOTION_WAIT),
                                 1.0f, 1, 0, 0.1f, 1);
            }
            model->mMotionSets[i].mBlendSpeed = 0.1f;
        }
        if ((mData.mCharaPuppeteer->GetObject()->mType == CharaTask::TYPE_PLAYER ||
             mData.mCharaPuppeteer->GetObject()->mType == CharaTask::TYPE_FRIEND) &&
            mData.mCharaPuppeteer->GetObject()->IsDead()) {
            model->SetMotion(0, MOTION_ID::CH_DDA00A, 1.0f, 0, 0, 0.1f, 1);
            model->SetMotionFrame(0, model->GetMotionEndFrame(0));
        }
        model->ClearMotion(4, 0.0f);
        model->ClearMotion(3, 0.0f);
        mData.mCharaPuppeteer->GetObject()->GetFaceControl().ClearMotion(true);
        model->SetNodeVariations(mSavedState.mNodeVars);
        mData.mCharaPuppeteer->GetObject()->SetMotionMoveFlags(0, 0, 0);
        for (int i = MOTION_EVENT_FIRST; i <= MOTION_EVENT_LAST; i++) {
            model->ReleaseMotion(i);
        }
        model->SetNodeVisible("op_hand_line", 0);
        EndHeading(0.3f);
        EndEyes(0.3f);
        mData.mCharaPuppeteer->GetObject()->GetFaceControl().mHoldBlink = 0;
        atn::LipSyncControl* lipSync = &mData.mCharaPuppeteer->GetObject()->GetLipControl();
        lipSync->mData = 0;
        lipSync->mPosition = 0.0f;
        if (mSavedState.mArms == -1) {
            mData.mCharaPuppeteer->GetObject()->RemoveArms(0);
        } else {
            mData.mCharaPuppeteer->GetObject()->ChangeArms(mSavedState.mArms, 0, 0);
        }
        if (mOwner->mFlag.mBackupLoc) {
            mData.mCharaPuppeteer->GetObject()->SetPosition(mSavedState.mPosition);
            mData.mCharaPuppeteer->GetObject()->SetRotation(mSavedState.mRotation);
            mData.mCharaPuppeteer->GetObject()->CalcBaseMatrix();
            mData.mCharaPuppeteer->GetObject()->GetModel()->CalcMatrixStack(0);
            mData.mCharaPuppeteer->GetObject()->UpdateEquipModels(0.0f);
        }
        mData.mCharaPuppeteer->GetObject()->mSkipBlend = 1;
        int i;
        atn::static_vector<atn::PBoneInterface*, 8>& bones = mData.mCharaPuppeteer->GetObject()->GetModel()->mPBones;
        for (i = 0; i < (int)bones.size(); i++) {
            bones[i]->SetEnabled(mSavedState.mBoneEnabled[i]);
        }
        CharaTask* chara = mData.mCharaPuppeteer->GetObject();
        if (chara->HasSeatChara()) {
            chara->mSeatChara->Activate();
            // By number: GetNodeMatrix("seatpoint") would put 0x800132EC behind this function. The form is inferred.
            atn::Model* seatModel = chara->mSeatChara->GetModel();
            atn::Matrix3x4* seat = seatModel->GetNodeMatrix(seatModel->GetNodeNoByName("seatpoint", 0));
            if (seat != 0) {
                chara->SetAttachMatrix(seat);
            }
            SetCameraHeight(10.0f);
        }
        mResetHeading = 1;
        mResetEyes = 1;
        mResetNodes = 1;
        mResetMaterials = 1;
        break;
    }
    case STATE_GIMMICK:
        {
            atn::Task* task = mData.mGimmick;
            if (mFlag.mSavedFreeze == 1) {
                task->FreezeTask();
            } else {
                task->MeltTask();
            }
        }
        mData.mGimmick->SetTaskPause(mFlag.mSavedPause);
        mData.mGimmick->mVisible = mFlag.mSavedVisible;
        break;
    }
    mFlag.mIsSaved = 0;
}

void Actor::SetPosition(const atn::Vector3& position) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->GetObject()->SetPosition(position);
        break;
    case STATE_GIMMICK:
        mData.mGimmick->SetPosition(position);
        break;
    case STATE_MODEL: {
        atn::Matrix3x4 matrix(mData.mModelPuppeteer->GetObject()->GetMatrix());
        matrix.SetTranslation(position);
        mData.mModelPuppeteer->GetObject()->SetMatrix(matrix);
        mData.mModelPuppeteer->GetObject()->CalcMatrixStack(0);
        break;
    }
    case STATE_DUMMY:
        mData.mDummy->SetPosition(position);
        break;
    }
}

atn::Vector3 Actor::GetPosition() const {
    switch (mState) {
    case STATE_WORLD:
        return atn::constant::VEC3_ZERO;
    case STATE_PLAYER:
    case STATE_CHARA:
        if (mData.mCharaPuppeteer != 0) {
            return mData.mCharaPuppeteer->GetObject()->GetPosition();
        }
    case STATE_GIMMICK:
        if (mData.mGimmick != 0) {
            return mData.mGimmick->GetPosition();
        }
    case STATE_MODEL:
        if (mData.mModelPuppeteer != 0) {
            return mData.mModelPuppeteer->GetObject()->GetMatrix().GetTranslation();
        }
    case STATE_DUMMY:
        if (mData.mDummy != 0) {
            return mData.mDummy->GetPosition();
        }
    }
    return atn::constant::VEC3_ZERO;
}

void Actor::SetRotation(const atn::Vector3& rotation) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->GetObject()->SetRotation(rotation);
        break;
    case STATE_GIMMICK:
        mData.mGimmick->SetRotation(rotation);
        break;
    case STATE_MODEL: {
        atn::Matrix3x4 matrix = atn::EulerMatrix(rotation);
        matrix.SetTranslation(mData.mModelPuppeteer->GetObject()->GetMatrix().GetTranslation());
        mData.mModelPuppeteer->GetObject()->SetMatrix(matrix);
        mData.mModelPuppeteer->GetObject()->CalcMatrixStack(0);
        break;
    }
    case STATE_DUMMY:
        mData.mDummy->SetRotation(rotation);
        break;
    }
}

atn::Vector3 Actor::GetRotation() const {
    switch (mState) {
    case STATE_WORLD:
        return atn::constant::VEC3_ZERO;
    case STATE_PLAYER:
    case STATE_CHARA:
        if (mData.mCharaPuppeteer != 0) {
            return mData.mCharaPuppeteer->GetObject()->GetRotation();
        }
        break;
    case STATE_GIMMICK:
        if (mData.mGimmick != 0) {
            return mData.mGimmick->mRotation;
        }
        break;
    case STATE_MODEL:
        if (mData.mModelPuppeteer != 0) {
            return -atn::GetRotationFromDirection(mData.mModelPuppeteer->GetObject()->GetMatrix().GetRow2());
        }
        break;
    case STATE_DUMMY:
        if (mData.mDummy != 0) {
            return mData.mDummy->GetRotation();
        }
        break;
    }
    return atn::constant::VEC3_ZERO;
}

void Actor::SetParentMatrix(const atn::Matrix3x4* parent, int useTranslation, int useRotation,
                            atn::Matrix3x4& local) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->SetLocalMatrix(local);
        mData.mCharaPuppeteer->SetParentMatrix(parent, useTranslation, useRotation);
        break;
    case STATE_GIMMICK:
        return;
    case STATE_MODEL:
        mData.mModelPuppeteer->SetParentMatrix(parent, useTranslation, useRotation);
        break;
    case STATE_DUMMY:
        return;
    }
}

atn::Vector3 Actor::GetDirection() const {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        return mData.mCharaPuppeteer->GetObject()->GetDirection();
    case STATE_GIMMICK:
        return mData.mGimmick->GetDirection();
    case STATE_MODEL:
        return mData.mModelPuppeteer->GetObject()->GetMatrix().GetRow2();
    case STATE_DUMMY:
        return mData.mDummy->GetDirection();
    }
    return atn::constant::VEC3_ZERO;
}

void Actor::SetRotationY(float angle) {
    atn::Vector3 rotation(0.0f, 0.0f, 0.0f);
    rotation.y = angle;
    SetRotation(rotation);
}

float Actor::GetRotationY() const {
    switch (mState) {
    case STATE_WORLD:
        return 0.0f;
    case STATE_PLAYER:
    case STATE_CHARA:
        return mData.mCharaPuppeteer->GetObject()->GetRotation().y;
    case STATE_GIMMICK:
        return mData.mGimmick->mRotation.y;
    }
    return 0.0f;
}

unsigned int Actor::GetProtectorPartNum() {
    return 8;
}

// The set of the model that plays the motion, set if the part does not tell it.
static int GetMotionSet(atn::Model* model, int part, int motionNo, int set) {
    switch (part) {
    case Actor::MOTION_PART_ALL: {
        const atn::Motion* motion = model->GetMotion(motionNo);
        if (motion != 0) {
            if (motion->mHandle.GetMotionSet() == 4) {
                return 4;
            }
            return set;
        }
        break;
    }
    case Actor::MOTION_PART_LOWER:
        return set;
    case Actor::MOTION_PART_UPPER:
        return 3;
    case Actor::MOTION_PART_NODES:
        return 4;
    }
    return set;
}

void Actor::SetMotion(int part, int motionNo, int loop, int blend, Sequence* sequence, int set, int movesEyes,
                      float speed, float frame) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA: {
        atn::Model* model = GetModel();
        if (motionNo >= MOTION_EVENT_FIRST && motionNo <= MOTION_EVENT_LAST) {
            MotionData* data = sequence->mMotions.Find(motionNo);
            if (data == 0) {
                return;
            }
            model->CopyMotion(motionNo, *data->GetMotion());
        }
        set = GetMotionSet(model, part, motionNo, set);
        model->SetActiveSetNum(1);
        model->SetMotionWeight(set, 1.0f);
        model->SetMotion(set, motionNo, 0.0f, loop, 1, 0.1f, movesEyes);
        model->SetMotionSpeed(set, speed);
        model->mMotionSets[set].mBlendSpeed = blend == 0 ? 1.0f : 1.0f / blend;
        model->SetMotionFrame(set, frame);
        break;
    }
    case STATE_GIMMICK: {
        if (motionNo < MOTION_EVENT_FIRST) {
            break;
        }
        atn::Model* model = GetModel();
        MotionData* data = sequence->mMotions.Find(motionNo);
        model->CopyMotion(motionNo - MOTION_EVENT_FIRST + GIMMICK_MOTION_ID::GM_EV01, *data->GetMotion());
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, motionNo - MOTION_EVENT_FIRST + GIMMICK_MOTION_ID::GM_EV01, 0.0f, loop, 1, 0.1f, 1);
        model->SetMotionSpeed(0, speed);
        // BUG: blend can be 0, the two other cases test it.
        model->mMotionSets[0].mBlendSpeed = 1.0f / blend;
        model->SetMotionFrame(0, frame);
        break;
    }
    case STATE_MODEL: {
        if (motionNo < MOTION_EVENT_FIRST) {
            break;
        }
        int index = motionNo - MOTION_EVENT_FIRST;
        atn::Model* model = GetModel();
        MotionData* data = sequence->mMotions.Find(motionNo);
        model->CopyMotion(index, *data->GetMotion());
        mReturnMotionNo = model->GetMotionNo(0);
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotion(0, index, 0.0f, loop, 1, 0.1f, movesEyes);
        model->SetMotionSpeed(0, speed);
        model->mMotionSets[0].mBlendSpeed = blend == 0 ? 1.0f : 1.0f / blend;
        model->SetMotionFrame(0, frame);
        break;
    }
    }
}

void Actor::SetFacialMotion(int motionNo, Sequence* sequence, int eyes, int neck, int hair, float maxBlend) {
    if (mState != STATE_PLAYER && mState != STATE_CHARA) {
        return;
    }
    CharaTask* chara = GetCharaObject();
    if (chara != 0) {
        atn::Model* model = GetModel();
        if (motionNo >= MOTION_EVENT_FIRST && motionNo <= MOTION_EVENT_LAST) {
            MotionData* data = sequence->mMotions.Find(motionNo);
            if (data == 0) {
                return;
            }
            model->CopyMotion(motionNo, *data->GetMotion());
        }
        // Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
        bool useEyes = eyes ? true : false;
        bool useNeck = neck ? true : false;
        bool useHair = hair ? true : false;
        chara->GetFaceControl().SetMotion(motionNo, useEyes, useNeck, useHair, maxBlend, 0.0f);
    }
}

void Actor::SetStandardMotion(int index, int loop, int blend, float speed, float frame) {
    if (mState != STATE_PLAYER && mState != STATE_CHARA) {
        return;
    }
    int motionNo = mData.mCharaPuppeteer->GetObject()->GetBaseMotions(index);
    atn::Model* model = GetModel();
    mReturnMotionNo = model->GetMotionNo(0);
    model->SetActiveSetNum(1);
    model->SetMotionWeight(0, 1.0f);
    model->SetMotion(0, motionNo, 0.0f, loop, 1, 0.1f, 1);
    model->SetMotionSpeed(0, speed);
    model->mMotionSets[0].mBlendSpeed = blend == 0 ? 1.0f : 1.0f / blend;
    model->SetMotionFrame(0, frame);
}

void Actor::FitMotionSpeed(float speed, int motionNo) {
    if (mState != STATE_PLAYER && mState != STATE_CHARA) {
        return;
    }
    atn::Model* model = mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject()->GetModel() : 0;
    const atn::Motion* motion = model->GetMotion(motionNo);
    const db::MotionSpeed* motionSpeed = motion != 0 ? FindMotionSpeed(motion->mHandle.GetName()) : 0;
    model->SetMotionSpeed(0, motionSpeed != 0 ? speed / motionSpeed->mSpeed : 0.0f);
}

void Actor::EndMotion(int part, int motionNo, int blend) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA: {
        atn::Model* model = GetModel();
        int set = GetMotionSet(model, part, motionNo, 0);
        if (set == 3 || set == 4) {
            model->ClearMotion(set, 1.0f / blend);
        } else {
            model->SetActiveSetNum(1);
            model->SetMotionWeight(0, 1.0f);
            model->SetMotionSpeed(0, 1.0f);
            model->mMotionSets[0].mBlendSpeed = 1.0f / blend;
            model->SetMotion(0, mReturnMotionNo != -1 ? mReturnMotionNo : MOTION_ID::CH_WTN00, 0.0f, 1, 1, 0.1f, 1);
        }
        break;
    }
    case STATE_MODEL: {
        if (part != MOTION_PART_ALL) {
            break;
        }
        atn::Model* model = GetModel();
        model->SetActiveSetNum(1);
        model->SetMotionWeight(0, 1.0f);
        model->SetMotionSpeed(0, 1.0f);
        model->mMotionSets[0].mBlendSpeed = 1.0f / blend;
        model->SetMotion(0, mReturnMotionNo == -1 ? 0 : mReturnMotionNo, 0.0f, 1, 1, 0.1f, 1);
        break;
    }
    }
}

void Actor::SetRefMatrix(int useMotionMove) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->SetMotionMoveFlags(useMotionMove, useMotionMove, 0);
    }
}

void Actor::SetVisible(int visible) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->GetObject()->SetBodyVisible(visible);
        break;
    case STATE_GIMMICK:
        mData.mGimmick->mVisible = visible;
        break;
    case STATE_MODEL:
        mData.mModelPuppeteer->SetVisible(visible);
        break;
    }
}

void Actor::SetCollision(int enable) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetColliCapsule()->SetFlag(atn::ColliBase::FLAG_ACTIVE, enable);
    }
}

const atn::ColliBase* Actor::GetColli() const {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        return mData.mCharaPuppeteer->GetObject()->GetColliCapsule();
    }
    return 0;
}

void Actor::SetModelEffect(int play) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        if (play) {
            mData.mCharaPuppeteer->GetObject()->PlayModelEfp();
        } else {
            mData.mCharaPuppeteer->GetObject()->StopModelEfp(0);
        }
    }
}

void Actor::SetGimmickState(int state, int force) {
    if (mState != STATE_GIMMICK) {
        return;
    }
    if (force) {
        mData.mGimmick->SetGimmickState(state);
    } else {
        gmk::ScriptParam param(state);
        mData.mGimmick->ScriptTrigger(&param);
    }
}

void Actor::SetMotionCommand(int enable) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->GetObject()->mMotionCommand.mEnabled = enable != 0;
        break;
    case STATE_GIMMICK: {
        GimmickCommon* gimmick = mData.mGimmick;
        gimmick->mMotionCommand.mEnabled = enable;
        if (gimmick->mStateCommand != 0) {
            gimmick->mStateCommand->mEnabled = enable;
        }
        break;
    }
    }
}

void Actor::SetMotionSound(int enable) {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        mData.mCharaPuppeteer->GetObject()->mMotionCommand.mSeEnabled = enable != 0;
        break;
    case STATE_GIMMICK: {
        GimmickCommon* gimmick = mData.mGimmick;
        gimmick->mMotionCommand.mSeEnabled = enable;
        if (gimmick->mStateCommand != 0) {
            gimmick->mStateCommand->mSeEnabled = enable;
        }
        break;
    }
    }
}

int Actor::HasEquipment(int category, int number) const {
    if (category == -1 || number == -1) {
        return 0;
    }
    // The original reads from address 0 here if the map does not have the character of the scene.
    if (GetChara() == 0) {
        return 0;
    }
    atn::static_vector<Arms*, 8>& arms = mData.mCharaPuppeteer->GetObject()->GetArmsList();
    for (int i = 0; i < (int)arms.size(); i++) {
        // BUG: the number is not compared.
        if (category == arms[i]->GetCategory()) {
            return 1;
        }
    }
    return 0;
}

void Actor::Equip(int category, int number) {
    if (mState != STATE_PLAYER && mState != STATE_CHARA) {
        return;
    }
    if (category == -1) {
        if (mData.mCharaPuppeteer->GetObject()->HasMainArms()) {
            mData.mCharaPuppeteer->GetObject()->RemoveArms(0);
        }
    } else {
        HasEquipment(category, number);
        int i;
        atn::static_vector<Arms*, 8>& arms = mData.mCharaPuppeteer->GetObject()->mArms;
        for (i = 0; i < (int)arms.size(); i++) {
            if (category == arms[i]->GetCategory()) {
                mData.mCharaPuppeteer->GetObject()->ChangeArms(i, 0, 0);
                return;
            }
        }
    }
}

// Removed by the linker. Reconstructed from the strings "", "pc101_", "up_", "lo_", "wa_", "ga_" and ".chr" at
// 0x8072F983 and from mLoadingProtectors, which 0x8000EE8C empties but nothing fills; the name and body are not proven.
// Modelled on the armor of the constructor of CharaTask.
void Actor::ChangeProtector(int kind, const char* name) {
    CharaTask* chara = GetChara();
    if (chara == 0) {
        return;
    }
    Protector* parts = new (MEMORY_TAG_0, "", "", 0) Protector(kind, -1, 0, chara, 0, 0, 0, 1, 1);
    std::string file("pc101_");
    switch (kind) {
    case EquipParam::CATEGORY_UPPER:
        file += "up_";
        break;
    case EquipParam::CATEGORY_LOWER:
        file += "lo_";
        break;
    case EquipParam::CATEGORY_UPPER_2:
        file += "wa_";
        break;
    case EquipParam::CATEGORY_LOWER_2:
        file += "ga_";
        break;
    }
    file += name;
    file += ".chr";
    parts->LoadRequest(file.c_str());
    mLoadingProtectors.push_back(parts);
}

CharaTask* Actor::GetChara() {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        return mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject() : 0;
    }
    return 0;
}

const CharaTask* Actor::GetChara() const {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        return mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject() : 0;
    }
    return 0;
}

atn::Model* Actor::GetModel() {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        return mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject()->GetModel() : 0;
    case STATE_GIMMICK:
        return mData.mGimmick != 0 ? mData.mGimmick->GetCurrentModel() : 0;
    case STATE_MODEL:
        return mData.mModelPuppeteer != 0 ? mData.mModelPuppeteer->GetObject() : 0;
    case STATE_DUMMY:
    case STATE_WORLD:
        return 0;
    }
    return 0;
}

const atn::Model* Actor::GetModel() const {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        return mData.mCharaPuppeteer != 0 ? mData.mCharaPuppeteer->GetObject()->GetModel() : 0;
    case STATE_GIMMICK:
        return mData.mGimmick != 0 ? mData.mGimmick->GetCurrentModel() : 0;
    case STATE_MODEL:
        return mData.mModelPuppeteer != 0 ? mData.mModelPuppeteer->GetObject() : 0;
    case STATE_DUMMY:
    case STATE_WORLD:
        return 0;
    }
    return 0;
}

const atn::Matrix3x4* Actor::GetNodeMatrix(unsigned int nodeId) const {
    switch (mState) {
    case STATE_PLAYER:
    case STATE_CHARA:
        if (nodeId != 0) {
            return mData.mCharaPuppeteer->GetObject()->GetModel()->GetNodeMatrixByCrc(nodeId);
        }
        return &mData.mCharaPuppeteer->GetObject()->GetModel()->GetMatrix();
    case STATE_GIMMICK:
        if (nodeId != 0) {
            return mData.mGimmick->GetCurrentModel()->GetNodeMatrixByCrc(nodeId);
        }
        return &mData.mGimmick->GetCurrentModel()->GetMatrix();
    case STATE_MODEL:
        if (nodeId != 0) {
            return mData.mModelPuppeteer->GetObject()->GetNodeMatrixByCrc(nodeId);
        }
        return &mData.mModelPuppeteer->GetObject()->GetMatrix();
    case STATE_DUMMY:
        return &mData.mDummy->GetMatrix();
    }
    return 0;
}

// Removed by the linker. Reconstructed from the place of Vector3::operator+= (0x80012C88): it stands in front of
// 0x80012CBC, so a function between 0x80012AC4 and 0x80012CBC used it first, and nothing else that is new.
// Modelled on ActionActorHeading::Update (0x80555B88), which writes it out; the name and body are not proven.
void Actor::LookAtNode(const Actor* target, unsigned int nodeId, const atn::Vector3& offset, float speed) {
    atn::Vector3 goal = target->GetPosition();
    if (target->GetModel() != 0) {
        const atn::Matrix3x4* matrix = target->GetModel()->GetNodeMatrixByCrc(nodeId);
        if (matrix != 0) {
            goal = matrix->GetTranslation();
        }
    }
    goal += offset;
    SetHeadingPosition(goal, speed);
}

void Actor::SetHeadingRotation(const atn::Vector3& rotation, float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().SetTargetRotation(rotation, speed);
    }
}

void Actor::SetHeadingPosition(const atn::Vector3& position, float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().SetTargetPosition(position, speed);
    }
}

void Actor::EndHeading(float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().ClearTarget(speed);
    }
}

void Actor::LookAt(const Actor* target, unsigned int nodeId, const atn::Vector3& position, int isAngle,
                   const atn::Vector3& offset, int hasLimit, float speed, float limit) {
    if (mState != STATE_PLAYER && mState != STATE_CHARA) {
        return;
    }
    if (hasLimit) {
        atn::Vector3 goal(position);
        const atn::Matrix3x4* eye = GetChara()->GetModel()->GetNodeMatrix("eye_R");
        atn::Vector3 way = goal - eye->GetTranslation();
        atn::Vector3 direction(0.0f, 0.0f, way.GetLength());
        direction.Transform(atn::GetRotationMatrix(*eye));
        atn::Vector3 goalRotation = atn::GetRotationFromDirection(position - eye->GetTranslation());
        float angleX = atn::NormalizeAngle(goalRotation.x - atn::GetRotationFromDirection(direction).x);
        float angleY = atn::NormalizeAngle(goalRotation.y - atn::GetRotationFromDirection(direction).y);
        if ((atn::Fabs(angleX) <= limit && atn::Fabs(angleY) <= limit) ||
            atn::Abs(limit) < FLT_EPSILON) {
            goal = position;
        } else {
            atn::Vector3 rotation(limit, limit, 0.0f);
            if (atn::Fabs(angleX) <= limit) {
                rotation.x = angleX;
            } else if (angleX <= 0.0f) {
                rotation.x *= -1.0f;
            }
            if (atn::Fabs(angleY) <= limit) {
                rotation.y = angleY;
            } else if (angleY <= 0.0f) {
                rotation.y *= -1.0f;
            }
            direction.Transform(atn::EulerMatrix(rotation));
            goal = eye->GetTranslation() + direction;
        }
        if (offset != atn::constant::VEC3_ZERO) {
            atn::Vector3 origin = GetPosition();
            atn::Vector3 way = goal - origin;
            way.Transform(atn::EulerMatrix(offset));
            goal = origin + way;
        }
        SetEyesPosition(goal, speed);
    } else if (target->GetModel() != 0) {
        const atn::Matrix3x4* matrix = target->GetModel()->GetNodeMatrixByCrc(nodeId);
        if (matrix == 0) {
            return;
        }
        atn::Vector3 point(0.0f, 0.0f, 0.0f);
        if (isAngle) {
            atn::Vector3 way(0.0f, 0.0f, 0.0f);
            if (position != atn::constant::VEC3_ZERO) {
                atn::Vector3 origin = GetPosition();
                way = matrix->GetTranslation() - origin;
                way.Transform(atn::EulerMatrix(position));
                way += origin;
                way -= matrix->GetTranslation();
                point = way;
            }
        } else {
            point += position;
        }
        if (offset != atn::constant::VEC3_ZERO) {
            atn::Vector3 way(0.0f, 0.0f, 0.0f);
            atn::Vector3 origin = GetPosition();
            way = matrix->GetTranslation() + point - origin;
            way.Transform(atn::EulerMatrix(offset));
            way += origin;
            way -= matrix->GetTranslation();
            point = way;
        }
        SetEyesNode(matrix, point, speed);
    } else {
        atn::Vector3 origin = GetPosition();
        atn::Vector3 goal = target->GetPosition();
        if (isAngle) {
            goal = position + offset;
            SetEyesRotation(goal, speed);
        } else {
            goal += position;
            if (offset != atn::constant::VEC3_ZERO) {
                atn::Vector3 way = goal - origin;
                way.Transform(atn::EulerMatrix(offset));
                goal = origin + way;
            }
            SetEyesPosition(goal, speed);
        }
    }
}

void Actor::SetEyesRotation(const atn::Vector3& rotation, float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().SetEyeRotation(rotation, speed);
    }
}

void Actor::SetEyesPosition(const atn::Vector3& position, float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().SetEyeTargetPoint(position, speed);
    }
}

void Actor::SetEyesNode(const atn::Matrix3x4* matrix, const atn::Vector3& offset, float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().SetEyeNode(matrix, offset, speed);
    }
}

void Actor::EndEyes(float speed) {
    if (mState == STATE_PLAYER || mState == STATE_CHARA) {
        mData.mCharaPuppeteer->GetObject()->GetSightControl().ClearEyeTarget(speed);
    }
}

void Actor::ResetMaterials() {
    mStartColors.clear();
    mStartVisibles.clear();
    atn::ModelChunk* chunk = mData.mCharaPuppeteer->GetObject()->GetModel()->GetChunk();
    if (chunk == 0) {
        return;
    }
    for (int i = 0; i < chunk->mMaterialCount; i++) {
        mStartColors.push_back(mOriginalColors[i]);
        mStartVisibles.push_back(mOriginalVisibles[i]);
        unsigned int crc = atn::crc32(chunk->mMaterialNames[i].name);
        atn::Material* material = mData.mCharaPuppeteer->GetObject()->GetModel()->FindMaterialByCrc(crc);
        mData.mCharaPuppeteer->GetObject()->GetModel()->SetMaterialColor(chunk->mMaterialNames[i].name,
                                                                          mOriginalColors[i],
                                                         material->GetSpecColor(), material->GetAmbColor());
    }
}

// The vtables of both stand in front of the one of Actor (0x807759B0).
template class Puppeteer<CharaTask>;
template class Puppeteer<atn::Model>;

}  // namespace Event
