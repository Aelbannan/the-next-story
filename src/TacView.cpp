#include "TacView.h"
#include <math.h>
#include <stdlib.h>
#include "AIManager.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "GameCamera.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "SkillEffect.h"
#include "SkillEffectManager.h"
#include "SpecialEnemyBase.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Font.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SimpleVector.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"
#include "db/Skill.h"
#include "std/basic_string.h"
#include "std/vector.h"

TacView* TacView::instance_;

// The next helpers are inlined at every use, their names are descriptive.
static inline int PressKey(atn::Pad::Key key) {
    if (atn::Pad::instance_ == 0) {
        return 0;
    }
    return atn::Pad::instance_->Press(atn::Pad::PORT_0, key);
}

static inline bool PressKey(atn::Pad::Key a, atn::Pad::Key b) {
    bool isPressed = PressKey(a) != 0;
    if (!isPressed) {
        isPressed = PressKey(b) != 0;
    }
    return isPressed;
}

static inline bool CanUseMagic(const CharaTask* chara) {
    return !chara->mStatus.CheckCondition(CharaStatus::COND_SILENCE) &&
           (!chara->IsPlayer() || fabsf(chara->mStatus.GetMPRate() - 1.0f) < FLT_EPSILON);
}

// Sector of 45 degrees that a direction points into, 0 to 7.
int GetDirectionSector(const atn::Vector3 direction) {  // 0x805A6D24, name descriptive
    atn::Vector3 rotation = atn::GetRotationFromDirection(direction);
    float angle = atn::NormalizeAngle(rotation.y);
    float step = (float)M_PI / 8.0f;
    int sector = 8;
    if (8.0f * -step <= angle && angle < 7.0f * -step) {
        sector = 4;
    } else if (7.0f * -step <= angle && angle < 5.0f * -step) {
        sector = 3;
    } else if (5.0f * -step <= angle && angle < 3.0f * -step) {
        sector = 2;
    } else if (3.0f * -step <= angle && angle < -step) {
        sector = 1;
    } else if (-step <= angle && angle < step) {
        sector = 0;
    } else if (step <= angle && angle < 3.0f * step) {
        sector = 7;
    } else if (3.0f * step <= angle && angle < 5.0f * step) {
        sector = 6;
    } else if (5.0f * step <= angle && angle < 7.0f * step) {
        sector = 5;
    } else if (7.0f * step <= angle && angle <= 8.0f * step) {
        sector = 4;
    }
    return sector;
}

atn::SoundHandle PlayTacViewSe(int no, float volume) {  // 0x805A70D8, name descriptive
    static const char* const NAMES[] = {
        "SE_UICOM_004", "SE_UICOM_001", "SE_UICOM_002", "SE_UICOM_045", "SE_UICOM_027",
        "SE_UICOM_013", "SE_UICOM_030", "SE_UICOM_032", "SE_UICOM_033", "SE_UICOM_024",
    };
    return atn::SE::Play(NAMES[no], volume, 0, -1);
}

namespace {

// The common commands, which are not skills of a character.
enum {
    COMMON_SKILL_POWER_HIT = 0, COMMON_SKILL_POWER_CHAIN = 1, COMMON_SKILL_RETURN = 2, COMMON_SKILL_ESCAPE = 3,
    COMMON_SKILL_FIGHTER = 4, COMMON_SKILL_ARCHER = 5, COMMON_SKILL_NUM = 6
};

const int COMMON_SKILL_ID[COMMON_SKILL_NUM] = {db::SKILL_ID_POWER_HIT, db::SKILL_ID_POWER_CHAIN, -1, -1, -1, -1};
const int COMMON_SKILL_NAME[COMMON_SKILL_NUM] = {
    ID_BATTLE_POWERHIT, ID_BATTLE_POWERCHAIN, ID_BATTLE_RETURN, ID_BATTLE_ESCAPE, ID_BATTLE_FIGHTER, ID_BATTLE_ARCHER
};
const int COMMON_SKILL_HELP[COMMON_SKILL_NUM] = {
    ID_BATTLE_ATTACK_UP, ID_BATTLE_CHAIN_UP, ID_BATTLE_WARP_HEALAREA, ID_BATTLE_LEAVE, ID_BATTLE_ATTACK_SWORD,
    ID_BATTLE_ATTACK_BOW
};
// Replace the texts above where they are set.
const int COMMON_SKILL_NAME2[COMMON_SKILL_NUM] = {
    ID_DUMMY_SKL_NAME_POWERHIT, ID_DUMMY_SKL_NAME_POWERCHAIN, ID_DUMMY_SKL_NAME_RETURN, ID_DUMMY_SKL_NAME_RUNAWAY, -1,
    -1
};
const int COMMON_SKILL_HELP2[COMMON_SKILL_NUM] = {
    ID_DUMMY_SKL_DESC_POWERHIT, ID_DUMMY_SKL_DESC_POWERCHAIN, ID_DUMMY_SKL_DESC_RETURN, ID_DUMMY_SKL_DESC_RUNAWAY, -1,
    -1
};

// Guests that can get commands.
const int GUEST_ID[] = {202241, 202242, 202243, 202244, 202245, 202246, 202247, 202248, 202249, -1};

db::Skill sCommonSkill[COMMON_SKILL_NUM];

}  // namespace

TacView* TacView::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) TacView(parent);
    }
    return instance_;
}

TacView::TacView(atn::Task* parent)
    : atn::Task(parent),
      mIsOpen(0),
      mIsReleaseWaited(0),
      mMode(MODE_NONE),
      mCloseFrame(0),
      mSelectWaitFrame(0),
      mStepWaitFrame(0),
      mCharaIndex(0),
      mLineMode(0),
      mCommandCount(0),
      mIsMoved(0),
      mCameraMoveRest(0),
      mAreaChara(0),
      mSkillInfoShown(false) {
    mLayout.mSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_command_select.d2a", 0);
    mLayout.mSelect->SetTaskPause(1);
    mLayout.mHpFlash = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_command_hp_flash.d2a", 0);
    mLayout.mHpFlash->SetTaskPause(1);
    mLayout.mFace = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_command_face.d2a", 0);
    mLayout.mFace->SetTaskPause(1);
    mLayout.mArrows[0] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_select_4_u.d2a");
    mLayout.mArrows[0]->SetTaskPause(1);
    mLayout.mArrows[3] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_select_4_d.d2a");
    mLayout.mArrows[3]->SetTaskPause(1);
    mLayout.mArrows[1] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_select_4_l.d2a");
    mLayout.mArrows[1]->SetTaskPause(1);
    mLayout.mArrows[2] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_select_4_r.d2a");
    mLayout.mArrows[2]->SetTaskPause(1);
    for (int i = 0; i < COMMON_SKILL_NUM; i++) {
        sCommonSkill[i].mId = COMMON_SKILL_ID[i];
        sCommonSkill[i].mEffect.mTargetType = 0;
        if (COMMON_SKILL_NAME2[i] < 0) {
            sCommonSkill[i].mName = GameTextList::instance_->GetText(COMMON_SKILL_NAME[i]);
        } else {
            sCommonSkill[i].mName = GameTextList::instance_->GetText(COMMON_SKILL_NAME2[i]);
        }
        if (COMMON_SKILL_HELP2[i] < 0) {
            sCommonSkill[i].mHelp = GameTextList::instance_->GetText(COMMON_SKILL_HELP[i]);
        } else {
            sCommonSkill[i].mHelp = GameTextList::instance_->GetText(COMMON_SKILL_HELP2[i]);
        }
    }
}

TacView::~TacView() {
    instance_ = 0;
}

bool TacView::Query() {
    if (IsChildTaskAllQueried()) {
        mLayout.mSelect->SetTaskPause(0);
        mLayout.mSelect->SetLoop(0);
        mLayout.mSelect->SetTimerStep(0.0f);
        mLayout.mSelect->FreezeTask();
        mLayout.mHpFlash->SetTaskPause(0);
        mLayout.mHpFlash->FreezeTask();
        mLayout.mFace->SetTaskPause(0);
        mLayout.mFace->SetLoop(0);
        mLayout.mFace->SetTimerStep(1.0f);
        mLayout.mFace->FreezeTask();
        for (int i = 0; i < 4; i++) {
            mLayout.mArrows[i]->SetTaskPause(0);
            mLayout.mArrows[i]->SetTimer(0.0f);
            mLayout.mArrows[i]->SetLoop(false);
            mLayout.mArrows[i]->SetStep(0.0f);
            mLayout.mArrows[i]->FreezeTask();
        }
        return true;
    }
    return false;
}

