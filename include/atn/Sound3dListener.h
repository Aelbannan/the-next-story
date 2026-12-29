#pragma once
#ifndef ATN_SOUND3DLISTENER_H
#define ATN_SOUND3DLISTENER_H

#include "atn/Vector3.h"

#include <nw4r/snd/snd_Sound3DListener.h>

namespace atn {

// Position from which the 3D sounds are heard, sizeof 0x88.
class Sound3dListener {
public:
    Sound3dListener();           // 0x800C7DC4
    virtual ~Sound3dListener();  // 0x800C7E70

    void Update(const Vector3& position, const Vector3& rotation);       // 0x800C7F08

    nw4r::snd::Sound3DListener mListener;  // +0x04
    Vector3 mPosition;                     // +0x70
    Vector3 mRotation;                     // +0x7C: only y is used
};

}  // namespace atn

#endif  // ATN_SOUND3DLISTENER_H
