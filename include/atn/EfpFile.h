#ifndef ATN_EFPFILE_H
#define ATN_EFPFILE_H

#include "atn/LH_Efp.h"

namespace atn {

class EfpCore;

// Names from LastWorld_tools.rso: __ct__Q23atn7EfpFileFv, LoadRequest__Q23atn7EfpFileFPCc,
// IsLoading__Q23atn7EfpFileFv, Destroy__Q23atn7EfpFileFv, __dt__Q23atn7EfpFileFv, GetEndFrame__Q23atn7EfpFileCFv.
class EfpFile {
public:
    EfpFile();                           // 0x802377B8
    ~EfpFile() { Destroy(); }

    void LoadRequest(const char* name);  // 0x8023780C
    void Destroy();                      // 0x8023781C
    int IsLoading();                     // 0x80237874
    const EfpCore* GetCore() const { return mCore; }     // name in LastWorld_tools.rso
    int GetEndFrame() const;             // 0x802378C4: 0 if it does not end

    EfpCore* mCore;     // +0x00, name descriptive, set from the loaded core once loading is done
    LH_Efp mHandle; // +0x04
};

} // namespace atn

#endif // ATN_EFPFILE_H
