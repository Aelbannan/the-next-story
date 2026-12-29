#include "gmk/RandomItem.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "PopupTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/Item.h"
#include "db/MapTable.h"
#include "db/RandomItemTable.h"
#include "db/TreasureBoxParam.h"
#include "gmk/Visibility.h"

namespace gmk {

static const char* const SE_NAMES[] = {"SE_UICOM_011", "SE_UICOM_008"};

RandomItem* RandomItem::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) RandomItem(parent, id, no);
    }
    return 0;
}

RandomItem::RandomItem(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mPrevCameraMode(0),
      mItemState(ITEM_STATE_NONE),
      mItemRadius(10.0f),
      mMessageNo(0),
      mDrawDebug(0),
      mArea(0),
      mAppearTimer(0),
      mVisibleTimer(0),
      mTakeTimer(0),
      mItemPosition(0.0f, 0.0f, 0.0f),
      mTakenNum(0),
      mTakenNumMax(5),
      mHasItem(0),
      mGiveItem(0) {
    mState = 0;
    mItemSlot.Create(this);
}

RandomItem::~RandomItem() {}

bool RandomItem::Query() {
    return CheckCommonState() == 0;
}

void RandomItem::Start() {
    mState = 1;
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (scene == 0) {
        return;
    }
    int num = scene->mMovePointNum;
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        ItemArea& area = mAreas[i];
        for (int no = 1; no <= num; no++) {
            const gs::MovePoint& point = scene->mMovePointList[no - 1];
            atn::Sphere sphere;
            sphere.mCenter = point.mPosition;
            sphere.mRadius = 0.5f * point.mRadius;
            for (unsigned int j = 0; j < area.mBoxes.size(); j++) {
                const LocBox& box = area.mBoxes[j];
                atn::Box colliBox;
                colliBox.mMatrix.SetIdentity();
                colliBox.mMatrix.RotateY(box.mRotation);
                colliBox.mMatrix.SetTranslation(box.mPosition + atn::Vector3(0.0f, box.mHalfSize.y, 0.0f));
                colliBox.mHalfSize = box.mHalfSize;
                if (atn::IsOverlap(sphere, colliBox)) {
                    area.mMovePoints.push_back(&point);
                    break;
                }
            }
        }
    }
}

void RandomItem::Execute() {
    if (mState == 0) {
        mPrevCameraMode = 0;
        if (mItemState != ITEM_STATE_NONE) {
            SetState(ITEM_STATE_NONE);
        }
        return;
    }
    FindPlayerArea();
    UpdateItem();
}

void RandomItem::Draw() {
    if (mDrawDebug == 0) {
        return;
    }
    if (mItemState == ITEM_STATE_UNSEEN || mItemState == ITEM_STATE_FOUND) {
        atn::DrawHelper::instance_->DrawLineSphere(mItemPosition, 3.0f, 0.0f, 0xFFFFFF00);
    }
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        ItemArea& area = mAreas[i];
        unsigned int color = 0xFFFFAA00;
        if (&area != mArea) {
            color = 0x66FFAA00;
        }
        for (unsigned int j = 0; j < area.mBoxes.size(); j++) {
            LocBox& box = area.mBoxes[j];
            atn::Matrix3x4 matrix;
            matrix.SetIdentity();
            matrix.RotateY(box.mRotation);
            matrix.SetTranslation(box.mPosition + atn::Vector3(0.0f, box.mHalfSize.y, 0.0f));
            atn::DrawHelper::instance_->DrawBox(atn::constant::VEC3_ZERO, box.mHalfSize, 0.0f, color, &matrix);
        }
    }
}

bool RandomItem::IsLoadingResource() {
    if (mEfp.IsLoading() || mEfpItem.IsLoading() || mEfpGet.IsLoading()) {
        return true;
    }
    return mItemSlot.IsLoading() != 0;
}

