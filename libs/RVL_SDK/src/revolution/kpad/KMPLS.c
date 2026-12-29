#include <revolution/KPAD.h>
#include <revolution/WPAD.h>
#include <revolution/kpad/KMPLS.h>
#include <revolution/wpad/WPADInternal.h>

#include <math.h>
#include <string.h>

#define HISTORY_SIZE 256
#define HISTORY_NONE 0x80000000

#define ABS(x) ((x) < 0.0 ? -(x) : (x))

typedef struct KMPLSChannel {
    KPADMPStatus status; // at 0x0
    Vec old_mpls;        // at 0x3C
    Vec speed;           // at 0x48
    Vec scale;           // at 0x54
    KPADMPDir old_dir;   // at 0x60
    KPADMPDir base_dir;  // at 0x84
    f32 dir_scale;       // at 0xA8
    f32 time;            // at 0xAC
    f32 time_deg;        // at 0xB0
    f32 time_rad;        // at 0xB4

    u8 calibrating; // at 0xB8
    u8 error_x;     // at 0xB9
    u8 error_y;     // at 0xBA
    u8 error_z;     // at 0xBB
    u8 mode;        // at 0xBC
    u8 zero_play;   // at 0xBD
    u8 zero_drift;  // at 0xBE
    u8 dir_revise;  // at 0xBF
    u8 acc_revise;  // at 0xC0
    u8 dpd_revise;  // at 0xC1
    s8 calib_state; // at 0xC2

    f32 calib_radius;      // at 0xC4
    f32 zero_play_radius;  // at 0xC8
    f32 zero_drift_radius; // at 0xCC
    s32 zero_drift_count;  // at 0xD0
    f32 zero_drift_weight; // at 0xD4
    f32 dir_revise_weight; // at 0xD8
    f32 acc_revise_weight; // at 0xDC
    f32 acc_revise_range;  // at 0xE0
    f32 dpd_revise_weight; // at 0xE4

    f32 zero_play_effect;  // at 0xE8
    f32 zero_drift_effect; // at 0xEC
    f32 dir_revise_effect; // at 0xF0
    f32 acc_revise_effect; // at 0xF4
    f32 dpd_revise_effect; // at 0xF8

    f32 dpd_scale;     // at 0xFC
    s32 aiming_mode;   // at 0x100
    f32 sensor_height; // at 0x104

    f64 fast_scale[3]; // at 0x108
    f64 slow_scale[3]; // at 0x120
    WPADMPConfig fast; // at 0x138
    WPADMPConfig slow;   // at 0x154

    Vec zero;                    // at 0x170
    u32 history_index;           // at 0x17C
    s32 history_x[HISTORY_SIZE]; // at 0x180
    s32 history_y[HISTORY_SIZE]; // at 0x580
    s32 history_z[HISTORY_SIZE]; // at 0x980
    f64 smooth[3];               // at 0xD80

    KPADUnifiedWpadStatus* buffer;       // at 0xD98
    KPADUnifiedWpadStatus* extra_buffer; // at 0xD9C
    u32 extra_count;                     // at 0xDA0
    f32 smooth_scale[3];                 // at 0xDA4
} KMPLSChannel;

typedef struct KMPLSWork {
    f32 damping;                                       // at 0x0
    void (*callback)(s32 chan, KPADMPStatus* status);  // at 0x4
    KMPLSChannel channels[WPAD_MAX_CONTROLLERS];       // at 0x8
} KMPLSWork;

// One row for every mode, one column for every axis
static s32 mpls_assign_deg[3][3] = {
    {1600, 1600, 1600}, {1600, 1600, 1600}, {1600, 1600, 1600}};
static s32 mpls_assign_ct[3][3] = {{0x7FFFFF, 0x7FFFFF, 0x7FFFFF},
                                 {0x7FFFFF, 0x7FFFFF, 0x7FFFFF},
                                 {0x7FFFFF, 0x7FFFFF, 0x7FFFFF}};

static KMPLSWork* kmpls;

static void set_mode(s32 chan, s32 mode);
void dpd_revise_scale(s32 chan);

static inline f32 vec_length(Vec* v) {
    f32 length = v->x * v->x + v->y * v->y + v->z * v->z;

    return sqrt(length);
}

// Starts the zero drift again: no sample from before counts any more
static inline void restart_zero_drift(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];
    u32 index;

    if (kmpls == NULL) {
        return;
    }
    index = (p->history_index + HISTORY_SIZE - 1) & (HISTORY_SIZE - 1);
    p->history_x[index] = p->history_y[index] = p->history_z[index] =
        HISTORY_NONE;
    p->zero_drift_effect = 0.0f;
}

// The answer to the command of work_calibration
void wpad_callback_func(s32 chan, s32 result) {
    KMPLSChannel* p = &kmpls->channels[chan];

    if (kmpls == NULL) {
        return;
    }
    if (result == WPAD_ERR_OK) {
        p->calib_state = 1;
    } else {
        p->calib_state = -1;
    }
}

