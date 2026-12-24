/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_support.ex.c (106904 bytes, 3188 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008         */
/*     by OPNET Technologies Inc.		*/
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/


/***** Includes *****/
#include <opnet.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_ptypes.h>
#include <pnni_level_mgr.h>
#include <oms_tan.h>

static Pmohandle		pnnit_ptse_tlv_pmh;
static Pmohandle		atmt_node_id_pmh;
static Pmohandle		atmt_peer_group_id_pmh;
static Pmohandle		pnnit_nodal_ig_pmh;
static Pmohandle		pnnit_higher_level_info_pmh;
static Pmohandle		pnnit_ira_ig_pmh;
static Pmohandle		pnnit_era_ig_pmh;
static Pmohandle		pnnit_horz_link_ig_pmh;
static Pmohandle		pnnit_uplink_ig_pmh;
static Pmohandle		pnnit_uplink_attribute_pmh;
static Pmohandle		pnnit_nodal_state_ig_pmh;
static Pmohandle		pnnit_ra_ig_pmh;
static Pmohandle		pnnit_raig1_pmh;
static Pmohandle		pnnit_raig2_pmh;
static Pmohandle		pnnit_raig3_pmh;
static Pmohandle		pnnit_raig4_pmh;
static Pmohandle		pnnit_argument_mem_pmh;
static Pmohandle		pnnit_ptc_mem_pmh;
static Pmohandle		pnnit_tdb_ptse_pmh;
static Pmohandle		pnnit_process_ptse_pmh;
	
static int qos_class_array [AMSC_QOS_CLASS_COUNT] = {
													AMSC_QOS_CLASS_CBR, 
													AMSC_QOS_CLASS_RT_VBR, 
													AMSC_QOS_CLASS_NRT_VBR, 
													AMSC_QOS_CLASS_ABR, 
													AMSC_QOS_CLASS_UBR
													};


Boolean
pnni_support_change_significant_determine (int port_id, int service_category, PnniT_Module_Mem* mod_mem_ptr, 
	AtmT_Node_Id* node_id)
	{
	List*					ptse_lptr = OPC_NIL;
	int						num_links;
	int						count;
	PnniT_Horz_Link_IG*		horz_link_ptr = OPC_NIL;
	int						raig_size;
	double					upper_avcr_bound;
	double					lower_avcr_bound;
	AtmT_Port_Desc*			pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*			vp_ptr = OPC_NIL;
	AtmT_QoS_Level*			qos_level_ptr = OPC_NIL;
	PnniT_PTSE_TLV*			tlv_ptr = OPC_NIL;
	Boolean					calc_done_flag = OPC_FALSE;
	PnniT_IRA_IG*			ira_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ptr = OPC_NIL;
	
	/** Determine if there is any significant chnage in the	**/
	/** available cell rate. Return TRUE if there is a 		**/
	/** significant change or else return FALSE.			**/
	FIN (pnni_support_change_significant_determine (port_id, service_category, mod_mem_ptr, node_id));
	
	/* Check if the Horizontal Link PTSE exists in the TDB	*/
	/* using the type of PTSE as one of the input fields	*/
	/* for the search.										*/
	if (pnni_tdb_ptse_exists_from_type (mod_mem_ptr->tdb_ptr, node_id, PnniC_Horz_Link_IG) == OPC_TRUE)
		{
		/* Get the list of Horizontal Link PTSE's that 		*/
		/* originated from this node. There can be more		*/
		/* than one of these PTSE's if there are more than	*/
		/* one link connected to this node.					*/
		ptse_lptr = pnni_tdb_ptse_list_get (mod_mem_ptr->tdb_ptr, node_id, PnniC_Horz_Link_IG);
	   		
		num_links = op_prg_list_size (ptse_lptr);
		for (count = 0; count < num_links; count++)
			{
			/* Obtain the Horizontal Link PTSE for the		*/
			/* correct port ID.								*/
			tlv_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (ptse_lptr, count);
			horz_link_ptr = (PnniT_Horz_Link_IG*) tlv_ptr->value_ptr;

			if (horz_link_ptr->local_port_id == port_id)
				{
				raig_size = op_prg_list_size (horz_link_ptr->outgoing_raig_lptr);
				pnni_support_change_significant_calc (horz_link_ptr->outgoing_raig_lptr, service_category, mod_mem_ptr, &lower_avcr_bound, &upper_avcr_bound);
				
				calc_done_flag = OPC_TRUE;
				
				break;
				}
			}
		}
	
	if (calc_done_flag == OPC_FALSE)
		{
		/* Check if an Uplink PTSE exists in the TDB			*/
		/* using the type of PTSE as one of the input fields	*/
		/* for the search.										*/
		if (pnni_tdb_ptse_exists_from_type (mod_mem_ptr->tdb_ptr, node_id, PnniC_Uplink_IG) == OPC_TRUE)
			{
			/* Get the list of Interior Link PTSE's that 		*/
			/* originated from this node. There can be more		*/
			/* than one of these PTSE's if there are more than	*/
			/* one link connected to this node.					*/
			ptse_lptr = pnni_tdb_ptse_list_get (mod_mem_ptr->tdb_ptr, node_id, PnniC_Uplink_IG);
	   		
			num_links = op_prg_list_size (ptse_lptr);
			for (count = 0; count < num_links; count++)
				{
				/* Obtain the UpLink PTSE for the	*/
				/* correct port ID.					*/
				tlv_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (ptse_lptr, count);
				uplink_ptr = (PnniT_Uplink_IG*) tlv_ptr->value_ptr;			
			
				if (uplink_ptr->local_port_id == port_id)
					{
					raig_size = op_prg_list_size (uplink_ptr->outgoing_raig_lptr);
					pnni_support_change_significant_calc (uplink_ptr->outgoing_raig_lptr, service_category, mod_mem_ptr, &lower_avcr_bound, &upper_avcr_bound);
					
					calc_done_flag = OPC_TRUE;
				
					break;
					}
				}
			}
		}

	if (calc_done_flag == OPC_FALSE)
		{
		/* Check if the Interior Link PTSE exists in the TDB	*/
		/* using the type of PTSE as one of the input fields	*/
		/* for the search.										*/
		if (pnni_tdb_ptse_exists_from_type (mod_mem_ptr->tdb_ptr, node_id, PnniC_IRA_IG) == OPC_TRUE)
			{
			/* Get the list of Interior Link PTSE's that 		*/
			/* originated from this node. There can be more		*/
			/* than one of these PTSE's if there are more than	*/
			/* one link connected to this node.					*/
			ptse_lptr = pnni_tdb_ptse_list_get (mod_mem_ptr->tdb_ptr, node_id, PnniC_IRA_IG);
	   		
			num_links = op_prg_list_size (ptse_lptr);
			for (count = 0; count < num_links; count++)
				{
				/* Obtain the Interior Link PTSE for the		*/
				/* correct port ID.								*/
				tlv_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (ptse_lptr, count);
				ira_ptr = (PnniT_IRA_IG*) tlv_ptr->value_ptr;			
			
				if (ira_ptr->port_id == port_id)
					{
					raig_size = op_prg_list_size (ira_ptr->outgoing_raig_lptr);
					pnni_support_change_significant_calc (ira_ptr->outgoing_raig_lptr, service_category, mod_mem_ptr, &lower_avcr_bound, &upper_avcr_bound);
					
					calc_done_flag = OPC_TRUE;
				
					break;
					}
				}
			}
		}
	
	if (calc_done_flag == OPC_FALSE)
		{
		/* Check if the Exterior Link PTSE exists in the TDB	*/
		/* using the type of PTSE as one of the input fields	*/
		/* for the search.										*/
		if (pnni_tdb_ptse_exists_from_type (mod_mem_ptr->tdb_ptr, node_id, PnniC_ERA_IG) == OPC_TRUE)
			{
			/* Get the list of Exterior Link PTSE's that 		*/
			/* originated from this node. There can be more		*/
			/* than one of these PTSE's if there are more than	*/
			/* one link connected to this node.					*/
			ptse_lptr = pnni_tdb_ptse_list_get (mod_mem_ptr->tdb_ptr, node_id, PnniC_ERA_IG);
	   		
			num_links = op_prg_list_size (ptse_lptr);
			for (count = 0; count < num_links; count++)
				{
				/* Obtain the Exterior Link PTSE for the		*/
				/* correct port ID.								*/
				tlv_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (ptse_lptr, count);
				era_ptr = (PnniT_ERA_IG*) tlv_ptr->value_ptr;			
			
				if (era_ptr->port_id == port_id)
					{
					raig_size = op_prg_list_size (era_ptr->outgoing_raig_lptr);
					pnni_support_change_significant_calc (era_ptr->outgoing_raig_lptr, service_category, mod_mem_ptr, &lower_avcr_bound, &upper_avcr_bound);
					
					calc_done_flag = OPC_TRUE;
				
					break;
					}
				}
			}
		}
	
	if (calc_done_flag == OPC_TRUE)
		{
		/* Get the current value for the available cell rate for	*/
		/* the specified service category and check whether it lies	*/
		/* out of the lower and upper AvCR bounds.					*/
		pdesc_ptr = &mod_mem_ptr->atm_state_ptr->port_data.port_array [port_id];
		vp_ptr = &pdesc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
		for (count = 0; count < AMSC_QUEUE_COUNT; count++)
			{
			qos_level_ptr = vp_ptr->qos_level_aptr [count];
			
			if (qos_level_ptr == OPC_NIL)
				continue;
			
			if (qos_level_ptr->queue_type == AMSC_SIGNALLING_QUEUE)
				continue;
			
			/* Find the queue with the specified service category */
			if (qos_level_ptr->qos_class == service_category)
				{
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					if ((qos_level_ptr->qos_class == AMSC_QOS_CLASS_CBR))
						{
						if ((qos_level_ptr->max_avail_bw <= lower_avcr_bound) || (qos_level_ptr->max_avail_bw >= upper_avcr_bound))
							{
							FRET (OPC_TRUE);
							}
						}
					else
						{
						if ((qos_level_ptr->min_guaran_avail_bw <= lower_avcr_bound) || (qos_level_ptr->min_guaran_avail_bw >= upper_avcr_bound))
							{
							FRET (OPC_TRUE);
							}
						}
					}
				else
					{
					/* Dynamic allocation scheme : Compare against the shared BW	*/
					if (((*(qos_level_ptr->shared_bw_ptr)) <= lower_avcr_bound) || ((*(qos_level_ptr->shared_bw_ptr)) >= upper_avcr_bound))
						{
						FRET (OPC_TRUE);
						}
					}
				}
			}
		}
	
	/* There was no queue with that service category that  	*/
	/* had a significant change. Return a OPC_FALSE.		*/
	FRET (OPC_FALSE);
	}

void
pnni_support_change_significant_calc (List* raig_lptr, int service_category, PnniT_Module_Mem* mod_mem_ptr, double* lower_avcr_bound, double* upper_avcr_bound)
	{
	int						raig_size;
	int						size;
	PnniT_RA_IG*			outgoing_raig_ptr = OPC_NIL;
	double					prev_avcr;
	double					max_cr;
	double					delta;
	double					min_delta;
	
	/** Calculates the significant change variables	**/
	FIN (pnni_support_change_significant_calc (raig_lptr, service_category, mod_mem_ptr, lower_avcr_bound, upper_avcr_bound));
	
	raig_size = op_prg_list_size (raig_lptr);
	for (size = 0; size < raig_size; size++)
		{
		/* Obtain the resource availability IG for the correct 	*/
		/* service category										*/
		outgoing_raig_ptr = (PnniT_RA_IG*) op_prg_list_access (raig_lptr, size);
		if (outgoing_raig_ptr->service_category == service_category)
			{
			/* Determine the upper and lower bound avcr out of	*/
			/* which the new available cell rate should lie in	*/
			/* order for it to be a significant change.			*/
			prev_avcr = outgoing_raig_ptr->avail_cell_rate;
			max_cr = outgoing_raig_ptr->max_cell_rate;
			delta = prev_avcr * (((double) mod_mem_ptr->avcr_pm)/100);
			min_delta = max_cr * (((double) mod_mem_ptr->avcr_mt)/100);
			if (delta < min_delta)
				{
				delta = min_delta;
				}
						
			*upper_avcr_bound = prev_avcr + delta;
			
			if (*upper_avcr_bound > max_cr)
				{
				*upper_avcr_bound = max_cr;
				}
						
			if (delta > prev_avcr)
				{
				*lower_avcr_bound = 0;
				}
			else
				{
				*lower_avcr_bound = prev_avcr - delta;
				}
						
			break;
			}
		}
	
	FOUT;
	}


