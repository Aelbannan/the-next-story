#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

// The atn headers stand before GameUI.h: WordWrap.h must name std::vector<std::wstring> before GameUI has its first
// vector (order of the texts of allocate at 0x8078C5E0).
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/Sphere.h"
#include "atn/StringUtil.h"
#include "atn/WordWrap.h"

#include "GameUI.h"
#include "GameUIInline.h"

#include "AIManager.h"
#include "Arms.h"
#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "ChaseManager.h"
#include "Config.h"
#include "CoopPlayers.h"
#include "EnemyManager.h"
#include "Event/Manager.h"
#include "FriendManager.h"
#include "GameMessageWindow.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameTextMessageWindow.h"
#include "HomeButtonMenu.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "SetConfig.h"
#include "SkillEffect.h"
#include "SkillEffectManager.h"
#include "SpecialEnemyBase.h"
#include "TacView.h"
#include "TeamAIManager.h"
#include "chr/ControlWall.h"
#include "db/CharaParam.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/MapLink.h"
#include "db/Skill.h"
#include "gs/ScenePoint.h"
#include "std/pair.h"

template <class T>
void SetJobAttrUv(T* task, const CharaParam* param);  // 0x803E6D4C, name descriptive
template <class T>
void SetJobUv(T* task, int job);  // 0x803E746C, name descriptive

GameUI* GameUI::instance_;

// Debug label "ChantTimeHalf": the times of the spells are shown in seconds of 60 instead of 30 frames.
static int sChantTimeHalf;

// Colours of the icons; the names are the labels of the debug folder.
static atn::Color sJobSoldier(1.0f, 217.0f / 255.0f, 51.0f / 255.0f, 0.0f);
static atn::Color sJobMagic(230.0f / 255.0f, 46.0f / 255.0f, 46.0f / 255.0f, 0.0f);
static atn::Color sJobHealer(125.0f / 255.0f, 125.0f / 255.0f, 125.0f / 255.0f, 0.0f);
static atn::Color sJobReverser(197.0f / 255.0f, 80.0f / 255.0f, 254.0f / 255.0f, 0.0f);
static atn::Color sJobArcher(197.0f / 255.0f, 80.0f / 255.0f, 254.0f / 255.0f, 0.0f);
static atn::Color sJobOthers(153.0f / 255.0f, 153.0f / 255.0f, 153.0f / 255.0f, 0.0f);
static atn::Color sJobGuard(125.0f / 255.0f, 125.0f / 255.0f, 125.0f / 255.0f, 0.0f);
static atn::Color sAttrFire(1.0f, 60.0f / 255.0f, 15.0f / 255.0f, 0.0f);
static atn::Color sAttrIce(10.0f / 255.0f, 10.0f / 255.0f, 1.0f, 0.0f);
static atn::Color sAttrForest(51.0f / 255.0f, 1.0f, 102.0f / 255.0f, 0.0f);
static atn::Color sAttrHoly(250.0f / 255.0f, 240.0f / 255.0f, 130.0f / 255.0f, 0.0f);
static atn::Color sAttrWind(167.0f / 255.0f, 248.0f / 255.0f, 1.0f, 0.0f);
static atn::Color sAttrDark(102.0f / 255.0f, 26.0f / 255.0f, 153.0f / 255.0f, 0.0f);
static atn::Color sAttrStar(153.0f / 255.0f, 27.0f / 255.0f, 27.0f / 255.0f, 0.0f);
static atn::Color sAttrBack(1.0f, 1.0f, 1.0f, 0.0f);
static atn::Color sAttrBack2(25.0f / 255.0f, 25.0f / 255.0f, 25.0f / 255.0f, 0.0f);

// Sounds of the bits of GameUI::mSoundFlags.
static const char* const sSoundNames[] = {
    "SE_UI001_012", "SE_UICOM_004", "SE_UICOM_001", "SE_UICOM_021", "SE_UICOM_026", "SE_UICOM_027", "SE_UI001_025",
    "SE_UI001_022", "SE_UI001_023", "SE_UI001_018", "SE_UI001_018", "SE_UI001_018", "SE_UI001_110", "SE_UI001_008",
};

// Seconds that a spell still takes, rounded up. The next two names are descriptive.
int GetChantSeconds(int time) {  // 0x803CE854, name descriptive
    if (sChantTimeHalf) {
        return time / 60 + 1;
    }
    return time / 30 + 1;
}

// Frame of the clock for the rest of the second.
int CalcChantFrame(int time) {  // 0x803CE8A8, name descriptive
    if (sChantTimeHalf) {
        return time % 60 / 2;
    }
    return time % 30;
}

// Order of the own side: by the type of the player, those without a type come last.
struct ComparePlayerInfo {
    bool operator()(const GameUI::PlayerInfo* a, const GameUI::PlayerInfo* b) const {
        int typeA = db::GetPlayerTypeFromCharaId(a->mChara->GetCharaId());
        int typeB = db::GetPlayerTypeFromCharaId(b->mChara->GetCharaId());
        if (typeA < 0 && typeB >= 0) {
            return false;
        }
        if (typeA >= 0 && typeB < 0) {
            return true;
        }
        if (typeA < 0 && typeB < 0) {
            return a->mChara->GetCharaId() < b->mChara->GetCharaId();
        }
        return typeA < typeB;
    }
};

GameUI* GameUI::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) GameUI(parent);
    }
    return instance_;
}

GameUI::GameUI(atn::Task* parent)
    : Task(parent), mDamageEffFrame(0.0f), mDamageEffRate(-1.0f), mIsReactionShineShown(0), mIsNewMapShown(0),
      mShownNewMapType(NEW_MAP_NONE), mNewMapType(NEW_MAP_NONE), mInfoBarFrame(0), mIsBattleLoaded(0), mResultFrame(0),
      mWeakpointOpen(0), mWeakpointLoop(0), mWeakpointText(0), mWeakpointTarget(0), mIsWeakpointTextShown(0),
      mWeakpointTextFrame(0), mAreaEffect(0), mTacViewTarget(0), mIsTacViewEffShown(0),
      mEventIconAction(ICON_ACTION_NONE),
      mEventIconState(EVENT_ICON_CLOSED), mMagic3(0), mBattleNoticeType(-1), mBattleNoticeFrame(0.0f), mTownOpen(0),
      mTownOpen2(0), mTownLoop(0), mTownState(TOWN_CLOSED), mSpeaker(0), mSeekSoundStep(0), mSoundFlags(0),
      mAccessIconSizeMin(1.0f), mAccessIconSizeMax(0.07f), mAccessIconDistMin(5.0f), mAccessIconDistMax(3000.0f),
      mCommandF(128.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f, 1.0f),
      mCommandB(10.0f / 255.0f, 10.0f / 255.0f, 128.0f / 255.0f, 1.0f),
      mWindF(128.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f, 1.0f),
      mWindB(10.0f / 255.0f, 10.0f / 255.0f, 1.0f, 1.0f), mEnHealF(0.0f, 0.0f, 0.0f, 1.0f),
      mEnHealB(19.0f / 255.0f, 59.0f / 255.0f, 23.0f / 255.0f, 1.0f),
      mFrHealB(220.0f / 255.0f, 220.0f / 255.0f, 200.0f / 255.0f, 1.0f),
      mFrFlameB(250.0f / 255.0f, 150.0f / 255.0f, 90.0f / 255.0f, 1.0f),
      mFrFreezeB(140.0f / 255.0f, 170.0f / 255.0f, 220.0f / 255.0f, 1.0f),
      mFrForestB(60.0f / 255.0f, 100.0f / 255.0f, 70.0f / 255.0f, 1.0f),
      mFrHolyB(250.0f / 255.0f, 240.0f / 255.0f, 130.0f / 255.0f, 1.0f),
      mCountDownColor0(1.0f, 180.0f / 255.0f, 0.0f, 0.0f),
      mCountDownColor1(0.0f, 180.0f / 255.0f, 80.0f / 255.0f, 0.0f),
      mCountDownColor2(1.0f, 100.0f / 255.0f, 100.0f / 255.0f, 0.0f),
      mCountDownColor3(90.0f / 255.0f, 90.0f / 255.0f, 90.0f / 255.0f, 0.0f),
      mCountDownColor2Alt(50.0f / 255.0f, 20.0f / 255.0f, 90.0f / 255.0f, 0.0f),
      mCountDownColor4(150.0f / 255.0f, 100.0f / 255.0f, 200.0f / 255.0f, 0.0f), mOnCursor(1.0f, 1.0f, 1.0f, 0.0f),
      mOnCursorShadow(85.0f / 255.0f, 112.0f / 255.0f, 206.0f / 255.0f, 1.0f) {
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 5; j++) {
            mOneshotDatas[i].mAnim[j] = 0;
        }
    }
    mOneshotParams.clear();

    mBossFrame = 0;
    for (int i = 0; i < 4; i++) {
        mBossHp[i] = 0;
    }
    mHpHeal = 0;
    mEnemyHealPopups.clear();
    mOverlookWaitFrame = 1;
    mCursorAngle = 0.0f;
    for (int i = 0; i < 32; i++) {
        mOverlookInfo[i] = 0;
        mOverlookCharas[i] = 0;
        mOverlookOrder[i] = i;
    }
    for (int i = 0; i < 8; i++) {
        mOverlookSkill[i] = 0;
        mOverlookEffects[i] = 0;
    }
    mCursor = 0;
    for (int i = 0; i < 8; i++) {
        mHp[i] = 0;
        mHpShine[i] = 0;
    }
    mPlayerHp = 0;
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 5; j++) {
            mHate[i][j] = 0;
        }
    }
    for (int i = 0; i < 6; i++) {
        mPointDown[i] = 0;
    }
    for (int i = 0; i < 2; i++) {
        mLeverOpen[i] = 0;
        mLeverLoop[i] = 0;
    }
    mLeverFrame = 0;
    mIsLeverShown = 0;
    mEventButtonLoop = 0;
    mEventButton = 0;
    mEventButtonFrame = 0;
    mIsEventButtonShown = 0;
    for (int i = 0; i < 12; i++) {
        mObjectLock[i] = 0;
    }
    mAspectEvent = 0;
    mObjectLockHit = 0;
    mTargetLockInfos.clear();
    mButtonROpen = 0;
    mButtonRClose = 0;
    mButtonArrow = 0;
    mButtonLOpen = 0;
    mButtonLClose = 0;
    for (int i = 0; i < 2; i++) {
        mReactionOpen[i] = 0;
        mReactionLoop[i] = 0;
        mReactionShine[i] = 0;
        mReactionArrow[i] = 0;
    }
    mIsReactionShineShown = 0;
    mSlashShine = 0;
    mSlashTargets.clear();
    mLeverRotate = 0;
    mPointSlash = 0;
    for (int i = 0; i < 4; i++) {
        mPointSlashes[i] = 0;
    }
    mPointWallSlash = 0;
    for (int i = 0; i < 4; i++) {
        mPointWallSlashes[i] = 0;
    }
    mSeekShineWaitFrame = 0;
    mMessageWindow = 0;
    mTextMessageWindow = 0;
    mNewFlashCount = 0;
    mNewFlashCountMax = 5;
    mNewFlashInfinity = 0;
    mRotateRing = 0;
    mWasRotateRingShown = 0;
    mIsRotateRingShown = 0;
    mRotateRingSize = 64.0f;
    mReplay.mAnimes[REPLAY_OPEN] = 0;
    mReplay.mAnimes[REPLAY_WAIT] = 0;
    mReplay.mAnimes[REPLAY_SHAKE_OPEN] = 0;
    mReplay.mAnimes[REPLAY_SHAKE_WAIT] = 0;
    mReplay.mAnimes[REPLAY_ON] = 0;
    mReplay.mAnimes[REPLAY_LOOP] = 0;
    mReplay.mAnimes[REPLAY_LOOP_OPEN] = 0;
    mReplay.mAnimes[REPLAY_REMAIN] = 0;
    for (int i = 0; i < 4; i++) {
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i] = 0;
    }
    for (int i = 0; i < 8; i++) {
        mAccessPointAnimes[i].mOpen = 0;
        mAccessPointAnimes[i].mLoop = 0;
    }
    mNearAccessPointNum = 0;
    mMapName = 0;
    mIsMapNameShown = 0;
    mMapNameId = 0;
    mMapNameTime = 45;
    mMapNameFrame = 0;
    mResultLvUp = 0;
    mResultNewSkill = 0;
    mResultChara = 0;
    mResultParamOpen = 0;
    mResultParamLoop = 0;
    mIsNewSkillListed = 0;
    mNewSkillIndex = 0;
    mNewSkillFrame = 0;
    mNewSkills.clear();
    mEventIconNewMapOpen = 0;
    mEventIconNewMapLoop = 0;
    mItemPop = 0;
    mItemAtari = 0;
    mMagicPointNum = 0;
    for (int i = 0; i < 10; i++) {
        mMagicPoint[i] = 0;
        mMagicSpeed[i] = 0;
        mMagicPointGiga[i] = 0;
    }
    mInfoBar = 0;
    memset(mBattleNotices, 0, sizeof(mBattleNotices));
    mCircleBreak = 0;
    mDiffuseParams.clear();
    mBarrierParams.clear();
    for (int i = 0; i < 4; i++) {
        mShield[i] = 0;
    }
    mLockOnTarget = 0;
    mLastLockOnTarget = 0;
    mLockOn = 0;
    mMusic = 0;
    mArenaClear = 0;
    ClearAccessPoints();
    ClearCurrentAccessPoint();
}

GameUI::~GameUI() {
    if (instance_ == this) {
        instance_ = 0;
    }
    CoopPlayers::Forget(this);
}

bool GameUI::Query() {
    if (IsChildTaskAllQueried()) {
        InitMindows();
        return true;
    }
    return false;
}

void GameUI::Execute() {
    UpdateTownPictures();

    if (mSeekShine != 0 && !mSeekShine->IsFreezeTask() && GameTask::Order() != 0 &&
        GameTask::Order()->GetCurrentScene() != 0 && GameTask::Order()->GetCurrentScene()->IsQueriedTask() &&
        GameTask::Order()->GetCurrentScene()->CountSeekTargets() > 0) {
        if (mSeekSoundStep == 0) {
            if (mSeekShine->GetTimer() >= 4.0f) {
                atn::SE::Play(sSoundNames[4], 0.6f, 0, -1);
                mSeekSoundStep++;
            }
        } else if (mSeekSoundStep % 2 == 1) {
            if (mSeekShine->GetTimer() < 4.0f) {
                mSeekSoundStep = (mSeekSoundStep + 1) % 14;
            }
        } else if (mSeekSoundStep % 2 == 0) {
            if (mSeekShine->GetTimer() >= 4.0f) {
                mSeekSoundStep = (mSeekSoundStep + 1) % 14;
            }
        }
    } else if (mSeekShineOpen == 0 || mSeekShineOpen->IsFreezeTask()) {
        mSeekSoundStep = 0;
    }

    for (EnemyHealPopup* popup = mEnemyHealPopups.begin(); popup != mEnemyHealPopups.end();) {
        popup->mFrame++;
        if (mHpHeal == 0 || popup->mFrame >= mHpHeal->GetLastFrame()) {
            popup->mValue = 0;
            popup->mChara = 0;
            mEnemyHealPopups.erase(popup);
        } else {
            popup++;
        }
    }

    if (mSoundFlags != 0) {
        for (int i = 0; i < 14; i++) {
            if ((mSoundFlags & (1 << i)) == (1 << i)) {
                float volume = 1.0f;
                if (i == 4) {
                    volume = 0.6f;
                } else if (i == 13) {
                    volume = 2.0f;
                }
                atn::SE::Play(sSoundNames[i], volume, 0, -1);
                mSoundFlags &= ~(1 << i);
            }
        }
    }
}

void GameUI::Draw() {}

