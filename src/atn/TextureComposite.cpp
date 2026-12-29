#include "atn/TextureCompositeMaskIntensity.h"
#include "atn/TextureCompositeMaskIntensitySingle.h"
#include "atn/TextureCompositeCopy.h"
#include "atn/TextureCompositeCopyAlpha.h"
#include "atn/TextureComposite.h"

#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "atn/DxtCompress.h"
#include "atn/TextureCompositeImage.h"
#include "tns/endian.hpp"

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

namespace {

typedef TextureCompositeImage::Pixel Pixel;

inline float Clamp01(float value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

inline unsigned char ToByte(float value) {
    return (unsigned char)(Clamp01(value) * 255.0f + 0.5f);
}

inline Pixel MakePixel(int r, int g, int b, int a) {
    Pixel pixel = {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
    return pixel;
}

inline Pixel DecodeRgb565(unsigned int color, int a) {
    int r = color >> 11 & 0x1F;
    int g = color >> 5 & 0x3F;
    int b = color & 0x1F;
    return MakePixel(r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2, a);
}

inline Pixel DecodeRgb5A3(unsigned int color) {
    if (color & 0x8000) {
        int r = color >> 10 & 0x1F;
        int g = color >> 5 & 0x1F;
        int b = color & 0x1F;
        return MakePixel(r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2, 255);
    }
    int a = color >> 12 & 7;
    return MakePixel((color >> 8 & 0xF) * 17, (color >> 4 & 0xF) * 17, (color & 0xF) * 17, a << 5 | a << 2 | a >> 1);
}

// The four colors of a CMPR block of 4 x 4 pixels.
void DecodePalette(const unsigned char* block, Pixel* palette) {
    unsigned int color0 = tns::be_load<unsigned short>(block);
    unsigned int color1 = tns::be_load<unsigned short>(block + 2);
    palette[0] = DecodeRgb565(color0, 255);
    palette[1] = DecodeRgb565(color1, 255);
    // GX mixes them 5 to 3, or half and half if the last color is transparent.
    float rate = color0 > color1 ? 3.0f / 8.0f : 0.5f;
    for (int i = 0; i < 2; i++) {
        const Pixel& from = palette[i];
        const Pixel& to = palette[1 - i];
        palette[2 + i].r = from.r + (to.r - from.r) * rate;
        palette[2 + i].g = from.g + (to.g - from.g) * rate;
        palette[2 + i].b = from.b + (to.b - from.b) * rate;
        palette[2 + i].a = 1.0f;
    }
    if (color0 <= color1) {
        // GX keeps the midway blend of color0 and color1 in RGB and only clears alpha (matching Aurora's texture_convert.cpp).
        palette[3].a = 0.0f;
    }
}

// Writes an image as I4 or I8. The copy formats GX_CTF_R4 and GX_CTF_R8 take red, the others the luminance as in a
// video signal, from 16.
void EncodeIntensity(const TextureCompositeImage& image, unsigned char* data, int format, int copyFormat) {
    bool isRed = copyFormat == GX_CTF_R4 || copyFormat == GX_CTF_R8;
    int blockHeight = format == GX_TF_I4 ? 8 : 4;
    int width = image.GetWidth();
    int height = image.GetHeight();
    for (int blockY = 0; blockY < height; blockY += blockHeight) {
        for (int blockX = 0; blockX < width; blockX += 8) {
            for (int i = 0; i < blockHeight * 8; i++) {
                int x = blockX + i % 8;
                int y = blockY + i / 8;
                const Pixel black = {0.0f, 0.0f, 0.0f, 0.0f};
                const Pixel& pixel = x < width && y < height ? image.At(x, y) : black;
                int value = ToByte(
                    isRed ? pixel.r : 0.257f * pixel.r + 0.504f * pixel.g + 0.098f * pixel.b + 16.0f / 255.0f);
                if (format == GX_TF_I4) {
                    value >>= 4;
                    unsigned char& out = data[i / 2];
                    out = i % 2 == 0 ? value << 4 : out | value;
                } else {
                    data[i] = value;
                }
            }
            data += 32;
        }
    }
}

}  // namespace

void TextureCompositeImage::Resize(int width, int height) {
    const Pixel black = {0.0f, 0.0f, 0.0f, 1.0f};
    mWidth = width;
    mHeight = height;
    mPixels.assign(width * height, black);
}

bool TextureCompositeImage::Decode(const unsigned char* data, int format, int width, int height) {
    int blockWidth = 8;
    int blockHeight = 4;
    int blockSize = 32;
    switch (format) {
        case GX_TF_I4:
        case GX_TF_CMPR:
            blockHeight = 8;
            break;
        case GX_TF_I8:
        case GX_TF_IA4:
            break;
        case GX_TF_IA8:
        case GX_TF_RGB565:
        case GX_TF_RGB5A3:
            blockWidth = 4;
            break;
        case GX_TF_RGBA8:
            blockWidth = 4;
            blockSize = 64;
            break;
        default:
            return false;
    }

    Resize(width, height);
    for (int blockY = 0; blockY < height; blockY += blockHeight) {
        for (int blockX = 0; blockX < width; blockX += blockWidth) {
            Pixel palettes[4][4];
            if (format == GX_TF_CMPR) {
                for (int i = 0; i < 4; i++) {
                    DecodePalette(&data[i * 8], palettes[i]);
                }
            }
            for (int i = 0; i < blockWidth * blockHeight; i++) {
                int inX = i % blockWidth;
                int inY = i / blockWidth;
                if (blockX + inX >= width || blockY + inY >= height) {
                    continue;
                }
                Pixel& pixel = At(blockX + inX, blockY + inY);
                switch (format) {
                    case GX_TF_I4: {
                        int value = (data[i / 2] >> (i % 2 == 0 ? 4 : 0) & 0xF) * 17;
                        pixel = MakePixel(value, value, value, value);
                        break;
                    }
                    case GX_TF_I8:
                        pixel = MakePixel(data[i], data[i], data[i], data[i]);
                        break;
                    case GX_TF_IA4: {
                        int value = (data[i] & 0xF) * 17;
                        pixel = MakePixel(value, value, value, (data[i] >> 4) * 17);
                        break;
                    }
                    case GX_TF_IA8:
                        pixel = MakePixel(data[i * 2 + 1], data[i * 2 + 1], data[i * 2 + 1], data[i * 2]);
                        break;
                    case GX_TF_RGB565:
                        pixel = DecodeRgb565(tns::be_load<unsigned short>(&data[i * 2]), 255);
                        break;
                    case GX_TF_RGB5A3:
                        pixel = DecodeRgb5A3(tns::be_load<unsigned short>(&data[i * 2]));
                        break;
                    case GX_TF_RGBA8:
                        pixel = MakePixel(data[i * 2 + 1], data[i * 2 + 32], data[i * 2 + 33], data[i * 2]);
                        break;
                    case GX_TF_CMPR: {
                        int part = inY / 4 * 2 + inX / 4;
                        int index = data[part * 8 + 4 + inY % 4] >> (6 - inX % 4 * 2) & 3;
                        pixel = palettes[part][index];
                        break;
                    }
                }
            }
            data += blockSize;
        }
    }
    return true;
}

TextureCompositeImage::Pixel TextureCompositeImage::Sample(float u, float v) const {
    float x = u * mWidth - 0.5f;
    float y = v * mHeight - 0.5f;
    x = x < 0.0f ? 0.0f : x > mWidth - 1 ? mWidth - 1 : x;
    y = y < 0.0f ? 0.0f : y > mHeight - 1 ? mHeight - 1 : y;
    int x0 = (int)x;
    int y0 = (int)y;
    int x1 = x0 + 1 < mWidth ? x0 + 1 : x0;
    int y1 = y0 + 1 < mHeight ? y0 + 1 : y0;
    float rateX = x - x0;
    float rateY = y - y0;
    const Pixel* pixels[4] = {&At(x0, y0), &At(x1, y0), &At(x0, y1), &At(x1, y1)};
    float rates[4] = {(1.0f - rateX) * (1.0f - rateY), rateX * (1.0f - rateY), (1.0f - rateX) * rateY, rateX * rateY};
    Pixel result = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 4; i++) {
        result.r += pixels[i]->r * rates[i];
        result.g += pixels[i]->g * rates[i];
        result.b += pixels[i]->b * rates[i];
        result.a += pixels[i]->a * rates[i];
    }
    return result;
}

TextureCompositeImage TextureCompositeImage::GetHalf() const {
    TextureCompositeImage half(mWidth > 1 ? mWidth / 2 : 1, mHeight > 1 ? mHeight / 2 : 1);
    for (int y = 0; y < half.mHeight; y++) {
        for (int x = 0; x < half.mWidth; x++) {
            // The common corner of the four pixels: the linear filter gives their mean.
            half.At(x, y) = Sample((x + 0.5f) / half.mWidth, (y + 0.5f) / half.mHeight);
        }
    }
    return half;
}

const TextureCompositeImage* TextureCompositeSources::Get(const Texture* texture, int targetWidth, int targetHeight) {
    // Without mIsCreated the texture object is not set yet, or points to a buffer that is freed.
    if (texture == 0 || texture->mIsCreated == 0) {
        return 0;
    }
    std::map<const Texture*, TextureCompositeImage>::iterator it = mImages.find(texture);
    if (it == mImages.end()) {
        it = mImages.insert(std::make_pair(texture, TextureCompositeImage())).first;
        const unsigned char* data = (const unsigned char*)GXGetTexObjData(&texture->mTexObj);
        int width = texture->GetWidth();
        int height = texture->GetHeight();
        if (data != 0 && width > 0 && height > 0) {
            for (int i = 1; i < texture->GetNumMipLevels() && width > targetWidth && height > targetHeight; i++) {
                data += GXGetTexBufferSize(width, height, texture->GetFormat(), GX_FALSE, 0);
                width >>= 1;
                height >>= 1;
            }
            if (!it->second.Decode(data, texture->GetFormat(), width, height)) {
                OSReport("TextureComposite: format %d is not supported\n", texture->GetFormat());
            }
        }
    }
    return it->second.GetWidth() > 0 && it->second.GetHeight() > 0 ? &it->second : 0;
}

// The game draws the commands with the GPU, copies the frame buffer and converts the copy. Here the CPU does all of it:
// the conversion needs the pixels in the same frame. The arithmetic is that of the TEV stages of the game.
void TextureComposite::Render(RenderManager*) {
    if (mTexture != 0 && mTexture->mIsCreated != 0 && mTexture->mBuffer != 0) {
        Compose();
    }
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        delete mCommands[i];
    }
    mCommands.clear();
    mIsFinished = 1;
}

