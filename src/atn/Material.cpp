#include "atn/Material.h"

#include "atn/ShaderManager.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "atn/Color.h"
#include "atn/Crc.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleVector.h"
#include "atn/StringUtil.h"
#include "std/algorithm_more.h"
#include "atn/StateConvert.h"

extern "C" const char* FindToken(const char* text, const char* delimiters, int* length) {
    int count = 0;
    const char* start = text;
    while (*start != 0 && strchr(delimiters, *start) != 0) {
        start++;
    }
    const char* end = start;
    while (*end != 0 && strchr(delimiters, *end) == 0) {
        end++;
        count++;
    }
    *length = count;
    if (count == 0) {
        return 0;
    }
    return start;
}

namespace atn {

// Words of the text file. The names of the tables are descriptive.
static const char* const PARAM_NAMES[] = {
    "Name",      "Shader",   "MatColor", "AmbColor",   "MatSrc",    "SpecSrc",   "AmbSrc",    "SpecColor",
    "SpecPower", "Fog",      "Culling",  "ShadowGen",  "ShadowRe",  "PE",        "Lighting",  "Brightness",
    "RegColor1", "RegColor2", "RegColor3", "Animation", "Shadow",   "SortPriority", 0,
};

// Numbers in PARAM_NAMES, named after its texts.
enum {
    PARAM_NAME = 0, PARAM_SHADER = 1, PARAM_MAT_COLOR = 2, PARAM_AMB_COLOR = 3, PARAM_MAT_SRC = 4, PARAM_SPEC_SRC = 5,
    PARAM_AMB_SRC = 6, PARAM_SPEC_COLOR = 7, PARAM_SPEC_POWER = 8, PARAM_FOG = 9, PARAM_CULLING = 10,
    PARAM_SHADOW_GEN = 11, PARAM_SHADOW_RE = 12, PARAM_PE = 13, PARAM_LIGHTING = 14, PARAM_BRIGHTNESS = 15,
    PARAM_REG_COLOR1 = 16, PARAM_REG_COLOR2 = 17, PARAM_REG_COLOR3 = 18, PARAM_ANIMATION = 19, PARAM_SHADOW = 20,
    PARAM_SORT_PRIORITY = 21
};

static const char* const COLOR_SOURCE_NAMES[] = {"VtxColor", "Material"};

// Numbers in COLOR_SOURCE_NAMES, named after its texts.
enum { COLOR_SOURCE_VTX_COLOR = 0, COLOR_SOURCE_MATERIAL = 1 };

static const char* MODE_NAMES[] = {
    "Custom",      "Opacity",             "OpacityNoZ", "Semi",     "SemiZPrePass", "SemiZ",
    "SemiPickOut", "SemiPickOutZPrePass", "PickOut",    "Multiply", "Screen",       "Subtract",
    "Subtract2",   "Add",                 0,
};

static const char* const TEXTURE_PARAM_NAMES[] = {
    "\t\tname",    "\t\tscale",    "\t\trot",    "\t\ttrans",    "\t\twrapU",    "\t\twrapV", "\t\tmirrorU",
    "\t\tmirrorV", "\t\tindScale", "\t\tindRot", "\t\tintTrans", "\t\tindTrans", "\t\tuvset", "\t\treflectivity",
    "\t\tchannel",
};

// Numbers in TEXTURE_PARAM_NAMES, named after its texts ("intTrans" is a slip for "indTrans", both do the same).
enum {
    TEXTURE_PARAM_NAME = 0, TEXTURE_PARAM_SCALE = 1, TEXTURE_PARAM_ROT = 2, TEXTURE_PARAM_TRANS = 3,
    TEXTURE_PARAM_WRAP_U = 4, TEXTURE_PARAM_WRAP_V = 5, TEXTURE_PARAM_MIRROR_U = 6, TEXTURE_PARAM_MIRROR_V = 7,
    TEXTURE_PARAM_IND_SCALE = 8, TEXTURE_PARAM_IND_ROT = 9, TEXTURE_PARAM_INT_TRANS = 10, TEXTURE_PARAM_IND_TRANS = 11,
    TEXTURE_PARAM_UVSET = 12, TEXTURE_PARAM_REFLECTIVITY = 13, TEXTURE_PARAM_CHANNEL = 14
};

static const char* TEXTURE_NAMES[] = {
    "TexColor1",       "TexColor2",       "TexColor3",         "TexAlpha1",         "TexAlpha2",     "TexSpec1",
    "TexSpecProj1",    "TexDiffuseProj1", "TexEmboss1",        "TexEmboss2",        "TexAmbientMap1", "TexLightMap1",
    "TexEnvironment1", "TexLightSurround1", "TexLightSurround2", "TexWaterProj1",   "TexWaterProj2", "TexWaterEmboss1",
    "TexWaterEmboss2", "TexSlimeEdge1",   "TexReflect1",       "TexFrameBuffer1",   "TexOutlineMask1", 0,
};

static const char* const SPACES = " \n\r";
static const char* const SEPARATORS = " ,=\n\r";

const float MaterialTexture::SCALE_X = 1.0f;
const float MaterialTexture::SCALE_Y = 1.0f;
const float MaterialTexture::ROTATE = 0.0f;
const float MaterialTexture::TRANS_X = 0.0f;
const float MaterialTexture::TRANS_Y = 0.0f;

// Index of a word in a table that ends with a null pointer, or -1.
static inline int FindName(const char* const* names, const char* text, int length) {
    for (int i = 0; names[i] != 0; i++) {
        int nameLength = strlen(names[i]);
        if (nameLength == length && strncmp(text, names[i], length) == 0) {
            return i;
        }
    }
    return -1;
}

// Number of a color channel from its letter.
static inline int GetChannelNo(char letter) {
    switch (letter) {
        case 'R':
        case 'r':
            return 0;
        case 'G':
        case 'g':
            return 1;
        case 'B':
        case 'b':
            return 2;
        case 'A':
        case 'a':
            return 3;
    }
    return 0;
}

MaterialTexture::MaterialTexture(int type)
    : mTexture(0), mTransform(0), mIndTransform(0), mType(type), mOwnsTexture(0), mWrapS(0), mWrapT(0), mMinFilter(1),
      mMagFilter(1) {}

MaterialTexture::~MaterialTexture() {
    DeleteTransforms();
    DeleteTexture();
}

void MaterialTexture::CopyTransforms(const MaterialTexture& other) {
    DeleteTransforms();
    if (other.mTransform != 0) {
        mTransform = new (MEMORY_TAG_6, "", "", 0) TextureParam(*other.mTransform);
    }
    if (other.mIndTransform != 0) {
        mIndTransform = new (MEMORY_TAG_6, "", "", 0) TextureParam(*other.mIndTransform);
    }
}

MaterialTexture& MaterialTexture::operator=(const MaterialTexture& other) {
    mMagFilter = other.mMagFilter;
    mMinFilter = other.mMinFilter;
    mName = other.mName;
    mOwnsTexture = other.mOwnsTexture;
    mTexture = other.mTexture;
    mType = other.mType;
    mWrapS = other.mWrapS;
    mWrapT = other.mWrapT;
    CopyTransforms(other);
    return *this;
}

void MaterialTexture::InitFromChunk(const MaterialChunk* chunk, int index) {
    mType = FindType(chunk->mTextureNames[index]);
    SetScaleX(chunk->mTexMatrices[index]->mScaleX);
    SetScaleY(chunk->mTexMatrices[index]->mScaleY);
    SetRotate(chunk->mTexMatrices[index]->mRotate);
    SetTransX(chunk->mTexMatrices[index]->mTransX);
    SetTransY(chunk->mTexMatrices[index]->mTransY);
    for (int i = 0; i < chunk->mIndCount; i++) {
        if (index == chunk->mIndStages[i].mTexture) {
            SetIndScaleX(chunk->mIndMatrices[i].mScaleX);
            SetIndScaleY(chunk->mIndMatrices[i].mScaleY);
            SetIndRotate(chunk->mIndMatrices[i].mRotate);
            SetIndTransX(chunk->mIndMatrices[i].mTransX);
            SetIndTransY(chunk->mIndMatrices[i].mTransY);
        }
    }
    mWrapS = chunk->mTexMaps[index]->mWrapS;
    mWrapT = chunk->mTexMaps[index]->mWrapT;
    mMinFilter = chunk->mTexMaps[index]->mMinFilter;
    mMagFilter = chunk->mTexMaps[index]->mMagFilter;
}

TextureType MaterialTexture::FindType(const char* name) {
    return (TextureType)FindName(TEXTURE_NAMES, name, strlen(name));
}

void MaterialTexture::UpdateTexObj() {
    if (mTexture != 0 && mTexture->IsValid()) {
        int minFilter;
        GXTexObj* object = mTexture->GetTexObj();
        GXInitTexObjWrapMode(object, (GXTexWrapMode)mWrapS, (GXTexWrapMode)mWrapT);
        minFilter = mMinFilter;
        int magFilter = mMagFilter;
        int maxLod = mTexture->GetNumMipLevels() - 1;
        if (maxLod > 0) {
            switch (minFilter) {
                case GX_NEAR:
                    minFilter = GX_NEAR_MIP_LIN;
                    break;
                case GX_LINEAR:
                    minFilter = GX_LIN_MIP_LIN;
                    break;
            }
        }
        int anisotropy = 0;
        int edgeLod = 0;
        if (maxLod > 0) {
            anisotropy = RenderConfig::instance_->mTexAnisotropy;
            if (anisotropy != 0) {
                edgeLod = RenderConfig::instance_->mTexEdgeFilter;
            }
        }
        float lodBias = RenderConfig::instance_->mTexMipBias;
        GXInitTexObjLOD(object, (GXTexFilter)minFilter, (GXTexFilter)magFilter, 0.0f, maxLod,
                        lodBias, GX_FALSE, edgeLod, (GXAnisotropy)anisotropy);
    }
}

const char* MaterialTexture::ReadText(const char* file, Material* material, const char* text) {
    int length = 0;
    int wrapU = 0;
    int wrapV = 0;
    int mirrorU = 0;
    int mirrorV = 0;
    text = FindToken(text, SEPARATORS, &length);
    while (text[0] == '\t' && text[1] == '\t') {
        if (text[2] == 'M' && text[3] == 'B' && text[4] == '_') {
            text += length;
            text = FindToken(text, SEPARATORS, &length);
        } else {
            switch (FindName(TEXTURE_PARAM_NAMES, text, length)) {
                case TEXTURE_PARAM_NAME:
                    if (text[length + 1] == '\n' || text[length + 1] == '\r') {
                        mName.Set("");
                    } else {
                        text += length;
                        text = FindToken(text, SEPARATORS, &length);
                        mName.Set(text, length);
                        std::string extension = FileGetExtension(mName.c_str());
                        if (extension != "") {
                            mName.Set(text, length - (extension.length() + 1));
                        }
                    }
                    break;
                case TEXTURE_PARAM_SCALE:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetScaleX(atof(text));
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetScaleY(atof(text));
                    break;
                case TEXTURE_PARAM_ROT:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetRotate(atof(text));
                    break;
                case TEXTURE_PARAM_TRANS:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetTransX(atof(text));
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetTransY(atof(text));
                    break;
                case TEXTURE_PARAM_WRAP_U:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    wrapU = atoi(text) == 1;
                    break;
                case TEXTURE_PARAM_WRAP_V:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    wrapV = atoi(text) == 1;
                    break;
                case TEXTURE_PARAM_MIRROR_U:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    mirrorU = atoi(text) == 1;
                    break;
                case TEXTURE_PARAM_MIRROR_V:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    mirrorV = atoi(text) == 1;
                    break;
                case TEXTURE_PARAM_IND_SCALE:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetIndScaleX(atof(text));
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetIndScaleY(atof(text));
                    break;
                case TEXTURE_PARAM_IND_ROT:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetIndRotate(atof(text));
                    break;
                case TEXTURE_PARAM_INT_TRANS:
                case TEXTURE_PARAM_IND_TRANS:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetIndTransX(atof(text));
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    SetIndTransY(atof(text));
                    break;
                case TEXTURE_PARAM_UVSET:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    break;
                case TEXTURE_PARAM_REFLECTIVITY:
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    material->mReflectivity = 255.0f * atof(text);
                    break;
                case TEXTURE_PARAM_CHANNEL: {
                    text += length;
                    text = FindToken(text, SEPARATORS, &length);
                    Material::ColorSwapParams colorSwap;
                    colorSwap = material->GetColorSwap();
                    if (length == 1) {
                        int no = GetChannelNo(text[0]);
                        if (mType == TEXTURE_TYPE_ALPHA1) {
                            colorSwap.a = no;
                        } else {
                            colorSwap.r = colorSwap.g = colorSwap.b = no;
                        }
                    } else if (length == 3) {
                        colorSwap.r = GetChannelNo(text[0]);
                        colorSwap.g = GetChannelNo(text[1]);
                        colorSwap.b = GetChannelNo(text[2]);
                    } else if (length == 4) {
                        colorSwap.r = GetChannelNo(text[0]);
                        colorSwap.g = GetChannelNo(text[1]);
                        colorSwap.b = GetChannelNo(text[2]);
                        colorSwap.a = GetChannelNo(text[3]);
                    }
                    material->SetColorSwap(colorSwap);
                    break;
                }
            }
        }
        text += length;
        text = FindToken(text, SEPARATORS, &length);
    }

    mWrapS = 0;
    if (wrapU != 0) {
        mWrapS = 1;
    } else if (mirrorU != 0) {
        mWrapS = 2;
    }
    mWrapT = 0;
    if (wrapV != 0) {
        mWrapT = 1;
    } else if (mirrorV != 0) {
        mWrapT = 2;
    }
    return text;
}

void MaterialTexture::LoadTexture(const char* name, int wait) {
    DeleteTexture();
    mOwnsTexture = 1;
    mTexture = new (MEMORY_TAG_6, "", "", 0) Texture;
    if (wait != 0) {
        mTexture->LoadRequestWait(name);
    } else {
        mTexture->LoadRequest(name);
    }
}

void MaterialTexture::OnChange(void* listener, void* value) {
    ((MaterialTexture*)listener)->UpdateTexObj();
}

void MaterialTexture::AddMindows(MindowsFolder* parent) {
    char name[256];
    sprintf(name, "%s", TEXTURE_NAMES[mType]);
    MindowsFolder* folder = parent->AddFolder(name);
    // BUG: both transforms can be missing, then these addresses are near 0.
    folder->AddFloat("ScaleX", &mTransform->mScaleX, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("ScaleY", &mTransform->mScaleY, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("Rot", &mTransform->mRotate, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("TranxX", &mTransform->mTransX, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("TransY", &mTransform->mTransY, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("IndScaleX", &mIndTransform->mScaleX, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("IndScaleY", &mIndTransform->mScaleY, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("IndRot", &mIndTransform->mRotate, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("IndTranxX", &mIndTransform->mTransX, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    folder->AddFloat("IndTransY", &mIndTransform->mTransY, -1000.0f, 1000.0f, 0.01f, OnChange, this);
    // BUG: both are bytes, but the menu reads and writes an int there.
    folder->AddInt("WrapU", (int*)&mWrapS, 0, 2, 1, OnChange, this);
    folder->AddInt("WrapV", (int*)&mWrapT, 0, 2, 1, OnChange, this);
}

Material::MaterialAnimation::MaterialAnimation()
    : mType(-1), mTexture(0), mScaleX(0.0f), mScaleY(0.0f), mRotate(0.0f), mTransX(0.0f), mTransY(0.0f),
      mIndScaleX(0.0f), mIndScaleY(0.0f), mIndRotate(0.0f), mIndTransX(0.0f), mIndTransY(0.0f),
      mWaveX(0.0f, 0.0f, 0.0f), mWaveY(0.0f, 0.0f, 0.0f), mTimeX(0.0f), mTimeY(0.0f), mHasInd(0), mHasWave(0) {}

Material::Material(Shader* shader)
    : mNameCrc(0), mShaderCrc(0), mShader(shader), mTextures(0), mAnimations(0),
      mMatColor(ToGXColor(Color(1.0f, 1.0f, 1.0f, 1.0f))), mAmbColor(ToGXColor(Color(1.0f, 1.0f, 1.0f, 1.0f))),
      mSpecColor(ToGXColor(Color(1.0f, 1.0f, 1.0f, 1.0f))), mSpecPower(0.0f), mBrightness(0),
      mReflectivity(0), mUnk40(0), mSortPriority(0), mFlags(0), mPass(0), mTextureNum(0), mAnimationNum(0),
      mLighting(-1), mMode(MODE_CUSTOM), mMatSrc(0), mSpecSrc(0), mAmbSrc(0), mSpecAmbSrc(0) {
    for (int i = 0; i < 3; i++) {
        mRegColor[i].r = mMatColor.r;
        mRegColor[i].g = mMatColor.g;
        mRegColor[i].b = mMatColor.b;
        mRegColor[i].a = 0;
    }
    mState.mAlphaTest = 0;
    mState.mAlphaFunc = GX_ALWAYS;
    mState.mAlphaRef = 0;
    SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
    mState.mCullBack = 1;
    mState.mFog = 0;
    SetDepth(1, 2, 1);
    mState.mUpdate = StateBlock::UPDATE_COLOR | StateBlock::UPDATE_ALPHA;
    UpdatePass();
}

Material::~Material() {
    delete[] mTextures;
    delete[] mAnimations;
}

const char* Material::ReadText(const char* file, const char* text, int size) {
    char name[256];
    char shader[256];
    int length = 0;
    SimpleVector<MaterialTexture> textures;
    SimpleVector<MaterialAnimation> animations;

    const char* p = FindToken(text, SPACES, &length);
    p += length;
    p = FindToken(p, SEPARATORS, &length);
    while (p != 0 && p - text < size && *p == '\t') {
        if (p[1] == 'M' && p[2] == 'B' && p[3] == '_') {
            while (p[length] != '\n') {
                length++;
            }
            while (p[length] == '\n' || p[length] == '\r') {
                length++;
            }
            p += length;
            length = 0;
        } else {
            int param = FindName(PARAM_NAMES, p + 1, length - 1);
            if (param == -1) {
                MaterialTexture texture(FindName(TEXTURE_NAMES, p + 1, length - 1));
                p += length;
                p = texture.ReadText(file, this, p);
                length = 0;
                textures.push_back(texture);
            } else {
                switch (param) {
                    case PARAM_NAME:
                        if (p[length + 1] == '\n' || p[length + 1] == '\r') {
                            strcpy(name, "");
                        } else {
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            memcpy(name, p, length);
                            name[length] = 0;
                            mNameCrc = crc32(name);
                        }
                        break;
                    case PARAM_SHADER:
                        if (p[length + 1] == '\n' || p[length + 1] == '\r') {
                            strcpy(shader, "");
                        } else {
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            memcpy(shader, p, length);
                            shader[length] = 0;
                            mShaderCrc = crc32(shader);
                        }
                        break;
                    case PARAM_MAT_SRC: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        int source = FindName(COLOR_SOURCE_NAMES, p, length);
                        if (source == COLOR_SOURCE_VTX_COLOR) {
                            mMatSrc = GX_SRC_VTX;
                        } else if (source == COLOR_SOURCE_MATERIAL) {
                            mMatSrc = GX_SRC_REG;
                        }
                        break;
                    }
                    case PARAM_SPEC_SRC: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        int source = FindName(COLOR_SOURCE_NAMES, p, length);
                        if (source == COLOR_SOURCE_VTX_COLOR) {
                            mSpecSrc = GX_SRC_VTX;
                        } else if (source == COLOR_SOURCE_MATERIAL) {
                            mSpecSrc = GX_SRC_REG;
                        }
                        break;
                    }
                    case PARAM_AMB_SRC: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        int source = FindName(COLOR_SOURCE_NAMES, p, length);
                        if (source == COLOR_SOURCE_VTX_COLOR) {
                            mAmbSrc = GX_SRC_VTX;
                            mSpecAmbSrc = GX_SRC_VTX;
                        } else if (source == COLOR_SOURCE_MATERIAL) {
                            mAmbSrc = GX_SRC_REG;
                            mSpecAmbSrc = GX_SRC_REG;
                        }
                        break;
                    }
                    case PARAM_MAT_COLOR:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mMatColor.r = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mMatColor.g = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mMatColor.b = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mMatColor.a = 255.0f * atof(p);
                        break;
                    case PARAM_AMB_COLOR:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mAmbColor.r = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mAmbColor.g = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mAmbColor.b = 255.0f * atof(p);
                        break;
                    case PARAM_SPEC_COLOR:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mSpecColor.r = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mSpecColor.g = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mSpecColor.b = 255.0f * atof(p);
                        break;
                    case PARAM_REG_COLOR1:
                    case PARAM_REG_COLOR2:
                    case PARAM_REG_COLOR3: {
                        RegColorNo index = (RegColorNo)(param - PARAM_REG_COLOR1);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mRegColor[index].r = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mRegColor[index].g = 255.0f * atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mRegColor[index].b = 255.0f * atof(p);
                        break;
                    }
                    case PARAM_ANIMATION: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        MaterialAnimation animation;
                        animation.mType = FindName(TEXTURE_NAMES, p, length);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mScaleX = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mScaleY = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mRotate = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mTransX = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mTransY = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mIndScaleX = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mIndScaleY = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mIndRotate = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mIndTransX = atof(p);
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        animation.mIndTransY = atof(p);
                        animation.mHasInd = 0.0f != animation.mIndScaleX || 0.0f != animation.mIndScaleY ||
                                            0.0f != animation.mIndRotate || 0.0f != animation.mIndTransX ||
                                            0.0f != animation.mIndTransY;
                        if (p[length] == ',') {
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveX.x = atof(p);
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveX.y = atof(p);
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveX.z = atof(p);
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveY.x = atof(p);
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveY.y = atof(p);
                            p += length;
                            p = FindToken(p, SEPARATORS, &length);
                            animation.mWaveY.z = atof(p);
                            animation.mHasWave = 0.0f != animation.mWaveX.x || 0.0f != animation.mWaveX.y ||
                                                 0.0f != animation.mWaveX.z || 0.0f != animation.mWaveY.x ||
                                                 0.0f != animation.mWaveY.y || 0.0f != animation.mWaveY.z;
                        }
                        animations.push_back(animation);
                        break;
                    }
                    case PARAM_SPEC_POWER:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mSpecPower = atof(p);
                        break;
                    case PARAM_BRIGHTNESS: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        float brightness = atof(p);
                        mBrightness = GX_CS_SCALE_1;
                        if (brightness < 1.0f) {
                            mBrightness = GX_CS_DIVIDE_2;
                        } else if (brightness > 1.0f) {
                            if (brightness < 4.0f) {
                                mBrightness = GX_CS_SCALE_2;
                            } else {
                                mBrightness = GX_CS_SCALE_4;
                            }
                        }
                        break;
                    }
                    case PARAM_FOG:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mState.mFog = std::string("ON") == std::string(p, length);
                        break;
                    case PARAM_CULLING:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        SetCullBack(std::string("front") == std::string(p, length));
                        break;
                    case PARAM_SHADOW_GEN:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        break;
                    case PARAM_SHADOW_RE:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        break;
                    case PARAM_PE: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        int mode = FindName(MODE_NAMES, p, length);
                        if (mode == MODE_SEMI_Z_PRE_PASS || mode == MODE_SEMI_PICK_OUT_Z_PRE_PASS) {
                            mFlags |= FLAG_Z_PRE_PASS;
                        }
                        if (mode == -1) {
                            char modeName[256];
                            char message[256];
                            mode = MODE_OPACITY;
                            // BUG: no 0 is written behind the name.
                            memcpy(modeName, p, length);
                            sprintf(message, "Unknown PE mode '%s' in '%s'\n", modeName, file);
                            message[255] = 0;
                            ErrorMessage::instance_->AddError(message);
                        }
                        mMode = mode;
                        SetPixelMode(mMode);
                        break;
                    }
                    case PARAM_LIGHTING: {
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        std::string lighting(p, length);
                        mLighting = lighting == "OFF"  ? LIGHTING_OFF
                                    : lighting == "ON" ? LIGHTING_ON
                                                       : LIGHTING_SPECULAR;
                        break;
                    }
                    case PARAM_SHADOW:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        if (std::string("Project") == std::string(p, length)) {
                            mFlags |= FLAG_PROJECT_SHADOW;
                        }
                        break;
                    case PARAM_SORT_PRIORITY:
                        p += length;
                        p = FindToken(p, SEPARATORS, &length);
                        mSortPriority = atoi(p);
                        break;
                }
            }
        }
        p = FindToken(p + length, SEPARATORS, &length);
    }

    std::sort(textures.begin(), textures.end());
    mTextureNum = textures.size();
    mTextures = mTextureNum == 0 ? 0 : new (MEMORY_TAG_6, "", "", 0) MaterialTexture[mTextureNum];
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i] = textures[i];
    }
    mAnimationNum = animations.size();
    mAnimations = mAnimationNum == 0 ? 0 : new (MEMORY_TAG_6, "", "", 0) MaterialAnimation[mAnimationNum];
    for (int i = 0; i < mAnimationNum; i++) {
        mAnimations[i] = animations[i];
        mAnimations[i].mTexture = FindTexture(mAnimations[i].mType);
    }
    AddShaderSuffix(shader);
    UpdatePass();
    return p;
}

void Material::SetPixelMode(int mode) {
    switch (mode) {
        case MODE_CUSTOM:
            break;
        case MODE_OPACITY:
            mState.mAlphaTest = 0;
            mState.mBlend = 0;
            SetDepth(1, 2, 1);
            break;
        case MODE_OPACITY_NO_Z:
            mState.mAlphaTest = 0;
            mState.mBlend = 0;
            SetDepth(1, 2, 0);
            break;
        case MODE_SEMI:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
            SetDepth(1, 2, 0);
            break;
        case MODE_SEMI_Z_PRE_PASS:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
            SetDepth(1, 3, 0);
            break;
        case MODE_SEMI_Z:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
            SetDepth(1, 2, 1);
            break;
        case MODE_SEMI_PICK_OUT:
            SetAlphaTest(GX_GREATER, 0);
            SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
            SetDepth(1, 2, 0);
            break;
        case MODE_SEMI_PICK_OUT_Z_PRE_PASS:
            SetAlphaTest(GX_GREATER, 0);
            SetBlend(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
            SetDepth(1, 3, 0);
            break;
        case MODE_PICK_OUT:
            mState.mBlend = 0;
            SetAlphaTest(GX_GREATER, 128);
            SetDepth(1, 2, 1);
            break;
        case MODE_ADD:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_SRCALPHA, GX_BL_ONE);
            SetDepth(1, 2, 0);
            break;
        case MODE_MULTIPLY:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_ZERO, GX_BL_SRCCLR);
            SetDepth(1, 2, 0);
            break;
        case MODE_SCREEN:
            mState.mAlphaTest = 0;
            // BUG: mBlendSrc has three bits, 9 (GX_BL_INVDSTCLR) becomes 1 (GX_BL_ONE).
            SetBlend(9, GX_BL_ONE);
            SetDepth(1, 2, 0);
            break;
        case MODE_SUBTRACT:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_ZERO, GX_BL_INVSRCALPHA);
            SetDepth(1, 2, 0);
            break;
        case MODE_SUBTRACT2:
            mState.mAlphaTest = 0;
            SetBlend(GX_BL_ZERO, GX_BL_INVSRCCLR);
            SetDepth(1, 2, 0);
            break;
    }
    mMode = mode;
    UpdatePass();
}

