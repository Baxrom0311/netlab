/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/mpls/mpls_support.ex.c (69186 bytes, 2145 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <string.h>
#include <opnet.h>
#include <oms_data_def.h>
#include <oms_path_support.h>
#include <mpls_support.h>
#include <mpls_path_support.h>
#include <mpls_ldp_support.h>
#include <oms_tan.h>
#include <ip_rte_support.h>
#include <oms_rr.h>
#include <ip_addr_v4.h>

#define MPLSC_LDP_TYPE_LDP		1
#define MPLSC_LDP_TYPE_CR_LDP 	2

typedef PrgT_String_Hash_Table MplsT_Lsp_Table;

static MplsT_Lsp_Table* 	lsp_registration_table_ptr = PRGC_NIL;

EXTERN_C_BEGIN

/* Internally Callable Functions */
MPLS_EXPORT void 
mpls_support_lsp_weight_set (MplsT_Label_Info* binding_info_ptr, const char* lsp_name, int command);

EXTERN_C_END

/* Support functions to return simulation attribute values */
MPLS_EXPORT double
mpls_support_discovery_start_time_get (void)
	{
	static Boolean 	attr_inited = OPC_FALSE;
	static double	start_time  = 	-1.0; /* Do not start */

	/** Returns the value of the simulation attribute LDP Discovery start time **/
	FIN(mpls_support_discovery_start_time_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		if (op_ima_sim_attr_exists ("LDP Discovery Start Time") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "LDP Discovery Start Time", &start_time);
			}
		}

	FRET (start_time);
	}

MPLS_EXPORT double
mpls_support_discovery_end_time_get (void)
	{
	static Boolean 	attr_inited = OPC_FALSE;
	static double	end_time  	= 250.0; 

	/** Returns the value of the simulation attribute LDP Discovery start time **/
	FIN(mpls_support_discovery_end_time_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		if (op_ima_sim_attr_exists ("LDP Discovery End Time") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "LDP Discovery End Time", &end_time);
			}
		}

	FRET (end_time);
	}

MPLS_EXPORT double
mpls_support_lsp_start_time_get (void)
	{
	static Boolean 	attr_inited = OPC_FALSE;
	static double	start_time  = 150.0; 

	/** Returns the value of the simulation attribute LDP Discovery start time **/
	FIN(mpls_support_lsp_start_time_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		if (op_ima_sim_attr_exists ("LSP Start Time") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "LSP Start Time", &start_time);
			}
		}

	FRET (start_time);
	}

MPLS_EXPORT double
mpls_support_lsp_retry_timer_value_get (void)
	{
	static Boolean 	attr_inited = OPC_FALSE;
	static double	retry_time  = 45.0; 

	/** Returns the value of the simulation attribute LDP Discovery start time **/
	FIN(mpls_support_lsp_retry_timer_value_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		if (op_ima_sim_attr_exists ("CSPF Retry Timer") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "CSPF Retry Timer", &retry_time);
			}
		}

	FRET (retry_time);
	}

MPLS_EXPORT MplsT_Path_Info*
mpls_support_lsp_info_get_from_objid (Objid lsp_objid)
	{
	char 							lsp_name [512];
	MplsT_Path_Info*				ret_lsp_info_ptr = OPC_NIL;
	static PrgT_String_Hash_Table*	mpls_lsp_table_ptr = OPC_NIL;

	/** Return the information regarding the LSP						*/
	FIN (mpls_support_lsp_info_get (lsp_objid))

	/* Get the LSP name													*/
	if (lsp_objid != OPC_OBJID_INVALID)
		{
		op_ima_obj_attr_get (lsp_objid, "name", lsp_name);

		/* Get a handle to the MPLS Path Table								*/
		if (mpls_lsp_table_ptr == OPC_NIL)
			{
			/* The table handle has not been initialized yet. Do it now		*/
			mpls_lsp_table_ptr = Oms_Path_Support_Path_Table_Get (OmsC_Path_Type_Mpls_Lsp);
			}

		/* Attempt to find the LSP info from the LSP hash table				*/
		ret_lsp_info_ptr = (MplsT_Path_Info*) prg_string_hash_table_item_get (mpls_lsp_table_ptr, 
																			lsp_name);
		}
	else
		{
		/* The object ID is invalid. Cannot retrieve the LSP info based */
		/* on the object ID												*/
		}

	FRET (ret_lsp_info_ptr);
	}

MPLS_EXPORT MplsT_Path_Info*
mpls_support_lsp_info_get_from_name (char*	lsp_name_ptr)
	{
	MplsT_Path_Info*			ret_lsp_info_ptr = OPC_NIL;
	PrgT_String_Hash_Table*		lsp_path_table_ptr 	 = OPC_NIL;
	
	/** Return the information regarding the LSP						*/
	FIN (mpls_support_lsp_info_get (lsp_objid));
	
	/* Get a handle on the path table									*/
	lsp_path_table_ptr = Oms_Path_Support_Path_Table_Get (OmsC_Path_Type_Mpls_Lsp);

	/* Attempt to find the LSP info from the LSP hash table				*/
	ret_lsp_info_ptr = (MplsT_Path_Info*) prg_string_hash_table_item_get (lsp_path_table_ptr, 
																		lsp_name_ptr);

	/* Look for an item using the objid str	as the key					*/
	FRET (ret_lsp_info_ptr);
	}

MPLS_EXPORT MplsT_Path_Info*
mpls_support_lsp_info_get_from_tag (const char* lsp_tag, Objid node_objid)
	{
	MplsT_Path_Info*		lsp_info_ptr;
	Objid					lsp_objid;	
	int						num_lsps, lsp_index;
	char					ith_lsp_tag [128];
	
	FIN (mpls_support_lsp_info_get_from_tag ());

	/* Loop through all LSPs originating from this node and pick the one with the given tag.	*/
	num_lsps = op_topo_assoc_count (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PATH);

	for (lsp_index = 0; lsp_index < num_lsps; lsp_index++)
		{
		lsp_objid = op_topo_assoc (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PATH, lsp_index);

		if (op_ima_obj_attr_exists (lsp_objid, "LSP Tag"))
			{
			op_ima_obj_attr_get_str (lsp_objid, "LSP Tag", 128, ith_lsp_tag);
			if (strcmp (ith_lsp_tag, lsp_tag) == 0)
				{
				lsp_info_ptr = mpls_support_lsp_info_get_from_objid (lsp_objid);
				FRET (lsp_info_ptr);
				}
			}
		}

	FRET (OPC_NIL);
	}


MPLS_EXPORT MplsT_TT_Instance*
mpls_support_traffic_trunk_activate (MplsT_Traffic_Trunk* tt_characteristics)
	{
	MplsT_TT_Instance*		new_tt_instance_ptr = OPC_NIL;

	/** Creates an instance of the Traffic Trunk. 	**/
	/** Each instance contains a reference to the 	**/
	/** traffic trunk characteristics and info on	**/
   	/** available token etc.						**/
	FIN (mpls_support_traffic_trunk_activate (MplsT_Traffic_Trunk*))

	/* Create an instance of the traffic trunk		*/
	new_tt_instance_ptr = (MplsT_TT_Instance*) op_prg_mem_alloc (sizeof (MplsT_TT_Instance));

	/* Associate the TT characterisitics			*/
	new_tt_instance_ptr->traffic_trunk_ptr = tt_characteristics;

	/* Initialize the other members of this TT		*/

	/* Return a reference to this TT instance		*/
	FRET (new_tt_instance_ptr);
	}

MPLS_EXPORT MplsT_TC_Action
mpls_support_traffic_conformance_check (Packet* pkptr, MplsT_TT_Instance* tt_instance_ptr)
	{
	double 					current_time;
	double					packet_size;
	MplsT_TC_Action			action_on_packet = MplsC_TC_Action_Transmit;
	MplsT_Traffic_Trunk* 	tt_ptr 				= OPC_NIL;
	MplsT_Traffic_Profile* 	traf_profile_ptr 	= OPC_NIL;
	MplsT_Policy_Action*	policy_action_ptr	= OPC_NIL;

	/* Checks if the current packet conforms to the */
	/* to the characteristics of the traffic trunk	*/
	/* The policing scheme is a dual token bucket.	*/
	/* One bucket polices for the peak rate and the	*/
	/* other bucket polices against the average.	*/
	/* A boolean value indicating the status of the */
	/* fit.											*/
	FIN (mpls_support_traffic_conformance_check (pkptr, tt_instance_ptr));

	/* Stire the current simulation time.			*/
	current_time = op_sim_time ();
	
	/* Dereference the Traffic Trunk, Profile and	*/
	/* the out-of-profile information for this TT	*/
	/* instance										*/
	tt_ptr 				= tt_instance_ptr->traffic_trunk_ptr;
	traf_profile_ptr 	= tt_ptr->traffic_profile_ptr;
	policy_action_ptr 	= tt_ptr->policy_action_ptr;

	/* Compute the incoming packet's size		*/
	packet_size = (double) op_pk_total_size_get (pkptr);

	/* Update the token bucket sizes.			*/
	tt_instance_ptr->bucket_size += traf_profile_ptr->avg_bit_rate *
									(current_time - tt_instance_ptr->last_update_time);
	tt_instance_ptr->peak_bucket_size += traf_profile_ptr->max_bit_rate *
									(current_time - tt_instance_ptr->last_update_time);
		
	/* Drop some tokens if the bucket is full.	*/
	if (tt_instance_ptr->bucket_size > traf_profile_ptr->max_burst_size)
		tt_instance_ptr->bucket_size = traf_profile_ptr->max_burst_size;

	if (tt_instance_ptr->peak_bucket_size > traf_profile_ptr->peak_burst_size)
		tt_instance_ptr->peak_bucket_size = traf_profile_ptr->peak_burst_size;

	
	/* Store the current time as when the bucket*/
	/* size was updated							*/
	tt_instance_ptr->last_update_time = current_time;
	
	/* Check against both the buckets.	*/
	if ((packet_size <= tt_instance_ptr->peak_bucket_size) &&
		(packet_size <= tt_instance_ptr->bucket_size))
		{
		/* Update the buckets.  */
		tt_instance_ptr->bucket_size -= packet_size;
		tt_instance_ptr->peak_bucket_size -= packet_size;

		/* Update the time of last successful transmission */
		tt_instance_ptr->last_packet_time = current_time;

		/* Set the traffic class of the current pkt			*/
	    tt_instance_ptr->pkt_traffic_class = tt_instance_ptr->traffic_trunk_ptr->traffic_class;

		/* Set the action on packet as	Forward */
		action_on_packet = MplsC_TC_Action_Transmit; 
		}
	else
		{
		/* Traffic does not conform to the trunk profile.	*/
		/* Follow the out-of-profile treatment.				*/
		
		/* If the Action is set to remarked		*/
		/* and remarked action is not transmit	*/
		/* unchanged 							*/
		if ((policy_action_ptr->action == MplsC_TC_Action_Transmit_Remarked) &&
			(policy_action_ptr->remark_value != -1))
			{
			tt_instance_ptr->pkt_traffic_class = policy_action_ptr->remark_value;
			}
		else
			tt_instance_ptr->pkt_traffic_class = tt_ptr->traffic_class;
			
		/* The action on the packet is as		*/
		/* specified in the out-of-profile		*/
		action_on_packet = policy_action_ptr->action;
		}

	FRET (action_on_packet);
	}