void GameUI::InitMindows() {
    atn::MindowsFolder* folder = mMindowsFolder.CreateFolder("GameUI");
    folder->AddBool("ChantTimeHalf", &sChantTimeHalf, 0, 0);
    folder->AddColorRGB("Job_Soldier", &sJobSoldier, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Magic", &sJobMagic, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Healer", &sJobHealer, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Reverser", &sJobReverser, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Archer", &sJobArcher, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Others", &sJobOthers, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Job_Guard", &sJobGuard, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Fire", &sAttrFire, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Ice", &sAttrIce, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Forest", &sAttrForest, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Wind", &sAttrWind, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Holy", &sAttrHoly, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Dark", &sAttrDark, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Star", &sAttrStar, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Back", &sAttrBack, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Attr_Back2", &sAttrBack2, 0.0f, 1.0f, 1.0f, 0, 0);

    atn::MindowsFolder* cursor = folder->AddFolder("TacviewCursor");
    cursor->AddColorRGB("WindF", &mWindF, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("WindB", &mWindB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("CommandF", &mCommandF, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("CommandB", &mCommandB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("EnHealF", &mEnHealF, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("EnHealB", &mEnHealB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("FrHealB", &mFrHealB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("FrFlameB", &mFrFlameB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("FrFreezeB", &mFrFreezeB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("FrForestB", &mFrForestB, 0.0f, 1.0f, 1.0f, 0, 0);
    cursor->AddColorRGB("FrHolyB", &mFrHolyB, 0.0f, 1.0f, 1.0f, 0, 0);

    folder->AddInt("NewFlashCount", &mNewFlashCount, 0, 999, 1, 0, 0);
    folder->AddInt("NewFlashCountMax", &mNewFlashCountMax, 0, 999, 1, 0, 0);
    folder->AddBool("NewFlashInfinity", &mNewFlashInfinity, 0, 0);
    folder->AddColorRGB("OnCursor", &mOnCursor, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddColorRGB("OnCursorShadow", &mOnCursorShadow, 0.0f, 1.0f, 1.0f, 0, 0);
    folder->AddFloat("AccessIconSizeMin", &mAccessIconSizeMin, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("AccessIconSizeMax", &mAccessIconSizeMax, 0.0f, 1.0f, 0.01f, 0, 0);
    folder->AddFloat("AccessIconDistMin", &mAccessIconDistMin, 0.0f, 100000.0f, 0.01f, 0, 0);
    folder->AddFloat("AccessIconDistMax", &mAccessIconDistMax, 0.0f, 100000.0f, 0.01f, 0, 0);
}

void GameUI::LoadCommonLayouts() {
    mPlayer.mHpmp = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_hpmp.d2a");
    mPlayer.mHpmp->SetTaskPause(1);
    mPlayer.mTpShine = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_tp_shine.d2a");
    mPlayer.mTpShine->SetTaskPause(1);
    if (MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetLifeRule() == 0) {
        mPlayer.mLv = 0;
    } else {
        mPlayer.mLv = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_lv.d2a");
        mPlayer.mLv->SetTaskPause(1);
    }
    mPlayer.mIconHelpLoop = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_icon_help_loop.d2a");
    mPlayer.mIconHelpLoop->SetTaskPause(1);
    if (MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetLifeRule() == 0) {
        mPlayer.mLast = 0;
    } else {
        mPlayer.mLast = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_last.d2a");
        mPlayer.mLast->SetTaskPause(1);
    }
    mPlayer.mHeal = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_heal.d2a");
    mPlayer.mHeal->SetTaskPause(1);
    mPlayer.mIconHateLoop = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_icon_hate_loop.d2a");
    mPlayer.mIconHateLoop->SetTaskPause(1);
    mPlayer.mWindShine = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_wind_shine.d2a");
    mPlayer.mWindShine->SetTaskPause(1);
    mPlayer.mLvup = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_player_lvup.d2a");
    mPlayer.mLvup->SetTaskPause(1);

    for (int i = 0; i < 6; i++) {
        mFriends[i].mHpmp = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_hpmp.d2a");
        mFriends[i].mHpmp->SetTaskPause(1);
        mFriends[i].mTpShine = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_tp_shine.d2a");
        mFriends[i].mTpShine->SetTaskPause(1);
        if (MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetLifeRule() == 0) {
            mFriends[i].mLv = 0;
        } else {
            mFriends[i].mLv = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_lv.d2a");
            mFriends[i].mLv->SetTaskPause(1);
        }
        mFriends[i].mIconHelpLoop = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_icon_help_loop.d2a");
        mFriends[i].mIconHelpLoop->SetTaskPause(1);
        if (MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->GetLifeRule() == 0) {
            mFriends[i].mLast = 0;
        } else {
            mFriends[i].mLast = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_last.d2a");
            mFriends[i].mLast->SetTaskPause(1);
        }
        mFriends[i].mHeal = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_heal.d2a");
        mFriends[i].mHeal->SetTaskPause(1);
        mFriends[i].mLvup = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_lvup.d2a");
        mFriends[i].mLvup->SetTaskPause(1);
        mOneshotDatas[i].mMagStart = atn::D2A_TaskInstance::SetTask(this, "data/d2anime/ui_friend_icon_mag_start.d2a");
        mOneshotDatas[i].mMagStart->SetTaskPause(0);
        mOneshotDatas[i].mDefault = atn::D2A_TaskInstance::SetTask(this, "data/d2anime/ui_friend_icon_default.d2a");
        mOneshotDatas[i].mDefault->SetTaskPause(0);
        for (int j = 0; j < 5; j++) {
            if (j == 0) {
                mOneshotDatas[i].mAnim[j] = mOneshotDatas[i].mMagStart;
            } else if (j == 1) {
                mOneshotDatas[i].mAnim[j] =
                    atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_friend_icon_mag_broken.d2a");
                mOneshotDatas[i].mAnim[j]->SetTaskPause(1);
            } else {
                mOneshotDatas[i].mAnim[j] = mOneshotDatas[i].mDefault;
            }
        }
    }

    mHpHeal = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_hp_heal.d2a", 0);
    mHpHeal->SetTaskPause(1);
    mHpHeal->SetVisible(0);
    for (int i = 0; i < 8; i++) {
        mHp[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_hp.d2a");
        mHp[i]->SetTaskPause(1);
        mHpShine[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_hp_shine.d2a");
        mHpShine[i]->SetTaskPause(1);
    }
    mPlayerHp = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_hp.d2a", 0);
    mPlayerHp->SetTaskPause(1);
    mBossFrame = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_boss_frame.d2a", 0);
    mBossFrame->SetTaskPause(1);
    for (int i = 0; i < 4; i++) {
        mBossHp[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_boss_hp.d2a");
        mBossHp[i]->SetTaskPause(1);
    }
    for (int i = 0; i < 6; i++) {
        mPointDown[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_point_down_op.d2a");
        mPointDown[i]->SetTaskPause(1);
    }
    mLeverOpen[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lever_open.d2a", 0);
    mLeverOpen[0]->SetTaskPause(1);
    mLeverLoop[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lever_roop.d2a", 0);
    mLeverLoop[0]->SetTaskPause(1);
    mLeverOpen[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lever_open.d2a", 0);
    mLeverOpen[1]->SetTaskPause(1);
    mLeverLoop[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lever_roop.d2a", 0);
    mLeverLoop[1]->SetTaskPause(1);
    mEventButtonLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_button_loop.d2a", 0);
    mEventButtonLoop->SetTaskPause(1);
    mEventButton = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_button.d2a", 0);
    mEventButton->SetTaskPause(1);
    for (int i = 0; i < 12; i++) {
        mObjectLock[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_object_lock.d2a");
        mObjectLock[i]->SetTaskPause(1);
    }
    mAspectEvent = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_aspect_event.d2a", 0);
    mAspectEvent->SetTaskPause(1);
    mObjectLockHit = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_object_lock_hit.d2a", 0);
    mObjectLockHit->SetTaskPause(1);
    mButtonROpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_r_op.d2a", 0);
    mButtonROpen->SetTaskPause(1);
    mButtonRClose = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_r_cl.d2a", 0);
    mButtonRClose->SetTaskPause(1);
    mButtonArrow = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_arrow_loop.d2a", 0);
    mButtonArrow->SetTaskPause(1);
    mButtonLOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_l_op.d2a", 0);
    mButtonLOpen->SetTaskPause(1);
    mButtonLClose = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_l_cl.d2a", 0);
    mButtonLClose->SetTaskPause(1);
    mReactionOpen[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction_opcl.d2a", 0);
    mReactionOpen[0]->SetTaskPause(1);
    mReactionLoop[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction_loop.d2a", 0);
    mReactionLoop[0]->SetTaskPause(1);
    mReactionShine[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction_shine.d2a", 0);
    mReactionShine[0]->SetTaskPause(1);
    mReactionArrow[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_arrow_loop.d2a", 0);
    mReactionArrow[0]->SetTaskPause(1);
    mReactionOpen[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction2_opcl.d2a", 0);
    mReactionOpen[1]->SetTaskPause(1);
    mReactionLoop[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction2_loop.d2a", 0);
    mReactionLoop[1]->SetTaskPause(1);
    mReactionShine[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction2_shine.d2a", 0);
    mReactionShine[1]->SetTaskPause(1);
    mReactionArrow[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_arrow2_loop.d2a", 0);
    mReactionArrow[1]->SetTaskPause(1);
    mSeekShineOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_action_seek_shine_op.d2a", 0);
    mSeekShineOpen->SetTaskPause(1);
    mSeekShine = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_action_seek_shine.d2a", 0);
    mSeekShine->SetTaskPause(1);
    mMessageWindow = GameMessageWindow::SetTask(this);
    mTextMessageWindow = GameTextMessageWindow::SetTask(this);
    for (int i = 0; i < 8; i++) {
        mAccessPointAnimes[i].mOpen = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_access_point_op.d2a", 1);
        mAccessPointAnimes[i].mOpen->SetTaskPause(1);
        mAccessPointAnimes[i].mLoop = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_access_point_loop.d2a", 1);
        mAccessPointAnimes[i].mLoop->SetTaskPause(1);
        mAccessPointAnimes[i].mHostileOpen =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_hostile_opcl.d2a", 1);
        mAccessPointAnimes[i].mHostileOpen->SetTaskPause(1);
        mAccessPointAnimes[i].mHostileLoop =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_hostile_loop.d2a", 1);
        mAccessPointAnimes[i].mHostileLoop->SetTaskPause(1);
        mAccessPointAnimes[i].mLargeOpen =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_large_opcl.d2a", 1);
        mAccessPointAnimes[i].mLargeOpen->SetTaskPause(1);
        mAccessPointAnimes[i].mLargeLoop =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_large_loop.d2a", 1);
        mAccessPointAnimes[i].mLargeLoop->SetTaskPause(1);
        mAccessPointAnimes[i].mEventOpen =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_ev_opcl_test.d2a", 1);
        mAccessPointAnimes[i].mEventOpen->SetTaskPause(1);
        mAccessPointAnimes[i].mEventLoop =
            atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_event_icon_ev_loop_test.d2a", 1);
        mAccessPointAnimes[i].mEventLoop->SetTaskPause(1);
    }
    mMapName = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_bashohyouji.d2a", 0);
    mMapName->SetTaskPause(1);
    mNewMapOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_icon_new_map_opcl.d2a", 0);
    mNewMapOpen->SetTaskPause(1);
    mNewMapLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_icon_new_map_loop.d2a", 0);
    mNewMapLoop->SetTaskPause(1);
    mInfoBar = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info_bar.d2a", 0);
    mInfoBar->SetTaskPause(1);
    mItemPop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_item_pop.d2b", 0);
    mItemPop->SetTaskPause(1);
    mItemAtari = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_item_atari.d2b", 0);
    mItemAtari->SetTaskPause(1);
    mMusic = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_music.d2b", 0);
    mMusic->SetTaskPause(1);
    SetCommonHudAnchors();
}

// Those that are not here keep their size: rings and signs that fit something in the world, prompts of quick
// reactions in the middle of the picture, messages, results and what covers the picture.
void GameUI::SetCommonHudAnchors() {
    using tns::hud::HudAnchor;
    const auto set = [](auto* task, const HudAnchor& anchor) {
        if (task != 0) {
            task->SetHudAnchor(anchor);
        }
    };
    SetPartyHudAnchors(tns::hud::PARTY_MAX_FRIENDS);

    const HudAnchor basePoint = {HudAnchor::VARIABLE, 0.0f, 0.0f, "base_point"};
    set(mHpHeal, basePoint);
    set(mPlayerHp, basePoint);
    for (int i = 0; i < 8; i++) {
        set(mHp[i], basePoint);
        set(mHpShine[i], basePoint);
    }
    for (atn::D2A_TaskInstance* task : mPointDown) {
        set(task, basePoint);
    }

    const HudAnchor basePos = {HudAnchor::VARIABLE, 0.0f, 0.0f, "basePos"};
    for (int i = 0; i < 2; i++) {
        set(mReactionOpen[i], basePos);
        set(mReactionLoop[i], basePos);
        set(mReactionShine[i], basePos);
        set(mReactionArrow[i], basePos);
    }
    const HudAnchor itemPosition = {HudAnchor::VARIABLE, 0.0f, 0.0f, "pos0001(1)"};
    set(mItemPop, itemPosition);
    set(mItemAtari, itemPosition);

    // The upper edge of the button help, which is right below the panels of a full party
    const HudAnchor bottomLeft = {HudAnchor::FIXED, 27.0f, 358.0f};
    set(mButtonLOpen, bottomLeft);
    set(mButtonLClose, bottomLeft);
    set(mSeekShineOpen, bottomLeft);
    set(mSeekShine, bottomLeft);
    const HudAnchor bottomRight = {HudAnchor::FIXED, 613.0f, 358.0f};
    set(mButtonROpen, bottomRight);
    set(mButtonRClose, bottomRight);
    set(mButtonArrow, bottomRight);

    const HudAnchor boss = {HudAnchor::FIXED, 588.0f, 36.0f};
    set(mBossFrame, boss);
    for (atn::D2A_TaskInstance* task : mBossHp) {
        set(task, boss);
    }

    const HudAnchor bottom = {HudAnchor::EDGE, 320.0f, 448.0f};
    set(mInfoBar, bottom);
}

void GameUI::SetPartyHudAnchors(int friends) {
    tns::hud::HudAnchor anchor = {tns::hud::HudAnchor::FIXED, tns::hud::PARTY_X, tns::hud::PARTY_Y};
    anchor.mMaxScale = tns::hud::getPartyMaxScale(friends);
    const auto set = [&](PlayerInfo& info) {
        for (atn::D2A_TaskInstance* task : {info.mHpmp, info.mTpShine, info.mLv, info.mIconHelpLoop, info.mLast,
                                            info.mHeal, info.mIconHateLoop, info.mWindShine, info.mLvup}) {
            if (task != 0) {
                task->SetHudAnchor(anchor);
            }
        }
    };
    set(mPlayer);
    for (int i = 0; i < 6; i++) {
        set(mFriends[i]);
        for (atn::D2A_TaskInstance* task : mOneshotDatas[i].mAnim) {
            if (task != 0) {
                task->SetHudAnchor(anchor);
            }
        }
    }
    mPartyHudFriends = friends;
}

void GameUI::SetBattleHudAnchors() {
    using tns::hud::HudAnchor;
    const HudAnchor basePoint = {HudAnchor::VARIABLE, 0.0f, 0.0f, "basePoint"};
    for (int i = 0; i < 10; i++) {
        mMagicPoint[i]->SetHudAnchor(basePoint);
        mMagicSpeed[i]->SetHudAnchor(basePoint);
        mMagicPointGiga[i]->SetHudAnchor(basePoint);
    }
    for (int i = 0; i < 32; i++) {
        mOverlookInfo[i]->SetHudAnchor(basePoint);
    }
    mMagic3->SetHudAnchor(basePoint);
    mLockOn->SetHudAnchor(basePoint);
    const HudAnchor areaPoint = {HudAnchor::VARIABLE, 0.0f, 0.0f, "base_point"};
    for (int i = 0; i < 8; i++) {
        mOverlookSkill[i]->SetHudAnchor(areaPoint);
    }
    for (int i = 0; i < 4; i++) {
        mShield[i]->SetHudAnchor(areaPoint);
    }
}

void GameUI::LoadBattleLayouts() {
    if (mIsBattleLoaded != 0) {
        return;
    }
    mIsBattleLoaded = 1;

    mIconMark2.LoadRequest("data/texture/icon_mark2.texture");
    mIconMark2Shine.LoadRequest("data/texture/icon_mark2_shine.texture");
    mIconMark.LoadRequest("data/texture/icon_mark.texture");
    mIconMarkShine.LoadRequest("data/texture/icon_mark_shine.texture");
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 5; j++) {
            mHate[i][j] = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/ui_hate_slow2.d2a", 1);
            mHate[i][j]->SetTaskPause(1);
        }
    }
    for (int i = 0; i < 10; i++) {
        mMagicPoint[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_magic_point.d2a");
        mMagicPoint[i]->SetTaskPause(1);
        mMagicSpeed[i] = atn::D2A_TaskInstanceLittle::SetTask(this, "/data/d2anime/ui_magic_speed.d2a");
        mMagicSpeed[i]->SetTaskPause(1);
        mMagicPointGiga[i] = atn::D2A_TaskInstanceLittle::SetTask(this, "/data/d2anime/ui_magic_point_giga.d2a");
        mMagicPointGiga[i]->SetTaskPause(1);
    }
    for (int i = 0; i < 32; i++) {
        mOverlookInfo[i] = atn::D2A_TaskInstanceFBig::SetTask(this, "data/d2anime/ui_overlook_info.d2a");
        mOverlookInfo[i]->SetTaskPause(1);
        mOverlookCharas[i] = 0;
        mOverlookOrder[i] = i;
    }
    for (int i = 0; i < 8; i++) {
        mOverlookSkill[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_overlook_skill.d2a");
        mOverlookSkill[i]->SetTaskPause(1);
        mOverlookEffects[i] = 0;
    }
    mCursor = atn::D2A_Task::SetTask(this, "data/d2anime/ui_cursor.d2a", 0);
    mCursor->SetTaskPause(1);
    mRotateRing = atn::D2A_Task::SetTask(this, "/data/d2anime/icon_rotta_ring.d2a", 0);
    mRotateRing->SetTaskPause(1);
    mSlashShine = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_slash_shine.d2a", 0);
    mSlashShine->SetTaskPause(1);
    mLeverRotate = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lever_rotate.d2a", 0);
    mLeverRotate->SetTaskPause(1);
    mPointSlash = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_point_slash.d2a", 0);
    mPointSlash->SetTaskPause(1);
    for (int i = 0; i < 4; i++) {
        mPointSlashes[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_point_slash.d2a");
        mPointSlashes[i]->SetTaskPause(1);
    }
    mPointWallSlash = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_point_slash.d2a", 0);
    mPointWallSlash->SetTaskPause(1);
    for (int i = 0; i < 4; i++) {
        mPointWallSlashes[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_point_slash.d2a");
        mPointWallSlashes[i]->SetTaskPause(1);
    }
    mReplay.mAnimes[REPLAY_OPEN] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_open.d2a", 0);
    mReplay.mAnimes[REPLAY_OPEN]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_WAIT] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_wait.d2a", 0);
    mReplay.mAnimes[REPLAY_WAIT]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_SHAKE_OPEN] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_shake_open.d2a", 0);
    mReplay.mAnimes[REPLAY_SHAKE_OPEN]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_SHAKE_WAIT] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_shake_wait.d2a", 0);
    mReplay.mAnimes[REPLAY_SHAKE_WAIT]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_ON] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_on.d2a", 0);
    mReplay.mAnimes[REPLAY_ON]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_LOOP] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_loop.d2a", 0);
    mReplay.mAnimes[REPLAY_LOOP]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_LOOP_OPEN] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_replay_loop_open.d2a", 0);
    mReplay.mAnimes[REPLAY_LOOP_OPEN]->SetTaskPause(1);
    mReplay.mAnimes[REPLAY_REMAIN] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_remain.d2a", 0);
    mReplay.mAnimes[REPLAY_REMAIN]->SetTaskPause(1);
    for (int i = 0; i < 4; i++) {
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i] = atn::D2A_Task::SetTask(this, "data/d2anime/ui_remain_list.d2a", 0);
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->SetTaskPause(1);
    }
    mResultLvUp = atn::D2A_Task::SetTask(this, "data/d2anime/ui_result_LvUPchara_op_xx.d2a", 0);
    mResultLvUp->SetTaskPause(1);
    mResultNewSkill = atn::D2A_Task::SetTask(this, "data/d2anime/ui_result_newskill.d2a", 0);
    mResultNewSkill->SetTaskPause(1);
    mResultParamOpen = atn::D2A_Task::SetTask(this, "data/d2anime/ui_result_param_op.d2a", 0);
    mResultParamOpen->SetTaskPause(1);
    mResultParamLoop = atn::D2A_Task::SetTask(this, "data/d2anime/ui_result_param_loop.d2a", 0);
    mResultParamLoop->SetTaskPause(1);
    mWeakpointOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_weakpoint_btn_opcl.d2a", 0);
    mWeakpointOpen->SetTaskPause(1);
    mWeakpointLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_weakpoint_btn_loop.d2a", 0);
    mWeakpointLoop->SetTaskPause(1);
    mWeakpointText = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_weakpoint_text.d2a", 0);
    mWeakpointText->SetTaskPause(1);
    mAreaStartEff.LoadRequest("data/eff/ef_ui006e_01.eff");
    mAreaEndEff.LoadRequest("data/eff/ef_ui006d_01.eff");
    mTacViewStartEffs[0].LoadRequest("data/eff/ef_ui014e_01.eff");
    mTacViewEndEffs[0].LoadRequest("data/eff/ef_ui014d_01.eff");
    mTacViewStartEffs[1].LoadRequest("data/eff/ef_ui015e_01.eff");
    mTacViewEndEffs[1].LoadRequest("data/eff/ef_ui015d_01.eff");
    mTacViewStartEffs[2].LoadRequest("data/eff/ef_ui016e_01.eff");
    mTacViewEndEffs[2].LoadRequest("data/eff/ef_ui016d_01.eff");
    mTacViewStartEffs[3].LoadRequest("data/eff/ef_ui017e_01.eff");
    mTacViewEndEffs[3].LoadRequest("data/eff/ef_ui017d_01.eff");
    mEventIconNewMapOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_icon_new_map_opcl.d2a", 0);
    mEventIconNewMapOpen->SetTaskPause(1);
    mEventIconNewMapLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_icon_new_map_loop.d2a", 0);
    mEventIconNewMapLoop->SetTaskPause(1);
    mMagic3 = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_magic_3.d2b", 0);
    mMagic3->SetTaskPause(1);
    mBattleNotices[NOTICE_INCOMING_ENEMY] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_in_coming_enemy.d2b", 0);
    mBattleNotices[NOTICE_STRONG_ENEMY] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_strong_enemy.d2b", 0);
    mBattleNotices[NOTICE_TENSION_MAX] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_tension_max.d2b", 0);
    for (int i = 0; i < 3; i++) {
        if (mBattleNotices[i] != 0) {
            mBattleNotices[i]->SetTaskPause(1);
        }
    }
    mCircleBreak = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_circle_break.d2b", 0);
    mCircleBreak->SetTaskPause(1);
    for (int i = 0; i < 4; i++) {
        mShield[i] = atn::D2A_TaskInstanceLittle::SetTask(this, "/data/d2anime/ui_sield.d2a");
        mShield[i]->SetTaskPause(1);
    }
    mLockOn = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_lockon.d2b", 0);
    mLockOn->SetTaskPause(1);
    mArenaClear = atn::D2A_Task::SetTask(this, "/data/d2anime/arena_clear_xx.d2b", 0);
    mArenaClear->SetTaskPause(1);
    SetBattleHudAnchors();
}

void GameUI::ReleaseBattleLayouts() {
    if (mIsBattleLoaded == 0) {
        return;
    }
    mIsBattleLoaded = 0;

    mIconMark2.Release();
    mIconMark2Shine.Release();
    mIconMark.Release();
    mIconMarkShine.Release();
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 5; j++) {
            mHate[i][j]->DeleteTask();
            mHate[i][j] = 0;
        }
    }
    for (int i = 0; i < 10; i++) {
        mMagicPoint[i]->DeleteTask();
        mMagicPoint[i] = 0;
        mMagicSpeed[i]->DeleteTask();
        mMagicSpeed[i] = 0;
        mMagicPointGiga[i]->DeleteTask();
        mMagicPointGiga[i] = 0;
    }
    for (int i = 0; i < 32; i++) {
        mOverlookInfo[i]->DeleteTask();
        mOverlookInfo[i] = 0;
        mOverlookCharas[i] = 0;
        mOverlookOrder[i] = i;
    }
    for (int i = 0; i < 8; i++) {
        mOverlookSkill[i]->DeleteTask();
        mOverlookSkill[i] = 0;
        mOverlookEffects[i] = 0;
    }
    mCursor->DeleteTask();
    mCursor = 0;
    mRotateRing->DeleteTask();
    mRotateRing = 0;
    mSlashShine->DeleteTask();
    mSlashShine = 0;
    mLeverRotate->DeleteTask();
    mLeverRotate = 0;
    mPointSlash->DeleteTask();
    mPointSlash = 0;
    for (int i = 0; i < 4; i++) {
        mPointSlashes[i]->DeleteTask();
        mPointSlashes[i] = 0;
    }
    mPointWallSlash->DeleteTask();
    mPointWallSlash = 0;
    for (int i = 0; i < 4; i++) {
        mPointWallSlashes[i]->DeleteTask();
        mPointWallSlashes[i] = 0;
    }
    mReplay.mAnimes[REPLAY_OPEN]->DeleteTask();
    mReplay.mAnimes[REPLAY_OPEN] = 0;
    mReplay.mAnimes[REPLAY_WAIT]->DeleteTask();
    mReplay.mAnimes[REPLAY_WAIT] = 0;
    mReplay.mAnimes[REPLAY_SHAKE_OPEN]->DeleteTask();
    mReplay.mAnimes[REPLAY_SHAKE_OPEN] = 0;
    mReplay.mAnimes[REPLAY_SHAKE_WAIT]->DeleteTask();
    mReplay.mAnimes[REPLAY_SHAKE_WAIT] = 0;
    mReplay.mAnimes[REPLAY_ON]->DeleteTask();
    mReplay.mAnimes[REPLAY_ON] = 0;
    mReplay.mAnimes[REPLAY_LOOP]->DeleteTask();
    mReplay.mAnimes[REPLAY_LOOP] = 0;
    mReplay.mAnimes[REPLAY_LOOP_OPEN]->DeleteTask();
    mReplay.mAnimes[REPLAY_LOOP_OPEN] = 0;
    mReplay.mAnimes[REPLAY_REMAIN]->DeleteTask();
    mReplay.mAnimes[REPLAY_REMAIN] = 0;
    for (int i = 0; i < 4; i++) {
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->DeleteTask();
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i] = 0;
    }
    mResultLvUp->DeleteTask();
    mResultLvUp = 0;
    mResultNewSkill->DeleteTask();
    mResultNewSkill = 0;
    mResultParamOpen->DeleteTask();
    mResultParamOpen = 0;
    mResultParamLoop->DeleteTask();
    mResultParamLoop = 0;
    mIsResultParamDrawn = 0;
    mIsResultKept = 0;
    mWeakpointOpen->DeleteTask();
    mWeakpointOpen = 0;
    mWeakpointLoop->DeleteTask();
    mWeakpointLoop = 0;
    mWeakpointText->DeleteTask();
    mWeakpointText = 0;
    mAreaStartEff.Destroy();
    mAreaEndEff.Destroy();
    for (int i = 0; i < 4; i++) {
        mTacViewStartEffs[i].Destroy();
        mTacViewEndEffs[i].Destroy();
    }
    mEventIconNewMapOpen->DeleteTask();
    mEventIconNewMapOpen = 0;
    mEventIconNewMapLoop->DeleteTask();
    mEventIconNewMapLoop = 0;
    mMagic3->DeleteTask();
    mMagic3 = 0;
    for (int i = 0; i < 3; i++) {
        if (mBattleNotices[i] != 0) {
            mBattleNotices[i]->DeleteTask();
            mBattleNotices[i] = 0;
        }
    }
    if (mCircleBreak != 0) {
        mCircleBreak->DeleteTask();
        mCircleBreak = 0;
    }
    for (int i = 0; i < 4; i++) {
        if (mShield[i] != 0) {
            mShield[i]->DeleteTask();
            mShield[i] = 0;
        }
    }
    if (mLockOn != 0) {
        mLockOn->DeleteTask();
        mLockOn = 0;
    }
    if (mArenaClear != 0) {
        mArenaClear->DeleteTask();
        mArenaClear = 0;
    }
}

int GameUI::IsLoadingLayouts() {
    int isLoading = 0;
    if (mIsBattleLoaded != 0) {
        if (mIconMark2.IsLoading() || mIconMark2Shine.IsLoading() || mIconMark.IsLoading() ||
            mIconMarkShine.IsLoading()) {
            isLoading = 1;
        }
        for (int i = 0; i < 4; i++) {
            if (mTacViewStartEffs[i].IsLoading() || mTacViewEndEffs[i].IsLoading()) {
                isLoading = 1;
            }
        }
    }
    if (!IsChildTaskAllQueried()) {
        isLoading = 1;
    }
    return isLoading;
}

void GameUI::StopCommonLayouts() {
    mPlayer.mHpmp->SetTaskPause(0);
    mPlayer.mHpmp->FreezeTask();
    mPlayer.mTpShine->SetTaskPause(0);
    mPlayer.mTpShine->FreezeTask();
    if (mPlayer.mLv != 0) {
        mPlayer.mLv->SetTaskPause(0);
        mPlayer.mLv->SetLoop(0);
        mPlayer.mLv->FreezeTask();
    }
    mPlayer.mIconHelpLoop->SetTaskPause(0);
    mPlayer.mIconHelpLoop->FreezeTask();
    if (mPlayer.mLast != 0) {
        mPlayer.mLast->SetTaskPause(0);
        mPlayer.mLast->FreezeTask();
    }
    mPlayer.mHeal->SetTaskPause(0);
    mPlayer.mHeal->SetLoop(0);
    mPlayer.mHeal->FreezeTask();
    mPlayer.mLvup->SetTaskPause(0);
    mPlayer.mLvup->SetLoop(0);
    mPlayer.mLvup->SetTimerEnd();
    mPlayer.mLvup->FreezeTask();
    mPlayer.mIconHateLoop->SetTaskPause(0);
    mPlayer.mIconHateLoop->FreezeTask();
    mPlayer.mWindShine->SetTaskPause(0);
    mPlayer.mWindShine->FreezeTask();
    for (int i = 0; i < 6; i++) {
        mFriends[i].mHpmp->SetTaskPause(0);
        mFriends[i].mHpmp->FreezeTask();
        mFriends[i].mTpShine->SetTaskPause(0);
        mFriends[i].mTpShine->FreezeTask();
        if (mFriends[i].mLv != 0) {
            mFriends[i].mLv->SetTaskPause(0);
            mFriends[i].mLv->SetLoop(0);
            mFriends[i].mLv->FreezeTask();
        }
        mFriends[i].mIconHelpLoop->SetTaskPause(0);
        mFriends[i].mIconHelpLoop->FreezeTask();
        if (mFriends[i].mLast != 0) {
            mFriends[i].mLast->SetTaskPause(0);
            mFriends[i].mLast->FreezeTask();
        }
        mFriends[i].mHeal->SetTaskPause(0);
        mFriends[i].mHeal->SetLoop(0);
        mFriends[i].mHeal->FreezeTask();
        mFriends[i].mLvup->SetTaskPause(0);
        mFriends[i].mLvup->SetLoop(0);
        mFriends[i].mLvup->SetTimerEnd();
        mFriends[i].mLvup->FreezeTask();
        for (int j = 0; j < 5; j++) {
            mOneshotDatas[i].mAnim[j]->SetTaskPause(0);
            mOneshotDatas[i].mAnim[j]->SetLoop(0);
            mOneshotDatas[i].mAnim[j]->SetTimerEnd();
            mOneshotDatas[i].mAnim[j]->FreezeTask();
        }
        mOneshotDatas[i].mMagStart->SetTaskPause(0);
        mOneshotDatas[i].mMagStart->SetLoop(0);
        mOneshotDatas[i].mMagStart->SetTimerEnd();
        mOneshotDatas[i].mMagStart->FreezeTask();
        mOneshotDatas[i].mDefault->SetTaskPause(0);
        mOneshotDatas[i].mDefault->SetLoop(0);
        mOneshotDatas[i].mDefault->SetTimerEnd();
        mOneshotDatas[i].mDefault->FreezeTask();
    }
    mHpHeal->SetTaskPause(0);
    mHpHeal->SetLoop(0);
    for (int i = 0; i < 8; i++) {
        mHp[i]->SetTaskPause(0);
        mHp[i]->FreezeTask();
        mHpShine[i]->SetTaskPause(0);
        mHpShine[i]->FreezeTask();
    }
    mPlayerHp->SetTaskPause(0);
    mPlayerHp->FreezeTask();
    mBossFrame->SetLoop(0);
    mBossFrame->SetTaskPause(0);
    mBossFrame->FreezeTask();
    for (int i = 0; i < 4; i++) {
        mBossHp[i]->SetTaskPause(0);
        mBossHp[i]->FreezeTask();
        mBossHp[i]->SetVariableFloat("line", i);
    }
    for (int i = 0; i < 6; i++) {
        mPointDown[i]->SetTaskPause(0);
        mPointDown[i]->SetLoop(0);
        mPointDown[i]->FreezeTask();
    }
    mLeverOpen[0]->SetTaskPause(0);
    mLeverOpen[0]->SetLoop(0);
    mLeverOpen[0]->FreezeTask();
    mLeverLoop[0]->SetTaskPause(0);
    mLeverLoop[0]->FreezeTask();
    mLeverOpen[1]->SetTaskPause(0);
    mLeverOpen[1]->SetLoop(0);
    mLeverOpen[1]->FreezeTask();
    mLeverLoop[1]->SetTaskPause(0);
    mLeverLoop[1]->FreezeTask();
    mEventButtonLoop->SetTaskPause(0);
    mEventButtonLoop->SetLoop(0);
    mEventButtonLoop->FreezeTask();
    mEventButton->SetTaskPause(0);
    mEventButton->FreezeTask();
    for (int i = 0; i < 12; i++) {
        mObjectLock[i]->SetTaskPause(0);
        mObjectLock[i]->FreezeTask();
        mObjectLock[i]->SetLoop(0);
        mObjectLock[i]->SetStep(2.0f);
    }
    mAspectEvent->SetTaskPause(0);
    mAspectEvent->FreezeTask();
    mAspectEvent->SetLoop(0);
    mAspectEvent->SetTimerStep(1.0f);
    mAspectEvent->SetTimerEnd();
    mObjectLockHit->SetTaskPause(0);
    mObjectLockHit->FreezeTask();
    mObjectLockHit->SetLoop(0);
    mObjectLockHit->SetTimerStep(1.0f);
    mObjectLockHit->SetTimerEnd();
    mButtonROpen->SetTaskPause(0);
    mButtonROpen->SetLoop(0);
    mButtonROpen->FreezeTask();
    mButtonRClose->SetTaskPause(0);
    mButtonRClose->SetLoop(0);
    mButtonRClose->FreezeTask();
    mButtonArrow->SetTaskPause(0);
    mButtonArrow->SetLoop(1);
    mButtonArrow->FreezeTask();
    mButtonLOpen->SetTaskPause(0);
    mButtonLOpen->SetLoop(0);
    mButtonLOpen->FreezeTask();
    mButtonLClose->SetTaskPause(0);
    mButtonLClose->SetLoop(0);
    mButtonLClose->FreezeTask();
    for (int i = 0; i < 2; i++) {
        mReactionOpen[i]->SetTaskPause(0);
        mReactionOpen[i]->SetLoop(0);
        mReactionOpen[i]->FreezeTask();
        mReactionLoop[i]->SetTaskPause(0);
        mReactionLoop[i]->FreezeTask();
        mReactionShine[i]->SetTaskPause(0);
        mReactionShine[i]->SetLoop(0);
        mReactionShine[i]->FreezeTask();
        if (mReactionArrow[i] != 0) {
            mReactionArrow[i]->SetTaskPause(0);
            mReactionArrow[i]->SetLoop(1);
            mReactionArrow[i]->FreezeTask();
        }
    }
    mSeekShineOpen->SetTaskPause(0);
    mSeekShineOpen->SetLoop(0);
    mSeekShineOpen->FreezeTask();
    mSeekShine->SetTaskPause(0);
    mSeekShine->SetLoop(1);
    mSeekShine->FreezeTask();
    mSeekShineWaitFrame = 0;
    for (int i = 0; i < 8; i++) {
        mAccessPointAnimes[i].mOpen->SetTaskPause(0);
        mAccessPointAnimes[i].mOpen->FreezeTask();
        mAccessPointAnimes[i].mOpen->GetModel()->SetLoop(0);
        mAccessPointAnimes[i].mLoop->SetTaskPause(0);
        mAccessPointAnimes[i].mLoop->FreezeTask();
        mAccessPointAnimes[i].mHostileOpen->SetTaskPause(0);
        mAccessPointAnimes[i].mHostileOpen->FreezeTask();
        mAccessPointAnimes[i].mHostileOpen->GetModel()->SetLoop(0);
        mAccessPointAnimes[i].mHostileLoop->SetTaskPause(0);
        mAccessPointAnimes[i].mHostileLoop->FreezeTask();
        mAccessPointAnimes[i].mLargeOpen->SetTaskPause(0);
        mAccessPointAnimes[i].mLargeOpen->FreezeTask();
        mAccessPointAnimes[i].mLargeOpen->GetModel()->SetLoop(0);
        mAccessPointAnimes[i].mLargeLoop->SetTaskPause(0);
        mAccessPointAnimes[i].mLargeLoop->FreezeTask();
        mAccessPointAnimes[i].mEventOpen->SetTaskPause(0);
        mAccessPointAnimes[i].mEventOpen->FreezeTask();
        mAccessPointAnimes[i].mEventOpen->GetModel()->SetLoop(0);
        mAccessPointAnimes[i].mEventLoop->SetTaskPause(0);
        mAccessPointAnimes[i].mEventLoop->FreezeTask();
    }
    mMapName->SetTaskPause(0);
    mMapName->FreezeTask();
    mMapName->SetLoop(0);
    mIsMapNameShown = 0;
    mMapNameId = 0;
    mMapNameTime = 45;
    mMapNameFrame = 0;
    mNewMapOpen->SetTaskPause(0);
    mNewMapOpen->FreezeTask();
    mNewMapOpen->SetLoop(0);
    mNewMapLoop->SetTaskPause(0);
    mNewMapLoop->FreezeTask();
    mInfoBar->SetTaskPause(0);
    mInfoBar->SetLoop(0);
    mItemPop->SetTaskPause(0);
    mItemPop->SetLoop(0);
    mItemPop->SetTimerStep(0.75f);
    mItemPop->SetTimerEnd();
    mItemPop->FreezeTask();
    mItemAtari->SetTaskPause(0);
    mItemAtari->SetLoop(0);
    mItemAtari->SetTimerStep(0.75f);
    mItemAtari->SetTimerEnd();
    mItemAtari->FreezeTask();
    mMusic->SetTaskPause(0);
    mMusic->SetLoop(0);
    mMusic->SetTimerEnd();
    mMusic->FreezeTask();
    ResetFriends();
}

void GameUI::StopBattleLayouts() {
    if (mIsBattleLoaded == 0) {
        return;
    }

    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 5; j++) {
            mHate[i][j]->SetTaskPause(0);
            mHate[i][j]->FreezeTask();
        }
    }
    for (int i = 0; i < 10; i++) {
        mMagicPoint[i]->SetTaskPause(0);
        mMagicPoint[i]->SetStep(0.0f);
        mMagicSpeed[i]->SetTaskPause(0);
        mMagicSpeed[i]->SetLoop(0);
        mMagicSpeed[i]->SetStep(1.0f);
        mMagicPointGiga[i]->SetTaskPause(0);
        mMagicPointGiga[i]->SetStep(0.0f);
    }
    FreezeMagicPoints();
    for (int i = 0; i < 32; i++) {
        mOverlookInfo[i]->SetTaskPause(0);
        mOverlookInfo[i]->SetLoop(0);
        mOverlookInfo[i]->ResetTimer();
        mOverlookInfo[i]->FreezeTask();
    }
    for (int i = 0; i < 8; i++) {
        mOverlookSkill[i]->SetTaskPause(0);
        mOverlookSkill[i]->SetLoop(0);
        mOverlookSkill[i]->ResetTimer();
        mOverlookSkill[i]->FreezeTask();
    }
    mCursor->SetTaskPause(0);
    mCursor->SetLoop(0);
    mCursor->ResetTimer();
    mCursor->FreezeTask();
    mRotateRing->SetTaskPause(0);
    mRotateRing->SetLoop(0);
    mRotateRing->ResetTimer();
    mRotateRing->FreezeTask();
    mSlashShine->SetTaskPause(0);
    mSlashShine->SetLoop(1);
    mSlashShine->FreezeTask();
    mLeverRotate->SetTaskPause(0);
    mLeverRotate->SetLoop(0);
    mLeverRotate->FreezeTask();
    mPointSlash->SetTaskPause(0);
    mPointSlash->SetLoop(0);
    mPointSlash->FreezeTask();
    for (int i = 0; i < 4; i++) {
        mPointSlashes[i]->SetTaskPause(0);
        mPointSlashes[i]->SetLoop(0);
        mPointSlashes[i]->FreezeTask();
    }
    mPointWallSlash->SetTaskPause(0);
    mPointWallSlash->SetLoop(0);
    mPointWallSlash->FreezeTask();
    for (int i = 0; i < 4; i++) {
        mPointWallSlashes[i]->SetTaskPause(0);
        mPointWallSlashes[i]->SetLoop(0);
        mPointWallSlashes[i]->FreezeTask();
    }
    mReplay.mAnimes[REPLAY_OPEN]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_OPEN]->FreezeTask();
    mReplay.mAnimes[REPLAY_OPEN]->SetLoop(0);
    mReplay.mAnimes[REPLAY_WAIT]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_WAIT]->FreezeTask();
    mReplay.mAnimes[REPLAY_SHAKE_OPEN]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_SHAKE_OPEN]->FreezeTask();
    mReplay.mAnimes[REPLAY_SHAKE_OPEN]->SetLoop(0);
    mReplay.mAnimes[REPLAY_SHAKE_WAIT]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_SHAKE_WAIT]->FreezeTask();
    mReplay.mAnimes[REPLAY_ON]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_ON]->FreezeTask();
    mReplay.mAnimes[REPLAY_ON]->SetLoop(0);
    mReplay.mAnimes[REPLAY_LOOP]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_LOOP]->FreezeTask();
    mReplay.mAnimes[REPLAY_LOOP_OPEN]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_LOOP_OPEN]->FreezeTask();
    mReplay.mAnimes[REPLAY_LOOP_OPEN]->SetLoop(0);
    mReplay.mAnimes[REPLAY_REMAIN]->SetTaskPause(0);
    mReplay.mAnimes[REPLAY_REMAIN]->FreezeTask();
    mReplay.mAnimes[REPLAY_REMAIN]->SetLoop(0);
    for (int i = 0; i < 4; i++) {
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->SetTaskPause(0);
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->FreezeTask();
        mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->SetLoop(0);
    }
    mResultLvUp->SetTaskPause(0);
    mResultLvUp->FreezeTask();
    mResultLvUp->SetLoop(0);
    mResultLvUp->SetTimerEnd();
    mResultNewSkill->SetTaskPause(0);
    mResultNewSkill->FreezeTask();
    mResultNewSkill->SetLoop(0);
    mResultNewSkill->SetTimerEnd();
    mResultParamOpen->SetTaskPause(0);
    mResultParamOpen->FreezeTask();
    mResultParamOpen->SetLoop(0);
    mResultParamOpen->SetTimerEnd();
    mResultParamLoop->SetTaskPause(0);
    mResultParamLoop->FreezeTask();
    mResultParamLoop->SetLoop(0);
    mResultParamLoop->SetTimerEnd();
    mWeakpointOpen->SetTaskPause(0);
    mWeakpointOpen->FreezeTask();
    mWeakpointOpen->SetLoop(0);
    mWeakpointLoop->SetTaskPause(0);
    mWeakpointLoop->FreezeTask();
    mWeakpointText->SetTaskPause(0);
    mWeakpointText->FreezeTask();
    mWeakpointText->SetLoop(0);
    mEventIconNewMapOpen->SetTaskPause(0);
    mEventIconNewMapOpen->FreezeTask();
    mEventIconNewMapOpen->SetLoop(0);
    mEventIconNewMapLoop->SetTaskPause(0);
    mEventIconNewMapLoop->FreezeTask();
    mMagic3->SetTaskPause(0);
    mMagic3->FreezeTask();
    mMagic3->SetLoop(0);
    mMagic3->SetTimerEnd();
    for (int i = 0; i < 3; i++) {
        if (mBattleNotices[i] != 0) {
            mBattleNotices[i]->SetTaskPause(0);
            mBattleNotices[i]->SetLoop(0);
            mBattleNotices[i]->SetTimerEnd();
            mBattleNotices[i]->FreezeTask();
        }
    }
    if (mCircleBreak != 0) {
        mCircleBreak->SetTaskPause(0);
        mCircleBreak->SetLoop(0);
        mCircleBreak->SetTimerEnd();
        mCircleBreak->FreezeTask();
    }
    for (int i = 0; i < 4; i++) {
        if (mShield[i] != 0) {
            mShield[i]->SetTaskPause(0);
            mShield[i]->SetLoop(1);
            mShield[i]->ResetTimer();
            mShield[i]->FreezeTask();
        }
    }
    if (mLockOn != 0) {
        mLockOn->SetTaskPause(0);
        mLockOn->SetLoop(0);
        mLockOn->ResetTimer();
        mLockOn->SetTimerStep(-1.0f);
        mLockOn->FreezeTask();
    }
    if (mArenaClear != 0) {
        mArenaClear->SetTaskPause(0);
        mArenaClear->SetLoop(0);
        mArenaClear->SetTimerEnd();
        mArenaClear->FreezeTask();
    }
}

// Updates everything on the screen. Every part is frozen first; what is needed in this frame goes on again.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
void GameUI::UpdateScreen() {
    int seconds;
    float farthest;
    float enemyDistance;
    float playerDistance;
    int isLeftChanged;
    if (mPlayer.mIconHelpLoop->IsFreezeTask()) {
        mPlayer.mIconHelpLoop->ResetTimer();
    }
    if (mPlayer.mLast != 0 && mPlayer.mLast->IsFreezeTask()) {
        mPlayer.mLast->ResetTimer();
    }
    if (mPlayer.mHeal->IsFreezeTask()) {
        mPlayer.mHeal->ResetTimer();
    }
    mPlayer.mHpmp->FreezeTask();
    mPlayer.mTpShine->FreezeTask();
    if (mPlayer.mLv != 0) {
        mPlayer.mLv->FreezeTask();
    }
    mPlayer.mIconHelpLoop->FreezeTask();
    if (mPlayer.mLast != 0) {
        mPlayer.mLast->FreezeTask();
    }
    mPlayer.mHeal->FreezeTask();
    mPlayer.mIconHateLoop->FreezeTask();
    mPlayer.mWindShine->FreezeTask();
    mPlayer.mLvup->FreezeTask();
    for (int i = 0; i < 6; i++) {
        if (mFriends[i].mIconHelpLoop->IsFreezeTask()) {
            mFriends[i].mIconHelpLoop->ResetTimer();
        }
        if (mFriends[i].mLast != 0 && mFriends[i].mLast->IsFreezeTask()) {
            mFriends[i].mLast->ResetTimer();
        }
        if (mFriends[i].mHeal->IsFreezeTask()) {
            mFriends[i].mHeal->ResetTimer();
        }
        mFriends[i].mHpmp->FreezeTask();
        mFriends[i].mTpShine->FreezeTask();
        if (mFriends[i].mLv != 0) {
            mFriends[i].mLv->FreezeTask();
        }
        mFriends[i].mIconHelpLoop->FreezeTask();
        if (mFriends[i].mLast != 0) {
            mFriends[i].mLast->FreezeTask();
        }
        mFriends[i].mHeal->FreezeTask();
        mFriends[i].mLvup->FreezeTask();
        for (int j = 0; j < 5; j++) {
            mOneshotDatas[i].mAnim[j]->FreezeTask();
        }
    }
    for (int i = 0; i < 8; i++) {
        mHp[i]->FreezeTask();
        mHpShine[i]->FreezeTask();
    }
    mPlayerHp->FreezeTask();
    mBossFrame->FreezeTask();
    for (int i = 0; i < 4; i++) {
        mBossHp[i]->FreezeTask();
    }
    for (int i = 0; i < 6; i++) {
        if (mPointDown[i]->IsFreezeTask()) {
            mPointDown[i]->ResetTimer();
        }
        mPointDown[i]->FreezeTask();
    }
    mLeverOpen[0]->FreezeTask();
    mLeverLoop[0]->FreezeTask();
    mLeverOpen[1]->FreezeTask();
    mLeverLoop[1]->FreezeTask();
    mEventButtonLoop->FreezeTask();
    mEventButton->FreezeTask();
    for (int i = 0; i < 12; i++) {
        if (mObjectLock[i]->IsFreezeTask()) {
            mObjectLock[i]->ResetTimer();
        }
        mObjectLock[i]->FreezeTask();
    }
    mAspectEvent->FreezeTask();
    mObjectLockHit->FreezeTask();
    mButtonROpen->FreezeTask();
    mButtonRClose->FreezeTask();
    mButtonArrow->FreezeTask();
    mButtonLOpen->FreezeTask();
    mButtonLClose->FreezeTask();
    for (int i = 0; i < 2; i++) {
        mReactionOpen[i]->FreezeTask();
        mReactionLoop[i]->FreezeTask();
        mReactionShine[i]->FreezeTask();
        if (mReactionArrow[i] != 0) {
            mReactionArrow[i]->FreezeTask();
        }
    }
    mSeekShineOpen->FreezeTask();
    if (mSeekShine->IsFreezeTask()) {
        mSeekShine->ResetTimer();
    }
    mSeekShine->FreezeTask();
    mSlashTargets.clear();
    if (mSlashShine != 0) {
        mSlashShine->FreezeTask();
    }
    if (mLeverRotate != 0) {
        if (mLeverRotate->IsFreezeTask()) {
            mLeverRotate->ResetTimer();
        }
        mLeverRotate->FreezeTask();
    }
    if (mPointSlash != 0) {
        if (mPointSlash->IsFreezeTask()) {
            mPointSlash->ResetTimer();
        }
        mPointSlash->FreezeTask();
        for (int i = 0; i < 4; i++) {
            mPointSlashes[i]->ResetTimer();
            mPointSlashes[i]->FreezeTask();
        }
        mPointWallSlash->FreezeTask();
        for (int i = 0; i < 4; i++) {
            mPointWallSlashes[i]->ResetTimer();
            mPointWallSlashes[i]->FreezeTask();
        }
    }
    for (int i = 0; i < 8; i++) {
        mAccessPointAnimes[i].mOpen->FreezeTask();
        mAccessPointAnimes[i].mLoop->FreezeTask();
        mAccessPointAnimes[i].mHostileOpen->FreezeTask();
        mAccessPointAnimes[i].mHostileLoop->FreezeTask();
        mAccessPointAnimes[i].mLargeOpen->FreezeTask();
        mAccessPointAnimes[i].mLargeLoop->FreezeTask();
        mAccessPointAnimes[i].mEventOpen->FreezeTask();
        mAccessPointAnimes[i].mEventLoop->FreezeTask();
    }
    mMapName->FreezeTask();
    mNewMapOpen->FreezeTask();
    mNewMapLoop->FreezeTask();
    mInfoBar->FreezeTask();
    mItemPop->FreezeTask();
    mItemAtari->FreezeTask();
    mMusic->FreezeTask();

    if (!IsTownClosed()) {
        return;
    }
    if (MP::Manager2::Instance() != 0 && !MP::Manager2::Instance()->IsPlayRunning()) {
        return;
    }

    int isEventWithBars = GameTask::Order()->GetState() == GameTask::STATE_EVENT &&
                          Event::Manager::GetInstance() != 0 && Event::Manager::GetInstance()->IsBlackMaskActive();
    int isEventWithoutBars = GameTask::Order()->GetState() == GameTask::STATE_EVENT &&
                             !(Event::Manager::GetInstance() != 0 && Event::Manager::GetInstance()->IsBlackMaskActive());
    PlayerTask* player = PlayerManager::Order()->GetLeader();
    const GameCamera* camera = &GameTask::Order()->GetCamera();

    if (isEventWithBars) {
        ClearReaction();
        for (unsigned int i = 0; i < mTargetLockInfos.size(); i++) {
            mObjectLock[i]->MeltTask();
            mObjectLock[i]->SetVariablePos("base_point", mTargetLockInfos[i].mScreenPosition.x, 0);
            mObjectLock[i]->SetVariablePos("base_point", mTargetLockInfos[i].mScreenPosition.y, 1);
            mObjectLock[i]->SetVariablePos("base_scale", 0.01f * mTargetLockInfos[i].mScale.x, 2);
            mObjectLock[i]->SetVariablePos("base_scale", 0.01f * mTargetLockInfos[i].mScale.y, 3);
        }
        mTargetLockInfos.clear();
    } else if (isEventWithoutBars || GameTask::Order()->GetState() == GameTask::STATE_PLAY) {
        // Colour of the screen: the fewer HP the player has, the stronger it is.
        if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_LOW_HP_EFFECT) == 1) {
            atn::RenderConfig::DamageEffect param;
            param.mEnabled = 1;
            param.mAngle = 1.0f;
            param.mColor.Set(0.2f, 0.13f, 0.08f, 1.0f);
            param.mZoom = -0.2f;
            param.mScale = 0.0f;
            atn::RenderConfig::Order()->SetDamage(param);
        } else if (!GameTask::Order()->IsPausedTask()) {
            float rate = player->GetStatus()->mHP / (float)player->GetStatus()->mBaseParam.mMaxHP;
            if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                player->GetCtrlModeSub() == CharaTask::CTRL_SUB_REVIVAL) {
                rate = 0.0f;
            }
            float diff = atn::Lerp(-0.25f, -1.0f, 0.5f * (rate * rate + rate)) - mDamageEffRate;
            if (diff > 0.0f) {
                mDamageEffRate += MIN(diff, 0.05f * atn::RenderConfig::Order()->GetFrameStep());
            } else if (diff < 0.0f) {
                mDamageEffRate += MAX(diff, -0.04f * atn::RenderConfig::Order()->GetFrameStep());
            }
            mDamageEffRate = MIN(1.0f, MAX(-1.0f, mDamageEffRate));
            atn::RenderConfig::DamageEffect param = atn::RenderConfig::Order()->GetDamage();
            param.mEnabled = !(mDamageEffRate < -0.8f);
            mDamageEffFrame += atn::RenderConfig::Order()->GetFrameStep();
            if (mDamageEffFrame >= 60.0f) {
                mDamageEffFrame -= 60.0f;
            }
            float wave = atn::math::Sin(2.0f * (float)M_PI * (mDamageEffFrame / 60.0f));
            param.mAngle = atn::math::DegreeToRadian(1.6f + 0.05f * wave);
            param.mColor.Set(0.0f, 0.3f, 0.3f, 1.0f);
            param.mZoom = mDamageEffRate + 0.05f * wave;
            param.mScale = 0.0f;
            atn::RenderConfig::Order()->SetDamage(param);
        }

        // Enemies that the player can slash.
        float nearest = 1.0e16f;
        int nearestIndex = 0;
        if (player->CanSlash()) {
            for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (mSlashTargets.full()) {
                    break;
                }
                if (!enemy->GetStatus()->IsDead() && enemy->IsLiving() && !enemy->IsUntargetable() &&
                    enemy->GetShowStatus() && enemy->IsEnemy()) {
                    atn::Vector3 center = player->GetPosition();
                    center.y += player->GetCollisionRadius();
                    const atn::SimpleVector<CharaTask::DamageSphere>& spheres = enemy->GetDamageSpheres();
                    float best = 1.0e16f;
                    int bestIndex = -1;
                    for (unsigned int i = 0; i < spheres.size(); i++) {
                        atn::Vector3 offset = spheres[i].mPosition - center;
                        float height = MAX(0.0f, atn::Fabs(offset.y) - 60.0f);
                        float distance = atn::Vector3(offset.x, height, offset.z).GetLength();
                        distance -= spheres[i].mRadius;
                        if (offset.GetSquareLengthXZ() > 0.001f) {
                            atn::Vector3 direction(offset.x, 0.0f, offset.z);
                            direction.Normalize();
                            distance += 6.0f * (1.0f - direction.Dot(player->GetDirection()));
                        }
                        if (distance < 60.0f) {
                            if (nearest > distance) {
                                nearest = distance;
                                nearestIndex = mSlashTargets.size();
                            }
                            if (enemy == mButtonRHelp.mTarget) {
                                nearest = 0.0f;
                                nearestIndex = mSlashTargets.size();
                            }
                            if (distance < best) {
                                best = distance;
                                bestIndex = i;
                            }
                        }
                    }
                    if (bestIndex >= 0) {
                        mSlashTargets.push_back(enemy);
                    }
                }
            }
        }
        if (!mSlashTargets.empty()) {
            switch (mButtonRHelp.mAction) {
                case IconInfo::ICON_COVER_CANCEL:
                    mButtonRHelp.mAction = IconInfo::ICON_SLASH_LEVER;
                case IconInfo::ICON_SLASH:
                    if (mLeverRotate != 0) {
                        mLeverRotate->MeltTask();
                        atn::Vector3 direction = mSlashTargets[nearestIndex]->GetPosition() - player->GetPosition();
                        direction.Normalize();
                        atn::DirectionToRotation(direction);
                        float angle =
                            GameTask::Order()->GetCamera().GetCamera().GetRotation().y - direction.y;
                        angle = atn::NormalizeDegree(atn::RadToDeg(angle));
                        float now = mLeverRotate->GetVariableFloat("stickRot")->GetValue(0, 0);
                        angle = atn::Lerp(now, angle, 0.25f);
                        mLeverRotate->SetVariableFloat("stickRot", angle);
                    }
                    break;
            }
        }

        // Help for the buttons.
        int isChanged = 0;
        if (mButtonRHelp.mAction != mLastButtonRHelp.mAction) {
            isChanged = 1;
            memcpy(&mButtonRCloseHelp, &mLastButtonRHelp, sizeof(mButtonRCloseHelp));
            if (mButtonRHelp.mAction == IconInfo::ICON_TALK && mButtonRHelp.mGimmickAction == IconInfo::ICON_SUB_TALK) {
                mSoundFlags |= SOUND_BUTTON_R;
            }
        }
        if (mButtonRHelp.mAction >= 0 && mButtonRHelp.mGimmickAction != IconInfo::ICON_SUB_BATTLE &&
            mButtonRHelp.mGimmickAction != IconInfo::ICON_SUB_RESUME) {
            SetButtonHelp(mButtonROpen, mButtonArrow, &mButtonRHelp, 0);
        }
        if (mButtonRCloseHelp.mAction >= 0 && mButtonRCloseHelp.mGimmickAction != IconInfo::ICON_SUB_BATTLE &&
            mButtonRCloseHelp.mGimmickAction != IconInfo::ICON_SUB_RESUME) {
            SetButtonHelp(mButtonRClose, 0, &mButtonRCloseHelp, 0);
        }
        if (isChanged) {
            mButtonROpen->ResetTimer();
            mButtonRClose->ResetTimer();
            if (mReactionOpen[mButtonRHelp.mReactionIndex]->IsFinished()) {
                mReactionOpen[mButtonRHelp.mReactionIndex]->ResetTimer();
            }
        }
        isLeftChanged = 0;
        if (mButtonLHelp.mAction != mLastButtonLHelp.mAction) {
            isLeftChanged = 1;
            memcpy(&mButtonLCloseHelp, &mLastButtonLHelp, sizeof(mButtonLCloseHelp));
        }
        int isSeek = 0;
        if (mButtonLHelp.mAction >= 0) {
            SetButtonHelp(mButtonLOpen, 0, &mButtonLHelp, 0);
            if (Config::Order()->GetUI().mShowActionIcon && mButtonLHelp.mAction == IconInfo::ICON_OBJ_CHANCE) {
                isSeek = 1;
                if (mSeekShineOpen->IsFinished()) {
                    mSeekShine->MeltTask();
                } else {
                    if (mSeekShineOpen->GetTimer() <= 0.0f) {
                        mSeekShineOpen->SetTimer(1.0f);
                        if (GameTask::Order() != 0 && GameTask::Order()->GetCurrentScene() != 0 &&
                            GameTask::Order()->GetCurrentScene()->IsQueriedTask() &&
                            GameTask::Order()->GetCurrentScene()->CountSeekTargets() > 0) {
                            mSoundFlags |= SOUND_SEEK;
                            mSeekSoundStep = 1;
                        }
                    }
                    mSeekShineOpen->MeltTask();
                }
            }
        }
        if (!isSeek) {
            mSeekShineWaitFrame--;
            if (mSeekShineWaitFrame < 0) {
                mSeekShineWaitFrame = 0;
                mSeekShineOpen->ResetTimer();
            }
        } else {
            mSeekShineWaitFrame = 90;
        }
        if (mButtonLCloseHelp.mAction >= 0) {
            SetButtonHelp(mButtonLClose, 0, &mButtonLCloseHelp, 0);
        }
        if (isLeftChanged) {
            mButtonLOpen->ResetTimer();
            mButtonLClose->ResetTimer();
        }

        if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW && camera->GetMode() != GameCamera::MODE_CHANT) {
            if (mButtonRHelp.mAction == IconInfo::ICON_SLASH && mSlashShine != 0 && mButtonRHelp.mTarget != 0) {
                mSlashShine->MeltTask();
                const atn::Matrix3x4* head = mButtonRHelp.mTarget->GetModel()->GetNodeMatrix("head");
                atn::Vector3 position =
                    head != 0 ? head->GetTranslation() : mButtonRHelp.mTarget->GetColliCapsule()->GetShape().mEnd;
                position.y += 2.0f;
                atn::Vector3 screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                if (screenPosition.z >= 0.0f && screenPosition.z <= 1.0f) {
                    mPointSlash->MeltTask();
                    if (mPointSlash->IsFinished()) {
                        mPointSlash->SetTimer(5.0f);
                    }
                    mPointSlash->SetVariablePos("base_point", screenPosition.x, 0);
                    mPointSlash->SetVariablePos("base_point", screenPosition.y, 1);
                }
            }
            if (player->GetHide() && !player->GetHideSide() && !player->GetGuard() &&
                player->GetMainArms() != 0 && player->GetMainArms()->GetCategory() == ArmsParam::CATEGORY_SWORD &&
                GameTask::Order()->IsSlashEnabled()) {
                for (unsigned int i = 0; i < mSlashTargets.size(); i++) {
                    if (mSlashTargets[i] != mButtonRHelp.mTarget) {
                        const atn::Matrix3x4* head = mSlashTargets[i]->GetModel()->GetNodeMatrix("head");
                        atn::Vector3 position =
                            head != 0 ? head->GetTranslation() : mSlashTargets[i]->GetColliCapsule()->GetShape().mEnd;
                        position.y += 2.0f;
                        atn::Vector3 screenPosition =
                            atn::RenderManager::Order()->GetScreenPosition(position);
                        if (screenPosition.z >= 0.0f && screenPosition.z <= 1.0f) {
                            mPointSlashes[i]->MeltTask();
                            mPointSlashes[i]->SetVariablePos("base_point", screenPosition.x, 0);
                            mPointSlashes[i]->SetVariablePos("base_point", screenPosition.y, 1);
                        }
                    }
                }
            }
            if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                player->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_UP) {
                chr::ControlWallUp* control = static_cast<chr::ControlWallUp*>(player->GetControl());
                control->SetSlashTarget(0);
                atn::Vector3 from = player->GetProgramAction().mTarget;
                atn::static_vector<std::pair<atn::Vector3, EnemyTask*>, 5> targets;
                for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0;
                     enemy = enemy->GetNext()) {
                    if (enemy->IsLiving()) {
                        atn::Vector3 target;
                        if (enemy->GetWallSlashTarget(target)) {
                            targets.push_back(std::make_pair(target, enemy));
                        }
                        if (targets.full()) {
                            break;
                        }
                    }
                }
                float nearestSquareDistance = 900.0f;
                int index = -1;
                for (unsigned int i = 0; i < targets.size(); i++) {
                    atn::Vector3 position = targets[i].first;
                    float squareDistance = (from - position).GetSquareLengthXZ();
                    float height = from.y - position.y;
                    if (height > -40.0f && height < 80.0f && squareDistance < nearestSquareDistance) {
                        index = i;
                        nearestSquareDistance = squareDistance;
                    }
                }
                if (index >= 0) {
                    mPointWallSlash->MeltTask();
                    atn::Vector3 screenPosition =
                        atn::RenderManager::Order()->GetScreenPosition(targets[index].first);
                    mPointWallSlash->SetVariablePos("base_point", screenPosition.x, 0);
                    mPointWallSlash->SetVariablePos("base_point", screenPosition.y, 1);
                    control->SetSlashTarget(targets[index].second);
                }
                int count = 0;
                for (unsigned int i = 0; i < targets.size(); i++) {
                    if (index != i) {
                        mPointWallSlashes[count]->MeltTask();
                        atn::Vector3 screenPosition =
                            atn::RenderManager::Order()->GetScreenPosition(targets[i].first);
                        mPointWallSlashes[count]->SetVariablePos("base_point", screenPosition.x, 0);
                        mPointWallSlashes[count]->SetVariablePos("base_point", screenPosition.y, 1);
                        count++;
                    }
                    if (count >= 4) {
                        break;
                    }
                }
            }
        }

        SetPlayerInfo(player, &mPlayer, -1);

        if (mIsLeverShown != 0) {
            Config::Order()->GetPlayer();
            int type = SetConfig::GetInstance()->GetShakeType();
            if (mLeverFrame == 0) {
                mLeverOpen[0]->SetTimerEnd();
                mLeverLoop[0]->ResetTimer();
                mLeverOpen[1]->SetTimerEnd();
                mLeverLoop[1]->ResetTimer();
                mLeverOpen[type]->ResetTimer();
                atn::SE::Play(sSoundNames[0], 1.0f, 0, -1);
            }
            if (!mLeverOpen[type]->IsFinished()) {
                mLeverOpen[type]->MeltTask();
            } else {
                mLeverLoop[type]->MeltTask();
            }
            mLeverFrame++;
        } else {
            mLeverFrame = 0;
        }
        mIsLeverShown = 0;
        if (mIsEventButtonShown != 0) {
            atn::Vector4 uv(0.0f, 0.0f, 0.0f, 0.0f);
            uv = Config::Order()->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE);
            mEventButtonLoop->SetVariableUv("btnUv", uv);
            mEventButtonLoop->SetVariableUv("btnUvMask", uv);
            mEventButton->SetVariableUv("btnUv", uv);
            mEventButton->SetVariableUv("btnUvMask", uv);
            if (mEventButtonFrame == 0) {
                mEventButton->ResetTimer();
                mEventButtonLoop->ResetTimer();
                atn::SE::Play(sSoundNames[0], 1.0f, 0, -1);
            }
            if (mEventButtonLoop->GetTimer() < 5.0f) {
                mEventButtonLoop->MeltTask();
            } else {
                mEventButton->MeltTask();
            }
            mEventButtonFrame++;
        } else {
            mEventButtonFrame = 0;
        }
        mIsEventButtonShown = 0;

        // HP over the player.
        {
            atn::Vector3 position;
            atn::Vector3 screenPosition;
            CharaTask* chara = PlayerManager::Order()->GetLeader();
            const atn::Matrix3x4* head = chara->GetModel()->GetNodeMatrix("head");
            position = head != 0 ? head->GetTranslation() : chara->GetColliCapsule()->GetShape().mEnd;
            position.y += 5.0f;
            screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
            if ((!chara->GetStatus()->IsDead() || chara->IsLiving()) && chara->HasMainArms() &&
                SetConfig::GetInstance()->IsPlayerHpBarShow()) {
                mPlayerHp->MeltTask();
                mPlayerHp->SetVariablePos("base_point", screenPosition.x, 0);
                mPlayerHp->SetVariablePos("base_point", screenPosition.y, 1);
                mPlayerHp->SetVariableFloat("hpRate",
                                          chara->GetStatus()->mHP / (float)chara->GetStatus()->mBaseParam.mMaxHP);
                mPlayerHp->SetVariableFloat("hpColR", 130.0f);
                mPlayerHp->SetVariableFloat("hpColG", 208.0f);
                mPlayerHp->SetVariableFloat("hpColB", 80.0f);
                unsigned int flags = chara->GetBufferedSkillFlags();
                if ((flags & CharaTask::SKILL_EFFECT_HEAL) == CharaTask::SKILL_EFFECT_HEAL ||
                    (flags & CharaTask::SKILL_EFFECT_SUPPORT) == CharaTask::SKILL_EFFECT_SUPPORT ||
                    (flags & CharaTask::SKILL_EFFECT_ATTACK_UP) == CharaTask::SKILL_EFFECT_ATTACK_UP) {
                    mPlayerHp->SetVariableFloat("heal", 1.0f);
                } else {
                    mPlayerHp->ResetTimer();
                    mPlayerHp->SetVariableFloat("heal", 0.0f);
                }
            }
        }

        // The own side.
        if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW || MP::Manager2::Instance() != 0) {
            if (GameTask::Order() != 0 && !GameTask::Order()->GetNextSceneInfo().HasStep()) {
                UpdateFriends(1);
                const int friends = (int)mSortedFriends.size();
                if (friends != mPartyHudFriends) {
                    SetPartyHudAnchors(friends);
                }
            }
            for (unsigned int i = 0; i < mSortedFriends.size(); i++) {
                int index = i;
                PlayerInfo* info = mSortedFriends[i];
                CharaTask* chara = info->mChara;
                SetPlayerInfo(chara, mSortedFriends[i], index);
                if (MP::Manager2::Instance() != 0 &&
                    (MP::Manager2::Instance()->GetPlayStep() != 0 || !MP::Manager2::Instance()->IsPlaying())) {
                    if (mOneshotDatas[index].mCurrent >= 0) {
                        mOneshotDatas[index].mAnim[mOneshotDatas[index].mCurrent]->SetTimerEnd();
                        mOneshotDatas[index].mCurrent = -1;
                    }
                    continue;
                }
                if (chara->GetStatus()->IsDead() && mOneshotDatas[index].mCurrent >= 0) {
                    if (!mOneshotDatas[index].mAnim[1]->IsFinished()) {
                        mOneshotDatas[index].mAnim[1]->SetTimerEnd();
                        mOneshotDatas[index].mCurrent = -1;
                    }
                    if (!mOneshotDatas[index].mAnim[0]->IsFinished()) {
                        mOneshotDatas[index].mAnim[0]->SetTimerEnd();
                        mOneshotDatas[index].mCurrent = -1;
                    }
                }
                if (Config::Order()->GetUI().mShowPlayerUI) {
                    int current = mOneshotDatas[index].mCurrent;
                    if (current >= 0) {
                        atn::D2A_TaskInstance* anim = mOneshotDatas[index].mAnim[current];
                        anim->MeltTask();
                        anim->SetVariableFloat("line", (float)index);
                        if (current == 0) {
                            int time = (int)(chara->GetChantTime() - chara->GetChantFrame());
                            int frame = CalcChantFrame(time);
                            seconds = GetChantSeconds(time);
                            if (seconds < 0) {
                                seconds = 0;
                            }
                            anim->SetVariableNumber("num", seconds, 0);
                            anim->SetVariableNumber("num01", seconds, 0);
                            anim->SetVariableNumber("num02", seconds, 0);
                            float timer = anim->GetTimer();
                            float last = anim->GetLastFrame();
                            if (chara->GetChantFrame() <= 0.0f && timer < last) {
                                anim->SetTimerEnd();
                            } else if (!(timer < 44.0f)) {
                                anim->SetTimer(75.0f - (float)frame);
                            }
                        }
                        if (anim->IsFinished()) {
                            mOneshotDatas[index].mCurrent = -1;
                        }
                    }
                    for (unsigned int j = 0; j < mOneshotParams.size(); j++) {
                        if (mOneshotParams[j].mChara == chara) {
                            int type = mOneshotParams[j].mType;
                            mOneshotDatas[index].mCurrent = type;
                            mOneshotDatas[index].mAnim[type]->ResetTimer();
                            mOneshotDatas[index].mAnim[type]->SetVariableString(
                                "voiceMsg", GameTextList::GetInstance()->GetText(type + ID_ONESHOT_MAGICSTART));
                            if (type == OneshotParam::TYPE_SPELLBREAK) {
                                mSoundFlags |= SOUND_SPELL_BREAK;
                            }
                        }
                    }
                } else {
                    mOneshotDatas[index].mCurrent = -1;
                }
                if (info->mVisible) {
                    info->mSlideFrame = MIN(info->mSlideFrame + 1, 20);
                } else {
                    info->mSlideFrame = MAX(info->mSlideFrame - 1, 0);
                }
                if (!info->mVisible && info->mSlideFrame <= 0) {
                    info->mChara = 0;
                }
            }
            mOneshotParams.clear();
        }

        // HP of the bosses.
        if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW) {
            int count = 0;
            for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                const CharaStatus* status = enemy->GetStatus();
                float hp = status->mHP;
                float rate = hp / (float)status->mBaseParam.mMaxHP;
                float mpRate = status->mBaseParam.mMaxMP > 0 ? status->mMP / status->mBaseParam.mMaxMP : 0.0f;
                if (enemy->IsBoss()) {
                    int isVisible = 1;
                    if (enemy->IsFreezeTask() || enemy->GetStatus()->IsDead() || enemy->IsUntargetable() ||
                        enemy->GetAIData()->mBattleMode == 0) {
                        isVisible = 0;
                    }
                    if (!isVisible && enemy->GetSpecialType() == SpecialEnemyBase::TYPE_EM005 &&
                        GameTask::Order() != 0) {
                        if (enemy->GetCharaId() == db::CHARA_ID_DOPPELGANGER &&
                            (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_DG017_PROGRESS) == 0x1E ||
                             GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_DG017_REVISIT_PROGRESS) == 0xE)) {
                            isVisible = 1;
                        }
                        if (GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_DG017_PROGRESS) == 0x1F ||
                            GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_DG017_REVISIT_PROGRESS) == 0xF) {
                            isVisible = 1;
                        }
                    }
                    if (!Config::Order()->GetUI().mShowPlayerUI) {
                        isVisible = 0;
                    }
                    if (isVisible) {
                        if (count == 0) {
                            mBossFrame->MeltTask();
                            mBossFrame->SetVariableString("boss_name", enemy->GetCharaIdTable()->mShortName);
                            mBossFrame->SetVariableFloat("frameOn", 1.0f);
                        }
                        if (count == 1) {
                            mBossFrame->SetVariableFloat("frameOn", 0.0f);
                        }
                        mBossHp[count]->MeltTask();
                        mBossHp[count]->SetVariableFloat("hpRate", rate);
                        if (status->mBaseParam.mHPRecovery > 0.0f && rate < 1.0f) {
                            mBossHp[count]->SetVariableFloat("heal", 1.0f);
                        } else {
                            mBossHp[count]->SetVariableFloat("heal", 0.0f);
                        }
                        count++;
                    }
                }
            }
        }

        // Marks of the targets.
        if (!mTargetLockInfos.empty() && BattleTask::Order() != 0) {
            BattleTask::Order()->ShowArrow(mTargetLockInfos[0].mPosition);
        }
        for (unsigned int i = 0; i < mTargetLockInfos.size(); i++) {
            if (mTargetLockInfos[i].mScreenPosition.x < -200.0f || 1000.0f < mTargetLockInfos[i].mScreenPosition.x ||
                mTargetLockInfos[i].mScreenPosition.y < -200.0f || 1000.0f < mTargetLockInfos[i].mScreenPosition.y ||
                mTargetLockInfos[i].mScreenPosition.z < 0.0f || 1.0f < mTargetLockInfos[i].mScreenPosition.z) {
                continue;
            }
            mObjectLock[i]->MeltTask();
            mObjectLock[i]->SetVariablePos("base_point", mTargetLockInfos[i].mScreenPosition.x, 0);
            mObjectLock[i]->SetVariablePos("base_point", mTargetLockInfos[i].mScreenPosition.y, 1);
            mObjectLock[i]->SetVariablePos("base_scale", 0.01f * mTargetLockInfos[i].mScale.x, 2);
            mObjectLock[i]->SetVariablePos("base_scale", 0.01f * mTargetLockInfos[i].mScale.y, 3);
        }
        mTargetLockInfos.clear();
        if (!mAspectEvent->IsFinished()) {
            mAspectEvent->MeltTask();
        }
        if (!mObjectLockHit->IsFinished()) {
            atn::Vector3 screenPoint1 = mObjectLockHitPoint1;
            screenPoint1 = atn::RenderManager::Order()->GetScreenPosition(screenPoint1);
            atn::Vector3 screenPoint2 = mObjectLockHitPoint2;
            screenPoint2 = atn::RenderManager::Order()->GetScreenPosition(screenPoint2);
            atn::Vector2 center(0.5f * (screenPoint1.x + screenPoint2.x), 0.5f * (screenPoint1.y + screenPoint2.y));
            atn::Vector2 size(0.5f * atn::Fabs(screenPoint1.x - screenPoint2.x),
                              0.5f * atn::Fabs(screenPoint1.y - screenPoint2.y));
            size.x += 12.0f;
            size.y += 12.0f;
            mObjectLockHit->MeltTask();
            mObjectLockHit->SetVariablePos("base_point", center.x, 0);
            mObjectLockHit->SetVariablePos("base_point", center.y, 1);
            mObjectLockHit->SetVariablePos("base_scale", 0.01f * size.x, 2);
            mObjectLockHit->SetVariablePos("base_scale", 0.01f * size.y, 3);
        }

        // Sign for a new tutorial or for Gathering.
        if (mNewMapType > 0 && mIsNewMapShown == 0) {
            mNewMapOpen->ResetTimer();
            mNewMapLoop->ResetTimer();
            mNewFlashCount = 0;
            mIsNewMapShown = 1;
            mShownNewMapType = mNewMapType;
        }
        if (mIsNewMapShown != 0) {
            atn::Vector4 uv(0.0f, 0.0f, 0.0f, 0.0f);
            atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0);
            wchar_t text[32];
            memset(text, 0, sizeof(text));
            switch (mShownNewMapType) {
                case NEW_MAP_TUTORIAL:
                    wcscpy(text, GameTextList::GetInstance()->GetText(ID_SHOW_NEWTUTORIAL));
                    uv = Config::Order()->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE);
                    break;
                case NEW_MAP_GATHERING:
                    wcscpy(text, GameTextList::GetInstance()->GetText(ID_SHOW_GATHERING));
                    uv = Config::Order()->GetKeyInput().GetButtonUv(CharaPadData::ACTION_ATTRACT_HATE);
                    break;
            }
            mNewMapOpen->SetVariableString("string0001(1)", text);
            mNewMapOpen->SetVariableString("string0002(1)", text);
            mNewMapLoop->SetVariableString("string0001(1)", text);
            mNewMapLoop->SetVariableString("string0002(1)", text);
            mNewMapOpen->SetVariableUv("btnUv", uv);
            mNewMapOpen->SetVariableUv("btnUvMask", uv);
            mNewMapLoop->SetVariableUv("btnUv", uv);
            mNewMapLoop->SetVariableUv("btnUvMask", uv);
            if (mNewMapLoop->GetTimer() >= mNewMapLoop->GetLastFrame() - 1.0f) {
                mNewMapLoop->ResetTimer();
                mNewFlashCount++;
            }
            if (mNewFlashCount < mNewFlashCountMax || mNewFlashInfinity) {
                if (mNewMapOpen->GetTimer() <= 7.0f) {
                    mNewMapOpen->MeltTask();
                }
                if (mNewMapOpen->GetTimer() >= 7.0f) {
                    mNewMapLoop->MeltTask();
                }
            } else {
                if (mNewMapOpen->GetTimer() <= 7.0f) {
                    mNewMapOpen->SetTimer(6.0f);
                }
                if (mNewMapOpen->GetTimer() < mNewMapOpen->GetLastFrame()) {
                    mNewMapOpen->MeltTask();
                } else {
                    mIsNewMapShown = 0;
                    mShownNewMapType = NEW_MAP_NONE;
                    mNewFlashInfinity = 0;
                    mNewFlashCount = 0;
                    mNewMapLoop->ResetTimer();
                }
                mNewMapType = NEW_MAP_NONE;
            }
        }

        // Marks of the access points.
        if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW && camera->GetMode() != GameCamera::MODE_CHANT) {
            for (int i = 0; i < 8; i++) {
                atn::D3AnimeInstance* open = 0;
                atn::D3AnimeInstance* loop = 0;
                if (i < (int)mAccessPoints.size()) {
                    const AccessPoint& point = mAccessPoints[i];
                    float start = 0.0f;
                    atn::Vector3 direction =
                        GameTask::Order()->GetCamera().GetCamera().GetPosition() - point.mPosition;
                    float distance = direction.GetLength();
                    direction.Normalize();
                    if (distance < 7.0f) {
                        continue;
                    }
                    switch (point.mType) {
                        case AccessPoint::TYPE_NORMAL:
                            open = mAccessPointAnimes[i].mOpen;
                            loop = mAccessPointAnimes[i].mLoop;
                            start = open->GetModel()->GetLastFrame();
                            break;
                        case AccessPoint::TYPE_HOSTILE:
                            open = mAccessPointAnimes[i].mHostileOpen;
                            loop = mAccessPointAnimes[i].mHostileLoop;
                            start = 5.0f;
                            break;
                        case AccessPoint::TYPE_EVENT:
                        case 3:
                            open = mAccessPointAnimes[i].mEventOpen;
                            loop = mAccessPointAnimes[i].mEventLoop;
                            start = 5.0f;
                            break;
                        case AccessPoint::TYPE_LARGE:
                            open = mAccessPointAnimes[i].mLargeOpen;
                            loop = mAccessPointAnimes[i].mLargeLoop;
                            start = 5.0f;
                            break;
                    }
                    if (open != 0 && loop != 0) {
                        if (point.mIsFar) {
                            if (point.mType == AccessPoint::TYPE_NORMAL) {
                                loop->GetModel()->SetLoop(0);
                                float last = loop->GetModel()->GetLastFrame();
                                if (loop->GetModel()->GetTimer() < last) {
                                    loop->MeltTask();
                                }
                                open->GetModel()->ResetTimer();
                            } else {
                                if (open->GetModel()->GetTimer() < start) {
                                    open->GetModel()->SetTimer(start);
                                }
                                open->MeltTask();
                                loop->GetModel()->ResetTimer();
                            }
                        } else if (point.mIsSelected) {
                            if (point.mType == AccessPoint::TYPE_NORMAL) {
                                loop->GetModel()->SetLoop(0);
                                float last = loop->GetModel()->GetLastFrame();
                                if (loop->GetModel()->GetTimer() < last) {
                                    loop->MeltTask();
                                }
                            } else {
                                float last = open->GetModel()->GetLastFrame();
                                if (open->GetModel()->GetTimer() < last) {
                                    open->MeltTask();
                                }
                                loop->GetModel()->ResetTimer();
                            }
                        } else {
                            if (point.mType != AccessPoint::TYPE_NORMAL && open->GetModel()->GetTimer() > start) {
                                open->GetModel()->ResetTimer();
                            }
                            int count = mAccessPoints.size();
                            for (unsigned int j = 0; j < mAccessPoints.size(); j++) {
                                if (mAccessPoints[j].mIsFar) {
                                    count--;
                                }
                            }
                            if (point.mType == AccessPoint::TYPE_NORMAL && mNearAccessPointNum > 0 &&
                                mNearAccessPointNum >= count &&
                                0.0f == open->GetModel()->GetTimer()) {
                                open->GetModel()->SetTimer(start);
                            }
                            if (open->GetModel()->GetTimer() < start) {
                                if (mReactionOpen[0]->IsFinished() || mReactionOpen[0]->IsFreezeTask()) {
                                    open->MeltTask();
                                }
                            } else if (open->GetModel()->GetTimer() >= start) {
                                loop->GetModel()->SetLoop(1);
                                loop->MeltTask();
                            }
                        }
                    }
                    atn::Vector3 position = point.mPosition + direction * 3.0f;
                    direction.y = 0.0f;
                    direction.Normalize();
                    if (loop != 0) {
                        // Turns only slowly to the camera.
                        atn::Vector3 now = atn::Vector3(0.0f, 0.0f, 1.0f).GetTransformed(loop->GetRotation());
                        direction = now + direction;
                        direction.Normalize();
                        direction = now + direction;
                        direction.Normalize();
                    }
                    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
                    atn::Vector3 scaleMin(mAccessIconSizeMin, mAccessIconSizeMin, mAccessIconSizeMin);
                    atn::Vector3 scaleMax(mAccessIconSizeMax, mAccessIconSizeMax, mAccessIconSizeMax);
                    float rate;
                    float range = MAX(mAccessIconDistMin, MIN(mAccessIconDistMax, distance));
                    rate = range / (mAccessIconDistMax - mAccessIconDistMin);
                    atn::Vector3 scale(1.0f, 1.0f, 1.0f);
                    scale = atn::Lerp(scaleMax, scaleMin, rate);
                    if (open != 0) {
                        open->SetPosition(position);
                        open->SetRotation(atn::RotMatrixY(rotation.y));
                        open->SetScale(scale);
                        open->GetModel()->SetVariablePos("basePos", 0.0f, 0);
                        open->GetModel()->SetVariablePos("basePos", 0.0f, 1);
                        open->GetModel()->SetVariablePos("basePos", range, 4);
                        open->GetModel()->SetVariableFloat("moveU", rotation.y / ((float)M_PI / 2));
                        open->GetModel()->SetVariableFloat("moveV", rotation.y / ((float)M_PI / 2));
                    }
                    if (loop != 0) {
                        loop->SetPosition(position);
                        loop->SetRotation(atn::RotMatrixY(rotation.y));
                        loop->SetScale(scale);
                        loop->GetModel()->SetVariablePos("basePos", 0.0f, 0);
                        loop->GetModel()->SetVariablePos("basePos", 0.0f, 1);
                        loop->GetModel()->SetVariablePos("basePos", range, 4);
                        loop->GetModel()->SetVariableFloat("moveU", rotation.y / ((float)M_PI / 2));
                        loop->GetModel()->SetVariableFloat("moveV", rotation.y / ((float)M_PI / 2));
                    }
                } else {
                    mAccessPointAnimes[i].mOpen->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mLoop->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mHostileOpen->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mHostileLoop->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mEventOpen->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mEventLoop->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mLargeOpen->GetModel()->ResetTimer();
                    mAccessPointAnimes[i].mLargeLoop->GetModel()->ResetTimer();
                }
            }
        }
        mNearAccessPointNum = mAccessPoints.size();
        for (unsigned int i = 0; i < mAccessPoints.size(); i++) {
            if (mAccessPoints[i].mIsFar) {
                mNearAccessPointNum--;
            }
        }

        // Name of the place.
        if (mIsMapNameShown != 0) {
            mMapName->MeltTask();
            if (mMapNameFrame > mMapNameTime) {
                mMapName->SetTimerStep(-1.0f);
                if (mMapName->GetTimer() <= 0.0f) {
                    mIsMapNameShown = 0;
                }
            } else {
                mMapName->SetTimerStep(1.0f);
                if (mMapName->IsFinished()) {
                    mMapNameFrame++;
                }
            }
            const wchar_t* name = GetMapLinkName(mMapNameId);
            int type = GetMapLinkFrameType(mMapNameId);
            if (name != 0) {
                float width = atn::Font::Order()->GetFontSizeUnicode(20.0f, name, 1, 1, 0.0f);
                mMapName->SetVariableString("mapName", name);
                mMapName->SetVariableFloat("strLength", width);
                mMapName->SetVariableFloat("type", (float)type);
            }
        }
    }

    // Bar with a help text.
    if (isEventWithoutBars || GameTask::Order()->GetState() == GameTask::STATE_PLAY ||
        GameTask::Order()->GetState() == GameTask::STATE_REPLAY ||
        GameTask::Order()->GetState() == GameTask::STATE_LEARN_RESULT ||
        GameTask::Order()->GetState() == GameTask::STATE_MP_RESULT ||
        GameTask::Order()->GetState() == GameTask::STATE_BATTLE_VIEW) {
        if (mMusic != 0 && !mMusic->IsFinished()) {
            mMusic->MeltTask();
        }
        mInfoBar->MeltTask();
        if (mInfo.mIsShown != 0) {
            std::vector<std::wstring> lines;
            const wchar_t* help = 0;
            wchar_t text[256];
            memset(text, 0, sizeof(text));
            switch (mInfo.mType) {
                case InfoParam::TYPE_TEXT:
                    help = mInfo.mText.c_str();
                    break;
                case InfoParam::TYPE_SKILL:
                    if (mInfo.mSkill != 0 && mInfo.mHelpSkill != 0) {
                        wchar_t name[256];
                        atn::swprintf(name, L"[%s]\0", mInfo.mSkill->mName);
                        lines.push_back(name);
                        help = mInfo.mHelpSkill->mHelp;
                    }
                    break;
                case InfoParam::TYPE_WEAK_POINT:
                    if (mInfo.mChara != 0) {
                        if (!mInfo.mChara->HasWeakPoint(text)) {
                            atn::swprintf(text, L"??????\0");
                        }
                        help = text;
                    }
                    break;
            }
            if (help != 0) {
                WrapTextLines(lines, help, 100000.0f, 16.0f, true, 1, 0.0f, 0);
                while (lines.size() < 3) {
                    lines.push_back(L"\0");
                }
                mInfoBar->SetTimerStep(1.0f);
                mInfoBar->SetVariableString("desc0", lines[0].c_str());
                mInfoBar->SetVariableString("desc1", lines[1].c_str());
                mInfoBar->SetVariableString("desc2", lines[2].c_str());
                mInfoBar->SetVariableString("desc3", L"\0");
            }
            mInfoBarFrame = 2;
        } else if (mInfoBarFrame > 0) {
            mInfoBarFrame--;
            mInfoBar->SetTimerStep(1.0f);
        } else {
            mInfoBar->SetTimerStep(-1.0f);
        }
        if (mInfoBar->GetTimer() >= 10.0f) {
            mInfoBar->SetTimer(10.0f);
        }
        mInfo.mIsShown = 0;
    }

    if (isEventWithoutBars || GameTask::Order()->GetState() == GameTask::STATE_PLAY ||
        GameTask::Order()->GetState() == GameTask::STATE_REPLAY ||
        GameTask::Order()->GetState() == GameTask::STATE_BATTLE_VIEW) {
        // Numbers of the healings of the enemies.
        if (mHpHeal != 0) {
            for (unsigned int i = 0; i < mEnemyHealPopups.size(); i++) {
                const EnemyHealPopup& popup = mEnemyHealPopups[i];
                const atn::Matrix3x4* head = popup.mChara->GetModel()->GetNodeMatrix("head");
                atn::Vector3 position =
                    head != 0 ? head->GetTranslation() : popup.mChara->GetColliCapsule()->GetShape().mEnd;
                position.y += 5.0f;
                atn::Vector3 screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                if (0.0f < screenPosition.z && screenPosition.z < 1.0f) {
                    mHpHeal->SetTimer((float)popup.mFrame);
                    mHpHeal->SetVariablePos("base_point", screenPosition.x, 0);
                    mHpHeal->SetVariablePos("base_point", screenPosition.y, 1);
                    mHpHeal->SetVInt("damage", popup.mValue, 0);
                    mHpHeal->SetVInt("damageSub", popup.mValue, 0);
                    mHpHeal->AdvanceTimer();
                    mHpHeal->DrawLayout(1);
                }
            }
        }

        // HP over the nearest eight characters.
        if (SetConfig::GetInstance() == 0 || SetConfig::GetInstance()->GetBattleUI().mDrawEnemyHP != 0) {
            atn::Vector3 center;
            if (PlayerManager::Order()->GetLeader() != 0) {
                center = PlayerManager::Order()->GetLeader()->GetPosition();
            }
            float distances[8];
            CharaTask* charas[8];
            farthest = 1.0e16f;
            int index = 0;
            for (int i = 0; i < 8; i++) {
                distances[i] = farthest;
                charas[i] = 0;
            }
            for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (!enemy->GetStatus()->IsDead() && enemy->IsLiving() && !enemy->IsUntargetable() &&
                    enemy->GetAIData()->mBattleMode != 0 && enemy->GetShowStatus() && !enemy->IsBoss() &&
                    !(MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->IsOwnSide(enemy))) {
                    enemyDistance = (center - enemy->GetPosition()).GetSquareLength();
                    enemyDistance *= enemy->GetInfoDistanceRate();
                    if (HasEnemyHeal(enemy)) {
                        enemyDistance = 0.01f;
                    }
                    int isVisible = 0;
                    if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen()) {
                        if (TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_AREA) {
                            isVisible = 1;
                        }
                    } else if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW || MP::Manager2::Instance() != 0) {
                        if (enemyDistance < 900.0f ||
                            (enemy->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                             enemy->GetCtrlModeSub() == CharaTask::CTRL_SUB_DAMAGE)) {
                            isVisible = 1;
                        }
                    }
                    // BUG: farthest never becomes smaller, so a ninth enemy replaces a nearer one.
                    if (isVisible && enemyDistance < farthest) {
                        distances[index] = enemyDistance;
                        charas[index] = enemy;
                        index = 7;
                        for (int i = 6; i >= 0; i--) {
                            if (distances[i] > distances[index]) {
                                index = i;
                            }
                        }
                    }
                }
            }
            for (PlayerTask* chara = PlayerManager::Order()->GetCharaTop(); chara != 0; chara = chara->GetNext()) {
                if (!chara->GetStatus()->IsDead() && chara->IsLiving() && chara->IsVisible() &&
                    chara->GetShowStatus() &&
                    !(MP::Manager2::Instance() != 0 && MP::Manager2::Instance()->IsOwnSide(chara))) {
                    playerDistance = (center - chara->GetPosition()).GetSquareLength();
                    playerDistance *= chara->GetInfoDistanceRate();
                    int isVisible = 0;
                    if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen()) {
                        if (TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_AREA) {
                            isVisible = 1;
                        }
                    } else if (camera->GetMode() != GameCamera::MODE_BIRD_VIEW || MP::Manager2::Instance() != 0) {
                        if (MP::Manager2::Instance() != 0 &&
                            (playerDistance < 900.0f ||
                             (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                              chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_DAMAGE))) {
                            isVisible = 1;
                        }
                    }
                    if (isVisible && playerDistance < farthest) {
                        distances[index] = playerDistance;
                        charas[index] = chara;
                        index = 7;
                        for (int i = 6; i >= 0; i--) {
                            if (distances[i] > distances[index]) {
                                index = i;
                            }
                        }
                    }
                }
            }
            atn::Vector3 position;
            atn::Vector3 screenPosition;
            for (int i = 0; i < 8; i++) {
                if (charas[i] != 0) {
                    const atn::Matrix3x4* head = charas[i]->GetModel()->GetNodeMatrix("head");
                    position = head != 0 ? head->GetTranslation() : charas[i]->GetColliCapsule()->GetShape().mEnd;
                    position.y += 5.0f;
                    screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                    if (0.0f < screenPosition.z && screenPosition.z < 1.0f) {
                        mHp[i]->MeltTask();
                        mHp[i]->SetVariablePos("base_point", screenPosition.x, 0);
                        mHp[i]->SetVariablePos("base_point", screenPosition.y, 1);
                        mHp[i]->SetVariableFloat("leaderOn", 0.0f);
                        mHp[i]->SetVariableFloat("hpRate", charas[i]->GetStatus()->mShownHP /
                                                               (float)charas[i]->GetStatus()->mBaseParam.mMaxHP);
                        if (charas[i]->IsPlayer() || charas[i]->IsFriend()) {
                            mHp[i]->SetVariableFloat("hpColR", 130.0f);
                            mHp[i]->SetVariableFloat("hpColG", 208.0f);
                            mHp[i]->SetVariableFloat("hpColB", 80.0f);
                        } else {
                            mHp[i]->SetVariableFloat("hpColR", 200.0f);
                            mHp[i]->SetVariableFloat("hpColG", 50.0f);
                            mHp[i]->SetVariableFloat("hpColB", 50.0f);
                            if (charas[i]->HasOwnAura()) {
                                mHp[i]->SetVariableFloat("leaderOn", 1.0f);
                            }
                        }
                        unsigned int flags = charas[i]->GetBufferedSkillFlags();
                        if ((flags & CharaTask::SKILL_EFFECT_HEAL) == CharaTask::SKILL_EFFECT_HEAL ||
                            (flags & CharaTask::SKILL_EFFECT_SUPPORT) == CharaTask::SKILL_EFFECT_SUPPORT) {
                            mHp[i]->SetVariableFloat("heal", 1.0f);
                        } else {
                            mHp[i]->ResetTimer();
                            mHp[i]->SetVariableFloat("heal", 0.0f);
                        }
                        if (charas[i]->HasOwnAura()) {
                            mHpShine[i]->MeltTask();
                            mHpShine[i]->SetVariablePos("base_point", screenPosition.x, 0);
                            mHpShine[i]->SetVariablePos("base_point", screenPosition.y, 1);
                        }
                    }
                }
            }
        }

        // Characters that are down.
        if (Config::Order()->GetUI().mShowDownIcon) {
            unsigned int count = 0;
            atn::Vector3 position;
            atn::Vector3 screenPosition;
            for (PlayerTask* chara = FriendManager::GetInstance()->GetFriendTop(); chara != 0;
                 chara = chara->GetNext()) {
                if (!chara->IsUntargetable() && chara->GetAiNo() && !chara->IsFreezeTask()) {
                    position = chara->GetModel()->GetNodeMatrix("hips")->GetTranslation();
                    position.y += 2.0f;
                    screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                    if (0.0f < screenPosition.z && screenPosition.z < 1.0f) {
                        mPointDown[count]->SetVariablePos("base_point", screenPosition.x, 0);
                        mPointDown[count]->SetVariablePos("base_point", screenPosition.y, 1);
                        if (chara->GetStatus()->IsDead()) {
                            mPointDown[count]->MeltTask();
                            mPointDown[count]->SetStep(1.0f);
                            if (mPointDown[count]->IsFinished()) {
                                mPointDown[count]->SetTimer(50.0f);
                            }
                            if (chara->GetStatus()->mLife > 0) {
                                mPointDown[count]->SetVariableString("string0002",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DOWN));
                                mPointDown[count]->SetVariableString("string0006(1)",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DOWN));
                                mPointDown[count]->SetVariableString("string0007(1)",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DOWN));
                            } else {
                                mPointDown[count]->SetVariableString("string0002",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DEAD));
                                mPointDown[count]->SetVariableString("string0006(1)",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DEAD));
                                mPointDown[count]->SetVariableString("string0007(1)",
                                                                     GameTextList::GetInstance()->GetText(
                                                                         ID_ONESHOT_DEAD));
                            }
                        }
                    }
                    count++;
                    if (count >= 6) {
                        break;
                    }
                }
            }
            if (MP::Manager2::Instance() != 0) {
                for (EnemyTask* enemy = EnemyManager::Order()->GetCharaTop(); enemy != 0;
                     enemy = enemy->GetNext()) {
                    if (MP::Manager2::Instance()->FindPlayerByChara(enemy) &&
                        MP::Manager2::Instance()->IsOwnSide(enemy) && !enemy->IsUntargetable() && enemy->GetAiNo() &&
                        !enemy->IsFreezeTask()) {
                        position = enemy->GetModel()->GetNodeMatrix("hips")->GetTranslation();
                        position.y += 2.0f;
                        screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                        if (0.0f < screenPosition.z && screenPosition.z < 1.0f) {
                            mPointDown[count]->SetVariablePos("base_point", screenPosition.x, 0);
                            mPointDown[count]->SetVariablePos("base_point", screenPosition.y, 1);
                            if (enemy->GetStatus()->IsDead()) {
                                mPointDown[count]->MeltTask();
                                mPointDown[count]->SetStep(1.0f);
                                if (mPointDown[count]->IsFinished()) {
                                    mPointDown[count]->SetTimer(50.0f);
                                }
                                if (enemy->GetStatus()->mLife > 0) {
                                    mPointDown[count]->SetVariableString("string0002",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DOWN));
                                    mPointDown[count]->SetVariableString("string0006(1)",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DOWN));
                                    mPointDown[count]->SetVariableString("string0007(1)",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DOWN));
                                } else {
                                    mPointDown[count]->SetVariableString("string0002",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DEAD));
                                    mPointDown[count]->SetVariableString("string0006(1)",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DEAD));
                                    mPointDown[count]->SetVariableString("string0007(1)",
                                                                         GameTextList::GetInstance()->GetText(
                                                                             ID_ONESHOT_DEAD));
                                }
                            }
                        }
                        count++;
                        if (count >= 6) {
                            break;
                        }
                    }
                }
            }
        }

        // Help of an action in the middle or at its place.
        if (mIsReactionShineShown != 0) {
            SetButtonHelp(mReactionShine[mReactionShineHelp.mReactionIndex], 0, &mReactionShineHelp, 1);
            if (mReactionShine[mReactionShineHelp.mReactionIndex]->IsFinished()) {
                mIsReactionShineShown = 0;
                ClearCurrentAccessPoint();
            }
        } else {
            if (mButtonRHelp.mAction == IconInfo::ICON_TALK && !IsNewMap()) {
                if (mReactionOpen[mButtonRHelp.mReactionIndex]->GetTimer() <= 6.0f) {
                    SetButtonHelp(mReactionOpen[mButtonRHelp.mReactionIndex], 0, &mButtonRHelp, 1);
                }
                if (mReactionOpen[mButtonRHelp.mReactionIndex]->GetTimer() >= 6.0f) {
                    SetButtonHelp(mReactionLoop[mButtonRHelp.mReactionIndex],
                                  mReactionArrow[mButtonRHelp.mReactionIndex], &mButtonRHelp, 1);
                }
            }
            if (mButtonRCloseHelp.mAction == IconInfo::ICON_TALK) {
                if (!IsNewMap()) {
                    if (mReactionOpen[mButtonRCloseHelp.mReactionIndex]->GetTimer() <= 6.0f) {
                        mReactionOpen[mButtonRCloseHelp.mReactionIndex]->SetTimer(7.0f);
                    }
                    if (!IsNewMap()) {
                        SetButtonHelp(mReactionOpen[mButtonRCloseHelp.mReactionIndex], 0, &mButtonRCloseHelp, 1);
                    }
                }
                if (mButtonRHelp.mAction != IconInfo::ICON_TALK &&
                    mReactionOpen[mButtonRCloseHelp.mReactionIndex]->IsFinished()) {
                    ClearCurrentAccessPoint();
                }
            }
        }
        mAccessPointScreenPosition.Set(0.0f, 0.0f, 0.0f);
        if (mIsAccessPointUsed != 0) {
            atn::Vector3 position = mAccessPoint.mPosition;
            if (mAccessPoint.mChara != 0) {
                const atn::Matrix3x4* head = mAccessPoint.mChara->GetModel()->GetNodeMatrix("head");
                position = head != 0 ? head->GetTranslation() + atn::Vector3(0.0f, 5.0f, 0.0f)
                                     : mAccessPoint.mChara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f);
            }
            mAccessPointScreenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
        } else {
            mAccessPointScreenPosition.x = atn::GraphicsDevice::Order()->GetScreenWidth() / 2.0f;
            mAccessPointScreenPosition.y = atn::GraphicsDevice::Order()->GetScreenHeight() / 2.0f;
        }
        float offset = 0.0f;
        if (mButtonRHelp.mGimmickAction == IconInfo::ICON_SUB_BATTLE ||
            mButtonRHelp.mGimmickAction == IconInfo::ICON_SUB_RESUME) {
            offset = 30.0f;
        }
        mReactionOpen[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.x, 0);
        mReactionOpen[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.y + offset, 1);
        mReactionLoop[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.x, 0);
        mReactionLoop[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.y + offset, 1);
        mReactionShine[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.x, 0);
        mReactionShine[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.y + offset,
                                                                    1);
        if (mReactionArrow[mButtonRHelp.mReactionIndex] != 0) {
            mReactionArrow[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos", mAccessPointScreenPosition.x, 0);
            mReactionArrow[mButtonRHelp.mReactionIndex]->SetVariablePos("basePos",
                                                                        mAccessPointScreenPosition.y + offset, 1);
        }

        // Marks over the player.
        if (mItemPop != 0 && !mItemPop->IsFinished()) {
            mItemPop->MeltTask();
            CharaTask* chara = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetLeader() : 0;
            if (chara != 0) {
                atn::Vector3 position = chara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f);
                if (chara->GetMainArmsSecond() != 0 && chara->GetCrouch()) {
                    position = chara->GetPosition() + atn::Vector3(0.0f, 13.0f, 0.0f);
                }
                atn::Vector3 screenPosition = atn::RenderManager::Order()->GetScreenPosition(position);
                if (0.0f <= screenPosition.z && screenPosition.z <= 1.0f) {
                    mItemPop->SetVariablePos("pos0001(1)", screenPosition.x, 0);
                    mItemPop->SetVariablePos("pos0001(1)", screenPosition.y, 1);
                }
            }
        }
        if (mItemAtari != 0 && !mItemAtari->IsFinished()) {
            mItemAtari->MeltTask();
            CharaTask* chara = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetLeader() : 0;
            if (chara != 0) {
                atn::Vector3 screenPosition = atn::RenderManager::Order()->GetScreenPosition(
                    chara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f));
                if (0.0f <= screenPosition.z && screenPosition.z <= 1.0f) {
                    mItemAtari->SetVariablePos("pos0001(1)", screenPosition.x, 0);
                    mItemAtari->SetVariablePos("pos0001(1)", screenPosition.y, 1);
                }
            }
        }
    }
    GameUI::Order()->ClearAccessPoints();
}

