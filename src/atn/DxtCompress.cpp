// Compresses textures to the format DXT1. The name of the file is descriptive. The caller at 0x800D7140 turns the
// result into the GX format CMPR.

#include <algorithm>

namespace {

struct Rgba {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};

struct Rgb {
    Rgb() {}
    Rgb(unsigned char r_, unsigned char g_, unsigned char b_) : r(r_), g(g_), b(b_) {}
    Rgb(const Rgb& other) : r(other.r), g(other.g), b(other.b) {}
    Rgb(const Rgba& other) : r(other.r), g(other.g), b(other.b) {}
    Rgb& operator=(const Rgb& other) {
        r = other.r;
        g = other.g;
        b = other.b;
        return *this;
    }

    unsigned char r;
    unsigned char g;
    unsigned char b;
};

}  // namespace

// The next three are inlined below and their own copies are removed by the linker. The scheduling of 0x80068DB0 shows
// that another function was compiled before it. Their names are descriptive.
int GetSquareDistance(const Rgb& color, const Rgba& pixel) {
    return (pixel.r - color.r) * (pixel.r - color.r) + (pixel.g - color.g) * (pixel.g - color.g) +
           (pixel.b - color.b) * (pixel.b - color.b);
}

unsigned short ToRgb565(const Rgb& color) {
    return (color.r << 8 & 0xF800) | (color.g << 3 & 0x7E0) | (color.b >> 3 & 0x1F);
}

unsigned char PackIndices(const unsigned char* indices) {
    return indices[0] | indices[1] << 2 | indices[2] << 4 | indices[3] << 6;
}

// 0x80068DB0, name descriptive: block with four colors. The larger color comes first.
void EncodeDxt1Block4(unsigned short min565, unsigned short max565, const Rgb& min, const Rgb& max, const Rgba* pixels,
                        unsigned char* block) {
    Rgb palette[4];
    palette[0] = max;
    palette[1] = min;
    palette[2].r = (min.r * 3 + max.r * 5) / 8;
    palette[2].g = (min.g * 3 + max.g * 5) / 8;
    palette[2].b = (min.b * 3 + max.b * 5) / 8;
    palette[3].r = (min.r * 5 + max.r * 3) / 8;
    palette[3].g = (min.g * 5 + max.g * 3) / 8;
    palette[3].b = (min.b * 5 + max.b * 3) / 8;

    unsigned char indices[16];
    for (int i = 0; i < 16; i++) {
        int index = 0;
        int nearest = GetSquareDistance(palette[0], pixels[i]);
        for (int j = 1; j < 4; j++) {
            int distance = GetSquareDistance(palette[j], pixels[i]);
            if (distance < nearest) {
                index = j;
                nearest = distance;
            }
        }
        indices[i] = index;
    }

    block[0] = max565;
    block[1] = max565 >> 8 & 0xFF;
    block[2] = min565;
    block[3] = min565 >> 8 & 0xFF;
    block[4] = PackIndices(&indices[0]);
    block[5] = PackIndices(&indices[4]);
    block[6] = PackIndices(&indices[8]);
    block[7] = PackIndices(&indices[12]);
}

// 0x80069060, name descriptive: block with three colors and transparent pixels. The smaller color comes first.
// The colors that are not const follow the public decompilation of the European
// version (TheSoraHD/TheLastStoryDecomp, CC0).
void EncodeDxt1Block3(unsigned short min565, unsigned short max565, Rgb& min, Rgb& max, const Rgba* pixels,
                        unsigned char* block) {
    Rgb palette[4];
    palette[0] = min;
    palette[1] = max;
    palette[2].r = palette[0].r / 2 + palette[1].r / 2;
    palette[2].g = palette[0].g / 2 + palette[1].g / 2;
    palette[2].b = palette[0].b / 2 + palette[1].b / 2;
    palette[3] = Rgb(0, 0, 0);

    unsigned char indices[16];
    for (int i = 0; i < 16; i++) {
        if (pixels[i].a < 127) {
            indices[i] = 3;
        } else {
            int index = 0;
            int nearest = GetSquareDistance(palette[0], pixels[i]);
            for (int j = 1; j < 3; j++) {
                int distance = GetSquareDistance(palette[j], pixels[i]);
                if (distance < nearest) {
                    index = j;
                    nearest = distance;
                }
            }
            indices[i] = index;
        }
    }

    block[0] = min565;
    block[1] = min565 >> 8 & 0xFF;
    block[2] = max565;
    block[3] = max565 >> 8 & 0xFF;
    block[4] = PackIndices(&indices[0]);
    block[5] = PackIndices(&indices[4]);
    block[6] = PackIndices(&indices[8]);
    block[7] = PackIndices(&indices[12]);
}

// Exchanges two colors channel by channel (inlined in 0x80069288). The name is descriptive.
inline void SwapColor(Rgb& a, Rgb& b) {
    Rgb t;
    t.r = a.r;
    t.g = a.g;
    t.b = a.b;
    a.r = b.r;
    a.g = b.g;
    a.b = b.b;
    b.r = t.r;
    b.g = t.g;
    b.b = t.b;
}

// 0x80069288, name descriptive: one block of 4 x 4 pixels
void EncodeDxt1Block(const Rgba* pixels, unsigned char* block) {
    Rgb min(pixels[0]);
    Rgb max(pixels[0]);
    bool isTransparent = false;
    for (int i = 1; i < 16; i++) {
        min.r = pixels[i].r < min.r ? pixels[i].r : min.r;
        min.g = pixels[i].g < min.g ? pixels[i].g : min.g;
        min.b = pixels[i].b < min.b ? pixels[i].b : min.b;
        max.r = pixels[i].r > max.r ? pixels[i].r : max.r;
        max.g = pixels[i].g > max.g ? pixels[i].g : max.g;
        max.b = pixels[i].b > max.b ? pixels[i].b : max.b;
        isTransparent = isTransparent || pixels[i].a < 127;
    }

    unsigned short min565 = ToRgb565(min);
    unsigned short max565 = ToRgb565(max);
    if (min565 > max565) {
        std::swap(min565, max565);
        SwapColor(min, max);
    } else if (min565 == max565) {
        isTransparent = true;
    }

    if (isTransparent) {
        EncodeDxt1Block3(min565, max565, min, max, pixels, block);
    } else {
        EncodeDxt1Block4(min565, max565, min, max, pixels, block);
    }
}

// 0x8006945C: the whole texture; the source has the order red, green, blue, alpha
void EncodeDxt1(const unsigned char* pixels, int width, int height, unsigned char* blocks) {
    int blockCountX = width / 4;
    int blockCountY = height / 4;
    int stride = width * 4;
    for (int y = 0; y < blockCountY; y++) {
        for (int x = 0; x < blockCountX; x++) {
            Rgba block[16];
            int line = y * 4 * stride + x * 16;
            Rgba* pixel = block;
            for (int i = 0; i < 4; i++) {
                int position = line;
                for (int j = 0; j < 4; j++) {
                    // The game writes every pixel twice, first as black.
                    pixel->r = 0;
                    pixel->g = 0;
                    pixel->b = 0;
                    pixel->a = pixels[position + 3];
                    pixel->r = pixels[position];
                    pixel->g = pixels[position + 1];
                    pixel->b = pixels[position + 2];
                    pixel->a = pixels[position + 3];
                    position += 4;
                    pixel++;
                }
                line += stride;
            }
            EncodeDxt1Block(block, blocks);
            blocks += 8;
        }
    }
}
