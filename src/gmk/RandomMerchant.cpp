#include "gmk/RandomMerchant.h"
#include "BattleTask.h"
#include "GameTask.h"
#include "GameUI.h"
#include "Inventory.h"
#include "MarketTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "RandomMerchantChara.h"
#include "atn/Csv.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Database.h"
#include "db/RandomItemTable.h"

#include <extras.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

namespace gmk {

RandomMerchant* RandomMerchant::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        char buf[256];
        sprintf(buf, "gm060_%03d.gmk", id % 1000);
        if (!atn::FileExist(buf)) {
            id = (id / 1000) * 1000;
        }
        return new (MEMORY_TAG_12, "", "", 0) RandomMerchant(parent, id, no);
    }
    return 0;
}

RandomMerchant::RandomMerchant(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no), mModel(8, 32), mEfp(), mMerchantState(MERCHANT_NONE), mIsLoadRequested(0),
      mCharaIndex(0),
      mCharaNum(0), mItem(0), mItemNum(0), mPrice(0), mAppearPosNum(0), mAppearTimer(0), mAppearBrank(0),
      mFirstAppearTime(0), mTimeLimitTimer(0), mTimeLimit(0), mAppearLengthMax(0.0f), mAppearLengthMin(0.0f),
      mIsInTime(0), mMessage(), mSound() {
    mHelpAction = GameUI::IconInfo::ICON_TALK;
    mHelpGimmickAction = GameUI::IconInfo::ICON_SUB_TALK;
}

RandomMerchant::~RandomMerchant() {
    mSound.Stop(0, 0);
}

bool RandomMerchant::Query() {
    if (CheckCommonState() == 0 && IsChildTaskAllQueried()) {
        if (mIsLoadRequested == 0) {
            for (int i = 0; i < mCharaNum; i++) {
                CharaSet& data = mCharaSet[i];
                data.mChara = RandomMerchantChara::SetTask(this, data.mCharaFile.c_str());
                data.mMotionNo = MOTION_ID::CH_EV01;
                for (int j = 0; j < 3; j++) {
                    data.mChara->GetModel()->LoadMotion(data.mMotionNo + j, data.mMotionFile[j].c_str());
                }
                if (data.mGimmickId / 1000 == 10) {
                    data.mGimmick = GimmickCommon::SetTask(this, data.mGimmickId, i);
                    data.mGimmick->SetTaskPause(1);
                }
            }
            mIsLoadRequested = 1;
        } else {
            bool ready = true;
            for (int i = 0; i < mCharaNum; i++) {
                CharaSet& data = mCharaSet[i];
                if (data.mChara->GetModel()->IsLoading()) {
                    ready = false;
                    break;
                }
                if (data.mGimmick != 0 && !data.mGimmick->IsQueriedTask()) {
                    ready = false;
                    break;
                }
            }
            if (ready) {
                mMerchantState = MERCHANT_HIDDEN;
                for (int i = 0; i < mCharaNum; i++) {
                    CharaSet& data = mCharaSet[i];
                    atn::Vector3 scale(1.0f, 1.0f, 1.0f);
                    data.mChara->mScale = scale;
                    data.mChara->SetTaskPause(0);
                    data.mChara->Deactivate();
                    if (data.mGimmick != 0) {
                        data.mGimmick->SetTaskPause(0);
                        data.mGimmick->FreezeTask();
                    }
                }
                return true;
            }
        }
    }
    return false;
}

void RandomMerchant::Start() {
    mState = 1;
    mAppearTimer = mFirstAppearTime;
}

inline void RandomMerchant::SetItem(int itemId, int num, int price) {
    mItem = itemId;
    mItemNum = num;
    mPrice = price;
}