PnniT_PTSE_TLV*
pnni_support_ptse_build (PnniC_PTSE_Type type, int identifier, int seq_num, PnniT_Argument_Mem* arg_mem_ptr,
							PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr)
	{
	PnniT_PTSE_TLV*			ptse_tlv_ptr = OPC_NIL;
	PnniT_Nodal_IG*			nodal_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ptr = OPC_NIL;
	PnniT_IRA_IG*			ira_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ptr = OPC_NIL;
	AtmT_Port_Desc*			pdesc_ptr = OPC_NIL;	
	
	/** This function builds a PTSE based on the type of IG	**/
	/** to build. The PTSE that is built is returned.		**/
	FIN (pnni_support_ptse_build (type, identifier, seq_num, arg_mem_ptr, mod_mem_ptr, ptc_mem_ptr));
	
	ptse_tlv_ptr = (PnniT_PTSE_TLV*) op_prg_pmo_alloc (pnnit_ptse_tlv_pmh);
	ptse_tlv_ptr->orig_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
	op_prg_mem_copy (ptc_mem_ptr->own_node_id, ptse_tlv_ptr->orig_node_id, sizeof (AtmT_Node_Id));
	ptse_tlv_ptr->orig_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
	op_prg_mem_copy (ptc_mem_ptr->own_pg_id, ptse_tlv_ptr->orig_node_pg_id, sizeof (AtmT_Peer_Group_Id));
	ptse_tlv_ptr->ptse_type = type;
	ptse_tlv_ptr->ptse_identifier = identifier;
	ptse_tlv_ptr->ptse_seq_num = seq_num;
	ptse_tlv_ptr->ptse_rem_lifetime = mod_mem_ptr->ptse_refresh_interval * mod_mem_ptr->ptse_lifetime_factor;
	
	/* Check the type of IG that we need to build	*/
	switch (type)
		{
		case (PnniC_Nodal_IG):
			{
			/* Build a Nodal IG	*/
			nodal_ptr = (PnniT_Nodal_IG*) op_prg_pmo_alloc (pnnit_nodal_ig_pmh);
			nodal_ptr->mem_count = 1;
			nodal_ptr->orig_node_atm_addr = ptc_mem_ptr->own_node_id->atm_address;
			nodal_ptr->leader_priority = ptc_mem_ptr->leader_priority;
			nodal_ptr->leader = ptc_mem_ptr->leader;
			nodal_ptr->restricted_transit = ptc_mem_ptr->restricted_transit;
			nodal_ptr->nodal_rep = ptc_mem_ptr->nodal_rep;
			nodal_ptr->restricted_branching = ptc_mem_ptr->restricted_branching;
			nodal_ptr->non_transit_pgle = ptc_mem_ptr->non_transit_pgle;
			
			if (ptc_mem_ptr->preferred_pgl_node_id != OPC_NIL)
				{
				nodal_ptr->preferred_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->preferred_pgl_node_id, nodal_ptr->preferred_pgl_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				nodal_ptr->preferred_pgl_node_id = OPC_NIL;
				}
			
			if (ptc_mem_ptr->higher_level_info != OPC_NIL)
				{
				nodal_ptr->higher_level_info = (PnniT_Higher_Level_Info*) op_prg_pmo_alloc (pnnit_higher_level_info_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info, nodal_ptr->higher_level_info, sizeof (PnniT_Higher_Level_Info));
				nodal_ptr->higher_level_info->parent_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_node_id, nodal_ptr->higher_level_info->parent_node_id, sizeof (AtmT_Node_Id));
				nodal_ptr->higher_level_info->parent_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_node_pg_id, nodal_ptr->higher_level_info->parent_node_pg_id, sizeof (AtmT_Peer_Group_Id));
				
				if (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id != OPC_NIL)
					{
					nodal_ptr->higher_level_info->parent_pg_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
					op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id, nodal_ptr->higher_level_info->parent_pg_pgl_node_id, sizeof (AtmT_Node_Id));
					}
				else
					{
					nodal_ptr->higher_level_info->parent_pg_pgl_node_id = OPC_NIL;
					}
				}
			else
				{
				nodal_ptr->higher_level_info = OPC_NIL;
				}
			
			ptse_tlv_ptr->value_ptr = (void*) nodal_ptr;
			
			break;
			}
			
		case (PnniC_IRA_IG):
			{
			/* Build a internal reachable address IG	*/
			ira_ptr = (PnniT_IRA_IG*) op_prg_pmo_alloc (pnnit_ira_ig_pmh);
			ira_ptr->mem_count = 1;
			ira_ptr->vp_capability_flag = OPC_TRUE;
			ira_ptr->port_id = arg_mem_ptr->port_id;
			ira_ptr->scope = mod_mem_ptr->advertisement_scope;
			ira_ptr->summarized_pg_id = OPC_NIL;
			ira_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
			
			if (arg_mem_ptr->end_stn_info_ptr != OPC_NIL)
				{
				/* This is an advertisement for an end-station	*/
				ira_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, arg_mem_ptr->port_id);
				op_prg_mem_copy (arg_mem_ptr->end_stn_info_ptr->end_stn_node_id, ira_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
				ira_ptr->incoming_raig_lptr = pnni_support_raig_list_build (arg_mem_ptr->end_stn_info_ptr->end_stn_atm_state_ptr, 0);
				}
			else
				{
				/* This is an advertisement for an NNI node	*/
				ira_ptr->outgoing_raig_lptr = OPC_NIL;
				op_prg_mem_copy (ptc_mem_ptr->own_node_id, ira_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
				ira_ptr->incoming_raig_lptr = OPC_NIL;
				}
			
			ptse_tlv_ptr->value_ptr = (void*) ira_ptr;
			
			break;
			}
			
		case (PnniC_ERA_IG):
			{
			/* Build a exterior reachable address IG	*/
			era_ptr = (PnniT_ERA_IG*) op_prg_pmo_alloc (pnnit_era_ig_pmh);
			era_ptr->mem_count = 1;
			era_ptr->vp_capability_flag = OPC_TRUE;
			era_ptr->port_id = arg_mem_ptr->port_id;
			era_ptr->scope = mod_mem_ptr->advertisement_scope;
			era_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (arg_mem_ptr->end_stn_info_ptr->outgoing_raig_lptr);
			era_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
			op_prg_mem_copy (arg_mem_ptr->end_stn_info_ptr->end_stn_node_id, era_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
			era_ptr->incoming_raig_lptr = pnni_support_raig_list_copy (arg_mem_ptr->end_stn_info_ptr->incoming_raig_lptr);
			
			ptse_tlv_ptr->value_ptr = (void*) era_ptr;
			
			break;
			}
			
		case (PnniC_Horz_Link_IG):
			{
			/* Build a horizontal link IG	*/
			horz_link_ptr = (PnniT_Horz_Link_IG*) op_prg_pmo_alloc (pnnit_horz_link_ig_pmh);
			horz_link_ptr->mem_count = 1;
			horz_link_ptr->vp_capability_flag = OPC_TRUE;
			
			if (arg_mem_ptr->remote_node_id != OPC_NIL)
				{
				horz_link_ptr->remote_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->remote_node_id, horz_link_ptr->remote_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
			    horz_link_ptr->remote_node_id = OPC_NIL;
				}
		   
			horz_link_ptr->remote_port_id = arg_mem_ptr->remote_port_id;
			horz_link_ptr->local_port_id = arg_mem_ptr->port_id;
			pdesc_ptr = &mod_mem_ptr->atm_state_ptr->port_data.port_array [arg_mem_ptr->port_id];
			horz_link_ptr->aggregation_token = pdesc_ptr->aggregation_token;
			horz_link_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, arg_mem_ptr->port_id);
			ptse_tlv_ptr->value_ptr = (void*) horz_link_ptr;			
			break;
			}
		
		case (PnniC_Uplink_IG):
			{
			/* Build an Uplink IG	*/
			uplink_ptr = (PnniT_Uplink_IG*) op_prg_pmo_alloc (pnnit_uplink_ig_pmh);
			uplink_ptr->mem_count = 1;
			uplink_ptr->vp_capability_flag = OPC_TRUE;
			
			if (arg_mem_ptr->remote_node_id != OPC_NIL)
				{
				uplink_ptr->remote_upnode_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->remote_node_id, uplink_ptr->remote_upnode_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				uplink_ptr->remote_upnode_id = OPC_NIL;
				}
			
			if (arg_mem_ptr->common_pg_id != OPC_NIL)
				{
				uplink_ptr->common_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->common_pg_id, uplink_ptr->common_pg_id, sizeof (AtmT_Peer_Group_Id));
				}
			else
				{
				uplink_ptr->common_pg_id = OPC_NIL;
				}
			
			uplink_ptr->local_port_id = arg_mem_ptr->port_id;
			pdesc_ptr = &mod_mem_ptr->atm_state_ptr->port_data.port_array [arg_mem_ptr->port_id];
			uplink_ptr->aggregation_token = pdesc_ptr->aggregation_token;
			uplink_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, arg_mem_ptr->port_id);
			
			if (arg_mem_ptr->uplink_attr_ptr != OPC_NIL)
				{
				uplink_ptr->uplink_info_attribute = (PnniT_Uplink_Attribute*) op_prg_pmo_alloc (pnnit_uplink_attribute_pmh);
				uplink_ptr->uplink_info_attribute->sequence_num = arg_mem_ptr->uplink_attr_ptr->sequence_num;
				uplink_ptr->uplink_info_attribute->outgoing_raig_lptr = pnni_support_raig_list_copy (arg_mem_ptr->uplink_attr_ptr->outgoing_raig_lptr);
				}
			else
				{
				uplink_ptr->uplink_info_attribute = OPC_NIL;
				}
			
			ptse_tlv_ptr->value_ptr = (void*) uplink_ptr;
			
			break;
			}
		default:
			break;
		}	
	
	FRET (ptse_tlv_ptr);
	}



PnniT_PTSE_TLV*
pnni_support_lgn_ptse_build (PnniC_PTSE_Type type, int identifier, int seq_num, PnniT_Argument_Mem* arg_mem_ptr,
							PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr)
	{
	PnniT_Nodal_State_IG*	nodal_state_ptr = OPC_NIL;
	PnniT_IRA_IG*			ira_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ptr = OPC_NIL;
	PnniT_PTSE_TLV*			ptse_tlv_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ptr = OPC_NIL;
	
	/** This function builds a PTSE based on the type of PTSE	**/
	/** passed in for Logical Group Nodes (LGN). 				**/
	FIN (pnni_support_lgn_ptse_build (type, identifier, seq_num, arg_mem_ptr, mod_mem_ptr, ptc_mem_ptr));
	
	ptse_tlv_ptr = (PnniT_PTSE_TLV*) op_prg_pmo_alloc (pnnit_ptse_tlv_pmh);
	ptse_tlv_ptr->orig_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
	op_prg_mem_copy (ptc_mem_ptr->own_node_id, ptse_tlv_ptr->orig_node_id, sizeof (AtmT_Node_Id));
	ptse_tlv_ptr->orig_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
	op_prg_mem_copy (ptc_mem_ptr->own_pg_id, ptse_tlv_ptr->orig_node_pg_id, sizeof (AtmT_Peer_Group_Id));
	ptse_tlv_ptr->ptse_type = type;
	ptse_tlv_ptr->ptse_identifier = identifier;
	ptse_tlv_ptr->ptse_seq_num = seq_num;
	ptse_tlv_ptr->ptse_rem_lifetime = mod_mem_ptr->ptse_refresh_interval * mod_mem_ptr->ptse_lifetime_factor;
	
	/* Check the type of IG that we need to build	*/
	switch (type)
		{
		case (PnniC_Nodal_State_IG):
			{
			/* Build a Nodal State IG	*/
			nodal_state_ptr = (PnniT_Nodal_State_IG*) op_prg_pmo_alloc (pnnit_nodal_state_ig_pmh);
			nodal_state_ptr->mem_count = 1;
			nodal_state_ptr->outgoing_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
			nodal_state_ptr->vp_capability_flag = OPC_TRUE;
			ptse_tlv_ptr->value_ptr = (void*) nodal_state_ptr;
			
			break;
			}
			
		case (PnniC_IRA_IG):
			{
			/* Build a summarized internal reachable address IG	at the higher levels */
			ira_ptr = (PnniT_IRA_IG*) op_prg_pmo_alloc (pnnit_ira_ig_pmh);
			ira_ptr->mem_count = 1;
			ira_ptr->vp_capability_flag = OPC_TRUE;
			ira_ptr->port_id = arg_mem_ptr->port_id;
			ira_ptr->scope = mod_mem_ptr->advertisement_scope;
			ira_ptr->summarized_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
			op_prg_mem_copy (ptc_mem_ptr->lower_level_pg_id, ira_ptr->summarized_pg_id, sizeof (AtmT_Peer_Group_Id));
			ira_ptr->end_stn_node_id = OPC_NIL;
			ira_ptr->outgoing_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
			ira_ptr->incoming_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
			
			ptse_tlv_ptr->value_ptr = (void*) ira_ptr;
			
			break;
			}
			
		case (PnniC_ERA_IG):
			{
			/* Build a summarized internal reachable address IG	at the higher levels */
			era_ptr = (PnniT_ERA_IG*) op_prg_pmo_alloc (pnnit_era_ig_pmh);
			era_ptr->mem_count = 1;
			era_ptr->vp_capability_flag = OPC_TRUE;
			era_ptr->port_id = arg_mem_ptr->port_id;
			era_ptr->scope = mod_mem_ptr->advertisement_scope;
			era_ptr->end_stn_node_id = OPC_NIL;
			era_ptr->outgoing_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
			era_ptr->incoming_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
				
			ptse_tlv_ptr->value_ptr = (void*) era_ptr;
			
			break;
			}
			
		case (PnniC_Horz_Link_IG):
			{
			/* Build a LGN Horizontal Link IG	*/
			horz_link_ptr = (PnniT_Horz_Link_IG*) op_prg_pmo_alloc (pnnit_horz_link_ig_pmh);
			horz_link_ptr->mem_count = 1;
			horz_link_ptr->vp_capability_flag = OPC_TRUE;
			
			if (arg_mem_ptr->remote_node_id != OPC_NIL)
				{
				horz_link_ptr->remote_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->remote_node_id, horz_link_ptr->remote_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
			    horz_link_ptr->remote_node_id = OPC_NIL;
				}
		   
			horz_link_ptr->remote_port_id = arg_mem_ptr->remote_port_id;
			horz_link_ptr->local_port_id = arg_mem_ptr->port_id;
			
			horz_link_ptr->aggregation_token = arg_mem_ptr->agg_token;
			horz_link_ptr->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr, 
														arg_mem_ptr->agg_token, arg_mem_ptr->remote_node_id, OPC_FALSE);
			ptse_tlv_ptr->value_ptr = (void*) horz_link_ptr;
			
			break;
			}
			
		case (PnniC_Uplink_IG):
			{
			/* Build an Induced Uplink IG	*/
			uplink_ptr = (PnniT_Uplink_IG*) op_prg_pmo_alloc (pnnit_uplink_ig_pmh);
			uplink_ptr->mem_count = 1;
			uplink_ptr->vp_capability_flag = OPC_TRUE;
			
			if (arg_mem_ptr->remote_node_id != OPC_NIL)
				{
				uplink_ptr->remote_upnode_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->remote_node_id, uplink_ptr->remote_upnode_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				uplink_ptr->remote_upnode_id = OPC_NIL;
				}
			
			if (arg_mem_ptr->common_pg_id != OPC_NIL)
				{
				uplink_ptr->common_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (arg_mem_ptr->common_pg_id, uplink_ptr->common_pg_id, sizeof (AtmT_Peer_Group_Id));
				}
			else
				{
				uplink_ptr->common_pg_id = OPC_NIL;
				}
			
			uplink_ptr->local_port_id = arg_mem_ptr->port_id;
			uplink_ptr->aggregation_token = arg_mem_ptr->agg_token;
			uplink_ptr->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr,
														arg_mem_ptr->agg_token, arg_mem_ptr->remote_node_id, OPC_FALSE);
			
			if (arg_mem_ptr->uplink_attr_ptr != OPC_NIL)
				{
				uplink_ptr->uplink_info_attribute = (PnniT_Uplink_Attribute*) op_prg_pmo_alloc (pnnit_uplink_attribute_pmh);
				uplink_ptr->uplink_info_attribute->sequence_num = 0;
				uplink_ptr->uplink_info_attribute->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr,
																					arg_mem_ptr->agg_token, arg_mem_ptr->remote_node_id, OPC_TRUE);
				}
			else
				{
				uplink_ptr->uplink_info_attribute = OPC_NIL;
				}
			
			ptse_tlv_ptr->value_ptr = (void*) uplink_ptr;
			
			break;
			}
		default:
			break;
		}
	
	FRET (ptse_tlv_ptr);
	}
			


