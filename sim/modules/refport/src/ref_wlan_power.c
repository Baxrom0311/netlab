/* ref_wlan_power.c -- the receiver lock of the reference's wlan_power pipeline stage.
 *
 * PROVENANCE: ADAPTED FROM THE REFERENCE, pipeline_stages/wlan_power.ps.c:140-306 of OPNET Modeler
 * 14.5; see include/netlab/refport/ref_wlan_power.h for what changed. The branches, their order and
 * their comparisons are the reference's, line for line: the lock test at :178-179 (`<=`), the
 * threshold at :183 (strict `>`), the promotion at :194-201, the WLAN reception end at :210-216,
 * the noise demotions at :223 and :259, and the reception-end update for every frame above the
 * threshold at :292-306. The reference's packet and TDA calls are replaced by arguments and a
 * return value, except in nl_wlan_power_beacon_eval, nl_wlan_power_neighbor_reject and
 * nl_wlan_ecc_neighbor_reject, which make the reference's own calls on the packet. The last is
 * wlan_ecc.ps.c's, not wlan_power.ps.c's: it reads back what the second writes. */
#include <opnet.h>

/* wlan_support.h brings in oms_basetraf_ext.h, oms_bgutil.h and oms_tan.h, which declare procedures
 * without a prototype; Clang's -Wpedantic reports that and GCC's does not, as for
 * src/failrec_prerun.c and src/ref_ip_rte_view.c. */
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include "wlan_support.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif
#include "netlab/refport/ref_wlan_power.h"

int nl_wlan_power_lock(NlWlanRxTimes* t, double rx_power_thresh, double current_time, double rcvd_power,
                       double pk_reception_end, int chanmatch_noise, int is_jammer, int* refused) {
    int status = NL_WLAN_POWER_KEEP;
    int is_receiving_jammer;

    /* :167-170 */
    is_receiving_jammer = (t->jammer_rx_end_time >= current_time) ? 1 : 0;

    /* :178-179: the receiver is idle, or busy only with a jammer behind a WLAN frame that ended. */
    if (t->rx_end_time <= current_time ||
        (is_receiving_jammer && !is_jammer && t->wlan_pk_rx_end_time <= current_time)) {
        if (rcvd_power > rx_power_thresh) {
            /* :194-201: a powerful frame the channel match made noise is promoted. */
            if (chanmatch_noise) {
                status = NL_WLAN_POWER_VALID;
                if (!is_jammer) *refused |= NL_WLAN_POWER_REFUSED_ACCEPT_FIELD;
            }
            /* :205-222 */
            if (!is_jammer) {
                if (pk_reception_end > t->wlan_pk_rx_end_time) t->wlan_pk_rx_end_time = pk_reception_end;
                t->busy_due_to_jammer = 0;
            } else {
                t->busy_due_to_jammer = 1;
            }
        } else {
            /* :223-229: too weak to lock. */
            status = NL_WLAN_POWER_NOISE;
        }
    } else {
        /* :255-259: the channel is already busy. */
        status = NL_WLAN_POWER_NOISE;
    }

    /* :292-306 */
    if (rcvd_power > rx_power_thresh) {
        if (pk_reception_end > t->rx_end_time) t->rx_end_time = pk_reception_end;
        if (is_jammer && pk_reception_end > t->jammer_rx_end_time)
            t->jammer_rx_end_time = pk_reception_end;
        else if (pk_reception_end > t->wlan_pk_rx_end_time)
            t->wlan_pk_rx_end_time = pk_reception_end;
    }
    return status;
}