void RandomMerchant::Execute() {
    if (mMerchantState >= MERCHANT_WAIT) {
        if (mCharaSet[mCharaIndex].mGimmick != 0) {
            atn::Vector3 offset(0.0f, 0.0f, -3.0f);
            offset.Transform(atn::EulerMatrix(mRotation));
            mCharaSet[mCharaIndex].mGimmick->SetPosition(mCharaSet[mCharaIndex].mChara->GetPosition() + offset);
            mCharaSet[mCharaIndex].mGimmick->SetRotation(mCharaSet[mCharaIndex].mChara->GetRotation());
        }
    }

    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY) {
        return;
    }
    if (player == 0 || player->IsControlLocked()) {
        return;
    }
    if (mState == 0) {
        return;
    }

    if (mMerchantState == MERCHANT_HIDDEN) {
        for (int i = 0; i < mCharaNum; i++) {
            if (mCharaSet[i].mChara != 0 && !mCharaSet[i].mChara->IsFreezeTask()) {
                mCharaSet[i].mChara->Deactivate();
            }
            if (mCharaSet[i].mGimmick != 0 && !mCharaSet[i].mGimmick->IsFreezeTask()) {
                mCharaSet[i].mGimmick->FreezeTask();
            }
        }
        if (mAppearTimer <= 0) {
            const MerchantItemTable* table = GetMerchantItemTable(GameTask::instance_->GetChapterNo());
            if (table != 0) {
                int itemId;
                int num;
                int price;
                if (DrawMerchantItem(table, &itemId, &num, &price) && itemId > 0) {
                    SetItem(itemId, num, price);
                    if (MarketTask::instance_ != 0 && MarketTask::instance_->IsMarketItem(itemId)) {
                        mPrice = 0.2f * (mItemNum * MarketTask::instance_->GetPrice(mItem));
                    } else {
                        const db::Item* item = db::GetItem(itemId);
                        if (item != 0) {
                            mPrice = 0.2f * (item->mPrice * mItemNum);
                        }
                    }
                }
            } else {
                mAppearTimer = 300;
                return;
            }

            mCharaIndex = rand() % mCharaNum;
            atn::static_vector<int, 16> candidates;
            atn::Vector3 playerPos = player->GetPosition();
            for (int i = 0; i < mAppearPosNum; i++) {
                float distSq = (mAppearPos[i].mPos - playerPos).GetSquareLength();
                if (mAppearLengthMin * mAppearLengthMin < distSq && distSq < mAppearLengthMax * mAppearLengthMax) {
                    candidates.push_back(i);
                }
            }
            if (candidates.size() == 0) {
                mAppearTimer = rand() % (mAppearBrank + 1);
                mTimeLimitTimer = mTimeLimit;
                return;
            }

            int posIdx = candidates[rand() % candidates.size()];
            mPosition = mAppearPos[posIdx].mPos;
            mRotation = mAppearPos[posIdx].mRot;
            mDirection.Set(0.0f, 0.0f, 1.0f);
            mDirection.Transform(atn::RotMatrixY(mRotation.y));

            CharaSet& data = mCharaSet[mCharaIndex];
            RandomMerchantChara* chara = data.mChara;
            chara->SetPosition(mPosition);
            chara->SetRotation(mRotation);
            chara->GetModel()->SetActiveSetNum(1);
            chara->GetModel()->SetMotion(0, data.mMotionNo, 0.0f, 1, 0, 0.1f, 1);
            chara->GetModel()->SetMotionSpeed(0, 1.0f);
            chara->Activate();

            if (data.mGimmick != 0) {
                data.mGimmick->MeltTask();
                atn::Vector3 offset(0.0f, 0.0f, -3.0f);
                offset.Transform(atn::EulerMatrix(mRotation));
                data.mGimmick->SetPosition(chara->GetPosition() + offset);
                data.mGimmick->SetRotation(chara->GetRotation());
            }

            mTimeLimitTimer = mTimeLimit;
            wchar_t textBuf[256];
            wchar_t itemName[256] = {};
            const db::Item* item = db::GetItem(mItem);
            if (item != 0) {
                wcscpy(itemName, item->mName);
            } else {
                char err[256];
                sprintf(err, "cannot found item %d!", mItem);
                atn::ErrorMessage::instance_->AddError(err);
            }

            const GameMessage* msg = GameTask::instance_->GetCurrentScene()->GetMessage(
                mCharaSet[mCharaIndex].mMessageNo);
            wchar_t numBuf[64] = {};
            wchar_t priceBuf[64] = {};
            itow(mItemNum, numBuf, 10);
            itow(mPrice, priceBuf, 10);
            atn::FormatStrings(textBuf, msg->mText, 3, itemName, numBuf, priceBuf);
            mMessage.mText = textBuf;
            mMessage.mTime = msg->mTime;
            mMessage.mWaitFrame = msg->mWaitFrame;
            mMessage.mId = msg->mId;
            mMessage.mCharaId = msg->mCharaId;
            GameUI::instance_->OpenMessage(&mMessage, mMessage.mTime, 7.5f);

            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_MERCHANT);
            }
            mState = 1;
            mMerchantState = MERCHANT_WAIT;
        } else {
            mAppearTimer--;
        }
    } else if (mMerchantState == MERCHANT_WAIT) {
        RandomMerchantChara* chara = mCharaSet[mCharaIndex].mChara;
        chara->GetModel()->SetActiveSetNum(1);
        chara->GetModel()->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo, 0.0f, 1, 0, 0.1f, 1);
        chara->GetModel()->SetMotionSpeed(0, 1.0f);
        atn::Model* model = chara->GetModel();
        if (mTimeLimitTimer >= 0) {
            mTimeLimitTimer--;
            if (mTimeLimit - mTimeLimitTimer > (mTimeLimit * 2) / 3) {
                if (mSound.GetCore() != 0) {
                    mSound.Stop(150, 0);
                }
            }
        } else {
            model->SetActiveSetNum(1);
            model->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo + 2, 0.0f, 1, 0, 0.1f, 1);
            chara->GetModel()->SetMotionSpeed(0, 1.0f);
        }
    } else if (mMerchantState == MERCHANT_TALK) {
        RandomMerchantChara* chara = mCharaSet[mCharaIndex].mChara;
        chara->GetModel()->SetActiveSetNum(1);
        chara->GetModel()->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo + 1, 0.0f, 1, 0, 0.1f, 1);
        chara->GetModel()->SetMotionSpeed(0, 1.0f);
        if (mState == 1) {
            mMerchantState = MERCHANT_WAIT;
        }
    } else if (mMerchantState == MERCHANT_TIME_OVER) {
        RandomMerchantChara* chara = mCharaSet[mCharaIndex].mChara;
        chara->GetModel()->SetActiveSetNum(1);
        chara->GetModel()->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo + 2, 0.0f, 1, 0, 0.1f, 1);
        chara->GetModel()->SetMotionSpeed(0, 1.0f);
    }

    if ((mMerchantState == MERCHANT_WAIT && mTimeLimitTimer < 0) || mMerchantState >= MERCHANT_TALK) {
        atn::Vector3 playerPos = player->GetPosition();
        if ((mPosition - playerPos).GetSquareLength() >= mAppearLengthMax * mAppearLengthMax) {
            mMerchantState = MERCHANT_HIDDEN;
        }
    }
}