PnniT_PTSE_TLV*
pnni_support_ptse_refresh (PnniT_PTSE_TLV* tlv_ptr, PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr)
	{
	PnniT_PTSE_TLV*			ptse_tlv_ptr = OPC_NIL;
	PnniT_Nodal_IG*			nodal_ptr = OPC_NIL;
	PnniT_Nodal_State_IG*	nodal_state_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ptr = OPC_NIL;
	PnniT_ERA_IG*			old_era_ptr = OPC_NIL;
	PnniT_IRA_IG*			ira_ptr = OPC_NIL;
	PnniT_IRA_IG*			old_ira_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		old_horz_link_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ptr = OPC_NIL;
	PnniT_Uplink_IG*		old_uplink_ptr = OPC_NIL;
	PnniT_End_Stn_Info*		end_stn_info_ptr = OPC_NIL;
	int						num_stn;
	int						count;
	
	/** This function refreshes a PTSE to build.	**/
	/** The PTSE that is built is returned.			**/
	FIN (pnni_support_ptse_refresh (ptse_tlv_ptr, mod_mem_ptr, ptc_mem_ptr));
	
	ptse_tlv_ptr = (PnniT_PTSE_TLV*) op_prg_pmo_alloc (pnnit_ptse_tlv_pmh);
	ptse_tlv_ptr->orig_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
	op_prg_mem_copy (tlv_ptr->orig_node_id, ptse_tlv_ptr->orig_node_id, sizeof (AtmT_Node_Id));
	ptse_tlv_ptr->orig_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
	op_prg_mem_copy (tlv_ptr->orig_node_pg_id, ptse_tlv_ptr->orig_node_pg_id, sizeof (AtmT_Peer_Group_Id));
	ptse_tlv_ptr->ptse_type = tlv_ptr->ptse_type;
	ptse_tlv_ptr->ptse_identifier = tlv_ptr->ptse_identifier;
	ptse_tlv_ptr->ptse_seq_num = tlv_ptr->ptse_seq_num + 1;
	ptse_tlv_ptr->ptse_rem_lifetime = mod_mem_ptr->ptse_refresh_interval * mod_mem_ptr->ptse_lifetime_factor;
	
	/* Check the type of IG that we need to build	*/
	switch (ptse_tlv_ptr->ptse_type)
		{
		case (PnniC_Nodal_IG):
			{
			/* Build a Nodal IG	*/
			nodal_ptr = (PnniT_Nodal_IG*) op_prg_pmo_alloc (pnnit_nodal_ig_pmh);
			nodal_ptr->mem_count = 1;
			nodal_ptr->orig_node_atm_addr = tlv_ptr->orig_node_id->atm_address;
			nodal_ptr->leader_priority = ptc_mem_ptr->leader_priority;
			nodal_ptr->leader = ptc_mem_ptr->leader;
			nodal_ptr->restricted_transit = ptc_mem_ptr->restricted_transit;
			nodal_ptr->nodal_rep = ptc_mem_ptr->nodal_rep;
			nodal_ptr->restricted_branching = ptc_mem_ptr->restricted_branching;
			nodal_ptr->non_transit_pgle = ptc_mem_ptr->non_transit_pgle;
			
			if (ptc_mem_ptr->preferred_pgl_node_id != OPC_NIL)
				{
				nodal_ptr->preferred_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->preferred_pgl_node_id, nodal_ptr->preferred_pgl_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				nodal_ptr->preferred_pgl_node_id = OPC_NIL;
				}
			
			if (ptc_mem_ptr->higher_level_info != OPC_NIL)
				{
				nodal_ptr->higher_level_info = (PnniT_Higher_Level_Info*) op_prg_pmo_alloc (pnnit_higher_level_info_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info, nodal_ptr->higher_level_info, sizeof (PnniT_Higher_Level_Info));
				nodal_ptr->higher_level_info->parent_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_node_id, nodal_ptr->higher_level_info->parent_node_id, sizeof (AtmT_Node_Id));
				nodal_ptr->higher_level_info->parent_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_node_pg_id, nodal_ptr->higher_level_info->parent_node_pg_id, sizeof (AtmT_Peer_Group_Id));
				if (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id != OPC_NIL)
					{
					nodal_ptr->higher_level_info->parent_pg_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
					op_prg_mem_copy (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id, nodal_ptr->higher_level_info->parent_pg_pgl_node_id, sizeof (AtmT_Node_Id));
					}
				else
					{
					nodal_ptr->higher_level_info->parent_pg_pgl_node_id = OPC_NIL;
					}
				}
			else
				{
				nodal_ptr->higher_level_info = OPC_NIL;
				}
			
			ptse_tlv_ptr->value_ptr = (void*) nodal_ptr;
			
			break;
			}
			
		case (PnniC_Nodal_State_IG):
			{
			/* Build a Nodal State IG	*/
			nodal_state_ptr = (PnniT_Nodal_State_IG*) op_prg_pmo_alloc (pnnit_nodal_state_ig_pmh);
			nodal_state_ptr->mem_count = 1;
			nodal_state_ptr->outgoing_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
			nodal_state_ptr->vp_capability_flag = OPC_TRUE;
			ptse_tlv_ptr->value_ptr = (void*) nodal_state_ptr;
			
			break;
			}	
			
		case (PnniC_IRA_IG):
			{
			if (tlv_ptr->value_ptr != OPC_NIL)
				{
				old_ira_ptr = (PnniT_IRA_IG*) tlv_ptr->value_ptr;
			
				/* Build a internal reachable address IG	*/
				ira_ptr = (PnniT_IRA_IG*) op_prg_pmo_alloc (pnnit_ira_ig_pmh);
				ira_ptr->mem_count = 1;
				ira_ptr->vp_capability_flag = OPC_TRUE;
				ira_ptr->port_id = old_ira_ptr->port_id;
				ira_ptr->scope = mod_mem_ptr->advertisement_scope;
			
				if (old_ira_ptr->port_id != OPC_INT_UNDEF)
					{
					/* This is an IRA PTSE for an end-station	*/
					ira_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, old_ira_ptr->port_id);
					ira_ptr->summarized_pg_id = OPC_NIL;
					ira_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
					num_stn = op_prg_list_size (mod_mem_ptr->end_stn_info_lptr);
					for (count = 0; count < num_stn; count++)
						{
						end_stn_info_ptr = (PnniT_End_Stn_Info*) op_prg_list_access (mod_mem_ptr->end_stn_info_lptr, count);
						if (old_ira_ptr->port_id == end_stn_info_ptr->port_id)
							{
							op_prg_mem_copy (end_stn_info_ptr->end_stn_node_id, ira_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
							ira_ptr->incoming_raig_lptr = pnni_support_raig_list_build (end_stn_info_ptr->end_stn_atm_state_ptr, 0);
							}
						}
					}	
				else
					{
					if (old_ira_ptr->outgoing_raig_lptr != OPC_NIL)
						{
						/* This is an IRA PTSE for summarized at the higher levels	*/
						ira_ptr->outgoing_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
						ira_ptr->incoming_raig_lptr = pnni_support_lgn_node_raig_list_build (mod_mem_ptr);
						ira_ptr->end_stn_node_id = OPC_NIL;
						ira_ptr->summarized_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
						op_prg_mem_copy (old_ira_ptr->summarized_pg_id, ira_ptr->summarized_pg_id, sizeof (AtmT_Peer_Group_Id));
						}
					else
						{
						/* This is an IRA PTSE for an NNI node at the lowest level	*/
						ira_ptr->outgoing_raig_lptr = OPC_NIL;
						ira_ptr->incoming_raig_lptr = OPC_NIL;
						ira_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
						op_prg_mem_copy (old_ira_ptr->end_stn_node_id, ira_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
						ira_ptr->summarized_pg_id = OPC_NIL;
						}
					}
						
				ptse_tlv_ptr->value_ptr = (void*) ira_ptr;
				}
			else 
				{
				ptse_tlv_ptr->value_ptr = OPC_NIL;
				}
			
			break;
			}
			
		case (PnniC_ERA_IG):
			{
			old_era_ptr = (PnniT_ERA_IG*) tlv_ptr->value_ptr;
			
			/* Build a exterior reachable address IG	*/
			era_ptr = (PnniT_ERA_IG*) op_prg_pmo_alloc (pnnit_era_ig_pmh);
			era_ptr->mem_count = 1;
			era_ptr->vp_capability_flag = OPC_TRUE;
			era_ptr->port_id = old_era_ptr->port_id;
			era_ptr->scope = mod_mem_ptr->advertisement_scope;
			era_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (old_era_ptr->outgoing_raig_lptr);
			era_ptr->incoming_raig_lptr = pnni_support_raig_list_copy (old_era_ptr->incoming_raig_lptr);
			era_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
			op_prg_mem_copy (old_era_ptr->end_stn_node_id, era_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
			
			ptse_tlv_ptr->value_ptr = (void*) era_ptr;
			
			break;
			}
			
		case (PnniC_Horz_Link_IG):
			{
			if (tlv_ptr->value_ptr != OPC_NIL)
				{
				old_horz_link_ptr = (PnniT_Horz_Link_IG*) tlv_ptr->value_ptr;
				
				/* Build a horizontal link IG	*/
				horz_link_ptr = (PnniT_Horz_Link_IG*) op_prg_pmo_alloc (pnnit_horz_link_ig_pmh);
				horz_link_ptr->mem_count = 1;
				horz_link_ptr->vp_capability_flag = OPC_TRUE;
				horz_link_ptr->remote_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				
				if (old_horz_link_ptr->remote_node_id != OPC_NIL)
					{
					op_prg_mem_copy (old_horz_link_ptr->remote_node_id, horz_link_ptr->remote_node_id, sizeof (AtmT_Node_Id));
					}
				else
					{
					horz_link_ptr->remote_node_id = OPC_NIL;
					}
			
				horz_link_ptr->remote_port_id = old_horz_link_ptr->remote_port_id;
				horz_link_ptr->local_port_id = old_horz_link_ptr->local_port_id;
				horz_link_ptr->aggregation_token = old_horz_link_ptr->aggregation_token;
				if (ptc_mem_ptr->nodal_rep == OPC_FALSE)
					{
					horz_link_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, old_horz_link_ptr->local_port_id);
					}
				else
					{
					horz_link_ptr->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr, 
										old_horz_link_ptr->aggregation_token, old_horz_link_ptr->remote_node_id, OPC_FALSE);
					}			

				ptse_tlv_ptr->value_ptr = (void*) horz_link_ptr;
				}
			else
				{
				ptse_tlv_ptr->value_ptr = OPC_NIL;
				}
				
			break;
			}
		
		case (PnniC_Uplink_IG):
			{
			if (tlv_ptr->value_ptr != OPC_NIL)
				{
				old_uplink_ptr = (PnniT_Uplink_IG*) tlv_ptr->value_ptr;
				
				/* Build an Uplink IG	*/
				uplink_ptr = (PnniT_Uplink_IG*) op_prg_pmo_alloc (pnnit_uplink_ig_pmh);
				uplink_ptr->mem_count = 1;
				uplink_ptr->vp_capability_flag = OPC_TRUE;
				
				if (old_uplink_ptr->common_pg_id != OPC_NIL)
					{
					uplink_ptr->remote_upnode_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
					op_prg_mem_copy (old_uplink_ptr->remote_upnode_id, uplink_ptr->remote_upnode_id, sizeof (AtmT_Node_Id));
					}
				else
					{
					uplink_ptr->remote_upnode_id = OPC_NIL;
					}
			
				if (old_uplink_ptr->common_pg_id != OPC_NIL)
					{
					uplink_ptr->common_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
					op_prg_mem_copy (old_uplink_ptr->common_pg_id, uplink_ptr->common_pg_id, sizeof (AtmT_Peer_Group_Id));
					}
				else
					{
					uplink_ptr->common_pg_id = OPC_NIL;
					}
				
				uplink_ptr->local_port_id = old_uplink_ptr->local_port_id;
				uplink_ptr->aggregation_token = old_uplink_ptr->aggregation_token;
			
				if (ptc_mem_ptr->nodal_rep == OPC_FALSE)
					{
					uplink_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (mod_mem_ptr->atm_state_ptr, old_uplink_ptr->local_port_id);
					}
				else
					{
					uplink_ptr->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr, 
										old_uplink_ptr->aggregation_token, old_uplink_ptr->remote_upnode_id, OPC_FALSE);
					}
			
				if (old_uplink_ptr->uplink_info_attribute != OPC_NIL)
					{
					uplink_ptr->uplink_info_attribute = (PnniT_Uplink_Attribute*) op_prg_pmo_alloc (pnnit_uplink_attribute_pmh);
					uplink_ptr->uplink_info_attribute->sequence_num = old_uplink_ptr->uplink_info_attribute->sequence_num;
					if (ptc_mem_ptr->nodal_rep == OPC_FALSE)
						{
						uplink_ptr->uplink_info_attribute->outgoing_raig_lptr = pnni_support_raig_list_copy (old_uplink_ptr->uplink_info_attribute->outgoing_raig_lptr);
						}
					else
						{
						uplink_ptr->uplink_info_attribute->outgoing_raig_lptr = pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr, 
											old_uplink_ptr->aggregation_token, old_uplink_ptr->remote_upnode_id, OPC_TRUE);
						}
					}
				else
					{
					uplink_ptr->uplink_info_attribute = OPC_NIL;
					}
				
				ptse_tlv_ptr->value_ptr = (void*) uplink_ptr;
				}
			else
				{
				ptse_tlv_ptr->value_ptr = OPC_NIL;
				}
				
			break;
			}
			default:
				break;
		}
	
	FRET (ptse_tlv_ptr);
	}


