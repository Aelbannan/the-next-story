#include "Protector.h"
#include "db/CostumeEdit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Config.h"
#include "Event/Manager.h"
#include "GameTask.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/File.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "db/Database.h"
#include "std/basic_string.h"

static const char* const sHiddenModels[4] = {"pc101_up_z.chr", "pc101_lo_z.chr", "", ""};

Protector::Protector(int kind, int number, int slot, CharaTask* owner, CostumeEditParam* editParam, CharaTask* chara,
                     int hidden, int color, int option)
    : mKind(kind), mNumber(number), mSlot(slot), mHidden(hidden), mCovered(0), mDress(0), mColor(color), mEffect(0),
      mOption(option), mModel(0x810505, 0x20), mParentMtx(0), mScale(1.0f, 1.0f, 1.0f), mOwner(owner), mChara(chara),
      mParam(0), mState(STATE_READY), mEditParam(editParam), mEffectTime(0), mOptions(-1) {
    if (number == -1) {
        return;
    }
    mParam = db::GetEquipParam(kind, number);
    atn::static_string<32, char> name(mParam->mFileName);
    if (mHidden && 0 <= mKind && mKind < EquipParam::CATEGORY_SHIELD) {
        name = sHiddenModels[mKind];
        mEditParam = 0;
    }
    if (db::IsArmorDress(mParam)) {
        if (kind != EquipParam::CATEGORY_UPPER) {
            mCovered = 1;
        } else {
            mDress = 1;
        }
    }
    if (mCovered) {
        name = "";
        mEditParam = 0;
    }
    if (strlen(name.c_str()) != 0) {
        char file[64];
        strcpy(file, name.c_str());
        int type = db::GetPlayerTypeFromCharaId(owner->GetCharaId());
        if (chara != 0) {
            type = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
        }
        if (owner->IsMainChara() && !mDress) {
            file[4] = '1';
        }
        char path[256];
        sprintf(path, "/database/equipment/%s", file);
        LoadRequest(path);
    }
    if (Config::instance_->mRandomEquip && kind == EquipParam::CATEGORY_UPPER) {
        int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
        if (type < Inventory::PARTY_MAX) {
            int* colors = Inventory::instance_->mColors[type].mColorNos;
            for (int i = 0; i < 8; i++) {
                colors[i] = rand() % 64;
            }
        }
    }
}

Protector::~Protector() {
    StopEffect(0);
}

void Protector::LoadRequest(const char* name) {
    mFile.LoadRequest(name);
    mState = STATE_FILE;
}

void Protector::GetFileCrcs(atn::SimpleVector<unsigned int>& files,
                              atn::SimpleVector<atn::CompositeIntensityTintMulti::Result*>& textures) const {
    mModel.GetFileCrcs(files, textures);
    files.push_back(mFile.GetFileNameCrc());
    files.push_back(mDatabaseFile.GetFileNameCrc());
}

int Protector::IsLoading() {
    switch (mState) {
        case STATE_FILE:
            if (mFile.IsLoading()) {
                return 1;
            }
            LoadEditDatabase();
            mState = STATE_DATABASE;
            // fall through
        case STATE_DATABASE:
            if (mDatabaseFile.IsLoading()) {
                return 1;
            }
            LoadModel();
            mState = STATE_MODEL;
            // fall through
        case STATE_MODEL:
            if (mModel.IsLoading()) {
                return 1;
            }
            ReadModelOptions();
            mModel.CreateTextureProjectEffect();
            mState = STATE_READY;
            break;
    }
    return 0;
}