// Every time the pad lies still long enough the radius gets smaller
void work_calibration(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];

    if (kmpls == NULL) {
        return;
    }
    if (p->calib_state == 0) {
        restart_zero_drift(chan);
    } else if (p->calib_state < 0) {
        p->calib_state = 0;
        WPADiControlMpls(chan, 0x80, wpad_callback_func);
    } else if (1.0f == p->zero_drift_effect) {
        if (p->calib_radius <= 0.01f) {
            p->calibrating = FALSE;
        } else {
            p->calib_state = 0;
            WPADiControlMpls(chan, 0x80, wpad_callback_func);
            p->calib_radius -= 0.01f;
            restart_zero_drift(chan);
        }
    }
}

// Removed by the linker, as KMPLSReset, KMPLSIsEnableZeroPlay and the functions around them below. Reconstructed from
// the order of the constants: first those of set_mode (0.0, 1.0, 360.0 and the conversion of an int, at 0x80888948),
// then 0.5, 0.03 and -1.0 (0x80888968, 0x8088896C, 0x80888970), all in front of those of dpd_revise_scale, and from the
// missing setup of the work area. The published source of a later version of this library
// (github.com/robojumper/sdk_2009-12-11, KMPLS.c) has these functions in this order with these constants; the names
// and bodies follow it and are not proven for this version.
void KMPLSInit(void* workarea) {
    s32 chan;

    kmpls = workarea;
    KMPLSInitLimitDamp();
    kmpls->callback = NULL;

    chan = WPAD_MAX_CONTROLLERS - 1;
    do {
        kmpls->channels[chan].calibrating = FALSE;
        kmpls->channels[chan].aiming_mode = KPADIsEnableAimingMode(chan);
        kmpls->channels[chan].sensor_height = KPADGetSensorHeight(chan);
        dpd_revise_scale(chan);
        set_mode(chan, 2);
        KMPLSReset(chan);
    } while (--chan >= 0);
}

BOOL KMPLSIsInit(void) {
    return kmpls != NULL;
}

// Removed by the linker, see KMPLSInit.
void KMPLSReset(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];
    int i;

    if (kmpls == NULL) {
        return;
    }
    p->zero_play = FALSE;
    p->zero_drift = TRUE;
    p->dir_revise = FALSE;
    p->acc_revise = TRUE;
    p->dpd_revise = TRUE;

    KMPLSInitZeroPlayParam(chan);
    KMPLSInitZeroDriftParam(chan);
    KMPLSInitDirReviseParam(chan);
    KMPLSInitAccReviseParam(chan);
    KMPLSInitDpdReviseParam(chan);

    KMPLSSetAngle(chan, 0.0f, 0.0f, 0.0f);
    KMPLSSetDirection(chan, &e_dir);
    KMPLSSetDirReviseBase(chan, &e_dir);

    p->zero.x = p->zero.y = p->zero.z = 0.0f;
    p->status.mpls = p->speed = p->zero;
    p->error_x = p->error_y = p->error_z = 0;
    p->zero_play_effect = p->zero_drift_effect = p->dir_revise_effect = p->acc_revise_effect =
        p->dpd_revise_effect = 0.0f;
    p->dir_scale = 1.0f;
    p->smooth_scale[0] = 1.0f;
    p->smooth_scale[1] = 1.0f;
    p->smooth_scale[2] = 1.0f;

    i = HISTORY_SIZE - 1;
    do {
        p->history_x[i] = p->history_y[i] = p->history_z[i] = 0;
    } while (--i >= 0);
    p->history_index = 0;
    p->smooth[0] = p->smooth[1] = p->smooth[2] = 0.0;
    p->fast_scale[0] = 0.0;
    p->calibrating = FALSE;
}

// Inlined in KMPLSRead
static void set_mode(s32 chan, s32 mode) {
    KMPLSChannel* p = &kmpls->channels[chan];

    if (kmpls == NULL) {
        return;
    }
    if (p->mode != mode) {
        p->fast_scale[0] = 0.0;
    }
    p->mode = mode;
    p->scale.x =
        1.0 / (360.0 / mpls_assign_deg[p->mode][0] * mpls_assign_ct[p->mode][0]);
    p->scale.y =
        1.0 / (360.0 / mpls_assign_deg[p->mode][1] * mpls_assign_ct[p->mode][1]);
    p->scale.z =
        1.0 / (360.0 / mpls_assign_deg[p->mode][2] * mpls_assign_ct[p->mode][2]);
}

// Removed by the linker, see KMPLSInit.
void KMPLSSetAngle(s32 chan, f32 x, f32 y, f32 z) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].status.angle.x = x;
    kmpls->channels[chan].status.angle.y = y;
    kmpls->channels[chan].status.angle.z = z;
}

