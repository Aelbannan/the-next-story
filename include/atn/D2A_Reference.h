#ifndef ATN_D2A_REFERENCE_H
#define ATN_D2A_REFERENCE_H

#include "atn/D2A_Common.h"
#include "atn/SimpleArray.h"

namespace atn {

class D2A_Reference : public D2A_Common {
public:
    D2A_Reference(D2A_Data* data, int index);  // 0x801F3EF4
    virtual ~D2A_Reference();
    virtual void Draw();
    void CreateParts(unsigned int count);  // removed by the linker, the name is descriptive

    SimpleArray<D2A_Common*> mParts;  // +0x12C: the numbers of the parts until the file has been read (atn::ReadLayout)
};

} // namespace atn

#endif // ATN_D2A_REFERENCE_H