void RandomMerchant::Draw() {
}

bool RandomMerchant::IsLoadingResource() {
    return false;
}

void RandomMerchant::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    int charaCount = 0;
    int posCount = 0;
    do {
        char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "CHARA_SET") == 0) {
            if (charaCount >= 16) {
                continue;
            }
            CharaSet& data = mCharaSet[charaCount];
            data.mCharaFile = csv.GetNextCell();
            data.mGimmickId = atoi(csv.GetNextCell());
            for (int i = 0; i < 3; i++) {
                token = csv.GetNextCell();
                if (token[0] != 0) {
                    data.mMotionFile[i] = token;
                }
            }
            data.mMessageNo = atoi(csv.GetNextCell());
            data.mTalkFlag = atoi(csv.GetNextCell());
            data.mTimeOverFlag = atoi(csv.GetNextCell());
            charaCount++;
        } else if (strcmp(token, "APPEAR_POS") == 0) {
            // BUG: posCount is meant, more than 16 lines run over mAppearPos.
            if (charaCount >= 16) {
                continue;
            }
            float x = atn::atof(csv.GetNextCell());
            float y = atn::atof(csv.GetNextCell());
            float z = atn::atof(csv.GetNextCell());
            mAppearPos[posCount].mPos.Set(x, y, z);
            float rx = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            float ry = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            float rz = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
            mAppearPos[posCount].mRot.Set(rx, ry, rz);
            posCount++;
        } else if (strcmp(token, "APPEAR_BRANK") == 0) {
            mAppearBrank = atn::atoi(csv.GetNextCell()) * 30;
        } else if (strcmp(token, "TIME_LIMIT") == 0) {
            mTimeLimit = atn::atoi(csv.GetNextCell()) * 30;
        } else if (strcmp(token, "APPEAR_LENGTH") == 0) {
            mAppearLengthMin = atn::atof(csv.GetNextCell());
            mAppearLengthMax = atn::atof(csv.GetNextCell());
        } else if (strcmp(token, "FIRST_APPEAR_TIME") == 0) {
            mFirstAppearTime = atn::atoi(csv.GetNextCell()) * 30;
        }
    } while (csv.NextLine());

    mCharaNum = charaCount;
    mAppearPosNum = posCount;
    mAppearTimer = mFirstAppearTime;
    if (mAppearBrank > 300) {
        mAppearTimer = mFirstAppearTime;
    }
    mTimeLimitTimer = mTimeLimit;
}