void GameUI::DrawTacViewLine(CharaTask* from, CharaTask* to, int index, int targetChanged) {
    BattleCharaTask* fromChara = static_cast<BattleCharaTask*>(from);
    BattleCharaTask* toChara = static_cast<BattleCharaTask*>(to);
    atn::Vector3 start = fromChara->GetHateLinePosition();
    atn::Vector3 end = toChara->GetHateLinePosition();
    atn::Vector3 direction = end - start;
    direction.y = 0.0f;
    float distance = direction.GetLength();
    if (!(distance - (fromChara->GetHateLineRadius() * 1.5f + toChara->GetHateLineRadius() * 1.5f) > 1.0f)) {
        return;
    }

    TacViewEffParent* effect = &mTacViewEffParents[index];
    direction.Normalize();
    start += direction * fromChara->GetHateLineRadius() * 1.5f;
    end -= direction * toChara->GetHateLineRadius() * 1.5f;
    if (mIsTacViewEffShown == 0) {
        effect->mLastEnd = end;
        effect->mMoveRate = 0.0f;
    } else if (targetChanged != 0) {
        effect->mMoveRate = 1.0f;
        mSoundFlags |= SOUND_TARGET;
    }
    float width = 0.5f;
    if (effect->mMoveRate > 0.0f) {
        end = atn::Lerp(end, effect->mLastEnd, effect->mMoveRate);
        effect->mMoveRate -= 0.2f;
    } else {
        effect->mLastEnd = end;
    }

    atn::Vector3 target = end - direction * toChara->GetHateLineRadius();
    direction = target - start;
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    float length = direction.GetLength() / 50.0f;
    effect->mStart = atn::TransMatrix(start);
    effect->mStart.Rotate(rotation);
    effect->mStart.Scale(width, width, length);
    effect->mEnd = atn::TransMatrix(start + direction);
    effect->mEnd.Rotate(rotation);
    if (mIsTacViewEffShown == 0) {
        int type = 3;
        if (!from->IsEnemy()) {
            type = 0;
        } else if (from->GetStatus()->IsJobArcher()) {
            type = 2;
        } else if (from->GetStatus()->IsJobMagic()) {
            type = 1;
        }
        atn::EffectManager::GetInstance()->PlayEx(&mTacViewStartEffs[type], -1, 5, &effect->mStart, 0, 0, 1.0f, 0, 0,
                                                  -1, 1);
        atn::EffectManager::GetInstance()->PlayEx(&mTacViewEndEffs[type], -1, 5, &effect->mEnd, 0, 0, 1.0f, 0, 0, -1,
                                                  1);
    }
}

