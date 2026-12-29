#include <revolution/OS.h>
#include <revolution/KPAD.h>
#include <revolution/kpad/KMPLS.h>

#include <math.h>
#include <string.h>

typedef struct KPADObject {
    Vec2 center;  // at 0x0
    s8 error_fg;   // at 0x8
    s8 state_fg;  // at 0x9
    u8 pad[2]; // at 0xA
} KPADObject;

typedef struct KPADInternal {
    KPADStatus status;               // at 0x0
    f32 pos_play_radius;             // at 0xF0
    f32 pos_sensitivity;             // at 0xF4
    f32 hor_play_radius;             // at 0xF8
    f32 hor_sensitivity;             // at 0xFC
    f32 dist_play_radius;            // at 0x100
    f32 dist_sensitivity;            // at 0x104
    f32 acc_play_radius;             // at 0x108
    f32 acc_sensitivity;             // at 0x10C
    f32 dist_org;                    // at 0x110
    Vec2 accXY_nrm_hori;             // at 0x114
    Vec2 sec_nrm_hori;               // at 0x11C
    Vec2 center_org;                 // at 0x124
    f32 dpd2pos_scale;               // at 0x12C
    KPADObject kobj_sample[4];       // at 0x130
    KPADObject kobj_regular[2];      // at 0x160
    s16 valid_objs;                  // at 0x178
    u8 kp_ex_idx;                    // at 0x17A: next entry to write
    u8 kp_ex_new;                    // at 0x17B: entries that were not read yet
    KPADStatus* mpls_status;         // at 0x17C
    KPADUnifiedWpadStatus kp_ex[16]; // at 0x180
    KPADUnifiedWpadStatus* kp_ex_ptr; // at 0x5A0
    u32 kp_ex_count;                 // at 0x5A4
    f32 sec_length;                  // at 0x5A8
    Vec2 sec_nrm;                    // at 0x5AC
    f32 sec_dist;                    // at 0x5B4
    f32 trust_sec_length;            // at 0x5B8
    Vec hard_acc;                    // at 0x5BC
    Vec2 obj_horizon;                // at 0x5C8
    Vec2 acc_horizon;                // at 0x5D0
    Vec2 hard_pos;                   // at 0x5D8
    Vec2 ah_circle_pos;              // at 0x5E0
    u16 ah_circle_ct;                // at 0x5E8
    u8 unk_5ea;                      // at 0x5EA
    u8 read_busy;                    // at 0x5EB
    u16 btn_repeat_time;             // at 0x5EC
    u16 btn_repeat_next;             // at 0x5EE
    u16 btn_repeat_delay;            // at 0x5F0
    u16 btn_repeat_pulse;            // at 0x5F2
    u16 btn_cl_repeat_time;          // at 0x5F4
    u16 btn_cl_repeat_next;          // at 0x5F6
    WPADCallback dpd_callback;       // at 0x5F8
    f32 acc_scale_x;                 // at 0x5FC
    f32 acc_scale_y;                 // at 0x600
    f32 acc_scale_z;                 // at 0x604
    f32 fs_acc_scale_x;              // at 0x608
    f32 fs_acc_scale_y;              // at 0x60C
    f32 fs_acc_scale_z;              // at 0x610
    f32 kobj_frame_min_x;            // at 0x614
    f32 kobj_frame_min_y;            // at 0x618
    f32 kobj_frame_max_x;            // at 0x61C
    f32 kobj_frame_max_y;            // at 0x620
    f32 dist_speed_1;                // at 0x624
    f32 dist_speedM_1;               // at 0x628
    f32 ah_circle_radius2;           // at 0x62C
    f32 dist_vv1;                    // at 0x630
    f32 err_dist_min;                // at 0x634
    WPADSamplingCallback sampling_cb; // at 0x638
    KPADConnectCallback connect_cb;  // at 0x63C
    u8 reset_req;                    // at 0x640
    u8 ex_reset_req;                 // at 0x641
    u8 dpd_enabled;                  // at 0x642
    u8 dpd_status;                   // at 0x643
    u8 dpd_busy;                     // at 0x644
    u8 dpd_cmd;                      // at 0x645
    u8 dpd_cb_start;                 // at 0x646
    u8 dpd_cb_end;                   // at 0x647
    u8 aiming_req;                   // at 0x648
    u8 aiming_mode;                  // at 0x649
    u8 fs_revise;                    // at 0x64A
    u8 btn_mode;                     // at 0x64B
    u32 pos_mode;                    // at 0x64C
    u32 hor_mode;                    // at 0x650
    u32 dist_mode;                   // at 0x654
    u32 acc_mode;                    // at 0x658
    u32 dev_type;                    // at 0x65C
    u32 ticks[5];                    // at 0x660
    u8 unk_674;                      // at 0x674: numbers of the last two reads
    u8 unk_675;                      // at 0x675
    u8 mpls_mode;                    // at 0x676
    // activeMplsCmd, mplsDevMode3 and pendingMplsCmd: names of the public decompilation
    // github.com/robojumper/sdk_2009-12-11 (KPAD.c)
    u8 activeMplsCmd;                // at 0x677
    u8 mplsDevMode3;                 // at 0x678
    u8 pendingMplsCmd;               // at 0x679
    u8 mpls_busy;                    // at 0x67A
    u8 mpls_cb_start;                // at 0x67B
    u8 mpls_cb_end;                  // at 0x67C
    u8 mpls_wait;                    // at 0x67D
    u8 acc_scale_req;                // at 0x67E
    KPADCallback mpls_callback;      // at 0x680
} KPADInternal;                      // size 0x688

static char kpad_version_str[] =
    "<< RVL_SDK - KPAD \trelease build: Aug 23 2010 19:48:23 (0x4302_145) >>";
const char* __KPADVersion = kpad_version_str;

f32 idist_org = 1.0f;
Vec2 iaccXY_nrm_hori = {0.0f, -1.0f};
Vec2 isec_nrm_hori = {1.0f, 0.0f};
f32 kp_obj_interval = 0.2f;
f32 kp_acc_horizon_pw = 0.05f;
f32 kp_ah_circle_radius = 0.07f;
f32 kp_ah_circle_pw = 0.06f;
u16 kp_ah_circle_ct = 100;
f32 kp_err_outside_frame = 0.05f;
f32 kp_err_dist_max = 3.0f;
f32 kp_err_dist_speed = 0.04f;
f32 kp_err_first_inpr = 0.9f;
f32 kp_err_next_inpr = 0.9f;
f32 kp_err_acc_inpr = 0.9f;
f32 kp_err_up_inpr = 0.7f;
f32 kp_err_near_pos = 0.1f;
s32 kp_fs_fstick_min = 15;
s32 kp_fs_fstick_max = 71;
s32 kp_cl_stick_min = 60;
s32 kp_cl_stick_max = 308;
s32 kp_cl_trigger_min = 30;
s32 kp_cl_trigger_max = 180;
f32 kp_rm_acc_max = 3.4f;
f32 kp_fs_acc_max = 2.1f;
s32 kp_ex_trigger_max = 0x100;
s32 kp_ex_analog_max = 0x400;
f32 kp_wbc_ave_count = 400.0f;
u8 kp_wbc_wait_count = 200;
// 0.2 kg each, for every 34 kg of weight; the name is descriptive
u8 kp_wbc_tolerances[] = {2, 2, 3, 5, 5, 5};
f32 kp_fs_revise_deg = 24.0f;

f32 kp_err_dist_min;
f32 kp_dist_vv1;
u8 kp_wbc_issued;
s8 kp_wbc_enabled;
s8 kp_wbc_tgc_weight_err;
s16 kp_wbc_tgc_weight_wait;
u8 kp_wbc_tgc_weight_done;
u8 kp_wbc_zero_point_wait;
s8 kp_wbc_zero_point_done;
u8 kp_wbc_failure_count;
u16 kp_wbc_ave_sample_count;
f64 kp_wbc_tgc_weight;
f64 kp_wbc_min_weight;
f64 kp_wbc_max_weight;
f32 kp_wbc_tolerance;  // largest difference of two samples, the name is descriptive
Vec2 Vec2_0;
u8 kp_initialized;
s32 kp_ex_analog_min;
s32 kp_ex_trigger_min;
s32 kp_stick_clamp_cross;
Vec2 icenter_org;

KPADInternal inside_kpads[4];
Mtx kp_fs_rot;
f64 kp_wbc_weight_ave[4];
f64 kp_wbc_ave_sample[4];

void KPADiControlDpdCallback(s32 chan, s32 result);
void KPADiControlMplsCallback(s32 chan, s32 result);
void KPADiSamplingCallback(s32 chan);
void KPADiConnectCallback(s32 chan, s32 result);
s32 KPADiRead(s32 chan, KPADStatus* samples, u32 length, s32* result, BOOL param5);
// dead-stripped: declared in revolution/kpad/KPAD.h. Its zero-pulse test
// and +0.5f rounding are the only surviving evidence: the first two .sdata2
// pool entries of this TU (0.0f, 0.5f) precede reset_kpad's constants.
void KPADSetBtnRepeat(s32 chan, f32 delay, f32 pulse) {
    KPADInternal* kp = &inside_kpads[chan];

    if (pulse != 0.0f) {
        kp->btn_repeat_delay = (u16)(delay + 0.5f);
        kp->btn_repeat_pulse = (u16)(pulse + 0.5f);
    } else {
        kp->btn_repeat_delay = 0;
        kp->btn_repeat_pulse = 0;
    }
}

void reset_kpad(s32 chan) {
    KPADInternal* kp = &inside_kpads[chan];
    KPADObject* op;
    KPADStatus* sp = &kp->status;

    kp->reset_req = 0;
    kp->kobj_frame_min_x = -1.0f + kp_err_outside_frame;
    kp->kobj_frame_max_x = 1.0f - kp_err_outside_frame;
    kp->kobj_frame_min_y = -0.75f + kp_err_outside_frame;
    kp->kobj_frame_max_y = 0.75f - kp_err_outside_frame;
    kp->dist_speed_1 = 1.0f / kp_err_dist_speed;
    kp->dist_speedM_1 = -1.0f / kp_err_dist_speed;
    kp->ah_circle_radius2 = kp_ah_circle_radius * kp_ah_circle_radius;
    kp->err_dist_min = kp_err_dist_min;
    kp->dist_vv1 = kp_dist_vv1;

    sp->hold = sp->trig = sp->release = 0;
    kp->btn_repeat_time = 0;
    kp->btn_repeat_next = kp->btn_repeat_delay;
    kp->status.dpd_valid_fg = 0;
    kp->unk_5ea = 0;

    sp->pos = sp->vec = Vec2_0;
    sp->speed = 0.0f;

    sp->horizon.x = kp->acc_horizon.x = kp->obj_horizon.x = 1.0f;
    sp->horizon.y = kp->acc_horizon.y = kp->obj_horizon.y = 0.0f;
    sp->hori_vec = Vec2_0;
    sp->hori_speed = 0.0f;

    sp->acc_vertical.x = 1.0f;
    sp->acc_vertical.y = 0.0f;

    sp->dist = kp->dist_org;
    sp->dist_vec = sp->dist_speed = 0.0f;

    kp->sec_dist = sp->dist;
    kp->sec_length = kp->trust_sec_length = kp->dist_vv1 / kp->sec_dist;
    kp->sec_nrm = kp->sec_nrm_hori;

    sp->acc.x = sp->acc.z = 0.0f;
    sp->acc.y = -1.0f;
    sp->acc_value = 1.0f;
    sp->acc_speed = 0.0f;
    kp->hard_acc = sp->acc;

    kp->ah_circle_pos = kp->acc_horizon;
    kp->ah_circle_ct = kp_ah_circle_ct;

    kp->valid_objs = 0;

    op = &kp->kobj_sample[3];
    do {
        op->error_fg = -1;
    } while (--op >= kp->kobj_sample);

    op = &kp->kobj_regular[1];
    do {
        op->error_fg = -1;
    } while (--op >= kp->kobj_regular);

    kp->kp_ex_new = 0;
    kp->ex_reset_req = 1;
}