void TextureComposite::Compose() {
    int mipNum = mTexture->GetNumMipLevels();
    int width = mTexture->GetWidth();
    int height = mTexture->GetHeight();
    int format = mTexture->GetFormat();
    unsigned char* textureBuffer = mTexture->mBuffer;
    if (width <= 0 || height <= 0) {
        return;
    }
    // The pairs of texture and copy format that the game uses, see Setup.
    bool isIntensity = (format == GX_TF_I4 && (mFormat == GX_TF_I4 || mFormat == GX_CTF_R4)) ||
                       (format == GX_TF_I8 && (mFormat == GX_TF_I8 || mFormat == GX_CTF_R8));
    bool isCompressed = format == GX_TF_CMPR && (mFormat == -1 || mFormat == GX_TF_RGBA8);
    if (!isIntensity && !isCompressed) {
        OSReport("TextureComposite: format %d with copy format %d is not supported\n", format, mFormat);
        return;
    }

    TextureCompositeImage image(width, height);
    TextureCompositeSources sources;
    for (unsigned int i = 0; i < mCommands.size(); i++) {
        mCommands[i]->Apply(image, sources);
    }

    const unsigned char* alphaData =
        mAlphaTexture != 0 && mAlphaTexture->mIsCreated != 0 ? mAlphaTexture->mBuffer : 0;
    for (int i = 0; i < mipNum && width > 0 && height > 0; i++) {
        int textureSize = GXGetTexBufferSize(width, height, format, GX_FALSE, 0);
        if (i > 0) {
            image = image.GetHalf();
        }
        if (isIntensity) {
            EncodeIntensity(image, textureBuffer, format, mFormat);
            DCFlushRange(textureBuffer, textureSize);
        } else {
            TextureCompositeImage alpha;
            if (alphaData != 0 && i < mAlphaTexture->GetNumMipLevels()) {
                int alphaWidth = mAlphaTexture->GetWidth() >> i;
                int alphaHeight = mAlphaTexture->GetHeight() >> i;
                alpha.Decode(alphaData, mAlphaTexture->GetFormat(), alphaWidth, alphaHeight);
                alphaData += GXGetTexBufferSize(alphaWidth, alphaHeight, mAlphaTexture->GetFormat(), GX_FALSE, 0);
            }
            std::vector<unsigned char> pixels(width * height * 4);
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    const Pixel& pixel = image.At(x, y);
                    unsigned char* out = &pixels[(y * width + x) * 4];
                    // The frame buffer has no alpha.
                    out[0] = x < alpha.GetWidth() && y < alpha.GetHeight() ? ToByte(alpha.At(x, y).r) : 255;
                    out[1] = ToByte(pixel.r);
                    out[2] = ToByte(pixel.g);
                    out[3] = ToByte(pixel.b);
                }
            }
            EncodeCMPR(&pixels[0], textureBuffer, width, height);
        }
        width >>= 1;
        height >>= 1;
        textureBuffer += textureSize;
    }
    GXInvalidateTexAll();
}

