#ifndef NW4R_G3D_RES_RES_NODE_H
#define NW4R_G3D_RES_RES_NODE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/g3d/res/g3d_rescommon.h>

#include <nw4r/math.h>

namespace nw4r {
namespace g3d {

// Forward declarations
struct ChrAnmResult;

/******************************************************************************
 *
 * Common types
 *
 ******************************************************************************/
struct ResNodeDataTypedef {
    enum Billboard {
        BILLBOARD_OFF,
        BILLBOARD_STD,
        BILLBOARD_PERSP_STD,
        BILLBOARD_ROT,
        BILLBOARD_PERSP_ROT,
        BILLBOARD_Y_OFF,
        BILLBOARD_PERSP_Y,

        NUM_BILLBOARD,
    };
};

/******************************************************************************
 *
 * ResNode
 *
 ******************************************************************************/
struct ResNodeData : ResNodeDataTypedef {
    enum Flag {
        FLAG_IDENTITY = (1 << 0),
        FLAG_TRANS_ZERO = (1 << 1),
        FLAG_ROT_ZERO = (1 << 2),
        FLAG_SCALE_ONE = (1 << 3),
        FLAG_SCALE_UNIFORM = (1 << 4),

        // Maya Scale Compensation
        FLAG_SSC_APPLY = (1 << 5),
        FLAG_SSC_PARENT = (1 << 6),

        // Softimage Hierarchical Scaling
        FLAG_XSI_SCALING = (1 << 7),

        FLAG_VISIBLE = (1 << 8),
        FLAG_GEOMETRY = (1 << 9),
        FLAG_BILLBOARD_PARENT = (1 << 10)
    };

    be_u32 size;                   // at 0x0
    be_s32 toResMdlData;           // at 0x4
    be_s32 name;                   // at 0x8
    be_u32 id;                     // at 0xC
    be_u32 mtxID;                  // at 0x10
    be_u32 flags;                  // at 0x14
    ut::ResEnum<Billboard> bbmode; // at 0x18
    be_u32 bbref_nodeid;           // at 0x1C
    ut::ResVec3 scale;             // at 0x20
    ut::ResVec3 rot;               // at 0x2C
    ut::ResVec3 translate;         // at 0x38
    ut::ResVec3 volume_min;        // at 0x44
    ut::ResVec3 volume_max;        // at 0x50
    be_s32 toParentNode;           // at 0x5C
    be_s32 toChildNode;            // at 0x60
    be_s32 toNextSibling;          // at 0x64
    be_s32 toPrevSibling;          // at 0x68
    be_s32 toResUserData;          // at 0x6C
    ut::ResMtx34 modelMtx;         // at 0x70
    ut::ResMtx34 invModelMtx;      // at 0xA0
};
static_assert(sizeof(ResNodeData) == 0xD0);

} // namespace g3d
} // namespace nw4r

// The ResNode class itself (with its debug accessor checks) lives in the
// "_ac" header, as in retail.
#include <nw4r/g3d/res/g3d_resnode_ac.h>

#endif
