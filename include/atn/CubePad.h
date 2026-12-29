#pragma once
#ifndef ATN_CUBEPAD_H
#define ATN_CUBEPAD_H

namespace atn {

// Controllers of the GameCube, for debugging. The names of the class, Port, Key, On and instance_ are in
// LastWorld_tools.rso (On__Q23atn7CubePadCFQ33atn7CubePad4PortQ33atn7CubePad3Key, instance___Q23atn7CubePad); in the
// link order the file stands between Csv.cpp and Curve.cpp. That 0x8005C220 is On and not Press or Repeat is inferred:
// like Keyboard::On, 0x804D0140 and 0x804D00DC ask with both whether a key is held. The keys are the numbers of the
// bits of PADStatus::button (PAD_TRIGGER_R, PAD_TRIGGER_L); SimpleWindow of the module asks for 8 to decide and 9 to
// cancel, which are the bits of A and B there. The class has more members, of the type PADStatus among them.
class CubePad {
public:
    enum Port { PORT_0, PORT_1, PORT_2, PORT_3 };
    enum Key { KEY_R = 5, KEY_L = 6 };

    bool On(Port port, Key key) const;  // 0x8005C220: is the button held

    static CubePad* instance_;  // 0x8087EEA8

    int mUnk00[2];             // +0x00, never used
    unsigned int mButtons[4];  // +0x08, one bit per button, for each Port
};

}  // namespace atn

#endif  // ATN_CUBEPAD_H
