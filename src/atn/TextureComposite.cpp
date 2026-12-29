#include "atn/TextureCompositeMaskIntensity.h"
#include "atn/TextureCompositeMaskIntensitySingle.h"
#include "atn/TextureCompositeCopy.h"
#include "atn/TextureCompositeCopyAlpha.h"
#include "atn/TextureComposite.h"

#include "atn/GraphicsDevice.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "atn/DxtCompress.h"

#include <revolution/GX.h>
#include <revolution/OS.h>
#include <string.h>

namespace atn {

namespace {

// The colors of a pixel row have the opposite order in CMPR. The names of the two functions are descriptive.
inline unsigned char SwizzleIndices(const unsigned char& indices) {
    return (indices << 6 & 0xC0) | (indices << 2 & 0x30) | (indices >> 2 & 0x0C) | (indices >> 6 & 0x03);
}

// Copies a DXT1 block to CMPR, which has the high byte of a color first.
inline void SwizzleBlock(unsigned char* dst, const unsigned char* src) {
    dst[1] = src[0];
    dst[0] = src[1];
    dst[3] = src[2];
    dst[2] = src[3];
    dst[4] = SwizzleIndices(src[4]);
    dst[5] = SwizzleIndices(src[5]);
    dst[6] = SwizzleIndices(src[6]);
    dst[7] = SwizzleIndices(src[7]);
}

// Index of the block at a position. Inferred: the code of the second loop below
// asks for an unsigned width; name descriptive.
inline int GetBlockIndex(int x, int y, unsigned int width) {
    int line = y * width;
    return x + line;
}

}  // namespace

// 0x800D6BE0, name descriptive: orders the DXT1 blocks of a texture for GX, which has them in groups of two by two.
void SwizzleDxt1(unsigned char* dst, const unsigned char* src, int width, int height) {
    int blockNumX = width / 4;
    int blockNumY = height / 4;
    if (blockNumX <= 2) {
        for (int y = 0; y < blockNumY; y++) {
            int index = y * blockNumX;
            for (int x = 0; x < blockNumX; x++) {
                SwizzleBlock(&dst[index * 8], &src[index * 8]);
                index++;
            }
        }
    } else {
        int halfNumX = blockNumX / 2;
        for (int y = 0; y < blockNumY; y++) {
            for (int x = 0; x < blockNumX; x++) {
                int dstY = y / 2 * 2 + x / halfNumX % 2;
                int dstX = y % 2 * 2 + x / 2 * 4 % blockNumX;
                dstX += x % 2;
                int dstIndex = GetBlockIndex(dstX, dstY, blockNumX);
                int srcIndex = GetBlockIndex(x, y, blockNumX);
                SwizzleBlock(&dst[dstIndex * 8], &src[srcIndex * 8]);
            }
        }
    }
}

// 0x800D6E48, name descriptive: converts pixels in the order alpha, red, green, blue to a CMPR texture.
void EncodeCMPR(unsigned char* src, unsigned char* dst, int width, int height) {
    unsigned long pixelSize = GXGetTexBufferSize(width, height, GX_TF_RGBA8, GX_FALSE, 0);
    unsigned long blockSize = GXGetTexBufferSize(width, height, GX_TF_CMPR, GX_FALSE, 0);
    PostFxManager::instance_->mAllocator.Clear();
    unsigned char* pixels = PostFxManager::instance_->mAllocator.Alloc(pixelSize, 0x20, MEMORY_TAG_6, "UnswizzledTemp");
    DCInvalidateRange(pixels, pixelSize);
    unsigned char* blocks = PostFxManager::instance_->mAllocator.Alloc(blockSize, 0x20, MEMORY_TAG_6, "DxtTemp");
    DCInvalidateRange(blocks, blockSize);
    GXInvalidateTexAll();
    for (int i = 0; i < width * height; i++) {
        unsigned char* in = &src[i * 4];
        unsigned char* out = &pixels[i * 4];
        unsigned char a = in[0];
        unsigned char r = in[1];
        unsigned char g = in[2];
        unsigned char b = in[3];
        out[0] = r;
        out[1] = g;
        out[2] = b;
        out[3] = a;
    }
    EncodeDxt1(pixels, width, height, blocks);
    memset(pixels, 0, pixelSize);
    SwizzleDxt1(dst, blocks, width, height);
    memset(blocks, 0, blockSize);
    PostFxManager::instance_->mAllocator.Clear();
    DCFlushRange(dst, blockSize);
}

TextureComposite::TextureComposite() : mIsFinished(1), mTexture(0), mAlphaTexture(0) {}

TextureComposite::~TextureComposite() {}

void TextureComposite::Setup(Texture* texture, int format) {
    mFormat = format;
    mTexture = texture;
    mIsFinished = 0;
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_COMPOSITE, 0.0f);
}