// Takes back the last command, which was for this character.
inline void TacView::CancelCommand(BattleCharaTask* chara) {
    if (!mCommands.empty()) {
        if (mCommands.back().mDirection >= 0) {
            AIManager::Instance()->RemoveTarget(chara, 0);
            chara->mNextAction.mCommand = BattleCharaTask::NextActionCommand::COMMAND_NONE;
            RemoveActiveCommands(chara);
            if (mCommands.back().mLastSkillTarget != 0 || mCommands.back().mLastSkill != 0) {
                chara->ChangeChantSkill(mCommands.back().mLastSkill, mCommands.back().mLastSkillTarget);
            }
            chara->SetAiTargetTable(mCommands.back().mLastAiTargetTableNo);
            if (mCommands.back().mLastAiTarget.mType != AiTarget::TYPE_NONE) {
                AIManager::Instance()->AddTarget(mCommands.back().mLastAiTarget);
            }
            chara->GetStatus()->SetPlayerSkills();
        }
        mCommands.pop_back();
    }
}

void TacView::Execute() {
    mLayout.mSelect->FreezeTask();
    mLayout.mHpFlash->FreezeTask();
    mLayout.mFace->FreezeTask();
    for (int i = 0; i < 4; i++) {
        mLayout.mArrows[i]->FreezeTask();
    }
    if (mIsOpen == 0) {
        return;
    }
    if (GameTask::Order() != 0 && GameTask::Order()->GetState() == GameTask::STATE_TUTORIAL) {
        return;
    }
    if (GetCloseFrame() > 0) {
        mCloseFrame--;
        if (mCloseFrame <= 0) {
            Close();
        }
        return;
    }
    GameCamera& camera = GameTask::Order()->GetCamera();
    if (mStepWaitFrame > 0) {
        UpdateLayouts();
        mStepWaitFrame--;
        if (mStepWaitFrame <= 0) {
            if (mArea.mKind == TacView::Area::KIND_AREA) {
                BattleCharaTask* chara = mTarget.mChara;
                mCameraMoveRest = 1;
                if (mAreaChara != chara) {
                    mAreaChara = chara;
                    mLastCameraPosition = camera.mBirdViewTarget;
                }
                SetMode(MODE_AREA);
            } else if (mArea.mKind == TacView::Area::KIND_ENEMY) {
                CharaTask* target =
                    mTarget.mType == TacView::Target::TYPE_CHARA ? mTarget.mChara->GetAIData()->mTarget : 0;
                SetMode(MODE_TARGET);
                if (target != 0) {
                    SelectTarget(target);
                } else {
                    SelectTarget(0);
                }
                PlayTacViewSe(8, 1.0f);
            } else {
                NextCommand();
            }
        }
        return;
    }
    GameUI::IconInfo help;
    if (GameUI::instance_ != 0) {
        GameUI::instance_->mButtonRHelp = help;
    }
    if (mMode == MODE_COMMAND) {
        camera.ControlBirdView();
        GameCamera::Param param = camera.mBirdViewParam;
        param.mAngleOfView *= 0.7f;
        camera.mBirdViewParamChange.Start(1, param, 0.0f);
        camera.Update();
        FindCommands();
        UpdateLayouts();
        if (mTarget.mType == TacView::Target::TYPE_CHARA) {
            BattleCharaTask* chara = mTarget.mChara;
            int isDecided = 0;
            int isCanceled = 0;
            int direction = -1;
            if (mIsReleaseWaited == 0 && PressKey(atn::Pad::KEY_UP, atn::Pad::KEY_STICK_UP) && mCommand.mCanSelect[0]) {
                direction = 0;
            } else if (mIsReleaseWaited == 0 && PressKey(atn::Pad::KEY_LEFT, atn::Pad::KEY_STICK_LEFT) &&
                       mCommand.mCanSelect[1]) {
                direction = 1;
            } else if (mIsReleaseWaited == 0 && PressKey(atn::Pad::KEY_RIGHT, atn::Pad::KEY_STICK_RIGHT) &&
                       mCommand.mCanSelect[2]) {
                direction = 2;
            } else if (mIsReleaseWaited == 0 && PressKey(atn::Pad::KEY_DOWN, atn::Pad::KEY_STICK_DOWN) &&
                       mCommand.mCanSelect[3]) {
                direction = 3;
            }
            if (direction >= 0) {
                SetCommand(chara, direction);
                isDecided = 1;
            }
            if (PressKey(atn::Pad::KEY_A)) {
                isDecided = 1;
            }
            if (PressKey(atn::Pad::KEY_B)) {
                isCanceled = 1;
            }
            if (isDecided) {
                if (!mCommands.full()) {
                    mCommands.push_back(mCommand);
                }
                mLayout.SetSelected(direction >= 0 ? mLayout.mArrows[direction] : 0);
                if (mLayout.mSelected != 0) {
                    mStepWaitFrame = 15;
                    PlayTacViewSe(1, 1.0f);
                } else {
                    mStepWaitFrame = 1;
                    PlayTacViewSe(4, 1.0f);
                }
            } else if (isCanceled) {
                if (--mCharaIndex >= 0) {
                    if (mCharaIndex < (int)mTargets.size()) {
                        mTarget = mTargets[mCharaIndex];
                    } else {
                        mTarget.Clear();
                    }
                    CancelCommand(mTarget.mChara);
                    FindCommands();
                    mLayout.SetSelected(0);
                    UpdateLayouts();
                } else {
                    Close();
                }
                PlayTacViewSe(2, 1.0f);
            }
            float offset = 0.0f;
            if (GameUI::instance_ != 0) {
                offset = 60.0f * GameUI::instance_->GetInfoBarRate();
            }
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKIP_TACVIEW,
                                                     atn::Vector3(0.0f, -offset, 0.0f), 0);
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_BACK_LEFT,
                                                     atn::Vector3(0.0f, -offset, 0.0f), 0);
        }
    } else if (mMode == MODE_TARGET) {
        camera.ControlBirdView();
        if (mIsMoved == 0 && (mLastCameraPosition - camera.mBirdViewTarget).GetLengthXZ() > 2.0f &&
            !IsAreaCameraMoving()) {
            mIsMoved = 1;
        }
        GameCamera::Param param = camera.mBirdViewParam;
        camera.mBirdViewParamChange.End();
        camera.Update();
        if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE)) {
            AIManager::Instance()->AddTarget(mCommand.mChara, mTarget.mChara, mCommand.mSkills[mCommand.mDirection], 0);
            mArea.mKind = TacView::Area::KIND_NONE;
            NextCommand();
            PlayTacViewSe(1, 1.0f);
        } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CANCEL)) {
            mArea.mKind = TacView::Area::KIND_NONE;
            SetMode(MODE_COMMAND);
            SelectTarget(mCharaIndex);
            CancelCommand(mTarget.mChara);
            mLayout.SetSelected(0);
            PlayTacViewSe(2, 1.0f);
        }
    } else if (mMode == MODE_AREA) {
        camera.ControlBirdView();
        mIsMoved = 1;
        GameCamera::Param param = camera.mBirdViewParam;
        camera.mBirdViewParamChange.End();
        camera.Update();
        if (mIsMoved != 0 && mMoveSe.GetCore() == 0) {
            mMoveSe = PlayTacViewSe(6, 1.0f);
        }
        float offset = 0.0f;
        if (GameUI::instance_ != 0) {
            offset = 60.0f * GameUI::instance_->GetInfoBarRate();
        }
        if (mTarget.mChara == 0) {
            MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_WIND,
                                                     atn::Vector3(0.0f, -offset, 0.0f), 0);
        } else {
            const db::Skill* skill = mCommand.GetSkill();
            switch (db::GetPlayerTypeFromCharaId(mTarget.mChara->GetCharaId())) {
                case db::PLAYER_TYPE_ELZA:
                    MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_WIND,
                                                             atn::Vector3(0.0f, -offset, 0.0f), 0);
                    break;
                case db::PLAYER_TYPE_QUARK:
                case db::PLAYER_TYPE_SEIREN:
                    if (skill == 0 || IsAttackSkill(skill)) {
                        MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_ATTACK,
                                                                 atn::Vector3(0.0f, -offset, 0.0f), 0);
                    } else {
                        MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_MOVE,
                                                                 atn::Vector3(0.0f, -offset, 0.0f), 0);
                    }
                    break;
                case db::PLAYER_TYPE_YURIS:
                case db::PLAYER_TYPE_JACKAL:
                    MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_ATTACK,
                                                             atn::Vector3(0.0f, -offset, 0.0f), 0);
                    break;
            }
        }
        int isDecided = 0;
        switch (SetConfig::instance_->GetWindKey()) {
            case SetConfig::WIND_KEY_A_RELEASE:
                isDecided = IsAreaReleased() || IsAreaPressed();
                break;
            case SetConfig::WIND_KEY_A_PRESS:
                isDecided = IsAreaSelected() && Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE);
                break;
            case SetConfig::WIND_KEY_C:
                isDecided = Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE);
                break;
        }
        if (isDecided) {
            atn::Vector3 position = camera.mBirdViewTarget;
            BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_CHARGE_ATTACK);
            command.mPosition = position;
            if (!mArea.mIsCommand) {
                PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                command.mPosition.y = player->GetPosition().y;
                player->SetNextAction(command);
                Close();
                PlayTacViewSe(5, 1.0f);
                mCommandCount++;
            } else {
                const db::Skill* skill = mCommand.GetSkill();
                switch (db::GetPlayerTypeFromCharaId(mTarget.mChara->GetCharaId())) {
                    case db::PLAYER_TYPE_ELZA:
                        command.mPosition.y = mTarget.mChara->GetPosition().y;
                        break;
                    case db::PLAYER_TYPE_QUARK:
                    case db::PLAYER_TYPE_SEIREN:
                        if (skill == 0 || IsAttackSkill(skill)) {
                            command.mCommand = BattleCharaTask::NextActionCommand::COMMAND_SEIREN_ATTACK;
                        } else {
                            command.mCommand = BattleCharaTask::NextActionCommand::COMMAND_BACK_STEP;
                            command.mArgument = skill->mId;
                            command.mNextCommand = BattleCharaTask::NextActionCommand::COMMAND_PROVOKE;
                        }
                        break;
                    case db::PLAYER_TYPE_YURIS:
                    case db::PLAYER_TYPE_JACKAL:
                        command.mCommand = BattleCharaTask::NextActionCommand::COMMAND_FINISH_MAGIC;
                        break;
                }
                mTarget.mChara->SetNextAction(command);
                mArea.mKind = TacView::Area::KIND_NONE;
                PlayTacViewSe(1, 1.0f);
                NextCommand();
            }
            mLastCameraPosition = camera.mBirdViewTarget;
        } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CANCEL)) {
            if (!mArea.mIsCommand) {
                Close();
                GameTask::Order()->mChargeEnabled = 0;
            } else {
                mArea.mKind = TacView::Area::KIND_NONE;
                SetMode(MODE_COMMAND);
                SelectTarget(mCharaIndex);
                mLayout.SetSelected(0);
                PlayTacViewSe(2, 1.0f);
                mLastCameraPosition = camera.mBirdViewTarget;
            }
        }
    } else if (mMode == MODE_CONFIRM) {
        GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_BATTLE);
        if (GameTask::Order() != 0 && GameTask::Order()->IsBattle()) {
            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_RESUME;
        }
        if (GameUI::instance_ != 0) {
            GameUI::instance_->mButtonRHelp = help;
        }
        if (atn::Pad::IsPress(atn::Pad::KEY_A)) {
            mCloseFrame = 20;
            PlayTacViewSe(3, 1.0f);
            mCommandCount++;
            UpdateActiveCommands(0);
            int hasCommand = 0;
            for (unsigned int i = 0; i < mCommands.size(); i++) {
                Command& command = mCommands[i];
                if (command.mChara != 0 && command.mDirection >= 0) {
                    hasCommand = 1;
                    if (command.mKinds[command.mDirection] == Command::KIND_RETURN &&
                        command.mChara->MoveToMagicCircle(0) &&
                        command.mChara->IsChanting()) {
                        command.mChara->ResetToDropDown();
                    }
                    if (command.mChara->IsChanting() &&
                        command.mChara->mNextAction.mCommand != BattleCharaTask::NextActionCommand::COMMAND_NONE) {
                        command.mChara->ResetToDropDown();
                    }
                    if (command.mCanStart != 0 && SkillEffectManager::instance_ != 0) {
                        for (int j = 0; j < 4; j++) {
                            if (command.mKinds[j] == PlayerSkillParam::SKILL_AI_BUFFER && command.mSkills[j] != 0) {
                                SkillEffectManager::GetInstance()->Stop(command.mChara, command.mSkills[j]);
                            }
                        }
                        for (int j = 0; j < COMMON_SKILL_NUM; j++) {
                            if (COMMON_SKILL_ID[j] > 0) {
                                SkillEffectManager::GetInstance()->Stop(command.mChara,
                                                                        db::GetSkill(COMMON_SKILL_ID[j]));
                            }
                        }
                    }
                }
            }
            if (hasCommand) {
                PlayerManager::instance_->GetCharaTop()->GetStatus()->mMP = 0.0f;
            }
        } else if (atn::Pad::IsPress(atn::Pad::KEY_B)) {
            SetMode(MODE_COMMAND);
            if (mCharaIndex < 0) {
                mCharaIndex++;
            } else {
                mCharaIndex--;
            }
            SelectTarget(mCharaIndex);
            CancelCommand(mTarget.mChara);
            PlayTacViewSe(2, 1.0f);
        }
    }
    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_TACVIEW_LINE)) {
        mLineMode = (mLineMode + 1) % 2;
        GameUI::instance_->ClearTacViewLines();
    }
    if (mIsReleaseWaited != 0 && atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_UP) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) &&
        atn::Pad::instance_->Off(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
        mIsReleaseWaited = 0;
    }
}

