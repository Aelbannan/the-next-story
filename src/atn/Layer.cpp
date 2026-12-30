#include "atn/GraphicsDevice.h"
#include "atn/IRender.h"
#include "atn/Matrix4x4.h"
#include "atn/RenderManager.h"

// The order of the virtual tables (0x80778F90) shows the order of the classes.
#include "atn/Layer3D.h"
#include "atn/Layer2D.h"
#include "atn/LayerPrerender.h"
#include "atn/LayerZPrePass.h"
#include "atn/Layer2D3D.h"
#include "tns/depth_tie.hpp"
#include "tns/widescreen.hpp"

#include <revolution/GX.h>

namespace atn {

void Layer3D::Render(RenderCommand* list) {
    RenderManager* manager = RenderManager::instance_;
    for (RenderCommand* command = list; command != 0; command = command->mNext) {
        if (command->mRender != 0) {
            if (command->mDepth <= -1e7f) {
                mDeferred.push_back(command);
            } else {
                command->mRender->Render(manager);
            }
        }
    }
}

void Layer3D::RenderDeferred(RenderCommand* list) {
    RenderManager* manager = RenderManager::instance_;
    for (unsigned int i = 0; i < mDeferred.size(); i++) {
        mDeferred[i]->mRender->Render(manager);
    }
}

void Layer3D::Begin() {
    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetDefaultState();
    device->SetProjectionMatrixPerspective(RenderManager::instance_->GetDrawCamera().GetProjectionMtx());
    device->SetRenderState(STATE_TYPE_CULL_BACK, 0);
    device->SetZMode(1, 2, 1);
    device->ApplyRenderStates();
    RenderManager::instance_->mQueueEnabled = mFlags & 1;
    mDeferred.clear();
}

void Layer3D::End() {
    RenderManager::instance_->mQueueEnabled = 0;
    tns::depth_tie::set(false);
}

void Layer2D::Render(RenderCommand* list) {
    RenderManager* manager = RenderManager::instance_;
    for (RenderCommand* command = list; command != 0; command = command->mNext) {
        command->mRender->Render(manager);
    }
}

void Layer2D::Begin() {
    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetDefaultState();
    Matrix4x4 projection;
    float farClip = -100.0f;
    const tns::widescreen::Edges edges = tns::widescreen::getWindowEdges(device->GetWidth(), device->GetHeight());
    projection = OrthoMatrix(edges.left, edges.right, edges.top, edges.bottom, 0.0f, farClip);
    device->SetProjectionMatrixOrtho(projection);
    device->SetRenderState(STATE_TYPE_CULL_BACK, 0);
    device->SetZMode(0, 7, 0);
    device->SetRenderState(STATE_TYPE_BLEND_SRC, 4);
    device->SetRenderState(STATE_TYPE_BLEND_DST, 5);
}

void Layer2D::End() {}

void LayerPrerender::Render(RenderCommand* list) {
    RenderManager* manager = RenderManager::instance_;
    for (RenderCommand* command = list; command != 0; command = command->mNext) {
        command->mRender->Prerender(manager);
    }
}

void LayerPrerender::Begin() {}

void LayerPrerender::End() {}

void LayerZPrePass::Begin() {
    Layer3D::Begin();
    GraphicsDevice* device = GraphicsDevice::instance_;
    gIsDepthOnly = 1;
    device->SetRenderState(STATE_TYPE_UPDATE, 0);
    device->SetZMode(1, 2, 1);
    device->ApplyRenderStates();
}

void LayerZPrePass::End() {
    gIsDepthOnly = 0;
    RenderManager::instance_->mQueueEnabled = 0;
}

void Layer2D3D::Begin() {
    Layer3D::Begin();
    GXSetColorUpdate(GX_FALSE);
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, GX_TF_Z16, GX_FALSE);
    GXCopyTex(RenderManager::instance_->mDepthBuffer, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
}

}  // namespace atn
