#ifndef ATN_LOADTEXTURE_H
#define ATN_LOADTEXTURE_H

#include "atn/LoadCore.h"

namespace atn {

class LoadTexture : public LoadCore {
public:
    explicit LoadTexture(const char* name) : LoadCore(name) {}
    virtual ~LoadTexture();
    virtual void Setup();
};

} // namespace atn

#endif // ATN_LOADTEXTURE_H
