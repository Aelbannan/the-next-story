#ifndef EVENT_PUPPETEER_H
#define EVENT_PUPPETEER_H

#include <new>
#include "atn/Matrix3x4.h"
#include "atn/Task.h"

namespace Event {

class Sequence;

// Runs a character or a model for an event: updates and draws it only while the sequence plays or pauses. sizeof 0xC0
// (0x8000DDA0). The member names are descriptive.
template <typename T>
class Puppeteer : public atn::Task {
public:
    Puppeteer(Sequence* sequence, T* object);

    virtual ~Puppeteer() {}
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    // Weak at 0x8000DDA0 for CharaTask, inlined in Event::Actor::SetModel for atn::Model. The name is descriptive.
    static Puppeteer* SetTask(Sequence* sequence, T* object) {
        return new (MEMORY_TAG_4, "", "", 0) Puppeteer(sequence, object);
    }

    T* GetObject() { return mObject; }  // 0x8000DE3C, the name is descriptive
    void SetVisible(int visible) { mVisible = visible ? 1 : 0; }  // inlined in 0x8001256C, the name is descriptive
    void SetLocalMatrix(atn::Matrix3x4 matrix) { mLocalMatrix = matrix; }  // copied twice at 0x8001122C

    // Hangs the object on a matrix for one frame.
    void SetParentMatrix(const atn::Matrix3x4* parent, int useTranslation, int useRotation) {
        mParentMatrix = parent;
        mUseTranslation = useTranslation;
        mUseRotation = useRotation;
    }

    T* mObject;                             // +0x48
    unsigned int mVisible : 1;              // +0x4C: only Event::Puppeteer<atn::Model>::Draw tests it
    Sequence* mSequence;                    // +0x50
    const atn::Matrix3x4* mParentMatrix;    // +0x54: matrix of a node that the object hangs on
    atn::Matrix3x4 mLocalMatrix;            // +0x58
    atn::Matrix3x4 mMatrix;                 // +0x88: mParentMatrix * mLocalMatrix
    unsigned char mUseTranslation;          // +0xB8: else the object keeps its position
    unsigned char mUseRotation;             // +0xB9: else the object keeps its rotation
};

template <typename T>
Puppeteer<T>::Puppeteer(Sequence* sequence, T* object)
    : atn::Task(sequence), mObject(object), mSequence(sequence), mParentMatrix(0), mUseTranslation(0),
      mUseRotation(0) {
    mVisible = 1;
}

}  // namespace Event

#endif  // EVENT_PUPPETEER_H
