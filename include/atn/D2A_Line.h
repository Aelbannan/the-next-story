#ifndef ATN_D2A_LINE_H
#define ATN_D2A_LINE_H

#include "atn/D2A_Common.h"

namespace atn {

class D2A_Line : public D2A_Common {
public:
    D2A_Line(D2A_Data* data, int index);  // 0x801F0AC0
    virtual ~D2A_Line();
    virtual void Draw();
};

} // namespace atn

#endif // ATN_D2A_LINE_H