// Removed by the linker, see KMPLSInit.
void KMPLSSetDirection(s32 chan, KPADMPDir* dir) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].status.dir = kmpls->channels[chan].old_dir = *dir;
}

// Removed by the linker, see KMPLSInit. Returns the effect of the zero play, or -1 if it is off.
f32 KMPLSIsEnableZeroPlay(s32 chan) {
    if (kmpls == NULL) {
        return -1.0f;
    }
    if (kmpls->channels[chan].zero_play) {
        return kmpls->channels[chan].zero_play_effect;
    }
    return -1.0f;
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitZeroPlayParam(s32 chan) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].zero_play_radius = 0.005f;
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitZeroDriftParam(s32 chan) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].zero_drift_radius = 0.01f;
    kmpls->channels[chan].zero_drift_count = 200;
    kmpls->channels[chan].zero_drift_weight = 0.02f;
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitDirReviseParam(s32 chan) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].dir_revise_weight = 0.5f;
}

// Removed by the linker, see KMPLSInit.
void KMPLSSetDirReviseBase(s32 chan, KPADMPDir* dir) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].base_dir = *dir;
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitAccReviseParam(s32 chan) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].acc_revise_weight = 0.03f;
    kmpls->channels[chan].acc_revise_range = 0.4f;
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitDpdReviseParam(s32 chan) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->channels[chan].dpd_revise_weight = 0.05f;
}

// The calc_dpd_scale of KPAD.c
void dpd_revise_scale(s32 chan) {
    f32 center_x = 0.0f;
    f32 center_y;
    f32 x;
    f32 y;
    f32 length;

    if (kmpls == NULL) {
        return;
    }

    if (kmpls->channels[chan].aiming_mode) {
        center_y =
            WPADGetSensorBarPosition() == WPAD_SENSOR_BAR_TOP ? -0.2f : 0.2f;
    } else {
        center_y = -kmpls->channels[chan].sensor_height;
    }

    x = 1.0f;
    y = 0.75f;
    length = sqrt(x * x + y * y);
    if (center_x < 0.0f) {
        x += center_x;
    } else {
        x -= center_x;
    }
    if (center_y < 0.0f) {
        y += center_y;
    } else {
        y -= center_y;
    }
    kmpls->channels[chan].dpd_scale = length / (x < y ? x : y);
}

// Removed by the linker, see KMPLSInit.
void KMPLSInitLimitDamp(void) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->damping = 0.6f;
}

// Moves one axis closer to the base, only while it already goes there
f32 move_mpls_orient(KMPLSChannel* p, Vec* axis, Vec* old, Vec* base) {
    Vec move;
    Vec diff;
    f32 distance;
    f32 length;
    f32 scale;

    move.x = axis->x - old->x;
    move.y = axis->y - old->y;
    move.z = axis->z - old->z;
    distance = vec_length(&move);

    diff.x = axis->x - base->x;
    diff.y = axis->y - base->y;
    diff.z = axis->z - base->z;
    if (diff.x * move.x + diff.y * move.y + diff.z * move.z >= 0.0f) {
        return 0.0f;
    }

    scale = axis->x * diff.x + axis->y * diff.y + axis->z * diff.z;
    diff.x -= scale * axis->x;
    diff.y -= scale * axis->y;
    diff.z -= scale * axis->z;
    length = vec_length(&diff);
    if (length < 0.001f) {
        return 0.0f;
    }

    scale = distance * p->dir_revise_weight / length;
    axis->x -= scale * diff.x;
    axis->y -= scale * diff.y;
    axis->z -= scale * diff.z;
    return scale;
}

// Turns the direction so that the acceleration points down, the more the
// closer it is to 1G
f32 revise_dir_acc(s32 chan, KPADMPDir* dir, Vec* acc) {
    KMPLSChannel* p = &kmpls->channels[chan];
    KPADMPDir rot;
    KPADMPDir result;
    Vec now;
    Vec goal;
    Vec down;
    f32 length;
    f32 weight;

    if (kmpls == NULL) {
        return 0.0f;
    }

    length = acc->x * acc->x + acc->y * acc->y + acc->z * acc->z;
    if (0.0f == length) {
        return 0.0f;
    }

    length = sqrt(length);
    if (length < 1.0f) {
        if (length <= 1.0f - p->acc_revise_range) {
            return 0.0f;
        }
        weight = 1.0f / p->acc_revise_range *
                 (length - (1.0f - p->acc_revise_range));
    } else {
        if (length >= 1.0f + p->acc_revise_range) {
            return 0.0f;
        }
        weight = -1.0f / p->acc_revise_range *
                 (length - (1.0f + p->acc_revise_range));
    }
    weight *= weight;
    weight *= p->acc_revise_weight;

    length = 1.0f / length;
    down.x = length * acc->x;
    down.y = length * acc->y;
    down.z = length * acc->z;

    now.x = down.x * dir->X.x + down.y * dir->Y.x + down.z * dir->Z.x;
    now.y = down.x * dir->X.y + down.y * dir->Y.y + down.z * dir->Z.y;
    now.z = down.x * dir->X.z + down.y * dir->Y.z + down.z * dir->Z.z;

    goal.x = now.x + -now.x * weight;
    goal.y = now.y + (-1.0f - now.y) * weight;
    goal.z = now.z + -now.z * weight;
    if (0.0f == __KMPLS_normalize_Fxyz(&goal)) {
        return 0.0f;
    }

    __KMPLS_make_vec_dir(&rot, &now, &goal);
    __KMPLS_mult_dir(&rot, dir, &result);
    *dir = result;
    __KMPLS_normalize_directionXYZ(dir, 2.999f);

    now.x -= goal.x;
    now.y -= goal.y;
    now.z -= goal.z;
    return vec_length(&now);
}

