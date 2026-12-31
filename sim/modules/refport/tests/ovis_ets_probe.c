/* See ovis_ets_probe.h. PROVENANCE: ours. */

#include <opnet.h>
#include <ovis.h>
#include <ovis_transmission_anim.h>
#include <ets_api.h>

#include "ovis_ets_probe.h"

void
nlov_ovis_ets_probe (NlovT_Result* res)
	{
	Objid		self = op_id_self ();
	Objid		node = op_topo_parent (self);
	EtsT_Obj_Handle	handle = self;

	/* 3dnv_examples/ovis_anim_comm_graph.pr.c:283 asks with OPC_NIL for the model. */
	res->visualization_disabled = (Ovis_Network_Visualization_Is_Enabled (OPC_NIL) == OvisC_False);

	/* ospf/ospf_v2.pr.c:2749-2750 asks for its node's entity, site only. */
	res->no_entity_site_only = (Ovis_Entity_From_Objid_Get (node, OVISC_ENTITY_FROM_SITE_ONLY) == OPC_NIL);
	res->no_entity_site_or_parents = (Ovis_Entity_From_Objid_Get (self, OVISC_ENTITY_FROM_SITE_OR_PARENTS) == OPC_NIL);

	/* include/dci_port_type.h and dci_attr.h hold object handles as EtsT_Obj_Handle. */
	res->ets_handle_is_objid = (sizeof (EtsT_Obj_Handle) == sizeof (Objid) && handle == self);

	res->ets_type_get = (Ets_Obj_Type_Get (self) == op_id_to_type (self));
	res->ets_parent_get = (Ets_Topo_Parent_Get (self) == node);
	res->ets_invalid = (Ets_Obj_Invalid (Ets_Obj_Invalid_Get ()) && !Ets_Obj_Invalid (self));
	res->ets_attr_exists = (Ets_Obj_Attr_Exists (self, "nlov attribute") == op_ima_obj_attr_exists (self, "nlov attribute")
		&& Ets_Obj_Attr_Exists (self, "no such attribute") == op_ima_obj_attr_exists (self, "no such attribute"));
	res->ets_model_current = (Ets_Model_Current_Get (EtsC_Model_Nt) == (EtsT_Model_Handle) -1);
	}

void
nlov_root_layer_get (void)
	{
	/* 3dnv_examples/ovis_anim_pkstat.pr.c:116, the parent of its "Statistics" layer. */
	(void) Ovis_Root_Layer_Get ();
	}

void
nlov_wireless_animation_enable (void)
	{
	/* 3dnv_examples/ovis_anim_dump.pr.c:301-307 registers every radio transmitter channel, with no
	 * question first. The refusal does not depend on the channel, so none is looked up here. */
	static OvisT_Wireless_Animation_Callbacks	callbacks;

	(void) Ovis_Wireless_Transmitter_Animation_Enable (OPC_OBJID_INVALID, &callbacks);
	}