void TacView::Draw() {}

void TacView::SetCommand(BattleCharaTask* chara, int direction) {
    mCommand.mDirection = direction;
    mCommand.mChara = chara;
    const db::Skill* skill = mCommand.mSkills[direction];
    if (skill != 0) {
        if (skill->mEffect.mTargetType == db::SkillBase::Effect::TARGET_OWNER) {
            mCommand.mTarget = chara;
        } else if (IsAttackSkill(skill) || IsAttackMagic(skill)) {
            mCommand.mTarget = chara->GetAIData()->mTarget;
        } else {
            mCommand.mTarget = chara;
        }
    }
    if (chara->IsChanting()) {
        mCommand.mLastSkillTarget = chara->mSkillTarget;
        mCommand.mLastSkill = chara->GetSkill();
    }
    mCommand.mLastAiTargetTableNo = chara->GetAiTargetTableNo();
    if (AIManager::Instance() != 0 && AIManager::Instance()->FindTarget(chara, 0) != 0) {
        mCommand.mLastAiTarget = *AIManager::Instance()->FindTarget(chara, 0);
    } else {
        mCommand.mLastAiTarget.Clear();
    }
    mCommand.mCanStart = 1;

    BattleCharaTask* owner = mCommand.mChara;
    CharaTask* target = mCommand.mTarget;
    int type = db::GetPlayerTypeFromCharaId(owner->GetCharaId());
    int kind = mCommand.mKinds[mCommand.mDirection];
    int time = 0;
    if (kind < PlayerSkillParam::SKILL_NUM) {
        switch (type) {
            case db::PLAYER_TYPE_QUARK:
            case db::PLAYER_TYPE_SEIREN:
                if (kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                    time = skill->mEffect.mDuration + 30;
                }
                break;
            case db::PLAYER_TYPE_KANAN:
            case db::PLAYER_TYPE_MANAMIA:
            case db::PLAYER_TYPE_AL:
            case db::PLAYER_TYPE_KANAN_TORN_DRESS:
                if (owner->IsPlayer() && kind == PlayerSkillParam::SKILL_TENSION_MAX) {
                    BattleCharaTask::NextActionCommand command(
                        BattleCharaTask::NextActionCommand::COMMAND_FINISH_MAGIC);
                    command.mPosition = owner->GetPosition();
                    chara->SetNextAction(command);
                } else {
                    if (owner->IsChanting() && skill != 0) {
                        owner->ChangeChantSkill(skill, target);
                    }
                    AddCommand(owner, skill);
                    if (GameUI::instance_ != 0) {
                        GameUI::instance_->StartRestChantTime(owner);
                    }
                }
                break;
            case db::PLAYER_TYPE_YURIS:
                if (owner->IsPlayer() && kind == PlayerSkillParam::SKILL_TENSION_MAX) {
                    break;
                }
                if (kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                    target = owner;
                }
                if (owner->IsChanting() && skill != 0) {
                    owner->ChangeChantSkill(skill, target);
                }
                AddCommand(owner, skill);
                if (GameUI::instance_ != 0) {
                    GameUI::instance_->StartRestChantTime(owner);
                }
                break;
            case db::PLAYER_TYPE_JACKAL:
                if (kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                    BattleCharaTask::NextActionCommand command(
                        BattleCharaTask::NextActionCommand::COMMAND_SKILL_EFFECT);
                    command.mArgument = skill->mId;
                    chara->SetNextAction(command);
                } else {
                    if (owner->IsPlayer() && kind == PlayerSkillParam::SKILL_TENSION_MAX) {
                        break;
                    }
                    AddCommand(owner, skill);
                    if (GameUI::instance_ != 0) {
                        GameUI::instance_->StartRestChantTime(owner);
                    }
                }
                break;
        }
        AIManager::Instance()->AddTarget(owner, target, skill, time);
    } else {
        int no = kind - PlayerSkillParam::SKILL_NUM;
        if (no == COMMON_SKILL_POWER_HIT || no == COMMON_SKILL_POWER_CHAIN) {
            AIManager::Instance()->RemoveTarget(owner, 0);
            BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_SKILL_EFFECT);
            command.mArgument = skill->mId;
            chara->SetNextAction(command);
        } else if (no == COMMON_SKILL_RETURN) {
            AiTarget* aiTarget = AIManager::Instance() != 0 ? AIManager::Instance()->FindTarget(owner, 0) : 0;
            if (aiTarget != 0 && aiTarget->mSkill != 0 && aiTarget->mSkill->mId == db::SKILL_ID_BERSERKER) {
                mCommand.mCanStart = 0;
            }
        } else if (no == COMMON_SKILL_ESCAPE) {
            AIManager::Instance()->AddTarget(owner, target, skill, 0);
        } else if (no == COMMON_SKILL_FIGHTER || no == COMMON_SKILL_ARCHER) {
            AIManager::Instance()->AddTarget(owner, target, skill, 0);
        }
    }

    if (skill == 0) {
        return;
    }
    if (mCommand.mCanStart != 0) {
        SetCommandAiTargetTable(owner, kind);
    }
    owner->GetStatus()->SetPlayerSkills();
    if (skill->mEffect.mLinkSkillId > 0) {
        if (db::GetSkill(skill->mEffect.mLinkSkillId)->mLaunchKind == db::SkillBase::LAUNCH_DIFFUSE_CIRCLES) {
            Area area;
            area.mKind = TacView::Area::KIND_AREA;
            area.mPosition = chara->GetPosition();
            area.mRadius = 100.0f;
            area.mIsCommand = true;
            mArea = area;
        }
    } else if (owner->IsPlayer()) {
        switch (skill->mId) {
            case db::SKILL_ID_DEATH_SENTENCE:
            case db::SKILL_ID_SHADOW_STITCH: {
                Area area;
                area.mKind = TacView::Area::KIND_AREA;
                area.mPosition = chara->GetPosition();
                area.mRadius = skill->mEffect.mRadius;
                area.mIsCommand = true;
                mArea = area;
                break;
            }
            case db::SKILL_ID_BIG_BANG:
            case db::SKILL_ID_METEOR:
            case db::SKILL_ID_ABSOLUTE_ZERO: {
                Area area;
                area.mKind = TacView::Area::KIND_AREA;
                area.mPosition = chara->GetPosition();
                area.mRadius = skill->mEffect.mRadius;
                area.mIsCommand = true;
                area.mIsWide = true;
                mArea = area;
                break;
            }
            case db::SKILL_ID_FULL_GUARD:
            case db::SKILL_ID_FULL_COUNTER: {
                Area area;
                area.mKind = TacView::Area::KIND_AREA;
                area.mPosition = chara->GetPosition();
                area.mRadius = skill->mEffect.mRadius;
                area.mIsCommand = true;
                mArea = area;
                break;
            }
        }
    } else if (skill->mId == db::SKILL_ID_FULL_GUARD || skill->mId == db::SKILL_ID_FULL_COUNTER) {
        Area area;
        area.mKind = TacView::Area::KIND_AREA;
        area.mPosition = chara->GetPosition();
        area.mRadius = skill->mEffect.mRadius;
        area.mIsCommand = true;
        mArea = area;
    } else if (IsAttackMagic(skill) || skill->mId == db::SKILL_ID_DEATH_SENTENCE ||
               skill->mId == db::SKILL_ID_SHADOW_STITCH) {
        if (!chara->IsEnemy()) {
            int enemyNum = 0;
            for (EnemyTask* enemy = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0;
                 enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->IsLiving() && !enemy->IsUntargetable() && enemy->GetAIData()->mBattleMode != 0 &&
                    enemy->GetSpecialType() != SpecialEnemyBase::TYPE_EM310) {
                    enemyNum++;
                }
            }
            if (enemyNum > 0) {
                Area area;
                area.mKind = TacView::Area::KIND_ENEMY;
                area.mPosition = atn::constant::VEC3_ZERO;
                area.mRadius = 0.0f;
                area.mIsCommand = true;
                mArea = area;
            }
        }
    }
}