void KPADEnableAimingMode(s32 chan) {
    inside_kpads[chan].aiming_req = 1;
    inside_kpads[chan].aiming_mode = 1;
}

u8 KPADIsEnableAimingMode(s32 chan) {
    return inside_kpads[chan].aiming_mode;
}

f32 KPADGetSensorHeight(s32 chan) {
    return inside_kpads[chan].center_org.y;
}

void calc_button_repeat(KPADInternal* pad, u32 mode, u32 delta) {
    if (pad->status.trig != 0 || pad->status.release != 0) {
        pad->btn_repeat_time = 0;
        pad->btn_repeat_next = pad->btn_repeat_delay;
        if (pad->status.trig != 0) {
            if (pad->btn_repeat_pulse != 0) {
                pad->status.hold |= 0x80000000;
            }
        }
    } else if (pad->status.hold != 0) {
        pad->btn_repeat_time += delta;
        if (pad->btn_repeat_time >= 0x9C40) {
            pad->btn_repeat_time -= 0x9C40;
        }
        if (pad->btn_repeat_time >= pad->btn_repeat_next) {
            pad->status.hold |= 0x80000000;
            pad->btn_repeat_next += pad->btn_repeat_pulse;
            if (pad->btn_repeat_time >= 0x4E20) {
                pad->btn_repeat_time -= 0x4E20;
                pad->btn_repeat_next -= 0x4E20;
            }
        }
    }

    if ((mode - 0x10) <= 3 || mode == 2 || mode == 7) {
        if (pad->status.ex_status.cl.trig != 0 || pad->status.ex_status.cl.release != 0) {
            pad->btn_cl_repeat_time = 0;
            pad->btn_cl_repeat_next = pad->btn_repeat_delay;
            if (pad->status.ex_status.cl.trig != 0) {
                if (pad->btn_repeat_pulse != 0) {
                    pad->status.ex_status.cl.hold |= 0x80000000;
                }
            }
        } else if (pad->status.ex_status.cl.hold != 0) {
            pad->btn_cl_repeat_time += delta;
            if (pad->btn_cl_repeat_time >= 0x9C40) {
                pad->btn_cl_repeat_time -= 0x9C40;
            }
            if (pad->btn_cl_repeat_time >= pad->btn_cl_repeat_next) {
                pad->status.ex_status.cl.hold |= 0x80000000;
                pad->btn_cl_repeat_next += pad->btn_repeat_pulse;
                if (pad->btn_cl_repeat_time >= 0x4E20) {
                    pad->btn_cl_repeat_time -= 0x4E20;
                    pad->btn_cl_repeat_next -= 0x4E20;
                }
            }
        }
    }
}

void read_kpad_button(KPADInternal* kp, u32 dev_type, u32 count, u32 buttons,
                      u32 fs_buttons, u32 cl_buttons) {
    u32 old;
    u32 change;

    old = kp->status.hold & 0xFFFF;
    kp->status.hold = buttons & 0x9FFF;

    if (dev_type == WPAD_DEV_FREESTYLE || dev_type == WPAD_DEV_MPLS_PT_FS) {
        kp->status.hold |= (kp->ex_reset_req ? 0 : fs_buttons) & 0x6000;
    }

    change = kp->status.hold ^ old;
    kp->status.trig = change & kp->status.hold;
    kp->status.release = change & old;

    if ((dev_type >= WPAD_DEV_TRAIN && dev_type <= WPAD_DEV_TAIKO) ||
        dev_type == WPAD_DEV_CLASSIC || dev_type == WPAD_DEV_MPLS_PT_CLASSIC) {
        u32 change;
        u32 old;
        u32 hold;

        hold = kp->ex_reset_req ? 0 : cl_buttons;
        old = kp->status.ex_status.cl.hold & 0xFFFF;
        kp->status.ex_status.cl.hold = hold & 0xFFFF;

        change = kp->status.ex_status.cl.hold ^ old;
        kp->status.ex_status.cl.trig = change & kp->status.ex_status.cl.hold;
        kp->status.ex_status.cl.release = change & old;
    }

    calc_button_repeat(kp, dev_type, count);
}

void calc_acc(KPADInternal* kp, f32* acc, f32 acc2) {
    f32 f1, f2, f3;

    f3 = *acc;
    f2 = acc2 - f3;

    if (kp->acc_mode == 0) {
        if (f2 < 0.0f) {
            f1 = -f2;
        } else {
            f1 = f2;
        }

        if (f1 >= kp->acc_play_radius) {
            f1 = 1.0f;
        } else {
            f1 /= kp->acc_play_radius;
            f1 *= f1;
            f1 *= f1;
        }
        f1 *= kp->acc_sensitivity;
        *acc += f1 * f2;
    } else {
        if (f2 < -kp->acc_play_radius) {
            *acc = f3 + kp->acc_sensitivity * (f2 + kp->acc_play_radius);
        } else if (f2 > kp->acc_play_radius) {
            *acc = f3 + kp->acc_sensitivity * (f2 - kp->acc_play_radius);
        }
    }
}

void calc_acc_horizon(KPADInternal* kp) {
    f32 f1, vx, vy, ax, ay;

    f1 = (f32)sqrt(kp->hard_acc.x * kp->hard_acc.x + kp->hard_acc.y * kp->hard_acc.y);
    if (f1 == 0.0f || f1 >= 2.0f) {
        return;
    }
    ax = kp->hard_acc.x / f1;
    ay = kp->hard_acc.y / f1;

    if (f1 > 1.0f) {
        f1 = 2.0f - f1;
    }
    f1 *= f1 * kp_acc_horizon_pw;

    vx = kp->accXY_nrm_hori.x * ax + kp->accXY_nrm_hori.y * ay;
    vy = kp->accXY_nrm_hori.y * ax - kp->accXY_nrm_hori.x * ay;
    ax = (vx - kp->acc_horizon.x) * f1 + kp->acc_horizon.x;
    ay = (vy - kp->acc_horizon.y) * f1 + kp->acc_horizon.y;

    f1 = (f32)sqrt(ax * ax + ay * ay);
    if (f1 == 0.0f) {
        return;
    }
    kp->acc_horizon.x = ax / f1;
    kp->acc_horizon.y = ay / f1;

    kp->ah_circle_pos.x += (kp->acc_horizon.x - kp->ah_circle_pos.x) * kp_ah_circle_pw;
    kp->ah_circle_pos.y += (kp->acc_horizon.y - kp->ah_circle_pos.y) * kp_ah_circle_pw;

    vx = kp->acc_horizon.x - kp->ah_circle_pos.x;
    vy = kp->acc_horizon.y - kp->ah_circle_pos.y;
    if (vx * vx + vy * vy <= kp->ah_circle_radius2) {
        if (kp->ah_circle_ct != 0) {
            --kp->ah_circle_ct;
        }
    } else {
        kp->ah_circle_ct = kp_ah_circle_ct;
    }
}

void calc_acc_vertical(KPADInternal* kp) {
    KPADStatus* sp = &kp->status;
    f32 f1, f2, ax, ay;

    ax = (f32)sqrt(f2 = kp->hard_acc.x * kp->hard_acc.x + kp->hard_acc.y * kp->hard_acc.y);
    ay = -kp->hard_acc.z;
    f1 = (f32)sqrt(f2 + ay * ay);
    if (f1 == 0.0f || f1 >= 2.0f) {
        return;
    }
    ax = ax / f1;
    ay /= f1;

    if (f1 > 1.0f) {
        f1 = 2.0f - f1;
    }
    f1 *= f1 * kp_acc_horizon_pw;

    ax = (ax - sp->acc_vertical.x) * f1 + sp->acc_vertical.x;
    ay = (ay - sp->acc_vertical.y) * f1 + sp->acc_vertical.y;

    f1 = (f32)sqrt(ax * ax + ay * ay);
    if (f1 == 0.0f) {
        return;
    }
    sp->acc_vertical.x = ax / f1;
    sp->acc_vertical.y = ay / f1;
}

static f32 clamp_acc(f32 acc, f32 clamp) {
    if (acc < 0.0f) {
        clamp = -clamp;
        if (acc < clamp) {
            return clamp;
        }
    } else if (acc > clamp) {
        return clamp;
    }
    return acc;
}

void read_kpad_acc(KPADInternal* kp, KPADUnifiedWpadStatus* uwp) {
    KPADStatus* sp = &kp->status;
    Vec t;
    Vec vec;

    switch (uwp->fmt) {
    case WPAD_FMT_CORE_BTN_ACC:
    case WPAD_FMT_CORE_BTN_ACC_DPD:
    case WPAD_FMT_FS_BTN_ACC:
    case WPAD_FMT_FS_BTN_ACC_DPD:
    case WPAD_FMT_CLASSIC_BTN_ACC:
    case WPAD_FMT_CLASSIC_BTN_ACC_DPD:
    case WPAD_FMT_GUITAR:
    case WPAD_FMT_DRUM:
    case WPAD_FMT_MOTION_PLUS:
    case WPAD_FMT_TAIKO:
    case WPAD_FMT_BULK:
    case WPAD_FMT_20:
        break;

    default:
        return;
    }

    kp->hard_acc.x = clamp_acc((f32)-uwp->u.core.accX * kp->acc_scale_x, kp_rm_acc_max);
    kp->hard_acc.y = clamp_acc((f32)-uwp->u.core.accZ * kp->acc_scale_z, kp_rm_acc_max);
    kp->hard_acc.z = clamp_acc((f32)uwp->u.core.accY * kp->acc_scale_y, kp_rm_acc_max);

    vec = sp->acc;
    calc_acc(kp, &sp->acc.x, kp->hard_acc.x);
    calc_acc(kp, &sp->acc.y, kp->hard_acc.y);
    calc_acc(kp, &sp->acc.z, kp->hard_acc.z);
    sp->acc_value =
        (f32)sqrt(sp->acc.x * sp->acc.x + sp->acc.y * sp->acc.y + sp->acc.z * sp->acc.z);

    vec.x -= sp->acc.x;
    vec.y -= sp->acc.y;
    vec.z -= sp->acc.z;
    sp->acc_speed = (f32)sqrt(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z);
    calc_acc_horizon(kp);
    calc_acc_vertical(kp);

    if ((uwp->u.core.err == WPAD_ERR_OK && uwp->u.core.dev == WPAD_DEV_FREESTYLE &&
         (uwp->fmt == WPAD_FMT_FS_BTN_ACC || uwp->fmt == WPAD_FMT_FS_BTN_ACC_DPD)) ||
        (uwp->u.core.dev == WPAD_DEV_MPLS_PT_FS && uwp->fmt == WPAD_FMT_MOTION_PLUS &&
         (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID))) {

        if (uwp->u.core.dev == WPAD_DEV_FREESTYLE) {
            t.x = clamp_acc((f32)-uwp->u.fs.fsAccX * kp->fs_acc_scale_x, kp_fs_acc_max);
            t.y = clamp_acc((f32)-uwp->u.fs.fsAccZ * kp->fs_acc_scale_z, kp_fs_acc_max);
            t.z = clamp_acc((f32)uwp->u.fs.fsAccY * kp->fs_acc_scale_y, kp_fs_acc_max);
        } else {
            t.x = clamp_acc((f32)-uwp->u.mp.ext.fs.fsAccX * kp->fs_acc_scale_x, kp_fs_acc_max);
            t.y = clamp_acc((f32)-uwp->u.mp.ext.fs.fsAccZ * kp->fs_acc_scale_z, kp_fs_acc_max);
            t.z = clamp_acc((f32)uwp->u.mp.ext.fs.fsAccY * kp->fs_acc_scale_y, kp_fs_acc_max);
        }

        if (kp->fs_revise) {
            PSMTXMultVec(kp_fs_rot, &t, &t);
        }

        vec = sp->ex_status.fs.acc;
        calc_acc(kp, &sp->ex_status.fs.acc.x, t.x);
        calc_acc(kp, &sp->ex_status.fs.acc.y, t.y);
        calc_acc(kp, &sp->ex_status.fs.acc.z, t.z);
        sp->ex_status.fs.acc_value =
            (f32)sqrt(sp->ex_status.fs.acc.x * sp->ex_status.fs.acc.x +
                      sp->ex_status.fs.acc.y * sp->ex_status.fs.acc.y +
                      sp->ex_status.fs.acc.z * sp->ex_status.fs.acc.z);

        vec.x -= sp->ex_status.fs.acc.x;
        vec.y -= sp->ex_status.fs.acc.y;
        vec.z -= sp->ex_status.fs.acc.z;
        sp->ex_status.fs.acc_speed =
            (f32)sqrt(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z);
    }
}