void TextureComposite::Render(RenderManager* render) {
    GraphicsDevice::instance_->SetDefaultState();
    int format;
    unsigned char* textureBuffer = mTexture->mBuffer;
    int mipNum = mTexture->GetNumMipLevels();
    int width = mTexture->GetWidth();
    int height = mTexture->GetHeight();
    format = mFormat;
    unsigned char* image = textureBuffer;
    if (format == -1) {
        format = GX_TF_RGBA8;
    }
    int imageFormat = GXGetTexObjFmt(mTexture->GetTexObj());
    int isSameFormat = format == GXGetTexObjFmt(mTexture->GetTexObj());
    if (format == GX_CTF_R4 && GXGetTexObjFmt(mTexture->GetTexObj()) == GX_TF_I4) {
        isSameFormat = 1;
    } else if (format == GX_CTF_R8 && GXGetTexObjFmt(mTexture->GetTexObj()) == GX_TF_I8) {
        isSameFormat = 1;
    }

    // The copies go to the buffer of the depth texture if they have to be converted.
    unsigned char* copyBuffer = render->mDepthBuffer;
    unsigned long copyBufferSize = GXGetTexBufferSize(GraphicsDevice::instance_->GetWidth(),
                                                GraphicsDevice::instance_->GetHeight(), GX_TF_Z16, GX_FALSE, 0);
    memset(copyBuffer, 0, copyBufferSize);
    DCInvalidateRange(copyBuffer, copyBufferSize);

    unsigned char* images[16];
    for (int i = 0; i < mipNum; i++) {
        if (!isSameFormat) {
            imageFormat = GX_TF_RGBA8;
            int size = GXGetTexBufferSize(width, height, imageFormat, GX_FALSE, 0);
            images[i] = copyBuffer;
            copyBuffer += (size + 31) / 32 * 32;
            image = images[i];
            DCInvalidateRange(image, size);
        }
        for (unsigned int j = 0; j < mCommands.size(); j++) {
            GXInvalidateTexAll();
            GXPixModeSync();
            if (i == 0) {
                GraphicsDevice::instance_->SetViewport(0, 0, width, height);
            } else {
                GraphicsDevice::instance_->SetViewport(0, 0, width * 2, height * 2);
            }
            mCommands[j]->Execute();
        }
        if (i == 0) {
            GXSetTexCopySrc(0, 0, (u16)width, (u16)height);
            GXSetTexCopyDst(width, height, (GXTexFmt)format, GX_FALSE);
        } else {
            GXSetTexCopySrc(0, 0, (u16)width * 2, (u16)height * 2);
            GXSetTexCopyDst(width, height, (GXTexFmt)format, GX_TRUE);
        }
        GXCopyTex(image, GX_TRUE);
        GXInvalidateTexAll();
        GXPixModeSync();
        GXFlush();
        GXDrawDone();
        image += GXGetTexBufferSize(width, height, imageFormat, GX_FALSE, 0);
        width >>= 1;
        height >>= 1;
    }

    // TODO(M4): with Aurora the copies stay on the GPU, so this converts the zeros from above: the texture gets
    // black. The way to get them is AuroraReadbackCaptureCopies / AuroraReadbackGet (GXAurora.h), as in MonadoPC's
    // updateThumbnailScreen. But the result only comes some frames later, so the conversion has to move out of
    // Render, and mIsFinished must stay 0 until then. Needs the game's files to test.
    if (!isSameFormat) {
        int width = mTexture->GetWidth();
        int height = mTexture->GetHeight();
        int alphaOffset = 0;
        for (int i = 0; i < mipNum; i++) {
            copyBuffer = images[i];
            int pixelSize = GXGetTexBufferSize(width, height, imageFormat, GX_FALSE, 0);
            int textureSize = GXGetTexBufferSize(width, height, GXGetTexObjFmt(mTexture->GetTexObj()), GX_FALSE, 0);
            DecodeTexture(copyBuffer, GX_TF_RGBA8, width, height);
            if (mAlphaTexture != 0) {
                int alphaWidth = mAlphaTexture->GetWidth() >> i;
                int alphaHeight = mAlphaTexture->GetHeight() >> i;
                int alphaSize = GXGetTexBufferSize(alphaWidth, alphaHeight, GXGetTexObjFmt(mAlphaTexture->GetTexObj()),
                                                   GX_FALSE, 0);
                unsigned char* alpha = mAlphaTexture->mBuffer;
                alpha += alphaOffset;
                alphaOffset += alphaSize;
                DecodeTexture(alpha, GXGetTexObjFmt(mAlphaTexture->GetTexObj()), alphaWidth, alphaHeight);
                for (int y = 0; y < height; y++) {
                    unsigned char* row = &copyBuffer[y * (width * 4)];
                    for (int x = 0; x < width; x++) {
                        int value = alpha[y * (alphaWidth / 2) + x / 2];
                        if ((x & 1) == 0) {
                            value >>= 4;
                        }
                        value &= 0xF;
                        row[x * 4] = value | value << 4;
                    }
                }
            }
            EncodeCMPR(copyBuffer, textureBuffer, width, height);
            width >>= 1;
            height >>= 1;
            textureBuffer += textureSize;
        }
    }

    memset(render->mDepthBuffer, 0, copyBufferSize);
    DCFlushRange(render->mDepthBuffer, copyBufferSize);
    GraphicsDevice::instance_->ResetViewport();
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        delete mCommands[i];
    }
    mCommands.clear();
    mIsFinished = 1;
}

