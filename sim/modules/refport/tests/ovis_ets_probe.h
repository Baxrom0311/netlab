/* The reference's OVIS (3D network visualization) and ETS headers, used the way its models use
 * them. C because the headers are C and need
 * vos.h, which is C-only (include/opnet.h).
 *
 * PROVENANCE: ours. Each call is the shape of a reference site, cited where it is made. */
#ifndef NETLAB_TESTS_OVIS_ETS_PROBE_H
#define NETLAB_TESTS_OVIS_ETS_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* What each step found; 1 is the expected answer, 0 anything else, -1 not reached. */
typedef struct NlovT_Result
	{
	int	visualization_disabled;		/* Ovis_Network_Visualization_Is_Enabled: OvisC_False */
	int	no_entity_site_only;		/* Ovis_Entity_From_Objid_Get, OVISC_ENTITY_FROM_SITE_ONLY: nil */
	int	no_entity_site_or_parents;	/* the same with OVISC_ENTITY_FROM_SITE_OR_PARENTS: nil */
	int	ets_handle_is_objid;		/* EtsT_Obj_Handle is the kernel's Objid */
	int	ets_type_get;				/* Ets_Obj_Type_Get is op_id_to_type */
	int	ets_parent_get;				/* Ets_Topo_Parent_Get is op_topo_parent */
	int	ets_invalid;				/* Ets_Obj_Invalid (Ets_Obj_Invalid_Get ()), and not of self */
	int	ets_attr_exists;			/* Ets_Obj_Attr_Exists is op_ima_obj_attr_exists */
	int	ets_model_current;			/* Ets_Model_Current_Get: the one model, (EtsT_Model_Handle) -1 */
	} NlovT_Result;

/* Runs every step from a process's executive. */
void nlov_ovis_ets_probe (NlovT_Result* res);

/* The refusals, each called the way the first model to reach it calls it. */
void nlov_root_layer_get (void);
void nlov_wireless_animation_enable (void);

#if defined(__cplusplus)
}
#endif

#endif