s8 select_2obj_first(KPADInternal* kp) {
    KPADObject* op1;
    KPADObject* op2;
    KPADObject* best1;
    KPADObject* best2;
    f32 one;
    f32 best;
    f32 zero;
    f32 d;
    f32 dist;
    f32 inv;
    f32 ny, nx;
    f32 s;
    Vec2 n;

    best = kp_err_first_inpr;
    zero = 0.0f;
    one = 1.0f;

    op1 = kp->kobj_sample;
    do {
        if (op1->error_fg != 0) {
            continue;
        }

        op2 = op1 + 1;
        do {
            if (op2->error_fg != 0) {
                continue;
            }

            nx = op2->center.x - op1->center.x;
            ny = op2->center.y - op1->center.y;
            dist = (f32)sqrt(nx * nx + ny * ny);
            inv = one / dist;
            nx *= inv;
            ny *= inv;
            n.x = kp->sec_nrm_hori.x * nx + kp->sec_nrm_hori.y * ny;
            n.y = kp->sec_nrm_hori.y * nx - kp->sec_nrm_hori.x * ny;
            s = kp->dist_vv1 * inv;
            if (s <= kp->err_dist_min || s >= kp_err_dist_max) {
                continue;
            }

            d = kp->acc_horizon.x * n.x + kp->acc_horizon.y * n.y;
            if (d < zero) {
                d = -d;
                if (d > best) {
                    best = d;
                    best1 = op2;
                    best2 = op1;
                }
            } else {
                if (d > best) {
                    best = d;
                    best1 = op1;
                    best2 = op2;
                }
            }
        } while (++op2 <= &kp->kobj_sample[3]);
    } while (++op1 < &kp->kobj_sample[3]);

    if (best == kp_err_first_inpr) {
        return 0;
    }

    kp->kobj_regular[0] = *best1;
    kp->kobj_regular[1] = *best2;
    return 2;
}

s8 select_2obj_continue(KPADInternal* kp) {
    KPADObject* op1;
    KPADObject* op2;
    KPADObject* best1;
    KPADObject* best2;
    f32 best = 2.0f;
    f32 d;
    f32 dist;
    f32 inv;
    f32 vx, vy;
    Vec2 nrm;
    s32 neg;

    op1 = kp->kobj_sample;
    do {
        if (op1->error_fg != 0) {
            continue;
        }

        op2 = op1 + 1;
        do {
            if (op2->error_fg != 0) {
                continue;
            }

            vx = op2->center.x - op1->center.x;
            vy = op2->center.y - op1->center.y;
            dist = (f32)sqrt(vx * vx + vy * vy);
            inv = 1.0f / dist;
            nrm.x = vx * inv;
            nrm.y = vy * inv;
            inv *= kp->dist_vv1;
            if (inv <= kp->err_dist_min || inv >= kp_err_dist_max) {
                continue;
            }

            inv -= kp->sec_dist;
            if (inv < 0.0f) {
                inv *= kp->dist_speedM_1;
            } else {
                inv *= kp->dist_speed_1;
            }
            if (inv >= 1.0f) {
                continue;
            }

            d = kp->sec_nrm.x * nrm.x + kp->sec_nrm.y * nrm.y;
            if (d < 0.0f) {
                d = -d;
                neg = 1;
            } else {
                neg = 0;
            }
            if (d <= kp_err_next_inpr) {
                continue;
            }

            inv += (1.0f - d) / (1.0f - kp_err_next_inpr);
            if (inv < best) {
                best = inv;
                if (neg != 0) {
                    best1 = op2;
                    best2 = op1;
                } else {
                    best1 = op1;
                    best2 = op2;
                }
            }
        } while (++op2 <= &kp->kobj_sample[3]);
    } while (++op1 < &kp->kobj_sample[3]);

    if (best == 2.0f) {
        return 0;
    }

    kp->kobj_regular[0] = *best1;
    kp->kobj_regular[1] = *best2;
    return 2;
}

s8 select_1obj_first(KPADInternal* kp) {
    KPADObject* op1;
    f32 vx, vy;
    Vec2 p1, p2;

    vx = kp->sec_nrm_hori.x * kp->acc_horizon.x + kp->sec_nrm_hori.y * kp->acc_horizon.y;
    vy = kp->sec_nrm_hori.y * kp->acc_horizon.x - kp->sec_nrm_hori.x * kp->acc_horizon.y;
    vx *= kp->trust_sec_length;
    vy *= kp->trust_sec_length;

    op1 = kp->kobj_sample;
    do {
        if (op1->error_fg != 0) {
            continue;
        }

        p1.x = op1->center.x - vx;
        p1.y = op1->center.y - vy;
        p2.x = op1->center.x + vx;
        p2.y = op1->center.y + vy;

        if (p1.x <= kp->kobj_frame_min_x || p1.x >= kp->kobj_frame_max_x ||
            p1.y <= kp->kobj_frame_min_y || p1.y >= kp->kobj_frame_max_y) {
            if (p2.x > kp->kobj_frame_min_x && p2.x < kp->kobj_frame_max_x &&
                p2.y > kp->kobj_frame_min_y && p2.y < kp->kobj_frame_max_y) {
                kp->kobj_regular[1] = *op1;
                kp->kobj_regular[0].center = p1;
                kp->kobj_regular[0].error_fg = 0;
                kp->kobj_regular[0].state_fg = -1;
                return -1;
            }
        } else {
            if (p2.x <= kp->kobj_frame_min_x || p2.x >= kp->kobj_frame_max_x ||
                p2.y <= kp->kobj_frame_min_y || p2.y >= kp->kobj_frame_max_y) {
                kp->kobj_regular[0] = *op1;
                kp->kobj_regular[1].center = p2;
                kp->kobj_regular[1].error_fg = 0;
                kp->kobj_regular[1].state_fg = -1;
                return -1;
            }
        }
    } while (++op1 < &kp->kobj_sample[4]);

    return 0;
}

s8 select_1obj_continue(KPADInternal* kp) {
    KPADObject* op1;
    KPADObject* op2;
    KPADObject* rp1;
    KPADObject* rp2;
    f32 f1, vx, vy;
    f32 min = kp_err_near_pos * kp_err_near_pos;

    op1 = kp->kobj_regular;
    do {
        if (op1->error_fg != 0) {
            continue;
        }
        if (op1->state_fg != 0) {
            continue;
        }

        op2 = kp->kobj_sample;
        do {
            if (op2->error_fg != 0) {
                continue;
            }

            vx = op1->center.x - op2->center.x;
            vy = op1->center.y - op2->center.y;
            f1 = vx * vx + vy * vy;
            if (f1 < min) {
                min = f1;
                rp1 = op1;
                rp2 = op2;
            }
        } while (++op2 < &kp->kobj_sample[4]);
    } while (++op1 < &kp->kobj_regular[2]);

    if (min == kp_err_near_pos * kp_err_near_pos) {
        return 0;
    }

    *rp1 = *rp2;
    kp->sec_nrm.x = kp->sec_nrm_hori.x * kp->acc_horizon.x + kp->sec_nrm_hori.y * kp->acc_horizon.y;
    kp->sec_nrm.y = kp->sec_nrm_hori.y * kp->acc_horizon.x - kp->sec_nrm_hori.x * kp->acc_horizon.y;

    vx = kp->sec_length * kp->sec_nrm.x;
    vy = kp->sec_length * kp->sec_nrm.y;
    if (rp1 == &kp->kobj_regular[0]) {
        kp->kobj_regular[1].center.x = rp1->center.x + vx;
        kp->kobj_regular[1].center.y = rp1->center.y + vy;
        kp->kobj_regular[1].error_fg = 0;
        kp->kobj_regular[1].state_fg = -1;
    } else {
        kp->kobj_regular[0].center.x = rp1->center.x - vx;
        kp->kobj_regular[0].center.y = rp1->center.y - vy;
        kp->kobj_regular[0].error_fg = 0;
        kp->kobj_regular[0].state_fg = -1;
    }

    if (kp->status.dpd_valid_fg < 0) {
        return -1;
    }
    return 1;
}

