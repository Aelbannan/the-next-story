/* sdp_server.c - SDP server (BTE stack)
 *
 * High-level C reconstruction of the retail TU
 * RVL_SDK/src/revolution/bte/stack/sdp/sdp_server.
 *
 * Handles incoming SDP client PDUs: service search, service attribute
 * requests and combined search/attribute requests, including the SDP
 * continuation state machinery.
 */

#include <harness_catalog.h>
#include <string.h>

/* Limits of this build; bt_target.h only supplies its defaults for the rest */
#define SDP_MAX_LIST_BYTE_COUNT 1000
#define SDP_MAX_UUID_FILTERS 16
#define SDP_MAX_ATTR_FILTERS 16

#include "revolution/BTE/include/bt_target.h"
#include "revolution/BTE/gki/common/gki.h"
#include "revolution/BTE/stack/include/bt_types.h"
#include "revolution/BTE/stack/include/l2c_api.h"

/* ------------------------------------------------------------------ */
/* SDP connection control block (sdp_int.h)                            */
/* ------------------------------------------------------------------ */

typedef struct {
    UINT8 in_use;                     /* 0x000 */
    UINT8 pad0[7];                    /* 0x001 */
    TIMER_LIST_ENT timer_entry;       /* 0x008 */
    UINT16 rem_mtu_size;              /* 0x020 */
    UINT16 connection_id;             /* 0x022 */
    UINT16 list_len;                  /* 0x024 */
    UINT8 rsp_list[0x476 - 0x26];     /* 0x026 */
    UINT16 cont_offset;               /* 0x476 */
} tCONN_CB;                           /* 0x478 */

/* ------------------------------------------------------------------ */
/* SDP database records / attributes (sdp_int.h)                       */
/* ------------------------------------------------------------------ */

typedef struct {
    UINT32 record_handle;
} tSDP_RECORD;

typedef struct {
    UINT32 len;
    UINT8 *value_ptr;
    UINT16 id;
    UINT16 type;
} tSDP_ATTR;

/* ------------------------------------------------------------------ */
/* UUID / attribute filter sequences extracted from requests           */
/* ------------------------------------------------------------------ */

#define SDP_MAX_RECORDS 20

typedef struct {
    UINT16 len;
    UINT8 value[16];
} tSDP_UUID;

typedef struct {
    UINT16 num_uids;
    tSDP_UUID uuid_entry[SDP_MAX_UUID_FILTERS];
} tSDP_UUID_SEQ;

typedef struct {
    UINT16 start;
    UINT16 end;
} tSDP_ATTR_FILTER;

typedef struct {
    UINT16 num_attr;
    tSDP_ATTR_FILTER attr_entry[SDP_MAX_ATTR_FILTERS];
} tSDP_ATTR_SEQ;

/* ------------------------------------------------------------------ */
/* SDP control block (only the trace level is used here)               */
/* ------------------------------------------------------------------ */

typedef struct {
    UINT8 pad[0x4630];
    UINT8 trace_level;
} tSDP_CB;

extern tSDP_CB sdp_cb;

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */

#define BTU_TTYPE_SDP 5
#define SDP_INACT_TIMEOUT 30

#define SDP_PDU_SERVICE_SEARCH_REQ 2
#define SDP_PDU_SERVICE_SEARCH_RSP 3
#define SDP_PDU_SERVICE_ATTR_REQ 4
#define SDP_PDU_SERVICE_ATTR_RSP 5
#define SDP_PDU_SERVICE_SEARCH_ATTR_REQ 6
#define SDP_PDU_SERVICE_SEARCH_ATTR_RSP 7

#define SDP_CONTINUATION_LEN 2
#define SDP_MAX_SERVICE_RSPHDR_LEN 12
#define SDP_MAX_ATTR_RSPHDR_LEN 10

/* Data element sequence with the length in the next byte or the next word */
#define SDP_SEQ_SIZE_IN_NEXT_BYTE 0x35
#define SDP_SEQ_SIZE_IN_NEXT_WORD 0x36

#define SDP_INVALID_SERV_REC_HDL 2
#define SDP_INVALID_REQ_SYNTAX 3
#define SDP_INVALID_PDU_SIZE 4
#define SDP_INVALID_CONT_STATE 5

#define BT_TRACE_LEVEL_ERROR 1
#define BT_TRACE_LEVEL_WARNING 2