void RandomItem::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "EFP") == 0) {
            mEfp.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_ITEM") == 0) {
            mEfpItem.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "EFP_GET") == 0) {
            mEfpGet.LoadRequest(csv.GetNextCell());
        } else if (strcmp(token, "DROP") == 0) {
            mItemRadius = atn::atof(csv.GetNextCell());
            mMessageNo = atoi(csv.GetNextCell());
        } else if (strcmp(token, "ITEM") == 0) {
            ItemArea area;
            area.mNo = atoi(csv.GetNextCell());
            area.mTableType = atoi(csv.GetNextCell());
            area.mAppearDistance = atn::atof(csv.GetNextCell());
            area.mAppearTime = atoi(csv.GetNextCell());
            area.mAppearTimeRand = atoi(csv.GetNextCell());
            area.mVisibleTime = atoi(csv.GetNextCell());
            area.mTakeTime = atoi(csv.GetNextCell());
            area.mTakeTimeSub = atoi(csv.GetNextCell());
            mAreas.push_back(area);
        } else if (strcmp(token, "LOC") == 0) {
            int no = atoi(csv.GetNextCell());
            for (unsigned int i = 0; i < mAreas.size(); i++) {
                ItemArea& area = mAreas[i];
                if (no == area.mNo) {
                    LocBox box;
                    box.mPosition.x = atn::atof(csv.GetNextCell());
                    box.mPosition.y = atn::atof(csv.GetNextCell());
                    box.mPosition.z = atn::atof(csv.GetNextCell());
                    box.mRotation = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
                    box.mHalfSize.x = atn::atof(csv.GetNextCell());
                    box.mHalfSize.y = atn::atof(csv.GetNextCell());
                    box.mHalfSize.z = atn::atof(csv.GetNextCell());
                    area.mBoxes.push_back(box);
                    break;
                }
            }
        }
    } while (csv.NextLine());
}

int RandomItem::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    mState = param->mState;
    return mState;
}

void RandomItem::SetGimmickState(int state) {
    ScriptParam param(state);
    ScriptTrigger(&param);
}

void RandomItem::FindPlayerArea() {
    if (PlayerManager::instance_ == 0 || PlayerManager::instance_->GetCharaTop() == 0) {
        return;
    }
    if (mState == 0 || (mItemState == ITEM_STATE_UNSEEN && mHasItem != 0) || mItemState == ITEM_STATE_FOUND) {
        return;
    }
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere sphere;
    sphere = player->mColliSphere;
    ItemArea* prevArea = mArea;
    mArea = 0;
    for (unsigned int i = 0; i < mAreas.size(); i++) {
        ItemArea& area = mAreas[i];
        for (unsigned int j = 0; j < area.mBoxes.size(); j++) {
            const LocBox& box = area.mBoxes[j];
            atn::Box colliBox;
            colliBox.mMatrix.SetIdentity();
            colliBox.mMatrix.RotateY(box.mRotation);
            colliBox.mMatrix.SetTranslation(box.mPosition + atn::Vector3(0.0f, box.mHalfSize.y, 0.0f));
            colliBox.mHalfSize = box.mHalfSize;
            if (atn::IsOverlap(sphere, colliBox)) {
                mArea = &area;
                break;
            }
        }
        if (mArea != 0) {
            break;
        }
    }
    if (prevArea == mArea) {
        return;
    }
    if (mArea != 0) {
        if (mItemState != ITEM_STATE_OVER) {
            SetState(ITEM_STATE_WAIT);
        }
    } else if (mItemState != ITEM_STATE_NONE) {
        SetState(ITEM_STATE_NONE);
    }
}

