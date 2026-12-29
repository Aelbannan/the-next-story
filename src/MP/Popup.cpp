#include "MP/Popup.h"

#include <float.h>
#include <math.h>
#include <string.h>

#include "Arms.h"
#include "CampCommon.h"
#include "CharaTask.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "db/EquipParam.h"
#include "db/SpText.h"
#include "gmk/DropItem.h"

MP::Popup* MP::Popup::instance_;

namespace MP {

static const char* const sPopupLayoutFile = "/data/d2a/ui_item_pop2.d2a";  // 0x80887680, name descriptive

Popup* Popup::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) Popup(parent);
    }
    return instance_;
}

Popup::Popup(atn::Task* parent) : atn::Task(parent) {
    for (unsigned int i = 0; i < 4; i++) {
        mLayouts.push_back(atn::D2A_Task::SetTask(this, sPopupLayoutFile, 0));
    }
    mLayouts.SetTaskPause(1);
}

Popup::~Popup() {
    instance_ = 0;
}

bool Popup::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTaskPause(0);
        mLayouts.FreezeTask();
        mLayouts.SetLoop(0);
        return true;
    }
    return false;
}

void Popup::Execute() {
    if (Manager2::instance_ == 0 || !Manager2::instance_->IsPlayRunning()) {
        return;
    }
    if (Manager2::instance_->GetMyPlayerInfo() == 0) {
        return;
    }
    if (Manager2::instance_->GetMyPlayerInfo()->mChara == 0) {
        return;
    }
    if (GameTask::instance_ == 0 || !GameTask::instance_->IsQueriedTask()) {
        return;
    }

    CharaTask* chara = Manager2::instance_->GetMyPlayerInfo()->mChara;
    GimmickCommon* gimmick = GimmickManager::instance_ != 0 ? GimmickManager::instance_->GetHead() : 0;
    while (gimmick != 0) {
        if (gimmick->GetKind() == GimmickCommon::KIND_DROP_ITEM && gimmick->IsActive()) {
            gmk::DropItem* item = static_cast<gmk::DropItem*>(gimmick);
            if (db::GetWeaponByItemId(item->mItemSlot.GetItemId()) != 0) {
                atn::Vector3 diff = gimmick->GetPosition() - chara->GetPosition();
                float sqDist = diff.GetSquareLength();
                if (!(fabsf(sqDist) < FLT_EPSILON)) {
                    diff.Normalize();
                }

                int slot = -1;
                float maxDist = 0.0f;
                for (int i = 0; i < 4; i++) {
                    if (mEntries[i].mItem != 0 && mEntries[i].mItem == item) {
                        maxDist = 1e16f;
                        slot = i;
                        break;
                    }
                    if (maxDist < mEntries[i].mSquareDistance) {
                        maxDist = mEntries[i].mSquareDistance;
                        slot = i;
                    }
                }

                if (sqDist < maxDist && slot >= 0) {
                    mEntries[slot].mItem = item;
                    mEntries[slot].mSquareDistance = sqDist;
                    mEntries[slot].mDirectionDot = diff.Dot(chara->GetDirection());
                }
            }
        }
        gimmick = gimmick->GetNext();
    }

    mLayouts.FreezeTask();

    for (int i = 0; i < 4; i++) {
        Entry& entry = mEntries[i];
        if (entry.mItem == 0 || !entry.mItem->IsActive()) {
            continue;
        }
        atn::D2A_Task* task = mLayouts[i];
        atn::Vector3 screenPos = atn::RenderManager::instance_->GetScreenPosition(entry.mItem->mItemSlot.mPosition);
        if (0.0f <= screenPos.z && screenPos.z <= 1.0f && entry.mSquareDistance < 3600.0f &&
            entry.mDirectionDot >= 0.5f) {
            float add = 30.0f;
            task->GetVars().SetVariablePos("pos0001(1)", screenPos.x, 0);
            task->GetVars().SetVariablePos("pos0001(1)", screenPos.y, 1);

            const ArmsParam* curWeapon = chara->GetArmsList().size() != 0 ? chara->GetArmsList()[0]->GetParam() : 0;
            if (chara->mTempArms != 0) {
                curWeapon = chara->mTempArms->GetParam();
            }

            const ArmsParam* dropWeapon = db::GetWeaponByItemId(entry.mItem->mItemSlot.GetItemId());
            if (curWeapon == 0 || dropWeapon == 0) {
                continue;
            }

            int atkDiff = (int)(dropWeapon->mAtk - curWeapon->mAtk);
            int matkDiff = (int)(dropWeapon->mMAtk - curWeapon->mMAtk);

            if (atkDiff > 0) {
                task->GetVars().SetVariableString("string0006(1)", L"+");
                task->SetVInt("string0001(1)", atkDiff, 0);
                task->GetVars().SetVariableString("stringUd0", GetMenuText(0, 121));
                task->SetVColorRGB("col0006", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("col0001", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorUd0", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorArrow00", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorArrow01", 20.0f + add, 100.0f + add, 200.0f + add);
                task->GetVars().SetVariableFloat("atkOn", 1.0f);
                task->GetVars().SetVariableFloat("atkUp", 0.0f);
            } else if (atkDiff < 0) {
                task->GetVars().SetVariableString("string0006(1)", L"-");
                task->SetVInt("string0001(1)", -atkDiff, 0);
                task->GetVars().SetVariableString("stringUd0", GetMenuText(0, 114));
                task->SetVColorRGB("col0006", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("col0001", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorUd0", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorArrow00", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorArrow01", 205.0f, 90.0f, 90.0f);
                task->GetVars().SetVariableFloat("atkOn", 1.0f);
                task->GetVars().SetVariableFloat("atkUp", 1.0f);
            } else {
                task->GetVars().SetVariableString("string0006(1)", L"");
                task->SetVInt("string0001(1)", 0, 0);
                task->GetVars().SetVariableString("stringUd0", L"\x2015\x2015");
                task->SetVColorRGB("col0006", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("col0001", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorUd0", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorArrow00", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorArrow01", 150.0f, 150.0f, 150.0f);
                task->GetVars().SetVariableFloat("atkOn", 0.0f);
                task->GetVars().SetVariableFloat("atkUp", 0.0f);
            }

            if (matkDiff > 0) {
                task->GetVars().SetVariableString("string0013(1)", L"+");
                task->SetVInt("string0007(1)", matkDiff, 0);
                task->GetVars().SetVariableString("stringUd1", GetMenuText(0, 121));
                task->SetVColorRGB("col0013", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("col0007", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorUd1", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorArrow10", 20.0f + add, 100.0f + add, 200.0f + add);
                task->SetVColorRGB("colorArrow11", 20.0f + add, 100.0f + add, 200.0f + add);
                task->GetVars().SetVariableFloat("matkOn", 1.0f);
                task->GetVars().SetVariableFloat("matkUp", 0.0f);
            } else if (matkDiff < 0) {
                task->GetVars().SetVariableString("string0013(1)", L"-");
                task->SetVInt("string0007(1)", -matkDiff, 0);
                task->GetVars().SetVariableString("stringUd1", GetMenuText(0, 114));
                task->SetVColorRGB("col0013", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("col0007", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorUd1", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorArrow10", 205.0f, 90.0f, 90.0f);
                task->SetVColorRGB("colorArrow11", 205.0f, 90.0f, 90.0f);
                task->GetVars().SetVariableFloat("matkOn", 1.0f);
                task->GetVars().SetVariableFloat("matkUp", 1.0f);
            } else {
                task->GetVars().SetVariableString("string0013(1)", L"");
                task->SetVInt("string0007(1)", 0, 0);
                task->GetVars().SetVariableString("stringUd1", L"\x2015\x2015");
                task->SetVColorRGB("col0013", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("col0007", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorUd1", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorArrow10", 150.0f, 150.0f, 150.0f);
                task->SetVColorRGB("colorArrow11", 150.0f, 150.0f, 150.0f);
                task->GetVars().SetVariableFloat("matkOn", 0.0f);
                task->GetVars().SetVariableFloat("matkUp", 0.0f);
            }

            wchar_t spText[256];
            memset(spText, 0, sizeof(spText));
            MakeSpText(spText, &dropWeapon->mSPs[0]);
            task->GetVars().SetVariableString("string0016(1)", spText);
            task->GetVars().SetVariableFloat("type", 0.0f);
            task->MeltTask();
        } else {
            task->SetTimer(0.0f);
        }
    }
}

}  // namespace MP
