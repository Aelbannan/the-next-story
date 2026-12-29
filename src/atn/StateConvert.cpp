// Turns values of the model files into those of the GX. The name of the file is descriptive.
#include <revolution/GX.h>

// The comparison of the exporter to the one of the GX
GXCompare ToGXCompare(int func) {
    if (func == 0) {
        return GX_NEVER;
    }
    if (func == 1) {
        return GX_LESS;
    }
    if (func == 2) {
        return GX_LEQUAL;
    }
    if (func == 3) {
        return GX_EQUAL;
    }
    if (func == 6) {
        return GX_NEQUAL;
    }
    if (func == 5) {
        return GX_GEQUAL;
    }
    if (func == 4) {
        return GX_GREATER;
    }
    return GX_ALWAYS;
}

// The same for a blend factor
GXBlendFactor ToGXBlendFactor(int factor) {
    switch (factor) {
        case 0:
            return GX_BL_ZERO;
        case 1:
            return GX_BL_ONE;
        case 2:
            return GX_BL_SRCCLR;
        case 3:
            return GX_BL_INVSRCCLR;
        case 4:
            return GX_BL_SRCALPHA;
        case 5:
            return GX_BL_INVSRCALPHA;
        case 6:
            return GX_BL_DSTALPHA;
        case 7:
            return GX_BL_INVDSTALPHA;
    }
    return GX_BL_ZERO;
}
