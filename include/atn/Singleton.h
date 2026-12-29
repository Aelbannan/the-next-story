#ifndef ATN_SINGLETON_H
#define ATN_SINGLETON_H

namespace atn {

// Empty base known from RTTI (atn::Singleton<Event::BehaviorFollow>). The object is a local static: 0x8010D98C holds
// the guard and the registration of the destructor for each of the three classes.
// The name of the function is descriptive.
template <typename T>
class Singleton {
public:
    ~Singleton() {}  // empty, but the destructor of the derived classes is registered (0x8010DA94)

    static T* GetInstance() {
        static T instance;
        return &instance;
    }
};

}  // namespace atn

#endif  // ATN_SINGLETON_H
