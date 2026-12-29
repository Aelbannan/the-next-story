#pragma once
#ifndef ATN_XSCAOBJECT_H
#define ATN_XSCAOBJECT_H

#include "atn/XSCameraAnimation.h"
#include "std/basic_string.h"
#include "std/map.h"
#include "std/vector.h"

#include <boost/scoped_array.hpp>

namespace atn {

class XSFNode;

// Contents of an xsca file, sizeof 0x20. The class, GetInstance and the vector with its element type are in
// LastWorld_tools.rso.
// Member names without a source in their comment are descriptive.
class XSCAObject {
public:
    explicit XSCAObject(char* buffer);  // 0x805BDD20
    ~XSCAObject();                      // 0x805BDD78

    // 0x805BDCC0: camera animation by its number, created when it is needed first.
    XSCameraAnimation* GetInstance(unsigned int index);
    std::string GetName(unsigned int index) const;  // removed by the linker, see XSCAObject.cpp

private:
    typedef std::pair<unsigned char*, XSCameraAnimation*> Instance;

    int ReadInstances();  // 0x805BD4BC, name descriptive: reads the list
    XSCameraAnimation* ReadAnimation(Instance& instance, const std::string& name);  // 0x805BDE4C, name descriptive
    // 0x805BE380, name descriptive: the same for a file with the other byte order
    XSCameraAnimation* ReadAnimationSwapped(Instance& instance, const std::string& name);
    // 0x805BE900, name descriptive: with byte order
    void ReadCurveSwapped(const char* data, XSCameraAnimation* animation, XSCameraAnimation::AnimElement element);
    // 0x805BEA38, name descriptive: reads one curve
    void ReadCurve(const char* data, XSCameraAnimation* animation, XSCameraAnimation::AnimElement element);

    // Inlined in XSCAObject::ReadAnimation and ReadAnimationSwapped.
    void ReadVector(const XSFNode& node, XSCameraAnimation* animation, XSCameraAnimation::AnimElement x,
                    XSCameraAnimation::AnimElement y, XSCameraAnimation::AnimElement z);
    void ReadVectorSwapped(const XSFNode& node, XSCameraAnimation* animation, XSCameraAnimation::AnimElement x,
                           XSCameraAnimation::AnimElement y, XSCameraAnimation::AnimElement z);

    char* mBuffer;                     // +0x00
    unsigned int mCount;               // +0x04
    int mIsValid;                      // +0x08: result of XSCAObject::ReadInstances
    int mIsSwapped;                    // +0x0C
    std::vector<Instance> mInstances;  // +0x10: the block of the file and its animation
    boost::scoped_array<std::string> mNames;  // +0x1C
};

}  // namespace atn

#endif  // ATN_XSCAOBJECT_H