#define SDP_TRACE_ERROR0(m)                                     \
    {                                                           \
        if (sdp_cb.trace_level >= BT_TRACE_LEVEL_ERROR)         \
            LogMsg_0(0x000A0000, (m));                          \
    }
#define SDP_TRACE_WARNING1(m, p1)                               \
    {                                                           \
        if (sdp_cb.trace_level >= BT_TRACE_LEVEL_WARNING)       \
            LogMsg_1(0x000A0001, (m), (UINT32)(p1));            \
    }

/* ------------------------------------------------------------------ */
/* External helpers                                                    */
/* ------------------------------------------------------------------ */

extern void btu_start_timer(TIMER_LIST_ENT *p_tle, UINT16 type, UINT32 timeout);
extern void sdpu_build_n_send_error(tCONN_CB *p_ccb, UINT16 trans_num,
                                    UINT16 error_code, UINT16 error_text);
extern UINT8 *sdpu_extract_uid_seq(UINT8 *p, UINT16 param_len, tSDP_UUID_SEQ *p_seq);
extern UINT8 *sdpu_extract_attr_seq(UINT8 *p, UINT16 param_len, tSDP_ATTR_SEQ *p_seq);
extern UINT8 *sdpu_build_attrib_entry(UINT8 *p_rsp, tSDP_ATTR *p_attr);
extern tSDP_RECORD *sdp_db_service_search(tSDP_RECORD *p_rec, tSDP_UUID_SEQ *p_seq);
extern tSDP_RECORD *sdp_db_find_record(UINT32 handle);
extern tSDP_ATTR *sdp_db_find_attr_in_rec(tSDP_RECORD *p_rec, UINT16 start_attr,
                                          UINT16 end_attr);
extern BOOLEAN L2CA_DataWrite(UINT16 cid, BT_HDR *p_data);
extern void LogMsg_0(UINT32 trace_set_mask, const char *p_str);
extern void LogMsg_1(UINT32 trace_set_mask, const char *fmt_str, UINT32 p1);

static void process_service_search(tCONN_CB *p_ccb, UINT16 trans_num,
                                   UINT16 param_len, UINT8 *p_req, UINT8 *p_req_end);
static void process_service_attr_req(tCONN_CB *p_ccb, UINT16 trans_num,
                                     UINT16 param_len, UINT8 *p_req, UINT8 *p_req_end);
static void process_service_search_attr_req(tCONN_CB *p_ccb, UINT16 trans_num,
                                            UINT16 param_len, UINT8 *p_req,
                                            UINT8 *p_req_end);

/*******************************************************************************
**
** Function         sdp_server_handle_client_req
**
** Description      This function is called when a client request is received.
**
*******************************************************************************/
void sdp_server_handle_client_req(tCONN_CB *p_ccb, BT_HDR *p_msg)
{
    UINT8 *p_req;
    UINT8 *p_req_end;
    UINT8 pdu_id;
    UINT16 trans_num;
    UINT16 param_len;

    p_req = (UINT8 *)(p_msg + 1) + p_msg->offset;
    p_req_end = p_req + p_msg->len;

    /* Start the inactivity timer */
    btu_start_timer(&p_ccb->timer_entry, BTU_TTYPE_SDP, SDP_INACT_TIMEOUT);

    pdu_id = *p_req++;
    trans_num = (UINT16)(((UINT16)(*p_req) << 8) + *(p_req + 1));
    param_len = (UINT16)(((UINT16)*(p_req + 2) << 8) + *(p_req + 3));

    /* Check that the packet length is valid */
    if ((p_req + 4 + param_len) > p_req_end) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_PDU_SIZE, 0);
        return;
    }

    switch (pdu_id) {
    case SDP_PDU_SERVICE_SEARCH_REQ:
        process_service_search(p_ccb, trans_num, param_len, p_req + 4, p_req_end);
        break;

    case SDP_PDU_SERVICE_ATTR_REQ:
        process_service_attr_req(p_ccb, trans_num, param_len, p_req + 4, p_req_end);
        break;

    case SDP_PDU_SERVICE_SEARCH_ATTR_REQ:
        process_service_search_attr_req(p_ccb, trans_num, param_len, p_req + 4, p_req_end);
        break;

    default:
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_REQ_SYNTAX, 0);
        SDP_TRACE_WARNING1("SDP - server got unknown PDU: 0x%x", pdu_id);
        break;
    }
}