MPLS_EXPORT int
mpls_support_exp_from_phb_get (int* exp_to_phb_map_ptr, int phb)
	{
	int				index_i;
	FIN (mpls_support_std_phb_from_exp_table_get (int exp_field))
	
	/* If it is still a NULL pointer, return an 	*/
	/* Invalid pHB									*/
	if (exp_to_phb_map_ptr == OPC_NIL)
		{
		FRET (0);
		}

	/* If it is not then access the entry in the 	*/
	/* mapping table using the exp field value as	*/
	/* index.										*/
	for (index_i = 0; index_i < 8; index_i++)
		{
		/* Go through the EXP array and get the 	*/
		/* entry corresponding to the input PHB		*/
		if (exp_to_phb_map_ptr [index_i] == phb)
			{
			/* This is the match. Return the EXP	*/
			FRET (index_i);
			}
		}
	
	/* If we are here. Then a match was not found	*/
	FRET (0);
	}

MPLS_EXPORT int
mpls_support_phb_from_exp_table_get (int* exp_to_phb_map_ptr, int exp)
	{
	FIN (mpls_support_phb_from_exp_table_get (exp_to_phb_map_ptr, exp))
	if (exp > 7)
		{
		/* Valid EXP values are 0 through 7. 		*/
		/* Anything outside this bound will get a	*/
		/* PHB value of AF11						*/
		FRET (40);
		}
	
	if (exp_to_phb_map_ptr == OPC_NIL)
		{
		/* The map has not been initialized yet		*/
		/* access this information from the MPLS	*/
		/* configuration object						*/
		FRET (0);
		}
	
	FRET (exp_to_phb_map_ptr [exp]);
	}

MPLS_EXPORT int
mpls_support_std_phb_from_exp_table_get (int exp_field)
	{
	int				ret_val;
	static int* 	exp_to_phb_map_ptr = OPC_NIL;
	FIN (mpls_support_std_phb_from_exp_table_get (int exp_field))

	/* Fill up the EXP to PHB mapping table with 	*/
	/* the standard mapping							*/
	if (exp_to_phb_map_ptr == OPC_NIL)
		{
		/* The map has not been initialized yet		*/
		/* access this information from the MPLS	*/
		/* configuration object						*/
		exp_to_phb_map_ptr = (int*) oms_data_def_entry_access ("EXP to PHB", 
																	"Standard Mappings");
		}

	/* If it is not then access the entry in the 	*/
	/* mapping table using the exp field value as	*/
	/* index.										*/
	ret_val = mpls_support_phb_from_exp_table_get (exp_to_phb_map_ptr, exp_field);
	FRET (ret_val);
	}

MPLS_EXPORT int
mpls_support_std_exp_from_phb_get (int phb)
	{
	int				ret_val;
	static int* 	exp_to_phb_map_ptr = OPC_NIL;
	FIN (mpls_support_std_phb_from_exp_table_get (int exp_field))

	/* Fill up the EXP to PHB mapping table with 	*/
	/* the standard mapping							*/
	if (exp_to_phb_map_ptr == OPC_NIL)
		{
		/* The map has not been initialized yet		*/
		/* access this information from the MPLS	*/
		/* configuration object						*/
		exp_to_phb_map_ptr = (int*) oms_data_def_entry_access ("EXP to PHB", "Standard Mappings");
		}

	/* return the value correspoding to the PHB		*/
	/* using the standard mapping table				*/
	ret_val = mpls_support_exp_from_phb_get (exp_to_phb_map_ptr, phb);
	FRET (ret_val);		  
	}

MPLS_EXPORT int
mpls_support_std_drop_class_from_exp_table_get (int exp_field)
	{
   	static int* exp_to_drop_class_map_ptr = OPC_NIL;

	FIN (mpls_support_std_drop_class_from_exp_table_get (int exp_field))

	if (exp_field > 7)
		{
		/* Valid EXP values are 0 through 7. 		*/
		/* Anything outside this bound will get a	*/
		/* drop precedence of 3 value of AF11		*/
		FRET (3);
		}

	/* Read the standard mapping for EXP to Drop Class */
	if (exp_to_drop_class_map_ptr == OPC_NIL)
		{
		/* Access this information from the central 	*/
		/* data definition database						*/
		exp_to_drop_class_map_ptr = (int*) oms_data_def_entry_access ("EXP to Drop Prec", "Standard Mappings");
		}

	/* If it is still a NULL pointer, return an 	*/
	/* the drop class as 1 							*/
	if (exp_to_drop_class_map_ptr == OPC_NIL)
		{
		FRET (1);
		}

	/* If it is not then access the entry in the 	*/
	/* mapping table using the exp field value as	*/
	/* index.										*/
	FRET (exp_to_drop_class_map_ptr [exp_field]);
	}

MPLS_EXPORT int
mpls_support_phb_from_psc_and_drop_class_create (int psc, int drop_class)
	{
	int 		resulting_phb = 0;

	/** Merge the PSC (per-Hop Scheduling Class and	**/
	/** the drop precedence to create the PHB 		**/
	/** The drop precedences go into the 4 and 5th 	**/
	/** bits and the PSC are the 6th, 7th and 8th	**/
	FIN (mpls_support_phb_from_psc_and_drop_class_create (psc, drop_class))

	/* Left shift the PSC 5 positions and OR it 	*/
	/* with the resulting PHB						*/
	resulting_phb |= (psc << 5);

	/* Left shift the drop precedence 4 places and	*/
	/* OR it with the resulting PHB					*/
	resulting_phb |= (drop_class << 4);

	/* Return the resulting PHB						*/
	FRET (resulting_phb);
	}
	
MPLS_EXPORT int
mpls_support_phb_to_psc_convert (int phb)
	{
	int class_bits;
	int per_hop_scheduling_class; 
	/** Converts the PHB value to a Per-Hop	**/
	/** Scheduling Class. There are five	**/
	/** possible PSCs. AF1, AF2, AF3, AF4 	**/
	/** EF. The PSCs can be identified by 	**/
	/** the Most Significant 3 bits of DSCP **/
	/** AF1x - 001xxx						**/
	/** AF2x - 010xxx						**/
	/** AF3x - 011xxx						**/
	/** AF4x - 100xxx						**/
	/** Ef	 - 101xxx						**/
	FIN (mpls_support_phb_to_psc_convert (int phb))

	/* Get the first three bits by using a	*/
	/* mask 11100000						*/
	class_bits = phb & 0xE0;

	/* Right shift the class bits 5 places 	*/
	/* to place in the least significant 	*/
	/* positions							*/
	per_hop_scheduling_class = class_bits >> 5;	

	/* Return the psc value					*/
	FRET (per_hop_scheduling_class);
	}

MPLS_EXPORT int
mpls_support_phb_to_drop_precedence_convert (int phb)
	{
	int			reliability_bits = 0;
	int			drop_precedence  = 0;
	
	/* Find the drop precedence of this phb	*/
	/* The PHB's are the 4th and 5th of the */
	/* DS Cope Point. Get these bit by 		*/
	
	/* ANDing it with 24 (00011000)			*/
	FIN (mpls_support_phb_to_drop_precedence_convert (int phb))	  
	
	/* Get the fourth and the fifth bits   	*/
	reliability_bits = phb & 0x18;
	
	/* The drop precedence is the fourth &  */
	/* fifth bit right shifted 3 places		*/
	drop_precedence = reliability_bits >> 3;
	
	FRET (drop_precedence);
	}

MPLS_EXPORT OmsT_Qm_Pkt_Info
mpls_support_phb_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** main_qpool_pptr, 
	int* enq_id_ptr)
	{
	int						outgoing_phb = 0;
	int						drop_precedence_class = 0;	
	Ici*					qos_ici_ptr = OPC_NIL;
	OmsT_Qm_Pkt_Info		qm_pkt_info;
	IpT_Pkt_Info			ip_pkt_info;
	OmsT_Qm_Queue_Pool		*sel_qpool_ptr = OPC_NIL, *main_qpool_ptr = OPC_NIL;
	
	/** Function to determine the output queue and drop procedence 	**/
	/** of a labeled packet.										**/
	FIN (mpls_support_phb_classifier (pkptr, qpool_pptr, enq_id_ptr));

	/* Initialize the ip_pkt_info. */
	ip_qos_pk_info_init (&ip_pkt_info);
	
	/* Obtain reference to the ICI */
	qos_ici_ptr = op_pk_ici_get (pkptr);

	/** Infer the packets PHB either from the Label or the EXP	**/
	/** bits . The LSP info is required to find whether the LSP **/
	/** is an E-lSP or an L-lSP									**/
	op_ici_attr_get (qos_ici_ptr, "traffic_class", &outgoing_phb);
	
	ip_pkt_info.tos = (OmsT_Qm_Tos) outgoing_phb;
	ip_pkt_info.pkptr = pkptr;
	
	main_qpool_ptr = *main_qpool_pptr;
	
	/* Search in the hierarchical queue pool for a suitable queue */
	ip_qos_hier_qpool_search (main_qpool_ptr, &ip_pkt_info, enq_id_ptr, 
		&sel_qpool_ptr, pkptr);

	if (*enq_id_ptr == OMSC_UNASSIGNED)
		{
		/* If the search was unsuccessful, use the default queue */
		sel_qpool_ptr 	= main_qpool_ptr->qmgmt_info_ptr->default_queue_pool_ptr;		
		*enq_id_ptr		= sel_qpool_ptr->attributes_ptr->default_queue;
		}
	else
		{
		drop_precedence_class  = mpls_support_phb_to_drop_precedence_convert (outgoing_phb);
		}
	
	/* Set the fields and return pkt_info to invoker */
	ip_pkt_info.queue_id 		 = *enq_id_ptr;
	ip_pkt_info.drop_precedence  = drop_precedence_class;
	qm_pkt_info.ip_pkt_info 	 = ip_pkt_info;
	
	/* Return the selected qpool via the argument */
	*(main_qpool_pptr) = sel_qpool_ptr;	

	FRET (qm_pkt_info);
	
	}