// Turns the direction to the one that the pointer shows
f32 revise_dir_dpd(s32 chan, KPADMPDir* dir, KPADStatus* status) {
    KMPLSChannel* p = &kmpls->channels[chan];
    f32 scale = 0.38386398553848267f;
    KPADMPDir goal;
    KPADMPDir work;
    KPADMPDir rot;
    Vec from;
    Vec to;
    f32 length;

    if (kmpls == NULL) {
        return 0.0f;
    }

    if (kmpls->channels[chan].aiming_mode !=
            KPADIsEnableAimingMode(chan) ||
        kmpls->channels[chan].sensor_height !=
            KPADGetSensorHeight(chan)) {
        kmpls->channels[chan].aiming_mode = KPADIsEnableAimingMode(chan);
        kmpls->channels[chan].sensor_height = KPADGetSensorHeight(chan);
        dpd_revise_scale(chan);
    }
    scale /= p->dpd_scale;

    if (status->dpd_valid_fg == 2) {
        goal.X.x = status->horizon.x;
        goal.X.y = status->horizon.y;
        goal.X.z = 0.0f;
        goal.Y.x = -status->horizon.y;
        goal.Y.y = status->horizon.x;
        goal.Y.z = 0.0f;

        from = to = goal.Z = e_dir.Z;
        to.x = -scale * status->pos.x;
        __KMPLS_normalize_Fxyz(&to);
        __KMPLS_make_vec_dir(&rot, &from, &to);
        __KMPLS_mult_dir(&rot, &goal, &work);

        from = to = work.Z;
        length = sqrt(dir->Z.x * dir->Z.x + dir->Z.z * dir->Z.z);
        to.x *= length;
        to.z *= length;
        to.y = dir->Z.y;
        __KMPLS_make_vec_dir(&rot, &from, &to);
        __KMPLS_mult_dir(&rot, &work, &goal);

        work = *dir;
        __KMPLS_linear_Direction(dir, &goal, dir, p->dpd_revise_weight);

        work.X.x -= dir->X.x;
        work.X.y -= dir->X.y;
        work.X.z -= dir->X.z;
        work.X.x = work.X.x * work.X.x + work.X.y * work.X.y +
                   work.X.z * work.X.z;
        work.Y.x -= dir->Y.x;
        work.Y.y -= dir->Y.y;
        work.Y.z -= dir->Y.z;
        work.Y.x = work.Y.x * work.Y.x + work.Y.y * work.Y.y +
                   work.Y.z * work.Y.z;
        work.Z.x -= dir->Z.x;
        work.Z.y -= dir->Z.y;
        work.Z.z -= dir->Z.z;
        work.Z.x = work.Z.x * work.Z.x + work.Z.y * work.Z.y +
                   work.Z.z * work.Z.z;

        if (work.X.x > work.Y.x) {
            if (work.X.x > work.Z.x) {
                return sqrt(work.X.x);
            }
            return sqrt(work.Z.x);
        }
        if (work.Y.x > work.Z.x) {
            return sqrt(work.Y.x);
        }
        return sqrt(work.Z.x);
    }
    return 0.0f;
}

