/* ref_wlan_power.h -- the receiver lock of the reference's wlan_power pipeline stage, callable from
 * C and C++.
 *
 * PROVENANCE: ADAPTED FROM THE REFERENCE. The decision is pipeline_stages/wlan_power.ps.c:140-306
 * of OPNET Modeler 14.5 (the lock test, the threshold, the promotion and the reception-end
 * bookkeeping), split in two so that it can be tested without a MAC: nl_wlan_power_lock works on
 * the four fields of WlanT_Rx_State_Info it reads and writes, and nl_wlan_power_rx_state reads them
 * out of, and back into, the structure the reference's MAC hangs on its receiver channel
 * (wlan_mac.pr.c:1576-1597, op_ima_obj_state_set). What changed, stated: the stage's two packet
 * steps are reported to the caller through *refused rather than done in the decision, and the
 * caller does them with the reference's own calls (src/ref_wlan_stages.cpp): the beacon-reliability
 * evaluation by nl_wlan_power_beacon_eval, the "Accept" field of a promoted frame by
 * nl_wlan_power_neighbor_reject. nl_wlan_ecc_neighbor_reject is wlan_ecc.ps.c's reading of that
 * field. The power computation itself (:63-86) is the wireless module's power
 * stage, which the caller runs first. */
#ifndef NETLAB_REFPORT_REF_WLAN_POWER_H_
#define NETLAB_REFPORT_REF_WLAN_POWER_H_

#ifdef __cplusplus
extern "C" {
#endif

/* The four fields of WlanT_Rx_State_Info (wlan_support.h:430-441) the stage reads and writes. */
typedef struct NlWlanRxTimes {
    double rx_end_time;
    double jammer_rx_end_time;
    double wlan_pk_rx_end_time;
    int busy_due_to_jammer;
} NlWlanRxTimes;

/* What the stage leaves of the channel-match status. */
enum {
    NL_WLAN_POWER_KEEP = 0,   /* as the earlier stages set it */
    NL_WLAN_POWER_NOISE = 1,  /* OPC_TDA_RA_MATCH_NOISE */
    NL_WLAN_POWER_VALID = 2   /* OPC_TDA_RA_MATCH_VALID: a powerful noise frame promoted, :194-201 */
};

/* Bits of *refused: what the reference's stage would do next that this port does not. */
enum {
    NL_WLAN_POWER_REFUSED_ACCEPT_FIELD = 1, /* :199-201, "Accept" = WLANC_NEIGHBOR_BSS_PKT_REJECT:
                                               nl_wlan_power_neighbor_reject does it */
    NL_WLAN_POWER_REFUSED_BEACON_EVAL = 2   /* :246-260 and :272-285, wlan_ap_reliability_eval, if a
                                               beacon: nl_wlan_power_beacon_eval does it */
};

/* :155-306 for an enabled receiving node. chanmatch_noise is the status the channel-match stage
 * set (non-zero for noise), is_jammer the packet's OMSC_JAMMER_ENCAP_FLAG_INDEX flag. */
int nl_wlan_power_lock(NlWlanRxTimes* t, double rx_power_thresh, double current_time, double rcvd_power,
                       double pk_reception_end, int chanmatch_noise, int is_jammer, int* refused);

/* The same on a WlanT_Rx_State_Info*, as op_ima_obj_state_get returns it (:159-160). Adds
 * NL_WLAN_POWER_REFUSED_BEACON_EVAL to *refused when the receiver is scanning for beacons with
 * roaming enabled and the frame was a valid match, since the evaluation would then run for a
 * beacon. */
int nl_wlan_power_rx_state(void* state, double current_time, double rcvd_power, double pk_reception_end,
                           int chanmatch_noise, int is_jammer, int* refused);

/* :250-259 and :275-284: when the packet is a beacon ("Type" WlanC_Beac), the AP reliability
 * evaluation the reference's stage runs for it (wlan_ap_reliability_eval with accepted OPC_FALSE,
 * under roam_info_mutex), and 1; 0 and nothing done for any other frame. state is as for
 * nl_wlan_power_rx_state, pk a Packet*. In scan mode the evaluation reads the packet's
 * OPC_TDA_RA_TX_CH_OBJID, which the caller must have set. A port, not ours. */
int nl_wlan_power_beacon_eval(void* state, void* pk);

/* :199-201: sets the packet's "Accept" field to WLANC_NEIGHBOR_BSS_PKT_REJECT (-1). pk is a
 * Packet*. A port, not ours. */
void nl_wlan_power_neighbor_reject(void* pk);

/* pipeline_stages/wlan_ecc.ps.c:59 and :63: non-zero when the packet's "Accept" field is
 * WLANC_NEIGHBOR_BSS_PKT_REJECT, which makes the ecc stage reject the frame. pk is a Packet*. A
 * port, not ours. */
int nl_wlan_ecc_neighbor_reject(const void* pk);

/* The four fields as they stand in a WlanT_Rx_State_Info*, for a test to read what the stage left
 * there; nothing is written. Ours, not a port. */
void nl_wlan_power_rx_times(const void* state, NlWlanRxTimes* out);

#ifdef __cplusplus
}
#endif

#endif /* NETLAB_REFPORT_REF_WLAN_POWER_H_ */
