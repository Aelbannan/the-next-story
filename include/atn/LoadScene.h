#ifndef ATN_LOADSCENE_H
#define ATN_LOADSCENE_H

#include "atn/Camera.h"
#include "atn/Light.h"
#include "atn/LoadCore.h"
#include "atn/SimpleArray.h"

namespace atn {

struct SceneChunk;

class LoadScene : public LoadCore {
public:
    explicit LoadScene(const char* name) : LoadCore(name) {}
    virtual ~LoadScene();
    virtual void Setup();

private:
    void ReadChunk(const SceneChunk* chunk);  // 0x804778DC, name descriptive: takes the cameras and lights at frame 0

public:
    unsigned int mPad5C;              // +0x5C, never used
    SimpleArray<Light> mLights;       // +0x60, filled by LoadScene::ReadChunk
    SimpleArray<Camera> mCameras;     // +0x68, filled by LoadScene::ReadChunk
};

} // namespace atn

#endif // ATN_LOADSCENE_H