// Turns the direction by the speeds of the three axes
void calc_mpls_dir(KMPLSChannel* p) {
    Vec z;
    Vec y;
    Vec x;
    f32 speed;
    f32 angle;

    x = p->status.dir.X;
    y = p->status.dir.Y;
    z = p->status.dir.Z;

    speed = p->dir_scale * p->status.mpls.x;
    angle = p->time_deg * speed;
    angle = 1.0f + 0.0001f * (angle * angle);
    angle *= p->time_rad * speed;
    p->status.dir.Y.x += angle * z.x;
    p->status.dir.Y.y += angle * z.y;
    p->status.dir.Y.z += angle * z.z;
    p->status.dir.Z.x -= angle * y.x;
    p->status.dir.Z.y -= angle * y.y;
    p->status.dir.Z.z -= angle * y.z;

    speed = p->dir_scale * p->status.mpls.y;
    angle = p->time_deg * speed;
    angle = 1.0f + 0.0001f * (angle * angle);
    angle *= p->time_rad * speed;
    p->status.dir.Z.x += angle * x.x;
    p->status.dir.Z.y += angle * x.y;
    p->status.dir.Z.z += angle * x.z;
    p->status.dir.X.x -= angle * z.x;
    p->status.dir.X.y -= angle * z.y;
    p->status.dir.X.z -= angle * z.z;

    speed = p->dir_scale * p->status.mpls.z;
    angle = p->time_deg * speed;
    angle = 1.0f + 0.0001f * (angle * angle);
    angle *= p->time_rad * speed;
    p->status.dir.X.x += angle * y.x;
    p->status.dir.X.y += angle * y.y;
    p->status.dir.X.z += angle * y.z;
    p->status.dir.Y.x -= angle * x.x;
    p->status.dir.Y.y -= angle * x.y;
    p->status.dir.Y.z -= angle * x.z;

    __KMPLS_normalize_directionXYZ(&p->status.dir, 2.999f);
}

s32 get_mpls_data_x(KMPLSChannel* p, KPADUnifiedWpadStatus* sample) {
    f32 zero;
    f64 scale;
    f64 value;
    f64 weight;

    if (sample->u.mp.stat & WPAD_MPLS_STATUS_PITCH_SLOW_MODE) {
        zero = p->slow.pitchZero;
        scale = p->slow_scale[0];
    } else {
        zero = p->fast.pitchZero;
        scale = p->fast_scale[0];
    }

    value = scale * ((f64)sample->u.mp.pitch - zero);
    value -= p->smooth[0];
    weight = 50.0 * value;
    if (weight < 0.0) {
        weight = -weight;
    }
    if (weight < 0.1) {
        weight = 0.1;
    } else if (weight > 1.0) {
        weight = 1.0;
    }
    value *= weight;
    p->smooth[0] += value;

    value = p->smooth[0] * p->smooth_scale[0];
    if (value < 0.0) {
        return value - 0.5;
    }
    return value + 0.5;
}

s32 get_mpls_data_y(KMPLSChannel* p, KPADUnifiedWpadStatus* sample) {
    f32 zero;
    f64 scale;
    f64 value;
    f64 weight;

    if (sample->u.mp.stat & WPAD_MPLS_STATUS_YAW_SLOW_MODE) {
        zero = p->slow.yawZero;
        scale = p->slow_scale[1];
    } else {
        zero = p->fast.yawZero;
        scale = p->fast_scale[1];
    }

    value = scale * ((f64)sample->u.mp.yaw - zero);
    value -= p->smooth[1];
    weight = 50.0 * value;
    if (weight < 0.0) {
        weight = -weight;
    }
    if (weight < 0.1) {
        weight = 0.1;
    } else if (weight > 1.0) {
        weight = 1.0;
    }
    value *= weight;
    p->smooth[1] += value;

    value = p->smooth[1] * p->smooth_scale[1];
    if (value < 0.0) {
        return value - 0.5;
    }
    return value + 0.5;
}

s32 get_mpls_data_z(KMPLSChannel* p, KPADUnifiedWpadStatus* sample) {
    f32 zero;
    f64 scale;
    f64 value;
    f64 weight;

    if (sample->u.mp.stat & WPAD_MPLS_STATUS_ROLL_SLOW_MODE) {
        zero = p->slow.rollZero;
        scale = p->slow_scale[2];
    } else {
        zero = p->fast.rollZero;
        scale = p->fast_scale[2];
    }

    value = scale * ((f64)sample->u.mp.roll - zero);
    value -= p->smooth[2];
    weight = 50.0 * value;
    if (weight < 0.0) {
        weight = -weight;
    }
    if (weight < 0.1) {
        weight = 0.1;
    } else if (weight > 1.0) {
        weight = 1.0;
    }
    value *= weight;
    p->smooth[2] += value;

    value = p->smooth[2] * p->smooth_scale[2];
    if (value < 0.0) {
        return value - 0.5;
    }
    return value + 0.5;
}

