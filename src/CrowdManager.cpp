#include "CrowdManager.h"

#include "AIManager.h"
#include "ChaseManager.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MemoryTag.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/RenderManager.h"
#include "std/vector.h"
#include "db/MapTable.h"

#include <stdio.h>
#include <stdlib.h>

CrowdManager* CrowdManager::sInstance;

CrowdManager* CrowdManager::SetTask(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types, int npcNum) {
    if (parent != 0) {
        sInstance = new (MEMORY_TAG_3, "", "", 0) CrowdManager(parent, types, npcNum);
    }
    return sInstance;
}

CrowdManager::CrowdManager(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types, int npcNum)
    : atn::Task(parent),
      mPosition(0.0f, 0.0f, 0.0f),
      mInner(220.0f),
      mOuter(300.0f),
      mKill(330.0f),
      mNpcNum(0),
      mTpcSize(0),
      mIsFirst(1),
      mTypes(types),
      mSceneNpcNum(npcNum),
      mDebug(0) {
    mNpcSizeMax = 100;
    mSizeMax = types->size() != 0 ? 14 : 0;
    mSizeMin = types->size() != 0 ? 5 : 0;
    mLimit = 0;
    if (mSizeMax > 0) {
        if (GameTask::instance_->mOption.mMapSubId == 1) {
            int mapId = GameTask::instance_->mOption.mMapId;
            if (mapId == db::DUNGEON_CASTLE_2 || mapId == db::DUNGEON_CASTLE_BEFORE_GUARD ||
                mapId == db::DUNGEON_CASTLE_3 || mapId == db::DUNGEON_CASTLE_MOVING ||
                mapId == db::DUNGEON_CASTLE_VICTORY || mapId == db::DUNGEON_CASTLE_POST_WAR) {
                mSizeMax = 5;
            }
        }
    }

    mTypeNums.Create(mTypes->size(), MEMORY_TAG_3);
    for (unsigned int i = 0; i < mTypeNums.size(); i++) {
        mTypeNums[i] = 0;
    }

    atn::MindowsFolder* folder = mFolder.CreateFolder("Crowd");
    folder->AddBool("Debug", &mDebug, 0, 0);
    folder->AddInt("NpcSizeMax", &mNpcSizeMax, 0, 500, 1, 0, 0);
    folder->AddInt("SizeMax", &mSizeMax, 0, 200, 1, 0, 0);
    folder->AddInt("SizeMin", &mSizeMin, 0, 200, 1, 0, 0);
    folder->AddInt("Limit", &mLimit, 0, 200, 1, 0, 0);
    folder->AddInt("TpcSize", &mTpcSize, 0, 200, 1, 0, 0);
    folder->AddFloat("Inner", &mInner, 1.0f, 10000.0f, 1.0f, 0, 0);
    folder->AddFloat("Outer", &mOuter, 1.0f, 10000.0f, 1.0f, 0, 0);
    folder->AddFloat("Kill", &mKill, 1.0f, 10000.0f, 1.0f, 0, 0);

    CrowdSimulation::SetTask(this, types);
}

CrowdManager::~CrowdManager() {
    sInstance = 0;
}

bool CrowdManager::Query() {
    return IsChildTaskAllQueried();
}

void CrowdManager::Execute() {
    mPosition = atn::RenderManager::instance_->GetCamera().GetTarget();

    mTpcSize = 0;
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc->GetParent() != this && !npc->IsFreezeTask()) {
            mTpcSize++;
        }
    }
    mLimit = MAX(mSizeMin, MIN(mSizeMax, mNpcSizeMax - mTpcSize));
    if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
        mLimit = MIN(8, mLimit);
    }

    if (GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        return;
    }

    if (mNpcNum < mLimit) {
        int count = mLimit - mNpcNum;
        while (count-- > 0) {
            AddNpc();
        }
    }

    float killSq = mKill * mKill;
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (mNpcNum != 0 && !npc->GetAIData()->mIsAssigned) {
            if ((npc->GetPosition() - mPosition).GetSquareLength() > killSq) {
                CrowdSimulation* sim = CrowdSimulation::sInstance;
                for (int i = 0; i < (int)sim->GetPersons().size(); i++) {
                    if (npc == sim->GetPersons()[i].mNpc) {
                        RemoveNpc(&sim->GetPersons()[i]);
                    }
                }
            }
        }
    }
}