void GameUI::ClearTacViewLines() {
    if (mIsTacViewEffShown != 0) {
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
        atn::EffectManager::GetInstance()->GroupClear(mTacViewStartEffs, 0, 0);
        atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        mIsTacViewEffShown = 0;
    }
}

// Texts of the messages of DiffuseParam::mType.
static const int sDiffuseTexts[] = {
    ID_DIFFUSE_ARMOR_BREAK, ID_DIFFUSE_GUARD_BREAK, ID_DIFFUSE_SLOW, ID_DIFFUSE_STRONG_SLOW, ID_DIFFUSE_SILENCE,
    ID_DIFFUSE_STRONG_SILENCE, ID_DIFFUSE_BARRIER, ID_DIFFUSE_STRONG_BARRIER, ID_DIFFUSE_HEAL, ID_DIFFUSE_RECOVER,
    ID_DIFFUSE_EN_HEAL_BREAK
};

// Inlined in GameUI::UpdateBattleLayouts, the name is descriptive.
static inline bool IsEvent(const GameTask* game) {
    return game->GetState() == GameTask::STATE_EVENT && Event::Manager::GetInstance() != 0;
}

void GameUI::UpdateBattleLayouts() {
    if (mIsBattleLoaded == 0) {
        return;
    }

    const bool isSecond = CoopPlayers::IsSecondTurn();
    if (!isSecond && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN) == 1) {
        GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN, 0, 0);
    }
    mRotateRing->FreezeTask();
    if (mIsRotateRingShown != 0) {
        mRotateRing->MeltTask();
        if (!isSecond && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN) == 0) {
            GameTask::Order()->SetGlobalFlag(GLOBAL_FLAG_ROTATE_RING_SHOWN, 1, 0);
        }
    }
    mWasRotateRingShown = mIsRotateRingShown;
    mIsRotateRingShown = 0;
    for (int i = 0; i < 16; i++) {
        for (int j = 0; j < 5; j++) {
            mHate[i][j]->FreezeTask();
        }
    }
    mResultLvUp->FreezeTask();
    mResultNewSkill->FreezeTask();
    mResultParamOpen->FreezeTask();
    mResultParamLoop->FreezeTask();
    mMagic3->FreezeTask();
    for (int i = 0; i < 3; i++) {
        if (mBattleNotices[i] != 0) {
            mBattleNotices[i]->FreezeTask();
        }
    }
    if (mCircleBreak != 0) {
        mCircleBreak->FreezeTask();
    }
    for (int i = 0; i < 4; i++) {
        if (mShield[i] != 0) {
            mShield[i]->FreezeTask();
        }
    }
    if (mLockOn != 0) {
        mLockOn->FreezeTask();
    }
    mArenaClear->FreezeTask();
    FreezeMagicPoints();

    GameTask* game = GameTask::Order();
    bool isEventWithBars = false;
    if (IsEvent(game) && Event::Manager::s_Instance->IsBlackMaskActive()) {
        isEventWithBars = true;
    }
    int isEventWithoutBars = GameTask::Order()->GetState() == GameTask::STATE_EVENT &&
                    (Event::Manager::s_Instance == 0 || !Event::Manager::s_Instance->IsBlackMaskActive());

    // Marks for the enemies that are slowed.
    if (game->GetCamera().GetMode() != GameCamera::MODE_BIRD_VIEW &&
        game->GetCamera().GetMode() != GameCamera::MODE_CHANT) {
        SortEnemies(&mCharaSortParams, IsSlowed);
        for (unsigned int i = 0; i < 16; i++) {
            if (i < mCharaSortParams.size() && mCharaSortParams[i].mChara != 0) {
                CharaTask* chara = mCharaSortParams[i].mChara;
                atn::Vector3 offset(0.0f, 1.5f, 0.0f);
                int count = 0;
                if (chara->GetStatus()->mHateAttLv > 0 &&
                    (chara->GetStatus()->mImmuneCondition & CharaStatus::COND_SLOW) != CharaStatus::COND_SLOW) {
                    SetHateMark(mHate[i][count++], mCharaSortParams[i].mChara, &offset, 0);
                    if (chara->GetStatus()->mHateAttTime < 180.0f) {
                        SetHateMark(mHate[i][count++], mCharaSortParams[i].mChara, &offset, 0);
                    }
                    if (chara->GetStatus()->mHateAttTime < 90.0f) {
                        SetHateMark(mHate[i][count++], mCharaSortParams[i].mChara, &offset, 0);
                    }
                }
                if (chara->GetStatus()->CheckCondition(CharaStatus::COND_GATHERING_SLOW)) {
                    SetHateMark(mHate[i][count++], mCharaSortParams[i].mChara, &offset, 0);
                }
                if (chara->GetStatus()->CheckCondition(CharaStatus::COND_STOP)) {
                    SetHateMark(mHate[i][count], mCharaSortParams[i].mChara, &offset, 0);
                }
            }
        }
    }

    if (isEventWithoutBars || GameTask::Order()->GetState() == GameTask::STATE_PLAY ||
        GameTask::Order()->GetState() == GameTask::STATE_BATTLE_VIEW) {
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            DrawSkillCount(player);
        }
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            DrawSkillCount(enemy);
        }
    }

    if (AIManager::instance_ != 0) {
        CharaTask* target = 0;
        atn::static_vector<AiTarget, 16>& orders = AIManager::instance_->mTargets;
        for (AiTarget* order = orders.begin(); order != orders.end(); order++) {
            if (order->mType == AiTarget::TYPE_CHARA && order->mChara != 0 && order->mChara->IsLiving() &&
                TacView::instance_ != 0 &&
                TacView::instance_->mIsOpen != 0) {
                target = order->mChara;
            }
        }

        // Lines from the characters to their targets.
        if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen() != 0) {
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
            atn::EffectManager::GetInstance()->SetGroup(mTacViewStartEffs, 0);
            int index = 0;
            if (TacView::GetInstance()->mLineMode == 1) {
                for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    if (player->IsLiving()) {
                        CharaTask* other = player->GetAIData()->mTarget;
                        if (other != 0 && player->GetAIData()->mJob != db::AITable::JOB_CURE_MAGIC) {
                            if (target != 0) {
                                other = target;
                            }
                            if (other != 0 && other->IsNpc()) {
                                DrawTacViewLine(player, other, index, target != mTacViewTarget);
                                index++;
                            }
                        }
                    }
                }
            } else if (TacView::GetInstance()->mLineMode == 0) {
                for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                    if (enemy->IsLiving()) {
                        CharaTask* other = enemy->GetAIData()->mTarget;
                        if (other != 0 && enemy->GetAIData()->mJob != db::AITable::JOB_CURE_MAGIC) {
                            if (other != 0 && other->IsNpc()) {
                                DrawTacViewLine(enemy, other, index, 0);
                                index++;
                            }
                        }
                    }
                }
            }
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            mTacViewTarget = target;
            mIsTacViewEffShown = 1;
        } else {
            ClearTacViewLines();
        }

        // Lines from the own side to the area of a skill.
        AiTarget* area = &AIManager::instance_->mMagicCircleTarget;
        SkillEffect* effect = 0;
        if (area->mType != 4) {
            effect = area->mSkillEffect;
        }
        if (effect != 0) {
            if (mAreaEffect != effect) {
                atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
                atn::EffectManager::GetInstance()->SetGroup(&mAreaStartEff, 0);
                int index = 0;
                for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                     player = player->GetNext()) {
                    if (!player->IsLiving()) {
                        continue;
                    }
                    atn::Vector3 start = player->GetModel()->GetNodeMatrix("head")->GetTranslation();
                    atn::Vector3 direction = area->GetPosition() - start;
                    direction.y = 0.0f;
                    float distance = direction.GetLength();
                    if (!(distance - effect->GetRadius() * 0.8f > 10.0f)) {
                        continue;
                    }
                    direction.Normalize();
                    atn::Vector3 end = area->GetPosition() - direction * (0.7f * effect->GetRadius());
                    end.y += 3.0f;
                    direction = end - start;
                    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
                    float length = direction.GetLength() / 50.0f;
                    mAreaEffParents[index].mStart = atn::TransMatrix(start);
                    mAreaEffParents[index].mStart.Rotate(rotation);
                    mAreaEffParents[index].mStart.Scale(1.0f, 1.0f, length);
                    mAreaEffParents[index].mEnd = atn::TransMatrix(start + direction);
                    mAreaEffParents[index].mEnd.Rotate(rotation);
                    if (mAreaEffect == 0) {
                        atn::EffectManager::GetInstance()->PlayEx(&mAreaStartEff, -1, 5, &mAreaEffParents[index].mStart,
                                                                  0, 0, 1.0f, 0, 0, -1, 1);
                        atn::EffectManager::GetInstance()->PlayEx(&mAreaEndEff, -1, 5, &mAreaEffParents[index].mEnd, 0,
                                                                  0, 1.0f, 0, 0, -1, 1);
                    }
                    index++;
                }
                atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        } else if (mAreaEffect != 0) {
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_SKILL);
            atn::EffectManager::GetInstance()->GroupClear(&mAreaStartEff, 0, 0);
            atn::EffectManager::GetInstance()->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        mAreaEffect = effect;
    }

    if (mMagic3 != 0 && !mMagic3->IsFinished()) {
        mMagic3->MeltTask();
    }
    if (mArenaClear != 0 && !mArenaClear->IsFinished()) {
        mArenaClear->MeltTask();
    }

    if (isEventWithBars) {
        mDiffuseParams.clear();
        mCircleBreak->SetTimerEnd();
    } else if (mDiffuseParams.size() != 0) {
        mCircleBreak->MeltTask();
        if (mDiffuseParams.size() >= 2) {
            mCircleBreak->SetTimerStep(2.0f);
        } else {
            mCircleBreak->SetTimerStep(1.0f);
        }
        mCircleBreak->GetVars().SetVariableString("diffuseType",
                                                  GameTextList::instance_->GetText(
                                                      sDiffuseTexts[mDiffuseParams[0].mType]));
        switch (mDiffuseParams[0].mType) {
        case DiffuseParam::TYPE_FLAME:
        case DiffuseParam::TYPE_FLAME2:
            mCircleBreak->SetVColorRGB("diffuseColor", mFrFlameB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mFrFlameB);
            break;
        case DiffuseParam::TYPE_FREEZE:
        case DiffuseParam::TYPE_FREEZE2:
            mCircleBreak->SetVColorRGB("diffuseColor", mFrFreezeB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mFrFreezeB);
            break;
        case DiffuseParam::TYPE_FOREST:
        case DiffuseParam::TYPE_FOREST2:
            mCircleBreak->SetVColorRGB("diffuseColor", mFrForestB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mFrForestB);
            break;
        case DiffuseParam::TYPE_HOLY:
        case DiffuseParam::TYPE_HOLY2:
            mCircleBreak->SetVColorRGB("diffuseColor", mFrHolyB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mFrHolyB);
            break;
        case DiffuseParam::TYPE_HEAL:
        case DiffuseParam::TYPE_HEAL2:
            mCircleBreak->SetVColorRGB("diffuseColor", mFrHealB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mFrHealB);
            break;
        case DiffuseParam::TYPE_ENEMY_HEAL:
            mCircleBreak->SetVColorRGB("diffuseColor", mEnHealB * 0.5f);
            mCircleBreak->SetVColorRGB("diffuseColorSub", mEnHealB);
            break;
        }
        if (mCircleBreak->IsFinished()) {
            mDiffuseParams.erase(mDiffuseParams.begin());
            if (mDiffuseParams.size() != 0) {
                mCircleBreak->SetTimer(0.0f);
                mSoundFlags |= SOUND_CIRCLE_BREAK;
            }
        }
    }

    if (mBattleNoticeType >= 0 && mDiffuseParams.size() == 0) {
        if (mBattleNoticeFrame >= 0.0f) {
            mBattleNoticeFrame -= atn::RenderConfig::Order()->GetFrameStep();
            if (mBattleNoticeFrame <= 0.0f) {
                switch (mBattleNoticeType) {
                case NOTICE_INCOMING_ENEMY:
                    atn::SE::Play(sSoundNames[7], 1.0f, 0, -1);
                    break;
                case NOTICE_STRONG_ENEMY:
                    atn::SE::Play(sSoundNames[8], 1.0f, 0, -1);
                    break;
                case NOTICE_TENSION_MAX:
                    atn::SE::Play(sSoundNames[9], 1.0f, 0, -1);
                    break;
                }
            }
        } else {
            mBattleNotices[mBattleNoticeType]->MeltTask();
            if (mBattleNotices[mBattleNoticeType]->IsFinished()) {
                mBattleNoticeType = -1;
            }
        }
    }

    if (mBarrierParams.size() != 0) {
        for (unsigned int i = 0; i < mBarrierParams.size(); i++) {
            if (mShield[i] == 0) {
                continue;
            }
            const BarrierParam& param = mBarrierParams[i];
            if (param.mChara != 0) {
                const atn::Matrix3x4* head = param.mChara->GetModel()->GetNodeMatrix("head");
                atn::Vector3 position =
                    head != 0 ? head->GetTranslation() : param.mChara->mColliCapsule.GetEnd();
                position.y += 5.0f;
                atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
                if (0.0f < screenPosition.z && screenPosition.z < 1.0f) {
                    mShield[i]->MeltTask();
                    mShield[i]->SetVariablePos("base_point", screenPosition.x, 0);
                    mShield[i]->SetVariablePos("base_point", screenPosition.y, 1);
                }
            }
            float rate = 0.0f;
            if (param.mMax > 0) {
                rate = MAX(0.0f, MIN(1.0f, (float)param.mCount / (float)param.mMax));
            }
            mShield[i]->SetVariableFloat("hpRate", rate);
        }
    }
    mBarrierParams.clear();

    int isEnabled = !isEventWithBars;
    if (MP::Manager2::Instance() != 0 && !MP::Manager2::Instance()->IsPlayRunning()) {
        isEnabled = 0;
    }
    if (!isEnabled) {
        mLockOnTarget = 0;
        mLastLockOnTarget = 0;
        mLockOn->SetTimerStep(-1.0f);
        mLockOn->SetTimer(0.0f);
    } else {
        CharaTask* chara = mLockOnTarget != 0 ? mLockOnTarget : mLastLockOnTarget;
        if (chara != 0) {
            const atn::Matrix3x4* spine = chara->GetModel()->GetNodeMatrix("spine");
            atn::Vector3 position = spine != 0 ? spine->GetTranslation() : chara->GetColliCapsule()->GetEnd();
            if (chara->mCharaId == db::CHARA_ID_MP_KRAKEN || chara->mCharaId == db::CHARA_ID_KRAKEN ||
                chara->mCharaId == db::CHARA_ID_MAD_KRAKEN) {
                position = chara->GetColliCapsule()->GetEnd();
            }
            atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
            mLockOn->GetVars().SetVariablePos("basePoint", screenPosition.x, 0);
            mLockOn->GetVars().SetVariablePos("basePoint", screenPosition.y, 1);
        }
        if (mLockOnTarget != 0) {
            mLockOn->SetTimerStep(1.0f);
            mLockOn->MeltTask();
        } else {
            mLockOn->SetTimerStep(-1.0f);
            if (mLockOn->GetTimer() > 0.0f) {
                mLockOn->MeltTask();
            }
        }
    }

    if (mResultChara == 0) {
        return;
    }

    // A character has got a new level.
    mResultLvUp->MeltTask();
    const Inventory::CharaExpData* result = 0;
    const atn::static_vector<Inventory::CharaExpData, 8>& results = Inventory::Order()->GetMemberExps();
    for (unsigned int i = 0; i < results.size(); i++) {
        if (results[i].mPlayer == mResultChara) {
            result = &results[i];
            break;
        }
    }
    if (Inventory::Order()->GetLearnResult().mPlayer != 0) {
        result = &Inventory::Order()->mLearnResult;
    }
    if (result != 0) {
        mResultParamOpen->SetVInt("oldLevel", mResultChara->GetStatus()->mBaseParam.mLv - (int)result->mGrowth.mLv, 0);
        mResultParamOpen->SetVInt("nextLevel", mResultChara->GetStatus()->mBaseParam.mLv, 0);
        mResultParamOpen->SetVInt("oldHP", mResultChara->GetStatus()->GetMaxHP() - (int)result->mGrowth.mMaxHP,
                                  0);
        mResultParamOpen->SetVInt("nextHP", mResultChara->GetStatus()->GetMaxHP(), 0);
        mResultParamOpen->SetVInt("oldAtk", mResultChara->GetStatus()->mBaseParam.mAtk - result->mGrowth.mAtk, 0);
        mResultParamOpen->SetVInt("nextAtk", mResultChara->GetStatus()->mBaseParam.mAtk, 0);
        mResultParamOpen->SetVInt("oldMAtk", mResultChara->GetStatus()->mBaseParam.mMAtk - result->mGrowth.mMAtk, 0);
        mResultParamOpen->SetVInt("nextMAtk", mResultChara->GetStatus()->mBaseParam.mMAtk, 0);
        mResultParamOpen->SetVInt("oldDef", mResultChara->GetStatus()->mBaseParam.mDef - result->mGrowth.mDef, 0);
        mResultParamOpen->SetVInt("nextDef", mResultChara->GetStatus()->mBaseParam.mDef, 0);
        mResultParamOpen->SetVInt("oldMDef", mResultChara->GetStatus()->mBaseParam.mMDef - result->mGrowth.mMDef, 0);
        mResultParamOpen->SetVInt("nextMDef", mResultChara->GetStatus()->mBaseParam.mMDef, 0);
        mResultParamOpen->SetVInt("oldAgi", mResultChara->GetStatus()->mBaseParam.mAgi - result->mGrowth.mAgi, 0);
        mResultParamOpen->SetVInt("nextAgi", mResultChara->GetStatus()->mBaseParam.mAgi, 0);
        mResultParamLoop->SetVInt("oldLevel", mResultChara->GetStatus()->mBaseParam.mLv - (int)result->mGrowth.mLv, 0);
        mResultParamLoop->SetVInt("nextLevel", mResultChara->GetStatus()->mBaseParam.mLv, 0);
        mResultParamLoop->SetVInt("oldHP", mResultChara->GetStatus()->GetMaxHP() - (int)result->mGrowth.mMaxHP,
                                  0);
        mResultParamLoop->SetVInt("nextHP", mResultChara->GetStatus()->GetMaxHP(), 0);
        mResultParamLoop->SetVInt("oldAtk", mResultChara->GetStatus()->mBaseParam.mAtk - result->mGrowth.mAtk, 0);
        mResultParamLoop->SetVInt("nextAtk", mResultChara->GetStatus()->mBaseParam.mAtk, 0);
        mResultParamLoop->SetVInt("oldMAtk", mResultChara->GetStatus()->mBaseParam.mMAtk - result->mGrowth.mMAtk, 0);
        mResultParamLoop->SetVInt("nextMAtk", mResultChara->GetStatus()->mBaseParam.mMAtk, 0);
        mResultParamLoop->SetVInt("oldDef", mResultChara->GetStatus()->mBaseParam.mDef - result->mGrowth.mDef, 0);
        mResultParamLoop->SetVInt("nextDef", mResultChara->GetStatus()->mBaseParam.mDef, 0);
        mResultParamLoop->SetVInt("oldMDef", mResultChara->GetStatus()->mBaseParam.mMDef - result->mGrowth.mMDef, 0);
        mResultParamLoop->SetVInt("nextMDef", mResultChara->GetStatus()->mBaseParam.mMDef, 0);
        mResultParamLoop->SetVInt("oldAgi", mResultChara->GetStatus()->mBaseParam.mAgi - result->mGrowth.mAgi, 0);
        mResultParamLoop->SetVInt("nextAgi", mResultChara->GetStatus()->mBaseParam.mAgi, 0);
        if (mIsNewSkillListed == 0) {
            if (mResultChara->IsMainChara()) {
                int type = db::GetPlayerTypeFromCharaId(mResultChara->GetCharaId());
                const PlayerSkillParam* param =
                    GetPlayerSkillParam(type,
                                        mResultChara->GetStatus()->mNakedParam.mLv - result->mLevelUpNum);
                if (param != 0 && Config::Order()->mIsDemo == 0) {
                    int count = 0;
                    for (int i = 0; i < 0x80; i++) {
                        if (param->mLearned[i] == 0 && mResultChara->GetStatus()->IsLearnedSkill(i, 0)) {
                            mNewSkills.push_back(db::GetSkillGrowth(i));
                            count++;
                            if (count >= 2) {
                                break;
                            }
                        }
                    }
                }
            }
            if (Inventory::Order()->mLearnedSkill > 0) {
                const db::SkillGrowth* skill = db::GetSkillGrowth(Inventory::Order()->mLearnedSkill);
                if (skill != 0) {
                    mNewSkills.push_back(skill);
                    mResultLvUp->SetTimerEnd();
                }
            }
            mIsNewSkillListed = 1;
        }
        if (HasNewSkill() && mNewSkillIndex < (int)mNewSkills.size() && mResultLvUp->IsFinished()) {
            mNewSkillFrame++;
            if (mNewSkillFrame >= 30) {
                if (mNewSkillFrame == 30) {
                    atn::SE::Play("SE_UI001_017", 1.0f, 0, -1);
                }
                mResultNewSkill->MeltTask();
                mResultNewSkill->GetVars().SetVariableString("skillName00", mNewSkills[mNewSkillIndex]->mName.c_str());
                mResultNewSkill->GetVars().SetVariableString("skillName01", mNewSkills[mNewSkillIndex]->mName.c_str());
                mResultNewSkill->GetVars().SetVariableString("skillName02", mNewSkills[mNewSkillIndex]->mName.c_str());
                mResultNewSkill->GetVars().SetVariableString("skillName03", mNewSkills[mNewSkillIndex]->mName.c_str());
                ShowInfo(mNewSkills[mNewSkillIndex]->mHelp.c_str());
                if (mResultNewSkill->IsFinished() && mNewSkillIndex + 1 < (int)mNewSkills.size()) {
                    mNewSkillFrame = 0;
                    mNewSkillIndex++;
                    mResultNewSkill->SetTimer(0.0f);
                }
            }
        }
    } else {
        mResultChara = 0;
        mResultFrame = 0;
        mIsResultParamDrawn = 0;
        mIsResultKept = 0;
    }

    if (mIsResultKept != 0 && mResultFrame >= 120) {
        mResultFrame = 119;
    }
    if (mResultFrame > 120) {
        mResultParamOpen->MeltTask();
        if (mResultParamOpen->GetTimer() <= 1.0f) {
            mResultChara = 0;
            mResultFrame = 0;
        }
    } else if (mResultFrame == 120) {
        mResultParamOpen->MeltTask();
        mResultParamOpen->SetTimerStep(-1.0f);
        mResultParamOpen->SetTimerEnd();
    } else if (mResultFrame != 0) {
        if (mResultParamOpen->IsFinished()) {
            mResultParamLoop->MeltTask();
            if (mIsResultParamDrawn == 0) {
                mResultParamLoop->DrawLayout(1);
                mIsResultParamDrawn = 1;
            }
        } else {
            mResultParamOpen->MeltTask();
        }
    }
    if (Inventory::Order()->mLearnedSkill > 0) {
        mResultLvUp->FreezeTask();
        mResultParamOpen->FreezeTask();
        mResultParamLoop->FreezeTask();
    }
    mIsResultKept = 0;
    mResultFrame++;
}