/*******************************************************************************
**
** Function         process_service_search
**
** Description      This function handles a service search request.
**
*******************************************************************************/
static void process_service_search(tCONN_CB *p_ccb, UINT16 trans_num,
                                   UINT16 param_len, UINT8 *p_req, UINT8 *p_req_end)
{
    UINT16 max_replies, cur_handles, rem_handles, cont_offset;
    tSDP_UUID_SEQ uid_seq;
    UINT8 *p_rsp, *p_rsp_start, *p_rsp_param_len;
    UINT16 rsp_param_len, num_rsp_handles, xx;
    UINT32 rsp_handles[SDP_MAX_RECORDS];
    tSDP_RECORD *p_rec = NULL;
    BT_HDR *p_buf;
    BOOLEAN is_cont = FALSE;

    p_req = sdpu_extract_uid_seq(p_req, param_len, &uid_seq);

    if ((!p_req) || (!uid_seq.num_uids)) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_REQ_SYNTAX, 0);
        return;
    }

    /* Get the max replies we can send. Cap it at our max anyways. */
    BE_STREAM_TO_UINT16(max_replies, p_req);

    if (max_replies > SDP_MAX_RECORDS)
        max_replies = SDP_MAX_RECORDS;

    /* Get a list of handles that match the UUIDs given to us */
    for (num_rsp_handles = 0; num_rsp_handles < max_replies; ) {
        p_rec = sdp_db_service_search(p_rec, &uid_seq);

        if (p_rec)
            rsp_handles[num_rsp_handles++] = p_rec->record_handle;
        else
            break;
    }

    /* Check if this is a continuation request */
    if (*p_req) {
        if (*p_req++ != SDP_CONTINUATION_LEN) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }
        BE_STREAM_TO_UINT16(cont_offset, p_req);

        if (cont_offset != p_ccb->cont_offset) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }

        rem_handles = (UINT16)(num_rsp_handles - cont_offset); /* extract the remaining handles */
    } else {
        rem_handles = num_rsp_handles;
        cont_offset = 0;
    }

    /* Calculate how many handles will fit in one PDU */
    cur_handles = (UINT16)((p_ccb->rem_mtu_size - SDP_MAX_SERVICE_RSPHDR_LEN) / 4);

    if (rem_handles <= cur_handles) {
        cur_handles = rem_handles;
    } else {
        /* Continuation is set */
        p_ccb->cont_offset += cur_handles;
        is_cont = TRUE;
    }

    /* Get a buffer to use to build the response */
    if ((p_buf = (BT_HDR *)GKI_getpoolbuf(L2CAP_CMD_POOL_ID)) == NULL) {
        SDP_TRACE_ERROR0("SDP - no buf for search rsp");
        return;
    }
    p_buf->offset = L2CAP_MIN_OFFSET;
    p_rsp = p_rsp_start = (UINT8 *)(p_buf + 1) + L2CAP_MIN_OFFSET;

    /* Start building a response */
    UINT8_TO_BE_STREAM(p_rsp, SDP_PDU_SERVICE_SEARCH_RSP);
    UINT16_TO_BE_STREAM(p_rsp, trans_num);

    /* Skip the length, we need to add it at the end */
    p_rsp_param_len = p_rsp;
    p_rsp += 2;

    /* Put in total and current number of handles, and handles themselves */
    UINT16_TO_BE_STREAM(p_rsp, num_rsp_handles);
    UINT16_TO_BE_STREAM(p_rsp, cur_handles);

    for (xx = cont_offset; xx < cont_offset + cur_handles; xx++)
        UINT32_TO_BE_STREAM(p_rsp, rsp_handles[xx]);

    if (is_cont) {
        UINT8_TO_BE_STREAM(p_rsp, SDP_CONTINUATION_LEN);
        UINT16_TO_BE_STREAM(p_rsp, p_ccb->cont_offset);
    } else {
        UINT8_TO_BE_STREAM(p_rsp, 0);
    }

    /* Go back and put the parameter length into the buffer */
    rsp_param_len = (UINT16)(p_rsp - p_rsp_param_len - 2);
    UINT16_TO_BE_STREAM(p_rsp_param_len, rsp_param_len);

    /* Set the length of the SDP data in the buffer */
    p_buf->len = (UINT16)(p_rsp - p_rsp_start);

    /* Send the buffer through L2CAP */
    L2CA_DataWrite(p_ccb->connection_id, p_buf);
}

