#include <nw4r/snd.h>

namespace nw4r {
namespace snd {

StrmSoundHandle::StrmSoundHandle(SoundHandle* pHandle) : mSound(NULL) {
    if (pHandle == NULL) {
        return;
    }

    detail::BasicSound* pBasicSound = pHandle->detail_GetAttachedSound();
    if (pBasicSound == NULL) {
        return;
    }

    detail::StrmSound* pSound =
        ut::DynamicCast<detail::StrmSound*>(pBasicSound);

    if (pSound != NULL) {
        mSound = pSound;

        if (mSound->IsAttachedTempSpecialHandle()) {
            mSound->DetachTempSpecialHandle();
        }

        mSound->mTempSpecialHandle = this;
    }
}

void StrmSoundHandle::DetachSound() {
    if (IsAttachedSound()) {
        if (mSound->mTempSpecialHandle == this) {
            mSound->mTempSpecialHandle = NULL;
        }
    }

    if (mSound != NULL) {
        mSound = NULL;
    }
}

} // namespace snd
} // namespace nw4r
