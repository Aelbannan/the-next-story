#include "BattleTask.h"
#include "CharaTask.h"
#include "EventHookList.h"
#include "MP/Manager2.h"

// The file name is a stand-in, the real one is not known. The code stands behind the __sinit of MP/PacketPackMP.cpp,
// which ends that file, and MP/Popup.cpp has the constants 0.0f and 1.0f of this one again, so it had a file of its
// own.

void KillSlotChara(MP::CharaSlot* slot) {
    if (slot->mChara != 0) {
        EventHookList::GetInstance()->SetEnabled(0);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->ExecDeadDamage(0, slot->mChara, atn::Vector3(0.0f, 1.0f, 0.0f));
        }
        EventHookList::GetInstance()->SetEnabled(1);
    }
}

void ReviveSlotChara(MP::CharaSlot* slot) {
    if (slot->mChara != 0) {
        slot->mChara->GetStatus()->ResetHpMp();
        slot->mChara->SetTaskPause(0);
        slot->mChara->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
        slot->mChara->StopMove();
        slot->mChara->GetColliCapsule()->SetFlags(1);
        if (slot->mChara->IsFreezeTask()) {
            slot->mChara->Activate();
            slot->mChara->SetTaskPause(0);
            slot->mChara->SetDeadDone(0);
            slot->mChara->mInactive = 0;
            slot->mChara->SetVisible(1);
        }
    }
}

namespace MP {

void PlayerScore::SetScore(int value) {
    if (Manager2::instance_ != 0 && Manager2::instance_->IsPlaying() == 1 &&
        (Manager2::instance_->GetPlayStep() == 3 || Manager2::instance_->GetPlayStep() == 4)) {
        return;
    }
    mScore = value;
}

}  // namespace MP