void Protector::LoadEditDatabase() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "EDIT_DATABASE") == 0) {
            char path[256];
            char name[256];
            strcpy(name, csv.GetNextCell());
            int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
            switch (mKind) {
                case EquipParam::CATEGORY_UPPER:
                case EquipParam::CATEGORY_LOWER:
                case EquipParam::CATEGORY_UPPER_2:
                case EquipParam::CATEGORY_LOWER_2:
                    switch (type) {
                        case db::PLAYER_TYPE_ELZA:
                        case db::PLAYER_TYPE_YURIS:
                        case db::PLAYER_TYPE_QUARK:
                        case db::PLAYER_TYPE_JACKAL:
                            name[13] = 'a';
                            break;
                        case db::PLAYER_TYPE_SEIREN:
                        case db::PLAYER_TYPE_MANAMIA:
                        case db::PLAYER_TYPE_KANAN:
                            name[13] = 'b';
                            break;
                    }
                    break;
            }
            sprintf(path, "/database/cosedit/%s", name);
            mDatabaseFile.LoadRequest(path);
        }
    } while (csv.NextLine());
}

void Protector::LoadModel() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    std::string model;
    std::string material;
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "MODEL") == 0) {
            model = csv.GetNextCell();
            material = csv.GetNextCell();
            if (!mDress) {
                int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
                model = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(model));
                switch (mKind) {
                    case EquipParam::CATEGORY_UPPER:
                    case EquipParam::CATEGORY_LOWER:
                    case EquipParam::CATEGORY_UPPER_2:
                    case EquipParam::CATEGORY_LOWER_2:
                        switch (type) {
                            case db::PLAYER_TYPE_ELZA:
                            case db::PLAYER_TYPE_YURIS:
                            case db::PLAYER_TYPE_QUARK:
                            case db::PLAYER_TYPE_JACKAL:
                                model[8] = 'a';
                                break;
                            case db::PLAYER_TYPE_SEIREN:
                            case db::PLAYER_TYPE_MANAMIA:
                            case db::PLAYER_TYPE_KANAN:
                                model[8] = 'b';
                                break;
                        }
                        break;
                }
                model += ".model";
                if (strcmp(material.c_str(), "") != 0) {
                    material = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(material));
                    switch (mKind) {
                        case EquipParam::CATEGORY_UPPER:
                        case EquipParam::CATEGORY_LOWER:
                            switch (type) {
                                case db::PLAYER_TYPE_ELZA:
                                case db::PLAYER_TYPE_YURIS:
                                    material[8] = 'a';
                                    break;
                                case db::PLAYER_TYPE_QUARK:
                                    material[8] = 'a';
                                    material += "_qu";
                                    break;
                                case db::PLAYER_TYPE_SEIREN:
                                    material[8] = 'b';
                                    material += "_se";
                                    break;
                                case db::PLAYER_TYPE_JACKAL:
                                    material[8] = 'a';
                                    material += "_ja";
                                    break;
                                case db::PLAYER_TYPE_MANAMIA:
                                case db::PLAYER_TYPE_KANAN:
                                    material[8] = 'b';
                                    break;
                            }
                            break;
                        case EquipParam::CATEGORY_UPPER_2:
                        case EquipParam::CATEGORY_LOWER_2:
                            switch (type) {
                                case db::PLAYER_TYPE_ELZA:
                                case db::PLAYER_TYPE_YURIS:
                                case db::PLAYER_TYPE_QUARK:
                                case db::PLAYER_TYPE_JACKAL:
                                    material[8] = 'a';
                                    break;
                                case db::PLAYER_TYPE_SEIREN:
                                case db::PLAYER_TYPE_MANAMIA:
                                case db::PLAYER_TYPE_KANAN:
                                    material[8] = 'b';
                                    break;
                            }
                            break;
                    }
                    material += ".material";
                }
            }
            if (strcmp(material.c_str(), "") == 0) {
                mModel.LoadRequest(model.c_str(), 0);
            } else {
                mModel.LoadRequest(model.c_str(), material.c_str());
            }
        } else if (strcmp(cell, "MODEL_LOD") == 0) {
            model = csv.GetNextCell();
            if (strcmp(material.c_str(), "") == 0) {
                mModel.AddLod(model.c_str(), 0, atn::atof(csv.GetNextCell()));
            } else {
                mModel.AddLod(model.c_str(), material.c_str(), atn::atof(csv.GetNextCell()));
            }
        } else if (strcmp(cell, "SCALE") == 0) {
            mScale.x = atn::atof(csv.GetNextCell());
            mScale.y = atn::atof(csv.GetNextCell());
            mScale.z = atn::atof(csv.GetNextCell());
        }
    } while (csv.NextLine());

    if (mKind < EquipParam::CATEGORY_SHIELD) {
        mEditInfo.reset(new (MEMORY_TAG_6, "", "", 0) db::CostumeEditInfo);
        ParseCostumeEditInfo(*mEditInfo, mDatabaseFile.GetBuffer(), mDatabaseFile.GetSize());
        int type = db::GetPlayerTypeFromCharaId(mOwner->GetCharaId());
        if (mColor && type < Inventory::PARTY_MAX && mEditParam != 0 && !mHidden && !mCovered && !mDress) {
            std::string name(mDatabaseFile.GetName());
            name = atn::FileGetNameWithoutExtension(atn::FileGetLeaf(name));
            ShowLevelOptions(*mEditInfo, name.c_str());
            if (Inventory::instance_ != 0) {
                if (MP::Manager2::instance_ != 0) {
                    MP::Equip* info = MP::Manager2::instance_->GetPlayerProtector(mOwner, mKind);
                    mEditParam->mOptions = info->mOptions;
                    SetPartColors(&info->mColors, *mEditInfo, mEditParam);
                } else {
                    SetPartColors(&Inventory::instance_->mColors[type], *mEditInfo, mEditParam);
                }
            }
        }
        ApplyCostumeColors(&mModel, *mEditInfo, mEditParam);
    }
}