void read_mpls(s32 chan, s32 index, s32 count) {
    KMPLSChannel* p = &kmpls->channels[chan];
    KPADUnifiedWpadStatus* sample;
    KPADMPStatus status;
    Vec old;
    s32 count_x, count_y, count_z;
    s32 min_x, max_x, min_y, max_y, min_z, max_z;
    s32 radius_x, radius_y, radius_z;
    s32 frames;
    BOOL zero_drift;
    f32 radius;
    f32 weight;
    s32 value;
    s32 min;
    s32 max;
    s32 i;
    s32 last;
    f32 rate;

    if (count <= 0) {
        return;
    }
    if (kmpls == NULL) {
        return;
    }

    if (p->calibrating) {
        zero_drift = TRUE;
        radius = p->calib_radius;
        frames = 1500.0f * radius;
        weight = 0.9f;
    } else {
        zero_drift = kmpls->channels[chan].zero_drift;
        radius = kmpls->channels[chan].zero_drift_radius;
        frames = kmpls->channels[chan].zero_drift_count;
        weight = kmpls->channels[chan].zero_drift_weight;
    }

    max_x = mpls_assign_ct[p->mode][0];
    max_y = mpls_assign_ct[p->mode][1];
    max_z = mpls_assign_ct[p->mode][2];
    min_x = -max_x;
    min_y = -max_y;
    min_z = -max_z;

    radius_x = __KMPLS_f2i(radius / p->scale.x);
    radius_y = __KMPLS_f2i(radius / p->scale.y);
    radius_z = __KMPLS_f2i(radius / p->scale.z);
    if (radius_x == 0) {
        radius_x++;
    }
    if (radius_y == 0) {
        radius_y++;
    }
    if (radius_z == 0) {
        radius_z++;
    }

    p->error_x = p->error_y = p->error_z = 0;
    p->zero_drift_effect = p->zero_play_effect = 1.0f;

    do {
        i = index - count - 1;
        if (i < 0) {
            i = i + p->extra_count + 16;
        }
        if (i >= 16) {
            sample = &p->extra_buffer[i - 16];
        } else {
            sample = &p->buffer[i];
        }

        old = p->old_mpls;
        p->old_mpls = p->status.mpls;

        if (sample->u.core.err != WPAD_ERR_OK) {
            p->speed.x *= kmpls->damping;
            p->status.mpls.x += p->speed.x;
            p->speed.y *= kmpls->damping;
            p->status.mpls.y += p->speed.y;
            p->speed.z *= kmpls->damping;
            p->status.mpls.z += p->speed.z;
            p->zero_drift_effect = p->zero_play_effect = 0.0f;
        } else {
            p->history_index = (p->history_index + 1) & (HISTORY_SIZE - 1);

            if (p->mode < 2) {
                value = get_mpls_data_x(p, sample);
            } else {
                value = sample->u.fs.fsAccZ;
            }
            p->history_x[p->history_index] = value;
            count_x = 1;
            i = value - __KMPLS_f2i(p->zero.x);
            if (i <= min_x || i >= max_x) {
                p->speed.x *= kmpls->damping;
                p->status.mpls.x += p->speed.x;
                p->error_x++;
                p->zero_play_effect = 0.0f;
            } else {
                p->status.mpls.x = value;
                min = value - radius_x;
                max = value + radius_x;
                i = (p->history_index - 1) & (HISTORY_SIZE - 1);
                last = (p->history_index - frames) & (HISTORY_SIZE - 1);
                do {
                    if (p->history_x[i] < min || p->history_x[i] > max) {
                        break;
                    }
                    value += p->history_x[i];
                    i = (i - 1) & (HISTORY_SIZE - 1);
                    count_x++;
                } while (i != last);

                rate = (f32)(count_x - 1) / (f32)(frames - 1);
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                p->status.mpls.x +=
                    rate * ((f32)value / (f32)count_x - p->status.mpls.x);

                if (zero_drift) {
                    rate *= weight;
                    p->zero.x += rate * (p->status.mpls.x - p->zero.x);
                }
                p->status.mpls.x =
                    p->scale.x * (p->status.mpls.x - p->zero.x);

                if (p->zero_play) {
                    if (p->status.mpls.x >= -p->zero_play_radius &&
                        p->status.mpls.x <= p->zero_play_radius) {
                        rate = 1.0f -
                               ABS(p->status.mpls.x) / p->zero_play_radius;
                        if (rate < p->zero_play_effect) {
                            p->zero_play_effect = rate;
                        }
                        p->status.mpls.x = 0.0f;
                    } else {
                        p->zero_play_effect = 0.0f;
                    }
                }

                if (p->mode == 1) {
                    p->speed.x = 0.5f * (p->status.mpls.x - old.x);
                } else {
                    p->speed.x = p->status.mpls.x - p->old_mpls.x;
                }
            }

            if (p->mode < 2) {
                value = get_mpls_data_y(p, sample);
            } else {
                value = -sample->u.fs.fsAccX;
            }
            p->history_y[p->history_index] = value;
            count_y = 1;
            i = value - __KMPLS_f2i(p->zero.y);
            if (i <= min_y || i >= max_y) {
                p->speed.y *= kmpls->damping;
                p->status.mpls.y += p->speed.y;
                p->error_y++;
                p->zero_play_effect = 0.0f;
            } else {
                p->status.mpls.y = value;
                min = value - radius_y;
                max = value + radius_y;
                i = (p->history_index - 1) & (HISTORY_SIZE - 1);
                last = (p->history_index - frames) & (HISTORY_SIZE - 1);
                do {
                    if (p->history_y[i] < min || p->history_y[i] > max) {
                        break;
                    }
                    value += p->history_y[i];
                    i = (i - 1) & (HISTORY_SIZE - 1);
                    count_y++;
                } while (i != last);

                rate = (f32)(count_y - 1) / (f32)(frames - 1);
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                p->status.mpls.y +=
                    rate * ((f32)value / (f32)count_y - p->status.mpls.y);

                if (zero_drift) {
                    rate *= weight;
                    p->zero.y += rate * (p->status.mpls.y - p->zero.y);
                }
                p->status.mpls.y =
                    p->scale.y * (p->status.mpls.y - p->zero.y);

                if (p->zero_play) {
                    if (p->status.mpls.y >= -p->zero_play_radius &&
                        p->status.mpls.y <= p->zero_play_radius) {
                        rate = 1.0f -
                               ABS(p->status.mpls.y) / p->zero_play_radius;
                        if (rate < p->zero_play_effect) {
                            p->zero_play_effect = rate;
                        }
                        p->status.mpls.y = 0.0f;
                    } else {
                        p->zero_play_effect = 0.0f;
                    }
                }

                if (p->mode == 1) {
                    p->speed.y = 0.5f * (p->status.mpls.y - old.y);
                } else {
                    p->speed.y = p->status.mpls.y - p->old_mpls.y;
                }
            }

            if (p->mode < 2) {
                value = get_mpls_data_z(p, sample);
            } else {
                value = sample->u.fs.fsAccY;
            }
            p->history_z[p->history_index] = value;
            count_z = 1;
            i = value - __KMPLS_f2i(p->zero.z);
            if (i <= min_z || i >= max_z) {
                p->speed.z *= kmpls->damping;
                p->status.mpls.z += p->speed.z;
                p->error_z++;
                p->zero_play_effect = 0.0f;
            } else {
                p->status.mpls.z = value;
                min = value - radius_z;
                max = value + radius_z;
                i = (p->history_index - 1) & (HISTORY_SIZE - 1);
                last = (p->history_index - frames) & (HISTORY_SIZE - 1);
                do {
                    if (p->history_z[i] < min || p->history_z[i] > max) {
                        break;
                    }
                    value += p->history_z[i];
                    i = (i - 1) & (HISTORY_SIZE - 1);
                    count_z++;
                } while (i != last);

                rate = (f32)(count_z - 1) / (f32)(frames - 1);
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                rate *= rate;
                p->status.mpls.z +=
                    rate * ((f32)value / (f32)count_z - p->status.mpls.z);

                if (zero_drift) {
                    rate *= weight;
                    p->zero.z += rate * (p->status.mpls.z - p->zero.z);
                }
                p->status.mpls.z =
                    p->scale.z * (p->status.mpls.z - p->zero.z);

                if (p->zero_play) {
                    if (p->status.mpls.z >= -p->zero_play_radius &&
                        p->status.mpls.z <= p->zero_play_radius) {
                        rate = 1.0f -
                               ABS(p->status.mpls.z) / p->zero_play_radius;
                        if (rate < p->zero_play_effect) {
                            p->zero_play_effect = rate;
                        }
                        p->status.mpls.z = 0.0f;
                    } else {
                        p->zero_play_effect = 0.0f;
                    }
                }

                if (p->mode == 1) {
                    p->speed.z = 0.5f * (p->status.mpls.z - old.z);
                } else {
                    p->speed.z = p->status.mpls.z - p->old_mpls.z;
                }
            }

            if (count_x < count_y) {
                if (count_x < count_z) {
                    count_z = count_x;
                }
            } else if (count_y < count_z) {
                count_z = count_y;
            }
            rate = (f32)(count_z - 1) / (f32)(frames - 1);
            if (rate < p->zero_drift_effect) {
                p->zero_drift_effect = rate;
            }
        }

        p->status.angle.x += p->time * p->status.mpls.x;
        p->status.angle.y += p->time * p->status.mpls.y;
        p->status.angle.z += p->time * p->status.mpls.z;
        calc_mpls_dir(p);

        if (kmpls->callback != NULL) {
            status.mpls = p->status.mpls;
            status.angle = p->status.angle;
            status.dir = p->status.dir;
            kmpls->callback(chan, &status);
        }
    } while (--count != 0);

    kmpls->callback = NULL;
}