namespace {

// The color of a TEV register, which has 8 bits for each component.
inline Pixel ToRegister(const Color& color) {
    Pixel pixel = {Clamp01(color.r), Clamp01(color.g), Clamp01(color.b), Clamp01(color.a)};
    return pixel;
}

// Draws the brightness of a texture in a color where the mask is set. The mask counts twice, as in the game: it scales
// the color and is the alpha of the blending.
void ApplyMask(TextureCompositeImage& image, TextureCompositeSources& sources, const Texture* maskTexture,
               const Texture* intensityTexture, const Color& color, const Color& channel) {
    int width = image.GetWidth();
    int height = image.GetHeight();
    const TextureCompositeImage* mask = sources.Get(maskTexture, width, height);
    const TextureCompositeImage* intensity = sources.Get(intensityTexture, width, height);
    if (mask == 0 || intensity == 0) {
        return;
    }
    // The register has a quarter of the color, the last stage multiplies by 4.
    Pixel quarter = ToRegister(color * 0.25f);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float u = (x + 0.5f) / width;
            float v = (y + 0.5f) / height;
            Pixel maskPixel = mask->Sample(u, v);
            float rate = Clamp01(maskPixel.r * channel.r + maskPixel.g * channel.g + maskPixel.b * channel.b);
            if (rate <= 0.0f) {
                continue;
            }
            Pixel light = intensity->Sample(u, v);
            Pixel& out = image.At(x, y);
            out.r += (Clamp01(light.r * rate * quarter.r * 4.0f) - out.r) * rate;
            out.g += (Clamp01(light.g * rate * quarter.g * 4.0f) - out.g) * rate;
            out.b += (Clamp01(light.b * rate * quarter.b * 4.0f) - out.b) * rate;
        }
    }
}

}  // namespace