void GameUI::UpdateTacViewCursor(int visible, int hideNames) {
    if (mIsBattleLoaded == 0) {
        return;
    }

    if (mCursor->IsFreezeTask()) {
        mCursor->SetTimer(0.0f);
    }
    mCursor->FreezeTask();
    mEventIconNewMapOpen->FreezeTask();
    mEventIconNewMapLoop->FreezeTask();
    if (!visible) {
        mOverlookWaitFrame = 1;
        if (mReplay.mAnimes[REPLAY_REMAIN] != 0) {
            mReplay.mAnimes[REPLAY_REMAIN]->FreezeTask();
            mReplay.mAnimes[REPLAY_REMAIN]->SetTimer(0.0f);
            for (int i = 0; i < 4; i++) {
                mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->FreezeTask();
                mReplay.mAnimes[REPLAY_REMAIN_LIST + i]->SetTimer(0.0f);
            }
        }
    } else {
        if (mOverlookWaitFrame >= 0) {
            mOverlookWaitFrame--;
        }
        int isVisible = 0;
        mEventIconAction = ICON_ACTION_NONE;
        TacView* view = TacView::GetInstance();
        if (view != 0 && view->IsOpen() != 0) {
            atn::Vector3 center;
            center = GameTask::Order()->GetCamera().mBirdViewTarget;
            if (view->mTarget.IsValid()) {
                mCursorAngle -= 2 * (float)M_PI / 50.0f;
                mCursorAngle = atn::NormalizeAngle(mCursorAngle);
            } else if (view->GetArea().mKind != TacView::Area::KIND_NONE) {
                mCursorAngle -= 2 * (float)M_PI / 100.0f;
                mCursorAngle = atn::NormalizeAngle(mCursorAngle);
            } else {
                mCursorAngle = 0.0f;
            }
            float size = 20.0f;
            atn::Vector3 scale(size, size, size);
            scale *= 3.5f;
            atn::Vector3 rotation(-(float)M_PI / 2.0f, mCursorAngle, 0.0f);
            center.y += 1.0f;
            atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(center);
            if (TacView::GetInstance()->GetTarget().mType != TacView::Target::TYPE_CHARA &&
                TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_NONE) {
                mCursor->MeltTask();
                mCursor->GetVars().SetVariablePos("base_pos", screenPosition.x, 0);
                mCursor->GetVars().SetVariablePos("base_pos", screenPosition.y, 1);
                if (mCursor->GetTimer() >= 5.0f) {
                    mCursor->SetTimer(5.0f);
                }
            }
            if (TacView::GetInstance()->GetArea().mKind != TacView::Area::KIND_NONE) {
                atn::Vector3 position;
                position = GameTask::Order()->GetCamera().mBirdViewTarget;
                int isMarked = 1;
                SkillEffect* effect = 0;
                if (TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_AREA) {
                    float nearest = 1.0e16f;
                    for (unsigned int i = 0; i < 32; i++) {
                        SkillEffect* other = SkillEffectManager::instance_->GetEffect(i);
                        if (other->mOwner != 0) {
                            atn::Sphere area;
                            area.mCenter = other->GetPosition();
                            area.mRadius = other->GetRadius();
                            float radius = 6.0f + area.mRadius;
                            float squareDistance = (area.mCenter - position).GetSquareLength();
                            if (other->GetRadius() > 15.0f && squareDistance < radius * radius &&
                                squareDistance < nearest &&
                                (other->mSkill->mFlags & db::Skill::FLAG_AURA) != db::Skill::FLAG_AURA) {
                                effect = other;
                                nearest = squareDistance;
                            }
                        }
                    }
                }
                atn::Vector2 uvStart(0.0f, 0.0f);
                atn::Vector2 uvEnd(1.0f, 1.0f);
                if (effect != 0) {
                    const db::SkillBase* skill = effect->mSkill;
                    if (effect->IsSkillChanged()) {
                        skill = &effect->mChangedSkill;
                    }
                    if (skill == 0 || (skill->mFlags & db::Skill::FLAG_NO_DIFFUSE) == db::Skill::FLAG_NO_DIFFUSE) {
                        isMarked = 0;
                    }
                } else {
                    isMarked = 0;
                }
                bool isSelected = TacView::GetInstance()->IsAreaSelected();
                atn::Color color;
                atn::Color back;
                if (!isSelected) {
                    color = mCommandF;
                    back = mCommandB;
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -12.0f, uvStart, uvEnd,
                                                               back.ToArgb(), 0, &mIconMark2Shine, 0);
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -13.0f, uvStart, uvEnd,
                                                               color.ToArgb(), 0, &mIconMark2, 0);
                    TacView::GetInstance()->SetAreaTarget(0);
                } else if (isMarked) {
                    GetSkillAreaColors(effect, &color, &back);
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -12.0f, uvStart, uvEnd,
                                                               back.ToArgb(), 0, &mIconMark2Shine, 0);
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -13.0f, uvStart, uvEnd,
                                                               color.ToArgb(), 0, &mIconMark2, 0);
                    TacView::GetInstance()->SetAreaTarget(effect);
                } else {
                    color = mWindF;
                    back = mWindB;
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -12.0f, uvStart, uvEnd,
                                                               back.ToArgb(), 0, &mIconMark2Shine, 0);
                    atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, scale, -13.0f, uvStart, uvEnd,
                                                               color.ToArgb(), 0, &mIconMark2, 0);
                    TacView::GetInstance()->SetAreaTarget(0);
                }
            }
            if (mReplay.mAnimes[REPLAY_REMAIN] != 0 && view->mTarget.IsValid()) {
                isVisible = 1;
                mEventIconAction = TacView::GetInstance()->GetEventIconAction();
                if (mEventIconAction == ICON_ACTION_NONE) {
                    isVisible = 0;
                }
            }
        }
        if (TacView::GetInstance() != 0 && TacView::GetInstance()->mCloseFrame > 0) {
            isVisible = 0;
        }

        if (isVisible) {
            if (mEventIconState == EVENT_ICON_CLOSED) {
                mEventIconState = EVENT_ICON_OPENING;
            }
        } else if (mEventIconState == EVENT_ICON_OPEN) {
            mEventIconState = EVENT_ICON_CLOSING;
            mEventIconNewMapOpen->SetTimer(10.0f);
        }
        switch (mEventIconState) {
        case EVENT_ICON_CLOSED:
            mEventIconNewMapOpen->SetTimer(0.0f);
            mEventIconNewMapLoop->SetTimer(0.0f);
            break;
        case EVENT_ICON_OPENING:
            mEventIconNewMapOpen->MeltTask();
            if (mEventIconNewMapOpen->GetTimer() >= 5.0f) {
                mEventIconState = EVENT_ICON_OPEN;
            }
            break;
        case EVENT_ICON_OPEN:
            mEventIconNewMapLoop->MeltTask();
            break;
        case EVENT_ICON_CLOSING:
            mEventIconNewMapOpen->MeltTask();
            if (mEventIconNewMapOpen->GetTimer() >= mEventIconNewMapOpen->GetLastFrame()) {
                mEventIconState = EVENT_ICON_CLOSED;
            }
            break;
        }
        if (mEventIconState != EVENT_ICON_CLOSING) {
            wchar_t text[32];
            wchar_t button[4];
            float x = 15.0f;
            memset(text, 0, sizeof(text));
            memset(button, 0, sizeof(button));
            switch (mEventIconAction) {
            case ICON_ACTION_TARGET:
                wcscpy(text, L"TARGET?");
                wcscpy(button, L"A");
                break;
            case ICON_ACTION_RETURN:
                wcscpy(text, L"RETURN?");
                wcscpy(button, L"A");
                break;
            case ICON_ACTION_ORDER:
                wcscpy(text, L"ORDER?");
                wcscpy(button, L"A");
                break;
            }
            mEventIconNewMapOpen->GetVars().SetVariableString("string0001(1)", text);
            mEventIconNewMapOpen->GetVars().SetVariableString("string0002(1)", text);
            mEventIconNewMapLoop->GetVars().SetVariableString("string0001(1)", text);
            mEventIconNewMapLoop->GetVars().SetVariableString("string0002(1)", text);
            mEventIconNewMapOpen->GetVars().SetVariableString("buttonStr(1)(1)", button);
            mEventIconNewMapLoop->GetVars().SetVariableString("buttonStr(1)(1)", button);
            mEventIconNewMapOpen->GetVars().SetVariablePos("pos0001(2)", x, 2);
            mEventIconNewMapLoop->GetVars().SetVariablePos("pos0001(2)", x, 2);
            mEventIconNewMapOpen->GetVars().SetVariablePos("pos0007(2)", 385.0f, 0);
            mEventIconNewMapLoop->GetVars().SetVariablePos("pos0007(2)", 385.0f, 0);
            mEventIconNewMapOpen->GetVars().SetVariablePos("pos0007(2)", 260.0f, 1);
            mEventIconNewMapLoop->GetVars().SetVariablePos("pos0007(2)", 260.0f, 1);
        }
    }

    if (hideNames == 0) {
        UpdateEnemyNames();
    }
    UpdateSkillAreaNames();
}

void GameUI::UpdateEnemyNames() {
    if (mIsBattleLoaded == 0) {
        return;
    }

    float width = atn::GraphicsDevice::Order()->GetScreenWidth();
    float height = atn::GraphicsDevice::Order()->GetScreenHeight();
    float distances[32];
    for (int i = 0; i < 32; i++) {
        distances[i] = 1.0e16f;
        mOverlookCharas[i] = 0;
        mOverlookOrder[i] = -1;
        mOverlookInfo[i]->FreezeTask();
    }
    if (mOverlookWaitFrame >= 1) {
        for (int i = 0; i < 32; i++) {
            mRingScales[i] = 0.0f;
        }
    }
    if (MP::Manager2::Instance() != 0 && !MP::Manager2::Instance()->IsPlayRunning()) {
        return;
    }

    if (mOverlookWaitFrame < 1) {
        int isVisible = 1;
        if (TacView::GetInstance() != 0) {
            if (TacView::GetInstance()->mArea.mKind == TacView::Area::KIND_AREA &&
                !TacView::GetInstance()->mArea.mIsCommand) {
                isVisible = 0;
            }
            if (TacView::GetInstance()->IsOpen() == 0) {
                isVisible = 0;
            }
        }
        if (isVisible) {
            int count = 0;
            for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->IsFreezeTask() || enemy->IsUntargetable() || enemy->IsDead() || !enemy->IsVisible() ||
                    enemy->GetAiNo() == 0) {
                    continue;
                }
                if (count < 32) {
                    DrawEnemyRing(enemy, &mRingScales[count++]);
                }
            }
        }
    }

    int count = 0;
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (count >= 32) {
            break;
        }
        if (enemy->IsFreezeTask() || enemy->IsUntargetable() || enemy->IsDead() || !enemy->IsVisible()) {
            continue;
        }
        mOverlookCharas[count++] = enemy;
    }

    if (mOverlookWaitFrame < 1) {
        // The enemies are sorted by the vertical distance to the player on the screen.
        atn::Vector3 position;
        atn::Vector3 screenPosition;
        atn::Vector3 offset;
        atn::Vector3 playerPosition = PlayerManager::instance_->GetCharaTop()->GetModel()->GetMatrix().GetTranslation();
        atn::Vector3 center = atn::RenderManager::instance_->GetScreenPosition(playerPosition);
        if (center.z > 1.0f) {
            center *= -1.0f;
        }
        float nearest = 1.0e16f;
        for (int i = 0; i < count; i++) {
            position = mOverlookCharas[i]->GetModel()->GetMatrix().GetTranslation();
            screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
            if (screenPosition.z > 1.0f) {
                screenPosition *= -1.0f;
            }
            offset = screenPosition - center;
            distances[i] = offset.y * offset.y;
            for (int j = 0; j < 32; j++) {
                if (mOverlookOrder[j] < 0 || distances[mOverlookOrder[j]] > distances[i]) {
                    if (j != 31) {
                        // BUG: the ranges overlap, memmove was meant.
                        memcpy(&mOverlookOrder[j + 1], &mOverlookOrder[j], (31 - j) * sizeof(mOverlookOrder[0]));
                    }
                    mOverlookOrder[j] = i;
                    break;
                }
            }
            screenPosition.x -= width * 0.5f;
            screenPosition.y -= height * 0.5f;
            float distance = screenPosition.x * screenPosition.x + screenPosition.y * screenPosition.y;
            if (nearest > distance) {
                nearest = distance;
            }
        }
    } else {
        for (int i = 0; i < 32; i++) {
            mOverlookOrder[i] = i;
        }
    }

    int isEnabled = 1;
    if (GameTask::Order()->GetState() == GameTask::STATE_EVENT && Event::Manager::s_Instance != 0 &&
        Event::Manager::s_Instance->IsBlackMaskActive()) {
        isEnabled = 0;
    }
    if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen() != 0 &&
        TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_AREA) {
        isEnabled = 0;
    }
    CharaTask* target = 0;
    for (int i = 0; i < count; i++) {
        if (isEnabled) {
            int isTarget = 0;
            bool hasTarget = BattleTask::Order() != 0 && BattleTask::Order()->GetReticleOnEnemy() != 0;
            if (hasTarget && BattleTask::Order()->GetReticleChara() == mOverlookCharas[mOverlookOrder[i]]) {
                isTarget = 1;
            }
            atn::ColliBase* colli = BattleTask::Order() != 0 ? BattleTask::Order()->GetReticleColli() : 0;
            if (!mOverlookCharas[mOverlookOrder[i]]->EnableCharaInfo(colli)) {
                isTarget = 0;
            }
            if (mOverlookWaitFrame < 1 || isTarget) {
                if (GameTask::Order()->GetState() != GameTask::STATE_CAMP_MENU) {
                    int isTacView = 0;
                    if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen() != 0) {
                        isTacView = 1;
                    }
                    SetEnemyName(mOverlookCharas[mOverlookOrder[i]], i, isTacView, isTarget);
                }
                if (mOverlookCharas[mOverlookOrder[i]] != 0 && isTarget) {
                    target = mOverlookCharas[mOverlookOrder[i]];
                }
            }
        }
        atn::D2A_TaskInstanceFBig* info = mOverlookInfo[mOverlookOrder[i]];
        if (info->IsFreezeTask() && info->GetTimer() > 0.0f) {
            info->SetTimer(0.0f);
        }
    }

    mWeakpointOpen->FreezeTask();
    mWeakpointLoop->FreezeTask();
    mWeakpointText->FreezeTask();
    if (GameTask::Order()->GetState() == GameTask::STATE_EVENT && Event::Manager::s_Instance != 0 &&
        Event::Manager::s_Instance->IsBlackMaskActive()) {
        mIsWeakpointTextShown = 0;
        mWeakpointOpen->SetTimer(0.0f);
        mWeakpointLoop->SetTimer(0.0f);
        return;
    }
    if (GameTask::Order()->GetState() != GameTask::STATE_CAMP_MENU &&
        GameTask::Order()->GetState() != GameTask::STATE_SHOP &&
        GameTask::Order()->GetState() != GameTask::STATE_SAVE_LOAD &&
        GameTask::Order()->GetState() != GameTask::STATE_LEARN_RESULT &&
        GameTask::Order()->GetState() != GameTask::STATE_TUTORIAL &&
        GameTask::Order()->GetState() != GameTask::STATE_BATTLE_VIEW && GameTask::Order()->mActionCameraChara == 0) {
        if (mIsWeakpointTextShown != 0) {
            mWeakpointTextFrame++;
            mWeakpointText->MeltTask();
            if (mWeakpointTextFrame < 150) {
                if (HomeButtonMenu::instance_ == 0 || HomeButtonMenu::instance_->mState != HomeButtonMenu::STATE_OPEN) {
                    if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_WEAKPOINT)) {
                        mWeakpointTextFrame = 150;
                    }
                }
            }
            if (mWeakpointTextFrame == 150) {
                mWeakpointText->SetTimerStep(-1.0f);
            }
            if (mWeakpointTextFrame > 150 && mWeakpointText->GetTimer() <= 1.0f) {
                mIsWeakpointTextShown = 0;
                mWeakpointOpen->SetTimer(0.0f);
                mWeakpointLoop->SetTimer(0.0f);
            }
            return;
        }

        wchar_t text[256];
        if (target == 0 || !target->HasWeakPoint(text)) {
            mWeakpointTarget = 0;
            mIsWeakpointTextShown = 0;
            mWeakpointOpen->SetTimer(0.0f);
            mWeakpointLoop->SetTimer(0.0f);
            return;
        }
        mWeakpointTarget = target;
        atn::Vector4 uv = Config::Order()->GetKeyInput().GetButtonUv(CharaPadData::ACTION_WEAKPOINT);
        mWeakpointOpen->SetVariableUv("btnUv", uv);
        mWeakpointOpen->SetVariableUv("btnUvMask", uv);
        mWeakpointLoop->SetVariableUv("btnUv", uv);
        mWeakpointLoop->SetVariableUv("btnUvMask", uv);
        if (mWeakpointOpen->IsFinished()) {
            mWeakpointLoop->MeltTask();
        } else {
            mWeakpointOpen->MeltTask();
        }
        if (HomeButtonMenu::instance_ == 0 || HomeButtonMenu::instance_->mState != HomeButtonMenu::STATE_OPEN) {
            if (Config::Order()->GetKeyInput().Press(CharaPadData::ACTION_WEAKPOINT)) {
                mIsWeakpointTextShown = 1;
                mWeakpointTextFrame = 0;
                mWeakpointText->SetTimer(0.0f);
                mWeakpointText->SetTimerStep(1.0f);
                std::vector<std::wstring> lines;
                WrapTextLines(lines, text, 256.0f, 16.0f, true, 1, 0.0f, 0);
                for (unsigned int i = 0; i < 5; i++) {
                    char name[32];
                    sprintf(name, "text%d", i);
                    if (i < lines.size()) {
                        mWeakpointText->GetVars().SetVariableString(name, lines[i].c_str());
                    } else {
                        mWeakpointText->GetVars().SetVariableString(name, L"");
                    }
                }
            }
        }
    }
}