// Takes the calibration of the MotionPlus from WPAD
void set_calibration_data(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];
    f64 value;

    if (kmpls == NULL) {
        return;
    }
    if (p->mode >= 2) {
        p->fast_scale[0] = 0.0;
        return;
    }

    WPADiGetMplsCalibration(chan, &p->fast, &p->slow);
    if (0.0f == p->fast.pitchScale || 0.0f == p->fast.yawScale ||
        0.0f == p->fast.rollScale || 0.0f == p->slow.pitchScale ||
        0.0f == p->slow.yawScale || 0.0f == p->slow.rollScale) {
        p->fast_scale[0] = 0.0;
        return;
    }

    value = 5242.879375 * p->fast.degrees;
    p->fast_scale[0] = value / p->fast.pitchScale;
    p->fast_scale[1] = value / p->fast.yawScale;
    p->fast_scale[2] = value / p->fast.rollScale;
    value = 5242.879375 * p->slow.degrees;
    p->slow_scale[0] = value / p->slow.pitchScale;
    p->slow_scale[1] = value / p->slow.yawScale;
    p->slow_scale[2] = value / p->slow.rollScale;

    p->calib_state = 1;
    KMPLSStartCalibration(chan);
}

void KMPLSSetKpadRingBuffer(s32 chan, KPADUnifiedWpadStatus* buffer,
                 KPADUnifiedWpadStatus* extra_buffer, u32 extra_count) {
    KMPLSChannel* p = &kmpls->channels[chan];

    if (kmpls == NULL) {
        return;
    }
    p->buffer = buffer;
    p->extra_buffer = extra_buffer;
    p->extra_count = extra_count;
}

