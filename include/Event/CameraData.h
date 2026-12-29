#ifndef EVENT_CAMERADATA_H
#define EVENT_CAMERADATA_H

#include "Event/CommonData.h"
#include "atn/LH_Xsca.h"

namespace Event {

class CameraData : public CommonData {
public:
    CameraData(Sequence* owner, const char* name, int id) : CommonData(owner, name, id), mCamera(0) {}

    virtual void load();
    virtual void release();
    virtual int check() const;

    // Inlined in Event::ActionCameraMotion::Notify; the name is descriptive.
    atn::XSCAObject* GetXsca() const { return mCamera != 0 ? mCamera->GetXsca() : 0; }

private:
    atn::LH_Xsca* mCamera;  // vtable 0x80790000
};

}  // namespace Event

#endif  // EVENT_CAMERADATA_H