void GameUI::DrawEnemyRing(CharaTask* chara, float* scale) {
    atn::Vector3 position = chara->GetModel()->GetMatrix().GetTranslation();
    atn::Vector3 rotation(-(float)M_PI / 2.0f, 0.0f, 0.0f);
    float size = 3.5f * (2.0f * chara->GetCollisionRadius());
    position.y += 6.0f;
    int job = chara->GetParam()->mJob;
    int isCursor = 0;
    if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen() != 0 &&
        TacView::GetInstance()->GetTarget().IsValid()) {
        if (TacView::GetInstance()->GetTarget().mType == TacView::Target::TYPE_CHARA &&
            TacView::GetInstance()->GetTarget().mChara == chara &&
            TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_NONE) {
            isCursor = 1;
        }
    }
    if (isCursor) {
        rotation.y += mCursorAngle;
        *scale += 1.0f;
    } else {
        *scale -= 1.0f;
    }
    *scale = MAX(0.0f, MIN(8.0f, *scale));
    size += *scale;

    unsigned int color = 0xFFFFFF;
    int isMarked = 0;
    if (job == 2 || job == 3 || chara->IsBoss() == 1 ||
        (chara->GetAIData()->mTeamAI != 0 &&
         (chara->GetAIData()->mTeamAI->mCharaTeam != 0 ? chara->GetAIData()->mTeamAI->mCharaTeam->mLeader : 0) ==
             chara)) {
        isMarked = 1;
    }
    unsigned int teamColor = 0x0A0AFF;
    if (chara->IsEnemy()) {
        teamColor = 0xFF3C0A;
    }
    unsigned int shineColor;
    if (isMarked) {
        shineColor = teamColor | 0xFF000000;
        color |= 0xFF000000;
        size *= 1.1f;
    } else {
        shineColor = teamColor | 0x80000000;
        color |= 0x20000000;
    }
    if ((TacView::GetInstance() == 0 || TacView::GetInstance()->GetArea().mKind == TacView::Area::KIND_NONE) &&
        MP::Manager2::Instance() == 0) {
        atn::Vector2 uvStart(0.0f, 0.0f);
        atn::Vector2 uvEnd(1.0f, 1.0f);
        atn::Vector3 rectScale(size, size, size);
        atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, rectScale, -11.0f, uvStart, uvEnd, color, 0,
                                                   &mIconMark, 0);
        atn::DrawHelper::instance_->DrawD3RectMask(position, rotation, rectScale, -10.0f, uvStart, uvEnd, shineColor, 0,
                                                   &mIconMarkShine, 0);
    }
}

void GameUI::SetEnemyName(CharaTask* chara, int index, int isTacView, int isTarget) {
    if (chara == 0) {
        return;
    }

    atn::D2A_TaskInstanceFBig* info = mOverlookInfo[mOverlookOrder[index]];
    info->SetVariableFloat("leader", 0.0f);
    info->MeltTask();
    if ((TacView::GetInstance()->GetTarget().IsValid() &&
         TacView::GetInstance()->GetTarget().mType == TacView::Target::TYPE_CHARA &&
         TacView::GetInstance()->GetTarget().mChara == chara) ||
        isTacView == 0) {
        info->SetStep(1.0f);
        info->SetVariablePos("basePoint", index + 1, 4);
    } else {
        info->SetStep(-1.0f);
        info->SetVariablePos("basePoint", index + 100, 4);
    }

    if (isTarget == 0) {
        const atn::Matrix3x4* head = chara->GetModel()->GetNodeMatrix("head");
        atn::Vector3 position = head != 0 ? head->GetTranslation() : chara->GetColliCapsule()->GetEnd();
        atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
        if (screenPosition.z > 1.0f) {
            screenPosition *= -1.0f;
        }
        info->SetVariablePos("basePoint", screenPosition.x, 0);
        info->SetVariablePos("basePoint", screenPosition.y, 1);
    } else {
        float x = atn::GraphicsDevice::instance_->GetWidth() * 0.5f;
        float y = atn::GraphicsDevice::instance_->GetHeight() * 0.5f;
        info->SetVariablePos("basePoint", x + 15.0f, 0);
        info->SetVariablePos("basePoint", y - 15.0f, 1);
    }
    SetJobAttrUv(info, chara->GetParam());

    int level = chara->GetStatus()->mBaseParam.mLv;
    if (chara->IsEnemy()) {
        level = chara->GetStatus()->CalcLevel(1);
    }
    if (chara->GetStatus()->CheckCondition(CharaStatus::COND_LEVEL_DOWN)) {
        level -= 3;
    }
    info->SetVariableString("name", chara->GetCharaIdTable()->mName);
    if (MP::Manager2::Instance() == 0 || chara->IsBoss() == 1) {
        info->SetVariableFloat("showLevel", 1.0f);
        info->SetVariableNumber("nowLv", level, 0);
    } else {
        info->SetVariableFloat("showLevel", 0.0f);
        info->SetVariableNumber("nowLv", 0, 0);
    }

    const db::Skill* skill = 0;
    if (MP::Manager2::Instance() == 0) {
        if (chara->GetStatus()->mSkillPacks[0].mSkillIds[0] != 0) {
            skill = db::GetSkill(chara->GetStatus()->mSkillPacks[0].mSkillIds[0]);
        } else if (chara->HasMainArms()) {
            skill = chara->GetMainArms()->GetSkill(0);
        }
    }
    if (skill != 0 && skill->mId != db::SKILL_ID_MELEE) {
        info->SetVariableFloat("showSkill", 1.0f);
        info->SetVariableString("jobName", skill->mName);
    } else {
        info->SetVariableFloat("showSkill", 0.0f);
        info->SetVariableString("jobName", L"");
    }
}

void GameUI::SetJobAttrIcons(atn::D2A_Task* task, const CharaParam* param) {
    if (param == 0 || task == 0) {
        return;
    }

    task->SetVariableFloat("job01", 1.0f);
    task->SetVariableFloat("job02", 0.0f);
    SetJobIcon(task, param->mJob);
    int attr = param->mAttribute;
    if (attr == CharaParam::ATTRIBUTE_FIRE) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVColorRGB("attrCol01a", sAttrFire);
        task->SetVColorRGB("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == CharaParam::ATTRIBUTE_ICE) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVColorRGB("attrCol01a", sAttrIce);
        task->SetVColorRGB("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == CharaParam::ATTRIBUTE_FOREST) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVColorRGB("attrCol01a", sAttrForest);
        task->SetVColorRGB("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == CharaParam::ATTRIBUTE_WIND) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVColorRGB("attrCol01a", sAttrWind);
        task->SetVColorRGB("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == CharaParam::ATTRIBUTE_HOLY) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVColorRGB("attrCol01a", sAttrHoly);
        task->SetVColorRGB("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == CharaParam::ATTRIBUTE_DARK) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f));
        task->SetVColorRGB("attrCol01a", sAttrDark);
        task->SetVColorRGB("attrCol01b", sAttrBack2);
        task->SetVariableInt("attrBlend", 3);
    } else if (attr == CharaParam::ATTRIBUTE_STAR) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f));
        task->SetVColorRGB("attrCol01a", sAttrStar);
        task->SetVColorRGB("attrCol01b", sAttrBack2);
        task->SetVariableInt("attrBlend", 3);
    } else {
        task->SetVariableFloat("attr01", 0.0f);
    }
}

void GameUI::SetJobIcon(atn::D2A_Task* task, int job) {
    if (job == CharaParam::JOB_ARCHER) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVColorRGB("jobCol01a", sJobArcher);
        task->SetVColorRGB("jobGradation", sJobArcher);
    } else if (job == CharaParam::JOB_MAGIC) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f));
        task->SetVColorRGB("jobCol01a", sJobMagic);
        task->SetVColorRGB("jobGradation", sJobMagic);
    } else if (job == CharaParam::JOB_HEAL) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVColorRGB("jobCol01a", sJobHealer);
        task->SetVColorRGB("jobGradation", sJobHealer);
    } else if (job == CharaParam::JOB_FIGHTER) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVColorRGB("jobCol01a", sJobSoldier);
        task->SetVColorRGB("jobGradation", sJobSoldier);
    } else {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVColorRGB("jobCol01a", sJobOthers);
        task->SetVColorRGB("jobGradation", sJobOthers);
    }
}

void GameUI::SetIcon(atn::D2A_TaskInstance* task, int icon) {
    switch (icon) {
    case COMMAND_ICON_SOLDIER:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobSoldier);
        task->SetVariableColor("jobGradation", sJobSoldier);
        break;
    case COMMAND_ICON_ARCHER:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobArcher);
        task->SetVariableColor("jobGradation", sJobArcher);
        break;
    case COMMAND_ICON_GUARD:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.5f, 0.5f, 0.75f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.5f, 0.5f, 0.75f));
        task->SetVariableColor("jobCol01a", sJobGuard);
        task->SetVariableColor("jobGradation", sJobGuard);
        break;
    case COMMAND_ICON_HEALER:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobHealer);
        task->SetVariableColor("jobGradation", sJobHealer);
        break;
    case COMMAND_ICON_REVERSER:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobReverser);
        task->SetVariableColor("jobGradation", sJobReverser);
        break;
    case COMMAND_ICON_FIRE:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVariableColor("jobCol01a", sAttrFire);
        task->SetVariableColor("jobGradation", sAttrFire);
        break;
    case COMMAND_ICON_ICE:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVariableColor("jobCol01a", sAttrIce);
        task->SetVariableColor("jobGradation", sAttrIce);
        break;
    case COMMAND_ICON_FOREST:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVariableColor("jobCol01a", sAttrForest);
        task->SetVariableColor("jobGradation", sAttrForest);
        break;
    case COMMAND_ICON_WIND:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVariableColor("jobCol01a", sAttrWind);
        task->SetVariableColor("jobGradation", sAttrWind);
        break;
    case COMMAND_ICON_HOLY:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVariableColor("jobCol01a", sAttrHoly);
        task->SetVariableColor("jobGradation", sAttrHoly);
        break;
    default:
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobOthers);
        task->SetVariableColor("jobGradation", sJobOthers);
        break;
    }
}

void GameUI::UpdateSkillAreaNames() {
    if (mIsBattleLoaded == 0) {
        return;
    }

    float width = atn::GraphicsDevice::Order()->GetScreenWidth();
    float height = atn::GraphicsDevice::Order()->GetScreenHeight();
    for (int i = 0; i < 8; i++) {
        mOverlookEffects[i] = 0;
        mOverlookSkill[i]->FreezeTask();
    }
    if (mOverlookWaitFrame >= 1) {
        for (int i = 0; i < 8; i++) {
            mUnk1094[i] = 0.0f;
        }
        return;
    }

    int count = 0;
    for (unsigned int i = 0; i < 32; i++) {
        if (count >= 8) {
            break;
        }
        SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
        const db::SkillBase* skill = effect->mSkill;
        if (effect->IsSkillChanged()) {
            skill = &effect->mChangedSkill;
        }
        if (effect->IsActive() && skill != 0 && IsAreaMagic(skill) && effect->GetRadius() >= 15.0f &&
            skill->mLaunchKind != db::SkillBase::LAUNCH_OWNER && skill->mLaunchKind != db::SkillBase::LAUNCH_TARGET) {
            mOverlookEffects[count++] = effect;
        }
    }
    for (int i = 0; i < count; i++) {
        SetSkillAreaName(mOverlookEffects[i], i);
    }
}

void GameUI::SetSkillAreaName(SkillEffect* effect, int index) {
    if (effect == 0) {
        return;
    }

    int isInside = 0;
    int hasCursor = 0;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 cursor(0.0f, 0.0f, 0.0f);
    if (GameTask::Order() != 0) {
        if (TacView::instance_->GetArea().mKind == TacView::Area::KIND_AREA) {
            cursor = GameTask::Order()->GetCamera().mBirdViewTarget;
            hasCursor = 1;
        } else if (GameTask::Order()->GetCamera().GetMode() == GameCamera::MODE_WALL) {
            cursor = player->GetProgramAction().mTarget;
            hasCursor = 1;
        } else if (GameTask::Order()->GetCamera().GetMode() == GameCamera::MODE_CHANT) {
            if (MP::Manager2::Instance() != 0 && player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE) {
                cursor = player->GetProgramAction().mTarget;
                hasCursor = 1;
            }
        }
    }
    if (hasCursor) {
        atn::Sphere area;
        area.mCenter = effect->GetPosition();
        area.mRadius = effect->GetRadius();
        float radius = 6.0f + area.mRadius;
        if ((area.mCenter - cursor).GetSquareLength() < radius * radius) {
            isInside = 1;
        }
    }
    if (isInside) {
        mOverlookSkill[index]->MeltTask();
        mOverlookSkill[index]->SetStep(1.0f);
        mOverlookSkill[index]->SetVariablePos("base_point", index + 1, 4);
    } else {
        mOverlookSkill[index]->MeltTask();
        mOverlookSkill[index]->SetStep(-1.0f);
        mOverlookSkill[index]->SetVariablePos("base_point", index + 100, 4);
    }

    atn::Vector3 position = effect->GetPosition();
    const db::SkillBase* skill = effect->GetSkill();
    if (effect->mOwner != 0 && skill != 0 && (skill->mFlags & db::Skill::FLAG_AURA) == db::Skill::FLAG_AURA) {
        const atn::Matrix3x4* head = effect->mOwner->GetModel()->GetNodeMatrix("head");
        position = head != 0 ? head->GetTranslation() : effect->mOwner->GetColliCapsule()->GetEnd();
    }
    atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
    if (screenPosition.x < -200.0f || 1000.0f < screenPosition.x || screenPosition.y < -200.0f ||
        1000.0f < screenPosition.y || screenPosition.z > 1.0f || screenPosition.z < 0.0f) {
        mOverlookSkill[index]->FreezeTask();
        return;
    }
    mOverlookSkill[index]->SetVariablePos("base_point", screenPosition.x, 0);
    mOverlookSkill[index]->SetVariablePos("base_point", screenPosition.y, 1);

    const db::SkillBase* nameSkill = effect->GetSkill();
    if (nameSkill != 0) {
        switch (nameSkill->mId) {
        case db::SKILL_ID_HEAL_ENEMY:
        case db::SKILL_ID_HEAL_ENEMY_SMALL:
        case db::SKILL_ID_HEAL_DOPPELGANGER:
        case db::SKILL_ID_HEAL_FRIEND_LONG:
        case db::SKILL_ID_HEAL_ENEMY_WEAK:
        case db::SKILL_ID_HEAL_FRIEND_TRIAL_3:
        case db::SKILL_ID_HEAL_FRIEND_TRIAL_4:
        case db::SKILL_ID_HEAL_DOPPELGANGER_2:
        case db::SKILL_ID_HEAL:
            nameSkill = db::GetSkill(db::SKILL_ID_HEAL_CIRCLE_NAME);
            break;
        case db::SKILL_ID_DIFFUSE_RECOVER:
            break;
        }
        if (nameSkill->mId == db::SKILL_ID_RECOVER) {
            nameSkill = db::GetSkill(db::SKILL_ID_RECOVER_CIRCLE_NAME);
        }
        mOverlookSkill[index]->SetVariableString("skill_name", nameSkill->mName);
    }
    const wchar_t* link = GetSkillAreaText(effect);
    atn::Color color = GetSkillAreaColor(effect);
    mOverlookSkill[index]->SetVariableColor("backColor01", 255.0f * color.r, 255.0f * color.g, 255.0f * color.b);
    mOverlookSkill[index]->SetVariableColor("backColor02", 255.0f * color.r, 255.0f * color.g, 255.0f * color.b);
    mOverlookSkill[index]->SetVariableColor("backColor03", 255.0f * color.r, 255.0f * color.g, 255.0f * color.b);
    mOverlookSkill[index]->SetVariableColor("backColor04", 255.0f * color.r, 255.0f * color.g, 255.0f * color.b);
    mOverlookSkill[index]->SetVariableString("link_name", link);
}

void GameUI::GetSkillAreaColors(const SkillEffect* effect, atn::Color* color, atn::Color* back) {
    *color = atn::Color(0.0f, 0.0f, 0.0f, 1.0f);
    *back = atn::Color(100.0f / 255.0f, 100.0f / 255.0f, 100.0f / 255.0f, 1.0f);
    if (effect == 0) {
        return;
    }
    if (effect->mOwner == 0) {
        return;
    }

    const db::SkillBase* skill = effect->GetSkill();
    if (effect->mOwner->IsEnemy()) {
        if (!IsRecoverCircle(skill)) {
            return;
        }
        *back = mEnHealB;
        *color = mEnHealF;
    } else if (IsRecoverCircle(skill)) {
        *back = mFrHealB;
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (skill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
        *back = mFrFlameB;
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (skill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.0f) {
        *back = mFrFreezeB;
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (skill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
        *back = mFrForestB;
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (skill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f) {
        *back = mFrHolyB;
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else {
        *back = atn::Color(250.0f / 255.0f, 150.0f / 255.0f, 90.0f / 255.0f, 1.0f);
        *color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

atn::Color GameUI::GetSkillAreaColor(const SkillEffect* effect) {
    if (effect != 0 && effect->mOwner != 0 && !effect->mOwner->IsEnemy()) {
        const db::SkillBase* skill = effect->GetSkill();
        if (IsRecoverCircle(skill)) {
            return atn::Color(220.0f / 255.0f, 220.0f / 255.0f, 200.0f / 255.0f, 1.0f);
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_FIRE] > 0.0f) {
            return atn::Color(250.0f / 255.0f, 150.0f / 255.0f, 90.0f / 255.0f, 1.0f);
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.0f) {
            return atn::Color(140.0f / 255.0f, 170.0f / 255.0f, 220.0f / 255.0f, 1.0f);
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_FOREST] > 0.0f) {
            return atn::Color(60.0f / 255.0f, 100.0f / 255.0f, 70.0f / 255.0f, 1.0f);
        }
        if (skill->mAttributes[db::SkillBase::ELEMENT_HOLY] > 0.0f) {
            return atn::Color(250.0f / 255.0f, 240.0f / 255.0f, 130.0f / 255.0f, 1.0f);
        }
        return atn::Color(250.0f / 255.0f, 150.0f / 255.0f, 90.0f / 255.0f, 1.0f);
    }
    return atn::Color(40.0f / 255.0f, 40.0f / 255.0f, 40.0f / 255.0f, 1.0f);
}

const wchar_t* GameUI::GetSkillAreaText(const SkillEffect* effect) {
    const db::SkillBase* skill = 0;
    if (effect != 0) {
        skill = effect->GetSkill();
    }
    if (effect != 0 && effect->mOwner != 0 && !effect->mOwner->IsEnemy()) {
        switch (skill->mId) {
        case db::SKILL_ID_FLARE_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_FIRE);
        case db::SKILL_ID_PROMINENCE_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_FIRE_STRONG);
        case db::SKILL_ID_FREEZE_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_ICE);
        case db::SKILL_ID_BLIZZARD_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_ICE_STRONG);
        case db::SKILL_ID_PLANT_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_FOREST);
        case db::SKILL_ID_FOREST_CIRCLE:
        case db::SKILL_ID_ONLINE_FOREST_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_FOREST_STRONG);
        case db::SKILL_ID_HOLY_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_HOLY);
        case db::SKILL_ID_SHINING_CIRCLE:
        case db::SKILL_ID_ONLINE_SHINING_CIRCLE:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_HOLY_STRONG);
        case db::SKILL_ID_HEAL:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_HEAL);
        case db::SKILL_ID_RECOVER:
            return GameTextList::instance_->GetText(ID_TACVIEW_SKL_HEAL_STRONG);
        default:
            if (IsRecoverCircle(skill)) {
                return GameTextList::instance_->GetText(ID_TACVIEW_SKL_HEAL);
            }
            break;
        }
    }
    if (effect != 0 && skill != 0 && (skill->mFlags & db::Skill::FLAG_NO_DIFFUSE) == db::Skill::FLAG_NO_DIFFUSE) {
        return GameTextList::instance_->GetText(ID_TACVIEW_SKL_DAMAGE);
    }
    if (skill != 0 && (skill->mFlags & db::Skill::FLAG_AURA) == db::Skill::FLAG_AURA) {
        return GameTextList::instance_->GetText(ID_TACVIEW_SKL_EN_LEADER);
    }
    return GameTextList::instance_->GetText(ID_TACVIEW_SKL_ENEMY);
}

void GameUI::ResetFriends() {
    mSortedFriends.clear();
    for (int i = 0; i < 6; i++) {
        PlayerInfo& info = mFriends[i];
        info.mSlideFrame = 0;
        info.mChara = 0;
    }
    UpdateFriends(0);
    for (unsigned int i = 0; i < mSortedFriends.size(); i++) {
        PlayerInfo* info = mSortedFriends[i];
        info->mSlideFrame = 20;
    }
}

void GameUI::UpdateFriends(int) {
    atn::static_vector<CharaTask*, 6> charas;
    for (PlayerTask* chara = FriendManager::instance_->GetFriendTop(); chara != 0; chara = chara->GetNext()) {
        if (chara->IsFreezeTask() && chara->GetCtrlMode() != CharaTask::CONTROL_MODE_EVENT) {
            continue;
        }
        if (chara->IsUntargetable() || chara->GetAiNo() == 0) {
            continue;
        }
        if (0 < chara->GetCharaIdTable()->mFaceNo && chara->GetCharaIdTable()->mFaceNo <= 26) {
            charas.push_back(chara);
            if (charas.full()) {
                break;
            }
        }
    }
    if (MP::Manager2::Instance() != 0) {
        for (int i = 0; i < MP::Manager2::Instance()->GetPlayerNum(); i++) {
            MP::PlayerInfo* player = MP::Manager2::Instance()->GetPlayer(i);
            if (player != MP::Manager2::Instance()->GetMyPlayerInfo() && player->mChara != 0 && player->mValid == 1 &&
                PlayerManager::instance_ != 0 && PlayerManager::instance_->GetCharaTop() != 0 &&
                PlayerManager::instance_->GetCharaTop()->IsSameSide(player->mChara, 1)) {
                charas.push_back(player->mChara);
            }
        }
    }

    for (unsigned int i = 0; i < mSortedFriends.size(); i++) {
        PlayerInfo* info = mSortedFriends[i];
        info->mVisible = 0;
        for (unsigned int j = 0; j < charas.size(); j++) {
            if (charas[j] == info->mChara) {
                info->mVisible = 1;
            }
        }
    }
    for (unsigned int i = 0; i < charas.size(); i++) {
        PlayerInfo* info = FindFriend(charas[i]);
        if (info != 0) {
            info->mChara = charas[i];
            info->mVisible = 1;
        }
    }
    mSortedFriends.clear();
    for (int i = 0; i < 6; i++) {
        if (mFriends[i].mChara != 0) {
            mSortedFriends.push_back(&mFriends[i]);
        }
    }
    std::sort(mSortedFriends.begin(), mSortedFriends.end(), ComparePlayerInfo());
}

void GameUI::ClearPlayerInfo() {
    mPlayer.Clear();
}

void GameUI::ClearIcons() {
    for (int i = 0; i < 6; i++) {
        mOneshotDatas[i].mCurrent = -1;
        for (int j = 0; j < 5; j++) {
            if (&mOneshotDatas[i] != 0) {
                mOneshotDatas[i].mAnim[j]->SetTimer(0.0f);
            }
        }
    }
    mOneshotParams.clear();
}

// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
void GameUI::SetPlayerInfo(CharaTask* chara, PlayerInfo* info, int index) {
    if (MP::Manager2::Instance() != 0 &&
        (MP::Manager2::Instance()->GetPlayStep() != 0 || !MP::Manager2::Instance()->IsPlaying())) {
        return;
    }

    GameTask* game = GameTask::Order();
    int isShown = 1;
    int mode = game->GetGlobalFlag(GLOBAL_FLAG_PLAYER_INFO_MODE);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    int isChased = GameTask::Order()->mIsChased;
    int isCrossbowAnywhere = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_CROSSBOW_ANYWHERE);
    if (mode == 1) {
        if (index != -1 && player != 0) {
            isShown = isShown && (isChased != 0 || (player->HasMainArms() && !isCrossbowAnywhere));
        }
    } else if (mode != 2) {
        if (ChaseManager::sInstance == 0 || ChaseManager::sInstance->GetState() == ChaseManager::STATE_STOPPED) {
            if (player != 0) {
                isShown = isShown && (isChased != 0 || (player->HasMainArms() && !isCrossbowAnywhere) ||
                                      MP::Manager2::Instance() != 0);
            }
        }
    }
    int faceNo = chara->GetCharaIdTable()->mFaceNo;
    isShown = isShown && 0 < faceNo && faceNo <= 26;
    isShown = isShown && (game->GetCamera().GetMode() != GameCamera::MODE_BIRD_VIEW || MP::Manager2::Instance() != 0);
    isShown = isShown && Config::Order()->GetUI().mShowPlayerUI != 0;

    int guardCount = chara->mStatus.GetRestLevelGuardCount();

    int hp = chara->mStatus.mHP;
    if (info->mLastMaxHP != chara->mStatus.mBaseParam.mMaxHP) {
        info->mIsHPFalling = 0;
        info->mHPFrame = 0;
    } else if (chara->mStatus.mBaseParam.mHPRecovery >= 0.0f && (float)(info->mLastHP - hp) >= 1.0f) {
        info->mIsHPFalling = 1;
        info->mHPFrame = 20;
        info->mHpmp->SetTimer(0.0f);
    } else if (chara->mStatus.mBaseParam.mHPRecovery <= 0.0f && (float)(hp - info->mLastHP) >= 1.0f) {
        info->mIsHPFalling = 0;
        info->mHPFrame = 20;
        info->mHpmp->SetTimer(0.0f);
    }
    info->mLastMaxHP = chara->mStatus.mBaseParam.mMaxHP;
    info->mLastHP = hp;
    if (info->mHPFrame > 0) {
        info->mHPFrame--;
        info->mShownHP = atn::Lerp((float)info->mShownHP, (float)hp, 0.15f);
    } else {
        info->mShownHP = hp;
    }
    info->mHPRate = (float)info->mShownHP / (float)chara->mStatus.mBaseParam.mMaxHP;

    if (info->mLv != 0) {
        int frames = 15;
        if (guardCount <= 0) {
            frames = 20;
        }
        int afterLife = chara->mStatus.mLife;
        int beforeLife = info->mLastLife;
        if (beforeLife > afterLife) {
            if (beforeLife - afterLife != 1) {
                info->mLifeFrame = 0;
            } else {
                info->mLifeFrame = frames;
            }
        } else if (info->mLastLevelGuardCount > guardCount) {
            info->mLifeFrame = frames;
        } else if (info->mLifeFrame <= 0) {
            info->mLifeFrame = 0;
        }
        info->mLastLife = chara->mStatus.mLife;
        info->mLastLevelGuardCount = guardCount;
    }

    const db::Skill* skill;
    if (chara->IsMainChara()) {
        skill = GetCharaSkill(chara, PlayerSkillParam::SKILL_TENSION_MAX);
    } else {
        skill = chara->mStatus.mSkillPacks[3].mSkillIds[0] > 0
                    ? db::GetSkill(chara->mStatus.mSkillPacks[3].mSkillIds[0])
                    : 0;
    }
    float tension = MIN(1.0f, chara->mStatus.mTension);
    if (isShown && (tension >= 1.0f || chara->mStatus.HasTensionTime())) {
        info->mTpShine->MeltTask();
    }
    info->mTpRate = tension;
    int life = MAX(0, MIN(5, chara->mStatus.mLife));

    int isEnabled;
    int exp = chara->mStatus.mGrowth.mExp;
    int next = chara->mStatus.GetRestExp();
    float expRate = (float)exp / (float)(exp + next);
    float slide = info->mSlideFrame / 20.0f;
    int hasMagic = GetCharaSkill(chara, PlayerSkillParam::SKILL_AI_ATTACK_1) != 0;
    isEnabled = 1;
    if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_COMMAND_MODE_OFF)) {
        isEnabled = 0;
    }
    hasMagic |= isEnabled;
    float chantRate = 0.0f;
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        (chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHANT ||
         chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_MAGIC)) {
        chantRate = chara->GetChantFrame() / chara->GetChantTime();
    }
    chantRate = MIN(1.0f, chantRate);
    if (!isShown) {
        return;
    }

    atn::D2ARect rect;
    if (info->mHpmp != 0) {
        info->mHpmp->SetVariableFloat("line", index);
        info->mHpmp->SetVariableFloat("join", slide);
        rect = info->mHpmp->GetRect("base_point");
        info->mHpmp->MeltTask();
        info->mHpmp->SetVariableString("chara_name", chara->GetCharaIdTable()->mShortName);
        info->mHpmp->SetVariableFloat("hpRate", info->mHPRate);
        info->mHpmp->SetVariableFloat("expRate", expRate);
        info->mHpmp->SetVariableNumber("nowLv", chara->mStatus.mBaseParam.mLv, 0);
        info->mHpmp->SetVariableNumber("maxLv", chara->mStatus.mNakedParam.mLv, 0);
        info->mHpmp->SetVariableNumber("nowHP", info->mShownHP, 0);
        info->mHpmp->SetVariableNumber("maxHP", chara->mStatus.mBaseParam.mMaxHP, 0);
        if (MP::Manager2::Instance() != 0) {
            info->mHpmp->SetVariableString("nowLv", L"");
            info->mHpmp->SetVariableString("string0016", L"");
        }
        if (chara->mStatus.mBaseParam.mHPRecovery > 0.0f && info->mHPRate < 1.0f) {
            info->mHpmp->SetVariableFloat("heal", 1.0f);
            info->mHpmp->SetVariableColor("flashColor", 255.0f, 255.0f, 255.0f);
        } else {
            if (info->mHPFrame > 0) {
                info->mHpmp->SetVariableFloat("heal", 1.0f);
            } else {
                info->mHpmp->SetVariableFloat("heal", 0.0f);
            }
            if (info->mIsHPFalling != 0) {
                info->mHpmp->SetVariableColor("flashColor", 255.0f, 0.0f, 0.0f);
            } else {
                info->mHpmp->SetVariableColor("flashColor", 0.0f, 255.0f, 0.0f);
            }
        }
        if (chara->IsDead()) {
            info->mHpmp->SetVariableColor("faceColor", 0xFFC83C14u);
        } else {
            info->mHpmp->SetVariableColor("faceColor", 0xFFFFFFFFu);
        }

        atn::Vector4 uv(0.0f, 0.0f, 0.125f, 0.25f);
        if (0 < faceNo && faceNo <= 26) {
            int x = faceNo % 8;
            int y = faceNo / 8;
            uv = atn::Vector4(0.125f * x, 0.25f * y, 0.125f * (x + 1), 0.25f * (y + 1));
        }
        info->mHpmp->SetVariableUv("faceUV", uv);
        info->mHpmp->SetVariableUv("faceMUV", uv);
        if (skill != 0 && skill->mId > 0 && MP::Manager2::Instance() == 0) {
            info->mHpmp->SetVariableFloat("tpBarOn", 1.0f);
            if (chara->mStatus.HasTensionTime()) {
                info->mHpmp->SetVariableFloat("tpRate", chara->mStatus.GetTensionTime() /
                                                            (chara->mStatus.GetTensionTimeMax() + 0.00001f));
            } else {
                info->mHpmp->SetVariableFloat("tpRate", tension);
            }
        } else {
            info->mHpmp->SetVariableFloat("tpBarOn", 0.0f);
        }
        if (hasMagic) {
            float mpRate =
                chara->mStatus.GetMPRate();
            info->mHpmp->SetVariableFloat("mpBarOn", 1.0f);
            info->mHpmp->SetVariableFloat("mpRate", mpRate);
            info->mHpmp->SetVariableFloat("mpMax01", mpRate < 0.25f ? 0.0f : 1.0f);
            info->mHpmp->SetVariableFloat("mpMax02", mpRate < 0.5f ? 0.0f : 1.0f);
            info->mHpmp->SetVariableFloat("mpMax03", mpRate < 0.75f ? 0.0f : 1.0f);
            info->mHpmp->SetVariableFloat("mpMax04", mpRate < 1.0f ? 0.0f : 1.0f);
        } else {
            info->mHpmp->SetVariableFloat("mpBarOn", 0.0f);
        }
    }

    if (info->mTpShine != 0) {
        info->mTpShine->SetVariableRect("base_pos", rect);
        if (skill != 0 && skill->mId > 0) {
            info->mTpShine->SetVariableFloat("faceU", 0.125f * (faceNo % 8));
            info->mTpShine->SetVariableFloat("faceV", 0.25f * (faceNo / 8));
            if (chara->mStatus.HasTensionTime()) {
                info->mTpShine->SetVariableFloat("tpRate", chara->mStatus.GetTensionTime() /
                                                               (chara->mStatus.GetTensionTimeMax() + 0.00001f));
            } else {
                info->mTpShine->SetVariableFloat("tpRate", 1.0f);
            }
        }
    }

    if (info->mLv != 0) {
        info->mLv->SetVariableRect("base_pos", rect);
        info->mLv->MeltTask();
        if (info->mLifeFrame > 0) {
            info->mLifeFrame--;
            info->mLv->SetStep(1.0f);
            info->mLv->SetVariableNumber("beforeLife", guardCount + 1, 0);
            info->mLv->SetVariableNumber("afterLife", guardCount, 0);
        } else {
            info->mLv->SetStep(0.0f);
            if (guardCount <= 0) {
                info->mLv->SetTimer(20.0f * (5 - chara->mStatus.mLife) + 30.0f);
            } else {
                float timer = MAX(0.0f, 15.0f * (2 - guardCount));
                info->mLv->SetTimer(timer);
            }
            info->mLv->SetVariableNumber("beforeLife", guardCount, 0);
            info->mLv->SetVariableNumber("afterLife", guardCount, 0);
        }
        if (guardCount <= 0) {
            info->mLv->SetVariableFloat("colOn", 1.0f);
        } else {
            info->mLv->SetVariableFloat("colOn", 0.0f);
        }
        if (life <= 1) {
            info->mLv->SetVariableFloat("colR", 255.0f);
            info->mLv->SetVariableFloat("colG", 0.0f);
            info->mLv->SetVariableFloat("colB", 0.0f);
        } else if (life <= 2) {
            info->mLv->SetVariableFloat("colR", 255.0f);
            info->mLv->SetVariableFloat("colG", 180.0f);
            info->mLv->SetVariableFloat("colB", 0.0f);
        } else {
            info->mLv->SetVariableFloat("colR", 0.0f);
            info->mLv->SetVariableFloat("colG", 255.0f);
            info->mLv->SetVariableFloat("colB", 100.0f);
        }
    }

    if (info->mIconHelpLoop != 0) {
        info->mIconHelpLoop->SetVariableRect("base_pos", rect);
        if (chara->IsDead()) {
            info->mIconHelpLoop->MeltTask();
            info->mIconHelpLoop->SetStep(1.0f);
        }
        if (chara->mStatus.mLife == 1 && info->mLifeFrame == 0) {
            info->mIconHelpLoop->MeltTask();
            info->mIconHelpLoop->SetStep(1.4f);
        }
        if (0 < faceNo && faceNo <= 26) {
            info->mIconHelpLoop->SetVariableFloat("faceU", 0.125f * (faceNo % 8));
            info->mIconHelpLoop->SetVariableFloat("faceV", 0.25f * (faceNo / 8));
        } else {
            info->mIconHelpLoop->SetVariableFloat("faceU", 0.0f);
            info->mIconHelpLoop->SetVariableFloat("faceV", 0.0f);
        }
        info->mIconHelpLoop->SetVariableString("chara_name", chara->GetCharaIdTable()->mShortName);
        info->mIconHelpLoop->SetVariableNumber("nowLv", chara->mStatus.mBaseParam.mLv, 0);
    }

    if (info->mIconHateLoop != 0) {
        info->mIconHateLoop->SetVariableRect("base_pos", rect);
        if (chara->GetAttractHate()) {
            info->mIconHateLoop->MeltTask();
        }
        if (0 < faceNo && faceNo <= 26) {
            info->mIconHateLoop->SetVariableFloat("faceU", 0.125f * (faceNo % 8));
            info->mIconHateLoop->SetVariableFloat("faceV", 0.25f * (faceNo / 8));
        } else {
            info->mIconHateLoop->SetVariableFloat("faceU", 0.0f);
            info->mIconHateLoop->SetVariableFloat("faceV", 0.0f);
        }
    }

    if (info->mWindShine != 0 && hasMagic) {
        info->mWindShine->SetVariableRect("base_pos", rect);
        float mpRate =
            chara->mStatus.GetMPRate();
        if (mpRate >= 1.0f) {
            info->mWindShine->MeltTask();
        }
    }

    if (info->mLast != 0) {
        info->mLast->SetVariableRect("base_pos", rect);
        info->mLast->SetStep(1.4f);
        if (chara->mStatus.mLife == 1 && info->mLifeFrame == 0) {
            info->mLast->MeltTask();
        }
    }

    int level = chara->mStatus.mBaseParam.mLv;
    if (info->mLastLevel == 0) {
        info->mLastLevel = level;
    }
    if (info->mLastMaxLevel == 0) {
        info->mLastMaxLevel = chara->mStatus.mNakedParam.mLv;
    }
    if (info->mHeal != 0) {
        info->mHeal->SetVariableRect("base_pos", rect);
        if ((info->mLastLevel < level && chara->HasMainArms() &&
             info->mLastMaxLevel == chara->mStatus.mNakedParam.mLv) ||
            (info->mHeal->GetTimer() > 0.0f && info->mHeal->GetTimer() < info->mHeal->GetLastFrame())) {
            info->mHeal->SetVariableNumber("nowLv", level, 0);
            info->mHeal->MeltTask();
        }
    }
    if (info->mLvup != 0) {
        info->mLvup->SetVariableRect("base_pos", rect);
        if (info->mLastMaxLevel < chara->mStatus.mNakedParam.mLv) {
            info->mLvup->SetTimer(0.0f);
        }
        if (!info->mLvup->IsFinished()) {
            info->mLvup->MeltTask();
        }
    }
    info->mLastLevel = level;
    info->mLastMaxLevel = chara->mStatus.mNakedParam.mLv;
}

void GameUI::PlayOneshotIcon(int type, CharaTask* chara) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->PlayOneshotIcon(type, chara);
    }
    if (chara->IsFriend()) {
        OneshotParam param = {type, chara};
        mOneshotParams.push_back(param);
    }
}

void GameUI::DrawSkillCount(CharaTask* chara) {
    if (chara->mDrawCountDown) {
        chara->DrawCountDownUI(this);
        return;
    }
    if (!chara->IsLiving()) {
        return;
    }
    if (chara->GetType() != CharaTask::TYPE_PLAYER && chara->GetAIData()->mBattleMode == 0) {
        return;
    }
    if (chara->mShowStatus != 1) {
        return;
    }
    if (MP::Manager2::Instance() != 0 && chara->GetType() != CharaTask::TYPE_PLAYER &&
        MP::Manager2::Instance()->GetMode() != MP::GAME_MODE_RAID) {
        return;
    }

    if (chara->IsChanting()) {
        const db::Skill* skill = chara->GetSkill();
        if (skill != 0) {
            int isPowerful = (skill->mFlags & db::Skill::FLAG_POWERFUL) != 0;
            atn::Vector3 center = chara->GetChantCountPos();
            atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(center);
            if (chara->IsPlayer()) {
                position = atn::Vector3(320.0f, 170.0f, 0.5f);
            }
            if (0.0f < position.z && position.z < 1.0f) {
                int time = chara->GetRestChantTime();
                if (chara->IsEnemy()) {
                    if (IsAttackMagic(skill)) {
                        DrawCountDown(2, time, position, 1, isPowerful);
                    } else {
                        DrawCountDown(3, time, position, 1, 0);
                    }
                } else {
                    int count = 1;
                    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                    if (player != 0 && player->GetAttractHate()) {
                        count = 2;
                    }
                    if (chara->HasBufferedSkill(db::SKILL_ID_CURE_BOOST, 0)) {
                        count *= 2;
                    }
                    if ((chara->GetStatus()->mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
                        count *= 2;
                    }
                    if (IsAttackMagic(skill)) {
                        DrawCountDown(0, time, position, count, 0);
                    } else {
                        DrawCountDown(1, time, position, count, 0);
                    }
                }
            }
        }
    } else if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
        atn::Vector3 center = chara->GetChantCountPos();
        atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(center);
        if (0.0f < position.z && position.z < 1.0f && !chara->IsEnemy()) {
            int count = 1;
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player != 0 && player->GetAttractHate()) {
                count = 2;
            }
            if (chara->HasBufferedSkill(db::SKILL_ID_CURE_BOOST, 0)) {
                count *= 2;
            }
            if ((chara->GetStatus()->mSkillFlags & db::Skill::FLAG_HASTE) == db::Skill::FLAG_HASTE) {
                count *= 2;
            }
            const db::Skill* skill = TacView::instance_->GetCommandSkill(chara);
            if (skill != 0) {
                int time = chara->GetRestChantTime();
                if (IsAttackMagic(skill)) {
                    DrawCountDown(0, time, position, count, 0);
                } else {
                    DrawCountDown(1, time, position, count, 0);
                }
            }
        }
    } else if (chara->GetStatus()->CheckCondition(CharaStatus::COND_POISON)) {
        atn::Vector3 center = chara->GetPosition() + atn::Vector3(0.0f, 20.0f, 0.0f);
        atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(center);
        int isVisible = 1;
        if (MP::Manager2::Instance() != 0 && !chara->IsPlayer()) {
            isVisible = 0;
        }
        if (isVisible && 0.0f < position.z && position.z < 1.0f) {
            int time = chara->GetStatus()->GetConditionCount(CharaStatus::COND_POISON);
            if (time < 0) {
                time = 0;
            }
            DrawCountDown(4, time, position, 1, 0);
        }
    } else if (chara->GetStatus()->CheckCondition(CharaStatus::COND_BOMB)) {
        atn::Vector3 center = chara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f);
        atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(center);
        if (0.0f < position.z && position.z < 1.0f) {
            int time = chara->GetStatus()->GetConditionCount(CharaStatus::COND_BOMB);
            if (time < 0) {
                time = 0;
            }
            DrawCountDown(5, time, position, 1, 0);
        }
    }
}

void GameUI::DrawCountDown(int type, int time, atn::Vector3 position, int count, int isPowerful) {
    if (mMagicPointNum >= 10) {
        return;
    }

    int seconds = GetChantSeconds(time);
    int frame = CalcChantFrame(time);
    atn::D2A_TaskInstance* point = mMagicPoint[mMagicPointNum];
    atn::D2A_TaskInstanceLittle* speed = mMagicSpeed[mMagicPointNum];
    atn::D2A_TaskInstanceLittle* giga = mMagicPointGiga[mMagicPointNum];
    point->MeltTask();
    point->SetVariablePos("basePoint", position.x, 0);
    point->SetVariablePos("basePoint", position.y, 1);
    speed->SetVariablePos("basePoint", position.x, 0);
    speed->SetVariablePos("basePoint", position.y, 1);
    giga->SetVariablePos("basePoint", position.x, 0);
    giga->SetVariablePos("basePoint", position.y, 1);
    if (time == 0) {
        point->SetVariableString("damage", L"0");
    } else {
        point->SetVariableNumber("damage", seconds, 0);
    }

    int hasPoints = 0;
    int hasSpeed = 0;
    int pointNum = MAX(0, MIN(12, seconds));
    atn::Color color;
    if (type == 0) {
        hasPoints = 1;
        if (count > 1) {
            hasSpeed = 1;
        }
        color = mCountDownColor0;
    } else if (type == 1) {
        hasPoints = 1;
        if (count > 1) {
            hasSpeed = 1;
        }
        color = mCountDownColor1;
    } else if (type == 2) {
        hasPoints = 1;
        if (isPowerful != 0) {
            color = mCountDownColor2Alt;
        } else {
            color = mCountDownColor2;
        }
    } else if (type == 3) {
        hasPoints = 1;
        color = mCountDownColor3;
    } else if (type == 4) {
        color = mCountDownColor4;
    } else if (type == 5) {
        color = atn::Color(240.0f / 255.0f, 0.0f, 0.0f, 1.0f);
    } else {
        color = atn::Color(240.0f / 255.0f, 170.0f / 255.0f, 0.0f, 1.0f);
    }
    point->SetVariableColor("baseColor", color);
    point->SetVariableFloat("colOn", 0.0f);
    point->SetVariableFloat("colR", 255.0f * color.r);
    point->SetVariableFloat("colG", 255.0f * color.g);
    point->SetVariableFloat("colB", 255.0f * color.b);
    for (int i = 0; i < 12; i++) {
        char name[64];
        sprintf(name, "pointCol%02d", i + 1);
        point->SetVariableColor(name, hasPoints && i < pointNum ? 255.0f : 0.0f, 0);
    }
    point->SetVariableColor("hateCol", hasSpeed ? 255.0f : 0.0f, 0);
    if (hasSpeed) {
        speed->MeltTask();
        speed->SetVariableFloat("colOn", 0.0f);
        speed->SetVariableFloat("colR", 255.0f * color.r);
        speed->SetVariableFloat("colG", 255.0f * color.g);
        speed->SetVariableFloat("colB", 255.0f * color.b);
        speed->SetVariableNumber("string0003(1)", count, 0);
    }
    if (time == 0) {
        point->SetTimer(15.0f);
        giga->SetTimer(15.0f);
    } else {
        point->SetTimer(frame);
        giga->SetTimer(frame);
    }
    if (speed->GetTimer() >= 15.0f) {
        speed->SetTimer(14.0f);
    }
    if (isPowerful != 0) {
        giga->MeltTask();
        giga->SetVariableFloat("colOn", 0.0f);
        giga->SetVariableFloat("colR", 50.0f);
        giga->SetVariableFloat("colG", 20.0f);
        giga->SetVariableFloat("colB", 90.0f);
    }
    mMagicPointNum++;
}

void GameUI::AddTargetLock(atn::Vector3 position, atn::Vector3 screenPosition, const atn::Vector2& scale,
                           float distance) {
    for (TargetLockInfo* i = mTargetLockInfos.begin(); i != mTargetLockInfos.end(); i++) {
        if (distance < i->mDistance) {
            if (mTargetLockInfos.full()) {
                mTargetLockInfos.pop_back();
            }
            TargetLockInfo info;
            info.mPosition = position;
            info.mScreenPosition = screenPosition;
            info.mScale = scale;
            info.mDistance = distance;
            mTargetLockInfos.insert(i, info);
            return;
        }
    }
    if (!mTargetLockInfos.full()) {
        TargetLockInfo info;
        info.mPosition = position;
        info.mScreenPosition = screenPosition;
        info.mScale = scale;
        info.mDistance = distance;
        mTargetLockInfos.push_back(info);
    }
}

void GameUI::UpdateButtonHelp() {
    memcpy(&mLastButtonRHelp, &mButtonRHelp, sizeof(mLastButtonRHelp));
    mButtonRHelp.Clear();
    memcpy(&mLastButtonLHelp, &mButtonLHelp, sizeof(mLastButtonLHelp));
    mButtonLHelp.Clear();
}

void GameUI::ClearButtonHelp() {
    mIsReactionShineShown = 1;
    mReactionShineHelp = mButtonRHelp;
    mReactionOpen[0]->SetTimerEnd();
    mReactionLoop[0]->SetTimerEnd();
    mReactionShine[0]->ResetTimer();
    mReactionOpen[1]->SetTimerEnd();
    mReactionLoop[1]->SetTimerEnd();
    mReactionShine[1]->ResetTimer();
    mLastButtonRHelp.Clear();
    mButtonRHelp.Clear();
    mButtonRCloseHelp.Clear();
}

// Picture of a button of the controllers. The names of the types and members are descriptive.
struct ButtonIcon {
    wchar_t mName[4];   // +0x00
    atn::Vector4 mUv;  // +0x08
};

// Indexes of sButtonIcons. Names from the texts of the table and, for the cross, from the variables arrowU, arrowD,
// arrowL and arrowR of the layout; those from 12 on belong to the Classic Controller.
enum {
    BUTTON_ICON_A = 0, BUTTON_ICON_B = 1, BUTTON_ICON_C = 2, BUTTON_ICON_Z = 3, BUTTON_ICON_1 = 4, BUTTON_ICON_2 = 5,
    BUTTON_ICON_PLUS = 6, BUTTON_ICON_MINUS = 7, BUTTON_ICON_UP = 8, BUTTON_ICON_DOWN = 9, BUTTON_ICON_LEFT = 10,
    BUTTON_ICON_RIGHT = 11, BUTTON_ICON_CLASSIC_A = 12, BUTTON_ICON_CLASSIC_B = 13, BUTTON_ICON_CLASSIC_X = 14,
    BUTTON_ICON_CLASSIC_Y = 15, BUTTON_ICON_CLASSIC_L = 16, BUTTON_ICON_CLASSIC_R = 17, BUTTON_ICON_CLASSIC_ZL = 18,
    BUTTON_ICON_CLASSIC_ZR = 19
};

static ButtonIcon sButtonIcons[] = {
    {L"A", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f)},
    {L"B", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f)},
    {L"C", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f)},
    {L"Z", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f)},
    {L"1", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"2", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"+", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f)},
    {L"-", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},  // the cross, shown by an own layout
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"a", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f)},
    {L"b", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f)},
    {L"x", atn::Vector4(0.5f, 0.75f, 0.75f, 1.0f)},
    {L"y", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f)},
    {L"L", atn::Vector4(0.0f, 0.75f, 0.25f, 1.0f)},
    {L"R", atn::Vector4(0.25f, 0.75f, 0.5f, 1.0f)},
    {L"ZL", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f)},
    {L"ZR", atn::Vector4(0.25f, 0.5f, 0.5f, 0.75f)},
};

// Values of ActionIcon::mButton: which button does the action, GameUI::SetButtonHelp has the picture for each
// controller and setting. Names descriptive, after the first actions of the two tables that have them.
enum {
    HELP_BUTTON_DIVE = 0,
    HELP_BUTTON_HIDE = 1,
    HELP_BUTTON_HATE = 2,
    HELP_BUTTON_SEEK = 3,
    HELP_BUTTON_ATTACK = 4,
    HELP_BUTTON_LIFT = 5,
    HELP_BUTTON_TALK = 6,
    HELP_BUTTON_LOOK = 7,
    HELP_BUTTON_EQUIP = 8
};

// Button, name and picture of an action. The names of the type and members are descriptive.
struct ActionIcon {
    int mHasItem;       // +0x00, the name of an item is shown
    int mButton;        // +0x04, HELP_BUTTON_
    int mText;          // +0x08, number of the name
    atn::Vector4 mUv;  // +0x0C
};

// Index is IconInfo::mAction.
static ActionIcon sActionIcons[] = {
    {0, HELP_BUTTON_HIDE, ID_ICON_COVER, atn::Vector4(0.0f, 0.0f, 0.25f, 0.125f)},
    {0, HELP_BUTTON_HIDE, ID_ICON_COVER_CANCEL, atn::Vector4(0.25f, 0.125f, 0.5f, 0.25f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_DIVE, atn::Vector4(0.5f, 0.0f, 0.75f, 0.125f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_SWAT, atn::Vector4(0.25f, 0.0f, 0.5f, 0.125f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_MOUNTLE, atn::Vector4(0.75f, 0.0f, 1.0f, 0.125f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_COVERSLIP, atn::Vector4(0.5f, 0.0f, 0.75f, 0.125f)},
    {0, HELP_BUTTON_TALK, ID_ICON_TALK, atn::Vector4(0.0f, 0.125f, 0.25f, 0.25f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_HELP, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_LOOK, ID_ICON_LOOK, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_DIVE, ID_ICON_REVIVE, atn::Vector4(0.25f, 0.375f, 0.5f, 0.5f)},
    {0, HELP_BUTTON_ATTACK, ID_ICON_SLASH, atn::Vector4(0.5f, 0.125f, 0.75f, 0.25f)},
    {0, HELP_BUTTON_ATTACK, ID_ICON_BOWGUN, atn::Vector4(0.5f, 0.25f, 0.75f, 0.375f)},
    {1, HELP_BUTTON_LIFT, ID_ICON_RESTORE_STONE, atn::Vector4(0.25f, 0.375f, 0.5f, 0.5f)},
    {0, HELP_BUTTON_SEEK, ID_ICON_SEEK, atn::Vector4(0.75f, 0.25f, 1.0f, 0.375f)},
    {0, HELP_BUTTON_ATTACK, ID_ICON_SLASH_LEVER, atn::Vector4(0.5f, 0.125f, 0.75f, 0.25f)},
    {0, HELP_BUTTON_HATE, ID_ICON_SUMMON_ENEMY, atn::Vector4(0.5f, 0.5f, 0.75f, 0.625f)},
    {0, HELP_BUTTON_TALK, ID_ICON_DASH, atn::Vector4(0.75f, 0.5f, 1.0f, 0.625f)},
    {0, HELP_BUTTON_SEEK, ID_ICON_OBJ_CHANCE, atn::Vector4(0.75f, 0.25f, 1.0f, 0.375f)},
};

// Index is IconInfo::mGimmickAction, used when IconInfo::mAction is ICON_TALK.
static ActionIcon sGimmickActionIcons[] = {
    {0, HELP_BUTTON_DIVE, ID_ICON_SUB_NONE, atn::Vector4(0.0f, 0.125f, 0.25f, 0.25f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_OPEN, atn::Vector4(0.75f, 0.125f, 1.0f, 0.25f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_TALK, atn::Vector4(0.0f, 0.125f, 0.25f, 0.25f)},
    {0, HELP_BUTTON_LIFT, ID_ICON_SUB_LIFT, atn::Vector4(0.75f, 0.375f, 1.0f, 0.5f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_HEAL, atn::Vector4(0.25f, 0.375f, 0.5f, 0.5f)},
    {0, HELP_BUTTON_LOOK, ID_ICON_SUB_LOOK, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_UP, atn::Vector4(0.0f, 0.5f, 0.25f, 0.625f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_DOWN, atn::Vector4(0.25f, 0.5f, 0.5f, 0.625f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_CHECK, atn::Vector4(0.0f, 0.25f, 0.25f, 0.375f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_OPERATE, atn::Vector4(0.0f, 0.375f, 0.25f, 0.5f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_SHOP, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_MAP, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_BATTLE, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_RESUME, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_EQUIP, ID_ICON_SUB_EQUIP, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_SAVE, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_ATTACK, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_RIDE, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_WATCH, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_LIFT, ID_ICON_SUB_BUG, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_LIFT, ID_ICON_SUB_REBOOT, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_SUB_UPGRADE, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {0, HELP_BUTTON_TALK, ID_ICON_COVERSLIP, atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
};

void GameUI::SetButtonHelp(atn::D2A_Task* task, atn::D2A_Task* arrow, IconInfo* help, int isReaction) {
    if (Config::Order()->GetUI().mShowActionIcon == 0) {
        return;
    }
    if (isReaction == 0 &&
        (help->mAction == IconInfo::ICON_TALK || help->mAction == IconInfo::ICON_RESTORE_STONE ||
         help->mAction == IconInfo::ICON_REVIVE)) {
        return;
    }

    task->Melt();
    int type = help->mAction;
    int action = help->mGimmickAction;
    float hasItem = sActionIcons[type].mHasItem == 1 ? 1.0f : 0.0f;
    task->GetVars().SetVariableFloat("item", hasItem);
    char numText[64];
    // This text and the two of LoadTownPictures have a second terminator in the string pool.
    sprintf(numText, "%d\0", help->mItemNum);
    task->SetVString("item_num", numText);
    const db::Item* item = help->mItem;
    if (item != 0) {
        task->GetVars().SetVariableString("item_name", item->mName);
    }

    int icon = BUTTON_ICON_A;
    int button = help->mAction == IconInfo::ICON_TALK
                 ? sGimmickActionIcons[action].mButton : sActionIcons[type].mButton;

    int controller = atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0);
    bool isInTacviewType0 = SetConfig::GetInstance()->GetController().mInTacviewType == SetConfig::IN_TACVIEW_TYPE_UP;
    bool isGatheringType0 = SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C;
    if (controller == 0) {
        if (SetConfig::GetInstance()->IsAutoAttack()) {
            switch (button) {
            case HELP_BUTTON_DIVE:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_HIDE:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_HATE:
                icon = BUTTON_ICON_Z;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_C;
                }
                break;
            case HELP_BUTTON_SEEK:
                icon = BUTTON_ICON_C;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_Z;
                }
                break;
            case HELP_BUTTON_ATTACK:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_LIFT:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_TALK:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_LOOK:
                icon = BUTTON_ICON_B;
                break;
            case HELP_BUTTON_EQUIP:
                icon = BUTTON_ICON_A;
                break;
            }
        } else {
            switch (button) {
            case HELP_BUTTON_DIVE:
                icon = BUTTON_ICON_UP;
                if (isInTacviewType0) {
                    icon = BUTTON_ICON_DOWN;
                }
                break;
            case HELP_BUTTON_HIDE:
                icon = BUTTON_ICON_UP;
                if (isInTacviewType0) {
                    icon = BUTTON_ICON_DOWN;
                }
                break;
            case HELP_BUTTON_HATE:
                icon = BUTTON_ICON_Z;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_C;
                }
                break;
            case HELP_BUTTON_SEEK:
                icon = BUTTON_ICON_C;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_Z;
                }
                break;
            case HELP_BUTTON_ATTACK:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_LIFT:
                icon = BUTTON_ICON_UP;
                if (isInTacviewType0) {
                    icon = BUTTON_ICON_DOWN;
                }
                break;
            case HELP_BUTTON_TALK:
                icon = BUTTON_ICON_A;
                break;
            case HELP_BUTTON_LOOK:
                icon = BUTTON_ICON_B;
                break;
            case HELP_BUTTON_EQUIP:
                icon = BUTTON_ICON_UP;
                if (isInTacviewType0) {
                    icon = BUTTON_ICON_DOWN;
                }
                break;
            }
        }
    } else {
        if (SetConfig::GetInstance()->IsAutoAttack()) {
            switch (button) {
            case HELP_BUTTON_DIVE:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_HIDE:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_HATE:
                icon = BUTTON_ICON_CLASSIC_ZL;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_CLASSIC_L;
                }
                break;
            case HELP_BUTTON_SEEK:
                icon = BUTTON_ICON_CLASSIC_L;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_CLASSIC_ZL;
                }
                break;
            case HELP_BUTTON_ATTACK:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_LIFT:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_TALK:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_LOOK:
                icon = BUTTON_ICON_CLASSIC_R;
                break;
            case HELP_BUTTON_EQUIP:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            }
        } else {
            switch (button) {
            case HELP_BUTTON_DIVE:
                icon = BUTTON_ICON_CLASSIC_Y;
                break;
            case HELP_BUTTON_HIDE:
                icon = BUTTON_ICON_CLASSIC_Y;
                break;
            case HELP_BUTTON_HATE:
                icon = BUTTON_ICON_CLASSIC_ZL;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_CLASSIC_L;
                }
                break;
            case HELP_BUTTON_SEEK:
                icon = BUTTON_ICON_CLASSIC_L;
                if (isGatheringType0) {
                    icon = BUTTON_ICON_CLASSIC_ZL;
                }
                break;
            case HELP_BUTTON_ATTACK:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_LIFT:
                icon = BUTTON_ICON_CLASSIC_Y;
                break;
            case HELP_BUTTON_TALK:
                icon = BUTTON_ICON_CLASSIC_A;
                break;
            case HELP_BUTTON_LOOK:
                icon = BUTTON_ICON_CLASSIC_R;
                break;
            case HELP_BUTTON_EQUIP:
                icon = BUTTON_ICON_CLASSIC_Y;
                break;
            }
        }
    }

    task->SetVariableUv("btnUv", sButtonIcons[icon].mUv);
    task->SetVariableUv("btnUvMask", sButtonIcons[icon].mUv);
    task->GetVars().SetVariableFloat("crossOn", 0.0f);
    if (icon >= BUTTON_ICON_UP && icon <= BUTTON_ICON_RIGHT) {
        task->GetVars().SetVariableFloat("crossOn", 1.0f);
        if (arrow != 0) {
            arrow->Melt();
            arrow->GetVars().SetVariableFloat("arrowU", 0.0f);
            arrow->GetVars().SetVariableFloat("arrowD", 0.0f);
            arrow->GetVars().SetVariableFloat("arrowL", 0.0f);
            arrow->GetVars().SetVariableFloat("arrowR", 0.0f);
            switch (icon) {
            case BUTTON_ICON_UP:
                arrow->GetVars().SetVariableFloat("arrowU", 1.0f);
                break;
            case BUTTON_ICON_DOWN:
                arrow->GetVars().SetVariableFloat("arrowD", 1.0f);
                break;
            case BUTTON_ICON_LEFT:
                arrow->GetVars().SetVariableFloat("arrowL", 1.0f);
                break;
            case BUTTON_ICON_RIGHT:
                arrow->GetVars().SetVariableFloat("arrowR", 1.0f);
                break;
            }
        }
    }

    if (help->mAction == IconInfo::ICON_TALK) {
        int text = sGimmickActionIcons[action].mText;
        task->GetVars().SetVariableString("action_name", GameTextList::instance_->GetText(text));
        task->GetVars().SetVariableString("action_name_sub", GameTextList::instance_->GetText(text));
        task->SetVariableUv("icon_uv", sGimmickActionIcons[action].mUv);
        task->SetVariableUv("icon_mk_uv", sGimmickActionIcons[action].mUv);
    } else {
        int text = sActionIcons[type].mText;
        task->GetVars().SetVariableString("action_name", GameTextList::instance_->GetText(text));
        task->GetVars().SetVariableString("action_name_sub", GameTextList::instance_->GetText(text));
        task->SetVariableUv("icon_uv", sActionIcons[type].mUv);
        task->SetVariableUv("icon_mk_uv", sActionIcons[type].mUv);
    }
}

void GameUI::OpenMessage(const GameMessage* message, int time, float priority) {
    if (message != 0 && mTextMessageWindow != 0) {
        mTextMessageWindow->mNextMessages.clear();
        mTextMessageWindow->SetEndFlag();
        mTextMessageWindow->Open(*message, time, priority);
        mSpeaker = 0;
    }
}

void GameUI::AddAccessPoint(const AccessPoint& point) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        AccessPoint copy = point;
        copy.mIsSelected = 0;  // the first player talks to people
        if (copy.mType != AccessPoint::TYPE_NONE) {
            other->AddAccessPoint(copy);
        }
    }
    if (point.mType == AccessPoint::TYPE_NONE) {
        if (point.mIsSelected != 0) {
            ClearCurrentAccessPoint();
        }
        return;
    }

    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player == 0) {
        return;
    }

    int index = -1;
    float squareDistance = (point.mPosition - player->GetPosition()).GetSquareLength();
    for (unsigned int i = 0; i < mAccessPoints.size(); i++) {
        if (squareDistance < (mAccessPoints[i].mPosition - player->GetPosition()).GetSquareLength()) {
            if (mAccessPoints.full()) {
                mAccessPoints.pop_back();
            }
            mAccessPoints.insert(&mAccessPoints[i], point);
            index = i;
            break;
        }
    }
    if (index < 0 && !mAccessPoints.full()) {
        mAccessPoints.push_back(point);
        index = mAccessPoints.size() - 1;
    }

    if (index >= 0 && point.mIsSelected != 0) {
        for (int i = 0; i < index; i++) {
            if (mAccessPoints[i].mIsSelected != 0) {
                mAccessPoints[index].mIsSelected = 0;
                break;
            }
        }
        for (unsigned int i = index + 1; i < mAccessPoints.size(); i++) {
            AccessPoint& other = mAccessPoints[i];
            if (other.mIsSelected != 0) {
                other.mIsSelected = 0;
            }
        }
    }
    for (unsigned int i = 0; i < mAccessPoints.size(); i++) {
        if (mAccessPoints[i].mIsSelected != 0) {
            SetAccessPoint(mAccessPoints[i]);
            break;
        }
    }
}

void GameUI::ClearReaction() {
    mLastButtonRHelp.Clear();
    mButtonRHelp.Clear();
    mButtonRCloseHelp.Clear();
    mReactionOpen[0]->SetTimerEnd();
    mReactionLoop[0]->SetTimerEnd();
    mReactionShine[0]->SetTimerEnd();
    mReactionOpen[1]->SetTimerEnd();
    mReactionLoop[1]->SetTimerEnd();
    mReactionShine[1]->SetTimerEnd();
    mIsReactionShineShown = 0;
}

void GameUI::StartLevelUp(CharaTask* chara) {
    if (mResultLvUp == 0) {
        return;
    }

    mResultLvUp->SetTimer(0.0f);
    mResultLvUp->SetTimerStep(1.0f);
    mResultNewSkill->SetTimer(0.0f);
    mResultNewSkill->SetTimerStep(1.0f);
    mResultParamOpen->SetTimer(0.0f);
    mResultParamOpen->SetTimerStep(1.0f);
    mResultParamLoop->SetTimer(0.0f);
    mResultParamLoop->SetTimerStep(1.0f);
    mResultChara = chara;
    mResultFrame = 0;
    mIsResultParamDrawn = 0;
    mIsResultKept = 0;
    mIsNewSkillListed = 0;
    mNewSkillIndex = 0;
    mNewSkillFrame = 0;
    mNewSkills.clear();
    if (chara != 0) {
        atn::SE::Play("SE_UI001_011", 1.0f, 0, -1);
        atn::Vector3 position = mResultChara->GetModel()->GetNodeMatrix("head")->GetTranslation();
        position.y += 2.0f;
        atn::Vector3 screenPosition = atn::RenderManager::instance_->GetScreenPosition(position);
        mResultLvUp->GetVars().SetVariablePos("base_point", screenPosition.x, 0);
        mResultLvUp->GetVars().SetVariablePos("base_point", screenPosition.y, 1);
        mResultNewSkill->GetVars().SetVariablePos("base_point", screenPosition.x, 0);
        mResultNewSkill->GetVars().SetVariablePos("base_point", screenPosition.y, 1);
    }
}

bool GameUI::HasNewSkill() const {
    return mNewSkills.size() != 0;
}

void GameUI::ShowNewMap(int show, int) {
    if (show != 0) {
        mNewMapType = NEW_MAP_TUTORIAL;
        mIsNewMapShown = 0;
        mNewFlashCountMax = 8;
        atn::SE::Play(sSoundNames[3], 0.5f, 0, -1);
    } else {
        mNewMapType = NEW_MAP_NONE;
        mShownNewMapType = NEW_MAP_NONE;
        mIsNewMapShown = 0;
    }
}

void GameUI::ShowNewMapGathering(int show, int) {
    if (show != 0) {
        mNewMapType = NEW_MAP_GATHERING;
        mIsNewMapShown = 0;
        mNewFlashInfinity = 1;
        mNewFlashCountMax = 5;
    } else {
        mNewMapType = NEW_MAP_NONE;
        mShownNewMapType = NEW_MAP_NONE;
        mNewFlashInfinity = 0;
        mIsNewMapShown = 0;
    }
}

void GameUI::HideNewMap() {
    mNewFlashCount = 0;
    mNewMapType = NEW_MAP_NONE;
    mShownNewMapType = NEW_MAP_NONE;
    mIsNewMapShown = 0;
    mNewFlashInfinity = 0;
    if (mNewMapOpen != 0) {
        mNewMapOpen->FreezeTask();
    }
    if (mNewMapLoop != 0) {
        mNewMapLoop->FreezeTask();
    }
}

void GameUI::ShowPlaceName(int show, int place, int time) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->ShowPlaceName(show, place, time);
    }
    if (show != 0) {
        mIsMapNameShown = 1;
        mMapNameId = place;
        mMapNameTime = time;
        mMapNameFrame = 0;
    } else if (mIsMapNameShown != 0 && mMapNameId == place) {
        mMapNameFrame = mMapNameTime + 1;
    }
}

void GameUI::HidePlaceName() {
    mIsMapNameShown = 0;
    mMapNameId = 0;
    mMapNameTime = 45;
    mMapNameFrame = 0;
    if (mMapName != 0) {
        mMapName->SetTimerStep(-1.0f);
        mMapName->SetTimer(0.0f);
    }
}

void GameUI::ClearAll() {
    StartLevelUp(0);
    mMessageWindow->Close(1);
    mTextMessageWindow->Close(1);
    mWeakpointTarget = 0;
    mResultChara = 0;
    mAreaEffect = 0;
    mTacViewTarget = 0;
    mSpeaker = 0;
    ClearReaction();
    ClearPlayerInfo();
    for (int i = 0; i < 6; i++) {
        mFriends[i].Clear();
    }
    mInfo.mIsShown = 0;
    mInfo.mSkill = 0;
    mInfo.mHelpSkill = 0;
    mInfo.mChara = 0;
    mBarrierParams.clear();
    mDiffuseParams.clear();
    UpdateButtonHelp();
    mOneshotParams.clear();
    mSlashTargets.clear();
    mIsWeakpointTextShown = 0;
    if (mWeakpointOpen != 0) {
        mWeakpointOpen->SetTimer(0.0f);
    }
    if (mWeakpointLoop != 0) {
        mWeakpointLoop->SetTimer(0.0f);
    }
    for (int i = 0; i < 32; i++) {
        mOverlookCharas[i] = 0;
        mOverlookOrder[i] = -1;
    }
    for (int i = 0; i < 8; i++) {
        mOverlookEffects[i] = 0;
    }
    mLockOnTarget = 0;
    mLastLockOnTarget = 0;
    mEnemyHealPopups.clear();
    ClearAccessPoints();
    ClearCurrentAccessPoint();
    HidePlaceName();
    if (mNewMapType == NEW_MAP_TUTORIAL) {
        ShowNewMap(0, -1);
    }
    if (mNewMapType == NEW_MAP_GATHERING) {
        ShowNewMapGathering(0, -1);
    }
}

void GameUI::HideInfo() {
    mInfo.mIsShown = 0;
    mInfoBarFrame = 0;
    mInfoBar->SetTimer(0.0f);
    mInfoBar->SetTimerStep(-1.0f);
}

void GameUI::ShowInfo(const wchar_t* text) {
    if (text != 0) {
        mInfo.mIsShown = 1;
        mInfo.mType = InfoParam::TYPE_TEXT;
        mInfo.mText = text;
        mInfoBarFrame = 2;
    }
}

void GameUI::ShowSkillInfo(const db::SkillBase* skill, const db::SkillBase* helpSkill) {
    if (skill != 0) {
        mInfo.mIsShown = 1;
        mInfo.mType = InfoParam::TYPE_SKILL;
        mInfo.mSkill = skill;
        mInfo.mHelpSkill = helpSkill;
        mInfoBarFrame = 2;
    }
}

float GameUI::GetInfoBarRate() const {
    return mInfoBar->GetTimer() / 10.0f;
}

void GameUI::SortEnemies(atn::static_vector<CharaSortParam, 32>* list, bool (*filter)(CharaTask*)) {
    atn::Vector3 position;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (player != 0) {
        position = player->GetPosition();
    }
    list->clear();
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (!enemy->IsLiving() || enemy->IsUntargetable() || enemy->GetAIData()->mBattleMode == 0 ||
            enemy->mShowStatus != 1) {
            continue;
        }
        float squareDistance = (position - enemy->GetPosition()).GetSquareLength();
        int isListed = 0;
        if (filter != 0 && filter(enemy)) {
            isListed = 1;
        }
        if (isListed) {
            CharaSortParam param;
            param.mDistance = squareDistance;
            param.mChara = enemy;
            int isInserted = 0;
            // BUG: the size of the member is used, although another list may be given.
            for (unsigned int i = 0; i < mCharaSortParams.size(); i++) {
                if ((*list)[i].mDistance < squareDistance) {
                    if (list->full()) {
                        list->pop_back();
                    }
                    list->insert(&(*list)[i], param);
                    isInserted = 1;
                    break;
                }
            }
            if (!isInserted && !list->full()) {
                list->push_back(param);
            }
        }
    }
}