static inline f32 revise_dir(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];
    f32 max;
    f32 effect;

    if (kmpls == NULL) {
        return 0.0f;
    }
    max = move_mpls_orient(p, &p->status.dir.X, &p->old_dir.X, &p->base_dir.X);
    effect = move_mpls_orient(p, &p->status.dir.Y, &p->old_dir.Y, &p->base_dir.Y);
    if (effect > max) {
        max = effect;
    }
    effect = move_mpls_orient(p, &p->status.dir.Z, &p->old_dir.Z, &p->base_dir.Z);
    if (effect > max) {
        max = effect;
    }
    __KMPLS_normalize_directionXYZ(&p->status.dir, 2.999f);
    return max;
}

// Reads the samples of the MotionPlus for KPADiRead
void KMPLSRead(s32 chan, KPADMPStatus* status, s32 index, s32 count,
                 void* kpad_status, f64 time) {
    KMPLSChannel* p = &kmpls->channels[chan];
    KPADStatus* kp = kpad_status;
    s32 mode;
    u32 type;
    u8 mpls_mode;

    if (kmpls == NULL) {
        return;
    }

    mode = 2;
    if (WPADProbe(chan, &type) != WPAD_ERR_NO_CONTROLLER &&
        (type == WPAD_DEV_MOTION_PLUS || type == WPAD_DEV_MPLS_PT_FS ||
         type == WPAD_DEV_MPLS_PT_CLASSIC || type == WPAD_DEV_MPLS_PT_UNKNOWN)) {
        mpls_mode = WPADiGetMplsStatus(chan);
        if (mpls_mode == 4) {
            mode = 0;
        } else if (mpls_mode != 0) {
            p->mode = mode = type != WPAD_DEV_MOTION_PLUS;
        }
    }
    set_mode(chan, mode);

    if (count > 0 && kpad_status != NULL && mode != 2) {
        p->time = time;
        p->time_deg = 360.0 * time;
        p->time_rad = 6.283185307179586 * time;
        if (0.0 == p->fast_scale[0]) {
            set_calibration_data(chan);
        }

        p->old_dir = p->status.dir;
        read_mpls(chan, index, count);
        if (p->calibrating) {
            work_calibration(chan);
        }

        if (p->dir_revise) {
            p->dir_revise_effect = revise_dir(chan);
        } else {
            p->dir_revise_effect = 0.0f;
        }
        if (p->acc_revise) {
            p->acc_revise_effect =
                revise_dir_acc(chan, &p->status.dir, &kp->acc);
        } else {
            p->acc_revise_effect = 0.0f;
        }
        if (p->dpd_revise) {
            p->dpd_revise_effect =
                revise_dir_dpd(chan, &p->status.dir, kp);
        } else {
            p->dpd_revise_effect = 0.0f;
        }
    }
    status->mpls = p->status.mpls;
    status->angle = p->status.angle;
    status->dir = p->status.dir;
}

// Sets the function that the next read calls for every sample
void KMPLSSetSamplingCallback(void (*callback)(s32 chan, KPADMPStatus* status)) {
    if (kmpls == NULL) {
        return;
    }
    kmpls->callback = callback;
}

// Removed by the linker, inlined in set_calibration_data. The name and the place follow the published source, see KMPLSInit.
void KMPLSStartCalibration(s32 chan) {
    KMPLSChannel* p = &kmpls->channels[chan];

    if (kmpls == NULL) {
        return;
    }
    p->calibrating = TRUE;
    p->calib_radius = 0.03f;
    restart_zero_drift(chan);
}