void Material::InitFromChunk(const MaterialChunk* chunk) {
    int func = ToGXCompare(chunk->mDepthFunc);
    mState.mDepthTest = chunk->mDepthTest;
    mState.mDepthFunc = func;
    mState.mDepthWrite = chunk->mDepthWrite;
    int src = ToGXBlendFactor(chunk->mBlendSrc);
    int dst = ToGXBlendFactor(chunk->mBlendDst);
    if (chunk->mBlendEnabled != 0 || chunk->mBlendMode == 1) {
        SetBlend(src, dst);
    } else {
        mState.mBlend = 0;
    }
    int alphaFunc = GX_ALWAYS;
    switch (chunk->mAlphaFunc) {
        case 0:
            alphaFunc = GX_NEVER;
            break;
        case 1:
            alphaFunc = GX_LESS;
            break;
        case 2:
            alphaFunc = GX_LEQUAL;
            break;
        case 3:
            alphaFunc = GX_EQUAL;
            break;
        case 4:
            alphaFunc = GX_GREATER;
            break;
        case 5:
            alphaFunc = GX_GEQUAL;
            break;
        case 6:
            alphaFunc = GX_NEQUAL;
            break;
        case 7:
            alphaFunc = GX_ALWAYS;
            break;
    }
    SetAlphaTest(alphaFunc, chunk->mAlphaRef);
    UpdatePass();
}

