#ifndef GMK_GMKCHARA_H
#define GMK_GMKCHARA_H

#include "CharaTask.h"
#include "MemoryTag.h"
#include "std/basic_string.h"

namespace gmk {

class GmkChara : public CharaTask {
public:
    static GmkChara* SetTask(atn::Task* parent, const std::string& name) {
        if (parent != 0) {
            return new (MEMORY_TAG_1, "", "", 0) GmkChara(parent, name);
        }
        return 0;
    }

    GmkChara(atn::Task* parent, const std::string& name) : CharaTask(parent, TYPE_GIMMICK, 0) {
        LoadRequest(name.c_str());
        mFaceControl.Initialize(&mModel);
    }

    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
};

} // namespace gmk

#endif // GMK_GMKCHARA_H