// Inlined in Protector::ReadModelOptions, ResetEditParam and RestoreParts; the names of this function and
// the next are descriptive.
inline void Protector::ResetOptions() {
    mOptions = -1;
    if (mEditParam != 0) {
        mOptions = mEditParam->mOptions;
    }
    if (mEditInfo) {
        for (int i = 0; i < mEditInfo->mOptionNum; i++) {
            if (!mEditInfo->mOptions[i].mVisible) {
                mOptions &= ~(1 << i);
            }
        }
    }
}

// Inlined in Protector::ReadModelOptions and ResetEditParam.
inline void Protector::UpdateParts() {
    if (mEditInfo) {
        for (int i = 0; i < mEditInfo->mOptionNum; i++) {
            mModel.SetNodeVisible(mEditInfo->mOptions[i].mParts.c_str(), (mOptions & (1 << i)) == (1 << i));
        }
    }
}

void Protector::ReadModelOptions() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';') {
            continue;
        }
        if (strcmp(cell, "BOUND_CENTER_NODE") == 0) {
            const char* node = csv.GetNextCell();
            int no0 = strcmp(node, "") == 0 ? -1 : mModel.GetNodeNoByName(node, 0);
            node = csv.GetNextCell();
            int no1 = strcmp(node, "") == 0 ? -1 : mModel.GetNodeNoByName(node, 0);
            mModel.SetBoundNodes(no0, no1);
            mModel.mBoundScale = 1.5f;
        } else if (strcmp(cell, "OPTION_PARTS") == 0) {
            char name[256];
            strcpy(name, csv.GetNextCell());
            mModel.SetNodeVisible(name, atn::atoi(csv.GetNextCell()));
        } else if (strcmp(cell, "MATERIAL_HIDE") == 0) {
            mModel.SetMaterialVisible(csv.GetNextCell(), 0);
        }
    } while (csv.NextLine());

    if (mKind < EquipParam::CATEGORY_SHIELD && mOption) {
        ResetOptions();
        HideArmorMaterials();
        HideOwnerParts();
        UpdateParts();
    }
}