void Material::UpdateAnimations(float time) {
    MaterialTexture* texture;
    float x, y, width, height;
    for (int i = 0; i < mAnimationNum; i++) {
        MaterialAnimation& animation = mAnimations[i];
        texture = animation.mTexture;
        if (texture == 0) {
            continue;
        }
        x = texture->GetTransX() + animation.mTransX * RenderConfig::Order()->GetFrameStep();
        width = texture->GetScaleX();
        if (animation.mHasWave) {
            animation.mTimeX = fmodf(animation.mTimeX + time, 6.2831855f / animation.mWaveX.y);
            float wave = animation.mWaveX.x * (float)sin(animation.mWaveX.y * animation.mTimeX + animation.mWaveX.z);
            x += wave;
        }
        if (x < 0.0f) {
            x += width;
        }
        if (x > width) {
            x -= width;
        }
        texture->SetTransX(x);

        y = texture->GetTransY() + animation.mTransY * RenderConfig::Order()->GetFrameStep();
        height = texture->GetScaleY();
        if (animation.mHasWave) {
            animation.mTimeY = fmodf(animation.mTimeY + time, 6.2831855f / animation.mWaveY.y);
            float wave = animation.mWaveY.x * (float)sin(animation.mWaveY.y * animation.mTimeY + animation.mWaveY.z);
            y += wave;
        }
        if (y < 0.0f) {
            y += height;
        }
        if (y > height) {
            y -= height;
        }
        texture->SetTransY(y);

        if (animation.mHasInd) {
            x = texture->GetIndTransX() + animation.mIndTransX * RenderConfig::Order()->GetFrameStep();
            if (x < 0.0f) {
                x += texture->GetIndScaleX();
            }
            if (x > texture->GetIndScaleX()) {
                x -= texture->GetIndScaleX();
            }
            texture->SetIndTransX(x);

            y = texture->GetIndTransY() + animation.mIndTransY * RenderConfig::Order()->GetFrameStep();
            if (y < 0.0f) {
                y += texture->GetIndScaleY();
            }
            if (y > texture->GetIndScaleY()) {
                y -= texture->GetIndScaleY();
            }
            texture->SetIndTransY(y);
        }
    }
}