void RandomItem::UpdateItem() {
    if (mArea == 0 || mState == 0) {
        if (mItemState != ITEM_STATE_NONE) {
            SetState(ITEM_STATE_NONE);
        }
        return;
    }
    GameCamera& camera = GameTask::instance_->GetCamera();
    if (!camera.IsLookMode()) {
        camera.mTurnOnly = 0;
        camera.mIsTurning = 0;
    }
    switch (mItemState) {
    case ITEM_STATE_WAIT:
        mAppearTimer--;
        if (mAppearTimer <= 0) {
            SetState(ITEM_STATE_UNSEEN);
        }
        break;
    case ITEM_STATE_UNSEEN:
        if (mHasItem == 0) {
            SetState(ITEM_STATE_UNSEEN);
            break;
        }
        if (camera.IsLookMode()) {
            atn::Segment line;
            line.mStart = camera.GetCamera().GetPosition();
            line.mEnd = camera.GetCamera().GetTarget();
            line.mEnd -= line.mStart;
            line.mEnd.Normalize();
            line.mEnd *= 800.0f;
            line.mEnd += line.mStart;
            atn::Sphere target;
            target.mCenter = mItemPosition;
            target.mRadius = mItemRadius;
            atn::Sphere sphere = target;
            float distance = sphere.mCenter.GetDistance(camera.GetCamera().GetPosition());
            atn::Vector3 corner0(-target.mRadius, -target.mRadius, 0.0f);
            atn::Vector3 corner1(target.mRadius, target.mRadius, 0.0f);
            atn::Matrix3x4 matrix = atn::GetRotationMatrix(camera.GetCamera().mInverseViewMtx);
            corner0.Transform(matrix);
            corner1.Transform(matrix);
            atn::Vector3 screen0 = target.mCenter + corner0;
            screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
            atn::Vector3 screen1 = target.mCenter + corner1;
            screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
            atn::Vector2 center(0.5f * (screen0.x + screen1.x), 0.5f * (screen0.y + screen1.y));
            atn::Vector2 size(0.5f * atn::Abs(screen0.x - screen1.x), 0.5f * atn::Abs(screen0.y - screen1.y));
            size.x += 12.0f;
            size.y += 12.0f;
            bool isFound = false;
            if (atn::IsOverlap(line, sphere) && IsVisible(line.mStart, sphere.mCenter, sphere.mRadius)) {
                isFound = true;
                GameUI::instance_->StartAspectEvent(target.mCenter + corner0, target.mCenter + corner1);
                GameUI::Order()->OpenMessage(
                    GameTask::instance_->GetCurrentScene()->GetMessage(mMessageNo + rand() % 4), 0, 0.0f);
                atn::SE::Play(SE_NAMES[0], 1.0f, 0, -1);
                camera.TurnOnlyTo(mItemPosition);
                SetState(ITEM_STATE_FOUND);
            }
            if (!isFound && distance < 800.0f && IsVisible(line.mStart, sphere.mCenter, sphere.mRadius)) {
                atn::Vector3 screen(center.x, center.y, screen0.z);
                GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
            }
        }
        mVisibleTimer--;
        if (mVisibleTimer <= 0) {
            SetState(ITEM_STATE_OVER);
        }
        break;
    case ITEM_STATE_FOUND:
        if (PlayerManager::instance_ != 0 && GameTask::instance_ != 0 && Inventory::instance_ != 0 &&
            BattleTask::instance_ != 0) {
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if ((mItemPosition - player->GetPosition()).GetSquareLength() < 7.5f * 7.5f) {
                mHasItem = 0;
                mTakenNum++;
                atn::Vector3 position = mItemPosition + atn::Vector3(0.0f, 13.0f, 0.0f);
                atn::eff::nbEffGroup(this, 1);
                atn::EffectManager::instance_->PlayEfp(mEfpGet, mItemPosition, atn::constant::VEC3_ZERO, 1.0f);
                if (PopupTask::instance_ != 0) {
                    PopupTask::PopupText param;
                    param.mType = PopupTask::TYPE_COUNT;
                    param.mCombo = PopupTask::instance_->TakeComboLayout(player, mTakenNum);
                    if (mTakenNum >= mTakenNumMax) {
                        param.mComboNum = 100;
                    }
                    param.mEndFrame = param.mCombo->mTask->GetLastFrame();
                    param.mPosition = position;
                    // BUG: replaces the number from above, for which PopupTask would show "MAX".
                    param.mComboNum = mTakenNum;
                    PopupTask::instance_->PushPopup(param);
                }
                const RandomItemTable* table = GetRandomItemTable(GameTask::instance_->GetChapterNo(),
                                                                  mArea->mTableType);
                char name[16];
                memset(name, 0, sizeof(name));
                int treasure;
                int itemId;
                int num;
                if (table != 0 && DrawRandomItem(table, &treasure, name, mTakenNum - 1) && treasure > 0 &&
                    GetTreasureBoxItem(&itemId, &num, treasure, 1)) {
                    int isRandom = ItemSlot::IsRandomItemId(itemId);
                    if (Inventory::instance_ != 0) {
                        int mapType = -1;
                        int mapNo = -1;
                        int subNo = -1;
                        if (db::GetMapIdFromName(name, mapType, mapNo, subNo)) {
                            Inventory::instance_->SetMap(1, mapType, mapNo, subNo);
                        }
                        Inventory::instance_->CheckRandomDropItem(itemId, num, 0);
                        Inventory::instance_->SetMap(0, -1, -1, -1);
                    }
                    const db::Item* item = db::GetItem(itemId);
                    if (item != 0) {
                        int showName = 0;
                        int rate = Inventory::instance_->GetWeaponRate(itemId);
                        if (rate > rand() % 100) {
                            showName = 1;
                        }
                        mItemSlot.SetItem(position, 25, 25, item, num, showName, 0);
                        if (mItemSlot.HasItem() && isRandom) {
                            mItemSlot.StartSlot();
                        }
                        mGiveItem = 1;
                    }
                }
                if (mTakenNum < mTakenNumMax) {
                    SetState(ITEM_STATE_UNSEEN);
                } else {
                    SetState(ITEM_STATE_OVER);
                }
            }
        }
        mTakeTimer--;
        if (mTakeTimer <= 0) {
            SetState(ITEM_STATE_OVER);
        }
        break;
    }
    if (mItemSlot.IsRollingOrPop() || mItemSlot.IsStopped()) {
        mItemSlot.Update();
    }
    if (mGiveItem != 0 && !mItemSlot.IsRollingOrPop()) {
        mItemSlot.GiveItem();
        if (GameUI::instance_ != 0) {
            GameUI::Order()->StartItemGet(mItemSlot.GetItemId(), mItemSlot.mNum, mItemSlot.mShowName);
        }
        mGiveItem = 0;
        atn::SoundHandle sound = atn::SE::Play(SE_NAMES[1], 1.0f, 0, -1);
        float pitch = 1.0f;
        for (int i = mTakenNum - 1; i > 0; i--) {
            pitch *= 1.122462f;  // two semitones
        }
        sound.SetPitch(MIN(pitch, 2.0f), 0);
    }
    mPrevCameraMode = camera.GetMode();
}