void calc_dpd_variable(KPADInternal* kp, s8 valid_fg) {
    KPADStatus* sp = &kp->status;
    f32 f1, f2, dist, len;
    Vec2 pos, vec;

    if (valid_fg == 0) {
        sp->dpd_valid_fg = 0;
        return;
    }

    pos.x = kp->sec_nrm_hori.x * kp->sec_nrm.x + kp->sec_nrm_hori.y * kp->sec_nrm.y;
    pos.y = kp->sec_nrm_hori.y * kp->sec_nrm.x - kp->sec_nrm_hori.x * kp->sec_nrm.y;

    if (sp->dpd_valid_fg == 0) {
        sp->horizon = pos;
        sp->hori_vec = Vec2_0;
        sp->hori_speed = 0.0f;
    } else {
        vec.x = pos.x - sp->horizon.x;
        vec.y = pos.y - sp->horizon.y;
        len = (f32)sqrt(vec.x * vec.x + vec.y * vec.y);

        if (kp->hor_mode == 0) {
            if (len >= kp->hor_play_radius) {
                f1 = 1.0f;
            } else {
                f1 = len / kp->hor_play_radius;
                f1 *= f1;
                f1 *= f1;
            }
            f1 *= kp->hor_sensitivity;
            vec.x = f1 * vec.x + sp->horizon.x;
            vec.y = f1 * vec.y + sp->horizon.y;
            f1 = (f32)sqrt(vec.x * vec.x + vec.y * vec.y);
            vec.x /= f1;
            vec.y /= f1;

            sp->hori_vec.x = vec.x - sp->horizon.x;
            sp->hori_vec.y = vec.y - sp->horizon.y;
            sp->hori_speed = (f32)sqrt(sp->hori_vec.x * sp->hori_vec.x + sp->hori_vec.y * sp->hori_vec.y);

            sp->horizon = vec;
        } else {
            if (len > kp->hor_play_radius) {
                f1 = (len - kp->hor_play_radius) / len * kp->hor_sensitivity;
                vec.x = vec.x * f1 + sp->horizon.x;
                vec.y = vec.y * f1 + sp->horizon.y;
                f1 = (f32)sqrt(vec.x * vec.x + vec.y * vec.y);
                vec.x /= f1;
                vec.y /= f1;

                sp->hori_vec.x = vec.x - sp->horizon.x;
                sp->hori_vec.y = vec.y - sp->horizon.y;
                sp->hori_speed = (f32)sqrt(sp->hori_vec.x * sp->hori_vec.x + sp->hori_vec.y * sp->hori_vec.y);

                sp->horizon = vec;
            } else {
                sp->hori_vec = Vec2_0;
                sp->hori_speed = 0.0f;
            }
        }
    }

    dist = kp->dist_vv1 / kp->sec_length;

    if (sp->dpd_valid_fg == 0) {
        sp->dist = dist;
        sp->dist_vec = 0.0f;
        sp->dist_speed = 0.0f;
    } else {
        f2 = dist - sp->dist;
        if (f2 < 0.0f) {
            f1 = -f2;
        } else {
            f1 = f2;
        }

        if (kp->dist_mode == 0) {
            if (f1 >= kp->dist_play_radius) {
                f1 = 1.0f;
            } else {
                f1 /= kp->dist_play_radius;
                f1 *= f1;
                f1 *= f1;
            }
            f1 *= kp->dist_sensitivity;

            sp->dist_vec = f1 * f2;
            if (sp->dist_vec < 0.0f) {
                sp->dist_speed = -sp->dist_vec;
            } else {
                sp->dist_speed = sp->dist_vec;
            }

            sp->dist += sp->dist_vec;
        } else {
            if (f1 > kp->dist_play_radius) {
                f1 = (f1 - kp->dist_play_radius) / f1 * kp->dist_sensitivity;
                sp->dist_vec = f1 * f2;
                if (sp->dist_vec < 0.0f) {
                    sp->dist_speed = -sp->dist_vec;
                } else {
                    sp->dist_speed = sp->dist_vec;
                }

                sp->dist += sp->dist_vec;
            } else {
                sp->dist_vec = 0.0f;
                sp->dist_speed = 0.0f;
            }
        }
    }

    pos.x = (kp->kobj_regular[0].center.x + kp->kobj_regular[1].center.x) * 0.5f;
    pos.y = (kp->kobj_regular[0].center.y + kp->kobj_regular[1].center.y) * 0.5f;
    f1 = kp->sec_nrm.x * kp->sec_nrm_hori.x + kp->sec_nrm.y * kp->sec_nrm_hori.y;
    f2 = -kp->sec_nrm.y * kp->sec_nrm_hori.x + kp->sec_nrm.x * kp->sec_nrm_hori.y;
    vec.x = f1 * pos.x - f2 * pos.y;
    vec.y = f2 * pos.x + f1 * pos.y;
    vec.x = (kp->center_org.x - vec.x) * kp->dpd2pos_scale;
    vec.y = (kp->center_org.y - vec.y) * kp->dpd2pos_scale;
    pos.x = -kp->accXY_nrm_hori.y * vec.x + kp->accXY_nrm_hori.x * vec.y;
    pos.y = -kp->accXY_nrm_hori.x * vec.x - kp->accXY_nrm_hori.y * vec.y;
    kp->hard_pos = pos;
    if (sp->dpd_valid_fg == 0) {
        sp->pos = pos;
        sp->vec = Vec2_0;
        sp->speed = 0.0f;
    } else {
        vec.x = pos.x - sp->pos.x;
        vec.y = pos.y - sp->pos.y;
        len = (f32)sqrt(vec.x * vec.x + vec.y * vec.y);

        if (kp->pos_mode == 0) {
            if (len >= kp->pos_play_radius) {
                f1 = 1.0f;
            } else {
                f1 = len / kp->pos_play_radius;
                f1 *= f1;
                f1 *= f1;
            }
            f1 *= kp->pos_sensitivity;

            sp->vec.x = f1 * vec.x;
            sp->vec.y = f1 * vec.y;
            sp->speed = (f32)sqrt(sp->vec.x * sp->vec.x + sp->vec.y * sp->vec.y);

            sp->pos.x += sp->vec.x;
            sp->pos.y += sp->vec.y;
        } else {
            if (len > kp->pos_play_radius) {
                f1 = (len - kp->pos_play_radius) / len * kp->pos_sensitivity;
                sp->vec.x = f1 * vec.x;
                sp->vec.y = f1 * vec.y;
                sp->speed = (f32)sqrt(sp->vec.x * sp->vec.x + sp->vec.y * sp->vec.y);

                sp->pos.x += sp->vec.x;
                sp->pos.y += sp->vec.y;
            } else {
                sp->vec = Vec2_0;
                sp->speed = 0.0f;
            }
        }
    }

    sp->dpd_valid_fg = valid_fg;
}

void read_kpad_dpd(KPADInternal* kp, KPADUnifiedWpadStatus* uwp) {
    s8 valid_fg;
    KPADObject* op;
    KPADObject* op2;
    KPADObject* end;
    f32 f1, f2, f3;
    u8 fmt;

    fmt = uwp->fmt;

    if (fmt == WPAD_FMT_CORE_BTN_ACC_DPD || fmt == WPAD_FMT_FS_BTN_ACC_DPD ||
        fmt == WPAD_FMT_CLASSIC_BTN_ACC_DPD ||
        (fmt == WPAD_FMT_GUITAR && kp->dpd_status != 0) ||
        (fmt == WPAD_FMT_DRUM && kp->dpd_status != 0) ||
        (fmt == WPAD_FMT_TAIKO && kp->dpd_status != 0) ||
        (fmt == WPAD_FMT_MOTION_PLUS && kp->dpd_status != 0)) {
        DPDObject* wobj_p = &uwp->u.core.obj[3];
        KPADObject* kobj_p = &kp->kobj_sample[3];

        do {
            if (wobj_p->size != 0) {
                // DPD pixels (0..1023 x 0..767) to [-1, 1] x [-0.75, 0.75].
                kobj_p->center.x = (f32)(s32)wobj_p->x * 0.001953125f - 0.99902344f;
                kobj_p->center.y = (f32)(s32)wobj_p->y * 0.001953125f - 0.74902344f;
                kobj_p->error_fg = 0;
                kobj_p->state_fg = 0;
            } else {
                kobj_p->error_fg = -1;
            }
            --wobj_p;
        } while (--kobj_p >= kp->kobj_sample);
    } else {
        op = &kp->kobj_sample[3];
        do {
            op->error_fg = -1;
        } while (--op >= kp->kobj_sample);
    }

    end = &kp->kobj_sample[3];
    op = end;
    do {
        if (op->error_fg >= 0) {
            if (op->center.x <= kp->kobj_frame_min_x || op->center.x >= kp->kobj_frame_max_x ||
                op->center.y <= kp->kobj_frame_min_y || op->center.y >= kp->kobj_frame_max_y) {
                op->error_fg |= 1;
            }
        }
    } while (--op >= kp->kobj_sample);

    op2 = kp->kobj_sample;
    do {
        if (op2->error_fg == 0) {
            op = op2 + 1;
            do {
                if (op->error_fg == 0 && op2->center.x == op->center.x &&
                    op2->center.y == op->center.y) {
                    op->error_fg |= 2;
                }
            } while (++op <= end);
        }
    } while (++op2 < end);

    kp->valid_objs = 0;
    op = &kp->kobj_sample[3];
    do {
        if (op->error_fg == 0) {
            kp->valid_objs++;
        }
    } while (--op >= kp->kobj_sample);

    if (!(kp->status.acc_vertical.x <= kp_err_up_inpr)) {
        s8 d = kp->status.dpd_valid_fg;
        if (d == 2 || d == -2) {
            if (kp->valid_objs >= 2) {
                if ((valid_fg = select_2obj_continue(kp)) != 0) {
                    goto select_ok;
                }
            }
            if (kp->valid_objs >= 1) {
                if ((valid_fg = select_1obj_continue(kp)) != 0) {
                    goto select_ok;
                }
            }
        } else if (d == 1 || d == -1) {
            if (kp->valid_objs >= 2) {
                if ((valid_fg = select_2obj_first(kp)) != 0) {
                    goto select_ok;
                }
            }
            if (kp->valid_objs >= 1) {
                if ((valid_fg = select_1obj_continue(kp)) != 0) {
                    goto select_ok;
                }
            }
        } else {
            if (kp->valid_objs >= 2) {
                if ((valid_fg = select_2obj_first(kp)) != 0) {
                    goto select_ok;
                }
            }
            if (kp->valid_objs == 1) {
                if ((valid_fg = select_1obj_first(kp)) != 0) {
                    goto select_ok;
                }
            }
        }
    }
    valid_fg = 0;

select_ok:
    if (valid_fg != 0) {
        f32 dy, dx;

        dx = kp->kobj_regular[1].center.x - kp->kobj_regular[0].center.x;
        dy = kp->kobj_regular[1].center.y - kp->kobj_regular[0].center.y;
        f3 = (f32)sqrt(dx * dx + dy * dy);
        f2 = 1.0f / f3;
        dx *= f2;
        dy *= f2;
        f1 = kp->dist_vv1 * f2;

        kp->sec_length = f3;
        kp->sec_nrm.x = dx;
        kp->sec_dist = f1;
        kp->sec_nrm.y = dy;
        kp->obj_horizon.x = kp->sec_nrm_hori.x * dx + kp->sec_nrm_hori.y * dy;
        kp->obj_horizon.y = kp->sec_nrm_hori.y * dx - kp->sec_nrm_hori.x * dy;

        if (kp->ah_circle_ct == 0) {
            f1 = kp->obj_horizon.x * kp->acc_horizon.x + kp->obj_horizon.y * kp->acc_horizon.y;
            if (f1 <= kp_err_acc_inpr) {
                kp->kobj_regular[1].error_fg = 1;
                kp->kobj_regular[0].error_fg = 1;
                valid_fg = 0;
            }
        }

        if (kp->status.dpd_valid_fg == 2 && valid_fg == 2) {
            if (kp->unk_5ea == 200) {
                kp->trust_sec_length = kp->sec_length;
            } else {
                kp->unk_5ea++;
            }
        } else {
            kp->unk_5ea = 0;
        }
    } else {
        kp->unk_5ea = 0;
    }

    calc_dpd_variable(kp, valid_fg);
}

void clamp_stick_circle(Vec2* out, s32 x, s32 y, s32 min, s32 max) {
    f32 fx = (f32)x;
    f32 fy = (f32)y;
    f32 fmin = (f32)min;
    f32 fmax = (f32)max;
    f32 len = (f32)sqrt(fx * fx + fy * fy);
    f32 s;

    if (len <= fmin) {
        out->y = 0.0f;
        out->x = 0.0f;
    } else if (len >= fmax) {
        out->x = fx / len;
        out->y = fy / len;
    } else {
        s = (len - fmin) / (fmax - fmin);
        s = s / len;
        out->x = fx * s;
        out->y = fy * s;
    }
}

void clamp_stick_cross(Vec2* out, s32 x, s32 y, s32 min, s32 max) {
    f32 d2;
    f32 len;

    if (x < 0) {
        if (-x <= min) {
            out->x = 0.0f;
        } else if (-x >= max) {
            out->x = 1.0f;
        } else {
            out->x = (f32)(-(x + min)) / (f32)(max - min);
        }
        out->x = -out->x;
    } else {
        if (x <= min) {
            out->x = 0.0f;
        } else if (x >= max) {
            out->x = 1.0f;
        } else {
            out->x = (f32)(x - min) / (f32)(max - min);
        }
    }

    if (y < 0) {
        if (-y <= min) {
            out->y = 0.0f;
        } else if (-y >= max) {
            out->y = 1.0f;
        } else {
            out->y = (f32)(-(y + min)) / (f32)(max - min);
        }
        out->y = -out->y;
    } else {
        if (y <= min) {
            out->y = 0.0f;
        } else if (y >= max) {
            out->y = 1.0f;
        } else {
            out->y = (f32)(y - min) / (f32)(max - min);
        }
    }

    d2 = out->x * out->x + out->y * out->y;
    if (d2 > 1.0f) {
        len = (f32)sqrt(d2);
        out->x /= len;
        out->y /= len;
    }
}

static void clamp_trigger(f32* trigger, s32 tr, s32 min, s32 max) {
    if (tr <= min) {
        *trigger = 0.0f;
    } else if (tr >= max) {
        *trigger = 1.0f;
    } else {
        *trigger = (f32)(tr - min) / (f32)(max - min);
    }
}