void TacView::SetCommandAiTargetTable(CharaTask* chara, int kind) {
    switch (db::GetPlayerTypeFromCharaId(chara->mCharaId)) {
        case db::PLAYER_TYPE_KANAN:
        case db::PLAYER_TYPE_MANAMIA:
        case db::PLAYER_TYPE_AL:
        case db::PLAYER_TYPE_KANAN_TORN_DRESS:
            if (kind == PlayerSkillParam::SKILL_AI_RECOVER || kind == PlayerSkillParam::SKILL_AI_BUFFER ||
                kind == PlayerSkillParam::SKILL_TENSION_MAX) {
                chara->SetAiTargetTable(9104);
            } else if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else if (chara->mSwallowed) {
                chara->SetAiTargetTable(10217);
            } else {
                chara->SetAiTargetTable(9103);
            }
            break;
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            if (kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                chara->SetAiTargetTable(9106);
            } else if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else {
                chara->SetAiTargetTable(9101);
            }
            break;
        case db::PLAYER_TYPE_YURIS:
            if (kind == PlayerSkillParam::SKILL_AI_RECOVER || kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                chara->SetAiTargetTable(9104);
            } else if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else if (chara->mSwallowed) {
                chara->SetAiTargetTable(10217);
            } else {
                chara->SetAiTargetTable(9103);
            }
            break;
        case db::PLAYER_TYPE_JACKAL:
            if (kind == PlayerSkillParam::SKILL_AI_BUFFER) {
                chara->SetAiTargetTable(9001);
            } else if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else if (chara->mSwallowed) {
                chara->SetAiTargetTable(10217);
            } else {
                chara->SetAiTargetTable(9103);
            }
            break;
        case db::PLAYER_TYPE_LOTTA:
            if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else {
                chara->SetAiTargetTable(9101);
            }
            break;
        case db::PLAYER_TYPE_LOTTA_DG019:
            if (kind == Command::KIND_ESCAPE) {
                chara->SetAiTargetTable(rand() % 2 == 0 ? 10213 : 10214);
            } else if (kind == Command::KIND_ARCHER) {
                chara->SetAiTargetTable(9102);
                chara->ChangeArms(0, 0, 0);
            } else if (kind == Command::KIND_FIGHTER) {
                chara->SetAiTargetTable(9101);
                chara->ChangeArms(1, 0, 0);
            }
            break;
        default:
            if (chara->GetParam()->mJob == CharaParam::JOB_ARCHER) {
                if (kind == Command::KIND_ARCHER) {
                    chara->SetAiTargetTable(9102);
                    chara->ChangeArms(0, 0, 0);
                } else if (kind == Command::KIND_FIGHTER) {
                    chara->SetAiTargetTable(9101);
                    chara->ChangeArms(1, 0, 0);
                }
            }
            break;
    }
    chara->GetStatus()->SetPlayerSkills();
}

int TacView::GetAiTargetDirection(const BattleCharaTask* chara) const {
    int tableNo = chara->GetAiTargetTableNo();
    switch (db::GetPlayerTypeFromCharaId(chara->mCharaId)) {
        case db::PLAYER_TYPE_KANAN:
        case db::PLAYER_TYPE_MANAMIA:
        case db::PLAYER_TYPE_AL:
        case db::PLAYER_TYPE_KANAN_TORN_DRESS:
            // BUG: 9103 is the attack, which has the direction 1 for all but Manamia.
            if (tableNo == 9103) {
                return 2;
            } else if (tableNo == 10213 || tableNo == 10214) {
                return 3;
            }
            return 1;
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            if (tableNo == 9106) {
                return 2;
            } else if (tableNo == 10213 || tableNo == 10214) {
                return 3;
            }
            return 1;
        case db::PLAYER_TYPE_YURIS:
            if (tableNo == 9104) {
                return 2;
            } else if (tableNo == 10213 || tableNo == 10214) {
                return 3;
            }
            return 1;
        case db::PLAYER_TYPE_JACKAL:
            if (tableNo == 9001) {
                return 2;
            } else if (tableNo == 10213 || tableNo == 10214) {
                return 3;
            }
            return 1;
        case db::PLAYER_TYPE_LOTTA:
            return 1;
        case db::PLAYER_TYPE_LOTTA_DG019:
            if (tableNo == 9102) {
                return 2;
            } else if (tableNo == 10213 || tableNo == 10214) {
                return 3;
            }
            return 1;
    }
    return 1;
}

