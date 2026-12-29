#include "atn/XSCAObject.h"

#include "MemoryTag.h"
#include "atn/XSCameraAnimation.h"
#include "atn/XSFFile.h"

namespace atn {

// Text of a block: its length and the characters without a terminator. The names are descriptive.
static inline void ReadString(const XSFBlock* block, std::string& result) {
    XSFNode node(block);
    unsigned int length = *(const unsigned int*)node.GetData();
    const char* text = node.GetData() + 4;
    boost::scoped_array<char> buffer(new (MEMORY_TAG_6, "", "", 0) char[length + 1]);
    char* chars = buffer.get();
    chars[length] = 0;
    for (unsigned int i = 0; i < length; i++) {
        chars[i] = *text++;
    }
    result = buffer.get();
}

static inline void ReadStringSwapped(const XSFBlock* block, std::string& result) {
    XSFNode node(block);
    unsigned int length = SwapEndian(*(const unsigned int*)node.GetData());
    const char* text = node.GetData() + 4;
    boost::scoped_array<char> buffer(new (MEMORY_TAG_6, "", "", 0) char[length + 1]);
    char* chars = buffer.get();
    chars[length] = 0;
    for (int i = 0; i < length; i++) {
        chars[i] = *text++;
    }
    result = buffer.get();
}

// Write a float with the other byte order. The name is descriptive.
static inline void SwapEndian(float number, float* result) {
    unsigned int value = *(unsigned int*)&number;
    value = (value >> 24) | (value << 24) | ((value >> 8) & 0xFF00) | ((value << 8) & 0xFF0000);
    *(unsigned int*)result = value;
}

// Round a size down to whole words. The name is descriptive.
static inline unsigned int AlignDown(unsigned int size) {
    size &= ~3;
    return size;
}

// 0x805BD4BC
int XSCAObject::ReadInstances() {
    XSFFile file(mBuffer);
    if (file.mIsValid == 0) {
        return 0;
    }
    if (file.mIsSwapped != 0) {
        mIsSwapped = 1;
    }
    XSFNode root = file.mRoot;
    mCount = root.GetChildNum() - 1;
    mInstances.reserve(mCount);
    XSFNode child = root.GetChild();
    XSFNode node = child.GetNext();  // the animations start behind the first child
    for (unsigned int i = 0; i < mCount; i++) {
        mInstances.push_back(Instance((unsigned char*)node.mBlock, 0));
        node = node.GetNext();
    }
    mNames.reset(new (MEMORY_TAG_6, "", "", 0) std::string[mCount]);
    for (unsigned int i = 0; i < mCount; i++) {
        if (mIsSwapped != 0) {
            ReadStringSwapped((const XSFBlock*)mInstances[i].first, mNames[i]);
        } else {
            ReadString((const XSFBlock*)mInstances[i].first, mNames[i]);
        }
    }
    return 1;
}

// 0x805BDCC0
XSCameraAnimation* XSCAObject::GetInstance(unsigned int index) {
    if (index >= mCount) {
        return 0;
    }
    Instance& instance = mInstances[index];
    if (instance.second != 0) {
        return instance.second;
    }
    const std::string& name = mNames[index];
    if (mIsSwapped != 0) {
        return ReadAnimationSwapped(instance, name);
    }
    return ReadAnimation(instance, name);
}

// Removed by the linker. Reconstructed from the text "basic_string::reserve length_error" at 0x80764055, which only a
// copy of a string gives; the name and body are not proven.
std::string XSCAObject::GetName(unsigned int index) const { return mNames[index]; }

// 0x805BDD20
XSCAObject::XSCAObject(char* buffer) : mBuffer(buffer), mCount(0), mIsValid(0), mIsSwapped(0) {
    mIsValid = ReadInstances();
}

// 0x805BDD78
XSCAObject::~XSCAObject() {
    for (std::vector<Instance>::iterator it = mInstances.begin(); it != mInstances.end(); ++it) {
        if (it->second != 0) {
            delete it->second;
        }
    }
}

// The three numbers at the start of an animation. The names are descriptive.
static inline void ReadHead(const float* data, XSCameraAnimation* animation) {
    float a = data[1];
    float b = data[2];
    float c = data[3];
    animation->SetUnk04(a, b, c);
}

static inline void ReadHeadSwapped(const float* data, XSCameraAnimation* animation) {
    float a;
    float b;
    float c;
    SwapEndian(data[1], &a);
    SwapEndian(data[2], &b);
    SwapEndian(data[3], &c);
    animation->SetUnk04(a, b, c);
}

// Three curves of a vector, one block each. The name is descriptive.
inline void XSCAObject::ReadVector(const XSFNode& node, XSCameraAnimation* animation, XSCameraAnimation::AnimElement x,
                                   XSCameraAnimation::AnimElement y, XSCameraAnimation::AnimElement z) {
    XSFNode child = node.GetChild();
    ReadCurve(child.GetData(), animation, x);
    child = child.GetNext();
    ReadCurve(child.GetData(), animation, y);
    child = child.GetNext();
    ReadCurve(child.GetData(), animation, z);
}

// Three curves of a vector, one block each. The name is descriptive.
inline void XSCAObject::ReadVectorSwapped(const XSFNode& node, XSCameraAnimation* animation,
                                          XSCameraAnimation::AnimElement x,
                                          XSCameraAnimation::AnimElement y, XSCameraAnimation::AnimElement z) {
    XSFNode child = node.GetChild();
    ReadCurveSwapped(child.GetData(), animation, x);
    child = child.GetNext();
    ReadCurveSwapped(child.GetData(), animation, y);
    child = child.GetNext();
    ReadCurveSwapped(child.GetData(), animation, z);
}

// 0x805BDE4C
XSCameraAnimation* XSCAObject::ReadAnimation(Instance& instance, const std::string& name) {
    XSFNode node((const XSFBlock*)instance.first);
    unsigned int length = *(const unsigned int*)node.GetData();
    const char* position = node.GetData() + 4;
    position += (length + 3) & ~3;
    const float* data = (const float*)position;
    XSCameraAnimation* animation = new (MEMORY_TAG_6, "", "", 0) XSCameraAnimation(name.c_str());
    instance.second = animation;
    ReadHead(data, animation);

    node = node.GetChild();
    ReadCurve(node.GetData(), animation, XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW);
    node = node.GetNext();
    ReadVector(node, animation, XSCameraAnimation::ANIM_ELEMENT_POSITION_X, XSCameraAnimation::ANIM_ELEMENT_POSITION_Y,
               XSCameraAnimation::ANIM_ELEMENT_POSITION_Z);
    node = node.GetNext();
    ReadVector(node, animation, XSCameraAnimation::ANIM_ELEMENT_ROTATION_X, XSCameraAnimation::ANIM_ELEMENT_ROTATION_Y,
               XSCameraAnimation::ANIM_ELEMENT_ROTATION_Z);
    node = node.GetNext();
    ReadVector(node, animation, XSCameraAnimation::ANIM_ELEMENT_TARGET_X, XSCameraAnimation::ANIM_ELEMENT_TARGET_Y,
               XSCameraAnimation::ANIM_ELEMENT_TARGET_Z);
    node = node.GetNext();
    ReadVector(node, animation, XSCameraAnimation::ANIM_ELEMENT_10, XSCameraAnimation::ANIM_ELEMENT_11,
               XSCameraAnimation::ANIM_ELEMENT_12);
    animation->CalcLength();
    return animation;
}

// 0x805BE380
XSCameraAnimation* XSCAObject::ReadAnimationSwapped(Instance& instance, const std::string& name) {
    XSFNode node((const XSFBlock*)instance.first);
    unsigned int length = SwapEndian(*(const unsigned int*)node.GetData());
    const char* position = node.GetData() + 4;
    position += (length + 3) & ~3;
    const float* data = (const float*)position;
    XSCameraAnimation* animation = new (MEMORY_TAG_6, "", "", 0) XSCameraAnimation(name.c_str());
    instance.second = animation;
    ReadHeadSwapped(data, animation);

    node = node.GetChild();
    ReadCurveSwapped(node.GetData(), animation, XSCameraAnimation::ANIM_ELEMENT_ANGLE_OF_VIEW);
    node = node.GetNext();
    ReadVectorSwapped(node, animation, XSCameraAnimation::ANIM_ELEMENT_POSITION_X,
                      XSCameraAnimation::ANIM_ELEMENT_POSITION_Y, XSCameraAnimation::ANIM_ELEMENT_POSITION_Z);
    node = node.GetNext();
    ReadVectorSwapped(node, animation, XSCameraAnimation::ANIM_ELEMENT_ROTATION_X,
                      XSCameraAnimation::ANIM_ELEMENT_ROTATION_Y, XSCameraAnimation::ANIM_ELEMENT_ROTATION_Z);
    node = node.GetNext();
    ReadVectorSwapped(node, animation, XSCameraAnimation::ANIM_ELEMENT_TARGET_X,
                      XSCameraAnimation::ANIM_ELEMENT_TARGET_Y, XSCameraAnimation::ANIM_ELEMENT_TARGET_Z);
    node = node.GetNext();
    ReadVectorSwapped(node, animation, XSCameraAnimation::ANIM_ELEMENT_10,
                      XSCameraAnimation::ANIM_ELEMENT_11, XSCameraAnimation::ANIM_ELEMENT_12);
    animation->CalcLength();
    return animation;
}

// 0x805BE900
void XSCAObject::ReadCurveSwapped(const char* data, XSCameraAnimation* animation,
                                  XSCameraAnimation::AnimElement element) {
    unsigned int num = ((const unsigned int*)data)[0];
    unsigned int size = ((const unsigned int*)data)[1];
    const char* position = data + 8;
    num = SwapEndian(num);
    size = SwapEndian(size);
    for (unsigned int i = 0; i < num; i++) {
        const float* key = (const float*)position;
        float data0 = key[0];
        float data1 = key[1];
        float frame;
        float value;
        SwapEndian(data0, &frame);
        SwapEndian(data1, &value);
        if (size > 8) {
            float data2 = key[2];
            float data3 = key[3];
            float data4 = key[4];
            float data5 = key[5];
            float inTangentX;
            float inTangentY;
            float outTangentX;
            float outTangentY;
            SwapEndian(data2, &inTangentX);
            SwapEndian(data3, &inTangentY);
            SwapEndian(data4, &outTangentX);
            SwapEndian(data5, &outTangentY);
            animation->AddKey(element, frame, value, inTangentX, inTangentY,
                              outTangentX, outTangentY);
        } else {
            animation->AddKey(element, frame, value);
        }
        position += AlignDown(size);
    }
}

// 0x805BEA38
void XSCAObject::ReadCurve(const char* data, XSCameraAnimation* animation, XSCameraAnimation::AnimElement element) {
    unsigned int num;
    unsigned int size;
    unsigned int step;
    const char* position;
    num = ((const unsigned int*)data)[0];
    size = ((const unsigned int*)data)[1];
    position = data + 8;
    step = AlignDown(size);
    for (unsigned int i = 0; i < num; i++) {
        const float* key = (const float*)position;
        float frame = key[0];
        float value = key[1];
        if (size > 8) {
            animation->AddKey(element, frame, value, key[2], key[3], key[4], key[5]);
        } else {
            animation->AddKey(element, frame, value);
        }
        position += step;
    }
}

}  // namespace atn