bool GameUI::IsSlowed(CharaTask* chara) {
    if (chara != 0 && chara->GetStatus()->IsSlow()) {
        return true;
    }
    if (chara != 0 && chara->GetStatus()->mHateAttLv > 0) {
        return true;
    }
    if (chara != 0 && chara->GetStatus()->CheckCondition(CharaStatus::COND_GATHERING_SLOW)) {
        return true;
    }
    return false;
}

void GameUI::SetHateMark(atn::D3AnimeInstance* anime, CharaTask* chara, atn::Vector3* offset, int isWhite) {
    if (anime == 0 || chara == 0) {
        return;
    }

    SetHateMarkPosition(anime, chara, offset);
    atn::Color color;
    if (isWhite != 0) {
        color = atn::Color(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (chara->GetStatus()->IsJobMagic()) {
        color = atn::Color(Config::Order()->GetHateConfig().mLineColorMagic);
    } else if (chara->GetStatus()->IsJobArcher()) {
        color = atn::Color(Config::Order()->GetHateConfig().mLineColorArcher);
    } else {
        color = atn::Color(Config::Order()->GetHateConfig().mLineColorSword);
    }
    anime->GetModel()->SetVariableColor("iconColor00", color);
    anime->GetModel()->SetVariableColor("iconColor01", color);
    anime->GetModel()->SetVariableColor("iconColor02", color);
    anime->GetModel()->SetVariableColor("iconColorSdw00", color);
    float start = 0.0f;
    float end = 40.0f;
    if (start > anime->GetModel()->GetTimer()) {
        anime->GetModel()->SetTimer(start);
    }
    if (end <= anime->GetModel()->GetTimer()) {
        anime->GetModel()->SetTimer(start);
    }
    offset->y += 1.5f;
}

void GameUI::SetHateMarkPosition(atn::D3AnimeInstance* anime, CharaTask* chara, const atn::Vector3* offset) {
    const atn::Vector3& camera = GameTask::Order()->GetCamera().mCamera.GetPosition();
    const atn::Matrix3x4* head = chara->GetModel()->GetNodeMatrix("head");
    const atn::Matrix3x4* neck = chara->GetModel()->GetNodeMatrix("neck");
    atn::Vector3 position = head != 0   ? head->GetTranslation()
                            : neck != 0 ? neck->GetTranslation()
                                        : chara->GetColliCapsule()->GetEnd();
    position.y += 5.0f;
    position.y += static_cast<BattleCharaTask*>(chara)->GetInfoOffsetY();
    atn::Vector3 direction = camera - position;
    float distance = direction.GetLength();
    direction.Normalize();
    atn::Vector3 base = position + direction * 3.0f;
    direction.y = 0.0f;
    direction.Normalize();
    atn::Vector3 front = atn::Vector3(0.0f, 0.0f, 1.0f) * anime->GetRotation();
    direction = front + direction;
    direction.Normalize();
    direction = front + direction;
    direction.Normalize();
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);

    atn::Vector3 sizeMin(mAccessIconSizeMin, mAccessIconSizeMin, mAccessIconSizeMin);
    atn::Vector3 sizeMax(mAccessIconSizeMax, mAccessIconSizeMax, mAccessIconSizeMax);
    float iconDistance = MAX(mAccessIconDistMin, MIN(mAccessIconDistMax, distance));
    float rate = iconDistance / (mAccessIconDistMax - mAccessIconDistMin);
    atn::Vector3 scale(1.0f, 1.0f, 1.0f);
    scale = atn::Lerp(sizeMax, sizeMin, rate);
    anime->MeltTask();
    anime->SetPosition(base + *offset);
    anime->SetRotation(atn::RotMatrixY(rotation.y));
    anime->SetScale(scale);
    anime->GetModel()->SetVariablePos("pos0003", 0.0f, 0);
    anime->GetModel()->SetVariablePos("pos0003", 0.0f, 1);
    anime->GetModel()->SetVariablePos("pos0003", iconDistance, 4);
}

void GameUI::StartMusicName() {
    if (mMusic != 0) {
        mMusic->SetTimer(0.0f);
    }
}

void GameUI::StartArenaClear() {
    if (mArenaClear != 0) {
        mArenaClear->SetTimer(0.0f);
        atn::SE::Play(sSoundNames[12], 1.0f, 0, -1);
    }
}

bool GameUI::IsArenaClear() const {
    if (mArenaClear != 0) {
        return !mArenaClear->IsFreezeTask() && !mArenaClear->IsFinished();
    }
    return false;
}

void GameUI::StartCenterMessage(int type, int time, int skillId) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->StartCenterMessage(type, time, skillId);
    }
    if (type < 0) {
        return;
    }
    if (type >= 3 || mBattleNotices[type] == 0) {
        return;
    }

    mBattleNoticeType = -1;
    mBattleNoticeFrame = 0.0f;
    for (int i = 0; i < 3; i++) {
        if (mBattleNotices[i] != 0) {
            mBattleNotices[i]->SetTimerEnd();
        }
    }
    mBattleNoticeType = type;
    mBattleNoticeFrame = time;
    mBattleNotices[type]->SetTimer(0.0f);
    if (type == 2) {
        const db::Skill* skill = skillId > 0 ? db::GetSkill(skillId) : 0;
        if (skill != 0) {
            const wchar_t* text;
            switch (skill->mId) {
            case db::SKILL_ID_ACCELERATE:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_ACCELERATE);
                break;
            case db::SKILL_ID_BIG_BANG:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_BIG_BANG);
                break;
            case db::SKILL_ID_METEOR:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_METEOR);
                break;
            case db::SKILL_ID_REVIVE:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_REVIVE);
                break;
            case db::SKILL_ID_ABSOLUTE_ZERO:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_GLACIER);
                break;
            case db::SKILL_ID_ANCIENT_BARRIER:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_BARRIER);
                break;
            case db::SKILL_ID_SHADOW_STITCH:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_STITCH);
                break;
            case db::SKILL_ID_DEATH_SENTENCE:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_DEATH);
                break;
            case db::SKILL_ID_ANCIENT_SUMMON:
                text = GameTextList::instance_->GetText(ID_TENSION_MAX_SUMMON);
                break;
            default:
                text = skill->mName;
                break;
            }
            if (text != 0) {
                mBattleNotices[type]->GetVars().SetVariableString("string0007", text);
                mBattleNotices[type]->GetVars().SetVariableString("string0002(1)", text);
            }
        }
    }
    if (MP::Manager2::Instance() != 0) {
        MP::Manager2::Instance()->SkipNotices();
    }
}

void GameUI::StartRestChantTime(CharaTask* chara) {
    if (chara == 0 || mMagic3 == 0) {
        return;
    }

    atn::Vector3 center = chara->GetChantCountPos();
    atn::Vector3 position = atn::RenderManager::instance_->GetScreenPosition(center);
    if (0.0f < position.z && position.z < 1.0f) {
        atn::D2A_Task* task = mMagic3;
        task->SetVInt("string0001(1)", GetChantSeconds(chara->GetRestChantTime()), 0);
        task->SetVInt("string0002(1)", GetChantSeconds(chara->GetRestChantTime()), 0);
        task->GetVars().SetVariablePos("basePoint", position.x, 0);
        task->GetVars().SetVariablePos("basePoint", position.y, 1);
        task->SetTimer(0.0f);
        atn::SE::Play(sSoundNames[9], 0.5f, 0, -1);
    }
}

void GameUI::StartItemGet(int itemId, int num, int showName) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->StartItemGet(itemId, num, showName);
    }
    const db::Item* item = itemId > 0 ? db::GetItem(itemId) : 0;
    if (item == 0) {
        return;
    }
    if (num == 0) {
        return;
    }

    wchar_t text[256];
    int isForAll = item->mEffect.mTargetType == db::SkillBase::Effect::TARGET_FRIENDS;
    if (item->mDoping.mKind != db::itm::DOPING_TYPE_NONE) {
        int value = item->mDoping.mValue;
        switch (item->mDoping.mKind) {
        case db::itm::DOPING_TYPE_NONE:
            break;
        case db::itm::DOPING_TYPE_PATK:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_ATK_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_ATK), value);
            }
            break;
        case db::itm::DOPING_TYPE_PDEF:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_DEF_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_DEF), value);
            }
            break;
        case db::itm::DOPING_TYPE_MATK:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_MATK_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_MATK), value);
            }
            break;
        case db::itm::DOPING_TYPE_MDEF:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_MDEF_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_MDEF), value);
            }
            break;
        case db::itm::DOPING_TYPE_SPD:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_AGI_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_AGI), value);
            }
            break;
        case db::itm::DOPING_TYPE_HP:
            if (isForAll) {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_HP_ALL), value);
            } else {
                atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_HP), value);
            }
            break;
        case db::itm::DOPING_TYPE_SKILL_HASTE:
            atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_SKILL_HASTE), value);
            break;
        case db::itm::DOPING_TYPE_SKILL_GATHERING:
            atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_SKILL_GATHERING), value);
            break;
        case db::itm::DOPING_TYPE_ARROW_DAMAGE:
            atn::swprintf(text, GameTextList::instance_->GetText(ID_DOPING_ARROW_DAMAGE), value / 10.0f);
            break;
        }
    } else {
        Inventory::GetItemMessage(text, itemId, num, showName);
    }

    mItemPop->SetTimer(0.0f);
    mItemPop->GetVars().SetVariableString("arrowName02", text);
    mItemPop->GetVars().SetVariableString("string0006(1)", text);
    mItemPop->GetVars().SetVariableString("string0003(1)", text);
    if (item->mRare > 0 &&
        (item->mMenuCategory == db::Item::CATEGORY_WEAPON || item->mMenuCategory == db::Item::CATEGORY_ARMOR)) {
        mItemAtari->SetTimer(0.0f);
    }
}

void GameUI::LoadTownPictures(int town) {
    char name[256];
    if (mTownOpen == 0) {
        sprintf(name, "/data/d2anime/ui_shop_town%02d_op.d2a\0", town - 1);
        mTownOpen = atn::D2A_Task::SetTask(this, name, 0);
        mTownOpen->SetTaskPause(1);
        mTownOpen->SetLoop(0);
        mTownOpen->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
    }
    if (mTownOpen2 == 0) {
        sprintf(name, "/data/d2anime/ui_shop_town%02d_op.d2a\0", town - 1);
        mTownOpen2 = atn::D2A_Task::SetTask(this, name, 0);
        mTownOpen2->SetTaskPause(1);
        mTownOpen2->SetLoop(0);
        mTownOpen2->SetLayer(atn::RenderManager::LAYER_2D_BLUR);
    }
    if (mTownLoop == 0) {
        sprintf(name, "/data/d2anime/ui_shop_town%02d_loop.d2a\0", town - 1);
        mTownLoop = atn::D2A_Task::SetTask(this, name, 0);
        mTownLoop->SetTaskPause(1);
        mTownLoop->SetLoop(1);
        mTownLoop->SetLayer(atn::RenderManager::LAYER_2D_BLUR);
    }
}

void GameUI::ReleaseTownPictures() {
    if (mTownOpen != 0) {
        mTownOpen->DeleteTask();
        mTownOpen = 0;
    }
    if (mTownOpen2 != 0) {
        mTownOpen2->DeleteTask();
        mTownOpen2 = 0;
    }
    if (mTownLoop != 0) {
        mTownLoop->DeleteTask();
        mTownLoop = 0;
    }
    mTownState = TOWN_CLOSED;
}

int GameUI::IsLoadingTownPictures() {
    if (mTownOpen != 0 && !mTownOpen->IsQueriedTask()) {
        return 1;
    }
    if (mTownOpen2 != 0 && !mTownOpen2->IsQueriedTask()) {
        return 1;
    }
    if (mTownLoop != 0 && !mTownLoop->IsQueriedTask()) {
        return 1;
    }
    if (!GameTask::Order()->IsFadeFinished()) {
        return 1;
    }
    return 0;
}

void GameUI::StopTownPictures() {
    mTownOpen->SetTaskPause(0);
    mTownOpen->FreezeTask();
    mTownOpen2->SetTaskPause(0);
    mTownOpen2->FreezeTask();
    mTownLoop->SetTaskPause(0);
    mTownLoop->FreezeTask();
}

void GameUI::OpenTownPictures() {
    if (mTownOpen == 0 || mTownOpen2 == 0 || mTownLoop == 0) {
        return;
    }
    if (mTownState == TOWN_OPENING || mTownState == TOWN_OPEN) {
        return;
    }

    mTownOpen->SetTimer(0.0f);
    mTownOpen->SetTimerStep(1.0f);
    mTownOpen2->SetTimer(0.0f);
    mTownOpen2->SetTimerStep(1.0f);
    mTownLoop->SetTimer(0.0f);
    mTownState = TOWN_OPENING;
    if (GameTask::Order() != 0) {
        GameTask::Order()->StartFadeIn(30, 0, 0.00001f);
    }
}

void GameUI::CloseTownPictures() {
    if (mTownOpen == 0 || mTownOpen2 == 0 || mTownLoop == 0) {
        return;
    }
    if (mTownState == TOWN_CLOSING || mTownState == TOWN_CLOSED) {
        return;
    }

    mTownOpen->SetTimerEnd();
    mTownOpen->SetTimerStep(-1.0f);
    mTownOpen2->SetTimerEnd();
    mTownOpen2->SetTimerStep(-1.0f);
    mTownState = TOWN_CLOSING;
    if (GameTask::Order() != 0) {
        GameTask::Order()->StartFadeColor(0xFF000000, 30, 0, 0.0001f);
    }
}

void GameUI::UpdateTownPictures() {
    if (mTownOpen == 0 || mTownOpen2 == 0 || mTownLoop == 0) {
        return;
    }
    if (!mTownOpen->IsQueriedTask() || !mTownOpen2->IsQueriedTask() || !mTownLoop->IsQueriedTask()) {
        return;
    }

    mTownOpen->FreezeTask();
    mTownOpen2->FreezeTask();
    mTownLoop->FreezeTask();
    if (mTownState == TOWN_OPENING) {
        mTownOpen->MeltTask();
        mTownOpen2->MeltTask();
        if (mTownOpen->IsFinished()) {
            mTownState = TOWN_OPEN;
        }
    } else if (mTownState == TOWN_OPEN) {
        mTownLoop->MeltTask();
    } else if (mTownState == TOWN_CLOSING) {
        mTownOpen->MeltTask();
        mTownOpen2->MeltTask();
        if (mTownOpen->GetTimer() <= 0.0f) {
            mTownState = TOWN_CLOSED;
        }
    }
    float rate = (mTownOpen->GetLastFrame() - mTownOpen->GetTimer()) / 7.0f;
    rate = 1.0f < rate ? 1.0f : rate;
    mTownOpen->SetVariableFloat("alpha", rate);
}

void GameUI::AddBarrierCount(const CharaTask* chara, int count, int max, int a) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->AddBarrierCount(chara, count, max, a);
    }
    if (!mBarrierParams.full()) {
        mBarrierParams.push_back(BarrierParam(chara, count, max, a));
    }
}

void GameUI::AddDiffuseMessage(CharaTask* chara, const db::SkillBase* skill) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->AddDiffuseMessage(chara, skill);
    }
    if (mDiffuseParams.full() || skill == 0) {
        return;
    }

    int isFirst = 0;
    if (mDiffuseParams.size() == 0) {
        isFirst = 1;
    }
    DiffuseParam param(-1, chara, skill);
    if (chara == 0 || chara->IsEnemy()) {
        if (skill->mId == db::SKILL_ID_DIFFUSE_HEAL_ENEMY) {
            param.mType = DiffuseParam::TYPE_ENEMY_HEAL;
        }
    } else {
        switch (skill->mId) {
        case db::SKILL_ID_DIFFUSE_FLARE:
        case db::SKILL_ID_DIFFUSE_FLARE_WEAK:
            param.mType = DiffuseParam::TYPE_FLAME;
            break;
        case db::SKILL_ID_DIFFUSE_PROMINENCE:
        case db::SKILL_ID_DIFFUSE_PROMINENCE_WEAK:
            param.mType = DiffuseParam::TYPE_FLAME2;
            break;
        case db::SKILL_ID_DIFFUSE_FREEZE:
        case db::SKILL_ID_DIFFUSE_FREEZE_WEAK:
            param.mType = DiffuseParam::TYPE_FREEZE;
            break;
        case db::SKILL_ID_DIFFUSE_BLIZZARD:
        case db::SKILL_ID_DIFFUSE_BLIZZARD_WEAK:
            param.mType = DiffuseParam::TYPE_FREEZE2;
            break;
        case db::SKILL_ID_DIFFUSE_PLANT:
        case db::SKILL_ID_DIFFUSE_PLANT_WEAK:
            param.mType = DiffuseParam::TYPE_FOREST;
            break;
        case db::SKILL_ID_DIFFUSE_FOREST:
        case db::SKILL_ID_DIFFUSE_FOREST_WEAK:
        case db::SKILL_ID_ONLINE_DIFFUSE_FOREST:
        case db::SKILL_ID_ONLINE_DIFFUSE_FOREST_WEAK:
            param.mType = DiffuseParam::TYPE_FOREST2;
            break;
        case db::SKILL_ID_DIFFUSE_HOLY:
        case db::SKILL_ID_DIFFUSE_HOLY_WEAK:
            param.mType = DiffuseParam::TYPE_HOLY;
            break;
        case db::SKILL_ID_DIFFUSE_SHINING:
        case db::SKILL_ID_DIFFUSE_SHINING_WEAK:
        case db::SKILL_ID_ONLINE_DIFFUSE_SHINING:
        case db::SKILL_ID_ONLINE_DIFFUSE_SHINING_WEAK:
            param.mType = DiffuseParam::TYPE_HOLY2;
            break;
        case db::SKILL_ID_DIFFUSE_HEAL:
            param.mType = DiffuseParam::TYPE_HEAL;
            break;
        case db::SKILL_ID_DIFFUSE_RECOVER:
            param.mType = DiffuseParam::TYPE_HEAL2;
            break;
        }
    }
    if (param.mType < 0) {
        return;
    }
    for (unsigned int i = 0; i < mDiffuseParams.size(); i++) {
        if (param.mType == mDiffuseParams[i].mType) {
            return;
        }
    }
    mDiffuseParams.push_back(param);
    if (isFirst && mCircleBreak != 0) {
        mCircleBreak->SetTimer(0.0f);
        atn::SE::Play(sSoundNames[10], 1.0f, 0, -1);
    }
}

void GameUI::StartAspectEvent(const atn::Vector3& hitPoint1, const atn::Vector3& hitPoint2) {
    if (mAspectEvent != 0) {
        mAspectEvent->SetTimer(0.0f);
        mAspectEvent->GetVars().SetVariablePos("basePos", 320.0f, 0);
        mAspectEvent->GetVars().SetVariablePos("basePos", 224.0f, 1);
    }
    if (mObjectLockHit != 0) {
        mObjectLockHit->SetTimer(0.0f);
    }
    mObjectLockHitPoint1 = hitPoint1;
    mObjectLockHitPoint2 = hitPoint2;
}

void GameUI::SetPlayerTarget(CharaTask* chara) {
    mLastLockOnTarget = mLockOnTarget;
    mLockOnTarget = chara;
    if (mLockOnTarget != 0 && mLastLockOnTarget != 0 && mLockOnTarget != mLastLockOnTarget && mLockOn != 0) {
        mLockOn->SetTimer(0.0f);
    }
}

void GameUI::AddEnemyHeal(CharaTask* chara, int value) {
    if (GameUI* other = CoopPlayers::GetOtherUI(this)) {
        other->AddEnemyHeal(chara, value);
    }
    for (unsigned int i = 0; i < mEnemyHealPopups.size(); i++) {
        if (mEnemyHealPopups[i].mChara == chara) {
            mEnemyHealPopups[i].mFrame = 0;
            mEnemyHealPopups[i].mValue = value;
            return;
        }
    }
    if (!mEnemyHealPopups.full()) {
        EnemyHealPopup popup = {value, 0, chara};
        mEnemyHealPopups.push_back(popup);
    }
}

bool GameUI::HasEnemyHeal(const CharaTask* chara) const {
    for (unsigned int i = 0; i < mEnemyHealPopups.size(); i++) {
        if (mEnemyHealPopups[i].mChara == chara) {
            return true;
        }
    }
    return false;
}

// The same as GameUI::SetJobAttrIcons for an instance. Templates, because this function and the next one are the last
// of the file, behind the constructor of std::wstring, which is a member of a class template.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
template <class T>
void SetJobAttrUv(T* task, const CharaParam* param) {
    if (param == 0 || task == 0) {
        return;
    }

    task->SetVariableFloat("job01", 1.0f);
    task->SetVariableFloat("job02", 0.0f);
    SetJobUv(task, param->mJob);
    int attr = param->mAttribute;
    if (attr == 2) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f));
        task->SetVariableColor("attrCol01a", sAttrFire);
        task->SetVariableColor("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == 1) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f));
        task->SetVariableColor("attrCol01a", sAttrIce);
        task->SetVariableColor("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == 4) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.75f, 0.25f, 1.0f, 0.5f));
        task->SetVariableColor("attrCol01a", sAttrForest);
        task->SetVariableColor("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == 3) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f));
        task->SetVariableColor("attrCol01a", sAttrWind);
        task->SetVariableColor("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == 5) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f));
        task->SetVariableColor("attrCol01a", sAttrHoly);
        task->SetVariableColor("attrCol01b", sAttrBack);
        task->SetVariableInt("attrBlend", 0);
    } else if (attr == 6) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f));
        task->SetVariableColor("attrCol01a", sAttrDark);
        task->SetVariableColor("attrCol01b", sAttrBack2);
        task->SetVariableInt("attrBlend", 3);
    } else if (attr == 7) {
        task->SetVariableFloat("attr01", 1.0f);
        task->SetVariableUv("attrUv01ma", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f));
        task->SetVariableUv("attrUv01mb", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f));
        task->SetVariableColor("attrCol01a", sAttrStar);
        task->SetVariableColor("attrCol01b", sAttrBack2);
        task->SetVariableInt("attrBlend", 3);
    } else {
        task->SetVariableFloat("attr01", 0.0f);
    }
}

template <class T>
void SetJobUv(T* task, int job) {
    if (job == 4) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobArcher);
        task->SetVariableColor("jobGradation", sJobArcher);
    } else if (job == 2) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobMagic);
        task->SetVariableColor("jobGradation", sJobMagic);
    } else if (job == 3) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobHealer);
        task->SetVariableColor("jobGradation", sJobHealer);
    } else if (job == 1) {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobSoldier);
        task->SetVariableColor("jobGradation", sJobSoldier);
    } else {
        task->SetVariableUv("jobUv01ma", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableUv("jobUv01mb", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f));
        task->SetVariableColor("jobCol01a", sJobOthers);
        task->SetVariableColor("jobGradation", sJobOthers);
    }
}
