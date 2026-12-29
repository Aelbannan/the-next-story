#pragma once
#ifndef GMK_SKELTONSMIRROR_H
#define GMK_SKELTONSMIRROR_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x560 (allocation in SkeltonsMirror::SetTask). Vtable 0x8078D950.
class SkeltonsMirror : public GimmickCommon {
public:
    SkeltonsMirror(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mModel(1, 0x20), mPoint(point) {
        mState = 0;
    }
    virtual ~SkeltonsMirror();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static SkeltonsMirror* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80414AC4

private:
    atn::Model mModel;               // +0xF4
    atn::ColliObject mColli;         // +0x4C4
    atn::EfpFile mEfp;               // +0x54C
    const gs::GimmickPoint* mPoint;  // +0x558
};

}  // namespace gmk

#endif  // GMK_SKELTONSMIRROR_H
