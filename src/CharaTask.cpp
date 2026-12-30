#include "boost/function.h"  // before atn/Task.h and atn/Csv.h: order of the class names at 0x80737848
#include "CoopPlayers.h"
#include "CharaTask.h"

#include <algorithm>
#include <boost/bind.hpp>
#include <boost/tokenizer.hpp>
#include <float.h>
#include <macros.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "Protector.h"
#include "AIManager.h"
#include "ApplySkill.h"
#include "Arms.h"
#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "SteerVehicle.h"
#include "ChaseManager.h"
#include "ChaserNpc.h"
#include "ColliAttrManager.h"
#include "Config.h"
#include "CrowdManager.h"
#include "EnemyManager.h"
#include "EnemyQuarkStand.h"
#include "EnemyTask.h"
#include "EquipItemData.h"
#include "EventHookList.h"
#include "GameEventScript.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MapManager.h"
#include "MapPartsArea.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "SetConfig.h"
#include "SkillEffect.h"
#include "SkillEffectManager.h"
#include "SpecialEnemyBase.h"
#include "TacView.h"
#include "TownTask.h"
#include "atn/MathConstant.h"
#include "Event/Manager.h"
#include "MP/Manager2.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/ModelChunk.h"
#include "atn/ModelMaterialSet.h"
#include "atn/Motion.h"
#include "atn/MotionBuffer.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Scene.h"
#include "atn/StringUtil.h"
#include "atn/static_string.h"
#include "chr/ControlAppear.h"
#include "chr/ControlAttack.h"
#include "chr/ControlAttractHateCharge.h"
#include "chr/ControlBase.h"
#include "chr/ControlCannon.h"
#include "chr/ControlCaught.h"
#include "chr/ControlCdn.h"
#include "chr/ControlCharge.h"
#include "chr/ControlChase.h"
#include "chr/ControlCliffhang.h"
#include "chr/ControlDamage.h"
#include "chr/ControlDetect.h"
#include "chr/ControlDive.h"
#include "chr/ControlDrag.h"
#include "chr/ControlDropDown.h"
#include "chr/ControlGmk.h"
#include "chr/ControlGrapple.h"
#include "chr/ControlInteraction.h"
#include "chr/ControlLadder.h"
#include "chr/ControlLookAround.h"
#include "chr/ControlMagic.h"
#include "chr/ControlMountle.h"
#include "chr/ControlOneMotion.h"
#include "chr/ControlPushed.h"
#include "chr/ControlRide.h"
#include "chr/ControlShoot.h"
#include "chr/ControlSitting.h"
#include "chr/ControlStagger.h"
#include "chr/ControlStickByQuark.h"
#include "chr/ControlTurnQuadruped.h"
#include "chr/ControlUseSkill.h"
#include "chr/ControlWall.h"
#include "db/ArrowSet.h"
#include "db/CharaParam.h"
#include "db/ColliAttrTable.h"
#include "db/EquipParam.h"
#include "db/MapTable.h"
#include "db/MotionTable.h"
#include "db/Skill.h"
#include "db/SpText.h"
#include "db/StrategyAiTable.h"
#include "db/VoiceTable.h"
#include "gmk/Cannonball.h"
#include "gmk/Ocean.h"
#include "gmk/ScriptParam.h"
#include "gmk/WaitObject.h"
#include "tns/draw_distance.hpp"

// Argument of EventHookList::EVENT_HIT_FORCE, sizeof 0x24. The name is descriptive. The constructor (0x80151218) is
// not declared.
struct DamageEvent {
    int mHitId;               // +0x00
    atn::Vector3 mDirection;  // +0x04
    atn::Vector3 mPosition;   // +0x10
    int mTime;                // +0x1C
    unsigned int mFlags;      // +0x20
};

// Unused table, the compiler dropped it. Known only from the ten texts at 0x80737390 in front of all others: they are
// the ones that sConditionNames uses again.
// Entries with other texts would leave no trace, so the list may be incomplete.
static const char* const sBadConditionNames[] = {
    "混乱", "スロウ", "死亡", "石化", "マヒ", "擬似無敵", "暗闇", "ベトベト", "チャーム", "精神異常",
};

static const char* const sSoundNames[10] = {
    "SE_BTCOM_027", "SE_BTCOM_029", "SE_BTCOM_028", "SE_BTCOM_012", "SE_BTCOM_008",
    "SE_BTCOM_015", "SE_MB004_002", "SE_BTCOM_095", "SE_UI001_111", "SE_UI001_112",
};

static const int sAITableNumbers[] = {9101, 9101, 9101, 9101, 9101, 9101, -1};  // by GetAiKind

// 0x807375C0
static const char* const sConditionNames[34] = {
    "ポイズン", "混乱", "サイレンス", "スロウ", "スリープ", "死亡", "石化", "マヒ",
    "シェード", "弱スロウ", "レベルダウン", "HATE集中影響", "擬似無敵", "暗闇", "フラフラ", "ベトベト",
    "チャーム", "精神異常", "盾破壊", "ガードブレイク", "呪い", "味方に当たる", "弱いポイズン", "ギャザリングスロウ",
    "ストップ", "スリップ", "スキルゲージ溜まらない", "", "", "", "", "", "",
};

// Models that have the same skeleton: the second file is used instead of the first one.
static const char* const sModelNames[][2] = {
    {"np011_a00.model", "np011_a01.model"}, {"np031_a00.model", "np031_a01.model"},
    {"np036_b00.model", "np036_b01.model"}, {"np042_a00.model", "np042_a01.model"},
    {"np037_b00.model", "np037_b01.model"}, {"np010_b00.model", "np010_b01.model"},
    {"np034_a00.model", "np034_a01.model"}, {"np038_f00.model", "np038_f01.model"},
    {"np035_k00.model", "np035_k01.model"}, {"np002_c00.model", "np002_c01.model"},
    {"em102_00_bs00.model", "em102_00_bs01.model"},
};

// 0x80135384
static bool CompareSurroundChara(const CharaTask::SurroundChara& a, const CharaTask::SurroundChara& b) {
    return a.mAngle < b.mAngle;
}

// 0x8013539C, name descriptive: is there an arrow that the player can use now
static int HasUsableArrow() {
    const ArrowSet* arrowSet = GetArrowSet(GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARROW_SET));
    if (arrowSet == 0 || arrowSet->mItemIds.size() == 0) {
        const db::Skill* skills = db::GetSkillList();
        int num = db::GetSkillNum();
        for (int i = 0; i < num; i++) {
            int itemId = Inventory::instance_->FindItemIdBySkill(db::Item::CATEGORY_ARROW, skills[i].mId);
            if (itemId != 0 && Inventory::instance_->GetItemNum(itemId) > 0) {
                return 1;
            }
        }
        if (Inventory::instance_->GetItemNum(ITEM_LOTTA_RING) > 0) {
            return 1;
        }
    } else {
        for (unsigned int i = 0; i < arrowSet->mItemIds.size(); i++) {
            if (Inventory::instance_->GetItemNum(arrowSet->mItemIds[i]) > 0) {
                return 1;
            }
        }
    }
    return 0;
}

// The names of the next four functions are descriptive.
static bool IsMpTeamMode() {
    return MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetMode() == MP::GAME_MODE_TEAM;
}

// Inferred: inlined in CharaTask::UpdateStatus, whose registers ask for a function. The name is descriptive.
static bool HasEventManager() {
    return GameTask::IsEvent() && Event::Manager::GetInstance() != 0;
}

// Is the character in a town: its people have fewer motions.
static bool IsTown() {
    if (GameTask::instance_ != 0 && GameTask::instance_->IsTownMap()) {
        return true;
    }
    return TownTask::instance_ != 0;
}

// Number of motions that the model gets room for.
static int GetMotionNum(atn::Task* parent, int charaId) {
    if (charaId == db::CHARA_ID_ELZA) {
        return MOTION_ID::NUM_MOTIONS;
    }
    if (parent == CrowdManager::sInstance) {
        return MOTION_ID::CH_EV01;
    }
    return IsTown() ? MOTION_ID::CH_SK01A : MOTION_ID::NUM_MOTIONS;
}

// 0x801354B4
CharaTask::CharaTask(atn::Task* parent, int type, int charaId)
    : atn::Task(parent), mType(type), mPrevType(type), mCharaId(charaId), mScriptID(0), mParam(0), mIdTable(0),
      mAITable(0), mVoiceTable(0), mUnique(0), mMotionSet(db::GetMotionIdFromMotionName),
      mMotionSetEx(db::GetMotionIdFromMotionName), mLoadState(LOAD_STATE_NONE),
      mModel(0x800504, GetMotionNum(parent, charaId)),
      mMaterialSet(0), mWaitMotionNo(MOTION_ID::CH_WTN00), mPresetMotionSpeedRatio(1.0f), mPrevMotion(0),
      mPrevMotionFrame(-1.0f),
      mNeckNodeNo(-1), mPosition(0.0f, 0.0f, 0.0f), mRotation(0.0f, 0.0f, 0.0f), mScale(1.0f, 1.0f, 1.0f),
      mCharaFlags(0), mSavedPosition(0.0f, 0.0f, 0.0f), mCtrlMode(CONTROL_MODE_NONE), mCtrlModeSub(CTRL_SUB_SWAT_TURN),
      mPrevCtrlMode(CONTROL_MODE_NONE), mMoveSpeed(1.0f), mTurnRate(1.0f / 6.0f), mInertia(0.0f),
      mVelocity(0.0f, 0.0f, 0.0f), mTurnTwist(0.0f), mLeanTwist(0.0f), mWallPushBack(0.0f),
      mActionMode(ACTION_MODE_NORMAL), mHitId(0), mRestHitNum(0), mHitCount(0), mIsAttackNext(0), mIsMultiAttack(0),
      mIsStrongAttack(0), mIsGuardCounter(0), mAttackPowerRate(1.0f), mNoCollisionCount(0), mFallCount(0),
      mFloorAttribute(-1),
      mSkill(0), mPrevSkill(0), mShootWait(0), mShootWaitMax(1), mMainArms(0), mSubArms(0), mArmsNo(-1), mTempArms(0),
      mTempSubArms(0), mVisibleParts(-1), mPushVelocity(0.0f, 0.0f, 0.0f), mMissingMotionFlags(0),
      mHideDirection(0.0f, 0.0f, 0.0f), mHideStartNo(0), mHideEndNo(0), mHideEdgeKind(4),
      mHideSide(CharaPointMove::HIDE_SIDE_NONE), mHideFrame(0),
      mAiType(type), mAiNo(1), mTeam(-1), mPrevTeam(-1), mAttachMatrix(0), mDragger(0), mDragTarget(0), mGuardFrame(0),
      mNoGuardFrame(10000), mProgramAction(), mSkillTarget(0), mBetrayTime(0), mStoneOffset(0.0f, 0.0f, 0.0f),
      mStoneTime(-1), mStoneTimeMax(300), mDissolveTime(0), mDissolveTimeMax(0), mAimDirection(0.0f, 0.0f, 0.0f),
      mReloadTime(0), mShootCount(0), mChantFrame(0.0f), mChantTime(0.0f), mLookTarget(0), mLockOnTarget(0),
      mComboAttacker(0), mComboTime(0), mComboCount(0), mAttackedMax(1), mTargetedNum(0), mCannonball(0),
      mMotionMoveFlags(0), mSkillEffectScale(1.0f), mSurroundWait(0), mHide(0), mHideLow(0), mHideForward(1),
      mAttractHate(0), mAttractHateCharging(0), mInactive(0), mSightEnabled(1), mEventStone(0), mBoss(0),
      mNoMagicCircle(0),
      mScreenColored(0), mSavedColorMatrixEnabled(0), mModelEfpPlaying(0), mPlayerEfpPlaying(1), mIsRevivable(1),
      mDeadDone(0), mMovedAfterHideSide(1), mVaryCollisionRadius(1), mNoCollision(0), mCarried(0), mSurrounded(0),
      mGuardHeldLong(0), mTimedDissolve(0), mSkipBlend(0), mCrouch(0), mGuard(0), mGuardStance(0), mInWater(0),
      mRemote(0), mNetMoved(0), mAutoClimb(0), mCircleCombo(0), mCircleDamageUp(0), mHasBodyDamageSphere(0),
      mWaterEffectPlaying(0), mHairBackControl(0), mNoBackHairControl(0), mUseMapBrightness(0), mAiming(0),
      mUnk12A9_80(0), mReleaseTextures(0), mTempArmsLoading(0), mTexturesLoaded(1), mCurseEffectPlaying(0),
      mHasCrossbow(0), mProvoking(0), mAllowMagicCircle(0), mPathEnabled(1), mDrawCountDown(0), mUseMotionCallback(0),
      mIsHomingTarget(0), mIsFirstMagic(1),
      mSwallowed(0), mHasChanted(0), mMapEfpEnabled(1), mNoDirectionTarget(0), mNoSubArmsTurn(0), mNoDetect(0),
      mNoCull(0), mForceCrouch(0), mTransparent(0), mIgnoreCharaColli(0), mRandomMotionType(2), mRandomMotionCount(0),
      mRandomMotionInterval(100), mUpperRandomMotionInterval(100), mUpperRandomMotion(-1), mWaitOffset(0), mUnk12C4(0),
      mNoticeMarkTime(0), mSpreadReduction(0.0f), mSkillEffectFlags(0), mPointFlags(0), mVoiceWait(0), mLastVoice(0),
      mAttractAiTime(0), mAttractReactWait(0), mProvokeStartTime(0), mUpdateCount(rand() % 4), mMapEfpWait(0),
      mCarriedChara(0), mWallRunCount(0), mLastAttacker(0), mUnk13B4(1.0f), mNetMove(0.0f, 0.0f, 0.0f), mNetTurn(0.0f),
      mNetReferenceTranslation(0.0f, 0.0f, 0.0f), mBrightness(4), mPushCount(0), mSeatChara(0), mFreezeFrame(0),
      mCharaHitTime(0.0f), mDissolveHeight(20.0f) {
    if (IsNpc()) {
        mAiNo = 0;
    }
    if (type != TYPE_GIMMICK && charaId != -1) {
        mIdTable = db::GetCharaIdTableFromCharaId(mCharaId);
        if (mIdTable == 0) {
            if (atn::ErrorMessage::instance_ != 0) {
                char text[256];
                sprintf(text, "charactor not found! %s", GetCharaIdName());
                atn::ErrorMessage::instance_->AddError(text);
            }
            mIdTable = db::GetCharaIdTableFromCharaId(0);
        }
        char path[256];
        if (GetCharaFilePath(path, mIdTable->mFileName)) {
            LoadRequest(path);
        }
        mParam = db::GetCharaParam(mIdTable->mParamName);
    } else {
        mParam = db::GetCharaParam(0);
    }
    mAITables[0] = FindAITable(mAiType, mAiNo);
    if (mIdTable != 0) {
        mVoiceTable = GetVoiceTable(mIdTable->mVoiceName);
    }
    mMoveSpeed = mParam->mMoveSpeed;
    mWaterMatrix.SetIdentity();
    mCollisionRadius = 3.0f;
    mCollisionHeight = 18.0f;
    mColliOffset.Set(0.0f, 0.0f, 0.0f);
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_CHARA);
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_UPRIGHT);
    mColliCapsule.SetOwner(this);
    mDamageSpheres.clear();
    mColliSphere.mCenter.Set(0.0f, 0.0f, 0.0f);
    mColliSphere.mRadius = 3.0f;
    mMotionSpeeds.Set(0.2f, 0.8f, 1.0f);
    mGuardMotionSpeed = 0.25f;
    if (mIdTable != 0 && strcmp(mIdTable->mMotCmdName, "") != 0) {
        std::string name("/database/motcmd/");
        name += mIdTable->mMotCmdName;
        atn::FileChangeExtension(name, "csv");
        mMotionCommand.LoadRequest(name.c_str());
    }
    if (mIdTable != 0 && mIdTable->mExtName[0] != '\0') {
        std::string name("/database/chara/ext/");
        name += mIdTable->mExtName;
        atn::FileChangeExtension(name, "exchr");
        mMotionFile.LoadRequest(name.c_str());
    }
    for (int i = 0; i < 8; i++) {
        mProtectorParts[i] = 0;
    }
    memset(mAttackers, 0, sizeof(mAttackers));
    memset(mAppliedEffects, 0, sizeof(mAppliedEffects));
    memset(mAITables, 0, sizeof(mAITables));
    mLipSyncControl.mGetMotionId = GetMouthMotionNo;
    mShowStatus = 1;
    mStatus.SetOwner(this);
    mStatus.SetRandomLevelAdd();
    mSteerVehicle = new (MEMORY_TAG_3, "", "", 0) SteerVehicle(this);
    mPointMove.mOwner = this;
    mAIData.mPointMove.mOwner = this;
    memset(mPrevPositions, 0, sizeof(mPrevPositions));
    memset(mPrevRotationsY, 0, sizeof(mPrevRotationsY));
}

// 0x80136138
CharaTask::~CharaTask() {
    mMotionCommand.StopLoop(1);
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->ClearCommandChara(this);
    }
    for (unsigned int i = 0; i < mArms.size(); i++) {
        delete mArms[i];
    }
    mArms.clear();
    RemoveSpecialArms(1);
    for (unsigned int i = 0; i < 8; i++) {
        if (mProtectorParts[i] != 0) {
            delete mProtectorParts[i];
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        delete mProtectors[i];
    }
    mProtectors.clear();
    delete mMaterialSet;
    delete mSteerVehicle;
}

// 0x80136544
void CharaTask::LoadRequest(const char* name) {
    mLoadState = LOAD_STATE_MODEL;
    mModelFile.LoadRequest(name);
}

// Inlined in 0x8013655C, descriptive name.
inline int CharaTask::IsLoadingParts() {
    int loading = 0;
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0 && part->IsLoading()) {
            loading = 1;
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsLoading()) {
            loading = 1;
        }
    }
    return loading;
}

// 0x8013655C
int CharaTask::IsLoading() {
    int loading = 0;
    switch (mLoadState) {
        case LOAD_STATE_MODEL:
            if (mModelFile.IsLoading()) {
                loading = 1;
            }
            if (mMotionFile.IsLoading()) {
                loading = 1;
            }
            if (loading) {
                break;
            }
            ParseModelFile();
            ParseMotionFile();
            if (mParam != 0) {
                for (int i = 0; i < 5; i++) {
                    if (mParam->mProtectorNumbers[i] > 0) {
                        EquipProtector(i, mParam->mProtectorNumbers[i], 0);
                    }
                }
                for (int i = 0; i < 4; i++) {
                    SkillPack pack = mParam->mSkillPacks[i];
                    mStatus.mSkillPacks.push_back(pack);
                }
            }
            mLoadState = LOAD_STATE_MOTIONS;
            // fall through
        case LOAD_STATE_MOTIONS: {
            if (mModel.IsLoading()) {
                loading = 1;
            }
            if (mMotionSet.IsLoading()) {
                loading = 1;
            }
            if (mMotionSetEx.IsLoading()) {
                loading = 1;
            }
            if (IsLoadingArms()) {
                loading = 1;
            }
            if (IsLoadingParts()) {
                loading = 1;
            }
            if (mEfp && mEfp->IsLoading()) {
                loading = 1;
            }
            if (mMotionCommand.IsLoading()) {
                loading = 1;
            }
            if (loading) {
                break;
            }
            mMotionSet.LoadMotion(mModel);
            if ((mCharaFlags & CHARA_FLAG_ONE_MOTION_SET) != CHARA_FLAG_ONE_MOTION_SET) {
                mMotionSetEx.LoadMotion(mModel);
            }
            if (mType == TYPE_PLAYER || TownTask::instance_ == 0) {
                mModel.CreateTextureProjectEffect();
            }
            CreatePartsMatrixMap();
            ParseOptionParts();
            SetCommonMotions();
            mModel.SetNodeCallback(boost::bind(&CharaTask::CalcMatrixStackCallback, this, _1, _2, _3));
            mModel.AddCallbackNode("head");
            mModel.AddCallbackNode("neck");
            mModel.AddCallbackNode("hips");
            mModel.AddCallbackNode("spine1");
            mModel.AddCallbackNode("spine");
            mModel.AddCallbackNode("rightshoulder");
            mModel.AddCallbackNode("leftshoulder");
            mModel.AddCallbackNode("eye_L");
            mModel.AddCallbackNode("eye_R");
            mModel.AddCallbackNode("eyeball_L");
            mModel.AddCallbackNode("eyeball_R");
            if (mHairBackControl) {
                mModel.AddCallbackNode("hair_b");
            }
            if (mCharaId == db::CHARA_ID_ELZA || mCharaId / 1000 == 100) {
                mUseMapBrightness = 1;
            }
            mReferenceNodeNo = mModel.GetNodeNoByName("reference", 0);
            mNeckNodeNo = mModel.GetNodeNoByName("neck", 0);
            if (mModel.mBoundNodeNo < 0) {
                mModel.SetBoundNodes(mModel.GetNodeNoByName("hips", 0), -1);
            }
            if (strstr(mModel.GetName(), "k00.") != 0 || strstr(mModel.GetName(), "k01.") != 0) {
                mModel.SetHipsScale("hips", 0.532537222f, "nk000");
            }
            if (mCharaId == db::CHARA_ID_MP_BERITH) {
                mModel.SetHipsScale("hips", 1.6f, "em003");
            }
            mSightControl.Init(this);
            mFaceControl.Initialize(&mModel);
            mMotionCommand.SetOwner(this);
            for (unsigned int i = 0; i < mProtectors.size(); i++) {
                mProtectors[i]->SetParent(&mModel);
            }
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WAIT), 1.0f, 1, 0, 0.1f, 1);
            if (mWaitOffset > 0) {
                mModel.SetMotionFrame(0, mWaitOffset * RANDOM_RATE());
            }
            mModel.UpdateMotion(1);
            mModel.CalcMatrixStack(0);
            mModel.ResetPBones();
            if (mModel.HasShadowLod()) {
                mModel.mUseShadowLod = 1;
                DisablePartsShadow();
            }
            mPrevPositions[1] = mPrevPositions[0] = mPosition;
            mPrevRotationsY[1] = mPrevRotationsY[0] = mRotation.y;
            UpdateCollision();
            InitDamageSphere();
            if (mModel.GetMotion(MOTION_ID::CH_DMA09) == 0) {
                mStatus.mImmuneCondition |= CharaStatus::COND_PARALYSIS;
            }
            if ((mParam->mFlags & CharaParamBase::FLAG_NO_SILENCE) == CharaParamBase::FLAG_NO_SILENCE) {
                mStatus.mImmuneCondition |= CharaStatus::COND_SILENCE;
            }
            if (mModel.GetMotion(MOTION_ID::CH_ASA00) == 0) {
                mMissingMotionFlags |= CharaParamBase::FLAG_NO_KYORO;
            }
            if (mModel.GetMotion(MOTION_ID::CH_DMA12) == 0) {
                mMissingMotionFlags |= CharaParamBase::FLAG_NO_COUNTER;
            }
            if (mModel.GetMotion(MOTION_ID::CH_ASA08) == 0) {
                mMissingMotionFlags |= CharaParamBase::FLAG_NO_SWAP;
            }
            if (mModel.GetMotion(MOTION_ID::CH_SKM00C) == 0) {
                mMissingMotionFlags |= CharaParamBase::FLAG_NO_FALL;
            }
            if (mModel.GetMotion(MOTION_ID::CH_DMA12_01) == 0) {
                mMissingMotionFlags |= 0x2000;
            }
            if ((mPointFlags & gs::NpcSetPoint::FLAG_NO_SHADOW) == gs::NpcSetPoint::FLAG_NO_SHADOW) {
                mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
            }
            if (mBoss == 1 || mModel.GetMotion(MOTION_ID::CH_PMN_10_03) == 0) {
                mCharaFlags |= CHARA_FLAG_NO_SLIP;
            }
            if (mCharaId == db::CHARA_ID_RURI_KNIGHT) {
                mStatus.mImmuneCondition |= CharaStatus::COND_POISON;
                mStatus.mImmuneCondition |= CharaStatus::COND_WEAK_POISON;
                mStatus.mImmuneCondition |= CharaStatus::COND_SHADE;
                mStatus.mImmuneCondition |= CharaStatus::COND_CHARM;
            }
            if (mModel.GetMotion(MOTION_ID::CH_MSN005) == 0) {
                mCharaFlags |= CHARA_FLAG_NO_WATER;
            }
            mStatus.CalcNakedParam();
            mStatus.CalcBaseParam();
            mStatus.ResetHpMp();
            mStatus.mLife = mStatus.mBaseParam.mMaxLife;
            UpdateCoat();
            mLoadState = LOAD_STATE_READY;
            break;
        }
    }
    return loading;
}

// The rest of a line with a level of detail: the file and the distance.
static void ReadModelLod(atn::Model& model, atn::CsvTab& csv, const char* material) {
    char name[256];
    strcpy(name, csv.GetNextCell());
    if (strcmp(material, "") == 0) {
        model.AddLod(name, 0, atn::atof(csv.GetNextCell()));
    } else {
        model.AddLod(name, material, atn::atof(csv.GetNextCell()));
    }
}

// Some models have been replaced by others. Inlined in CharaTask::ParseModelFile, the name is descriptive.
static inline void ReplaceModelName(char* name) {
    for (unsigned int i = 0; i < sizeof(sModelNames) / sizeof(sModelNames[0]); i++) {
        if (strstr(name, sModelNames[i][0]) != 0) {
            strcpy(name, sModelNames[i][1]);
            break;
        }
    }
}

// 0x801371AC
void CharaTask::ParseModelFile() {
    atn::CsvTab csv(mModelFile.GetBuffer(), mModelFile.GetSize());
    char material[256] = {0};
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            strcpy(material, csv.GetNextCell());
            ReplaceModelName(name);
            if (strcmp(material, "") == 0) {
                mModel.LoadRequest(name, 0);
            } else {
                mModel.LoadRequest(name, material);
            }
            ParseModelAttributes(&mModel, &csv);
        } else if (strcmp(cell, "MODEL_LOD") == 0) {
            ReadModelLod(mModel, csv, material);
        } else if (strcmp(cell, "MODEL_LOD_BATTLE") == 0) {
            if (!IsTown()) {
                ReadModelLod(mModel, csv, material);
            }
        } else if (strcmp(cell, "MODEL_LOD_TOWN") == 0) {
            if (IsTown()) {
                ReadModelLod(mModel, csv, material);
            }
        } else if (strcmp(cell, "SHADOW_LOD") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            mModel.LoadShadowModel(name);
        } else if (strcmp(cell, "MOTION") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            mModel.LoadMotion(db::GetMotionIdFromMotionName(csv.GetNextCell()), name);
        } else if (strcmp(cell, "MOTION_SET") == 0) {
            std::string name(csv.GetNextCell());
            atn::FileChangeExtension(name, "mchr");
            if (name.find("na000_00.mchr") != std::string::npos && IsTown()) {
                name = atn::FileGetBranchPath(name) + "/na000_00_town.mchr";
            }
            mMotionSet.LoadRequest(name.c_str());
        } else if (strcmp(cell, "MOTION_SET_EX") == 0) {
            if (mIdTable == 0 || strcmp(mIdTable->mMotionName, "") == 0) {
                mMotionSetEx.LoadRequest(csv.GetNextCell());
            }
        } else if (strcmp(cell, "EFP") == 0) {
            mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
            mEfp->LoadRequest(csv.GetNextCell());
        } else if (strcmp(cell, "EQUIP") == 0) {
            mProtectors.push_back(new (MEMORY_TAG_1, "", "", 0) EquipItemData(&csv));
        } else if (strcmp(cell, "PROTECTOR") == 0) {
            int kind = GetArmorSlotFromName(csv.GetNextCell());
            atn::static_string<256, char> model(csv.GetNextCell());
            int keep = atoi(csv.GetNextCell());
            if (Inventory::instance_ != 0 && keep == 0) {
                int hidden = 0;
                if (Inventory::instance_ != 0 && IsMainChara()) {
                    const CharaStatus& status = Inventory::instance_->GetPlayerStatusInfo(
                        db::GetPlayerTypeFromCharaId(mCharaId));
                    hidden = (status.mHiddenArmor & (1 << kind)) == (1 << kind);
                }
                EquipProtector(kind, Inventory::instance_->GetEquipProtector(kind, mCharaId), hidden);
            } else {
                Protector* parts = new (MEMORY_TAG_0, "", "", 0) Protector(kind, -1, 0, this, 0, 0, 0, 1, 1);
                std::string name(model.c_str());
                parts->LoadRequest(name.c_str());
                SetProtector(kind, parts);
            }
        }
    } while (csv.NextLine());
}

// 0x80137B78
void CharaTask::ParseModelLod() {
    mModel.ReleaseLods();
    mModel.ReloadLods(1);
    atn::CsvTab csv(mModelFile.GetBuffer(), mModelFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL_LOD") == 0) {
            ReadModelLod(mModel, csv, "");
        } else if (strcmp(cell, "MODEL_LOD_BATTLE") == 0) {
            if (!IsTown()) {
                ReadModelLod(mModel, csv, "");
            }
        } else if (strcmp(cell, "MODEL_LOD_TOWN") == 0) {
            if (IsTown()) {
                ReadModelLod(mModel, csv, "");
            }
        }
    } while (csv.NextLine());
}

// 0x80137E68
void CharaTask::ParseModelAttributes(atn::Model* model, atn::CsvTab* csv) {
    const char* cell = csv->GetNextCell();
    while (cell != 0 && strcmp("", cell) != 0) {
        if (strcmp(cell, "REFLECT") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
        } else if (strcmp(cell, "REFRACT") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_REFRACT);
        } else if (strcmp(cell, "SHADOW_CASTER") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        } else if (strcmp(cell, "SHADOW_CASTER_OFF") == 0) {
            model->ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
        } else if (strcmp(cell, "SHADOW_RECEIVER") == 0) {
            model->SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        } else if (strcmp(cell, "SHADOW_RECEIVER_OFF") == 0) {
            model->ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_RECEIVER);
        }
        cell = csv->GetNextCell();
    }
}

// 0x80137FC0
void CharaTask::ParseOptionParts() {
    atn::CsvTab csv(mModelFile.GetBuffer(), mModelFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "OPTION_PARTS") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            mModel.SetNodeVisible(name, atn::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "MATERIAL_EDIT") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            float r = atn::atof(csv.GetNextCell());
            float g = atn::atof(csv.GetNextCell());
            float b = atn::atof(csv.GetNextCell());
            float a = atn::atof(csv.GetNextCell());
            atn::Color color0(r, g, b, a);
            r = atn::atof(csv.GetNextCell());
            g = atn::atof(csv.GetNextCell());
            b = atn::atof(csv.GetNextCell());
            a = atn::atof(csv.GetNextCell());
            atn::Color color1(r, g, b, a);
            r = atn::atof(csv.GetNextCell());
            g = atn::atof(csv.GetNextCell());
            b = atn::atof(csv.GetNextCell());
            a = atn::atof(csv.GetNextCell());
            atn::Color color2(r, g, b, a);
            mModel.SetMaterialColor(name, color0, color1, color2);
        } else if (strcmp(cell, "MATERIAL_HIDE") == 0) {
            mModel.SetMaterialVisible(csv.GetNextCell(), 0);
        } else if (strcmp(cell, "NODE_EDIT") == 0) {
            atn::ModelNodeVariation variation;
            variation.Parse(csv);
            mModel.AddNodeVariation(variation);
        } else if (strcmp(cell, "COLLISION") == 0) {
            if (mCharaId != db::CHARA_ID_MP_UNDEAD_W_SWORD) {
                mCollisionRadius = atn::atof(csv.GetNextCell());
                mCollisionHeight = atn::atof(csv.GetNextCell());
                mVaryCollisionRadius = atoi(csv.GetNextCell()) == 0;
                mNoCollision = atoi(csv.GetNextCell());
            }
        } else if (strcmp(cell, "SCALE") == 0) {
            mScale.x = atn::atof(csv.GetNextCell());
            mScale.y = atn::atof(csv.GetNextCell());
            mScale.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "PBONE") == 0) {
            if (MP::Manager2::instance_ == 0) {
                mModel.AddPBone(csv);
            }
        } else if (strcmp(cell, "BOUND_CENTER_NODE") == 0) {
            const char* node = csv.GetNextCell();
            int no0 = strcmp(node, "") == 0 ? -1 : mModel.GetNodeNoByName(node, 0);
            node = csv.GetNextCell();
            int no1 = strcmp(node, "") == 0 ? -1 : mModel.GetNodeNoByName(node, 0);
            mModel.SetBoundNodes(no0, no1);
        } else if (strcmp(cell, "PRESET_MOTION_SPEED_RATIO") == 0) {
            mPresetMotionSpeedRatio = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "HAIR_BACK_CONTROL") == 0) {
            mHairBackControl = atoi(csv.GetNextCell());
        } else if (strcmp(cell, "USE_MAP_BRIGHTNESS") == 0) {
            mUseMapBrightness = atoi(csv.GetNextCell());
        }
    } while (csv.NextLine());
    if (mCharaId == db::CHARA_ID_MP_ZESHA || mCharaId == db::CHARA_ID_MP_ZEFA) {
        atn::ModelNodeVariation variation("hair_r", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                          atn::Vector3(1.0f, 1.0f, 1.0f), 8);
        mModel.AddNodeVariation(variation);
    }
}

// 0x80138528
void CharaTask::ParseMotionFile() {
    if (mIdTable != 0 && strcmp(mIdTable->mMotionName, "") != 0) {
        std::string name("/database/chara/motion/");
        name += mIdTable->mMotionName;
        atn::FileChangeExtension(name, "mchr");
        mMotionSetEx.LoadRequest(name.c_str());
    }
    if (mMotionFile.GetBuffer() != 0) {
        atn::CsvTab csv(mMotionFile.GetBuffer(), mMotionFile.GetSize());
        do {
            const char* cell = csv.GetNextCell();
            if (cell[0] == ';' || cell[0] == '\0') {
                continue;
            }
            if (strcmp(cell, "RANDOM_MOTION") == 0) {
                mRandomMotionType = atoi(csv.GetNextCell());
                mRandomMotionInterval = atoi(csv.GetNextCell());
                mUpperRandomMotionInterval = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "WAIT_OFFSET") == 0) {
                mWaitOffset = atoi(csv.GetNextCell());
            } else if (strcmp(cell, "EFP") == 0) {
                mEfp.reset(new (MEMORY_TAG_1, "", "", 0) atn::EfpFile);
                mEfp->LoadRequest(csv.GetNextCell());
            }
        } while (csv.NextLine());
    }
}

// 0x801388B8
void CharaTask::AnalyzePointUserData(const char* data, const GameScene* scene) {
    typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;
    std::string text(data);
    Tokenizer tokens(text, boost::char_separator<char>(";"));
    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
        if (strncmp(it->c_str(), "path=", 5) == 0) {
            std::string option(it->c_str());
            int length = option.length();
            atn::Csv csv(option.c_str() + 5, length - 5);
            atn::SimpleVector<int> points;
            for (;;) {
                int id = atoi(csv.GetNextCell());
                if (id <= 0) {
                    break;
                }
                points.push_back(id);
            }
            SetPathPoints(points);
        }
    }
}

// 0x80138D70
atn::Vector3 CharaTask::GetTargetPosition(int kind) const {
    atn::Vector3 target = mPosition;
    if (kind == 0) {
        target = mPosition;
    } else {
        target = atn::Lerp(mColliCapsule.GetStart(), mColliCapsule.GetEnd(), 0.2f);
    }
    return target;
}

// 0x80138E1C
int CharaTask::StartRandomWaitMotion(int upperBody) {
    int result = 0;
    if (upperBody == 0) {
        switch (mRandomMotionType) {
            case 1:
                if (mModel.GetMotionFrame(0) > mModel.GetMotionEndFrame(0) - 1.2f &&
                    mModel.GetMotionFrame(0) < mModel.GetMotionEndFrame(0)) {
                    mRandomMotionCount++;
                }
                if (mRandomMotionCount >= mRandomMotionInterval) {
                    mRandomMotionCount = 0;
                    int motion = rand() % 4 + MOTION_ID::CH_PSN_RAND00;
                    StartOneMotion(motion, 0, 0, -1.0f, -1.0f);
                    result = 1;
                }
                break;
            case 2:
                if (mRandomMotionInterval > 0 && rand() % mRandomMotionInterval == 0) {
                    int motion = rand() % 4 + MOTION_ID::CH_PSN_RAND00;
                    StartOneMotion(motion, 0, 0, -1.0f, -1.0f);
                    result = 1;
                }
                break;
        }
    } else if (mUpperRandomMotionInterval > 0 && mUpperRandomMotion == -1 && rand() % mUpperRandomMotionInterval == 0) {
        mUpperRandomMotion = rand() % 4 + MOTION_ID::CH_PSN_RAND00;
        mModel.SetMotion(3, mUpperRandomMotion, 0.0f, 0, 0, 0.1f, 1);
        result = 1;
    }
    return result;
}

// 0x80139560
void CharaTask::ControlAction() {
    atn::Vector3 rotation(mRotation);
    float length = 0.0f;
    float speed = 1.0f;
    if (mCarried) {
        return;
    }
    mSteerVehicle->fn_8013537C();
    if (mCtrlMode == CONTROL_MODE_NONE || mCtrlMode == CONTROL_MODE_LOCK || mCtrlMode == CONTROL_MODE_MOTION ||
        mRemote) {
        rotation = mRotation;
    } else if (mCtrlMode == CONTROL_MODE_PLAYER) {
        if (IsControlLocked() || mCrouch || GetAttractHateCharging()) {
            rotation = mRotation;
        } else {
            length = GetStickLength();
            rotation = GetStickRotation();
            if (!(length < 0.4f)) {
                float rate = (length - 0.4f) / 0.6f;
                length = 0.6f * (rate * rate) + 0.4f;
            }
            if (HasCannonball()) {
                speed = 1.0f;
                if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANNONBALL_RELEASE)) {
                    ReleaseCannonball();
                } else if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_CANNONBALL_AIM)) {
                    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCannonTarget(this));
                    return;
                }
            } else if (GetInWater()) {
                speed = 1.0f;
            } else if (HasDragTarget()) {
                speed = 1.0f;
            } else if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED) == 1) {
                speed = 0.4f;
            } else if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED) == 2) {
                speed = 0.5f;
            } else {
                if (!GetGuard() && !GetGuardStance()) {
                    speed = 1.3f;
                    if (HasDoubleSpeed()) {
                        speed *= 2.0f;
                    }
                } else {
                    speed = 0.8f;
                }
                if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED) == 3) {
                    speed *= 0.75f;
                }
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_AI) {
        if (AIManager::Instance() != 0) {
            if (!GetAiNo() && IsNpc() && !HasPath()) {
                mModel.SetActiveSetNum(1);
                if (mModel.GetMotionNo(0) != GetBaseMotions(BASE_MOTION_WAIT)) {
                    mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WAIT), 0.0f, 1, 0, 0.1f, 1);
                    mModel.SetMotionSpeed(0, 1.0f);
                }
                StartRandomWaitMotion(0);
                mInertia = 0.0f;
                mVelocity.Set(0.0f, 0.0f, 0.0f);
                return;
            }
            if (HasPath() && CanMovePath()) {
                StartPathMove();
            } else if (!mAIData.mPick.HasState() || mAIData.mPick.IsNotSearching()) {
                if (mAIData.mState == CharaAIData::STATE_INIT) {
                    AIManager::Instance()->ExecuteScript(this);
                }
                AIManager::Instance()->ExecuteScript(this);
                CalcAIMovement(&length, &rotation, &speed);
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        if (mStatus.IsDead()) {
            length = 0.0f;
            rotation = mRotation;
        } else {
            mPointMove.Update();
            atn::Vector3 move(mPointMove.GetMoveVector());
            length = move.GetLength();
            if (length > 0.0001f) {
                rotation = atn::GetRotationFromDirection(move.GetNormalize());
            } else {
                rotation = mRotation;
            }
            if (IsPlayer() && GameTask::Order() != 0 &&
                GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED) == 1) {
                speed = 0.4f;
            }
            if (mAIData.mPick.IsSlowWalk()) {
                if (mAIData.mPick.mState == PickData::STATE_RETURN) {
                    speed *= 0.6f;
                } else {
                    speed *= 0.4f;
                }
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mControl) {
            if (mControl->Execute()) {
                boost::function<void()> next = mControl->GetNextFunc();
                mControl.reset();
                if (next) {
                    next();
                }
                if (mCtrlMode == CONTROL_MODE_PROGRAM && !mControl) {
                    SetControlMode(GetPrevCtrlMode());
                }
            } else if (mCtrlModeSub == CTRL_SUB_DAMAGE || mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
                if ((mCharaFlags & CHARA_FLAG_EDGE) == CHARA_FLAG_EDGE) {
                    if (IsEnemy() && !mStatus.CheckCondition(CharaStatus::COND_SHADE) && !mStatus.IsDead() &&
                        MP::Manager2::Instance() == 0) {
                        StartFallDead(atn::GetRotationFromDirection(mVelocity));
                    }
                    mCharaFlags &= ~CHARA_FLAG_EDGE;
                } else {
                    UseFrontObject(mPosition, mPushVelocity);
                }
            } else if (mCtrlModeSub == CTRL_SUB_CHASE_FOLLOW) {
                UseFrontObject(mPosition, mVelocity);
            }
        }
        mTurnTwist *= 0.9f;
        mLeanTwist *= 0.9f;
        return;
    } else if (mCtrlMode == CONTROL_MODE_AUGUR) {
        return;
    }

    if ((mCtrlMode == CONTROL_MODE_LOCK || mCtrlMode == CONTROL_MODE_PLAYER) && HasCannonball()) {
        if (mCannonball->GetState() != gmk::Cannonball::STATE_CARRIED || !mCannonball->GetVisible()) {
            mCannonball = 0;
        }
    }
    if (!mRemote) {
        ControlActionSub(length, rotation, speed, 0);
    } else {
        MoveWithTurn(length, rotation, speed, 0);
    }
    if ((mCharaFlags & CHARA_FLAG_EDGE) == CHARA_FLAG_EDGE) {
        if (mCtrlMode == CONTROL_MODE_PLAYER) {
            StartOttotto(mVelocity, 15, -1);
        } else if (mCtrlMode == CONTROL_MODE_AI) {
            StartOttotto(mVelocity, 1000, -1);
        }
        mCharaFlags &= ~CHARA_FLAG_EDGE;
    }
    if ((mCharaFlags & CHARA_FLAG_EXPLOSION_A) == CHARA_FLAG_EXPLOSION_A ||
        (mCharaFlags & CHARA_FLAG_EXPLOSION_B) == CHARA_FLAG_EXPLOSION_B) {
        if (BattleTask::Order() != 0) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_ELECTRIC_SHOCK);
            mExplosionPosition.y += 6.0f;
            BattleTask::Order()->SetDisableSP(1);
            BattleTask::Order()->Explode(this, skill, BattleTask::Order()->GetHitId(), mExplosionPosition, mRotation,
                                         0.0f, 0, 30, -1, -1, 1.0f);
            BattleTask::Order()->SetDisableSP(0);
        }
        mCharaFlags &= ~(CHARA_FLAG_EXPLOSION_A | CHARA_FLAG_EXPLOSION_B);
    }
    if ((mCharaFlags & CHARA_FLAG_EXPLOSION_C) == CHARA_FLAG_EXPLOSION_C) {
        if (BattleTask::Order() != 0) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_FLOATING_MINE);
            BattleTask::Order()->Explode(0, skill, BattleTask::Order()->GetHitId(), mExplosionPosition, mRotation, 0.0f,
                                         0, 30, -1, -1, 1.0f);
        }
        mCharaFlags &= ~CHARA_FLAG_EXPLOSION_C;
    }
}

// 0x8013A258
void CharaTask::UpdateProgramControl() {
    if (mControl && mControl->Execute()) {
        boost::function<void()> next = mControl->GetNextFunc();
        if (next) {
            next();
        } else {
            mControl.reset();
        }
    }
}

// 0x8013A4E8
int CharaTask::CalcAIMovement(float* length, atn::Vector3* rotation, float* speed) {
    CharaPointMove& pointMove = mAIData.mPointMove;
    if (mAIData.mDamageWait > 0) {
        mAIData.mDamageWait--;
    }
    if (mAIData.mTarget != 0 && mAIData.mDiveFromAttack && mAIData.mTarget->IsAttackingFrame()) {
        atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
        direction.y = 0.0f;
        direction = direction.GetNormalize().Cross(atn::Vector3(0.0f, mAIData.mDiveSide ? 1.0f : -1.0f, 0.0f));
        StartDive(direction);
        mAIData.mDiveSide = !mAIData.mDiveSide;
        return 0;
    }
    switch (mAIData.mActMode) {
        case CharaAIData::ACT_WAIT:
            if (mAIData.mTime > 0 && mAIData.mDamageWait <= 0) {
                mAIData.mTime--;
            }
            if (mAIData.mTime <= 0) {
                mAIData.mActEndFlg = 1;
            }
            if (GetHide()) {
                if (pointMove.mHideSide == CharaPointMove::HIDE_SIDE_START &&
                    FindHideSide() != CharaPointMove::HIDE_SIDE_START) {
                    *length = 1.0f;
                    *rotation = atn::GetRotationFromDirection(-mHideDirection);
                } else if (pointMove.mHideSide == CharaPointMove::HIDE_SIDE_END &&
                           FindHideSide() != CharaPointMove::HIDE_SIDE_END) {
                    *length = 1.0f;
                    *rotation = atn::GetRotationFromDirection(mHideDirection);
                }
            } else if (mAIData.mTarget != 0) {
                atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    *rotation = atn::GetRotationFromDirection(direction);
                }
            }
            if (IsNpc() && mModel.GetMotionNo(0) == GetBaseMotions(BASE_MOTION_WAIT) &&
                (mModel.GetActiveSetNum() == 1 || mModel.GetMotionWeight(0) > 0.99f)) {
                if (StartRandomWaitMotion(0)) {
                    mAIData.mTime = MAX(1, mAIData.mTime - (int)mModel.GetMotionEndFrame(0));
                }
                return 1;
            }
            break;
        case CharaAIData::ACT_MOVE_TO_POINT:
        case CharaAIData::ACT_MOVE_TO_HIDE:
        case CharaAIData::ACT_MOVE_TO_CHARA:
        case CharaAIData::ACT_MOVE_TO_CHARA_ROT:
        case CharaAIData::ACT_RETURN: {
            pointMove.Update();
            if (pointMove.IsStopped()) {
                mAIData.mActEndFlg = 1;
            }
            atn::Vector3 move(pointMove.GetMoveVector());
            *length = move.GetLength();
            if (*length > 0.0001f) {
                atn::Vector3 direction = move.GetNormalize();
                *rotation = atn::GetRotationFromDirection(direction);
                mSteerVehicle->SetPath(pointMove.GetPath(), direction);
            } else {
                *rotation = mRotation;
            }
            if (CheckFlag(CHARA_FLAG_NEAR) && Config::Order()->GetSteeringEnabled() && pointMove.GetUsePoints()) {
                mSteerVehicle->fn_80135380();
            }
            if (IsNpc()) {
                StartRandomWaitMotion(1);
            }
            break;
        }
        case CharaAIData::ACT_BATTLE_MOVE:
            if (mAIData.mTarget != 0) {
                if (mAIData.mTime > 0) {
                    mAIData.mTime--;
                    if (mAIData.mTarget != 0 && mAIData.mTarget->IsComboFromTeam(this)) {
                        mAIData.mTime -= 2;
                        if (mAIData.mTime < 0) {
                            mAIData.mTime = 0;
                        }
                    }
                }
                if (mAIData.mTime <= 0) {
                    if ((mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE ? true
                        : mAIData.mTarget->HasAttacker(this) ? true
                                                             : mAIData.mTarget->AddAttacker(0) != 0) {
                        mAIData.mActEndFlg = 1;
                        mAIData.mTarget->AddAttacker(this);
                    }
                }
                atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                if (atn::math::Abs(direction.y) > 30.0f) {
                    direction.y = 0.0f;
                }
                *length = direction.GetLength();
                if (mAIData.mTarget->GetCollisionRadius() > 20.0f) {
                    *length -= mAIData.mTarget->GetCollisionRadius();
                }
                if (*length < 0.00001f) {
                    *length = 0.0f;
                    *rotation = mRotation;
                    break;
                }
                direction.Normalize();
                if (*length < 0.8f * mAITable->mBattleMoveRange) {
                    if (*length < 20.0f) {
                        *length = 1.0f;
                    } else {
                        *length = 0.75f;
                    }
                    *rotation = atn::GetRotationFromDirection(-direction);
                } else if (*length > 1.2f * mAITable->mBattleMoveRange) {
                    *length = 1.0f;
                    *rotation = atn::GetRotationFromDirection(direction);
                } else if (Config::Order()->GetSurround().enabled) {
                    atn::Vector3 position = BattleTask::Order()->CalcBattlePosition(this);
                    atn::Vector3 move = position - mPosition;
                    *length = move.GetLength();
                    if (*length > 0.0f) {
                        move.Normalize();
                    }
                    if (*length < 3.0f) {
                        if (*length > 0.0f) {
                            *rotation = atn::GetRotationFromDirection(move);
                        } else {
                            *rotation = mRotation;
                        }
                        *length = 0.0f;
                    } else if (*length > 10.0f) {
                        if (*length > 40.0f && rand() % 50 < 1) {
                            StartDive(move.GetNormalize());
                        } else if (direction.Cross(move).y >= 0.0f) {
                            *rotation = atn::GetRotationFromDirection(atn::Vector3(0.0f, 1.0f, 0.0f).Cross(direction));
                        } else {
                            *rotation = atn::GetRotationFromDirection(direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)));
                        }
                    } else {
                        *rotation = atn::GetRotationFromDirection(move);
                    }
                    *speed = Config::Order()->GetSurround().moveSpeedRatio;
                } else {
                    *length = 0.0f;
                    *rotation = atn::GetRotationFromDirection(direction);
                }
            } else {
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_NEAR_ATTACK:
            if (mAIData.mTarget != 0) {
                if (mAIData.mActModeSub == 0) {
                    pointMove.Update();
                    if (pointMove.mNext == pointMove.mDest) {
                        pointMove.Stop(0, 0, 0);
                    } else {
                        atn::Vector3 move(pointMove.GetMoveVector());
                        *length = move.GetLength();
                        if (*length > 0.0001f) {
                            *rotation = atn::GetRotationFromDirection(move.GetNormalize());
                        } else {
                            *rotation = mRotation;
                        }
                    }
                    if (pointMove.IsStopped()) {
                        mAIData.mActModeSub = 1;
                    }
                } else if (mAIData.mActModeSub == 1) {
                    mAIData.mActFrame++;
                    atn::Vector3 direction = mAIData.GetTargetPosition(0) - mPosition;
                    if (atn::math::Abs(direction.y) > 30.0f) {
                        direction.y = 0.0f;
                    }
                    *length = direction.GetLength();
                    *length -= mAIData.mTarget->GetCollisionRadius();
                    if (*length > GetStatus()->mBaseParam.mRange) {
                        *rotation = atn::GetRotationFromDirection(direction);
                    } else {
                        *length = 0.0f;
                        *rotation = mRotation;
                        mAIData.mActModeSub = 2;
                    }
                    if (mAIData.mActFrame > 60) {
                        mAIData.mActModeSub = 0;
                        mAIData.mActFrame = 0;
                        pointMove.SetTarget(mAIData.mTarget, mPosition, 0);
                        pointMove.Start();
                    }
                } else if (mAIData.mActModeSub == 2) {
                    mAIData.mActModeSub = 3;
                    mAIData.mActEndFlg = 1;
                    mAIData.mTarget->RemoveAttacker(this);
                }
            } else {
                if (mAIData.mActModeSub == 2) {
                    mAIData.mActModeSub = 3;
                }
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_FAR_ATTACK:
            if (mAIData.mTarget != 0 || mAIData.mTargetGimmick != 0) {
                if (!GetHide()) {
                    int kind = 2;
                    if (mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
                        kind = 1;
                    }
                    atn::Vector3 direction = mAIData.GetTargetPosition(kind) - mPosition;
                    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                        direction.Normalize();
                        *rotation = atn::GetRotationFromDirection(direction);
                    }
                }
                if (mAIData.mActModeSub == 0) {
                    mAIData.mActModeSub = 1;
                } else if (mAIData.mActModeSub == 1) {
                    if (mAIData.mActFrame < (int)(mAITable != 0 ? mAITable->mAimTime : 0.0f)) {
                        mAIData.mActFrame++;
                    } else if (IsShootWaitEnd()) {
                        mAIData.mActModeSub = 2;
                    }
                } else {
                    if (mAIData.mActCount > 0) {
                        mAIData.mActCount--;
                    }
                    if (mAIData.mActCount > 0) {
                        mAIData.mActModeSub = 1;
                    } else {
                        mAIData.mActEndFlg = 1;
                    }
                }
            } else {
                mAIData.mActModeSub = 0;
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_SKILL:
            if (mAIData.mDamageWait <= 0) {
                if (mAIData.mSkillPack != 0 && HasEnoughMp(this, mAIData.mSkillPack)) {
                    const db::Skill* skill = db::GetSkill(mAIData.mSkillPack->mSkillIds[0]);
                    if (skill != 0 && skill->mId == db::SKILL_ID_LIZARD_SCOUT_BOMB) {
                        StartUseSkill(mAIData.mSkillPack, mAIData.mActTarget, MOTION_ID::CH_SKM01, "righthand", 122.0f);
                    } else if (skill != 0 && skill->mId == db::SKILL_ID_ACID_PEEL) {
                        StartUseSkill(mAIData.mSkillPack, mAIData.mActTarget, MOTION_ID::CH_SK01A, "head", 21.0f);
                    } else if (skill != 0 &&
                               ((db::SKILL_ID_SONIC_BLADE <= skill->mId && skill->mId <= db::SKILL_ID_DEATH_SENTENCE) ||
                                skill->mId == db::SKILL_ID_SHADOW_STITCH)) {
                        StartCharge(skill, 0, 0);
                    } else {
                        if (skill != 0 && skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
                            mAIData.mActTarget = this;
                        }
                        atn::Vector3 position(atn::constant::VEC3_ZERO);
                        if (mAIData.mActTarget != 0) {
                            position = mAIData.mActTarget->GetPosition();
                        }
                        StartChantControl(position, mAIData.mActTarget, skill);
                    }
                    return 1;
                }
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_GUARD_POINT:
        case CharaAIData::ACT_GUARD_CHARA:
        case CharaAIData::ACT_GUARD_CIRCLE: {
            float nearLength = 0.8f * mAIData.mDistance;
            float farLength = 1.2f * mAIData.mDistance;
            if (mAIData.mActModeSub == 0) {
                if (!GetGuard() && GetMainArms() != 0 && GetMainArms()->GetCategory() == ArmsParam::CATEGORY_SWORD) {
                    SetGuard(1);
                    SetLookTarget(mAIData.mTarget);
                }
                if (GetLookTarget() == 0) {
                    SetLookTarget(mAIData.mTarget);
                }
                atn::Vector3 direction;
                if (mAIData.mTarget != 0) {
                    direction = mAIData.mTarget->GetPosition() - mAIData.mDestPosition;
                } else {
                    direction = mPosition - mAIData.mDestPosition;
                }
                farLength = direction.GetLength();
                if (farLength > 0.0f) {
                    direction.Normalize();
                }
                float distance = farLength / 2.0f;
                if (distance > nearLength) {
                    distance = nearLength;
                }
                atn::Vector3 position = mAIData.mDestPosition + direction * distance;
                position.y = mPosition.y;
                atn::Vector3 move = position - mPosition;
                *length = move.GetLength();
                if (*length > 0.0f) {
                    move.Normalize();
                }
                if (*length < 0.1f) {
                    *length = 0.0f;
                    *rotation = mRotation;
                } else if (*length < 10.0f) {
                    *length = 0.0f;
                    *rotation = atn::GetRotationFromDirection(move);
                } else if (*length < 40.0f) {
                    *rotation = atn::GetRotationFromDirection(move);
                } else if (*length < 70.0f) {
                    StartDive(move);
                } else {
                    mAIData.mActModeSub = 1;
                    if (mAIData.mActMode == CharaAIData::ACT_GUARD_CHARA) {
                        pointMove.SetTarget(mAIData.mGuardTarget, mPosition, 0);
                    } else if (mAIData.mActMode == CharaAIData::ACT_GUARD_POINT) {
                        pointMove.SetWarpPoint(mAIData.mWarpPointId, mPosition, 0);
                    } else {
                        pointMove.SetPosition(mAIData.mDestPosition, mPosition, 0.0f,
                                              CharaPointMove::FLAG_ANY_ROTATION);
                        pointMove.mGoalDistance = mAIData.mDistance;
                    }
                    pointMove.Start();
                }
            } else if (mAIData.mActModeSub == 1) {
                if (GetGuard()) {
                    SetGuard(0);
                    SetLookTarget(0);
                }
                pointMove.Update();
                atn::Vector3 move(pointMove.GetMoveVector());
                if (move.GetSquareLength() > 0.0f) {
                    *length = move.GetLength();
                    move.Normalize();
                    *rotation = atn::GetRotationFromDirection(move);
                }
                if (pointMove.IsStopped() ||
                    (mPosition - mAIData.mDestPosition).GetSquareLength() < farLength * farLength) {
                    mAIData.mActModeSub = 0;
                }
            }
            if (mAIData.mActMode == CharaAIData::ACT_GUARD_CHARA) {
                if (mAIData.mGuardTarget == 0 || !mAIData.mGuardTarget->IsLiving()) {
                    mAIData.mActModeSub = -1;
                } else {
                    mAIData.mDestPosition = mAIData.mGuardTarget->GetPosition();
                }
            } else if (mAIData.mActMode == CharaAIData::ACT_GUARD_CIRCLE) {
                if (AIManager::Instance()->IsOutOfRecoverCircles(this)) {
                    mAIData.mActModeSub = -1;
                }
            }
            break;
        }
        case CharaAIData::ACT_DIVE:
            if (mAIData.mTarget != 0 && mAIData.mActModeSub == 0) {
                atn::Vector3 direction = mAIData.mTarget->GetPosition() - mPosition;
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                direction.Transform(atn::RotMatrixY(atn::math::DegreeToRadian(45.0f) * (2.0f * (rand() % 2) - 1.0f)));
                StartDive(direction);
                mAIData.mActModeSub = 1;
            } else {
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_WARP:
            if (mAIData.mActModeSub == 0) {
                GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
                const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(mAIData.mWarpPointId) : 0;
                if (point != 0) {
                    mPosition = point->mPosition;
                    mRotation.y = point->mRotationY;
                }
                mAIData.mActModeSub = 1;
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_MOVE_TO_WARP_POINT:
            if (mAIData.mActModeSub == 0) {
                GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
                const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(mAIData.mWarpPointId) : 0;
                if (point != 0) {
                    pointMove.SetWarpPoint(mAIData.mWarpPointId, mPosition, 0);
                    pointMove.mGoalDistance = mAIData.mDistance;
                    pointMove.Start();
                    mAIData.mActModeSub = 1;
                } else {
                    mAIData.mActModeSub = 2;
                }
            } else if (mAIData.mActModeSub == 1) {
                pointMove.Update();
                atn::Vector3 move(pointMove.GetMoveVector());
                if (!(atn::Abs(move.GetSquareLength()) < FLT_EPSILON)) {
                    *length = move.GetLength();
                    move.Normalize();
                    *rotation = atn::GetRotationFromDirection(move);
                }
                if (pointMove.IsStopped()) {
                    mAIData.mActModeSub = 2;
                }
            } else {
                mAIData.mActEndFlg = 1;
            }
            break;
        case CharaAIData::ACT_CHASE_CHARA:
            if (mAIData.mActModeSub == 0) {
                if (mAIData.mActTarget != 0 && mAIData.mActTarget->IsLiving()) {
                    float distance = (mAIData.mActTarget->GetPosition() - mPosition).GetLength();
                    pointMove.Update();
                    atn::Vector3 move(pointMove.GetMoveVector());
                    if (move.GetSquareLength() > 0.01f) {
                        *length = MIN(move.GetLength(), 1.0f);
                        if (1.2f * mAIData.mDistance < distance) {
                            float rate = 1.0f +
                                         0.5f * ((distance - 1.2f * mAIData.mDistance) / (0.8f * mAIData.mDistance));
                            *speed *= rate < 2.0f ? rate : 2.0f;
                        } else if (mAIData.mDistance < distance) {
                            *speed *= 0.5f + 0.5f * ((distance - mAIData.mDistance) / (0.2f * mAIData.mDistance));
                        }
                        move.Normalize();
                        *rotation = atn::GetRotationFromDirection(move);
                    }
                    if (pointMove.IsStopped()) {
                        mAIData.mActModeSub = 2;
                        mAIData.mActEndFlg = 1;
                    }
                    if (distance > 5.0f * mAIData.mDistance) {
                        pointMove.SetTarget(mAIData.mActTarget, mPosition, 0);
                        pointMove.mGoalDistance = mAIData.mDistance;
                        pointMove.Start();
                        mAIData.mActModeSub = 1;
                    }
                } else {
                    mAIData.mActModeSub = -1;
                    mAIData.mActEndFlg = 1;
                }
            } else if (mAIData.mActModeSub == 1) {
                if (mAIData.mActTarget != 0 && mAIData.mActTarget->IsLiving()) {
                    pointMove.Update();
                    atn::Vector3 move(pointMove.GetMoveVector());
                    if (move.GetSquareLength() > 0.01f) {
                        *length = move.GetLength();
                        move.Normalize();
                        *rotation = atn::GetRotationFromDirection(move);
                    }
                    if (pointMove.IsStopped()) {
                        mAIData.mActModeSub = 2;
                        mAIData.mActEndFlg = 1;
                    }
                } else {
                    mAIData.mActModeSub = -1;
                    mAIData.mActEndFlg = 1;
                }
            } else if (mAIData.mActModeSub == 2) {
                atn::Vector3 direction = mAIData.mActTarget->GetPosition() - mPosition;
                *length = direction.GetLength();
                if (*length < mAIData.mDistance) {
                    if (*length > 0.01f) {
                        *rotation = atn::GetRotationFromDirection(direction.GetNormalize());
                    }
                    *length = 0.0f;
                } else {
                    mAIData.mActModeSub = 0;
                    mAIData.mActEndFlg = 0;
                    pointMove.SetTarget(mAIData.mActTarget, mPosition, 0);
                    pointMove.mGoalDistance = 0.8f * mAIData.mDistance;
                    pointMove.Start();
                }
            }
            break;
        case CharaAIData::ACT_MOVE_TO_CIRCLE:
            if (mAIData.mActModeSub == 0) {
                atn::Vector3 position;
                float radius;
                if (AIManager::Instance()->FindNearestRecoverCircle(this, &position, &radius)) {
                    mAIData.mActModeSub = 1;
                    pointMove.SetPosition(position, mPosition, 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
                    pointMove.mGoalDistance = 0.75f * radius;
                    pointMove.Start();
                } else {
                    mAIData.mActModeSub = -1;
                    mAIData.mActEndFlg = 1;
                }
            } else if (mAIData.mActModeSub == 1) {
                pointMove.Update();
                atn::Vector3 move(pointMove.GetMoveVector());
                *speed *= Config::Order()->GetHealCircleSpeedRate();
                if (move.GetSquareLength() > 0.01f) {
                    *length = move.GetLength();
                    move.Normalize();
                    *rotation = atn::GetRotationFromDirection(move);
                }
                if (pointMove.IsStopped()) {
                    mAIData.mActModeSub = 2;
                    mAIData.mActEndFlg = 1;
                }
            }
            break;
        case CharaAIData::ACT_MOVE_TO_BASE_AREA:
            if (mAIData.mActModeSub == 0) {
                atn::Vector3 position;
                if (AIManager::Instance()->FindBaseArea(this, &position)) {
                    mAIData.mActModeSub = 1;
                    pointMove.SetPosition(position, mPosition, 0.0f, CharaPointMove::FLAG_ANY_ROTATION);
                    pointMove.mGoalDistance = 20.0f;
                    pointMove.Start();
                } else {
                    mAIData.mActModeSub = -1;
                    mAIData.mActEndFlg = 1;
                }
            } else if (mAIData.mActModeSub == 1) {
                pointMove.Update();
                atn::Vector3 move(pointMove.GetMoveVector());
                if (move.GetSquareLength() > 0.01f) {
                    *length = move.GetLength();
                    move.Normalize();
                    *rotation = atn::GetRotationFromDirection(move);
                }
                if (pointMove.IsStopped() ||
                    (mAIData.mStateTimer % 15 == 0 && !AIManager::Instance()->IsOutOfAiArea(this))) {
                    mAIData.mActModeSub = 2;
                    mAIData.mActEndFlg = 1;
                }
            }
            break;
        case CharaAIData::ACT_GUARD:
            mAIData.mDestPosition = mPosition;
            mAIData.mGuardTarget = mAIData.mActTarget = BattleTask::Order()->GetHelpTarget(this);
            if (mAIData.mTargetEffect != 0 && mAIData.mTargetEffect->IsActive()) {
                mAIData.mDestPosition = mAIData.mTargetEffect->GetPosition();
                mAIData.mDistance = 0.9f * mAIData.mTargetEffect->GetRadius();
            } else if (mAIData.mActTarget != 0) {
                mAIData.mDestPosition = mAIData.mActTarget->GetPosition();
            }
            mAIData.mDestPosition.y = mPosition.y;
            if (mAIData.mActModeSub == 0) {
                if (!GetGuard()) {
                    SetGuard(1);
                    SetLookTarget(mAIData.mTarget);
                }
                atn::Vector3 direction = mAIData.mDestPosition - mPosition;
                float squareLength = direction.GetSquareLength();
                if (squareLength > 0.0f) {
                    direction.Normalize();
                }
                if (squareLength < 0.8f * (0.8f * (mAIData.mDistance * mAIData.mDistance))) {
                    *rotation = atn::GetRotationFromDirection(direction);
                    mAIData.mActEndFlg = 1;
                } else {
                    mAIData.mActModeSub = 1;
                    mAIData.mActEndFlg = 0;
                }
            } else if (mAIData.mActModeSub == 1) {
                if (!GetGuard()) {
                    SetGuard(1);
                    SetLookTarget(mAIData.mTarget);
                }
                atn::Vector3 direction = mAIData.mDestPosition - mPosition;
                float squareLength = direction.GetSquareLength();
                if (squareLength > 0.0f) {
                    direction.Normalize();
                }
                if (squareLength < 0.7f * (0.7f * (mAIData.mDistance * mAIData.mDistance))) {
                    mAIData.mActModeSub = 0;
                    mAIData.mActEndFlg = 1;
                    *rotation = atn::GetRotationFromDirection(direction);
                } else if (squareLength < mAIData.mDistance * mAIData.mDistance) {
                    *length = 1.0f;
                    *rotation = atn::GetRotationFromDirection(direction);
                } else {
                    mAIData.mActModeSub = 2;
                    mAIData.mActEndFlg = 0;
                    if (mAIData.mTargetEffect != 0 && mAIData.mTargetEffect->IsActive()) {
                        pointMove.SetPosition(mAIData.mDestPosition, mPosition, 0.0f,
                                              CharaPointMove::FLAG_ANY_ROTATION);
                    } else if (mAIData.mActTarget != 0) {
                        pointMove.SetTarget(mAIData.mActTarget, mPosition, 0);
                    }
                    pointMove.mGoalDistance = 0.8f * mAIData.mDistance;
                    pointMove.Start();
                }
            } else if (mAIData.mActModeSub == 2) {
                if (GetGuard()) {
                    SetGuard(0);
                    SetLookTarget(0);
                }
                pointMove.Update();
                atn::Vector3 move(pointMove.GetMoveVector());
                if (move.GetSquareLength() > 0.01f) {
                    *length = 1.0f;
                    move.Normalize();
                }
                *rotation = atn::GetRotationFromDirection(move);
                if (pointMove.IsStopped()) {
                    float distance = (mAIData.mDestPosition - mPosition).GetLength();
                    if (mAIData.mTargetEffect != 0 && mAIData.mTargetEffect->IsActive()) {
                        if (distance > mAIData.mDistance) {
                            pointMove.SetPosition(mAIData.mDestPosition, mPosition, 0.0f,
                                                  CharaPointMove::FLAG_ANY_ROTATION);
                            pointMove.mGoalDistance = 0.8f * mAIData.mDistance;
                            pointMove.Start();
                        } else {
                            mAIData.mActModeSub = 1;
                            mAIData.mActEndFlg = 0;
                        }
                    } else if (distance > 2.0f * mAIData.mDistance) {
                        pointMove.SetTarget(mAIData.mActTarget, mPosition, 0);
                        pointMove.mGoalDistance = 0.8f * mAIData.mDistance;
                        pointMove.Start();
                    } else {
                        mAIData.mActModeSub = 1;
                        mAIData.mActEndFlg = 0;
                    }
                }
            }
            break;
        case CharaAIData::ACT_MOTION_1:
        case CharaAIData::ACT_MOTION_2:
        case CharaAIData::ACT_MOTION_3:
            if (mAIData.mActModeSub == 0) {
                if (mAIData.mMotionIds[0] != -1) {
                    mAIData.mActCount--;
                    mModel.SetActiveSetNum(1);
                    mModel.SetMotionSpeed(0, 1.0f);
                    mModel.SetMotionWeight(0, 1.0f);
                    mModel.SetMotion(0, mAIData.mMotionIds[0], 0.0f, mAIData.mLoopMotion && mAIData.mActCount <= 0, 0,
                                     0.1f, 1);
                    mAIData.mActModeSub++;
                } else {
                    mAIData.mActModeSub = -1;
                    mAIData.mActEndFlg = 1;
                }
            } else if (mAIData.mActModeSub > 0) {
                if (mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0)) {
                    if (mAIData.mMotionIds[mAIData.mActModeSub] != -1) {
                        mAIData.mActCount--;
                        mModel.SetActiveSetNum(1);
                        mModel.SetMotionSpeed(0, 1.0f);
                        mModel.SetMotionWeight(0, 1.0f);
                        mModel.SetMotion(0, mAIData.mMotionIds[mAIData.mActModeSub], 0.0f,
                                         mAIData.mLoopMotion && mAIData.mActCount <= 0, 0, 0.1f, 1);
                        mAIData.mActModeSub++;
                    } else {
                        mAIData.mActModeSub = -1;
                        mAIData.mActEndFlg = 1;
                    }
                }
            }
            break;
    }
    return 1;
}

// 0x8013C564
void CharaTask::ControlActionSub(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara) {
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    if (BattleTask::instance_ != 0 && !mHide) {
        moveSpeed = BattleTask::instance_->CalcMoveSpeed(this, moveSpeed);
    }
    moveSpeed *= mMoveSpeed;
    if (mStatus.CheckCondition(CharaStatus::COND_STONE)) {
        moveSpeed *= MAX(0.3f, 1.0f - GetStoneTimeRate());
    }
    if (mStatus.CheckCondition(CharaStatus::COND_BETOBETO)) {
        moveSpeed *= 0.5f;
    }
    moveSpeed *= mStatus.GetMotionSpeedRate();
    if (mCtrlMode == CONTROL_MODE_POINT_MOVE) {
        float distance = mPointMove.GetDistance();
        if (distance >= 0.0f && distance < 20.0f) {
            moveSpeed = MIN(1.2f, moveSpeed);
        }
    }
    if (GetHide()) {
        mWallRunCount = 0;
        if (mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
            CheckFloor();
        } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            MoveWithTurn(speed, targetRotation, moveSpeed, 0);
        } else {
            MoveAlongHideWall(speed, targetRotation, moveSpeed);
        }
    } else if (mInWater || mCannonball != 0) {
        mWallRunCount = 0;
        moveSpeed = MIN(0.52f, moveSpeed);
        MoveWithTurn(speed, targetRotation, MAX(0.52f, mMoveSpeed * moveSpeed), 0);
    } else if (mDragTarget != 0) {
        moveSpeed = 0.6f;
        MoveWithTurn(speed, targetRotation, MAX(0.6f, mMoveSpeed * moveSpeed), 0);
    } else if (mGuard || mGuardStance) {
        mWallRunCount = 0;
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            MoveWithTurn(speed, targetRotation, moveSpeed, ignoreChara);
        } else {
            moveSpeed *= 0.675f;
            if (mLookTarget != 0) {
                MoveLockOn(speed, targetRotation, moveSpeed);
            } else {
                MoveWithoutTurn(speed, targetRotation, moveSpeed);
            }
        }
    } else {
        MoveWithTurn(speed, targetRotation, moveSpeed, ignoreChara);
    }
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        UseFrontObject(mPosition, mVelocity);
    }
    if (!(atn::Abs(position.x - mPosition.x) < FLT_EPSILON &&
          atn::Abs(position.y - mPosition.y) < FLT_EPSILON &&
          atn::Abs(position.z - mPosition.z) < FLT_EPSILON)) {
        mMovedAfterHideSide = 1;
    }
}

// Is a movement that hits something tried again in small steps?
static bool RetriesHitInSteps(const CharaTask* chara) {
    if (chara->IsPlayer()) {
        return true;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_DUNGEON &&
        GameTask::instance_->mOption.mMapId == db::DUNGEON_CANNON_BASE) {
        return GameTask::instance_->mOption.mMapSubId == 2;
    }
    return false;
}

// Is it one of the people of the town that fall over when they are run into?
static bool IsFallingPerson(const CharaTask* chara) {
    std::string name = atn::FileGetLeaf(chara->GetModel()->GetName());
    if (name == "np131_a00.model" || name == "np206_a00.model" || name == "np038_f00.model" ||
        name == "np131_a01.model" || name == "np206_a01.model" || name == "np038_f01.model") {
        return true;
    }
    return false;
}

// 0x8013CB68
void CharaTask::MoveWithTurn(float speed, const atn::Vector3& targetRotation, float moveSpeed, int ignoreChara) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_DIVE) {
        mCharaFlags &= ~(CHARA_FLAG_STEEP | CHARA_FLAG_EDGE);
    }
    if (CheckFlag(CHARA_FLAG_STEEP)) {
        moveSpeed *= 0.3f;
    }
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    if (mDragTarget != 0) {
        rotation.y += (float)M_PI;
    }
    float angle = atn::NormalizeAngle(targetRotation.y - rotation.y);
    float step = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    moveSpeed *= step;
    float y = rotation.y;
    y += GetTurn(angle);
    rotation.y = atn::NormalizeAngle(y);
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        float limit = 0.25f;
        if (mInertia < 0.5f) {
            limit = 0.0f;
        }
        float rate = atn::Abs(angle / (float)M_PI) - limit;
        if (rate < 0.0f) {
            rate = 0.0f;
        }
        rate /= 1.0f - limit;
        speed *= 1.0f - 1.5f * rate;
        if (speed < 0.0f) {
            speed = 0.0f;
        }
    } else {
        speed = 0.0f;
    }
    mTurnTwist += 0.25f * (0.7f * angle) - 0.4f * mTurnTwist;
    if (atn::Abs(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x -= mVelocity.x * MIN(1.0f, 0.7f * step);
    mVelocity.z -= mVelocity.z * MIN(1.0f, 0.7f * step);
    atn::Vector3 velocity;
    velocity.x = mInertia * sinf(rotation.y);
    velocity.y = 0.0f;
    velocity.z = mInertia * cosf(rotation.y);
    velocity.x *= MIN(1.0f, step);
    velocity.y *= MIN(1.0f, step);
    velocity.z *= MIN(1.0f, step);
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        mVelocity.y -= -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    } else if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY) && !CheckFlag(CHARA_FLAG_SWIM)) {
        if (!(mRemote && mCtrlMode == CONTROL_MODE_PROGRAM &&
              ((mCtrlModeSub >= CTRL_SUB_CHARGE && mCtrlModeSub <= CTRL_SUB_WALL_UP) ||
               (mCtrlModeSub >= CTRL_SUB_CHANT && mCtrlModeSub <= CTRL_SUB_MAGIC) ||
               mCtrlModeSub == CTRL_SUB_WALL_SLASH ||
               mCtrlModeSub == CTRL_SUB_PARALYZED))) {
            mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
            if (mVelocity.y < 0.0f) {
                mVelocity.y = MIN(mVelocity.y, -0.4f);
            }
        }
    }
    velocity.x += mPushVelocity.x * MIN(1.0f, step);
    velocity.z += mPushVelocity.z * MIN(1.0f, step);
    velocity.y += mPushVelocity.y;
    mPushVelocity -= GetBrake(mPushVelocity, step);
    mPushVelocity.y = 0.0f;
    if (!(mPushVelocity.GetLength() >= 0.1f)) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    velocity += mVelocity * step;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }
    bool collides = true;
    if (IsNpc() || TownTask::instance_ != 0) {
        if (mNoCollision) {
            collides = false;
        }
        float squareDistance = atn::RenderManager::instance_->GetViewSquareDistance(mPosition);
        if (squareDistance > 450.0f * 450.0f) {
            collides = false;
        } else if (squareDistance > 200.0f * 200.0f && GetUpdateCount() % 2 != 0) {
            collides = false;
        }
    }
    if (mSwallowed) {
        collides = false;
    }
    if (TownTask::instance_ != 0 && collides && !TownTask::instance_->IsBlockReady(mPosition)) {
        collides = false;
    }
    bool canTurn = true;
    if (collides) {
        if (mNoCollisionCount > 3) {
            atn::Vector3 bottom;
            bottom = position;
            atn::Vector3 top;
            top = position;
            top.y += mCollisionHeight;
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
                bottom = top;
                top = position;
            }
            atn::Vector3 ground;
            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&ground, top, bottom,
                                                                      GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                                      &mColliCapsule, 0)) {
                position.y = ground.y;
            } else if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
                top.y += mCollisionHeight;
                if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&ground, top, bottom,
                                                                          GetColliMask() |
                                                                          atn::ColliList::QUERY_NO_CHARA,
                                                                          &mColliCapsule, 0)) {
                    position.y = ground.y;
                }
            }
        }
        atn::ColliResult entry;
        atn::Vector3 start;
        start = position;
        atn::Sphere sphere = GetColliSphere(position);
        if (mIgnoreCharaColli) {
            ignoreChara = 1;
        }
        unsigned int mask = ignoreChara != 0 ? 0x80000000 : 0;
        mask |= GetColliMask();
        if (RetriesHitInSteps(this)) {
            mask |= atn::ColliList::QUERY_RETRY_STEPS;
        }
        int hit = atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, velocity, sphere.mRadius, mask,
                                                               &mColliCapsule, 0);
        if (CheckFlag(CHARA_FLAG_PASS_WALLS)) {
            velocity.y = 0.0f;
            position += velocity;
        } else {
            position = entry.mPosition;
            position -= mColliOffset;
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
                position.y += sphere.mRadius;
            } else {
                position.y -= sphere.mRadius;
            }
        }
        if (hit) {
            if ((entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND) {
                velocity.y = 0.0f;
            }
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING) &&
                (entry.mFlags & atn::ColliResult::HIT_CEILING) == atn::ColliResult::HIT_CEILING) {
                velocity.y = 0.0f;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_STEEP) == atn::ColliResult::HIT_STEEP) {
                velocity.y = MAX(velocity.y, -3.0f);
                mCharaFlags |= CHARA_FLAG_STEEP;
                if ((entry.mFlags & atn::ColliResult::HIT_STEEP_FRONT) == atn::ColliResult::HIT_STEEP_FRONT &&
                    (entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND &&
                    velocity.GetSquareLength() > 0.1f &&
                    !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_OTTOTTO)) {
                    mCharaFlags |= CHARA_FLAG_EDGE;
                }
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_A) == atn::ColliResult::HIT_EXPLOSION_A) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_A;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_B) == atn::ColliResult::HIT_EXPLOSION_B) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_B;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_C) == atn::ColliResult::HIT_EXPLOSION_C) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_C;
                mExplosionPosition = entry.mSurfacePoint;
            }
        }
        mInWater = entry.IsAttribute(COLLI_ATTR_UNDERWATER) && !CheckFlag(CHARA_FLAG_NO_WATER);
        if ((mCharaFlags & CHARA_FLAG_SWIM) == CHARA_FLAG_SWIM) {
            mInWater = 1;
        }
        mFloorAttribute = entry.GetAttribute();
        if (hit && (entry.mFlags & atn::ColliResult::HIT_CHARA) == atn::ColliResult::HIT_CHARA &&
            mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            mCharaHitTime = MIN(1.0f + mCharaHitTime, 90.0f);
            if (!mIgnoreCharaColli && mCharaHitTime > 45.0f) {
                mIgnoreCharaColli = 1;
            }
        } else {
            if (mCharaHitTime > 0.0f) {
                mCharaHitTime = MAX(mCharaHitTime - 0.7f, 0.0f);
            }
            if (mIgnoreCharaColli && mCharaHitTime <= 15.0f) {
                mIgnoreCharaColli = 0;
            }
        }
        if (hit && (entry.mFlags & atn::ColliResult::HIT_CHARA) == atn::ColliResult::HIT_CHARA) {
            CharaTask* other = static_cast<CharaTask*>(entry.mOwner->GetOwner());
            if (GetType() == TYPE_PLAYER && mMainArms != 0 && mAIData.mBattleMode == 0 && GameTask::instance_ != 0 &&
                other->GetType() == TYPE_FRIEND &&
                GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DG004_PROGRESS) >= 48) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_VAULT_FRIEND);
            }
            if ((GetType() == TYPE_PLAYER || GetType() == TYPE_ENEMY) && mMainArms == 0) {
                bool push = true;
                int heavy = 0;
                if (other->mCtrlMode == CONTROL_MODE_PROGRAM && other->mCtrlModeSub == CTRL_SUB_PUSHED_DOWN &&
                    !static_cast<chr::ControlPushedDown*>(other->mControl.get())->CanPushAgain()) {
                    push = false;
                }
                if (mInertia < 0.8f) {
                    push = false;
                }
                if (other->GetType() == TYPE_ENEMY) {
                    if (other->mIdTable->mSpecialType == SpecialEnemyBase::TYPE_CHASER) {
                        if (!static_cast<ChaserNpc*>(other)->IsPushable()) {
                            push = false;
                        }
                    } else {
                        push = false;
                    }
                }
                if ((other->mPointFlags & gs::NpcSetPoint::FLAG_NO_PUSH) == gs::NpcSetPoint::FLAG_NO_PUSH &&
                    !(mCtrlMode == CONTROL_MODE_POINT_MOVE &&
                      (mPointMove.mFlags & CharaPointMove::FLAG_NO_PUSH) == CharaPointMove::FLAG_NO_PUSH)) {
                    push = false;
                }
                if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                    push = false;
                }
                if (other->IsSlipping()) {
                    push = false;
                }
                if (ChaseManager::sInstance != 0 &&
                    ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
                    if (other->GetType() == TYPE_PLAYER || other->IsFriend()) {
                        push = false;
                    }
                    if (other->IsSameSide(this, 1)) {
                        push = false;
                    }
                    if (GetType() == TYPE_PLAYER && other->IsFriend()) {
                        if (push) {
                            other->AddPush((other->mPosition - start).GetNormalize(), this);
                        }
                        push = false;
                    }
                }
                if (push && GetType() == TYPE_PLAYER && IsFallingPerson(other) &&
                    !(mCtrlMode == CONTROL_MODE_POINT_MOVE &&
                      (mPointMove.mFlags & CharaPointMove::FLAG_NO_PUSH) == CharaPointMove::FLAG_NO_PUSH) &&
                    !(GameTask::instance_ != 0 && GameTask::instance_->GetFavorabilityLevel() >= 2)) {
                    if (GameTask::instance_ != 0 && GameTask::instance_->GetFavorabilityLevel() == 1) {
                        atn::Vector3 way = (other->mPosition - start).GetNormalize();
                        if (mCtrlMode == CONTROL_MODE_PLAYER) {
                            StartPushedDown((-way + GetDirection()).GetNormalize(), 1, 0, 0);
                        }
                    } else {
                        atn::Vector3 way = (other->mPosition - start).GetNormalize();
                        if (mCtrlMode == CONTROL_MODE_PLAYER) {
                            StartPushedDown((-way + GetDirection()).GetNormalize(), 1, 0, 0);
                        }
                        return;
                    }
                }
                if (push) {
                    if ((other->IsNpc() && other->mAIData.mIsAssigned) ||
                        (other->IsFriend() &&
                         (other->mPointFlags & gs::NpcSetPoint::FLAG_HEAVY) == gs::NpcSetPoint::FLAG_HEAVY)) {
                        heavy = 1;
                    }
                    atn::Vector3 way = (other->mPosition - start).GetNormalize();
                    other->StartPushedDown(way, 0, heavy, IsPlayer());
                    if (GetType() == TYPE_PLAYER && ChaserNpc::GetInstance() != 0 &&
                        ChaserNpc::GetInstance()->GetState() != ChaserNpc::STATE_NONE) {
                        if (Config::instance_->mChaseNpc.playerHit) {
                            StartPushedDown(-way, 1, heavy, 0);
                        }
                    } else if (GetType() == TYPE_ENEMY && ChaserNpc::GetInstance() != 0 &&
                               ChaserNpc::GetInstance()->GetState() != ChaserNpc::STATE_NONE) {
                        if (Config::instance_->mChaseNpc.runnerHit) {
                            StartPushedDown(-way, 1, heavy, 0);
                        }
                    } else if (GetType() == TYPE_ENEMY && mIdTable->mSpecialType == SpecialEnemyBase::TYPE_CHASER) {
                        StartPushedDown((-way + GetDirection()).GetNormalize(), 1, 0, 0);
                    }
                    return;
                }
            }
        }
        bool fall = false;
        if ((!hit || (entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND) &&
            !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_FALL) &&
            !CheckFlag(CHARA_FLAG_SWIM) &&
            !IsNpc() && mCtrlMode != CONTROL_MODE_PROGRAM) {
            atn::Vector3 top;
            top = position;
            atn::Vector3 bottom;
            bottom = position;
            top.y += 3.0f;
            bottom.y -= 7.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHit(0, top, bottom, atn::ColliList::QUERY_NO_CHARA,
                                                               &mColliCapsule, 0)) {
                fall = true;
            }
            if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && bottom.y < 0.0f) {
                fall = false;
            }
        }
        if (fall) {
            mFallCount++;
            if (mFallCount > 1) {
                atn::Vector3 center;
                center = position;
                atn::Vector3 move(0.0f, -3.0f, 0.0f);
                if (!atn::ColliList::GetInstance()->FindSphereHitPosition(0, center, move, 3.0f,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    StartDropDown(velocity);
                } else {
                    mFallCount = 0;
                }
            }
        } else {
            mFallCount = 0;
            if (hit &&
                ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
                 Config::instance_->mPlayer.mWallMountleTest)) {
                if (JumpAtEdge(position, velocity)) {
                    canTurn = false;
                }
            }
        }
        atn::Vector3 move = velocity + (position - start);
        float lean = 0.0f;
        if (move.GetSquareLength() > 0.001f && speed > 0.001f) {
            lean = atn::NormalizeAngle(atn::GetRotationFromDirection(move.GetNormalize()).y - mRotation.y);
        }
        lean *= 2.0f;
        mLeanTwist = MAX(MIN(mLeanTwist - 0.5f * lean, (float)M_PI / 3.0f), -(float)M_PI / 3.0f);
        mLeanTwist *= 0.9f;
        mNoCollisionCount = 0;
        if (mMainArms != 0) {
            if (!RunUpWall(position, velocity)) {
                if (ClimbOver(position, velocity)) {
                    canTurn = false;
                } else if (mStatus.CheckCondition(CharaStatus::COND_SLIP) &&
                           (mCtrlMode == CONTROL_MODE_PLAYER || mCtrlMode == CONTROL_MODE_AI) &&
                           !CheckFlag(CHARA_FLAG_NO_SLIP) && !mInWater &&
                           (mVelocity.GetSquareLength() > 1.0f || mInertia > 0.5f)) {
                    StartSlip(0);
                    return;
                }
            }
        } else if (!(mCtrlMode == CONTROL_MODE_PROGRAM && (mCtrlModeSub == 0x3C || mCtrlModeSub == CTRL_SUB_SITTING))) {
            if (SitDownAtEdge(position, velocity)) {
                return;
            }
            if (ClimbOver(position, velocity)) {
                canTurn = false;
            }
        }
    } else {
        velocity.y = 0.0f;
        if (mCtrlMode == CONTROL_MODE_AI && mAIData.mPointMove.IsValid()) {
            float length = velocity.GetLength();
            float distance = mAIData.mPointMove.GetMoveVector().GetLengthXZ();
            if (length > 0.0001f && distance > 0.0001f) {
                velocity.y = mAIData.mPointMove.GetMoveVector().y / (distance / length);
            }
        } else if (mCtrlMode == CONTROL_MODE_POINT_MOVE && mPointMove.IsValid()) {
            float length = velocity.GetLength();
            float distance = mPointMove.GetMoveVector().GetLengthXZ();
            if (length > 0.0001f && distance > 0.0001f) {
                velocity.y = mPointMove.GetMoveVector().y / (distance / length);
            }
        }
        position += velocity;
        velocity.y = 0.0f;
        mNoCollisionCount++;
    }
    if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && position.y < 0.0f) {
        position.y = 0.0f;
        velocity.y = 0.0f;
    }
    mPosition = position;
    if (canTurn) {
        mRotation = rotation;
        if (mDragTarget != 0) {
            mRotation.y -= (float)M_PI;
        }
    }
    mVelocity = velocity;
}

// Inlined in 0x8013C564 and removed by the linker; the name is descriptive. The registers of the two points show the
// function, the order of the weak functions shows that it stands behind 0x8013CB68.
void CharaTask::CheckFloor() {
    atn::ColliResult entry;
    atn::Vector3 start = mPosition;
    start.y += 5.0f;
    atn::Vector3 end = mPosition;
    end.y -= 5.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mInWater = entry.IsAttribute(COLLI_ATTR_UNDERWATER) && !CheckFlag(CHARA_FLAG_NO_WATER);
        if (mInWater) {
            EndHide();
        }
    }
}

// 0x80140588
void CharaTask::MoveLockOn(float speed, const atn::Vector3& targetRotation, float moveSpeed) {
    float step = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    atn::NormalizeAngle(targetRotation.y - rotation.y);  // the result is not used
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        speed *= 1.5f;
    } else {
        speed = 0.0f;
    }
    atn::Vector3 velocity;
    velocity.x = speed * (float)sin(targetRotation.y);
    velocity.y = 0.0f;
    velocity.z = speed * (float)cos(targetRotation.y);
    velocity *= step;
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x -= mVelocity.x * MIN(1.0f, 0.7f * step);
    mVelocity.z -= mVelocity.z * MIN(1.0f, 0.7f * step);
    if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY) && !CheckFlag(CHARA_FLAG_SWIM)) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    velocity.x += mPushVelocity.x * step;
    velocity.z += mPushVelocity.z * step;
    velocity.y += mPushVelocity.y;
    mPushVelocity -= GetBrake(mPushVelocity, step);
    mPushVelocity.y = 0.0f;
    if (!(mPushVelocity.GetLength() >= 0.1f)) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    velocity += mVelocity;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }
    bool canTurn = true;
    if (atn::RenderManager::instance_->GetViewSquareDistance(mPosition) < 450.0f * 450.0f) {
        atn::ColliResult entry;
        atn::Vector3 start;
        start = position;
        atn::Sphere sphere = GetColliSphere(position);
        unsigned int mask = GetColliMask();
        if (RetriesHitInSteps(this)) {
            mask |= atn::ColliList::QUERY_RETRY_STEPS;
        }
        int hit = atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, velocity, sphere.mRadius, mask,
                                                               &mColliCapsule, 0);
        if (CheckFlag(CHARA_FLAG_PASS_WALLS)) {
            velocity.y = 0.0f;
            position += velocity;
        } else {
            position = entry.mPosition;
            position -= mColliOffset;
            position.y -= sphere.mRadius;
        }
        if (hit) {
            if ((entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND) {
                velocity.y = 0.0f;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_STEEP) == atn::ColliResult::HIT_STEEP &&
                (entry.mFlags & atn::ColliResult::HIT_STEEP_FRONT) == atn::ColliResult::HIT_STEEP_FRONT &&
                (entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND &&
                velocity.GetSquareLength() > 0.1f &&
                !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_OTTOTTO)) {
                mCharaFlags |= CHARA_FLAG_EDGE;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_A) == atn::ColliResult::HIT_EXPLOSION_A) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_A;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_B) == atn::ColliResult::HIT_EXPLOSION_B) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_B;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_C) == atn::ColliResult::HIT_EXPLOSION_C) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_C;
                mExplosionPosition = entry.mSurfacePoint;
            }
        }
        mInWater = entry.IsAttribute(COLLI_ATTR_UNDERWATER) && !CheckFlag(CHARA_FLAG_NO_WATER);
        if ((mCharaFlags & CHARA_FLAG_SWIM) == CHARA_FLAG_SWIM) {
            mInWater = 1;
        }
        mFloorAttribute = entry.GetAttribute();
        bool fall = false;
        if ((!hit || (entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND) &&
            !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_FALL) &&
            !CheckFlag(CHARA_FLAG_SWIM) &&
            !IsNpc() && mCtrlMode != CONTROL_MODE_PROGRAM) {
            atn::Vector3 top;
            top = position;
            atn::Vector3 bottom;
            bottom = position;
            top.y += 3.0f;
            bottom.y -= 7.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHit(0, top, bottom, atn::ColliList::QUERY_NO_CHARA,
                                                               &mColliCapsule, 0)) {
                fall = true;
            }
            if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && bottom.y < 0.0f) {
                fall = false;
            }
        }
        if (fall) {
            mFallCount++;
            if (mFallCount > 1) {
                atn::Vector3 center;
                center = position;
                atn::Vector3 move(0.0f, -3.0f, 0.0f);
                if (!atn::ColliList::GetInstance()->FindSphereHitPosition(0, center, move, 3.0f,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    StartDropDown(velocity);
                } else {
                    mFallCount = 0;
                }
            }
        } else {
            mFallCount = 0;
            if (hit &&
                ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
                 Config::instance_->GetPlayerConfig().mWallMountleTest)) {
                JumpAtEdge(position, velocity);
            }
        }
        if (ClimbOver(position, velocity)) {
            canTurn = false;
        } else if (mStatus.CheckCondition(CharaStatus::COND_SLIP) &&
                   (mCtrlMode == CONTROL_MODE_PLAYER || mCtrlMode == CONTROL_MODE_AI) &&
                   !CheckFlag(CHARA_FLAG_NO_SLIP) &&
                   !mInWater && (mVelocity.GetSquareLength() > 1.0f || mInertia > 0.5f)) {
            StartSlip(0);
            return;
        }
    } else {
        velocity.y = 0.0f;
        if (mAIData.mPointMove.IsValid()) {
            float length = velocity.GetLength();
            float distance = mAIData.mPointMove.GetMoveVector().GetLengthXZ();
            if (length > 0.0001f && distance > 0.0001f) {
                velocity.y = mAIData.mPointMove.GetMoveVector().y / (distance / length);
            }
        }
        position += velocity;
        mNoCollisionCount++;
    }
    if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && position.y < 0.0f) {
        position.y = 0.0f;
        velocity.y = 0.0f;
    }
    atn::Vector3 look = mLookTarget->mPosition - position;
    look.y = 0.0f;
    if (atn::Abs(look.GetSquareLength()) < FLT_EPSILON) {
        look.Set(0.0f, 0.0f, 0.1f);
    }
    look.Normalize();
    atn::DirectionToRotation(look);
    float angle = atn::NormalizeAngle(look.y - rotation.y);
    float y = rotation.y;
    float rate = mTurnRate;
    if (mInWater && CheckFlag(CHARA_FLAG_SWIM)) {
        rate *= 0.1f;
    }
    float scale = atn::Abs(angle / (float)M_PI);
    scale *= 0.75f;
    rate *= 1.0f + scale;
    float turn = angle * rate;
    rotation.y = y + MIN(angle, MAX(0.5f, turn));
    mTurnTwist += 0.25f * (0.7f * angle) - 0.4f * mTurnTwist;
    if (atn::Abs(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mPosition = position;
    if (canTurn) {
        mRotation = rotation;
    }
    mVelocity = velocity;
}

// 0x80141674
void CharaTask::MoveAlongHideWall(float speed, const atn::Vector3& targetRotation, float moveSpeed) {
    float step = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    atn::Vector3 move(0.0f, 0.0f, 1.0f);
    move.Transform(atn::RotMatrixY(targetRotation.y));
    float dot = move.Dot(mHideDirection);
    atn::Vector3 side = mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    const atn::Vector3* corner = 0;
    // Indexes of the hide points at both ends of the edge.
    // The array follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
    int points[2] = {0, 0};
    if (dot < -0.5f) {
        move = -mHideDirection;
        corner = &mHideStart;
        mHideForward = 0;
        points[0] = mHideStartNo - 1;
        points[1] = mHideEndNo - 1;
    } else if (dot > 0.5f) {
        move = mHideDirection;
        corner = &mHideEnd;
        mHideForward = 1;
        points[0] = mHideEndNo - 1;
        points[1] = mHideStartNo - 1;
    } else {
        move.Set(0.0f, 0.0f, 0.0f);
    }
    if (corner != 0) {
        atn::Vector3 distance = position - *corner;
        if (distance.GetSquareLength() < (distance + move).GetSquareLength()) {
            GameScene::HideWall edge;
            move = *corner - position;
            if (GameTask::instance_->FindNextHideWall(&edge, this, points[0], points[1], &move)) {
                EndHide();
                StartHide(edge, 1);
            }
        }
    }
    mInertia = 0.0f;
    mVelocity.x = 0.0f;
    mVelocity.z = 0.0f;
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        speed *= 0.5f;
    } else {
        speed = 0.0f;
    }
    move *= speed * step;
    float length = move.GetLength();
    mModel.SetActiveSetNum(1);
    mModel.SetMotionWeight(0, 1.0f);
    mModel.SetMotionSpeed(0, 1.0f);
    if (length > 0.0f) {
        if (mHideLow) {
            int motionNo = mHideForward ? mBaseMotions[BASE_MOTION_HIDE_LOW_MOVE_FORWARD]
                                        : mBaseMotions[BASE_MOTION_HIDE_LOW_MOVE_BACK];
            mModel.SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
        } else if (GetGuard()) {
            mModel.SetMotion(0, mHideForward ? MOTION_ID::CH_HSS08 : MOTION_ID::CH_HSS09, 0.0f, 1, 0, 0.1f, 1);
        } else {
            int motionNo = mHideForward ? mBaseMotions[BASE_MOTION_HIDE_HIGH_MOVE_FORWARD]
                                        : mBaseMotions[BASE_MOTION_HIDE_HIGH_MOVE_BACK];
            mModel.SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
        }
    } else {
        if (mHideLow) {
            int motionNo = mHideForward ? mBaseMotions[BASE_MOTION_HIDE_LOW_FORWARD]
                                        : mBaseMotions[BASE_MOTION_HIDE_LOW_BACK];
            mModel.SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
        } else if (GetGuard()) {
            mModel.SetMotion(0, MOTION_ID::CH_HSS10, 0.0f, 1, 0, 0.1f, 1);
        } else {
            int motionNo = mHideForward ? mBaseMotions[BASE_MOTION_HIDE_HIGH_FORWARD]
                                        : mBaseMotions[BASE_MOTION_HIDE_HIGH_BACK];
            mModel.SetMotion(0, motionNo, 0.0f, 1, 0, 0.1f, 1);
        }
    }
    ClearTwist();
    rotation.y = atn::NormalizeAngle(atn::GetRotationFromDirection(side).y);
    atn::Vector3 velocity;
    velocity = move;
    if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY) && !CheckFlag(CHARA_FLAG_SWIM)) {
        mVelocity.y += step * (-98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate));
    }
    velocity.x += mVelocity.x;
    velocity.y += mVelocity.y;
    velocity.z += mVelocity.z;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }
    atn::ColliResult entry;
    atn::Vector3 start;
    start = position;
    atn::Vector3 front = GetDirection();
    atn::Sphere sphere = GetColliSphere(position);
    sphere.mCenter -= front * 2.5f;
    sphere.mRadius = 3.0f;
    unsigned int mask = GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
    int hit = atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, velocity, sphere.mRadius, mask,
                                                           &mColliCapsule, 0);
    position = entry.mPosition;
    position -= sphere.mCenter - start;
    position.y = start.y;
    velocity.y = 0.0f;
    atn::ColliResult wall;
    mask = GetColliMask() | atn::ColliList::QUERY_ONLY_CHARA;
    sphere = GetColliSphere(position);
    sphere.mRadius = mColliCapsule.GetRadius();
    sphere.mCenter += front * 2.0f;
    if (atn::ColliList::GetInstance()->FindSphereHit(&wall, sphere.mCenter, atn::Vector3(0.0f, 0.0f, 0.0f),
                                                     sphere.mRadius, mask, &mColliCapsule, 0)) {
        position = wall.mPosition - front * 2.0f;
        position.y = start.y;
    }
    if (hit) {
        if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_A) == atn::ColliResult::HIT_EXPLOSION_A) {
            mCharaFlags |= CHARA_FLAG_EXPLOSION_A;
            mExplosionPosition = entry.mSurfacePoint;
        }
        if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_B) == atn::ColliResult::HIT_EXPLOSION_B) {
            mCharaFlags |= CHARA_FLAG_EXPLOSION_B;
            mExplosionPosition = entry.mSurfacePoint;
        }
        if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_C) == atn::ColliResult::HIT_EXPLOSION_C) {
            mCharaFlags |= CHARA_FLAG_EXPLOSION_C;
            mExplosionPosition = entry.mSurfacePoint;
        }
    }
    mPosition = position;
    mRotation = rotation;
    mVelocity.y = velocity.y;
    atn::Segment segment;
    segment.mStart = mHideStart;
    segment.mEnd = mHideEnd;
    segment.mEnd.y = segment.mStart.y;
    atn::Vector3 nearest;
    atn::GetSquareDistance(mPosition, segment, &nearest);
    mPosition = nearest;
    float rate = (mHideStart - nearest).GetLengthXZ() / (mHideStart - mHideEnd).GetLengthXZ();
    mPosition.y = mHideStart.y + (mHideEnd.y - mHideStart.y) * rate;
    atn::Vector3 top;
    top = mPosition;
    top.y += 5.0f;
    atn::Vector3 bottom;
    bottom = mPosition;
    bottom.y -= 5.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, top, bottom,
                                                      GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        mPosition.y = entry.mContact.y;
        mInWater = entry.IsAttribute(COLLI_ATTR_UNDERWATER) && !CheckFlag(CHARA_FLAG_NO_WATER);
        if (mInWater) {
            EndHide();
        }
    }
}

// 0x801426A4
void CharaTask::MoveWithoutTurn(float speed, const atn::Vector3& targetRotation, float moveSpeed) {
    float step = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    float angle = 0.0f;
    atn::Vector3 position = mPosition;
    atn::Vector3 rotation = mRotation;
    rotation.y = targetRotation.y;
    mInertia *= 0.85f;
    if (mInertia < 0.001f) {
        mInertia = 0.0f;
    }
    if (speed > 1.0f) {
        speed = 1.0f;
    }
    if (speed > 0.4f) {
        speed = (speed - 0.4f) / 0.6f;
        speed *= moveSpeed;
        speed *= 1.5f;
        if (speed < 0.0f) {
            speed = 0.0f;
        }
    } else {
        speed = 0.0f;
        if (!(atn::Abs(mVelocity.GetSquareLength()) < FLT_EPSILON)) {
            rotation.y = atn::GetRotationFromDirection(mVelocity.GetNormalize()).y;
        }
    }
    mTurnTwist += 0.25f * (0.7f * angle) - 0.4f * mTurnTwist;
    if (atn::Abs(mTurnTwist) < 0.001f) {
        mTurnTwist = 0.0f;
    }
    mInertia += 0.26f * speed - 0.125f * mInertia;
    ControlMotion();
    mVelocity.x -= mVelocity.x * MIN(1.0f, 0.7f * step);
    mVelocity.z -= mVelocity.z * MIN(1.0f, 0.7f * step);
    atn::Vector3 velocity;
    velocity.x = mInertia * sinf(rotation.y);
    velocity.y = 0.0f;
    velocity.z = mInertia * cosf(rotation.y);
    velocity *= step;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        mVelocity.y -= -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    } else if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GRAVITY) && !CheckFlag(CHARA_FLAG_SWIM)) {
        mVelocity.y += -98.1f / (Config::instance_->mFrameRate * Config::instance_->mFrameRate);
    }
    velocity += mPushVelocity;
    mPushVelocity -= GetBrake(mPushVelocity, step);
    mPushVelocity.y = 0.0f;
    if (!(mPushVelocity.GetLength() >= 0.1f)) {
        mPushVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    velocity += mVelocity;
    if (velocity.y < -6.0f) {
        velocity.y = -6.0f;
    }
    if ((atn::RenderManager::instance_->mCamera.GetPosition() - mPosition).GetSquareLength() < 450.0f * 450.0f) {
        if (mNoCollisionCount > 4) {
            atn::Vector3 bottom;
            bottom = position;
            atn::Vector3 top;
            top = position;
            top.y += mCollisionHeight;
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
                bottom = top;
                top = position;
            }
            atn::Vector3 hit;
            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&hit, top, bottom,
                                                                      GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                                      &mColliCapsule, 0)) {
                position.y = hit.y;
            }
        }
        atn::ColliResult entry;
        atn::Vector3 start;
        start = position;
        atn::Sphere sphere = GetColliSphere(position);
        unsigned int mask = GetColliMask();
        if (RetriesHitInSteps(this)) {
            mask |= atn::ColliList::QUERY_RETRY_STEPS;
        }
        int hit = atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, velocity, sphere.mRadius, mask,
                                                               &mColliCapsule, 0);
        if (CheckFlag(CHARA_FLAG_PASS_WALLS)) {
            velocity.y = 0.0f;
            position += velocity;
        } else {
            position = entry.mPosition;
            position -= mColliOffset;
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
                position.y += sphere.mRadius;
            } else {
                position.y -= sphere.mRadius;
            }
        }
        if (hit) {
            if ((entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND) {
                velocity.y = 0.0f;
            }
            if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING) &&
                (entry.mFlags & atn::ColliResult::HIT_CEILING) == atn::ColliResult::HIT_CEILING) {
                velocity.y = 0.0f;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_STEEP) == atn::ColliResult::HIT_STEEP &&
                (entry.mFlags & atn::ColliResult::HIT_STEEP_FRONT) == atn::ColliResult::HIT_STEEP_FRONT &&
                (entry.mFlags & atn::ColliResult::HIT_GROUND) == atn::ColliResult::HIT_GROUND &&
                velocity.GetSquareLength() > 0.1f &&
                !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_OTTOTTO)) {
                mCharaFlags |= CHARA_FLAG_EDGE;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_A) == atn::ColliResult::HIT_EXPLOSION_A) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_A;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_B) == atn::ColliResult::HIT_EXPLOSION_B) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_B;
                mExplosionPosition = entry.mSurfacePoint;
            }
            if ((entry.mFlags & atn::ColliResult::HIT_EXPLOSION_C) == atn::ColliResult::HIT_EXPLOSION_C) {
                mCharaFlags |= CHARA_FLAG_EXPLOSION_C;
                mExplosionPosition = entry.mSurfacePoint;
            }
        }
        mInWater = entry.IsAttribute(COLLI_ATTR_UNDERWATER) && !CheckFlag(CHARA_FLAG_NO_WATER);
        if ((mCharaFlags & CHARA_FLAG_SWIM) == CHARA_FLAG_SWIM) {
            mInWater = 1;
        }
        mFloorAttribute = entry.GetAttribute();
        bool fall = false;
        if ((!hit || (entry.mFlags & atn::ColliResult::HIT_GROUND) != atn::ColliResult::HIT_GROUND) &&
            !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_FALL) &&
            !CheckFlag(CHARA_FLAG_SWIM) &&
            !IsNpc() && mCtrlMode != CONTROL_MODE_PROGRAM) {
            atn::Vector3 top;
            top = position;
            atn::Vector3 bottom;
            bottom = position;
            top.y += 3.0f;
            bottom.y -= 7.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHit(0, top, bottom, atn::ColliList::QUERY_NO_CHARA,
                                                               &mColliCapsule, 0)) {
                fall = true;
            }
            if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && bottom.y < 0.0f) {
                fall = false;
            }
        }
        if (fall) {
            mFallCount++;
            if (mFallCount > 1) {
                atn::Vector3 center;
                center = position;
                atn::Vector3 move(0.0f, -3.0f, 0.0f);
                if (!atn::ColliList::GetInstance()->FindSphereHitPosition(0, center, move, 3.0f,
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    StartDropDown(velocity);
                } else {
                    mFallCount = 0;
                }
            }
        } else {
            mFallCount = 0;
            if (hit &&
                ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
                 Config::instance_->mPlayer.mWallMountleTest)) {
                JumpAtEdge(position, velocity);
            }
        }
        mNoCollisionCount = 0;
        if (!ClimbOver(position, velocity) && mStatus.CheckCondition(CharaStatus::COND_SLIP) &&
            (mCtrlMode == CONTROL_MODE_PLAYER || mCtrlMode == CONTROL_MODE_AI) && !CheckFlag(CHARA_FLAG_NO_SLIP) &&
            !mInWater &&
            (mVelocity.GetSquareLength() > 1.0f || mInertia > 0.5f)) {
            StartSlip(0);
            return;
        }
    } else {
        velocity.y = 0.0f;
        if (mAIData.mPointMove.IsValid()) {
            float length = velocity.GetLength();
            float distance = mAIData.mPointMove.GetMoveVector().GetLengthXZ();
            if (length > 0.0001f && distance > 0.0001f) {
                velocity.y = mAIData.mPointMove.GetMoveVector().y / (distance / length);
            }
        }
        position += velocity;
        mNoCollisionCount++;
    }
    if (CheckFlag(CHARA_FLAG_ABOVE_ZERO) && position.y < 0.0f) {
        position.y = 0.0f;
        velocity.y = 0.0f;
    }
    mPosition = position;
    mVelocity = velocity;
}

// 0x801437D0
void CharaTask::ControlMotion() {
    if (mCrouch) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl && !mControl->EnableControlMotion()) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_MOTION || mRemote) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_AI && mAIData.mActMode >= CharaAIData::ACT_MOTION_1 &&
        mAIData.mActMode <= CharaAIData::ACT_MOTION_3 && !mAIData.mActEndFlg) {
        return;
    }
    float step = atn::RenderConfig::instance_->GetFrameStep() * mModel.GetModelMotionSpeed();
    if (mGuard || mGuardStance) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        float speed = mVelocity.GetLength();
        if (mInertia <= 0.01f || !(speed > 0.01f)) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_GUARD), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
            return;
        }
        atn::Vector3 direction = GetDirection();
        atn::Vector3 move = mVelocity;
        move.Normalize();
        float dot = direction.Dot(move);
        if (dot > (float)cos((float)M_PI / 4.0f)) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_GUARD_WALK_FORWARD), 0.0f, 1, 0, 0.1f, 1);
        } else if (dot > (float)cos((float)M_PI * 3.0f / 4.0f)) {
            float angle = atn::GetRotationFromDirection(move).y;
            if (atn::NormalizeAngle(angle - mRotation.y) > 0.0f) {
                mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_GUARD_WALK_LEFT), 0.0f, 1, 0, 0.1f, 1);
            } else {
                mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_GUARD_WALK_RIGHT), 0.0f, 1, 0, 0.1f, 1);
            }
        } else {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_GUARD_WALK_BACK), 0.0f, 1, 0, 0.1f, 1);
        }
        float limit = mSubArms != 0 ? 2.0f : 2.5f;
        float rate = speed / mGuardMotionSpeed;
        mModel.SetMotionSpeed(0, limit < rate ? limit : rate);
        return;
    }
    if (mCannonball != 0) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        float speed = mVelocity.GetLength();
        if (mInertia <= 0.01f || !(speed > 0.01f)) {
            mModel.SetMotion(0, MOTION_ID::CH_THC01, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mModel.SetMotion(0, MOTION_ID::CH_THC02, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, speed / 0.25f);
        }
        mCharaFlags &= ~CHARA_FLAG_STEEP;
        return;
    }
    if (mInWater) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        float speed = mVelocity.GetLength();
        if (mInertia <= 0.01f || speed <= 0.01f) {
            mModel.SetMotion(0, (mCharaFlags & CHARA_FLAG_SWIM) == CHARA_FLAG_SWIM ? MOTION_ID::CH_MSN005_01
                             : MOTION_ID::CH_MSN005, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mModel.SetMotion(0, (mCharaFlags & CHARA_FLAG_SWIM) == CHARA_FLAG_SWIM ? MOTION_ID::CH_MSN000_01
                             : MOTION_ID::CH_MSN000, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        }
        mCharaFlags &= ~CHARA_FLAG_STEEP;
        return;
    }
    if (mDragTarget != 0) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_IOA05B, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        mCharaFlags &= ~CHARA_FLAG_STEEP;
        return;
    }
    if (mDragger != 0) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotion(0, MOTION_ID::CH_IOA06B, 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(0, 1.0f);
        return;
    }
    if (GetCarried()) {
        return;
    }
    if (mCarriedChara != 0) {
        mCarriedChara->mModel.SetMotion(0, MOTION_ID::CH_CARRY02, 1.0f, 1, 0, 0.1f, 1);
        mCarriedChara->mModel.SetActiveSetNum(1);
        mCarriedChara->mModel.SetMotionWeight(0, 1.0f);
        mCarriedChara->mModel.SetMotionSpeed(0, 0.0f);
        mCarriedChara->mModel.SetMotionFrame(0, mModel.GetMotionFrame(3));
    }
    if (IsCaughtByThread()) {
        return;
    }
    if (GetAttractHateCharging()) {
        return;
    }
    if ((mCharaFlags & CHARA_FLAG_STEEP) == CHARA_FLAG_STEEP) {
        mCharaFlags &= ~CHARA_FLAG_STEEP;
        float speed = 0.0f;
        if (step > 0.0f) {
            speed = mInertia / step;
        }
        float rate = speed / 0.4f;
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (!(speed > 0.001f)) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WAIT), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else {
            mModel.SetMotion(0, MOTION_ID::CH_IMA12_00, 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, rate);
        }
        return;
    }

    // Mixes standing, walking, running and dashing by the speed.
    const atn::Motion* walkMotion = mModel.GetMotion(GetBaseMotions(BASE_MOTION_WALK));
    float walkLength = walkMotion != 0 ? walkMotion->GetLastFrame() : 30.0f;
    if (0.0f == walkLength) {
        walkLength = 1.0f;
    }
    const atn::Motion* runMotion = mModel.GetMotion(GetBaseMotions(BASE_MOTION_SLOW_RUN));
    float runLength = runMotion != 0 ? runMotion->GetLastFrame() : 30.0f;
    if (0.0f == runLength) {
        runLength = 1.0f;
    }
    const atn::Motion* dashMotion = mModel.GetMotion(GetBaseMotions(BASE_MOTION_RUN));
    float dashLength = dashMotion != 0 ? dashMotion->GetLastFrame() : 30.0f;
    if (0.0f == dashLength) {
        dashLength = 1.0f;
    }
    float walkRate = walkLength / runLength;
    float runRate = runLength / dashLength;
    float walk = mMotionSpeeds.x;
    float walkMax = walk * walkRate;
    float run = mMotionSpeeds.y;
    float runMax = run * runRate;
    float dash = mMotionSpeeds.z;
    float speed = 0.0f;
    if (step > 0.0f) {
        speed = mInertia / step;
    }
    if (!(speed < 1000000.0f)) {
        speed = 0.0f;
        mInertia = 0.0f;
        mVelocity.Set(0.0f, 0.0f, 0.0f);
        mRotation.Set(0.0f, 0.0f, 0.0f);
    }
    float blend;
    float walkSpeed;
    float runSpeed;
    float dashSpeed;
    if (speed < walk) {
        blend = speed / walk;
        walkSpeed = 1.0f;
        runSpeed = walkSpeed;
        dashSpeed = walkSpeed / walkRate;
    } else if (speed < walkMax) {
        blend = 1.0f;
        walkSpeed = 1.0f + (walkRate - 1.0f) * ((speed - walk) / (walkMax - walk));
        runSpeed = walkSpeed / walkRate;
        dashSpeed = 0.0f;
    } else if (speed < run) {
        float t = (speed - walkMax) / (run - walkMax);
        blend = 1.0f + t;
        walkSpeed = walkRate;
        runSpeed = 1.0f;
        dashSpeed = runSpeed;
    } else if (speed < runMax) {
        blend = 2.0f;
        walkSpeed = 0.0f;
        runSpeed = 1.0f + (runRate - 1.0f) * ((speed - run) / (runMax - run));
        dashSpeed = runSpeed / runRate;
    } else if (speed < dash) {
        float t = (speed - runMax) / (dash - runMax);
        blend = 2.0f + t;
        walkSpeed = 0.0f;
        runSpeed = runRate;
        dashSpeed = 1.0f;
    } else {
        blend = 3.0f;
        walkSpeed = 0.0f;
        dashSpeed = 1.0f + (speed / dash - 1.0f);
        runSpeed = dashSpeed * runRate;
    }

    float distance = 200.0f;
    if (IsNpc() || TownTask::instance_ != 0) {
        distance = atn::RenderConfig::instance_->mHalfMotion;
    }
    if (atn::RenderManager::instance_->GetViewSquareDistance(mPosition) >
        distance * distance) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (blend < 0.5f) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WAIT), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 1.0f);
        } else if (blend < 1.5f) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WALK), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, walkSpeed);
        } else if (blend < 2.5f) {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_SLOW_RUN), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, runSpeed);
        } else {
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_RUN), 0.0f, 1, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, dashSpeed);
        }
        return;
    }

    mModel.SetActiveSetNum(3);
    float standWeight = 1.0f - blend;
    if (standWeight < 0.0f) {
        standWeight = 0.0f;
    } else if (standWeight > 1.0f) {
        standWeight = 1.0f;
    }
    int set = 0;
    mModel.SetMotion(set, mCarriedChara != 0 ? MOTION_ID::CH_WTS00 : GetBaseMotions(BASE_MOTION_WAIT),
                     0.0f, 1, 0, 0.1f, 1);
    mModel.SetMotionSpeed(set, 1.0f);
    mModel.SetMotionWeight(set, standWeight);
    set++;
    if (blend < 2.0f) {
        float walkWeight = 1.0f - atn::Abs(1.0f - blend);
        if (walkWeight < 0.0f) {
            walkWeight = 0.0f;
        } else if (walkWeight > 1.0f) {
            walkWeight = 1.0f;
        }
        bool change = mModel.GetMotionNo(set) != GetBaseMotions(BASE_MOTION_WALK);
        mModel.SetMotion(set, GetBaseMotions(BASE_MOTION_WALK), 0.0f, 1, 0, 0.1f, 1);
        if (change) {
            mModel.SetMotionFrame(set, walkRate * mModel.GetMotionFrame(set + 1));
        }
        mModel.SetMotionSpeed(set, walkSpeed);
        mModel.SetMotionWeight(set, walkWeight);
        set++;
    }
    float runWeight = 1.0f - atn::Abs(2.0f - blend);
    if (runWeight < 0.0f) {
        runWeight = 0.0f;
    } else if (runWeight > 1.0f) {
        runWeight = 1.0f;
    }
    bool change = set == 1 && mModel.GetMotionNo(set) != GetBaseMotions(BASE_MOTION_SLOW_RUN);
    mModel.SetMotion(set, GetBaseMotions(BASE_MOTION_SLOW_RUN), 0.0f, 1, 0, 0.1f, 1);
    if (change) {
        mModel.SetMotionFrame(set, mModel.GetMotionFrame(set + 1));
    }
    mModel.SetMotionSpeed(set, runSpeed);
    mModel.SetMotionWeight(set, runWeight);
    if (set == 2) {
        if (!(atn::Abs(walkRate * mModel.GetMotionFrame(2) - mModel.GetMotionFrame(1)) < FLT_EPSILON)) {
            mModel.SetMotionFrame(2, mModel.GetMotionFrame(1) / walkRate);
        }
    }
    if (blend >= 2.0f) {
        float dashWeight = blend - 2.0f;
        if (dashWeight < 0.0f) {
            dashWeight = 0.0f;
        } else if (dashWeight > 1.0f) {
            dashWeight = 1.0f;
        }
        mModel.SetMotion(set + 1, GetBaseMotions(BASE_MOTION_RUN), 0.0f, 1, 0, 0.1f, 1);
        mModel.SetMotionSpeed(set + 1, dashSpeed);
        mModel.SetMotionWeight(set + 1, dashWeight);
        if (set + 1 == 2) {
            if (!(atn::Abs(runRate * mModel.GetMotionFrame(2) - mModel.GetMotionFrame(1)) < FLT_EPSILON)) {
                mModel.SetMotionFrame(2, mModel.GetMotionFrame(1) / runRate);
            }
        }
    }
    if (blend <= 0.04f) {
        mModel.SetMotionFrame(1, 16.0f);
        mModel.SetMotionFrame(2, 16.0f);
    }
}

// Does the player steer this partner with the AI commands? Inlined in CharaTask::StartChantControl and
// ChangeChantSkill, the name is descriptive.
static inline bool IsFriendSteered(const CharaTask* chara) {
    return chara->GetType() == CharaTask::TYPE_FRIEND && Config::instance_->GetEnableHoldBack() &&
           GameTask::Order() != 0 && GameTask::instance_->IsGatheringEnabled();
}

static inline bool IsPlayerType(int type) { return 0 <= type && type < 7; }

// 0x801446F0
void CharaTask::StopMove() {
    mVelocity.x = 0.0f;
    mVelocity.y = 0.0f;
    mVelocity.z = 0.0f;
    mInertia = 0.0f;
    ClearTwist();
}

// Record for the speed of a motion of the model, 0 without one.
const db::MotionSpeed* CharaTask::GetMotionSpeed(int motionNo) const {
    const atn::Motion* motion = mModel.GetMotion(motionNo);
    return motion != 0 ? FindMotionSpeed(motion->mHandle.GetName()) : 0;
}

// 0x80144710
void CharaTask::CalcBaseMatrix() {
    atn::Matrix3x4 matrix;
    if (mAttachMatrix != 0) {
        matrix = *mAttachMatrix;
        mPosition = matrix.GetTranslation();
        matrix.ClearTranslation();
        atn::Vector3 direction = matrix * atn::Vector3(0.0f, 0.0f, 1.0f);
        direction.y = 0.0f;
        mRotation = atn::GetRotationFromDirection(direction);
        matrix = *mAttachMatrix;
    } else {
        if (atn::Vector3::IsInfinite(mPosition.y) || atn::Vector3::IsInfinite(mPosition.x) ||
            atn::Vector3::IsInfinite(mPosition.z)) {
            mPosition = mSavedPosition;
        } else {
            mSavedPosition = mPosition;
        }
        matrix = atn::TransMatrix(mPosition);
        if (atn::Vector3::IsInfinite(mRotation.y) || atn::Vector3::IsInfinite(mRotation.x) ||
            atn::Vector3::IsInfinite(mRotation.z)) {
            mRotation.Set(0.0f, 0.0f, 0.0f);
        }
        matrix.RotateYXZ(mRotation);
        if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING) && mCtrlMode != CONTROL_MODE_EVENT) {
            matrix.RotateZ(M_PI);
        }
        matrix.Scale(mScale);
    }
    mModel.SetMatrix(matrix);
}

// How much of a timer has run. Inlined in CharaTask::GetDissolveHeight and UpdateDissolve, the name is descriptive.
// Inferred: the references, with values the registers are others.
static float GetTimerRate(const int& time, const int& max) {
    return 1.0f - (float)time / (float)max;
}

// The height at which a character that comes or goes is cut off.
float CharaTask::GetDissolveHeight() {
    float height = mDissolveHeight;
    if (mStoneTime > 0) {
        height *= MIN(0.75f, MAX(GetTimerRate(mStoneTime, mStoneTimeMax), 0.01f));
    }
    return height;
}

// This and the two helpers next to it are inlined in CharaTask::Update, the names are descriptive. 50.0f and 60.0f
// stand in front of the constants of 0x80144F4C, so it was a normal function above it, short enough to be inlined.
// Draws only the part of the models above or below a height that moves with a timer.
void CharaTask::UpdateDissolve() {
    if (mStatus.CheckCondition(CharaStatus::COND_STONE) || mEventStone) {
        SetDissolveEffect(mPosition.y + GetDissolveHeight(), mPosition.y, 0, 0);
    } else if (mTimedDissolve) {
        float height = 50.0f;
        height *= MAX(GetTimerRate(mDissolveTime, mDissolveTimeMax), 0.01f);
        SetDissolveEffect(mPosition.y, mPosition.y + height, 3, 0);
    } else if (mTransparent) {
        float height = 60.0f;
        SetDissolveEffect(20.0f + mPosition.y, 20.0f + mPosition.y + height, 1,
                          &atn::DrawHelper::instance_->mFadeTexture);
    } else {
        EndDissolve();
    }
}

// Shows the whole models again.
void CharaTask::EndDissolve() {
    mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
    for (unsigned int i = 0; i < 8; i++) {
        Protector* part = mProtectorParts[i];
        if (part != 0) {
            part->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_TEXTURE_PROJECT);
        }
    }
}

// 0x80144F4C
void CharaTask::SetDissolveEffect(float top, float bottom, int flags, const atn::Texture* texture) {
    atn::Camera camera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_ORTHO);
    camera.mUpVector.Set(0.0f, 1.0f, 0.0f);
    camera.mPosition.Set(0.0f, (bottom + top) * 0.5f, -100.0f);
    camera.mTarget.Set(0.0f, (bottom + top) * 0.5f, 0.0f);
    camera.SetTop(top - bottom);
    camera.SetBottom(0.0f);
    camera.SetLeft(-10.0f);
    camera.SetRight(10.0f);
    camera.CalcMatrix();
    atn::TextureProjectEffect param;
    param.mCamera = camera;
    param.mTexture = texture;
    param.mFlags = flags;
    mModel.SetTextureProjectEffect(param);
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->GetModel()->SetTextureProjectEffect(param);
        }
    }
}

// Is the map one in which the models always stay loaded? Descriptive name.
static bool IsModelResidentMap() {
    if (TownTask::instance_ != 0) {
        return true;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_DUNGEON &&
        GameTask::instance_->mOption.mMapId == db::DUNGEON_LIZARD_CAVE_5 &&
        GameTask::instance_->mOption.mMapSubId == 2) {
        return true;
    }
    return false;
}

// Removes the entries whose time has run out.
// Inlined in Update like the next one, the names are descriptive.
inline void CharaTask::UpdateDamageInfos() {
    for (DamageInfo* info = mDamageInfos.begin(); info != mDamageInfos.end();) {
        info->mTime--;
        if (info->mTime <= 0) {
            mDamageInfos.erase(info);
        } else {
            info++;
        }
    }
}

// 0x80145334
void CharaTask::Update() {
    float forward = 0.0f;
    float push = 10.0f;
    float addRadius = 0.0f;
    int check = 0;
    int useDirection = 0;
    if (GetType() == TYPE_PLAYER) {
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            switch (mCtrlModeSub) {
                case CTRL_SUB_ATTACK:
                case CTRL_SUB_ATTACK_NEXT:
                case CTRL_SUB_DIVE:
                    check = 1;
                    break;
                case CTRL_SUB_CHARGE_ATTACK:
                    if (IsZangurg() || IsBerith()) {
                        addRadius = 2.0f;
                        check = 1;
                        push = 20.0f;
                    }
                    break;
                case CTRL_SUB_SHOOT:
                    if (mCrouch) {
                        forward = 7.0f;
                        check = 1;
                        useDirection = 1;
                    }
                    break;
            }
        } else if (mCtrlMode == CONTROL_MODE_PLAYER) {
            if (GetCrouch()) {
                if (mArmsNo >= 0) {
                    forward = 7.0f;
                    check = 1;
                    useDirection = 1;
                }
            } else if (!GetHide()) {
                check = mInertia > 0.001f;
                push = 3.0f;
            }
        }
    }
    if (check && mNeckNodeNo >= 0) {
        int clear = 1;
        atn::Vector3 move;
        if (useDirection) {
            move = GetDirection() * forward;
        } else {
            atn::Vector3 reference = mModel.GetNodeMatrix(mReferenceNodeNo)->GetTranslation();
            atn::Vector3 neck = mModel.GetNodeMatrix(mNeckNodeNo)->GetTranslation();
            move = neck - reference;
        }
        move.y = 0.0f;
        if (move.GetSquareLength() > 0.01f) {
            if (move.GetNormalize().Dot(GetDirection()) > 0.5f) {
                atn::ColliResult entry;
                unsigned int mask = GetColliMask() | atn::ColliList::QUERY_NO_CHARA;
                atn::Sphere sphere = GetColliSphere(mPosition);
                sphere.mRadius = mCrouch ? 4.0f : 3.0f;
                sphere.mRadius += addRadius;
                if (atn::ColliList::GetInstance()->FindSphereHit(&entry, sphere.mCenter, move, sphere.mRadius, mask,
                                                                 &mColliCapsule, 0)) {
                    atn::Vector3 back = entry.mPosition - (sphere.mCenter + move);
                    back.y = 0.0f;
                    if (back.GetSquareLength() > 0.01f) {
                        if (move.GetNormalize().Dot(back.GetNormalize()) < -0.5f &&
                            (entry.mFlags & atn::ColliResult::HIT_STEEP) != atn::ColliResult::HIT_STEEP) {
                            mWallPushBack = MIN(push, back.GetLength());
                            clear = 0;
                        }
                    }
                }
            }
        }
        if (clear) {
            if (mWallPushBack > 0.01f) {
                mWallPushBack -= MIN(mWallPushBack, mCrouch ? 0.4f : 0.2f);
            }
            if (mCrouch && mCtrlMode == CONTROL_MODE_PLAYER && mModel.GetMotionNo(0) == MOTION_ID::CH_CRG00 &&
                mModel.GetMotionNo(0) != GetBaseMotions(BASE_MOTION_CROUCH)) {
                mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_CROUCH), 0.0f, 1, 0, 0.1f, 1);
            }
        } else if (mCrouch && mCtrlMode == CONTROL_MODE_PLAYER && mModel.GetMotionNo(0) == MOTION_ID::CH_CRG01) {
            mModel.SetMotion(0, MOTION_ID::CH_CRG00, 0.0f, 1, 0, 0.1f, 1);
        }
    } else {
        if (mCtrlMode == CONTROL_MODE_EVENT) {
            mWallPushBack = 0.0f;
        }
        if (mWallPushBack > 0.01f) {
            mWallPushBack -= MIN(mWallPushBack, 0.5f);
        }
    }
    mRotation.x = atn::NormalizeAngle(mRotation.x);
    mRotation.y = atn::NormalizeAngle(mRotation.y);
    mRotation.z = atn::NormalizeAngle(mRotation.z);
    mPushCount--;
    if (mPushCount < 0) {
        mPushCount = 0;
    }
    if (atn::RenderConfig::instance_->mShadowLod) {
        if (mModel.HasShadowLod()) {
            mModel.mUseShadowLod = 1;
            DisablePartsShadow();
        }
    } else {
        if (mModel.HasShadowLod()) {
            mModel.mUseShadowLod = 0;
            EnablePartsShadow();
        }
    }
    UpdateDamageInfos();
    if (mGuard) {
        mGuardFrame++;
        mNoGuardFrame = 0;
    } else {
        mNoGuardFrame++;
        mGuardFrame = 0;
    }
    UpdateDissolve();
    if (mSkipBlend) {
        mSkipBlend = 0;
        mModel.SetMotionBlend(0, 1.0f);
    }
    if (mStatus.CheckCondition(CharaStatus::COND_SHADE)) {
        mModel.SetColor(atn::Color(0.1f, 0.1f, 0.1f, 1.0f));
    } else {
        mModel.SetColor(atn::Color(1.0f, 1.0f, 1.0f, 1.0f));
    }
    mLipSyncControl.Update(&mModel);
    if (HasDragger()) {
        mPosition = mDragger->mPosition;
        mRotation = mDragger->mRotation;
        atn::Vector3 offset(0.0f, 0.0f, 12.0f);
        offset.Transform(atn::EulerMatrix(mRotation));
        mPosition += offset;
        mRotation.y += (float)M_PI;
    }
    if (CheckFlag(CHARA_FLAG_SWIM) && gmk::Ocean::GetInstance() != 0) {
        const atn::Matrix3x4* neck = mModel.GetNodeMatrix(mNeckNodeNo);
        if (neck != 0) {
            atn::Matrix3x4 inverse = atn::GetInverse(mModel.GetMatrix());
            CalcBaseMatrix();
            mModel.MoveNodeMatrices(inverse);
            const gmk::Ocean* ocean = gmk::Ocean::GetInstance();
            float height = neck->GetTranslation().y - mPosition.y;
            atn::Vector3 position = ocean->GetWavePoint(mPosition);
            position.y -= height;
            position.y = (mPrevPositions[0].y + mPrevPositions[1].y + position.y) / 3.0f;
            mPosition = position;
        }
    }
    if (mRemote && MP::Manager2::instance_ != 0) {
        if (!mNetMoved) {
            mPosition += mNetMove;
            mNetMove *= MP::Manager2::instance_->GetCharaSpeedInterpK();
            mRotation.y += MIN(MAX(mNetTurn, -(float)M_PI / 12.0f), (float)M_PI / 12.0f);
            mRotation.y = atn::NormalizeAngle(mRotation.y);
            mNetTurn *= MP::Manager2::instance_->GetCharaSpeedInterpK();
            mNetTurn = atn::NormalizeAngle(mNetTurn);
        } else {
            mNetMoved = 0;
        }
    }
    mPrevPositions[1] = mPrevPositions[0];
    mPrevRotationsY[1] = mPrevRotationsY[0];
    mPrevPositions[0] = mPosition;
    mPrevRotationsY[0] = mRotation.y;
    atn::Matrix3x4 previous = mModel.GetMatrix();
    atn::Matrix3x4 inverse = atn::GetInverse(previous);
    CalcBaseMatrix();
    int lodNo = mModel.GetLodNo();
    if (mCtrlMode == CONTROL_MODE_EVENT) {
        mModel.ResetLodNo();
    } else {
        mModel.UpdateLod();
    }
    int changed = lodNo != mModel.GetPose().mLodNo;
    if (!changed) {
        if ((previous.GetTranslation() - mPosition).GetSquareLength() > 400.0f) {
            changed = 1;
        }
    }
    if (mStatus.CheckCondition(CharaStatus::COND_STONE) && mStoneTime == 0) {
        mModel.mPose.mMtx.AddTranslation(mStoneOffset);
    }

    // The movement of the node "reference" is taken out of the motion and given to the character.
    int restarted = 0;
    atn::MotionBuffer& reference = mModel.GetMotionBuffers()[mReferenceNodeNo];
    atn::Vector3 referencePosition;
    atn::Vector3 referenceRotation;
    if (mMotionMoveFlags != 0) {
        const atn::Motion* motion = mModel.mMotionSets[0].mMotion;
        if (motion != mPrevMotion) {
            restarted = 1;
        }
        mPrevMotion = motion;
        float frame = mModel.GetMotionFrame(0);
        if (frame < mPrevMotionFrame) {
            restarted = 1;
        }
        mPrevMotionFrame = frame;
        referencePosition = reference.mTranslation;
        referenceRotation.Set(0.0f, 0.0f, 1.0f);
        if (!(atn::Abs(reference.mRotation.x) < FLT_EPSILON && atn::Abs(reference.mRotation.y) < FLT_EPSILON &&
              atn::Abs(reference.mRotation.z) < FLT_EPSILON && atn::Abs(reference.mRotation.w) < FLT_EPSILON)) {
            referenceRotation.Transform(atn::QuatMatrix(reference.mRotation));
        }
        atn::DirectionToRotation(referenceRotation);
    }

    int calculate = 1;
    float squareDistance = atn::RenderManager::instance_->GetViewSquareDistance(mPosition);
    int cull = !mNoCull && (IsNpc() || (GetType() != TYPE_PLAYER && mMainArms == 0) || IsModelResidentMap());
    if (GameTask::instance_ != 0 && GameTask::instance_->mActionCameraChara == this) {
        cull = 0;
    }
    if (cull && (mAiNo == 0 || squareDistance > 1600.0f) && !changed && mCtrlMode != CONTROL_MODE_EVENT) {
        mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
    } else {
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SKIP_HIDDEN_MOTION);
    }
    mUpdateCount++;
    if (cull && !changed) {
        float limit = atn::RenderConfig::instance_->mNoMotion;
        if (IsNpc() && mAiNo == 0 && (mPathPoints.size() == 0 || mPathIndex == -1)) {
            limit *= 0.75f;
        }
        if (mCtrlMode == CONTROL_MODE_EVENT) {
            limit *= 15.0f;
        }
        if (squareDistance > limit * limit) {
            calculate = 0;
        } else {
            limit = atn::RenderConfig::instance_->mHalfMotion;
            if (IsNpc() && mAiNo == 0) {
                limit *= 0.75f;
            }
            if (mCtrlMode == CONTROL_MODE_EVENT) {
                limit *= 15.0f;
            }
            if (squareDistance > limit * limit && GetUpdateCount() % atn::RenderConfig::instance_->mHalfRate != 0) {
                calculate = 0;
            }
        }
    }
    int advance = 1;
    if (!(mCtrlMode == CONTROL_MODE_EVENT && mEventStone) && mStatus.CheckCondition(CharaStatus::COND_STONE) &&
        mStoneTime == 0) {
        advance = 0;
        if (!changed) {
            calculate = 0;
        }
    }
    if (mHairBackControl) {
        atn::Motion* motion = mModel.mMotionSets[0].mMotion;
        if (motion != 0) {
            mNoBackHairControl = NeedsBackHairControl(motion->mHandle.GetName()) == 0;
        }
    }
    int command = calculate;
    if (IsNpc()) {
        if (squareDistance > 10000.0f) {
            command = 0;
        }
    } else if (!IsFriend() && IsEnemy() && mBoss != 1) {
        if (squareDistance > 90000.0f) {
            command = 0;
        }
    }
    if (command) {
        mMotionCommand.Update();
    }
    if (calculate) {
        UpdateLookTarget(squareDistance);
        mSightControl.Update();
        if (mProtectorParts[EquipParam::CATEGORY_UPPER] != 0 &&
            mProtectorParts[EquipParam::CATEGORY_UPPER]->GetKind() == Protector::KIND_KANAN_DRESS) {
            if (mMainArms != 0 || mCtrlMode == CONTROL_MODE_EVENT) {
                mModel.SetNodeVariation("leftcoat1", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                        atn::Vector3(1.0f, 1.0f, 1.0f), 8);
                mModel.SetNodeVariation("leftcoat2", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                        atn::Vector3(1.0f, 1.0f, 1.0f), 8);
                mModel.SetNodeVariation("rightcoat1", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                        atn::Vector3(1.0f, 1.0f, 1.0f), 8);
                mModel.SetNodeVariation("rightcoat2", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                        atn::Vector3(1.0f, 1.0f, 1.0f), 8);
            } else {
                mModel.ClearNodeVariation("leftcoat1");
                mModel.ClearNodeVariation("leftcoat2");
                mModel.ClearNodeVariation("rightcoat1");
                mModel.ClearNodeVariation("rightcoat2");
            }
        }
        int updated = mModel.UpdateMotion(advance);
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl) {
            mControl->UpdateMotionCallback();
        }
        if (mUseMotionCallback) {
            UpdateMotionCallback();
        }
        if (mRemote) {
            mModel.GetMotionBuffers()[mReferenceNodeNo].mTranslation = mNetReferenceTranslation;
        }
        if (!restarted && mMotionMoveFlags != 0) {
            if ((mMotionMoveFlags & atn::MotionBuffer::FLAG_TRANSLATION) == atn::MotionBuffer::FLAG_TRANSLATION &&
                (reference.mFlags & atn::MotionBuffer::FLAG_TRANSLATION) == atn::MotionBuffer::FLAG_TRANSLATION) {
                atn::Vector3 move = reference.mTranslation - referencePosition;
                move.Transform(atn::GetRotationMatrix(mModel.GetMatrix()));
                mPosition += move;
                reference.mFlags &= ~atn::MotionBuffer::FLAG_TRANSLATION;
            }
            if ((mMotionMoveFlags & atn::MotionBuffer::FLAG_ROTATION) == atn::MotionBuffer::FLAG_ROTATION &&
                (reference.mFlags & atn::MotionBuffer::FLAG_ROTATION) == atn::MotionBuffer::FLAG_ROTATION) {
                mRotation -= referenceRotation;
                atn::Vector3 rotation(0.0f, 0.0f, 1.0f);
                rotation.Transform(atn::QuatMatrix(reference.mRotation));
                atn::DirectionToRotation(rotation);
                mRotation += rotation;
                reference.mFlags &= ~atn::MotionBuffer::FLAG_ROTATION;
            }
            if ((mMotionMoveFlags & atn::MotionBuffer::FLAG_SCALE) == atn::MotionBuffer::FLAG_SCALE &&
                (reference.mFlags & atn::MotionBuffer::FLAG_SCALE) == atn::MotionBuffer::FLAG_SCALE) {
                mScale = reference.mScale;
                reference.mFlags &= ~atn::MotionBuffer::FLAG_SCALE;
            }
            CalcBaseMatrix();
        }
        if (updated) {
            if (mWallPushBack > 0.01f) {
                mModel.GetMotionBuffers()[mReferenceNodeNo].mTranslation.z -= mWallPushBack;
            }
            mModel.CalcMatrixStack(0);
            if (mWallPushBack > 0.01f) {
                mModel.GetMotionBuffers()[mReferenceNodeNo].mTranslation.z += mWallPushBack;
            }
        } else if (!IsNpc() || mAiNo != 0 || mCtrlMode != CONTROL_MODE_AI) {
            mModel.MoveNodeMatrices(inverse);
        }
        mModel.UpdatePBones();
        if (mUpperRandomMotion >= 0 && mModel.GetMotionFrame(3) >= mModel.GetMotionEndFrame(3)) {
            mUpperRandomMotion = -1;
            mModel.ClearMotion(3, 1.0f);
        }
    } else {
        mSightControl.ClearTarget(0.3f);
        mSightControl.Update();
        if (advance) {
            mModel.AdvanceMotion();
        }
        if (!IsNpc() || mAiNo != 0 || mCtrlMode != CONTROL_MODE_AI) {
            mModel.MoveNodeMatrices(inverse);
        }
    }

    MapTask* map = 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        map = GameTask::instance_->GetCurrentMap();
    }
    if (map == 0 && MapManager::instance_ != 0 && MapManager::instance_->GetMaps().size() != 0) {
        map = MapManager::instance_->GetMaps()[0];
    }
    if (mUseMapBrightness && map != 0) {
        SetBrightness(map->mBrightness);
    }
    UpdateEquipModels(squareDistance);
    UpdateCollision();
    UpdateDamageSphere();
    if (IsNpc() || TownTask::instance_ != 0) {
        if (!(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_PUSHED_AVOID) && mIdTable != 0 &&
            mIdTable->mSpecialType != SpecialEnemyBase::TYPE_CHASER) {
            if (squareDistance < 62500.0f && !mNoCollision) {
                mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            } else {
                mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
            }
        }
        if (!mAIData.mIsAssigned) {
            if (squareDistance < 40000.0f) {
                mCharaFlags |= CHARA_FLAG_NEAR;
            } else {
                mCharaFlags &= ~CHARA_FLAG_NEAR;
            }
        }
    }
    if (mType == TYPE_PLAYER) {
        int aiming = 0;
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            switch (mCtrlModeSub) {
                case CTRL_SUB_CHANT:
                    if (mControl && !mControl->IsCameraCursor()) {
                        BattleTask::instance_->mAimEffColor = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
                        BattleTask::instance_->PlayAimEff(&mProgramAction.mTarget, mSkill != mPrevSkill,
                                                          mProgramAction.mRadius);
                        aiming = 1;
                    }
                    break;
                case CTRL_SUB_CHARGE:
                    if (MP::Manager2::instance_ == 0 && Config::instance_->mPlayer.mTacViewWind &&
                        mCharaId == db::CHARA_ID_ELZA) {
                        break;
                    }
                case CTRL_SUB_CANNON_TARGET:
                    BattleTask::instance_->mAimEffColor = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
                case CTRL_SUB_WALL_UP:
                    BattleTask::instance_->PlayAimEff(&mProgramAction.mTarget, mSkill != mPrevSkill,
                                                      mProgramAction.mRadius);
                    aiming = 1;
                    break;
            }
        }
        if (!aiming && BattleTask::instance_ != 0) {
            BattleTask::instance_->StopAimEff();
        }
        mAiming = aiming;
        if (GameTask::instance_ != 0 && db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA) {
            if (GameTask::instance_->IsMarkEffectEnabled()) {
                if (!mPlayerEfpPlaying) {
                    PlayModelEfp();
                    mPlayerEfpPlaying = 1;
                }
            } else if (mPlayerEfpPlaying) {
                StopModelEfp(0);
                mPlayerEfpPlaying = 0;
            }
        }
    }
    if (mCharaId == db::CHARA_ID_MP_BERITH) {
        if (mGuard) {
            PlayModelEfp();
        } else {
            StopModelEfp(0);
        }
    }
    UpdateAITable();
    if (!IsNpc()) {
        UpdateAttractHate();
        UpdateSurrounded();
        if (mUnk12C4 > 0) {
            mUnk12C4--;
            if (mAIData.mTarget != mAIData.mPrevTarget) {
                mUnk12C4 = 0;
            }
        }
        if (mNoticeMarkTime > 0) {
            mNoticeMarkTime--;
        }
        if (mSpreadReduction > 0.0f) {
            mSpreadReduction -= 1.0f / 90.0f;
            if (mSpreadReduction <= 0.0f) {
                mSpreadReduction = 0.0f;
            }
        }
    }
    if (mVoiceWait > 0) {
        mVoiceWait--;
    }
    if (mAttractAiTime > 0) {
        mAttractAiTime--;
    }
    if (mAttractReactWait > 0) {
        mAttractReactWait--;
    }
    if (mTempArms != 0) {
        if (mTempArmsLoading && !mTempArms->IsLoading() && (mTempSubArms == 0 || !mTempSubArms->IsLoading())) {
            if (mArmsNo == 0) {
                ChangeArms(0, 0, 0);
            }
            mTempArmsLoading = 0;
        }
        if (mTempArms->IsUsedUp()) {
            RemoveSpecialArms(1);
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->PlayArmsUsedUpEfp(0, &mModel);
            }
            atn::SE::Play(sSoundNames[7], 1.0f, 0, -1);
        }
    }
}

// 0x80147A18
void CharaTask::SetBrightness(int brightness) {
    mBrightness = brightness;
    mModel.SetBrightness(brightness);
    if (mMainArms != 0) {
        mMainArms->mModel.SetBrightness(brightness);
        if (mSubArms != 0) {
            mSubArms->mModel.SetBrightness(brightness);
        }
    }
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->GetModel()->SetBrightness(brightness);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->GetModel()->SetBrightness(brightness);
        }
    }
}

// Is the current map one of a town?
static bool IsTownMap() {
    if (GameTask::instance_ != 0) {
        if (GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_TOWN) {
            return true;
        }
        if (GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_DUNGEON) {
            switch (GameTask::instance_->mOption.mMapId) {
                case db::DUNGEON_ARIEL_TAVERN_DAY:
                case db::DUNGEON_GURG_SHIP_2:
                case db::DUNGEON_TRISTA_SHIP:
                case db::DUNGEON_ARIEL_TAVERN_4:
                case db::DUNGEON_ARIEL_TAVERN_NIGHT:
                case db::DUNGEON_ARIEL_TAVERN_3_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_4_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_5:
                case db::DUNGEON_ARIEL_TAVERN_6_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_9:
                case db::DUNGEON_ARIEL_TAVERN_10_TEMP:
                    return true;
            }
        }
    }
    return false;
}

// Is this MP::GAME_MODE_RAID?
static bool IsMpRaidMode() {
    return MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetMode() == MP::GAME_MODE_RAID;
}

// 0x80147B04
void CharaTask::UpdateCollision() {
    mColliSphere.mRadius = mCollisionRadius;
    if (mVaryCollisionRadius) {
        if (mMainArms != 0) {
            if (!GetHide() && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_SWAT_TURN)) {
                mColliSphere.mRadius += 2.0f;
            }
        } else if (mType == TYPE_PLAYER) {
            if (!IsTownMap() && !mHide && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_SWAT_TURN)) {
                mColliSphere.mRadius += 2.0f;
            }
        } else if (mInertia > 2.0f * mMotionSpeeds.x && mMotionSpeeds.z > 2.005f * mMotionSpeeds.x) {
            mColliSphere.mRadius +=
                MIN(2.0f, 2.0f * ((mInertia - 2.0f * mMotionSpeeds.x) / (mMotionSpeeds.z - 2.0f * mMotionSpeeds.x)));
        }
        mColliSphere.mRadius = MAX(0.001f, mColliSphere.mRadius);
    }
    mColliSphere.mCenter = mPosition + mColliOffset;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        mColliSphere.mCenter.y -= mColliSphere.mRadius;
    } else {
        mColliSphere.mCenter.y += mColliSphere.mRadius;
    }
    atn::Vector3 start(mPosition.x, mPosition.y + mColliSphere.mRadius, mPosition.z);
    if (mHide) {
        switch (mHideSide) {
            case CharaPointMove::HIDE_SIDE_START: {
                atn::Vector3 offset(-5.0f, 0.0f, 0.0f);
                offset.Transform(atn::RotMatrixY(mRotation.y));
                start += offset;
                break;
            }
            case CharaPointMove::HIDE_SIDE_END: {
                atn::Vector3 offset(5.0f, 0.0f, 0.0f);
                offset.Transform(atn::RotMatrixY(mRotation.y));
                start += offset;
                break;
            }
            case CharaPointMove::HIDE_SIDE_OVER: {
                atn::Vector3 offset(mHideForward ? 2.0f : -3.0f, 0.0f, -1.0f);
                offset.Transform(atn::RotMatrixY(mRotation.y));
                start += offset;
                break;
            }
        }
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_APPEAR_END) {
        const atn::Matrix3x4* left = mModel.GetNodeMatrix("leftleg");
        const atn::Matrix3x4* right = mModel.GetNodeMatrix("rightleg");
        const atn::Matrix3x4* hips = mModel.GetNodeMatrix("hips");
        if (left != 0 && right != 0) {
            start = (atn::GetTranslation(*left) + atn::GetTranslation(*right)) / 2.0f;
        } else if (hips != 0) {
            start = hips->GetTranslation();
        }
    }
    atn::Vector3 end;
    float radius = mColliSphere.mRadius;
    if (mNeckNodeNo >= 0) {
        end = mModel.GetNodeMatrix(mNeckNodeNo)->GetTranslation();
        end.y -= 1.0f;
        if (mType == TYPE_PLAYER && mHide && mHideSide == CharaPointMove::HIDE_SIDE_NONE) {
            end.x = start.x;
            end.z = start.z;
            radius -= 0.5f;
            start += GetDirection() * 2.0f;
            end += GetDirection() * 2.0f;
        }
    } else {
        end = start;
        end.y += mCollisionHeight - 2.0f * radius;
    }
    if ((mPointFlags & gs::NpcSetPoint::FLAG_COLLI_AT_HIPS) == gs::NpcSetPoint::FLAG_COLLI_AT_HIPS) {
        atn::Vector3 hips = mModel.GetNodeMatrix("hips")->GetTranslation();
        start.x = hips.x;
        start.z = hips.z;
    }
    if (mType == TYPE_ENEMY && IsMpRaidMode() && GetRemote() && IsBoss() != 1) {
        radius += 1.0f;
    }
    mColliCapsule.Set(start, end, radius);
    if (mNoCollision) {
        mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
}

// 0x80148340
void CharaTask::InitDamageSphere() {
    mDamageSpheres.clear();
    mDamageSpheres.reserve(1, MEMORY_TAG_3, "DamageSphereList");
    DamageSphere sphere;
    sphere.mRadius = mCollisionRadius;
    sphere.mPosition = mPosition + mColliOffset;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        sphere.mPosition.y -= sphere.mRadius;
    } else {
        sphere.mPosition.y += sphere.mRadius;
    }
    mDamageSpheres.push_back(sphere);
    mHasBodyDamageSphere = 1;
}

// 0x801489CC
void CharaTask::UpdateDamageSphere() {
    if (!mDamageSpheres.empty()) {
        mDamageSpheres[0].mRadius = mCollisionRadius;
        mDamageSpheres[0].mPosition = mPosition + mColliOffset;
        if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
            mDamageSpheres[0].mPosition.y -= mDamageSpheres[0].mRadius;
        } else {
            mDamageSpheres[0].mPosition.y += mDamageSpheres[0].mRadius;
        }
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_APPEAR_END) {
            const atn::Matrix3x4* hips = mModel.GetNodeMatrix("hips");
            if (hips != 0) {
                mDamageSpheres[0].mPosition = hips->GetTranslation();
            }
        }
    }
}

// 0x80148B0C
CharaTask::DamageSphere* CharaTask::GetDamageSphere(int index) {
    if (index >= 0 && index < (int)mDamageSpheres.size()) {
        return &mDamageSpheres[index];
    }
    return 0;
}

// 0x80148B38
void CharaTask::UpdateEquipModels(float squareDistance) {
    if (mMainArms != 0) {
        if (mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
            const char* node = "rightwepoint";
            if (mModel.GetMotionNo(0) == MOTION_ID::CH_CRG01 || mModel.GetMotionNo(0) == MOTION_ID::CH_ATG01_C) {
                node = "leftwepoint";
            }
            mMainArms->mParentMtx = mModel.GetNodeMatrix(node);
        }
        mMainArms->mModel.SetColor(mModel.GetColor());
        mMainArms->UpdateMatrix();
        if (mSubArms != 0) {
            mSubArms->mModel.SetColor(mModel.GetColor());
            mSubArms->UpdateMatrix();
        }
    }
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->UpdateModel();
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->applyMatrix();
        }
    }
}

// 0x80148CC4
void CharaTask::CalcMatrixStackCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node,
                                        const atn::ModelNodeCallbackContext& context) {
    if (CalcMatrixStackCallbackSub(matrix, node, context)) {
        return;
    }
    if (mSightControl.TurnNode(matrix, node)) {
        return;
    }
    if (strcmp(node.mName, "neck") == 0) {
        if (mMainArms == 0) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mTurnTwist - 0.7f * mLeanTwist));
            matrix->SetTranslation(translation);
        } else if (mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW &&
                   ((mHide && mHideSide != CharaPointMove::HIDE_SIDE_NONE) || GetCrouch())) {
            atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
            atn::Vector3 translation = matrix->GetTranslation();
            atn::Vector3 side = GetDirection().Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
            float angle = 0.4f * -rotation.x;
            if (angle > (float)M_PI * 0.2f) {
                angle = (float)M_PI * 0.2f;
            } else if (angle < -(float)M_PI * 0.2f) {
                angle = -(float)M_PI * 0.2f;
            }
            matrix->ClearTranslation();
            matrix->RotateY(angle);
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(node.mName, "spine") == 0) {
        if (mHide) {
            if (mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
                atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
                float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
                if (atn::Fabs(angle) > (float)M_PI * 0.3f) {
                    angle = angle > 0.0f ? (float)M_PI * 0.3f : -(float)M_PI * 0.3f;
                }
                atn::Vector3 translation = matrix->GetTranslation();
                matrix->ClearTranslation();
                matrix->PreMultiply(atn::RotMatrixY(angle));
                matrix->SetTranslation(translation);
            }
        } else if (mMainArms == 0 && !mCrouch) {
            atn::Vector3 translation = matrix->GetTranslation();
            matrix->ClearTranslation();
            matrix->PreMultiply(atn::RotMatrixY(mLeanTwist + 0.9f * mTurnTwist));
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(node.mName, "hips") == 0) {
        if (mHide) {
            if (mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
                atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
                float angle = atn::NormalizeAngle(rotation.y - mRotation.y);
                if (atn::Fabs(angle) > (float)M_PI * 0.3f) {
                    if (angle > 0.0f) {
                        angle -= (float)M_PI * 0.3f;
                    } else {
                        angle = (float)M_PI * 0.3f + angle;
                    }
                    atn::Vector3 translation = matrix->GetTranslation();
                    matrix->ClearTranslation();
                    matrix->PreMultiply(atn::RotMatrixY(angle));
                    matrix->SetTranslation(translation);
                }
            }
        } else if (GetCrouch() && mCharaId == db::CHARA_ID_MP_BERITH) {
            atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
            atn::Vector3 translation = matrix->GetTranslation();
            float angle = rotation.x;
            if (angle > (float)M_PI / 4.0f) {
                angle = (float)M_PI / 4.0f;
            } else if (angle < -(float)M_PI / 4.0f) {
                angle = -(float)M_PI / 4.0f;
            }
            matrix->ClearTranslation();
            // BUG: angle, which is rotation.x with limits, is not used.
            matrix->RotateZ(0.5f * rotation.x);
            matrix->SetTranslation(translation);
        }
    } else if (strcmp(node.mName, "rightshoulder") == 0 || strcmp(node.mName, "leftshoulder") == 0) {
        if (mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) {
            if (mHide && mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
                atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
                atn::Vector3 translation = matrix->GetTranslation();
                float x = rotation.x;
                if (x > (float)M_PI / 4.0f) {
                    x = (float)M_PI / 4.0f;
                } else if (x < -(float)M_PI * 0.2f) {
                    x = -(float)M_PI * 0.2f;
                }
                float y = 0.0f;
                if (strcmp(node.mName, "leftshoulder") == 0 && x < 0.0f && !GetHideLow()) {
                    if (mHideSide == CharaPointMove::HIDE_SIDE_START) {
                        y = 0.6f * x;
                        x *= 1.1f;
                    } else {
                        y = 0.5f * x;
                    }
                }
                matrix->ClearTranslation();
                matrix->RotateXYZ(x, y, 0.0f);
                matrix->SetTranslation(translation);
            } else if (GetCrouch() && mCharaId != db::CHARA_ID_MP_ZANGURG && mCharaId != db::CHARA_ID_MP_BERITH) {
                if (mModel.GetMotionNo(0) == MOTION_ID::CH_CRG01 || mModel.GetMotionNo(0) == MOTION_ID::CH_ATG01_C) {
                    if (strcmp(node.mName, "leftshoulder") == 0) {
                        atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
                        atn::Vector3 translation = matrix->GetTranslation();
                        float x = rotation.x;
                        if (x > (float)M_PI / 4.0f) {
                            x = (float)M_PI / 4.0f;
                        } else if (x < -(float)M_PI / 4.0f) {
                            x = -(float)M_PI / 4.0f;
                        }
                        matrix->ClearTranslation();
                        matrix->RotateXYZ(0.0f, 0.6f * -x - (float)M_PI * 0.015f, -x - (float)M_PI * 0.02f);
                        matrix->SetTranslation(translation);
                    }
                } else if (mModel.GetMotionNo(0) == MOTION_ID::CH_CRG00 ||
                           mModel.GetMotionNo(0) == MOTION_ID::CH_ATG00_C) {
                    atn::Vector3 rotation = atn::GetRotationFromDirection(mAimDirection);
                    atn::Vector3 translation = matrix->GetTranslation();
                    float x = 0.6f * rotation.x;
                    if (x > (float)M_PI / 4.0f) {
                        x = (float)M_PI / 4.0f;
                    } else if (x < -(float)M_PI * 0.2f) {
                        x = -(float)M_PI * 0.2f;
                    }
                    float y = 0.0f;
                    if (strcmp(node.mName, "leftshoulder") == 0) {
                        y = 0.3f * -x;
                    }
                    matrix->ClearTranslation();
                    matrix->RotateXYZ(x, y, 0.0f);
                    matrix->SetTranslation(translation);
                }
            }
        }
    } else if (strcmp(node.mName, "hair_b") == 0) {
        if (mHairBackControl && !mNoBackHairControl) {
            int neck = mModel.GetNodeNoByName("neck", 0);
            int head = mModel.GetNodeNoByName("head", 0);
            if (neck >= 0 && head >= 0) {
                atn::Vector3 translation = matrix->GetTranslation();
                matrix->ClearTranslation();
                atn::Quaternion neckRotation;
                atn::Quaternion headRotation;
                atn::Vector3 neckDirection(0.0f, 0.0f, 1.0f);
                if ((mModel.GetMotionBuffers()[neck].mFlags & atn::MotionBuffer::FLAG_ROTATION) ==
                    atn::MotionBuffer::FLAG_ROTATION) {
                    neckRotation = mModel.GetMotionBuffers()[neck].mRotation;
                    neckRotation.operator*=(
                        atn::InverseQuaternion(atn::RotQuaternion(mModel.GetChunk()->mNodes[neck]->mRotation)));
                    neckDirection.Transform(atn::QuatMatrix(atn::InverseQuaternion(neckRotation)));
                    atn::DirectionToRotation(neckDirection);
                } else {
                    neckDirection.Set(0.0f, 0.0f, 0.0f);
                }
                atn::Vector3 headDirection(0.0f, 0.0f, 1.0f);
                if ((mModel.GetMotionBuffers()[head].mFlags & atn::MotionBuffer::FLAG_ROTATION) ==
                    atn::MotionBuffer::FLAG_ROTATION) {
                    headRotation = mModel.GetMotionBuffers()[head].mRotation;
                    headRotation.operator*=(
                        atn::InverseQuaternion(atn::RotQuaternion(mModel.GetChunk()->mNodes[head]->mRotation)));
                    headDirection.Transform(atn::QuatMatrix(atn::InverseQuaternion(headRotation)));
                    atn::DirectionToRotation(headDirection);
                } else {
                    headDirection.Set(0.0f, 0.0f, 0.0f);
                }
                matrix->RotateXYZ(0.0f, 0.0f, -(neckDirection.y + headDirection.y));
                matrix->SetTranslation(translation);
            }
        }
    }
}

// Is the shadow of a character left out if it is far above or below the player? Descriptive name.
static bool IsShadowLimited(const CharaTask* chara) {
    if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_NO_SHADOW) == gs::NpcSetPoint::FLAG_NO_SHADOW) {
        return false;
    }
    if (GameTask::instance_ != 0) {
        if (GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_TOWN) {
            return true;
        }
        if (GameTask::instance_->mOption.mMapType == MapTask::MAP_TYPE_DUNGEON) {
            switch (GameTask::instance_->mOption.mMapId) {
                case db::DUNGEON_GURG_SHIP:
                case db::DUNGEON_SARMANDLE_TAVERN:
                case db::DUNGEON_BANDIT_STOREHOUSE:
                case db::DUNGEON_ARIEL_TAVERN_DAY:
                case db::DUNGEON_GURG_SHIP_2:
                case db::DUNGEON_SHIPWRECK:
                case db::DUNGEON_TRISTA_SHIP:
                case db::DUNGEON_GURG_SHIP_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_4:
                case db::DUNGEON_ARIEL_TAVERN_NIGHT:
                case db::DUNGEON_ARIEL_TAVERN_3_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_4_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_5:
                case db::DUNGEON_ARIEL_TAVERN_6_TEMP:
                case db::DUNGEON_ARIEL_TAVERN_9:
                case db::DUNGEON_ARIEL_TAVERN_10_TEMP:
                    return true;
                case db::DUNGEON_CANNON_BASE:
                    return GameTask::instance_->mOption.mMapSubId == 2;
                case db::DUNGEON_CASTLE_2:
                case db::DUNGEON_CASTLE_ESCAPE:
                case db::DUNGEON_CASTLE_INFILTRATION:
                case db::DUNGEON_CASTLE_MOVING:
                case db::DUNGEON_CASTLE_VICTORY:
                case db::DUNGEON_CASTLE_BEFORE_WEDDING:
                case db::DUNGEON_CASTLE_POST_WAR:
                case db::DUNGEON_CASTLE_TO_WATCHTOWER:
                    switch (GameTask::instance_->mOption.mMapSubId) {
                        case 2:
                        case 3:
                        case 6:
                        case 11:
                            return true;
                    }
                    break;
            }
        }
    }
    return false;
}

// The shield on the arm is hidden while the motion or the weapon needs both hands.
// Inlined in DrawRegister, the name is descriptive.
inline bool CharaTask::IsShieldShown() {
    bool shield = !HasCannonball();
    if (shield) {
        unsigned int motion = mModel.GetMotionNo(0);
        shield = motion - MOTION_ID::CH_THC00 > 4;
    }
    if (shield) {
        bool hasCrossbow = HasMainArms();
        if (hasCrossbow) {
            hasCrossbow = GetMainArms()->GetCategory() == ArmsParam::CATEGORY_CROSSBOW;
        }
        shield = !hasCrossbow;
    }
    return shield;
}

// Is it near enough to the camera, but not so near that it is in the way? Inlined in CharaTask::DrawRegister, the name
// is descriptive.
bool CharaTask::IsShownToCamera(float cameraSquareDistance) {
    if (mCtrlMode == CONTROL_MODE_EVENT) {
        return true;
    }
    if ((IsNpc() || TownTask::instance_ != 0) &&
        cameraSquareDistance > tns::draw_distance::scaleSquareDistance(360000.0f)) {
        return false;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCamera().GetMode() != GameCamera::MODE_BIRD_VIEW) {
        atn::Vector3 position;
        if (mNeckNodeNo >= 0) {
            position = mModel.GetNodeMatrix(mNeckNodeNo)->GetTranslation();
        } else if (mReferenceNodeNo >= 0) {
            position = mModel.GetNodeMatrix(mReferenceNodeNo)->GetTranslation();
        } else {
            position = mPosition;
        }
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        float squareDistance =
            screen.z < 0.0f
                ? 0.0f
                : (atn::RenderManager::instance_->GetCamera().GetPosition() - position).GetSquareLengthXZ();
        if (mType == TYPE_PLAYER) {
            int check = 1;
            if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_SHOOT) {
                check = 0;
            } else if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_CROUCH) {
                check = mCrouch && !HasArms();
            }
            if (check) {
                // Is the camera inside the character?
                atn::Vector3 camera = atn::RenderManager::instance_->GetCamera().GetPosition();
                const atn::Matrix3x4* head = mModel.GetNodeMatrix("head");
                const atn::Matrix3x4* neck = mModel.GetNodeMatrix("neck");
                const atn::Matrix3x4* hips = mModel.GetNodeMatrix("hips");
                const atn::Matrix3x4* rightShoulder = mModel.GetNodeMatrix("rightshoulder");
                const atn::Matrix3x4* rightLeg = mModel.GetNodeMatrix("rightupleg");
                const atn::Matrix3x4* leftShoulder = mModel.GetNodeMatrix("leftshoulder");
                const atn::Matrix3x4* leftLeg = mModel.GetNodeMatrix("leftupleg");
                if (head != 0 && neck != 0 && hips != 0 && rightShoulder != 0 && rightLeg != 0 &&
                    leftShoulder != 0 && leftLeg != 0) {
                    atn::Sphere sphere;
                    sphere.mCenter = head->GetTranslation();
                    sphere.mCenter.y += 0.7f;
                    sphere.mRadius = 2.3f;
                    if ((camera - sphere.mCenter).GetSquareLength() < sphere.mRadius * sphere.mRadius) {
                        return false;
                    }
                    atn::Capsule capsule;
                    capsule.mStart = neck->GetTranslation();
                    capsule.mStart.y -= 0.2f;
                    capsule.mEnd = hips->GetTranslation();
                    capsule.mRadius = 1.9f;
                    if (atn::GetSquareDistance(camera, capsule, 0) < capsule.mRadius * capsule.mRadius) {
                        return false;
                    }
                    capsule.mStart = rightShoulder->GetTranslation();
                    capsule.mEnd = rightLeg->GetTranslation();
                    capsule.mRadius = 1.9f;
                    if (atn::GetSquareDistance(camera, capsule, 0) < capsule.mRadius * capsule.mRadius) {
                        return false;
                    }
                    capsule.mStart = leftShoulder->GetTranslation();
                    capsule.mEnd = leftLeg->GetTranslation();
                    capsule.mRadius = 1.9f;
                    if (atn::GetSquareDistance(camera, capsule, 0) < capsule.mRadius * capsule.mRadius) {
                        return false;
                    }
                }
            }
        } else if (mBoss != 1 && squareDistance < 25.0f &&
                   atn::RenderManager::instance_->GetCamera().GetPosition().y - position.y < 20.0f) {
            return false;
        }
    }
    return true;
}

// 0x80149A30
void CharaTask::DrawRegister() {
    if (!Config::instance_->GetDrawChara()) {
        return;
    }
    if (!IsVisible()) {
        return;
    }
    if (mSwallowed) {
        return;
    }
    CoopPlayers::AddOverheadTexts(this);
    float cameraSquareDistance = atn::RenderManager::instance_->GetViewSquareDistance(mPosition);
    mModel.mBoundScale = mCtrlMode != CONTROL_MODE_EVENT ? 1.0f : 1.3f;
    if (!IsShownToCamera(cameraSquareDistance)) {
        return;
    }

    if (GameTask::instance_ != 0 && TownTask::instance_ == 0) {
        bool isReflected = true;
        if (GameTask::instance_ != 0) {
            switch (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_WATER_REFLECTION)) {
                case 1:
                    isReflected = true;
                    if (!IsPlayerOrBoss() && mCtrlMode != CONTROL_MODE_EVENT) {
                        isReflected = false;
                    }
                    break;
                case 2:
                    isReflected = mCtrlMode == CONTROL_MODE_EVENT;
                    break;
                case 3:
                    isReflected = mType == TYPE_ENEMY;
                    break;
            }
        }
        if (isReflected) {
            mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
            if (IsArmsShown()) {
                mMainArms->mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                if (mSubArms != 0) {
                    mSubArms->mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
            for (unsigned int i = 0; i < 8; i++) {
                Protector*& part = mProtectorParts[i];
                if (part != 0 && IsPartVisible(i)) {
                    part->GetModel()->SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
            for (unsigned int i = 0; i < mProtectors.size(); i++) {
                if (mProtectors[i]->IsVisible()) {
                    mProtectors[i]->GetModel()->SetAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
        } else {
            mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
            if (IsArmsShown()) {
                mMainArms->mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                if (mSubArms != 0) {
                    mSubArms->mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
            for (unsigned int i = 0; i < 8; i++) {
                Protector*& part = mProtectorParts[i];
                if (part != 0 && IsPartVisible(i)) {
                    part->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
            for (unsigned int i = 0; i < mProtectors.size(); i++) {
                if (mProtectors[i]->IsVisible()) {
                    mProtectors[i]->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_REFLECT);
                }
            }
        }
    }

    bool shadow = true;
    if (IsShadowLimited(this) && PlayerManager::instance_ != 0) {
        const CharaTask* player = PlayerManager::instance_->GetCharaTop();
        if (player != 0 && mType != TYPE_PLAYER) {
            atn::Vector3 move = player->mPosition - mPosition;
            shadow = atn::Abs(move.y) < 20.0f;
        }
    }
    if (mInWater || mTransparent ||
        (mPointFlags & gs::NpcSetPoint::FLAG_NO_SHADOW) == gs::NpcSetPoint::FLAG_NO_SHADOW) {
        shadow = false;
    }
    if (shadow) {
        mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
    } else {
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
    }
    mModel.DrawRegister();

    int armed = IsArmsShown();
    if (armed) {
        if (MP::Manager2::instance_ != 0 && (mTempArms != 0 || mTempSubArms != 0)) {
            if (mTempArms != 0 && !mTempArms->IsLoading()) {
                mMainArms->DrawRegister();
            }
            if (mTempSubArms != 0 && !mTempSubArms->IsLoading() && mSubArms != 0) {
                mSubArms->DrawRegister();
            }
        } else {
            if (shadow) {
                mMainArms->mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
            } else {
                mMainArms->mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
            }
            mMainArms->DrawRegister();
            if (mSubArms != 0) {
                if (shadow) {
                    mSubArms->mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
                } else {
                    mSubArms->mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
                }
                mSubArms->DrawRegister();
            }
        }
    } else {
        if (mMainArms != 0) {
            mMainArms->StopEfp(1);
        }
        if (mSubArms != 0) {
            mSubArms->StopEfp(1);
        }
    }

    bool shield = IsShieldShown();
    boost::array<Protector*, 8>& parts = mProtectorParts;
    for (unsigned int i = 0; i < 8; i++) {
        Protector* part = parts[i];
        if (part != 0 && IsPartVisible(i)) {
            if (part->mKind == EquipParam::CATEGORY_SHIELD && mStatus.CheckCondition(CharaStatus::COND_GUARD_BREAK)) {
                continue;
            }
            if (part->mKind == EquipParam::CATEGORY_SHIELD) {
                if (shadow) {
                    part->GetModel()->SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
                } else {
                    part->GetModel()->ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
                }
            }
            if (parts[i]->mKind != EquipParam::CATEGORY_SHIELD || shield) {
                parts[i]->DrawModel();
            }
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        if (mProtectors[i]->IsVisible()) {
            mProtectors[i]->refresh();
        }
    }
    int charaId = GetCharaId();
    if (charaId == db::CHARA_ID_MP_ZANGURG) {
        mModel.SetNodeVisible("op_03_shield1", shield);
        mModel.SetNodeVisible("op_03_shield2", shield);
        mModel.SetNodeVisible("op_04_shield_dam_a", shield);
        mModel.SetNodeVisible("op_01_arm1", !shield);
        mModel.SetNodeVisible("op_01_cloth1", !shield);
        mModel.SetNodeVisible("op_01_cloth2", !shield);
        mModel.SetNodeVisible("op_02_arm1", shield);
        mModel.SetNodeVisible("op_02_cloth1", shield);
        mModel.SetNodeVisible("op_02_cloth2", shield);
    } else if (charaId == db::CHARA_ID_MP_BERITH) {
        mModel.SetNodeVisible("archery1", armed);
        mModel.SetNodeVisible("archery1_light", armed);
        mModel.SetNodeVisible("archery2", armed);
        mModel.SetNodeVisible("archery2_light", armed);
    }

    // Debug display.
    atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(mPosition);
    float y = screen.y - 40.0f;
    if (Config::instance_->mDrawCharaColli && cameraSquareDistance < 62500.0f) {
        atn::DrawHelper::instance_->DrawLineSphere(mColliSphere.mCenter, mColliSphere.mRadius, 0.0f, 0xFFFFFF00);
        if (screen.z > 0.0f && screen.z < 1.0f) {
            wchar_t text[256];
            atn::Font::instance_->ConvertUnicode(text, GetCharaIdName(), 256);
            float width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, y, 0.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 12.0f;
            swprintf(text, 256, L"ControlMode %d, %d", mCtrlMode, mCtrlModeSub);
            width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, y, 0.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 12.0f;
            swprintf(text, 256, L"Motion(blend, speed) wt(%.2f, %.2f) wk(%.2f, %.2f) rn(%.2f, %.2f)",
                     mModel.GetMotionWeight(0), mModel.GetMotionSpeed(0), mModel.GetMotionWeight(1),
                     mModel.GetMotionSpeed(1), mModel.GetMotionWeight(2), mModel.GetMotionSpeed(2));
            width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, y, 0.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 12.0f;
            swprintf(text, 256, L"inertia %.2f", mInertia);
            width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, y, 0.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                                  true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 12.0f;
        }
    }
    if (Config::instance_->mDrawCharaArea && cameraSquareDistance < 62500.0f && screen.z > 0.0f && screen.z < 1.0f) {
        char text[256];
        MapManager* maps = MapManager::instance_;
        const MapArea* area = maps->FindArea(mModel.GetBoundSphere());
        if (area != 0) {
            sprintf(text, "Area: %s\0", area->mName);
        } else {
            sprintf(text, "Area: ---\0", area->mName);
        }
        wchar_t wide[256];
        atn::Font::instance_->ConvertUnicode(wide, text, 256);
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
    }
    if (Config::instance_->mDrawCharaStatus && mType != TYPE_GIMMICK && cameraSquareDistance < 62500.0f &&
        screen.z > 0.0f && screen.z < 1.0f) {
        wchar_t wide[256];
        char text[256];
        sprintf(text, "%d: %s (%s)\0", mScriptID, mIdTable->mDebugName, GetCharaIdName());
        atn::Font::instance_->ConvertUnicode(wide, text, 256);
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
        if (mType == TYPE_PLAYER) {
            swprintf(wide, 256, L"Lv %d   Life %d   Ten %.3f   Explosion %.3f", mStatus.mBaseParam.mLv, mStatus.mLife,
                     mStatus.mTension, mStatus.GetExplosion());
        } else if (mType == TYPE_FRIEND) {
            swprintf(wide, 256, L"Lv %d   Life %d   Ten %.3f", mStatus.mBaseParam.mLv, mStatus.mLife, mStatus.mTension);
        } else {
            swprintf(wide, 256, L"Lv %d   Ten %.3f", mStatus.mBaseParam.mLv, mStatus.mTension);
        }
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
        swprintf(wide, 256, L"HP %.2f   MP %.2f   %c", mStatus.mHP, mStatus.mMP, IsDead() ? 'D' : ' ');
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
        swprintf(wide, 256, L"Atk %.2f   MAtk %.2f", mStatus.mBaseParam.mAtk, mStatus.mBaseParam.mMAtk);
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
        swprintf(wide, 256, L"Def %.2f   MDef %.2f", mStatus.mBaseParam.mDef, mStatus.mBaseParam.mMDef);
        atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f, false,
                                              0, 0.0f, 0.0f, 0xFF000000);
        y += 12.0f;
        for (unsigned int i = 0; i < mBufferedSkills.size(); i++) {
            const BufferedSkill& buffered = mBufferedSkills[i];
            if (buffered.mSkill != 0 && buffered.mSourceSkill == 0) {
                atn::swprintf(wide, L"CIRCLE [%d:%s] count=%d\0", buffered.mSkill->mId, buffered.mSkill->mName,
                              buffered.mCount);
                atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f,
                                                      false, 0, 0.0f, 0.0f, 0xFF000000);
                y += 12.0f;
            }
        }
        for (unsigned int i = 0; i < mStatus.mBuffSPs.size(); i++) {
            const db::wp::BuffSP& buff = mStatus.mBuffSPs[i];
            wchar_t name[256];
            if (MakeSpTypeText(name, buff.mSP)) {
                atn::swprintf(wide, L"SP [%s] count=%d", name, buff.mCount);
                atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f,
                                                      false, 0, 0.0f, 0.0f, 0xFF000000);
                y += 12.0f;
            }
        }
        for (unsigned int i = 0; i < 32; i++) {
            unsigned int condition = 1 << i;
            if (mStatus.CheckCondition(condition)) {
                sprintf(text, "COND [%s] count=%d\0", sConditionNames[i], mStatus.GetConditionCount(condition));
                atn::Font::instance_->ConvertUnicode(wide, text, 256);
                atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wide, 0xAFFFFFFF, true, 1, 0.0f,
                                                      false, 0, 0.0f, 0.0f, 0xFF000000);
                y += 12.0f;
            }
        }
    }
    if (Config::instance_->mDrawDamageSphere) {
        for (unsigned int i = 0; i < mDamageSpheres.size(); i++) {
            atn::DrawHelper::instance_->DrawLineSphere(mDamageSpheres[i].GetSphere(), 0.0f, 0xFFFFFFFF);
        }
    }

    if (!HasOverheadTexts()) {
        return;
    }
    if (mSurrounded && BattleTask::instance_ != 0) {
        BattleTask::instance_->SetSurroundEffect(this);
    }
    DrawOverheadTexts();
}

// The next two are inlined in CharaTask::DrawRegister, the names are descriptive.
bool CharaTask::HasOverheadTexts() const {
    bool hide = false;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT &&
        Event::Manager::s_Instance != 0 &&
        Event::Manager::s_Instance->IsBlackMaskActive()) {
        hide = true;
    }
    return !IsPausedTask() && !hide;
}

void CharaTask::DrawOverheadTexts() {
    if (MP::Manager2::instance_ == 0 || MP::Manager2::instance_->IsPlayRunning()) {
        if ((mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
            atn::Vector3 position = GetOverheadPosition();
            const wchar_t* text;
            if (mType == TYPE_ENEMY && !mStatus.CheckCondition(CharaStatus::COND_SHADE) &&
                !mStatus.CheckCondition(CharaStatus::COND_CHARM) && !MP::IsVersusBattle()) {
                text = GameTextList::instance_->GetText(ID_POPUP_HASTE);
            } else {
                text = GameTextList::instance_->GetText(ID_POPUP_ACCELERATE);
            }
            float size = 12.0f;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            if (screen.z > 0.0f && screen.z < 1.0f) {
                atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y, 0.0f, size, size, text,
                                                      0xA000FFFF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        } else if (mStatus.CheckCondition(CharaStatus::COND_POISON)) {
            atn::Vector3 position = GetOverheadPosition();
            const wchar_t* text = GameTextList::instance_->GetText(ID_POPUP_COND_POISON);
            float size = 12.0f;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            if (screen.z > 0.0f && screen.z < 1.0f) {
                atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y, 0.0f, size, size, text,
                                                      0xD0AA88AA, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        } else if (mStatus.CheckCondition(CharaStatus::COND_WEAK_POISON)) {
            atn::Vector3 position = GetOverheadPosition();
            const wchar_t* text = GameTextList::instance_->GetText(ID_POPUP_COND_POISON_MILD);
            float size = 12.0f;
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            if (screen.z > 0.0f && screen.z < 1.0f) {
                atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y, 0.0f, size, size, text,
                                                      0xC0AA88FF, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            }
        }
    }

    // The mark over an enemy that has noticed the player.
    if (mAIData.mPick.mShownState != PickData::STATE_NONE && mType == TYPE_ENEMY) {
        if (IsDead()) {
            return;
        }
        if (mAIData.mPick.mShownState == PickData::STATE_WATCH) {
            return;
        }
        atn::Vector3 position = GetOverheadPosition();
        float size = 30.0f * (1.0f + 0.4f * mNoticeMarkTime);
        const wchar_t* warnText = GameTextList::instance_->GetText(ID_POPUP_PICK_WARN);
        const wchar_t* detectText = GameTextList::instance_->GetText(ID_POPUP_PICK_DETECT);
        const wchar_t* text = GameTextList::instance_->GetText(ID_ENEMY_ALONE);
        unsigned int color = 0xA0FFC040;
        if ((!mAIData.mPick.IsNotSearching() && (mAIData.mPick.mFlags & PickData::FLAG_SAFE) == PickData::FLAG_SAFE) ||
            (mAIData.mPick.mFlags & PickData::FLAG_FOUND_SAFE) == PickData::FLAG_FOUND_SAFE) {
            size *= 0.6f;
        } else if (mAIData.mPick.mShownState == PickData::STATE_FOUND) {
            text = detectText;
            color = 0xA0FF4040;
        } else {
            text = warnText;
        }
        if (mAIData.mPick.mState == PickData::STATE_FOUND &&
            (mAIData.mPick.mFlags & PickData::FLAG_FOUND_SAFE) != PickData::FLAG_FOUND_SAFE &&
            mAIData.mPick.mFoundFrame >= 90) {
            text = 0;
        }
        if (text == 0) {
            return;
        }
        float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        if (screen.z > 0.0f && screen.z < 1.0f) {
            if (GameTask::instance_ != 0 && GameTask::instance_->GetCamera().GetMode() != GameCamera::MODE_BIRD_VIEW) {
                screen.y = MIN(MAX(screen.y, 0.1f * atn::GraphicsDevice::instance_->GetHeight()),
                               0.9f * atn::GraphicsDevice::instance_->GetHeight() - size);
            }
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y - 12.0f - mNoticeMarkTime, 0.0f,
                                                  size, size, text, color, true, 1, 0.0f, false, 0, 0.0f, 0.0f,
                                                  0xFF000000);
        }
    } else if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != 0) {
        if (mAIData.mPick.mShownState != PickData::STATE_NONE) {
            atn::Vector3 position = GetOverheadPosition();
            const wchar_t* warnText = GameTextList::instance_->GetText(ID_POPUP_PICK_WARN);
            const wchar_t* detectText = GameTextList::instance_->GetText(ID_POPUP_PICK_DETECT);
            const wchar_t* text = mAIData.mPick.mShownState == PickData::STATE_FOUND ? detectText : warnText;
            unsigned int color = mAIData.mPick.mShownState == PickData::STATE_FOUND ? 0xA0FF4040 : 0xA0FFC040;
            float size = 30.0f * (1.0f + 0.4f * mNoticeMarkTime);
            float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
            if (screen.z > 0.0f && screen.z < 1.0f) {
                atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y - 12.0f - mNoticeMarkTime, 0.0f,
                                                      size, size, text, color, true, 1, 0.0f, false, 0, 0.0f, 0.0f,
                                                      0xFF000000);
            }
        }
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_LOOK_AROUND && !mStatus.IsJobHeal()) {
        atn::Vector3 position = GetOverheadPosition();
        const wchar_t* text = GameTextList::instance_->GetText(ID_POPUP_PICK_WARN);
        float size = 30.0f * (1.0f + 0.4f * mNoticeMarkTime);
        float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        if (screen.z > 0.0f && screen.z < 1.0f) {
            atn::DrawHelper::instance_->DrawFontU(screen.x - width * 0.5f, screen.y - 12.0f - mNoticeMarkTime, 0.0f,
                                                  size, size, text, 0xA0FFC040, true, 1, 0.0f, false, 0, 0.0f, 0.0f,
                                                  0xFF000000);
        }
    }
}

void CharaTask::DrawOverheadTextsAgain() {
    const atn::Vector3& camera = atn::RenderManager::instance_->GetCamera().GetPosition();
    if (IsShownToCamera((camera - mPosition).GetSquareLength()) && HasOverheadTexts()) {
        DrawOverheadTexts();
    }
}

// 0x8014BDB0
void CharaTask::SetMindows(atn::MindowsFolder* folder) {
    if (folder == 0) {
        return;
    }
    char name[32];
    sprintf(name, "%s [%d]\0", GetCharaIdName(), mScriptID);
    atn::MindowsFolder* chara = mMindowsFolder.CreateFolder(folder, name);
    chara->AddVector3("position", &mPosition, -9999.0f, 9999.0f, 1.0f, 0, 0);
    chara->AddVector3Radian("rotation", &mRotation, -360.0f, 360.0f, 10.0f, 0, 0);
    chara->AddVector3("scale", &mScale, -9999.0f, 9999.0f, 0.25f, 0, 0);
    chara->AddFloat("moveSpeed", &mMoveSpeed, 0.0f, 9999.0f, 0.05f, 0, 0);
    chara->AddInt("ctrlMode", &mCtrlMode, 0, 10, 1, 0, 0);
    chara->AddFlag("invincible", &mCharaFlags, 4, 0, 0);
    chara->AddInt("attackedMax", &mAttackedMax, 0, 16, 1, 0, 0);
    if (mType == TYPE_PLAYER || mType == TYPE_FRIEND) {
        mSightControl.SetMindows(chara);
    }
    if (mType == TYPE_ENEMY) {
        atn::MindowsFolder* pick = chara->AddFolder("Pick");
        pick->AddFloat("DetectRadius", &mAIData.mPick.mDetectRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
        pick->AddFloat("WarnRadius", &mAIData.mPick.mWarnRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
        pick->AddInt("WarpPointId", &mAIData.mPick.mWarpPointId, 0, 9999999, 1, 0, 0);
        pick->AddInt("SafeAreaId", &mAIData.mPick.mSafeAreaId, 0, 9999999, 1, 0, 0);
        pick->AddFloat("SightRadius", &mAIData.mPick.mSightRadius, 0.0f, 9999.0f, 1.0f, 0, 0);
        pick->AddInt("UnsafeAreaId", &mAIData.mPick.mUnsafeAreaId, 0, 9999999, 1, 0, 0);
    }
}

// 0x8014C0B4
void CharaTask::SetBaseMotion(int index, int motionNo) {
    mBaseMotions[index] = motionNo;
    switch (index) {
        case BASE_MOTION_WALK: {
            const db::MotionSpeed* record = GetMotionSpeed(motionNo);
            float speed = record != 0 ? record->mSpeed : 0.2f;
            mMotionSpeeds.x = speed * mPresetMotionSpeedRatio;
            break;
        }
        case BASE_MOTION_SLOW_RUN: {
            const db::MotionSpeed* record = GetMotionSpeed(motionNo);
            float speed = record != 0 ? record->mSpeed : 0.8f;
            mMotionSpeeds.y = speed * mPresetMotionSpeedRatio;
            break;
        }
        case BASE_MOTION_RUN: {
            const db::MotionSpeed* record = GetMotionSpeed(motionNo);
            float speed = record != 0 ? record->mSpeed : 1.0f;
            mMotionSpeeds.z = speed * mPresetMotionSpeedRatio;
            break;
        }
        case BASE_MOTION_GUARD_WALK_FORWARD: {
            const db::MotionSpeed* record = GetMotionSpeed(motionNo);
            float speed = record != 0 ? record->mSpeed : 0.25f;
            mGuardMotionSpeed = speed * mPresetMotionSpeedRatio;
            break;
        }
    }
}

// 0x8014C228
void CharaTask::SetCommonMotions() {
    SetBaseMotion(BASE_MOTION_WAIT, mWaitMotionNo);
    SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKN00);
    SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSN00);
    if (db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA) {
        SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNN01);
    } else {
        SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNN00);
    }
    SetBaseMotion(BASE_MOTION_CROUCH, MOTION_ID::CH_CRN00);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_FORWARD, MOTION_ID::CH_HCS00);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_BACK, MOTION_ID::CH_HCS01);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_FORWARD, MOTION_ID::CH_HSS00);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_BACK, MOTION_ID::CH_HSS01);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_FORWARD, MOTION_ID::CH_HCS02);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_BACK, MOTION_ID::CH_HCS03);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_FORWARD, MOTION_ID::CH_HSS02);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_BACK, MOTION_ID::CH_HSS03);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_FORWARD, MOTION_ID::CH_HCS04);
    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_BACK, MOTION_ID::CH_HCS05);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD, MOTION_ID::CH_HSS04);
    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_BACK, MOTION_ID::CH_HSS05);
    SetBaseMotion(BASE_MOTION_HIDE_OVER_FORWARD, MOTION_ID::CH_HCS06);
    SetBaseMotion(BASE_MOTION_HIDE_OVER_BACK, MOTION_ID::CH_HCS07);
    SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATS00);
    SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATS00);
    SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATS01);
    SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATS02);
    SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATS03);
    SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATS04);
    SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDS00);
    SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDS01);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_GMS00);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMS01);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMS02);
    SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMS03);
    UpdateCoat();
}

// 0x8014C468
void CharaTask::SetWeaponWaitMotion() {
    if (mMainArms == 0) {
        SetBaseMotion(BASE_MOTION_WAIT, mWaitMotionNo);
        return;
    }
    switch (mMainArms->GetCategory()) {
        case ArmsParam::CATEGORY_SWORD:
            if (mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTT00);
            } else if (db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA) {
                SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTS00_02);
            } else {
                SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTS00);
            }
            break;
        case ArmsParam::CATEGORY_CROSSBOW:
            SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTG00);
            break;
        case ArmsParam::CATEGORY_MAGIC:
            SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTM00);
            break;
    }
}

void CharaTask::UpdateStatus() {
    if (GameTask::instance_ != 0 && GameTask::instance_->mActionCameraChara == 0 &&
        GameTask::instance_->GetState() != GameTask::STATE_EVENT) {
        mStatus.Update();
    }
    mStatus.CalcBaseParam();
    UpdateBufferedSkills();
    mCircleCombo = 0;
    mCircleDamageUp = 0;
    if (GetType() == TYPE_ENEMY) {
        for (const BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end(); skill++) {
            if ((skill->mFlags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE) {
                if (Config::instance_->GetPlayerConfig().mCircleComboType == 0) {
                    mCircleCombo = 1;
                } else {
                    mCircleDamageUp = 1;
                }
                break;
            }
        }
    }
    if (mShootWait > 0) {
        mShootWait--;
    }
    mReloadTime--;
    if (mReloadTime < -60) {
        mReloadTime = -60;
        mShootCount = 0;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->mActionCameraChara == 0 && mStoneTime > 0 && !mEventStone) {
        mStoneTime--;
        if (mStoneTime == 0) {
            StartStone(0);
        }
    }
    if (mTimedDissolve && mDissolveTime > 0) {
        mDissolveTime--;
    }
    if (mType == TYPE_PLAYER) {
        if (mStatus.CheckCondition(CharaStatus::COND_POISON)) {
            atn::RenderConfig::ColorMatrix param = atn::RenderConfig::instance_->GetColorMatrix();
            param.mMonoRate = 1.0f - mStatus.GetConditionCount(CharaStatus::COND_POISON) / 900.0f;
            atn::RenderConfig::instance_->SetColorMatrix(param);
        }
        if (mBetrayTime > 0) {
            mBetrayTime--;
            if (Config::instance_->GetKeyInput().IsShaken(CharaPadData::ACTION_SHAKE)) {
                mBetrayTime -= 10;
            }
            if (mBetrayTime <= 0) {
                if (mStatus.CheckCondition(CharaStatus::COND_SHADE)) {
                    mStatus.ClearCondition(CharaStatus::COND_SHADE);
                    EndShade();
                }
                if (mStatus.CheckCondition(CharaStatus::COND_CHARM)) {
                    mStatus.ClearCondition(CharaStatus::COND_CHARM);
                    EndCharm();
                }
            }
        }
    }
    if (mMapEfpEnabled && (mType == TYPE_PLAYER || mType == TYPE_FRIEND)) {
        mMapEfpWait--;
        if (mMapEfpWait <= 0) {
            mMapEfpWait = rand() % 60 + 60;
            if (ColliAttrManager::instance_ != 0) {
                ColliAttrManager::instance_->PlayMapEfp(this);
            }
        }
    }

    // The effect of water around the character.
    bool water = false;
    if (ColliAttrManager::instance_ != 0 && mFloorAttribute >= COLLI_ATTR_WATER_KNEE &&
        mFloorAttribute <= COLLI_ATTR_WATER_WAIST &&
        !mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_WATER_EFFECT)) {
        water = true;
    }
    if (IsDead()) {
        water = false;
    }
    if (mWaterEffectPlaying) {
        atn::Vector3 position = mPosition;
        position.y = -mModel.GetScene()->mReflectPlane.mDistance * mModel.GetScene()->mReflectPlane.mNormal.y + 0.01f;
        mWaterMatrix = atn::TransMatrix(position);
        mWaterMatrix.RotateYXZ(mRotation);
        if (!water) {
            atn::EffectManager::instance_->GroupClear(&mWaterMatrix, 0, 0);
            mWaterEffectPlaying = 0;
        }
    } else if (water) {
        atn::Vector3 position = mPosition;
        position.y = -mModel.GetScene()->mReflectPlane.mDistance * mModel.GetScene()->mReflectPlane.mNormal.y + 0.01f;
        mWaterMatrix = atn::TransMatrix(position);
        mWaterMatrix.RotateYXZ(mRotation);
        atn::RenderManager* render = atn::RenderManager::instance_;
        atn::Color color = render->FindScene(mModel.GetBoundSphere())->GetEffectColor();
        const atn::EffFile* eff = ColliAttrManager::instance_->GetEff(mFloorAttribute, 0);
        if (eff != 0) {
            atn::eff::nbEffGroup(&mWaterMatrix, 0);
            atn::EffectManager* effect = atn::EffectManager::instance_;
            effect->PlayEx(eff, -1, 5, &mWaterMatrix, 0, 0, 1.0f, &color, 0, -1, 1);
            mWaterEffectPlaying = 1;
        }
    }

    if (GetHide() && !IsHidingAtSide()) {
        mHideFrame++;
        if (mHideFrame > 30) {
            mStatus.mBaseParam.mHPRecovery += mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_HIDEHEAL, -1) / 100.0f;
            if (MP::IsVersusBattle()) {
                mStatus.mBaseParam.mHPRecovery += IsMpTeamMode() ? 0.1f : 0.15f;
            }
        }
    } else {
        mHideFrame = 0;
    }
    if (mComboTime > 0) {
        if (!mCircleCombo) {
            mComboTime--;
        }
    } else {
        mComboAttacker = 0;
        mComboTime = 0;
        mComboCount = 0;
    }
    if (BattleTask::instance_ != 0) {
        bool hide = false;
        if (HasEventManager() && Event::Manager::s_Instance->IsBlackMaskActive()) {
            hide = true;
        }
        BattleTask::instance_->CalcWeaponPassiveSp(this);
        if (mCurseEffectPlaying) {
            if (!mStatus.CheckCondition(CharaStatus::COND_CURSE) || hide) {
                mCurseEffectPlaying = 0;
                BattleTask::instance_->StopCurseEffect(this, 1);
            }
        } else if (mStatus.CheckCondition(CharaStatus::COND_CURSE) && !hide) {
            mCurseEffectPlaying = 1;
            BattleTask::instance_->PlayCurseEffect(this, &mModel);
        }
    }
    if (mType == TYPE_PLAYER &&
        HasBufferedSkill(0, db::Skill::FLAG_USE_TENSION | db::Skill::FLAG_REFLECT_SHOTS)) {
        const db::Skill* skill = FindBufferedSkill(0, db::Skill::FLAG_USE_TENSION | db::Skill::FLAG_REFLECT_SHOTS);
        if (skill != 0 && BattleTask::instance_ != 0) {
            // Hits everybody near the character. The game clears the end of an entry here that nothing uses.
            atn::ColliResult entry;
            atn::Sphere sphere;
            sphere.mCenter = mPosition;
            sphere.mRadius = skill->mEffect.mRadius;
            int id = skill->mEffect.mLinkSkillId + 100000;
            const db::Skill* attack = db::GetSkill(skill->mEffect.mLinkSkillId);
            for (PlayerTask* chara = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                 chara != 0; chara = chara->GetNext()) {
                if (chara->IsLiving() && chara->IsControlEnd() && !chara->IsReviving() &&
                    chara->mBoss != 1 && !chara->IsSameSide(this, 1) && !chara->IsIgnoreHit(id, attack)) {
                    if (atn::IsOverlap(sphere, chara->mColliSphere)) {
                        BattleTask::instance_->ApplyAttackHit(this, chara, 0, attack, id, 30);
                    }
                }
            }
            for (EnemyTask* chara = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0;
                 chara != 0; chara = chara->GetNext()) {
                if (chara->IsLiving() && chara->IsControlEnd() && !chara->IsReviving() &&
                    chara->mBoss != 1 && !chara->IsSameSide(this, 1) && !chara->IsIgnoreHit(id, attack)) {
                    if (atn::IsOverlap(sphere, chara->mColliSphere)) {
                        BattleTask::instance_->ApplyAttackHit(this, chara, 0, attack, id, 30);
                    }
                }
            }
        }
    }
    if (mAttractHate) {
        float rate = Config::instance_->mAttractHate.mExplsnAddTime;
        if (0.0f != rate) {
            mStatus.AddExplosion(rate / 30.0f);
        }
    }
}

// 0x8014DEE4
void CharaTask::ChangeArms(int index, int swapOnly, int keepMotion) {
    if (mArms.size() == 0) {
        return;
    }
    if (index >= (int)mArms.size()) {
        return;
    }
    if (MP::Manager2::instance_ != 0 && mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD && mArms.size() > 2) {
        if ((index == 1 && mArms[1]->GetCategory() == ArmsParam::CATEGORY_SWORD) ||
            (index == 0 && mArms[2]->GetCategory() == ArmsParam::CATEGORY_SWORD)) {
            Arms* arms = mArms[1];
            mArms[1] = mArms[2];
            mArms[2] = arms;
            mSubArms = index == 0 ? mArms[1] : 0;
        }
    }
    if (mMainArms != 0) {
        mMainArms->StopEfp(1);
    }
    if (mSubArms != 0) {
        mSubArms->StopEfp(1);
    }
    mArmsNo = index;
    mMainArms = mArms[index];
    if (index == 0 && mTempArms != 0 && mTempArms->IsLoading() == 0) {
        mMainArms = mTempArms;
    }
    if (swapOnly != 0) {
        return;
    }
    if (mAIData.mTarget != 0 && mAIData.mTarget->HasAttacker(this)) {
        mAIData.mTarget->RemoveAttacker(this);
    }
    if (mMainArms->GetCategory() == ArmsParam::CATEGORY_SWORD) {
        SetSecondArms();
    }
    mStatus.CalcBaseParam();
    if (SkillEffectManager::instance_ != 0) {
        SkillEffectManager::instance_->BufferSkills(this);
    }
    mStatus.ClearBuffSP();
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->CalcWeaponPassiveSp(this);
    }
    if (keepMotion == 0) {
        switch (mMainArms->GetCategory()) {
            case ArmsParam::CATEGORY_SWORD:
                if (mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                    SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTT00);
                    SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKT00);
                    SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RST00);
                    SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNT00);
                    SetBaseMotion(BASE_MOTION_CROUCH, MOTION_ID::CH_CRT00);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_FORWARD, MOTION_ID::CH_HCT00);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_BACK, MOTION_ID::CH_HCT01);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_FORWARD, MOTION_ID::CH_HST00);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_BACK, MOTION_ID::CH_HST01);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_FORWARD, MOTION_ID::CH_HCT02);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_BACK, MOTION_ID::CH_HCT03);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_FORWARD, MOTION_ID::CH_HST02);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_BACK, MOTION_ID::CH_HST03);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_FORWARD, MOTION_ID::CH_HCT04);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_BACK, MOTION_ID::CH_HCT05);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD, MOTION_ID::CH_HST04);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_BACK, MOTION_ID::CH_HST05);
                    SetBaseMotion(BASE_MOTION_HIDE_OVER_FORWARD, MOTION_ID::CH_HCT06);
                    SetBaseMotion(BASE_MOTION_HIDE_OVER_BACK, MOTION_ID::CH_HCT07);
                    SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATT00);
                    SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATT00);
                    SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATS01);
                    SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATS02);
                    SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATS03);
                    SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATS04);
                } else {
                    if (db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA) {
                        SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTS00_02);
                    } else {
                        SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTS00);
                    }
                    SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKS00);
                    SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSS00);
                    SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNS00);
                    SetBaseMotion(BASE_MOTION_CROUCH, MOTION_ID::CH_CRS00);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_FORWARD, MOTION_ID::CH_HCS00);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_BACK, MOTION_ID::CH_HCS01);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_FORWARD, MOTION_ID::CH_HSS00);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_BACK, MOTION_ID::CH_HSS01);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_FORWARD, MOTION_ID::CH_HCS02);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_BACK, MOTION_ID::CH_HCS03);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_FORWARD, MOTION_ID::CH_HSS02);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_BACK, MOTION_ID::CH_HSS03);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_FORWARD, MOTION_ID::CH_HCS04);
                    SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_BACK, MOTION_ID::CH_HCS05);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD, MOTION_ID::CH_HSS04);
                    SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_BACK, MOTION_ID::CH_HSS05);
                    SetBaseMotion(BASE_MOTION_HIDE_OVER_FORWARD, MOTION_ID::CH_HCS06);
                    SetBaseMotion(BASE_MOTION_HIDE_OVER_BACK, MOTION_ID::CH_HCS07);
                    if (mMainArms->GetParam()->mSubType == 1) {
                        SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATD00);
                        SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATD00);
                        SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATD01);
                        SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATD02);
                        SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATD03);
                        SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATD04);
                    } else {
                        SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATS00);
                        if (mModel.GetMotion(MOTION_ID::CH_ATS00_02) != 0) {
                            SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATS00_02);
                        } else {
                            SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATS00);
                        }
                        SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATS01);
                        SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATS02);
                        SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATS03);
                        SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATS04);
                    }
                }
                break;
            case ArmsParam::CATEGORY_CROSSBOW: {
                SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTG00);
                SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKG00);
                SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSG00);
                SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNG00);
                int type = db::GetPlayerTypeFromCharaId(mCharaId);
                int motion = MOTION_ID::CH_CRG00;
                if (type == 0) {
                    motion = MOTION_ID::CH_CRG01;
                }
                SetBaseMotion(BASE_MOTION_CROUCH, motion);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_FORWARD, MOTION_ID::CH_HCG00);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_BACK, MOTION_ID::CH_HCG01);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_FORWARD, MOTION_ID::CH_HSG00);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_BACK, MOTION_ID::CH_HSG01);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_FORWARD, MOTION_ID::CH_HCG02);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_BACK, MOTION_ID::CH_HCG03);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_FORWARD, MOTION_ID::CH_HSG02);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_BACK, MOTION_ID::CH_HSG03);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_FORWARD, MOTION_ID::CH_HCG04);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_BACK, MOTION_ID::CH_HCG05);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD, MOTION_ID::CH_HSG04);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_BACK, MOTION_ID::CH_HSG05);
                SetBaseMotion(BASE_MOTION_HIDE_OVER_FORWARD, MOTION_ID::CH_HCG06);
                SetBaseMotion(BASE_MOTION_HIDE_OVER_BACK, MOTION_ID::CH_HCG07);
                SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATS00);
                SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATS00);
                SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATS01);
                SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATS02);
                SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATS03);
                SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATS04);
                break;
            }
            case ArmsParam::CATEGORY_MAGIC:
                SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTM00);
                SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKM00);
                SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSM00);
                SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNM00);
                SetBaseMotion(BASE_MOTION_CROUCH, MOTION_ID::CH_CRM00);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_FORWARD, MOTION_ID::CH_HCM00);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_BACK, MOTION_ID::CH_HCM01);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_FORWARD, MOTION_ID::CH_HSM00);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_BACK, MOTION_ID::CH_HSM01);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_FORWARD, MOTION_ID::CH_HCM02);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_MOVE_BACK, MOTION_ID::CH_HCM03);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_FORWARD, MOTION_ID::CH_HSM02);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_MOVE_BACK, MOTION_ID::CH_HSM03);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_FORWARD, MOTION_ID::CH_HCM04);
                SetBaseMotion(BASE_MOTION_HIDE_LOW_SIDE_BACK, MOTION_ID::CH_HCM05);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD, MOTION_ID::CH_HSM04);
                SetBaseMotion(BASE_MOTION_HIDE_HIGH_SIDE_BACK, MOTION_ID::CH_HSM05);
                SetBaseMotion(BASE_MOTION_HIDE_OVER_FORWARD, MOTION_ID::CH_HCM06);
                SetBaseMotion(BASE_MOTION_HIDE_OVER_BACK, MOTION_ID::CH_HCM07);
                SetBaseMotion(BASE_MOTION_ATTACK, MOTION_ID::CH_ATS00);
                SetBaseMotion(BASE_MOTION_ATTACK_2, MOTION_ID::CH_ATS00);
                SetBaseMotion(BASE_MOTION_JUMP_ATTACK, MOTION_ID::CH_ATS01);
                SetBaseMotion(BASE_MOTION_DASH_ATTACK, MOTION_ID::CH_ATS02);
                SetBaseMotion(BASE_MOTION_VAULT_ATTACK, MOTION_ID::CH_ATS03);
                SetBaseMotion(BASE_MOTION_HIDE_ATTACK, MOTION_ID::CH_ATS04);
                break;
        }
        if (mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDT00);
            SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDT01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_GMT00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMT01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMT02);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMT03);
        } else if (mProtectorParts[EquipParam::CATEGORY_SHIELD] != 0) {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDS00_01);
            SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDS01_01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_GMS00_01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMS01_01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMS02_01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMS03_01);
        } else if (mMainArms->GetParam()->mSubType == 1) {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDT00);
            SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDT01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_GMT00);
            // BUG: the walk with a shield among the motions for two swords; JOB_TYPE_DOUBLE_SWORD above has CH_GMT01.
            SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMS01_01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMT02);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMT03);
        } else if (mCharaId == db::CHARA_ID_KANAN_BALL_DRESS) {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_WTN00);
            SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_DMA00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_WKN00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_WKN00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_WKN00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_WKN00);
        } else {
            SetBaseMotion(BASE_MOTION_GUARD, MOTION_ID::CH_GDS00);
            SetBaseMotion(BASE_MOTION_GUARD_DAMAGE, MOTION_ID::CH_GDS01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_FORWARD, MOTION_ID::CH_GMS00);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_BACK, MOTION_ID::CH_GMS01);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_LEFT, MOTION_ID::CH_GMS02);
            SetBaseMotion(BASE_MOTION_GUARD_WALK_RIGHT, MOTION_ID::CH_GMS03);
        }
        UpdateCoat();
    }
    AttachArms();
}

// 0x8014EE48
void CharaTask::SetSecondArms() {
    if (mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD && mArms.size() >= 2) {
        mSubArms = mArms[1];
        if (mTempSubArms != 0 && mTempSubArms->IsLoading() == 0) {
            mSubArms = mTempSubArms;
        }
    }
}

// 0x8014EEC4
void CharaTask::RemoveArms(int keepMotion) {
    if (mMainArms != 0) {
        mMainArms->StopEfp(1);
    }
    if (mSubArms != 0) {
        mSubArms->StopEfp(1);
    }
    mArmsNo = -1;
    mMainArms = 0;
    mSubArms = 0;
    if (keepMotion == 0) {
        SetCommonMotions();
    }
}

// 0x8014EF48
void CharaTask::AttachArms() {
    if (mMainArms != 0) {
        mMainArms->SetParentMtx(mModel.GetNodeMatrix("rightwepoint"));
        mMainArms->SetMtx(atn::constant::MTX34_IDENTITY);
        if (mSubArms != 0) {
            if (mNoSubArmsTurn) {
                mSubArms->SetParentMtx(mModel.GetNodeMatrix("leftwepoint"));
                mSubArms->SetMtx(atn::constant::MTX34_IDENTITY);
            } else {
                mSubArms->SetParentMtx(mModel.GetNodeMatrix("leftwepoint"));
                atn::Matrix3x4 matrix = atn::EulerMatrix((float)M_PI, (float)M_PI, 0.0f);
                matrix.Translate(0.0f, 0.6f, 0.0f);
                mSubArms->SetMtx(matrix);
            }
        }
    }
}

// 0x8014F2B4
void CharaTask::EquipArms(int kind, int id, int slot) {
    if (MP::Manager2::instance_ != 0) {
        int player = db::GetPlayerTypeFromCharaId(mCharaId);
        if (0 <= player && player < 7 && mArms.size() < 2 && kind == 0) {
            int number = MP::Manager2::instance_->GetPlayerWeapon(this, slot);
            // The number may come from another console.
            if (number >= 0 && GetArmsParam(0, number % 1000) != 0) {
                if (number >= 1000 && GetArmsParam(0, number) == 0) {
                    db::CreateUpgradeItem(db::GetItem(GetItemIdByWeapon(GetArmsParam(0, number % 1000))),
                                          number / 1000);
                }
                id = number;
            }
        }
    } else if (Inventory::instance_ != 0 && slot >= 0) {
        int number = Inventory::instance_->GetEquipWeapon(slot, mCharaId);
        if (number >= 0) {
            id = number;
        }
    }
    Arms* arms = CreateArms(kind, id, 0, this, 0);
    if (arms != 0) {
        if (slot >= 0) {
            mArms.insert(mArms.begin() + slot, arms);
        } else {
            mArms.push_back(arms);
        }
    }
}

// 0x8014F4FC
void CharaTask::RemoveArmsById(int kind, int id) {
    for (unsigned int i = 0; i < mArms.size(); i++) {
        if (kind == mArms[i]->GetCategory() && id == mArms[i]->mNumber) {
            int index = i;
            delete mArms[index];
            mArms.erase(mArms.begin() + index);
            break;
        }
    }
}

// 0x8014F5D4
void CharaTask::ReplaceArms(int index, int kind, int id) {
    delete mArms[index];
    mArms.erase(mArms.begin() + index);
    EquipArms(kind, id, index);
}

// 0x8014F698
void CharaTask::EquipSpecialArms(int kind, int id, int notify) {
    RemoveSpecialArms(0);
    Arms* arms = CreateArms(kind, id, 0, this, 0);
    if (arms == 0) {
        return;  // the number may come from another console
    }
    mTempArms = arms;
    arms->mUseNum = 5;
    arms->mIsUseLimited = 1;
    if (mParam->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
        arms = CreateArms(kind, id, 0, this, 0);
        mTempSubArms = arms;
        arms->mUseNum = 5;
        arms->mIsUseLimited = 1;
    }
    mTempArmsLoading = 1;
    if (notify) {
        EventHookList::GetInstance()->Call(EventHookList::EVENT_SPECIAL_ARMS, this, &id);
    }
}

// 0x8014F960
void CharaTask::RemoveSpecialArms(int notify) {
    if (mTempArms != 0) {
        delete mTempArms;
        mTempArms = 0;
        if (mTempSubArms != 0) {
            delete mTempSubArms;
            mTempSubArms = 0;
        }
        if (mArmsNo == 0) {
            ChangeArms(0, 0, 0);
        }
        if (notify) {
            EventHookList::GetInstance()->Call(EventHookList::EVENT_SPECIAL_ARMS, this, 0);
        }
    }
}

// 0x8014FAD0
int CharaTask::IsLoadingArms() {
    int loading = 0;
    for (unsigned int i = 0; i < mArms.size(); i++) {
        if (mArms[i] != 0 && mArms[i]->IsLoading()) {
            loading = 1;
        }
    }
    return loading;
}

// Inlined in CharaTask::IsLoading, descriptive name.
void CharaTask::CreatePartsMatrixMap() {
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->CreateMatrixMap();
        }
    }
}

// Inlined in CharaTask::IsLoading and Update, descriptive name.
void CharaTask::DisablePartsShadow() {
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->DisableShadow();
        }
    }
}

// Inlined in CharaTask::Update, descriptive name.
void CharaTask::EnablePartsShadow() {
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->EnableShadow();
        }
    }
}

// 0x8014FB60
bool CharaTask::IsArmsShown() {
    if (MP::Manager2::instance_ != 0 && mArmsNo == 0) {
        if (mTempArms != 0 && (mTempArms->IsLoading() || mTempArms != mMainArms)) {
            return false;
        }
        if (mTempSubArms != 0 && (mTempSubArms->IsLoading() || mTempSubArms != mSubArms)) {
            return false;
        }
    }
    if (mMainArms != 0 && !mInWater && mCannonball == 0 && mDragTarget == 0 && mCarriedChara == 0 && mSeatChara == 0 &&
        !(mCtrlMode == CONTROL_MODE_PROGRAM &&
          (mCtrlModeSub == CTRL_SUB_CLIFFHANG || mCtrlModeSub == CTRL_SUB_LADDER || mCtrlModeSub == CTRL_SUB_RIDE ||
           mCtrlModeSub == CTRL_SUB_RIDE_BEAST))) {
        if (mRemote) {
            // Not one of the motions with a cannonball, CH_THC00 to CH_THC04.
            unsigned int motion = mModel.GetMotionNo(0);
            return motion - MOTION_ID::CH_THC00 > 4;
        }
        return true;
    }
    return false;
}

// 0x8014FCC4
bool CharaTask::HasSwordArms() const {
    return mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_SWORD;
}

// 0x8014FCE8
bool CharaTask::HasCrossbow() const {
    return mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW;
}

// 0x8014FD0C
bool CharaTask::HasMagicArms() const {
    return mMainArms != 0 && mMainArms->GetCategory() == ArmsParam::CATEGORY_MAGIC;
}

// 0x8014FD30
void CharaTask::UpdateCoat() {
    if (mLoadState != LOAD_STATE_READY) {
        return;
    }
    if (mProtectorParts[EquipParam::CATEGORY_UPPER] != 0 &&
        mProtectorParts[EquipParam::CATEGORY_UPPER]->GetKind() == Protector::KIND_KANAN_DRESS) {
        mModel.SetNodeVariation("leftcoat1", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                atn::Vector3(1.0f, 1.0f, 1.0f), 8);
        mModel.SetNodeVariation("leftcoat2", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                atn::Vector3(1.0f, 1.0f, 1.0f), 8);
        mModel.SetNodeVariation("rightcoat1", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                atn::Vector3(1.0f, 1.0f, 1.0f), 8);
        mModel.SetNodeVariation("rightcoat2", atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO,
                                atn::Vector3(1.0f, 1.0f, 1.0f), 8);
        if (mBaseMotions[BASE_MOTION_WAIT] == MOTION_ID::CH_WTN00) {
            SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTN00_02);
        }
        if (mBaseMotions[BASE_MOTION_WALK] == MOTION_ID::CH_WKN00) {
            SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKN00_02);
        }
        if (mBaseMotions[BASE_MOTION_SLOW_RUN] == MOTION_ID::CH_RSN00) {
            SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSN00_02);
        }
        if (mBaseMotions[BASE_MOTION_RUN] == MOTION_ID::CH_RNN00) {
            SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNN00_02);
        }
    } else {
        mModel.ClearNodeVariation("leftcoat1");
        mModel.ClearNodeVariation("leftcoat2");
        mModel.ClearNodeVariation("rightcoat1");
        mModel.ClearNodeVariation("rightcoat2");
        if (mBaseMotions[BASE_MOTION_WAIT] == MOTION_ID::CH_WTN00_02) {
            SetBaseMotion(BASE_MOTION_WAIT, MOTION_ID::CH_WTN00);
        }
        if (mBaseMotions[BASE_MOTION_WALK] == MOTION_ID::CH_WKN00_02) {
            SetBaseMotion(BASE_MOTION_WALK, MOTION_ID::CH_WKN00);
        }
        if (mBaseMotions[BASE_MOTION_SLOW_RUN] == MOTION_ID::CH_RSN00_02) {
            SetBaseMotion(BASE_MOTION_SLOW_RUN, MOTION_ID::CH_RSN00);
        }
        if (mBaseMotions[BASE_MOTION_RUN] == MOTION_ID::CH_RNN00_02) {
            SetBaseMotion(BASE_MOTION_RUN, MOTION_ID::CH_RNN00);
        }
    }
}

// 0x8014FF9C
void CharaTask::EquipProtector(int kind, int number, int hide) {
    if (mProtectorParts[kind] != 0) {
        if (mProtectorParts[kind] != 0) {
            delete mProtectorParts[kind];
            mProtectorParts[kind] = 0;
        }
    }
    CostumeEditParam* color = 0;
    int colorNo = 0;
    if (kind < EquipParam::CATEGORY_SHIELD) {
        if (MP::Manager2::instance_ != 0) {
            int player = db::GetPlayerTypeFromCharaId(mCharaId);
            MP::Equip* info = MP::Manager2::instance_->GetPlayerProtector(this, kind);
            // The number may come from another console.
            if (0 <= player && player < 7 && info != 0 && info->mNumber >= 0 &&
                db::GetEquipParam(kind, info->mNumber % 1000) != 0) {
                number = info->mNumber;
                if (number >= 1000 && db::GetEquipParam(kind, number) == 0) {
                    db::CreateUpgradeItem(db::GetItem(db::GetItemIdByArmor(db::GetEquipParam(kind, number % 1000))),
                                          number / 1000);
                }
                colorNo = 0;
                if (info->mHasColors) {
                    color = &info->mParam;
                    hide = info->mIsHidden;
                }
            }
        } else if (Inventory::instance_ != 0) {
            colorNo = Inventory::instance_->GetEquipProtectorColor(kind, mCharaId);
            if (colorNo >= 0) {
                color = Inventory::instance_->GetProtectorEditParam(colorNo);
            }
        }
    }
    mProtectorParts[kind] = new (MEMORY_TAG_0, "", "", 0) Protector(kind, number, colorNo, this, color, 0, hide, 1, 1);
    if (kind == EquipParam::CATEGORY_UPPER) {
        UpdateCoat();
    }
}

// 0x80150178
void CharaTask::SetProtector(int kind, Protector* protector) {
    Protector*& part = mProtectorParts[kind];
    if (part != 0) {
        delete part;
    }
    part = protector;
    if (kind == EquipParam::CATEGORY_UPPER) {
        UpdateCoat();
    }
}

// 0x801501F0
void CharaTask::SetComboParam(CharaTask* attacker) {
    if (!attacker->HasBufferedSkill(0, db::Skill::FLAG_COMBO) && attacker != 0 && attacker->GetHitIndex()) {
        return;
    }
    bool combo = false;
    if (mCircleCombo) {
        combo = true;
    } else {
        if (attacker != mComboAttacker) {
            if (MP::Manager2::instance_ == 0) {
                if ((attacker != 0 && attacker->mType == TYPE_PLAYER) ||
                    (mComboAttacker != 0 && mComboAttacker->mType == TYPE_PLAYER)) {
                    combo = true;
                }
            } else if (!MP::Manager2::instance_->FindEntryByChara(attacker) &&
                       !MP::Manager2::instance_->FindEntryByChara(mComboAttacker)) {
                if (attacker != 0 && attacker->mTeam > 0 && mComboAttacker != 0 && mComboAttacker->mTeam > 0 &&
                    attacker->mTeam == mComboAttacker->mTeam) {
                    combo = true;
                }
            }
        }
        if (attacker->HasBufferedSkill(0, db::Skill::FLAG_COMBO)) {
            combo = true;
        }
    }
    if (combo) {
        SetComboAttacker(attacker, mComboCount + 1);
    } else {
        SetComboAttacker(attacker, 1);
    }
}

// 0x80150460
void CharaTask::SetComboAttacker(CharaTask* attacker, int count) {
    CharaTask* previous = mComboAttacker;
    mComboCount = count;
    mComboAttacker = attacker;
    mComboTime = 60;
    if (attacker != 0) {
        CharaStatus& status = attacker->mStatus;
        if (status.FindWeaponSP(db::wp::SP_TYPE_COMBO_CONT) != 0) {
            mComboTime += status.CalcWeaponSPTotal(db::wp::SP_TYPE_COMBO_CONT, -1) * 30;
        } else if (previous != 0 && previous->mMainArms != 0 &&
                   previous->mMainArms->HasSp(db::wp::SP_COND_COMBO, 0, db::wp::SP_TYPE_COMBO_CONT, -1)) {
            mComboTime +=
                previous->mMainArms->FindSP(db::wp::SP_COND_COMBO, 0, db::wp::SP_TYPE_COMBO_CONT, -1)->mValue * 30;
        }
        if (attacker->HasBufferedSkill(0, db::Skill::FLAG_COMBO) ||
            (previous != 0 && previous->HasBufferedSkill(0, db::Skill::FLAG_COMBO))) {
            mComboTime += 150;
        }
    }
}

// 0x8015061C
int CharaTask::IsComboFromTeam(const CharaTask* chara) const {
    int result = 0;
    if (mCircleCombo) {
        result = 1;
    } else if (MP::Manager2::instance_ == 0) {
        if (mComboAttacker != 0 && mComboAttacker->mType == TYPE_PLAYER) {
            result = 1;
        }
    } else if (mComboAttacker != 0 && mComboAttacker != chara && mComboAttacker->IsSameSide(chara, 1)) {
        result = 1;
    }
    return result;
}

// 0x8015076C
void CharaTask::StartHitReaction(int hitId, const atn::Vector3& direction, const atn::Vector3& position, int time,
                                 unsigned int flags, AttackInfo* info) {
    DamageEvent event;
    event.mHitId = hitId;
    event.mDirection = direction;
    event.mPosition = position;
    event.mTime = time;
    event.mFlags = flags;
    if (info != 0 && info->mResult.mDefeated) {
        event.mDirection = info->mDirection * 5.0f;
        event.mFlags |= 0x10000;
    }
    EventHookList::GetInstance()->Call(EventHookList::EVENT_HIT_FORCE, this, &event);
    if (HasDragTarget()) {
        ReleaseDragged();
    }
    if (mDamageInfos.full()) {
        return;
    }
    if (GetRemote() && (flags & AttackInfo::FLAG_REMOTE) != AttackInfo::FLAG_REMOTE) {
        mDamageInfos.push_back(DamageInfo(hitId, time));
        return;
    }
    float squarePower = direction.GetSquareLength();
    bool wasChanting = IsChanting();
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_APPEAR:
            case CTRL_SUB_APPEAR_END:
            case CTRL_SUB_ATTRACT_HATE:
            case CTRL_SUB_BETRAY_SHADE:
            case CTRL_SUB_BETRAY_CHARM:
            case CTRL_SUB_RIDE:
            case CTRL_SUB_OVERDRIVE:
            case CTRL_SUB_RIDE_BEAST:
            case CTRL_SUB_DAMAGE_LAST_ONE:
                squarePower = 0.0f;
                break;
        }
    }
    if ((flags & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED && mCtrlMode == CONTROL_MODE_PROGRAM &&
        mCtrlModeSub == CTRL_SUB_MAGIC && mSkill != 0 &&
        (mSkill->mType == db::Skill::TYPE_MAGIC || mSkill->mType == db::Skill::TYPE_MAGIC_CIRCLE)) {
        squarePower = 0.0f;
    }
    if (ChangesArmsInHideSecond() && mCtrlMode == CONTROL_MODE_PROGRAM &&
        (mCtrlModeSub == CTRL_SUB_CHANT || mCtrlModeSub == CTRL_SUB_MAGIC_END) &&
        mArmsNo >= 0) {
        ChangeArms(0, 0, 0);
    }
    if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ZANGURG_CLIFFHANG) && IsPlayer() && !mStatus.IsDead()) {
        atn::ColliResult entry;
        atn::Vector3 start = mPosition + atn::Vector3(0.0f, 5.0f, 0.0f);
        atn::Vector3 end = mPosition + atn::Vector3(0.0f, 5.0f, 0.0f) + direction * 8.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
            (entry.mFlags & atn::ColliResult::HIT_STEEP) == atn::ColliResult::HIT_STEEP) {
            entry.mContact -= atn::Vector3(0.0f, 5.0f, 0.0f);
            ClearChant();
            if (mCannonball != 0) {
                ReleaseCannonball();
            }
            StartCliffhangZanGurg(mPosition, entry.mContact, entry.mNormal);
            mDamageInfos.push_back(DamageInfo(hitId, time));
            return;
        }
    }
    bool release = mCannonball != 0;
    if (mActionMode != ACTION_MODE_STONE && mActionMode != ACTION_MODE_PARALYZED) {
        float limit = IsEnemy() ? 5.0f : 7.0f;
        if ((mPointFlags & gs::NpcSetPoint::FLAG_FALL_DEAD) == gs::NpcSetPoint::FLAG_FALL_DEAD) {
            atn::Vector3 rotation(mRotation);
            atn::ColliResult entry;
            atn::Vector3 start = mPosition + GetDirection() * 10.0f;
            atn::Vector3 end = mPosition + GetDirection() * -10.0f;
            start.y -= 10.0f;
            end.y -= 10.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                              0)) {
                rotation = atn::GetRotationFromDirection(entry.mNormal);
            }
            ClearChant();
            StartFallDead(rotation);
        } else if (info != 0 && info->mSkill->mCondition.Check(CharaStatus::COND_DIZZY) &&
                   mStatus.CheckCondition(CharaStatus::COND_DIZZY)) {
            StartPiyo(direction, 0, (info->mSkill->mFlags & db::Skill::FLAG_PERMANENT_CONDITION) != 0);
        } else if (info != 0 && info->mAttacker != 0 &&
                   info->mAttacker->GetStatus()->FindWeaponSP(db::wp::SP_TYPE_FURAFURA) != 0 &&
                   mStatus.CheckCondition(CharaStatus::COND_DIZZY)) {
            StartPiyo(direction, info->mAttacker->GetStatus()->CalcWeaponSPTotal(db::wp::SP_TYPE_FURAFURA, -1) * 30, 0);
        } else if ((flags & AttackInfo::FLAG_DIVING) != AttackInfo::FLAG_DIVING &&
                   (flags & AttackInfo::FLAG_HIDDEN) != AttackInfo::FLAG_HIDDEN) {
            if ((flags & AttackInfo::FLAG_AVOIDED) == AttackInfo::FLAG_AVOIDED) {
                if (!mHide && !GetStatus()->mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION) &&
                    !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
                    StartAvoid(direction);
                }
            } else if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
                if (!mHide && !GetStatus()->mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_GUARD_MOTION) &&
                    !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
                    if ((flags & AttackInfo::FLAG_GUARD_COUNTER) == AttackInfo::FLAG_GUARD_COUNTER) {
                        StartGuardCounter(direction);
                    } else {
                        float speed = 0.1f;
                        if (info != 0 &&
                            (info->mSkill->mFlags & db::Skill::FLAG_GUARD_PUSH) == db::Skill::FLAG_GUARD_PUSH) {
                            speed = 0.6f;
                        }
                        StartControlGuard(direction, info != 0 ? info->mAttacker : 0, speed);
                    }
                }
            } else if (info != 0 && info->mSkill->mCondition.Check(CharaStatus::COND_PSYCHO) &&
                       mStatus.CheckCondition(CharaStatus::COND_PSYCHO)) {
                StartPsycho((info->mSkill->mFlags & db::Skill::FLAG_PERMANENT_CONDITION) != 0);
            } else if (squarePower > limit * limit || (flags & AttackInfo::FLAG_FORCE) == AttackInfo::FLAG_FORCE) {
                ClearChant();
                if (!(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_KNOCKDOWN)) {
                    StartKnockdown(direction, info != 0 ? info->mKnockdownMotion : -1, 0);
                }
                if (mAIData.mTarget != 0) {
                    mAIData.mTarget->RemoveAttacker(this);
                }
            } else if (squarePower > 0.1f * 0.1f) {
                bool damage = true;
                if (mCtrlMode == CONTROL_MODE_PROGRAM) {
                    switch (mCtrlModeSub) {
                        case CTRL_SUB_COVER_SLIP:
                        case CTRL_SUB_DIVE:
                        case CTRL_SUB_MOUNTLE:
                        case CTRL_SUB_DASH_ATTACK:
                        case CTRL_SUB_JUMP_ATTACK:
                        case CTRL_SUB_GUARD_COUNTER:
                        case CTRL_SUB_WALL_SLASH:
                        case CTRL_SUB_WALL_UP:
                        case CTRL_SUB_CAUGHT:
                        case 0x12:
                        case CTRL_SUB_RELEASE:
                        case CTRL_SUB_KNOCKDOWN:
                        case CTRL_SUB_DUCK_UNDER_A:
                        case CTRL_SUB_DUCK_UNDER_B:
                        case CTRL_SUB_DUCK_JOIST:
                        case CTRL_SUB_GET_UP:
                        case CTRL_SUB_REVIVAL:
                        case CTRL_SUB_APPEAR:
                        case CTRL_SUB_APPEAR_END:
                        case CTRL_SUB_ALLEY_WAY:
                        case CTRL_SUB_CONSTRICT:
                        case CTRL_SUB_JUMP:
                        case CTRL_SUB_ATTRACT_HATE:
                        case CTRL_SUB_STONE:
                        case CTRL_SUB_RESTORE_STONE:
                        case CTRL_SUB_PARALYZED:
                        case CTRL_SUB_RESTORE_PARALYZED:
                        case CTRL_SUB_BETRAY_SHADE:
                        case CTRL_SUB_BETRAY_CHARM:
                        case 0x3E:
                        case CTRL_SUB_PUSHED_DOWN:
                        case CTRL_SUB_THRUST_FOR_CRAB:
                        case CTRL_SUB_THRUST_FOR_KRAKEN:
                        case CTRL_SUB_LADDER:
                        case CTRL_SUB_STAGGER:
                        case CTRL_SUB_COFFIN_OPENING:
                        case CTRL_SUB_COFFIN_GET_UP:
                        case CTRL_SUB_CHASE_HELD:
                        case CTRL_SUB_SLEEP:
                        case CTRL_SUB_MAT_HOLD:
                        case CTRL_SUB_MAT_HOLD_DAMAGE:
                        case CTRL_SUB_MAT_HOLD_RELEASE:
                        case CTRL_SUB_THROWN:
                        case CTRL_SUB_THROWN_AWAY:
                        case CTRL_SUB_THROWN_AVOID:
                        case CTRL_SUB_THREAD_CATCH:
                        case CTRL_SUB_THREAD_CATCH_2:
                        case CTRL_SUB_THREAD_DEAD:
                        case CTRL_SUB_THREAD_RELEASE:
                        case CTRL_SUB_JUMP_AT:
                        case CTRL_SUB_GRAPPLE:
                        case CTRL_SUB_GRAPPLED:
                        case CTRL_SUB_GRAPPLE_THROWN:
                        case CTRL_SUB_GRAPPLED_THROW:
                        case CTRL_SUB_ABSORBED_HP:
                        case CTRL_SUB_OVERDRIVE:
                            damage = false;
                            break;
                        case CTRL_SUB_CANNON_TARGET:
                            if (mCannonball != 0 && mCannonball->GetVisible()) {
                                damage = false;
                            }
                            break;
                        case CTRL_SUB_CHARGE_ATTACK:
                            if (!mControl || mControl->IsHitDone() == 0) {
                                damage = false;
                            }
                            break;
                    }
                }
                if (mHide && IsPlayer() && squarePower < 9.0f) {
                    damage = false;
                }
                if (damage) {
                    ClearChant();
                    StartDamageReaction(direction, info != 0 ? info->mDamageMotion : -1);
                    if (mAIData.mTarget != 0) {
                        mAIData.mTarget->RemoveAttacker(this);
                    }
                } else {
                    release = false;
                }
            } else {
                release = false;
            }
        }
    }
    if (release) {
        ReleaseCannonball();
    }
    if (wasChanting && !IsChanting()) {
        if (mStatus.IsJobMagic() || mStatus.IsJobHeal() || mStatus.IsJobHealSecond()) {
            if (mStatus.IsHateGathered()) {
                BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_MOTION);
                command.mDelay = rand() % 5;
                command.mTime = 60;
                if ((IsFriend() || IsEnemy()) && static_cast<BattleCharaTask*>(this)->GetSpecialType() <= 0) {
                    static_cast<BattleCharaTask*>(this)->SetNextAction(command);
                }
            } else {
                mAIData.mDamageWait = 30;
            }
        }
        GameUI::Order()->PlaySpellBreakIcon(this);
    }
    mDamageInfos.push_back(DamageInfo(hitId, time));
}

// 0x80151270, name descriptive
// Can the character be thrown off its feet?
static int CanSlip(const CharaTask* chara) {
    if (chara == 0 || chara->mStatus.CheckCondition(CharaStatus::COND_DEAD)) {
        return 0;
    }
    if (chara->CheckFlag(CharaTask::CHARA_FLAG_NO_SLIP) ||
        (chara->mPointFlags & gs::NpcSetPoint::FLAG_FALL_DEAD) == gs::NpcSetPoint::FLAG_FALL_DEAD) {
        return 0;
    }
    if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_NO_SLIP) == gs::NpcSetPoint::FLAG_NO_SLIP) {
        return 0;
    }
    if (chara->GetInWater()) {
        return 0;
    }
    switch (chara->GetCtrlMode()) {
        case CharaTask::CONTROL_MODE_LOCK:
            return 0;
        case CharaTask::CONTROL_MODE_PROGRAM:
            switch (chara->GetCtrlModeSub()) {
                case CharaTask::CTRL_SUB_DIVE:
                    if (chara->GetModel()->GetMotionNo(0) == MOTION_ID::CH_AVA02) {
                        return 0;
                    }
                    break;
                case CharaTask::CTRL_SUB_DUCK_UNDER_A:
                case CharaTask::CTRL_SUB_DUCK_UNDER_B:
                case CharaTask::CTRL_SUB_DUCK_JOIST:
                case CharaTask::CTRL_SUB_ALLEY_WAY:
                case CharaTask::CTRL_SUB_CONSTRICT:
                case CharaTask::CTRL_SUB_THROUGH_ROPE:
                    return 0;
                case CharaTask::CTRL_SUB_PUSHED_DOWN:
                    return 0;
            }
            break;
        case CharaTask::CONTROL_MODE_POINT_MOVE:
            if (chara->IsPlayer()) {
                return 0;
            }
            break;
        case CharaTask::CONTROL_MODE_AUGUR:
            return 0;
    }
    if (chara->mStatus.CheckCondition(CharaStatus::COND_SLEEP) ||
        chara->mStatus.CheckCondition(CharaStatus::COND_STONE) ||
        chara->mStatus.CheckCondition(CharaStatus::COND_DIZZY) ||
        chara->mStatus.CheckCondition(CharaStatus::COND_PARALYSIS)) {
        return 0;
    }
    return 1;
}

// 0x801513D0
void CharaTask::Damaged(AttackInfo& info, int unused) {
    if (!IsPausedTask() || IsForcedHealMagic(info.mSkill)) {
        ApplyDamage(info);
        DamagedSub(info);
    }
}

bool CharaTask::ChangesArmsInHide() const {
    if (mType == TYPE_PLAYER && Config::instance_->mPlayer.mArcherChangesArmsInHide != 0 &&
        mParam->mJobType == CharaParam::JOB_TYPE_ARCHER) {
        return true;
    }
    if (mType == TYPE_PLAYER && mHasCrossbow) {
        return true;
    }
    return false;
}

// 0x80151448
void CharaTask::ApplyDamage(AttackInfo& info) {
    unsigned int flags = info.mFlags;
    unsigned int ignore = info.mIgnoreFlags;
    mGuardHeldLong = 0;
    if ((ignore & AttackInfo::FLAG_SURROUNDED) != AttackInfo::FLAG_SURROUNDED && mSurrounded) {
        flags |= AttackInfo::FLAG_SURROUNDED;
    }
    if ((ignore & AttackInfo::FLAG_DIVING) != AttackInfo::FLAG_DIVING && mCtrlMode == CONTROL_MODE_PROGRAM &&
        mCtrlModeSub >= CTRL_SUB_COVER_SLIP &&
        mCtrlModeSub <= CTRL_SUB_DIVE) {
        flags |= AttackInfo::FLAG_DIVING;
    }
    if ((ignore & AttackInfo::FLAG_UNAWARE) != AttackInfo::FLAG_UNAWARE) {
        if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_LOOK_AROUND) {
            flags |= AttackInfo::FLAG_UNAWARE;
        }
        if ((mAIData.mPick.IsNotSearching() == 0 &&
             (mAIData.mPick.mFlags & PickData::FLAG_SAFE) == PickData::FLAG_SAFE) ||
            (mAIData.mPick.mFlags & PickData::FLAG_FOUND_SAFE) == PickData::FLAG_FOUND_SAFE) {
            flags |= AttackInfo::FLAG_UNAWARE;
        }
    }
    if ((info.mSkill->mFlags & db::Skill::FLAG_IGNORE_GUARD) == db::Skill::FLAG_IGNORE_GUARD) {
        ignore |= AttackInfo::FLAG_GUARDED;
    }
    if (info.mAttacker != 0 && info.mAttacker->mStatus.FindWeaponSP(db::wp::SP_TYPE_PIERCING) != 0) {
        ignore |= AttackInfo::FLAG_GUARDED;
    }
    if ((ignore & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED && info.mIsGuarded != 0) {
        flags |= AttackInfo::FLAG_GUARDED;
    }
    if ((ignore & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
        flags |= AttackInfo::FLAG_IGNORE_GUARD;
    }
    if ((ignore & AttackInfo::FLAG_AVOIDED) != AttackInfo::FLAG_AVOIDED &&
        (info.mSkill->mFlags & db::Skill::FLAG_AVOID_HIDE) == db::Skill::FLAG_AVOID_HIDE &&
        mHide) {
        flags |= AttackInfo::FLAG_AVOIDED;
    }
    if ((ignore & AttackInfo::FLAG_DAMAGE_UP) != AttackInfo::FLAG_DAMAGE_UP && mCircleDamageUp) {
        flags |= AttackInfo::FLAG_DAMAGE_UP;
    }
    if (info.mKind == AttackInfo::KIND_ATTACK) {
        atn::Vector3 direction(0.0f, 0.0f, mHide ? 1.0f : -1.0f);
        direction.Transform(atn::RotMatrixY(mRotation.y));
        float dot = direction.Dot(info.mDirection);
        if ((ignore & AttackInfo::FLAG_BACK) == AttackInfo::FLAG_BACK) {
            flags &= ~AttackInfo::FLAG_BACK;
            if (info.mAttacker != 0) {
                info.mAttacker->mStatus.RemoveWeaponSP(-1, db::wp::SP_COND_BACKATTACK);
                if (info.mAttacker->mStatus.GetWeaponSPNum(-1, -1) <= 0) {
                    info.mFlags &= ~AttackInfo::FLAG_WEAPON_SP;
                    info.mResultFlags &= ~AttackInfo::FLAG_WEAPON_SP;
                }
            }
        }
        if ((ignore & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED && mGuard &&
            (dot > (float)cos(0.5f * Config::Order()->mGuard.mTheta) || mProvoking ||
             (MP::Manager2::instance_ != 0 && mType == TYPE_PLAYER)) &&
            !mStatus.IsDefenseDown() && !(atn::Abs(mStatus.mBaseParam.mPhysicalAvoidRate) < FLT_EPSILON)) {
            flags |= AttackInfo::FLAG_GUARDED;
        }
        if (BattleTask::instance_ != 0 &&
            BattleTask::instance_->CheckAutoSkill(db::SKILL_GROWTH_UTSUSEMI, this, this)) {
            BattleTask::instance_->StartAutoSkill(db::SKILL_GROWTH_UTSUSEMI, this, this);
            flags |= AttackInfo::FLAG_AVOIDED;
        }
        if ((ignore & AttackInfo::FLAG_CRITICAL) != AttackInfo::FLAG_CRITICAL && info.mTarget != 0) {
            if (info.mTarget->GetStatus()->CheckCondition(CharaStatus::COND_SLEEP)) {
                flags |= AttackInfo::FLAG_CRITICAL;
            }
            if (info.mTarget->GetStatus()->CheckCondition(CharaStatus::COND_DIZZY)) {
                flags |= AttackInfo::FLAG_CRITICAL;
            }
        }
        bool combo = false;
        if (info.mAttacker != 0) {
            if (info.mAttacker->GetHitIndex() == 0) {
                combo = true;
            }
            if (info.mAttacker->GetHitIndex() % 2 == 0 &&
                info.mAttacker->FindBufferedSkill(0, db::Skill::FLAG_COMBO) != 0) {
                combo = true;
            }
            if (info.mAttacker->mCtrlMode == CONTROL_MODE_PROGRAM &&
                info.mAttacker->mCtrlModeSub == CTRL_SUB_MULTI_ATTACK) {
                combo = true;
            }
        }
        if (combo) {
            SetComboParam(info.mAttacker);
            info.mResult.mComboCount = mComboCount;
        } else {
            info.mResult.mComboCount = 0;
        }
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ALWAYS_COUNTERED) == 1 && mType != TYPE_PLAYER &&
            info.mSkill->mId != db::SKILL_ID_GUARD_COUNTER) {
            flags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_GUARD_COUNTER;
            info.mAttacker->StartGuarded(1);
        } else if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_COUNTERS_OFF) == 0 && info.mAttacker != 0 &&
                   !info.mAttacker->mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_COUNTER)) {
            bool guard = false;
            if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED && mGuard && !mHide &&
                !info.mResult.mDefeated) {
                guard = true;
            }
            if (MP::Manager2::instance_ == 0 && !mStatus.IsLearnedSkill(db::SKILL_GROWTH_GUARD_COUNTER, 0) &&
                !mStatus.IsLearnedSkill(db::SKILL_GROWTH_GUARD_COUNTER_2, 0)) {
                guard = false;
            }
            if (guard) {
                if (GetAttackBonus(1, this, info.mAttacker) == ATTACK_BONUS_GUARD_COUNTER) {
                    flags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_GUARD_COUNTER;
                    info.mAttacker->StartGuarded(1);
                } else {
                    mGuardHeldLong = mGuard && mGuardFrame >= 15;
                }
            }
        }
        Battle::ApplyFactor option;
        option.mComboCount = info.mResult.mComboCount;
        option.mAttackPowerRate = info.mAttackPowerRate;
        option.mUnk08 = info.mUnk60;
        option.mIsBoss = mBoss;
        Battle::ApplySkillChara(&info.mResult, info.mSkill, info.mAttacker, info.mTarget, flags, option, 0, 0);
        if (info.mResult.mGuardBroken) {
            flags &= ~AttackInfo::FLAG_GUARDED;
            flags |= AttackInfo::FLAG_GUARD_BREAK;
        }
        if (info.mResult.mWeaponSPUsedUp) {
            flags &= ~AttackInfo::FLAG_WEAPON_SP;
        }
        if (info.mResult.mNoDamageCleared) {
            flags &= ~AttackInfo::FLAG_NO_DAMAGE;
        }
        if (info.mTarget != 0 && info.mTarget->mType == TYPE_ENEMY && info.mResult.mAmount < 0) {
            SetComboAttacker(info.mAttacker, 1);
        }
        if (info.mResult.mKind == Battle::ApplyResult::KIND_HIT) {
            StartHitReaction(info.mHitId, info.mForce, info.mHitPosition, info.mTime, flags, &info);
        }
        info.mHitEffectType = info.mSkill->mHitEffectType;
        if ((flags & AttackInfo::FLAG_AVOIDED) == AttackInfo::FLAG_AVOIDED) {
            info.mEffectKind = AttackInfo::EFFECT_KIND_AVOIDED;
        } else if ((flags & AttackInfo::FLAG_GUARDED) == AttackInfo::FLAG_GUARDED) {
            info.mEffectKind = AttackInfo::EFFECT_KIND_GUARDED;
        } else {
            info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
        }
        info.mIsHateAdded = 1;
        info.mIsPopupShown = 1;
    } else if (info.mKind == AttackInfo::KIND_BULLET) {
        if ((ignore & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED) {
            Config* config = Config::Order();
            if (mGuard) {
                atn::Vector3 direction(0.0f, 0.0f, mHide ? 1.0f : -1.0f);
                direction.Transform(atn::RotMatrixY(mRotation.y));
                float dot = direction.Dot(info.mDirection);
                if ((dot > (float)cos(0.5f * config->mGuard.mTheta) ||
                     (MP::Manager2::instance_ != 0 && mType == TYPE_PLAYER)) && !mStatus.IsDefenseDown() &&
                    !(atn::Abs(mStatus.mBaseParam.mPhysicalAvoidRate) < FLT_EPSILON)) {
                    flags |= AttackInfo::FLAG_GUARDED;
                }
            }
        }
        if ((ignore & AttackInfo::FLAG_HIDDEN) != AttackInfo::FLAG_HIDDEN &&
            (mType == TYPE_PLAYER || MP::Manager2::instance_ != 0) && GetHide() && !IsHidingAtSide()) {
            flags |= AttackInfo::FLAG_HIDDEN;
        }
        Battle::ApplyFactor option;
        option.mComboCount = 0;
        option.mAttackPowerRate = 1.0f;
        option.mUnk08 = 1.0f;
        option.mIsBoss = mBoss;
        if (GameTask::instance_ != 0 && info.mAttacker != 0 && info.mAttacker->mType == TYPE_PLAYER &&
            info.mSkill != 0 &&
            info.mSkill->mId == db::SKILL_ID_ARROW) {
            option.mExtraDamage = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARROW_DAMAGE);
        }
        if (info.mAttacker != 0 && info.mAttacker->mStatus.FindBuffSP(db::wp::SP_TYPE_SPEEDSHOT) != 0) {
            option.mDamageRate =
                100.0f / (100.0f + info.mAttacker->mStatus.CalcBuffSPTotal(db::wp::SP_TYPE_SPEEDSHOT, -1));
        }
        Battle::ApplySkillChara(&info.mResult, info.mSkill, info.mAttacker, info.mTarget, flags, option, 0, 0);
        if (info.mResult.mGuardBroken) {
            flags &= ~AttackInfo::FLAG_GUARDED;
            flags |= AttackInfo::FLAG_GUARD_BREAK;
        }
        if (info.mResult.mWeaponSPUsedUp) {
            flags &= ~AttackInfo::FLAG_WEAPON_SP;
        }
        if (info.mResult.mNoDamageCleared) {
            flags &= ~AttackInfo::FLAG_NO_DAMAGE;
        }
        if (info.mResult.mKind == Battle::ApplyResult::KIND_HIT) {
            StartHitReaction(info.mHitId, info.mForce, info.mHitPosition, info.mTime, flags, &info);
        }
        info.mHitEffectType = info.mSkill->mHitEffectType;
        info.mEffectKind = (flags & AttackInfo::FLAG_GUARDED)
                           ? AttackInfo::EFFECT_KIND_GUARDED : AttackInfo::EFFECT_KIND_HIT;
        info.mIsHateAdded = 1;
        info.mIsPopupShown = 1;
        if ((info.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
            if (CanSlip(this) && !mRemote) {
                StartSlip(1);
            }
            if (info.mSkill->mId == db::SKILL_ID_PRANK_ARROW) {
                info.mIsPopupShown = 0;
            }
        }
    } else if (info.mKind == AttackInfo::KIND_EXPLOSION) {
        if ((ignore & AttackInfo::FLAG_GUARDED) != AttackInfo::FLAG_GUARDED) {
            if (info.mSkill->mType == db::Skill::TYPE_MAGIC) {
                if ((mType == TYPE_PLAYER || MP::Manager2::instance_ != 0) && GetHide() && !IsHidingAtSide()) {
                    flags |= AttackInfo::FLAG_HIDDEN | AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_MAGIC_GUARD;
                } else if (mGuard && !mStatus.IsDefenseDown() &&
                           !(atn::Abs(mStatus.mBaseParam.mPhysicalAvoidRate) < FLT_EPSILON)) {
                    flags |= AttackInfo::FLAG_GUARDED | AttackInfo::FLAG_MAGIC_GUARD;
                }
            } else if (mGuard && !mStatus.IsDefenseDown() &&
                       !(atn::Abs(mStatus.mBaseParam.mPhysicalAvoidRate) < FLT_EPSILON)) {
                flags |= AttackInfo::FLAG_GUARDED;
            }
        }
        Battle::ApplyFactor option;
        option.mAttackPowerRate = info.mAttackPowerRate;
        Battle::ApplySkillChara(&info.mResult, info.mSkill, info.mAttacker, info.mTarget, flags, option, 0, 0);
        if (info.mResult.mGuardBroken) {
            flags &= ~AttackInfo::FLAG_GUARDED;
            flags |= AttackInfo::FLAG_GUARD_BREAK;
        }
        if (info.mResult.mWeaponSPUsedUp) {
            flags &= ~AttackInfo::FLAG_WEAPON_SP;
        }
        if (info.mResult.mNoDamageCleared) {
            flags &= ~AttackInfo::FLAG_NO_DAMAGE;
        }
        if (info.mResult.mKind == Battle::ApplyResult::KIND_HIT) {
            StartHitReaction(info.mHitId, info.mForce, info.mHitPosition, info.mTime, flags, &info);
        }
        info.mHitEffectType = -1;
        if (info.mSkill != 0 && info.mSkill->mId == db::SKILL_ID_TACKLE) {
            info.mHitEffectType = 2;
        }
        info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
        info.mIsHateAdded = info.mAttacker != 0;
        info.mIsPopupShown = 1;
        if ((info.mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
            if (CanSlip(this) && !mRemote) {
                StartSlip(1);
            }
            if (info.mSkill->mId == db::SKILL_ID_PRANK_ARROW) {
                info.mIsPopupShown = 0;
            }
        }
    } else if (info.mKind == AttackInfo::KIND_EFFECT) {
        Battle::ApplySkillChara(&info.mResult, info.mSkill, info.mAttacker, info.mTarget, flags, Battle::gNullFactor, 0,
                                0);
        if (info.mResult.mGuardBroken) {
            flags &= ~AttackInfo::FLAG_GUARDED;
            flags |= AttackInfo::FLAG_GUARD_BREAK;
        }
        if (info.mResult.mWeaponSPUsedUp) {
            flags &= ~AttackInfo::FLAG_WEAPON_SP;
        }
        if (info.mResult.mNoDamageCleared) {
            flags &= ~AttackInfo::FLAG_NO_DAMAGE;
        }
        info.mHitEffectType = -1;
        info.mEffectKind = AttackInfo::EFFECT_KIND_HIT;
        info.mIsHateAdded = info.mAttacker != 0;
        if (info.mResult.mAmount == 0 && info.mResult.mUnk08 == 0 && info.mResult.mLevelChange == 0 &&
            !info.mResult.mDefeated) {
            info.mIsPopupShown = 0;
        } else {
            info.mIsPopupShown = 1;
        }
    }
    info.mResultFlags = flags;
    if (info.mResult.mAmount > 0) {
        mHideFrame = 0;
    }
    if (mAttractHate && !CanAct()) {
        EndAttractHate(1);
    }
}

// 0x80152A20
void CharaTask::DamagedSub(AttackInfo& info) {}

// 0x80152A24
int CharaTask::GetMagicGuardType(CharaTask* attacker, const db::Skill* skill, const atn::Vector3& position,
                                 const atn::Vector3& direction) const {
    if (mHide) {
        return 0;
    }
    if (mStatus.IsDefenseDown()) {
        return 0;
    }
    if (skill->mType == db::Skill::TYPE_MAGIC) {
        if (mType == TYPE_PLAYER) {
            if (mGuard && mCtrlMode != CONTROL_MODE_PROGRAM) {
                bool guard = mGuardFrame < 30 ||
                             (mStatus.mSkillFlags & db::Skill::FLAG_NO_DAMAGE) == db::Skill::FLAG_NO_DAMAGE;
                if (direction.Dot(-GetDirection()) > -0.70710677f && guard) {
                    if (mStatus.IsLearnedSkill(db::SKILL_GROWTH_GUARD_COUNTER, 0) ||
                        mStatus.IsLearnedSkill(db::SKILL_GROWTH_GUARD_COUNTER_2, 0) ||
                        mStatus.IsLearnedSkill(db::SKILL_GROWTH_MAGIC_REFLECT, 0) || MP::Manager2::instance_ != 0) {
                        return 2;
                    }
                    return 1;
                }
            }
        } else if (mType == TYPE_FRIEND && BattleTask::instance_ != 0) {
            bool guard = false;
            if (mGuard && mCtrlMode != CONTROL_MODE_PROGRAM &&
                (mStatus.mSkillFlags & db::Skill::FLAG_NO_DAMAGE) == db::Skill::FLAG_NO_DAMAGE) {
                guard = true;
            }
            if (BattleTask::instance_->CheckAutoSkill(db::SKILL_GROWTH_MAGIC_GUARD_2, this, attacker)) {
                guard = true;
            }
            if (direction.Dot(-GetDirection()) > -0.70710677f && guard) {
                if (FindBufferedSkill(db::SKILL_ID_FULL_COUNTER) != 0) {
                    return 2;
                }
                return 1;
            }
        }
    }
    return 0;
}

// 0x80152D10
void CharaTask::SetDead() {
    ClearConditionEffect();
    ClearBufferedSkills();
    mActionMode = ACTION_MODE_DEAD;
    mStatus.SetDead();
    mAIData.ClearAction(0);
    if (GetHide()) {
        EndHide();
    }
    if (GetGuard()) {
        SetGuard(0);
    }
    if (mAIData.mTarget != 0 && mAIData.mTarget->HasAttacker(this)) {
        mAIData.mTarget->RemoveAttacker(this);
    }
    ClearChant();
    ClearChant();
    EndAttractHate(1);
    mLookTarget = 0;
    mIsFirstMagic = 1;
}

// 0x80153004
void CharaTask::ClearConditionEffect() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopBetrayEfp(&mModel);
        BattleTask::instance_->StopParalyzedEfp(&mModel, 1);
        BattleTask::instance_->StopPiyoEfp(&mModel);
        BattleTask::instance_->StopBetrayEfp2(&mModel);
        BattleTask::instance_->StopGuardBreakEfp(&mModel);
        BattleTask::instance_->StopSlipEfp(&mModel);
        BattleTask::instance_->StopSleepEfp(&mModel);
    }
    EndPoison();
    EndWeakPoison();
    EndStone();
    EndBetobeto();
    EndSilence();
}

// 0x801533C8
bool CharaTask::IsIgnoreHit(int id, const db::Skill* skill) const {
    for (const DamageInfo* info = mDamageInfos.begin(); info != mDamageInfos.end(); info++) {
        if (info->mHitId == id) {
            return true;
        }
    }
    if (GameTask::instance_->GetState() == GameTask::STATE_LEARN_RESULT) {
        return true;
    }
    if (!IsLiving()) {
        return true;
    }
    if (mSwallowed) {
        return true;
    }
    if (IsNpc() && (skill == 0 || (skill->mFlags & db::Skill::FLAG_HIT_NPC) != db::Skill::FLAG_HIT_NPC)) {
        return true;
    }
    if ((mCharaFlags & CHARA_FLAG_INVINCIBLE) == CHARA_FLAG_INVINCIBLE) {
        return true;
    }
    if (mDamageInfos.full()) {
        return true;
    }
    if (skill != 0 && (skill->mFlags & db::Skill::FLAG_ALWAYS_HIT) == db::Skill::FLAG_ALWAYS_HIT) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_GET_UP:
            case CTRL_SUB_ATTACK_LAST_ONE:
                if (mType != TYPE_ENEMY) {
                    return true;
                }
                break;
            case CTRL_SUB_REVIVAL:
            case CTRL_SUB_FALL_DEAD:
            case CTRL_SUB_AVOID:
            case CTRL_SUB_THRUST:
            case CTRL_SUB_THRUST_FOR_CRAB:
            case CTRL_SUB_THRUST_FOR_KRAKEN:
            case CTRL_SUB_THRUST_FOR_GHOUL:
            case CTRL_SUB_BREAK_ARMOR:
            case CTRL_SUB_CHASE_CAUGHT:
            case CTRL_SUB_CHASE_HELD:
            case CTRL_SUB_CHASE_RELEASE:
            case CTRL_SUB_CHASE_ASSIST:
            case CTRL_SUB_CHASE_HOLD:
            case CTRL_SUB_MAT_HOLD:
            case CTRL_SUB_MAT_HOLD_DAMAGE:
            case CTRL_SUB_THROWN:
            case CTRL_SUB_THREAD_CATCH:
            case CTRL_SUB_THREAD_CATCH_2:
            case CTRL_SUB_THREAD_DEAD:
            case CTRL_SUB_THREAD_RELEASE:
            case CTRL_SUB_JUMP_AT:
            case CTRL_SUB_GRAPPLE_THROWN:
            case CTRL_SUB_GRAPPLED_THROW:
            case CTRL_SUB_CLIFFHANG_ZAN_GURG:
            case CTRL_SUB_END_CLIFFHANG_ZAN_GURG:
            case CTRL_SUB_STICK_ZAN_GURG_STAND:
            case CTRL_SUB_STICK_ZAN_GURG_CLIFF:
            case 139:
            case CTRL_SUB_REFLECT_LASER:
            case CTRL_SUB_DAMAGE_LAST_ONE:
                return true;
            case CTRL_SUB_GUARD_COUNTER:
            case CTRL_SUB_HIT_BACK_BULLET:
                if (mType == TYPE_PLAYER) {
                    return true;
                }
                break;
            case CTRL_SUB_OVERDRIVE:
                if (skill == 0 || (!IsHealMagic(skill) && !IsSupportMagic(skill))) {
                    return true;
                }
                break;
            case CTRL_SUB_MAGIC:
                if (skill == 0 || (!IsHealMagic(skill) && !IsSupportMagic(skill) && !IsAttackMagic(skill))) {
                    if (!mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_HIT_IN_MAGIC)) {
                        return true;
                    }
                }
                break;
            case CTRL_SUB_ATTACK_NEXT:
                if (SetConfig::instance_->GetController().mAttackType == SetConfig::ATTACK_TYPE_NORMAL) {
                    return mModel.GetMotionFrame(0) < 8.0f;
                }
                break;
        }
    } else if (mCtrlMode == CONTROL_MODE_LOCK) {
        return true;
    }
    return false;
}

// 0x80153698
void CharaTask::StartHide(const GameScene::HideWall& edge, int keepMotion) {
    mHide = 1;
    mHideSide = CharaPointMove::HIDE_SIDE_NONE;
    mHideDirection = (edge.mEnd - edge.mStart).GetNormalize();
    mHideLow = edge.mKind != 0;
    mHideFlags = edge.mFlags;
    mHideStart = edge.mStart;
    mHideEnd = edge.mEnd;
    mHideEdgeKind = edge.mKind;
    mHideStartNo = edge.mStartNo;
    mHideEndNo = edge.mEndNo;
    mMovedAfterHideSide = 1;
    atn::Segment segment;
    segment.mStart = mHideStart;
    segment.mEnd = mHideEnd;
    atn::Vector3 nearest;
    atn::GetSquareDistance(mPosition, segment, &nearest);
    mPosition = nearest;
    atn::Vector3 look = GetDirection();
    if (look.Dot(mHideDirection) >= 0.0f) {
        mHideForward = 1;
    } else {
        mHideForward = 0;
    }
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (scene != 0 && mHideFlags == 0) {
        scene->mHidePointList[mHideStartNo - 1].mIsUsed = 1;
        scene->mHidePointList[mHideEndNo - 1].mIsUsed = 1;
    }
    if (keepMotion == 0) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (mHideLow) {
            mModel.SetMotion(0,
                             mHideForward ? GetBaseMotions(BASE_MOTION_HIDE_LOW_FORWARD)
                                          : GetBaseMotions(BASE_MOTION_HIDE_LOW_BACK),
                             0.0f, 1, 0, 0.1f, 1);
        } else {
            mModel.SetMotion(0,
                             mHideForward ? GetBaseMotions(BASE_MOTION_HIDE_HIGH_FORWARD)
                                          : GetBaseMotions(BASE_MOTION_HIDE_HIGH_BACK),
                             0.0f, 1, 0, 0.1f, 1);
        }
        atn::SE::Play(sSoundNames[3], mPosition, 1.0f, 0, -1);
        if (Config::instance_->mAttractHate.mHideReset != 0) {
            EndAttractHate(1);
        }
    }
    if (mType == TYPE_PLAYER && GameTask::instance_->GetGlobalFlag(TUTORIAL_VAULT_DIRECTION) == 0 &&
        GameTask::instance_->GetGlobalFlag(TUTORIAL_HIDE) == 1) {
        GameTask::instance_->SetGlobalFlag(TUTORIAL_VAULT_DIRECTION, 1, 0);
    }
}

// 0x801539E0
void CharaTask::EndHide() {
    mHide = 0;
    mHideLow = 0;
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    if (scene != 0 && mHideStartNo > 0 && mHideEndNo > 0) {
        scene->mHidePointList[mHideStartNo - 1].mIsUsed = 0;
        scene->mHidePointList[mHideEndNo - 1].mIsUsed = 0;
    }
    if (ChangesArmsInHide()) {
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) >= 1) {
            RemoveArms(0);
        } else if (mArmsNo >= 0) {
            ChangeArms(0, 0, 0);
        }
    }
}

// 0x80153B44
int CharaTask::FindHideSide() {
    int side = CharaPointMove::HIDE_SIDE_NONE;
    if ((mHideFlags & GameScene::HideWall::FLAG_START_EDGE) == GameScene::HideWall::FLAG_START_EDGE) {
        atn::Vector3 distance = mPosition - mHideStart;
        if (distance.GetSquareLength() < 2.0f) {
            side = CharaPointMove::HIDE_SIDE_START;
        }
    }
    if ((mHideFlags & GameScene::HideWall::FLAG_END_EDGE) == GameScene::HideWall::FLAG_END_EDGE) {
        atn::Vector3 distance = mPosition - mHideEnd;
        if (distance.GetSquareLength() < 2.0f) {
            side = CharaPointMove::HIDE_SIDE_END;
        }
    }
    if (side == CharaPointMove::HIDE_SIDE_NONE &&
        (mHideFlags & GameScene::HideWall::FLAG_LOOK_OVER) == GameScene::HideWall::FLAG_LOOK_OVER) {
        side = CharaPointMove::HIDE_SIDE_OVER;
    }
    bool retry = true;
    while (retry) {
        retry = false;
        if (side != CharaPointMove::HIDE_SIDE_NONE && mType == TYPE_PLAYER) {
            atn::Vector3 start = mPosition;
            if (side == CharaPointMove::HIDE_SIDE_START) {
                start -= mHideDirection * 6.0f;
            } else if (side == CharaPointMove::HIDE_SIDE_END) {
                start += mHideDirection * 6.0f;
            }
            start.y += mHideLow && side != CharaPointMove::HIDE_SIDE_OVER ? 6.0f : 12.0f;
            atn::Vector3 end = start + GetDirection() * 5.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHit(0, start, end,
                                                              atn::ColliAttribute::FLAG_PASS_SHOT |
                                                              atn::ColliList::QUERY_NO_CHARA | 2, 0, 0)) {
                if (mHideLow && side != CharaPointMove::HIDE_SIDE_OVER) {
                    retry = true;
                    side = CharaPointMove::HIDE_SIDE_OVER;
                } else {
                    side = CharaPointMove::HIDE_SIDE_NONE;
                }
            }
            if (side == CharaPointMove::HIDE_SIDE_START || side == CharaPointMove::HIDE_SIDE_END) {
                start = mPosition;
                start.y += 6.0f;
                end = start;
                if (side == CharaPointMove::HIDE_SIDE_START) {
                    end -= mHideDirection * 6.0f;
                } else if (side == CharaPointMove::HIDE_SIDE_END) {
                    end += mHideDirection * 6.0f;
                }
                if (atn::ColliList::GetInstance()->FindSegmentHit(0, start, end,
                                                                  atn::ColliAttribute::FLAG_PASS_SHOT |
                                                                  atn::ColliList::QUERY_NO_CHARA | 2, 0, 0)) {
                    if (mHideLow && side != CharaPointMove::HIDE_SIDE_OVER) {
                        retry = true;
                        side = CharaPointMove::HIDE_SIDE_OVER;
                    } else {
                        side = CharaPointMove::HIDE_SIDE_NONE;
                    }
                }
            }
        }
    }
    return side;
}

// 0x80153FA0
void CharaTask::StartHideSide() {
    SetHideSide(FindHideSide());
}

// 0x80153FD8
bool CharaTask::SetHideSide(int side) {
    mHideSide = side;
    if (side == CharaPointMove::HIDE_SIDE_START) {
        mHideForward = 0;
    } else if (side == CharaPointMove::HIDE_SIDE_END) {
        mHideForward = 1;
    }
    if (mHideSide != CharaPointMove::HIDE_SIDE_NONE) {
        if (ChangesArmsInHide()) {
            if (mArmsNo >= 0 || GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) == 1 ||
                (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) == 2 && HasUsableArrow())) {
                ChangeArms(1, 0, 0);
            }
        }
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        if (mHideSide == CharaPointMove::HIDE_SIDE_OVER) {
            if (mType == TYPE_PLAYER) {
                atn::Vector3 start = mPosition;
                start.y += 6.0f;
                atn::Vector3 end = start;
                if (mHideForward) {
                    end += mHideDirection * 8.0f;
                } else {
                    end -= mHideDirection * 8.0f;
                }
                if (IsWall(start, end)) {
                    mHideForward = !mHideForward;
                }
            }
            mModel.SetMotion(0,
                             mHideForward ? GetBaseMotions(BASE_MOTION_HIDE_OVER_FORWARD)
                                          : GetBaseMotions(BASE_MOTION_HIDE_OVER_BACK),
                             0.0f, 1, 0, 0.1f, 1);
        } else if (mHideLow) {
            mModel.SetMotion(0,
                             mHideForward ? GetBaseMotions(BASE_MOTION_HIDE_LOW_SIDE_FORWARD)
                                          : GetBaseMotions(BASE_MOTION_HIDE_LOW_SIDE_BACK),
                             0.0f, 1, 0, 0.1f, 1);
        } else {
            mModel.SetMotion(0,
                             mHideForward ? GetBaseMotions(BASE_MOTION_HIDE_HIGH_SIDE_FORWARD)
                                          : GetBaseMotions(BASE_MOTION_HIDE_HIGH_SIDE_BACK),
                             0.0f, 1, 0, 0.1f, 1);
        }
        atn::SE::Play(sSoundNames[4], mPosition, 1.0f, 0, -1);
        atn::EffectManager::instance_->GroupSetFlag(this, 4, atn::eff::NB_EMIT::FLAG_FADE_NEAR);
        return true;
    }
    return false;
}

// 0x80154344
void CharaTask::EndHideSide() {
    const GameCamera& camera = GameTask::instance_->GetCamera();
    if (camera.mMode == GameCamera::MODE_SHOOT && camera.mMode == camera.mPrevMode) {
        mMovedAfterHideSide = 0;
    }
    mHideSide = CharaPointMove::HIDE_SIDE_NONE;
    if (ChangesArmsInHide()) {
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) >= 1) {
            RemoveArms(0);
        } else if (mArmsNo >= 0) {
            ChangeArms(0, 0, 0);
        }
    }
    atn::EffectManager::instance_->GroupClrFlag(this, 4, atn::eff::NB_EMIT::FLAG_FADE_NEAR);
}

// 0x80154488
void CharaTask::UpdateAiHideSide() {
    if (!mRemote && (mAIData.mTarget != 0 || mAIData.mTargetGimmick != 0) && mHide &&
        (mHideFlags & GameScene::HideWall::FLAG_LOOK_OVER) != GameScene::HideWall::FLAG_LOOK_OVER &&
        (mHideFlags & (GameScene::HideWall::FLAG_START_EDGE |
                       GameScene::HideWall::FLAG_END_EDGE)) == (GameScene::HideWall::FLAG_START_EDGE |
                                                                GameScene::HideWall::FLAG_END_EDGE)) {
        atn::Vector3 direction;
        if (mAIData.mTargetGimmick != 0) {
            direction = mAIData.mTargetGimmick->GetCenterPosition() - mPosition;
        } else {
            direction = mAIData.mTarget->mPosition - mPosition;
        }
        direction.Normalize();
        atn::Vector3 side = mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        side.Normalize();
        if (atn::Abs(side.Dot(direction)) < (float)cos(M_PI / 12.0)) {
            if (side.Cross(direction).y > 0.0f) {
                mAIData.mPointMove.mHideSide = CharaPointMove::HIDE_SIDE_END;
            } else {
                mAIData.mPointMove.mHideSide = CharaPointMove::HIDE_SIDE_START;
            }
        }
    }
}

// 0x80154654
void CharaTask::SetAITable(int aiType, int aiNo) {
    mAiType = aiType;
    mAiNo = aiNo;
    mAITables[0] = FindAITable(aiType, aiNo);
    int number = sAITableNumbers[GetAiKind()];
    if (number > 0) {
        mAITables[2] = FindAITable(aiType, number);
    }
    mAITables[3] = FindAITable(aiType, 9501);
    mAITables[4] = FindAITable(aiType, 9601);
    UpdateAITable();
}

// 0x801546F4
void CharaTask::ResetStrategyAi(int strategyType, atn::Vector3 position, float length) {
    int kind = GetAiKind();
    if (kind != StrategyAi::AI_KIND_NUM && GameTask::instance_ != 0) {
        int idKind = GetIdNameType();
        int number = GetIdNameNumber();
        if (idKind == 1 && number / 10000 == 53) {
            return;
        }
        if (idKind == 0 && number / 10000 == 8) {
            return;
        }
        const StrategyAi* strategyAi = GameTask::instance_->GetStrategyAi();
        if (strategyAi != 0) {
            SetAITable(mAiType, strategyAi->mAiNumbers[kind]);
        }
    }
}

// 0x8015487C
int CharaTask::GetAiKind() const {
    int kind = StrategyAi::AI_KIND_SWORD;
    switch (mParam->mJob) {
        case CharaParam::JOB_ARCHER:
            if (mCharaId != db::CHARA_ID_LOTTA) {
                kind = StrategyAi::AI_KIND_ARCHER_SWORD;
            }
            break;
        case CharaParam::JOB_MAGIC:
            kind = StrategyAi::AI_KIND_ATTACK_MAGIC;
            if (mStatus.mSkillPacks.size() != 0) {
                if (mStatus.mSkillPacks[0].mSkillIds[0] > 0 &&
                    IsHealMagic(db::GetSkill(mStatus.mSkillPacks[0].mSkillIds[0]))) {
                    kind = StrategyAi::AI_KIND_ATTACK_HEAL_MAGIC;
                } else if (mStatus.mSkillPacks.size() >= 2 && mStatus.mSkillPacks[1].mSkillIds[0] > 0 &&
                           IsHealMagic(db::GetSkill(mStatus.mSkillPacks[1].mSkillIds[0]))) {
                    kind = StrategyAi::AI_KIND_ATTACK_HEAL_MAGIC;
                }
            }
            break;
        case CharaParam::JOB_HEAL:
            kind = StrategyAi::AI_KIND_HEAL_MAGIC;
            break;
    }
    return kind;
}

// 0x8015495C
void CharaTask::ClearAiAction(int clearGimmick, int endHide, int endGuard, int endChant) {
    mAIData.ClearAction(clearGimmick);
    if (endHide && GetHide()) {
        EndHide();
    }
    if (endGuard && GetGuard()) {
        SetGuard(0);
    }
    if (mAIData.mTarget != 0 && mAIData.mTarget->HasAttacker(this)) {
        mAIData.mTarget->RemoveAttacker(this);
    }
    if (endChant) {
        ClearChant();
    }
}

bool CharaTask::HasAiTarget() const {
    if (mType != TYPE_FRIEND || mAITables[1] == 0) {
        return false;
    }
    return (AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(this, 0) : 0) != 0;
}

// 0x80154C08
void CharaTask::UpdateAITable() {
    const db::AITable* previous = mAITable;
    mAITable = mAITables[0];
    if (mStatus.CheckCondition(CharaStatus::COND_HATE) && UsesAttractAi()) {
        mAITable = mAITables[2];
    }
    if (HasAiTarget()) {
        mAITable = mAITables[1];
    }
    if (!mStatus.IsJobFighter() && (mStatus.IsJobMagic() || mStatus.IsJobHeal() || mStatus.IsJobHealSecond()) &&
        mStatus.IsSilence()) {
        mAITable = mAITables[3];
    }
    if (mAIData.mTargetEffectTime > 0) {
        mAITable = mAITables[4];
        mAIData.mTargetEffectTime--;
    }
    if (mAITable != previous) {
        mAIData.ClearScriptData();
        mAIData.ClearAction(0);
        if (mAIData.mTarget != 0 && mAIData.mTarget->HasAttacker(this)) {
            mAIData.mTarget->RemoveAttacker(this);
        }
        if (mAITable != 0) {
            mAIData.mJob = mAITable->mJob;
            mAIData.mTargetType = mAITable->mTargetType;
        } else {
            mAIData.mJob = db::AITable::JOB_SWORD;
            mAIData.mTargetType = 0;
        }
        mStatus.SetPlayerSkills();
    }
}

// 0x80154E38
bool CharaTask::CanHitFriend(const CharaTask* other) const {
    if (other != 0 && this == other) {
        return false;
    }
    return Config::instance_->mFriendlyFire != 0 || mStatus.FindBuffSP(db::wp::SP_TYPE_FRIEND_HIT) != 0 ||
           mStatus.CheckCondition(CharaStatus::COND_FRIENDLY_FIRE);
}

// 0x80154EC4
void CharaTask::StartSwatTurn(const atn::Vector3& goal, int hidePointNo) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlSwatTurn(this, goal, hidePointNo));
}

// 0x801551AC
void CharaTask::StartCoverSlip() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCoverSlip(this));
}

// 0x80155494
void CharaTask::StartMountle(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMountle(this, direction, 1.0f));
}

// Inlined in CharaTask::ClimbOver and ClimbOverGuard, descriptive name.
void CharaTask::StartGuardMountle(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGuardMountle(this, direction));
}

// 0x80155790
void CharaTask::StartDive(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDive(this, direction));
}

// 0x80155A88
void CharaTask::StartBackStep(const atn::Vector3& goal, int adjustGoal) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlBackStep(this, goal, adjustGoal));
}

// 0x80155D70
bool CharaTask::IsEarlyDive() const {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_DIVE && mModel.GetMotionFrame(0) <= 30.0f) {
        return true;
    }
    return false;
}

// 0x80155DAC
void CharaTask::SetCrouch(int enable) {
    if (mRemote && mCrouch == enable) {
        return;
    }
    mCrouch = enable | mForceCrouch;
    if (mCrouch) {
        if (mCharaId == db::CHARA_ID_MP_ZANGURG) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_CROUCH), 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.0f);
            mModel.SetMotionFrame(0, 50.0f);
        } else if (mCharaId == db::CHARA_ID_MP_BERITH) {
            mModel.SetActiveSetNum(1);
            mModel.SetMotionWeight(0, 1.0f);
            mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_CROUCH), 0.0f, 0, 0, 0.1f, 1);
            mModel.SetMotionSpeed(0, 0.0f);
            mModel.SetMotionFrame(0, 34.0f);
        } else {
            if (ChangesArmsInHide()) {
                if (mArmsNo >= 0 || GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) == 1 ||
                    (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) == 2 && HasUsableArrow())) {
                    ChangeArms(1, 0, 0);
                    atn::SE::Play(sSoundNames[4], mPosition, 1.0f, 0, -1);
                }
            }
            if (mArmsNo >= 0) {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_CROUCH), 0.0f, 1, 0, 0.1f, 1);
                mModel.SetMotionSpeed(0, 1.0f);
            } else {
                mModel.SetActiveSetNum(1);
                mModel.SetMotionWeight(0, 1.0f);
                mModel.SetMotion(0, GetBaseMotions(BASE_MOTION_WAIT), 0.0f, 1, 0, 0.1f, 1);
                mModel.SetMotionSpeed(0, 1.0f);
            }
        }
        atn::EffectManager::instance_->GroupSetFlag(this, 4, atn::eff::NB_EMIT::FLAG_FADE_NEAR);
    } else {
        if (ChangesArmsInHide()) {
            if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE) >= 1) {
                RemoveArms(0);
            } else if (mArmsNo >= 0) {
                ChangeArms(0, 0, 0);
            }
        }
        atn::EffectManager::instance_->GroupClrFlag(this, 4, atn::eff::NB_EMIT::FLAG_FADE_NEAR);
    }
}

// 0x80156120
bool CharaTask::IsInFront(const CharaTask* other) const {
    bool result = false;
    if (other != 0) {
        atn::Vector3 direction = other->mPosition - mPosition;
        direction.y = 0.0f;
        direction.Normalize();
        if (direction.Dot(GetDirection()) > 0.70710677f) {
            result = true;
        }
    }
    return result;
}

// 0x801561E4
void CharaTask::StartAttackFront(const db::Skill* skill) {
    atn::Vector3 direction = GetDirection();
    StartAttackTo(skill, GetPosition() + direction, 0, 0.0f, 0, 0, 0);
}

// 0x801562A0
void CharaTask::StartAttackTo(const db::Skill* skill, const atn::Vector3& target, int jumpKind, float radius,
                              int forceJump, int byButton, const CharaTask* chara) {
    mIsMultiAttack = 0;
    mIsAttackNext = 0;
    mIsGuardCounter = 0;
    if (skill != 0) {
        SetSkill(skill);
    } else {
        SetSkill(db::GetSkill(db::SKILL_ID_MELEE));
    }
    atn::Vector3 direction;
    direction = target - mPosition;
    direction.y = 0.0f;
    float rest = direction.GetLength() - 0.9f * radius;
    if (direction.GetSquareLength() > 0.0001f) {
        direction.Normalize();
    } else {
        direction = GetDirection();
    }
    if (mMainArms != 0) {
        mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
    }
    if (forceJump == 0 &&
        (mHide || Config::Order()->GetPlayerConfig().mDashAttack == 0 || rest < mStatus.mBaseParam.mRange)) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAttack(this, direction));
    } else if (jumpKind > 0) {
        atn::Vector3 position = mPosition + mHideDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * 5.0f;
        position.y = mPosition.y;
        position = position - mPosition;
        switch (jumpKind) {
            case 1:
                if (chara != 0) {
                    position = chara->mPosition - mPosition;
                    position.y = 0.0f;
                }
                SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlJumpAttack(this, target, position));
                break;
            case 2:
                SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlJumpAttack2(this, target, position));
                break;
        }
    } else {
        // Is there a low wall in front that it can jump over?
        atn::Vector3 hit;
        atn::Vector3 start = mPosition;
        atn::Vector3 end = mPosition + direction * 20.0f;
        bool jump = false;
        start.y += 3.0f;
        end.y += 3.0f;
        if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&hit, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                  0)) {
            start.y += 8.0f;
            end.y += 8.0f;
            if (!atn::ColliList::GetInstance()->FindSegmentHitPosition(0, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                                       0) &&
                GameTask::instance_->GetCurrentScene()->IsNearLowWall(mPosition, direction, this)) {
                jump = true;
            }
        }
        if (jump) {
            atn::Vector3 position = hit;
            position.y = mPosition.y;
            position = position - mPosition;
            SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlJumpAttack(this, target, position));
        } else {
            SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDashAttack(this, target));
        }
    }
}

// 0x80157444
void CharaTask::StartAttackNext(const db::Skill* skill, const atn::Vector3& target, float distance) {
    mIsMultiAttack = 0;
    mIsAttackNext = 1;
    mIsGuardCounter = 0;
    if (skill != 0) {
        SetSkill(skill);
    } else {
        SetSkill(db::GetSkill(db::SKILL_ID_MELEE));
    }
    if (mMainArms != 0) {
        mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
    }
    atn::Vector3 direction = target - mPosition;
    direction.y = 0.0f;
    if (direction.GetSquareLength() > 0.0001f) {
        direction.Normalize();
    } else {
        direction = GetDirection();
    }
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAttackNext(this, direction));
}

// 0x8015783C
void CharaTask::StartMultiAttack(const db::Skill* skill, const atn::Vector3& target, float distance) {
    mIsMultiAttack = 1;
    mIsAttackNext = 0;
    mIsGuardCounter = 0;
    if (skill != 0) {
        SetSkill(skill);
    } else {
        SetSkill(db::GetSkill(db::SKILL_ID_MELEE));
    }
    if (mMainArms != 0) {
        mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
    }
    atn::Vector3 direction = target - mPosition;
    direction.y = 0.0f;
    if (direction.GetSquareLength() > 0.0001f) {
        direction.Normalize();
    } else {
        direction = GetDirection();
    }
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMultiAttack(this, direction));
}

// 0x80157C34
void CharaTask::StartSideWallAttack(const db::Skill* skill, const atn::Vector3& target, float distance) {
    mIsMultiAttack = 1;
    mIsAttackNext = 0;
    mIsGuardCounter = 0;
    if (skill != 0) {
        SetSkill(skill);
    } else {
        SetSkill(db::GetSkill(db::SKILL_ID_MELEE));
    }
    if (mMainArms != 0) {
        mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
    }
    atn::Vector3 direction = target - mPosition;
    direction.y = 0.0f;
    if (direction.GetSquareLength() > 0.0001f) {
        direction.Normalize();
    } else {
        direction = GetDirection();
    }
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlSideWallAttack(this, direction));
}

// 0x8015802C
void CharaTask::StartSwapAttack(const db::Skill* skill, CharaTask* target) {
    mIsMultiAttack = 0;
    mIsAttackNext = 0;
    mIsGuardCounter = 0;
    if (skill != 0) {
        SetSkill(skill);
    } else {
        SetSkill(db::GetSkill(db::SKILL_ID_MELEE));
    }
    if (mMainArms != 0) {
        mMainArms->VFunc04(atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 0, db::SKILL_ID_MELEE);
    }
    target->StartSwapped();
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlSwapAttack(this, target));
}

// 0x801588A0
void CharaTask::StartHighJumpAttack(const db::Skill* skill, const atn::Vector3& position) {
    if (skill != 0) {
        SetSkill(skill);
    }
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlHighJumpAttack(this, position, 0, 100.0f));
}

// 0x80158BB4
bool CharaTask::IsAttackEnd() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_ATTACK:
            case CTRL_SUB_ATTACK_NEXT:
            case CTRL_SUB_DASH_ATTACK:
            case CTRL_SUB_JUMP_ATTACK:
            case CTRL_SUB_SWAP_ATTACK:
            case CTRL_SUB_MULTI_ATTACK:
            case CTRL_SUB_GUARD_COUNTER:
            case CTRL_SUB_ATTACK_LAST_ONE:
                if (mModel.GetMotionNo(0) == MOTION_ID::CH_ATS08_00) {
                    return mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 3.0f;
                }
                return mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0);
            case CTRL_SUB_WALL_SLASH:
                return mModel.GetMotionFrame(0) >= mModel.GetMotionEndFrame(0) - 6.0f;
        }
    }
    return true;
}

// Removed by the linker. Reconstructed from the weak ControlBase::GetHitEndFrame at 0x80158C9C, which the compiler puts
// after its first user, and from the member pointer at 0x8077B1E8, a test of mControl in front of that of 0x80158CA4.
// Modelled on 0x80158CA4; the name and body are not proven.
float CharaTask::GetControlHitEndFrame() {
    if (mControl) {
        return mControl->GetHitEndFrame();
    }
    return 0.0f;
}

// 0x80158CA4
int CharaTask::IsHitFrame() {
    if (mControl) {
        return mControl->IsHitFrame();
    }
    return 0;
}

// 0x80158D60
int CharaTask::IsAttackingFrame() const {
    if (mControl) {
        return mControl->IsAttackingFrame();
    }
    return 0;
}

// 0x80158E1C
atn::Vector3 CharaTask::GetControlDirection() {
    if (mControl) {
        return mControl->GetDirection();
    }
    return atn::Vector3(0.0f, 0.0f, 1.0f);
}

// 0x80158EF0
void CharaTask::StartAttackSetup(int time) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAttackSetup(this, time));
}

// 0x801591E8
void CharaTask::StartWallUp(const atn::Vector3& direction) {
    atn::ColliResult entry;
    atn::Vector3 start(mPosition.x, mPosition.y + 18.0f, mPosition.z);
    atn::Vector3 end = start + direction * mColliSphere.mRadius * 2.0f;
    if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, start, end,
                                                      atn::ColliAttribute::FLAG_PASS_PLAYER |
                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        StartWallUp(entry.mContact, -entry.mNormal);
    }
}

// Inlined in 0x801591E8, 0x80172EFC and 0x8017380C, descriptive name.
void CharaTask::StartWallUp(const atn::Vector3& position, const atn::Vector3& direction) {
    mWallRunCount = 0;
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlWallUp(this, position, direction));
}

// 0x801595BC
void CharaTask::StartCaught(atn::Matrix3x4* node, int releaseSwingCount, int motionNo, int releaseMotionNo) {
    SetProgramControl(
        new (MEMORY_TAG_0, "", "", 0) chr::ControlCaught(this, node, releaseSwingCount, motionNo, releaseMotionNo));
}

// 0x801598B4
void CharaTask::StartChaseCaught(CharaTask* chaser, int releaseSwingCount, int time) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlChaseCaught(this, chaser, releaseSwingCount, time));
}

// 0x80159BA4
void CharaTask::StartChaseCatch(CharaTask* caughtChara) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlChaseCatch(this, caughtChara));
}

// 0x80159E9C
void CharaTask::StartChaseAssist() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlChaseAssist(this));
}

// 0x8015A184
void CharaTask::StartChaseFollow() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlChaseFollow(this));
}

// 0x8015A46C
void CharaTask::StartKnockdownDirection(const atn::Vector3& direction) {
    ClearAiAction(0, 1, 1, 1);
    SetControlMode(mPrevCtrlMode);
    mAttachMatrix = 0;
    if (mType == TYPE_PLAYER && IsDead()) {
        SetDead();
    }
    StartKnockdown(direction, -1, 0);
}

// 0x8015AC48
void CharaTask::StartRelease(int motionNo) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlRelease(this, motionNo));
}

// 0x8015AF40
void CharaTask::StartMatHold(atn::Matrix3x4* node) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMatHold(this, node));
}

// 0x8015B238
void CharaTask::StartMatHoldRelease() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMatHoldRelease(this));
}

// 0x8015B520
void CharaTask::StartMatHoldDamage() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlMatHoldDamage(this));
}

// 0x8015B808
void CharaTask::StartThrown(const atn::Vector3& target, int time) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrown(this, target, time));
}

// 0x8015BAF0
void CharaTask::StartThrownAway(atn::Matrix3x4* matrix, int time) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrownAway(this, matrix, time));
}

// 0x8015BDD8
void CharaTask::StartThrownAvoid(atn::Matrix3x4* node, const atn::Vector3& velocity) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrownAvoid(this, node, velocity));
}

// 0x8015C0C0
void CharaTask::StartThreadCatch(CharaTask* enemy, int playSound) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThreadCatch(this, enemy, playSound));
}

// 0x8015C3A8
void CharaTask::StartThreadDead(CharaTask* enemy) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThreadDead(this, enemy));
}

// 0x8015C6A0
void CharaTask::StartThreadRelease() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThreadRelease(this));
}

// 0x8015C988
void CharaTask::StartAbsorbedHP(CharaTask* enemy, const db::Skill* skill) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAbsorbedHP(this, enemy, skill));
}

// 0x8015CC70
void CharaTask::StartCliffhangZanGurg(const atn::Vector3 start, const atn::Vector3 end,
                                      const atn::Vector3 endDirection) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCliffhangZanGurg(this, start, end, endDirection));
}

// 0x8015CF98
void CharaTask::StartEndCliffhangZanGurg(const atn::Vector3 center) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlEndCliffhangZanGurg(this, center));
}

// 0x8015D2A0
void CharaTask::StartStickZanGurgStand(const atn::Vector3 position, const atn::Vector3 direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlStickZanGurgStand(this, position, direction));
}

// 0x8015D5B0
void CharaTask::StartStickZanGurgCliff(const atn::Vector3 position, const atn::Vector3 direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlStickZanGurgCliff(this, position, direction));
}

// 0x8015D8C0
void CharaTask::StartControlGuard(const atn::Vector3& direction, CharaTask* attacker, float speed) {
    if (mCharaId != db::CHARA_ID_MP_BERITH) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGuard(this, direction, attacker, speed));
    }
}

// 0x8015DBC8
void CharaTask::StartGuarded(int noPush) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGuarded(this, noPush));
}

// 0x8015DEC0
void CharaTask::StartGuardCounter(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGuardCounter(this, direction));
}

// 0x8015E1B8
void CharaTask::StartAvoid(const atn::Vector3& direction) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAvoid(this, direction));
}

// 0x8015E4B0
void CharaTask::StartDamageReaction(const atn::Vector3& direction, int motionNo) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDamage(this, direction, motionNo));
    mSkill = 0;
}

// 0x8015E7A0
void CharaTask::StartKnockdown(const atn::Vector3& direction, int motionNo, int hitGimmick) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlKnockdown(this, direction, motionNo, hitGimmick));
    mSkill = 0;
    if (mAttractHate && GameTask::instance_ != 0) {
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_GATHERING_DOWN);
    }
    EndAttractHate(1);
    if (mCannonball != 0) {
        ReleaseCannonball();
    }
}

// 0x8015EB2C
int CharaTask::IsControlEnd() const {
    if (mCtrlMode != CONTROL_MODE_PROGRAM) {
        return 1;
    }
    if (mRemote) {
        if (mInactive) {
            return 1;
        }
        return mModel.IsMotionEnd(0);
    }
    chr::ControlBase* control = mControl.get();
    if (control != 0) {
        if (mCtrlModeSub == CTRL_SUB_STICK_SWORD_SP) {
            return static_cast<chr::ControlStickSwordSp*>(control)->IsEnd();
        }
        if (mCtrlModeSub == CTRL_SUB_KNOCKDOWN) {
            return static_cast<chr::ControlKnockdown*>(control)->IsEnd();
        }
        if (mCtrlModeSub == CTRL_SUB_FALL_DEAD) {
            return static_cast<chr::ControlFallDead*>(control)->IsEnd();
        }
        if (mCtrlModeSub == CTRL_SUB_DAMAGE_LAST_ONE) {
            return static_cast<chr::ControlDamageLastOne*>(control)->IsEnd();
        }
    }
    if (mVelocity.y > -0.01f) {
        return mModel.IsMotionEnd(0);
    }
    return 0;
}

// 0x8015ECC4
void CharaTask::StartGetUp() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGetUp(this));
}

// 0x8015EFAC
void CharaTask::StartRevival(int time) {
    if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM002 ||
        mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM002_01) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlRevivalSkelton(this, 60));
    } else {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlRevival(this, time));
    }
}

// 0x8015F568
void CharaTask::StartChantControl(const atn::Vector3& position, CharaTask* target, const db::Skill* skill) {
    if (mMainArms == 0) {
        return;
    }
    if (mHide) {
        int side = FindHideSide();
        atn::Vector3 newPosition = mPosition;
        if (side == CharaPointMove::HIDE_SIDE_START) {
            newPosition.x += -5.0f * cosf(mRotation.y);
            newPosition.z += 5.0f * sinf(mRotation.y);
        } else if (side == CharaPointMove::HIDE_SIDE_END) {
            newPosition.x += 5.0f * cosf(mRotation.y);
            newPosition.z += -5.0f * sinf(mRotation.y);
        } else {
            newPosition += -1.5f * GetDirection();
        }
        newPosition += atn::Vector3(0.0f, 1.0f, 0.0f).Cross(mHideDirection) * 2.0f;
        atn::Vector3 start = mPosition;
        atn::Vector3 end;
        end = newPosition;
        start.y += 5.0f;
        end.y += 5.0f;
        if (!IsWall(start, end)) {
            mPosition = newPosition;
        }
        EndHide();
    }
    if (skill == 0) {
        return;
    }
    AiTarget* aiTarget = AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(this, skill) : 0;
    if (aiTarget != 0 && aiTarget->mType == AiTarget::TYPE_CHARA && aiTarget->mChara != 0) {
        if (!aiTarget->mChara->IsUntargetable() && aiTarget->mChara->IsLiving() &&
            !mStatus.CheckCondition(CharaStatus::COND_SHADE) && !mStatus.CheckCondition(CharaStatus::COND_CHARM)) {
            target = aiTarget->mChara;
        } else if (aiTarget->mChara == this) {
            target = aiTarget->mChara;
        } else if (mAIData.mTarget != 0) {
            target = mAIData.mTarget;
        }
    }
    if (IsFriendSteered(this)) {
        // Only the test is left in the game.
    }
    mChantFrame = 0.0f;
    SetSkill(skill);
    mChantTime = skill->mCastTime;
    if (GetType() == TYPE_ENEMY && mBoss != 1 && mIsFirstMagic && skill != 0 &&
        (IsHealMagic(skill) || IsSupportMagic(skill))) {
        mChantTime = 30.0f;
    }
    if (TacView::instance_ != 0 && TacView::instance_->HasCommand(this, mSkill, 0)) {
        if ((mSkill->mFlags & db::Skill::FLAG_USE_TENSION) != db::Skill::FLAG_USE_TENSION) {
            mChantTime = 90.0f;
        }
        TacView::instance_->NotifySkillStart(this, mSkill);
    }
    mProgramAction.mStart = mPosition;
    mSkillTarget = target;
    mProgramAction.mTarget = position;
    mProgramAction.mRadius = mSkill->mEffect.mRadius;
    if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
        mSkillTarget = this;
        mProgramAction.mTarget = mPosition;
    }
    if (mChantTime <= 0.0f) {
        mPrevSkill = mSkill;
        StartMagic(0, 1.0f);
    } else {
        SetProgramControl(
            new (MEMORY_TAG_0, "", "", 0)
                chr::ControlChant(this, mSkillTarget, mProgramAction.mTarget, mProgramAction.mRadius, (int)mChantTime));
    }
}

// 0x80160170
void CharaTask::ChangeChantSkill(const db::Skill* skill, CharaTask* target) {
    if (!IsChanting()) {
        return;
    }
    if (IsFriendSteered(this)) {
        AiTarget* aiTarget = AIManager::instance_ != 0 ? AIManager::instance_->FindTarget(this, skill) : 0;
        // Nothing uses the result; the game still makes both tests.
        bool heal = false;
        if (db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_YURIS && aiTarget != 0) {
            heal = true;
        }
    }
    SetSkill(skill);
    mChantTime = skill->mCastTime;
    mProgramAction.mRadius = skill->mEffect.mRadius;
    if (IsAttackMagic(skill)) {
        mSkillTarget = 0;
    } else {
        mSkillTarget = target;
    }
    if (mSkill->mLaunchKind == db::SkillBase::LAUNCH_OWNER) {
        mSkillTarget = this;
        mProgramAction.mTarget = mPosition;
    }
    chr::ControlChant* control = static_cast<chr::ControlChant*>(mControl.get());
    control->SetTime((int)mChantTime);
    control->SetTarget(mSkillTarget);
}

// 0x80160324
bool CharaTask::IsChanting() const {
    return mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHANT;
}

// 0x8016034C
void CharaTask::ResetToDropDown() {
    ClearChant();
    StartDropDown(atn::constant::VEC3_ZERO);
}

// 0x801603CC
void CharaTask::StartMagic(int atPosition, float explodeScale) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0)
                          chr::ControlMagic(this, mSkillTarget, mProgramAction.mTarget, atPosition, explodeScale));
}

// 0x801606DC
void CharaTask::StartAppear(const atn::Vector3& position, const atn::Vector3& offset) {
    if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM002 ||
        mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM002_01) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAppearSkelton(this, position));
    } else if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM315) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAppearCoffin(this, position));
    } else if (mModel.GetMotion(MOTION_ID::CH_APA00A) != 0) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAppear(this, position, offset));
    }
}

// 0x80160F54
void CharaTask::StartAppearEnd(int motionNo, float frame) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAppearEnd(this, motionNo, frame));
}

// 0x8016125C
void CharaTask::StartUseSkill(const SkillPack* pack, CharaTask* target, int motionNo, const char* node, float frame) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlUseSkill(this, db::GetSkill(pack->mSkillIds[0]), target,
        motionNo, node, frame));
}

// 0x80161570
void CharaTask::StartOneMotion(int motion, int loop, int time, float startFrame, float endFrame) {
    SetProgramControl(
        new (MEMORY_TAG_0, "", "", 0) chr::ControlOneMotion(this, motion, loop, time, startFrame, endFrame));
}

// 0x80161880
void CharaTask::StartOneMotionTarget(int motionNo, const atn::Matrix3x4* target, int loop) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlOneMotionTarget(this, motionNo, target, loop));
}

// 0x80161B70
void CharaTask::StartOneMotionTransition(int motion, const atn::Vector3& offset) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlOneMotionTransition(this, motion, offset));
}

// 0x80161E58
void CharaTask::StartDuckUnderA() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDuckUnderA(this));
}

// 0x80162140
void CharaTask::StartDuckUnderB(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDuckUnderB(this, start, end));
}

// 0x80162428
void CharaTask::StartDuckJoist(const atn::Vector3& rotation) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDuckJoist(this, rotation));
}

// 0x80162720
void CharaTask::StartAlleyWay(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAlleyWay(this, start, end));
}

// 0x80162A08
void CharaTask::StartLadder(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlLadder(this, start, end));
}

// 0x80162CF0
void CharaTask::StartConstrict(const atn::Vector3& start, const atn::Vector3& end, float speed) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlConstrict(this, start, end, speed));
}

// 0x80162FE8
void CharaTask::StartBumpHead(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlBumpHead(this, start, end));
}

// 0x801632D0
void CharaTask::StartStepOn(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlStepOn(this, start, end));
}

// 0x801635B8
void CharaTask::StartThroughRope(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThroughRope(this, start, end));
}

// 0x801638A0
void CharaTask::StartCrawling(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCrawling(this, start, end));
}

// 0x80163B88
void CharaTask::StartDiveIntoWater(const atn::Vector3& start, const atn::Vector3& end) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDiveIntoWater(this, start, end));
}

// 0x80163E70
void CharaTask::StartRideBeast(CharaTask* beast) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlRideBeast(this, beast));
}

// 0x80164168
void CharaTask::StartBoundShade(int time, int skillId) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlBoundShade(this, time, skillId, 15));
}

// 0x80164454
void CharaTask::ExplodeSkill(int skillId, CharaTask* attacker, CharaTask* target, unsigned int flags) {
    BattleTask* battle = BattleTask::Order();
    if (battle != 0) {
        const db::Skill* skill = skillId > 0 ? db::GetSkill(skillId) : 0;
        BattleTask::Order()->ApplySkillHit(attacker, target, skill, battle->GetHitId(), 0, 30);
    }
}

// 0x801644D4
void CharaTask::StartJumpAt(const atn::Vector3 position, CharaTask* target) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlJumpAt(this, position, target));
}

// 0x801647BC
void CharaTask::StartAttractHateCharge() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAttractHateCharge(this));
    if (GameTask::instance_ != 0) {
        if (!GameTask::instance_->GetGlobalFlag(TUTORIAL_GATHERING_CHANT_SPEED)) {
            GameTask::instance_->SetGlobalFlag(TUTORIAL_GATHERING_CHANT_SPEED, 1, 0);
        } else if (!GameTask::instance_->GetGlobalFlag(TUTORIAL_GATHERING_ATTACK_HEAL)) {
            GameTask::instance_->SetGlobalFlag(TUTORIAL_GATHERING_ATTACK_HEAL, 1, 0);
        }
    }
}

// 0x80164B00
void CharaTask::StartAttractHate(const AttractHateParam& param) {
    mAttractHateParam = param;
    mAttractHateParam.mStartTime = GameTask::instance_ != 0 ? GameTask::instance_->mPlayTime : 0;
    mAttractHate = 1;
    mAttractHateCharging = 0;
    BattleTask::instance_->PlayAttractHateEfp(this, &mModel);
    mStatus.mUnk20 = mAttractHateParam.mUnk00;
    mStatus.mUnk24 = mAttractHateParam.mUnk00;
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->ClearIgnoreLongRate(0, this);
    }
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsBattle() &&
        GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_LOTTA_HATE) == 1) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        for (; player != 0; player = player->GetNext()) {
            if (player->IsLiving() && !player->IsUntargetable()) {
                int type = db::GetPlayerTypeFromCharaId(player->mCharaId);
                if (type == db::PLAYER_TYPE_LOTTA || type == db::PLAYER_TYPE_LOTTA_DG019) {
                    BattleCharaTask::NextActionCommand command(
                        BattleCharaTask::NextActionCommand::COMMAND_FOLLOW_PLAYER);
                    command.mTime = 90;
                    player->SetNextAction(command);
                }
            }
        }
    }
}

// 0x80164D24
void CharaTask::UpdateAttractHate() {
    if (!mAttractHate) {
        return;
    }
    float step = atn::RenderConfig::instance_->GetFrameStep();
    if (mAttractHateParam.mAttackedDelay > 0.0f) {
        mAttractHateParam.mAttackedDelay -= step;
        if (mAttractHateParam.mAttackedDelay <= 0.0f) {
            mAttackedMax = Config::instance_->GetPlayerConfig().mHateAttackedNum;
        }
    }
    if (mAttractHateParam.mKeepTime > 0.0f) {
        mAttractHateParam.mKeepTime -= step;
        return;
    }
    if (mAttractHateParam.mDecayTime > 0.0f) {
        mAttractHateParam.mDecayTime -= step;
    }
    if (mAttractHateParam.mDecayTime <= 0.0f && Config::instance_->mAttractHate.mTimeReset != 0) {
        mStatus.mUnk20 = 0.0f;
        EndAttractHate(1);
    }
}

// 0x80164DCC
void CharaTask::EndAttractHate(int playEffect) {
    if (!mAttractHate && !(mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTRACT_HATE)) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_ATTRACT_HATE) {
        ResetControl(0, 0, 0);
    }
    mAttractHate = 0;
    mAttractHateCharging = 0;
    mStatus.mUnk20 = 0.0f;
    mStatus.mUnk24 = 0.0f;
    mStatus.mExplosion = 0.0f;
    mAttractHateParam.mUnk00 = 0.0f;
    mAttractHateParam.mKeepTime = 0.0f;
    mAttractHateParam.mDecayTime = 0.0f;
    mAttractHateParam.mAttackedDelay = 0.0f;
    mAttackedMax = 1;
    BattleTask::instance_->StopAttractHateEfp(this);
    BattleTask::instance_->StopAttractHateStartEfp(this);
    if (playEffect) {
        BattleTask::instance_->PlayAttractHateEndEfp(this, &mModel);
        atn::SE::Play(sSoundNames[2], mPosition, 1.0f, 0, -1);
    }
    BattleTask::instance_->StopExplosionLevelEfp(this);
}

// 0x80164EF4
int CharaTask::GetAttractHateTime() const {
    if (mAttractHate) {
        const HateParam* param = GetHateParam(Config::instance_->mAttractHate.mParamIndex);
        return param->mDecayFrame - (int)mAttractHateParam.mDecayTime;
    }
    return 0;
}

// 0x80164F54
void CharaTask::StartDetect(int time) {
    if (!mNoDetect &&
        ((mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_DETECT) || mCtrlMode == CONTROL_MODE_AI) &&
        mModel.GetMotionNo(0) != MOTION_ID::CH_DMA16) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDetect(this, time));
    }
}

// 0x80165284
void CharaTask::ReactToAttractHate(CharaTask* chara) {
    bool canReact = false;
    bool isAttracted = false;
    if (mCtrlMode == CONTROL_MODE_AI) {
        canReact = true;
    } else if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_GUARDED:
                break;
            case CTRL_SUB_DIVE:
            case CTRL_SUB_ATTACK:
            case CTRL_SUB_ATTACK_SETUP:
            case CTRL_SUB_GUARD:
            case CTRL_SUB_DAMAGE:
            case CTRL_SUB_MAGIC_END:
            case CTRL_SUB_DETECT:
            case CTRL_SUB_OTTOTTO:
            case CTRL_SUB_SHOOT:
            case CTRL_SUB_SLIP:
                canReact = true;
                break;
        }
    }
    if (mBoss == 1 || (mCharaFlags & CHARA_FLAG_NO_ATTRACT_HATE) == CHARA_FLAG_NO_ATTRACT_HATE || mInWater) {
        canReact = false;
    }
    if (mAttractReactWait > 0) {
        canReact = false;
    }
    if (canReact && chara != 0) {
        isAttracted = chara->mAttractHate;
        if (mModel.GetMotion(MOTION_ID::CH_DMA16) == 0) {
            isAttracted = false;
        }
        if (mAIData.mAreaID > 0 && chara->mAIData.mAreaID > 0 && mAIData.mAreaID != chara->mAIData.mAreaID) {
            isAttracted = false;
        }
    }
    if (canReact && isAttracted) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDetectHateAtt(this));
    }
}

// 0x801656A4
void CharaTask::StartLookAround(int time) {
    if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM206) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlLookAroundEgg(this, 90));
    } else {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlLookAround(this, time));
    }
}

// 0x80165C5C
void CharaTask::StartShoot(int skillId, const atn::Vector3& position, const atn::Vector3& direction) {
    if (skillId >= 0) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlShoot(this, skillId, position, direction));
    }
}

// 0x80165F54
void CharaTask::StartClimbDeck(const atn::Vector3& rotation) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlClimbDeck(this, rotation));
}

// 0x8016624C
void CharaTask::StartStone(int noTimer) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnStone(this, noTimer));
}

// 0x80166544
void CharaTask::EndStone() {
    if (mActionMode == ACTION_MODE_STONE) {
        mActionMode = ACTION_MODE_NORMAL;
        SetControlMode(mPrevCtrlMode);
    }
    mStatus.ClearCondition(CharaStatus::COND_STONE);
    mStoneTime = -1;
}

// 0x80166760
void CharaTask::StartStoneTimer() {
    mStoneTime = mStoneTimeMax;
}

// 0x8016676C
void CharaTask::StartParalyzed() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnParalyzed(this));
}

// 0x80166A54
void CharaTask::StartRestoreParalyzed() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnRestoreParalyzed(this));
}

// 0x80166D3C
void CharaTask::StartShade(int team) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnBetray(this, team, 0));
}

// 0x80167038
void CharaTask::EndShade() {
    mStatus.ClearCondition(CharaStatus::COND_SHADE);
    BattleTask::instance_->StopBetrayEfp(&mModel);
    if (mType != TYPE_ENEMY) {
        SetTeam(0);
    } else {
        SetTeam(1);
    }
    ClearAiAction(0, 1, 1, 1);
    mAIData.mTarget = 0;
    if (mType == TYPE_PLAYER) {
        mCtrlMode = CONTROL_MODE_PLAYER;
        mPrevCtrlMode = CONTROL_MODE_PLAYER;
    }
    atn::SE::Play("SE_BTCOM_076", mPosition, 1.0f, 0, -1);
}

// 0x80167344
void CharaTask::StartCharm(int team) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnBetray(this, team, 1));
}

// 0x80167640
void CharaTask::EndCharm() {
    mStatus.ClearCondition(CharaStatus::COND_CHARM);
    BattleTask::instance_->StopBetrayEfp2(&mModel);
    if (mType != TYPE_ENEMY) {
        SetTeam(0);
    } else {
        SetTeam(1);
    }
    ClearAiAction(0, 1, 1, 1);
    mAIData.mTarget = 0;
    if (mType == TYPE_PLAYER) {
        mCtrlMode = CONTROL_MODE_PLAYER;
        mPrevCtrlMode = CONTROL_MODE_PLAYER;
    }
    atn::SE::Play("SE_BTCOM_076", mPosition, 1.0f, 0, -1);
}

// 0x8016794C
void CharaTask::StartSleep() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnSleep(this));
}

// 0x80167C34
void CharaTask::StartRestoreSleep() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnRestoreSleep(this));
}

// 0x80167F1C
void CharaTask::StartPoison() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayPoisonEfp(&mModel, &mModel);
    }
    if (mType == TYPE_PLAYER) {
        mScreenColored = 1;
        atn::RenderConfig::ColorMatrix param = atn::RenderConfig::instance_->GetColorMatrix();
        mSavedColorMatrixEnabled = param.mEnabled;
        param.mEnabled = 1;
        param.mMonoEnable = 1;
        param.mMonoRate = 0.0f;
        atn::RenderConfig::instance_->SetColorMatrix(param);
    }
}

// 0x80168048
void CharaTask::EndPoison() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopPoisonEfp(&mModel);
    }
    if (mScreenColored && mType == TYPE_PLAYER) {
        mScreenColored = 0;
        atn::RenderConfig::ColorMatrix param = atn::RenderConfig::instance_->GetColorMatrix();
        param.mEnabled = mSavedColorMatrixEnabled;
        param.mMonoEnable = 0;
        param.mMonoRate = 0.0f;
        atn::RenderConfig::instance_->SetColorMatrix(param);
    }
}

// 0x80168170
void CharaTask::StartWeakPoison() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayWeakPoisonEfp(&mModel, &mModel);
    }
}

// 0x80168190
void CharaTask::EndWeakPoison() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopWeakPoisonEfp(&mModel);
    }
}

// 0x801681B0
void CharaTask::StartPiyo(const atn::Vector3& direction, int time, int isLong) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnPiyo(this, direction, time, isLong));
}

// 0x801684A0
void CharaTask::StartRestorePiyo() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnRestorePiyo(this));
}

// 0x80168788
void CharaTask::StartBetobeto() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayBetoEfp(&mModel, &mModel);
        BattleTask::instance_->AddBetoModel(this);
    }
}

// 0x801687D8
void CharaTask::EndBetobeto() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopBetoEfp(&mModel);
        BattleTask::instance_->RemoveBetoModel(this);
    }
}

// 0x80168824
void CharaTask::StartPsycho(int isLong) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnPsycho(this, isLong));
}

// 0x80168B1C
void CharaTask::StartRestorePsycho() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCdnRestorePsycho(this));
}

// 0x80168E04
void CharaTask::StartSilence() {
    BattleTask* battle = BattleTask::instance_;
    if (battle != 0) {
        battle->PlaySilenceEfp(&mModel, &mModel, GetConditionEffScale());
    }
}

// 0x80168E60
void CharaTask::EndSilence() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopSilenceEfp(&mModel);
    }
}

// 0x80168E80
void CharaTask::StartConfusion() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->PlayPiyoEfp(&mModel, &mModel);
    }
}

// 0x80168EA0
void CharaTask::EndConfusion() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopPiyoEfp(&mModel);
    }
}

// 0x80168EC0
void CharaTask::StartGuardBreak() {
    BattleTask* battle = BattleTask::instance_;
    if (battle != 0) {
        atn::Vector3 offset = GetConditionEffOffset();
        battle->PlayGuardBreakEfp(&mModel, &mModel, offset, GetConditionEffScale());
    }
}

// 0x80168F3C
void CharaTask::EndGuardBreak() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopGuardBreakEfp(&mModel);
    }
}

// 0x80168F5C
void CharaTask::StartLevelDown() {
    mStatus.CalcNakedParam();
    mStatus.CalcBaseParam();
}

// 0x80168F94
void CharaTask::EndLevelDown() {
    mStatus.CalcNakedParam();
    mStatus.CalcBaseParam();
}

// 0x80168FCC
void CharaTask::StartBombDead() {
    atn::Vector3 direction(0.0f, 0.0f, -0.001f);
    direction.Transform(atn::RotMatrixY(mRotation.y));
    SetDead();
    StartKnockdown(direction, -1, 0);
}

// 0x8016939C
void CharaTask::StartCliffhang(int pointId, float angle, int flags) {
    ClearChant();
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCliffhang(this, pointId, flags, angle));
}

// 0x801696E0
void CharaTask::EndCliffhang() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CLIFFHANG) {
        SetControlMode(mPrevCtrlMode);
    }
}

// 0x801698E4
void CharaTask::StartFallDead(const atn::Vector3& rotation) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlFallDead(this, rotation));
    mIsRevivable = 0;
    if (mType == TYPE_ENEMY && !CheckFlag(CHARA_FLAG_SURVIVE_WATER)) {
        static_cast<BattleCharaTask*>(this)->NotifyDefeat();
    }
}

// 0x80169C0C
void CharaTask::StartDropDown(const atn::Vector3& velocity) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDropDown(this, velocity));
}

// 0x80169F04
void CharaTask::StartCoffinOpening(const atn::Vector3& position, float angle) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGmkCoffinOpening(this, position, angle));
}

// 0x8016A20C
void CharaTask::StartCoffinOpen(const atn::Vector3& position, float angle, int hasEnemy) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGmkCoffinOpen(this, position, angle, hasEnemy));
}

// 0x8016A504
void CharaTask::StartCoffinGetUp(const atn::Vector3& position, const atn::Vector3& rotation) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGmkCoffinGetUp(this, position, rotation));
}

// 0x8016A7EC
bool CharaTask::IsCoffinGetUpEnd() const {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_COFFIN_GET_UP) {
        return false;
    }
    return true;
}

// 0x8016A814
void CharaTask::StartTrapBat(float damage) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGmkTrapBat(this, damage));
}

// 0x8016AB0C
void CharaTask::StartBreakArmor(GimmickCommon* gimmick, Np131LivingArmor* armor) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlGmkBreakArmor(this, gimmick, armor));
}

// 0x8016ADF4
bool CharaTask::CanSwap(const CharaTask* other) const {
    if (IsNpc() || IsSameSideType(other->mType)) {
        return false;
    }
    if (MP::Manager2::instance_ != 0) {
        return false;
    }
    if (mModel.GetMotion(MOTION_ID::CH_ASA08) == 0) {
        return false;
    }
    if (mHide) {
        return false;
    }
    if (IsDead()) {
        return false;
    }
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_SWAP)) {
        return false;
    }
    if (mBoss == 1) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub != CTRL_SUB_GUARD && mCtrlModeSub != CTRL_SUB_GUARDED &&
        mCtrlModeSub != CTRL_SUB_DAMAGE && mCtrlModeSub != CTRL_SUB_ATTACK) {
        return false;
    }
    atn::Vector3 direction = other->mPosition - mPosition;
    if (fabsf(direction.y) > 3.0f) {
        return false;
    }
    return !(direction.Dot(GetDirection()) < 0.5f);
}

// The character in front of owner that can change places with it. Inlined in CharaTask::SwapWithFrontChara,
// the name is descriptive.
static CharaTask* FindSwapTarget(const CharaTask* owner, const atn::Vector3& direction) {
    atn::ColliResult entry;
    atn::Vector3 start = owner->GetPosition();
    start.y += 5.0f;
    atn::Vector3 end = start + direction * 20.0f;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliAttribute::FLAG_PASS_PLAYER,
                                                  &owner->mColliCapsule, 0) && entry.mOwner != 0 &&
        (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
        CharaTask* chara = static_cast<CharaTask*>(entry.mOwner->GetOwner());
        if (chara->CanSwap(owner)) {
            return chara;
        }
    }
    return 0;
}

// 0x8016AFE8
bool CharaTask::SwapWithFrontChara(const atn::Vector3& direction) {
    CharaTask* chara = FindSwapTarget(this, direction);
    if (chara == 0) {
        return false;
    }
    chara->StartSwapped();
    mLookTarget = chara;
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlSwapPos(this, direction));
    return true;
}

// The other character of a change of places. Inlined in CharaTask::StartSwapAttack and
// SwapWithFrontChara, descriptive name.
void CharaTask::StartSwapped() {
    StartOneMotion(MOTION_ID::CH_ASA08, 0, 0, -1.0f, -1.0f);
    ClearAiAction(0, 1, 1, 1);
    mActionMode = ACTION_MODE_NORMAL;
}

// 0x8016B8D4
void CharaTask::StartPushedDown(const atn::Vector3& direction, int endFallEarly, int heavy, int playVoice) {
    SetProgramControl(
        new (MEMORY_TAG_0, "", "", 0) chr::ControlPushedDown(this, direction, endFallEarly, heavy, playVoice));
}

// Inlined in CharaTask::MoveWithTurn, descriptive name.
void CharaTask::AddPush(const atn::Vector3& direction, CharaTask* other) {
    if (mCtrlMode != CONTROL_MODE_PROGRAM || mCtrlModeSub == CTRL_SUB_CHASE_FOLLOW) {
        mPushCount += 2;
        if (mPushCount > 6) {
            SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlPushedAvoid(this, direction, other));
        }
    }
}

// 0x8016BBCC
void CharaTask::StartOttotto(const atn::Vector3& direction, int time, int motionNo) {
    if (mModel.GetMotion(MOTION_ID::CH_IMA08_01) != 0 && mCarriedChara == 0) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlOttotto(this, direction, time, motionNo));
    }
}

// Inlined in CharaTask::ClimbOverGuard, descriptive name.
void CharaTask::StartStool() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlStool(this));
}

// 0x8016BEDC
void CharaTask::StartThrustControl(CharaTask* enemy, atn::Vector3 offset) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrust(this, enemy, offset, 1));
}

// Removed by the linker. Reconstructed from the three member pointers at 0x8077BF74 (the tests of mControl of one more
// SetProgramControl between 0x8016BEDC and 0x8016C1E0) and from the last parameter of ControlThrust, which the only
// other caller always sets; the name and body are not proven.
void CharaTask::StartSingleThrust(CharaTask* enemy, atn::Vector3 offset) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrust(this, enemy, offset, 0));
}

// 0x8016C1E0
void CharaTask::StartThrustForCrab(CharaTask* enemy) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrustForCrab(this, enemy));
}

// 0x8016C4D8
void CharaTask::StartThrustForKraken(Em302Kraken* kraken, const atn::Vector3 position) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlThrustForKraken(this, kraken, position));
}

// 0x8016C7D8
void CharaTask::StartStickByQuark(CharaTask* enemy) {
    SetProgramControl(
        new (MEMORY_TAG_0, "", "", 0) chr::ControlStickByQuark(this, static_cast<EnemyQuarkStand*>(enemy)));
}

// 0x8016CAD0
void CharaTask::StartAbsorbed() {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlAbsorbed(this));
}

// 0x8016CDB8
void CharaTask::StartStaggerControl(int time, int kind) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlStagger(this, time, kind));
}

// 0x8016D0A0
void CharaTask::StartSlip(int inPlace) {
    ReleaseCannonball();
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlSlip(this, inPlace));
}

// 0x8016D3F8
bool CharaTask::IsSlipping() const {
    return mCtrlMode == CONTROL_MODE_PROGRAM &&
           (mCtrlModeSub == CTRL_SUB_SLIP ||
            (mCtrlModeSub == CTRL_SUB_ONE_MOTION && mModel.GetMotionNo(0) == MOTION_ID::CH_PMN_10_03));
}

// 0x8016D454
void CharaTask::StartTurnQuadruped(float angle) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlTurnQuadruped(this, angle));
}

// 0x8016D74C
void CharaTask::StartCharge(const db::Skill* skill, int startsCharged, const atn::Vector3* position) {
    if (skill != 0) {
        SetSkill(skill);
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCharge(this, startsCharged, position, 0));
    }
}

// 0x8016DA4C
void CharaTask::ClearChant() {
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->StopChargeEfp(this);
        BattleTask::instance_->StopChantEfp(this);
    }
    mHasChanted = 0;
    mChantFrame = 0.0f;
    mChantTime = 0.0f;
}

// 0x8016DAB0
int CharaTask::GetRestChantTime() const {
    int time = 0;
    if (IsChanting() && mSkill != 0) {
        time = MAX((int)(GetChantTime() - GetChantFrame()), 0);
        if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
            if (TacView::instance_->HasCommand(this, mSkill, 1) &&
                (mSkill->mFlags & db::Skill::FLAG_USE_TENSION) != db::Skill::FLAG_USE_TENSION) {
                time = time > 89 ? 89 : time;
            }
            time = time / 30 * 30 + 15;
        }
    } else if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
        const db::Skill* skill = TacView::instance_->GetCommandSkill(this);
        if (skill != 0) {
            time = 75;
            if ((skill->mFlags & db::Skill::FLAG_USE_TENSION) == db::Skill::FLAG_USE_TENSION) {
                time = skill->mCastTime - 15;
            }
        }
    }
    return time;
}

// 0x8016DC14
void CharaTask::SetPlayerTarget(CharaTask* chara, int silent) {
    if (mLockOnTarget != chara) {
        mLockOnTarget = chara;
        if (GameUI::instance_ != 0) {
            CoopPlayers::GetUI(this)->SetPlayerTarget(chara);
            if (!silent) {
                if (chara != 0) {
                    atn::SE::Play(sSoundNames[8], 1.0f, 0, -1);
                } else {
                    atn::SE::Play(sSoundNames[9], 1.0f, 0, -1);
                }
            }
        }
    }
}

// 0x8016DCD4
bool CharaTask::CanAct() const {
    if (!IsLiving()) {
        return false;
    }
    if (mStatus.CheckCondition(CharaStatus::COND_STONE) && mStoneTime == 0) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub >= CTRL_SUB_CAUGHT && mCtrlModeSub <= CTRL_SUB_RELEASE) {
        return false;
    }
    return true;
}

// 0x8016DDB0
bool CharaTask::IsNormalMode(int ignoreCanAct) const {
    if (!ignoreCanAct && !CanAct()) {
        return false;
    }
    if (mCrouch || mCannonball != 0 || mInWater || mDragTarget != 0 || mCarriedChara != 0) {
        return false;
    }
    if (mType == TYPE_PLAYER) {
        if (mCtrlMode != CONTROL_MODE_PLAYER) {
            return false;
        }
    } else if (mCtrlMode != CONTROL_MODE_AI || mAIData.mDamageWait > 0) {
        return false;
    }
    if (mSwallowed) {
        return false;
    }
    return true;
}

// 0x8016DF3C
void CharaTask::SetType(int type) {
    if (mType != type) {
        if (mType == TYPE_PLAYER) {
            if (mCtrlMode == CONTROL_MODE_PLAYER) {
                mCtrlMode = CONTROL_MODE_AI;
            }
            if (mPrevCtrlMode == CONTROL_MODE_PLAYER) {
                mPrevCtrlMode = CONTROL_MODE_AI;
            }
            ClearAiAction(0, 1, 1, 1);
        } else if (type == 0) {
            if (mCtrlMode == CONTROL_MODE_AI) {
                mCtrlMode = CONTROL_MODE_PLAYER;
            }
            if (mPrevCtrlMode == CONTROL_MODE_AI) {
                mPrevCtrlMode = CONTROL_MODE_PLAYER;
            }
            ClearAiAction(0, 1, 1, 1);
        }
        mPrevType = mType;
        mType = type;
    }
}

// 0x8016E484
bool CharaTask::IsMainChara() const {
    int type = db::GetPlayerTypeFromCharaId(mCharaId);
    return 0 <= type && type < 7;
}

// 0x8016E4C4
void CharaTask::SetVisible(int visible) {
    if (visible) {
        mCharaFlags &= ~CHARA_FLAG_HIDDEN;
        PlayModelEfp();
    } else {
        mCharaFlags |= CHARA_FLAG_HIDDEN;
        StopModelEfp(0);
    }
    SetArmsEffects(visible, 1);
}

// 0x8016E5F0
void CharaTask::SetBodyVisible(int visible) {
    if (visible) {
        mCharaFlags &= ~CHARA_FLAG_HIDDEN;
        PlayModelEfp();
    } else {
        mCharaFlags |= CHARA_FLAG_HIDDEN;
        StopModelEfp(0);
        SetArmsEffects(visible, 1);
    }
}

// 0x8016E71C
void CharaTask::SetArmsEffects(int visible, int stop) {
    if (visible) {
        if (mMainArms != 0 && mMainArms->IsEffectActive(this)) {
            mMainArms->PlayEfp();
        }
    } else {
        if (mMainArms != 0) {
            mMainArms->StopEfp(stop);
        }
        if (mSubArms != 0) {
            mSubArms->StopEfp(stop);
        }
        StopProtectorEffects(0);
        if (mCurseEffectPlaying) {
            mCurseEffectPlaying = 0;
            BattleTask::instance_->StopCurseEffect(this, 0);
        }
    }
}

// 0x8016E800
void CharaTask::StopProtectorEffects(int stop) {
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->StopEffect(stop);
        }
    }
}

// 0x8016E864
float CharaTask::GetConditionMotionSpeed() const {
    float speed = 1.0f;
    if (mStatus.CheckCondition(CharaStatus::COND_STONE)) {
        speed *= MAX(0.3f, 1.0f - GetStoneTimeRate());
    }
    if (mStatus.CheckCondition(CharaStatus::COND_BETOBETO)) {
        speed *= 0.5f;
    }
    speed *= mStatus.GetMotionSpeedRate();
    if ((mStatus.mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
        speed *= BattleTask::instance_->GetSpeedUpMotionRate();
    }
    return speed;
}

// 0x8016E970
void CharaTask::SetControlMode(int mode) {
    if (mCtrlMode != mode) {
        if (mCtrlMode != CONTROL_MODE_PROGRAM && mCtrlMode != CONTROL_MODE_EVENT) {
            mPrevCtrlMode = mCtrlMode;
        }
        if (mCtrlMode == CONTROL_MODE_PROGRAM) {
            SetProgramControl(0);
        }
    }
    mCtrlMode = mode;
}

// 0x8016EB48
void CharaTask::ResetControl(int keepHide, int keepGuard, int keepChant) {
    SetProgramControl(0);
    if (mType == TYPE_PLAYER && !mStatus.CheckCondition(CharaStatus::COND_SHADE) &&
        !mStatus.CheckCondition(CharaStatus::COND_CHARM)) {
        SetControlMode(CONTROL_MODE_PLAYER);
    } else {
        SetControlMode(CONTROL_MODE_AI);
    }
    if (!keepHide && GetHide()) {
        EndHide();
    }
    if (!keepGuard && GetGuard()) {
        SetGuard(0);
    }
    if (!keepChant) {
        ClearChant();
    }
}

// 0x8016F368
bool CharaTask::IsSameSideType(int type) const {
    return mType == type || (mType == TYPE_PLAYER && type == TYPE_FRIEND) ||
           (mType == TYPE_FRIEND && type == TYPE_PLAYER);
}

// 0x8016F3D0
int CharaTask::IsSameSide(const CharaTask* other, int checkTeam) const {
    if (checkTeam && this != other) {
        if (MP::Manager2::instance_ != 0 && MP::Manager2::instance_->GetMode() == MP::GAME_MODE_PLAYER) {
            return 0;
        }
        if (mStatus.CheckCondition(CharaStatus::COND_CONFUSION) ||
            other->mStatus.CheckCondition(CharaStatus::COND_CONFUSION) || Config::instance_->mFriendlyFire != 0) {
            return 0;
        }
    }
    if (checkTeam && mTeam >= 0 && other->mTeam >= 0) {
        return mTeam == other->mTeam;
    }
    return IsSameSideType(other->mType);
}

// 0x8016F4D8
bool CharaTask::HasAttacker(const CharaTask* chara) const {
    for (int i = 0; i < GetAttackedMax(); i++) {
        if (mAttackers[i] == chara) {
            return true;
        }
    }
    return false;
}

// 0x8016F530
bool CharaTask::AddAttacker(CharaTask* chara) {
    if (HasAttacker(chara)) {
        return true;
    }
    for (int i = 0; i < GetAttackedMax(); i++) {
        if (mAttackers[i] == 0) {
            mAttackers[i] = chara;
            return true;
        }
    }
    return false;
}

// 0x8016F5EC
bool CharaTask::RemoveAttacker(const CharaTask* chara) {
    for (int i = 0; i < 16; i++) {
        if (mAttackers[i] == chara) {
            mAttackers[i] = 0;
            return true;
        }
    }
    return false;
}

// 0x8016F634
void CharaTask::ClearAttackers() {
    for (int i = 0; i < 16; i++) {
        mAttackers[i] = 0;
    }
}

// 0x8016F67C
bool CharaTask::HasLowWallInFront() {
    atn::Vector3 hit;
    atn::Vector3 direction = GetDirection();
    direction *= 2.0f + mColliSphere.mRadius;
    atn::Vector3 start = mPosition;
    atn::Vector3 end = mPosition + direction;
    start.y += 3.0f;
    end.y += 3.0f;
    if (atn::ColliList::instance_->FindSegmentHitPosition(&hit, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        start = mPosition;
        end = mPosition + direction;
        start.y += 10.0f;
        end.y += 10.0f;
        if (!atn::ColliList::instance_->FindSegmentHitPosition(&hit, start, end, atn::ColliList::QUERY_NO_CHARA, 0,
                                                               0)) {
            return true;
        }
    }
    return false;
}

// 0x8016F824
void CharaTask::MoveToMovePoint(int id, int flags) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene != 0) {
        if (id > 0) {
            mPointMove.SetPoint(scene->GetMovePointNo(id), mPosition, flags);
            if (mPointMove.Start()) {
                StartPointMove();
                return;
            }
        }
        if (atn::ErrorMessage::instance_ != 0) {
            char text[256];
            sprintf(text, "error: invalid pointmove chara[%d:%s] -> movepoint[%d]\n", mScriptID, GetCharaIdName(), id);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
}

// 0x8016FDCC
void CharaTask::MoveToHidePoint(int id, int flags) {
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene != 0) {
        if (id > 0) {
            int no = scene->GetHidePointNo(id);
            if (mHide && (mHideStartNo == no || mHideEndNo == no)) {
                return;
            }
            mPointMove.SetHidePoint(no, mPosition, flags);
            if (mPointMove.Start()) {
                StartPointMove();
                return;
            }
        }
        if (atn::ErrorMessage::instance_ != 0) {
            char text[256];
            sprintf(text, "error: invalid pointmove chara[%d:%s] -> hidepoint[%d]\n", mScriptID, GetCharaIdName(), id);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
}

// 0x8017039C
void CharaTask::MoveToWarpPoint(int id, int flags) {
    if (mSeatChara != 0) {
        mSeatChara->MoveToWarpPoint(id, flags);
        return;
    }
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene != 0) {
        if (id > 0) {
            mPointMove.SetWarpPoint(id, mPosition, flags);
            if (mPointMove.Start()) {
                StartPointMove();
                return;
            }
        }
        if (atn::ErrorMessage::instance_ != 0) {
            char text[256];
            sprintf(text, "error: invalid pointmove chara[%d:%s] -> warppoint[%d]\n", mScriptID, GetCharaIdName(), id);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
}

// 0x80170A20
void CharaTask::MoveToChara(CharaTask* target, float distance, int flags) {
    mPointMove.SetTarget(target, mPosition, flags);
    if (distance >= 1.0f) {
        mPointMove.mGoalDistance = distance;
    }
    if (mPointMove.Start()) {
        StartPointMove();
    }
}

// 0x80170F20
void CharaTask::MoveToPosition(const atn::Vector3& target, int flags, float rotationY, float distance) {
    mPointMove.SetPosition(target, mPosition, rotationY, flags);
    if (distance >= 1.0f) {
        mPointMove.mGoalDistance = distance;
    }
    if (mPointMove.Start()) {
        StartPointMove();
    }
}

// 0x80171420
void CharaTask::MoveToCharaDistance(CharaTask* target, int flags, float distance) {
    mPointMove.SetTargetDistance(target, mPosition, distance, flags);
    if (mPointMove.Start()) {
        StartPointMove();
    }
}

// 0x801718F8
void CharaTask::StartPointMove() {
    ClearAiAction(0, 1, 1, 1);
    mAIData.SetAction(CharaAIData::ACT_WAIT);
    AIManager::instance_->ExecuteScript(this);
    SetControlMode(CONTROL_MODE_POINT_MOVE);
    if (mCannonball != 0) {
        ReleaseCannonball();
    }
}

// 0x80171DB0
void CharaTask::StopPointMove() {
    if (mPointMove.IsStopped() == 0 && mPointMove.StopUnlessKept()) {
        ClearAiAction(0, 0, 1, 1);
        mAIData.SetAction(CharaAIData::ACT_WAIT);
        AIManager::instance_->ExecuteScript(this);
        GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
        if (scene != 0) {
            scene->mEventScript->RemovePointMove(this);
        }
    }
}

// 0x80171F3C
int CharaTask::UseFrontObject(const atn::Vector3& position, const atn::Vector3& direction) {
    if (GameTask::instance_ == 0) {
        return 0;
    }
    if (IsDead()) {
        return 0;
    }
    if (IsNpc()) {
        if (mAiNo == 0) {
            return 0;
        }
        if ((mColliCapsule.GetFlags() & atn::ColliBase::FLAG_ACTIVE) != atn::ColliBase::FLAG_ACTIVE) {
            return 0;
        }
        if (!mAIData.mIsAssigned && mUnique % 4 == AIManager::instance_->GetUpdateGroup()) {
            return 0;
        }
    }
    if (IsPlayer()) {
        if (direction.GetSquareLength() < 0.002f) {
            return 0;
        }
    } else if (IsEnemy()) {
        if (direction.GetSquareLength() < 0.02f) {
            return 0;
        }
    } else {
        if (direction.GetSquareLength() < 0.1f) {
            return 0;
        }
    }
    return GameTask::instance_->UseFrontObject(position, direction, this);
}

// 0x801720AC
bool CharaTask::ClimbOver(const atn::Vector3& position, const atn::Vector3& direction) {
    if (mType != TYPE_PLAYER) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM || mCtrlMode == CONTROL_MODE_EVENT) {
        return false;
    }
    if (!GetGuard() && !GetGuardStance()) {
        return false;
    }
    if (mCannonball != 0 || mCarriedChara != 0) {
        return false;
    }
    atn::Vector3 forward(direction.x, 0.0f, direction.z);
    if (forward.GetSquareLength() < 0.1f) {
        return false;
    }
    forward.Normalize();
    atn::Vector3 start;
    start = position;
    atn::Vector3 end = position;
    start.y += 10.0f;
    end.y += 10.0f;
    end += forward * (3.0f + mColliSphere.mRadius);
    atn::ColliResult entry;
    if (!atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        start = position;
        end = position;
        start.y += 5.0f;
        end.y += 5.0f;
        end += forward * (3.0f + mColliSphere.mRadius);
        if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
            GameTask::instance_->GetCurrentScene()->IsNearLowWall(position, forward, this)) {
            StartGuardMountle(forward);
            return true;
        }
    }
    return ClimbOverGuard(position, direction, 0);
}

// 0x801725EC
bool CharaTask::ClimbOverGuard(const atn::Vector3& position, const atn::Vector3& direction, CharaTask** result) {
    atn::Vector3 forward(direction.x, 0.0f, direction.z);
    float length = forward.GetLength();
    if (length < 0.1f) {
        return false;
    }
    forward.Normalize();
    if (mType != TYPE_PLAYER && forward.Dot(GetDirection()) < 0.2f) {
        return false;
    }
    if (mModel.GetMotion(MOTION_ID::CH_GMA04) == 0) {
        return false;
    }
    if (mInWater) {
        return false;
    }
    if (MP::Manager2::instance_ != 0) {
        return false;
    }
    atn::Vector3 start;
    start = position;
    atn::Vector3 end = position;
    start.y += 5.0f;
    end.y += 5.0f;
    end += forward * (3.0f + mColliSphere.mRadius);
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, 0, &mColliCapsule, 0) && entry.mOwner != 0 &&
        (entry.mOwner->GetFlags() & atn::ColliBase::FLAG_CHARA) == atn::ColliBase::FLAG_CHARA) {
        CharaTask* chara = static_cast<CharaTask*>(entry.mOwner->GetOwner());
        if (!chara->IsSameSideType(mType)) {
            return false;
        }
        if (chara->mCtrlMode == CONTROL_MODE_PLAYER) {
            if (!chara->mCrouch) {
                return false;
            }
        } else if (chara->mCtrlMode == CONTROL_MODE_POINT_MOVE) {
            if (chara->GetType() == TYPE_PLAYER) {
                return false;
            }
        } else if (chara->mCtrlMode != CONTROL_MODE_AI) {
            return false;
        }
        if (chara->GetHide() || chara->GetInWater()) {
            return false;
        }
        if (chara->mModel.GetMotion(mBaseMotions[BASE_MOTION_CROUCH]) == 0) {
            return false;
        }
        // BUG: y of the velocity stands in the place of z.
        atn::Vector3 move(chara->mVelocity.x, 0.0f, chara->mVelocity.y);
        if (move.GetLength() > 0.5f * length && forward.Dot(move.GetNormalize()) > 0.7f) {
            return false;
        }
        if (fabsf(chara->mPosition.y - mPosition.y) > 6.0f) {
            return false;
        }
        StartGuardMountle(forward);
        chara->StartStool();
        if (result != 0) {
            *result = chara;
        }
        return true;
    }
    return false;
}

// 0x80172EFC
bool CharaTask::RunUpWall(const atn::Vector3& position, const atn::Vector3& direction) {
    if (ClimbWall(position, direction)) {
        mWallRunCount = 0;
        return true;
    }
    bool enable = true;
    if (mType != TYPE_PLAYER) {
        enable = false;
    }
    if (enable && (mCtrlMode == CONTROL_MODE_PROGRAM || mCtrlMode == CONTROL_MODE_EVENT)) {
        enable = false;
    }
    if (enable && !mStatus.IsLearnedSkill(db::SKILL_GROWTH_VERTICAL_SLICE, 0) &&
        !(MP::Manager2::instance_ != 0 && mStatus.IsJobFighter())) {
        enable = false;
    }
    if (enable && (!CanAct() || mCannonball != 0 || mCarriedChara != 0)) {
        enable = false;
    }
    if (enable && (GameTask::instance_ == 0 || !GameTask::instance_->IsBattle())) {
        enable = false;
    }
    atn::Vector3 forward(direction.x, 0.0f, direction.z);
    if (enable) {
        if (mInertia < 1.2f * atn::RenderConfig::instance_->GetFrameStep()) {
            enable = false;
        } else {
            forward.Normalize();
            if (forward.Dot(GetDirection()) < 0.8660254f) {
                enable = false;
            }
        }
    }
    int limit = 12;
    if (GameTask::instance_ != 0) {
        int easeLevel = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_VERTICAL_SLICE_EASE);
        if (easeLevel == 1) {
            limit = 4;
        } else if (easeLevel == 2) {
            limit = 24;
        }
    }
    if (!enable) {
        mWallRunCount = 0;
        return false;
    }
    atn::Vector3 start;
    start = position;
    atn::Vector3 end = position;
    start.y += 10.0f;
    end.y += 10.0f;
    end += forward * (5.0f + (3.0f + mColliSphere.mRadius));
    atn::ColliResult entry;
    unsigned int mask = atn::ColliAttribute::FLAG_PASS_PLAYER | atn::ColliList::QUERY_NO_CHARA;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, 0)) {
        mWallRunCount++;
        if (mWallRunCount > limit && GameTask::instance_->GetCurrentScene()->IsNearHighWall(position, forward, this) &&
            entry.mNormal.Dot(-forward) > 0.8660254f) {
            atn::Vector3 wallPosition = entry.mContact;
            atn::Vector3 normal = entry.mNormal;
            // Not used, probably left over from the same loop in chr::ControlCharge (shortest length). Its 1e16f
            // stands between the two limits of this function (0x80881B3C).
            float length = 1e16f;
            bool corner = false;
            for (int i = 0; i < 2; i++) {
                atn::Vector3 side = forward.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                side.Transform(atn::RotMatrix(forward, (float)M_PI * i));
                side *= 3.0f;
                start = position;
                end = position;
                start.y += 10.0f;
                end.y += 10.0f;
                end += forward * (3.0f + mColliSphere.mRadius);
                if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, mask, 0, 0) &&
                    entry.mNormal.Dot(normal) < 0.25881904f) {
                    corner = true;
                    break;
                }
            }
            if (!corner) {
                wallPosition.y += 8.0f;
                StartWallUp(wallPosition, forward);
            }
        }
        return true;
    }
    mWallRunCount = 0;
    return false;
}

// 0x8017380C
bool CharaTask::ClimbWall(const atn::Vector3& position, const atn::Vector3& direction) {
    if (mType != TYPE_PLAYER) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM || mCtrlMode == CONTROL_MODE_EVENT) {
        return false;
    }
    if (mCannonball != 0 || mCarriedChara != 0) {
        return false;
    }
    atn::Vector3 forward(direction.x, 0.0f, direction.z);
    float frameStep = atn::RenderConfig::instance_->GetFrameStep();
    if (forward.GetSquareLength() < 0.9f * frameStep) {
        return false;
    }
    forward.Normalize();
    float limit = cos(M_PI / 6.0);
    if (forward.Dot(GetDirection()) < limit) {
        return false;
    }
    atn::Vector3 start;
    start = position;
    atn::Vector3 end = position;
    start.y += 5.0f;
    end.y += 5.0f;
    end += forward * (3.0f + mColliSphere.mRadius);
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end,
                                                  atn::ColliAttribute::FLAG_PASS_PLAYER |
                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
        ((entry.mFlags & atn::ColliResult::HIT_CLIMB) == atn::ColliResult::HIT_CLIMB ||
         Config::instance_->GetPlayerConfig().mWallMountleTest != 0)) {
        if (entry.mNormal.Dot(-forward) > limit) {
            if (GetPosition().y >= 90.0f) {
                StartWallUp(forward);
            } else {
                SetProgramControl(new (MEMORY_TAG_1, "", "", 0)
                                      chr::ControlWallMountle(this, -entry.mNormal, entry.mContact, 0));
            }
        }
        return true;
    }
    return false;
}

// 0x80174104
bool CharaTask::SitDownAtEdge(const atn::Vector3& position, const atn::Vector3& direction) {
    if (mType != TYPE_PLAYER) {
        return false;
    }
    if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != 0) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM || mCtrlMode == CONTROL_MODE_EVENT) {
        return false;
    }
    if (GameTask::instance_ != 0 &&
        (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_WALL_CLING_AND_GIMMICKS_OFF) > 0 ||
         GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_WALL_CLING_OFF) > 0)) {
        return false;
    }
    atn::Vector3 forward(direction.x, 0.0f, direction.z);
    if (forward.GetSquareLength() < 0.01f) {
        forward = GetDirection();
        return false;
    }
    forward.Normalize();
    atn::Vector3 start;
    start = position;
    atn::Vector3 end = position;
    start.y += 5.0f;
    end.y += 5.0f;
    end += forward * (1.154f * mColliSphere.mRadius);
    atn::ColliResult entry;
    if (atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
        (entry.mFlags & atn::ColliResult::HIT_STEEP) != atn::ColliResult::HIT_STEEP) {
        if ((entry.mFlags & atn::ColliResult::HIT_NO_SEAT) == atn::ColliResult::HIT_NO_SEAT) {
            return false;
        }
        if (entry.mNormal.Dot(-forward) > cosf((float)M_PI / 9.0f) &&
            (entry.mFlags & atn::ColliResult::HIT_SEAT) == atn::ColliResult::HIT_SEAT) {
            atn::ColliResult sideEntry;
            atn::Vector3 side = forward.Cross(atn::Vector3(0.0f, 1.0f, 0.0f)) * 3.0f;
            // BUG: sideEntry was meant, here and below.
            entry.mFlags = 0;
            if (atn::ColliList::instance_->FindSegmentHit(&sideEntry, start + side, end + side,
                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
                (sideEntry.mFlags & atn::ColliResult::HIT_SEAT) == atn::ColliResult::HIT_SEAT) {
                entry.mFlags = 0;
                if (atn::ColliList::instance_->FindSegmentHit(&sideEntry, start - side, end - side,
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0) &&
                    (sideEntry.mFlags & atn::ColliResult::HIT_SEAT) == atn::ColliResult::HIT_SEAT) {
                    atn::Vector3 seat = entry.mContact + entry.mNormal * 3.0f;
                    atn::Vector3 rotation = atn::GetRotationFromDirection(entry.mNormal);
                    SetProgramControl(new (MEMORY_TAG_1, "", "", 0)
                                          chr::ControlSitting(this, position, seat, rotation));
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x801749EC
bool CharaTask::JumpAtEdge(const atn::Vector3& position, const atn::Vector3& direction) {
    if (mType != TYPE_PLAYER) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM || mCtrlMode == CONTROL_MODE_EVENT) {
        return false;
    }
    if (mCannonball != 0 || mCarriedChara != 0) {
        return false;
    }
    if (direction.GetLength() < 0.1f) {
        return false;
    }
    atn::Vector3 start;
    start = position;
    start += direction;
    atn::Vector3 end = start;
    start.y += 3.0f;
    end.y -= 5.0f;
    if (!atn::ColliList::instance_->FindSegmentHit(0, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlJump(this, position, direction.GetNormalize()));
        return true;
    }
    return false;
}

// 0x80174E04
void CharaTask::StartCannonLift(gmk::Cannonball* ball) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlCannonLift(this, ball));
}

// 0x801750FC
void CharaTask::ReleaseCannonball() {
    if (mCannonball != 0) {
        gmk::ScriptParam param;
        param.mState = gmk::Cannonball::STATE_DROPPED;
        param.mChara = this;
        mCannonball->ScriptTrigger(&param);
        mCannonball->SetUserPlayerId(0xFF);
        mCannonball = 0;
    }
}

// 0x8017518C
void CharaTask::StartCannonThrow() {
    SetProgramControl(
        new (MEMORY_TAG_0, "", "", 0) chr::ControlCannonThrow(this, mProgramAction.mTarget, mProgramAction.mRadius));
}

// 0x8017547C
void CharaTask::StartDragging(CharaTask* chara) {
    if (chara != 0 && chara->IsDead()) {
        SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDraggingStart(this, chara));
        chara->StartDragged(this);
    }
}

// 0x80175A38
void CharaTask::ReleaseDragged() {
    CharaTask* chara = mDragTarget;
    chara->mModel.SetActiveSetNum(1);
    chara->mModel.SetMotionWeight(0, 1.0f);
    chara->mModel.SetMotion(0, MOTION_ID::CH_DDA00A, 0.0f, 0, 0, 0.1f, 1);
    chara->mModel.SetMotionSpeed(0, 1.0f);
    chara->mModel.SetMotionFrame(0, chara->mModel.GetMotionEndFrame(0));
    chara->mControl.reset();
    chara->mDragger = 0;
    mDragTarget = 0;
}

// 0x80175AEC
bool CharaTask::IsCaughtByThread() const {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub >= CTRL_SUB_THREAD_CATCH &&
        mCtrlModeSub <= CTRL_SUB_THREAD_RELEASE) {
        return true;
    }
    return false;
}

// 0x80175B18
void CharaTask::UpdateLookTarget(float squareDistance) {
    if (!mSightEnabled) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_EVENT) {
        return;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mCtrlModeSub != CTRL_SUB_DETECT) {
            mSightControl.ClearTarget(0.3f);
        }
        return;
    }
    if (mUpperRandomMotion >= 0) {
        mTurnTwist *= 0.5f;
        mLeanTwist *= 0.5f;
        mSightControl.ClearTarget(0.3f);
        return;
    }
    if (IsNpc() && mAiNo == 0 && (mPointFlags & gs::NpcSetPoint::FLAG_LOOK) != gs::NpcSetPoint::FLAG_LOOK) {
        return;
    }
    CharaTask* target = mLockOnTarget != 0 ? mLockOnTarget : mLookTarget;
    if (GetType() == TYPE_PLAYER && target != 0 && target->GetModel()->GetNodeMatrix("neck") != 0) {
        mSightControl.SetTargetNode(&target->mModel, "neck", atn::constant::VEC3_ZERO, 0.3f);
        return;
    }
    if (mCarriedChara != 0) {
        if (mHide) {
            float angle = (float)M_PI * (mHideForward ? -0.1f : 0.1f);
            if (mHideLow) {
                mSightControl.SetTargetRotation(atn::Vector3(0.0f, 2.0f * angle, 0.0f), 0.3f);
            } else {
                mSightControl.SetTargetRotation(atn::Vector3((float)M_PI * 0.07f, 3.0f * angle, 0.0f), 0.3f);
            }
        } else {
            mSightControl.ClearTarget(0.3f);
        }
        return;
    }
    if (mCrouch) {
        mSightControl.ClearTarget(0.3f);
        return;
    }
    if (GameTask::instance_ == 0 || GameTask::instance_->GetCurrentScene() == 0) {
        return;
    }
    if (GetType() == TYPE_PLAYER && GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_CHASE_REAR) {
        SetTwist((float)M_PI / 3.0f, 0.0f);
        mSightControl.ClearTarget(1.0f);
        return;
    }
    float length = atn::RenderConfig::instance_->mHalfMotion;
    if (squareDistance > length * length) {
        mSightControl.ClearTarget(0.3f);
        return;
    }
    if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != 0 && IsNpc()) {
        CharaTask* nearest = PlayerManager::instance_->GetCharaTop();
        float nearestSquareDistance = (nearest->mPosition - mPosition).GetSquareLength();
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            float enemySquareDistance = (enemy->mPosition - mPosition).GetSquareLength();
            if (nearestSquareDistance > enemySquareDistance) {
                nearestSquareDistance = enemySquareDistance;
                nearest = enemy;
            }
        }
        if (nearestSquareDistance < 900.0f) {
            mSightControl.SetTargetNode(&nearest->mModel, "neck", atn::constant::VEC3_ZERO, 0.3f);
            return;
        }
    }
    GameScene* scene = GameTask::instance_->GetCurrentScene();
    int priority = 0;
    for (unsigned int i = 0; i < scene->mAttentionPointList.size(); i++) {
        const gs::AttentionPoint& point = scene->mAttentionPointList[i];
        int enable = point.mEnable;
        int pointPriority = point.mPopular;
        atn::Vector3 position = point.mPosition;
        if (point.mLinkId > 0) {
            const gs::AttentionPoint* link = scene->FindAttentionPoint(point.mLinkId);
            if (link != 0) {
                enable = enable && link->mEnable;
                pointPriority = link->mPopular;
                position = link->mPosition;
            }
        }
        if (enable && pointPriority > priority) {
            atn::Vector3 direction = point.mPosition - mPosition;
            if (direction.GetLength() - point.mRadius < 10.0f) {
                mSightControl.SetTargetPosition(position, 0.3f);
                priority = pointPriority;
            }
        }
    }
    if (GetType() == TYPE_PLAYER) {
        GimmickCommon* gimmick = GimmickManager::instance_ != 0 ? GimmickManager::instance_->GetHead() : 0;
        float nearestDistance = 10000.0f;
        for (; gimmick != 0; gimmick = gimmick->GetNext()) {
            if (!gimmick->IsFreezeTask() && gimmick->GetVisible() && gimmick->GetId() == 34100 &&
                static_cast<gmk::WaitObject*>(gimmick)->IsAttention() &&
                !((mPosition - gimmick->GetPosition()).GetSquareLength() > nearestDistance)) {
                mSightControl.SetTargetPosition(gimmick->GetPosition(), 0.3f);
                priority = 999999;
            }
        }
    }
    if (priority == 0 && IsNpc()) {
        CharaTask* player = PlayerManager::instance_->GetCharaTop();
        atn::Vector3 direction = player->mPosition - mPosition;
        float playerSquareDistance = direction.GetSquareLength();
        if (playerSquareDistance < 4900.0f && playerSquareDistance > 0.1f) {
            direction.Normalize();
            if (direction.Dot(GetDirection()) > -0.5f) {
                int level = GameTask::instance_->GetFavorabilityLevel();
                if (IsPlayerType(db::GetPlayerTypeFromCharaId(mCharaId))) {
                    level = 2;
                }
                if (level != 1) {
                    if (level >= 2) {
                        mSightControl.SetTargetNode(&player->mModel, "neck", atn::constant::VEC3_ZERO, 0.3f);
                        priority = 1;
                    } else {
                        atn::Vector3 head = mModel.GetNodeMatrix(mNeckNodeNo)->GetTranslation();
                        atn::Vector3 playerHead = player->mModel.GetNodeMatrix(player->mNeckNodeNo)->GetTranslation();
                        atn::Vector3 side = head - playerHead;
                        side.y = 0.0f;
                        side.Normalize();
                        atn::Vector3 position = head + side * 2.0f;
                        position.y -= 1.0f;
                        mSightControl.SetTargetPosition(position, 0.3f);
                        priority = 1;
                    }
                }
            }
        }
    }
    if (priority == 0) {
        mSightControl.ClearTarget(0.3f);
    }
}

// 0x8017639C
bool CharaTask::AddSkillEffect(SkillEffect* effect) {
    for (int i = 0; i < 4; i++) {
        if (mAppliedEffects[i] == 0) {
            mAppliedEffects[i] = effect;
            return true;
        }
    }
    return false;
}

// 0x801763E0
bool CharaTask::RemoveSkillEffect(const SkillEffect* effect) {
    for (int i = 0; i < 4; i++) {
        if (mAppliedEffects[i] == effect) {
            mAppliedEffects[i] = 0;
            return true;
        }
    }
    return false;
}

// 0x80176428
bool CharaTask::IsInSkillEffect(int index) const {
    if (!(0 <= index && index < 4)) {
        int count = 0;
        for (int i = 0; i < 4; i++) {
            if (mAppliedEffects[i] != 0) {
                count++;
            }
        }
        return count > 0;
    }
    const db::Skill* skill = db::GetSkill(mStatus.mSkillPacks[index].mSkillIds[0]);
    for (int i = 0; i < 4; i++) {
        if (mAppliedEffects[i] != 0 && mAppliedEffects[i]->mSkill == skill) {
            return true;
        }
    }
    return false;
}

// 0x80176548
atn::Sphere CharaTask::GetColliSphere(const atn::Vector3& position) const {
    atn::Sphere sphere;
    sphere = mColliSphere;
    sphere.mCenter = position + mColliOffset;
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_CEILING)) {
        sphere.mCenter.y -= sphere.mRadius;
    } else {
        sphere.mCenter.y += sphere.mRadius;
    }
    return sphere;
}

// Inlined in CharaTask::StartDragging, descriptive name.
void CharaTask::StartDragged(CharaTask* chara) {
    SetProgramControl(new (MEMORY_TAG_0, "", "", 0) chr::ControlDraggedStart(this, chara));
}

// 0x801765D8
void CharaTask::Deactivate() {
    FreezeTask();
    mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    SetEnableExtraColli(0);
    StopModelEfp(0);
    if (mMainArms != 0) {
        mMainArms->StopEfp(0);
    }
    if (mSubArms != 0) {
        mSubArms->StopEfp(0);
    }
    if (mControl && mCtrlMode == CONTROL_MODE_PROGRAM && mCtrlModeSub == CTRL_SUB_CHANT) {
        SetProgramControl(0);
    }
    ClearChant();
    atn::EffectManager::instance_->GroupClear(&mWaterMatrix, 0, 0);
    mWaterEffectPlaying = 0;
    ClearConditionEffect();
    ClearBufferedSkills();
    if (mAIData.mTarget != 0 && mAIData.mTarget->HasAttacker(this)) {
        mAIData.mTarget->RemoveAttacker(this);
    }
    mMotionCommand.StopLoop(0);
    if (GameTask::instance_ != 0) {
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        if (scene != 0 && scene->IsQueriedTask()) {
            scene->SetConstrainModelVisible(this, 0);
        }
    }
}

// 0x80176ACC
void CharaTask::Activate() {
    MeltTask();
    mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    SetEnableExtraColli(1);
    PlayModelEfp();
    if (GameTask::instance_ != 0) {
        GameScene* scene = GameTask::instance_->GetCurrentScene();
        if (scene != 0 && scene->IsQueriedTask()) {
            scene->SetConstrainModelVisible(this, 1);
        }
    }
}

// 0x80176B68
void CharaTask::PlayModelEfp() {
    bool play = mEfp && !mModelEfpPlaying;
    if (mType == TYPE_PLAYER && GameTask::instance_ != 0 &&
        db::GetPlayerTypeFromCharaId(mCharaId) == db::PLAYER_TYPE_ELZA) {
        play = play && GameTask::instance_->IsMarkEffectEnabled();
    }
    if (mCharaId == db::CHARA_ID_MP_BERITH) {
        play = play && mGuard;
    }
    if (play) {
        atn::eff::nbEffGroup(mEfp.get(), 0);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
        atn::EffectManager::instance_->PlayEfp(*mEfp, &mModel, 1.0f);
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mModelEfpPlaying = 1;
    }
}

// 0x80176D2C
void CharaTask::StopModelEfp(unsigned int stop) {
    if (mEfp && mModelEfpPlaying) {
        atn::EffectManager::instance_->GroupClear(mEfp.get(), 0, stop);
        mModelEfpPlaying = 0;
    }
}

// 0x80176DFC
void CharaTask::SetMotionMoveFlags(int moves, int turns, int scales) {
    mMotionMoveFlags = moves != 0 ? 1 : 0;
    mMotionMoveFlags |= turns != 0 ? 2 : 0;
    mMotionMoveFlags |= scales != 0 ? 4 : 0;
}

// 0x80176E30
void CharaTask::UpdateSurrounded() {
    if (mSurroundWait > 0) {
        mSurroundWait--;
        return;
    }
    BattleTask::HateStruct* hate = BattleTask::instance_ != 0 ? BattleTask::instance_->GetHate() : 0;
    if (hate == 0) {
        return;
    }
    mSurroundCharas.clear();
    for (int i = 0; i < BattleTask::CHARA_MAX; i++) {
        if (mSurroundCharas.full()) {
            break;
        }
        CharaTask* chara = hate[i].mChara;
        if (chara == 0 || !chara->IsLiving() || chara == this) {
            continue;
        }
        // The second player may be a character without an AI table, like the guests in the castle.
        if (chara->mAITable == 0) {
            continue;
        }
        bool attack = false;
        if (chara->mType == TYPE_PLAYER) {
            if (chara->mLookTarget == this) {
                attack = true;
            } else {
                atn::Vector3 direction = mPosition - chara->mPosition;
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                if (direction.Dot(chara->GetDirection()) < -0.5f) {
                    attack = true;
                }
            }
        } else {
            if (chara->mAIData.mActMode != CharaAIData::ACT_BATTLE_MOVE &&
                chara->mAIData.mActMode != CharaAIData::ACT_NEAR_ATTACK) {
                continue;
            }
            if (chara->mAIData.mTarget == this) {
                attack = true;
            }
        }
        if (attack) {
            atn::Vector3 direction = chara->mPosition - mPosition;
            if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                direction.Normalize();
            }
            float angle = atn::NormalizeAngle(atn::GetRotationFromDirection(direction).y - mRotation.y);
            mSurroundCharas.push_back(SurroundChara(angle, chara));
        }
    }
    std::sort(mSurroundCharas.begin(), mSurroundCharas.end(), CompareSurroundChara);
    if (mSurroundCharas.size() <= 1) {
        mSurrounded = 0;
        return;
    }
    float rangeScale = 1.0f;
    float angleScale = 1.0f;
    if (mSurrounded) {
        rangeScale = 1.75f;
        angleScale = 1.75f;
    }
    if (mCharaId == db::CHARA_ID_TASHA && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
        GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_DUNGEON &&
        GameTask::instance_->GetCurrentMap()->GetMapId() == db::DUNGEON_HARBOR) {
        rangeScale *= 2.0f;
        angleScale *= 1.5f;
    }
    SurroundChara* it = mSurroundCharas.begin();
    bool last = false;
    unsigned int count = 0;
    while (!last) {
        float angle = it->mAngle;
        CharaTask* chara = it->mChara;
        it++;
        if (it == mSurroundCharas.end()) {
            it = mSurroundCharas.begin();
            angle -= 2.0f * (float)M_PI;
            last = true;
        }
        float nextAngle = it->mAngle;
        CharaTask* next = it->mChara;
        atn::Vector3 direction = chara->mPosition - mPosition;
        atn::Vector3 nextDirection = next->mPosition - mPosition;
        float squareDistance = direction.GetSquareLength();
        float nextSquareDistance = nextDirection.GetSquareLength();
        float range = rangeScale * (1.2f * chara->mAITable->mBattleMoveRange);
        float width = angleScale * chara->GetSurroundZocAngle();
        if (chara->mType != TYPE_ENEMY) {
            range *= 1.75f;
            width *= 1.2f;
        }
        float nextRange = rangeScale * (1.2f * next->mAITable->mBattleMoveRange);
        float nextWidth = angleScale * next->GetSurroundZocAngle();
        // BUG: this tests chara instead of next.
        if (chara->mType != TYPE_ENEMY) {
            nextRange *= 1.75f;
            nextWidth *= 1.2f;
        }
        if (squareDistance > range * range || nextSquareDistance > nextRange * nextRange) {
            continue;
        }
        if (squareDistance > 0.0f) {
            direction.Normalize();
        }
        if (nextSquareDistance > 0.0f) {
            nextDirection.Normalize();
        }
        if (nextAngle - angle <= 0.5f * (width + nextWidth)) {
            count++;
        }
    }
    if (count >= mSurroundCharas.size()) {
        if (!mSurrounded) {
            mSurrounded = 1;
            if (mType == TYPE_PLAYER && GameTask::instance_ != 0 && GameTask::instance_->IsBattle()) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_SURROUNDED, this, 0, 0);
            }
            mSurroundWait = mType == TYPE_ENEMY ? 60 : 30;
        }
    } else {
        mSurrounded = 0;
    }
}

// 0x80178018
atn::Vector3 CharaTask::GetStickRotation() {
    atn::Vector3 rotation;
    if (Config::instance_->GetKeyInput().GetStick(&rotation) < 0.4f) {
        rotation = mRotation;
    }
    return rotation;
}

// 0x80178078
float CharaTask::GetStickLength() {
    return Config::instance_->GetKeyInput().GetStick(0);
}

// 0x80178088
atn::Vector3 CharaTask::GetControlPosition() const {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl) {
        return mControl->GetPosition();
    }
    return mPosition;
}

// 0x80178164
atn::Vector3 CharaTask::GetOverheadPosition() const {
    return mColliCapsule.GetEnd() + atn::Vector3(0.0f, 1.5f * mCollisionRadius, 0.0f);
}

// 0x801781B0
atn::Vector3 CharaTask::GetCapsuleCenter() const {
    return (mColliCapsule.GetStart() + mColliCapsule.GetEnd()) * 0.5f;
}

// 0x80178208
void CharaTask::SetProgramControl(chr::ControlBase* control) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        if (mControl) {
            mControl->Cancel();
        }
    }
    SetControlMode(CONTROL_MODE_PROGRAM);
    mControl.reset(control);
}

// 0x801784BC
int CharaTask::AddBufferedSkillOfEffect(const SkillEffect* effect, int isNotTarget) {
    int result = 0;
    const db::SkillBase* skill = effect->GetSkill();
    const db::Skill* next = skill->mEffect.mSubSkillId > 0 ? db::GetSkill(skill->mEffect.mSubSkillId) : 0;
    if (skill != 0) {
        int time = next != 0 ? 2 : skill->mEffect.mDuration;
        unsigned int flags = GetSkillBuffFlags(static_cast<const db::Skill*>(skill), isNotTarget);
        if ((flags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE ||
            (flags & SKILL_EFFECT_ATTACK_UP) == SKILL_EFFECT_ATTACK_UP ||
            (flags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA) {
            time = 2;
        }
        if ((flags & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE ||
            (flags & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE ||
            (flags & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY ||
            (flags & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
            time = 60;
        }
        result = AddBufferedSkill(static_cast<const db::Skill*>(skill), 0, time, effect->mOwner, isNotTarget);
    }
    if (next != 0) {
        int time = next->mEffect.mDuration;
        unsigned int flags = GetSkillBuffFlags(next, isNotTarget);
        if ((flags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE ||
            (flags & SKILL_EFFECT_ATTACK_UP) == SKILL_EFFECT_ATTACK_UP ||
            (flags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA) {
            time = 2;
        }
        if ((flags & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE ||
            (flags & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE ||
            (flags & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY ||
            (flags & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
            time = 60;
        }
        result |= AddBufferedSkill(next, skill, time, effect->mOwner, isNotTarget);
    }
    return result;
}

const db::Skill* CharaTask::FindBufferedSkill(int id) const {
    const BufferedSkill* skill = mBufferedSkills.begin();
    for (unsigned int i = 0; i < mBufferedSkills.size(); i++, skill++) {
        if (skill->mSkill->mId == id) {
            return db::GetSkill(skill->mSkill->mId);
        }
    }
    return 0;
}

const db::Skill* CharaTask::FindBufferedSkill(int id, unsigned int flags) const {
    const BufferedSkill* skill = mBufferedSkills.begin();
    for (unsigned int i = 0; i < mBufferedSkills.size(); i++, skill++) {
        if ((id <= 0 || skill->mSkill->mId == id) && (flags == 0 || (flags & skill->mSkill->mFlags) == flags) &&
            skill->mSkill->mId > 0) {
            return db::GetSkill(skill->mSkill->mId);
        }
    }
    return 0;
}

// 0x80178668
bool CharaTask::AddBufferedSkill(const db::Skill* skill, const db::SkillBase* sourceSkill, int count, CharaTask* chara,
                                 int isNotTarget) {
    for (BufferedSkill* buffered = mBufferedSkills.begin(); buffered != mBufferedSkills.end(); buffered++) {
        if (buffered->mSkill == skill &&
            (buffered->mChara == 0 || chara == 0 || buffered->mChara->IsSameSide(chara, 1))) {
            buffered->mSourceSkill = sourceSkill;
            buffered->mCount = count;
            buffered->mChara = chara;
            return true;
        }
    }
    if (!mBufferedSkills.full()) {
        mBufferedSkills.push_back(
            BufferedSkill(skill, sourceSkill, count, GetSkillBuffFlags(skill, isNotTarget), isNotTarget, chara));
        return true;
    }
    return false;
}

// 0x80178864
bool CharaTask::RemoveBufferedSkill(const db::Skill* skill, const CharaTask* chara) {
    bool removed = false;
    const db::Skill* subSkill = skill->mEffect.mSubSkillId > 0 ? db::GetSkill(skill->mEffect.mSubSkillId) : 0;
    BufferedSkill* buffered = mBufferedSkills.begin();
    while (buffered != mBufferedSkills.end()) {
        if ((buffered->mSkill == skill || (subSkill != 0 && buffered->mSkill == subSkill)) &&
            buffered->mChara == chara) {
            for (BufferedSkill* other = mBufferedSkills.begin(); other != mBufferedSkills.end(); other++) {
                if (other->mSourceSkill == buffered->mSkill) {
                    other->mSourceSkill = 0;
                }
            }
            mBufferedSkills.erase(buffered);
            removed = true;
        } else {
            buffered++;
        }
    }
    return removed;
}

// 0x801789D8
bool CharaTask::HasBufferedSkill(int id, unsigned int flags) const { return FindBufferedSkill(id, flags) != 0; }

// 0x80178A6C
void CharaTask::ClearBufferedSkills() {
    if ((mSkillEffectFlags & SKILL_EFFECT_HEAL) == SKILL_EFFECT_HEAL) {
        SkillEffectManager::instance_->StopGroup10(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_SUPPORT) == SKILL_EFFECT_SUPPORT) {
        SkillEffectManager::instance_->StopGroup12(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE) {
        SkillEffectManager::instance_->StopGroup11(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTACK_UP) == SKILL_EFFECT_ATTACK_UP) {
        SkillEffectManager::instance_->StopGroup13(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA) {
        SkillEffectManager::instance_->StopGroup15(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_HASTE) == SKILL_EFFECT_HASTE) {
        SkillEffectManager::instance_->StopGroup14(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE) {
        SkillEffectManager::instance_->StopGroup16(this, 0);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE) {
        SkillEffectManager::instance_->StopGroup17(this, 0);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY) {
        SkillEffectManager::instance_->StopGroup18(this, 0);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
        SkillEffectManager::instance_->StopGroup19(this, 0);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_REFLECT_SHOTS) == SKILL_EFFECT_REFLECT_SHOTS) {
        SkillEffectManager::instance_->StopGroup20(this);
    }
    mSkillEffectFlags = 0;
    mBufferedSkills.clear();
    mSkillSoundVolume = 0.0f;
    mSkillSound.Stop(0, 0);
}

// 0x80178BFC
void CharaTask::UpdateBufferedSkills() {
    if (!IsDead() && !IsUntargetable() && SkillEffectManager::instance_ != 0) {
        SkillEffectManager::instance_->BufferSkills(this);
    }
    int keep = 0;
    if (mArmsNo != 0 || mCannonball != 0) {
        for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end();) {
            if ((skill->mFlags & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE ||
                (skill->mFlags & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE ||
                (skill->mFlags & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY ||
                (skill->mFlags & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
                mBufferedSkills.erase(skill);
                keep = 1;
            } else {
                skill++;
            }
        }
    }
    int conditions = 0;
    unsigned int groups = 0;
    bool hasHaste = false;
    bool isCircleImmune = false;
    for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end(); skill++) {
        groups |= skill->mFlags;
        if (skill->mSkill->mEffect.mSubSkillId == 2 || skill->mSkill->mEffect.mSubSkillId == 5) {
            isCircleImmune = true;
        }
        if ((skill->mSkill->mFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
            hasHaste = true;
        }
    }
    if (SkillEffectManager::instance_ != 0 && !SkillEffectManager::instance_->IsPausedTask() &&
        !SkillEffectManager::instance_->IsFreezeTask() && !hasHaste) {
        mStatus.mTensionTime = 0.0f;
    }
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_MAGIC_DAMAGE)) {
        isCircleImmune = true;
    }
    for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end(); skill++) {
        if (!skill->mIsNotTarget && skill->mSourceSkill == 0 &&
            !((isCircleImmune || mCtrlMode == CONTROL_MODE_LOCK) &&
              (skill->mFlags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE) &&
            !((skill->mFlags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA &&
              (skill->mChara == 0 || skill->mChara == this))) {
            mStatus.ApplyBufferedSkill(skill->mSkill);
            if (skill->mSkill->mType != db::Skill::TYPE_MAGIC && skill->mSkill->mType != db::Skill::TYPE_MAGIC_CIRCLE) {
                conditions |= skill->mSkill->mCondition.mFlags;
            }
        }
        if ((skill->mFlags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA && skill->mChara == this) {
            groups |= SKILL_EFFECT_OWN_AURA;
            groups &= ~SKILL_EFFECT_AURA;
        }
    }
    if (IsVisible() && !mTransparent) {
        if ((mSkillEffectFlags & SKILL_EFFECT_HEAL) != SKILL_EFFECT_HEAL &&
            (groups & SKILL_EFFECT_HEAL) == SKILL_EFFECT_HEAL) {
            SkillEffectManager::instance_->StartGroup10(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_SUPPORT) != SKILL_EFFECT_SUPPORT &&
            (groups & SKILL_EFFECT_SUPPORT) == SKILL_EFFECT_SUPPORT) {
            SkillEffectManager::instance_->StartGroup12(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ENEMY_CIRCLE) != SKILL_EFFECT_ENEMY_CIRCLE &&
            (groups & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE) {
            SkillEffectManager::instance_->StartGroup11(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ATTACK_UP) != SKILL_EFFECT_ATTACK_UP &&
            (groups & SKILL_EFFECT_ATTACK_UP) == SKILL_EFFECT_ATTACK_UP &&
            (mType != TYPE_ENEMY || MP::IsVersusBattle())) {
            SkillEffectManager::instance_->StartGroup13(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_AURA) != SKILL_EFFECT_AURA &&
            (groups & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA) {
            SkillEffectManager::instance_->StartGroup15(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_HASTE) != SKILL_EFFECT_HASTE &&
            (groups & SKILL_EFFECT_HASTE) == SKILL_EFFECT_HASTE) {
            SkillEffectManager::instance_->StartGroup14(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FIRE) != SKILL_EFFECT_ATTRIBUTE_FIRE &&
            (groups & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE) {
            SkillEffectManager::instance_->StartGroup16(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_ICE) != SKILL_EFFECT_ATTRIBUTE_ICE &&
            (groups & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE) {
            SkillEffectManager::instance_->StartGroup17(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_HOLY) != SKILL_EFFECT_ATTRIBUTE_HOLY &&
            (groups & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY) {
            SkillEffectManager::instance_->StartGroup18(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FOREST) != SKILL_EFFECT_ATTRIBUTE_FOREST &&
            (groups & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST) {
            SkillEffectManager::instance_->StartGroup19(this);
        }
        if ((mSkillEffectFlags & SKILL_EFFECT_REFLECT_SHOTS) != SKILL_EFFECT_REFLECT_SHOTS &&
            (groups & SKILL_EFFECT_REFLECT_SHOTS) == SKILL_EFFECT_REFLECT_SHOTS) {
            SkillEffectManager::instance_->StartGroup20(this);
        }
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_HEAL) == SKILL_EFFECT_HEAL &&
        (groups & SKILL_EFFECT_HEAL) != SKILL_EFFECT_HEAL) {
        SkillEffectManager::instance_->StopGroup10(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_SUPPORT) == SKILL_EFFECT_SUPPORT &&
        (groups & SKILL_EFFECT_SUPPORT) != SKILL_EFFECT_SUPPORT) {
        SkillEffectManager::instance_->StopGroup12(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ENEMY_CIRCLE) == SKILL_EFFECT_ENEMY_CIRCLE &&
        (groups & SKILL_EFFECT_ENEMY_CIRCLE) != SKILL_EFFECT_ENEMY_CIRCLE) {
        SkillEffectManager::instance_->StopGroup11(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTACK_UP) == SKILL_EFFECT_ATTACK_UP &&
        (groups & SKILL_EFFECT_ATTACK_UP) != SKILL_EFFECT_ATTACK_UP) {
        SkillEffectManager::instance_->StopGroup13(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_AURA) == SKILL_EFFECT_AURA &&
        (groups & SKILL_EFFECT_AURA) != SKILL_EFFECT_AURA) {
        SkillEffectManager::instance_->StopGroup15(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_HASTE) == SKILL_EFFECT_HASTE &&
        (groups & SKILL_EFFECT_HASTE) != SKILL_EFFECT_HASTE) {
        SkillEffectManager::instance_->StopGroup14(this);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FIRE) == SKILL_EFFECT_ATTRIBUTE_FIRE &&
        (groups & SKILL_EFFECT_ATTRIBUTE_FIRE) != SKILL_EFFECT_ATTRIBUTE_FIRE) {
        SkillEffectManager::instance_->StopGroup16(this, keep);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_ICE) == SKILL_EFFECT_ATTRIBUTE_ICE &&
        (groups & SKILL_EFFECT_ATTRIBUTE_ICE) != SKILL_EFFECT_ATTRIBUTE_ICE) {
        SkillEffectManager::instance_->StopGroup17(this, keep);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_HOLY) == SKILL_EFFECT_ATTRIBUTE_HOLY &&
        (groups & SKILL_EFFECT_ATTRIBUTE_HOLY) != SKILL_EFFECT_ATTRIBUTE_HOLY) {
        SkillEffectManager::instance_->StopGroup18(this, keep);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_ATTRIBUTE_FOREST) == SKILL_EFFECT_ATTRIBUTE_FOREST &&
        (groups & SKILL_EFFECT_ATTRIBUTE_FOREST) != SKILL_EFFECT_ATTRIBUTE_FOREST) {
        SkillEffectManager::instance_->StopGroup19(this, keep);
    }
    if ((mSkillEffectFlags & SKILL_EFFECT_REFLECT_SHOTS) == SKILL_EFFECT_REFLECT_SHOTS &&
        (groups & SKILL_EFFECT_REFLECT_SHOTS) != SKILL_EFFECT_REFLECT_SHOTS) {
        SkillEffectManager::instance_->StopGroup20(this);
    }
    mSkillEffectFlags = groups;
    mStatus.mSkillImmuneCondition = conditions;
    for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end();) {
        if (--skill->mCount <= 0) {
            for (BufferedSkill* other = mBufferedSkills.begin(); other != mBufferedSkills.end(); other++) {
                if (other->mSourceSkill == skill->mSkill) {
                    other->mSourceSkill = 0;
                }
            }
            mBufferedSkills.erase(skill);
        } else {
            skill++;
        }
    }
    if (mType == TYPE_PLAYER) {
        bool enemySkill = false;
        bool friendSkill = false;
        for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end(); skill++) {
            if (IsMagicCircle(skill->mSkill) && skill->mSkill->mStatusChange.mRates[2] < 0 && skill->mChara != 0 &&
                !skill->mChara->IsSameSide(this, 1)) {
                enemySkill = true;
            }
            if (IsRecoverCircle(skill->mSkill) && skill->mChara != 0 && skill->mChara->IsSameSide(this, 1)) {
                friendSkill = true;
            }
        }
        if (enemySkill && !friendSkill) {
            mSkillSoundVolume = 1.0f;
            if (mSkillSound.GetCore() == 0) {
                mSkillSound = atn::SE::Play(sSoundNames[6], 1.0f, 0, -1);
            } else {
                mSkillSound.SetVolume(1.0f, 10);
            }
        } else {
            mSkillSoundVolume = MIN(MAX(mSkillSoundVolume - 1.0f / 30.0f, 0.0f), 1.0f);
            if (mSkillSoundVolume > 0.0f) {
                mSkillSound.SetVolume(mSkillSoundVolume, 10);
            } else if (mSkillSound.GetCore() != 0) {
                mSkillSound.Stop(0, 0);
            }
        }
    }
}

// 0x80179730
unsigned int CharaTask::GetSkillBuffFlags(const db::Skill* skill, int isNotTarget) {
    unsigned int result = 0;
    if (IsHealMagic(skill)) {
        for (int i = 0; i < 4; i++) {
            if (skill->mStatusChange.mRates[i] != 0) {
                result |= SKILL_EFFECT_HEAL;
                break;
            }
        }
    }
    if (IsSupportMagic(skill)) {
        if ((skill->mFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
            result |= SKILL_EFFECT_HASTE;
        } else if (IsSupportCircle(skill)) {
            for (int i = 0; i < 4; i++) {
                if (skill->mStatusChange.mRates[i] != 0) {
                    result |= SKILL_EFFECT_SUPPORT;
                    break;
                }
            }
        }
    }
    if (isNotTarget != 0) {
        if (skill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
            result |= SKILL_EFFECT_ATTRIBUTE_FIRE;
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.0f) {
            result |= SKILL_EFFECT_ATTRIBUTE_ICE;
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f) {
            result |= SKILL_EFFECT_ATTRIBUTE_HOLY;
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
            result |= SKILL_EFFECT_ATTRIBUTE_FOREST;
        }
        if ((skill->mFlags & db::Skill::FLAG_STRONG_ATTRIBUTE) == db::Skill::FLAG_STRONG_ATTRIBUTE) {
            result |= SKILL_EFFECT_STRONG_ATTRIBUTE;
        }
    } else if (IsMagicCircle(skill)) {
        result |= SKILL_EFFECT_ENEMY_CIRCLE;
    }
    if (skill->mStatusChange.mRates[0] != 0) {
        if ((float)skill->mStatusChange.mRates[0] > 0.0f) {
            result |= SKILL_EFFECT_ATTACK_UP;
        }
        result &= ~(SKILL_EFFECT_SUPPORT | SKILL_EFFECT_HASTE);
    }
    if ((skill->mFlags & db::Skill::FLAG_AURA) == db::Skill::FLAG_AURA) {
        result |= SKILL_EFFECT_AURA;
        result &= ~(SKILL_EFFECT_SUPPORT | SKILL_EFFECT_ATTACK_UP | SKILL_EFFECT_HASTE);
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_LEADER_COMMAND);
    }
    if ((skill->mFlags & db::Skill::FLAG_REFLECT_SHOTS) == db::Skill::FLAG_REFLECT_SHOTS &&
        skill->mStatusChange.mRates[0] == 0) {
        result |= SKILL_EFFECT_REFLECT_SHOTS;
        result &= ~(SKILL_EFFECT_HEAL | SKILL_EFFECT_SUPPORT | SKILL_EFFECT_ATTACK_UP | SKILL_EFFECT_HASTE);
    }
    if ((result & SKILL_EFFECT_HASTE) == SKILL_EFFECT_HASTE && (mType == TYPE_ENEMY || mStatus.HasTensionTime())) {
        result &= ~SKILL_EFFECT_HASTE;
    }
    return result;
}

// 0x801799BC
int CharaTask::GetBufferedSkillFlags() {
    int result = 0;
    for (BufferedSkill* skill = mBufferedSkills.begin(); skill != mBufferedSkills.end(); skill++) {
        result |= GetSkillBuffFlags(skill->mSkill, skill->mIsNotTarget);
    }
    return result;
}

// 0x80179A34
int CharaTask::GetIdNameNumber() const {
    if (mIdTable != 0) {
        return atoi(mIdTable->mFileName + 2) * 10000 + atoi(mIdTable->mFileName + 8) * 100 +
               atoi(mIdTable->mFileName + 11);
    }
    return 0;
}

// 0x80179AB4
int CharaTask::GetIdNameType() const {
    if (mIdTable != 0) {
        return GetCharaTypeFromName(mIdTable->mFileName);
    }
    return 0;
}

// 0x80179AD0
void CharaTask::SetModelAttributes(unsigned int attributes, int clear) {
    if (clear) {
        mModel.mAttributes &= ~attributes;
        if (mMainArms != 0) {
            mMainArms->mModel.mAttributes &= ~attributes;
            if (mSubArms != 0) {
                mSubArms->mModel.mAttributes &= ~attributes;
            }
        }
        Protector** equipment = mProtectorParts.begin();
        for (int i = 0; i < 8; i++, equipment++) {
            if (*equipment != 0) {
                (*equipment)->GetModel()->mAttributes &= ~attributes;
            }
        }
        for (unsigned int i = 0; i < mProtectors.size(); i++) {
            mProtectors[i]->mModel.mAttributes &= ~attributes;
        }
    } else {
        mModel.SetAttribute(attributes);
        if (mMainArms != 0) {
            mMainArms->mModel.SetAttribute(attributes);
            if (mSubArms != 0) {
                mSubArms->mModel.SetAttribute(attributes);
            }
        }
        Protector** equipment = mProtectorParts.begin();
        for (int i = 0; i < 8; i++, equipment++) {
            if (*equipment != 0) {
                (*equipment)->GetModel()->SetAttribute(attributes);
            }
        }
        for (unsigned int i = 0; i < mProtectors.size(); i++) {
            mProtectors[i]->mModel.SetAttribute(attributes);
        }
    }
}

// 0x80179D44
unsigned int CharaTask::GetColliMask() const {
    unsigned int mask = 0;
    if (mType == TYPE_PLAYER) {
        mask |= atn::ColliAttribute::FLAG_PASS_PLAYER;
    } else if (mType == TYPE_FRIEND) {
        mask |= atn::ColliAttribute::FLAG_PASS_FRIEND;
    } else if (mType == TYPE_ENEMY) {
        if (GameTask::instance_ == 0 || GameTask::instance_->mOption.mMapType != MapTask::MAP_TYPE_DUNGEON ||
            GameTask::instance_->mOption.mMapId != db::DUNGEON_CANNON_BASE ||
            GameTask::instance_->mOption.mMapSubId != 2) {
            mask |= atn::ColliAttribute::FLAG_PASS_ENEMY;
        }
    } else if (IsNpc()) {
        mask |= atn::ColliAttribute::FLAG_PASS_NPC;
    }
    if (mInWater) {
        mask |= atn::ColliAttribute::FLAG_PASS_WATER;
    }
    if (mIdTable != 0) {
        if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM208 ||
            mIdTable->mSpecialType == SpecialEnemyBase::TYPE_LAST_COCOON_IMAGO ||
            mIdTable->mSpecialType == SpecialEnemyBase::TYPE_LAST_COCOON_IMAGO_FINAL ||
            mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM206_MP ||
            (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM205 && fabsf(mMoveSpeed) < FLT_EPSILON)) {
            mask |= atn::ColliList::QUERY_ONLY_TREE;
        }
        if (mIdTable->mSpecialType == SpecialEnemyBase::TYPE_EM305_MP) {
            mask |= atn::ColliList::QUERY_NO_CHARA;
        }
        if (IsMpRaidMode() && mType == TYPE_ENEMY &&
            GameTask::instance_->mOption.mMapId == 3 &&
            GameTask::instance_->mOption.mMapSubId == 6) {
            mask |= atn::ColliList::QUERY_NO_CHARA;
        }
    }
    if (mBoss == 1) {
        mask |= atn::ColliAttribute::FLAG_PASS_BOSS;
    }
    if (mTransparent) {
        mask |= atn::ColliList::QUERY_NO_CHARA;
    }
    return mask;
}

// 0x80179EBC
bool CharaTask::CanPlayVoice(int voice) const {
    const Config* config = Config::instance_;
    if ((mType == TYPE_PLAYER && config->GetPlayerConfig().mPlayableVoice == 0) || IsFreezeTask() ||
        CheckFlag(CHARA_FLAG_UNTARGETABLE) ||
        mAiNo == 0) {
        return false;
    }
    if (mVoiceTable == 0) {
        return false;
    }
    if (voice != db::VoiceTable::VOICE_DEATH_1 && IsDead()) {
        return false;
    }
    if (mVoiceWait > 0 &&
        !(voice >= db::VoiceTable::VOICE_TENSION_MAX_1 && voice <= db::VoiceTable::VOICE_GAME_OVER_2) &&
        !(voice >= db::VoiceTable::VOICE_DEATH_1 && voice <= db::VoiceTable::VOICE_DEATH_2)) {
        if (voice == db::VoiceTable::VOICE_STRONG_ATTACK_1) {
            if (mLastVoice != db::VoiceTable::VOICE_ATTACK_1 && mLastVoice != db::VoiceTable::VOICE_ATTACK_2) {
                return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

// 0x80179F98
void CharaTask::SetLastVoice(int voice) {
    mLastVoice = voice;
    mVoiceWait = 90;
}

// 0x80179FA8
bool CharaTask::CanSlash() const {
    if (GameTask::instance_ == 0 || !GameTask::instance_->IsSlashEnabled()) {
        return false;
    }
    if (!CanAct()) {
        return false;
    }
    if (MP::Manager2::instance_ == 0 && !mStatus.IsLearnedSkill(db::SKILL_GROWTH_SLASH, 0)) {
        return false;
    }
    return HasSwordArms() && (GetParam()->mJobType == CharaParam::JOB_TYPE_SWORD ||
                              GetParam()->mJobType == CharaParam::JOB_TYPE_ARCHER);
}

// 0x8017A160
int CharaTask::GetHitEffectNo() {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl) {
        return mControl->GetHitEffectNo();
    }
    return 0;
}

// 0x8017A228
int CharaTask::GetDamageMotionNo(int isKnockdown) {
    if (mCtrlMode == CONTROL_MODE_PROGRAM && mControl) {
        return mControl->GetDamageMotionNo(isKnockdown);
    }
    return -1;
}

// 0x8017A300
void CharaTask::SetParam(CharaParam* param) {
    mParam = param;
    mStatus.CalcNakedParam();
    mStatus.CalcBaseParam();
}

// 0x8017A33C
void CharaTask::SetCarriedChara(CharaTask* chara, int release) {
    if (chara != 0) {
        mModel.SetMotion(3, MOTION_ID::CH_CARRY01, 1.0f, 1, 0, 0.1f, 1);
        chara->mAttachMatrix = mModel.GetNodeMatrix("spine");
        chara->mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
        chara->mCarried = 1;
    } else if (mCarriedChara != 0) {
        mModel.ClearMotion(3, 0.0f);
        if (release) {
            mCarriedChara->mAttachMatrix = 0;
            mCarriedChara->mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
            mCarriedChara->mCarried = 0;
        }
    }
    mCarriedChara = chara;
}

// 0x8017A450
int CharaTask::GetHitIndex() {
    if (mControl) {
        return mControl->GetHitIndex();
    }
    return 0;
}

// 0x8017A504
void CharaTask::StartSwim() {
    mCharaFlags |= CHARA_FLAG_SWIM;
    if (gmk::Ocean::GetInstance() != 0) {
        const atn::Matrix3x4* matrix = mModel.GetNodeMatrix(mNeckNodeNo);
        gmk::Ocean* ocean = gmk::Ocean::GetInstance();
        float height = matrix->GetTranslation().y - mPosition.y;
        atn::Vector3 position = ocean->GetWavePoint(mPosition);
        position.y -= height;
        mPrevPositions[0].y = position.y;
        mPrevPositions[1].y = position.y;
    }
}

// 0x8017A5D8
void CharaTask::SetAttractState(int enable) {
    if (mType != TYPE_ENEMY || (mCharaFlags & CHARA_FLAG_INVINCIBLE) == CHARA_FLAG_INVINCIBLE) {
        return;
    }
    if (enable && !mStatus.CheckCondition(CharaStatus::COND_HATE)) {
        mStatus.SetCondition(CharaStatus::COND_HATE, 0);
        if (mStatus.mHateAttLv <= 0) {
            mStatus.AddHateAttLv(1);
        }
        if (UsesAttractAi() && GetAiKind() == StrategyAi::AI_KIND_ARCHER_SWORD) {
            ChangeArms(1, 0, 0);
        }
        if (BattleTask::instance_ != 0) {
            atn::Color color;
            if (mStatus.IsJobMagic()) {
                color = atn::Color(Config::instance_->GetHateConfig().mLineColorMagic);
            } else if (mStatus.IsJobArcher()) {
                color = atn::Color(Config::instance_->GetHateConfig().mLineColorArcher);
            } else {
                color = atn::Color(Config::instance_->GetHateConfig().mLineColorSword);
            }
            BattleTask::instance_->PlayHateEfp(this, &mModel, color);
        }
        if (mAttractAiTime <= 0 && mBoss != 1) {
            mAttractAiTime = 450;
            if (IsChanting()) {
                ResetToDropDown();
            }
        }
        if (mAttractReactWait <= 0 && mBoss != 1) {
            mAttractReactWait = 240;
        }
    } else if (!enable && mStatus.CheckCondition(CharaStatus::COND_HATE)) {
        mStatus.ClearCondition(CharaStatus::COND_HATE);
        mStatus.mHateAttLv = 0;
        mStatus.mHateAttTime = 0.0f;
        mStatus.mHateAttRest = 0.0f;
        if (UsesAttractAi() && GetAiKind() == StrategyAi::AI_KIND_ARCHER_SWORD) {
            ChangeArms(0, 0, 0);
        }
    }
}

// 0x8017A9A8
bool CharaTask::UsesAttractAi() const {
    const Config* config = Config::instance_;
    int kind = GetAiKind();
    if (mAITables[2] != 0 && sAITableNumbers[kind] > 0) {
        bool change = false;
        switch (kind) {
            case StrategyAi::AI_KIND_SWORD:
                if ((mPointFlags & gs::NpcSetPoint::FLAG_KEEP_AI) != gs::NpcSetPoint::FLAG_KEEP_AI) {
                    change = true;
                }
                break;
            case StrategyAi::AI_KIND_ARCHER_SWORD:
                if (config->mAttractHate.mEnemyAIChange >= 1 &&
                    (mPointFlags & gs::NpcSetPoint::FLAG_KEEP_AI) != gs::NpcSetPoint::FLAG_KEEP_AI) {
                    change = true;
                }
                break;
            case StrategyAi::AI_KIND_ATTACK_MAGIC:
            case StrategyAi::AI_KIND_ATTACK_HEAL_MAGIC:
                if (config->mAttractHate.mEnemyAIChange >= 2) {
                    if ((mPointFlags & gs::NpcSetPoint::FLAG_KEEP_AI) != gs::NpcSetPoint::FLAG_KEEP_AI) {
                        if (!(0 < mAttractAiTime && mAttractAiTime <= 300)) {
                            change = true;
                        }
                    } else if (mAttractAiTime >= 445) {
                        change = true;
                    }
                    const db::Skill* skill =
                        mStatus.mSkillPacks[0].mSkillIds[0] > 0 ? db::GetSkill(mStatus.mSkillPacks[0].mSkillIds[0]) : 0;
                    if (skill != 0 && IsMagicCircle(skill) &&
                        (skill->mFlags & db::Skill::FLAG_POWERFUL) == db::Skill::FLAG_POWERFUL) {
                        change = false;
                    }
                }
                break;
            case StrategyAi::AI_KIND_HEAL_MAGIC:
            case StrategyAi::AI_KIND_SUPPORT_MAGIC:
                if (config->mAttractHate.mEnemyAIChange >= 3 && !(0 < mAttractAiTime && mAttractAiTime <= 300)) {
                    change = true;
                }
                break;
        }
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (change && player != 0) {
            bool same = mAIData.mAreaID == player->mAIData.mAreaID;
            if (kind == StrategyAi::AI_KIND_ARCHER_SWORD) {
                bool hasSword = mArms.size() > 1 && mArms[1]->GetParam()->mCategory == ArmsParam::CATEGORY_SWORD;
                if (same && hasSword) {
                    return true;
                }
                return false;
            }
            return same;
        }
    }
    return false;
}

// 0x8017ABD4
void CharaTask::SetAiTargetTable(int number) {
    mAITables[1] = FindAITable(mType, number);
}

// 0x8017AC08
int CharaTask::GetAiTargetTableNo() const {
    if (mAITables[1] != 0) {
        return mAITables[1]->mNumber;
    }
    return 0;
}

// 0x8017AC24
float CharaTask::GetSkillScale() const {
    return 1.0f;
}

// 0x8017AC2C
void CharaTask::PlayTensionMaxEfp() {
    BattleTask::instance_->PlayTensionMaxEfp(this, &mModel);
}

// 0x8017AC3C
void CharaTask::SetSeatChara(CharaTask* chara) {
    mSeatChara = chara;
}

// 0x8017AC44
void CharaTask::LeaveSeat(int clear) {
    if (mSeatChara != 0) {
        mVelocity.Set(0.0f, 0.0f, 0.0f);
        mInertia = 0.0f;
        ClearTwist();
        mAttachMatrix = 0;
        atn::Vector3 direction = GetDirection();
        atn::Matrix3x4 matrix = atn::RotMatrix('y', -1.5707964f);
        direction.Transform(matrix);
        direction *= 5.0f;
        mVelocity = direction;
        if (clear != 0) {
            mSeatChara = 0;
        }
    }
}

// 0x8017AD44
void CharaTask::AddUsedFiles(atn::SimpleVector<unsigned int>& files,
                             atn::SimpleVector<atn::CompositeIntensityTintMulti::Result*>& textures) {
    mModel.GetFileCrcs(files, textures);
    for (unsigned int i = 0; i < mArms.size(); i++) {
        mArms[i]->GetModelBase()->GetFileCrcs(files, textures);
    }
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->GetFileCrcs(files, textures);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        mProtectors[i]->mModel.GetFileCrcs(files, textures);
    }
    files.push_back(mMotionSetEx.GetFileNameCrc());
}

// 0x8017B0F8
bool CharaTask::HasWeakPoint(wchar_t* name) const {
    if (mParam != 0 && mParam->mWeakPointMessageId > 0 && GameTask::instance_ != 0) {
        const GameMessage* message = GameTask::instance_->mSystemMessages.GetMessage(mParam->mWeakPointMessageId);
        if (message != 0) {
            wcscpy(name, message->mText);
            return true;
        }
    }
    return false;
}

// 0x8017B16C
bool CharaTask::ChangesArmsInHideSecond() const {
    if (mType == TYPE_PLAYER && Config::instance_->mPlayer.mArcherChangesArmsInHide != 0 &&
        mParam->mJobType == CharaParam::JOB_TYPE_ARCHER) {
        return true;
    }
    if (mType == TYPE_PLAYER && mHasCrossbow) {
        return true;
    }
    return false;
}

// 0x8017B1C4
void CharaTask::SetPathPoints(const atn::SimpleVector<int>& points) {
    mPathIndex = -1;
    mPathPoints = points;
}

// 0x8017B3C0
bool CharaTask::CanMovePath() const {
    return (mAIData.mBattleMode == 0 || (mAIData.mPick.HasState() && !mAIData.mPick.IsNotSearching())) && mPathEnabled;
}

// 0x8017B434
void CharaTask::StartPathMove() {
    if (mPathPoints.size() < 2) {
        return;
    }
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return;
    }
    const gs::WarpPoint* nearest = 0;
    float nearestSquareDistance = 1.0e16f;
    for (unsigned int i = 0; i < mPathPoints.size(); i++) {
        const gs::WarpPoint* point = scene->FindPoint(mPathPoints[i]);
        if (point != 0) {
            float squareDistance = (point->mPosition - mPosition).GetSquareLength();
            if (squareDistance < nearestSquareDistance) {
                nearestSquareDistance = squareDistance;
                mPathIndex = i;
                nearest = point;
            }
        }
    }
    if (mPathIndex < 0) {
        return;
    }
    float squareDistance = (nearest->mPosition - mPosition).GetSquareLength();
    float range = GetCollisionRadius() * 1.2f;
    if (squareDistance < range * range) {
        mPathIndex = (mPathIndex + 1) % mPathPoints.size();
    }
    MoveToWarpPoint(mPathPoints[mPathIndex], CharaPointMove::FLAG_ANY_ROTATION);
}

// 0x8017BC4C
void CharaTask::ClearPathIndex() {
    mPathIndex = -1;
}

// 0x8017BC58
bool CharaTask::IsEnableKyoro() const {
    if (!IsLiving()) {
        return false;
    }
    if (mStatus.mBaseParam.CheckParamFlag(CharaParamBase::FLAG_NO_KYORO)) {
        return false;
    }
    if (mCtrlMode == CONTROL_MODE_PROGRAM) {
        switch (mCtrlModeSub) {
            case CTRL_SUB_KNOCKDOWN:
            case CTRL_SUB_GET_UP:
            case CTRL_SUB_REVIVAL:
            case CTRL_SUB_MAGIC_END:
            case CTRL_SUB_APPEAR:
            case CTRL_SUB_APPEAR_END:
            case CTRL_SUB_STONE:
            case CTRL_SUB_RESTORE_STONE:
            case CTRL_SUB_PARALYZED:
            case CTRL_SUB_RESTORE_PARALYZED:
            case CTRL_SUB_PIYO:
            case CTRL_SUB_RESTORE_PIYO:
            case CTRL_SUB_FALL_DEAD:
            case CTRL_SUB_SWAP_POS:
            case CTRL_SUB_DROP_DOWN:
            case CTRL_SUB_SLEEP:
            case CTRL_SUB_THROWN:
            case CTRL_SUB_JUMP_AT:
            case CTRL_SUB_GRAPPLE:
            case CTRL_SUB_GRAPPLED:
            case CTRL_SUB_GRAPPLE_THROWN:
            case CTRL_SUB_GRAPPLED_THROW:
            case CTRL_SUB_DAMAGE_LAST_ONE:
                return false;
        }
    }
    return true;
}

// 0x8017BDDC
void CharaTask::GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const {
    atn::Vector3 direction(shootDirection.x, 0.0f, shootDirection.z);
    if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
        direction.Normalize();
    }
    float angle = atn::NormalizeAngle((float)M_PI + atn::GetRotationFromDirection(direction).y);
    positions[3] = mPosition - direction;
    atn::Matrix3x4 matrix0 = atn::RotMatrixY(angle + atn::math::DegreeToRadian(150.0f) -
                                              atn::math::DegreeToRadian(80.0f) * RANDOM_RATE());
    positions[0] = positions[3] - direction * 30.0f +
                   atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f) * matrix0;
    atn::Matrix3x4 matrix1 = atn::RotMatrixY(angle + atn::math::DegreeToRadian(40.0f) -
                                              atn::math::DegreeToRadian(80.0f) * RANDOM_RATE());
    positions[1] = positions[3] - direction * 30.0f +
                   atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f) * matrix1;
    atn::Matrix3x4 matrix2 = atn::RotMatrixY(angle - atn::math::DegreeToRadian(70.0f) -
                                              atn::math::DegreeToRadian(80.0f) * RANDOM_RATE());
    positions[2] = positions[3] - direction * 30.0f +
                   atn::Vector3(0.0f, 0.0f, 10.0f * RANDOM_RATE() + 20.0f) * matrix2;
}

// 0x8017C4C4
atn::Vector3 CharaTask::GetMeteorCameraTargetPosition(float rotationY) const {
    atn::Vector3 target = mPosition + atn::Vector3(0.0f, GetCollisionHeight() * 0.6f, 0.0f);
    atn::Matrix3x4 matrix = atn::RotMatrix('y', rotationY);
    return target;
}

// 0x8017C52C
atn::Vector3 CharaTask::GetKagenuiTargetPosition(const CharaTask* attacker) const {
    atn::Vector3 target = GetTargetPosition(1);
    atn::Vector3 direction = mPosition - attacker->mPosition;
    if (direction.GetSquareLength() > 0.001f) {
        direction.Normalize();
    } else {
        direction.Set(0.0f, 0.0f, 1.0f);
    }
    atn::Vector3 result = target - direction * 15.0f;
    atn::ColliResult entry;
    for (unsigned int i = 0; i < 8; i++) {
        atn::Matrix3x4 matrix = atn::RotMatrixY((float)M_PI * i / 4.0f);
        atn::Vector3 side = direction * matrix;
        atn::Vector3 start;
        start = target;
        start.y += 5.0f;
        atn::Vector3 end = start - side * 20.0f;
        if (!atn::ColliList::instance_->FindSegmentHit(&entry, start, end, atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
            result = target - side * 15.0f;
            break;
        }
    }
    return result;
}

// 0x8017C7F8
void CharaTask::SetTransparent(int transparent) {
    if (mTransparent == transparent) {
        return;
    }
    mTransparent = transparent;
    int kind = mTransparent ? atn::Material::MODE_SEMI_Z_PRE_PASS : atn::Material::MODE_OPACITY;
    mModel.SetPixelMode(kind);
    for (unsigned int i = 0; i < mArms.size(); i++) {
        if (mArms[i] != 0) {
            mArms[i]->mModel.SetPixelMode(kind);
        }
    }
    for (unsigned int i = 0; i < 8; i++) {
        Protector*& part = mProtectorParts[i];
        if (part != 0) {
            part->GetModel()->SetPixelMode(kind);
        }
    }
    for (unsigned int i = 0; i < mProtectors.size(); i++) {
        mProtectors[i]->mModel.SetPixelMode(kind);
    }
}

// 0x8017C904
const char* CharaTask::GetCharaIdName() const {
    static char sName[32];
    sprintf(sName, "ch%04d_%02d", mCharaId / 100, mCharaId % 100);
    return sName;
}

// 0x8017C974
bool CharaTask::IsControlLocked() const {
    if (GameTask::Order() != 0 && GameTask::Order()->mControlLockTime > 0) {
        return true;
    }
    return (mCharaFlags & CHARA_FLAG_CONTROL_LOCK) != 0;
}

// 0x8017C9A0
bool CharaTask::GetControlLock() const {
    return (mCharaFlags & CHARA_FLAG_CONTROL_LOCK) != 0;
}

// 0x8017C9AC
atn::Vector3 CharaTask::GetNearestViewRayPoint() const {
    const atn::Camera& camera = GameTask::instance_ != 0 ? GameTask::instance_->GetCamera().mDrawCamera
                                                         : atn::RenderManager::instance_->GetCamera();
    atn::Vector3 direction = camera.GetDirection();
    atn::Vector3 start = camera.GetPosition();
    atn::Segment segment;
    segment.mStart = start;
    segment.mEnd = start + direction * 800.0f;
    atn::Vector3 result;
    atn::GetSquareDistance(mPosition, segment, &result);
    result += direction * 5.0f;
    return result;
}

// 0x8017CB2C
bool CharaTask::IsSummoned() const {
    return (mPointFlags & gs::NpcSetPoint::FLAG_SUMMONED) == gs::NpcSetPoint::FLAG_SUMMONED ||
           mCharaId == db::CHARA_ID_UNDEAD_MAGE_SKULL ||
           mCharaId == db::CHARA_ID_SUMMONED_GURG_HEALER || mCharaId == db::CHARA_ID_SUMMONED_GURG_GUARD;
}
