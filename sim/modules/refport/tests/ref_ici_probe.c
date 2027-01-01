/* What op_ici_create gives a reference model for a format no module of this product declares
 * (finding K241), asked from C through the shim's own KPs, as a model asks it.
 *
 * PROVENANCE: ours. The formats and values are the reference's: tdma/tdma_mac_ind.ic.m,
 * umts/umts_control_pkt_ici.ic.m, applications/app_demand_self.ic.m and base/mac_request.ic.m, as
 * sim/tools/opnet/ici_reference_defaults.tsv carries them. */
#include <opnet.h>
#include <stddef.h>

#include "ref_ici_probe.h"

void
nlri_ref_ici_probe (NlriT_Result* res)
	{
	Ici*		ici;
	OpT_Int32	i32 = 12345;
	int			iv = 12345;
	double		dv = 12345.0;
	void*		pv = &iv;
	int			marker = 0;

	ici = op_ici_create ("tdma_mac_ind");
	res->tdma_created = (ici != OPC_NIL);
	if (ici != OPC_NIL)
		{
		res->tdma_dest_default = (op_ici_attr_get_int32 (ici, "dest_addr", &i32) == OPC_COMPCODE_SUCCESS && i32 == -1);
		iv = 12345;
		res->tdma_dest_varargs = (op_ici_attr_get (ici, "dest_addr", &iv) == OPC_COMPCODE_SUCCESS && iv == -1);
		i32 = 12345;
		res->tdma_protocol_default = (op_ici_attr_get_int32 (ici, "protocol_type", &i32) == OPC_COMPCODE_SUCCESS && i32 == 0);
		iv = 0;
		res->tdma_set_get = (op_ici_attr_set (ici, "src_addr", 7) == OPC_COMPCODE_SUCCESS &&
			op_ici_attr_get (ici, "src_addr", &iv) == OPC_COMPCODE_SUCCESS && iv == 7);
		op_ici_destroy (ici);
		}

	ici = op_ici_create ("umts_control_pkt_ici");
	if (ici != OPC_NIL)
		{
		res->umts_double_default = (op_ici_attr_get_dbl (ici, "arrival_time", &dv) == OPC_COMPCODE_SUCCESS && dv == -1.0);
		i32 = 0;
		res->umts_dest_imsi = (op_ici_attr_get_int32 (ici, "dest_imsi", &i32) == OPC_COMPCODE_SUCCESS && i32 == -2);
		op_ici_destroy (ici);
		}
	else
		res->umts_double_default = res->umts_dest_imsi = 0;

	ici = op_ici_create ("app_demand_self");
	if (ici != OPC_NIL)
		{
		pv = &iv;
		res->struct_nil = (op_ici_attr_get_ptr (ici, "phase_ptr", &pv) == OPC_COMPCODE_SUCCESS && pv == OPC_NIL);
		pv = OPC_NIL;
		res->struct_set_get = (op_ici_attr_set (ici, "phase_ptr", (void*) &marker) == OPC_COMPCODE_SUCCESS &&
			op_ici_attr_get (ici, "phase_ptr", &pv) == OPC_COMPCODE_SUCCESS && pv == (void*) &marker);
		op_ici_destroy (ici);
		}
	else
		res->struct_nil = res->struct_set_get = 0;

	res->unknown_is_nil = (op_ici_create ("netlab_no_ic_m_carries_this_name") == OPC_NIL);

	ici = op_ici_create ("mac_request");
	if (ici != OPC_NIL)
		{
		res->mac_request_vlan_id = op_ici_attr_exists (ici, "vlan_id") ? 1 : 0;
		res->mac_request_hsrp_info = op_ici_attr_exists (ici, "hsrp_info") ? 1 : 0;
		op_ici_destroy (ici);
		}
	}

void
nlri_vpn_init_req (void)
	{
	(void) op_ici_create ("vpn_init_req");
	}