int Material::GetTextureNo(int type) const {
    for (int i = 0; i < mTextureNum; i++) {
        int textureType = mTextures[i].mType;
        if (textureType == type) {
            return i;
        }
        if (textureType > type) {
            return -1;
        }
    }
    return -1;
}

MaterialTexture* Material::GetTextureByType(int type) const {
    for (int i = 0; i < mTextureNum; i++) {
        int textureType = mTextures[i].mType;
        if (textureType == type) {
            return &mTextures[i];
        }
        if (textureType > type) {
            return 0;
        }
    }
    return 0;
}

void Material::CopyParams(const Material* other) {
    mNameCrc = other->mNameCrc;
    mMatSrc = other->mMatSrc;
    mSpecSrc = other->mSpecSrc;
    mAmbSrc = other->mAmbSrc;
    mSpecAmbSrc = other->mSpecAmbSrc;
    mMatColor = other->mMatColor;
    mAmbColor = other->mAmbColor;
    mSpecColor = other->mSpecColor;
    mRegColor[0] = other->mRegColor[0];
    mRegColor[1] = other->mRegColor[1];
    mRegColor[2] = other->mRegColor[2];
    mSpecPower = other->mSpecPower;
    mMode = other->mMode;
    mBrightness = other->mBrightness;
    mLighting = other->mLighting;
    mTextureNum = other->mTextureNum;
    mTextures = new (MEMORY_TAG_6, "", "", 0) MaterialTexture[mTextureNum];
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i].CopyData(*other->GetTexture(i));
    }
    mAnimationNum = other->mAnimationNum;
    mAnimations = mAnimationNum == 0 ? 0 : new (MEMORY_TAG_6, "", "", 0) MaterialAnimation[mAnimationNum];
    for (int i = 0; i < mAnimationNum; i++) {
        mAnimations[i] = other->mAnimations[i];
        mAnimations[i].mTexture = FindTexture(mAnimations[i].mType);
    }
    mReflectivity = other->mReflectivity;
    mColorSwap = other->mColorSwap;
    mState = other->mState;
    mFlags = other->mFlags;
    mPass = other->mPass;
    mSortPriority = other->mSortPriority;
    if (mMode == MODE_CUSTOM) {
        InitFromChunk(mShader->mChunk);
    }
}