void RandomItem::SetState(int state) {
    switch (state) {
    case ITEM_STATE_NONE:
        mItemState = state;
        mHasItem = 0;
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        break;
    case ITEM_STATE_WAIT:
        mItemState = state;
        mAppearTimer = mArea->mAppearTime;
        if (mArea->mAppearTimeRand > 0) {
            mAppearTimer += rand() % mArea->mAppearTimeRand;
        }
        mTakenNum = 0;
        mHasItem = 0;
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        break;
    case ITEM_STATE_UNSEEN:
        mItemState = state;
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        if (ChoosePoint()) {
            mHasItem = 1;
            mVisibleTimer = mArea->mVisibleTime;
            if (atn::EffectManager::instance_ != 0) {
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mEfp, mItemPosition, atn::constant::VEC3_ZERO, 1.0f);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        }
        break;
    case ITEM_STATE_FOUND:
        mItemState = state;
        mTakeTimer = mArea->mTakeTime - mArea->mTakeTimeSub * mTakenNum;
        mHasItem = 1;
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mEfpItem, mItemPosition, atn::constant::VEC3_ZERO, 1.0f);
            atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        }
        break;
    case ITEM_STATE_OVER:
        mItemState = state;
        mHasItem = 0;
        if (atn::EffectManager::instance_ != 0) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        break;
    }
}

int RandomItem::ChoosePoint() {
    mItemPosition.Set(0.0f, 0.0f, 0.0f);
    if (mArea == 0 || PlayerManager::instance_ == 0 || GameTask::instance_ == 0) {
        return 0;
    }
    const RandomItemTable* table = GetRandomItemTable(GameTask::instance_->GetChapterNo(), mArea->mTableType);
    if (table == 0) {
        return 0;
    }
    int treasure;
    if (!DrawRandomItem(table, &treasure, 0, 0)) {
        return 0;
    }
    if (treasure <= 0) {
        return 0;
    }
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::static_vector<const gs::MovePoint*, 512> points;
    for (unsigned int i = 0; i < mArea->mMovePoints.size(); i++) {
        const gs::MovePoint* point = mArea->mMovePoints[i];
        float squareDistance = (point->mPosition - player->GetPosition()).GetSquareLength();
        float range = mArea->mAppearDistance;
        if ((0.5f * range) * (0.5f * range) < squareDistance && squareDistance < range * range) {
            if (IsVisible(player->GetPosition() + atn::Vector3(0.0f, 3.0f, 0.0f), point->mPosition,
                          0.5f * point->mRadius)) {
                points.push_back(point);
            }
        }
    }
    if (!points.empty()) {
        mItemPosition = points[rand() % points.size()]->mPosition;
        return 1;
    }
    return 0;
}

int RandomItem::HasUnseenItem() const {
    if (mItemState == ITEM_STATE_UNSEEN && mHasItem != 0) {
        return 1;
    }
    return 0;
}

}  // namespace gmk