/*******************************************************************************
**
** Function         process_service_attr_req
**
** Description      This function handles an attribute request from the client.
**
*******************************************************************************/
static void process_service_attr_req(tCONN_CB *p_ccb, UINT16 trans_num,
                                   UINT16 param_len, UINT8 *p_req, UINT8 *p_req_end)
{
    UINT16 max_list_len, len_to_send, cont_offset;
    tSDP_ATTR_SEQ attr_seq;
    UINT8 *p_rsp, *p_rsp_start, *p_rsp_param_len;
    UINT16 rsp_param_len, xx, rem_len;
    UINT32 rec_handle;
    tSDP_RECORD *p_rec;
    tSDP_ATTR *p_attr;
    BT_HDR *p_buf;

    /* Extract the record handle */
    BE_STREAM_TO_UINT32(rec_handle, p_req);

    if (p_req > p_req_end) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_SERV_REC_HDL, 0);
        return;
    }

    /* Get the max list length we can send. Cap it at MTU size minus overhead */
    BE_STREAM_TO_UINT16(max_list_len, p_req);

    if (max_list_len > (p_ccb->rem_mtu_size - SDP_MAX_ATTR_RSPHDR_LEN))
        max_list_len = (UINT16)(p_ccb->rem_mtu_size - SDP_MAX_ATTR_RSPHDR_LEN);

    p_req = sdpu_extract_attr_seq(p_req, param_len, &attr_seq);

    if ((!p_req) || (!attr_seq.num_attr) || (p_req > p_req_end)) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_REQ_SYNTAX, 0);
        return;
    }

    /* Find a record with the record handle */
    p_rec = sdp_db_find_record(rec_handle);
    if (!p_rec) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_SERV_REC_HDL, 0);
        return;
    }

    /* Check if this is a continuation request */
    if (*p_req) {
        if (*p_req++ != SDP_CONTINUATION_LEN) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }
        BE_STREAM_TO_UINT16(cont_offset, p_req);

        if (cont_offset != p_ccb->cont_offset) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }
    } else {
        p_ccb->cont_offset = 0;
        p_rsp = &p_ccb->rsp_list[3]; /* Leave space for data elem descr */

        /* Search for attributes that match the list given to us */
        for (xx = 0; xx < attr_seq.num_attr; xx++) {
            p_attr = sdp_db_find_attr_in_rec(p_rec, attr_seq.attr_entry[xx].start,
                                             attr_seq.attr_entry[xx].end);

            if (p_attr) {
                /* Check if attribute fits. Assume 3-byte value type/length */
                rem_len = (UINT16)(SDP_MAX_LIST_BYTE_COUNT - (UINT16)(p_rsp - &p_ccb->rsp_list[0]));

                if (p_attr->len > (UINT32)(rem_len - 6))
                    break;

                p_rsp = sdpu_build_attrib_entry(p_rsp, p_attr);

                /* If doing a range, stick with this one till no more attributes found */
                if (attr_seq.attr_entry[xx].start != attr_seq.attr_entry[xx].end) {
                    /* Update for next time through */
                    attr_seq.attr_entry[xx].start = (UINT16)(p_attr->id + 1);

                    xx--;
                }
            }
        }
        p_ccb->list_len = (UINT16)(p_rsp - &p_ccb->rsp_list[0]);

        /* Put in the sequence header (2 or 3 bytes) */
        if (p_ccb->list_len > 255) {
            p_ccb->rsp_list[0] = SDP_SEQ_SIZE_IN_NEXT_WORD;
            p_ccb->rsp_list[1] = (UINT8)((p_ccb->list_len - 3) >> 8);
            p_ccb->rsp_list[2] = (UINT8)(p_ccb->list_len - 3);
        } else {
            p_ccb->cont_offset = 1;

            p_ccb->rsp_list[1] = SDP_SEQ_SIZE_IN_NEXT_BYTE;
            p_ccb->rsp_list[2] = (UINT8)(p_ccb->list_len - 3);

            p_ccb->list_len--;
        }
    }

    /* Get a buffer to use to build the response */
    if ((p_buf = (BT_HDR *)GKI_getpoolbuf(L2CAP_CMD_POOL_ID)) == NULL) {
        SDP_TRACE_ERROR0("SDP - no buf for search rsp");
        return;
    }
    p_buf->offset = L2CAP_MIN_OFFSET;
    p_rsp = p_rsp_start = (UINT8 *)(p_buf + 1) + L2CAP_MIN_OFFSET;

    /* Start building a response */
    UINT8_TO_BE_STREAM(p_rsp, SDP_PDU_SERVICE_ATTR_RSP);
    UINT16_TO_BE_STREAM(p_rsp, trans_num);

    /* Skip the length, we need to add it at the end */
    p_rsp_param_len = p_rsp;
    p_rsp += 2;

    /* Stick in the attribute list length and the list itself */
    if (p_ccb->list_len <= max_list_len) {
        len_to_send = p_ccb->list_len;
    } else {
        len_to_send = max_list_len;
    }

    UINT16_TO_BE_STREAM(p_rsp, len_to_send);

    memcpy(p_rsp, &p_ccb->rsp_list[p_ccb->cont_offset], len_to_send);
    p_rsp += len_to_send;

    p_ccb->cont_offset += len_to_send;
    p_ccb->list_len -= len_to_send;

    /* If anything left to send, continuation needed */
    if (p_ccb->list_len) {
        UINT8_TO_BE_STREAM(p_rsp, SDP_CONTINUATION_LEN);
        UINT16_TO_BE_STREAM(p_rsp, p_ccb->cont_offset);
    } else {
        UINT8_TO_BE_STREAM(p_rsp, 0);
    }

    /* Go back and put the parameter length into the buffer */
    rsp_param_len = (UINT16)(p_rsp - p_rsp_param_len - 2);
    UINT16_TO_BE_STREAM(p_rsp_param_len, rsp_param_len);

    /* Set the length of the SDP data in the buffer */
    p_buf->len = (UINT16)(p_rsp - p_rsp_start);

    /* Send the buffer through L2CAP */
    L2CA_DataWrite(p_ccb->connection_id, p_buf);
}

