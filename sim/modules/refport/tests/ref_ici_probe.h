/* What op_ici_create gives a reference model for a format no module of this product declares
 * (finding K241), asked from C as the model asks it. PROVENANCE: ours. */
#ifndef NETLAB_REF_ICI_PROBE_H
#define NETLAB_REF_ICI_PROBE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Each field is 1 when the answer is the reference file's, 0 when it is not, -1 when not asked. */
typedef struct {
	int tdma_created;          /* op_ici_create ("tdma_mac_ind") is an ICI, as tdma_mac.pr.c:427 needs */
	int tdma_dest_default;     /* dest_addr reads -1, tdma/tdma_mac_ind.ic.m's declared default */
	int tdma_dest_varargs;     /* ... through the varargs op_ici_attr_get as well */
	int tdma_protocol_default; /* protocol_type reads 0 */
	int tdma_set_get;          /* a varargs set of an int reads back */
	int umts_double_default;   /* umts_control_pkt_ici's arrival_time reads -1.0 */
	int umts_dest_imsi;        /* ... and dest_imsi -2 */
	int struct_nil;            /* app_demand_self's phase_ptr, a structure declared OPC_NIL, reads nil */
	int struct_set_get;        /* ... and a pointer set into it reads back the same pointer */
	int unknown_is_nil;        /* a name no .ic.m carries still gives nil */
	int mac_request_vlan_id;   /* mac_request carries vlan_id: 1 when present, 0 when absent */
	int mac_request_hsrp_info; /* ... and hsrp_info */
} NlriT_Result;

void nlri_ref_ici_probe (NlriT_Result* res);
/* Refused by name: ip/vpn_init_req.ic.m declares a default that is a name defined nowhere. */
void nlri_vpn_init_req (void);

#ifdef __cplusplus
}
#endif

#endif