// Removed by the linker. Reconstructed from the constant 255.0f (0x8088120C), which stands in front of the 0.25f of the next
// function, from the name of that class and from its three stages, one for each channel of the mask; the name and body are not
// proven. The colors are not scaled as in the next function: 0.25f would stand first then.
void TextureCompositeMaskIntensity::Execute() {
    GXSetNumTexGens(3);
    GXSetNumChans(0);
    GXSetNumTevStages(4);
    GXSetNumIndStages(0);
    GraphicsDevice::instance_->LoadTexObj(&mMask->mTexObj, 0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GraphicsDevice::instance_->LoadTexObj(&mTexture->mTexObj, 1);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GraphicsDevice::instance_->LoadTexObj(&mIntensity->mTexObj, 2);
    GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevKColor(GX_KCOLOR0, mRedColor);
    GXSetTevKColor(GX_KCOLOR1, mGreenColor);
    GXSetTevKColor(GX_KCOLOR2, mBlueColor);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP1, GX_TEV_SWAP1);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP2, GX_TEV_SWAP2);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K1_A);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_APREV);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP3, GX_TEV_SWAP3);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K2);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevKAlphaSel(GX_TEVSTAGE2, GX_TEV_KASEL_K2_A);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_APREV);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR_NULL);
    GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevDirect(GX_TEVSTAGE3);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();
}

void TextureCompositeMaskIntensitySingle::Execute() {
    GXSetNumTexGens(3);
    GXSetNumChans(0);
    GXSetNumTevStages(5);
    GXSetNumIndStages(0);
    GraphicsDevice::instance_->LoadTexObj(&mMask->mTexObj, 0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GraphicsDevice::instance_->LoadTexObj(&mTexture->mTexObj, 1);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GraphicsDevice::instance_->LoadTexObj(&mIntensity->mTexObj, 2);
    GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevKColor(GX_KCOLOR0, mColor * 0.25f);
    GXSetTevKColor(GX_KCOLOR1, mChannel);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP1, GX_TEV_SWAP1);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K1_R);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K1_R);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP2, GX_TEV_SWAP2);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1_G);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K1_G);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_APREV);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP3, GX_TEV_SWAP3);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K1_B);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevKAlphaSel(GX_TEVSTAGE2, GX_TEV_KASEL_K1_B);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_KONST, GX_CA_TEXA, GX_CA_APREV);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR_NULL);
    GXSetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevDirect(GX_TEVSTAGE3);
    GXSetTevSwapMode(GX_TEVSTAGE4, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevKColorSel(GX_TEVSTAGE4, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE4, GX_CC_ZERO, GX_CC_KONST, GX_CC_CPREV, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE4, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_4, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevAlphaOp(GX_TEVSTAGE4, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE4, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevDirect(GX_TEVSTAGE4);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();
}

void TextureCompositeCopy::Execute() {
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GraphicsDevice::instance_->LoadTexObj(&mTexture->mTexObj, 0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevKColor(GX_KCOLOR0, mColor);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();
}

void TextureCompositeCopyAlpha::Execute() {
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_ALPHA, GX_CH_ALPHA, GX_CH_ALPHA, GX_CH_ALPHA);
    GraphicsDevice::instance_->LoadTexObj(&mTexture->mTexObj, 0);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTevKColor(GX_KCOLOR0, mColor);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
}

}  // namespace atn
