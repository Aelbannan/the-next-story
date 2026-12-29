// Decompiled: btm_discovery_db_init and btm_discovery_db_reset.
//
// These functions manage the BTM service-discovery database. The discovery
// state lives at fixed offsets inside the global tBTM_CB (btm_cb). We model
// that slice as a local struct so the code can reference the fields by name
// instead of raw pointer arithmetic.

#include <harness_catalog.h>
#include <string.h>

#include "revolution/BTE/include/bt_target.h"
#include "revolution/BTE/stack/include/bt_types.h"
#include "revolution/BTE/stack/include/sdp_api.h"
#include "revolution/BTE/stack/btm/btm_int.h"
#include "revolution/BTE/stack/include/btu.h"

/* Discovery slice of tBTM_CB. The retail layout places these fields at fixed
   offsets within the global btm_cb. The leading pad aligns disc_timer_ent
   to offset 0x658. The names are those of tBTM_DISCOVERY_VAR_ST in the public
   decompilation github.com/ACreTeam/cf-decomp (btm_int.h). */
typedef struct
{
    u8              pad[0x658];
    TIMER_LIST_ENT  disc_timer_ent;         /* 0x658: discovery timeout timer  */
    u16             num_uuid_filters;       /* 0x670                           */
    tSDP_UUID       uuid_filters[3];        /* 0x674                           */
    u8              unk_6b0[0x20];          /* 0x6b0                           */
    void            (*p_disc_cmpl_cb)(UINT16); /* 0x6d0: discovery complete cb */
    u8              btm_db_area[0xfa0];     /* 0x6d4: discovery DB buffer      */
    u8              disc_active;            /* 0x1674: discovery active flag   */
    tSDP_DISCOVERY_DB *p_btm_ddb;           /* 0x1678: pointer to DB buffer    */
} tBTM_DISCOVERY_CB;

/* Initializes the discovery database: clears the discovery slice, sets up a
   single UUID filter (public browse group), and calls SDP_InitDiscoveryDb. */
void btm_discovery_db_init(void)
{
    tBTM_DISCOVERY_CB *p = (tBTM_DISCOVERY_CB *)&btm_cb;

    p->p_btm_ddb = (tSDP_DISCOVERY_DB *)p->btm_db_area;
    memset(&p->disc_timer_ent, 0, 0x1020);
    p->num_uuid_filters = 1;
    p->uuid_filters[0].len = LEN_UUID_16;
    p->uuid_filters[0].uu.uuid16 = UUID_SERVCLASS_PUBLIC_BROWSE_GROUP;
    SDP_InitDiscoveryDb(p->p_btm_ddb, BTM_DISCOVERY_DB_SIZE, 1,
                       p->uuid_filters, 0, NULL);
}

/* Resets the discovery database: stops the discovery timer, notifies the
   completion callback if a discovery was active, then re-initializes the DB. */
void btm_discovery_db_reset(void)
{
    tBTM_DISCOVERY_CB *p;

    btu_stop_timer(&((tBTM_DISCOVERY_CB *)&btm_cb)->disc_timer_ent);
    if (((tBTM_DISCOVERY_CB *)&btm_cb)->disc_active) {
        void (*callback)(UINT16) = ((tBTM_DISCOVERY_CB *)&btm_cb)->p_disc_cmpl_cb;
        ((tBTM_DISCOVERY_CB *)&btm_cb)->disc_active = 0;
        ((tBTM_DISCOVERY_CB *)&btm_cb)->p_disc_cmpl_cb = NULL;
        if (callback) {
            callback(0);
        }
    }
    p = (tBTM_DISCOVERY_CB *)&btm_cb;
    p->p_btm_ddb = (tSDP_DISCOVERY_DB *)p->btm_db_area;
    memset(&p->disc_timer_ent, 0, 0x1020);
    p->num_uuid_filters = 1;
    p->uuid_filters[0].len = LEN_UUID_16;
    p->uuid_filters[0].uu.uuid16 = UUID_SERVCLASS_PUBLIC_BROWSE_GROUP;
    SDP_InitDiscoveryDb(p->p_btm_ddb, BTM_DISCOVERY_DB_SIZE, 1,
                       p->uuid_filters, 0, NULL);
}

void btm_discovery_timeout(void) {}