void TacView::EndProvoke(SkillEffect* effect) {
    CharaTask* chara = effect->mTarget;
    chara->mProvoking = 0;
    chara->RemoveBufferedSkill(effect->mSkill, chara);
}

void TacView::Open() {
    if (mIsOpen != 0) {
        return;
    }
    mIsOpen = 1;
    mIsReleaseWaited = 0;
    mCloseFrame = 0;
    mStepWaitFrame = 0;
    mCharaIndex = 0;
    mIsMoved = 0;
    mCameraMoveRest = 1;
    mLastCameraPosition = GameTask::instance_->GetCamera().mBirdViewTarget;
    mAreaChara = 0;
    mCommands.clear();
    if (mArea.mKind == TacView::Area::KIND_AREA) {
        SetMode(MODE_AREA);
    } else {
        SetMode(MODE_COMMAND);
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        player->GetStatus()->SetPlayerSkills();
    }
    SelectTarget(mCharaIndex);
    UpdateActiveCommands(0);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_TARGET);
        GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_RETURN);
    }
    if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_UP) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
        atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
        mIsReleaseWaited = 1;
    }
}

void TacView::Close() {
    if (mIsOpen != 0) {
        mIsOpen = 0;
        SetMode(MODE_NONE);
        mTarget.Clear();
        mArea.Clear();
        mMoveSe.Stop(15, 0);
        mLayout.SetSelected(0);
        for (int i = 0; i < 4; i++) {
            mLayout.mArrows[i]->SetTimer(0.0f);
        }
    }
}

int TacView::GetEventIconAction() {
    return 0;
}

void TacView::MoveToLastCameraPosition(atn::Vector3& position) {
    atn::Vector3 move = mLastCameraPosition - position;
    move.y = 0.0f;
    if (move.GetSquareLength() > 4.0f) {
        move *= 0.3f;
        if (move.GetSquareLength() < 4.0f) {
            move.Normalize();
            move *= 2.0f;
        }
    } else {
        mCameraMoveRest--;
    }
    position += move;
}

void TacView::SelectTarget(const atn::Vector3& position, const atn::Vector3& move, int isLimited, int isForced) {
    if (mMode == MODE_COMMAND || mMode == MODE_AREA) {
        if (SetConfig::instance_->mTacviewHint != 0 && isLimited != 0 && GameUI::instance_->mInfo.mIsShown == 0) {
            Target target;
            float nearest = 1e16f;
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            for (unsigned int i = 0; SkillEffectManager::instance_->GetEffect(i) != 0; i++) {
                SkillEffect* effect = SkillEffectManager::instance_->GetEffect(i);
                if (effect->mOwner != 0 && effect->mOwner->GetAIData()->mAreaID > 0 &&
                    player->GetAIData()->mAreaID > 0 &&
                    effect->mOwner->GetAIData()->mAreaID != player->GetAIData()->mAreaID) {
                    continue;
                }
                atn::Vector3 center = effect->GetPosition();
                float squareLength = (position - center).GetSquareLengthXZ();
                float radius = effect->GetRadius();
                if (radius >= 15.0f && squareLength < radius * radius && squareLength < nearest) {
                    nearest = squareLength;
                    target.mChara = 0;
                    target.mType = TacView::Target::TYPE_SKILL_EFFECT;
                    target.mSkillEffect = effect;
                }
            }
            for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                if (enemy->IsFreezeTask() || enemy->IsDead() || enemy->IsUntargetable() ||
                    enemy->GetSpecialType() == SpecialEnemyBase::TYPE_EM310) {
                    continue;
                }
                atn::Vector3 center = enemy->GetPosition();
                float squareLength = (position - center).GetSquareLengthXZ();
                float radius = 2.2f * enemy->GetCollisionRadius();
                if (squareLength < radius * radius && squareLength < nearest) {
                    nearest = squareLength;
                    target.mSkillEffect = 0;
                    target.SetChara(enemy);
                }
            }
            if (target.mType != TacView::Target::TYPE_NONE && target.mType != TacView::Target::TYPE_CHARA) {
                SkillEffect* effect = target.mSkillEffect;
                const db::SkillBase* skill = effect->GetSkill();
                if (skill != 0) {
                    switch (skill->mId) {
                        case db::SKILL_ID_HEAL_ENEMY:
                        case db::SKILL_ID_HEAL_ENEMY_SMALL:
                        case db::SKILL_ID_HEAL_DOPPELGANGER:
                        case db::SKILL_ID_HEAL_FRIEND_LONG:
                        case db::SKILL_ID_HEAL_ENEMY_WEAK:
                        case db::SKILL_ID_HEAL_FRIEND_TRIAL_3:
                        case db::SKILL_ID_HEAL_FRIEND_TRIAL_4:
                        case db::SKILL_ID_HEAL_DOPPELGANGER_2:
                        case db::SKILL_ID_HEAL:
                            skill = db::GetSkill(db::SKILL_ID_HEAL_CIRCLE_NAME);
                            break;
                    }
                    if (skill->mId == db::SKILL_ID_RECOVER) {
                        skill = db::GetSkill(db::SKILL_ID_RECOVER_CIRCLE_NAME);
                    }
                    if ((skill->mId == db::SKILL_ID_FLARE_CIRCLE || skill->mId == db::SKILL_ID_PROMINENCE_CIRCLE) &&
                        target.GetSkillEffect()->mOwner != 0 &&
                        target.GetSkillEffect()->mOwner->IsEnemy()) {
                        skill = db::GetSkill(db::SKILL_ID_FLARE_CIRCLE_ENEMY);
                    }
                    if (skill->mLaunchKind == db::SkillBase::LAUNCH_OWNER ||
                        skill->mLaunchKind == db::SkillBase::LAUNCH_TARGET) {
                        skill = 0;
                    }
                }
                if (skill != 0) {
                    const db::SkillBase* helpSkill = effect->GetSkill();
                    if (helpSkill != 0 &&
                        (helpSkill->mId == db::SKILL_ID_HEAL || helpSkill->mId == db::SKILL_ID_RECOVER)) {
                        helpSkill = db::GetSkill(db::SKILL_ID_HEAL_HELP);
                    }
                    if ((helpSkill->mId == db::SKILL_ID_FLARE_CIRCLE ||
                         helpSkill->mId == db::SKILL_ID_PROMINENCE_CIRCLE) && effect->mOwner != 0 &&
                        effect->mOwner->IsEnemy()) {
                        helpSkill = db::GetSkill(db::SKILL_ID_FLARE_CIRCLE_ENEMY);
                    }
                    GameUI::instance_->ShowSkillInfo(skill, helpSkill);
                    mSkillInfoShown = true;
                }
            }
        }
    } else if (mMode == MODE_TARGET) {
        if (mSelectWaitFrame > 0) {
            mSelectWaitFrame--;
        }
        Target current = mTarget;
        if ((move.GetSquareLength() > 0.0f && mSelectWaitFrame <= 0) || isForced != 0) {
            atn::Vector3 direction = move;
            if (direction.GetSquareLength() < 0.09f) {
                direction *= 0.0f;
            } else {
                direction.Normalize();
            }
            direction.Transform(atn::RotMatrixY(-GameTask::instance_->GetCamera().mBirdViewRotationY));
            int sector = GetDirectionSector(direction);
            if (sector == 8) {
                return;
            }
            if (!current.IsValid()) {
                TargetNode* targets[8];
                memset(targets, 0, sizeof(targets));
                float lengths[8];
                for (int j = 0; j < 8; j++) {
                    lengths[j] = 1e16f;
                }
                for (unsigned int i = 0; i < mTargets.size(); i++) {
                    TargetNode& target = mTargets[i];
                    if (target.mType == TacView::Target::TYPE_NONE) {
                        continue;
                    }
                    if (mMode == MODE_TARGET && target.mType == TacView::Target::TYPE_CHARA &&
                        mCommand.mChara->IsSameSide(target.mChara, 1)) {
                        continue;
                    }
                    atn::Vector3 offset = target.GetPosition() - position;
                    float squareLength = offset.GetSquareLengthXZ();
                    if (squareLength > 0.0f) {
                        offset.Normalize();
                    }
                    int no = GetDirectionSector(offset);
                    if (no != 8 && squareLength < lengths[no]) {
                        targets[no] = &target;
                        lengths[no] = squareLength;
                    }
                }
                if (targets[sector] != 0) {
                    mTarget = *targets[sector];
                    mSelectWaitFrame = 10;
                    PlayTacViewSe(8, 1.0f);
                }
            } else {
                for (unsigned int i = 0; i < mTargets.size(); i++) {
                    TargetNode& target = mTargets[i];
                    if (target == current) {
                        int sectors[3] = {sector, (sector + 1) % 8, sector > 0 ? sector - 1 : 7};
                        for (int j = 0; j < 3; j++) {
                            TargetNode* next = target.mNext[sectors[j]];
                            if (next == 0) {
                                continue;
                            }
                            if (mMode == MODE_TARGET && next->mType == TacView::Target::TYPE_CHARA &&
                                mCommand.mChara->IsSameSide(next->mChara, 1)) {
                                continue;
                            }
                            mTarget = *next;
                            mSelectWaitFrame = 10;
                            PlayTacViewSe(8, 1.0f);
                            return;
                        }
                        return;
                    }
                }
            }
        }
    }
}