static void reset_ex_fs(KPADInternal* kp, KPADEXStatus* ex) {
    ex->fs.stick = Vec2_0;
    ex->fs.acc.x = ex->fs.acc.z = 0.0f;
    ex->fs.acc.y = -1.0f;
    ex->fs.acc_value = 1.0f;
    ex->fs.acc_speed = 0.0f;
}

static void reset_ex_cl(KPADInternal* kp, KPADEXStatus* ex) {
    ex->cl.lstick = Vec2_0;
    ex->cl.rstick = Vec2_0;
    ex->cl.ltrigger = ex->cl.rtrigger = 0.0f;
    ex->cl.hold = ex->cl.trig = ex->cl.release = 0;
    kp->btn_cl_repeat_time = 0;
    kp->btn_cl_repeat_next = kp->btn_repeat_delay;
}

void read_kpad_ext(KPADInternal* kp, KPADUnifiedWpadStatus* uwp) {
    void (*clamp_stick)(Vec2*, s32, s32, s32, s32) = clamp_stick_circle;
    KPADEXStatus* ex = &kp->status.ex_status;
    f64 total;
    f64 diff;
    s32 i;

    if (kp_stick_clamp_cross) {
        clamp_stick = clamp_stick_cross;
    }

    if (uwp->u.core.dev == WPAD_DEV_FREESTYLE &&
        (uwp->fmt == WPAD_FMT_FS_BTN || uwp->fmt == WPAD_FMT_FS_BTN_ACC ||
         uwp->fmt == WPAD_FMT_FS_BTN_ACC_DPD)) {

        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;
            reset_ex_fs(kp, ex);
        }

        clamp_stick(&ex->fs.stick, uwp->u.fs.fsStickX, uwp->u.fs.fsStickY, kp_fs_fstick_min,
                    kp_fs_fstick_max);

    } else if (uwp->u.core.dev == WPAD_DEV_CLASSIC &&
               (uwp->fmt == WPAD_FMT_CLASSIC_BTN || uwp->fmt == WPAD_FMT_CLASSIC_BTN_ACC ||
                uwp->fmt == WPAD_FMT_CLASSIC_BTN_ACC_DPD)) {

        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;
            reset_ex_cl(kp, ex);
        }

        clamp_stick(&ex->cl.lstick, uwp->u.cl.clLStickX, uwp->u.cl.clLStickY, kp_cl_stick_min,
                    kp_cl_stick_max);
        clamp_stick(&ex->cl.rstick, uwp->u.cl.clRStickX, uwp->u.cl.clRStickY, kp_cl_stick_min,
                    kp_cl_stick_max);
        clamp_trigger(&ex->cl.ltrigger, uwp->u.cl.clTriggerL, kp_cl_trigger_min,
                      kp_cl_trigger_max);
        clamp_trigger(&ex->cl.rtrigger, uwp->u.cl.clTriggerR, kp_cl_trigger_min,
                      kp_cl_trigger_max);

    } else if ((uwp->u.core.dev == WPAD_DEV_GUITAR && uwp->fmt == WPAD_FMT_GUITAR) ||
               (uwp->u.core.dev == WPAD_DEV_DRUM && uwp->fmt == WPAD_FMT_DRUM)) {

        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;
            reset_ex_cl(kp, ex);
        }

        clamp_stick(&ex->cl.lstick, uwp->u.cl.clLStickX, uwp->u.cl.clLStickY, kp_cl_stick_min,
                    kp_cl_stick_max);
        clamp_trigger(&ex->cl.rstick.x, uwp->u.cl.clRStickX, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.rstick.y, uwp->u.cl.clRStickY, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.ltrigger, uwp->u.cl.clTriggerL, kp_ex_trigger_min,
                      kp_ex_trigger_max);
        clamp_trigger(&ex->cl.rtrigger, uwp->u.cl.clTriggerR, kp_ex_trigger_min,
                      kp_ex_trigger_max);

    } else if (uwp->u.core.dev == WPAD_DEV_TRAIN && uwp->fmt == WPAD_FMT_TRAIN) {
        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;
            reset_ex_cl(kp, ex);
        }

        ex->cl.lstick.x = ex->cl.lstick.y = 0.0f;
        ex->cl.rstick.x = ex->cl.rstick.y = 0.0f;
        clamp_trigger(&ex->cl.ltrigger, uwp->u.tr.brake, kp_ex_trigger_min, kp_ex_trigger_max);
        clamp_trigger(&ex->cl.rtrigger, uwp->u.tr.mascon, kp_ex_trigger_min, kp_ex_trigger_max);

    } else if (uwp->u.core.dev == WPAD_DEV_TAIKO && uwp->fmt == WPAD_FMT_TAIKO) {
        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;
            reset_ex_cl(kp, ex);
        }

        clamp_trigger(&ex->cl.lstick.x, uwp->u.cl.clLStickX, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.lstick.y, uwp->u.cl.clLStickY, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.rstick.x, uwp->u.cl.clRStickX, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.rstick.y, uwp->u.cl.clRStickY, kp_ex_analog_min, kp_ex_analog_max);
        clamp_trigger(&ex->cl.ltrigger, uwp->u.cl.clTriggerL, kp_ex_trigger_min,
                      kp_ex_trigger_max);
        clamp_trigger(&ex->cl.rtrigger, uwp->u.cl.clTriggerR, kp_ex_trigger_min,
                      kp_ex_trigger_max);

    } else if (uwp->u.core.dev == WPAD_DEV_BALANCE_CHECKER &&
               uwp->fmt == WPAD_FMT_BALANCE_CHECKER) {

        ex->wbc.err = WBCReadDummy(&uwp->u.bl, ex->wbc.sample, 4);

        if (WBCGetBatteryLevel(uwp->u.bl.battery) == 0) {
            ex->wbc.err = -1;
        } else if (kp_wbc_enabled < 0) {
            ex->wbc.err = -6;
        } else if (kp_wbc_zero_point_done == 0) {
            ex->wbc.err = -7;
        } else if (kp_wbc_zero_point_done <= 3) {
            if (ex->wbc.err == 1) {
                kp_wbc_zero_point_done = -1;
                kp_wbc_tgc_weight_done = 0;
            }

            if (kp_wbc_zero_point_done < 0) {
                ex->wbc.err = -4;
            } else {
                ex->wbc.err = -8;
            }
        } else if (ex->wbc.err == -2) {
            ex->wbc.err = -2;
        } else if (ex->wbc.err >= 0) {
            total = ex->wbc.sample[0] + ex->wbc.sample[1] + ex->wbc.sample[2] + ex->wbc.sample[3];

            for (i = 0; i < 4; i++) {
                kp_wbc_weight_ave[i] =
                    (kp_wbc_ave_count * kp_wbc_weight_ave[i] + ex->wbc.sample[i]) /
                    (1.0f + kp_wbc_ave_count);
                ex->wbc.weight_ave[i] = kp_wbc_weight_ave[i];
            }

            if (total > 150.0) {
                ex->wbc.err = -5;
            } else if (kp_wbc_tgc_weight_done != 0) {
                kp_wbc_tolerance = 0.2f * kp_wbc_tolerances[(u8)(total / 34.0)];
                kp_wbc_tgc_weight_wait++;

                if (kp_wbc_tgc_weight_wait > 2000) {
                    kp_wbc_tgc_weight_err = kp_wbc_tgc_weight_done == 1 ? -3 : -1;
                    kp_wbc_tgc_weight_done = 0;
                } else if (total < 2.0) {
                    kp_wbc_tgc_weight_done = 1;
                }

                if (kp_wbc_tgc_weight_done == 1) {
                    kp_wbc_tgc_weight_err = 1;

                    if (total >= 2.0) {
                        kp_wbc_tgc_weight_done = 2;
                        kp_wbc_ave_sample_count = 0;
                        kp_wbc_max_weight = total;
                        kp_wbc_min_weight = total;
                    }
                } else if (kp_wbc_tgc_weight_done == 2) {
                    kp_wbc_tgc_weight_err = 1;
                    kp_wbc_max_weight = total - kp_wbc_min_weight;

                    if (kp_wbc_max_weight < 0.0) {
                        kp_wbc_max_weight *= -1.0;
                    }

                    if (kp_wbc_max_weight < kp_wbc_tolerance) {
                        kp_wbc_ave_sample_count++;
                    } else {
                        kp_wbc_min_weight += 0.5 * (total - kp_wbc_min_weight);
                        kp_wbc_ave_sample_count = 0;
                    }

                    if (kp_wbc_ave_sample_count > 100) {
                        kp_wbc_tgc_weight_done = 3;
                        kp_wbc_ave_sample_count = 1;

                        for (i = 0; i < 4; i++) {
                            kp_wbc_ave_sample[i] = ex->wbc.sample[i];
                        }

                        kp_wbc_max_weight = total;
                        kp_wbc_min_weight = total;
                    }
                } else if (kp_wbc_tgc_weight_done == 3) {
                    kp_wbc_tgc_weight_err = -4;
                    diff = total - (kp_wbc_ave_sample[0] + kp_wbc_ave_sample[1] +
                                    kp_wbc_ave_sample[2] + kp_wbc_ave_sample[3]);

                    if (diff < 0.0) {
                        diff *= -1.0;
                    }

                    if (diff <= kp_wbc_tolerance) {
                        kp_wbc_ave_sample_count++;

                        for (i = 0; i < 4; i++) {
                            kp_wbc_ave_sample[i] =
                                (kp_wbc_ave_sample[i] * (kp_wbc_ave_sample_count - 1) +
                                 ex->wbc.sample[i]) /
                                kp_wbc_ave_sample_count;
                        }

                        total = ex->wbc.sample[0] + ex->wbc.sample[1] + ex->wbc.sample[2] +
                                ex->wbc.sample[3];

                        if (kp_wbc_min_weight > total) {
                            kp_wbc_min_weight = total;
                        }

                        if (kp_wbc_max_weight < total) {
                            kp_wbc_max_weight = total;
                        }

                        if ((f32)kp_wbc_ave_sample_count == kp_wbc_ave_count) {
                            kp_wbc_tgc_weight_err = 0;
                            WBCGetTGCWeightDummy(kp_wbc_ave_sample[0] + kp_wbc_ave_sample[1] +
                                                     kp_wbc_ave_sample[2] + kp_wbc_ave_sample[3],
                                                 &kp_wbc_tgc_weight, &uwp->u.bl);
                            kp_wbc_tgc_weight_done = 0;
                        }
                    }
                }
            }
        }

        ex->wbc.tgc_weight = kp_wbc_tgc_weight;
        ex->wbc.tgc_weight_err = kp_wbc_tgc_weight_err;

    } else if (((uwp->u.core.dev >= WPAD_DEV_MOTION_PLUS &&
                 uwp->u.core.dev <= WPAD_DEV_MPLS_PT_CLASSIC) ||
                uwp->u.core.dev == WPAD_DEV_MPLS_PT_UNKNOWN) &&
               uwp->fmt == WPAD_FMT_MOTION_PLUS) {

        if (kp->ex_reset_req) {
            kp->ex_reset_req = FALSE;

            if (uwp->u.core.dev == WPAD_DEV_MPLS_PT_FS &&
                (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID)) {
                reset_ex_fs(kp, ex);
            }

            if (uwp->u.core.dev == WPAD_DEV_MPLS_PT_CLASSIC &&
                (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID)) {
                reset_ex_cl(kp, ex);
            }
        }

        if ((uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED) &&
            (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID)) {

            if (uwp->u.core.dev == WPAD_DEV_MPLS_PT_FS) {
                clamp_stick(&ex->fs.stick, uwp->u.mp.ext.fs.fsStickX, uwp->u.mp.ext.fs.fsStickY,
                            kp_fs_fstick_min, kp_fs_fstick_max);
            } else if (uwp->u.core.dev == WPAD_DEV_MPLS_PT_CLASSIC) {
                clamp_stick(&ex->cl.lstick, uwp->u.mp.ext.cl.clLStickX, uwp->u.mp.ext.cl.clLStickY,
                            kp_cl_stick_min, kp_cl_stick_max);
                clamp_stick(&ex->cl.rstick, uwp->u.mp.ext.cl.clRStickX, uwp->u.mp.ext.cl.clRStickY,
                            kp_cl_stick_min, kp_cl_stick_max);
                clamp_trigger(&ex->cl.ltrigger, uwp->u.mp.ext.cl.clTriggerL, kp_cl_trigger_min,
                              kp_cl_trigger_max);
                clamp_trigger(&ex->cl.rtrigger, uwp->u.mp.ext.cl.clTriggerR, kp_cl_trigger_min,
                              kp_cl_trigger_max);
            }
        }
    }
}