int RandomMerchant::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 0:
    case 1:
        mMerchantState = MERCHANT_HIDDEN;
        break;
    case 2:
        if (mState == 1 && mMerchantState == MERCHANT_TALK) {
            Inventory::instance_->SubMoney(mPrice);
            Inventory::instance_->AddItem(mItem, mItemNum, 0, 0, 0, 1, 1);
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_ITEM, 0, mItem, mItemNum);
            }
            GameUI::instance_->StartItemGet(mItem, mItemNum, 1);
            atn::SE::Play("SE_UICOM_008", 1.0f, 0, -1);
        }
        break;
    }
    mState = param->mState;
    return mState;
}

void RandomMerchant::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

bool RandomMerchant::IsActive() {
    bool result = false;
    if (MERCHANT_WAIT <= mMerchantState && mMerchantState <= MERCHANT_TIME_OVER) {
        result = true;
    }
    return result;
}

bool RandomMerchant::CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled) {
    if (IsActive() && isDisabled == 0) {
        atn::Vector3 diff = mPosition - position;
        float distSq = diff.GetSquareLength();
        if (distSq > 0.0f) {
            diff.Normalize();
        }
        if (distSq < 324.0f) {
            return direction.Dot(diff) >= 0.5f;
        }
    }
    return false;
}

void RandomMerchant::Operate(CharaTask* chara) {
    if (mState == 1) {
        if (mMerchantState == MERCHANT_WAIT) {
            if (mTimeLimitTimer >= 0) {
                RandomMerchantChara* merchant = mCharaSet[mCharaIndex].mChara;
                merchant->GetModel()->SetActiveSetNum(1);
                merchant->GetModel()->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo + 1, 0.0f, 0, 0, 0.1f, 1);
                merchant->GetModel()->SetMotionSpeed(0, 1.0f);
                if (GameTask::instance_ != 0) {
                    GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTalkFlag, 1, 0);
                }
                if (mSound.GetCore() != 0) {
                    mSound.Stop(15, 0);
                }
                mIsInTime = 1;
                mMerchantState = MERCHANT_TALK;
            } else {
                RandomMerchantChara* merchant = mCharaSet[mCharaIndex].mChara;
                merchant->GetModel()->SetActiveSetNum(1);
                merchant->GetModel()->SetMotion(0, mCharaSet[mCharaIndex].mMotionNo + 2, 0.0f, 0, 0, 0.1f, 1);
                merchant->GetModel()->SetMotionSpeed(0, 1.0f);
                if (GameTask::instance_ != 0) {
                    GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTimeOverFlag, 1, 0);
                }
                if (mSound.GetCore() != 0) {
                    mSound.Stop(15, 0);
                }
                mIsInTime = 0;
                mMerchantState = MERCHANT_TIME_OVER;
            }
        } else if (mMerchantState == MERCHANT_TALK) {
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTalkFlag, 1, 0);
            }
        } else if (mMerchantState == MERCHANT_TIME_OVER) {
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTimeOverFlag, 1, 0);
            }
        }
    } else {
        if (mMerchantState == MERCHANT_TALK) {
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTalkFlag, 1, 0);
            }
        } else if (mMerchantState == MERCHANT_TIME_OVER) {
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlag(mCharaSet[mCharaIndex].mTimeOverFlag, 1, 0);
            }
        }
    }
}

int RandomMerchant::GetInfo(int kind) {
    if (kind == 0) {
        return mItem;
    }
    if (kind == 1) {
        return mPrice;
    }
    return 0;
}

}  // namespace gmk