MPLS_EXPORT Boolean
mpls_support_ldp_packet_is_cr_ldp (Packet* pk_ptr)
	{
	int				pk_type;
	Boolean			ret_value; 
	/* This function returns TRUE, if the packet is marked */
	/* as CR_LDP. It returns FALSE, otherwise. 			   */
	FIN (mpls_support_ldp_packet_is_cr_ldp (pk_ptr)); 
	
	op_pk_nfd_get_int32 (pk_ptr, "LDP Type", &pk_type); 
	
	if (pk_type == MPLSC_LDP_TYPE_CR_LDP)
		ret_value = OPC_TRUE; 
	else
		ret_value = OPC_FALSE; 
		
	FRET (ret_value); 
	}

MPLS_EXPORT Packet*
mpls_support_ldp_packet_create (Ici* ldp_session_ici_ptr, MplsT_LDP_Identifier* passed_loc_ldp_id, 
								int message_type, Boolean is_cr_ldp)
	{
	MplsT_LDP_Identifier*	local_ldp_identifier = OPC_NIL;
	Packet*	   				pkt_ptr;
	
	/* Prepares ldp pdu packets and sets common fields */
	FIN (mpls_lsp_mgr_packet_create  (ldp_session_ici_ptr, passed_loc_ldp_id, message_type));

	/* Install Session ICI */
	op_ici_install (ldp_session_ici_ptr);
	
	/* Create label request packet */
	pkt_ptr = op_pk_create_fmt ("ldp_pdu");
   
	/* See if local LDP identifier needs to be set */
	if (passed_loc_ldp_id != OPC_NIL)
		{
		/* Set LDP identifier for this packet */
		local_ldp_identifier = (MplsT_LDP_Identifier*) op_prg_mem_copy_create (passed_loc_ldp_id, sizeof (MplsT_LDP_Identifier));
		op_pk_nfd_set (pkt_ptr, "LDP Identifier", local_ldp_identifier, op_prg_mem_copy_create,
							   op_prg_mem_free, sizeof (MplsT_LDP_Identifier));
		}
	
	/* Set the Message Id to packet id*/
	op_pk_nfd_set (pkt_ptr, "Message Id", (double) (OpT_Int64) op_pk_id (pkt_ptr));		
	
	/* Set Message type */
	op_pk_nfd_set (pkt_ptr, "Message Type", message_type);

	/* Set the LDP Type to mark this message as belonging to CR_LDP or LDP */
	if (is_cr_ldp == OPC_TRUE)
		op_pk_nfd_set (pkt_ptr, "LDP Type", MPLSC_LDP_TYPE_CR_LDP); 
	else
		op_pk_nfd_set (pkt_ptr, "LDP Type", MPLSC_LDP_TYPE_LDP);
	
	/* Tag all label request packets to record route.	*/
	if (message_type == MplsC_Ldp_Label_Request)
		op_pk_encap_flag_set (pkt_ptr, OMSC_RR_ENCAP_FLAG_INDEX);
	
	FRET (pkt_ptr);
	}


MPLS_EXPORT void
mpls_support_registered_lsp_create (const char* lsp_name, MplsT_TE_Binding* te_binding_ptr)
	{
	List*							 te_bindings_lptr;
	void*							 dummy_variable;

	FIN (mpls_support_registered_lsp_create ());
	
	/* Check whether hash table has been created yet */
	if (lsp_registration_table_ptr == PRGC_NIL)
		lsp_registration_table_ptr =  prg_string_hash_table_create (512, 80); 	
	
	/* Check for existing lsp registration */
	te_bindings_lptr = (List*) prg_string_hash_table_item_get (lsp_registration_table_ptr, lsp_name);

	/* If list is NIL, create a new list and insert it into the hash table */
	if (te_bindings_lptr == PRGC_NIL)
		{
		te_bindings_lptr = prg_list_create ();
		}
	
	/* Insert te binding into the list */
	prg_list_insert (te_bindings_lptr, te_binding_ptr, PRGC_LISTPOS_TAIL);
	prg_string_hash_table_item_insert (lsp_registration_table_ptr, lsp_name, te_bindings_lptr, &dummy_variable);
	
	FOUT;
	}


MPLS_EXPORT void
mpls_support_registered_lsp_destroy (const char* lsp_name)
	{
	List* 	te_bindings_lptr;
	void*	dummy_variable;

	FIN (mpls_support_registered_lsp_destroy (const char* lsp_name));

	/* Check if the lsp registration table is valid. It is possible */
	/* that no LSP has been successfully established yet and so 	*/
	/* the table was never created.									*/
	if (lsp_registration_table_ptr == PRGC_NIL)
		FOUT;

	/* Get the list and free it */
	te_bindings_lptr = (List*) prg_string_hash_table_item_get (lsp_registration_table_ptr, lsp_name);
	
	if (te_bindings_lptr != PRGC_NIL)
		{
		/* Free the list, but do not free te binding structures */
		while (prg_list_size (te_bindings_lptr) > 0)
			{
			prg_list_remove (te_bindings_lptr, PRGC_LISTPOS_TAIL);
			}
		prg_mem_free (te_bindings_lptr);
		}
	
	/* Insert NIL into the hash table */
	prg_string_hash_table_item_insert (lsp_registration_table_ptr, lsp_name, PRGC_NIL, &dummy_variable);
	FOUT;
	}

MPLS_EXPORT void
mpls_support_lsp_mappings_reset (MplsT_Label_Space_Handle* interface_lib_table_ptr, const char* lsp_name, int lsp_status, IpT_Rte_Module_Data* iprmd_ptr)
	{
	int							iface_index;
	int							fec_index;
	MplsT_Label_Info* 			label_info_ptr;
	List*						label_info_lptr;
	int							num_intf, num_fecs;	
	MplsT_Label_Space_Handle	label_space_handle;
	
	FIN (mpls_support_lsp_mappings_reset  (const char* lsp_name));
	
	/* Go through ALL label info objects on this node and reset the weights. Do NOT depend on	*/
	/* the TE bindings information because the FEC name present in the TE bindings is not the	*/
	/* actual FEC name with the interface index. It is the generic FEC name initially built by	*/
	/* the MPLS config object.																	*/
	
	/* Go through all the label spaces defined on this node.	*/
	num_intf = ip_rte_num_interfaces_get (iprmd_ptr);

	for (iface_index = 0; iface_index < num_intf; iface_index++)
		{
		label_space_handle = interface_lib_table_ptr [iface_index];

		if (OPC_NIL == label_space_handle)
		   continue;
			
		/* Get the list of label info objects for all FECs in this label space.	*/
		label_info_lptr = prg_string_hash_table_values_get (label_space_handle->flm_table_ptr);

		num_fecs = op_prg_list_size (label_info_lptr);

		for (fec_index = 0; fec_index < num_fecs; fec_index++)
			{
			label_info_ptr = (MplsT_Label_Info *) op_prg_list_remove (label_info_lptr, OPC_LISTPOS_HEAD);
			mpls_support_lsp_weight_set (label_info_ptr, lsp_name, lsp_status);	
			}
		/* Do NOT free the memory associated with label_info_ptr. These are references to the original	*/
		/* objects present in the FLM hash table.														*/	
		op_prg_mem_free (label_info_lptr);
		}
	
	FOUT;
	}

MPLS_EXPORT void 
mpls_support_lsp_weight_set (MplsT_Label_Info* binding_info_ptr, const char* lsp_name, int command)	
	{
	int 				binding_list_size;
	int					nhlfe_index;	
	MplsT_NHLFE_Info*	temp_nhlfe_entry;
	double				total_weight = 0.0;
	
	/** This function resets the weight of LSP in the FLM table 	**/
	/** Failed LSPs are given negative weights, so their respective	**/
	/** NHLFE will never be chosen.									**/
	FIN (mpls_support_lsp_weight_set (MplsT_Label_Info* binding_info_ptr, Objid lsp_objid));
			
	if (binding_info_ptr != OPC_NIL)
		{
		binding_list_size = op_prg_list_size (binding_info_ptr->nhlfe_lptr);
	
		/* Go through the loop once, compute total weight and also change */
		/* weights of any failed or recovered lsp.						  */
		for (nhlfe_index = 0; nhlfe_index < binding_list_size; nhlfe_index++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (binding_info_ptr->nhlfe_lptr, nhlfe_index);
			
			/* Found a matching LSP entry */
			if (!strcmp (temp_nhlfe_entry->lsp_name, lsp_name))
				{
				/* Change the weight of object on this entry */
				if (command == MPLSC_LSP_FAILURE)
					{
					/* LSP has failed, change its weight */
					temp_nhlfe_entry->weight = Failed_LSP_Weight;
					}
				else
					{
					/* LSP has recovered, change its weight */
					temp_nhlfe_entry->weight = temp_nhlfe_entry->original_weight;	
					}	
				}
			/* Increment total weight only if LSP is not failed or backup */
			if (temp_nhlfe_entry->weight >= 0)
				total_weight += temp_nhlfe_entry->weight;				
														
			}
		
		/* Renormalize Weights of NHLFEs */
		for (nhlfe_index = 0; nhlfe_index < binding_list_size; nhlfe_index++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (binding_info_ptr->nhlfe_lptr, 
																						nhlfe_index);
			
			if (temp_nhlfe_entry->weight >= 0)
				temp_nhlfe_entry->weight = temp_nhlfe_entry->weight / total_weight;
			}
		}
	
	FOUT;
	}

MPLS_EXPORT MplsT_Shim_Header*
mpls_support_shim_header_create (void)
	{
	MplsT_Shim_Header*	new_shim_hdr_ptr = OPC_NIL;

	/** Allocates memory for the MPLS shim header **/ 
	FIN (mpls_support_shim_header_create ());

	/* Allocate a new shim header				*/
	new_shim_hdr_ptr = op_prg_list_create ();

	if (new_shim_hdr_ptr == OPC_NIL)
		op_sim_end ("Unable to allocate MPLS Shim Header", 
			"The system has possibly run out of memory", OPC_NIL, OPC_NIL);

	FRET (new_shim_hdr_ptr);
	}

MPLS_EXPORT void
mpls_support_shim_header_free (MplsT_Shim_Header* shim_hdr_lptr)
	{
	/** Frees up the memory allocated for MPLS Shim header	**/
	FIN (mpls_support_shim_header_free (shim_hdr_lptr))

	/* Before freeing up the shim header make sure that	*/
	/* that the insides are clean						*/
	if (shim_hdr_lptr != OPC_NIL)
		mpls_support_label_stack_free (shim_hdr_lptr);

	FOUT;
	}