void Protector::HideArmorMaterials() {
    mModel.SetMaterialVisibleAll(1);
    if (mEditInfo) {
        for (int i = 0; i < mEditInfo->mHideNum; i++) {
            int visible = 1;
            for (int j = 0; j < mEditInfo->GetHideOptionNum(i); j++) {
                if ((mOptions & (1 << mEditInfo->GetHideOptionNo(i, j))) == (1 << mEditInfo->GetHideOptionNo(i, j))) {
                    visible = 0;
                    break;
                }
            }
            mModel.SetMaterialVisible(mEditInfo->mHides[i].mMaterial.c_str(), visible);
        }
    }
}

void Protector::HideOwnerParts() {
    if (mKind != EquipParam::CATEGORY_UPPER) {
        return;
    }
    if (!mEditInfo || mOwner == 0) {
        return;
    }
    atn::Model* model = mOwner->GetModel();
    std::string name = atn::FileGetLeaf(model->GetName()).substr(0, 6);
    model->SetMaterialVisibleAll(1);
    for (int i = 0; i < mEditInfo->mBodyHideNum; i++) {
        int visible = 1;
        for (int j = 0; j < mEditInfo->GetBodyHideOptionNum(i); j++) {
            if ((mOptions & (1 << mEditInfo->GetBodyHideOptionNo(i, j))) ==
                (1 << mEditInfo->GetBodyHideOptionNo(i, j))) {
                visible = 0;
                break;
            }
        }
        std::string material = name + mEditInfo->mBodyHides[i].mMaterial.c_str();
        model->SetMaterialVisible(material.c_str(), visible);
    }
    if (db::GetPlayerTypeFromCharaId(mOwner->GetCharaId()) == db::PLAYER_TYPE_ELZA) {
        model->SetNodeVisible("op_hane", !db::IsArmorDress(mParam));
    }
    if (db::GetPlayerTypeFromCharaId(mOwner->GetCharaId()) == db::PLAYER_TYPE_KANAN) {
        model->SetNodeVisible("op_necklace01", !db::IsArmorDress(mParam));
        model->SetNodeVisible("op_necklace02", !db::IsArmorDress(mParam));
    }
}

void Protector::ResetEditParam(int slot, CostumeEditParam* editParam) {
    mSlot = slot;
    mEditParam = editParam;
    ResetOptions();
    HideArmorMaterials();
    HideOwnerParts();
    UpdateParts();
}

void Protector::RestoreParts() {
    ResetOptions();
    HideArmorMaterials();
    HideOwnerParts();
    if (mEditInfo) {
        for (int i = 0; i < mEditInfo->mOptionNum; i++) {
            mModel.SetNodeVisible(mEditInfo->mOptions[i].mParts.c_str(), (mOptions & (1 << i)) == (1 << i));
        }
    }
}

void Protector::UpdateModel() {
    if (mModel.mLod[0].mChunk == 0) {
        return;
    }
    switch (mKind) {
        case EquipParam::CATEGORY_UPPER:
        case EquipParam::CATEGORY_LOWER:
        case EquipParam::CATEGORY_UPPER_2:
        case EquipParam::CATEGORY_LOWER_2:
            mModel.CopyMatrix(*mOwner->GetModel());
            mModel.CopyNodeMatrices(*mOwner->GetModel(), mNodeNo.GetData(), 0);
            if (Event::Manager::s_Instance == 0 || !Event::Manager::s_Instance->IsBlackMaskShown()) {
                StartEffect();
            }
            break;
        case EquipParam::CATEGORY_SHIELD: {
            if (mParentMtx == 0) {
                mParentMtx = mOwner->GetModel()->GetNodeMatrix("leftarmwepoint");
            }
            atn::Matrix3x4 matrix = *mParentMtx;
            atn::Matrix3x4 scaleMatrix = atn::ScaleMatrix(mScale);
            matrix = matrix * scaleMatrix;
            mModel.SetMatrix(matrix);
            mModel.CalcMatrixStack(0);
            break;
        }
    }
}