void Material::SetTextureNames(const MaterialChunk* chunk) {
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i].mName.Set(chunk->mTextureNames[i]);
    }
}

void Material::LoadTextures(const std::string& path, const boost::function<Texture*(const std::string&)>& find) {
    for (int i = 0; i < mTextureNum; i++) {
        std::string name(mTextures[i].mName.c_str());
        Texture* texture = 0;
        if (find != 0) {
            texture = find(name);
        }
        if (texture != 0) {
            mTextures[i].SetTexture(texture);
        } else if (name != "") {
            char file[256];
            if (name == "bake_tex") {
                sprintf(file, "data/texture/sys_gray.texture");
            } else {
                sprintf(file, "%s/textures/%s.texture", path.c_str(), name.c_str());
            }
            mTextures[i].LoadTexture(file, 0);
        }
    }
}

void Material::AddShaderSuffix(char* shader) {
    if (FindTexture(TEXTURE_TYPE_SPEC1) != 0) {
        strcat(shader, "_Spec");
    }
    if (FindTexture(TEXTURE_TYPE_COLOR2) != 0) {
        strcat(shader, "_MT");
    }
    if (FindTexture(TEXTURE_TYPE_AMBIENT_MAP1) != 0) {
        strcat(shader, "_AMB");
    }
    if (FindTexture(TEXTURE_TYPE_ALPHA1) != 0) {
        strcat(shader, "_Alpha");
    }
    if (FindTexture(TEXTURE_TYPE_LIGHT_MAP1) != 0) {
        strcat(shader, "_LM");
    }
    if (FindTexture(TEXTURE_TYPE_ENVIRONMENT1) != 0) {
        strcat(shader, "_RF");
    }
    if (FindTexture(TEXTURE_TYPE_LIGHT_SURROUND1) != 0) {
        strcat(shader, "_LS");
    }
    if (FindTexture(TEXTURE_TYPE_REFLECT1) != 0) {
        strcat(shader, "_RFX");
    }
    if (FindTexture(TEXTURE_TYPE_FRAME_BUFFER1) != 0) {
        strcat(shader, "_FB");
    }
    if (ShaderManager::instance_->FindShaderLod(shader) == 0) {
        char message[256];
        sprintf(message, "WARNING Shader was not found '%s'\n", shader);
        message[255] = 0;
        ErrorMessage::instance_->AddError(message);
    }
    mShaderCrc = crc32(shader);
    if (RenderConfig::instance_->mSimpleShaders != 0) {
        if (FindTexture(TEXTURE_TYPE_COLOR1) != 0) {
            mShaderCrc = crc32("default");
        } else {
            mShaderCrc = crc32("color");
        }
    }
}