/*******************************************************************************
**
** Function         process_service_search_attr_req
**
** Description      This function handles a combined service search and attribute
**                  read request from the client.
**
*******************************************************************************/
static void process_service_search_attr_req(tCONN_CB *p_ccb, UINT16 trans_num,
                                   UINT16 param_len, UINT8 *p_req, UINT8 *p_req_end)
{
    UINT16 max_list_len, len_to_send, cont_offset;
    tSDP_UUID_SEQ uid_seq;
    UINT8 *p_rsp, *p_rsp_start, *p_rsp_param_len;
    UINT16 rsp_param_len, xx, rem_len;
    tSDP_RECORD *p_rec;
    tSDP_ATTR_SEQ attr_seq, attr_seq_sav;
    tSDP_ATTR *p_attr;
    BT_HDR *p_buf;
    BOOLEAN maxxed_out = FALSE;
    UINT8 *p_seq_start;
    UINT16 seq_len;

    /* Extract the UUID sequence to search for */
    p_req = sdpu_extract_uid_seq(p_req, param_len, &uid_seq);

    if ((!p_req) || (!uid_seq.num_uids)) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_REQ_SYNTAX, 0);
        return;
    }

    /* Get the max list length we can send. Cap it at our max list length. */
    BE_STREAM_TO_UINT16(max_list_len, p_req);

    if (max_list_len > (p_ccb->rem_mtu_size - SDP_MAX_ATTR_RSPHDR_LEN))
        max_list_len = (UINT16)(p_ccb->rem_mtu_size - SDP_MAX_ATTR_RSPHDR_LEN);

    p_req = sdpu_extract_attr_seq(p_req, param_len, &attr_seq);

    if ((!p_req) || (!attr_seq.num_attr)) {
        sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_REQ_SYNTAX, 0);
        return;
    }

    attr_seq_sav = attr_seq;

    /* Check if this is a continuation request */
    if (*p_req) {
        if (*p_req++ != SDP_CONTINUATION_LEN) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }
        BE_STREAM_TO_UINT16(cont_offset, p_req);

        if (cont_offset != p_ccb->cont_offset) {
            sdpu_build_n_send_error(p_ccb, trans_num, SDP_INVALID_CONT_STATE, 0);
            return;
        }
    } else {
        p_ccb->cont_offset = 0;
        p_rsp = &p_ccb->rsp_list[3]; /* Leave space for data elem descr */

        /* Get a list of handles that match the UUIDs given to us */
        for (p_rec = sdp_db_service_search(NULL, &uid_seq); p_rec;
             p_rec = sdp_db_service_search(p_rec, &uid_seq)) {
            /* The filter is changed by the search below, start with the saved one */
            attr_seq = attr_seq_sav;

            /* Allow space for attribute sequence type and length */
            p_seq_start = p_rsp;
            p_rsp += 3;

            for (xx = 0; xx < attr_seq.num_attr; xx++) {
                p_attr = sdp_db_find_attr_in_rec(p_rec, attr_seq.attr_entry[xx].start,
                                                 attr_seq.attr_entry[xx].end);

                if (p_attr) {
                    /* Check if attribute fits. Assume 3-byte value type/length */
                    rem_len = (UINT16)(SDP_MAX_LIST_BYTE_COUNT - (UINT16)(p_rsp - &p_ccb->rsp_list[0]));

                    if (p_attr->len > (UINT32)(rem_len - 6)) {
                        maxxed_out = TRUE;
                        break;
                    }

                    p_rsp = sdpu_build_attrib_entry(p_rsp, p_attr);

                    /* If doing a range, stick with this one till no more attributes found */
                    if (attr_seq.attr_entry[xx].start != attr_seq.attr_entry[xx].end) {
                        /* Update for next time through */
                        attr_seq.attr_entry[xx].start = (UINT16)(p_attr->id + 1);

                        xx--;
                    }
                }
            }

            if (maxxed_out)
                break;

            /* Go back and put the type and length into the buffer */
            seq_len = (UINT16)(p_rsp - p_seq_start - 3);
            if (seq_len != 0) {
                UINT8_TO_BE_STREAM(p_seq_start, SDP_SEQ_SIZE_IN_NEXT_WORD);
                UINT16_TO_BE_STREAM(p_seq_start, seq_len);
            } else {
                p_rsp = p_seq_start;
            }
        }
        p_ccb->list_len = (UINT16)(p_rsp - &p_ccb->rsp_list[0]);

        /* Put in the sequence header (2 or 3 bytes) */
        if (p_ccb->list_len > 255) {
            p_ccb->rsp_list[0] = SDP_SEQ_SIZE_IN_NEXT_WORD;
            p_ccb->rsp_list[1] = (UINT8)((p_ccb->list_len - 3) >> 8);
            p_ccb->rsp_list[2] = (UINT8)(p_ccb->list_len - 3);
        } else {
            p_ccb->cont_offset = 1;

            p_ccb->rsp_list[1] = SDP_SEQ_SIZE_IN_NEXT_BYTE;
            p_ccb->rsp_list[2] = (UINT8)(p_ccb->list_len - 3);

            p_ccb->list_len--;
        }
    }

    /* Get a buffer to use to build the response */
    if ((p_buf = (BT_HDR *)GKI_getpoolbuf(L2CAP_CMD_POOL_ID)) == NULL) {
        SDP_TRACE_ERROR0("SDP - no buf for search rsp");
        return;
    }
    p_buf->offset = L2CAP_MIN_OFFSET;
    p_rsp = p_rsp_start = (UINT8 *)(p_buf + 1) + L2CAP_MIN_OFFSET;

    /* Start building a response */
    UINT8_TO_BE_STREAM(p_rsp, SDP_PDU_SERVICE_SEARCH_ATTR_RSP);
    UINT16_TO_BE_STREAM(p_rsp, trans_num);

    /* Skip the length, we need to add it at the end */
    p_rsp_param_len = p_rsp;
    p_rsp += 2;

    /* Stick in the attribute list length and the list itself */
    if (p_ccb->list_len <= max_list_len) {
        len_to_send = p_ccb->list_len;
    } else {
        len_to_send = max_list_len;
    }

    UINT16_TO_BE_STREAM(p_rsp, len_to_send);

    memcpy(p_rsp, &p_ccb->rsp_list[p_ccb->cont_offset], len_to_send);
    p_rsp += len_to_send;

    p_ccb->cont_offset += len_to_send;
    p_ccb->list_len -= len_to_send;

    /* If anything left to send, continuation needed */
    if (p_ccb->list_len) {
        UINT8_TO_BE_STREAM(p_rsp, SDP_CONTINUATION_LEN);
        UINT16_TO_BE_STREAM(p_rsp, p_ccb->cont_offset);
    } else {
        UINT8_TO_BE_STREAM(p_rsp, 0);
    }

    /* Go back and put the parameter length into the buffer */
    rsp_param_len = (UINT16)(p_rsp - p_rsp_param_len - 2);
    UINT16_TO_BE_STREAM(p_rsp_param_len, rsp_param_len);

    /* Set the length of the SDP data in the buffer */
    p_buf->len = (UINT16)(p_rsp - p_rsp_start);

    /* Send the buffer through L2CAP */
    L2CA_DataWrite(p_ccb->connection_id, p_buf);
}