void CrowdManager::Draw() {
    if (mDebug != 0) {
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f, mInner, 100.0f, 16,
                                                 0x6600FF00);
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f, mOuter, 100.0f, 16,
                                                 0x66FFFF00);
        atn::DrawHelper::instance_->DrawCylinder(mPosition.x, mPosition.y, mPosition.z, 0.0f, mKill, 100.0f, 16,
                                                 0x66FF0000);

        for (int i = 0; i < CrowdSimulation::sInstance->GetPersonNum(); i++) {
            CrowdSimulation::Person& person = CrowdSimulation::sInstance->GetPersons()[i];
            if (person.mNpc == 0) {
                atn::DrawHelper::instance_->DrawCylinder(
                    person.mPosition.x, person.mPosition.y, person.mPosition.z, 0.0f, 5.0f, 10.0f, 16,
                    person.mPoint == person.mDestPoint ? 0x66FFFF00 : 0x6600FF00);
                atn::DrawHelper::instance_->DrawLine(person.mPosition, person.mDPos, 0.0f, 0xFFFFFFFF);
                atn::DrawHelper::instance_->DrawLine(person.mPosition, person.mPosition + person.mDirection * 10.0f,
                                                     0.0f, 0xFF0000FF);
            } else {
                atn::DrawHelper::instance_->DrawCylinder(
                    person.mPosition.x, person.mPosition.y, person.mPosition.z, 0.0f, 5.0f, 10.0f, 16,
                    atn::Color(1.0f, 0.0f, 0.0f, 1.0f).ToArgb());
            }

            if ((atn::RenderManager::instance_->GetCamera().GetPosition() - person.mPosition).GetSquareLength() <
                1600.0f) {
                atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(person.mPosition);
                float y = screen.y;
                if (screen.z > 0.0f && screen.z < 1.0f) {
                    char buf[256];
                    wchar_t wbuf[256];

                    sprintf(buf, "Point: %3d to %3d", person.mPoint, person.mDestPoint);
                    atn::Font::instance_->ConvertUnicode(wbuf, buf, 256);
                    atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wbuf, 0xAFFFFFFF, true, 1,
                                                          0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);

                    y += 12.0f;
                    sprintf(buf, "Unit %d, Chara %d", person.mTypeNo, (*mTypes)[person.mTypeNo].mCharaId);
                    atn::Font::instance_->ConvertUnicode(wbuf, buf, 256);
                    atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wbuf, 0xAFFFFFFF, true, 1,
                                                          0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);

                    y += 12.0f;
                    sprintf(buf, "DPos: %3.3f, %3.3f, %3.3f", person.mDPos.x, person.mDPos.y, person.mDPos.z);
                    atn::Font::instance_->ConvertUnicode(wbuf, buf, 256);
                    atn::DrawHelper::instance_->DrawFontU(screen.x, y, 0.0f, 12.0f, 12.0f, wbuf, 0xAFFFFFFF, true, 1,
                                                          0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                }
            }
        }
    }
}

void CrowdManager::CreateFirstNpcs() {
    mTpcSize = 0;
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc->GetParent() != this && !npc->IsFreezeTask()) {
            mTpcSize++;
        }
    }
    mLimit = MAX(mSizeMin, MIN(mSizeMax, mNpcSizeMax - mTpcSize));
    if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
        mLimit = MIN(8, mLimit);
    }

    for (int i = 0; i < mLimit; i++) {
        AddNpc();
    }
    mIsFirst = 0;
}