static void KPADiMplsSamplingCallback(s32 chan, KPADMPStatus* status) {
    KPADInternal* kp = &inside_kpads[chan];

    if (kp->mpls_status == NULL) {
        return;
    }

    kp->mpls_status--;
    kp->mpls_status->mpls = *status;
}

s32 KPADRead(s32 chan, KPADStatus* samples, u32 length) {
    return KPADiRead(chan, samples, length, NULL, FALSE);
}

// Value of buttons that the sample does not have
#define BUTTONS_NONE 0xFFFF

// Passes the samples on to KMPLS.c. This function and the use of the variables in KPADiRead follow a published source of
// this library (github.com/robojumper/sdk_2009-12-11, KPAD.c).
static void read_kpad_mpls(s32 chan, s32 idx, s32 count, f64 time) {
    KPADInternal* kp = &inside_kpads[chan];
    KPADStatus* sp = &kp->status;
    KPADStatus mpls;

    mpls.acc = kp->hard_acc;
    mpls.pos = kp->hard_pos;
    mpls.horizon = kp->obj_horizon;
    mpls.dpd_valid_fg = kp->status.dpd_valid_fg;

    KMPLSSetKpadRingBuffer(chan, kp->kp_ex, kp->kp_ex_ptr, kp->kp_ex_count);
    KMPLSSetSamplingCallback(KPADiMplsSamplingCallback);
    KMPLSRead(chan, &sp->mpls, idx, count, &mpls, time);
}

s32 KPADiRead(s32 chan, KPADStatus* samples, u32 length, s32* result, BOOL param5) {
    KPADInternal* kp = &inside_kpads[chan];
    s32 i;
    KPADStatus* sp;
    KPADUnifiedWpadStatus* uwp;
    BOOL enabled;
    KPADStatus saved;
    u32 count;
    u32 start;
    u32 total;
    f64 time;
    f64 interval;
    u32 dev_type;
    u32 buttons;
    u32 fs_buttons;
    u32 cl_buttons;
    s32 err = 0;
    s32 idx;
    s32 num = 0;

    if (!kp_initialized) {
        err = -5;
        goto end;
    }

    if (WPADGetStatus() != WPAD_LIB_STATUS_3) {
        err = -3;
        goto end;
    }

    enabled = OSDisableInterrupts();

    if (kp->read_busy) {
        OSRestoreInterrupts(enabled);
        err = -4;
        goto end;
    }

    kp->read_busy = TRUE;

    if (WPADProbe(chan, NULL) == WPAD_ERR_NO_CONTROLLER) {
        reset_kpad(chan);

        if (kp->dpd_callback != NULL && kp->dpd_cb_start && !kp->dpd_cb_end) {
            KPADiControlDpdCallback(chan, WPAD_ERR_OK);
        }

        if (kp->mpls_callback != NULL && kp->mpls_cb_start && !kp->mpls_cb_end) {
            KPADiControlMplsCallback(chan, WPAD_ERR_OK);
        }

        kp->read_busy = FALSE;
        OSRestoreInterrupts(enabled);
        err = -2;
        goto end;
    }

    OSRestoreInterrupts(enabled);

    if (kp->reset_req) {
        kp->status.wpad_err = -4;
        reset_kpad(chan);
    }

    saved = samples[0];

    if (kp->kp_ex_new != 0 && samples != NULL && length != 0) {
        enabled = OSDisableInterrupts();

        count = kp->kp_ex_new;
        if (count > length) {
            count = length;
        }
        i = count;
        kp->kp_ex_new = 0;

        start = kp->ticks[0];
        kp->ticks[0] = kp->ticks[1];
        kp->ticks[1] = kp->ticks[2];
        kp->ticks[2] = kp->ticks[3];

        time = (f64)(s64)((0x100000000LL + kp->ticks[3] - start) & 0xFFFFFFFF) /
               (f64)OS_TIME_SPEED;
        if (time > 0.3) {
            time = 0.3;
        }

        total = kp->unk_674 + kp->unk_675 + count;
        kp->unk_674 = kp->unk_675;
        kp->unk_675 = count;
        interval = time / total;
        num = i;
        sp = samples + i;

        idx = kp->kp_ex_idx - i;
        if (idx < 0) {
            idx += kp->kp_ex_count + 16;
        }

        do {
            if (idx >= 16) {
                uwp = &kp->kp_ex_ptr[idx - 16];
            } else {
                uwp = &kp->kp_ex[idx];
            }

            *(KPADUnifiedWpadStatus*)--sp = *uwp;

            idx++;
            if (idx >= kp->kp_ex_count + 16) {
                idx = 0;
            }
        } while (--i > 0);

        OSRestoreInterrupts(enabled);

        i = num;
        sp = samples + num;

        if (kp->btn_mode == 1) {
            do {
                uwp = (KPADUnifiedWpadStatus*)--sp;

                if (kp->status.dev_type != uwp->u.core.dev) {
                    kp->status.dev_type = uwp->u.core.dev;
                    kp->ex_reset_req = TRUE;
                }

                kp->status.wpad_err = uwp->u.core.err;
                kp->status.data_format = uwp->fmt;

                buttons = fs_buttons = cl_buttons = BUTTONS_NONE;
                dev_type = kp->status.dev_type;

                switch (uwp->u.core.err) {
                case WPAD_ERR_OK:
                    if (dev_type == WPAD_DEV_FREESTYLE) {
                        fs_buttons = uwp->u.fs.button;
                        cl_buttons = 0;
                    } else if (dev_type == WPAD_DEV_CLASSIC ||
                               (dev_type >= WPAD_DEV_TRAIN && dev_type <= WPAD_DEV_TAIKO)) {
                        cl_buttons = uwp->u.cl.clButton;
                        fs_buttons = 0;
                    } else if (dev_type == WPAD_DEV_MPLS_PT_FS &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID) &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {
                        fs_buttons = uwp->u.mp.button;
                        cl_buttons = 0;
                    } else if (dev_type == WPAD_DEV_MPLS_PT_CLASSIC &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID) &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {
                        cl_buttons = uwp->u.mp.ext.cl.clButton;
                        fs_buttons = 0;
                    } else {
                        cl_buttons = 0;
                        fs_buttons = 0;
                    }
                    // FALLTHROUGH
                case WPAD_ERR_CORRUPTED:
                case WPAD_ERR_COMMUNICATION_ERROR:
                    buttons = uwp->u.core.button & 0x9F1F;
                    break;
                }

                if (buttons == BUTTONS_NONE) {
                    buttons = kp->status.hold & 0x9F1F;
                }
                if (fs_buttons == BUTTONS_NONE) {
                    fs_buttons = kp->status.hold;
                }
                if (cl_buttons == BUTTONS_NONE) {
                    cl_buttons = kp->status.ex_status.cl.hold;
                }

                read_kpad_button(kp, dev_type, 1, buttons, fs_buttons, cl_buttons);

                switch (uwp->u.core.err) {
                case WPAD_ERR_OK:
                    read_kpad_ext(kp, uwp);
                    // FALLTHROUGH
                case WPAD_ERR_CORRUPTED:
                    read_kpad_acc(kp, uwp);
                    read_kpad_dpd(kp, uwp);
                    break;

                default:
                    if (!param5) {
                        kp->status.dpd_valid_fg = 0;
                    }
                    break;
                }

                *sp = kp->status;
            } while (--i > 0);
        } else {
            buttons = fs_buttons = cl_buttons = BUTTONS_NONE;

            do {
                uwp = (KPADUnifiedWpadStatus*)--sp;

                if (kp->status.dev_type != uwp->u.core.dev) {
                    kp->status.dev_type = uwp->u.core.dev;
                    kp->ex_reset_req = TRUE;
                }

                dev_type = uwp->u.core.dev;

                switch (uwp->u.core.err) {
                case WPAD_ERR_OK:
                    if (dev_type == WPAD_DEV_FREESTYLE) {
                        fs_buttons = uwp->u.fs.button;
                        cl_buttons = 0;
                    } else if (dev_type == WPAD_DEV_CLASSIC ||
                               (dev_type >= WPAD_DEV_TRAIN && dev_type <= WPAD_DEV_TAIKO)) {
                        cl_buttons = uwp->u.cl.clButton;
                        fs_buttons = 0;
                    } else if (dev_type == WPAD_DEV_MPLS_PT_FS &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID) &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {
                        fs_buttons = uwp->u.mp.button;
                        cl_buttons = 0;
                    } else if (dev_type == WPAD_DEV_MPLS_PT_CLASSIC &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_DATA_VALID) &&
                               (uwp->u.mp.stat & WPAD_MPLS_STATUS_EXTENSION_CONNECTED)) {
                        cl_buttons = uwp->u.mp.ext.cl.clButton;
                        fs_buttons = 0;
                    } else {
                        cl_buttons = 0;
                        fs_buttons = 0;
                    }
                    // FALLTHROUGH
                case WPAD_ERR_CORRUPTED:
                case WPAD_ERR_COMMUNICATION_ERROR:
                    buttons = uwp->u.core.button & 0x9F1F;
                    break;
                }
            } while (--i > 0);

            if (buttons == BUTTONS_NONE) {
                buttons = kp->status.hold & 0x9F1F;
            }
            if (fs_buttons == BUTTONS_NONE) {
                fs_buttons = kp->status.hold;
            }
            if (cl_buttons == BUTTONS_NONE) {
                cl_buttons = kp->status.ex_status.cl.hold;
            }

            read_kpad_button(kp, dev_type, num, buttons, fs_buttons, cl_buttons);

            i = num;
            sp = samples + num;
            do {
                uwp = (KPADUnifiedWpadStatus*)--sp;
                kp->status.wpad_err = uwp->u.core.err;
                kp->status.data_format = uwp->fmt;

                switch (uwp->u.core.err) {
                case WPAD_ERR_OK:
                    read_kpad_ext(kp, uwp);
                    // FALLTHROUGH
                case WPAD_ERR_CORRUPTED:
                    read_kpad_acc(kp, uwp);
                    read_kpad_dpd(kp, uwp);
                    break;

                default:
                    if (!param5) {
                        kp->status.dpd_valid_fg = 0;
                    }
                    break;
                }

                *sp = kp->status;
            } while (--i > 0);
        }

        if (KMPLSIsInit()) {
            kp->mpls_status = samples + num;

            read_kpad_mpls(chan, idx, num, interval);

            samples[0] = kp->status;
        }
    }

    kp->read_busy = FALSE;

end:
    if (num == 0) {
        if (err == 0) {
            if (param5) {
                samples[0] = saved;
            }
            err = -1;
        } else if (err == -2 && param5) {
            samples[0].dev_type = WPAD_DEV_NOT_FOUND;
            samples[0].data_format = 0;
            samples[0].wpad_err = WPAD_ERR_NO_CONTROLLER;
        }
    }

    if (result != NULL) {
        *result = err;
    }

    return num;
}