// Adds a player that exists and is not the leader.
// 0x805AB1DC, name descriptive
static void AddMember(atn::SimpleVector<BattleCharaTask*>& list, BattleCharaTask* chara) {
    if (chara != 0 && !chara->IsPlayer()) {
        list.push_back(chara);
    }
}

void TacView::ListTargets(int mode) {
    mTargets.clear();
    if (mode == 3) {
        mode = 0;
    }
    BattleCharaTask* leader = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetLeader() : 0;
    if (mode == 0) {
        atn::SimpleVector<BattleCharaTask*> list;
        if (PlayerManager::Order() != 0) {
            list.push_back(leader);
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_ELZA));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_QUARK));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_SEIREN));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_JACKAL));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_KANAN));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_AL));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_KANAN_TORN_DRESS));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_YURIS));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_MANAMIA));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_LOTTA));
            AddMember(list, PlayerManager::Order()->GetPlayerByType(db::PLAYER_TYPE_LOTTA_DG019));
        }
        for (PlayerTask* player = PlayerManager::Order()->GetCharaTop(); player != 0; player = player->GetNext()) {
            for (int i = 0; GUEST_ID[i] > 0; i++) {
                if (GUEST_ID[i] == player->GetCharaId()) {
                    list.push_back(player);
                    break;
                }
            }
        }
        for (unsigned int i = 0; i < list.size(); i++) {
            BattleCharaTask* chara = list[i];
            if (chara != 0 && !chara->IsFreezeTask() && !chara->IsUntargetable() && chara->GetAiNo() &&
                (!chara->GetStatus()->IsDead() || chara->GetStatus()->mLife > 0) &&
                !chara->GetStatus()->CheckCondition(CharaStatus::COND_SHADE) &&
                !chara->GetStatus()->CheckCondition(CharaStatus::COND_CHARM) &&
                (!chara->GetStatus()->CheckCondition(CharaStatus::COND_STONE) || chara->GetStoneTime()) &&
                (leader == 0 || leader->GetAIData()->mAreaID <= 0 || chara->GetAIData()->mAreaID <= 0 ||
                 leader->GetAIData()->mAreaID == chara->GetAIData()->mAreaID)) {
                TargetNode target;
                target.SetChara(chara);
                mTargets.push_back(target);
            }
        }
    } else if (mode == 1) {
        for (EnemyTask* enemy = EnemyManager::Order() != 0 ? EnemyManager::Order()->GetCharaTop() : 0; enemy != 0;
             enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && !enemy->IsUntargetable() && enemy->GetAIData()->mBattleMode != 0 &&
                enemy->GetSpecialType() != SpecialEnemyBase::TYPE_EM310) {
                TargetNode target;
                target.SetChara(enemy);
                mTargets.push_back(target);
            }
        }
    }
    for (unsigned int i = 0; i < mTargets.size(); i++) {
        TargetNode& target = mTargets[i];
        float lengths[8];
        for (int j = 0; j < 8; j++) {
            lengths[j] = 1e16f;
        }
        for (unsigned int j = 0; j < mTargets.size(); j++) {
            TargetNode& other = mTargets[j];
            if (j == i || !other.IsValid()) {
                continue;
            }
            atn::Vector3 offset = other.GetPosition() - target.GetPosition();
            float squareLength = offset.GetSquareLengthXZ();
            if (squareLength > 0.0f) {
                offset.Normalize();
            }
            int sector = GetDirectionSector(offset);
            if (sector != 8 && squareLength < lengths[sector]) {
                lengths[sector] = squareLength;
                target.mNext[sector] = &other;
            }
        }
    }
}

// Is an enemy of the type SpecialEnemyBase::TYPE_EM305 in the battle. Inlined in TacView::FindCommands,
// the name is descriptive.
static inline int HasVampire() {
    for (EnemyTask* enemy = EnemyManager::instance_ != 0 ? EnemyManager::instance_->GetCharaTop() : 0; enemy != 0;
         enemy = enemy->GetNext()) {
        if (enemy->IsLiving() && enemy->GetAIData()->mBattleMode > 0 &&
            enemy->GetSpecialType() == SpecialEnemyBase::TYPE_EM305) {
            return 1;
        }
    }
    return 0;
}

