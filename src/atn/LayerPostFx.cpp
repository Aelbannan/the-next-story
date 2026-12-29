#include "atn/LayerPostFx.h"

#include "atn/GraphicsDevice.h"
#include "atn/IRender.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"

namespace atn {

LayerPostFx::LayerPostFx() : IRenderLayer("PostFX", -1, -1) {}

void LayerPostFx::Render(RenderCommand* list) {
    RenderManager* manager = RenderManager::instance_;
    for (; list != 0; list = list->mNext) {
        PostFxManager::instance_->ClearBuffers();
        list->mRender->Render(manager);
        PostFxManager::instance_->EndBuffers();
    }
}

void LayerPostFx::Begin() {
    mSavedOffset = GraphicsDevice::instance_->GetOffset();
    GraphicsDevice::instance_->SetOffset(Vector2(0.0f, 0.0f));
    GraphicsDevice::instance_->SetDefaultState();
    GraphicsDevice::instance_->SetCopyFilter(0);
    RenderManager::instance_->CopyDepth(0, GX_TF_Z16);
}

void LayerPostFx::End() {
    GraphicsDevice::instance_->SetOffset(mSavedOffset);
    GraphicsDevice::instance_->SetCopyFilter(1);
}

}  // namespace atn
