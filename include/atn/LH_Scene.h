#ifndef ATN_LH_SCENE_H
#define ATN_LH_SCENE_H

#include "atn/LoadHandle.h"

#include <tns/endian.hpp>

namespace atn {

class Camera;
class Light;
struct AmbientLightChunk;

class LH_Scene : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    Light* GetLights() const;  // 0x80477FA4, name descriptive
    Camera* GetCameras() const;  // 0x80477FC0, name descriptive
    int GetLightNum() const;  // 0x80477FDC, name descriptive
    int GetCameraNum() const;  // 0x80477FF8, name descriptive
    int GetAmbientLightNum() const;  // 0x80478014, name descriptive: SceneChunk::mAmbientLightNum
    const tns::OffsetPtr<AmbientLightChunk>* GetAmbientLights() const;  // 0x80478034: SceneChunk::mAmbientLights
};

} // namespace atn

#endif // ATN_LH_SCENE_H
