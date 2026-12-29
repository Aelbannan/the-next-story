#pragma once
#ifndef ATN_TEXTURECOMPOSITEIMAGE_H
#define ATN_TEXTURECOMPOSITEIMAGE_H

#include "atn/Texture.h"

#include <map>
#include <vector>

namespace atn {

// Pixels in lines on the CPU, for TextureComposite. Not in the game, which draws with the GPU and reads the copy of the
// frame buffer from the memory: on the host those copies stay on the GPU.
class TextureCompositeImage {
public:
    // All components are 0 to 1.
    struct Pixel {
        float r, g, b, a;
    };

    TextureCompositeImage() : mWidth(0), mHeight(0) {}
    TextureCompositeImage(int width, int height) { Resize(width, height); }

    void Resize(int width, int height);
    int GetWidth() const { return mWidth; }
    int GetHeight() const { return mHeight; }
    Pixel& At(int x, int y) { return mPixels[y * mWidth + x]; }
    const Pixel& At(int x, int y) const { return mPixels[y * mWidth + x]; }

    // Decodes one level of a texture in the format of GX. Returns false for a format that is not supported.
    bool Decode(const unsigned char* data, int format, int width, int height);
    // The pixel at a position of 0 to 1, with a linear filter.
    Pixel Sample(float u, float v) const;
    // The next mip level: the mean of two by two pixels.
    TextureCompositeImage GetHalf() const;

private:
    int mWidth;
    int mHeight;
    std::vector<Pixel> mPixels;
};

// The decoded textures that the commands of one TextureComposite read.
class TextureCompositeSources {
public:
    // The level of the texture that fits best to the size of the target; 0 if it cannot be decoded.
    const TextureCompositeImage* Get(const Texture* texture, int targetWidth, int targetHeight);

private:
    std::map<const Texture*, TextureCompositeImage> mImages;
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITEIMAGE_H
