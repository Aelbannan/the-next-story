#include "Gun.h"

#include "CoopPlayers.h"
#include "CharaTask.h"
#include "CrossbowMenuTask.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "atn/MatrixUtil.h"
#include "db/Skill.h"

Gun::Gun(int category, int number, int c, CharaTask* owner, int unused) : Arms(category, number, c, owner, unused) {
    if (mOwner->IsPlayer() || mOwner->GetCharaId() == db::CHARA_ID_ELZA) {
        mArrowModel.reset(new (MEMORY_TAG_3, "", "", 0) atn::ModelBase(0x505));
        mArrowModel->LoadRequest("it090_00.model", 0);
    }
}

Gun::~Gun() {}

int Gun::IsLoading() {
    int result = 0;
    if (Arms::IsLoading()) {
        result = 1;
    }
    if (mArrowModel && mArrowModel->IsLoading()) {
        result = 1;
    }
    return result;
}

void Gun::VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId) {
    db::GetSkill(skillId);
}

void Gun::DrawRegister() {
    if (mState != STATE_READY) {
        return;
    }
    int arrowVisible = 1;
    int bananaVisible = 0;
    const CrossbowMenuTask* menu = CoopPlayers::GetCrossbowMenu(mOwner);
    if (menu != 0) {
        switch (menu->mItemIds[menu->mCursor]) {
        case ITEM_PRANK_BANANA:
            bananaVisible = Inventory::instance_ != 0 && Inventory::instance_->GetItemNum(ITEM_PRANK_BANANA) > 0;
            arrowVisible = 0;
            break;
        case ITEM_FIREWORK:
            arrowVisible = 0;
            break;
        case ITEM_CHARM_ARROW:
            arrowVisible = 0;
            break;
        }
    }
    if (mOwner->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        mOwner->GetCtrlModeSub() == CharaTask::CTRL_SUB_SHOOT) {
        bananaVisible = 0;
        arrowVisible = 0;
    }
    mModel.SetNodeVisible("op_01_arrow", arrowVisible);
    if (bananaVisible && mArrowModel && mArrowModel->mLod[0].mChunk != 0) {
        atn::Matrix3x4 matrix = mModel.GetMatrix();
        matrix.Translate(0.0f, 0.5f, 3.7f);
        mArrowModel->SetMatrix(matrix);
        mArrowModel->CalcMatrixStack(0, 0);
        mArrowModel->DrawRegister();
    }
    Arms::DrawRegister();
}