void CrowdManager::AddNpc() {
    std::vector<CrowdSimulation::Person*> candidates;
    CrowdSimulation* sim = CrowdSimulation::sInstance;
    for (int i = 0; i < (int)sim->GetPersons().size(); i++) {
        CrowdSimulation::Person* person = &sim->GetPersons()[i];
        if (person->mNpc == 0) {
            float distSq = person->mPosition.GetSquareDistance(mPosition);
            float killSq = mKill * mKill;
            bool ok = distSq <= killSq;
            if (mIsFirst == 0 && ok) {
                float innerSq = mInner * mInner;
                ok = distSq <= killSq && distSq >= innerSq;
            }
            if (ok) {
                candidates.push_back(person);
            }
        }
    }

    if (candidates.size() != 0) {
        CrowdSimulation::Person* person = candidates[rand() % candidates.size()];
        int typeNo = person->mTypeNo;
        NpcTask* npc = NpcTask::SetTask(this, (*mTypes)[typeNo].mCharaId);
        npc->SetTaskPause(1);
        npc->SetAITable(npc->mAiType, (*mTypes)[typeNo].mAiNo);
        npc->SetMoveSpeed((*mTypes)[typeNo].mMoveSpeed);
        npc->GetAIData()->mAreaID = (*mTypes)[typeNo].mAreaID;
        npc->mCrowdTypeNo = typeNo;
        mTypeNums[typeNo]++;
        mNpcNum++;

        float angle = RANDOM_RATE() * (2.0f * (float)M_PI) - (float)M_PI;
        npc->SetRotation(atn::Vector3(0.0f, angle, 0.0f));

        atn::Vector3 pos = person->mPosition;
        atn::Vector3 end = pos;
        atn::Vector3 start = pos;
        start.y += 18.0f;
        atn::Vector3 hit;
        if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&hit, start, end,
                                                                  npc->GetColliMask() | atn::ColliList::QUERY_NO_CHARA,
                                                                  0,
                                                                  0) != 0) {
            pos.y = hit.y;
        } else {
            start.y += 18.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHitPosition(&hit, start, end,
                                                                      npc->GetColliMask() |
                                                                      atn::ColliList::QUERY_NO_CHARA, 0, 0) != 0) {
                pos.y = hit.y;
            }
        }
        npc->SetPosition(pos);

        AIManager::instance_->ExecuteScript(npc);
        npc->GetAIData()->mStartMovePoint = npc->GetAIData()->mPointMove.mNow;
        npc->SetControlMode(CharaTask::CONTROL_MODE_AI);
        npc->SetFlag(CharaTask::CHARA_FLAG_NEAR);
        npc->SetTurnRate(0.06f);
        npc->SetTaskPause(0);
        person->mNpc = npc;
    }
}

void CrowdManager::RemoveNpc(CrowdSimulation::Person* person) {
    CrowdSimulation* sim = CrowdSimulation::sInstance;
    NpcTask* npc = person->mNpc;
    mNpcNum--;
    mTypeNums[npc->mCrowdTypeNo]--;

    int point =
        GameTask::Order()->GetCurrentScene()->FindMovePoint(npc->GetPosition(), npc->GetColliMask(), 0, 0, -1.0f, 1);
    person->mPoint = point;
    person->mDestPoint = point;
    person->mNpc = 0;

    int size = sim->GetPersons().size();
    for (int i = 0; i < size; i++) {
        if (person == &sim->GetPersons()[i]) {
            break;
        }
    }

    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->RemoveChara(npc);
    }
    npc->GetColliCapsule()->ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    npc->DeleteTask();
}

void CrowdManager::SetNpcsVisible(int enable) {
    for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
        if (npc->GetParent() == this) {
            if (enable != 0) {
                npc->Activate();
            } else {
                npc->Deactivate();
            }
        }
    }
}