void KPADInit(void) {
    KPADInitEx(NULL, 0);
}

static void calc_dpd2pos_scale(KPADInternal* kp) {
    f32 width = 1.0f;
    f32 height = 0.75f;
    f32 len = (f32)sqrt(width * width + height * height);

    if (kp->center_org.x < 0.0f) {
        width += kp->center_org.x;
    } else {
        width -= kp->center_org.x;
    }

    if (kp->center_org.y < 0.0f) {
        height += kp->center_org.y;
    } else {
        height -= kp->center_org.y;
    }

    kp->dpd2pos_scale = len / (width < height ? width : height);
}

static void set_obj_interval(f32 interval) {
    BOOL enabled = OSDisableInterrupts();

    kp_obj_interval = interval;
    kp_dist_vv1 = kp_err_dist_min = interval / 0.383864f;

    OSRestoreInterrupts(enabled);
}

static void reset_ex_buffer(KPADInternal* kp) {
    u32 i;

    for (i = 0; i < 16; i++) {
        kp->kp_ex[i].u.core.err = WPAD_ERR_NO_CONTROLLER;
    }

    for (i = 0; i < kp->kp_ex_count; i++) {
        kp->kp_ex_ptr[i].u.core.err = WPAD_ERR_NO_CONTROLLER;
    }
}

void KPADInitEx(KPADUnifiedWpadStatus* uwStatus, u32 length) {
    s32 i;
    BOOL enabled;
    KPADInternal* kp;

    if (kp_initialized) {
        return;
    }

    WPADInit();
    enabled = OSDisableInterrupts();

    memset(inside_kpads, 0, sizeof(inside_kpads));
    kp_err_dist_max = 1.0f + (f32)WPADGetDpdSensitivity();

    i = 0;
    do {
        kp = &inside_kpads[i];

        kp->connect_cb = WPADSetConnectCallback(i, KPADiConnectCallback);
        kp->sampling_cb = WPADSetSamplingCallback(i, KPADiSamplingCallback);

        kp->dpd_status = 0;
        kp->dpd_enabled = 1;
        kp->dpd_cmd = 0;
        kp->dpd_cb_start = 0;
        kp->dpd_cb_end = 1;

        kp->pendingMplsCmd = 0;
        kp->mpls_mode = 0;
        kp->mpls_busy = 0;
        kp->mpls_wait = 3;
        kp->activeMplsCmd = kp->mplsDevMode3 = WPADiGetMplsStatus(i);
        kp->mpls_cb_start = 0;
        kp->mpls_cb_end = 1;

        kp->status.dev_type = WPAD_DEV_NOT_FOUND;
        kp->status.data_format = 0;

        kp->dist_org = idist_org;
        kp->accXY_nrm_hori = iaccXY_nrm_hori;
        kp->sec_nrm_hori = isec_nrm_hori;
        kp->center_org = icenter_org;
        calc_dpd2pos_scale(kp);

        kp->pos_play_radius = kp->hor_play_radius = kp->dist_play_radius = kp->acc_play_radius =
            0.0f;
        kp->pos_sensitivity = kp->hor_sensitivity = kp->dist_sensitivity = kp->acc_sensitivity =
            1.0f;
        kp->pos_mode = kp->hor_mode = kp->dist_mode = kp->acc_mode = 0;

        kp->btn_repeat_delay = 40000;
        kp->btn_repeat_pulse = 0;
        kp->btn_repeat_time = 0;
        kp->btn_repeat_next = 40000;
        kp->btn_cl_repeat_time = 0;
        kp->btn_cl_repeat_next = 40000;

        kp->btn_mode = 0;
        kp->aiming_req = 1;
        kp->aiming_mode = 1;
        kp->acc_scale_req = 1;
        kp->fs_revise = 0;

        if (length != 0 && uwStatus != NULL) {
            kp->kp_ex_count = length / 4;
            kp->kp_ex_ptr = &uwStatus[i * kp->kp_ex_count];
        } else {
            kp->kp_ex_count = 0;
            kp->kp_ex_ptr = NULL;
        }

        reset_ex_buffer(kp);
    } while (++i < 4);

    kp_wbc_issued = 0;
    kp_wbc_enabled = 0;
    kp_wbc_ave_sample_count = 0;

    for (i = 0; i < 4; i++) {
        kp_wbc_ave_sample[i] = 0.0;
    }

    kp_wbc_tgc_weight_err = -2;
    kp_wbc_tgc_weight_wait = 0;
    kp_wbc_tgc_weight_done = 1;
    kp_wbc_zero_point_done = 0;

    WPADSetCallbackByKPAD(TRUE);

    KPADReset();

    kp_fs_rot[0][0] = 1.0f;
    kp_fs_rot[0][1] = 0.0f;
    kp_fs_rot[0][2] = 0.0f;
    kp_fs_rot[0][3] = 0.0f;
    kp_fs_rot[1][0] = 0.0f;
    kp_fs_rot[1][1] = (f32)cos(0.017453292f * kp_fs_revise_deg);
    kp_fs_rot[1][2] = -sin(0.017453292f * kp_fs_revise_deg);
    kp_fs_rot[1][3] = 0.0f;
    kp_fs_rot[2][0] = 0.0f;
    kp_fs_rot[2][1] = (f32)sin(0.017453292f * kp_fs_revise_deg);
    kp_fs_rot[2][2] = (f32)cos(0.017453292f * kp_fs_revise_deg);
    kp_fs_rot[2][3] = 0.0f;

    kp_initialized = TRUE;
    OSRestoreInterrupts(enabled);
    OSRegisterVersion(__KPADVersion);
}

void KPADReset(void) {
    s32 i;

    set_obj_interval(kp_obj_interval);

    for (i = 3; i >= 0; i--) {
        if (WPADGetStatus() == WPAD_LIB_STATUS_3) {
            WPADControlMotor(i, WPAD_MOTOR_STOP);
        }

        inside_kpads[i].reset_req = 1;
    }
}

void KPADiConnectCallback(s32 chan, s32 result) {
    KPADInternal* kp = &inside_kpads[chan];

    if (result == WPAD_ERR_OK) {
        kp->dev_type = WPAD_DEV_CORE;
        kp->acc_scale_req = 1;

        WPADSetCallbackByKPAD(FALSE);
        WPADSetSamplingCallback(chan, KPADiSamplingCallback);
        WPADSetCallbackByKPAD(TRUE);

        kp->dpd_status = 0;
        kp->dpd_cmd = 0;
        kp->dpd_busy = 0;

        if (chan == WPAD_CHAN3) {
            kp_wbc_issued = 0;
            kp_wbc_enabled = 0;

            if (kp_wbc_zero_point_done != 4) {
                kp_wbc_zero_point_done = 0;
            }

            kp_wbc_tgc_weight_done = 0;
            kp_wbc_tgc_weight_err = -2;
            kp->status.ex_status.wbc.err = -2;
        }

        kp->mpls_busy = 0;
        kp->mpls_wait = 1;
        kp->mplsDevMode3 = kp->pendingMplsCmd;
        kp->activeMplsCmd = 0;
        kp->mpls_cb_start = 0;
        kp->mpls_cb_end = 1;
    } else {
        reset_ex_buffer(kp);
        KPADiControlDpdCallback(chan, WPAD_ERR_OK);

        if (!kp->mpls_cb_end && kp->mpls_callback != NULL) {
            kp->mpls_callback(chan, 1);
        }
    }

    if (kp->connect_cb != NULL) {
        kp->connect_cb(chan, result);
    }
}

KPADConnectCallback KPADSetConnectCallback(s32 chan, KPADConnectCallback cb) {
    BOOL enabled;
    KPADConnectCallback old;

    enabled = OSDisableInterrupts();
    old = inside_kpads[chan].connect_cb;
    inside_kpads[chan].connect_cb = cb;
    OSRestoreInterrupts(enabled);
    return old;
}

void KPADiControlWbcCallback(s32 chan, s32 result) {
    kp_wbc_enabled = result == WPAD_ERR_OK;
    kp_wbc_failure_count = 0;
    kp_wbc_issued = 0;
}

void KPADiUpdateTempWbcCallback(s32 chan, s32 result) {
    if (result == WPAD_ERR_OK) {
        kp_wbc_zero_point_done = 2;
        kp_wbc_zero_point_wait = 100;
        kp_wbc_ave_sample_count = 0;
    }

    kp_wbc_issued = 0;
}

void KPADDisableDPD(s32 chan) {
    inside_kpads[chan].dpd_enabled = 0;
}

void KPADEnableDPD(s32 chan) {
    inside_kpads[chan].dpd_enabled = 1;
}

void KPADiControlDpdCallback(s32 chan, s32 result) {
    KPADInternal* kp = &inside_kpads[chan];

    if (result == WPAD_ERR_OK && kp->dpd_callback != NULL && !kp->dpd_cb_end) {
        kp->dpd_cb_end = 1;
        kp->dpd_callback(chan, 1);
        kp->dpd_cb_start = 0;
    }

    kp->dpd_status = WPADIsDpdEnabled(chan);
    kp->dpd_busy = 0;
}

void KPADiControlMplsCallback(s32 chan, s32 result) {
    KPADInternal* kp = &inside_kpads[chan];
    s32 state;

    kp->mpls_busy = 0;
    kp->mpls_wait = 1;

    if (result == WPAD_ERR_OK) {
        kp->activeMplsCmd = kp->mpls_mode;
        return;
    }

    if ((result == WPAD_ERR_INVALID || result == WPAD_ERR_TRANSFER) && !kp->mpls_cb_end &&
        kp->mpls_mode != 0 && kp->mpls_mode == kp->mplsDevMode3) {

        switch (kp->mpls_mode) {
        case WPAD_DEV_MODE_MPLS_PT_FS:
            state = -2;
            break;

        case WPAD_DEV_MODE_MPLS_PT_CLASSIC:
            state = -3;
            break;

        default:
            state = -1;
            break;
        }

        kp->mpls_cb_end = 0;
        if (kp->mpls_callback != NULL) {
            kp->mpls_callback(chan, state);
        }
        kp->mpls_cb_start = 1;
    }

    kp->activeMplsCmd = 0;
}

#define IS_MOTION_PLUS(type)                                                   \
    (((type) >= WPAD_DEV_MOTION_PLUS && (type) <= WPAD_DEV_MPLS_PT_CLASSIC) || \
     (type) == WPAD_DEV_MPLS_PT_UNKNOWN)

static void calc_wbc_zero_point(KPADUnifiedWpadStatus* uwp) {
    s32 i;

    if (uwp->u.bl.err != WPAD_ERR_OK) {
        return;
    }

    kp_wbc_ave_sample_count++;

    for (i = 0; i < 4; i++) {
        kp_wbc_ave_sample[i] = (kp_wbc_ave_sample[i] * (kp_wbc_ave_sample_count - 1) +
                                uwp->u.bl.press[i]) /
                               kp_wbc_ave_sample_count;
    }

    if ((f32)kp_wbc_ave_sample_count == kp_wbc_ave_count) {
        kp_wbc_zero_point_done = 4;
        kp_wbc_ave_sample_count = 0;
        WBCReadDummy(&uwp->u.bl, kp_wbc_weight_ave, 4);
        WBCSetZEROPointDummy(kp_wbc_ave_sample, 4);
    }
}

// Removed by the linker. Its constants 0.005 and 0.01 stand in front of those of KPADiSamplingCallback, which uses them
// the other way round; 0.02 and 0.04 went with it. The function is that of the published source of this library
// (github.com/robojumper/sdk_2009-12-11).
void KPADGetMplsZeroDriftMode(s32 chan, KPADMplsZeroDriftMode* mode) {
    f32 param1;
    s32 param2;
    f32 param3;

    if (mode == NULL) {
        return;
    }

    KMPLSGetZeroDriftParam(chan, &param1, &param2, &param3);

    if (param1 == 0.005f && param3 == 0.01f) {
        *mode = KPAD_MPLS_ZERO_DRIFT_TIGHT;
    } else if (param1 == 0.02f && param3 == 0.04f) {
        *mode = KPAD_MPLS_ZERO_DRIFT_LOOSE;
    } else {
        *mode = KPAD_MPLS_ZERO_DRIFT_STANDARD;
    }
}