void Material::SetTextureTrans(float x, float y) {
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i].SetTransX(x);
        mTextures[i].SetTransY(y);
    }
}

unsigned int Material::IsTransparent() const {
    return mState.mBlend;
}

void Material::AddMindows(MindowsFolder* parent, const char* name) {
    char title[256];
    if (name != 0) {
        sprintf(title, "%s", name);
    } else {
        sprintf(title, "%s:%08x", mShader->mChunk->mName.get(), mNameCrc);
    }
    title[31] = 0;
    MindowsFolder* folder = parent->AddFolder(title);
    folder->AddUInt("Mat Color", (unsigned int*)&mMatColor, 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddUInt("Spec Color", (unsigned int*)&mSpecColor, 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddUInt("Amb Color", (unsigned int*)&mAmbColor, 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddUInt("Reg0 Color", (unsigned int*)&mRegColor[0], 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddUInt("Reg1 Color", (unsigned int*)&mRegColor[1], 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddUInt("Reg2 Color", (unsigned int*)&mRegColor[2], 0, 0xFFFFFFFF, 1, OnChangeParam, this);
    folder->AddInt("Brightness", &mBrightness, 0, 3, 1, OnChangeParam, this);
    folder->AddInt("Reflectivity", &mReflectivity, 0, 255, 1, OnChangeParam, this);
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i].AddMindows(folder);
    }
    if (mAnimationNum != 0) {
        MindowsFolder* animationsFolder = folder->AddFolder("Animations");
        for (int i = 0; i < mAnimationNum; i++) {
            char animationName[256];
            sprintf(animationName, "%s", TEXTURE_NAMES[mAnimations[i].mType]);
            MindowsFolder* animationFolder = animationsFolder->AddFolder(animationName);
            animationFolder->AddFloat("TransX", &mAnimations[i].mTransX, -100.0f, 100.0f, 0.01f, 0, 0);
            animationFolder->AddFloat("TransY", &mAnimations[i].mTransY, -100.0f, 100.0f, 0.01f, 0, 0);
            animationFolder->AddFloat("IndTransX", &mAnimations[i].mIndTransX, -100.0f, 100.0f, 0.01f, 0, 0);
            animationFolder->AddFloat("IndTransY", &mAnimations[i].mIndTransY, -100.0f, 100.0f, 0.01f, 0, 0);
        }
    }
}

void Material::OnChangeParam(void* listener, void* value) {}

void Material::UpdateTextures() {
    for (int i = 0; i < mTextureNum; i++) {
        mTextures[i].UpdateTexObj();
    }
}

const char* Material::GetSystemTextureFile(int type) {
    switch (type) {
        case TEXTURE_TYPE_SPEC_PROJ1:
            return "data/texture/specular.texture";
        case TEXTURE_TYPE_DIFFUSE_PROJ1:
            return "data/texture/diffuse.texture";
        case TEXTURE_TYPE_AMBIENT_MAP1:
            return "data/texture/sys_white.texture";
        case TEXTURE_TYPE_ENVIRONMENT1:
            return "data/texture/sys_white.texture";
        case TEXTURE_TYPE_LIGHT_SURROUND1:
            return "data/texture/lightsurround.texture";
        case TEXTURE_TYPE_LIGHT_SURROUND2:
            return "data/texture/lightsurround2.texture";
        case TEXTURE_TYPE_WATER_PROJ1:
        case TEXTURE_TYPE_WATER_PROJ2:
            return "data/texture/waterproj.texture";
        case TEXTURE_TYPE_EMBOSS1:
        case TEXTURE_TYPE_EMBOSS2:
        case TEXTURE_TYPE_WATER_EMBOSS1:
        case TEXTURE_TYPE_WATER_EMBOSS2:
            return "data/texture/wateremboss.texture";
        case TEXTURE_TYPE_SLIME_EDGE1:
            return "data/texture/slime_edge.texture";
        case TEXTURE_TYPE_REFLECT1:
        case TEXTURE_TYPE_FRAME_BUFFER1:
        case TEXTURE_TYPE_OUTLINE_MASK1:
            return "data/texture/sys_white.texture";
    }
    return 0;
}

void Material::UpdatePass() {
    int pass = 0;
    if (mState.mBlend) {
        pass |= PASS_TRANSPARENT;
    } else {
        pass |= PASS_OPAQUE;
    }
    if (FindTexture(TEXTURE_TYPE_FRAME_BUFFER1) != 0) {
        pass |= PASS_FRAME_BUFFER;
    }
    if (FindTexture(TEXTURE_TYPE_REFLECT1) != 0) {
        pass |= PASS_REFLECT;
    }
    mPass = pass;
}

}  // namespace atn