MPLS_EXPORT void
mpls_support_label_stack_free (MplsT_Label_Stack* label_stack_ptr)
	{
	/** Frees up the MPLS Label stack					**/
	FIN (mpls_support_label_stack_free (label_stack_ptr))

	/* The label stack is just a list. Free the list	*/
	if (label_stack_ptr != OPC_NIL);
		op_prg_list_free (label_stack_ptr);

	/* Free the list itself */
	op_prg_mem_free (label_stack_ptr);

	FOUT;
	}

MPLS_EXPORT void
mpls_support_shim_header_copy (MplsT_Shim_Header* dest_hdr_ptr, MplsT_Shim_Header* src_hdr_ptr)
	{
	/** Deep Copies the contents of the source shim headerinto the dest **/
	FIN (mpls_support_shim_header_copy (dest_hdr_ptr, src_hdr_ptr))

	/* The only member of the shim header is the Label Stack */
	if ((src_hdr_ptr != OPC_NIL) &&
		(dest_hdr_ptr != OPC_NIL))
		{
		/* A label stack only has simple data types and does*/
		/* need a deep copy									*/
		op_prg_list_elems_copy (src_hdr_ptr, dest_hdr_ptr);

		/* Done copying the label stack						*/
		}

	FOUT;
	}

MPLS_EXPORT MplsT_Shim_Header*
mpls_support_shim_header_copy_create (MplsT_Shim_Header* orig_shim_hdr_ptr, 
												int PRG_ARG_UNUSED (size))
	{
	MplsT_Shim_Header*	new_shim_hdr_ptr = OPC_NIL;

	/** Creates a new label stack and deep copies the contents from the old one **/
	FIN (mpls_support_shim_header_copy_create (MplsT_Shim_Header*, int))

	/* Create */
	new_shim_hdr_ptr = mpls_support_shim_header_create ();

	/* Copy */
	mpls_support_shim_header_copy (new_shim_hdr_ptr, orig_shim_hdr_ptr);

	/* Return */
	FRET (new_shim_hdr_ptr);
	}

MPLS_EXPORT MplsT_Label_Stack*
mpls_support_label_stack_create (void)
	{
	MplsT_Label_Stack* new_label_stack_ptr = OPC_NIL;

	/** Creates a new label stack						**/
	FIN (mpls_support_label_stack_create ())

	/* The label stack is just a list of Label stack entries */
	new_label_stack_ptr	= op_prg_list_create ();

	FRET (new_label_stack_ptr);
	}


MPLS_EXPORT int
mpls_support_lsp_signaling_protocol_get (void)
	{
	static Boolean 		attr_inited 	= OPC_FALSE;
	static int   		lsp_signaling_protocol  = 0; /* CR-LDP Protocol*/ 

	/** Returns the value of the simulation attribute LSP Signaling Protocol **/
	FIN(mpls_support_lsp_signaling_protocol_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		/* Check if the attribute exist then get the LSP Signalling Protocol */
		if (op_ima_sim_attr_exists ("LSP Signaling Protocol") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_INTEGER, "LSP Signaling Protocol", &lsp_signaling_protocol);
			}
		}

	FRET (lsp_signaling_protocol);
	}

MPLS_EXPORT int
mpls_support_lsp_signaling_start_time_get (void)
	{
	static Boolean 		attr_inited 				= OPC_FALSE;
	static Boolean   	lsp_signaling_start_time  	= 0; 

	/** Returns the value of the simulation attribute LSP Start Time **/
	FIN(mpls_support_lsp_signaling_start_time_get (void))

	if (attr_inited == OPC_FALSE)
		{
		attr_inited = OPC_TRUE;

		/* Check if the attribute exist then get the LSP start Time */
		if (op_ima_sim_attr_exists ("LSP Start Time") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_INTEGER, "LSP Start Time", &lsp_signaling_start_time);
			}
		}

	FRET (lsp_signaling_start_time);
	}


MPLS_EXPORT Objid
mpls_support_process_module_id_get (Objid node_id, const char* process_name)
	{
	Objid				module_id = -1;
	List*				proc_rec_handle_list_ptr;
	OmsT_Pr_Handle		process_record_handle;
	int 				record_handle_list_size;
	
	FIN (mpls_support_process_module_id_get ());

	/** 1. Find the object ID of the local process.	**/

	/* Create a temporary list to store discovered processe information.	*/
	proc_rec_handle_list_ptr =  op_prg_list_create ();

	/* Obtain the process record handle of the IP process residing in the local node.	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_rec_handle_list_ptr, 
		"node objid", 		OMSC_PR_OBJID, 		node_id, 
		"protocol", 		OMSC_PR_STRING, 	process_name,
		OPC_NIL);

	/* An error should be created if there are more than one ip process in the local node	*/
	record_handle_list_size = op_prg_list_size (proc_rec_handle_list_ptr);

	if (record_handle_list_size > 1)
		{
		op_sim_end ("Error: Several similar processes found in the local node", "", "", "");
		}
	else if (record_handle_list_size == 1)
		{
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_rec_handle_list_ptr, OPC_LISTPOS_HEAD);

		/* Obtain a reference to the IpT_Cmn_Rte_Table object   		*/
		/* for this node. This object is created and registered by IP.	*/
		oms_pr_attr_get (process_record_handle, "module id", 		  OMSC_PR_OBJID,  &module_id);
		}

	/* Deallocate no longer needed process registry information.	*/
	if (record_handle_list_size > 0)
		{
		op_prg_list_remove (proc_rec_handle_list_ptr, OPC_LISTPOS_HEAD);
		}
	
	if (module_id <= 0)
		FRET (OPC_OBJID_INVALID);
	
	/* Free the list.	*/
	op_prg_mem_free (proc_rec_handle_list_ptr); 

	FRET (module_id);
	}

MPLS_EXPORT Boolean
mpls_support_check_if_dynamic_lsp (Objid lsp_objid)
	{
	Boolean 						dynamic_lsp 				= OPC_FALSE;
	MplsT_Path_Info*				path_info_ptr 				= OPC_NIL;
	MplsT_Path_Attrs*				path_attrs_ptr				= OPC_NIL;
	
	FIN (mpls_support_check_if_dynamic_lsp (Objid lsp_objid));
	
	/* Get the LSp path Info 											*/
	path_info_ptr = mpls_support_lsp_info_get_from_objid (lsp_objid);
	
	/* Get the Path attribute for this LSP								*/
	path_attrs_ptr = (MplsT_Path_Attrs*) path_info_ptr->path_attrs;

	/* check if this node is starting node for any Dynamic LSps			*/
	if ((path_attrs_ptr->lsp_type  == MplsC_Lsp_Type_Dyn_Elsp) ||
	   	(path_attrs_ptr->lsp_type  == MplsC_Lsp_Type_Dyn_Llsp))
		{
		dynamic_lsp = OPC_TRUE;
		}
	
	FRET (dynamic_lsp);
	}

MPLS_EXPORT char*
mpls_support_egress_node_name_get (char* lsp_name)
	{
	MplsT_Path_Info*		path_info_ptr 				= OPC_NIL;
	MplsT_Path_Attrs*		path_attrs_ptr				= OPC_NIL;
	MplsT_Hop_Info*			last_hop_info_ptr			= OPC_NIL;
	int						list_size 					= 0;
	
	/* This function returns the egress node name for passed LSP		*/
	FIN (mpls_support_egress_node_name_get (char* traversing_lsp_name));
	
	/* Get the LSp path Info 											*/	
	path_info_ptr = mpls_support_lsp_info_get_from_name (lsp_name);
	
	/* Get the Path attribute for this LSP								*/
	path_attrs_ptr = (MplsT_Path_Attrs*) path_info_ptr->path_attrs;

	/* Get the number of hops for this LSP							*/
	list_size = op_prg_list_size (path_info_ptr->path_details_lptr);
	
	/* Get the last hop info									*/
	last_hop_info_ptr = (MplsT_Static_Hop_Info*) op_prg_list_access (path_info_ptr->path_details_lptr, (list_size - 1));
	
	FRET (last_hop_info_ptr->node_name);	
	}

MPLS_EXPORT void
mpls_support_dummy_proc ()
	{
	FIN (mpls_support_dummy_proc ());
	
	printf ("<In MPLS Support> Dummy Proc for IGP Inform called for LSP at %f.\n", op_sim_time ());
	FOUT;
	}