void TacView::FindCommands() {
    if (mTarget.mType != TacView::Target::TYPE_CHARA) {
        return;
    }
    BattleCharaTask* chara = mTarget.mChara;
    if (chara->IsEnemy()) {
        return;
    }
    mCommand.Init();
    int type = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    if (0 <= type && type < 7) {
        mCommand.mKinds[0] = PlayerSkillParam::SKILL_TENSION_MAX;
        mCommand.mSkillPackNos[0] = chara->GetStatus()->mSkillPacks.size() - 1;
    }
    if (chara->GetStatus()->mTension < 1.0f) {
        mCommand.mCanSelect[0] = false;
    }
    mCommand.mCurrentDirection = GetAiTargetDirection(chara);
    switch (type) {
        case db::PLAYER_TYPE_ELZA:
            mCommand.mKinds[1] = Command::KIND_POWER_HIT;
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_ATTACK_1;
            mCommand.mCanSelect[2] = CanUseMagic(chara);
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_WIND;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_SOLDIER;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_WIND;
            break;
        case db::PLAYER_TYPE_KANAN:
        case db::PLAYER_TYPE_AL:
        case db::PLAYER_TYPE_KANAN_TORN_DRESS:
            mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_ATTACK_1;
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_RECOVER;
            if (mCommand.mCanSelect[0]) {
                mCommand.mCanSelect[0] = CanUseMagic(chara);
            }
            mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mCanSelect[2] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_GUARD;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_HOLY;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_HEALER;
            break;
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            if (type == db::PLAYER_TYPE_QUARK) {
                mCommand.mKinds[1] = Command::KIND_POWER_HIT;
            } else {
                mCommand.mKinds[1] = Command::KIND_POWER_CHAIN;
            }
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_BUFFER;
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_SOLDIER;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_SOLDIER;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_GUARD;
            break;
        case db::PLAYER_TYPE_YURIS:
            mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_ATTACK_1;
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_BUFFER;
            if (mCommand.mCanSelect[0]) {
                mCommand.mCanSelect[0] = CanUseMagic(chara);
            }
            mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mCanSelect[2] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_FIRE;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_FIRE;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_REVERSER;
            break;
        case db::PLAYER_TYPE_MANAMIA:
            mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_RECOVER;
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_ATTACK_1;
            if (mCommand.mCanSelect[0]) {
                mCommand.mCanSelect[0] = CanUseMagic(chara);
            }
            mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mCanSelect[2] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_HEALER;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_HEALER;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_FOREST;
            break;
        case db::PLAYER_TYPE_JACKAL:
            mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_ATTACK_1;
            mCommand.mKinds[2] = PlayerSkillParam::SKILL_AI_BUFFER;
            if (mCommand.mCanSelect[0]) {
                mCommand.mCanSelect[0] = CanUseMagic(chara);
            }
            mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
            mCommand.mIconOn[0] = GameUI::COMMAND_ICON_ICE;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_ICE;
            mCommand.mIconOn[2] = GameUI::COMMAND_ICON_SOLDIER;
            break;
        case db::PLAYER_TYPE_LOTTA:
            mCommand.mKinds[1] = Command::KIND_POWER_CHAIN;
            mCommand.mIconOn[1] = GameUI::COMMAND_ICON_SOLDIER;
            mCommand.mCanSelect[2] = false;
            break;
        default:
            switch (chara->GetParam()->mJob) {
                case CharaParam::JOB_FIGHTER:
                    mCommand.mKinds[1] = Command::KIND_POWER_HIT;
                    mCommand.mIconOn[1] = GameUI::COMMAND_ICON_SOLDIER;
                    mCommand.mCanSelect[2] = false;
                    break;
                case CharaParam::JOB_MAGIC: {
                    mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_ATTACK_1;
                    mCommand.mSkillPackNos[1] = 0;
                    mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
                    const db::Skill* skill = db::GetSkill(chara->GetStatus()->mSkillPacks[0].mSkillIds[0]);
                    if (skill != 0 && skill->mAttributes[db::SkillBase::ELEMENT_ICE] > 0.0f) {
                        mCommand.mIconOn[1] = GameUI::COMMAND_ICON_ICE;
                    } else {
                        mCommand.mIconOn[1] = GameUI::COMMAND_ICON_FIRE;
                    }
                    mCommand.mCanSelect[2] = false;
                    break;
                }
                case CharaParam::JOB_HEAL:
                    mCommand.mKinds[1] = PlayerSkillParam::SKILL_AI_RECOVER;
                    mCommand.mSkillPackNos[1] = 0;
                    mCommand.mCanSelect[1] = !chara->GetStatus()->CheckCondition(CharaStatus::COND_SILENCE);
                    mCommand.mIconOn[1] = GameUI::COMMAND_ICON_HEALER;
                    mCommand.mCanSelect[2] = false;
                    break;
                case CharaParam::JOB_ARCHER:
                    mCommand.mKinds[1] = Command::KIND_ARCHER;
                    mCommand.mKinds[2] = Command::KIND_FIGHTER;
                    mCommand.mIconOn[1] = GameUI::COMMAND_ICON_ARCHER;
                    mCommand.mIconOn[2] = GameUI::COMMAND_ICON_SOLDIER;
                    break;
            }
            break;
    }
    if (HasVampire()) {
        mCommand.mKinds[3] = Command::KIND_ESCAPE;
        if (chara->IsPlayer()) {
            mCommand.mCanSelect[3] = false;
        }
    } else {
        mCommand.mKinds[3] = Command::KIND_RETURN;
        bool canSelect = false;
        if (SkillEffectManager::instance_ != 0 && SkillEffectManager::instance_->CountHealCircles(chara) > 0) {
            canSelect = true;
        }
        for (PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
             player != 0; player = player->GetNext()) {
            if (!player->IsFreezeTask() && !player->IsUntargetable() && player->GetParam() != 0 &&
                (player->GetParam()->mJob == CharaParam::JOB_MAGIC ||
                 player->GetParam()->mJob == CharaParam::JOB_HEAL)) {
                canSelect = true;
                break;
            }
        }
        mCommand.mCanSelect[3] = canSelect;
    }
    for (int i = 0; i < 4; i++) {
        int kind = mCommand.mKinds[i];
        if (kind < 0) {
            continue;
        }
        if (kind < PlayerSkillParam::SKILL_NUM) {
            if (0 <= type && type < 7) {
                if (mCommand.mSkillPackNos[i] >= 0) {
                    int id = chara->GetStatus()->mSkillPacks[mCommand.mSkillPackNos[i]].mSkillIds[0];
                    mCommand.mSkills[i] = id > 0 ? db::GetSkill(id) : 0;
                } else {
                    mCommand.mSkills[i] = GetCharaSkill(chara, kind);
                }
            } else {
                if (mCommand.mSkillPackNos[i] >= 0) {
                    mCommand.mSkills[i] = db::GetSkill(
                        chara->GetStatus()->mSkillPacks[mCommand.mSkillPackNos[i]].mSkillIds[0]);
                } else {
                    mCommand.mSkills[i] = db::GetSkill(chara->GetStatus()->mSkillPacks[i].mSkillIds[0]);
                }
            }
        } else {
            mCommand.mSkills[i] = &sCommonSkill[kind - PlayerSkillParam::SKILL_NUM];
        }
        if (mCommand.mSkills[i] == 0) {
            mCommand.mCanSelect[i] = false;
        }
    }
}

void TacView::UpdateLayouts() {
    if (mTarget.GetType() == TacView::Target::TYPE_CHARA) {
        BattleCharaTask* chara = mTarget.mChara;
        if (!chara->IsEnemy()) {
            // Not used: 0x805AC7AC compares PlayerManager::instance_ with 0 and does nothing with the result.
            const PlayerTask* player = PlayerManager::Order() != 0 ? PlayerManager::Order()->GetCharaTop() : 0;
            atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(mTarget.GetPosition());
            mLayout.mSelect->MeltTask();
            mLayout.mSelect->SetTimer(15.0f);
            mLayout.mSelect->GetVars().SetVariablePos("basePoint", 320.0f, 0);
            mLayout.mSelect->GetVars().SetVariablePos("basePoint", 220.0f, 1);
            atn::D2ARect rect;
            rect = mLayout.mSelect->GetRect("select_center");
            mLayout.mHpFlash->SetVariablePosRect("basePoint", rect);
            rect = mLayout.mSelect->GetRect("select_left");
            mLayout.mArrows[1]->SetVariablePosNoSize("basePoint", rect);
            rect = mLayout.mSelect->GetRect("select_right");
            mLayout.mArrows[2]->SetVariablePosNoSize("basePoint", rect);
            rect = mLayout.mSelect->GetRect("select_up");
            mLayout.mArrows[0]->SetVariablePosNoSize("basePoint", rect);
            rect = mLayout.mSelect->GetRect("select_down");
            mLayout.mArrows[3]->SetVariablePosNoSize("basePoint", rect);
            if (chara->GetStatus()->mTension < 1.0f) {
                mLayout.mArrows[0]->SetVariableFloat("tensionOn", 0.3f);
            } else {
                mLayout.mArrows[0]->SetVariableFloat("tensionOn", 1.0f);
            }

            float fade = MAX(0.0f, MIN(1.0f, mLayout.mTimer / 12.0f));
            if (mLayout.mSelected == 0) {
                mLayout.mSelect->GetVars().SetVariableFloat("fade", fade);
                mLayout.mHpFlash->GetVars().SetVariableFloat("fade", fade);
            } else {
                fade = 1.0f - fade;
                mLayout.mSelect->GetVars().SetVariableFloat("fade", fade);
                mLayout.mHpFlash->GetVars().SetVariableFloat("fade", fade);
            }

            const db::CharaIdTable* table = chara->GetCharaIdTable();
            if (table != 0) {
                mLayout.mFace->MeltTask();
                mLayout.mFace->GetVars().SetVariableString("chara_name", table->mShortName);
                SetFaceTexture(mLayout.mFace, table, 4, 2);
            }

            int hp = chara->GetStatus()->mHP;
            float rate = chara->GetStatus()->mHP / chara->GetStatus()->GetMaxHP();
            int life = chara->GetStatus()->mLife;
            int count = chara->GetStatus()->GetLevelGuardCount();
            mLayout.mSelect->SetVInt("nowHP", hp, 0);
            mLayout.mSelect->GetVars().SetVariableFloat("hpRate", rate);
            if (rate < 0.3f) {
                mLayout.mHpFlash->MeltTask();
                mLayout.mSelect->SetVColorRGB("barColor", 255.0f, 0.0f, 0.0f);
                mLayout.mHpFlash->SetVColorRGB("flashColor", 255.0f, 0.0f, 0.0f);
            } else if (rate < 0.6f) {
                mLayout.mHpFlash->MeltTask();
                mLayout.mSelect->SetVColorRGB("barColor", 255.0f, 180.0f, 20.0f);
                mLayout.mHpFlash->SetVColorRGB("flashColor", 255.0f, 180.0f, 20.0f);
            } else {
                mLayout.mSelect->SetVColorRGB("barColor", 255.0f, 255.0f, 255.0f);
                mLayout.mHpFlash->SetVColorRGB("flashColor", 255.0f, 255.0f, 255.0f);
            }
            if (count <= 0) {
                mLayout.mSelect->GetVars().SetVariableFloat("colOn", 1.0f);
                mLayout.mSelect->SetTimer(20.0f * (5 - life) + 30.0f);
            } else {
                mLayout.mSelect->GetVars().SetVariableFloat("colOn", 0.0f);
                mLayout.mSelect->SetTimer(MAX(0.0f, 15.0f * (2 - count)));
            }
            if (life <= 1) {
                mLayout.mSelect->GetVars().SetVariableFloat("colR", 255.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colG", 0.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colB", 0.0f);
            } else if (life <= 2) {
                mLayout.mSelect->GetVars().SetVariableFloat("colR", 255.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colG", 180.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colB", 0.0f);
            } else {
                mLayout.mSelect->GetVars().SetVariableFloat("colR", 0.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colG", 255.0f);
                mLayout.mSelect->GetVars().SetVariableFloat("colB", 100.0f);
            }

            for (int i = 0; i < 4; i++) {
                if (mCommand.mSkills[i] == 0) {
                    continue;
                }
                mLayout.mArrows[i]->MeltTask();
                atn::D2ARect text = mLayout.mArrows[i]->GetRect("TextMain");
                float length =
                    atn::Font::instance_->GetFontSizeUnicode(text.mWidth, mCommand.mSkills[i]->mName, true, 1, 0.0f);
                mLayout.mArrows[i]->SetVariableFloat("msgLen", length);
                mLayout.mArrows[i]->SetVariableString("text", mCommand.mSkills[i]->mName);
                mLayout.mArrows[i]->SetVariableString("textSub", mCommand.mSkills[i]->mName);
                if (i == mCommand.mCurrentDirection) {
                    mLayout.mArrows[i]->SetVariableFloat("skipSelect", 1.0f);
                } else {
                    mLayout.mArrows[i]->SetVariableFloat("skipSelect", 0.0f);
                }
                if (mCommand.mIconOn[i] < 0) {
                    mLayout.mArrows[i]->SetVariableFloat("iconOn", 0.0f);
                } else {
                    mLayout.mArrows[i]->SetVariableFloat("iconOn", 1.0f);
                    GameUI::SetIcon(mLayout.mArrows[i], mCommand.mIconOn[i]);
                }
                mLayout.mArrows[i]->SetVariableFloat("canSelect", mCommand.mCanSelect[i]);
                if (mLayout.mSelected == 0) {
                    mLayout.mArrows[i]->SetTimer(mLayout.mTimer);
                } else if (mLayout.mArrows[i] == mLayout.mSelected) {
                    mLayout.mArrows[i]->SetTimer(mLayout.mTimer + 16);
                } else {
                    mLayout.mArrows[i]->SetTimer(mLayout.mTimer + 31);
                }
            }

            if (SetConfig::instance_->mTacviewHint != 0) {
                std::vector<std::wstring> lines;
                for (int i = 0; i < 4; i++) {
                    if (mCommand.mSkills[i] != 0) {
                        wchar_t buffer[256];
                        atn::swprintf(buffer, L"%s\xFF1A%s\n", mCommand.mSkills[i]->mName, mCommand.mSkills[i]->mHelp);
                        lines.push_back(buffer);
                    }
                }
                for (; lines.size() < 3;) {
                    lines.push_back(L"\0");
                }
                std::wstring text = lines[0] + lines[1] + lines[2];
                GameUI::instance_->ShowInfo(text.c_str());
            }
        }
    }
    mLayout.mTimer = MIN(MAX(mLayout.mTimer + 1, 0), 15);
}

void TacView::StartBattle() {
    mCommandCount = 0;
    mActiveCommands.clear();
}

void TacView::EndBattle() {
    mCommandCount = 0;
    mActiveCommands.clear();
}

void TacView::AddCommand(const CharaTask* chara, const db::Skill* skill) {
    if (chara == 0 || skill == 0) {
        return;
    }
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        ActiveCommand& entry = mActiveCommands[i];
        if (entry.mChara == chara && entry.mFlags != 0) {
            entry.mSkill = skill;
            if ((entry.mFlags & ActiveCommand::FLAG_STARTED) == ActiveCommand::FLAG_STARTED) {
                entry.mFlags |= ActiveCommand::FLAG_NEW;
                entry.mFlags &= ~ActiveCommand::FLAG_STARTED;
            }
            return;
        }
    }
    mActiveCommands.push_back(ActiveCommand(chara, skill, ActiveCommand::FLAG_NEW));
}