int nl_wlan_power_rx_state(void* state, double current_time, double rcvd_power, double pk_reception_end,
                           int chanmatch_noise, int is_jammer, int* refused) {
    WlanT_Rx_State_Info* rx_state_ptr = (WlanT_Rx_State_Info*) state;
    NlWlanRxTimes t;
    int status;

    t.rx_end_time = rx_state_ptr->rx_end_time;
    t.jammer_rx_end_time = rx_state_ptr->jammer_rx_end_time;
    t.wlan_pk_rx_end_time = rx_state_ptr->wlan_pk_rx_end_time;
    t.busy_due_to_jammer = rx_state_ptr->busy_due_to_jammer ? 1 : 0;

    status = nl_wlan_power_lock(&t, rx_state_ptr->rx_power_thresh, current_time, rcvd_power, pk_reception_end,
                                chanmatch_noise, is_jammer, refused);

    rx_state_ptr->rx_end_time = t.rx_end_time;
    rx_state_ptr->jammer_rx_end_time = t.jammer_rx_end_time;
    rx_state_ptr->wlan_pk_rx_end_time = t.wlan_pk_rx_end_time;
    rx_state_ptr->busy_due_to_jammer = t.busy_due_to_jammer ? OPC_TRUE : OPC_FALSE;

    /* :238-241 and :264-266: the beacon-reliability evaluation runs for a beacon that did not lock
     * the receiver, when roaming scans for beacons and the channel matched. */
    if (status == NL_WLAN_POWER_NOISE && !chanmatch_noise && rx_state_ptr->roaming_info_ptr != OPC_NIL &&
        rx_state_ptr->roaming_info_ptr->enable_roaming &&
        rx_state_ptr->roaming_info_ptr->scan_type == WlanC_Scan_Type_Beacon)
        *refused |= NL_WLAN_POWER_REFUSED_BEACON_EVAL;
    return status;
}

/* :250-259 and :275-284, verbatim (the packet comes in as a void*): the reference's stage hands a beacon
 * that did not lock the receiver to wlan_ap_reliability_eval (wlan_support.ex.c:1103), under the
 * roaming state's mutex, and leaves any other frame alone. */
int nl_wlan_power_beacon_eval(void* state, void* pk) {
    WlanT_Rx_State_Info* rx_state_ptr = (WlanT_Rx_State_Info*) state;
    Packet* pkptr = (Packet*) pk;
    int rcvd_frame_type;

    op_pk_nfd_get_int32 (pkptr, "Type", (int *) &rcvd_frame_type) ;
    if (rcvd_frame_type != WlanC_Beac)
        return 0;
    op_prg_mt_mutex_lock (rx_state_ptr->roaming_info_ptr->roam_info_mutex, 0);
    wlan_ap_reliability_eval (pkptr, OPC_FALSE, rx_state_ptr->roaming_info_ptr);
    op_prg_mt_mutex_unlock (rx_state_ptr->roaming_info_ptr->roam_info_mutex);
    return 1;
}

/* :199-201, verbatim (the packet comes in as a void*): a powerful frame the channel match made
 * noise, promoted to valid, is marked as a neighbouring BSS's. */
void nl_wlan_power_neighbor_reject(void* pk) {
    Packet* pkptr = (Packet*) pk;

    op_pk_nfd_set_int32 (pkptr, "Accept", WLANC_NEIGHBOR_BSS_PKT_REJECT);
}

/* pipeline_stages/wlan_ecc.ps.c:59 and the first half of :63, verbatim but for the initial value
 * (the reference leaves current_status uninitialised; every WLAN frame the MAC sends carries the
 * field, wlan_mac_hcf.pr.c:4262 and the like). */
int nl_wlan_ecc_neighbor_reject(const void* pk) {
    const Packet* pkptr = (const Packet*) pk;
    int current_status = OPC_TRUE;

    op_pk_nfd_get_int32 (pkptr, "Accept", &current_status);
    return current_status == WLANC_NEIGHBOR_BSS_PKT_REJECT;
}

void nl_wlan_power_rx_times(const void* state, NlWlanRxTimes* out) {
    const WlanT_Rx_State_Info* rx_state_ptr = (const WlanT_Rx_State_Info*) state;
    out->rx_end_time = rx_state_ptr->rx_end_time;
    out->jammer_rx_end_time = rx_state_ptr->jammer_rx_end_time;
    out->wlan_pk_rx_end_time = rx_state_ptr->wlan_pk_rx_end_time;
    out->busy_due_to_jammer = rx_state_ptr->busy_due_to_jammer ? 1 : 0;
}