// Removed by the linker. Reconstructed from the constant 255.0f (0x8088120C), which stands in front of the 0.25f of the next
// function, from the name of that class and from its three stages, one for each channel of the mask; the name and body are not
// proven. The colors are not scaled as in the next function: 0.25f would stand first then.
void TextureCompositeMaskIntensity::Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const {
    int width = image.GetWidth();
    int height = image.GetHeight();
    const TextureCompositeImage* mask = sources.Get(mMask, width, height);
    const TextureCompositeImage* intensity = sources.Get(mIntensity, width, height);
    if (mask == 0 || intensity == 0) {
        return;
    }
    Pixel red = ToRegister(mRedColor);
    Pixel green = ToRegister(mGreenColor);
    Pixel blue = ToRegister(mBlueColor);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float u = (x + 0.5f) / width;
            float v = (y + 0.5f) / height;
            Pixel rate = mask->Sample(u, v);
            Pixel light = intensity->Sample(u, v);
            float alpha = Clamp01(rate.r * red.a + rate.g * green.a + rate.b * blue.a);
            Pixel& out = image.At(x, y);
            out.r += (light.r * Clamp01(rate.r * red.r + rate.g * green.r + rate.b * blue.r) - out.r) * alpha;
            out.g += (light.g * Clamp01(rate.r * red.g + rate.g * green.g + rate.b * blue.g) - out.g) * alpha;
            out.b += (light.b * Clamp01(rate.r * red.b + rate.g * green.b + rate.b * blue.b) - out.b) * alpha;
        }
    }
}

void TextureCompositeMaskIntensitySingle::Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const {
    ApplyMask(image, sources, mMask, mIntensity, mColor, mChannel);
}

void TextureCompositeCopy::Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const {
    const TextureCompositeImage* source = sources.Get(mTexture, image.GetWidth(), image.GetHeight());
    if (source == 0) {
        return;
    }
    Pixel color = ToRegister(mColor);
    for (int y = 0; y < image.GetHeight(); y++) {
        for (int x = 0; x < image.GetWidth(); x++) {
            Pixel pixel = source->Sample((x + 0.5f) / image.GetWidth(), (y + 0.5f) / image.GetHeight());
            Pixel& out = image.At(x, y);
            out.r = pixel.r * color.r;
            out.g = pixel.g * color.g;
            out.b = pixel.b * color.b;
        }
    }
}

void TextureCompositeCopyAlpha::Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const {
    const TextureCompositeImage* source = sources.Get(mTexture, image.GetWidth(), image.GetHeight());
    if (source == 0) {
        return;
    }
    Pixel color = ToRegister(mColor);
    for (int y = 0; y < image.GetHeight(); y++) {
        for (int x = 0; x < image.GetWidth(); x++) {
            float alpha = source->Sample((x + 0.5f) / image.GetWidth(), (y + 0.5f) / image.GetHeight()).a;
            Pixel& out = image.At(x, y);
            out.r = alpha * color.r;
            out.g = alpha * color.g;
            out.b = alpha * color.b;
        }
    }
}

}  // namespace atn