MPLS_EXPORT int
mpls_support_rc_bit_num_get (Objid node_id, char* rc_string)
	{
	int 							bit_num 				= 0;
	Objid 							mps_params_comp_objid;
	Objid 							mpls_params_row_objid;
	Objid 							rc_config_objid;
	Objid							current_row_objid;
	char							ith_rc_name [256];
	int								rc_bit_num 				= 0;
	int								num_rc 					= 0;
	int								index_i 				= 0;
	
	FIN (mpls_support_rc_bit_num_get (Objid node_id, char* rc_string));
		
	/* Get objid of Resource class config attribute 					*/
	op_ima_obj_attr_get (node_id, "MPLS Parameters", &mps_params_comp_objid);
	mpls_params_row_objid = op_topo_child (mps_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (mpls_params_row_objid, "Resource Class Configuration", &rc_config_objid);
			
	/* Find the number of rows in the RC Config 						*/
	num_rc = op_topo_child_count (rc_config_objid, OPC_OBJTYPE_GENERIC);
			
	/* Loop through the number of rcs configured for this LSP			*/
	for (index_i = 0; index_i < num_rc; index_i++)
		{
		/* Get the objid of the current row								*/
		current_row_objid = op_topo_child (rc_config_objid, OPC_OBJTYPE_GENERIC, index_i);
		
		/* Get route name 												*/
		op_ima_obj_attr_get (current_row_objid, "Name", ith_rc_name);	  	
		
		/* Get specification type 										*/
		op_ima_obj_attr_get (current_row_objid, "Bit Number", &rc_bit_num);
		
		/* If Bit Num specified is more then 31 the set it to 31.		*/
		/* As bit num can be only from 0 to 31							*/
		if (rc_bit_num > 31)
			rc_bit_num = 31;
		
		/* If we found the desired resource class then get the 			*/
		/* corresponding Bit number										*/
		if (strcmp (ith_rc_name, rc_string) == 0)
			{
			bit_num = rc_bit_num;
			break;
			}		
		}
	
	FRET (bit_num);
	}


MPLS_EXPORT void
mpls_support_iface_mpls_info_set (Objid node_id, List* PRG_ARG_UNUSED (interface_table_lptr), IpT_Rte_Module_Data* ip_module_data_ptr)
	{
	Objid 								mps_params_comp_objid;
	Objid 								mpls_params_row_objid;
	Objid								mpls_interface_objid;
	char								supported_rc_string [2560];
	char								ith_iface_name [256];
	int									intf_index, num_ip_intf;
	int 								rc_string_bits;
	Boolean								iface_status			= OPC_FALSE;
	int									iface_te_cost			= 0;
	IpT_Interface_Info*					ith_ip_iface_info_ptr	= OPC_NIL;	
	Boolean								node_mpls_status		= OPC_FALSE;		
	IpT_Intf_Name_Objid_Table_Handle	mpls_intf_objid_lookup_table	= IpC_Intf_Name_Objid_Table_Invalid;

	
	FIN (mpls_support_iface_mpls_info_set (Objid node_id));

	/* If MPLS Parameters does not exit then do not process anymore				*/
	if (op_ima_obj_attr_exists (node_id, "MPLS Parameters") == OPC_FALSE)
		FOUT;
	
	/* If Trace is enabled then print the message about Parsing start			*/
	if (op_prg_odb_ltrace_active ("mpls_parse"))
		op_prg_odb_print_major ("Parsing MPLS information", OPC_NIL);
			
	/* Get objid of of interface information table								*/
	op_ima_obj_attr_get (node_id, "MPLS Parameters", &mps_params_comp_objid);
	mpls_params_row_objid = op_topo_child (mps_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get Node's MPLS Status 													*/
	op_ima_obj_attr_get (mpls_params_row_objid, "Status", &node_mpls_status);
	
	/* Build the lookup table for all the interface objids. This will be used	*/
	/* to determine the objid for a given interface (name), and attributes for	*/
	/* that interface will be read.												*/		
	mpls_intf_objid_lookup_table = 
				ip_rte_proto_intf_attr_objid_table_build (mpls_params_row_objid);
	
	/* Get the number of IP Interface Objects.			*/
	num_ip_intf = ip_rte_num_interfaces_get (ip_module_data_ptr);
	
	/*	The underlying code fragment loops through all the active IP		*/
	/*	interfaces that are running MPLS and finds the  corresponding 		*/
	/*	entry in the MPLS interface table. 									*/
	for (intf_index = 0; intf_index < num_ip_intf; intf_index++)
		{
		ith_ip_iface_info_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, intf_index);

		/* Get the current interface object id. 							*/
		mpls_interface_objid = ip_rte_proto_intf_attr_objid_table_lookup (
								mpls_intf_objid_lookup_table,ith_ip_iface_info_ptr);

		if (mpls_interface_objid == OPC_OBJID_INVALID)
			continue;
		
		/* Make Sure that MPLS is enabled on this node							*/
		if (node_mpls_status == OPC_TRUE)
			{
			/* Get Interface Status 											*/
			op_ima_obj_attr_get (mpls_interface_objid, "Status", &iface_status);
			}
		else
			{
			/* MPLS Is not enabled on this node so iface will not support MPLS	*/
			iface_status = node_mpls_status;
			}
		
		/* Get route name 														*/
		op_ima_obj_attr_get (mpls_interface_objid, "Name", ith_iface_name);	  	

		/* Get Interface's TE link cost											*/
		op_ima_obj_attr_get (mpls_interface_objid, "TE Link Cost", &iface_te_cost);
		
		/* Get Resource classes supported by this Interface						*/
		op_ima_obj_attr_get (mpls_interface_objid, "Supported Resource Classes", supported_rc_string);
		
		/* Get the Supported Resource Class string bits							*/
		rc_string_bits = mpls_support_resource_class_bit_string_get (supported_rc_string, node_id);
			
		/* Ceck for validity of this interface									*/
		if (ith_ip_iface_info_ptr != OPC_NIL)
			{
			/* Allocate memory for MPLS info for this interface					*/
			ith_ip_iface_info_ptr->mpls_info_ptr = (IpT_Iface_Mpls_Info*) 
				op_prg_mem_alloc (sizeof (IpT_Iface_Mpls_Info));
			
			/* Set Interface' MPLS Status 										*/
			ith_ip_iface_info_ptr->mpls_info_ptr->iface_mpls_status = iface_status;
				
		   	ith_ip_iface_info_ptr->mpls_info_ptr->te_cost = iface_te_cost;
			
			/* Initialize the supported resource class on this interface		*/
			ith_ip_iface_info_ptr->mpls_info_ptr->supported_resource_class &= 0;
			
			/* Now store the supported resource class bit strings for this iface*/
			ith_ip_iface_info_ptr->mpls_info_ptr->supported_resource_class |= rc_string_bits;

			/* If trace is enabled then print the appropriate information		*/
			if (op_prg_odb_ltrace_active ("mpls_parse"))
				{
				char	msg [128];
				/* Print the message about MPLS is enabled or not on this iface	*/
				if (iface_status)
					sprintf (msg, "MPLS status on interface [%s] = Enabled", ith_iface_name);
				else
					sprintf (msg, "MPLS status on interface [%s] = Disabled", ith_iface_name);
				
				op_prg_odb_print_major (msg, OPC_NIL);
				sprintf (msg, "RC on %s: %d\n", ith_iface_name, rc_string_bits);
				op_prg_odb_print_major (msg, OPC_NIL);
			
				}
			}
		else
			{
			/* If trace is enabled then print the appropriate information		*/
			if (op_prg_odb_ltrace_active ("mpls_parse"))
				{
				char	msg [128];
				
				/* Print the information about iface that could not be parsed	*/
				sprintf (msg, "MPLS information not parsed for interface [%s]", ith_iface_name);
				op_prg_odb_print_major (msg, OPC_NIL);
				}
			}
		}
	
	/* Destroy the lookup table since we no longer need it.	*/
	ip_rte_proto_intf_attr_objid_table_destroy (mpls_intf_objid_lookup_table);

	FOUT;
	}

MPLS_EXPORT IpT_Mpls_Info*
mpls_support_mpls_info_create ()
	{
	IpT_Mpls_Info*			mpls_info_ptr = OPC_NIL;
	
	/* This function creates and initialize the structure for IpT_Mpls_Info		*/
	FIN (mpls_support_mpls_info_create ());
	
	mpls_info_ptr = (IpT_Mpls_Info*) op_prg_mem_alloc (sizeof (IpT_Mpls_Info));
	
	/* Initialize the contents of Mpls Info data								*/
	mpls_info_ptr->igp_shortcut_lsps_lptr 	= OPC_NIL;
	mpls_info_ptr->fecs_lptr				= op_prg_list_create ();
		
	FRET (mpls_info_ptr);
	}

MPLS_EXPORT int
mpls_support_resource_class_bit_string_get (char* rc_string, Objid node_id)
	{
	int 					rc_string_bits			= 0;
	List*					rc_string_lptr;
	char*					ith_string;
	int						string_index, bit_num;
	long int				temp_rc_string_bits;
	
	FIN (mpls_support_resource_class_bit_string_get (char* rc_string, Objid node_id));
	
	/* Initialize the temp bit streams										*/
	rc_string_bits = rc_string_bits & 0;
	
	/* If the bit-string is set to 'None' (symbol-map value for unspecified)*/
	/* then the resource class bits will correspond to zero.				*/
	if (strcmp (rc_string, "None") == 0)
		FRET (rc_string_bits);
		
	/* Check if string is a hexadecimal value								*/
	if ((strncmp (rc_string, "0x", 2) == 0) ||
		(strncmp (rc_string, "0X", 2) == 0))
		{
		/* The Resource classes are specified in hexadecimel value			*/
		/* but are not specified as comma seperated strings. Thus 			*/
		/* convert the specified hexadecimel values to long values			*/
		
		/* Convert string to long int										*/
		temp_rc_string_bits = strtol (rc_string, OPC_NIL, 16);
		
		/* Convert long int to int											*/
		rc_string_bits = (int) temp_rc_string_bits;
		}
	else
		{
		/* The Resource classes are not specified in hexadecimel value		*/
		/* but are specified as comma seperated strings. thus parse the 	*/
		/* specified string													*/
				
		/* Decompose RC String to get the comma seperated values			*/
		rc_string_lptr = (List *) op_prg_str_decomp (rc_string, ",");
		
		/* Loop through the support RC string and set the corresponding bit	*/
		for (string_index = 0; string_index < op_prg_list_size (rc_string_lptr); string_index++)
			{
			/* Get the ith string configured								*/	
			ith_string = (char*) op_prg_list_access (rc_string_lptr, string_index);
			
			/* Get the bit corresponding to this string						*/
			bit_num = mpls_support_rc_bit_num_get (node_id, ith_string);
			
			/* "OR" the left shift one bit with string a bits. This will set*/
			/* the desired bit												*/
			rc_string_bits |= 1 << bit_num;
			}
		
		/* Free the list													*/
		if (rc_string_lptr != OPC_NIL)
			{
			/* Free the members of the list									*/
			op_prg_list_free (rc_string_lptr);
			
			/* Free the list itself 										*/
			op_prg_mem_free (rc_string_lptr);
			}
		}
			
	FRET (rc_string_bits);
	}

MPLS_EXPORT void
mpls_support_ldp_fec_tlv_free (MplsT_LDP_TLV_FEC* fec_tlv_ptr)
	{
	/** Frees up the memory allocated for FEC TLV			**/
	FIN (mpls_support_ldp_fec_tlv_free (MplsT_LDP_TLV_FEC* fec_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (fec_tlv_ptr != OPC_NIL)
		{
		/* Free the FEC list inside FEC TLV					*/
		if (fec_tlv_ptr->fecs_lptr != OPC_NIL)	
			{
			op_prg_mem_free (fec_tlv_ptr->fecs_lptr);
			}
		
		/* Now free up the FEC TLV							*/
		op_prg_mem_free (fec_tlv_ptr);
		}

	FOUT;
	}

MPLS_EXPORT void
mpls_support_ldp_er_tlv_free (MplsT_LDP_TLV_ER* er_tlv_ptr)
	{
	
	MplsT_LDP_TLV_ER_Hop*		er_tlv_hop_ptr	= OPC_NIL;
	
	/** Frees up the memory allocated for ER TLV			**/
	FIN (mpls_support_ldp_er_tlv_free (MplsT_LDP_TLV_ER* er_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (er_tlv_ptr != OPC_NIL)
		{
		/* Free the Route list inside ER TLV				*/
		if (er_tlv_ptr->routes_lptr != OPC_NIL)	
			{
			/* Free the elements inside the list.	*/
			while (op_prg_list_size (er_tlv_ptr->routes_lptr) > 0)
				{
				er_tlv_hop_ptr = (MplsT_LDP_TLV_ER_Hop *) op_prg_list_remove (er_tlv_ptr->routes_lptr, OPC_LISTPOS_HEAD);
				
				if (OPC_NIL != er_tlv_hop_ptr->link_name)
					op_prg_mem_free (er_tlv_hop_ptr->link_name);
				
				op_prg_mem_free (er_tlv_hop_ptr);
				}			
			op_prg_mem_free (er_tlv_ptr->routes_lptr);
			}
		
		/* Now free up the ER TLV							*/
		op_prg_mem_free (er_tlv_ptr);
		}
	FOUT;
	}


MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_request_free (MplsT_CR_LDP_TLV_Label_Request_Opt* optional_params_tlv_ptr)
	{
	/** Frees up the memory allocated for MPLS CR-LDP Label Request	**/
	FIN (mpls_support_cr_ldp_tlv_label_request_free (optional_params_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (optional_params_tlv_ptr != OPC_NIL)
		{
		/* Free the members of the TLV first 				*/
		if (optional_params_tlv_ptr->fec_tlv != OPC_NIL)
			{
			/* Free the FEC TLV								*/
			mpls_support_ldp_fec_tlv_free (optional_params_tlv_ptr->fec_tlv);
			}

		/* Free the members of the TLV fiirst 				*/
		if (optional_params_tlv_ptr->er_tlv != OPC_NIL)
			{
			/* Free the ER TLV								*/
			mpls_support_ldp_er_tlv_free (optional_params_tlv_ptr->er_tlv);
			}

		/* Now free up the OPtional Params TLV				*/
		op_prg_mem_free (optional_params_tlv_ptr);
		}

	FOUT;
	}

MPLS_EXPORT void
mpls_support_lsp_id_free (MplsT_LSP_Identifier* lsp_id_ptr)
	{
	/** Frees up the memory allocated for MPLS LSP ID		**/
	FIN (mpls_support_lsp_id_free (MplsT_LSP_Identifier* lsp_id_ptr));
	
	/* Make sure that we have a valid LSP ID				*/
	if (lsp_id_ptr != OPC_NIL)
		{
		/* Free the members of the ID first 				*/
		if (lsp_id_ptr->lsp_name != OPC_NIL)
			{
			/* Free the LSP Name							*/
			op_prg_mem_free (lsp_id_ptr->lsp_name);
			}

		/* Now free up the LSP ID							*/
		op_prg_mem_free (lsp_id_ptr);
		}

	FOUT;
	}


MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_mapping_free (MplsT_CR_LDP_TLV_Label_Mapping_Mand* label_map_mand_tlv_ptr)
	{
	/** Frees up the memory allocated for Label Map Mandatory TLV	**/
	FIN (mpls_support_cr_ldp_tlv_label_request_free (label_map_mand_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (label_map_mand_tlv_ptr != OPC_NIL)
		{
		/* Free the members of the TLV first 				*/
		if (label_map_mand_tlv_ptr->fec_tlv != OPC_NIL)
			{
			/* Free the FEC TLV								*/
			mpls_support_ldp_fec_tlv_free (label_map_mand_tlv_ptr->fec_tlv);
			}

		/* Now free up the OPtional Params TLV				*/
		op_prg_mem_free (label_map_mand_tlv_ptr);
		}

	FOUT;
	}

MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_release_free (MplsT_CR_LDP_TLV_Label_Release_Opt* optional_params_tlv_ptr)
	{
	/** Frees up the memory allocated for MPLS CR-LDP Label Release	**/
	FIN (mpls_support_cr_ldp_tlv_label_release_free (optional_params_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (optional_params_tlv_ptr != OPC_NIL)
		{
		/* Free the members of the TLV first 				*/
		if (optional_params_tlv_ptr->lsp_id_ptr != OPC_NIL)
			{
			/* Free the LSP ID								*/
			mpls_support_lsp_id_free (optional_params_tlv_ptr->lsp_id_ptr);
			}

		/* Now free up the OPtional Params TLV				*/
		op_prg_mem_free (optional_params_tlv_ptr);
		}

	FOUT;
	}

MPLS_EXPORT MplsT_LDP_TLV_FEC*
mpls_support_ldp_fec_tlv_copy_create (MplsT_LDP_TLV_FEC* fec_tlv_ptr)
	{
	MplsT_LDP_TLV_FEC* 				new_fec_tlv_ptr = OPC_NIL;
	
	/** Create a copy of FEC TLV							**/
	FIN (mpls_support_ldp_fec_tlv_copy_create (MplsT_LDP_TLV_FEC* fec_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (fec_tlv_ptr != OPC_NIL)
		{
		/* Allocate the new FEC TLV							*/
		new_fec_tlv_ptr = (MplsT_LDP_TLV_FEC*) op_prg_mem_alloc (sizeof (MplsT_LDP_TLV_FEC));
		
		/* Copy the memory to new structure					*/
		op_prg_mem_copy (fec_tlv_ptr, new_fec_tlv_ptr, sizeof (MplsT_LDP_TLV_FEC));
		
		/* Copy the FEC list inside FEC TLV					*/
		if (fec_tlv_ptr->fecs_lptr != OPC_NIL)	
			{
			/* Create the list								*/
			new_fec_tlv_ptr->fecs_lptr = op_prg_list_create ();
			/* Copy the list elements						*/
			op_prg_list_elems_copy (fec_tlv_ptr->fecs_lptr, new_fec_tlv_ptr->fecs_lptr);
			}		
		}
	FRET (new_fec_tlv_ptr);
	}

MPLS_EXPORT MplsT_LDP_TLV_ER*
mpls_support_ldp_er_tlv_copy_create (MplsT_LDP_TLV_ER* er_tlv_ptr)
	{
	MplsT_LDP_TLV_ER* 				new_er_tlv_ptr 	= OPC_NIL;
	MplsT_LDP_TLV_ER_Hop*			hop_ptr			= OPC_NIL;
	MplsT_LDP_TLV_ER_Hop*			new_hop_ptr		= OPC_NIL;
	int								num_hops		= 0;
	int								hop_index		= 0;
	static int						mem_defined		= OPC_FALSE;
	static Pmohandle				er_tlv_hop_pmh;
	static Pmohandle				er_tlv_pmh;
	static Cmohandle				str_cmh;			
	
	/** Create a copy of FEC TLV							**/
	FIN (mpls_support_ldp_er_tlv_copy_create (MplsT_LDP_TLV_ER* er_tlv_ptr));
	
	if (mem_defined == OPC_FALSE)
		{
		er_tlv_pmh = op_prg_pmo_define ("mpls_support: TLV_ER", sizeof (MplsT_LDP_TLV_ER), 8);
		er_tlv_hop_pmh = op_prg_pmo_define ("mpls_support: TLV_ER_Hop", sizeof (MplsT_LDP_TLV_ER_Hop), 16);
		str_cmh = prg_cmo_define ("mpls_support: TLV_ER_Hop link name");
		mem_defined = OPC_TRUE;
		}
	
	/* Make sure that we have a valid TLV					*/
	if (er_tlv_ptr != OPC_NIL)
		{
		/* Allocate the new ER TLV							*/
		new_er_tlv_ptr = (MplsT_LDP_TLV_ER*) op_prg_pmo_alloc (er_tlv_pmh);
		
		/* Copy the memory to new structure					*/
		/* This call will copy all flat elements (int, dbl)	*/	
		op_prg_mem_copy (er_tlv_ptr, new_er_tlv_ptr, sizeof (MplsT_LDP_TLV_ER));
		
		/* Copy the Routes list inside ER TLV					*/
		if (er_tlv_ptr->routes_lptr != OPC_NIL)	
			{
			/* Create the list								*/
			new_er_tlv_ptr->routes_lptr = op_prg_list_create ();
			
			/* Perform a deep copy of each element.	*/
			num_hops = op_prg_list_size (er_tlv_ptr->routes_lptr);
			for (hop_index = 0; hop_index < num_hops; hop_index++)
				{
				hop_ptr = (MplsT_LDP_TLV_ER_Hop *) op_prg_list_access (er_tlv_ptr->routes_lptr, hop_index);
				new_hop_ptr = (MplsT_LDP_TLV_ER_Hop *) op_prg_pmo_alloc (er_tlv_hop_pmh);
				
				new_hop_ptr->L = hop_ptr->L;
				new_hop_ptr->hop_ip_address = ip_address_copy (hop_ptr->hop_ip_address);
				new_hop_ptr->stat_index = hop_ptr->stat_index;
				strcpy (new_hop_ptr->hop_address, hop_ptr->hop_address);
				if (hop_ptr->link_name != OPC_NIL)
					{
					new_hop_ptr->link_name = (char *) prg_cmo_alloc (str_cmh, 
													(strlen (hop_ptr->link_name) + 1) * sizeof (char));
					strcpy (new_hop_ptr->link_name, hop_ptr->link_name);
					}
				else
					{
					new_hop_ptr->link_name = OPC_NIL;
					}
				op_prg_list_insert (new_er_tlv_ptr->routes_lptr, new_hop_ptr, OPC_LISTPOS_TAIL);
				}
			}					
		}
	FRET (new_er_tlv_ptr);
	}

MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Request_Opt*
mpls_support_cr_ldp_tlv_label_request_copy_create (MplsT_CR_LDP_TLV_Label_Request_Opt* optional_params_tlv_ptr)
	{
	MplsT_CR_LDP_TLV_Label_Request_Opt* 	new_optional_params_tlv_ptr = OPC_NIL;
	
	/** Creates a copy for MPLS CR-LDP Label Request		**/
	FIN (mpls_support_cr_ldp_tlv_label_request_copy_create (optional_params_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (optional_params_tlv_ptr != OPC_NIL)
		{
		/* Allocate the memory for new TLV					*/
		new_optional_params_tlv_ptr = (MplsT_CR_LDP_TLV_Label_Request_Opt*) 
										op_prg_mem_alloc (sizeof (MplsT_CR_LDP_TLV_Label_Request_Opt));
			
		/* Copy the memory to new structure					*/
		op_prg_mem_copy (optional_params_tlv_ptr, new_optional_params_tlv_ptr, sizeof (MplsT_CR_LDP_TLV_Label_Request_Opt));
		
		/* Copy the members of the FEC TLV first 			*/
		if (optional_params_tlv_ptr->fec_tlv != OPC_NIL)
			{
			/* Allocate and copy the fec tlv				*/
			new_optional_params_tlv_ptr->fec_tlv = mpls_support_ldp_fec_tlv_copy_create (optional_params_tlv_ptr->fec_tlv);
			}

		/* Copy the members of the ER TLV 	 				*/
		if (optional_params_tlv_ptr->er_tlv != OPC_NIL)
			{
			/* Allocate and copy the er tlv					*/
			new_optional_params_tlv_ptr->er_tlv = mpls_support_ldp_er_tlv_copy_create (optional_params_tlv_ptr->er_tlv);
			}
		}

	FRET (new_optional_params_tlv_ptr);
	}

MPLS_EXPORT MplsT_LSP_Identifier*
mpls_support_lsp_id_copy_create (MplsT_LSP_Identifier* lsp_id_ptr)
	{
	MplsT_LSP_Identifier* 				new_lsp_id_ptr = OPC_NIL;
	
	/** Creates copy for MPLS LSP ID						**/
	FIN (mpls_support_lsp_id_copy_create (MplsT_LSP_Identifier* lsp_id_ptr));
	
	/* Make sure that we have a valid LSP ID				*/
	if (lsp_id_ptr != OPC_NIL)
		{
		/* Allocate the memory for new LSP ID				*/	
		new_lsp_id_ptr = (MplsT_LSP_Identifier*) op_prg_mem_alloc (sizeof (MplsT_LSP_Identifier));
		
		/* Copy the memory to new structure					*/
		op_prg_mem_copy (lsp_id_ptr, new_lsp_id_ptr, sizeof (MplsT_LSP_Identifier));
		
		/* Copy the LSP name				 				*/
		if (lsp_id_ptr->lsp_name != OPC_NIL)
			{
			new_lsp_id_ptr->lsp_name = (char*) op_prg_mem_alloc ((strlen (lsp_id_ptr->lsp_name) + 1) * sizeof (char));
			strcpy (new_lsp_id_ptr->lsp_name, lsp_id_ptr->lsp_name);
			}
		}
	FRET (new_lsp_id_ptr);
	}


MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Mapping_Mand*
mpls_support_cr_ldp_tlv_label_mapping_copy_create (MplsT_CR_LDP_TLV_Label_Mapping_Mand* label_map_mand_tlv_ptr)
	{
	MplsT_CR_LDP_TLV_Label_Mapping_Mand* 	new_label_map_mand_tlv_ptr = OPC_NIL;
	
	/** Creates copy for Label Map Mandatory TLV			**/
	FIN (mpls_support_cr_ldp_tlv_label_request_copy_create (label_map_mand_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (label_map_mand_tlv_ptr != OPC_NIL)
		{
		/* Allocate the memory for the new TLV				*/
		new_label_map_mand_tlv_ptr = (MplsT_CR_LDP_TLV_Label_Mapping_Mand*) 
											op_prg_mem_alloc (sizeof (MplsT_CR_LDP_TLV_Label_Mapping_Mand));
		
		/* Copy the memory to new structure					*/
		op_prg_mem_copy (label_map_mand_tlv_ptr, new_label_map_mand_tlv_ptr, sizeof (MplsT_CR_LDP_TLV_Label_Mapping_Mand));
		
		/* Copy the members of the FEC TLV first 			*/
		if (label_map_mand_tlv_ptr->fec_tlv != OPC_NIL)
			{
			/* Create and Copy the FEC TLV					*/
			new_label_map_mand_tlv_ptr->fec_tlv = mpls_support_ldp_fec_tlv_copy_create (label_map_mand_tlv_ptr->fec_tlv);
			}
		}

	FRET (new_label_map_mand_tlv_ptr);
	}

MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Release_Opt*
mpls_support_cr_ldp_tlv_label_release_copy_create (MplsT_CR_LDP_TLV_Label_Release_Opt* optional_params_tlv_ptr)
	{
	MplsT_CR_LDP_TLV_Label_Release_Opt* 	new_optional_params_tlv_ptr = OPC_NIL;
	
	/** Creates a copy for MPLS CR-LDP Label Release		**/
	FIN (mpls_support_cr_ldp_tlv_label_release_copy_create (optional_params_tlv_ptr));
	
	/* Make sure that we have a valid TLV					*/
	if (optional_params_tlv_ptr != OPC_NIL)
		{
		/* Allocate the memory for new TLV					*/
		new_optional_params_tlv_ptr = (MplsT_CR_LDP_TLV_Label_Release_Opt*) 
										op_prg_mem_alloc (sizeof (MplsT_CR_LDP_TLV_Label_Release_Opt));
		
		/* Copy the memory to new structure					*/
		op_prg_mem_copy (optional_params_tlv_ptr, new_optional_params_tlv_ptr, sizeof (MplsT_CR_LDP_TLV_Label_Release_Opt));
		
		/* Copy the LSP ID of the TLV first 				*/
		if (optional_params_tlv_ptr->lsp_id_ptr != OPC_NIL)
			{
			/* Create and copy the LSP ID					*/
			new_optional_params_tlv_ptr->lsp_id_ptr = mpls_support_lsp_id_copy_create (optional_params_tlv_ptr->lsp_id_ptr);
			}
		}

	FRET (new_optional_params_tlv_ptr);
	}

MPLS_EXPORT void
mpls_support_route_data_init (MplsT_Lsp_State_Info* state_ptr, const char* init_string)
	{
	
	char* first_entry		= OPC_NIL;
	
	/** This function is called by the ingress LER before	**/
	/** sending out the label request. The function 		**/
	/** initializes the list in which oms_rr is going to	**/
	/** record the route.									**/
	
	FIN (mpls_support_route_data_init (state_ptr, init_string));
	
	if (state_ptr->cur_route_data_lptr != OPC_NIL)
		{
		/* Clean any existing list. Such a list will exist	*/
		/* only if an LSP setup has failed. If the LSP is	*/
		/* set up successfully, then this list will have	*/
		/* been cleared up at the time of saving the route	*/
		/* information (by the ingress LER after LSP setup.	*/
		
		op_prg_list_free (state_ptr->cur_route_data_lptr);
		op_prg_mem_free (state_ptr->cur_route_data_lptr);
		}
	state_ptr->cur_route_data_lptr = op_prg_list_create ();
	
	/* The first entry contains data not recorded by oms_rr.	*/
	/* This is typically the source node, dest node, LSP name	*/
	/* LSP ID and the time at which this route is being set up.	*/
	first_entry = (char *) op_prg_mem_alloc ((strlen (init_string) + 1) * sizeof (char));
	strcpy (first_entry, init_string);
	op_prg_list_insert (state_ptr->cur_route_data_lptr, (void *) first_entry,
		OPC_LISTPOS_TAIL);
	
	FOUT;
	}
	
MPLS_EXPORT void
mpls_support_route_data_commit (MplsT_Lsp_State_Info* state_ptr)
	{
	
	/** This function is called by the ingress LER after an	**/
	/** LSP has been set up successfully. The route data	**/
	/** built during this setup phase is saved in the LSP	**/
	/** state.												**/
	
	
	FIN (mpls_support_route_data_commit (MplsT_State_Info* state_ptr));
	
	if (state_ptr->route_data_info_lptr == OPC_NIL)
		state_ptr->route_data_info_lptr = op_prg_list_create ();
	
	op_prg_list_insert (state_ptr->route_data_info_lptr, 
		(void *) state_ptr->cur_route_data_lptr, OPC_LISTPOS_TAIL);
	
	state_ptr->cur_route_data_lptr = OPC_NIL;
	
	FOUT;
	}

MPLS_EXPORT void
mpls_support_route_data_add_for_ldp (Packet* pkptr, const char *rr_str, void* PRG_ARG_UNUSED (state))
	{
	/** This function is the callback used by oms_rr to record routes	**/
	/** From the packet, we get a handle to the LSP that is being		**/
	/** routed, and add the hop information provided by oms_rr to the	**/
	/** current route information. This function will be called for all	**/
	/** packets containing a label request since they have the RR_ENCAP	**/
	/** flag set on them.												**/	
	
	char*						next_entry;
	char*						last_rr_str;
	MplsT_Lsp_State_Info*		lsp_state_ptr;
	MplsT_LSP_Identifier*		request_lsp_id_ptr = OPC_NIL;
	int							message_type;
	
	FIN (mpls_support_route_data_add_for_ldp (pkptr, rr_str, state));

	if (mpls_support_ldp_packet_is_cr_ldp (pkptr) == OPC_TRUE)
		{
		/* Route the record only if we are processing an LDP PDU of		*/
		/* type "Label Request".										*/
		op_pk_nfd_get_int32 (pkptr, "Message Type", &message_type);
		if (message_type == MplsC_Ldp_Label_Request)
			{
			/* Get lsp id from the packet 								*/
			op_pk_nfd_access (pkptr, "Mandatory Parameters", &request_lsp_id_ptr);

			/* Check that this LSP id ptr is a valid pointer			*/
			if (request_lsp_id_ptr != OPC_NIL)
				{
				lsp_state_ptr = (MplsT_Lsp_State_Info *) Oms_Path_Support_Path_State_Get (OmsC_Path_Type_Mpls_Lsp, 
																						  request_lsp_id_ptr->lsp_name);
	
				/* Make sure that the current route data list is not	*/
				/* nil.	This can happen if this packet is a				*/
				/* retransmission and the packet of another				*/
				/* transmission completes the route	and removes the		*/
				/* list.												*/
				if (lsp_state_ptr->cur_route_data_lptr != OPC_NIL)
					{
					/* As a final check, make sure that we don't add	*/
					/* a duplicate entry by comparing the last entry in	*/
					/* the list with the current entry. Duplications	*/
					/* can happen if any of the packets encapsulating	*/
					/* the LDP PDU is segmented and these segments		*/
					/* traverse the physical layer at different			*/
					/* transmissions.									*/
					last_rr_str = (char *) op_prg_list_access (lsp_state_ptr->cur_route_data_lptr, OPC_LISTPOS_TAIL);
					if (strcmp (rr_str, last_rr_str) != 0)
						{
						next_entry = (char *) op_prg_mem_alloc ((strlen (rr_str) + 1) * sizeof (char));
						strcpy (next_entry, rr_str);
						op_prg_list_insert (lsp_state_ptr->cur_route_data_lptr, (void *) next_entry, OPC_LISTPOS_TAIL);
						}
					}
				}
			}
		}
	
	FOUT;
	}

MPLS_EXPORT MplsT_FEC
mpls_fec_compute (int tos, int protocol, IpT_Address_Range* src_addr_range_ptr, 
					IpT_Address_Range* dest_addr_range_ptr, int src_port, int dest_port, 
					int in_iface)
	{
	MplsT_FEC	fec_name;
	IpT_Address	src_address;
	IpT_Address	dest_address;

	/** This function computes FEC name based on various **/
	/** configuration parameters.						 **/
	FIN (mpls_fec_compute(int tos,int protocol, int src_address,  int dest_address,
				  int src_port, int dest_port, int in_iface));
	
	fec_name = (char *) op_prg_mem_alloc (512 * sizeof (char));

	if (src_addr_range_ptr == OPC_NIL)
		src_address = ip_address_create ("0.0.0.0");
	else
		src_address = src_addr_range_ptr->address;
			
	if (dest_addr_range_ptr == OPC_NIL)
		dest_address = ip_address_create ("0.0.0.0");
	else
		dest_address = dest_addr_range_ptr->address;
			
	sprintf (fec_name, "%d#%d#%u#%u#%d#%d#%d", tos, protocol, src_address, dest_address,
			src_port, dest_port, in_iface);	
		
	FRET (fec_name);
	}

MPLS_EXPORT void 
mpls_support_new_ftn_add (IpT_Rte_Module_Data* iprmd_ptr, int out_iface, MplsT_NHLFE* nhlfe_ptr,
   	char* fec_name, List* ip_fecs_lptr, double lsp_weight)
	{
	int num_ifaces =  0;
	int in_iface   = -1;
		
	/** This function creates a new FTN entry. **/ 
    FIN (mpls_support_new_ftn_add (<arg>));

    /* If the label space is global, then only one FTN mapping	*/		
	/* is required for the entire node. 						*/
	if (ip_mpls_label_space_is_global (iprmd_ptr))
		{
		mpls_support_ftn_for_igp_shortcut_build (iprmd_ptr,
			0 /* incoming interface does not matter for global label space */,
			nhlfe_ptr, fec_name, ip_fecs_lptr, lsp_weight);
		}
	else
		{
		/* Get the number of Active Interfaces.	*/
        num_ifaces = ip_rte_num_interfaces_get (iprmd_ptr);
			
		/* Loop through all the ifaces. */
		for (in_iface = 0; in_iface < num_ifaces; in_iface++)
			{
			/* Do NOT bind the interface on which the LSP is going out (to prevent loops).	*/
			if (in_iface != out_iface)
				{
				mpls_support_ftn_for_igp_shortcut_build	(iprmd_ptr, in_iface, 
															nhlfe_ptr, 
															fec_name, 
															ip_fecs_lptr, lsp_weight);
				}
			}
		}

	FOUT; 	
	}


MPLS_EXPORT Boolean
mpls_support_lsp_traffic_exists (Objid lsp_objid)
	{
	int                  i, num_classes = 0; 
	Objid                cmpd_objid, row_objid;
	PrgT_Profile_Spec	 bps_profile_spec; 
	PrgT_Profile_Handle  bps_profile_hndl;

	/** This function checks whether there is any  **/ 
	/** traffic configured on the LSP.             **/
    FIN (mpls_support_lsp_traffic_exists (<arg>));

    if (op_ima_obj_attr_exists (lsp_objid, "Traffic Information"))
		{
	    op_ima_obj_attr_get (lsp_objid, "Traffic Information", &cmpd_objid);

		/* Get the number of rows, each row correspons to a traffic class. */
		num_classes = op_topo_child_count (cmpd_objid, OPC_OBJTYPE_GENERIC);

		/* No Traffic Information specified. */
		if (num_classes <= 0)
			{
			FRET (OPC_FALSE);
			}

		/* Loop through the traffic classes */
		for (i = 0; i < num_classes; i++)
			{
			Objid  direction_objid, direction_child_objid;

			row_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, i);

			/* Get the profile spec. */
			op_ima_obj_attr_get (row_objid, "A -> B", &direction_objid);
			direction_child_objid = op_topo_child (direction_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (direction_child_objid, "Traffic Intensity", &bps_profile_spec); 
			
			bps_profile_hndl = prg_profile_load (bps_profile_spec);
		
			if (bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
				{
				/* Unload the bps profile. */
                prg_profile_unload (bps_profile_hndl);

			    FRET (OPC_TRUE);				
				}
			
			/* Unload the bps profile. */
            prg_profile_unload (bps_profile_hndl);
		    }
		}

    FRET (OPC_FALSE);  	
	}

MPLS_EXPORT MplsT_Fec_Info*
mpls_support_fec_info_create (int tos, int protocol, char* src_str_addr_range, 
								char* dest_str_addr_range, int src_port, int dest_port)
	{
	MplsT_Fec_Info*		mpls_fec_info_ptr 	= OPC_NIL;
	List*				addr_range_lptr 	= OPC_NIL;
	char*				addr_component;
	char*				mask_component;
	int					num_components;
	
	FIN (mpls_support_fec_info_create (args));
	
	/* Allocate memory for the fec info structure */
	mpls_fec_info_ptr = (MplsT_Fec_Info *) op_prg_mem_alloc (sizeof (MplsT_Fec_Info));
	
	/* Set FEC Specification attributes */
	mpls_fec_info_ptr->in_iface 	= Unspecified_Int;
	mpls_fec_info_ptr->tos			= tos;
	mpls_fec_info_ptr->protocol		= protocol;
	mpls_fec_info_ptr->src_port		= src_port;
	mpls_fec_info_ptr->dest_port	= dest_port;
		
	/* seperate out the address range into an address and a subnet mask	*/
	/* The seperator is the / character									*/
	addr_range_lptr = op_prg_str_decomp (src_str_addr_range, "/");
	num_components	= op_prg_list_size (addr_range_lptr);
	addr_component  = (char*) op_prg_list_access (addr_range_lptr, OPC_LISTPOS_HEAD);
	
	if (strcmp (addr_component, "0.0.0.0") == 0)
		{
		/* The src address is not used in FEC specification				*/
		}
	else
		{
		/* Create an address range object								*/
		mpls_fec_info_ptr->src_addr_range_ptr = (IpT_Address_Range*) op_prg_mem_alloc 
																	(sizeof (IpT_Address_Range));
		mpls_fec_info_ptr->src_addr_range_ptr->address = ip_address_create (addr_component);
	
		/* Check if there is a second component with the address range	*/
		if (num_components > 1)
			{
			/* THe second component is the address mask, so that a 		*/
			/* range of addresses can be specified						*/
			mask_component = (char*) op_prg_list_access (addr_range_lptr, 1);
			
			/* Create the subnet mask from this mask component			*/	
			mpls_fec_info_ptr->src_addr_range_ptr->subnet_mask = ip_smask_create (mask_component);
			}
		else
			{
			/* Make the mask to be 255.255.255.255						*/
			mpls_fec_info_ptr->src_addr_range_ptr->subnet_mask = ip_address_create ("255.255.255.255");
			}
		}
	
 	/* Free the list memory */
	op_prg_list_free (addr_range_lptr);
	op_prg_mem_free (addr_range_lptr);
	
	/* Repeat the procedure for the destination address range			*/
	/* seperate out the address range into an address and a subnet mask	*/
	/* The seperator is the / character									*/
	addr_range_lptr = op_prg_str_decomp (dest_str_addr_range, "/");
	num_components	= op_prg_list_size (addr_range_lptr);
	addr_component  = (char*) op_prg_list_access (addr_range_lptr, OPC_LISTPOS_HEAD);
	
	if (strcmp (addr_component, "0.0.0.0") == 0)
		{
		/* The dest address is not used in FEC specification				*/
		}
	else
		{
		/* Create an address range object								*/
		mpls_fec_info_ptr->dest_addr_range_ptr = (IpT_Address_Range*) op_prg_mem_alloc 
																(sizeof (IpT_Address_Range));
		mpls_fec_info_ptr->dest_addr_range_ptr->address = ip_address_create (addr_component);
	
		/* Check if there is a second component with the address range	*/
		if (num_components > 1)
			{
			/* THe second component is the address mask, so that a 		*/
			/* range of addresses can be specified						*/
			mask_component = (char*) op_prg_list_access (addr_range_lptr, 1);
			
			/* Create the subnet mask from this mask component			*/	
			mpls_fec_info_ptr->dest_addr_range_ptr->subnet_mask = ip_smask_create (mask_component);
			}
		else
			{
			/* Make the mask to be 255.255.255.255						*/
			mpls_fec_info_ptr->dest_addr_range_ptr->subnet_mask = ip_address_create ("255.255.255.255");
			}
		}
	
	/* Free the list memory */
	op_prg_list_free (addr_range_lptr);
	op_prg_mem_free (addr_range_lptr);
	
	/* Calculate FEC name */	
	mpls_fec_info_ptr->fec_name = mpls_fec_compute (mpls_fec_info_ptr->tos,
									mpls_fec_info_ptr->protocol, 
									mpls_fec_info_ptr->src_addr_range_ptr, 
									mpls_fec_info_ptr->dest_addr_range_ptr,
									mpls_fec_info_ptr->src_port, 
									mpls_fec_info_ptr->dest_port, 
									mpls_fec_info_ptr->in_iface);
	
	FRET (mpls_fec_info_ptr);
	}

MPLS_EXPORT MplsT_Traffic_Trunk*
mpls_support_traffic_trunk_info_create (char* trunk_name, int traffic_class, double mbr, 
											double abr, double mbs, MplsT_TC_Action action, int remark_value)
	{
	MplsT_Traffic_Trunk* 			traf_trunk_ptr 		= OPC_NIL;
	MplsT_Traffic_Profile*			traf_prof_ptr		= OPC_NIL;
	MplsT_Policy_Action* 			policy_action_ptr 	= OPC_NIL;
	
	FIN (mpls_support_traffic_trunk_info_create (args));
	
	/* Allocate memory to store the traffic trunk			*/
	traf_trunk_ptr = (MplsT_Traffic_Trunk*) op_prg_mem_alloc (sizeof (MplsT_Traffic_Trunk));

	/* Allocate required amount of memory to store the 		*/
	/* the trunk name										*/
	traf_trunk_ptr->trunk_name = (char*) op_prg_mem_alloc ((strlen (trunk_name) + 1) * 
																sizeof (char));

	/* Store the trunk name in the allocated space			*/ 
	strcpy (traf_trunk_ptr->trunk_name, trunk_name);

	traf_trunk_ptr->traffic_class = traffic_class;
			
	/* Allocate memory for the traffic profile				*/
	traf_prof_ptr 					= (MplsT_Traffic_Profile*) op_prg_mem_alloc (sizeof (MplsT_Traffic_Profile));
	traf_prof_ptr->max_bit_rate 	= mbr;
	traf_prof_ptr->avg_bit_rate 	= abr;
	traf_prof_ptr->max_burst_size 	= mbs;
	
	/* Store the traffic profile information in the traffic trunk */
	traf_trunk_ptr->traffic_profile_ptr = traf_prof_ptr;
	
	/* Allocate memory for the Policy Actions		*/
	policy_action_ptr = (MplsT_Policy_Action*) op_prg_mem_alloc (sizeof (MplsT_Policy_Action));

	/* Store the policy action information			*/
	policy_action_ptr->action 		= action;
	policy_action_ptr->remark_value = remark_value;
	
	/* Store the policy information in the traffic trunk */
	traf_trunk_ptr->policy_action_ptr = policy_action_ptr;
	
	FRET (traf_trunk_ptr);
	}