void Protector::DrawModel() {
    if (mModel.mLod[0].mChunk == 0) {
        return;
    }
    if (mOwner != 0) {
        mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_OWN_SCENE);
        mModel.mScene = mOwner->GetModel()->GetScene();
        if (mModel.GetScene() != 0) {
            const atn::ModelBase* model = mOwner->GetModel();
            mModel.mLightCoverage = mModel.GetScene()->GetCoverageMap(model->GetBoundSphere());
        }
    } else {
        mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_OWN_SCENE);
        mModel.mLightCoverage = 0;
    }
    mModel.DrawRegister();
}

void Protector::CreateMatrixMap() {
    const atn::ModelChunk* chunk = mModel.mLod[0].mChunk;
    if (chunk == 0) {
        return;
    }
    int nodeCount = chunk->mNodeCount;
    mNodeNo.Create(nodeCount, MEMORY_TAG_6, "");
    const atn::Model* model = mOwner->GetModel();
    for (int i = 0; i < nodeCount; i++) {
        int nodeNo = model->GetNodeNoByCrc(mModel.mLod[0].mChunk->mNodes[i]->mNameCrc, 0);
        mNodeNo[i] = nodeNo;
    }
}

void Protector::StartEffect() {
    if (mKind != EquipParam::CATEGORY_UPPER) {
        return;
    }
    int type = mOwner != 0 ? db::GetPlayerTypeFromCharaId(mOwner->GetCharaId()) : -1;
    if (MP::Manager2::instance_ != 0) {
        if (mOwner == 0 || mOwner->GetStatus()->mArmorEffect == 0) {
            StopEffect(1);
            return;
        }
    } else {
        if (type < 0 || type >= Inventory::PARTY_MAX || Inventory::instance_ == 0 ||
            Inventory::instance_->GetPlayerStatusInfo(type).mArmorEffect == 0) {
            StopEffect(1);
            return;
        }
    }
    if (GameTask::instance_ == 0 || !GameTask::instance_->IsOpenCampMenu()) {
        if (atn::EffectManager::instance_ == 0) {
            return;
        }
        if (atn::EffectManager::instance_->IsPausedTask() || atn::EffectManager::instance_->IsFreezeTask()) {
            return;
        }
    }
    if (--mEffectTime > 0) {
        return;
    }
    mEffectTime = 20;
    int no;
    if (MP::Manager2::instance_ != 0) {
        no = mOwner->GetStatus()->mArmorEffect - 1;
    } else {
        no = Inventory::instance_->GetPlayerStatusInfo(type).mArmorEffect - 1;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->IsOpenCampMenu()) {
        atn::EffectManager::instance_->mDirector.mDrawGroup = 1;
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CAMP);
    } else {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_CHARA);
    }
    mEffect = 1;
    atn::EffectManager::instance_->GroupClear(this, 0, 1);
    atn::eff::nbEffGroup(this, 0);
    if (BattleTask::instance_ != 0) {
        atn::EffectManager::instance_->PlayEfp(BattleTask::instance_->mProtectorEfp[no], mOwner->GetModel(),
                                               atn::constant::VEC3_ZERO, atn::constant::VEC3_ZERO, 1.0f);
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->IsOpenCampMenu()) {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
        atn::EffectManager::instance_->mDirector.mDrawGroup = 0;
    } else {
        atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
    }
}

void Protector::StopEffect(int stop) {
    if (mEffect && atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->GroupClear(this, 0, stop);
    }
    mEffect = 0;
    mEffectTime = 20;
}

void Protector::DisableShadow() {
    mModel.ClearAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
}

void Protector::EnableShadow() {
    mModel.SetAttribute(atn::ModelBase::ATTRIBUTE_SHADOW_CASTER);
}