void KPADiSamplingCallback(s32 chan) {
    // Pairs of the DPD command and of the data format, without and with the
    // pointer
    static u8 table[][2] = {
        {WPAD_DPD_DISABLE, WPAD_FMT_CORE_BTN_ACC},
        {WPAD_DPD_STANDARD, WPAD_FMT_CORE_BTN_ACC_DPD},
        {WPAD_DPD_DISABLE, WPAD_FMT_FS_BTN_ACC},
        {WPAD_DPD_BASIC, WPAD_FMT_FS_BTN_ACC_DPD},
        {WPAD_DPD_DISABLE, WPAD_FMT_CLASSIC_BTN_ACC},
        {WPAD_DPD_BASIC, WPAD_FMT_CLASSIC_BTN_ACC_DPD},
        {WPAD_DPD_DISABLE, WPAD_FMT_GUITAR},
        {WPAD_DPD_BASIC, WPAD_FMT_GUITAR},
        {WPAD_DPD_DISABLE, WPAD_FMT_DRUM},
        {WPAD_DPD_BASIC, WPAD_FMT_DRUM},
        {WPAD_DPD_DISABLE, WPAD_FMT_BALANCE_CHECKER},
        {WPAD_DPD_DISABLE, WPAD_FMT_BALANCE_CHECKER},
        {WPAD_DPD_DISABLE, WPAD_FMT_TRAIN},
        {WPAD_DPD_DISABLE, WPAD_FMT_TRAIN},
        {WPAD_DPD_DISABLE, WPAD_FMT_TAIKO},
        {WPAD_DPD_BASIC, WPAD_FMT_TAIKO},
        {WPAD_DPD_DISABLE, WPAD_FMT_MOTION_PLUS},
        {WPAD_DPD_BASIC, WPAD_FMT_MOTION_PLUS},
        {WPAD_DPD_DISABLE, WPAD_FMT_BULK},
        {WPAD_DPD_DISABLE, WPAD_FMT_BULK},
        {WPAD_DPD_DISABLE, WPAD_FMT_20},
        {WPAD_DPD_DISABLE, WPAD_FMT_20},
    };

    KPADInternal* kp = &inside_kpads[chan];
    KPADUnifiedWpadStatus* uwp;
    WPADAccGravityUnit unit = {1, 1, 1};
    u32 dev_type;
    u32 idx;
    u8 mode;
    u8 dpd_cmd;
    const u8* pair;
    s32 state;
    f32 height;

    if (WPADProbe(chan, &dev_type) == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    idx = kp->kp_ex_idx;
    if (idx >= kp->kp_ex_count + 16) {
        idx = 0;
    }

    if (idx >= 16) {
        uwp = &kp->kp_ex_ptr[idx - 16];
    } else {
        uwp = &kp->kp_ex[idx];
    }

    WPADRead(chan, &uwp->u.core);
    uwp->fmt = WPADGetDataFormat(chan);

    kp->kp_ex_idx = idx + 1;
    if (kp->kp_ex_new < kp->kp_ex_count + 16) {
        kp->kp_ex_new++;
    }

    kp->ticks[3] = kp->ticks[4];
    kp->ticks[4] = OSGetTick();

    if (dev_type != kp->dev_type && dev_type == WPAD_DEV_FREESTYLE) {
        kp->acc_scale_req = 1;
    }

    if (kp->acc_scale_req) {
        WPADGetAccGravityUnit(chan, WPAD_ACC_GRAVITY_UNIT_CORE, &unit);
        if (unit.x * unit.y * unit.z != 0) {
            kp->acc_scale_x = 1.0f / unit.x;
            kp->acc_scale_y = 1.0f / unit.y;
            kp->acc_scale_z = 1.0f / unit.z;
            kp->acc_scale_req = 0;
        } else {
            kp->acc_scale_x = 0.01f;
            kp->acc_scale_y = 0.01f;
            kp->acc_scale_z = 0.01f;
        }

        WPADGetAccGravityUnit(chan, WPAD_ACC_GRAVITY_UNIT_FS, &unit);
        if (unit.x * unit.y * unit.z != 0) {
            kp->fs_acc_scale_x = 1.0f / unit.x;
            kp->fs_acc_scale_y = 1.0f / unit.y;
            kp->fs_acc_scale_z = 1.0f / unit.z;
        } else {
            kp->fs_acc_scale_x = 0.005f;
            kp->fs_acc_scale_y = 0.005f;
            kp->fs_acc_scale_z = 0.005f;
        }
    }

    if (kp->aiming_req) {
        if (kp->aiming_mode) {
            height = WPADGetSensorBarPosition() == WPAD_SENSOR_BAR_TOP ? 0.2f : -0.2f;
        } else {
            height = 0.0f;
        }

        kp->center_org.x = 0.0f;
        kp->center_org.y = -height;
        calc_dpd2pos_scale(kp);
        kp->aiming_req = 0;
    }

    switch (dev_type) {
    case WPAD_DEV_CORE:
    case WPAD_DEV_FUTURE:
    case WPAD_DEV_NOT_SUPPORTED:
    case WPAD_DEV_UNKNOWN:
        state = 0;
        break;

    case WPAD_DEV_FREESTYLE:
        state = 2;
        break;

    case WPAD_DEV_CLASSIC:
        state = 4;
        break;

    case WPAD_DEV_GUITAR:
        state = 6;
        break;

    case WPAD_DEV_DRUM:
        state = 8;
        break;

    case WPAD_DEV_BALANCE_CHECKER:
        state = 10;
        break;

    case WPAD_DEV_TRAIN:
        state = 12;
        break;

    case WPAD_DEV_TAIKO:
        state = 14;
        break;

    case WPAD_DEV_MOTION_PLUS:
    case WPAD_DEV_MPLS_PT_FS:
    case WPAD_DEV_MPLS_PT_CLASSIC:
    case WPAD_DEV_MPLS_PT_UNKNOWN:
        state = 16;
        break;

    case WPAD_DEV_BULK_1:
    case WPAD_DEV_BULK_2:
    case WPAD_DEV_BULK_3:
    case WPAD_DEV_BULK_4:
    case WPAD_DEV_BULK_5:
    case WPAD_DEV_BULK_6:
    case WPAD_DEV_BULK_7:
    case WPAD_DEV_BULK_8:
        state = 18;
        break;

    case WPAD_DEV_29:
        state = 20;
        break;

    default:
        goto end;
    }

    if (kp->dpd_enabled) {
        state++;
    }

    dpd_cmd = WPADIsDpdEnabled(chan) ? kp->dpd_cmd : 0;
    pair = table[state];

    if (dpd_cmd != pair[0]) {
        if (kp->dpd_callback != NULL && !kp->dpd_cb_start) {
            kp->dpd_cb_start = 1;
            kp->dpd_callback(chan, 0);
            kp->dpd_cb_end = 0;
        }

        if (!kp->dpd_busy) {
            kp->dpd_busy = 1;
            if (WPADControlDpd(chan, pair[0], KPADiControlDpdCallback) == WPAD_ERR_OK) {
                kp->dpd_cmd = pair[0];
            }
        }
    } else if (uwp->fmt != pair[1]) {
        WPADSetDataFormat(chan, pair[1]);
    }

    if (dev_type == WPAD_DEV_BALANCE_CHECKER && !kp_wbc_issued) {
        if (kp_wbc_enabled > 2) {
            if (kp_wbc_zero_point_done == 1) {
                if (WPADControlBLC(chan, 0, KPADiUpdateTempWbcCallback) == WPAD_ERR_OK) {
                    kp_wbc_issued = 1;
                }
            } else if (kp_wbc_zero_point_done == 2) {
                if (kp_wbc_zero_point_wait == 0) {
                    if (uwp->u.bl.temp == 127 || uwp->u.bl.temp == -128) {
                        kp_wbc_zero_point_done = 1;
                    } else {
                        kp_wbc_zero_point_done = 3;
                        kp_wbc_ave_sample_count = 0;
                    }
                } else {
                    kp_wbc_zero_point_wait--;
                }
            } else if (kp_wbc_zero_point_done == 3) {
                calc_wbc_zero_point(uwp);
            }
        } else if (kp_wbc_enabled == 0) {
            if (WPADControlBLC(chan, 0xAA, KPADiControlWbcCallback) == WPAD_ERR_OK) {
                kp_wbc_issued = 1;
            }
        } else if (kp_wbc_enabled == 1) {
            if (kp_wbc_failure_count < 3) {
                if (WBCSetupCalibration() == 1) {
                    kp_wbc_enabled = 2;
                    kp_wbc_zero_point_wait = 0;
                } else {
                    kp_wbc_failure_count++;
                }
            } else {
                kp_wbc_enabled = -1;
            }
        } else if (kp_wbc_enabled == 2) {
            if (WBCGetCalibrationStatus()) {
                kp_wbc_enabled = 3;
                kp_wbc_failure_count = 0;
            } else if (++kp_wbc_zero_point_wait > kp_wbc_wait_count) {
                kp_wbc_enabled = 1;
                kp_wbc_failure_count++;
            }
        }
    }

    mode = WPADiGetMplsStatus(chan);

    if (!kp->mpls_busy) {
        if (kp->mpls_cb_start && mode == kp->activeMplsCmd && mode == kp->mplsDevMode3) {
            if (kp->mplsDevMode3 == kp->pendingMplsCmd) {
                kp->mpls_cb_start = 0;
                if (kp->mpls_callback != NULL) {
                    kp->mpls_callback(chan, 1);
                }
                kp->mpls_cb_end = 1;
            } else {
                kp->mplsDevMode3 = kp->pendingMplsCmd;
            }
        } else if (kp->mpls_wait != 0) {
            kp->mpls_wait--;
            goto end;
        } else {
            kp->mpls_mode = kp->mplsDevMode3;

            if (mode != 0 && mode != kp->mpls_mode) {
                kp->mpls_mode = 0;
            }

            if (mode != kp->mpls_mode) {
                if (!kp->mpls_cb_start) {
                    kp->activeMplsCmd = 0;
                }

                kp->mpls_busy = 1;

                if (!kp->mpls_cb_start) {
                    kp->mpls_cb_start = 1;

                    if (kp->mpls_callback != NULL) {
                        if (mode != 0 || kp->mplsDevMode3 == 0 ||
                            !IS_MOTION_PLUS(kp->dev_type)) {
                            state = 0;
                        } else if (kp->mplsDevMode3 == WPAD_DEV_MODE_MPLS_PT_FS) {
                            state = -2;
                        } else {
                            state = kp->mplsDevMode3 == WPAD_DEV_MODE_MPLS_PT_CLASSIC ? -3 : -1;
                        }

                        kp->mpls_callback(chan, state);

                        if (state < 0 && kp->pendingMplsCmd == 0) {
                            kp->mplsDevMode3 = kp->pendingMplsCmd;
                            kp->mpls_mode = kp->pendingMplsCmd;
                        }
                    }

                    kp->mpls_cb_end = 0;
                }

                WPADiControlMpls(chan, kp->mpls_mode, KPADiControlMplsCallback);
            } else {
                kp->mplsDevMode3 = kp->pendingMplsCmd;
            }
        }

        if (mode == 0 && kp->pendingMplsCmd == 0) {
            kp->mplsDevMode3 = kp->pendingMplsCmd;
        }
    }

end:
    kp->dev_type = dev_type;

    if (kp->sampling_cb != NULL) {
        kp->sampling_cb(chan);
    }
}
