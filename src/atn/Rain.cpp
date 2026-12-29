#include "atn/Rain.h"

#include "Random.h"
#include "atn/ColliBase.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"

#include <macros.h>
#include <revolution/GX.h>
#include <revolution/MTX.h>

static int sDrawLines = 1;  // 0x8087D878, name descriptive: 0 draws points

namespace atn {

Rain::Rain()
    : mDirection(0.25f, -1.0f, 0.0f), mColor(0.2f, 0.3f, 0.4f, 0.5f), mCount(-1), mMinSpd(3.0f), mMaxSpd(5.0f),
      mSize(2.5f), mLength(2.5f), mLengthV(1.0f) {}

Rain::~Rain() {}

void Rain::Draw() {
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_ALPHA, -1.0f);
}

void Rain::Render(RenderManager* render) {
    if (render->GetLayerNo() != RenderManager::LAYER_3D_ALPHA) {
        return;
    }
    DrawDrops(render);
}

void Rain::DrawDrops(RenderManager* render) {
    if (mCount <= 0) {
        return;
    }

    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetZMode(1, 2, false);
    device->SetRenderState(STATE_TYPE_CULL_BACK, 0);
    device->ApplyRenderStates();

    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);

    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanMatColor(GX_COLOR0A0, mColor);
    GXSetChanAmbColor(GX_COLOR0A0, Color(1.0f, 1.0f, 1.0f, 1.0f));

    GXSetCurrentMtx(GX_PNMTX0);
    Matrix3x4 viewMtx = render->GetCamera().mViewMtx;
    GXLoadPosMtxImm(viewMtx.m, GX_PNMTX0);
    Matrix3x4 nrmMtx = GetInverse(viewMtx);
    nrmMtx.Transpose();
    GXLoadNrmMtxImm(nrmMtx.m, GX_PNMTX0);

    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevKColor(GX_KCOLOR0, mColor);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);

    u8 size = (u8)Max(0.0f, Min(255.0f, 6.0f * mSize));
    GXSetPointSize(size, 4);
    GXSetLineWidth(size, 4);
    GXEnableTexOffsets(GX_TEXCOORD0, GX_FALSE, GX_TRUE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);

    if (sDrawLines == 0) {
        GXBegin(GX_POINTS, GX_VTXFMT0, mCount);
        for (unsigned int i = 0; i < mCount; i++) {
            GXPosition3f32(mDrops[i].mPosition.x, mDrops[i].mPosition.y, mDrops[i].mPosition.z);
        }
    } else {
        GXBegin(GX_LINES, GX_VTXFMT0, mCount * 2);
        for (unsigned int i = 0; i < mCount; i++) {
            Vector3 p0 = mDrops[i].mPosition;
            // BUG: the length of the drop is not used, neither its variation nor that it gets shorter at the ground.
            Vector3 p1 = p0 + mDirection * mLength;
            GXPosition3f32(p0.x, p0.y, p0.z);
            GXPosition3f32(p1.x, p1.y, p1.z);
        }
    }
}

void Rain::CreateDrops() {
    mDrops.resize(mCount, MEMORY_TAG_6);
    for (int i = 0; i < mCount; i++) {
        InitDrop(&mDrops[i], true);
    }
}

void Rain::AddMindows(MindowsFolder* folder) {
    MindowsFolder* sub = folder->AddFolder("RainDrops");
    sub->AddInt("Count", &mCount, 0, mCount, 1, 0, 0);
    sub->AddColorRGBA("Color", &mColor, -255.0f, 255.0f, 0.1f, 0, 0);
    sub->AddVector3("Direction", &mDirection, -1.0f, 1.0f, 0.1f, 0, 0);
    sub->AddFloat("Min Spd", &mMinSpd, 0.0f, 1000.0f, 0.01f, 0, 0);
    sub->AddFloat("Max Spd", &mMaxSpd, 0.0f, 1000.0f, 0.01f, 0, 0);
    sub->AddFloat("Size", &mSize, 1.0f, 42.0f, 1.0f / 6.0f, 0, 0);
    sub->AddFloat("Length", &mLength, 0.0f, 42.0f, 1.0f / 6.0f, 0, 0);
    sub->AddFloat("Length Var", &mLengthV, 0.0f, 42.0f, 1.0f / 6.0f, 0, 0);
    sub->AddVector3("Area Min", &mBox.mMin, -10000.0f, 10000.0f, 0.1f, 0, 0);
    sub->AddVector3("Area Max", &mBox.mMax, -10000.0f, 10000.0f, 0.1f, 0, 0);
}

void Rain::InitDrop(Drop* drop, bool isRandomHeight) {
    float x = GetRandom(mBox.mMin.x, mBox.mMax.x);
    float y = mBox.mMax.y;
    float z = GetRandom(mBox.mMin.z, mBox.mMax.z);

    Vector3 start = Vector3(x, y, z) - mDirection * 250.0f;
    Vector3 end = Vector3(x, y, z) + mDirection * 1000.0f;
    Vector3 hit;
    if (ColliList::instance_->FindSegmentHitPosition(&hit, start, end, ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
        drop->mGroundY = mBox.mMin.y;
    } else {
        drop->mGroundY = Max(hit.y, mBox.mMin.y);
    }

    drop->mPosition = Vector3(x, y, z);
    drop->mSpeed = GetRandom(mMinSpd, mMaxSpd);
    drop->mLength = Max(0.0f, Min(42.0f, mLength + GetRandom(-0.5f * mLengthV, 0.5f * mLengthV)));

    if (isRandomHeight) {
        float range = drop->mPosition.y - drop->mGroundY;
        drop->mPosition.y += mDirection.y * (range * RANDOM_RATE());
    }
}

void Rain::Blend(const Rain* from, const Rain* to, float rate) {
    int count = MAX(from->mCount, to->mCount);  // not used, but compared in the game
    mCount = (int)Lerp((float)from->mCount, (float)to->mCount, rate);
    mCount = mCount < (int)mDrops.size() ? mCount : (int)mDrops.size();
    mBox.mMin = Lerp(from->mBox.mMin, to->mBox.mMin, rate);
    mBox.mMax = Lerp(from->mBox.mMax, to->mBox.mMax, rate);
    mColor = Lerp(from->mColor, to->mColor, rate);
    mMinSpd = Lerp(from->mMinSpd, to->mMinSpd, rate);
    mMaxSpd = Lerp(from->mMaxSpd, to->mMaxSpd, rate);
    mSize = Lerp(from->mSize, to->mSize, rate);
    mLength = Lerp(from->mLength, to->mLength, rate);
    mLengthV = Lerp(from->mLengthV, to->mLengthV, rate);
    mDirection = Lerp(from->mDirection, to->mDirection, rate);
}

void Rain::Update() {
    for (int i = 0; i < mCount; i++) {
        Drop& drop = mDrops[i];
        drop.mPosition += mDirection * drop.mSpeed;
        float dist = drop.mPosition.y - drop.mGroundY;
        if (dist < drop.mLength) {
            drop.mLength = dist;
            if (dist < 0.1f) {
                InitDrop(&drop, false);
            }
        }
    }
}

int Rain::IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
    return frustum->IsVisible(mBox);
}

void Rain::Prerender(RenderManager* render) {}

}  // namespace atn
