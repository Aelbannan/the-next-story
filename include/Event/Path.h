#pragma once
#ifndef EVENT_PATH_H
#define EVENT_PATH_H

#include "Event/CommonData.h"
#include "atn/NaturalCubicCurve.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace Event {
// Point of a path, sizeof 0x10. The class name is in LastWorld_tools.rso.
struct Point {
    atn::Vector3 mPosition;  // +0x00
    float mRotY;             // +0x0C, "rot_y"
};

// Way through a list of points, sizeof 0x84.
class Path : public CommonData {
public:
    // The defaults are for Sequence::ResizePaths; not proven.
    Path(Sequence* owner = 0, const char* name = "", int id = 0) : CommonData(owner, name, id), mUnk18(1) {}

    // Weak: they follow the vtable at the end of Camera.cpp, the first file that has a Path (0x80116EA8).
    virtual void load() {}
    virtual void release() {}
    virtual int check() const { return 1; }

    void RemovePoint(Point* point);              // 0x80547EA4, name descriptive: removes a point
    atn::Vector3 GetPosition(float rate) const;  // 0x80548570, name descriptive: place on the way
    void UpdateCurve();                          // 0x80548760, name descriptive: makes the curve from the points

    // Inlined in ReadPathPoint; the name is descriptive.
    void AddPoint(const Point& point) {
        mPoints.push_back(point);
        UpdateCurve();
    }

    // Inlined at 0x80547EB8; the name is descriptive.
    int GetPointIndex(const Point* point) const {
        for (int i = 0; i < (int)mPoints.size(); i++) {
            if (&mPoints[i] == point) {
                return i;
            }
        }
        return -1;
    }

    void SetPathName(const char* text) { mPathName = text; }  // inlined in ReadPathName

    int mUnk18;                     // +0x18: starts as 1, then a number of the chunk PATH
    String mPathName;               // +0x1C: string of the chunk PANA
    std::vector<Point> mPoints;     // +0x28
    atn::NaturalCubicCurve mCurve;  // +0x34: made from the points (Event::Path::UpdateCurve)
};
}  // namespace Event

#endif  // EVENT_PATH_H