bool TacView::HasCommand(const CharaTask* chara, const db::Skill* skill, int withNew) const {
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        const ActiveCommand& entry = mActiveCommands[i];
        if (entry.mChara == chara && (skill == 0 || entry.mSkill == skill)) {
            if (withNew != 0 && entry.mFlags <= 1) {
                return true;
            }
            if (withNew == 0 && entry.mFlags == 0) {
                return true;
            }
        }
    }
    return false;
}

const db::Skill* TacView::GetCommandSkill(const CharaTask* chara) const {
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        const ActiveCommand& entry = mActiveCommands[i];
        if (entry.mChara == chara && entry.mFlags <= 1) {
            return entry.mSkill;
        }
    }
    return 0;
}

void TacView::NotifySkillStart(CharaTask* chara, const db::Skill* skill) {
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        ActiveCommand& entry = mActiveCommands[i];
        if (entry.mChara == chara && entry.mSkill == skill &&
            (entry.mFlags & ActiveCommand::FLAG_STARTED) != ActiveCommand::FLAG_STARTED) {
            entry.mFlags = 0;
            entry.mFlags |= ActiveCommand::FLAG_STARTED;
        }
    }
}

void TacView::UpdateActiveCommands(const CharaTask* chara) {
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        ActiveCommand& entry = mActiveCommands[i];
        if (chara != 0 && entry.mChara != chara) {
            continue;
        }
        if ((entry.mFlags & ActiveCommand::FLAG_NEW) == ActiveCommand::FLAG_NEW) {
            for (unsigned int j = 0; j < mActiveCommands.size(); j++) {
                ActiveCommand& other = mActiveCommands[j];
                if (other.mChara == entry.mChara && other.mFlags == 0) {
                    other.mSkill = entry.mSkill;
                    entry.mFlags |= ActiveCommand::FLAG_REMOVE;
                    break;
                }
            }
        } else if ((entry.mFlags & ActiveCommand::FLAG_STARTED) == ActiveCommand::FLAG_STARTED) {
            entry.mFlags |= ActiveCommand::FLAG_REMOVE;
        }
    }
    for (ActiveCommand* it = mActiveCommands.begin(); it != mActiveCommands.end();) {
        if ((it->mFlags & ActiveCommand::FLAG_REMOVE) == ActiveCommand::FLAG_REMOVE) {
            mActiveCommands.erase(it);
        } else {
            it++;
        }
    }
    for (ActiveCommand* it = mActiveCommands.begin(); it != mActiveCommands.end(); it++) {
        if (it->mFlags != 0) {
            it->mFlags = 0;
        }
    }
}

void TacView::RemoveActiveCommands(const CharaTask* chara) {
    for (unsigned int i = 0; i < mActiveCommands.size(); i++) {
        ActiveCommand& entry = mActiveCommands[i];
        if (chara != 0 && entry.mChara != chara) {
            continue;
        }
        if (entry.mFlags != 0) {
            entry.mFlags |= ActiveCommand::FLAG_REMOVE;
        }
    }
    for (ActiveCommand* it = mActiveCommands.begin(); it != mActiveCommands.end();) {
        if ((it->mFlags & ActiveCommand::FLAG_REMOVE) == ActiveCommand::FLAG_REMOVE) {
            mActiveCommands.erase(it);
        } else {
            it++;
        }
    }
}

void TacView::SetAreaTarget(SkillEffect* effect) {
    if (effect != 0) {
        const Target& current = mArea.GetTarget();
        if (!current.IsValid() ||
            (current.mType == TacView::Target::TYPE_SKILL_EFFECT && current.mSkillEffect != effect)) {
            if (effect->mOwner->IsEnemy()) {
                PlayTacViewSe(8, 1.0f);
            } else {
                PlayTacViewSe(7, 1.0f);
            }
        }
        mArea.mTarget.mType = TacView::Target::TYPE_SKILL_EFFECT;
        mArea.mTarget.mSkillEffect = effect;
    } else {
        if (mArea.mTarget.IsValid()) {
            PlayTacViewSe(9, 1.0f);
        }
        mArea.mTarget.Clear();
    }
}

atn::Vector3 TacView::Target::GetPosition() const {
    if (mType == TYPE_CHARA) {
        return mChara->GetCapsuleCenter();
    }
    if (mType == TYPE_SKILL_EFFECT) {
        return mSkillEffect->GetPosition();
    }
    return atn::constant::VEC3_ZERO;
}

void TacView::Command::Init() {
    mChara = 0;
    mTarget = 0;
    mCurrentDirection = 1;
    mLastSkillTarget = 0;
    mLastSkill = 0;
    mLastAiTargetTableNo = 0;
    mLastAiTarget.Clear();
    mDirection = -1;
    memset(mSkills, 0, sizeof(mSkills));
    for (int i = 0; i < 4; i++) {
        mKinds[i] = -1;
        mSkillPackNos[i] = -1;
        mCanSelect[i] = true;
        mIconOn[i] = -1;
    }
    mCanStart = 0;
}
