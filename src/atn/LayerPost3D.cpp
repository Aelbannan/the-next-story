#include "atn/LayerPost3D.h"

#include "atn/RenderManager.h"

namespace atn {

LayerPost3D::LayerPost3D() : Layer3D("3DPost", -1, -1, 1) {}

void LayerPost3D::Begin() {
    RenderManager::instance_->CopyFrameBuffer(0);
    Layer3D::Begin();
}

}  // namespace atn
