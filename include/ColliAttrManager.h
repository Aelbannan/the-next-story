#pragma once
#ifndef COLLIATTRMANAGER_H
#define COLLIATTRMANAGER_H

#include "atn/ColliBase.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"

class CharaTask;

// Effects and sounds played by characters according to the collision attribute they stand on.
// sizeof 0x68 (allocation in ColliAttrManager::SetTask). Primary vtable 0x8077CC50, instance pointer 0x8087F0A0.
//
// SetTask, CreateColliAttrListFromMapID, ColliAttrData and instance_ are RSO names. The other
// method and member names are descriptive.
class ColliAttrManager : public atn::Task {
public:
    enum { EFF_NUM = 1, SE_NUM = 3 };

    // sizeof 0x70, constructor 0x80183F88, destructor 0x80183AAC.
    struct ColliAttrData {
        ColliAttrData() : mId(0) {}

        int mId;                                         // +0x00, attribute id
        atn::EffFile mEffs[EFF_NUM];                     // +0x04
        atn::static_string<32, char> mSeNames[SE_NUM];   // +0x10
    };

    explicit ColliAttrManager(atn::Task* parent)
        : atn::Task(parent), mEnableSe(1), mLoading(0), mForceAttrId(-1) {}
    virtual ~ColliAttrManager();  // 0x80183B2C
    virtual bool Query();         // 0x80183C54
    virtual void Execute();       // 0x80183C58
    virtual void Draw();          // 0x80183CFC, empty

    static ColliAttrManager* SetTask(atn::Task* parent);  // 0x801839FC, creates and returns instance_
    void CreateColliAttrListFromMapID(int mapType, int mapNo, int subNo);  // 0x80183D00

    // 0x801840D8
    const atn::EffFile* GetEff(int attrId, int effNo);

    // 0x8018412C
    void PlayEffByName(const char* name, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                       const atn::Vector3& offset);

    // 0x80184188
    void PlayEff(int effNo, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                 const atn::Vector3& offset);

    // 0x80184548; side is 0, 1 (left) or 2 (right).
    void PlaySe(const char* name, const CharaTask* chara, int useNode, unsigned int nodeCrc,
                const atn::Vector3& offset, int side, float volume);
    // Both inlined in 0x80184548.
    void PlaySe(int seNo, const CharaTask* chara, int useNode, unsigned int nodeCrc, const atn::Vector3& offset,
                int side, float volume);
    void PlaySe(int attrId, int seNo, const atn::Vector3& position, int side, float volume);

    // 0x801847C0
    void PlayMapEfp(const CharaTask* chara);

    static ColliAttrManager* instance_;  // 0x8087F0A0

private:
    void LoadAttr(unsigned int index, int attrId);  // 0x80183FFC

    // 0x80184864: attribute id of the ground below the character or one of its nodes, -1 if none.
    int CheckAttr(atn::ColliResult* result, const CharaTask* chara, int useNode, unsigned int nodeCrc);

    void LoadAllAttrs() {
        for (unsigned int i = 0; i < mAttrs.size(); i++) {
            LoadAttr(i, i);
        }
    }

    void DestroyAttrs() {
        for (unsigned int i = 0; i < mAttrs.size(); i++) {
            for (int j = 0; j < EFF_NUM; j++) {
                mAttrs[i].mEffs[j].Destroy();
            }
        }
        mAttrs.Destroy();
    }

    void SetSeName(unsigned int index, int seNo, const char* name) { mAttrs[index].mSeNames[seNo] = name; }

    const char* GetSeName(int attrId, int seNo) {
        for (unsigned int i = 0; i < mAttrs.size(); i++) {
            if (attrId == mAttrs[i].mId) {
                return mAttrs[i].mSeNames[seNo].c_str();
            }
        }
        return 0;
    }

public:
    int mEnableSe;                           // +0x48, PlaySe does nothing while this is 0

private:
    int mLoading;                            // +0x4C, set while any effect below is still loading
    atn::SimpleArray<ColliAttrData> mAttrs;  // +0x50
    int mForceAttrId;                        // +0x58, CheckAttr returns this if it is not negative
    atn::EfpFile mEfp;                       // +0x5C, effect of the current map
};

#endif  // COLLIATTRMANAGER_H
