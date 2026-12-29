#include "PickTask.h"

#include "BattleCharaTask.h"
#include "BattleTask.h"
#include "ChaseManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliBox.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/SE.h"

#include <string.h>

PickTask* PickTask::instance_ = 0;

// 0x8075E438, name descriptive: sounds of the changes
static const char* const sPickSe[4] = {
    "SE_UI001_019",
    "SE_UI001_020",
    "SE_UI001_021",
    "SE_UI001_022",
};

inline PickTask::PickTask(atn::Task* parent) : atn::Task(parent) {
    memset(mFlags, 0, sizeof(mFlags));
}

PickTask* PickTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) PickTask(parent);
    }
    return instance_;
}

PickTask::~PickTask() {
    instance_ = 0;
}

bool PickTask::Query() {
    return IsChildTaskAllQueried() != 0;
}

void PickTask::Execute() {
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY) {
        return;
    }
    if (ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
        return;
    }
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player == 0) {
        return;
    }
    int playerIndex = BattleTask::instance_->GetCharaIndex(player);
    if (playerIndex < 0) {
        return;
    }

    bool isPlayerHidden = player->GetHide() == 1;
    memset(mFlags, 0, sizeof(mFlags));

    int charaNum = MIN(BattleTask::instance_->GetCharaNum(), CHARA_MAX);

    int activeCount = 0;
    for (int i = 0; i < charaNum; i++) {
        BattleCharaTask* chara = BattleTask::instance_->GetHate()[i].mChara;
        if (chara != 0 && chara->IsEnemy() && chara->IsActiveChara() && !chara->IsUntargetable() &&
            chara->GetAIData()->mBattleMode > 0 &&
            chara->GetAIData()->mPick.HasState()) {
            float warnRadius = chara->GetAIData()->mPick.mWarnRadius;
            float sightRadius = chara->GetAIData()->mPick.mSightRadius;

            for (int j = 0; j < charaNum; j++) {
                if (i == j) {
                    continue;
                }
                BattleCharaTask* other = BattleTask::instance_->GetHate()[j].mChara;
                if (other != 0 && (other->IsEnemy() || other->IsPlayer()) &&
                    other->IsActiveChara() && !other->IsUntargetable() &&
                    other->GetAIData()->mBattleMode > 0 &&
                    (other->GetAIData()->mPick.HasState() || other->IsPlayer())) {
                    atn::Vector3 diff = other->GetPosition() - chara->GetPosition();
                    float distSq = diff.GetSquareLength();
                    if (distSq > 0.0f) {
                        diff.Normalize();
                    }

                    if (distSq < sightRadius * sightRadius) {
                        if (diff.Dot(chara->GetDirection()) >= 0.5f &&
                            (!other->GetHide() || diff.Dot(other->GetDirection()) > 0.0f)) {
                            if (atn::ColliList::instance_->FindSegmentHitPosition(0,
                                chara->GetColliCapsule()->GetShape().mEnd,
                                                                     other->GetColliCapsule()->GetShape().mEnd,
                                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
                                mFlags[i][j] |= FLAG_SEES;
                            }
                        }
                    }

                    if (distSq < warnRadius * warnRadius) {
                        mFlags[i][j] |= FLAG_IS_NEAR;
                    }
                }
            }
            activeCount++;
        }
    }

    for (int i = 0; i < charaNum; i++) {
        BattleCharaTask* chara = BattleTask::instance_->GetHate()[i].mChara;
        PickData& pick = chara->GetAIData()->mPick;
        if (!chara->IsLiving() || !chara->IsEnemy() || chara->GetAIData()->mBattleMode <= 0) {
            pick.mShownState = PickData::STATE_NONE;
            continue;
        }
        if (chara->GetStatus()->CheckCondition(CharaStatus::COND_SLEEP) ||
            chara->GetStatus()->CheckCondition(CharaStatus::COND_STONE)) {
            pick.mShownState = PickData::STATE_NONE;
            continue;
        }
        if (pick.mState == PickData::STATE_NONE) {
            continue;
        }

        int prevShownState = pick.mShownState;
        int safe = 0;
        int wasSafe = pick.IsSafe();
        pick.mShownState = pick.mState;

        if (pick.mSightRadius > 0.0f) {
            safe = 1;
            for (int j = 0; j < charaNum; j++) {
                if (GetFlags(j, i) != 0) {
                    safe = 0;
                    break;
                }
            }
        }

        if (pick.mSafeAreaId > 0 || pick.mUnsafeAreaId > 0) {
            GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            if (scene != 0) {
                int inSafe = 0;
                int inUnsafe = 0;
                for (unsigned int j = 0; j < scene->GetAiAreaList().size(); j++) {
                    const gs::AiArea& area = scene->GetAiAreaList()[j];
                    if (area.mAreaID == pick.mSafeAreaId || area.mAreaID == pick.mUnsafeAreaId) {
                        const atn::Sphere& sphere = chara->mColliSphere;
                        atn::Box box;
                        box.mMatrix.SetIdentity();
                        box.mMatrix.RotateY(area.mRotationY);
                        box.mMatrix.SetTranslation(area.mPosition + atn::Vector3(0.0f, area.mSize.y, 0.0f));
                        box.mHalfSize = area.mSize;
                        box.mHalfSize.y += 10.0f;
                        if (atn::IsOverlap(sphere, box)) {
                            if (area.mAreaID == pick.mSafeAreaId) {
                                inSafe = 1;
                                break;
                            }
                            inUnsafe = 1;
                        }
                    }
                }
                if (inSafe != 0) {
                    safe = 1;
                } else if (inUnsafe != 0) {
                    safe = 0;
                }
            }
        }

        if (safe == 0 && GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_PICK_ALONE) == 1 &&
            activeCount == 1) {
            if ((player->GetPosition() - chara->GetPosition()).GetSquareLength() < 4900.0f) {
                safe = 1;
            }
        }

        if (safe != 0) {
            pick.mFlags |= PickData::FLAG_SAFE;
        } else {
            pick.mFlags &= ~PickData::FLAG_SAFE;
        }

        if (prevShownState != pick.mShownState) {
            switch (pick.mShownState) {
                case PickData::STATE_NOTICE:
                case PickData::STATE_APPROACH:
                case PickData::STATE_LOOK_AROUND:
                case PickData::STATE_RETURN:
                    if (prevShownState < PickData::STATE_NOTICE || prevShownState > PickData::STATE_RETURN) {
                        atn::SE::Play(sPickSe[0], 1.0f, 0, -1);
                    }
                    break;
                case PickData::STATE_FOUND:
                    if ((pick.mFlags & PickData::FLAG_FOUND_SAFE) != PickData::FLAG_FOUND_SAFE) {
                        atn::SE::Play(sPickSe[1], 1.0f, 0, -1);
                    }
                    break;
            }
        }

        if (pick.mShownState != PickData::STATE_FOUND && pick.mShownState != PickData::STATE_WATCH && wasSafe == 0 &&
            pick.IsSafe()) {
            atn::SE::Play(sPickSe[2], 1.0f, 0, -1);
        }

        atn::Vector3 toPlayer = player->GetPosition() - chara->GetPosition();
        float playerDistSq = toPlayer.GetSquareLength();
        if (playerDistSq > 0.0f) {
            toPlayer.Normalize();
        }

        float nearRadius = 5.0f + (chara->GetCollisionRadius() + player->GetCollisionRadius());
        bool isInactive = pick.IsNotSearching() == 1;
        bool isAlertState = PickData::STATE_APPROACH <= pick.mState && pick.mState <= PickData::STATE_RETURN;
        bool isInvestigating = PickData::STATE_APPROACH <= pick.mState && pick.mState <= PickData::STATE_LOOK_AROUND;
        bool inNear = playerDistSq < nearRadius * nearRadius;
        bool inDetect = playerDistSq < pick.mDetectRadius * pick.mDetectRadius;
        int seesPlayer = GetFlags(i, playerIndex) & FLAG_SEES;
        int spottedByAlly = 0;
        int spottedPlayer = 0;

        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            (player->GetCtrlModeSub() == CharaTask::CTRL_SUB_DASH_ATTACK ||
             player->GetCtrlModeSub() == CharaTask::CTRL_SUB_JUMP_ATTACK)) {
            isPlayerHidden = true;
            seesPlayer = 0;
            inNear = false;
            inDetect = false;
        }

        if (!isInactive) {
            chara->SetShowHateLine(0);
            if (player->GetAttractHate() && seesPlayer != 0) {
                spottedPlayer = 1;
            } else if (!isInvestigating) {
                for (int j = 0; j < charaNum; j++) {
                    BattleCharaTask* ally = BattleTask::instance_->GetHate()[j].mChara;
                    int allyState = ally->GetAIData()->mPick.mState;
                    if (chara == ally || !ally->IsLiving() || ally->IsUntargetable() || !ally->IsSameSide(chara, 1) ||
                        ally->GetAIData()->mBattleMode <= 0) {
                        continue;
                    }
                    if (pick.mSightRadius > 0.0f) {
                        if (!ally->GetAIData()->mPick.HasState()) {
                            continue;
                        }
                        if (allyState == PickData::STATE_WATCH || allyState == PickData::STATE_NOTICE) {
                            continue;
                        }
                        if (allyState == PickData::STATE_FOUND && GetFlags(i, j) != 0) {
                            spottedByAlly = 1;
                            break;
                        }
                        if (!isAlertState && PickData::STATE_APPROACH <= allyState &&
                            allyState <= PickData::STATE_LOOK_AROUND &&
                            (GetFlags(i, j) & FLAG_SEES) == FLAG_SEES) {
                            spottedByAlly = 1;
                            break;
                        }
                    } else {
                        if (ally->GetAIData()->mPick.HasState() && allyState == PickData::STATE_FOUND &&
                            !isAlertState && (GetFlags(i, j) & FLAG_IS_NEAR) == FLAG_IS_NEAR) {
                            spottedByAlly = 1;
                            break;
                        }
                    }
                }
            }
        }

        if ((inDetect && !isPlayerHidden) || inNear) {
            spottedPlayer = 1;
        }

        switch (pick.mState) {
            case PickData::STATE_WATCH:
                if (seesPlayer != 0 || spottedByAlly != 0) {
                    pick.SetState(chara, PickData::STATE_NOTICE);
                }
                break;
            case PickData::STATE_NOTICE:
                if (spottedByAlly != 0) {
                    pick.SetState(chara, PickData::STATE_APPROACH);
                } else if (seesPlayer == 0) {
                    pick.SetState(chara, PickData::STATE_WATCH);
                } else if (seesPlayer != 0) {
                    // Inferred: this test is always true here and leaves no instructions. But the compiler then joins
                    // the two tests and does not optimise the loop around them, as in the game.
                    pick.mSightFrame++;
                    if (pick.mSightFrame > 150) {
                        spottedPlayer = 1;
                    }
                }
                break;
            case PickData::STATE_APPROACH:
                if (seesPlayer != 0) {
                    spottedPlayer = 1;
                } else if (chara->mPointMove.IsStopped() != 0) {
                    pick.SetState(chara, PickData::STATE_LOOK_AROUND);
                } else {
                    if (seesPlayer != 0) {
                        pick.mSightFrame++;
                    } else if (pick.mSightFrame > 0) {
                        int sightFrame = pick.mSightFrame - 3;
                        pick.mSightFrame = sightFrame > 0 ? sightFrame : 0;
                    }
                    if (pick.mSightFrame > 150) {
                        spottedPlayer = 1;
                    }
                }
                break;
            case PickData::STATE_LOOK_AROUND:
                if (seesPlayer != 0) {
                    spottedPlayer = 1;
                } else if (chara->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM) {
                    pick.SetState(chara, PickData::STATE_RETURN);
                }
                break;
            case PickData::STATE_RETURN:
                if (spottedByAlly != 0) {
                    pick.SetState(chara, PickData::STATE_APPROACH);
                } else if (seesPlayer != 0) {
                    spottedPlayer = 1;
                } else if (chara->mPointMove.IsStopped() != 0) {
                    pick.SetState(chara, PickData::STATE_WATCH);
                }
                break;
            case PickData::STATE_FOUND:
                pick.mFoundFrame++;
                break;
        }

        if (pick.mState != PickData::STATE_FOUND && spottedPlayer != 0) {
            pick.CountUp(chara, inNear);
        }
    }
}
