#ifndef ATN_SINGLETON_NO_STATIC_H
#define ATN_SINGLETON_NO_STATIC_H

#include "MemoryTag.h"

namespace atn {

// Empty base known from RTTI (atn::SingletonNoStatic<MP::PacketPackMP>). The pointer belongs to the class itself: those
// of the classes of Event::ActionProcessor are in the order of the classes (0x8087F8B0). The two functions are inlined
// in Event::CreateProcessors and DeleteProcessors, their names are descriptive. The place of their strings in .sdata
// (0x8087E17C) shows that they are members of the template.
template <typename T>
class SingletonNoStatic {
public:
    static void Create() {
        if (T::instance_ == 0) {
            T::instance_ = new (MEMORY_TAG_1, "", "", 0) T;
        }
    }
    // 0x804D6684 for atn::net::Ranking: it stands among the instances of templates, not among the getters that are
    // written in a class.
    static T* GetInstance() { return T::instance_; }
    static void Delete() {
        if (T::instance_ != 0) {
            delete T::instance_;
            T::instance_ = 0;
        }
    }
};

}  // namespace atn

#endif  // ATN_SINGLETON_NO_STATIC_H