List*
pnni_support_raig_list_build (AtmT_ATM_State* atm_state_ptr, int port_id)
	{
	Boolean					raig_done = OPC_FALSE;
	AtmT_Port_Desc*			pdesc_ptr = OPC_NIL;
	List*					raig_lptr = OPC_NIL;
	AtmT_VP_Desc*			vp_ptr = OPC_NIL;
	int						count;
	AtmT_QoS_Level*			qos_level_ptr = OPC_NIL;
	int						num_raig;
	double					max_avail_cell_rate;
	int						queue_num;
	int						size, i;
	AtmT_QoS_Level*			next_qos_level_ptr = OPC_NIL;
	AtmT_QoS_Level*			max_qos_level_ptr = OPC_NIL;
	PnniT_RA_IG*			raig_ptr = OPC_NIL;

	/** This function builds the resource availablity list containing	**/
	/** the list of RAIG's for each service category supported on the	**/
	/** ATM switch. 													**/
	FIN (pnni_support_raig_list_build (atm_state_ptr, port_id));
	
	/* Create the list to store the list of RAIG's	*/
	raig_lptr = op_prg_list_create ();
	
	/* Obtain pointers to the port and VP data structures. 	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_id];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
	
	/* Get the number of queues	*/
	for (count = 0; count < AMSC_QUEUE_COUNT; count++)
		{
		/* For all queues belonging to the same service category, the 	*/
		/* queue with the maximum available bandwidth is choosen to		*/
		/* fill in the resource availability parameters					*/
		qos_level_ptr = vp_ptr->qos_level_aptr [count];
		
		/* Check if there is a buffer for this category	*/
		if (qos_level_ptr == OPC_NIL)
			continue;
		
		num_raig = op_prg_list_size (raig_lptr);
		raig_done = OPC_FALSE;
		
		/* Check if this service category has already been visited	*/
		for (i = 0; i < num_raig; i++)
			{
			raig_ptr = (PnniT_RA_IG*) op_prg_list_access (raig_lptr, i);
			if (qos_level_ptr->qos_class == raig_ptr->service_category)
				{
				raig_done = OPC_TRUE;
				break;
				}
			}
		
		if (raig_done == OPC_FALSE)
			{
			/* The service category has not been visited.	*/
			if (qos_level_ptr->qos_class == AMSC_QOS_CLASS_CBR)
				{
				/* Based on the type of bandwidth allocation	*/
				/* scheme, the available BW is calculated		*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					max_avail_cell_rate = qos_level_ptr->max_avail_bw;
				else
					max_avail_cell_rate = *(qos_level_ptr->shared_bw_ptr);
				}
			else
				{
				/* Based on the type of bandwidth allocation	*/
				/* scheme, the available BW is calculated		*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					max_avail_cell_rate = qos_level_ptr->min_guaran_avail_bw;
				else
					max_avail_cell_rate = *(qos_level_ptr->shared_bw_ptr);
				}
			
			queue_num = count;
		
			/* Find the queue with the maximum available bandwidth for this	*/
			/* service category.											*/
			for (size = count + 1; size < AMSC_QUEUE_COUNT; size++)
				{
				next_qos_level_ptr = vp_ptr->qos_level_aptr [size];
				
				/* Check if there is a buffer for this category	*/
				if (next_qos_level_ptr == OPC_NIL)
					continue;
				
				if (qos_level_ptr->qos_class == next_qos_level_ptr->qos_class)
					{
					if (next_qos_level_ptr->qos_class == AMSC_QOS_CLASS_CBR)
						{
						/* Based on the type of bandwidth allocation for each	*/
						/* queue, the queue with the maximum available 			*/
						/* bandwidth for the particular category is determined	*/
						if (next_qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
							{
							if (next_qos_level_ptr->max_avail_bw > max_avail_cell_rate)
								{
								/* This queue has a greater available bandwidth	*/
								/* than all the previous queues visited with 	*/
								/* this service category. Store the queue ID	*/
								queue_num = size;
								}
							}
						else
							{
							if ((*(next_qos_level_ptr->shared_bw_ptr)) > max_avail_cell_rate)
								{
								/* This queue has a greater available bandwidth	*/
								/* than all the previous queues visited with 	*/
								/* this service category. Store the queue ID	*/
								queue_num = size;
								}
							}
						}
					else
						{
						/* Based on the type of bandwidth allocation for each	*/
						/* queue, the queue with the maximum available 			*/
						/* bandwidth for the particular category is determined	*/
						if (next_qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
							{
							if (next_qos_level_ptr->min_guaran_avail_bw > max_avail_cell_rate)
								{
								/* This queue has a greater available bandwidth	*/
								/* than all the previous queues visited with 	*/
								/* this service category. Store the queue ID 	*/
								queue_num = size;
								}
							}
						else
							{
							if ((*(next_qos_level_ptr->shared_bw_ptr)) > max_avail_cell_rate)
								{
								/* This queue has a greater available bandwidth	*/
								/* than all the previous queues visited with 	*/
								/* this service category. Store the queue ID	*/
								queue_num = size;
								}
							}
						}
					}
				}
			
			/* Access the queue with the maximum available bandwidth in		*/
			/* this service category.										*/
			max_qos_level_ptr = vp_ptr->qos_level_aptr [queue_num];
			
			/* Create the resource availability IG and set the fields of 	*/
			/* this IG using the parameters of this queue.					*/
			raig_ptr = (PnniT_RA_IG*) op_prg_pmo_alloc (pnnit_raig1_pmh);
			raig_ptr->service_category = max_qos_level_ptr->qos_class;
			raig_ptr->admin_wt = pdesc_ptr->admin_weight_array [max_qos_level_ptr->qos_class];
			if (max_qos_level_ptr->qos_class == AMSC_QOS_CLASS_CBR)
				{
				/* Based on the type of bandwidth allocation scheme, set	*/
				/* the bandwidth parameters of the queue					*/
				if (max_qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					raig_ptr->max_cell_rate = max_qos_level_ptr->max_alloc_bw;
					raig_ptr->avail_cell_rate = max_qos_level_ptr->max_avail_bw * max_qos_level_ptr->oversub_factor;
					}
				else
					{
					raig_ptr->max_cell_rate = max_qos_level_ptr->max_alloc_bw;
					raig_ptr->avail_cell_rate = (*(max_qos_level_ptr->shared_bw_ptr)) * max_qos_level_ptr->oversub_factor;
					}
				}
			else
				{
				/* Based on the type of bandwidth allocation scheme, set	*/
				/* the bandwidth parameters of the queue					*/
				if (max_qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					raig_ptr->max_cell_rate = max_qos_level_ptr->max_avail_bw;
					raig_ptr->avail_cell_rate = max_qos_level_ptr->min_guaran_avail_bw * max_qos_level_ptr->oversub_factor;
					}
				else
					{
					raig_ptr->max_cell_rate = max_qos_level_ptr->max_avail_bw;
					raig_ptr->avail_cell_rate = (*(max_qos_level_ptr->shared_bw_ptr)) * max_qos_level_ptr->oversub_factor;
					}
				}
			
			raig_ptr->cell_transfer_delay = max_qos_level_ptr->qos_parms_ptr->out_maxCTD;
			raig_ptr->cell_delay_variation = max_qos_level_ptr->qos_parms_ptr->out_ppCDV;
			raig_ptr->clp_0 = max_qos_level_ptr->qos_parms_ptr->out_CLR;
			raig_ptr->clp_01 = max_qos_level_ptr->qos_parms_ptr->out_CLR;
			
			/* Insert the RA IG into the list.	*/
			op_prg_list_insert (raig_lptr, raig_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	FRET (raig_lptr);
	}
	

List*
pnni_support_lgn_node_raig_list_build (PnniT_Module_Mem* mod_mem_ptr)
	{
	List*					raig_lptr = OPC_NIL;
	int						count;
	PnniT_RA_IG*			raig_ptr = OPC_NIL;
	PnniT_RA_IG*			cmplx_node_parms_ptr = OPC_NIL;
	
	/** This function builds the resource availablity list containing	**/
	/** the list of RAIG's for each service category for LGN complex 	**/
	/** nodes. The list of service categories is that supported on the	**/
	/** node that is elected LEADER at that level.						**/
	FIN (pnni_support_lgn_node_raig_list_build (<args>));
	
	raig_lptr = op_prg_list_create ();
		
	for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
		{
		cmplx_node_parms_ptr = mod_mem_ptr->cmplx_node_raig_ptr [count];
		
		/* Create the resource availability IG and set the fields of 	*/
		/* this IG using the parameters of this queue.					*/
		raig_ptr = (PnniT_RA_IG*) op_prg_pmo_alloc (pnnit_raig2_pmh);
		raig_ptr->service_category = cmplx_node_parms_ptr->service_category;
		raig_ptr->admin_wt = cmplx_node_parms_ptr->admin_wt;
		raig_ptr->max_cell_rate = cmplx_node_parms_ptr->max_cell_rate;
		raig_ptr->avail_cell_rate = cmplx_node_parms_ptr->avail_cell_rate;
		raig_ptr->cell_transfer_delay = cmplx_node_parms_ptr->cell_transfer_delay;
		raig_ptr->cell_delay_variation = cmplx_node_parms_ptr->cell_delay_variation;
		raig_ptr->clp_0 = cmplx_node_parms_ptr->clp_0;
		raig_ptr->clp_01 = cmplx_node_parms_ptr->clp_01;
			
		/* Insert the RA IG into the list.	*/
		op_prg_list_insert (raig_lptr, raig_ptr, OPC_LISTPOS_TAIL);
		}
		
	FRET (raig_lptr);
	}
			
		
List*
pnni_support_lgn_link_raig_list_build (PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr, int agg_token, AtmT_Node_Id* remote_node_id, Boolean build_ulia)
	{
	List*				uplink_lptr = OPC_NIL;
	List*				temp_lptr = OPC_NIL;
	List*				raig_lptr = OPC_NIL;
	int					size, count, qos_count;
	PnniT_PTSE_TLV*		uplink_ptse_ptr = OPC_NIL;
	PnniT_Uplink_IG*	uplink_ig_ptr = OPC_NIL;
	PnniT_RA_IG*		raig_ptr = OPC_NIL;
	
	/** This function builds the RAIG list for LGN	**/
	/** horizontal links and induced uplinks.		**/
	FIN (pnni_support_lgn_link_raig_list_build (mod_mem_ptr, ptc_mem_ptr, agg_token, remote_node_id, build_ulia));
	
	/* Get the list of Uplink PTSE's for the lower level peer group	*/
	uplink_lptr = pnni_tdb_ptse_list_from_type (mod_mem_ptr->tdb_ptr, ptc_mem_ptr->lower_level_pg_id, PnniC_Uplink_IG);
	
	/* Create a list to hold the Uplinks that have the same		*/
	/* aggregation token and remote node ID.					*/
	temp_lptr = op_prg_list_create ();
	
	size = op_prg_list_size (uplink_lptr);
	for (count = 0; count < size; count++)
		{
		uplink_ptse_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (uplink_lptr, count);
		
		/* Consider the PTSE only if it is not about to be deleted	*/
		if (pnni_tdb_ptse_flag_get (mod_mem_ptr->tdb_ptr, uplink_ptse_ptr) == OPC_FALSE)
			{
			uplink_ig_ptr = (PnniT_Uplink_IG*) uplink_ptse_ptr->value_ptr;
		
			/* Check if the Uplink has the same aggregation token	*/
			/* and is to the same remote upnode.					*/
			if ((uplink_ig_ptr->aggregation_token == agg_token) &&
				((atm_node_id_equality_check (uplink_ig_ptr->remote_upnode_id, remote_node_id)) == OPC_TRUE))
				{
				op_prg_list_insert (temp_lptr, uplink_ptse_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}
	
	/* Number of uplinks to be aggregated	*/
	size = op_prg_list_size (temp_lptr);
	
	if (size == 1)
		{
		/* There is only one Uplink for this LGN horz Link	*/
		/* Use the same RAIG parameters as the Uplink.		*/
		uplink_ptse_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (temp_lptr, OPC_LISTPOS_TAIL);
		uplink_ig_ptr = (PnniT_Uplink_IG*) uplink_ptse_ptr->value_ptr;
		
		if (build_ulia == OPC_FALSE)
			{
			raig_lptr = pnni_support_raig_list_copy (uplink_ig_ptr->outgoing_raig_lptr);
			}
		else
			{
			raig_lptr = pnni_support_raig_list_copy (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
			}
		}
	else
		{
		/* Create a RAIG List	*/
		raig_lptr = op_prg_list_create ();
		
		for (qos_count = 0; qos_count < AMSC_QOS_CLASS_COUNT; qos_count++)
			{
			for (count = 0; count < size; count++)
				{
				/* Determine the best RAIG parameters for the each category	*/
				raig_ptr = pnni_support_best_raig_parms_determine (temp_lptr, qos_class_array [qos_count], build_ulia);
				
				if (raig_ptr != OPC_NIL)
					{
					op_prg_list_insert (raig_lptr, raig_ptr, OPC_LISTPOS_TAIL);
					}
				}
			}
		}
		
	op_prg_mem_free (temp_lptr);
	op_prg_mem_free (uplink_lptr);
	
	FRET (raig_lptr);
	}
	
	
PnniT_RA_IG*
pnni_support_best_raig_parms_determine (List* raig_lptr, int qos_class, Boolean build_ulia)
	{
	int					size, count, num;
	int					raig_size;
	PnniT_PTSE_TLV*		uplink_ptse_ptr = OPC_NIL;
	PnniT_Uplink_IG*	uplink_ig_ptr = OPC_NIL;
	PnniT_RA_IG*		raig_ptr = OPC_NIL;
	PnniT_RA_IG*		preferred_raig_ptr = OPC_NIL;
	PnniT_RA_IG*		best_raig_ptr = OPC_NIL;
	
	/** This function determines the best queue with the	**/
	/** maximum available cell rate for a particular		**/
	/** service category and builds a RAIG.					**/
	FIN (pnni_support_best_raig_parms_determine (raig_lptr, qos_class, build_ulia));
	
	size = op_prg_list_size (raig_lptr);
	
	/* There is more than one Uplink that can be 	*/
	/* aggregated to this LGN horizontal Link.		*/
	/* Choose the Uplink with the best parameters	*/
	for (count = 0; count < size; count++)
		{
		uplink_ptse_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (raig_lptr, count);
		uplink_ig_ptr = (PnniT_Uplink_IG*) uplink_ptse_ptr->value_ptr;
		
		if (build_ulia == OPC_FALSE)
			{
			raig_size = op_prg_list_size (uplink_ig_ptr->outgoing_raig_lptr);
			}
		else
			{
			raig_size = op_prg_list_size (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
			}
		
		for (num = 0; num < raig_size; num++)
			{
			if (build_ulia == OPC_FALSE)
				{
				raig_ptr = (PnniT_RA_IG*) op_prg_list_access (uplink_ig_ptr->outgoing_raig_lptr, num);
				}
			else
				{
				raig_ptr = (PnniT_RA_IG*) op_prg_list_access (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr, num);
				}
			
			if (raig_ptr->service_category == qos_class)
				{
				if (preferred_raig_ptr == OPC_NIL)
					{
					preferred_raig_ptr = raig_ptr;
					}
				else
					{
					/* Choose the queue for the specified service cateogry	*/
					/* that has the maximum available cell rate.			*/
					if (raig_ptr->avail_cell_rate > preferred_raig_ptr->avail_cell_rate)
						{
						preferred_raig_ptr = raig_ptr;
						}
					}
				}
			}
		}
	
	if (preferred_raig_ptr != OPC_NIL)
		{
		/* Make a copy of the queue RAIG parameters with the max avail BW	*/
		best_raig_ptr = (PnniT_RA_IG*) op_prg_pmo_alloc (pnnit_raig3_pmh);
		op_prg_mem_copy (preferred_raig_ptr, best_raig_ptr, sizeof (PnniT_RA_IG));
		
		FRET (best_raig_ptr);
		}
	
	/* No queue found with the specified service category	*/
	FRET (OPC_NIL);
	}
	
	
		

PnniT_PTSE_TLV*
pnni_support_ptse_copy_destroy (PnniT_PTSE_TLV* ptse_tlv_ptr, Boolean copy, int* tlv_field_size, Boolean dec_life)
	{
	PnniT_PTSE_TLV*			tlv_ptr = OPC_NIL;
	int						tlv_size = 0;
	PnniT_Nodal_IG*			nodal_ig_ptr = OPC_NIL;
	PnniT_Nodal_State_IG*	nodal_state_ptr = OPC_NIL;
	int						raig_size;
	int						in_raig_size;
	int						out_raig_size;
	PnniT_IRA_IG*			ira_ig_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ig_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ig_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ig_ptr = OPC_NIL;
	
	/** This function make a copy or deallocates a TLV	**/
	/** based on the type of the TLV and the boolean	**/
	/** variable passed in. A OPC_TRUE make a copy of	**/
	/** the TLV whereas a OPC_FALSE deallocates it.		**/
	FIN (pnni_support_ptse_copy_destroy (ptse_tlv_ptr, copy, tlv_field_size, dec_life));
	
	if (copy == OPC_TRUE)
		{
		tlv_ptr = (PnniT_PTSE_TLV*) op_prg_pmo_alloc (pnnit_ptse_tlv_pmh);
		op_prg_mem_copy (ptse_tlv_ptr, tlv_ptr, sizeof (PnniT_PTSE_TLV));
		tlv_ptr->orig_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
		tlv_ptr->orig_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
		op_prg_mem_copy (ptse_tlv_ptr->orig_node_id, tlv_ptr->orig_node_id, sizeof (AtmT_Node_Id));
		op_prg_mem_copy (ptse_tlv_ptr->orig_node_pg_id, tlv_ptr->orig_node_pg_id, sizeof (AtmT_Peer_Group_Id));
		tlv_size += PTSE_HEADER_SIZE;
		if ((dec_life == OPC_TRUE) && (tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
			{
			tlv_ptr->ptse_rem_lifetime -= 1;
			}
		}
	
	switch (ptse_tlv_ptr->ptse_type)
		{
		case (PnniC_Nodal_IG):
			{
			/* This is a nodal IG	*/
			nodal_ig_ptr = (PnniT_Nodal_IG*) ptse_tlv_ptr->value_ptr;
			
			if (nodal_ig_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					nodal_ig_ptr->mem_count++;
					tlv_size += NODAL_IG_SIZE;
					if (nodal_ig_ptr->higher_level_info != OPC_NIL)
						{
						tlv_size += HIGHER_LEVEL_INFO_SIZE;
						}
					}
				else
					{
					/* Deallocate this IG	*/
					nodal_ig_ptr->mem_count--;
					
					if (nodal_ig_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				if (copy == OPC_TRUE)
					{
					tlv_ptr->value_ptr = OPC_NIL;
					}
				}
			
			break;
			}
		case (PnniC_Nodal_State_IG):
			{
			/* This is a nodal state IG	*/
			nodal_state_ptr = (PnniT_Nodal_State_IG*) ptse_tlv_ptr->value_ptr;
			
			if (nodal_state_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG.	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					nodal_state_ptr->mem_count++;
					raig_size = op_prg_list_size (nodal_state_ptr->outgoing_raig_lptr);
					tlv_size += NODAL_STATE_IG_SIZE;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
					}
				else
					{
					/* Deallocate this IG	*/
					nodal_state_ptr->mem_count--;
					
					if (nodal_state_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				if (copy == OPC_TRUE)
					{
					tlv_ptr->value_ptr = OPC_NIL;
					}
				}
			
			break;
			}
		case (PnniC_IRA_IG):
			{
			/* This is the internal reachable address IG	*/
			ira_ig_ptr = (PnniT_IRA_IG*) ptse_tlv_ptr->value_ptr;
			
			if (ira_ig_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					ira_ig_ptr->mem_count++;
					if (ira_ig_ptr->incoming_raig_lptr != OPC_NIL)
						{
						in_raig_size = op_prg_list_size (ira_ig_ptr->incoming_raig_lptr);
						}
					else
						{
						in_raig_size = 0;
						}
					
					if (ira_ig_ptr->outgoing_raig_lptr != OPC_NIL)
						{
						out_raig_size = op_prg_list_size (ira_ig_ptr->outgoing_raig_lptr);
						}
					else
						{
						out_raig_size = 0;
						}
					
					tlv_size += IRA_IG_SIZE;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * in_raig_size;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
					}
				else
					{
					/* Deallocate this IG	*/
					ira_ig_ptr->mem_count--;
					
					if (ira_ig_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				if (copy == OPC_TRUE)
					{
					tlv_ptr->value_ptr = OPC_NIL;
					}
				}
			
			break;
			}
		case (PnniC_ERA_IG):
			{
			/* This is the exterior reachable address IG	*/
			era_ig_ptr = (PnniT_ERA_IG*) ptse_tlv_ptr->value_ptr;
			
			if (era_ig_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					era_ig_ptr->mem_count++;
					if (era_ig_ptr->incoming_raig_lptr != OPC_NIL)
						{
						in_raig_size = op_prg_list_size (era_ig_ptr->incoming_raig_lptr);
						}
					else
						{
						in_raig_size = 0;
						}
					
					if (era_ig_ptr->outgoing_raig_lptr != OPC_NIL)
						{
						out_raig_size = op_prg_list_size (era_ig_ptr->outgoing_raig_lptr);
						}
					else
						{
						out_raig_size = 0;
						}
					
					tlv_size += ERA_IG_SIZE;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * in_raig_size;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
					}
				else
					{
					/* Deallocate this IG	*/
					era_ig_ptr->mem_count--;
				
					if (era_ig_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				tlv_ptr->value_ptr = OPC_NIL;
				}
			
			break;
			}
		case (PnniC_Horz_Link_IG):
			{
			/* This is the horizontal link IG	*/
			horz_link_ig_ptr = (PnniT_Horz_Link_IG*) ptse_tlv_ptr->value_ptr;
			
			if (horz_link_ig_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					horz_link_ig_ptr->mem_count++;
					raig_size = op_prg_list_size (horz_link_ig_ptr->outgoing_raig_lptr);
					tlv_size += HORZ_LINK_IG_SIZE;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
					}
				else
					{
					/* Deallocate this IG	*/
					horz_link_ig_ptr->mem_count--;
					
					if (horz_link_ig_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				if (copy == OPC_TRUE)
					{
					tlv_ptr->value_ptr = OPC_NIL;
					}
				}
			
			break;
			}
		case (PnniC_Uplink_IG):
			{
			/* This is an uplink IG	*/
			uplink_ig_ptr = (PnniT_Uplink_IG*) ptse_tlv_ptr->value_ptr;
			
			if (uplink_ig_ptr != OPC_NIL)
				{
				if (copy == OPC_TRUE)
					{
					/* Make a copy of this IG	*/
					tlv_ptr->value_ptr = ptse_tlv_ptr->value_ptr;
					uplink_ig_ptr->mem_count++;
					raig_size = op_prg_list_size (uplink_ig_ptr->outgoing_raig_lptr);
					tlv_size += UPLINK_IG_SIZE;
					tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
					if (uplink_ig_ptr->uplink_info_attribute != OPC_NIL)
						{
						out_raig_size = op_prg_list_size (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
						tlv_size += UPLINK_ATTRIBUTE_SIZE;
						tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
						}
					}
				else
					{
					/* Deallocate this IG	*/
					uplink_ig_ptr->mem_count--;
				
					if (uplink_ig_ptr->mem_count == 0)
						{
						pnni_support_ptse_destroy (ptse_tlv_ptr);
						}
					}
				}
			else
				{
				if (copy == OPC_TRUE)
					{
					tlv_ptr->value_ptr = OPC_NIL;
					}
				}
			
			break;
			}
		default:
			break;

		}
	
	if (copy == OPC_TRUE)
		{
		/* Set the TLV field size	*/
		*tlv_field_size = tlv_size;
		
		FRET (tlv_ptr);
		}
	else
		{
		op_prg_mem_free (ptse_tlv_ptr->orig_node_id);
		op_prg_mem_free (ptse_tlv_ptr->orig_node_pg_id);
		op_prg_mem_free (ptse_tlv_ptr);
		
		/* Set the pointer to NIL	*/
		ptse_tlv_ptr = OPC_NIL;
		
		FRET (OPC_NIL);
		}
	}


PnniT_PTSE_TLV*
pnni_support_ptse_copy (PnniT_PTSE_TLV* ptse_tlv_ptr, int* tlv_field_size)
	{
	PnniT_PTSE_TLV*			tlv_ptr = OPC_NIL;
	int						tlv_size = 0;
	PnniT_Nodal_IG*			nodal_ig_ptr = OPC_NIL;
	PnniT_Nodal_IG*			new_nodal_ig_ptr = OPC_NIL;
	PnniT_Nodal_State_IG*	nodal_state_ptr = OPC_NIL;
	PnniT_Nodal_State_IG*	new_nodal_state_ptr = OPC_NIL;
	int						raig_size;
	int						in_raig_size;
	int						out_raig_size;
	PnniT_IRA_IG*			ira_ig_ptr = OPC_NIL;
	PnniT_IRA_IG*			new_ira_ig_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ig_ptr = OPC_NIL;
	PnniT_ERA_IG*			new_era_ig_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		new_horz_link_ig_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ig_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ig_ptr = OPC_NIL;
	PnniT_Uplink_IG*		new_uplink_ig_ptr = OPC_NIL;
	
	/** This function make a copy or deallocates a TLV	**/
	/** based on the type of the TLV and the boolean	**/
	/** variable passed in. A OPC_TRUE make a copy of	**/
	/** the TLV whereas a OPC_FALSE deallocates it.		**/
	FIN (pnni_support_ptse_copy (ptse_tlv_ptr, tlv_size));
	
	tlv_ptr = (PnniT_PTSE_TLV*) op_prg_pmo_alloc (pnnit_ptse_tlv_pmh);
	op_prg_mem_copy (ptse_tlv_ptr, tlv_ptr, sizeof (PnniT_PTSE_TLV));
	tlv_ptr->orig_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
	tlv_ptr->orig_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
	op_prg_mem_copy (ptse_tlv_ptr->orig_node_id, tlv_ptr->orig_node_id, sizeof (AtmT_Node_Id));
	op_prg_mem_copy (ptse_tlv_ptr->orig_node_pg_id, tlv_ptr->orig_node_pg_id, sizeof (AtmT_Peer_Group_Id));
	tlv_size += PTSE_HEADER_SIZE;
	
	switch (ptse_tlv_ptr->ptse_type)
		{
		case (PnniC_Nodal_IG):
			{
			/* This is a nodal IG	*/
			nodal_ig_ptr = (PnniT_Nodal_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Make a copy of this IG	*/
			new_nodal_ig_ptr = (PnniT_Nodal_IG*) op_prg_pmo_alloc (pnnit_nodal_ig_pmh);
			op_prg_mem_copy (nodal_ig_ptr, new_nodal_ig_ptr, sizeof (PnniT_Nodal_IG));
			
			if (nodal_ig_ptr->preferred_pgl_node_id != OPC_NIL)
				{
				new_nodal_ig_ptr->preferred_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (nodal_ig_ptr->preferred_pgl_node_id, new_nodal_ig_ptr->preferred_pgl_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				new_nodal_ig_ptr->preferred_pgl_node_id = OPC_NIL;
				}
			
			if (nodal_ig_ptr->higher_level_info != OPC_NIL)
				{
				new_nodal_ig_ptr->higher_level_info = (PnniT_Higher_Level_Info*) op_prg_pmo_alloc (pnnit_higher_level_info_pmh);
				op_prg_mem_copy (nodal_ig_ptr->higher_level_info, new_nodal_ig_ptr->higher_level_info, sizeof (PnniT_Higher_Level_Info));
				new_nodal_ig_ptr->higher_level_info->parent_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (nodal_ig_ptr->higher_level_info->parent_node_id, new_nodal_ig_ptr->higher_level_info->parent_node_id, sizeof (AtmT_Node_Id));
				new_nodal_ig_ptr->higher_level_info->parent_node_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (nodal_ig_ptr->higher_level_info->parent_node_pg_id, new_nodal_ig_ptr->higher_level_info->parent_node_pg_id, sizeof (AtmT_Peer_Group_Id));
				if (nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id != OPC_NIL)
					{
					new_nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
					op_prg_mem_copy (nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id, new_nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id, sizeof (AtmT_Node_Id));
					}
				else
					{
					new_nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id = OPC_NIL;
					}
				}
			else
				{
				new_nodal_ig_ptr->higher_level_info = OPC_NIL;
				}
			
			tlv_ptr->value_ptr = (void*) new_nodal_ig_ptr;
			tlv_size += NODAL_IG_SIZE;
			
			if (nodal_ig_ptr->higher_level_info != OPC_NIL)
				{
				tlv_size += HIGHER_LEVEL_INFO_SIZE;
				}
			
			break;
			}
		case (PnniC_Nodal_State_IG):
			{
			/* This is a nodal state IG	*/
			nodal_state_ptr = (PnniT_Nodal_State_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Make a copy of this IG.	*/
			new_nodal_state_ptr = (PnniT_Nodal_State_IG*) op_prg_pmo_alloc (pnnit_nodal_state_ig_pmh);
			new_nodal_state_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (nodal_state_ptr->outgoing_raig_lptr);
			op_prg_mem_copy (nodal_state_ptr, new_nodal_state_ptr, sizeof (PnniT_Nodal_State_IG*));
			tlv_ptr->value_ptr = (void*) new_nodal_state_ptr;
			raig_size = op_prg_list_size (nodal_state_ptr->outgoing_raig_lptr);
			tlv_size += NODAL_STATE_IG_SIZE;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
			
			break;
			}
		case (PnniC_IRA_IG):
			{
			/* This is the internal reachable address IG	*/
			ira_ig_ptr = (PnniT_IRA_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Make a copy of this IG	*/
			new_ira_ig_ptr = (PnniT_IRA_IG*) op_prg_pmo_alloc (pnnit_ira_ig_pmh);
			op_prg_mem_copy (ira_ig_ptr, new_ira_ig_ptr, sizeof (PnniT_IRA_IG));
			
			if (ira_ig_ptr->outgoing_raig_lptr != OPC_NIL)
				{
				new_ira_ig_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (ira_ig_ptr->outgoing_raig_lptr);
				}
			else
				{
				new_ira_ig_ptr->outgoing_raig_lptr = OPC_NIL;
				}
			
			if (ira_ig_ptr->incoming_raig_lptr != OPC_NIL)
				{
				new_ira_ig_ptr->incoming_raig_lptr = pnni_support_raig_list_copy (ira_ig_ptr->incoming_raig_lptr);
				}
			else
				{
				new_ira_ig_ptr->incoming_raig_lptr = OPC_NIL;
				}
			
			tlv_ptr->value_ptr = (void*) new_ira_ig_ptr;
			in_raig_size = op_prg_list_size (ira_ig_ptr->incoming_raig_lptr);
			out_raig_size = op_prg_list_size (ira_ig_ptr->outgoing_raig_lptr);
			tlv_size += IRA_IG_SIZE;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * in_raig_size;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
			
			break;
			}
		case (PnniC_ERA_IG):
			{
			/* This is the exterior reachable address IG	*/
			era_ig_ptr = (PnniT_ERA_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Make a copy of this IG	*/
			new_era_ig_ptr = (PnniT_ERA_IG*) op_prg_pmo_alloc (pnnit_era_ig_pmh);
			op_prg_mem_copy (era_ig_ptr, new_era_ig_ptr, sizeof (PnniT_ERA_IG));
			new_era_ig_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (era_ig_ptr->outgoing_raig_lptr);
			new_era_ig_ptr->incoming_raig_lptr = pnni_support_raig_list_copy (era_ig_ptr->incoming_raig_lptr);
			new_era_ig_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
			op_prg_mem_copy (era_ig_ptr->end_stn_node_id, new_era_ig_ptr->end_stn_node_id, sizeof (AtmT_Node_Id));
			tlv_ptr->value_ptr = (void*) new_era_ig_ptr;
			in_raig_size = op_prg_list_size (era_ig_ptr->incoming_raig_lptr);
			out_raig_size = op_prg_list_size (era_ig_ptr->outgoing_raig_lptr);
			tlv_size += ERA_IG_SIZE;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * in_raig_size;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
			
			break;
			}
		case (PnniC_Horz_Link_IG):
			{
			/* This is the horizontal link IG	*/
			horz_link_ig_ptr = (PnniT_Horz_Link_IG*) ptse_tlv_ptr->value_ptr;
			new_horz_link_ig_ptr = (PnniT_Horz_Link_IG*) op_prg_pmo_alloc (pnnit_horz_link_ig_pmh);
			op_prg_mem_copy (horz_link_ig_ptr, new_horz_link_ig_ptr, sizeof (PnniT_Horz_Link_IG));
			
			/* Make a copy of this IG	*/
			if (horz_link_ig_ptr->remote_node_id != OPC_NIL)
				{
				new_horz_link_ig_ptr->remote_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (horz_link_ig_ptr->remote_node_id, new_horz_link_ig_ptr->remote_node_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				new_horz_link_ig_ptr->remote_node_id = OPC_NIL;
				}
			
			
			new_horz_link_ig_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (horz_link_ig_ptr->outgoing_raig_lptr);
			tlv_ptr->value_ptr = (void*) new_horz_link_ig_ptr;
			raig_size = op_prg_list_size (horz_link_ig_ptr->outgoing_raig_lptr);
			tlv_size += HORZ_LINK_IG_SIZE;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
			
			break;
			}
		case (PnniC_Uplink_IG):
			{
			/* This is an uplink IG	*/
			uplink_ig_ptr = (PnniT_Uplink_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Make a copy of this IG	*/
			new_uplink_ig_ptr = (PnniT_Uplink_IG*) op_prg_pmo_alloc (pnnit_uplink_ig_pmh);
			op_prg_mem_copy (uplink_ig_ptr, new_uplink_ig_ptr, sizeof (PnniT_Uplink_IG));
			
			if (uplink_ig_ptr->remote_upnode_id != OPC_NIL)
				{
				new_uplink_ig_ptr->remote_upnode_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
				op_prg_mem_copy (uplink_ig_ptr->remote_upnode_id, new_uplink_ig_ptr->remote_upnode_id, sizeof (AtmT_Node_Id));
				}
			else
				{
				new_uplink_ig_ptr->remote_upnode_id = OPC_NIL;
				}
			
			if (uplink_ig_ptr->common_pg_id != OPC_NIL)
				{
				new_uplink_ig_ptr->common_pg_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
				op_prg_mem_copy (uplink_ig_ptr->common_pg_id, new_uplink_ig_ptr->common_pg_id, sizeof (AtmT_Peer_Group_Id));
				}
			else
				{
				new_uplink_ig_ptr->common_pg_id = OPC_NIL;
				}
			
			if (uplink_ig_ptr->uplink_info_attribute != OPC_NIL)
				{
				new_uplink_ig_ptr->uplink_info_attribute = (PnniT_Uplink_Attribute*) op_prg_pmo_alloc (pnnit_uplink_attribute_pmh);
				op_prg_mem_copy (uplink_ig_ptr->uplink_info_attribute, new_uplink_ig_ptr->uplink_info_attribute, sizeof (PnniT_Uplink_Attribute));
				new_uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr = pnni_support_raig_list_copy (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
				new_uplink_ig_ptr->outgoing_raig_lptr = pnni_support_raig_list_copy (uplink_ig_ptr->outgoing_raig_lptr);
				}
			else
				{
				new_uplink_ig_ptr->uplink_info_attribute = OPC_NIL;
				}
			
			tlv_ptr->value_ptr = (void*) new_uplink_ig_ptr;
			raig_size = op_prg_list_size (uplink_ig_ptr->outgoing_raig_lptr);
			tlv_size += UPLINK_IG_SIZE;
			tlv_size += RESOURCE_AVAIL_IG_SIZE * raig_size;
			if (uplink_ig_ptr->uplink_info_attribute != OPC_NIL)
				{
				out_raig_size = op_prg_list_size (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
				tlv_size += UPLINK_ATTRIBUTE_SIZE;
				tlv_size += RESOURCE_AVAIL_IG_SIZE * out_raig_size;
				}
			
			break;
			}
		default:
			break;
		}
	
	/* Set the TLV field size	*/
	*tlv_field_size = tlv_size;
		
	FRET (tlv_ptr);
	}


void
pnni_support_ptse_destroy (PnniT_PTSE_TLV* ptse_tlv_ptr)
	{
	PnniT_Nodal_IG*			nodal_ig_ptr = OPC_NIL;
	PnniT_Nodal_State_IG*	nodal_state_ptr = OPC_NIL;
	PnniT_IRA_IG*			ira_ig_ptr = OPC_NIL;
	PnniT_ERA_IG*			era_ig_ptr = OPC_NIL;
	PnniT_Horz_Link_IG*		horz_link_ig_ptr = OPC_NIL;
	PnniT_Uplink_IG*		uplink_ig_ptr = OPC_NIL;
	
	/** This function deallocates a TLV.				**/
	FIN (pnni_support_ptse_destroy (ptse_tlv_ptr));
	
	switch (ptse_tlv_ptr->ptse_type)
		{
		case (PnniC_Nodal_IG):
			{
			/* This is a nodal IG	*/
			nodal_ig_ptr = (PnniT_Nodal_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Deallocate this IG	*/
			if (nodal_ig_ptr->preferred_pgl_node_id  != OPC_NIL)
				{
				op_prg_mem_free (nodal_ig_ptr->preferred_pgl_node_id);
				}
			
			if (nodal_ig_ptr->higher_level_info != OPC_NIL)
				{
				op_prg_mem_free (nodal_ig_ptr->higher_level_info->parent_node_id);
				op_prg_mem_free (nodal_ig_ptr->higher_level_info->parent_node_pg_id);
				
				if (nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id != OPC_NIL)
					{
					op_prg_mem_free (nodal_ig_ptr->higher_level_info->parent_pg_pgl_node_id);
					}
				
				op_prg_mem_free (nodal_ig_ptr->higher_level_info);
				}
			
			
				
			op_prg_mem_free (nodal_ig_ptr);
			
			break;
			}
		case (PnniC_Nodal_State_IG):
			{
			/* This is a nodal state IG	*/
			nodal_state_ptr = (PnniT_Nodal_State_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Deallocate this IG	*/
			pnni_support_raig_list_destroy (nodal_state_ptr->outgoing_raig_lptr);
			op_prg_mem_free (nodal_state_ptr);
			
			break;
			}
		case (PnniC_IRA_IG):
			{
			/* This is the internal reachable address IG	*/
			ira_ig_ptr = (PnniT_IRA_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Deallocate this IG	*/
			if (ira_ig_ptr->outgoing_raig_lptr != OPC_NIL)
				{
				pnni_support_raig_list_destroy (ira_ig_ptr->outgoing_raig_lptr);
				}
			
			if (ira_ig_ptr->incoming_raig_lptr != OPC_NIL)
				{
				pnni_support_raig_list_destroy (ira_ig_ptr->incoming_raig_lptr);
				}
			
			op_prg_mem_free (ira_ig_ptr);
			
			break;
			}
		case (PnniC_ERA_IG):
			{
			/* This is the exterior reachable address IG	*/
			era_ig_ptr = (PnniT_ERA_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Deallocate this IG	*/
			pnni_support_raig_list_destroy (era_ig_ptr->outgoing_raig_lptr);
			pnni_support_raig_list_destroy (era_ig_ptr->incoming_raig_lptr);
			op_prg_mem_free (era_ig_ptr->end_stn_node_id);
			op_prg_mem_free (era_ig_ptr);
			
			break;
			}
		case (PnniC_Horz_Link_IG):
			{
			/* This is the horizontal link IG	*/
			horz_link_ig_ptr = (PnniT_Horz_Link_IG*) ptse_tlv_ptr->value_ptr;
			
			/* Deallocate this IG	*/
			pnni_support_raig_list_destroy (horz_link_ig_ptr->outgoing_raig_lptr);
			
			if (horz_link_ig_ptr->remote_node_id != OPC_NIL)
				{
				op_prg_mem_free (horz_link_ig_ptr->remote_node_id);
				}
			
			op_prg_mem_free (horz_link_ig_ptr);
			
			break;
			}
		case (PnniC_Uplink_IG):
			{
			/* This is an uplink IG	*/
			uplink_ig_ptr = (PnniT_Uplink_IG*) ptse_tlv_ptr->value_ptr;
		
			/* Deallocate this IG	*/
			pnni_support_raig_list_destroy (uplink_ig_ptr->outgoing_raig_lptr);
			pnni_support_raig_list_destroy (uplink_ig_ptr->uplink_info_attribute->outgoing_raig_lptr);
			
			if (uplink_ig_ptr->uplink_info_attribute != OPC_NIL)
				{
				op_prg_mem_free (uplink_ig_ptr->uplink_info_attribute);
				}
			
			if (uplink_ig_ptr->common_pg_id != OPC_NIL)
				{
				op_prg_mem_free (uplink_ig_ptr->common_pg_id);
				}
			
			if (uplink_ig_ptr->remote_upnode_id != OPC_NIL)
				{
				op_prg_mem_free (uplink_ig_ptr->remote_upnode_id);
				}
			
			op_prg_mem_free (uplink_ig_ptr);
			
			break;
			}
		default:
			break;
		}
	
	FOUT;
	}


List*
pnni_support_raig_list_copy (List* old_raig_lptr)
	{
	List*			raig_lptr = OPC_NIL;
	int				raig_size;
	int				count;
	PnniT_RA_IG*	raig_ptr = OPC_NIL;
	PnniT_RA_IG*	old_raig_ptr = OPC_NIL;
	
	/** This function makes a copy of the resource	**/
	/** availability information group list.		**/
	FIN (pnni_support_raig_list_copy (old_raig_lptr));
	
	raig_lptr = op_prg_list_create ();
	raig_size = op_prg_list_size (old_raig_lptr);
	for (count = 0; count < raig_size; count++)
		{
		old_raig_ptr = (PnniT_RA_IG*) op_prg_list_access (old_raig_lptr, count);
		raig_ptr = (PnniT_RA_IG*) op_prg_pmo_alloc (pnnit_raig4_pmh);
		op_prg_mem_copy (old_raig_ptr, raig_ptr, sizeof (PnniT_RA_IG));
		op_prg_list_insert (raig_lptr, raig_ptr, OPC_LISTPOS_TAIL);
		}
	
	FRET (raig_lptr);
	}


void
pnni_support_raig_list_destroy (List* raig_lptr)
	{
	int				raig_size;
	int				count = 0;
	PnniT_RA_IG*	raig_ptr = OPC_NIL;
	
	/** This function destroys the resource availability	**/
	/** information group list.								**/
	FIN (pnni_support_raig_list_destroy (raig_lptr));
	
	raig_size = op_prg_list_size (raig_lptr);
	for (count = 0; count < raig_size; count++)
		{
		raig_ptr = (PnniT_RA_IG*) op_prg_list_remove (raig_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (raig_ptr);
		}
	
	op_prg_list_free (raig_lptr);
	op_prg_mem_free (raig_lptr);
	
	FOUT;
	}


PnniT_Argument_Mem*
pnni_support_arg_mem_create (void)
	{
	PnniT_Argument_Mem*		arg_mem_ptr = OPC_NIL;

	/** This function allocates memory for the	**/
	/** argument memory and initializes the 	**/
	/** variables in the structure.				**/
	FIN (pnni_support_arg_mem_create (void));

	arg_mem_ptr = (PnniT_Argument_Mem*) op_prg_pmo_alloc (pnnit_argument_mem_pmh);
	arg_mem_ptr->remote_node_id = OPC_NIL;
	arg_mem_ptr->common_pg_id = OPC_NIL;
	arg_mem_ptr->end_stn_info_ptr = OPC_NIL;
	arg_mem_ptr->incoming_pkptr = OPC_NIL;
	arg_mem_ptr->atm_connection_handle = OPC_NIL;
	arg_mem_ptr->ptse_tlv_ptr = OPC_NIL;
	arg_mem_ptr->uplink_attr_ptr = OPC_NIL;
	arg_mem_ptr->agg_token = OPC_INT_UNDEF;
	arg_mem_ptr->hlink_entry_ptr = OPC_NIL;
	arg_mem_ptr->hlink_info_lptr = OPC_NIL;
	arg_mem_ptr->lower_level_flood = OPC_FALSE;
	arg_mem_ptr->nbr_fsm_full = OPC_FALSE;
	arg_mem_ptr->lgnhello_state_change = OPC_FALSE;
	arg_mem_ptr->delete_conn_flag = OPC_FALSE;

	FRET (arg_mem_ptr);
	}


void
pnni_support_arg_mem_destroy (PnniT_Argument_Mem* arg_mem_ptr)
	{
	int size;
	
	/** This function destroys the argument memory	**/
	FIN (pnni_support_arg_mem_destroy (arg_mem_ptr));

	if (arg_mem_ptr->remote_node_id != OPC_NIL)
		{
		op_prg_mem_free (arg_mem_ptr->remote_node_id);
		}

	if (arg_mem_ptr->common_pg_id != OPC_NIL)
		{
		op_prg_mem_free (arg_mem_ptr->common_pg_id);
		}

	if (arg_mem_ptr->incoming_pkptr != OPC_NIL)
		{
		op_pk_destroy (arg_mem_ptr->incoming_pkptr);
		}

	if (arg_mem_ptr->ptse_tlv_ptr != OPC_NIL)
		{
		pnni_support_ptse_copy_destroy (arg_mem_ptr->ptse_tlv_ptr, OPC_FALSE, &size, OPC_FALSE);
		}

	if (arg_mem_ptr->uplink_attr_ptr != OPC_NIL)
		{
		if (arg_mem_ptr->uplink_attr_ptr->outgoing_raig_lptr != OPC_NIL)
			{
			pnni_support_raig_list_destroy (arg_mem_ptr->uplink_attr_ptr->outgoing_raig_lptr);
			}
		
		op_prg_mem_free (arg_mem_ptr->uplink_attr_ptr);
		}
	
	if (arg_mem_ptr->hlink_entry_ptr != OPC_NIL)
		{
		op_prg_mem_free (arg_mem_ptr->hlink_entry_ptr);
		}
	
	if (arg_mem_ptr->hlink_info_lptr != OPC_NIL)
		{
		op_prg_list_free (arg_mem_ptr->hlink_info_lptr);
		op_prg_mem_free (arg_mem_ptr->hlink_info_lptr);
		}
	
	op_prg_mem_free (arg_mem_ptr);
	
	/* Set the pointer to NIL	*/
	arg_mem_ptr = OPC_NIL;

	FOUT;
	}


PnniT_Ptc_Mem*
pnni_support_ptc_mem_create (void)
	{
	PnniT_Ptc_Mem*		ptc_mem_ptr;

	/** This function allocates memory for the		**/
	/** Parent-to-Child memory and initializes the 	**/
	/** variables in the structure.					**/
	FIN (pnni_support_ptc_mem_create ());

	ptc_mem_ptr = (PnniT_Ptc_Mem*) op_prg_pmo_alloc (pnnit_ptc_mem_pmh);

	ptc_mem_ptr->own_node_id = OPC_NIL;
	ptc_mem_ptr->own_pg_id = OPC_NIL;
	ptc_mem_ptr->lower_level_pg_id = OPC_NIL;
	ptc_mem_ptr->remote_node_id = OPC_NIL;
	ptc_mem_ptr->preferred_pgl_node_id = OPC_NIL;
	ptc_mem_ptr->higher_level_info = OPC_NIL;
	ptc_mem_ptr->nhl_ptr = OPC_NIL;

	ptc_mem_ptr->nbr_fsm_state = PnniC_Undef_State;
	ptc_mem_ptr->nbr_fsm_lptr = OPC_NIL;
	ptc_mem_ptr->leader_priority = OPC_INT_UNDEF;

	ptc_mem_ptr->leader = OPC_FALSE;
	ptc_mem_ptr->restricted_transit = OPC_FALSE;
	ptc_mem_ptr->restricted_branching = OPC_FALSE;
	ptc_mem_ptr->non_transit_pgle = OPC_FALSE;
	ptc_mem_ptr->nodal_rep = OPC_FALSE;

	FRET (ptc_mem_ptr);
	}


void
pnni_support_ptc_mem_destroy (PnniT_Ptc_Mem* ptc_mem_ptr)
	{
	/** This function frees the parent-to-child mempry	**/
	FIN (pnni_support_ptc_mem_destroy (ptc_mem_ptr));

	if (ptc_mem_ptr->own_node_id != OPC_NIL)
		{
		op_prg_mem_free (ptc_mem_ptr->own_node_id);
		}

	if (ptc_mem_ptr->own_pg_id != OPC_NIL)
		{
		op_prg_mem_free (ptc_mem_ptr->own_pg_id);
		}
	
	if (ptc_mem_ptr->remote_node_id != OPC_NIL)
		{
		op_prg_mem_free (ptc_mem_ptr->remote_node_id);
		}
	
	if (ptc_mem_ptr->lower_level_pg_id != OPC_NIL)
		{
		op_prg_mem_free (ptc_mem_ptr->lower_level_pg_id);
		}

	if (ptc_mem_ptr->preferred_pgl_node_id != OPC_NIL)
		{
		op_prg_mem_free (ptc_mem_ptr->preferred_pgl_node_id);
		}
	
	if (ptc_mem_ptr->higher_level_info != OPC_NIL)
		{
		if (ptc_mem_ptr->higher_level_info->parent_node_id != OPC_NIL)
			{
			op_prg_mem_free (ptc_mem_ptr->higher_level_info->parent_node_id);
			}
		
		if (ptc_mem_ptr->higher_level_info->parent_node_pg_id != OPC_NIL)
			{
			op_prg_mem_free (ptc_mem_ptr->higher_level_info->parent_node_pg_id);
			}
		
		if (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id != OPC_NIL)
			{
			op_prg_mem_free (ptc_mem_ptr->higher_level_info->parent_pg_pgl_node_id);
			}
		
		op_prg_mem_free (ptc_mem_ptr->higher_level_info);
		}

	if (ptc_mem_ptr->nhl_ptr != OPC_NIL)
		{
		/* ###KRAO: Do we need to destroy this? Is this set here anymore?	*/
		/* pnni_support_nhl_destroy (ptc_mem_ptr->nhl_ptr); */
		}

	op_prg_mem_free (ptc_mem_ptr);

	FOUT;
	}


PnniT_TDB_PTSE*
pnni_support_tdb_ptse_alloc (void)
	{
	PnniT_TDB_PTSE* 	tdb_ptse_ptr = OPC_NIL;
	
	/** This function allocates memory for the	**/
	/** TDB entry of a PTSE.					**/
	FIN (pnni_support_tdb_ptse_alloc (void));
	
	tdb_ptse_ptr = (PnniT_TDB_PTSE*) op_prg_pmo_alloc (pnnit_tdb_ptse_pmh);
	tdb_ptse_ptr->ptse_prl_count = 0;
	tdb_ptse_ptr->ptse_pdal_count = 0;
	tdb_ptse_ptr->delete_ptse = OPC_FALSE;
	tdb_ptse_ptr->ptse_tlv_ptr = OPC_NIL;
	
	FRET (tdb_ptse_ptr);
	}


void
pnni_support_ptse_timers_set (PnniT_PTSE_TLV* tlv_ptr, PnniT_Module_Mem* mod_mem_ptr, Prohandle invoke_phandle)
	{
	PnniT_TDB_PTSE* 		tdb_ptse_ptr			 = OPC_NIL;	
	PnniT_Process_PTSE*		pro_ptse_ptr;
	PnniT_Process_PTSE*		expiry_pro_ptse_ptr	;
	PnniT_Process_PTSE*		refresh_pro_ptse_ptr;
	int						tlv_size;
	
	/** This function sets the timers associated	**/
	/** with a PTSE.								**/
	FIN (pnni_support_ptse_timers_set (tlv_ptr, mod_mem_ptr, invoke_phandle));
	
	tdb_ptse_ptr = pnni_tdb_entry_get (mod_mem_ptr->tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	
	/* Create the memory to store the PTSE and the 	*/
	/* process to be invoked.						*/
	pro_ptse_ptr = (PnniT_Process_PTSE*) op_prg_pmo_alloc (pnnit_process_ptse_pmh);
	pro_ptse_ptr->pro_phandle = invoke_phandle;
	pro_ptse_ptr->ptse_tlv_ptr = tdb_ptse_ptr->ptse_tlv_ptr;
	
	tdb_ptse_ptr->process_refresh_ptr = pro_ptse_ptr;
	
	/* Copy the TLV used in the refresh and expiry event states.	*/
	/* This will eliminate dependencies between the events.			*/
	expiry_pro_ptse_ptr = (PnniT_Process_PTSE*) op_prg_pmo_alloc (pnnit_process_ptse_pmh);
	refresh_pro_ptse_ptr = (PnniT_Process_PTSE*) op_prg_pmo_alloc (pnnit_process_ptse_pmh);
	expiry_pro_ptse_ptr->pro_phandle = invoke_phandle;
	refresh_pro_ptse_ptr->pro_phandle = invoke_phandle;
	expiry_pro_ptse_ptr->ptse_tlv_ptr = pnni_support_ptse_copy_destroy (tdb_ptse_ptr->ptse_tlv_ptr, OPC_TRUE, &tlv_size, OPC_FALSE);
	refresh_pro_ptse_ptr->ptse_tlv_ptr = pnni_support_ptse_copy_destroy (tdb_ptse_ptr->ptse_tlv_ptr, OPC_TRUE, &tlv_size, OPC_FALSE);
	
	tdb_ptse_ptr->ptse_refresh_handle = pnni_support_refresh_handle_set (mod_mem_ptr->ptse_refresh_interval, refresh_pro_ptse_ptr);
	tdb_ptse_ptr->ptse_expiry_handle = pnni_support_expiry_handle_set (tdb_ptse_ptr->ptse_tlv_ptr->ptse_rem_lifetime, expiry_pro_ptse_ptr);
	tdb_ptse_ptr->refresh_ev_state_ptr = (void *) refresh_pro_ptse_ptr;
	tdb_ptse_ptr->expiry_ev_state_ptr = (void *) expiry_pro_ptse_ptr;
	
	FOUT;
	}


Evhandle
pnni_support_refresh_handle_set (double ptse_refresh_interval, PnniT_Process_PTSE* pro_ptse_ptr)
	{
	Evhandle	event;
	
	/** This function sets the PTSE Refresh Handle	**/
	FIN (pnni_support_refresh_handle_set (ptse_refresh_interval, pro_ptse_ptr));
	
	event = op_intrpt_schedule_call (op_sim_time () + ptse_refresh_interval, PNNIC_REFRESH_PTSE,
											pnni_support_ptse_reoriginate, pro_ptse_ptr);
	FRET (event);
	}


Evhandle
pnni_support_expiry_handle_set (double ptse_rem_lifetime, PnniT_Process_PTSE* pro_ptse_ptr)
	{
	Evhandle	event;
	
	/** This function sets the PTSE Expiry Handle	**/
	FIN (pnni_support_expiry_handle_set (ptse_rem_lifetime, pro_ptse_ptr));

	event = op_intrpt_schedule_call (op_sim_time () + ptse_rem_lifetime, PNNIC_EXPIRED_PTSE,
											pnni_support_ptse_delete, pro_ptse_ptr);
	FRET (event);
	}


void
pnni_support_ptse_reoriginate (void* pro_ptr, int PRG_ARG_UNUSED(code))
	{
	PnniT_Process_PTSE*		pro_ptse_ptr;
	PnniT_Argument_Mem*		arg_mem_ptr = OPC_NIL;
	int						tlv_size;
	
	/** This function reoriginates a PTSE	**/
	FIN (pnni_support_ptse_reoriginate (pro_ptse_ptr, code));
	
	pro_ptse_ptr = (PnniT_Process_PTSE*) pro_ptr;
	
	arg_mem_ptr = pnni_support_arg_mem_create ();
	arg_mem_ptr->signal = PnniC_PTSE_Reoriginate;
	arg_mem_ptr->ptse_tlv_ptr = pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_TRUE, &tlv_size, OPC_FALSE);
	op_pro_invoke (pro_ptse_ptr->pro_phandle, arg_mem_ptr);

	/* Argmem is destroyed by the invoked process.	*/
	
	/* Destroy input state.	*/
	pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
	op_prg_mem_free (pro_ptse_ptr);	
	
	FOUT;
	}


void
pnni_support_ptse_delete (void* pro_ptr, int PRG_ARG_UNUSED(code))
	{
	PnniT_Process_PTSE*		pro_ptse_ptr;
	PnniT_Argument_Mem*		arg_mem_ptr = OPC_NIL;
	int						tlv_size;
	
	FIN (pnni_support_ptse_delete (pro_ptse_ptr, code));
	
	pro_ptse_ptr = (PnniT_Process_PTSE*) pro_ptr;
	
	arg_mem_ptr = pnni_support_arg_mem_create ();
	arg_mem_ptr->signal = PnniC_PTSE_Delete;
	arg_mem_ptr->ptse_tlv_ptr = pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_TRUE, &tlv_size, OPC_FALSE);
	op_pro_invoke (pro_ptse_ptr->pro_phandle, arg_mem_ptr);
		
	/* Argmem is destroyed by the invoked process.	*/
	
	/* Destroy input state.	*/
	pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
	op_prg_mem_free (pro_ptse_ptr);
	
	FOUT;
	}

	
void
pnni_support_ptse_timers_cancel (PnniT_TDB_PTSE* tdb_ptse_ptr)
	{
	/** This function cancels the timers	**/
	/** associated with a PTSE.				**/
	PnniT_Process_PTSE* 	pro_ptse_ptr;
	int						tlv_size;
	
	FIN (pnni_support_ptse_timers_cancel (tdb_ptse_ptr));
	
	if (op_ev_valid (tdb_ptse_ptr->ptse_refresh_handle) && op_ev_pending (tdb_ptse_ptr->ptse_refresh_handle))
		{
		op_ev_cancel (tdb_ptse_ptr->ptse_refresh_handle);	
		pro_ptse_ptr = (PnniT_Process_PTSE *) tdb_ptse_ptr->refresh_ev_state_ptr;		
		pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
		op_prg_mem_free (pro_ptse_ptr);
		tdb_ptse_ptr->refresh_ev_state_ptr = OPC_NIL;	
		}
	
	if (op_ev_valid (tdb_ptse_ptr->ptse_expiry_handle) && op_ev_pending (tdb_ptse_ptr->ptse_expiry_handle))
		{
		op_ev_cancel (tdb_ptse_ptr->ptse_expiry_handle);
		pro_ptse_ptr = (PnniT_Process_PTSE *) tdb_ptse_ptr->expiry_ev_state_ptr;
		pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
		op_prg_mem_free (pro_ptse_ptr);
		tdb_ptse_ptr->expiry_ev_state_ptr = OPC_NIL;
		}	

	FOUT;
	}


void
pnni_support_invoke_all_low_level_nbr (PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr, PnniT_Argument_Mem* arg_mem_ptr)
	{
	int						own_level_id;
	int						level_id;
	int						count, num, size;
	char					temp_str [128];
	List*					nbr_pro_lptr = OPC_NIL;
	PnniT_Nbr_Process*		nbr_pro_ptr = OPC_NIL;
	
	/** This function invokes all the lower level neighbor FSM's	**/
	/** at all the lower levels that this node is represented in.	**/
	FIN (pnni_support_invoke_all_low_level_nbr (mod_mem_ptr, ptc_mem_ptr, arg_mem_ptr));
	
	atm_peer_group_id_param_get (ptc_mem_ptr->own_pg_id, AtmC_Level_Id, &own_level_id);
	
	for (count = 0; count < mod_mem_ptr->level_count; count++)
		{
		atm_peer_group_id_param_get (mod_mem_ptr->peer_group_id_ptr_array [count], AtmC_Level_Id, &level_id);
		if (level_id > own_level_id)
			{
			sprintf (temp_str, "%d", level_id);
			nbr_pro_lptr = (List*) prg_string_hash_table_item_get (mod_mem_ptr->nbr_fsm_pro_table, temp_str);
			
			if (nbr_pro_lptr != OPC_NIL)
				{
				size = op_prg_list_size (nbr_pro_lptr);
				for (num = 0; num < size; num++)
					{
					nbr_pro_ptr = (PnniT_Nbr_Process*) op_prg_list_access (nbr_pro_lptr, num);
					op_pro_invoke (nbr_pro_ptr->nbr_prohandle, arg_mem_ptr);
					}
				}
			}
		else
			{
			break;
			}
		}
	
	FOUT;
	}


int
pnni_support_actual_port_get (AtmT_ATM_State* atm_state_ptr, int internal_port_id)
	{
	int			count;
	
	/** This function gets the actual port ID given the	**/
	/** internal ATM port ID.							**/
	FIN (pnni_support_actual_port_get (atm_state_ptr, internal_port_id));
	
	for (count = 0; count < atm_state_ptr->in_stream_map.stream_count; count++)
		{
		if (atm_state_ptr->in_stream_map.port_array [count] == internal_port_id)
			{
			FRET (count);
			}
		}
	
	FRET (OPC_INT_UNDEF);
	}
	
	
	

const char*
pnni_hello_fsm_state_str_get (PnniC_Hello_State hello_state)
	{
	/* This must be in the same order as the PnniC_Hello_State enum in hello_fsm.h */
	static const char*	hello_state_arr [] =
		{
		"Init State",
		"Link Down State",
		"Attempt State",
		"1Way-Inside State",
		"2Way-Inside State",
		"1Way-Outside State",
		"2Way-Outside State",
		"Common Outside State"
		};

	/* Translate the given enumeration value into a string	*/
	/* The result must be copied by the caller right away	*/
	FIN (pnni_hello_fsm_state_str_get (hello_state));

	FRET (hello_state_arr [hello_state]);
	}

const char*
pnni_nbr_fsm_state_str_get (PnniC_Nbr_State nbr_state)
	{
	static const char*	nbr_state_arr [] =
		{
		"Undefined State",
		"NPDown State",
		"Negotiating State",
		"Exchanging State",
		"Loading State",
		"Full State"
		};

	/* Translate the given enumeration value into a string	*/
	/* The result must be copied by the caller right away	*/
	FIN (pnni_nbr_fsm_state_str_get (nbr_state));

	FRET (nbr_state_arr [nbr_state]);
	}

const char*
pnni_pgle_fsm_state_str_get (PnniC_PGLE_State pgle_state)
	{
	static const char*	pgle_state_arr [] =
		{
		"Undefined State",
		"Starting State",
		"Awaiting State",
		"Awaiting Full State",
		"Initial Delay State",
		"Calculating State",
		"Awaiting Unanimity State",
		"Oper PGL State",
		"Hung Election State",
		"Oper Not PGL State",
		"Await Re-election State"
		};
	
	/** Translate the given enumeration value into a string	**/
	FIN (pnni_pgle_fsm_state_str_get (pgle_state));
	
	FRET (pgle_state_arr [pgle_state]);
	}

const char*
pnni_support_ptse_type_get (PnniC_PTSE_Type ptse_type)
	{
	static const char*	pnni_ptse_types_arr [] =
		{
		"Undefined IG",
		"Nodal IG",
		"Nodal State IG",
		"Internal Reachable Address IG",
		"External Reachable Address IG",
		"Horizontal Link IG",
		"Uplink IG"
		};
	
	/** Translate the given enumeration value into a string	**/
	FIN (pnni_support_ptse_type_get (ptse_type));
	
	FRET (pnni_ptse_types_arr [ptse_type]);
	}


int
pnni_support_intcmp_ascending (const void* num1, const void* num2)
	{
	int*	number1;
	int*	number2;
	int		result;

	/** Compare two integers.  If they are equal return 0,	**/
	/**	if number1 is smaller return -1, and if number1		**/
	/**	is greater return +1.  (like strcmp)				**/
	FIN (pnni_support_intcmp (number1, number2));

	number1 = (int*) num1;
	number2 = (int*) num2;
	
	if (*number1 == *number2)
		result = 0;
	else if (*number1 > *number2)
		result = -1;
	else
		result = 1;

	FRET (result);
	}


AtmT_Node_Id*
pnni_support_node_id_alloc (AtmT_Node_Id* node_id)
	{
	AtmT_Node_Id*		new_node_id;

	/** Allocate the memory for an ATM Node ID, and copy in	**/
	/** the values from the given node id. 					**/
	FIN (pnni_support_node_id_alloc (node_id));

	new_node_id = (AtmT_Node_Id*) op_prg_pmo_alloc (atmt_node_id_pmh);
	op_prg_mem_copy (node_id, new_node_id, sizeof (AtmT_Node_Id));

	FRET (new_node_id);
	}


AtmT_Peer_Group_Id*
pnni_support_peer_group_id_alloc (AtmT_Peer_Group_Id* peer_group_id)
	{
	AtmT_Peer_Group_Id*		new_peer_group_id;

	/** Allocate the memory for an ATM Peer Group ID, and copy	**/
	/** in the values from the given peer group id. 			**/
	FIN (pnni_support_peer_group_id_alloc (peer_group_id));

	new_peer_group_id = (AtmT_Peer_Group_Id*) op_prg_pmo_alloc (atmt_peer_group_id_pmh);
	op_prg_mem_copy (peer_group_id, new_peer_group_id, sizeof (AtmT_Peer_Group_Id));

	FRET (new_peer_group_id);
	}

int
pnni_support_ptse_id_comp (const void* first_ptr, const void* second_ptr)
	{
	PnniT_PTSE_TLV*			first_ptse_ptr;
	PnniT_PTSE_TLV*			second_ptse_ptr;
	
	/** Compare the two given PTSEs for IDs.  If the first PTSE has a		**/
	/**	higher ID return 1, if the first has a smaller ID return -1, and 	**/
	/**	if the IDs of the first and second PTSE are equal, return 0.		**/
	/** The PTSEs must be from the same originating node.					**/
	FIN (pnni_support_ptse_id_comp (first_ptse_ptr, second_ptse_ptr));

	first_ptse_ptr = (PnniT_PTSE_TLV*) first_ptr;
	second_ptse_ptr = (PnniT_PTSE_TLV*) second_ptr;
	
	if (first_ptse_ptr->ptse_identifier > second_ptse_ptr->ptse_identifier)
		{
		FRET (1);
		}
	else if (first_ptse_ptr->ptse_identifier < second_ptse_ptr->ptse_identifier)
		{
		FRET (-1);
		}
	else
		{
		/* If one is not greater than the other, they must be equal. */
		FRET (0);
		}
	}


/****************************************************/
/* FUNCTIONS TO INITIALIZE AND UPDATE STATISTICS	*/
/****************************************************/
void
pnni_support_global_stat_handles_init (PnniT_Module_Mem* mod_mem_ptr)
	{
	char			node_name [OMSC_HNAME_MAX_LEN];

	/** Register and annotate global PNNI traffic sent and received statistics	*/
	FIN (pnni_support_global_stat_handles_init ());

	/* Obtain the name of this node with underscores instead of dots */
	oms_tan_hname_get (op_topo_parent(op_id_self()), node_name);
	oms_tan_dotted_hname_to_underscores (node_name);
	
	/* Register and rename stathandles */
	mod_mem_ptr->traf_sent_bps_global_shandle = op_stat_reg ("PNNI.Traffic Sent (bits/sec)", 
			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	
	mod_mem_ptr->traf_sent_pktps_global_shandle = op_stat_reg ("PNNI.Traffic Sent (pkts/sec)", 
			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	
	mod_mem_ptr->traf_recv_bps_global_shandle = op_stat_reg ("PNNI.Traffic Received (bits/sec)", 
			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	
	mod_mem_ptr->traf_recv_pktps_global_shandle = op_stat_reg ("PNNI.Traffic Received (pkts/sec)", 
			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);	   		

	FOUT;
	}

void
pnni_support_local_stat_handles_init (PnniT_Module_Mem* mod_mem_ptr, int port_id)
	{
	char			stat_rename_str [256];
	char*			port_name;

	/** Registers and annotates local per node, per port traffic statistics.**/
	/** Note that the dimensioned statistics are recorded based on their 	**/
	/** ATM port numbers but are annotated with the actual port number		**/
	FIN (pnni_support_local_stat_handles_init (mod_mem_ptr, port_id));
	
	/* Register and rename stathandles */
	if (port_id < PNNI_MAX_DIMENSION_INDEX)
		{		
		/* Obtain the actual (not ATM) port number for annotation */
		port_name = ams_atm_obtain_port_name_from_int_port (mod_mem_ptr->atm_state_ptr, port_id);
		sprintf (stat_rename_str, "Port [%s]", port_name);
		
		/* Register and rename stathandles */
		mod_mem_ptr->traf_sent_bps_local_shandle [port_id] = 
				op_stat_reg ("PNNI.Traffic Sent (bits/sec)", port_id, OPC_STAT_LOCAL);
		op_stat_annotate (mod_mem_ptr->traf_sent_bps_local_shandle [port_id], stat_rename_str);
		
		mod_mem_ptr->traf_sent_pktps_local_shandle [port_id] = 
					op_stat_reg ("PNNI.Traffic Sent (pkts/sec)", port_id, OPC_STAT_LOCAL);
		op_stat_annotate (mod_mem_ptr->traf_sent_pktps_local_shandle [port_id], stat_rename_str);
		
		mod_mem_ptr->traf_recv_bps_local_shandle [port_id] = 
					op_stat_reg ("PNNI.Traffic Received (bits/sec)", port_id, OPC_STAT_LOCAL);
		op_stat_annotate (mod_mem_ptr->traf_recv_bps_local_shandle [port_id], stat_rename_str);
		
		mod_mem_ptr->traf_recv_pktps_local_shandle [port_id] = 
					op_stat_reg ("PNNI.Traffic Received (pkts/sec)", port_id, OPC_STAT_LOCAL);
		op_stat_annotate (mod_mem_ptr->traf_recv_pktps_local_shandle [port_id], stat_rename_str);	   		
		}

	FOUT;
	}

void
pnni_support_stat_write (PnniT_Module_Mem* mod_mem_ptr, int port_id, 
						 Packet* pkptr, Boolean sent_flag)
	{
	Stathandle		update_bps_global_shandle, update_pktps_global_shandle;
	Stathandle		update_bps_local_shandle, update_pktps_local_shandle;
	int				pk_size;
	
	/** Update the PNNI statistics **/
	FIN (pnni_support_stat_write (mod_mem_ptr, port_id, pkptr, sent_flag));
	
	if (sent_flag == OPC_TRUE)
		{
		/* Use statistic handles for traffic sent */
		update_bps_global_shandle = mod_mem_ptr->traf_sent_bps_global_shandle;
		update_pktps_global_shandle = mod_mem_ptr->traf_sent_pktps_global_shandle;
		update_bps_local_shandle = mod_mem_ptr->traf_sent_bps_local_shandle [port_id];
		update_pktps_local_shandle = mod_mem_ptr->traf_sent_pktps_local_shandle [port_id];
		}
	else
		{
		/* Use statistic handles for traffic received */
		update_bps_global_shandle = mod_mem_ptr->traf_recv_bps_global_shandle;
		update_pktps_global_shandle = mod_mem_ptr->traf_recv_pktps_global_shandle;
		update_bps_local_shandle = mod_mem_ptr->traf_recv_bps_local_shandle [port_id];
		update_pktps_local_shandle = mod_mem_ptr->traf_recv_pktps_local_shandle [port_id];
		}
		
	/* Record bits/sec statistic	*/
	pk_size = (int) op_pk_total_size_get (pkptr);
	
	op_stat_write (update_bps_global_shandle, pk_size);
	op_stat_write (update_bps_global_shandle, 0);
	
	op_stat_write (update_bps_local_shandle, pk_size);
	op_stat_write (update_bps_local_shandle, 0);
	
	/* Record pkt/sec statistic 	*/
	op_stat_write (update_pktps_global_shandle, 1);
	op_stat_write (update_pktps_global_shandle, 0);
	
	op_stat_write (update_pktps_local_shandle, 1);
	op_stat_write (update_pktps_local_shandle, 0);

	FOUT;
	}					

void
pnni_support_node_info_print_parse (Objid module_objid, PnniT_Module_Mem* mod_mem_ptr)
	{
	Objid						node_info_print_table_objid, compound_objid;
	Objid						node_info_print_status, time_spec_objid;
	List*						print_time_lptr;
	int							print_count, i_th_spec;
	double						print_time;
	
	/* This function parses the node info print compound attribute */
	/* and schedules interrupts to print the node's TDB			   */
	FIN (pnni_support_node_info_print_parse (module_objid, mod_mem_ptr));
	
	op_ima_obj_attr_get (module_objid, "PNNI Node Information Print", &node_info_print_table_objid);
	compound_objid = op_topo_child (node_info_print_table_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (compound_objid, "Status", &node_info_print_status);
	
	if (node_info_print_status == OPC_TRUE)
		{
		/* Node info printing is enabled. Determine the	*/
		/* times at which this needs to be printed.		*/
		op_ima_obj_attr_get (compound_objid, "Print Time(s) Specification", &time_spec_objid);
		print_count = op_topo_child_count (time_spec_objid, OPC_OBJTYPE_GENERIC);
		if (print_count > 0)
			{
			/* Initialize a log handle used to export crt entries.	*/
			mod_mem_ptr->node_info_print_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
					"PNNI", "Node Information", 1000);		   
			
			/* Create a list to store the times at which the	*/
			/* node information needs to be exported.			*/
			print_time_lptr = op_prg_list_create ();
			
			/* Loop through the specified entries and schedule interrupts	*/
			for (i_th_spec = 0; i_th_spec < print_count; i_th_spec++)
				{
				/* Obtain the i_th time specified.	*/
				compound_objid = op_topo_child (time_spec_objid, OPC_OBJTYPE_GENERIC, i_th_spec);
				op_ima_obj_attr_get (compound_objid, "Time", &print_time);				
				
				/* Verify that this is not a duplicate entry	*/
				/* and, if not, schedule an interrupt.			*/
				pnni_support_print_time_schedule (print_time_lptr, &print_time, mod_mem_ptr);
				}
			
			/* Free memory */
			print_count = op_prg_list_size (print_time_lptr);
			for (i_th_spec = 0; i_th_spec < print_count; i_th_spec++)
				{
				op_prg_list_remove (print_time_lptr, OPC_LISTPOS_HEAD);
				}
			op_prg_list_free (print_time_lptr);
			}
		}
	
	FOUT;
	}
	
void
pnni_support_node_info_print (void* input_ptr, int PRG_ARG_UNUSED(code))
	{
	PnniT_Module_Mem*			mod_mem_ptr;
	PnniT_Topology_DB*			tdb_ptr;
	List						*ptse_entry_lptr, *ptse_key_lptr, *node_key_lptr;
	int							num_nodes, num_entries, i, j;
	char*						key_ptr;
	PrgT_String_Hash_Table*		node_name_table = OPC_NIL;
	PnniT_Ptse_Id_DB*			ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*				ptse_tdbe_ptr = OPC_NIL;
	List*						nodal_ig_lptr = OPC_NIL;
	PnniT_PTSE_TLV*				nodal_ptse_ptr = OPC_NIL;
	PnniT_Nodal_IG*				nodal_ig_ptr = OPC_NIL;
	Boolean						pgl_set_flag = OPC_FALSE;
	char*						node_id_str = OPC_NIL;
	char*						node_name_str = OPC_NIL;
	char						message_str [100001];
	char						temp_str [1000];
	char						node_name [OMSC_HNAME_MAX_LEN];
	char						temp_str1 [1000];

	/* This function prints the contents of the TDB to the	*/
	/* simulation log at the user-specified time(s).		*/
	FIN (pnni_support_node_info_print (mod_mem_ptr));
	
	mod_mem_ptr = (PnniT_Module_Mem*) input_ptr;
	
	/* Obtain the name of this node */
	oms_tan_hname_get (op_topo_parent(op_id_self()), node_name);
	
	/* Retrieve all the keys from the TDB, then retrieve the node entry			*/
	/*	for each key.  For each node entry, retrieve all the keys for the PTSEs	*/
	/*	For each PTSE, print PTSE info, and for the first PTSE of the node,		*/
	/*	print nodal information.												*/
	tdb_ptr = mod_mem_ptr->tdb_ptr;
	ptse_entry_lptr = op_prg_list_create ();
	
	/* Get the node name table	*/
	node_name_table = pnni_gbl_support_node_names_table_get();
	
	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
		num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);
		
		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			
			if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
				{
				node_id_str = atm_node_id_string_get (ptse_tdbe_ptr->ptse_tlv_ptr->orig_node_id);
			    
				if (pgl_set_flag == OPC_FALSE)
					{
					/* For each node, check whether it is the leader	*/
					/* The Nodal IG contains the leader bit.			*/
					nodal_ig_lptr = pnni_tdb_ptse_list_get (mod_mem_ptr->tdb_ptr, ptse_tdbe_ptr->ptse_tlv_ptr->orig_node_id, PnniC_Nodal_IG);
				
					/* There can be only one Nodal IG per node	*/
					nodal_ptse_ptr = (PnniT_PTSE_TLV*) op_prg_list_access (nodal_ig_lptr, OPC_LISTPOS_HEAD);
					nodal_ig_ptr = (PnniT_Nodal_IG*) nodal_ptse_ptr->value_ptr;
					op_prg_mem_free (nodal_ig_lptr);
					}

			    node_name_str = (char*) prg_string_hash_table_item_get (node_name_table, node_id_str);
				strcpy (temp_str1, node_name_str);
				
				if ((pgl_set_flag == OPC_FALSE) && (nodal_ig_ptr->leader == OPC_TRUE))
					{
					/* The node is a leader in its peer group	*/
					/* Apped a (*) to its name to indicate this */
					strcpy (temp_str, "(*)");
					strcat (temp_str1, temp_str);
					
					pgl_set_flag = OPC_TRUE;
					}
				
				sprintf (temp_str, "%-22s\t%-35s\t%-31s\t%-11d\t%-7.4f\n", node_id_str, 
						temp_str1, pnni_support_ptse_type_get (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type),
						ptse_tdbe_ptr->ptse_tlv_ptr->ptse_identifier, ptse_tdbe_ptr->installed_time);
				strcat (message_str, temp_str);
				}
			}
		
		strcpy (temp_str, "-----------------------------------------------------------------------------------------------------------\n");
		strcat (message_str, temp_str);
				
		pgl_set_flag = OPC_FALSE;

		/* Free hash key list */
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}
	
	/* Free hash key list */
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	strcpy (temp_str, "\n\n(*) indicates that the node is a leader in its peer group at the corresponding level\n");
	strcat (message_str, temp_str);

	/* Write the log message.   */
	op_prg_log_entry_write (mod_mem_ptr->node_info_print_log_handle,
		"PNNI Node Information for %s            \n"
		"\n"
		"================================================================================================================\n"
		"-                                            TOPOLOGY DATABASE                                                 -\n"
		"================================================================================================================\n"
		"Node ID                 Node Name                           PTSE Type                      PTSE ID    Installed Time\n"
		"=======                 =========                           =========                      =======    ==============\n"
		"\n"
		"%s\n",
		node_name, message_str);
			

	FOUT;
	}
		
void
pnni_support_print_time_schedule (List* time_lptr, double* new_time_ptr, PnniT_Module_Mem* mod_mem_ptr)
	{
	int 		time_index, list_size;
	double 		*time_ptr, *print_time_ptr;
	Boolean		found = OPC_FALSE, schedule = OPC_FALSE;
	
	/* Insert the event time into the ordered list	*/
	/* (removing times that appear multiple times)	*/
	/* and schedule an interrupt.					*/
	FIN (pnni_support_print_time_schedule (time_lptr, new_time_ptr, mod_mem_ptr));
	
	list_size = op_prg_list_size (time_lptr);
	for (time_index = 0; time_index < list_size; time_index++)
		{
		time_ptr = (double*) op_prg_list_access (time_lptr, time_index);
		if (*new_time_ptr == *time_ptr)
			{
			/* Time has already been inserted. Ignore this repeat */
			found = OPC_TRUE;
			break;
			}
		else if (*new_time_ptr < *time_ptr)
			{
			/* Insert entry into the list */
			print_time_ptr = (double*) op_prg_mem_alloc (sizeof (double));
			*print_time_ptr = *new_time_ptr;
			op_prg_list_insert (time_lptr, print_time_ptr, time_index);
			found = schedule = OPC_TRUE;  

			break;			
			}
		}
	
	/* If the entry was not already inserted, it belongs at the end of the list */
	if (found == OPC_FALSE)
		{
		/* Insert entry into the list */
		print_time_ptr = (double*) op_prg_mem_alloc (sizeof (double));
		*print_time_ptr = *new_time_ptr;
		op_prg_list_insert (time_lptr, print_time_ptr, OPC_LISTPOS_TAIL);
		found = schedule = OPC_TRUE;
		}
	
	if (schedule == OPC_TRUE)
		{					
		/* Check if time is the special "End of Simulation" */
		if (*print_time_ptr == -1)
			*print_time_ptr = OPC_INTRPT_SCHED_CALL_ENDSIM;
		
		/* Schedule the event */
	    op_intrpt_schedule_call (*print_time_ptr, 0, pnni_support_node_info_print, mod_mem_ptr);
		}
		
	FOUT;
	}

void 
pnni_mem_init (void)
	{
	static Boolean	first_time	= OPC_TRUE;
	
	/** This function will initialize pooled memory and categorized memory	**/
	/** handles that will be used for mem allocation in this file.			**/
	FIN (pnni_mem_init ());
	
	if (first_time)
		{
		pnnit_ptse_tlv_pmh = op_prg_pmo_define ("PnniT_PTSE_TLV", sizeof (PnniT_PTSE_TLV), 32);
		atmt_node_id_pmh = 	op_prg_pmo_define ("AtmT_Node_Id",	sizeof (AtmT_Node_Id), 32);
		atmt_peer_group_id_pmh = op_prg_pmo_define ("AtmT_Peer_Group_Id", sizeof (AtmT_Peer_Group_Id), 32);
		pnnit_nodal_ig_pmh = op_prg_pmo_define ("PnniT_Nodal_IG", sizeof (PnniT_Nodal_IG), 32);
		pnnit_higher_level_info_pmh = op_prg_pmo_define ("PnniT_Higher_Level_Info", sizeof (PnniT_Higher_Level_Info), 32);
		pnnit_ira_ig_pmh = op_prg_pmo_define ("PnniT_IRA_IG", sizeof (PnniT_IRA_IG), 32);		
		pnnit_era_ig_pmh = op_prg_pmo_define ("PnniT_ERA_IG", sizeof (PnniT_ERA_IG), 32);
		pnnit_horz_link_ig_pmh = op_prg_pmo_define ("PnniT_Horz_Link_IG", sizeof (PnniT_Horz_Link_IG), 32);
		pnnit_uplink_ig_pmh = op_prg_pmo_define ("PnniT_Uplink_IG", sizeof (PnniT_Uplink_IG), 32);
		pnnit_uplink_attribute_pmh = op_prg_pmo_define ("PnniT_Uplink_Attribute", sizeof (PnniT_Uplink_Attribute), 32);
		pnnit_nodal_state_ig_pmh = op_prg_pmo_define ("PnniT_Nodal_State_IG", sizeof (PnniT_Nodal_State_IG), 32);
		pnnit_ra_ig_pmh = op_prg_pmo_define ("PnniT_RA_IG", sizeof (PnniT_RA_IG), 32);
		pnnit_raig1_pmh = op_prg_pmo_define ("PnniT_RA_IG 1", sizeof (PnniT_RA_IG), 32);
		pnnit_raig2_pmh = op_prg_pmo_define ("PnniT_RA_IG 2", sizeof (PnniT_RA_IG), 32);
		pnnit_raig3_pmh = op_prg_pmo_define ("PnniT_RA_IG 3", sizeof (PnniT_RA_IG), 32);
		pnnit_raig4_pmh = op_prg_pmo_define ("PnniT_RA_IG 4", sizeof (PnniT_RA_IG), 32);
		pnnit_argument_mem_pmh = op_prg_pmo_define ("PnniT_Argument_Mem", sizeof (PnniT_Argument_Mem), 32);
		pnnit_ptc_mem_pmh = op_prg_pmo_define ("PnniT_Ptc_Mem", sizeof (PnniT_Ptc_Mem), 32);
		pnnit_tdb_ptse_pmh = op_prg_pmo_define ("PnniT_TDB_PTSE", sizeof (PnniT_TDB_PTSE), 32);
		pnnit_process_ptse_pmh = op_prg_pmo_define ("PnniT_Process_PTSE", sizeof (PnniT_Process_PTSE), 32);
		
		first_time = OPC_FALSE;
		}
	FOUT;
	}
			
			
			
			
			
			
			
			
			
			
