/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_qos_support.ex.c (262993 bytes, 7460 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package		*/
/* IP Queue Management sub-package	*/
/* ip_qos_support.ex.c				*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* ---- (SECTION_ID: Include Directives) ---- 	*/
#include	<ip_qos_support.h>
#include	<ip_rte_support.h>
#include	<ip_qos_notif_log_support.h>
#include	<ip_addr_v4.h>
#include	<ip_acl_support.h>

/* ---- (SECTION_MD : Macro Definitions) ---- */	
/* Macros used by OQS profiles */	
#define	OmsC_Any		-1
#define	OmsC_Drop		 2
#define	OmsC_Unchanged	-1
#define	OmsC_Transmit	 1
#define RSVPC_DEFAULT_BUFFER_SIZE 5000;

/* ---- (SECTION_GV : Global Variables) ---- */	
static Boolean		ip_frag_dropped_msg_print	= OPC_FALSE;

#define	DSCP_Array_Length  22
static const char*	DSCP_array_names[] 	= 
	{"EF", "AF11", "AF12", "AF13", "AF21", 
	 "AF22", "AF23", "AF31", "AF32", "AF33", 
	 "AF41", "AF42", "AF43", "BE", 
	 "CS1", "CS2", "CS3", 
	 "CS4", "CS5", 
	 "CS6/NC1", "CS7/NC2", "Default"};

static const OmsT_Qm_Tos    DSCP_array_values[] 	= 
	{OmsC_Qm_EF, OmsC_Qm_AF11, OmsC_Qm_AF12, OmsC_Qm_AF13, OmsC_Qm_AF21, 
	 OmsC_Qm_AF22, OmsC_Qm_AF23, OmsC_Qm_AF31, OmsC_Qm_AF32, OmsC_Qm_AF33, 
	 OmsC_Qm_AF41, OmsC_Qm_AF42, OmsC_Qm_AF43, OmsC_Qm_Best_Effort,
	 OmsC_Qm_Background, OmsC_Qm_Standard, OmsC_Qm_Excellent_Effort, 
	 OmsC_Qm_Streaming_Multimedia, OmsC_Qm_Interactive_Multimedia, 
	 OmsC_Qm_Interactive_Voice, OmsC_Qm_Tos_Reserved, OmsC_Qm_Best_Effort};


static OmsT_Qm_Property_Definition  IP_QOS_PROPERTY_DEF_INIT;


/* ---- (SECTION_FP: Function Prototypes) ----- */
static void
ip_qos_llq_hier_setup (OmsT_Qm_Info* qm_info, const char* qprofile_name,
	OmsT_Qm_Attributes* attribs_ptr, OmsT_Qm_Attributes* llq_attribs_ptr);

static Compcode
ip_qos_enqueue_index_find (OmsT_Qm_Queue_Pool* qpool_ptr, const IpT_Pkt_Info* pkt_info, 
	int* enq_id_ptr, Packet* pkptr);

static void
	ip_qos_warn (const char* msg_str1);
static void
	ip_qos_error (const char* msg_str1, const char* msg_str2);

static Boolean
ip_qos_criteria_match (OmsT_Qm_Property_Definition match_def, const IpT_Pkt_Info* pkt_info);
static Boolean
ip_qos_criteria_match_compatibility (OmsT_Qm_Global_Config_Classifier class_def, const IpT_Pkt_Info* pkt_info);
static Boolean
ip_qos_port_number_match (const IpT_Pkt_Info* pkt_info, short ref_port_number);
static Boolean
ip_qos_class_name_match (OmsT_Qm_Class_Map class_map, const IpT_Pkt_Info* pkt_info);

static 	OmsT_Qm_Classifier_Criteria
ip_qos_match_definition_get (Objid prop_objid, Objid value_objid, 
	const char* property_attr_name, const char* property_operator_attr_name,
	const char* property_value_attr_name, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr);

static OmsT_Qm_Classifier_Criteria
ip_qos_class_map_definition_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	char* class_map_name, Objid qos_attr_objid);

static OmsT_Qm_Property_Definition
ip_qos_property_definition_get (Objid prop_objid, Objid value_objid,
	const char* property_attr_name, const char* property_operator_attr_name,
	const char* property_value_attr_name, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr);

static void
ip_qos_iface_info_process (Objid qos_attr_objid, Objid iface_objid, List * qos_ifaces_lptr, 
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, List * policies_lptr, Boolean is_subiface);

static void
ip_qos_iface_attribute_sort (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid qos_attr_objid, 
	Objid qos_scheme_objid, List * policies_lptr);

static void
ip_qos_policy_process (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid traf_policies_objid, 
	IpT_QoS_Mechanism_Info * qos_mechanism_info_ptr, List * policies_lptr); 

static void
ip_qos_iface_profiles_create (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, 
	IpT_QoS_Iface_Config ** qos_iface_config_pptr, 
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid qos_attr_objid);

static IpT_QoS_Profiles_Dbase* 
ip_qos_profiles_database_create (IpT_Rte_Module_Data * module_data_ptr);	

static void
ip_qos_local_profiles_memory_free (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, List * policies_lptr);

static void
ip_qos_profiles_list_mem_free (List * profiles_lptr, IpT_QoS_List_Type type);

static void
ip_qos_iface_qos_info_destroy (IpT_QoS_Iface_Info * iface_qos_info_ptr);

static void
ip_qos_llq_parameters_finalize (double total_bandwidth, OmsT_Qm_Attributes * llq_attribs_ptr);

static void
ip_qos_queuing_weights_recalculate (double total_bandwidth, double mtu, OmsT_Qm_Attributes *  qm_attr_ptr, 
	OmsT_Qm_Queuing_Scheme queuing_scheme);

static void *
ip_qos_profile_dbase_access (char * profile_name, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Profile_Type profile_type, IpT_Queuing_Scheme queueing_type, 
	IpT_QoS_Mechanism_Info * red_info_ptr);

static void 
ip_qos_profile_dbase_entry_add (char * profile_name, void * profile_ptr, void * llq_profile_ptr, 
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, IpT_QoS_Profile_Type profile_type, 
	IpT_Queuing_Scheme queueing_type, IpT_QoS_Mechanism_Info * red_info_ptr);

static IpT_QoS_Profile_Entry*
ip_qos_profile_dbase_entry_create (char* profile_name, void* profile_ptr);

static OmsT_Qm_Attributes *
ip_qos_profile_q_configs_copy (OmsT_Qm_Attributes * qm_attr_ptr);

static Objid
ip_qos_profile_objid_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	char* profile_name, Objid qos_scheme_objid, const char* profile_objid_attr_name);

static void *
ip_qos_red_profile_get (Objid qos_attr_objid, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, 
	IpT_QoS_Mechanism_Info * red_info_ptr, Boolean * red_from_policy_ptr);

static void 
ip_qos_red_profile_attach (OmsT_Qm_IP_Queue_Configuration * qconfig_ptr, OmsT_Qm_RED_Queue_Params * red_params_ptr,
	OmsT_Qm_RED_Queue_Params ** red_policy_pptr, List * red_policy_lptr, char * match_class_name);

static OmsT_Qm_Attributes *
ip_qos_fifo_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, IpT_QoS_Mechanism_Info * red_info_ptr,
	Objid qos_attr_objid);

static OmsT_Qm_Attributes *
ip_qos_cq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr,
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid);

static OmsT_Qm_Attributes *
ip_qos_wfq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr,
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid);

static OmsT_Qm_Attributes *
ip_qos_xxrr_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr,
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid);

static OmsT_Qm_Car_Profile*
ip_qos_policer_profile_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	IpT_QoS_Mechanism_Info* qos_mechanism_ptr, Objid qos_attr_objid);

static OmsT_Qm_Cos_Definition
ip_qos_policer_profile_parse (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr,
	Objid ith_def_objid, Boolean is_profile_from_policy, 
	OmsT_Qm_Classifier_Criteria classifier_criteria);

static void
ip_qos_forwarding_classes_parse (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr);

static OmsT_Qm_Marking_Information *
ip_qos_marking_info_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, List* marking_list_ptr, Objid qos_attr_objid);

static OmsT_Qm_Attributes *
ip_qos_pq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, IpT_QoS_Mechanism_Info * red_info_ptr, 
	Objid qos_attr_objid);

static OpT_Packet_Size
ip_qos_pk_info_get (Packet* pkptr, int incoming_interface, IpT_Dgram_Fields* pk_fd_ptr, IpT_Pkt_Info * pkt_info );

static OmsT_Qm_Tos 
ip_qos_tos_from_name_get (char * value_name, OmsT_Qm_Values_Table *  table_ptr);

static short
ip_qos_q_number_from_fw_class_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, char * fw_class_name);

static Boolean 
ip_qos_tos_match (short match_value, OmsT_Qm_Property_Definition property);

static Boolean 
ip_qos_precedence_match (short match_value, OmsT_Qm_Property_Definition property);

static Boolean
ip_qos_global_iface_index_match (int iface_index, int match_iface);

static int
ip_qos_is_intf_congested (double buffer_capacity, double current_buffer_size); 

static int 
ip_qos_is_llq_under_limit (OmsT_Qm_Queue_Info* q_info_ptr, OmsT_Qm_IP_Queue_Configuration *llq_attribs_ptr, 
	int packet_size_bytes);

EXTERN_C_BEGIN
static int
ip_qos_profiles_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b);

static int
ip_qos_marking_class_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b);
EXTERN_C_END

/* ---- (SECTION_EF: External Functions) ----- */
OMSC_EXPORT Boolean
Ip_Qos_Car_Policy_Limit (Packet* pkptr, int incoming_interface, 
	OmsT_Qm_Car_Profile* car_profile, OmsT_Qm_Car_Information* car_info)
	{
	IpT_Dgram_Fields*   pk_fd_ptr;
	int					cos;
	OpT_Packet_Size 	packet_size; 
	int					num_cos;
	Boolean				traffic_exceed = OPC_FALSE;
	double				extended_burst_size, potential_actual_debt;
	double				potential_compounded_debt;	
	Boolean				match_found = OPC_FALSE;
	OmsT_Qm_Action_Definition 		action_def;
	OmsT_Qm_Property_Definition 	match_def = IP_QOS_DEFAULT_PROPERTY;
	OmsT_Qm_Cos_Definition			cos_def;
	IpT_Pkt_Info					pkt_info;
	
	
	/** This function applies the CAR (Commited Access Rate)	**/
	/** interface policy. It returns whether a packet should	**/
	/** be dropped or not.										**/
	/** CAR limits bandwidth to a specified subrate for each	**/
	/** class of service (COS). Classes of service are defined	**/
	/** on application basis, incoming port or TOS. Classes of	**/
	/** Service based on application requires no fragmentation.	**/
	FIN (Ip_Qos_Car_Policy_Limit (pkptr, incoming_interface, car_profile, car_info));

	/* Get the packet Field.	*/
	if (op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr) == OPC_INT_INVALID)
		ip_qos_error ("<Ip_QoS_Car_Policy_Limit>", "Unable to get the packet field");

	/* Initialize the packet info. */
	ip_qos_pk_info_init (&pkt_info);
	
	/* Get packet information to be used for classification purposes */
    packet_size = ip_qos_pk_info_get (pkptr, incoming_interface, pk_fd_ptr, &pkt_info);
		
	/* Get the number of COS.	*/
	num_cos = car_profile->number_of_cos;

	/* Loop through all the COS policies and find a match.	*/
	for (cos = 0; cos < num_cos; cos ++)
		{
		/* Give a warning when the application type criterion is used	*/
		/* whereas the packet is fragmented. The warning is only given	*/
		/* given once.													*/
		
		/* Classify packets based on match criteria */
		match_found = OPC_FALSE; 
		cos_def = car_profile->cos_definition [cos];
		
		/* Match criteria specified as single match property under local profiles 	*/
		/* but specified as combination of many criteriae under global config.		*/
		if (cos_def.classifier_criteria.classifier_type == OmsC_Qm_Classifier_Single_Match_Property)
			{
			match_def = cos_def.classifier_criteria.classifier_definition.match_definition;
			match_found = ip_qos_criteria_match (match_def, &pkt_info);
			}
		else if (cos_def.classifier_criteria.classifier_type == OmsC_Qm_Classifier_Global_Config)
			{
			int i;
			OmsT_Qm_Class_Map class_map;
			
			class_map = cos_def.classifier_criteria.classifier_definition.class_map;
			
			/* Class-maps for global CAR will always have THREE property 	*/
			/* definitions and all three have to match. 				    */
			for (i = 0; i < 3; i++)
				{
				match_def = class_map.property_definition_tbl [i];
				
				if (match_def.property == OmsC_Qm_Incoming_Interface) 
					{
					match_found = ip_qos_global_iface_index_match (incoming_interface, 
						match_def.value.incoming_intf);
					}
				else
					{
					match_found = ip_qos_criteria_match (match_def, &pkt_info);
					}
								
				if (!match_found)
					break;
				}
			}
		else if (cos_def.classifier_criteria.classifier_type == OmsC_Qm_Classifier_Class_Map)
			{
			OmsT_Qm_Class_Map class_map;
			int i;

			class_map = cos_def.classifier_criteria.classifier_definition.class_map;
			
			/* Try to match on the class name. */ 
			match_found = ip_qos_class_name_match (class_map, &pkt_info);
			
			if ((match_found == OPC_FALSE) && (pkt_info.class_name == OPC_NIL))
				{
			    /* Try to match on the class classification criteria. */ 
				for (i = 0; i < class_map.num_of_match_props; i++)
					{
					match_found = ip_qos_criteria_match (class_map.property_definition_tbl [i], &pkt_info);
				
					if ((class_map.match_type == OmsC_Qm_Match_Any) && match_found)
						break;
				
					if ((class_map.match_type == OmsC_Qm_Match_All) && !match_found)
						break;
					}
				}
			}
			
				
		if (match_found)			
			{
			/* The packet belongs to a specified COS in the profile.	*/
			if (op_prg_odb_ltrace_active ("car"))
				{
				char	tmp_str [256];
				sprintf (tmp_str, "CAR scheme [%s] executed on CoS definition [%d]",
					car_profile->name, cos);
				op_prg_odb_print_major (tmp_str, OPC_NIL);
				}
			
			/* Sanity check. */
			if (car_profile->cos_definition [cos].average_rate < 0.0)
				break;
			
			/* Update the token bucket for this COS.	*/
			car_info [cos].bucket_size = car_info [cos].bucket_size + car_profile->cos_definition [cos].average_rate *
				(op_sim_time () - car_info [cos].last_update_time);
		
			/* Store the time at which the token bucket	*/
			/* has been last updated.					*/
			car_info [cos].last_update_time = op_sim_time ();
			
			/* Update the potential debt for this flow.	*/
			if (car_info [cos].actual_debt > 0)
				{
				/* The flow has a debt. Tokens will first try to reduce this debt	*/
				/* before filling the bucket.										*/
				if (car_info [cos].bucket_size >= car_info [cos].actual_debt)
					{
					/* There are enough tokens to fullfill the debt.	*/
					car_info [cos].bucket_size -= car_info [cos].actual_debt;
					car_info [cos].actual_debt = 0;
					}
				else
					{
					/* The debt can be reduced.	*/
					car_info [cos].actual_debt -= car_info [cos].bucket_size;
					car_info [cos].bucket_size = 0;
					}
				}
			
			/* Drop some tokens if the bucket is full.	*/
			if (car_info [cos].bucket_size > ((double) car_profile->cos_definition [cos].normal_burst_size))
				{
				car_info [cos].bucket_size = (double) car_profile->cos_definition [cos].normal_burst_size;
				}

			/* Check whether there are enough tokens in the bucket. If not, the flow	*/
			/* will borrow packets up to the extended burst value.						*/
			if ((double) packet_size < car_info [cos].bucket_size)
				{
				/* There are enough tokens in the bucket.	*/	
				
				/* Update the bucket size.  */
				car_info [cos].bucket_size = car_info [cos].bucket_size - packet_size;
				
				/* The traffic is conforming.	*/
				traffic_exceed = OPC_FALSE;
				}
			else
				{
				/* There are not enough tokens in the bucket. The packet will try to	*/
				/* borrow some tokens up to the extended burst size.					*/

				/* Compute the extended burst size.	*/
				extended_burst_size = (double) (car_profile->cos_definition [cos].excess_burst_size -
										car_profile->cos_definition [cos].normal_burst_size);
				
				/* Compute the debt for this flow if it borrows some tokens.	*/
				potential_actual_debt = car_info [cos].actual_debt + packet_size - car_info [cos].bucket_size;
				potential_compounded_debt += potential_actual_debt;
				
				if ((potential_actual_debt > extended_burst_size) || 
					(potential_compounded_debt > extended_burst_size))
					{
					/* The packet is not allowed to borrow tokens	*/
					/* because its COS has already a big debt.		*/

					/* The coumpounded debt is set to zero.	*/
					car_info [cos].compounded_debt = 0;
					
					/* The packet exceeds the extended burst size.	*/
					traffic_exceed = OPC_TRUE;
					}
				else
					{
					/* The packet is allowed to borrow some tokens.	*/
					car_info [cos].bucket_size = 0;
					car_info [cos].actual_debt = potential_actual_debt;
					car_info [cos].compounded_debt += car_info [cos].actual_debt;
			
					/* The traffic doesn't exceed the extended burst size yet.	*/
					traffic_exceed = OPC_FALSE;
					}
				}

			/* Obtain action configuration information */
			if (!traffic_exceed)
				{
				/* The packet is conforming.	*/
				action_def = car_profile->cos_definition [cos].action_definition_table [OmsC_Rate_Limit_Conform];
				}
			else
				{
				/* The packet is not conforming.	*/
				action_def = car_profile->cos_definition [cos].action_definition_table [OmsC_Rate_Limit_Exceed];
				}
			
			/* Drop the packet if specified */
			if (action_def.action == OmsC_Action_Drop) 
				FRET (OPC_TRUE);
			
			if (action_def.set_property.value.tos != OMSC_UNASSIGNED)
				{
				/* Set the packet property as specified.	*/
				if (action_def.set_property.property == OmsC_Qm_Dscp)
					{
					/* Set the new DSCP in the packet header.  */
					pk_fd_ptr->tos = action_def.set_property.value.tos;
					}
				else if (action_def.set_property.property == OmsC_Qm_Ip_Precedence)
					{
					/* Set new precedence value in packet header */
					pk_fd_ptr->tos = IP_PREC_COMPONENT_SET (pk_fd_ptr->tos,
						action_def.set_property.value.tos);
					}
				}
				
			if (action_def.action == OmsC_Action_Transmit) 
				{
				/* The packet is transmitted.	*/
				FRET (OPC_FALSE); 
				}
			else if (action_def.action == OmsC_Action_Continue)
				{
				/* Continue and execute next CAR policy */
				continue;
				}
			}
		}

	/* The packet does not match any COS.	*/
	FRET (OPC_FALSE);
	}

OMSC_EXPORT void
Ip_Qos_Pk_Marking_Apply (Packet* pkptr, int incoming_interface, 
	OmsT_Qm_Marking_Information * marking_info_ptr)
    {
	int                 ith_class;
	int                 jth_match_property;
	int                 kth_set_property; 
	int                 num_classes; 
	int                 num_set_properties; 
	IpT_Dgram_Fields*   pk_fd_ptr;
	Boolean				match_found = OPC_FALSE;

	IpT_Pkt_Info					pkt_info;
	OmsT_Qm_Class_Map               class_map;
	OmsT_Qm_Property_Definition *	set_property_ptr;
	OmsT_Qm_Class_Marking_Info  *   class_marking_info_ptr;
	

	/** This function applies any QoS packet marking configured	**/
	/** throug a IP QoS policy on the IP interface in either IN **/
	/** or OUT direction.                                       **/
	FIN (Ip_Qos_Pk_Marking_Apply (pkptr, incoming_interface,marking_info_ptr));
	
	/* Get the packet Field.	*/
	if (op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr) == OPC_INT_INVALID)
		ip_qos_error ("<Ip_Qos_Pk_Marking_Apply>", "Unable to get the packet field");
	
	/* Initialize the packet info. */
	ip_qos_pk_info_init (&pkt_info);
	
	/* Get packet information to be used for classification purposes */
    ip_qos_pk_info_get (pkptr, incoming_interface, pk_fd_ptr, &pkt_info);
	
	/* Get the number of classes that have marking info. */
	num_classes = (int) marking_info_ptr->num_classes;
	
	/* Loop through the classes to find whether the packet matches any of them. */
	for (ith_class = 0; ith_class < num_classes; ith_class++)
		{
		/* Cache the class marking info. */
		class_marking_info_ptr = &marking_info_ptr->class_marking_info_ptr [ith_class];
		
		/* Get the class map infromation. */				
		class_map = class_marking_info_ptr->classif_criteria.classifier_definition.class_map;
				
		/* Try to match on the class name. */ 
		match_found = ip_qos_class_name_match (class_map, &pkt_info);
		
		if ((match_found == OPC_FALSE)  && (pkt_info.class_name == OPC_NIL))
			{
			/* Try to match on the class classification criteria. */ 
		
			/* Loop through the match properties to find a match. */
			for (jth_match_property = 0; jth_match_property < class_map.num_of_match_props; jth_match_property++)
				{
				match_found = ip_qos_criteria_match (class_map.property_definition_tbl [jth_match_property], &pkt_info);
				
				if ((class_map.match_type == OmsC_Qm_Match_Any) && match_found)
					break;
				
				if ((class_map.match_type == OmsC_Qm_Match_All) && !match_found)
					break;
				}
			}
				
		if (match_found)
			break;		
		}
		

	
	if (match_found)
		{
		/* Apply the packet marking specified for this class. */
		
		/* Get the number of set operations. */
		num_set_properties = (int) class_marking_info_ptr->num_set_properties;
		
		/* Loop through the set_properties and apply them to the packet. */
		for (kth_set_property = 0; kth_set_property < num_set_properties; kth_set_property++)
			{
			set_property_ptr = class_marking_info_ptr->set_property_pptr [kth_set_property];		
			
			if (set_property_ptr->value.tos != OMSC_UNASSIGNED)	
				{
				if (op_prg_odb_ltrace_active ("marking"))
					{
					char	tmp_str_1 [256];
					char	tmp_str_2 [256];
					
					sprintf (tmp_str_1, "QoS Marking applied to packet ID [%d]",
						(int) op_pk_id (pkptr));
					sprintf (tmp_str_2, "Set Property: [%d]     Set Value: [%d]",
						(int) set_property_ptr->property, (int) set_property_ptr->value.tos);
					
					op_prg_odb_print_major (tmp_str_1, tmp_str_2, OPC_NIL);
					}
				
				/* Set the packet property as specified.	*/
				if (set_property_ptr->property == OmsC_Qm_Dscp)
					{
					/* Set the new DSCP in the packet header.  */
					pk_fd_ptr->tos = set_property_ptr->value.tos;
					}
				else if (set_property_ptr->property == OmsC_Qm_Ip_Precedence)
					{
					/* Set new precedence value in packet header */
					pk_fd_ptr->tos = IP_PREC_COMPONENT_SET (pk_fd_ptr->tos,
						set_property_ptr->value.tos);
					}
				else if (set_property_ptr->property == OmsC_Qm_Forwarding_Class)
					{
					IpT_Dgram_Rte_Map_Set_Info *    qos_info_ptr = OPC_NIL; 
                    Ici*  ip_qos_ici_ptr = OPC_NIL;
	
	                /* Obtain the ICI associated with the packet. */
	                ip_qos_ici_ptr = op_pk_ici_get (pkptr);
		
	                if (ip_qos_ici_ptr != OPC_NIL)
		                {
		                /* Check whether the ICI contains any QoS info. */
		                op_ici_attr_get_ptr (ip_qos_ici_ptr, "rte_map_set_info", (void **) &qos_info_ptr);
		
		                if (qos_info_ptr == OPC_NIL)
			                {
							qos_info_ptr = ip_dgram_rte_map_set_info_create ();
							}
						
						/* Set the queue number. */
			            qos_info_ptr->queue_number  = set_property_ptr->value.queue_number;

						/* Check whether the ICI contains any QoS info. */
		                op_ici_attr_set_ptr (ip_qos_ici_ptr, "rte_map_set_info", (void *) qos_info_ptr);
		                }
					}
				}
			}
		}
	
	
	FOUT;
	}
	

OMSC_EXPORT void
ip_qos_sup_functions_register (void)
	{
	static Boolean functions_registered = OPC_FALSE;
	
	/* Register the IP output interface specific functions in a	*/
	/* global table. This needs to be done only once.			*/
	FIN (ip_qos_sup_functions_register (void));
	
	if (!functions_registered)
		{
		functions_registered = OPC_TRUE;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Attribute_Get_Func] =
			(OmsT_Qm_Arch_Void_Func ) ip_qos_attribute_value_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Enqueue_Test_Func] =
			(OmsT_Qm_Arch_Void_Func ) ip_qos_packet_enqueue_test;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Drop_Policy_Vars_Create_Func] =
			(OmsT_Qm_Arch_Void_Func ) oms_qm_red_vars_create;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Drop_Policy_Vars_Update_Func] =
			(OmsT_Qm_Arch_Void_Func ) oms_qm_red_variables_update;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Drop_Policy_Vars_Delete_Func] =
			(OmsT_Qm_Arch_Void_Func ) oms_qm_red_variables_delete;		
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Dequeue_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) ip_qos_dequeue_time_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Dequeue_Test_Func] =
			(OmsT_Qm_Arch_Void_Func ) ip_qos_packet_dequeue_test;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Service_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) ip_qos_service_time_get;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_IP][OmsC_Qm_Micro_Sim_Enable_Func] =
			(OmsT_Qm_Arch_Void_Func ) ip_qos_micro_sim_enabler;		

		}
	
	FOUT;
	}

OMSC_EXPORT OmsT_Qm_Info *
ip_qos_info_assign (int interface_index, double speed, 
	OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle PRG_ARG_UNUSED (buffer_pool_handle))
	{
	char			qprofile_name [255];
	char			intf_name [64];
	
	OmsT_Buffer_Create		status;
	IpT_Qos_Info*           qos_info_ptr;
	OmsT_Qm_Attributes		*attribs_ptr = OPC_NIL, *llq_attribs_ptr = OPC_NIL;
	
	IpT_Rte_Module_Data *	iprmd_ptr;
	IpT_Interface_Info*		iface_info_ptr;
	double					num_subinterfaces;
	double                  mtu = 1500.0;              
	Objid                   link_id; 
	
	/** This function initializes the structure OmsT_info		**/
	/** at the beginning. Global attributes such as the maximum	**/
	/** number of buffered packets are put in this structure.	**/
	/** It is in charge of creating the structure to store the	**/
	/** packets.												**/
	/** This function is IP specific.							**/
	FIN (ip_qos_info_assign (interface_index, speed, qm_info, buffer_pool_handle));

	/* We need to get the service rate of the processor.				*/
	/* Put the service rate in the appropriate field of the structure	*/
	/* OmsT_Qm_Info. The service rate is actually the data rate			*/
	/* of the link connected to the transmitter.						*/
	qm_info->service_rate = speed;    

	/* Allocate memory for layer type info. */
	qm_info->layer_type_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	
	/* Set the layer type information. */
	*qm_info->layer_type_ptr = OmsC_Bgutil_Layer_IP;

	
	/** -- Obtaining the connected link objid **/
	
	/* Get the IP module data 					*/
	iprmd_ptr = (IpT_Rte_Module_Data *) op_pro_modmem_access ();
	
	/* Get a data structure containing information about the	*/
	/* interface												*/		                
	iface_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, interface_index);

	/* Get the connected link id. */ 
	link_id = iface_info_ptr->phys_intf_info_ptr->connected_link_objid;

	/* Get the interface mtu. */
	mtu = (double) iface_info_ptr->mtu;
	
	/* Get the number of subinterfaces. */
	num_subinterfaces = (double) ip_rte_num_subinterfaces_get (iface_info_ptr);
	
	if (num_subinterfaces > 0.0)
		{
		/* Split the static utilization equally among all the subinterfaces. */ 
		qm_info->static_bg_scaling_ratio  = 1.0 / (1.0 + num_subinterfaces);
		}
	
	/** --------------------------------------- **/
	
	
	/* Obtain the link static background utilization pointer   */
	/* and the delay layer information from a global database. */
	oms_bgutil_global_info_access (op_topo_parent (op_id_self ()), link_id, 
		&qm_info->static_util_ptr, &qm_info->layer_type_ptr);
	
	if ((qm_info->static_util_ptr != OPC_NIL) && (qm_info->static_util_ptr->index_max < 0))
		qm_info->static_util_ptr = OPC_NIL;

	
	/* Cache the QoS info */
	qos_info_ptr = (IpT_Qos_Info*) qm_info->arch_info;
	
	/* Set the queueing profile name. */
	strcpy (qprofile_name, qos_info_ptr->q_profile_name);
	
	/* Set the buffer size in bytes of the interface.   */ 
	qm_info->max_buffer_size = (double) qos_info_ptr->buffer_size;
	
	strcpy (intf_name, ip_rte_intf_name_get (iface_info_ptr));		
	
	/* Creating interface pool. This does not share memory	*/
	/* with main IP module memory.							*/	
	qm_info->buffer_pool_handle = oms_buffer_pk_pool_create (
		qm_info->max_buffer_size,			/* number of bits	 */
		OmsC_Buffer_Infinite,				/* number of packets */
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
		OPC_NIL, intf_name, qm_info, &status);
	
	if (status != OmsC_Buffer_Create_Success)
		{
		ip_qos_error ("Unable to create interface memory pool for", 
			(const char* )intf_name);
		}	
	
	attribs_ptr     = qos_info_ptr->attribs_ptr;
	llq_attribs_ptr	= qos_info_ptr->llq_attribs_ptr;
	
	switch (qm_info->queue_processing_scheme)
		{
		case OmsC_Qm_WFQ_Queuing:	
		case OmsC_Qm_MDRR_Queuing:
		case OmsC_Qm_DWRR_Queuing:
			{
			/* Convert the LLQ weight, to a bytes/sec. value. */
			if (llq_attribs_ptr != OPC_NIL)
				{
				ip_qos_llq_parameters_finalize (speed, llq_attribs_ptr);
				}
						
			if (attribs_ptr != OPC_NIL)
				{
				/* Adjust absolute weights in the queuing    */
				/* profile based on the interface bandwidth. */
				ip_qos_queuing_weights_recalculate (speed, mtu, attribs_ptr, qm_info->queue_processing_scheme);
				}
			break;
			}
		
		case OmsC_Qm_No_Queuing:
			{
			/* No queuing processing has been chosen.   */
			ip_qos_error ("Queuing scheme not recognized", "");
			break;
			}	
			
       default:
		   {
		   /* No action needed. */
		   }
	   }
	
	
	/* Stop the simulation if the queuing scheme is not found. */
	if ((attribs_ptr == OPC_NIL) && (llq_attribs_ptr == OPC_NIL))
		{
		strcat (qprofile_name, " queuing profile is not found");
		ip_qos_error (qprofile_name, "in the QoS Configuration");
		}

	if (llq_attribs_ptr == OPC_NIL)
		{
		/* No special setup required. No LLQs are configured. All queues	*/
		/* belong to the same pool and will operate using a single q-scheme	*/
		
		/* Create and setup queues in a single queue pool. */
		qm_info->child_queue_pool_ptr = qm_info->default_queue_pool_ptr = 
			ip_qos_queue_pool_create (qm_info, qm_info->queue_processing_scheme, 
			qm_info->buffer_pool_handle, attribs_ptr, OMSC_CREATE_QUEUES);	
		
		/* Starting from the mother pool, initialize all its sub-pools and queues */
		oms_qm_initialize_all_pools (qm_info->child_queue_pool_ptr, op_sim_time ());
		}
	else if (attribs_ptr == OPC_NIL)
		{
		/* Only LLQs are configured. The LLQ is the default queue as well.	*/
		/* As we suppport only one LLQ now, configure FIFO on the pool. It	*/
		/* should be PQ when multiple LLQs can be configured in a pool.		*/
		
		/* Create and setup queues in a single queue pool with LLQs only */
		qm_info->child_queue_pool_ptr = qm_info->default_queue_pool_ptr = 
			ip_qos_queue_pool_create (qm_info, OmsC_Qm_FIFO_Queuing, 
				qm_info->buffer_pool_handle, llq_attribs_ptr, OMSC_CREATE_QUEUES);	
		
		/* Starting from the mother pool, initialize all its sub-pools and queues */
		oms_qm_initialize_all_pools (qm_info->child_queue_pool_ptr, op_sim_time ());
		}
	else
		{		
		/* Special setup required as some queues are LLQs. This needs		*/
		/* hierarchical setup. When more special configurations are  		*/
		/* necessary, we should move pool creations to different functions.	*/		
		ip_qos_llq_hier_setup (qm_info, qprofile_name, attribs_ptr, llq_attribs_ptr);

		/* Starting from the mother pool, initialize all its sub-pools and queues */
		oms_qm_initialize_all_pools (qm_info->child_queue_pool_ptr, op_sim_time ());		
		}
	
	
	if (qm_info->static_util_ptr != OPC_NIL)
		{
		double                 static_util_start_time = OPC_DBL_INFINITY; 
		int 		           default_queue_index;
		OmsT_Qm_Queue_Info*    default_q_info_ptr = OPC_NIL;
		OmsT_Qm_Queue_Pool*	   default_pool_ptr = OPC_NIL;
		OmsT_Bgutil_Static_State *   static_state_ptr;
		
		
		/* Cache the static utilization pointer. */
		static_state_ptr = qm_info->static_util_ptr;
		
		/* The static background utilization will */
		/* be assigned to the default queue.      */
		
		/* Get the static profile start time. */
		static_util_start_time = static_state_ptr->array [0].time;
			
		/* Obtain the default queue pool pointer. */
		default_pool_ptr = qm_info->default_queue_pool_ptr;
			
		/* Obtain the default queue info. */
		if (default_pool_ptr != OPC_NIL)
			{
			default_queue_index = default_pool_ptr->attributes_ptr->default_queue;
			default_q_info_ptr = default_pool_ptr->queue_info_parray [default_queue_index];
		
			/* Schedule an interrupt to update the static flow. */
			op_intrpt_schedule_call (static_util_start_time, default_queue_index, 
				oms_qm_static_bgutil_update, default_pool_ptr);
			}
		else
			{		
			/* Default queue not found, cannot assign link Background Load. */
			qm_info->static_util_ptr = OPC_NIL;
			
			/* Write a log message. */
			oms_qm_nl_static_bgutil_queue_not_found ();
			}	
		}
	
	/* Return the initialized structure.	*/				
	FRET (qm_info);
	}

OMSC_EXPORT OmsT_Qm_Info *
ip_qos_with_rsvp_info_assign (int interface_row_index, double speed, 
	OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle PRG_ARG_UNUSED (buffer_pool_handle))
	{
	Objid   link_id; 
	char	intf_name [64];
	OmsT_Buffer_Create					status;	
	OmsT_Qm_Attributes*					attribs_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration*		qconfig_ptr = OPC_NIL;
	OmsT_Qm_IP_Classification_Criteria* classify_scheme = OPC_NIL;	
	
	IpT_Rte_Module_Data *				iprmd_ptr = OPC_NIL;
	int									iface_table_size;
	int                                 num_subinterfaces;
	IpT_Interface_Info*					iface_info_ptr = OPC_NIL;
	double								max_res_bandwidth_percent;
	IpT_Qos_Info*						qos_info_ptr = OPC_NIL;
	
	/** This function initializes the structure OmsT_info		**/
	/** at the beginning. Global attributes such as the maximum	**/
	/** number of buffered packets are put in this structure.	**/
	/** It is in charge of creating the structure to store the	**/
	/** packets for default traffic when RSVP is enabled.		**/
	/** This function is IP specific and will be called when	**/
	/** RSVP is enabled.										**/
	FIN (ip_qos_with_rsvp_info_assign (interface_row_index, speed, qm_info, buffer_pool_handle));

	/* Cache the QoS info */
	qos_info_ptr = (IpT_Qos_Info*) qm_info->arch_info;
	
	qm_info->max_buffer_size = qos_info_ptr->buffer_size;
	
	sprintf (intf_name, "Interface #%d", interface_row_index);			
	/* Creating interface pool. This does not share memory	*/
	/* with main IP module memory.							*/	
	qm_info->buffer_pool_handle = oms_buffer_pk_pool_create (
		qm_info->max_buffer_size,			/* number of bytes	 */
		OmsC_Buffer_Infinite,				/* number of packets */
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
		OPC_NIL, intf_name,	qm_info, &status);
	
	if (status != OmsC_Buffer_Create_Success)
		{
		ip_qos_error ("Unable to create interface memory pool for", 
			(const char* )intf_name);
		}
		
   /* Get the IP module data 					*/
	iprmd_ptr = (IpT_Rte_Module_Data *) op_pro_modmem_access ();
	
	/* Get the number of connected interfaces.	*/
	iface_table_size = inet_rte_num_interfaces_get (iprmd_ptr);
	
	/* Get a data structure containing information about the	*/
	/* interface												*/
	iface_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, interface_row_index);
		
	/* Get the maximum reservable bw from the iface			*/
	max_res_bandwidth_percent = iface_info_ptr->rsvp_info_ptr->max_reservable_bandwidth_percent;
			
	/* Get the connected link id. */ 
	link_id = iface_info_ptr->phys_intf_info_ptr->connected_link_objid;
			
	/* Get the number of subinterfaces. */
	num_subinterfaces = (double) iface_info_ptr->phys_intf_info_ptr->num_subinterfaces;
			
	if (num_subinterfaces > 0.0)
		{
		/* Split the static utilization equally among all the subinterfaces. */ 
		qm_info->static_bg_scaling_ratio  = 1.0 / (1.0 + num_subinterfaces);
		}
	
	/* We need to get the service rate of the processor.				*/
	/* Put the service rate in the appropriate field of the structure	*/
	/* OmsT_Qm_Info. The service rate is actually the data rate			*/
	/* of the link connected to the transmitter.						*/
	qm_info->service_rate = speed;    	   

	/* Allocate memory for layer type info. */
	qm_info->layer_type_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	
	/* Set the layer type information. */
	*qm_info->layer_type_ptr = OmsC_Bgutil_Layer_IP;
	
	/* Obtain the link static background utilization pointer   */
	/* and the delay layer information from a global database. */
	oms_bgutil_global_info_access (op_topo_parent (op_id_self()), link_id, 
		&qm_info->static_util_ptr, &qm_info->layer_type_ptr);
	
	if ((qm_info->static_util_ptr != OPC_NIL) && (qm_info->static_util_ptr->index_max < 0))
		qm_info->static_util_ptr = OPC_NIL;
	
	/** -- Attribute creation for RSVP queues **/

	/* Create attributes for RSVP queues (not user configured) */
	attribs_ptr = ip_qos_attributes_create (IpT_RSVP_Pool, 1, 1, OPC_TRUE /*create_q_config*/);
	qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration *) attribs_ptr->queue_configuration [0];
	
	/* Set the default queue in attributes structure */
	attribs_ptr->default_queue = 0;
	
	/* Initialize the queue configuration of the new element.	*/
	qconfig_ptr->weight = (max_res_bandwidth_percent >= 100.0) ? 1.0 : 100.0 - max_res_bandwidth_percent;
	qconfig_ptr->byte_count_number = 
		(int) ((qconfig_ptr->weight) * OMSC_RSVP_TOTAL_BYTE_COUNT / 100);
   	qconfig_ptr->max_size = RSVPC_DEFAULT_BUFFER_SIZE;
//		(int) ((qconfig_ptr->weight) * qm_info->max_buffer_size / 100);
   	qconfig_ptr->red_status = OMSC_NO_RED;

	/* Allocate memory for all the criteria available for this queue.	*/
	classify_scheme = ip_qos_classification_criteria_create (0,
		OmsC_Qm_Tos_Unspecified,	/* tos */
		OMSC_UNASSIGNED,	/* protocol */
		OMSC_UNASSIGNED,	/* source port */
		OMSC_UNASSIGNED);	/* dest port */

	/* Insert this set of criteria with the queue id in a list.	*/
	/* This list contains all the information to enqueue a 		*/
	/* packet in a specific queue. If there is no match in this	*/
	/* list the packet will be put in the default queue.		*/
	op_prg_list_insert (&attribs_ptr->classification_list, 
		classify_scheme, OPC_LISTPOS_TAIL);
	
	/** -- Queue pool creation: At this time only one level of 	**/
	/** queue pool hierarchy is supported for RSVP'ed interfaces**/
	
	/* Create a pool for RSVP queues */
	qm_info->child_queue_pool_ptr = qm_info->default_queue_pool_ptr = 
		ip_qos_queue_pool_create (qm_info, qm_info->queue_processing_scheme, 
		qm_info->buffer_pool_handle, attribs_ptr, OMSC_CREATE_QUEUES);	
	
	oms_qm_initialize_all_pools (qm_info->child_queue_pool_ptr, op_sim_time ());
	
	if (qm_info->static_util_ptr != OPC_NIL)
		{
		double                 static_util_start_time = OPC_DBL_INFINITY; 
		int 		           default_queue_index;
		OmsT_Qm_Queue_Info*    default_q_info_ptr = OPC_NIL;
		OmsT_Qm_Queue_Pool*	   default_pool_ptr = OPC_NIL;
		OmsT_Bgutil_Static_State *   static_state_ptr;
				
		/* Cache the static utilization pointer. */
		static_state_ptr = qm_info->static_util_ptr;
		
		/* The static background utilization will */
		/* be assigned to the default queue.      */
		
		/* Get the static profile start time. */
		static_util_start_time = static_state_ptr->array [0].time;
		
		/* Obtain the default queue pool pointer. */
		default_pool_ptr = qm_info->default_queue_pool_ptr;
			
		/* Obtain the default queue info. */
		if (default_pool_ptr != OPC_NIL)
			{
			default_queue_index = default_pool_ptr->attributes_ptr->default_queue;
			default_q_info_ptr = default_pool_ptr->queue_info_parray [default_queue_index];
		
			/* Schedule an interrupt to update the static flow. */
			op_intrpt_schedule_call (static_util_start_time, default_queue_index, 
				oms_qm_static_bgutil_update, default_pool_ptr);
			}
		else
			{		
			/* Default queue not found, cannot assign link Background Load. */
			qm_info->static_util_ptr = OPC_NIL;
			
			/* Write a log message. */
			oms_qm_nl_static_bgutil_queue_not_found ();
			}	
		}
	
	/* Return the initialized structure.	*/				
	FRET (qm_info);
	}

OMSC_EXPORT OmsT_Qm_Pkt_Info
ip_qos_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** main_qpool_pptr, 
	int* enq_id_ptr)
	{
	int					outgoing_phb;
	Ici*				ici_ptr;
	OmsT_Qm_Pkt_Info	qm_pkt_info;
	IpT_Pkt_Info		pkt_info;	
	IpT_Dgram_Fields*	pk_fd_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool	*sel_qpool_ptr = OPC_NIL, *main_qpool_ptr = OPC_NIL;

	/** This function get the criteria needed to confer a			**/
	/** priority to the incoming packet. The criteria is the ToS.	**/
	/** This will allow the processor to enqueue the packet into	**/
	/** the right weighted	queue.									**/
	/** All these information are returned in a structure.			**/
	/** This function is specific to IP.							**/
	FIN (ip_qos_classifier (pkptr, qm_info, enq_id_ptr));

	/* Initialize the packet info. */
	ip_qos_pk_info_init (&pkt_info);
		
	if (op_pk_nfd_is_set (pkptr, "MPLS Shim Header") == OPC_TRUE)
    	{
		/* Get the packet size. */
		pkt_info.packet_size = (int) op_pk_total_size_get (pkptr);
				
		/* Access the shim header to find out if this a labeled packet */
		
		/* Obtain reference to the ICI */
		ici_ptr = op_pk_ici_get (pkptr);

		/** Infer the packets PHB either from the Label or the EXP	**/
		/** bits . The LSP info is required to find whether the LSP **/
		/** is an E-lSP or an L-lSP									**/
		op_ici_attr_get (ici_ptr, "traffic_class", &outgoing_phb);
		
		pkt_info.tos = (OmsT_Qm_Tos) outgoing_phb;
		pkt_info.drop_precedence = 	
			mpls_support_phb_to_drop_precedence_convert (outgoing_phb);
		
		/* As MPLS classification does not care about IP fragments */
		pkt_info.pk_fragment = OPC_FALSE;
		}
	else if (op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr) != OPC_COMPCODE_FAILURE) 
		{
		int incoming_iface;
		
		/* Get the incoming port from the ICI.	*/
		ici_ptr = op_pk_ici_get (pkptr);
		op_ici_attr_get (ici_ptr, "incoming_iface", &incoming_iface);

		/* Get the content of the Field called "fields" in the IP-Datagram			*/
		/* in order to get the tos, protocol, the destination and source address.	*/
		ip_qos_pk_info_get (pkptr, incoming_iface, pk_fd_ptr, &pkt_info);				
		}		

	/* If this is a tracer packet, obtain socket information from	*/
	/* tracer rather than the datagram/MPLS header fields.			*/
	if (op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		Packet*						tracer_pk_ptr;
		IpT_Tracer_Pkt_IP_Info*		tracer_ip_info_ptr;
		
		if ((op_pk_encap_pk_access (pkptr, "data", &tracer_pk_ptr) == OPC_COMPCODE_SUCCESS) &&
			(op_pk_nfd_access (tracer_pk_ptr, "ip_info_ptr", &tracer_ip_info_ptr) == OPC_COMPCODE_SUCCESS))
			{
			/* Get the protocol and port information		*/
			/* Source/destination address may be different	*/
			pkt_info.protocol 		= tracer_ip_info_ptr->protocol;   				    	
			pkt_info.source_port	= tracer_ip_info_ptr->src_port;
			pkt_info.dest_port		= tracer_ip_info_ptr->dest_port;	
				
			/* Get the source and destination IP addr.	*/
			pkt_info.source_address = inet_address_copy (tracer_ip_info_ptr->actual_src_addr);
			pkt_info.dest_address 	= inet_address_copy (tracer_ip_info_ptr->actual_dest_addr);

			/* This is not fragment. Sent in reference to original packet */
			pkt_info.pk_fragment = OPC_FALSE;
			pkt_info.pkptr = pkptr;
			}
		}
	
	main_qpool_ptr = *main_qpool_pptr;
	
	/* Search in the hierarchical queue pool for a suitable queue */
	ip_qos_hier_qpool_search (main_qpool_ptr, &pkt_info, enq_id_ptr, 
		&sel_qpool_ptr, pkptr);
	
	if (*enq_id_ptr == OMSC_UNASSIGNED)
		{
		/* If the search was unsuccessful, use the default queue */
		sel_qpool_ptr 	= main_qpool_ptr->qmgmt_info_ptr->default_queue_pool_ptr;		
		*enq_id_ptr 	= sel_qpool_ptr->attributes_ptr->default_queue;
		}

	/* Store the pkt information in the UNION */
	pkt_info.queue_id = *enq_id_ptr;
	qm_pkt_info.ip_pkt_info = pkt_info;
	
	/* Return the selected qpool via the argument */
	*(main_qpool_pptr) = sel_qpool_ptr;
	
	FRET (qm_pkt_info);
	}


OMSC_EXPORT Compcode
ip_qos_hier_qpool_search (OmsT_Qm_Queue_Pool* qpool_ptr, const IpT_Pkt_Info* pkt_info_ptr, 
	int* enq_id_ptr, OmsT_Qm_Queue_Pool** sel_qpool_pptr,
	Packet* pkptr)
	{
	int			ith_pool;	
	Compcode	qfind_success = OPC_COMPCODE_FAILURE;
	
	OmsT_Qm_Queue_Pool* ith_pool_ptr = OPC_NIL;
	
	/** Search recursively in hierarchical queue pools for a suitable	**/
	/** queue that satisfies the incoming packet's criteria.			**/
	FIN (ip_qos_hier_qpool_search (qpool_ptr, pkt_info_ptr, enq_id_ptr, sel_pool_pptr));
	
	
	if (qpool_ptr->queue_info_parray != OPC_NIL)
		{
		/* if this pool has no sub-pools, search its queues */
		qfind_success = ip_qos_enqueue_index_find (qpool_ptr, pkt_info_ptr, 
			enq_id_ptr, pkptr);
		
		if (qfind_success == OPC_COMPCODE_SUCCESS)
			*sel_qpool_pptr = qpool_ptr;
		}
	else if (qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		/* if this pool has sub-pools, loop thru each sub-pool */
		for (ith_pool = 0; ith_pool < qpool_ptr->attributes_ptr->no_queues; ith_pool ++)
			{
			ith_pool_ptr = qpool_ptr->queue_pool_parray [ith_pool];
			
			/* RECURSIVE CALL TO THIS FUNCTION */
			qfind_success = ip_qos_hier_qpool_search (ith_pool_ptr, 
				pkt_info_ptr, enq_id_ptr, sel_qpool_pptr, pkptr);

			/* Break the loop once a queue has been identified	*/
			/* and also collapse the recursive call stack.		*/			
			if (qfind_success == OPC_COMPCODE_SUCCESS)				
				break;
			}
		}
	
	FRET (qfind_success);
	}


OMSC_EXPORT void
ip_qos_application_type_get (Packet* pkptr, IpT_Dgram_Fields* pk_fd_ptr, 
	int *source_port, int *dest_port)
	{
	TcpT_Seg_Fields*                    tcp_fields_ptr = OPC_NIL;
	UdpT_Dgram_Fields*                  udp_fields_ptr = OPC_NIL;
	Packet *                            pk_data_ptr = OPC_NIL, *seg_pkptr;
	List*								parent_pkt_lptr;

	/** This function returns the source and destination application	**/
	/** type in the TCP/UDP header of a IP datagram. This application	**/
	/** type is used for instance by CAR, WFQ, Custom Queuing...		**/
	FIN (ip_qos_application_type_get (pkptr, pk_fd_fields*, source_port_dest_port));

	/* Initialize to invalid values so that we eliminate multiple	*/
	/* unnecessary else conditions.									*/
	*source_port = OmsC_Any;
	*dest_port = OmsC_Any;

	/* Port information can be obtained from packets that are not	*/
	/* fragments, or from initial fragments.						*/
	if (!pk_fd_ptr->frag || (pk_fd_ptr->offset == 0))
		{
		if (op_pk_nfd_is_set (pkptr, "data"))
			 {
			 /* Get the data from the IP-datagram.	*/
			 op_pk_nfd_get (pkptr, "data", &pk_data_ptr);

			 /* For fragments, this data is a segment, not the original	*/
			 /* transport payload.										*/
			 if (pk_fd_ptr->frag)
				 {
				 seg_pkptr = pk_data_ptr;
				 parent_pkt_lptr = op_sar_seg_parent_packets_access (seg_pkptr);
				 pk_data_ptr = (Packet *) op_prg_list_remove (parent_pkt_lptr, OPC_LISTPOS_HEAD);

				 /* Parent list should be empty because IP segments are not	*/
				 /* comprised of multiple packets.							*/
				 op_prg_mem_free (parent_pkt_lptr);
				 }

			/* Check if the transport protocol is TCP	*/
			/* to acquire the TCP  port number.			*/
			if (pk_fd_ptr->protocol == IpC_Protocol_Tcp)
				{  
				/* Get the fields structure from the TCP header.*/
				op_pk_nfd_access (pk_data_ptr, "fields", &tcp_fields_ptr); 
		
				/* Get the source and destination TCP ports	*/
				/* from the fields called fields in the TCP	*/
				/* header.									*/
				*source_port = tcp_fields_ptr->src_port;
				*dest_port = tcp_fields_ptr->dest_port; 
				}
			else if (pk_fd_ptr->protocol == IpC_Protocol_Udp)
				{
				/* Get the fields structure from the UDP header.	*/
				op_pk_nfd_access (pk_data_ptr, "fields", &udp_fields_ptr);   

				/* Get the source and destination TCP ports	*/
				/* from the fields called fields in the TCP	*/
				/* header.									*/
				*source_port = udp_fields_ptr->src_port;
				*dest_port = udp_fields_ptr->dest_port;
				} 

			/* If this is a fragment, then destroy the copy transport 		*/
			/* payload.														*/
			if (pk_fd_ptr->frag)
				{
				op_pk_destroy (pk_data_ptr);
				pk_data_ptr = seg_pkptr;
				}
			
			/* Set the original payload (segment or actual) payload back	*/
			/* in the IP datagram.											*/
			op_pk_nfd_set (pkptr, "data", pk_data_ptr);  
			}
		} 			    	

	FOUT;
	}

OMSC_EXPORT OmsT_Qm_Queue_Pool*
ip_qos_queue_pool_create (OmsT_Qm_Info* qm_info,OmsT_Qm_Queuing_Scheme qscheme,
	OmsT_Buffer_Pool_Handle buffer_pool_handle, OmsT_Qm_Attributes* ip_attributes_ptr,
	int create_queues_or_pools) 
	{	
	OmsT_Qm_Queue_Pool* queue_pool_ptr = OPC_NIL;

	/** Create a queue pool and populate its members */
	FIN (ip_qos_queue_pool_create (<args>));
	
	/* Create a queue pool */
	queue_pool_ptr = oms_qm_support_queue_pool_mem_alloc ();
 	queue_pool_ptr->queue_processing_scheme = qscheme; 
	queue_pool_ptr->attributes_ptr = ip_attributes_ptr;
	queue_pool_ptr->buffer_pool_handle = buffer_pool_handle;
	queue_pool_ptr->qmgmt_info_ptr = qm_info;
	
	if (create_queues_or_pools == OMSC_CREATE_QUEUES)
		{
		/* Create queues in the queue pool to store packets and run-time variables */
		oms_qm_support_queues_create (qm_info, queue_pool_ptr, ip_attributes_ptr->no_queues, OPC_NIL);
		}
	else if (create_queues_or_pools == OMSC_CREATE_QPOOLS)
		{
		/* Create a place-holder to maintain queue sub-pools */
		oms_qm_support_qpool_array_create (queue_pool_ptr, ip_attributes_ptr->no_queues);		
		}

	FRET (queue_pool_ptr);
	}

OMSC_EXPORT OmsT_Qm_Attributes*	
ip_qos_attributes_create (int pool_type, int num_queues, int max_num_packets,
	Boolean create_queue_config)
	{
	OmsT_Qm_Attributes 	*attr_ptr;

	/** Allocate memory for storing QoS attributes	**/
	/** used by IP interface and initialize 		**/
	FIN (ip_qos_attributes_create (pool_type, num_queues, max_num_packets));

	/* Allocate memory to store attribute values */
	attr_ptr = oms_qm_support_attributes_mem_alloc ();

	/** Initialize all member attributes */
	attr_ptr->pool_type = pool_type;
	
	attr_ptr->no_queues = num_queues;
	attr_ptr->max_total_no_buf_pkts = max_num_packets;

	if (create_queue_config)
		{
		/* Allocate memory for the specific queue attributes */	
		attr_ptr->queue_configuration = (void **) 
			ip_qos_queue_config_mem_alloc (num_queues);
		}
	
	FRET (attr_ptr);
	}

OMSC_EXPORT OmsT_Qm_IP_Queue_Configuration**
ip_qos_queue_config_mem_alloc (int num_queues)
	{
	OmsT_Qm_IP_Queue_Configuration**	queue_config_pptr = OPC_NIL;
	int									q_index = 0;

	/** Function to allocate memory for queue configuration.**/
	/** This data structure stores user configured values.	**/
	FIN (ip_qos_queue_config_mem_alloc (num_queues));
	
	/* Allocate memory for queue config place holder */
	queue_config_pptr = (OmsT_Qm_IP_Queue_Configuration**)
		op_prg_mem_alloc (num_queues * sizeof (OmsT_Qm_IP_Queue_Configuration*));

	if (queue_config_pptr == OPC_NIL)
		ip_qos_error ("<ip_qos_queue_config_mem_alloc>",
			"Unable to allocate memory for queue configuration");

	/* Allocate queue config memory for each queue */
	for (q_index = 0; q_index < num_queues; q_index ++)
		{
		/* Store the queue config in its place holder */
		queue_config_pptr [q_index] =
			ip_qos_queue_config_element_mem_alloc ();
		}
	
	FRET (queue_config_pptr);
	}

OMSC_EXPORT OmsT_Qm_IP_Queue_Configuration*
ip_qos_queue_config_element_mem_alloc (void)
	{
	static Pmohandle					queue_config_pmh = OPC_PMO_INVALID;
	OmsT_Qm_IP_Queue_Configuration* 	queue_config_ptr = OPC_NIL;

	FIN (ip_qos_queue_config_element_mem_alloc (void));
	
	/* Define pool mem for Queue Configuration */
	if (queue_config_pmh == OPC_PMO_INVALID)
		{
		queue_config_pmh = op_prg_pmo_define (
			"IP Queue Configuration", sizeof (OmsT_Qm_IP_Queue_Configuration), 20);
		
		if (queue_config_pmh == OPC_PMO_INVALID)
			ip_qos_error ("Unable to define pool memory for queue configuration", "");
		}

	queue_config_ptr = (OmsT_Qm_IP_Queue_Configuration*) 
		op_prg_pmo_alloc (queue_config_pmh);
			
	if (queue_config_ptr == OPC_NIL)
		ip_qos_error ("Unable to allocate memory for queue configuration", "");
		
	/* Initialize the members */
	queue_config_ptr->weight = -1.0;
	queue_config_ptr->burst_size_bytes = -1;
	queue_config_ptr->byte_count_number = -1;
	queue_config_ptr->max_size = -1.0;
	queue_config_ptr->rsvp_reserved_bandwidth = -1.0;
	queue_config_ptr->red_status = OMSC_NO_RED;
	queue_config_ptr->red_queue_params_ptr = OPC_NIL;
	

	FRET (queue_config_ptr);
	}	


OMSC_EXPORT OmsT_Qm_IP_Classification_Criteria *
ip_qos_classification_criteria_create (int queue_id, OmsT_Qm_Tos tos, 
	int protocol, int source_port, int dest_port)
	{
	OmsT_Qm_IP_Classification_Criteria *	classify_scheme;
	OmsT_Qm_Global_Config_Classifier		temp_global_classifier;
	
	/** Create and initialize a new classification criteria **/
	FIN (ip_qos_classification_criteria_create (queue_id, tos, protocol, source_port, dest_port));

	classify_scheme = ip_qos_classify_scheme_mem_alloc ();	
	classify_scheme->queue_id = queue_id;
	temp_global_classifier = classify_scheme->classifier_criteria.classifier_definition.global_classifier;
	
	temp_global_classifier.tos 				= (OmsT_Qm_Tos) tos;
	temp_global_classifier.protocol 		= protocol;
	temp_global_classifier.source_port 		= source_port;
	temp_global_classifier.dest_port 		= dest_port;
	temp_global_classifier.incoming_iface 	= -1;
	/* The address range fields would have been appropriately initialized by	*/
	/* the ip_qos_classify_scheme_mem_alloc function.							*/

	classify_scheme->classifier_criteria.classifier_definition.global_classifier = temp_global_classifier;
	classify_scheme->classifier_criteria.classifier_type = OmsC_Qm_Classifier_Global_Config;
	
	FRET (classify_scheme);
	}


OMSC_EXPORT OmsT_Qm_IP_Classification_Criteria*
ip_qos_classify_scheme_mem_alloc (void)
	{	
	static Pmohandle	classify_scheme_pmh = OPC_PMO_INVALID;
	OmsT_Qm_IP_Classification_Criteria*
						classify_scheme = OPC_NIL;
	OmsT_Qm_Global_Config_Classifier	
						global_classifier;
	
	/** Memory to allocate memory for classification scheme **/
	FIN (ip_qos_classify_scheme_mem_alloc (void));
	
	if (classify_scheme_pmh == OPC_PMO_INVALID)
		{
		classify_scheme_pmh = op_prg_pmo_define (
			"IP QoS Classification Scheme", sizeof (OmsT_Qm_IP_Classification_Criteria), 10);
		
		if (classify_scheme_pmh == OPC_PMO_INVALID)
			ip_qos_error ("<ip_qos_classify_scheme_mem_alloc>", 
				"Unable to define pool memory for IP QoS Classification Scheme");
		}
	
	classify_scheme = (OmsT_Qm_IP_Classification_Criteria*) 
		op_prg_pmo_alloc (classify_scheme_pmh);
	
	if (classify_scheme == OPC_NIL)
		ip_qos_error ("<ip_qos_classify_scheme_mem_alloc>",
			"Unable to create memory for classification scheme");
	
	/* Initialize the members of classify scheme DS */
	classify_scheme->queue_id = -1;
	
	global_classifier.tos = OmsC_Qm_Tos_Unspecified;
	global_classifier.protocol = -1;
	global_classifier.source_port = -1;
	global_classifier.dest_port = -1;
	global_classifier.src_ip_range = INETC_ADDR_RANGE_INVALID;	
	global_classifier.dst_ip_range = INETC_ADDR_RANGE_INVALID;	
	global_classifier.incoming_iface = -1;

	classify_scheme->classifier_criteria.classifier_definition.global_classifier = global_classifier;
	classify_scheme->classifier_criteria.classifier_type = OmsC_Qm_Classifier_Global_Config;
	
	FRET (classify_scheme);
	}

OMSC_EXPORT OmsT_Qm_RED_Queue_Params*
ip_qos_red_queue_params_mem_alloc (void)
	{
	static Pmohandle	red_params_pmh = OPC_PMO_INVALID;
	OmsT_Qm_RED_Queue_Params* red_params_ptr = OPC_NIL;
	
	/** Function to allocate memory for RED parameters	*/
	/** that were configured by the user.				*/
	FIN (ip_qos_red_queue_params_mem_alloc (void));
	
	if (red_params_pmh == OPC_PMO_INVALID)
		{
		red_params_pmh = op_prg_pmo_define ("IP QoS Queue RED Parameters",
			sizeof (OmsT_Qm_RED_Queue_Params), 10);
		
		if (red_params_pmh == OPC_PMO_INVALID)
			ip_qos_error ("<ip_qos_red_queue_params_mem_alloc>",
				"Unable to define pool memory for queue RED parameters");
		}
	
	red_params_ptr = (OmsT_Qm_RED_Queue_Params*) op_prg_pmo_alloc (red_params_pmh);
	
	if (red_params_ptr == OPC_NIL)
		ip_qos_error ("Unable to allocate memory for Queue RED parameters", "");	
	
	/* Initialize the members of DS */
    red_params_ptr->match_property = OmsC_Qm_Dscp;
	red_params_ptr->exponential_weight_factor = -1;
    red_params_ptr->ce_marking = OPC_FALSE;
    red_params_ptr->red_class_params_lptr = OPC_NIL;

	
	FRET (red_params_ptr);
	}

OMSC_EXPORT OmsT_Qm_RED_Class_Params*
ip_qos_red_class_params_mem_alloc (void)
	{
	static Pmohandle	red_params_pmh = OPC_PMO_INVALID;
	OmsT_Qm_RED_Class_Params* red_params_ptr = OPC_NIL;
	
	/** Functio to allocate memory for RED parameters	*/
	/** that were configured by the user.				*/
	FIN (ip_qos_red_class_params_mem_alloc (void));
	
	if (red_params_pmh == OPC_PMO_INVALID)
		{
		red_params_pmh = op_prg_pmo_define ("IP QoS RED Class Parameters",
			sizeof (OmsT_Qm_RED_Class_Params), 10);
		
		if (red_params_pmh == OPC_PMO_INVALID)
			ip_qos_error ("<ip_qos_red_class_params_mem_alloc>",
				"Unable to define pool memory for RED class parameters");
		}
	
	red_params_ptr = (OmsT_Qm_RED_Class_Params*) op_prg_pmo_alloc (red_params_pmh);
	
	if (red_params_ptr == OPC_NIL)
		ip_qos_error ("Unable to allocate memory for RED class parameters", "");	
	
	/* Initialize the members of DS */
    red_params_ptr->match_value = OmsC_Qm_Best_Effort;
    red_params_ptr->minimum_threshold = 32;
    red_params_ptr->maximum_threshold = 64;	
	red_params_ptr->mark_probability_denominator = 10;

	FRET (red_params_ptr);
	}


OMSC_EXPORT Compcode
ip_qos_attribute_value_get (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Attribute_Type attrib_type, int q_idx, void* data_ptr)
	{
	double*		double_ptr;
	int*		int_ptr;
	char		msg_str [64];
	OmsT_Qm_Attributes *	ip_attribs_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params*	red_params_ptr = OPC_NIL;

	FIN (ip_qos_attribute_value_get (<args>));
	
	if ((attrib_type <= OmsC_Qm_Min_Attrib_Type) ||
		(attrib_type >= OmsC_Qm_Max_Attrib_Type))
		{
		sprintf (msg_str, 
			"Attribute type [%d] is unrecognized", attrib_type);
		
		ip_qos_error (msg_str, OPC_NIL);
		
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	ip_attribs_ptr = qpool_ptr->attributes_ptr;
	
	/* Get red_params_ptr, which is a queue-level data structure, and the specific        */
	/* red_class_params_ptr for the class on that queue whose index red_idx was provided. */
    red_params_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
		ip_attribs_ptr->queue_configuration[q_idx])->red_queue_params_ptr;
	
	if ((attrib_type > OmsC_Qm_RED_Status) &&
		(red_params_ptr == OPC_NIL))
		{
		ip_qos_error ("RED is disabled but its parameter is requested", OPC_NIL);
		
		FRET (OPC_COMPCODE_FAILURE);
		}

	switch (attrib_type)
		{
		case OmsC_Qm_Weight:
			double_ptr 	= (double *) data_ptr;
			*double_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->weight;
			break;
		
		case OmsC_Qm_Burst_Size_Bytes:
			int_ptr 	= (int *) data_ptr;
			*int_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->burst_size_bytes;
			break;
			
		case OmsC_Qm_Byte_Count:
			int_ptr  = (int *) data_ptr;
			*int_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->byte_count_number;
			break;
		
		case OmsC_Qm_Max_Size:
			int_ptr  = (int *) data_ptr;
			*int_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->max_size;
			break;	
			
		case OmsC_Qm_RSVP_Bandwidth:
			double_ptr 	= (double *) data_ptr;
			*double_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->rsvp_reserved_bandwidth;
			break;
			
	    case OmsC_Qm_LLQ_Rate_Limit:
			double_ptr 	= (double *) data_ptr;
			*double_ptr = OMS_LLQ_RATE_LIMITER_USED;
			break;		
			
		case OmsC_Qm_RED_Status:
			int_ptr 	= (int *) data_ptr;
			*int_ptr = ((OmsT_Qm_IP_Queue_Configuration *) 
				ip_attribs_ptr->queue_configuration[q_idx])->red_status;
			break;
		
		case OmsC_Qm_RED_Exp_Weight_Factor:
			int_ptr  = (int *) data_ptr;
			*int_ptr = red_params_ptr->exponential_weight_factor;
			break;

		case OmsC_Qm_RED_Match_Property:
			int_ptr  = (int *) data_ptr;
			*int_ptr = red_params_ptr->match_property;
			break;	
					
		case OmsC_Qm_Pool_Type:
			int_ptr = (int *) data_ptr;
			*int_ptr = qpool_ptr->attributes_ptr->pool_type;
			break;
		}	
	
	FRET (OPC_COMPCODE_SUCCESS);
	}

OMSC_EXPORT void
ip_qos_pktinfo_print (Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info)
	{
	char	disp_string1 [255], disp_string2 [255], disp_string3 [255];
	char	disp_string4 [255], disp_string5 [255], disp_string6 [255]; 
	char	temp_addr [255];
	IpT_Pkt_Info	this_pkt_info;
	
	FIN (ip_qos_pktinfo_print (OmsT_Qm_Pkt_Info pkt_info));
	
	this_pkt_info = qm_pkt_info.ip_pkt_info;
	
	sprintf (disp_string1, "ToS of the new packet: %s", 
		ip_qos_tos_value_to_tos_name_convert (this_pkt_info.tos));
	
	inet_address_print (temp_addr, this_pkt_info.source_address);	
	sprintf (disp_string2, "IP source address of the new packet: %s", temp_addr);
	
	inet_address_print (temp_addr, this_pkt_info.dest_address);
	sprintf (disp_string3, "IP destination address of the new packet: %s", temp_addr);
	
	sprintf (disp_string4, "TCP/UDP source port of the new packet: %d", 
		this_pkt_info.source_port);
	
	sprintf (disp_string5, "TCP/UDP destination port of the new packet: %d", 
		this_pkt_info.dest_port);
	
	sprintf (disp_string6, "Size of Incoming Packet: %d bits", 
		(int) op_pk_total_size_get (pkptr));
	
	op_prg_odb_print_major ("** Information about the Incoming Packet **",
		disp_string1, disp_string2, disp_string3, disp_string4, 
		disp_string5, disp_string6, OPC_NIL);

	FOUT;
	}

OMSC_EXPORT OmsT_Buffer_Insert 
ip_qos_packet_enqueue_test (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr,  
	Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info)
	{
	int				max_number_of_pkts, max_subqueue_size;
	int				current_total_number_of_pkts, current_number_of_pkts;
	double			current_total_number_of_bytes;
	char			disp_string1 [255], disp_string2 [255];
	double			packet_size;
	int				queue_id;
	IpT_Pkt_Info	ip_pkt_info;
	Boolean			debug_active = OPC_FALSE;
	Boolean			pkt_drop = OPC_FALSE;
	Boolean			red_drop_status = OPC_FALSE;
	Boolean			is_micro_sim_pkt = OPC_FALSE;
	
	IpT_Dgram_Fields*               ip_dgram_fields_ptr = OPC_NIL;
	OmsT_Qm_RED_Vars*				red_vars_ptr = OPC_NIL;
	OmsT_Qm_Attributes*				ip_attribs_ptr = OPC_NIL;
	OmsT_Buffer_Pool_Handle			buffer_pool;
	OmsT_Qm_IP_Queue_Configuration*	queue_config_ptr = OPC_NIL;

	/** Checks that the specified packet can be enqueued, based on	**/
	/** available space and optionally congestion state.  In the 	**/
	/** latter case, the queuing policy to restrain the size of the	**/
	/** queue is enforced.											**/
	/** Note: this function is invoked before checking for actual	**/
	/** space availability, so this is checked for in here too.		**/
	FIN (ip_qos_packet_enqueue_test (qm_info, queue_info, pkptr, pkt_info));

	ip_pkt_info 	 = qm_pkt_info.ip_pkt_info; 
	queue_id 		 = ip_pkt_info.queue_id;
	ip_attribs_ptr 	 = q_info_ptr->parent_queue_pool_ptr->attributes_ptr;		
	debug_active	 = LTRACE_IP_QOS;
	buffer_pool 	 = qm_info->buffer_pool_handle;
	is_micro_sim_pkt = op_pk_encap_flag_is_set (pkptr, OMSC_MICRO_SIM_PACKET_MARKER);
	queue_config_ptr = (OmsT_Qm_IP_Queue_Configuration *) 
		ip_attribs_ptr->queue_configuration [queue_id];

	/* Get the maximum total number of buffered packets.	*/
	max_number_of_pkts = ip_attribs_ptr->max_total_no_buf_pkts;

	/* Get the current total number of buffered packets in all the queues now*/
	current_total_number_of_pkts = oms_buffer_pool_num_packets_get (buffer_pool);

	/* Get the current number of buffered packets in this queue */
	current_number_of_pkts = oms_buffer_num_packets_get (q_info_ptr->buffer_handle);
	
	/* Get the maximum allowed size of the queue during	*/
	/* periods of congestion.							*/
	/* This is normally in packets, unless using RSVP	*/
	/* in which case it is in bytes!					*/
	max_subqueue_size = queue_config_ptr->max_size;

	/* Displays for the debugger the queue state	*/
	/* ie the current number of packets in the		*/
	/* subqueue which is about to receive a new		*/
	/* packet.										*/
	if (debug_active)
		{
		ip_qos_pktinfo_print (pkptr, qm_pkt_info);
		
		sprintf (disp_string1, "Total Number of Buffered Packets: %d", 
			(int) current_total_number_of_pkts);
		sprintf (disp_string2, "Number of packets in the queue: %d", 
			(int) current_number_of_pkts); 
		op_prg_odb_print_major ("** Queue Information **", 
			disp_string1, disp_string2, OPC_NIL);
		}

	/* Displays the queue attributes concerning	*/
	/* the congestion.							*/
	if (debug_active)
		{
		sprintf (disp_string1, "Max number of Packets: %d", max_number_of_pkts);
		if (qm_info->rsvp_flag)
			sprintf (disp_string2, "Max number of bytes in queue: %d", max_subqueue_size);
		else
			sprintf (disp_string2, "Max number of Packets in queue: %d", max_subqueue_size);
		
		op_prg_odb_print_major ("** Congestion Attributes **", 
			disp_string1, disp_string2, OPC_NIL);
		}

	/* Compute the average queue size for (W)RED	*/
	if (queue_config_ptr->red_status != OMSC_NO_RED)
		{
		if (is_micro_sim_pkt)
			rednl_no_support_for_bgutil ();
		else
			Oms_Qm_Average_Queue_Size_Update (q_info_ptr,
				queue_config_ptr->red_queue_params_ptr->exponential_weight_factor);
		}

	/* Get the packet size in bytes.	*/
	packet_size = (double) op_pk_total_size_get (pkptr) / 8;
	current_total_number_of_bytes = oms_buffer_pool_num_bytes_get (buffer_pool);
	
	if (debug_active)
		{
		/* Prepares strings for printing */
		sprintf (disp_string1, 
			"Queue in which the new packet is enqueued: %d", queue_id);
		sprintf (disp_string2, 
			"Queue in which the new packet is supposed to be enqueued: %d", queue_id);
		}
	
	/* Five checks are performed to decide whether the packet can be enqueued. 			*/
	/* 1. If there is no space in the buffer based on byte-count, drop the packet.		*/
	/* 2. If there is enough space based on byte-count, accept routing control packets	*/
	/* 		without any further checks.													*/
	/* 3. If the packet is destined for an LLQ, then check if there is congestion on 	*/
	/*		this interface. If there is congestion, enforce the LLQ rate limit. 		*/
	/* 4. If RSVP applies to this packet, check if there is enough space in the 		*/
	/*       sub-queue based on byte-count, or if this queue is to be deleted			*/
	/* 5. If there is no space in the buffer based on aggregate packet-count limit, 	*/
	/*       enforce the packet-count limit on the packet's destination sub-queue. 		*/

	/* ----CHECK #1----- */
	/* Check for space (this could be done automatically by the	*/
	/* oms_buffer package, but there is no need to do the other	*/
	/* insertion tests.											*/
	if (packet_size + current_total_number_of_bytes > qm_info->max_buffer_size)
		{
		/* Buffer is full, drop the packet */
		if (debug_active) 
			op_prg_odb_print_major ("** Buffer full - Packet Dropped **", 
				disp_string2, OPC_NIL);

		FRET (OmsC_Buffer_Insert_Units_Overflow);
		}
	/* ----CHECK #2----- */
	else if ((ip_pkt_info.protocol == IpC_Protocol_Ospf) || 
			 (ip_pkt_info.protocol == IpC_Protocol_Igrp) || 
			 (ip_pkt_info.protocol == IpC_Protocol_Eigrp))
		{
		/* Enqueue control packets if max_buffer_size is not exceeded	*/
		/* without testing for other constraints like per-q max size.	*/
		if (debug_active)
			op_prg_odb_print_major ("** Enqueuing of CONTROL packet **", 
				disp_string1, OPC_NIL); 
		
		FRET (OmsC_Buffer_Insert_After);
		}
		
	
	/* ----CHECK #3----- */
	/* NOTE: Neither RED nor queue limit in terms of number of packets can be used			*/
	/* in conjunction with LLQ-- the LLQ policing mechanism supercedes both. 				*/
	/* See Cisco document "Cisco IOS 12.2 Quality of Service Solutions Configuration Guide"	*/
	/* Furthermore, LLQ rate-limiting is not applied to micro-sim packets because 			*/
	/* state information that is stored by the metering mechanism does not transfer easily 	*/
	/* between micro-sim and explicit simulation.											*/ 
	if (!is_micro_sim_pkt && ip_attribs_ptr->pool_type == IpT_LLQ_Pool && (queue_config_ptr->weight > 0) &&
			(qm_info->queue_processing_scheme == OmsC_Qm_DWRR_Queuing ||
			 qm_info->queue_processing_scheme == OmsC_Qm_MDRR_Queuing ||
			 qm_info->queue_processing_scheme == OmsC_Qm_WFQ_Queuing))
		{
		/* If the interface is congested, police, else, accept packet. */
		if (ip_qos_is_intf_congested (qm_info->max_buffer_size, current_total_number_of_bytes) == OPC_TRUE)
			{
			/* Check if the policing mechanism has enough tokens to permit this packet to be enqueued. */
			if (ip_qos_is_llq_under_limit (q_info_ptr, queue_config_ptr, (int) packet_size) == OPC_TRUE)
				FRET (OmsC_Buffer_Insert_After);
			
			/* Else just return ignore element							*/
			FRET (OmsC_Buffer_Insert_Ignore_Element);
			}
		
		/* Else Always accept packet-- RED or queue limits in terms of max. packets not imposed on LLQ. */
		FRET (OmsC_Buffer_Insert_After);
		}

	/* ----CHECK #4----- */
	if (qm_info->rsvp_flag)
		{
		/* RSVP: max size is really in bytes!! */
		if ((max_subqueue_size < current_total_number_of_bytes + packet_size) ||
			(q_info_ptr->queue_to_delete == OPC_TRUE))		
			{
            /* The packet will be dropped because the subqueue is full.     */
			/* Another possibility is that this queue has been deleted by	*/
			/* RSVP; however the queue is still not deleted because the		*/
			/* is not empty. The queue will be deleted when empty.			*/
		   	if (debug_active)
			   	op_prg_odb_print_major ("** RSVP Queue Congestion - Packet Dropped **", 
					disp_string2, OPC_NIL);

		   	FRET (OmsC_Buffer_Insert_Ignore_Element);
			}
		}
	else
	/* ----CHECK #5----- */
		{
		/* Compare the current number of buffered packets to the allowed number.	*/ 
		/* If this number is higher than the allowed value, the individual queuing	*/
		/* policy is enforced. The incoming packet is only enqueued if the number	*/
		/* of packet in its queue is compliant with the defined attribute.			*/		
		if ((current_total_number_of_pkts >= max_number_of_pkts) && 
			((int) current_number_of_pkts >= max_subqueue_size))
			{
			pkt_drop = OPC_TRUE;
			
			strcpy (disp_string1, "Packet Dropped due to inadequate buffer capacity");			
			}
		else if (!is_micro_sim_pkt && queue_config_ptr->red_status != OMSC_NO_RED)
			{
			red_vars_ptr = (OmsT_Qm_RED_Vars*) q_info_ptr->drop_policy_vars_ptr;
			
			/* Find if RED needs to drop this packet */
			red_drop_status = oms_qm_red_packet_drop (red_vars_ptr->average_queue_size,
				queue_config_ptr->red_status, queue_config_ptr->red_queue_params_ptr,
				ip_pkt_info.tos);

			/* If this queue supports CE marking, then instead of	*/
			/* discarding due to RED, we will just mark it.			*/			
			if ((red_drop_status == OPC_TRUE) &&
				(queue_config_ptr->red_queue_params_ptr->ce_marking == OPC_TRUE))
				{
				/* Do not drop this packet */
				pkt_drop = OPC_FALSE;
				
				/* Access the IP header.	*/
				op_pk_nfd_access (pkptr, "fields", &ip_dgram_fields_ptr);
					
				if (ip_dgram_fields_ptr->ECT == OPC_TRUE)
					{
					/* Mark the packet as congestion experienced,	*/
					/* and enqueue this packet.						*/
					ip_dgram_fields_ptr->CE = 1;
							
					/* Create dianostic message to indicate this marking.	*/
					if (debug_active || op_prg_odb_ltrace_active ("red"))
						{
						op_prg_odb_print_major ("** Congestion Experienced: Packet _Not_ Dropped **", 
							"Instead, setting the CE bit of this ECT-enabled datagram.", 
							"(ECN relies on end-hosts to recover from congestion).", OPC_NIL);
						}
					}
				}
			else if (red_drop_status == OPC_TRUE)
				{
				/* The transport hosts for this datagram either do not	*/
				/* support ECN or are not using this datagram to convey	*/
				/* congestion information. Destroy this datagram.		*/				
				pkt_drop = OPC_TRUE;	
				
				strcpy (disp_string1, "Packet dropped on RED's drop policy");
				
				}
			}
		
		if (pkt_drop)
			{
			/* The packet can be dropped due to insufficient buffer or RED policy */
	   		if (debug_active || op_prg_odb_ltrace_active ("red"))
				op_prg_odb_print_major (disp_string1, disp_string2, OPC_NIL);

		   	FRET (OmsC_Buffer_Insert_Ignore_Element);
			}
		}

	/* Display for the debugger the tos of the enqueued packet.	*/
	if (debug_active)
		op_prg_odb_print_major ("** Enqueuing of the packet **", disp_string1, OPC_NIL); 

	
	/* The packet can be enqueue, after the existing one (i.e., at the end) */
	FRET (OmsC_Buffer_Insert_After);
	}

OMSC_EXPORT Boolean
ip_qos_packet_dequeue_test (OmsT_Qm_Queue_Info* PRG_ARG_UNUSED (qinfo_ptr))
	{
	FIN (ip_qos_packet_dequeue_test (OmsT_Qm_Queue_Info* qinfo_ptr));

	/* There are no special checks for IP dequeue	*/
	FRET (OPC_TRUE);
	}

OMSC_EXPORT Boolean
ip_qos_micro_sim_enabler (OmsT_Qm_Queue_Info* PRG_ARG_UNUSED (qinfo_ptr))
	{
	FIN (ip_qos_micro_sim_enabler (OmsT_Qm_Queue_Info* qinfo_ptr));

	/* IP honors tracer packets on all queues */
	FRET (OPC_TRUE);
	}

OMSC_EXPORT char *
ip_qos_tos_value_to_tos_name_convert (OmsT_Qm_Tos tos_value)
	{
	/* This variable is used as the return value for	*/
	/* the function. It must at least be 'static' so	*/
	/* that the data remains valid after invocation.	*/
	static char			tos_name [64];
	static const char *	tos_name_table [8] = {"Best Effort (0)",
						"Background (1)",
						"Standard (2)",
						"Excellent Effort (3)",
						"Streaming Multimedia (4)",
						"Interactive Multimedia (5)",
						"Interactive Voice (6)",
						"Reserved (7)"};
	int ip_prec;
	
	 /** This function returns the name of the Types of	**/
	 /** Service represented by the TOS value.			**/
	 FIN (ip_qos_tos_value_to_tos_name_convert (tos_value));

	 if (tos_value == OmsC_Qm_Tos_Unspecified )
		 {
		 strcpy (tos_name, "As Requested by Client");
		 }
	 else
	     {
		 ip_prec = (int) tos_value/32;
		 
		 if (ip_prec > OmsC_Qm_Prec_Reserved)
		     {
		     strcpy (tos_name, "Invalid type of Service");
		     }
		 else
		     {
		     strcpy (tos_name, tos_name_table [ip_prec]);
		     }
		 }

	FRET (tos_name);
	}

OMSC_EXPORT double	
ip_qos_dequeue_time_get (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), 
	double curr_time, double PRG_ARG_UNUSED (prev_dep_time))
	{
	FIN (ip_qos_dequeue_time_get (OmsT_Qm_Info* qm_info, double curr_time));

	/* In IP, we do not introduce any extra delays while dequeuing a packet */
	
	FRET (curr_time);
	}

OMSC_EXPORT double
ip_qos_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr)
	{
	double	svc_time = 0.0;
	
	/** Function to compute service time for a given packet **/
	FIN (ip_qos_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr));
	
	svc_time = (double) op_pk_total_size_get (pkptr) / qm_info->service_rate;
	
	FRET (svc_time);
	}


OMSC_EXPORT void
ip_qos_info_process (void * data_ptr, List * qos_ifaces_lptr)
	{
	Compcode status;
	Objid  attr_objid;
	Objid  iface_info_objid;
	Objid  sub_iface_info_objid;
	Objid  ith_attr_objid;
	Objid  jth_subiface_objid;
	int    num_rows, num_sub_ifaces; 
	int    i,j;
	List   policies_list;
	
	IpT_Rte_Module_Data    * module_data_ptr; 
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr;
	
	
	/** This function processes QoS information configured on IP interfaces. **/
	FIN (ip_qos_info_process (Objid attr_objid, qos_ifaces_lptr, ...));
				
	/* Initialize qos notification handles. This is needed even	*/
	/* before checking the existence of any QoS configuration.	*/
	ip_qos_notif_log_handles_init();
	
	/* Typecast the data pointer. */
	module_data_ptr = (IpT_Rte_Module_Data *) data_ptr;
	
	/* Get the IP QoS attributes objid from the module data. */
	attr_objid = module_data_ptr->ip_qos_params_objid;
	
	/* Obtain the ip qos attribute objid and store it in module data. */
	status = op_ima_obj_attr_get (attr_objid, "Interface Information" , &iface_info_objid);
	 if (status == OPC_COMPCODE_FAILURE)
		 ip_qos_error ("Unable to get Interface Information attribute.", OPC_NIL);

	/* Get the number of rows in the interface info table. */
	num_rows = op_topo_child_count (iface_info_objid, OPC_OBJTYPE_GENERIC);
		
	/* Exit if no QoS is configured. */
	if (num_rows == 0)
		FOUT;
	
	/* Initialize the QoS package */
	oms_qm_package_init ();
	
	/* Initialize the policies list. */
	op_prg_list_init (&policies_list);
	
	/* Create a database for storing local QoS profiles. */
	profiles_dbase_ptr = ip_qos_profiles_database_create (module_data_ptr);
		
	/* Loop through all the configured qos aware interfaces. */
	for (i = 0; i < num_rows; i++)
		{	
		/* Get the i-th interaface objid. */
		ith_attr_objid = op_topo_child (iface_info_objid, OPC_OBJTYPE_GENERIC, i);

		/* Process the QoS information on this interface. */
		ip_qos_iface_info_process (attr_objid, ith_attr_objid, qos_ifaces_lptr, 
			profiles_dbase_ptr, &policies_list, OPC_FALSE);
		
		/* Check Subinterface Info. */
		
		/* Obtain the subintefaces intfo compound attribute. */
		op_ima_obj_attr_get (ith_attr_objid, "Subinterface Information" , &sub_iface_info_objid);
		
		/* Get the number of qos aware subinterfaces. */
		num_sub_ifaces = op_topo_child_count (sub_iface_info_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through the configured QoS aware subinterfaces. */
		for (j = 0; j < num_sub_ifaces; j++)
			{
			/* Get the j-th subinteraface objid. */
			jth_subiface_objid = op_topo_child (sub_iface_info_objid, OPC_OBJTYPE_GENERIC, j);
		
			/* Process the QoS information on this sub-interface. */
            ip_qos_iface_info_process (attr_objid, jth_subiface_objid, qos_ifaces_lptr, 
				profiles_dbase_ptr, &policies_list, OPC_TRUE); 
						
			}
		}
    	
	/* Free memory used by the local profiles */
	/* database and the policies list.        */
	ip_qos_local_profiles_memory_free (profiles_dbase_ptr, &policies_list);
	
	FOUT;
	}


OMSC_EXPORT  int *
ip_qos_pq_priority_mapping_obtain (int * priority_label, int num_queues)
	{	
	int                         i, j, q_index, max = -1;
    int *                       priority_mapping;
	
	/**  This function creates and returns an integer array that mapps       **/
	/**  priorities to queue id's. The mapping is obtained by inverting the  **/
	/**  queue id to priority mapping stored in the priority_label array.    **/
	/**  The value of priority_mapping stored in the kth index gives the     **/
	/**  queue with the k-th highest priority.                               **/
	FIN (ip_qos_pq_priority_mapping_obtain (priority_label, num_queues));
    
	/* Allocate memory for the priority_mapping array. */
	priority_mapping = (int *) op_prg_mem_alloc (num_queues * sizeof (int)); 
			
	/* Loop through the priority_mapping index from high priority to low priority. */
	for (i = (num_queues - 1); i > -1; i--) 
		{	
		/* Loop through the queues to find the queue with the highest priority.   */
    	/* Store its priority value in max and its queue_id in queue_index.       */    
		for(j = 0; j < num_queues; j++)
			{
		      if (priority_label[j] >= max)
				  {
				  max = priority_label[j];
				  q_index = j;
				  }
			}
		/* Store the q_index of the queue with next highest priority.  */
   		priority_mapping [i] = q_index ;
	
		/* Change the priority_label of this queue to a negative value so that it   */
		/* is not picked again in the next iteration as the highest priority queue. */
		priority_label [q_index] = -1;
		
		/* Reset the max value so that it can be used in the next iteration. */
		max = -1;
		}	
		
	FRET (priority_mapping);
	}

/* ----------------------------- Internal Functions -------------------------*/
static void
ip_qos_llq_hier_setup (OmsT_Qm_Info* qm_info, const char* qprofile_name, 
	OmsT_Qm_Attributes* genq_attribs_ptr, OmsT_Qm_Attributes* llq_attribs_ptr)
	{
	OmsT_Buffer_Pool_Handle		buf_subpoolhandle;
	OmsT_Buffer_Create			status;		
	OmsT_Qm_Queue_Pool*			main_qpool_ptr = OPC_NIL;
	OmsT_Qm_Attributes*			main_attribs_ptr = OPC_NIL;
	
	/** Setup a main queue pool with PQ and two queue sub-pools		**/
	/** The LLQ sub-pool will operate with PQ and other sub-pool	**/
	/** will operate with user configured scheme (CQ/WFQ). 			**/	
	FIN (ip_qos_llq_hier_setup (qm_info, genq_attribs_ptr, llq_attribs_ptr));
	
	/* -- 1. Create and set of attributes for the main pool --	*/
	main_attribs_ptr = ip_qos_attributes_create (IpT_Mother_Pool, 2 /*signify child q-pools */, 
		(int)OmsC_Buffer_Parent_Limit, OPC_FALSE /*create_queue_config_flag*/);
		
	qm_info->child_queue_pool_ptr = main_qpool_ptr = 
		ip_qos_queue_pool_create (qm_info, 	OmsC_Qm_Priority_Queuing, 
			qm_info->buffer_pool_handle, main_attribs_ptr, OMSC_CREATE_QPOOLS);	

	/* Since the main pool is serviced with PQ, setup priority mapping */
	main_attribs_ptr->priority_mapping = (int*) op_prg_mem_alloc (
		sizeof (int) * main_attribs_ptr->no_queues);

		
		
	/* -- 2.Creating buffer and queue sub-pools for queues in the LLQ scheme -- */
	buf_subpoolhandle = oms_buffer_pk_subpool_create (qm_info->buffer_pool_handle,
		(int)OmsC_Buffer_Parent_Limit, (int)OmsC_Buffer_Parent_Limit,
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
		OPC_NIL, OPC_NIL, qm_info, &status);
		
	if (status != OmsC_Buffer_Create_Success)
		ip_qos_error ("Unable to create buffer sub-pool for", qprofile_name);

	/* Create a queue pool for LLQs */
	main_qpool_ptr->queue_pool_parray [0] = ip_qos_queue_pool_create (qm_info, 
		OmsC_Qm_Priority_Queuing, buf_subpoolhandle, 
		llq_attribs_ptr, OMSC_CREATE_QUEUES);

	/* Store the root pool reference in the LLQ sub-pool */
	main_qpool_ptr->queue_pool_parray [0]->parent_queue_pool_ptr = main_qpool_ptr;
	
	/* Pool with LLQs will be serviced with higher priority than normal qpool.	*/
	/* Higher the index in the priority mapping array, higher the priority.		*/
	main_attribs_ptr->priority_mapping [1] = 0;

	/* Maintain reference to the queue pool which has default queue */
	if (llq_attribs_ptr->default_queue != OMSC_UNASSIGNED)
		qm_info->default_queue_pool_ptr = main_qpool_ptr->queue_pool_parray [0];
		
	
	/* -- 3.Creating buffer and queue sub-pools for queues in the actual scheme -- */
	buf_subpoolhandle = oms_buffer_pk_subpool_create (qm_info->buffer_pool_handle,
		(int)OmsC_Buffer_Parent_Limit, (int)OmsC_Buffer_Parent_Limit,
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
		OPC_NIL, OPC_NIL, qm_info, &status);
		
	if (status != OmsC_Buffer_Create_Success)
		ip_qos_error ("Unable to create buffer sub-pool for", qprofile_name);

	/* Create queue pool for normal queues (WFQ/CQ) */
	main_qpool_ptr->queue_pool_parray [1] = ip_qos_queue_pool_create (qm_info, 
		qm_info->queue_processing_scheme, buf_subpoolhandle, 
		genq_attribs_ptr, OMSC_CREATE_QUEUES);

	/* Store the root pool reference in the data sub-pool */
	main_qpool_ptr->queue_pool_parray [1]->parent_queue_pool_ptr = main_qpool_ptr;
	
	/* Pool with LLQs will be serviced with higher priority than normal qpool.	*/
	/* Higher the index in the priority mapping array, higher the priority.		*/
	main_attribs_ptr->priority_mapping [0] = 1;
	
	/* Maintain reference to the queue pool which has default queue */	
	if (genq_attribs_ptr->default_queue != OMSC_UNASSIGNED)
		qm_info->default_queue_pool_ptr = main_qpool_ptr->queue_pool_parray [1];
	
	FOUT;
	}


static Compcode
ip_qos_enqueue_index_find (OmsT_Qm_Queue_Pool* qpool_ptr, const IpT_Pkt_Info* pkt_info_ptr, 
	int* enq_id_ptr, Packet* PRG_ARG_UNUSED(pkptr))
	{
	int					list_index 							= 0;	
	int					queue_index 						= OMSC_UNASSIGNED;
	OmsT_Qm_Attributes*	ip_attribs_ptr 						= OPC_NIL;	
	OmsT_Qm_IP_Classification_Criteria*	classify_info_ptr 	= OPC_NIL;	
	
	/** Loop through each classification criteria and check for a match **/
	FIN (ip_qos_enqueue_index_find (qpool_ptr, pkt_info_ptr, enq_id_ptr));
	
	/* With FIFO, all packets are enqueued in queue # 0 */
	if (qpool_ptr->queue_processing_scheme == OmsC_Qm_FIFO_Queuing)
		{
		*enq_id_ptr = 0;
		
		FRET (OPC_COMPCODE_SUCCESS);
		}

	/* Cache reference to attributes for fast reference */
	ip_attribs_ptr = (OmsT_Qm_Attributes *) qpool_ptr->attributes_ptr;
	
	/* Assign list index to the indice of the last element of the list.	*/
	list_index = op_prg_list_size (&ip_attribs_ptr->classification_list) -1;
	
	/* Determine the queue in which the packet should be		*/
	/* according to its tos, protocol, source and destination	*/
	/* addresses, source and destination ports.					*/
	while (list_index >= 0)
	    {
		Boolean match_found = OPC_FALSE;

	 	/* Access one element of the list of criteria. */
	 	classify_info_ptr = (OmsT_Qm_IP_Classification_Criteria *) 
			op_prg_list_access (&ip_attribs_ptr->classification_list, list_index);

		if (classify_info_ptr->classifier_criteria.classifier_type == OmsC_Qm_Classifier_Class_Map)			
			{
			OmsT_Qm_Class_Map	class_map;
			int					ith_class;
			
			class_map = classify_info_ptr->classifier_criteria.classifier_definition.class_map;
			
			/* Try to match on the class name. */ 
			match_found = ip_qos_class_name_match (class_map, pkt_info_ptr);
			
			if ((match_found == OPC_FALSE)  && (pkt_info_ptr->class_name == OPC_NIL))
				{
				/* Try to match on the class classification criteria. */ 
			
				for (ith_class = 0; ith_class < class_map.num_of_match_props; ith_class++)
					{
					match_found = ip_qos_criteria_match (class_map.property_definition_tbl [ith_class], pkt_info_ptr);
			
					if (!match_found && (class_map.match_type == OmsC_Qm_Match_All))
						break;
					if (match_found && (class_map.match_type == OmsC_Qm_Match_Any))
						break;
					}
				}
			}
		else if (classify_info_ptr->classifier_criteria.classifier_type == OmsC_Qm_Classifier_Global_Config)
			{
			OmsT_Qm_Global_Config_Classifier global_classifier_info;
			
			global_classifier_info = classify_info_ptr->classifier_criteria.classifier_definition.global_classifier;

			match_found = ip_qos_criteria_match_compatibility (global_classifier_info, pkt_info_ptr);
			}
		else if (classify_info_ptr->classifier_criteria.classifier_type == OmsC_Qm_Classifier_Single_Match_Property)
			{
			OmsT_Qm_Property_Definition		prop_def = IP_QOS_DEFAULT_PROPERTY;
			
			prop_def = classify_info_ptr->classifier_criteria.classifier_definition.match_definition;
			match_found = ip_qos_criteria_match (prop_def, pkt_info_ptr);
			}
		
		if (match_found)
			{
			/* A queue matches the criteria - break the while...loop */
			queue_index = classify_info_ptr->queue_id;

			break;
			}
		else
			{
			/* Decrement classify-scheme-list index */
			/* and continue the while....loop.		*/
			list_index --;
			}
		}

	/* No queue matched packet's criteria */
	if (list_index < 0)
		FRET (OPC_COMPCODE_FAILURE);

	/* Memorizes the index of the queue in which the packet	*/
	/* should be put according to its tos, protocol...		*/
	*enq_id_ptr = queue_index;	
	
	FRET (OPC_COMPCODE_SUCCESS);
	}

OMSC_EXPORT int
ip_qos_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr)
	{
	int 	weight_int 			= 0;
	int		p_index    			= 0;
	int		q_index				= 0;
	double  attrib_value_dbl 	= 0.0;
	
	/** This function goes over all the sub pools and their **/
	/** queues and add up the weights of all the queues and **/
	/** return it back                                      **/
	FIN (ip_qos_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr));
	
	if (pool_ptr != OPC_NIL)
		{
		if (pool_ptr->queue_pool_parray != OPC_NIL)
			{
			for (p_index = 0; p_index < pool_ptr->attributes_ptr->no_queues; p_index++)
				{
				weight_int += ip_qos_get_pool_weight (pool_ptr->queue_pool_parray [p_index]);
				}
			}
		else
			{
			for (q_index = 0; q_index < pool_ptr->attributes_ptr->no_queues; q_index++)
				{
				/* Get the weight of the queue.	                */
				ip_qos_attribute_value_get (pool_ptr, OmsC_Qm_Weight, q_index, &attrib_value_dbl);
				weight_int += (int) attrib_value_dbl;
				}
			}
		}
	
	FRET (weight_int);
	
	}

static void
ip_qos_warn (const char* msg_str1)
    {
    /** Prints out an error message  **/
    FIN (ip_qos_warn (char* msg_str));

    /* End the simulation.  */
    op_sim_message (msg_str1, OPC_NIL);

    FOUT;
    }

static void
ip_qos_error (const char* msg_str1, const char* msg_str2)
    {
    /** Prints out an error message and ends the simulation.    **/
    FIN (ip_qos_error (char* msg_str));

    /* End the simulation.  */
    op_sim_end ("Simulation Terminated by the IP QoS Support",
                msg_str1, msg_str2, OPC_NIL);

    FOUT;
    }


static void
ip_qos_iface_info_process (Objid qos_attr_objid, Objid iface_objid, List * qos_ifaces_lptr, 
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, List * policies_lptr, Boolean is_subiface)
    {
    Compcode status;
	Objid  qos_scheme_objid;
	Objid  hold_q_objid;
	int    hold_q_capacity = -1;
	int    bandwidth;
	char   iface_name [256];
	
	IpT_QoS_Bandwidth_Type  bw_type;
	IpT_QoS_Iface_Info   * iface_qos_info_ptr;
	IpT_QoS_Iface_Config * qos_iface_config_ptr = OPC_NIL;
	
   /* The function processes QoS information configured on an IP interfaces. */
    FIN (ip_qos_iface_info_process (Objid iface_objid, List * qos_ifaces_lptr, ...));
	
	/* Allocate memory for the interface qos struct. */
	iface_qos_info_ptr = (IpT_QoS_Iface_Info *) op_prg_mem_alloc (sizeof (IpT_QoS_Iface_Info));
	
	/* Initialize the interface qos struct. */
	iface_qos_info_ptr->hold_q_capacity    = (int) OmsC_Buffer_Parent_Limit;
	iface_qos_info_ptr->reserved_bandwidth = 1.0; 
	iface_qos_info_ptr->bandwidth_type     = IpC_QoS_Relative_Bandwidth;
	iface_qos_info_ptr->buffer_size        = 1000000; 
	iface_qos_info_ptr->in_car_info        = OPC_NIL;
	iface_qos_info_ptr->out_car_info       = OPC_NIL;
	iface_qos_info_ptr->scheduling_info    = OPC_NIL;
	iface_qos_info_ptr->red_info           = OPC_NIL;
	iface_qos_info_ptr->in_shaping_info    = OPC_NIL;
	iface_qos_info_ptr->out_shaping_info   = OPC_NIL;

	op_prg_list_init (&iface_qos_info_ptr->in_marking_list);
	op_prg_list_init (&iface_qos_info_ptr->out_marking_list);
	
	
	/* Obtain the interface name. */
	op_ima_obj_attr_get (iface_objid, "Name" , iface_name);
		
	iface_qos_info_ptr->iface_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (iface_name) + 1));
	strcpy (iface_qos_info_ptr->iface_name, iface_name);
		
	/* Obtain and set the interface bandwidth and the bandwidth type. */
	op_ima_obj_attr_get (iface_objid, "Maximum Reserved Bandwidth" , &bandwidth);
	op_ima_obj_attr_get (iface_objid, "Reserved Bandwidth Type" , &bw_type);
		
	if (bandwidth > 0)
		{
		if (bw_type == IpC_QoS_Relative_Bandwidth)
			{
			/* Relative bandwidth. */
			iface_qos_info_ptr->reserved_bandwidth = ((double) bandwidth)/100.0;
			}
		else
			{
			/* Absolute bandwidth. */
			iface_qos_info_ptr->reserved_bandwidth = (double) bandwidth; 
			}

        iface_qos_info_ptr->bandwidth_type = bw_type;
		}
	else
		{
		iface_qos_info_ptr->reserved_bandwidth = 1.0;
		}
		
	
	if (is_subiface)
		{
		/* This is a sub-interface. */
		iface_qos_info_ptr->buffer_size = 1000000;
		}
	else
		{
		/* Obtain and set the interface buffer size. */
		op_ima_obj_attr_get (iface_objid, "Buffer Size" , &iface_qos_info_ptr->buffer_size);
		
		/* Obtain the hold queue capacity. */
		op_ima_obj_attr_get (iface_objid, "Hold Queue Capacity", &hold_q_objid);
		hold_q_objid = op_topo_child (hold_q_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (hold_q_objid, "Outbound", &hold_q_capacity);
	
		/* Set the hold queue capacity in the iface info. */
		if (hold_q_capacity < 0)
			iface_qos_info_ptr->hold_q_capacity = (int) OmsC_Buffer_Parent_Limit;
		else 
			iface_qos_info_ptr->hold_q_capacity = hold_q_capacity;
		}
	
	/* Obtain the QoS Scheme objid. */
	status = op_ima_obj_attr_get (iface_objid, "QoS Scheme", &qos_scheme_objid);
	if (status == OPC_COMPCODE_FAILURE)
		ip_qos_error ("Unable to get QoS Scheme attribute.", OPC_NIL);
        
	/* Sort the qos information for the interface. */
	ip_qos_iface_attribute_sort (profiles_dbase_ptr, iface_qos_info_ptr, qos_attr_objid, qos_scheme_objid, policies_lptr);
		
	/* Create profiles for QoS mechanisms configured on this interface. */ 
	ip_qos_iface_profiles_create (profiles_dbase_ptr, &qos_iface_config_ptr, iface_qos_info_ptr, qos_attr_objid);

	if (qos_iface_config_ptr != OPC_NIL)
		{
		/* Insert the QoS iface configuration into the list */
		op_prg_list_insert (qos_ifaces_lptr, qos_iface_config_ptr, OPC_LISTPOS_TAIL);
		}
	
	
	FOUT;
	}


static void
ip_qos_iface_attribute_sort (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid qos_attr_objid, 
	Objid qos_scheme_objid, List * policies_lptr)
    {
	Compcode status;
	Objid    jth_attr_objid;
	Objid    traf_policies_objid = OPC_OBJID_INVALID; 
	int      j;
    int      num_entries;
	char     scheme_name [256];

	IpT_QoS_Scheme_Type     scheme_type;
	IpT_QoS_Mechanism_Info * qos_mechanism_info_ptr;
	
	/* This function sorts the QoS infromation configured on the   */
	/* interface into one of the following categories: scheduling, */
	/* in/out CAR and RED (policing).                              */
    FIN (ip_qos_iface_attribute_sort (iface_qos_info_ptr,... ));

	num_entries = op_topo_child_count (qos_scheme_objid, OPC_OBJTYPE_GENERIC);
		
	for (j = 0; j < num_entries; j++)
		{
		jth_attr_objid = op_topo_child (qos_scheme_objid, OPC_OBJTYPE_GENERIC, j);
			
		op_ima_obj_attr_get (jth_attr_objid, "Type", &scheme_type);
		op_ima_obj_attr_get (jth_attr_objid, "Name", scheme_name);
			
		/* Allocate memory for the qos mechanism info. */
		qos_mechanism_info_ptr = (IpT_QoS_Mechanism_Info *) op_prg_mem_alloc 
			(sizeof (IpT_QoS_Mechanism_Info));
		
		/* Set the profile name in the info ptr. */
		qos_mechanism_info_ptr->profile_name = (char *) op_prg_mem_alloc
		(sizeof (char) * (strlen (scheme_name) + 1));
		strcpy (qos_mechanism_info_ptr->profile_name, scheme_name);
		
		qos_mechanism_info_ptr->type = scheme_type;
		
		if ((scheme_type == IpC_QoS_In_Traffic_Policy) || (scheme_type == IpC_QoS_Out_Traffic_Policy))
			{
			/* This is a traffic policy. */
			
			/* Obtain the Traffic Policies attribute objid. */
			if (traf_policies_objid == OPC_OBJID_INVALID)
				{
				/* Obtain the ip qos attribute objid and store it in module data. */
				status = op_ima_obj_attr_get (qos_attr_objid, "Traffic Policies" , &traf_policies_objid);
				if (status == OPC_COMPCODE_FAILURE)
					ip_qos_error ("Unable to get Traffic Policies attribute.", OPC_NIL);
				}
			
			/* Process the policy. */
			ip_qos_policy_process (profiles_dbase_ptr, iface_qos_info_ptr, traf_policies_objid, qos_mechanism_info_ptr, policies_lptr);
			
			}
		else
			{	
			Boolean    profile_not_used = OPC_TRUE;
				
			/* Indicate that this profile does not come from a policy. */
			qos_mechanism_info_ptr->policy_list_ptr = OPC_NIL;
				
			if ((scheme_type == IpC_QoS_DWFQ_Class_Based) || (scheme_type == IpC_QoS_FIFO) ||
				(scheme_type == IpC_QoS_WFQ_Class_Based)  || (scheme_type == IpC_QoS_DWRR) ||
				(scheme_type == IpC_QoS_WFQ_Flow_Based)   || (scheme_type == IpC_QoS_MDRR) ||
				(scheme_type == IpC_QoS_Custom_Queuing)   || (scheme_type == IpC_QoS_MWRR) ||
				(scheme_type == IpC_QoS_Priority_Queuing))
				{
				/* This is a scheduling mechanism. */
				
				if (iface_qos_info_ptr->scheduling_info == OPC_NIL)
					{
					iface_qos_info_ptr->scheduling_info = qos_mechanism_info_ptr;
					profile_not_used = OPC_FALSE;
					}
				else
					{
					/* Scheduling info already specified. */	
					qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
						iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_info_ptr->profile_name, 
						(char *) "scheduling");
					}					
				}
				
			else if (scheme_type == IpC_QoS_Inbound_Policing)
				{
				if (iface_qos_info_ptr->in_car_info == OPC_NIL)
					{
					iface_qos_info_ptr->in_car_info = qos_mechanism_info_ptr;
					profile_not_used = OPC_FALSE;
					}
				else
					{
					/* Incoming CAR info already specified. */
					qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
						iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_info_ptr->profile_name, 
						(char *) "incoming CAR");
					}
				}

			else if (scheme_type == IpC_QoS_Outbound_Policing)
				{
				if (iface_qos_info_ptr->out_car_info == OPC_NIL)
					{
					iface_qos_info_ptr->out_car_info = qos_mechanism_info_ptr;
					profile_not_used = OPC_FALSE;
					}
				else
					{
					/* Outgoing CAR info already specified. */
					qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
						iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_info_ptr->profile_name, 
						(char *) "outgoing CAR");
					}
				}	
			
			else if (scheme_type == IpC_QoS_RED)
				{
				if (iface_qos_info_ptr->red_info == OPC_NIL)
					{	
					iface_qos_info_ptr->red_info = qos_mechanism_info_ptr;
					profile_not_used = OPC_FALSE;
					}
				else
					{
					/* RED info already specified. */
					qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
						iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_info_ptr->profile_name, 
						(char *) "RED");
					}
				}
			else
				{
				/* Scheme is not supported (e.g. traffic shaping).*/
				}
			
			    if (profile_not_used)
					{
					/* Free the allocated memory. */
					op_prg_mem_free (qos_mechanism_info_ptr->profile_name);
					op_prg_mem_free (qos_mechanism_info_ptr);
					}
				}						
		}
		
	FOUT;
    }


static void
ip_qos_policy_process (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid traf_policies_objid, 
	IpT_QoS_Mechanism_Info * qos_mechanism_info_ptr, List * policies_lptr) 
	{
	int      policies_list_size, i;
	int      marking_list_size;
	Objid    kth_policy_objid;
	Objid    policy_config_objid;
	char     policy_name [256];	
	char     new_profile_name [256];
	Boolean  policy_found_in_the_list = OPC_FALSE;
	
	IpT_QoS_Policy_Info  *   policy_info_ptr;
	IpT_QoS_Policy_Entry *   policy_entry_ptr;
	IpT_QoS_Marking_Entry  * marking_entry_ptr;
	IpT_QoS_Mechanism_Info * new_qos_mech_info_ptr;
	IpT_QoS_Class_Marking_Info * class_marking_info;
	
	/* This function sorts the QoS information configured in a traffic policy.  */
	/* The information in the policy is sorted into the following categories:   */
	/* scheduling, in/out CAR and Policing (RED). The policy entries for each   */
	/* category are stored in a list whose elements contain the class name and  */
	/* and the corresponding profile name. The list is then attached to the     */
	/* iface_qos_info_ptr->"mechanism"_info.                                    */ 
	
    FIN (ip_qos_policy_process (IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid qos_attr_objid, ...));

	/* Obtain the policies list size. */
	policies_list_size = op_prg_list_size (policies_lptr);

	strcpy (policy_name, qos_mechanism_info_ptr->profile_name);
	
	/* Search the list of processed policies to find out  */
	/* whether this policy has already been processed.    */
	for (i = 0; i < policies_list_size; i++)
		{
		policy_info_ptr = (IpT_QoS_Policy_Info *) op_prg_list_access (policies_lptr, i);
		
		if (strcmp (policy_name, policy_info_ptr->policy_name) == 0)
			{
			/*  Found entry corresponding to the scheme name. */
			policy_found_in_the_list = OPC_TRUE;
			break;
			}		
		}
  
	if (policy_found_in_the_list == OPC_FALSE)
		{
		/* Policy was not found in the processed policies list. Obtain the policy  */
		/* infromation directly from the configured model attributes.              */
		kth_policy_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
				qos_mechanism_info_ptr->profile_name, traf_policies_objid, "Policy Name");
		
		if (kth_policy_objid != OPC_OBJID_INVALID)
			{
			Objid   class_objid;
			Objid   class_info_objid;
			Objid   class_info_entry_objid;
			int     num_classes, class_counter;
			int     num_info_entries, entries_counter;
			char    class_name   [256];
			char    profile_name [256];
			IpT_QoS_Scheme_Type   property_type = IpC_QoS_Unknown;
			OmsT_Qm_Property_Type  set_property_type = OmsC_Qm_Specify;

			op_ima_obj_attr_get (kth_policy_objid, "Configuration", &policy_config_objid);
		
			num_classes = op_topo_child_count (policy_config_objid, OPC_OBJTYPE_GENERIC);
			
			/* Allocate memory for the policy info. */
			policy_info_ptr = (IpT_QoS_Policy_Info *) op_prg_mem_alloc (sizeof (IpT_QoS_Policy_Info));
		
			/* Initialize the scheduling type. */
			policy_info_ptr->scheduling_type = IpC_QoS_Unknown;
			
			/* Set the policy name. */
			policy_info_ptr->policy_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (policy_name) + 1));
			strcpy (policy_info_ptr->policy_name, policy_name);
		
			op_prg_list_init (&policy_info_ptr->scheduling_info_list);
			op_prg_list_init (&policy_info_ptr->in_car_info_list);
			op_prg_list_init (&policy_info_ptr->out_car_info_list);
			op_prg_list_init (&policy_info_ptr->red_info_list);
		    op_prg_list_init (&policy_info_ptr->in_marking_info_list);
			op_prg_list_init (&policy_info_ptr->out_marking_info_list);
			
			
			/* Loop through all the classes to find underlying qos mechanisms. */
			for (class_counter = 0; class_counter < num_classes; class_counter++)
				{
				class_objid = op_topo_child (policy_config_objid, OPC_OBJTYPE_GENERIC, class_counter);
				op_ima_obj_attr_get (class_objid, "Class Name", class_name);
				op_ima_obj_attr_get (class_objid, "Set Info", &class_info_objid);
						
				num_info_entries = op_topo_child_count (class_info_objid, OPC_OBJTYPE_GENERIC);
						
				for (entries_counter = 0; entries_counter < num_info_entries; entries_counter++)
					{
					class_info_entry_objid = op_topo_child (class_info_objid, OPC_OBJTYPE_GENERIC, entries_counter);
					op_ima_obj_attr_get (class_info_entry_objid, "Set Property", &property_type);
							
					if (property_type > IpC_QoS_Unknown)
						{
						/* Typecast the property type into a set_property in case this is a marking entry. */
						set_property_type = (OmsT_Qm_Property_Type) property_type;
						
						op_ima_obj_attr_get (class_info_entry_objid, "Set Value", profile_name);
								
						if (qos_mechanism_info_ptr->type == IpC_QoS_In_Traffic_Policy)
							{
							/* This is an inbound traffic policy.           */
							/* Only in CAR is supported, no scheduling or RED. */
						
							if (property_type == IpC_QoS_Policing)
								{
								policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Policy_Entry));
							
								policy_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
								strcpy (policy_entry_ptr->class_name, class_name);
							
								policy_entry_ptr->profile_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (profile_name) + 1));
								strcpy (policy_entry_ptr->profile_name, profile_name);
							
								/* Insert an entry to the in CAR list. */
								op_prg_list_insert (&policy_info_ptr->in_car_info_list, policy_entry_ptr, OPC_LISTPOS_TAIL);
							
								}							
							
							else if ((set_property_type == OmsC_Qm_Dscp)       || 
								(set_property_type == OmsC_Qm_Ip_Precedence)   ||
								(set_property_type == OmsC_Qm_Type_of_Service) || 
								(set_property_type == OmsC_Qm_Forwarding_Class))     
								{
								/* This is a packet marking entry. */								
								
								marking_entry_ptr = (IpT_QoS_Marking_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Marking_Entry));
							
								marking_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
								strcpy (marking_entry_ptr->class_name, class_name);
								
								/* Allocate memory for the set_property_ptr. */
								marking_entry_ptr->set_property_ptr = (OmsT_Qm_Property_Definition *) 
									op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition));
								
								marking_entry_ptr->set_property_ptr->property = set_property_type;
								marking_entry_ptr->set_property_ptr->table.num_entries = 0;								
		
								switch (set_property_type)
									{
									case (OmsC_Qm_Dscp):
									case (OmsC_Qm_Ip_Precedence):
									case (OmsC_Qm_Type_of_Service):
									     marking_entry_ptr->set_property_ptr->value.tos = ip_qos_tos_from_name_get (profile_name, OPC_NIL); 
									     break;
									case (OmsC_Qm_Forwarding_Class):
										 /* Get the queue number from the forwarding class name */
										 marking_entry_ptr->set_property_ptr->value.queue_number = 
											 ip_qos_q_number_from_fw_class_get (profiles_dbase_ptr, profile_name);
									     break;	 
      	 						    default:
									     break;	
									}
								
								/* Insert an entry to the incoming packet marking list. */
								op_prg_list_insert (&policy_info_ptr->in_marking_info_list, marking_entry_ptr, OPC_LISTPOS_TAIL);
								}
							else
								{
								/* Scheduling or RED are not suppported on an incoming interface. */
								qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Unsupport_In_Iface_Scheme, op_id_self(), 
								(char *) "N/A", policy_name, profile_name, (char *) "N/A");
								}
							}
						else
							{
							/* This is an outbound traffic policy.        */
							/* Sheduling, RED and out CAR are all supported. */
							
						    if ((property_type == IpC_QoS_DWFQ_Class_Based) || (property_type == IpC_QoS_MWRR) ||
								(property_type == IpC_QoS_WFQ_Class_Based)  || (property_type == IpC_QoS_DWRR) ||
								(property_type == IpC_QoS_WFQ_Flow_Based)   || (property_type == IpC_QoS_MDRR))
								{
								/* Scheduling mechanism. */
								
								if (policy_info_ptr->scheduling_type == IpC_QoS_Unknown)
									{
									/* This is the first scheduling entry for this policy. */
									policy_info_ptr->scheduling_type = property_type;
									}
								else
									{
									if (policy_info_ptr->scheduling_type !=  property_type)
										{
										/* The scheduling type conflicts with a previous scheduling entry. */
										/* There can be only one type of scheduling used in a policy.      */
										qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_Scheduling, op_id_self(), 
											(char *) "N/A", policy_name, profile_name, (char *) "N/A");
										continue;
										}
									}
								
								policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Policy_Entry));
							
								policy_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
									strcpy (policy_entry_ptr->class_name, class_name);
							
								policy_entry_ptr->profile_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (profile_name) + 1));
								strcpy (policy_entry_ptr->profile_name, profile_name);
							
								/* Insert an entry to the scheduling list. */
								op_prg_list_insert (&policy_info_ptr->scheduling_info_list, policy_entry_ptr, OPC_LISTPOS_TAIL);
									
								}
						
							else if (property_type == IpC_QoS_Policing)
								{
								policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Policy_Entry));
								
								policy_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
								strcpy (policy_entry_ptr->class_name, class_name);
							
								policy_entry_ptr->profile_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (profile_name) + 1));
								strcpy (policy_entry_ptr->profile_name, profile_name);
														
								/* Insert an entry to the out CAR list. */
								op_prg_list_insert (&policy_info_ptr->out_car_info_list, policy_entry_ptr, OPC_LISTPOS_TAIL);
								}
						
							else if (property_type == IpC_QoS_RED)
								{
								policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Policy_Entry));
							
								policy_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
								strcpy (policy_entry_ptr->class_name, class_name);
							
								policy_entry_ptr->profile_name = (char *) op_prg_mem_alloc
								(sizeof (char) * (strlen (profile_name) + 1));
								strcpy (policy_entry_ptr->profile_name, profile_name);
														
								/* Insert an entry to the RED list. */
								op_prg_list_insert (&policy_info_ptr->red_info_list, policy_entry_ptr, OPC_LISTPOS_TAIL);
								}

							else if ((set_property_type == OmsC_Qm_Dscp) || (set_property_type == OmsC_Qm_Ip_Precedence) ||
								(set_property_type == OmsC_Qm_Type_of_Service))     
								{
								/* This is a packet marking entry. */
								
								marking_entry_ptr = (IpT_QoS_Marking_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Marking_Entry));
							
								marking_entry_ptr->class_name = (char *) op_prg_mem_alloc
									(sizeof (char) * (strlen (class_name) + 1));
								strcpy (marking_entry_ptr->class_name, class_name);
								
								/* Allocate memory for the set_property_ptr. */
								marking_entry_ptr->set_property_ptr = (OmsT_Qm_Property_Definition *) 
									op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition));
								
								marking_entry_ptr->set_property_ptr->property = set_property_type;
								marking_entry_ptr->set_property_ptr->table.num_entries = 0;								
		
								switch (set_property_type)
									{
									case (OmsC_Qm_Dscp):
									case (OmsC_Qm_Ip_Precedence):
									case (OmsC_Qm_Type_of_Service):
									     marking_entry_ptr->set_property_ptr->value.tos = ip_qos_tos_from_name_get (profile_name, OPC_NIL); 
									     break;
      	 						    default:
									     break;	
									}
								
								/* Insert an entry to the incoming packet marking list. */
								op_prg_list_insert (&policy_info_ptr->out_marking_info_list, marking_entry_ptr, OPC_LISTPOS_TAIL);
								}
							}											
						}
							
					}
				}				
			/* Insert the processed policy into the policies list. */
			op_prg_list_insert (policies_lptr, policy_info_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	if (policy_found_in_the_list || (kth_policy_objid != OPC_OBJID_INVALID))
		{	
		/* Create a new profile name to indicate  */
		/* that the profile comes from a policy.  */
		strcpy (new_profile_name, "from_policy:");
		strcat (new_profile_name, policy_info_ptr->policy_name);
				
		/* Check whether there is any incoming CAR information in the policy. */
		if (op_prg_list_size (&policy_info_ptr->in_car_info_list) > 0)
			{
		    /* Append incoming CAR info to the interface info. */
			if (iface_qos_info_ptr->in_car_info == OPC_NIL)
				{
				/* Append incoming CAR info to the interface info. */
				iface_qos_info_ptr->in_car_info = (IpT_QoS_Mechanism_Info *) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Mechanism_Info));
				
				new_qos_mech_info_ptr = iface_qos_info_ptr->in_car_info;
				
				/* Set the new profile name. */	
			    new_qos_mech_info_ptr->profile_name = (char *) op_prg_mem_alloc
					(sizeof (char) * (strlen (new_profile_name) + 1));
				strcpy (new_qos_mech_info_ptr->profile_name, new_profile_name);
										
				new_qos_mech_info_ptr->type = qos_mechanism_info_ptr->type;
				
				new_qos_mech_info_ptr->policy_list_ptr = &policy_info_ptr->in_car_info_list;
				}
			else
				{
				/* Incoming CAR info already specified at this interface. */
				/* We will ignore the new information. Notify the user.   */
				qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
					iface_qos_info_ptr->iface_name, (char *) "N/A", new_profile_name, (char *) "incoming CAR");
				}
			}
		
		/* Check whether there is any outgoing CAR information in the policy. */
		if (op_prg_list_size (&policy_info_ptr->out_car_info_list) > 0)
			{
		    /* Append outgoing CAR info to the interface info. */
			if (iface_qos_info_ptr->out_car_info == OPC_NIL)
				{
				/* Append outgoing CAR info to the interface info. */
				iface_qos_info_ptr->out_car_info = (IpT_QoS_Mechanism_Info *) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Mechanism_Info));
				
				new_qos_mech_info_ptr = iface_qos_info_ptr->out_car_info;
				
				/* Set the new profile name. */	
			    new_qos_mech_info_ptr->profile_name = (char *) op_prg_mem_alloc
					(sizeof (char) * (strlen (new_profile_name) + 1));
				strcpy (new_qos_mech_info_ptr->profile_name, new_profile_name);
				
				new_qos_mech_info_ptr->type = qos_mechanism_info_ptr->type;
				
				new_qos_mech_info_ptr->policy_list_ptr = &policy_info_ptr->out_car_info_list;
				}
			else
				{
				/* Outgoing CAR info already specified at this interface. */
				/* We will ignore the new information. Notify the user.   */
				qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
					iface_qos_info_ptr->iface_name, (char *) "N/A", new_profile_name, (char *) "outgoing CAR");
				}
			}
		
		/* Check whether there is any RED information in the policy. */
		if (op_prg_list_size (&policy_info_ptr->red_info_list) > 0)
			{
		    /* Append RED info to the interface info. */
			if (iface_qos_info_ptr->red_info == OPC_NIL)
				{
				/* Append RED info to the interface info. */
				iface_qos_info_ptr->red_info = (IpT_QoS_Mechanism_Info *) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Mechanism_Info));
				
				new_qos_mech_info_ptr = iface_qos_info_ptr->red_info;
				
				/* Set the new profile name. */	
			    new_qos_mech_info_ptr->profile_name = (char *) op_prg_mem_alloc
					(sizeof (char) * (strlen (new_profile_name) + 1));
				strcpy (new_qos_mech_info_ptr->profile_name, new_profile_name);
				
				new_qos_mech_info_ptr->type = qos_mechanism_info_ptr->type;
				
				new_qos_mech_info_ptr->policy_list_ptr = &policy_info_ptr->red_info_list;
				}
			else
				{
				/* RED info already specified at this interface. */
				/* We will ignore the new information. Notify the user.   */
				qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
					iface_qos_info_ptr->iface_name, (char *) "N/A", new_profile_name, (char *) "RED");
				}
			}
		
		/* Check whether there is any scheduling information in the policy. */
		if (op_prg_list_size (&policy_info_ptr->scheduling_info_list) > 0)
			{
		    /* Append scheduling info to the interface info. */
			if (iface_qos_info_ptr->scheduling_info == OPC_NIL)
				{
				/* Append scheduling info to the interface info. */
				iface_qos_info_ptr->scheduling_info = (IpT_QoS_Mechanism_Info *) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Mechanism_Info));
				
				new_qos_mech_info_ptr = iface_qos_info_ptr->scheduling_info;
				
				/* Set the new profile name. */	
			    new_qos_mech_info_ptr->profile_name = (char *) op_prg_mem_alloc
					(sizeof (char) * (strlen (new_profile_name) + 1));
				strcpy (new_qos_mech_info_ptr->profile_name, new_profile_name);
				
				new_qos_mech_info_ptr->type = policy_info_ptr->scheduling_type;
				
				new_qos_mech_info_ptr->policy_list_ptr = &policy_info_ptr->scheduling_info_list;
				}
			else
				{
				/* scheduling info already specified at this interface. */
				/* We will ignore the new information. Notify the user.   */
				qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Conflict_QoS_Scheme, op_id_self(), 
					iface_qos_info_ptr->iface_name, (char *) "N/A", new_profile_name, (char *) "scheduling");
				}
			}
		
		/* Check whether there is any INCOMING packet marking information in the policy. */
		marking_list_size = op_prg_list_size (&policy_info_ptr->in_marking_info_list);
		if (marking_list_size > 0)
			{					    
			int list_index;
			IpT_QoS_Class_Marking_Info  test_element;
			
			/* Add the new marking info to the interface class marking list. */
			for (list_index = 0; list_index < marking_list_size; list_index++)
				{
				marking_entry_ptr = (IpT_QoS_Marking_Entry *) 
					op_prg_list_access (&policy_info_ptr->in_marking_info_list, list_index);
				
				/* Set the class name in the test element. */
				test_element.class_name = marking_entry_ptr->class_name;
				
				/* Check whether the class already has an entry in the interface marking list. */
			    class_marking_info = (IpT_QoS_Class_Marking_Info * ) 
					op_prg_list_elem_find (&iface_qos_info_ptr->in_marking_list, 
						ip_qos_marking_class_compare_proc, &test_element, OPC_NIL, OPC_NIL);
				
				if (class_marking_info == OPC_NIL)
					{
					/* The class does not have an entry in the list yet. Create and add a new entry. */
					
					class_marking_info = (IpT_QoS_Class_Marking_Info *) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Class_Marking_Info));
					
					class_marking_info->class_name = (char *) op_prg_mem_alloc
						(sizeof (char) * (strlen (marking_entry_ptr->class_name) + 1));
					strcpy (class_marking_info->class_name, marking_entry_ptr->class_name);
										
					op_prg_list_init (&class_marking_info->set_property_list);
					
					/* Append the set info to the element set_property_list. */
					op_prg_list_insert (&class_marking_info->set_property_list, 
						marking_entry_ptr->set_property_ptr, OPC_LISTPOS_TAIL);
					
					/* Append the element for the new class to the interface marking list. */
					op_prg_list_insert (&iface_qos_info_ptr->in_marking_list, class_marking_info, OPC_LISTPOS_TAIL);
					
					}
				else
					{
					/* There already is an element in the list for the given    */
					/* class_name. Append the set_property info to the element. */
					
					op_prg_list_insert (&class_marking_info->set_property_list, 
						marking_entry_ptr->set_property_ptr, OPC_LISTPOS_TAIL);					
					}	
				}
			}
		
		
		/* Check whether there is any OUTGOING packet marking information in the policy. */
		marking_list_size = op_prg_list_size (&policy_info_ptr->out_marking_info_list);
		if (marking_list_size > 0)
			{					    
			int list_index;
			IpT_QoS_Class_Marking_Info  test_element;
			
			/* Add the new marking info to the interface class marking list. */
			for (list_index = 0; list_index < marking_list_size; list_index++)
				{
				marking_entry_ptr = (IpT_QoS_Marking_Entry *) 
					op_prg_list_access (&policy_info_ptr->out_marking_info_list, list_index);
				
				/* Set the class name in the test element. */
				test_element.class_name = marking_entry_ptr->class_name;
				
				/* Check whether the class already has an entry in the interface marking list. */
			    class_marking_info = (IpT_QoS_Class_Marking_Info * ) 
					op_prg_list_elem_find (&iface_qos_info_ptr->out_marking_list, 
						ip_qos_marking_class_compare_proc, &test_element, OPC_NIL, OPC_NIL);
				
				if (class_marking_info == OPC_NIL)
					{
					/* The class does not have an entry in the list yet. Create and add a new entry. */
					
					class_marking_info = (IpT_QoS_Class_Marking_Info * ) op_prg_mem_alloc 
					(sizeof (IpT_QoS_Class_Marking_Info));
					
					class_marking_info->class_name = (char *) op_prg_mem_alloc
						(sizeof (char) * (strlen (marking_entry_ptr->class_name) + 1));
					strcpy (class_marking_info->class_name, marking_entry_ptr->class_name);
										
					op_prg_list_init (&class_marking_info->set_property_list);
					
					/* Append the set info to the element set_property_list. */
					op_prg_list_insert (&class_marking_info->set_property_list, 
						marking_entry_ptr->set_property_ptr, OPC_LISTPOS_TAIL);
					
					/* Append the element for the new class to the interface marking list. */
					op_prg_list_insert (&iface_qos_info_ptr->out_marking_list, class_marking_info, OPC_LISTPOS_TAIL);
					
					}
				else
					{
					/* There already is an element in the list for the given    */
					/* class_name. Append the set_property info to the element. */
					
					op_prg_list_insert (&class_marking_info->set_property_list, 
						marking_entry_ptr->set_property_ptr, OPC_LISTPOS_TAIL);					
					}				
				}
			}		
		}
	else
		{
		/* Policy not found, Write a log message. */
		qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
			policy_name, (char *) "Traffic Policies");
		}
	
	/* Free the memory used by qos_mechanism_info_ptr. */
	op_prg_mem_free (qos_mechanism_info_ptr->profile_name);
	op_prg_mem_free (qos_mechanism_info_ptr);
	
	FOUT;
    }	


static void
ip_qos_iface_profiles_create (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, IpT_QoS_Iface_Config ** qos_iface_config_pptr, 
	IpT_QoS_Iface_Info * iface_qos_info_ptr, Objid qos_attr_objid)
    {
	int                     marking_list_size; 
	char *                  profile_name; 
	IpT_Queuing_Scheme      queuing_scheme;
	IpT_QoS_Mechanism_Info *qos_mechanism_ptr;
	IpT_QoS_Mechanism_Info *red_info_ptr;
	OmsT_Qm_Attributes	   *qm_attr_ptr = OPC_NIL;
	OmsT_Qm_Attributes	   *llq_qm_attr_ptr = OPC_NIL;	
	IpT_QoS_Iface_Config    qos_iface_config, *qos_iface_config_ptr = OPC_NIL;
	Boolean					is_config_needed = OPC_FALSE;
	
	/* This function creates appropriate QoS profiles for the IP interface   */
	/* based on the infromation passed in in the iface_qos_info.             */               
    FIN (ip_qos_iface_profiles_create (profiles_dbase_ptr, qos_iface_config_ptr, ...));

	/* Set the interface name. */
	qos_iface_config.iface_name = iface_qos_info_ptr->iface_name;			
	qos_iface_config.qm_attr_ptr = OPC_NIL;
	qos_iface_config.car_incoming_profile_ptr = OPC_NIL;
	qos_iface_config.car_outgoing_profile_ptr = OPC_NIL;
	qos_iface_config.marking_incoming_info_ptr = OPC_NIL;
	qos_iface_config.marking_outgoing_info_ptr = OPC_NIL;
	
	/* Check wether there is any QoS scheduling configured on the interface. */	
	if (iface_qos_info_ptr->scheduling_info != OPC_NIL)
		{
		/* Cache the scheduling info ptr. */
		qos_mechanism_ptr = iface_qos_info_ptr->scheduling_info;
		
		/* Cache the RED info ptr. */
		red_info_ptr = iface_qos_info_ptr->red_info;
		
		/* Cache the profile name. */
		profile_name = qos_mechanism_ptr->profile_name;		
							
		/* Get the attribute name and the internal queuing  */
		/* scheme based on the configured profile type.     */
						
		switch (qos_mechanism_ptr->type)
			{
			case IpC_QoS_WFQ_Flow_Based:
			/* WFQ/DWFQ Flow-based. */
		    queuing_scheme = IpC_No_Queuing;
			/* Flow-Based WFQ is not supported. */
			qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Unsupport_Flow_Based, op_id_self(), 
				iface_qos_info_ptr->iface_name, (char *) "N/A", profile_name, (char *) "N/A");
			break;
									
			case IpC_QoS_DWFQ_Class_Based:
			/* DWFQ Class-based. */
			queuing_scheme = IpC_WFQ_Queuing;
			qm_attr_ptr = ip_qos_wfq_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);	
			break;

			case IpC_QoS_WFQ_Class_Based:
			/* WFQ Class_based. */
			queuing_scheme = IpC_WFQ_Queuing;
			qm_attr_ptr = ip_qos_wfq_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);
			break;
		
			case IpC_QoS_Custom_Queuing:
			/* Custom Queuing. */
			queuing_scheme = IpC_Custom_Queuing;
			qm_attr_ptr = ip_qos_cq_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);
			break;
				
			case IpC_QoS_Priority_Queuing:
			/* Priority Queuing. */
			queuing_scheme = IpC_Priority_Queuing;
			qm_attr_ptr = ip_qos_pq_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				red_info_ptr, qos_attr_objid);
			break;
				
			case IpC_QoS_FIFO:
			/* FIFO */
			queuing_scheme = IpC_FIFO_Queuing;
			qm_attr_ptr = ip_qos_fifo_profile_get (profiles_dbase_ptr, iface_qos_info_ptr->hold_q_capacity,
				qos_mechanism_ptr, red_info_ptr, qos_attr_objid);
			llq_qm_attr_ptr = OPC_NIL;
			break;
					
			case IpC_QoS_MDRR:
			/* MDRR */
			queuing_scheme = IpC_MDRR_Queuing;
			qm_attr_ptr = ip_qos_xxrr_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);			
			break;
					
			case IpC_QoS_DWRR:
			/* DWRR */
			queuing_scheme = IpC_DWRR_Queuing;
			qm_attr_ptr = ip_qos_xxrr_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);
			break;
			 
			case IpC_QoS_MWRR:
			/* DWRR */
			queuing_scheme = IpC_MWRR_Queuing;
			qm_attr_ptr = ip_qos_xxrr_profile_get (profiles_dbase_ptr, 
				iface_qos_info_ptr->hold_q_capacity, qos_mechanism_ptr, 
				&llq_qm_attr_ptr, red_info_ptr, qos_attr_objid);
			break;
			
			default:
			queuing_scheme = IpC_No_Queuing;
			}
		
		if ((queuing_scheme == IpC_No_Queuing) || ((qm_attr_ptr == OPC_NIL) && (llq_qm_attr_ptr == OPC_NIL)) ) 
			{
			is_config_needed = OPC_FALSE;
			
			/* Invalid queuing scheme. Write a log message. */
			qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Invalid_Profile, op_id_self(), 
				iface_qos_info_ptr->iface_name, (char *) "N/A", profile_name, (char *) "N/A");
			}
		else
			{
			/* Set the queueing scheme. */
			qos_iface_config.queuing_scheme = queuing_scheme;
			
			/* Set the reserved bandwidth type. */
			qos_iface_config.bandwidth_type = iface_qos_info_ptr->bandwidth_type;
			
			/* Set the reserved bandwidth. */
			qos_iface_config.reserved_bandwidth = iface_qos_info_ptr->reserved_bandwidth;
			
			/* Set the buffer size. */
			qos_iface_config.buffer_size = iface_qos_info_ptr->buffer_size;
			
			/* Set the QM attributes. */
			qos_iface_config.qm_attr_ptr = qm_attr_ptr;
			qos_iface_config.llq_qm_attr_ptr = llq_qm_attr_ptr;			
			
			/* Set the queuing profile name */
			qos_iface_config.q_profile_name = (char *) op_prg_mem_alloc 
				(sizeof (char) * (strlen (profile_name) + 1));
			strcpy (qos_iface_config.q_profile_name, profile_name);

			is_config_needed = OPC_TRUE;	
			}
		}				

	/* Obtain Policer Information for this interface on Incoming end */
	if (iface_qos_info_ptr->in_car_info != OPC_NIL)
		{
		qos_mechanism_ptr = iface_qos_info_ptr->in_car_info;
		
		qos_iface_config.car_incoming_profile_ptr =
			ip_qos_policer_profile_get (profiles_dbase_ptr, qos_mechanism_ptr, qos_attr_objid);
		
		if (qos_iface_config.car_incoming_profile_ptr != OPC_NIL)
			is_config_needed = OPC_TRUE;	
		else
			{
			/* Write a log message.	*/
			qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Invalid_Profile, op_id_self(), 
				iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_ptr->profile_name, (char *) "N/A");
			}
		}			   

	/* Obtain Policer Information for this interface on Outgoing end */
	if (iface_qos_info_ptr->out_car_info != OPC_NIL)
		{
		qos_mechanism_ptr = iface_qos_info_ptr->out_car_info;

		qos_iface_config.car_outgoing_profile_ptr =
			ip_qos_policer_profile_get (profiles_dbase_ptr, qos_mechanism_ptr, qos_attr_objid);
		
		if (qos_iface_config.car_outgoing_profile_ptr != OPC_NIL)
			is_config_needed = OPC_TRUE;
		else
			{
			/* Write a log message.	*/
			qosnl_invalid_unsupported_qos_info (IpC_QoS_Log_Invalid_Profile, op_id_self(), 
				iface_qos_info_ptr->iface_name, (char *) "N/A", qos_mechanism_ptr->profile_name, (char *) "N/A");
			}

		}			   

    /* Obtain Marking Information for this interface on Incoming end */
	marking_list_size = op_prg_list_size (&iface_qos_info_ptr->in_marking_list);
	if (marking_list_size > 0)
		{
		qos_iface_config.marking_incoming_info_ptr =
			ip_qos_marking_info_get (profiles_dbase_ptr, &iface_qos_info_ptr->in_marking_list, qos_attr_objid);
		
		if (qos_iface_config.marking_incoming_info_ptr != OPC_NIL)
			is_config_needed = OPC_TRUE;		
		}		

	
    /* Obtain Marking Information for this interface on Outgoing end */
	marking_list_size = op_prg_list_size (&iface_qos_info_ptr->out_marking_list);
	if (marking_list_size > 0)
		{
		qos_iface_config.marking_outgoing_info_ptr =
			ip_qos_marking_info_get (profiles_dbase_ptr, &iface_qos_info_ptr->out_marking_list, qos_attr_objid);
		
		if (qos_iface_config.marking_outgoing_info_ptr != OPC_NIL)
			is_config_needed = OPC_TRUE;		
		}		
	
	
	if (is_config_needed)
		{
		/* Allocate new memory for the QoS interface configuration. */
		qos_iface_config_ptr = (IpT_QoS_Iface_Config *) op_prg_mem_alloc (sizeof (IpT_QoS_Iface_Config));
		*qos_iface_config_ptr = qos_iface_config;
		*qos_iface_config_pptr = qos_iface_config_ptr;
		}
	else
		{
		*qos_iface_config_pptr = OPC_NIL;
		op_prg_mem_free (iface_qos_info_ptr->iface_name);
		}
	
	/* Free the memory used by the iface_qos_info_ptr. */  	
	ip_qos_iface_qos_info_destroy (iface_qos_info_ptr);
	
	FOUT;
    }	

static IpT_QoS_Profiles_Dbase * 
ip_qos_profiles_database_create (IpT_Rte_Module_Data * module_data_ptr)	
	{
	int i;
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr;
	
	/* Creates a database for storing local QoS profiles */
    FIN (ip_qos_profiles_database_create());

    /* Allocate memory for the profiles dbase. */
	profiles_dbase_ptr = (IpT_QoS_Profiles_Dbase *) op_prg_mem_alloc (sizeof (IpT_QoS_Profiles_Dbase));
	
	/* Set the module data. */
	profiles_dbase_ptr->module_data_ptr = module_data_ptr;
		
	/* Initialize the CAR, RED and classmap lists. */
	op_prg_list_init (&profiles_dbase_ptr->car_profiles_list);
	op_prg_list_init (&profiles_dbase_ptr->red_profiles_list);
	op_prg_list_init (&profiles_dbase_ptr->class_map_profiles_list);
	
	/* Initialize the forwarding class to queue number map. */
	profiles_dbase_ptr->fw_class_to_q_number_map = OPC_NIL;
	
	/* Allocate memory for the scheduling list arrays. */
	profiles_dbase_ptr->scheduling_profiles_lptr = (List *) op_prg_mem_alloc (sizeof (List) * IpC_Max_Queuing_Scheme);
	profiles_dbase_ptr->sched_profiles_with_RED_lptr = (List *) op_prg_mem_alloc (sizeof (List) * IpC_Max_Queuing_Scheme);

	/* Init all the lists in the array. */
	for (i= 0; i < IpC_Max_Queuing_Scheme; i++)
		{
		op_prg_list_init (&(profiles_dbase_ptr->scheduling_profiles_lptr [i]));
		op_prg_list_init (&(profiles_dbase_ptr->sched_profiles_with_RED_lptr [i]));
		}
			
	/* Allocate memory for the attribute objid array. */
	profiles_dbase_ptr->attr_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid) * IpC_QoS_Max_Scheme_Type);
	
   /* Init all the attribute objid's in the array. */
	for (i= 0; i < IpC_QoS_Max_Scheme_Type; i++)
		{
		profiles_dbase_ptr->attr_objid_ptr [i] = OPC_OBJID_INVALID;
		}
		
	FRET (profiles_dbase_ptr);
    }	


static void
ip_qos_profiles_list_mem_free (List * list_ptr, IpT_QoS_List_Type type)
	{
	IpT_QoS_Policy_Entry  * policy_entry_ptr; 
	IpT_QoS_Profile_Entry * profile_entry_ptr;
	IpT_QoS_Marking_Entry * marking_entry_ptr; 
		
	/* This function frees the memory used by the profiles list coming     */
	/* from the local profiles database or a sublist of the policies lists.*/
    FIN (ip_qos_profiles_list_mem_free (List * list_ptr));
	
	while (op_prg_list_size (list_ptr) > 0)
		{
		if (type == IpC_QoS_Profile_List)
			{
			profile_entry_ptr = (IpT_QoS_Profile_Entry *) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);
		
			/* Free memory used by the profile name. Do not free memory used by      */
			/* profile_entry_ptr->profile_ptr and profile_entry_ptr->llq_profile_ptr */
			/* since these will be used when initializing the QoS profiles.          */
			op_prg_mem_free (profile_entry_ptr->profile_name); 
		
			/* Free the memory used by the profile entry. */
			op_prg_mem_free (profile_entry_ptr);
			}
		else if (type == IpC_QoS_Class_List)
			{
			profile_entry_ptr = (IpT_QoS_Profile_Entry *) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);
		
			/*  Do not free the class name - it is a constant string for    */
			/* efficiency purposes to avoid strcmp comparison.               */
		
			/* Free the memory used by the profile entry. */
			op_prg_mem_free (profile_entry_ptr);
			}
		else if (type == IpC_QoS_Policy_List)	
			{
			policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);
			
			/* Free the policy entry. */
			op_prg_mem_free (policy_entry_ptr->profile_name); 
			op_prg_mem_free (policy_entry_ptr->class_name); 
			op_prg_mem_free (policy_entry_ptr); 
			}
		
		else if (type == IpC_QoS_Marking_List)	
			{
			marking_entry_ptr = (IpT_QoS_Marking_Entry *) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);			
			
			/* Free the marking entry. */
			op_prg_mem_free (marking_entry_ptr->class_name); 
			op_prg_mem_free (marking_entry_ptr); 
			}
		}
	
	FOUT;
	}


static void
ip_qos_local_profiles_memory_free (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, List * policies_lptr)
	{
	int           i;
	IpT_QoS_Policy_Info  * policy_info_ptr;
		
	/* Deallocates memory used by the local profiles dbase and policies list. */
    FIN (ip_qos_local_profiles_memory_free (profiles_dbase_ptr, policies_lptr));
		
	/* Free the memory used by the CAR, RED and classmap profile lists. */
	ip_qos_profiles_list_mem_free (&profiles_dbase_ptr->car_profiles_list, IpC_QoS_Profile_List);
	ip_qos_profiles_list_mem_free (&profiles_dbase_ptr->red_profiles_list, IpC_QoS_Profile_List);
	ip_qos_profiles_list_mem_free (&profiles_dbase_ptr->class_map_profiles_list, IpC_QoS_Class_List);

	/* Free the memory used by the forwarding class to queue number map. */
	if (profiles_dbase_ptr->fw_class_to_q_number_map != OPC_NIL)
		{
	    ip_qos_profiles_list_mem_free (profiles_dbase_ptr->fw_class_to_q_number_map, IpC_QoS_Profile_List);
		op_prg_mem_free (profiles_dbase_ptr->fw_class_to_q_number_map);
	    } 
	
	/* Free the memory used by scheduling profile lists in the array. */
	for (i= 0; i < IpC_Max_Queuing_Scheme; i++)
		{		
		ip_qos_profiles_list_mem_free (&(profiles_dbase_ptr->scheduling_profiles_lptr [i]),IpC_QoS_Profile_List);
		ip_qos_profiles_list_mem_free (&(profiles_dbase_ptr->sched_profiles_with_RED_lptr [i]), IpC_QoS_Profile_List);
		}
	
	/* Free the scheduling list array pointers. */
	op_prg_mem_free (profiles_dbase_ptr->scheduling_profiles_lptr);
	op_prg_mem_free (profiles_dbase_ptr->sched_profiles_with_RED_lptr);
	
	/* Free memory used by the attribute objid array. */
	op_prg_mem_free (profiles_dbase_ptr->attr_objid_ptr);
	
	/* Destroy the hash table. */
	prg_string_hash_table_free_proc (profiles_dbase_ptr->profile_name_to_objid_htable_ptr, op_prg_mem_free);
	
	/* Free the mem used by the dbase pointer. */
	op_prg_mem_free (profiles_dbase_ptr);
		
	/* Finally free all the memory of the policies list. */
	while (op_prg_list_size (policies_lptr) > 0)
		{
		policy_info_ptr = (IpT_QoS_Policy_Info *) op_prg_list_remove (policies_lptr, OPC_LISTPOS_HEAD);
		
	    op_prg_mem_free	(policy_info_ptr->policy_name);
	
		/* Free the memory used by the CAR, RED and scheduling lists. */
		ip_qos_profiles_list_mem_free (&policy_info_ptr->scheduling_info_list, IpC_QoS_Policy_List);			
		ip_qos_profiles_list_mem_free (&policy_info_ptr->out_car_info_list, IpC_QoS_Policy_List);
		ip_qos_profiles_list_mem_free (&policy_info_ptr->in_car_info_list, IpC_QoS_Policy_List);
		ip_qos_profiles_list_mem_free (&policy_info_ptr->red_info_list, IpC_QoS_Policy_List);
				
		/* Free the memory used by the marking lists. */
		ip_qos_profiles_list_mem_free (&policy_info_ptr->in_marking_info_list, IpC_QoS_Marking_List);
		ip_qos_profiles_list_mem_free (&policy_info_ptr->out_marking_info_list, IpC_QoS_Marking_List);
				
		op_prg_mem_free	(policy_info_ptr);
		}
	
	FOUT;
	}


static void
ip_qos_iface_qos_info_destroy (IpT_QoS_Iface_Info * iface_qos_info_ptr)
	{		
	/* Deallocates memory used by iface_qos_info. */
    FIN (ip_qos_iface_qos_info_destroy (IpT_QoS_Iface_Info * iface_qos_info_ptr));
	
	/* Free the memory used by the iface_qos_info_ptr except for */ 
	/* the iface_name which was passed to qos_iface_config_ptr.  */
	/* Do not free iface_qos_info_ptr->*_info->policy_list_ptr,  */
	/* because it is also stored in the policies_lptr             */

	if (iface_qos_info_ptr->scheduling_info != OPC_NIL)
		{
		op_prg_mem_free (iface_qos_info_ptr->scheduling_info->profile_name);
		op_prg_mem_free (iface_qos_info_ptr->scheduling_info);
		}
	
	if (iface_qos_info_ptr->out_car_info != OPC_NIL)
		{
		op_prg_mem_free (iface_qos_info_ptr->out_car_info->profile_name);
		op_prg_mem_free (iface_qos_info_ptr->out_car_info);
		}
	
	if (iface_qos_info_ptr->in_car_info != OPC_NIL)
		{
		op_prg_mem_free (iface_qos_info_ptr->in_car_info->profile_name);
		op_prg_mem_free (iface_qos_info_ptr->in_car_info);
		}
	
	if (iface_qos_info_ptr->red_info != OPC_NIL)
		{
		op_prg_mem_free (iface_qos_info_ptr->red_info->profile_name);
		op_prg_mem_free (iface_qos_info_ptr->red_info);
		}

	FOUT;
	}


static void
ip_qos_llq_parameters_finalize (double total_bandwidth, OmsT_Qm_Attributes * llq_attribs_ptr)
	{
	int  num_llqs;  
	int  q_index;
	OmsT_Qm_IP_Queue_Configuration *  qconfig_ptr = OPC_NIL;

	FIN (ip_qos_llq_parameters_finalize (double total_bandwidth, OmsT_Qm_Attributes * qm_attr_ptr));

	/* Get the number of Low Latency Queues. */
	num_llqs = llq_attribs_ptr->no_queues;
		
	/* Loop through all the LLQ's. */
	for (q_index = 0; q_index < num_llqs; q_index++)
		{
		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) llq_attribs_ptr->queue_configuration [q_index];
		
		/* The LLQ rate limiter does not apply to global profiles. */
		if (qconfig_ptr->weight <= 0.0)
			break;
			
		switch (qconfig_ptr->bandwidth_type)
			{
			case IpC_QoS_Relative_Bandwidth:
			    {
				/* Weight stores the value as a percentage of interface bandwidth. */
				/* The parameter total_bandwidth is in bps, and we need bytes/sec. */
				qconfig_ptr->weight *= total_bandwidth / 800.0;
				break;
			    }
			case IpC_QoS_Absolute_Bandwidth:
    			{
				/* Weight stores the value in bps, and we need bytes/sec. */
				qconfig_ptr->weight *= 1.0 / 8.0;
				break;
				}
			case IpC_QoS_BW_Type_Not_Used:
			    {
				/* No limit-- permit the LLQ to use all of the interface bandwidth */
				/* This is only for backward compatibility with the global QoS definition method */
				qconfig_ptr->weight = total_bandwidth / 8.0;
				break;
				}
				}

		/* Ensure that the burst size has a valid value. */
		if (qconfig_ptr->burst_size_bytes <= 0)
			{
			/* Set 200 ms of data at the line rate as the default. */
			qconfig_ptr->burst_size_bytes = (int) (0.2 * qconfig_ptr->weight);
			}
		}
	
	FOUT;
	}

static void
ip_qos_queuing_weights_recalculate (double total_bandwidth, double mtu, OmsT_Qm_Attributes * qm_attr_ptr, 
	OmsT_Qm_Queuing_Scheme queuing_scheme)
	{		
	int      num_queues;
	int      num_q_remaining_perc = 0;
	int      i;
	double   total_weight = 0.0;	
	double   remaining_weight;
	
	IpT_QoS_Bandwidth_Type            bandwidth_type;
	OmsT_Qm_IP_Queue_Configuration *  qconfig_ptr = OPC_NIL;
	
	/* This function recalculates queue weights for Absolute Bandwidth  */
	/* and Remaining Percentage bandwidth limit types based on the      */
	/* the total bandwidth on the interface.                            */
    FIN (ip_qos_queuing_weights_recalculate (total_bandwidth, mtu, qm_attr_ptr, queuing_scheme));
	
	/* Cache the number of queues. */
	num_queues = qm_attr_ptr->no_queues;
		
	/* Loop through all the queues. */
	for (i = 0; i < num_queues; i++)
		{
		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [i];
		
		/* Get the configured bandwidth limit type. */
		bandwidth_type = qconfig_ptr->bandwidth_type;
		
		/* Exit if the queuing scheme does not use the bandwidth type. */
		if (bandwidth_type == IpC_QoS_BW_Type_Not_Used)
			FOUT;
		
		if (bandwidth_type == IpC_QoS_Remaining_Bandwidth)
			{
			/* Increment the number of queues that */
			/* will share  the remaining bandwidth. */ 
			num_q_remaining_perc++;
			continue;
			}		
		
		/* Calculate the relative weight from the absolute bandwidth limit. */
		if (bandwidth_type == IpC_QoS_Absolute_Bandwidth)
			{
			qconfig_ptr->weight *= 100.0 / total_bandwidth;
			}
		
		/* Add the weight to the total weight. */
		total_weight += qconfig_ptr->weight;		
		}
		
	/* Exit if no queues are configured */
	/* with remaining percentage limit. */
	if ((num_q_remaining_perc == 0) && (queuing_scheme == OmsC_Qm_WFQ_Queuing)) 
		FOUT;
	
	/* Calculate the remaining bandwidth percentage. */
	remaining_weight = 100.0 - total_weight;
	
	/* Sanity check. */
	if (remaining_weight <= 0.0)
		remaining_weight = 1.0;
	
	/* Split the remaining bandwidth accross all the  */
	/* sharing queues equally (just in case if there  */ 
	/* is more than one such queue).                  */   
	remaining_weight *= 1.0 /((double) (num_q_remaining_perc));	
	
	/* Loop through all the queues once again to assign weights to */
	/* queues sharing the remaining bandwidth percentage. Convert  */
	/* weights to byte counts for the round robin based queuing.   */
	for (i = 0; i < num_queues; i++)
		{
		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [i];

		/* Get the configured bandwidth limit type. */
		bandwidth_type = qconfig_ptr->bandwidth_type;
				
		if (bandwidth_type == IpC_QoS_Remaining_Bandwidth)
			{
			/* Set the weight to the remaining bandwidth percentage. */
			qconfig_ptr->weight = remaining_weight;
			}		
		
		/* For the round robin type queuing we need to convert the bandwidth allocation into  */
		/* corresponding byte counts. Adjust the weight to account for the interface MTU.     */
		if ((queuing_scheme == OmsC_Qm_MDRR_Queuing) || (queuing_scheme == OmsC_Qm_DWRR_Queuing))
			{
			/* At this point the weight is in percents. */ 
			/* Convert it into a byte count.            */
			qconfig_ptr->weight = mtu + (512.0 * qconfig_ptr->weight);
			}
		}
	
	FOUT;
	}


static void *
ip_qos_profile_dbase_access (char * profile_name, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr,
	IpT_QoS_Profile_Type profile_type, IpT_Queuing_Scheme queueing_type, 
	IpT_QoS_Mechanism_Info * red_info_ptr)
	{
	List * profiles_lptr;

	char   profile_name_w_RED [512];
	IpT_QoS_Profile_Entry * list_element_ptr = OPC_NIL;
	IpT_QoS_Profile_Entry   test_element;
	
 	/* The function seraches for the profile in the profiles database  */
    FIN (ip_qos_profile_dbase_access (profile_name, profiles_dbase_ptr,...));
	
	/* Set the profile name in the test element. */	
	test_element.profile_name = profile_name;
	
	if (profile_type == IpC_QoS_Scheduling_Profile)
		{
		/* Check whether there is any RED configured with this profile.*/
		if (red_info_ptr == OPC_NIL)
			{
			/* Sheduling profile without RED. */
			
			/* Get the appropriate profile list. */
			profiles_lptr = &(profiles_dbase_ptr->scheduling_profiles_lptr [queueing_type]);
			}
		else
			{
			/* Sheduling profile with RED. */
	
			/* Append the RED profile name to the profile name. */
			strcpy (profile_name_w_RED, profile_name);
			strcat (profile_name_w_RED, ":RED:");
			strcat (profile_name_w_RED, red_info_ptr->profile_name);
			
			/* Set the modified profile name in the test element. */	
			test_element.profile_name = &(profile_name_w_RED [0]);
			
			/* Get the appropriate profile list. */
			profiles_lptr = &(profiles_dbase_ptr->sched_profiles_with_RED_lptr [queueing_type]);
			}
		}
	else if (profile_type == IpC_QoS_CAR_Profile)
		{
		/* CAR profile. */
		profiles_lptr = &profiles_dbase_ptr->car_profiles_list;
		}
	else if (profile_type == IpC_QoS_Class_Map_Profile)
		{
		/* Class map profile */
		profiles_lptr = &profiles_dbase_ptr->class_map_profiles_list;
		}
	else 
		{
		/* RED profile. */
		profiles_lptr = &profiles_dbase_ptr->red_profiles_list;
		}	
	
	if (op_prg_list_size (profiles_lptr) > 0)
		{
		/* Search the list for element with the same profile name. */
		list_element_ptr = (IpT_QoS_Profile_Entry *) op_prg_list_elem_find (profiles_lptr, 
			ip_qos_profiles_list_compare_proc, &test_element, OPC_NIL, OPC_NIL); 		
		}
	
	FRET (list_element_ptr);
	}


static void 
ip_qos_profile_dbase_entry_add (char * profile_name, void * profile_ptr, void * llq_profile_ptr, 
	IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, IpT_QoS_Profile_Type profile_type, 
	IpT_Queuing_Scheme queueing_type, IpT_QoS_Mechanism_Info * red_info_ptr)
	{
	List *   profiles_lptr;  
	char     profile_name_w_RED [512];
	
	IpT_QoS_Profile_Entry * new_entry_ptr;
		
 	/* The function adds a new element into the profiles database  */
    FIN (ip_qos_profile_dbase_entry_add (profile_name, profile_ptr,...));
	
	/* Create a new database entry. */
	new_entry_ptr = ip_qos_profile_dbase_entry_create (profile_name, profile_ptr);
	
	/* Set the llq profile in the new dbase element. */			
	new_entry_ptr->llq_profile_ptr = llq_profile_ptr;	
	
	if (profile_type == IpC_QoS_Scheduling_Profile)
		{
		/* Check whether there is any RED configured with this profile.*/
		if (red_info_ptr == OPC_NIL)
			{
			/* Sheduling profile without RED. */
			
			/* Get the appropriate profile list. */
			profiles_lptr = &(profiles_dbase_ptr->scheduling_profiles_lptr [queueing_type]);
			}
		else
			{
			/* Sheduling profile with RED. */
			
			/* Append the RED profile name to the profile name. */
			strcpy (profile_name_w_RED, profile_name);
			strcat (profile_name_w_RED, ":RED:");
			strcat (profile_name_w_RED, red_info_ptr->profile_name);
		
			/* Use the modified profile name. */	
			profile_name = &(profile_name_w_RED [0]);
			
			/* Get the appropriate profile list. */
			profiles_lptr = &(profiles_dbase_ptr->sched_profiles_with_RED_lptr [queueing_type]);
			}
		}
	else if (profile_type == IpC_QoS_CAR_Profile)
		{
		/* CAR profile. */
		profiles_lptr = &profiles_dbase_ptr->car_profiles_list;
		}
	else if (profile_type == IpC_QoS_Class_Map_Profile)
		{
		/* Class map profile */
		profiles_lptr = &profiles_dbase_ptr->class_map_profiles_list;
		}
	else
		{
		/* RED profile. */
		profiles_lptr = &profiles_dbase_ptr->red_profiles_list;
		}
	
	/* Add the new element into the appropropriate list. */
	op_prg_list_insert (profiles_lptr, new_entry_ptr, OPC_LISTPOS_TAIL);
			
	FOUT;
	}

static IpT_QoS_Profile_Entry* 
ip_qos_profile_dbase_entry_create (char* profile_name, void* profile_ptr)
	{
	IpT_QoS_Profile_Entry	*profile_entry_ptr = OPC_NIL;
	
	FIN (ip_qos_profile_dbase_entry_create (profile_name));
	
	/* Create a profile database entry. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) op_prg_mem_alloc (sizeof (IpT_QoS_Profile_Entry));	
	if (profile_entry_ptr == OPC_NIL)
		ip_qos_error ("<ip_qos_profile_dbase_entry_create>", "Unable to allocate memory");
	
	profile_entry_ptr->profile_name = (char *) op_prg_mem_alloc
				(sizeof (char) * (strlen (profile_name) + 1));
	if (profile_entry_ptr->profile_name == OPC_NIL)
		ip_qos_error ("<ip_qos_profile_dbase_entry_create>", "Unable to allocate memory");
	
	strcpy (profile_entry_ptr->profile_name, profile_name);				
	
	/* Store the profile in database */
	profile_entry_ptr->profile_ptr = (void *) profile_ptr;		
	
	FRET (profile_entry_ptr);
	}

static OmsT_Qm_Attributes *
ip_qos_profile_q_configs_copy (OmsT_Qm_Attributes * qm_attr_ptr)
	{
	int                      i, num_queues;  
	OmsT_Qm_Attributes *     new_qm_attr_ptr = OPC_NIL;
	void               **    queue_config_pptr = OPC_NIL;

	OmsT_Qm_IP_Queue_Configuration* old_qconfig_ptr;
	OmsT_Qm_IP_Queue_Configuration* new_qconfig_ptr;
	
	/* This function creates and returns a new copy of a queue pool. */
	FIN (ip_qos_profile_q_configs_copy (OmsT_Qm_Attributes * qm_attr_ptr));

	/* Sanity check */
	if (qm_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new copy of the queue pool. */
	new_qm_attr_ptr = (OmsT_Qm_Attributes *) op_prg_mem_copy_create ((void *) qm_attr_ptr, 
		sizeof (OmsT_Qm_Attributes));
	
	/* Sanity check */
	if (new_qm_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Get the number of queues in the queue pool. */
	num_queues = new_qm_attr_ptr->no_queues;
	
	/* Allocate memory for the new queue configuration. */
	queue_config_pptr = (void **) ip_qos_queue_config_mem_alloc (num_queues);
	
	/* Loop through the queues and copy the info. */
	for (i = 0; i < num_queues; i++)
		{
		old_qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [i];
		new_qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) queue_config_pptr [i];
        
		op_prg_mem_copy (old_qconfig_ptr, new_qconfig_ptr, 
			sizeof (OmsT_Qm_IP_Queue_Configuration));
		}
	
	/* Attach the copied queue config to new qm attributes. */
	new_qm_attr_ptr->queue_configuration = queue_config_pptr;
	
	FRET (new_qm_attr_ptr);
	}

static OmsT_Qm_Car_Profile*
ip_qos_policer_profile_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	IpT_QoS_Mechanism_Info* qos_mechanism_ptr, Objid qos_attr_objid)
	{
	OmsT_Qm_Car_Profile* 		policer_profile_ptr = OPC_NIL;
	IpT_QoS_Profile_Entry*		profile_entry_ptr = OPC_NIL;
		
	char*	profile_name = OPC_NIL;
	Objid	policer_cmpd_objid, policer_objid;
	Boolean	is_profile_from_policy = OPC_FALSE;
	Objid	policer_details_objid;
	Objid 	ith_def_objid;
	int 	ith_def;
	OmsT_Qm_Classifier_Criteria classifier_criteria;
	
	FIN (ip_qos_policer_profile_get (<args>));

	profile_name = qos_mechanism_ptr->profile_name;
	
	/*** OBTAIN HANDLE TO A POLICER PROFILE (if it already exists) ***/
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_CAR_Profile, IpC_No_Queuing, OPC_NIL);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */		
		policer_profile_ptr = (OmsT_Qm_Car_Profile*) profile_entry_ptr->profile_ptr;
			
		FRET (policer_profile_ptr);
		}

	/* Get the Policing Profiles compound attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Policing] == OPC_OBJID_INVALID)
		{
		if (op_ima_obj_attr_get (qos_attr_objid, "Policer Profiles" , &policer_cmpd_objid)
				== OPC_COMPCODE_FAILURE)
			ip_qos_error ("Unable to get Policer Profiles attribute.", OPC_NIL);			

		profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Policing] = policer_cmpd_objid;
		}
	else
		{
		policer_cmpd_objid = profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Policing];
		}
	
	/* If Policer Profile is not from policy -- check on local node and global config node */
	if (strstr (profile_name, "from_policy:") == NULL)
		{
		/* Search for attribute-objid to be parsed, in a local hash table of	*/ 
		/* profile-names and their attribute-objids. 							*/
		policer_objid = 
			ip_qos_profile_objid_get (profiles_dbase_ptr, profile_name, policer_cmpd_objid, "Name");
	
		/* Search in global (network-wide) database */
		if (policer_objid == OPC_OBJID_INVALID)
			{
			/* Get the profile from the IP QoS configuration object.	*/
			policer_profile_ptr = (OmsT_Qm_Car_Profile *) 
				oms_data_def_entry_access ("CAR Profiles", profile_name);	
		
			if (policer_profile_ptr != OPC_NIL)
				{
				/* Add the profile info into the local profiles database. */
				ip_qos_profile_dbase_entry_add (profile_name, (void *) policer_profile_ptr, 
					OPC_NIL, profiles_dbase_ptr, IpC_QoS_CAR_Profile, IpC_No_Queuing, OPC_NIL);
				}

			FRET (policer_profile_ptr);
			}
		}
	else
		{
		is_profile_from_policy = OPC_TRUE;
		}
	
	/*** CREATE A POLICER PROFILE (if not found) ***/	
	
	/* Policer profile not found in database, parse attribute and create an entry	*/
	policer_profile_ptr = (OmsT_Qm_Car_Profile* ) op_prg_mem_alloc (sizeof (OmsT_Qm_Car_Profile));
	policer_profile_ptr->name = profile_name; 	

	/* Initialize the classifier type. */
    classifier_criteria.classifier_type = OmsC_Qm_Classifier_Class_Map;
	
	if (is_profile_from_policy)
		{
		int	num_car_policy_entries;		
		int	ith_policy;
		
		/* Compact (class_name -- policer_profile) mapping specified in policy	*/
		/* table to one policer_profile with multiple cos_definitions 			*/
		num_car_policy_entries = op_prg_list_size (qos_mechanism_ptr->policy_list_ptr);
		policer_profile_ptr->number_of_cos = num_car_policy_entries;
		policer_profile_ptr->cos_definition = (OmsT_Qm_Cos_Definition *)
			op_prg_mem_alloc (num_car_policy_entries * sizeof (OmsT_Qm_Cos_Definition));
		
		for (ith_policy = 0; ith_policy < num_car_policy_entries; ith_policy++)
			{
			IpT_QoS_Policy_Entry* policy_entry_ptr;			
			
			policy_entry_ptr = (IpT_QoS_Policy_Entry*) 
				op_prg_list_access (qos_mechanism_ptr->policy_list_ptr, ith_policy);

			policer_objid = 
				ip_qos_profile_objid_get (profiles_dbase_ptr, 
					policy_entry_ptr->profile_name, policer_cmpd_objid, "Name");
			op_ima_obj_attr_get (policer_objid, "Policer Details", &policer_details_objid);	
			
			/* Check whether the compound attribute contains any settings. */
			if (op_topo_child_count (policer_details_objid, OPC_OBJTYPE_GENERIC) > 0)
				{
				ith_def_objid = op_topo_child (policer_details_objid, OPC_OBJTYPE_GENERIC, 0);
				}
			else
				{
				ith_def_objid = OPC_OBJID_INVALID;
				}
			
			classifier_criteria = 
				ip_qos_class_map_definition_get (profiles_dbase_ptr, 
					policy_entry_ptr->class_name, qos_attr_objid);
			
			policer_profile_ptr->cos_definition [ith_policy] = 
				ip_qos_policer_profile_parse (profiles_dbase_ptr,
					ith_def_objid, is_profile_from_policy, classifier_criteria);			
			}
		}
	else
		{
		int num_policer_rows;
		
		/* Number of cos-definitions is equal to number of rows under Policer Details */
		op_ima_obj_attr_get (policer_objid, "Policer Details", &policer_details_objid);	

		num_policer_rows = op_topo_child_count (policer_details_objid, OPC_OBJTYPE_GENERIC);			
		
		
		if (num_policer_rows > 0)
			{			
			policer_profile_ptr->number_of_cos = num_policer_rows;
			
			policer_profile_ptr->cos_definition = (OmsT_Qm_Cos_Definition *)
				op_prg_mem_alloc (num_policer_rows * sizeof (OmsT_Qm_Cos_Definition));

			for (ith_def =0; ith_def < num_policer_rows; ith_def ++)
				{
				ith_def_objid = op_topo_child (policer_details_objid, OPC_OBJTYPE_GENERIC, ith_def);
		
				policer_profile_ptr->cos_definition [ith_def] =
				ip_qos_policer_profile_parse (profiles_dbase_ptr,
					ith_def_objid, is_profile_from_policy, classifier_criteria);
				}
			}
		else
			{
			op_prg_mem_free (policer_profile_ptr);
					
			policer_profile_ptr = OPC_NIL;
			}
		}

	/* Add the profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) policer_profile_ptr, OPC_NIL, 
		profiles_dbase_ptr, IpC_QoS_CAR_Profile, IpC_No_Queuing, OPC_NIL);
	
	FRET (policer_profile_ptr);
	}

static OmsT_Qm_Cos_Definition
ip_qos_policer_profile_parse (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr,
	Objid ith_def_objid, Boolean is_profile_from_policy, 
	OmsT_Qm_Classifier_Criteria classifier_criteria)
	{
	int		ith_action_def, num_action_defs;
	char	tmp_str [512];
	Objid	action_cmpd_objid, ith_action_objid;

	OmsT_Qm_Cos_Definition 		tmp_cos_def;
	OmsT_Qm_Action_Definition 	tmp_action_def;
	OmsT_Qm_Policer_Outcome		policer_outcome;
	OmsT_Qm_Property_Type       property_type = OmsC_Qm_Specify;
    OmsT_Qm_Property_Definition prop_def = IP_QOS_DEFAULT_PROPERTY;
	FIN (ip_qos_policer_profile_parse (<args>));
	
	if (is_profile_from_policy)
		{
		/* Store match property definition */
		tmp_cos_def.classifier_criteria = classifier_criteria;
		}
	else
		{
		op_ima_obj_attr_get (ith_def_objid, "Match Property", &property_type);
		
		/* If match property not specified match all traffic. */
		if (property_type == OmsC_Qm_Specify)
			{
			prop_def.property = OmsC_Qm_Ip_Packet;
	        prop_def.match_operator = OmsC_Qm_Equals;
	        prop_def.value.allow_all_ip_pkts = 1;
	        tmp_cos_def.classifier_criteria.classifier_type = OmsC_Qm_Classifier_Single_Match_Property;
	        tmp_cos_def.classifier_criteria.classifier_definition.match_definition = prop_def;
			}
		else
			{
		    /* Obtain match property definition from profile attributes */
		    tmp_cos_def.classifier_criteria = ip_qos_match_definition_get (ith_def_objid, 
			    ith_def_objid, "Match Property", OPC_NIL, "Match Value", 
			    profiles_dbase_ptr);
		    }
		}
	
	/* Sanity check */
	if (ith_def_objid == OPC_OBJID_INVALID)
		{
		tmp_cos_def.average_rate = -1.0;
		FRET (tmp_cos_def);
		}
	
	/* Get rate-limit information */
	op_ima_obj_attr_get (ith_def_objid, "Average Rate", &tmp_cos_def.average_rate);
	op_ima_obj_attr_get (ith_def_objid, "Conform Burst Size", &tmp_cos_def.normal_burst_size);
	op_ima_obj_attr_get (ith_def_objid, "Excess Burst Size", &tmp_cos_def.excess_burst_size);
	
	/* Check whether the Excess Burst Size is configured */
	/* to be the same as the Conform Burst Size.         */      
	if (tmp_cos_def.excess_burst_size < 0)
		tmp_cos_def.excess_burst_size = tmp_cos_def.normal_burst_size;
	
	/* Get Action Configuration */
	op_ima_obj_attr_get (ith_def_objid, "Action Configuration", &action_cmpd_objid);
	num_action_defs = op_topo_child_count (action_cmpd_objid, OPC_OBJTYPE_GENERIC);
		
	for (ith_action_def = 0; ith_action_def < num_action_defs; ith_action_def ++)
		{
		ith_action_objid = op_topo_child (action_cmpd_objid, OPC_OBJTYPE_GENERIC, ith_action_def);
			
		/* Store action configurations for each type of policer outcome */
		op_ima_obj_attr_get (ith_action_objid, "Traffic Type", 
			&policer_outcome);
						
		/* Read set-property and set-values */
		op_ima_obj_attr_get (ith_action_objid, "Set Property",
			&tmp_action_def.set_property.property);
		op_ima_obj_attr_get (ith_action_objid, "Set Value",
			&tmp_str);
					
		
		switch (tmp_action_def.set_property.property)
			{
			case (OmsC_Qm_Dscp):
			case (OmsC_Qm_Ip_Precedence):
				tmp_action_def.set_property.value.tos = ip_qos_tos_from_name_get (tmp_str, OPC_NIL); 
				break;
			default:
				break;
			}
			
		/* Read action type */
		op_ima_obj_attr_get (ith_action_objid, "Action",
			&tmp_action_def.action);
		
		/* Store the action under CoS definition */
		tmp_cos_def.action_definition_table [policer_outcome] = tmp_action_def;
		}
		
	FRET (tmp_cos_def);
	}
   

static void
ip_qos_forwarding_classes_parse (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr)
	{
    Objid fw_class_cmpd_objid, ith_class_objid;
	int num_fw_classes = 0;
	int i;
	
	/* Parses the forwarding classes and the corresponding  */
	/* queue numbers. Stores the mapping in the qos dbase.  */                
	FIN (ip_qos_forwarding_classes_parse (profiles_dbase_ptr));

    if (profiles_dbase_ptr->fw_class_to_q_number_map == OPC_NIL)
		{
		profiles_dbase_ptr->fw_class_to_q_number_map = op_prg_list_create();
		}

    if (op_ima_obj_attr_get (profiles_dbase_ptr->module_data_ptr->ip_qos_params_objid, 
		"Forwarding Class Configuration", &fw_class_cmpd_objid) == OPC_COMPCODE_FAILURE)
		{
		ip_qos_error ("Unable to get Forwarding Class Configuration attribute.", OPC_NIL);		
		}

	num_fw_classes = op_topo_child_count (fw_class_cmpd_objid, OPC_OBJTYPE_GENERIC);
    	
	/* Loop through the forwarding classes and parse the information.*/
    for (i = 0; i < num_fw_classes; i++)
		{
        char  fw_class_name [128]="\0";
		int   queue_number = OMSC_UNASSIGNED;
		short * queue_num_ptr = OPC_NIL;
		IpT_QoS_Profile_Entry* list_entry = OPC_NIL;
		
		ith_class_objid = op_topo_child (fw_class_cmpd_objid, OPC_OBJTYPE_GENERIC, i);

        /* Read the forwarding class name. */
		op_ima_obj_attr_get_str (ith_class_objid, "Forwarding Class", 128, fw_class_name);
		
		/* Read the queue number. */
		op_ima_obj_attr_get_int32 (ith_class_objid, "Queue", &queue_number);

		/* Allocate memory and store the queue number. */
		queue_num_ptr = (short *) op_prg_mem_alloc (sizeof (short));
		*queue_num_ptr = (short) queue_number;
		
		/* Create a new mapping list entry. */
		list_entry = ip_qos_profile_dbase_entry_create (&(fw_class_name [0]), (void*) queue_num_ptr);

	    /* Insert the entry into the mapping list. */
	    op_prg_list_insert (profiles_dbase_ptr->fw_class_to_q_number_map, list_entry, OPC_LISTPOS_TAIL);	
		}
	
	FOUT;
	}

static OmsT_Qm_Marking_Information *
ip_qos_marking_info_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, List* marking_list_ptr, Objid qos_attr_objid)
	{
	int                  num_classes;
	int                  num_set_properties;
	int                  ith_class;
	int                  jth_set_property;

	OmsT_Qm_Marking_Information *  marking_info_ptr       = OPC_NIL;
	IpT_QoS_Class_Marking_Info  *  class_marking_info     = OPC_NIL;
	OmsT_Qm_Class_Marking_Info  *  ith_class_marking_info = OPC_NIL;
	
 	/* The function builds and returns an interface marking profile. */
    FIN (ip_qos_marking_info_get (profiles_dbase_ptr, marking_list_ptr ...));

	/* Get the number of classes in the marking list. */
	num_classes = op_prg_list_size (marking_list_ptr);
	
	/* Allocate memory for the marking info. */
	marking_info_ptr = (OmsT_Qm_Marking_Information *) op_prg_mem_alloc (sizeof (OmsT_Qm_Marking_Information));
	
	/* Store the number of classes. */
	marking_info_ptr->num_classes = (short) num_classes;
	
	/* Allocate memory for the class marking info array. */
	marking_info_ptr->class_marking_info_ptr = (OmsT_Qm_Class_Marking_Info *) 
		op_prg_mem_alloc (num_classes * sizeof (OmsT_Qm_Class_Marking_Info));
	
	/* Loop through the classes in the list and populate the class marking info array. */
	for (ith_class = 0; ith_class < num_classes; ith_class++)		
		{
		/* Cache the i-th class marking info. */
		ith_class_marking_info = &(marking_info_ptr->class_marking_info_ptr [ith_class]);
		
		/* Remove the class marking entry from the list. */
		class_marking_info = (IpT_QoS_Class_Marking_Info *) op_prg_list_remove (marking_list_ptr, OPC_LISTPOS_HEAD);
			
		/* Obtain the classification criteria from the class name. */
		ith_class_marking_info->classif_criteria = ip_qos_class_map_definition_get (profiles_dbase_ptr, 
					class_marking_info->class_name, qos_attr_objid);
		
		/* Free the class_name memory since it is not needed any more. */
		op_prg_mem_free (class_marking_info->class_name);
		
		/* Get the number of set properties for this class. */
		num_set_properties = op_prg_list_size (&class_marking_info->set_property_list);
	
		/* Store the number of properties. */
		ith_class_marking_info->num_set_properties = (short) num_set_properties;
				
		/* Allocate memory for the set_property array. */
		ith_class_marking_info->set_property_pptr = (OmsT_Qm_Property_Definition **) 
			op_prg_mem_alloc (num_set_properties * sizeof (OmsT_Qm_Property_Definition *));
	
		/* Loop through the set_property entries in the list */
		for (jth_set_property = 0; jth_set_property < num_set_properties; jth_set_property++)		
			{
			/* Store the j-th set_property entry in the array. */
			ith_class_marking_info->set_property_pptr [jth_set_property] = (OmsT_Qm_Property_Definition *)
				op_prg_list_remove (&class_marking_info->set_property_list, OPC_LISTPOS_HEAD);			
			}
		
		/* Free the memory used by the class marking entry. */
		op_prg_mem_free (class_marking_info);
		}
	
	FRET (marking_info_ptr);
	}

static void *
ip_qos_red_profile_get (Objid qos_attr_objid, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, 
	IpT_QoS_Mechanism_Info * red_info_ptr, Boolean * red_from_policy_ptr)
	{
	void *               return_ptr;
	char *               profile_name; 
	char *               tmp_profile_name;
	int                  num_profiles;
	int                  num_entries;
	int                  i,j;
	Objid                red_profiles_objid;
	Objid                profile_objid;
	Objid                compound_objid;
	Objid                child_objid;
	Boolean              from_policy = OPC_FALSE;  
	Boolean              best_effort_defined = OPC_FALSE;
	List *               policies_lptr;
	Compcode             status;
	char                 tmp_str [512];
	
	OmsT_Qm_RED_Queue_Params *    red_profile_ptr = OPC_NIL;
	OmsT_Qm_RED_Class_Params *    red_class_params_ptr = OPC_NIL; 
	OmsT_Qm_RED_Queue_Params **   red_policy_pptr = OPC_NIL;
	IpT_QoS_Policy_Entry  * policy_entry_ptr;
	IpT_QoS_Profile_Entry * profile_entry_ptr = OPC_NIL;
  
	
 	/* The function builds and returns a RED profile */
    FIN (ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, ...));

	/* Cache the profile name. */	
	profile_name = red_info_ptr->profile_name;
	
	/* Cache the policies list pointer. */
	policies_lptr = red_info_ptr->policy_list_ptr;
	
	/* Set the from policy flag */
	if (policies_lptr != OPC_NIL)
		{
		/* RED is configured from within a policy. */
		from_policy = OPC_TRUE;
		
		/* Get the number of profiles in the policy. */
		num_profiles = op_prg_list_size (policies_lptr);	
		
		/* Allocate memory for storing the RED policy. */
		red_policy_pptr = (OmsT_Qm_RED_Queue_Params **) 
			op_prg_mem_alloc (num_profiles * sizeof (OmsT_Qm_RED_Queue_Params *));
		}
	else
		{
		/* RED is configured directly on the interface. */
		from_policy = OPC_FALSE;
		
		num_profiles = 1;
		}
	
	*red_from_policy_ptr = from_policy;
	
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_RED_Profile, IpC_No_Queuing, OPC_NIL);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */
		
		return_ptr = profile_entry_ptr->profile_ptr;		
		FRET (return_ptr);
		}

	
	/* The profile is not in the database. Create */
	/* a new profile and add to the database.     */
	
	/* Get the RED Profiles attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_RED] == OPC_OBJID_INVALID)
		{
		status = op_ima_obj_attr_get (qos_attr_objid, "RED/WRED Profiles" , &red_profiles_objid);
		if (status == OPC_COMPCODE_FAILURE)
			ip_qos_error ("Unable to get RED/WRED Profiles Profiles attribute.", OPC_NIL);
			
		profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_RED] = red_profiles_objid;
		}
	else
		{
		red_profiles_objid = profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_RED];
		}
	
	for (i = 0; i < num_profiles; i++)		
		{
		if (from_policy == OPC_TRUE)
			{
			policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_list_access (policies_lptr, i);
			
			tmp_profile_name = policy_entry_ptr->profile_name;
			
			/* Check whether the profile already exists in the local profiles database. */
			profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (tmp_profile_name, 
				profiles_dbase_ptr, IpC_QoS_RED_Profile, IpC_No_Queuing, OPC_NIL);
			
			if (profile_entry_ptr != OPC_NIL)
				{
				/* Profile found in the profiles database. */
			    red_policy_pptr [i] = (OmsT_Qm_RED_Queue_Params *) profile_entry_ptr->profile_ptr;
			
				continue;
				}
			}
		else
			{
			tmp_profile_name = profile_name;
			}

		/* Get the RED profile objid. */
		profile_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
			tmp_profile_name, red_profiles_objid, "Name");

		if (profile_objid != OPC_OBJID_INVALID)
			{
			/* Get the Threshold config compound attribute objid. */
			op_ima_obj_attr_get (profile_objid, "Threshold", &compound_objid);
			
            /* Check whether threshold parameters are configured. */
            num_entries = op_topo_child_count (compound_objid, OPC_OBJTYPE_GENERIC);
            
            /* Allocate memory for RED profile. */
            red_profile_ptr = ip_qos_red_queue_params_mem_alloc ();

            /* Get the DSCP/IP Precedence/Discard Class entry */
            op_ima_obj_attr_get (profile_objid, "Match Property",
            &(red_profile_ptr->match_property));

            /* Get the exponential weight factor. */
            op_ima_obj_attr_get (profile_objid, "Exponential Weighting Constant",
            &(red_profile_ptr->exponential_weight_factor));

            /* Create a list of (OmsT_Qm_RED_Queue_Params *) pointers. */
            red_profile_ptr->red_class_params_lptr = op_prg_list_create ();

            for (j = 0; j < num_entries; j++)
				{
                /* Allocate memory for RED profile. */
                red_class_params_ptr = ip_qos_red_class_params_mem_alloc ();
				
                /* Get the next row objid. */
				child_objid = op_topo_child (compound_objid, OPC_OBJTYPE_GENERIC, j);
						
    			/* Get the DSCP/IP Precedence/Discard Class in a temporary string   */
                /* For example, if match_property in OmsT_Qm_IP_Queue_Configuration */
                /* is DSCP, then match_value could be, e.g., AF11.                  */
	    		op_ima_obj_attr_get (child_objid, "Match Value", &tmp_str);
				
                /* Convert string (e.g., AF11, EF,) to an integer value. */
                red_class_params_ptr->match_value = ip_qos_tos_from_name_get (tmp_str, OPC_NIL);
				
                /* We will create a default Best Effort class if one does not exist. */ 
                if(red_class_params_ptr->match_value == OmsC_Qm_Best_Effort)
                    best_effort_defined = OPC_TRUE;
				
                /* Obtain the thresholds and the probability denominator. */
				op_ima_obj_attr_get (child_objid, "Minimum Threshold", 
					&(red_class_params_ptr->minimum_threshold));

				op_ima_obj_attr_get (child_objid, "Maximum Threshold", 
					&(red_class_params_ptr->maximum_threshold));

				op_ima_obj_attr_get (child_objid, "Mark Probability Denominator", 
					&(red_class_params_ptr->mark_probability_denominator));
			
				/* Check whether the maximum threshold is superior to the minimum threshold.	*/
				if (red_class_params_ptr->maximum_threshold <
					red_class_params_ptr->minimum_threshold)
					{
					/* Set the threshold to default values.	*/
					red_class_params_ptr->maximum_threshold = 64;
					red_class_params_ptr->minimum_threshold = 32;
	
					/* Write a simulation notification to tell that the	*/
					/* RED thresholds have been set to default values.	*/
					rednl_confwarn_threshold_misconfiguration (tmp_profile_name);
					}	
                    
                /* Insert the RED class ptr into the RED queue ptr list */
                op_prg_list_insert (red_profile_ptr->red_class_params_lptr, 
                                    red_class_params_ptr, OPC_LISTPOS_TAIL);
				}
            
            /* Add a default policy entry with a match_value of -OmsC_Qm_Default  */
            /* for all traffic whose default policy is not specified, or for the  */
            /* case where num_entries is 0 (no RED/WRED profiles specificed).     */
            if(best_effort_defined == OPC_FALSE || num_entries == 0)
                {
                /* Allocate memory for class RED profile. All    */
                /* parameters are set to best effort by default  */
                   
                red_class_params_ptr = ip_qos_red_class_params_mem_alloc ();
    
                /* Insert the RED class ptr into the RED queue ptr list */
                op_prg_list_insert (red_profile_ptr->red_class_params_lptr, 
                                    red_class_params_ptr, OPC_LISTPOS_TAIL);
                
                }
			
			
			/* Add the profile info into the local profiles database. */
			ip_qos_profile_dbase_entry_add (tmp_profile_name, (void *) red_profile_ptr, 
				OPC_NIL, profiles_dbase_ptr, IpC_QoS_RED_Profile, IpC_No_Queuing, OPC_NIL);
			}
		else
			{
			red_profile_ptr = OPC_NIL;

			/* Red profile not found. */
			qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
				tmp_profile_name, (char *) "RED/WRED Profiles");
			}
		
		if (from_policy == OPC_TRUE)
				red_policy_pptr [i] = red_profile_ptr;
		}
	
	
	if (from_policy == OPC_TRUE)
		{
		/* Add the new RED policy into the profiles database. */
		ip_qos_profile_dbase_entry_add (profile_name, (void *) red_policy_pptr, 
			OPC_NIL, profiles_dbase_ptr, IpC_QoS_RED_Profile, IpC_No_Queuing, OPC_NIL);
				
		return_ptr = (void *) red_policy_pptr;
		}
	else
		{
		return_ptr = (void *) red_profile_ptr;
		}
		
	
	FRET (return_ptr);
	}


static void 
ip_qos_red_profile_attach (OmsT_Qm_IP_Queue_Configuration * qconfig_ptr, OmsT_Qm_RED_Queue_Params* red_params_ptr,
	OmsT_Qm_RED_Queue_Params ** red_policy_pptr, List * red_policy_lptr, char * match_class_name)	
	{
	int                  num_entries;
	int                  entry_count;
	int                  matching_entry = -1;
	
	IpT_QoS_Policy_Entry  * red_policy_entry_ptr;
  	
 	/* The function attaches a RED profile to a queue. */
    FIN (ip_qos_red_profile_attach (qconfig_ptr,  red_params_ptr, ...));

	/* Attach a RED profile (if any) to the queue. */
	if ((red_policy_pptr != OPC_NIL) && (match_class_name != OPC_NIL) && 
		(red_policy_lptr != OPC_NIL))
		{
		/* Both RED and the queuing scheme come from within a policy. */
		
		num_entries  = op_prg_list_size (red_policy_lptr);
		
		/* Try to find a matching class.   */					
		for (entry_count = 0; entry_count < num_entries; entry_count++)
			{
			red_policy_entry_ptr = (IpT_QoS_Policy_Entry *)  
				op_prg_list_access (red_policy_lptr, entry_count);
						
			if (strcmp (red_policy_entry_ptr->class_name, match_class_name) == 0)
				{
				matching_entry = entry_count;
				break;
				}
			}
					
		if (matching_entry > -1)
			{
			/* Match found. Use the corresponding RED profile. */
			qconfig_ptr->red_status = OMSC_RED;
			qconfig_ptr->red_queue_params_ptr = red_policy_pptr [matching_entry];
			}
		else
			{
			/* Matching class name not found. */
			qconfig_ptr->red_status = OMSC_NO_RED;
			}
		}
	else if (red_params_ptr != OPC_NIL)
		{	
		/* The queuing scheme is configured directly on the iface. */		
		qconfig_ptr->red_status = OMSC_RED;
		qconfig_ptr->red_queue_params_ptr = red_params_ptr;
		}
	else
		{
		qconfig_ptr->red_status = OMSC_NO_RED;
		}
	
	FOUT;
	}

static OmsT_Qm_Attributes *
ip_qos_fifo_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, IpT_QoS_Mechanism_Info * red_info_ptr,
	Objid qos_attr_objid)
	{
	void *               tmp_ptr;
	char *               profile_name; 
	Boolean              red_from_policy = OPC_FALSE;
	
	OmsT_Qm_Attributes *                 qm_attr_ptr = OPC_NIL ;
	IpT_QoS_Profile_Entry *              profile_entry_ptr;
	OmsT_Qm_IP_Queue_Configuration *     qconfig_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params *           red_params_ptr = OPC_NIL;
	
 	/* The function gets a global FIFO profile (FIFO profiles can be */
	/* configured only globally )and stores it in a local database.  */
    FIN (ip_qos_fifo_profile_get (profiles_dbase_ptr, hold_q_capacity, qos_mechanism_ptr,...));
  
    /* Cache the profile name. */	
	profile_name = qos_mechanism_ptr->profile_name;
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_FIFO_Queuing, OPC_NIL);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the local profiles database. */		
		qm_attr_ptr = (OmsT_Qm_Attributes *) profile_entry_ptr->profile_ptr;	
		
		FRET (qm_attr_ptr);
		}
	else if (strcmp (profile_name, "Default") == 0)
		{
		/* Will build the default profile below. */
		}
    else
		{
		/* Search the global profiles database. */
			
		/* Query the global database for the profile name. */
		qm_attr_ptr = (OmsT_Qm_Attributes *) 
			oms_data_def_entry_access ("FIFO Profiles", profile_name);
					
		if (qm_attr_ptr == OPC_NIL)
			{
			/* Profile not found. */
			qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
				profile_name, (char *) "FIFO Profiles");
			}
		else 
			{
			/* Add the global profile info into the local profiles database. */
			ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
				OPC_NIL, profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, 
				IpC_FIFO_Queuing, OPC_NIL);
			
			FRET (qm_attr_ptr);
			}
		}	
	
	/* Either the profile was not found or the "Default"  */
	/* profile was specified. Build the default profile.  */
	
	/* Process RED infromation if any. */
	if (red_info_ptr != OPC_NIL)
		{
		tmp_ptr = ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, red_info_ptr, 
			&red_from_policy);		
		
		if (red_from_policy)
			{
			/* RED is specified from within a policy.      */
			/* Use the first RED profile from that policy. */
			red_params_ptr = ((OmsT_Qm_RED_Queue_Params **) tmp_ptr) [0];
			}
		else
			{
			red_params_ptr = (OmsT_Qm_RED_Queue_Params *) tmp_ptr;
			}
		}	

	qm_attr_ptr = ip_qos_attributes_create (IpT_Fifo_Pool, 1 /* Q */, 
		hold_q_capacity, OPC_TRUE /*create_queue_config*/);

	qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration[0]; 		
	
	/* Attach a RED profile (if any) to the queue. */
	if (red_info_ptr != OPC_NIL)
		{
		ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, OPC_NIL, OPC_NIL, OPC_NIL);
		}
	
	
	if (hold_q_capacity > 0)
		{
		qconfig_ptr->max_size = (double) hold_q_capacity;
		}
	else
		{
		/* Use the default max queue size. */
		qconfig_ptr->max_size = 500.0;
	    }
	
	/* As there is only one queue for FIFO */
	qconfig_ptr->q_label = qm_attr_ptr->default_queue = 0;
	
	/* Initialize fields, which won't be used.	*/
	qconfig_ptr->weight = 0.0;
	qconfig_ptr->byte_count_number = 0;
	qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
	
	/* Add the profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
		OPC_NIL, profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, 
		IpC_FIFO_Queuing, OPC_NIL);
	
	FRET (qm_attr_ptr);
	}

static int
ip_qos_profiles_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b)
	{
	int					    ret_value;
    IpT_QoS_Profile_Entry * element_a;
	IpT_QoS_Profile_Entry * element_b;
	
	/* This function is used to find an element in the profiles list. */
	FIN (ip_qos_profiles_list_compare_proc (elem_ptr_a, elem_ptr_b));
	
	element_a = (IpT_QoS_Profile_Entry *) elem_ptr_a;
	element_b = (IpT_QoS_Profile_Entry *) elem_ptr_b;
		
	ret_value = strcmp (element_a->profile_name, element_b->profile_name);
	
	FRET (ret_value);
	}


static int
ip_qos_marking_class_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b)
	{
	int					         ret_value;
    IpT_QoS_Class_Marking_Info * element_a;
	IpT_QoS_Class_Marking_Info * element_b;
	
	/* This function is used to find an element in the marking class list. */
	FIN (ip_qos_marking_class_compare_proc (elem_ptr_a, elem_ptr_b));
	
	element_a = (IpT_QoS_Class_Marking_Info *) elem_ptr_a;
	element_b = (IpT_QoS_Class_Marking_Info *) elem_ptr_b;
		
	ret_value = strcmp (element_a->class_name, element_b->class_name);
	
	FRET (ret_value);
	}


static OmsT_Qm_Attributes *
ip_qos_cq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity, 
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr, 
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid)
	{
	char *               profile_name; 
	void *               tmp_ptr;
	int                  num_queues;
	int                  num_class_criteria;
	int                  default_queue_id;
	int                  queue_id;
	int                  j,k;
	int                  max_queue_size;
	char                 tmp_profile_name [256]; 
	Objid                cq_profiles_objid;
	Objid                profile_objid;
	Objid                jth_queue_objid;
	Objid                kth_criterion_objid;
	Objid                configuration_objid;
	Objid                match_info_objid;
	Boolean              red_from_policy = OPC_FALSE;
	Compcode             status;
		
	OmsT_Qm_Attributes *                 qm_attr_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params *           red_params_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration *     qconfig_ptr = OPC_NIL;
	OmsT_Qm_IP_Classification_Criteria * classify_scheme;
	IpT_QoS_Profile_Entry * profile_entry_ptr;
	
 	/* The function builds and returns a Custom Queuing profile */
    FIN (ip_qos_cq_profile_get (profiles_dbase_ptr, hold_q_capacity,...));
  
    /* Cache the profile name. */	
	profile_name = qos_mechanism_ptr->profile_name;
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_Custom_Queuing, red_info_ptr);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */
		
		qm_attr_ptr = (OmsT_Qm_Attributes *) profile_entry_ptr->profile_ptr;
		*llq_qm_attr_pptr = (OmsT_Qm_Attributes *) profile_entry_ptr->llq_profile_ptr;
		
		FRET (qm_attr_ptr);
		}
	
	/* The profile is not in the database. Create */
	/* a new profile and add to the database.     */
	
	/* Process RED infromation if any. */
	if (red_info_ptr != OPC_NIL)
		{
		tmp_ptr = ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, red_info_ptr, 
			&red_from_policy);		
		
		if (red_from_policy)
			{
			/* RED is specified from within a policy.      */
			/* Use the first RED profile from that policy. */
			red_params_ptr = ((OmsT_Qm_RED_Queue_Params **) tmp_ptr) [0];
			}
		else
			{
			red_params_ptr = (OmsT_Qm_RED_Queue_Params *) tmp_ptr;
			}
		}
	   	
	/* Proces the CQ profile. */	
	
    /* Custom queuing can be specified only directly   */
	/* on the interface. It cannot come from a policy. */
	
	/* This profile is configured directly on the interface. */
	/* Parse in the profile details from the attributes.     */
		
	/* Get the Custom Queuing Profiles attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Custom_Queuing] == OPC_OBJID_INVALID)
		{
		status = op_ima_obj_attr_get (qos_attr_objid, "Custom Queue Profiles" , &cq_profiles_objid);
		if (status == OPC_COMPCODE_FAILURE)
			ip_qos_error ("Unable to get Custom Queuing Profiles attribute.", OPC_NIL);
			
		profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Custom_Queuing] = cq_profiles_objid;
		}
	else
		{
		cq_profiles_objid = profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Custom_Queuing];
		}

	/* Obtain the profile objid */
	profile_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
		profile_name, cq_profiles_objid, "List Number");
	
	if (profile_objid == OPC_OBJID_INVALID)
		{
		/* Search the global profiles database. */
			
		/* Copy the profile name into the local string. */
		strcpy (tmp_profile_name, profile_name);
							
		/* Query the global database for the profile name. */
		qm_attr_ptr = (OmsT_Qm_Attributes *) 
			oms_data_def_entry_access ("Custom Queuing Profiles", tmp_profile_name);
					
		/* Query the global database for corresponding LLQ profile. */
		strcat (tmp_profile_name, "_llq");
		*llq_qm_attr_pptr = (OmsT_Qm_Attributes *)
			oms_data_def_entry_access ("Custom Queuing Profiles", tmp_profile_name);

			
		if ((qm_attr_ptr == OPC_NIL) && (*llq_qm_attr_pptr == OPC_NIL))
			{
			/* Profile not found. */
			qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
				profile_name, (char *) "Custom Queuing");
			}
		
		/* Add the global profile info into the local profiles database. */
		ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
			(void *) *llq_qm_attr_pptr, profiles_dbase_ptr, 
			IpC_QoS_Scheduling_Profile, IpC_Custom_Queuing, red_info_ptr);
		
		FRET (qm_attr_ptr);
		}	
	
	/* Get the Default Queue index. */
	op_ima_obj_attr_get (profile_objid, "Default Queue" , &default_queue_id);
		
	/* Get the Configuration compound attribute objid. */
	op_ima_obj_attr_get (profile_objid, "Configuration" , &configuration_objid);
		
	/* Get the number of queues. */
	num_queues = op_topo_child_count (configuration_objid, OPC_OBJTYPE_GENERIC);
		
	if (num_queues == 0)
		{
		/* No queues configured. */
		qosnl_no_queues_configured (op_id_self(), profile_name);
		
		FRET (OPC_NIL);
		}
		
	/* Allocate memory for storing the profile details. */
	qm_attr_ptr = ip_qos_attributes_create (IpT_CQ_Pool, num_queues, 
		hold_q_capacity, OPC_TRUE /*create_queue_config*/);
		
	*llq_qm_attr_pptr = OPC_NIL;
	
	/* Loop through the queues. */
	for (j = 0; j < num_queues; j++)
		{
		jth_queue_objid = op_topo_child (configuration_objid, OPC_OBJTYPE_GENERIC, j);
			
		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [j];
			
		/* Attach a RED profile (if any) to the queue. */
		if (red_info_ptr != OPC_NIL)
			{
			ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, OPC_NIL, OPC_NIL, OPC_NIL);
			}
		
		/* Set the queue label as configured in the attributes. */
		qconfig_ptr->q_label = j;
			
		/* Get all the attributes of the queuing information row */
		/* and store them in the data structure.				 */
		qconfig_ptr->weight = 0.0;
		qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
		
		/* Get the configured queue number. */
		op_ima_obj_attr_get (jth_queue_objid, "Queue Number", &queue_id);
			
		if (queue_id == default_queue_id)
			{
			/* This is the default queue. */
			qm_attr_ptr->default_queue  = j;
			}
			
		/* Get the max queue size value. */
		op_ima_obj_attr_get (jth_queue_objid, "Queue Limit",
			&max_queue_size);
		qconfig_ptr->max_size = (double) max_queue_size;
			
		/* Get the byte count for this queue. */
		op_ima_obj_attr_get (jth_queue_objid, "Number of Bytes Allowed", 
			&(qconfig_ptr->byte_count_number));

		/* Obtain the classification info attribute id. */
		op_ima_obj_attr_get (jth_queue_objid, "Match Info", 
			&match_info_objid);
		
		/* Get the number of classification criteria. */
		num_class_criteria = op_topo_child_count (match_info_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through all the criteria. */ 
		for (k = 0; k < num_class_criteria; k++)
			{
			OmsT_Qm_Class_Map	class_map;
			
			/* Initialize the class name. */
			class_map.class_name = OPC_NIL;
			
			/* Allocate memory for all the criteria available for this queue.	*/
			classify_scheme = ip_qos_classify_scheme_mem_alloc();
			
			kth_criterion_objid = op_topo_child (match_info_objid, OPC_OBJTYPE_GENERIC, k);
			
			class_map.num_of_match_props = 2;
			class_map.property_definition_tbl = (OmsT_Qm_Property_Definition*)
				op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition) * 2);
			class_map.match_type = OmsC_Qm_Match_All;
			
			class_map.property_definition_tbl [0] = ip_qos_property_definition_get (
				kth_criterion_objid, kth_criterion_objid, "Match Property", OPC_NIL, 
				"Match Value", profiles_dbase_ptr);

			class_map.property_definition_tbl [1] = ip_qos_property_definition_get (
				kth_criterion_objid, kth_criterion_objid, "Packet Property", OPC_NIL, 
				"Value", profiles_dbase_ptr);
			
			classify_scheme->classifier_criteria.classifier_type = OmsC_Qm_Classifier_Class_Map;
			classify_scheme->classifier_criteria.classifier_definition.class_map = class_map;
			
			/* Register the queue index for this set of criteria.	*/
			classify_scheme->queue_id = qconfig_ptr->q_label;

			/* Insert this set of criteria with the queue id in a list.	*/
			/* This list contains all the information to enqueue a 		*/
			/* packet in a specific queue. If there is no match in this	*/
			/* list the packet will be put in the default queue.		*/
			op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
			}
		}
	
	/* Add the new profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
		(void *) *llq_qm_attr_pptr, profiles_dbase_ptr, 
		IpC_QoS_Scheduling_Profile, IpC_Custom_Queuing, red_info_ptr);
	
    FRET (qm_attr_ptr);
	}


static OmsT_Qm_Attributes *
ip_qos_wfq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity, 
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr, 
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid)
	{
	char *               profile_name;
	char **              prof_name_pptr;
	char **              class_name_pptr;
	void *               tmp_ptr; 
	int *                temp_prio_label;
	int                  num_profiles, num_queues;
	int                  num_regular_queues;
	int                  num_entries;
	int                  i,j, entry_count;
	int                  max_queue_size;
	int			         max_num_packets;
	int                  relative_bandwidth;
	int					 burst_size_bytes;
	int                  llq_index	= -1;
	int                  outstanding_entries;
	int                  queue_index = 0;
	char                 ith_profile_name [256]; 
	Objid                wfq_profiles_objid;
	Objid                profile_objid;
	Objid                ith_profile_objid;
	Objid                jth_queue_objid;
	Objid                first_row_objid;
	Objid                configuration_objid;
	Objid *              profile_objid_ptr; 
	Boolean              is_llq = OPC_FALSE;
	Boolean              llq_found = OPC_FALSE;
	Boolean              aggregate_limit_obtained = OPC_FALSE;
	Boolean              default_queue_assigned = OPC_FALSE;
	Boolean              red_from_policy = OPC_FALSE; 
	Compcode             status;
	List *               policy_list_ptr;
	
	IpT_QoS_Scheme_Type                  wfq_type; 
	IpT_QoS_Bandwidth_Type               bandwidth_type;
	OmsT_Qm_Attributes *                 qm_attr_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params *           red_params_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params **          red_policy_pptr = OPC_NIL;
	IpT_QoS_Policy_Entry *               policy_entry_ptr;
	OmsT_Qm_IP_Queue_Configuration *     qconfig_ptr = OPC_NIL;
	OmsT_Qm_IP_Classification_Criteria * classify_scheme;
	IpT_QoS_Profile_Entry * profile_entry_ptr;
	
 	/* The function builds and returns a WFQ Queuing profile */
    FIN (ip_qos_wfq_profile_get (profiles_dbase_ptr, hold_q_capacity,...));
  
    /* Cache the profile name. */	
	profile_name = qos_mechanism_ptr->profile_name;
	
	/* Cache the wfq type. Can be either WFQ or DWFQ. */
	wfq_type = qos_mechanism_ptr->type;
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_WFQ_Queuing, red_info_ptr);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */
		/* Make a copy of the profile .            */
		
     	qm_attr_ptr = ip_qos_profile_q_configs_copy 
			((OmsT_Qm_Attributes *) profile_entry_ptr->profile_ptr);

		*llq_qm_attr_pptr = ip_qos_profile_q_configs_copy 
			((OmsT_Qm_Attributes *) profile_entry_ptr->llq_profile_ptr);

		FRET (qm_attr_ptr);
		}
	
	/* The profile is not in the database. Create */
	/* a new profile and add to the database.     */
	
	/* Process RED infromation if any. */
	if (red_info_ptr != OPC_NIL)
		{
		tmp_ptr = ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, red_info_ptr, 
			&red_from_policy);		
		
		if (red_from_policy)
			{
			/* RED is specified from within a policy.      */
			red_policy_pptr = (OmsT_Qm_RED_Queue_Params **) tmp_ptr;
			
			/* Store the first RED profile from that policy. */
			red_params_ptr = red_policy_pptr [0];		
			}
		else
			{
			/* RED is specified directly on the interface.*/
			red_params_ptr = (OmsT_Qm_RED_Queue_Params *) tmp_ptr;
			}
		}
		
	
	/* Proces the WFQ profiles information. */	
	
	/* Get the corresponding (D)WFQ Queuing Profiles attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [wfq_type] == OPC_OBJID_INVALID)
		{
		status = op_ima_obj_attr_get (qos_attr_objid, "WFQ/DWFQ Profiles" , &wfq_profiles_objid);
		if (status == OPC_COMPCODE_FAILURE)
			ip_qos_error ("Unable to get WFQ/DWFQ Profiles attribute.", OPC_NIL);
		
		wfq_profiles_objid = op_topo_child (wfq_profiles_objid, OPC_OBJTYPE_GENERIC, 0);
			
		if (wfq_type == IpC_QoS_WFQ_Class_Based)
			{
			status = op_ima_obj_attr_get (wfq_profiles_objid, "Class-based WFQ Profiles" , &wfq_profiles_objid);
			if (status == OPC_COMPCODE_FAILURE)
				ip_qos_error ("Unable to get Class-based WFQ Profiles attribute.", OPC_NIL);
			}
		else if (wfq_type == IpC_QoS_DWFQ_Class_Based)
			{
			status = op_ima_obj_attr_get (wfq_profiles_objid, "Class-based DWFQ Profiles" , &wfq_profiles_objid);
			if (status == OPC_COMPCODE_FAILURE)
				ip_qos_error ("Unable to get Class-based DWFQ Profiles attribute.", OPC_NIL);
			}
		else if (wfq_type == IpC_QoS_WFQ_Flow_Based)
			{
			/* Flow based WFQ is not supported yet. */	
			*llq_qm_attr_pptr = OPC_NIL;
			FRET (OPC_NIL);
			}	
				
		profiles_dbase_ptr->attr_objid_ptr [wfq_type] = wfq_profiles_objid;
		}
	else
		{
		wfq_profiles_objid = profiles_dbase_ptr->attr_objid_ptr [wfq_type];
		}
	
	
	
    /* WFQ queuing can be specified either directly  */
	/* on the interface or from within a policy.  */
		
	if (strstr (profile_name, "from_policy:") != OPC_NIL)
		{
		/* This profile is part of a traffic policy. */
		/* It can be either CB-WFQ or CB-DWFQ        */ 
		
		/* Cache the list of policy entries. */ 
		policy_list_ptr = qos_mechanism_ptr->policy_list_ptr;
		
		num_entries = op_prg_list_size (policy_list_ptr);
		
		/* Allocate memory for temporary storage of policy entries. */
		prof_name_pptr  = (char **) op_prg_mem_alloc (num_entries * sizeof (char *));
		class_name_pptr = (char **) op_prg_mem_alloc (num_entries * sizeof (char *));
		profile_objid_ptr = (Objid *) op_prg_mem_alloc (num_entries * sizeof (Objid));
		
		/* Loop through the policy entries. */
		for (entry_count = 0; entry_count < num_entries; entry_count++)
			{
			policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_list_access (policy_list_ptr, entry_count);
			
			/* Store the profile and class names. */
			prof_name_pptr  [entry_count] = policy_entry_ptr->profile_name;
			class_name_pptr [entry_count] = policy_entry_ptr->class_name;
			
			/* Initialize the objid. */
			profile_objid_ptr [entry_count] = OPC_OBJID_INVALID;
			}
		
		/* Get the number of configured profiles from the compound attribute. */
		num_profiles = op_topo_child_count (wfq_profiles_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through the configured profiles to find the profile names from the policy. */
		for (i = 0; i < num_profiles; i++)
			{
			ith_profile_objid = op_topo_child (wfq_profiles_objid, OPC_OBJTYPE_GENERIC, i);
			
			op_ima_obj_attr_get (ith_profile_objid, "Name", ith_profile_name);
				
			/* Reset the found entries counter. */
			outstanding_entries = num_entries;
				
			/* Loop through the policy entries. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{			
				if (strcmp (prof_name_pptr [entry_count], ith_profile_name) == 0)
					{
					profile_objid_ptr [entry_count] = ith_profile_objid;
					
					/* Get the Aggregate Queue Limit attribute. */
					if ((aggregate_limit_obtained == OPC_FALSE) && (wfq_type == IpC_QoS_DWFQ_Class_Based))
						{
						op_ima_obj_attr_get (ith_profile_objid, "Aggregate Queue Limit", &max_num_packets);
						
						/* Set the flag so that we do this only once. */
			            aggregate_limit_obtained = OPC_TRUE;
						
						if ((hold_q_capacity == (int) OmsC_Buffer_Parent_Limit) || 
							(max_num_packets < hold_q_capacity)) 
							{
							/* Use the specified packet number limit.*/
							hold_q_capacity = max_num_packets;
							}
						}
					
					/* Check whether this queue is a LLQ. */
					if ((llq_found == OPC_FALSE) && (wfq_type == IpC_QoS_WFQ_Class_Based))
						{
						op_ima_obj_attr_get (ith_profile_objid, "Priority", &is_llq);
						
						if (is_llq)
							{
							/* There can be only one LLQ in WFQ.            */
							/* Set the flag so that other LLQs are ignored. */
							llq_found  = OPC_TRUE;
							llq_index = entry_count;
							}						
						}
					}
				
				if (profile_objid_ptr [entry_count] != OPC_OBJID_INVALID)
						outstanding_entries--;
				}
			
			if (outstanding_entries == 0)
				break;
			}
		
		if (outstanding_entries > 0)
			{
			/* Some profiles could not be found. */
			/* Write log messages. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{
				if (profile_objid_ptr [entry_count] == OPC_OBJID_INVALID)
					qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
						prof_name_pptr  [entry_count], (char *) "WFQ/DWFQ Profiles");
				}
			}


		if (llq_found)
			{	
			/* Calculate the number of regular (non LLQ) */
			/* queues with valid configuration.          */
			num_regular_queues = num_entries - outstanding_entries - 1;		

			/* Allocate memory for the LLQ attributes. */
			*llq_qm_attr_pptr = ip_qos_attributes_create (IpT_LLQ_Pool, 1, 
						hold_q_capacity, OPC_TRUE /*create_queue_config*/);
			
			
			/* Set the defualt queue to be LLQ if there are no other queues. */
			if (num_regular_queues == 0)
				(*llq_qm_attr_pptr)->default_queue = 0;
			
			/* Only CB-WFQ uses LLQ. Assuming that this is CB-WFQ. */
			qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) (*llq_qm_attr_pptr)->queue_configuration [0];
			
			/* Attach a RED profile (if any) to the queue. 		*/
			/* Note that RED does not apply to LLQ. The profile */
			/* is being attached for possible future extension.	*/
			if (red_info_ptr != OPC_NIL)
				{
				ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, red_policy_pptr, 
					red_info_ptr->policy_list_ptr, class_name_pptr [llq_index]);
				}	
			
			/* Store the queue position in user configuration	*/
			qconfig_ptr->q_label = llq_index;
			
			/* Get and store all the attributes of the queue. */
			
			qconfig_ptr->byte_count_number = 0;		
			
			/* Cache the profile objid. */
			profile_objid = profile_objid_ptr [llq_index];
			
			/* Get the max queue size value. */
			op_ima_obj_attr_get (profile_objid, "Queue Limit",
				&max_queue_size);
			qconfig_ptr->max_size = (double) max_queue_size;
					
			/* Get the bandwidth type. */
			op_ima_obj_attr_get (profile_objid, "Bandwidth Type", &bandwidth_type);
			qconfig_ptr->bandwidth_type = bandwidth_type;

			/* For LLQ, the only bandwidth-types that are valid are "Absolute" and "Relative". 	*/
			/* If the bandwidth specification is "Relative", the actual bps value will be 		*/
			/* stored once the link bandwidth is determined. 									*/
			if (bandwidth_type == IpC_QoS_Remaining_Bandwidth)
				{	
				ip_qos_error ("Specification based on remaining bandwidth is not valid for LLQ.", OPC_NIL);
				}

			op_ima_obj_attr_get (profile_objid, "Bandwidth Value", &relative_bandwidth);
			qconfig_ptr->weight = (double) relative_bandwidth;

			/* Get burst size for the LLQ token-bucket rate limiter mechanism. */
			op_ima_obj_attr_get (profile_objid, "Burst Size", &burst_size_bytes);
			qconfig_ptr->burst_size_bytes = burst_size_bytes;

			/* Allocate memory for temporary storage of the priority label. */   	 
			temp_prio_label = (int *) op_prg_mem_alloc (sizeof (int)); 
			
			/* Set the priority label. */
			*temp_prio_label = 1;
			
			/* Obtain the priority  mapping. */
			(*llq_qm_attr_pptr)->priority_mapping = ip_qos_pq_priority_mapping_obtain (
				temp_prio_label, 1); 
			
			/* Free memory allocated for priority label.  */   	 
			op_prg_mem_free (temp_prio_label);
			
			/* Obtain classification from class name. */
			{
			classify_scheme = ip_qos_classify_scheme_mem_alloc();

			classify_scheme->classifier_criteria = 
				ip_qos_class_map_definition_get (profiles_dbase_ptr, 
					class_name_pptr [llq_index], qos_attr_objid);
								
			/* Register the queue index for this set of criteria.	*/
			classify_scheme->queue_id = 0;

			/* Insert this set of criteria with the queue id in a list.	*/
			/* This list contains all the information to enqueue a 		*/
			/* packet in a specific queue. If there is no match in this	*/
			/* list the packet will be put in the default queue.		*/
			op_prg_list_insert (&(*llq_qm_attr_pptr)->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
			}
			
			}
		else
			{
			/* Calculate the number of regular (non LLQ) */
			/* queues with valid configuration.          */
			num_regular_queues = num_entries - outstanding_entries;

			*llq_qm_attr_pptr = OPC_NIL;			
			}

		/* Create attributes structure if there is at least one regular queue. */
		if (num_regular_queues > 0)
			{
			qm_attr_ptr = ip_qos_attributes_create (IpT_WFQ_Pool, num_regular_queues, 
						hold_q_capacity, OPC_TRUE /*create_queue_config*/);
			
			
			/* Loop through the queues. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{
				/* Check whether all the regular queues  */
				/* have already been processed.          */
				if (queue_index == num_regular_queues)
					break;
				
				/* Do not consider invalid queues and LLQ. */
				if ((profile_objid_ptr [entry_count] == OPC_OBJID_INVALID) ||
					(entry_count == llq_index))
					continue;
								
				/* Set the first regular queue to be default queue. */
				if (default_queue_assigned == OPC_FALSE)
					{
					qm_attr_ptr->default_queue = queue_index;
					
					default_queue_assigned = OPC_TRUE;
					}
				
				qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [queue_index];	
				
				/* Attach a RED profile (if any) to the queue. */
				if (red_info_ptr != OPC_NIL)
					{
					ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, red_policy_pptr, 
						red_info_ptr->policy_list_ptr, class_name_pptr [entry_count]);
					}		
				
				/* Although, this queue is at a certain position in user configuration	*/
				/* it may have a different queue index internally, esp. in LLQ setup.	*/
				qconfig_ptr->q_label = entry_count;

				/* Cache the profile objid. */
				profile_objid = profile_objid_ptr [entry_count];
				
				/* Get and store all the attributes of the queue. */
			
				qconfig_ptr->byte_count_number = 0;	
				
				if (wfq_type == IpC_QoS_DWFQ_Class_Based)
					{
					/* Get the Configuration compound attribute objid. */
					op_ima_obj_attr_get (profile_objid, "Class Configuration", &configuration_objid);
					
					/* Consider only the information in the first queue. */
					first_row_objid = op_topo_child (configuration_objid, OPC_OBJTYPE_GENERIC, 0);
			
					/* Get the max queue size value. */
					op_ima_obj_attr_get (first_row_objid, "Queue Limit",
						&max_queue_size);
					qconfig_ptr->max_size = (double) max_queue_size;
			
					/* Get and set the queue weight. */
					op_ima_obj_attr_get (first_row_objid, "Relative Bandwidth", 
						&relative_bandwidth);
					qconfig_ptr->weight = (double) relative_bandwidth;
					
					qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
					}
				else if (wfq_type == IpC_QoS_WFQ_Class_Based)
					{
					/* Get the max queue size value. */
					op_ima_obj_attr_get (profile_objid, "Queue Limit",
						&max_queue_size);
					qconfig_ptr->max_size = (double) max_queue_size;
					
					/* Get the bandwidth type. */
					op_ima_obj_attr_get (profile_objid, "Bandwidth Type",
						&bandwidth_type);
					
					qconfig_ptr->bandwidth_type = bandwidth_type;
					
					/* Weights for Remaining Percentage and     */
					/* Absolute Bandwidth will be recalculated  */
					/* at a later stage once the total absolute */
					/* link bandwidth is known. */
					
					/* Get and set the queue weight. */
					op_ima_obj_attr_get (profile_objid, "Bandwidth Value", 
						&relative_bandwidth);
					qconfig_ptr->weight = (double) relative_bandwidth;
					}
				
				/* Obtain clasiification from class name */
				classify_scheme = ip_qos_classify_scheme_mem_alloc();

				classify_scheme->classifier_criteria = 
					ip_qos_class_map_definition_get (profiles_dbase_ptr, 
						class_name_pptr [entry_count], qos_attr_objid);
								
				/* Register the queue index for this set of criteria.	*/
				classify_scheme->queue_id = queue_index;

				/* Insert this set of criteria with the queue id in a list.	*/
				/* This list contains all the information to enqueue a 		*/
				/* packet in a specific queue. If there is no match in this	*/
				/* list the packet will be put in the default queue.		*/
				op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
												
				/* Increment the queue_index. */
				queue_index ++;
				}
			}
				
		/* Free the allocated memory for policy entries. */
		op_prg_mem_free (prof_name_pptr);
		op_prg_mem_free (class_name_pptr);
		op_prg_mem_free (profile_objid_ptr);
		}
	else
		{
	
		/* This profile is configured directly on the interface.   */
		
		/* Local CB-DWFQ can be specified on the interface, while   */
		/* local CB-WFQ profile can come only from within a policy. */
		
		/* Reset the profile objid. */
		ith_profile_objid = OPC_OBJID_INVALID;
		
		if (wfq_type == IpC_QoS_DWFQ_Class_Based)
			{
			/* Obtain the ith-row objid */
			ith_profile_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
				profile_name, wfq_profiles_objid, "Name");							
			}
	
		if (ith_profile_objid == OPC_OBJID_INVALID)
			{
			/* Search the global profiles database. */

			/* Copy the profile name into the local string. */
			strcpy (ith_profile_name, profile_name);
							
			/* Query the global database for the profile name. */
			qm_attr_ptr = (OmsT_Qm_Attributes *) 
				oms_data_def_entry_access ("WFQ Queuing Profiles", ith_profile_name);
					
			/* Query the global database for corresponding LLQ profile. */
			strcat (ith_profile_name, "_llq");
			*llq_qm_attr_pptr = (OmsT_Qm_Attributes *)
				oms_data_def_entry_access ("WFQ Queuing Profiles", ith_profile_name);
			
			if ((qm_attr_ptr == OPC_NIL) && (*llq_qm_attr_pptr == OPC_NIL))
				{
				/* Profile not found. */
				qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
						profile_name, (char *) "WFQ/DWFQ Profiles");
				}
			
			/* Add the global profile info into the local profiles database. */
			ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
				(void *) *llq_qm_attr_pptr, profiles_dbase_ptr, 
				IpC_QoS_Scheduling_Profile, IpC_WFQ_Queuing, red_info_ptr);
			
			FRET (qm_attr_ptr);
			}	
		
		/* Get the Aggregate Queue Limit attribute. */
		op_ima_obj_attr_get (ith_profile_objid, "Aggregate Queue Limit", &max_num_packets);
			
		if ((hold_q_capacity == (int) OmsC_Buffer_Parent_Limit) || 
			(max_num_packets < hold_q_capacity)) 
			{
			/* Use the specified packet number limit.*/
			hold_q_capacity = max_num_packets;
			}

		/* Get the Configuration compound attribute objid. */
		op_ima_obj_attr_get (ith_profile_objid, "Class Configuration", &configuration_objid);
		
		/* Get the number of queues. */
		num_queues = op_topo_child_count (configuration_objid, OPC_OBJTYPE_GENERIC);
		
		if (num_queues == 0)
			{
			/* No queues configured.*/
			qosnl_no_queues_configured (op_id_self(), profile_name);
			
			*llq_qm_attr_pptr = OPC_NIL;
			FRET (OPC_NIL);
			}
				
		/* Allocate memory for storing the profile details. */
		qm_attr_ptr = ip_qos_attributes_create (IpT_CQ_Pool, num_queues, 
			hold_q_capacity, OPC_TRUE /*create_queue_config*/);
				
		/* Set queue zero to be the default queue. */
		qm_attr_ptr->default_queue  = 0;

		/* No LLQ can be configured for CB-DWFQ. */
		*llq_qm_attr_pptr = OPC_NIL;
	
		/* Loop through the queues. */
		for (j = 0; j < num_queues; j++)
			{
			jth_queue_objid = op_topo_child (configuration_objid, OPC_OBJTYPE_GENERIC, j);
			
			qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [j];
			
			/* Attach a RED profile (if any) to the queue. */
			if (red_info_ptr != OPC_NIL)
				{
				ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, OPC_NIL, OPC_NIL, OPC_NIL);
				}		
			
			/* Set the queue label as configured in the attributes. */
			qconfig_ptr->q_label = j;
			
			/* Get all the attributes of the queuing information row */
			/* and store them in the data structure.				 */
			
			qconfig_ptr->byte_count_number = 0;							
			qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
			
			/* Get the max queue size value. */
			op_ima_obj_attr_get (jth_queue_objid, "Queue Limit",
				&max_queue_size);
			qconfig_ptr->max_size = (double) max_queue_size;
			
			/* Get and set the queue weight. */
			op_ima_obj_attr_get (jth_queue_objid, "Relative Bandwidth", 
				&relative_bandwidth);
			qconfig_ptr->weight = (double) relative_bandwidth;
							
			/* Allocate memory for all the criteria available for this queue.	*/
			classify_scheme = ip_qos_classify_scheme_mem_alloc();

			/* Parse match definition and store as classification criteria */
			classify_scheme->classifier_criteria = ip_qos_match_definition_get (
				ith_profile_objid, jth_queue_objid,
				"Match Property", OPC_NIL, "Match Value",
				profiles_dbase_ptr);
					
			/* Register the queue index for this set of criteria.	*/
			classify_scheme->queue_id = qconfig_ptr->q_label;

			/* Insert this set of criteria with the queue id in a list.	*/
			/* This list contains all the information to enqueue a 		*/
			/* packet in a specific queue. If there is no match in this	*/
			/* list the packet will be put in the default queue.		*/
			op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
			   
			}
		}
		
	/* Add the new profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
		(void *) *llq_qm_attr_pptr, profiles_dbase_ptr, 
		IpC_QoS_Scheduling_Profile, IpC_WFQ_Queuing, red_info_ptr);
	
    FRET (qm_attr_ptr);
	}


static OmsT_Qm_Attributes *
ip_qos_xxrr_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, OmsT_Qm_Attributes ** llq_qm_attr_pptr,
	IpT_QoS_Mechanism_Info * red_info_ptr, Objid qos_attr_objid)
	{
	void *               tmp_ptr;
	char *               profile_name;
	char **              prof_name_pptr;
	char **              class_name_pptr;
	int *                temp_prio_label;
	int *                priority_ptr;
	int                  priority;
	int                  num_profiles;
	int                  num_regular_queues = 0; 
	int                  num_llqs = 0;
	int                  num_entries;
	int                  i,entry_count;
	int                  max_queue_size;
	int                  bandwidth_value;
	int                  outstanding_entries;
	int                  reg_queue_index = 0;
	int                  llq_queue_index = 0;
	char                 ith_profile_name [256]; 
	char                 attribute_name [256];
	Objid                rr_profiles_objid;
	Objid                profile_objid;
	Objid                ith_profile_objid;
	Objid                que_config_objid;
	Objid                q_config_child_id;
	Objid *              profile_objid_ptr; 
	Boolean              is_llq = OPC_FALSE;
	Boolean              default_queue_assigned = OPC_FALSE;
	Boolean              red_from_policy = OPC_FALSE;
	Compcode             status;
	List *               policy_list_ptr;

	
	IpT_Pool_Type                        pool_type;
	IpT_Queuing_Scheme                   queuing_type;
	IpT_QoS_Scheme_Type                  rr_type; 
	IpT_QoS_Bandwidth_Type               bandwidth_type;
	IpT_QoS_Queue_Limit_Type             queue_limit_type;
	OmsT_Qm_Attributes *                 qm_attr_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params *           red_params_ptr = OPC_NIL;
	OmsT_Qm_RED_Queue_Params **          red_policy_pptr = OPC_NIL;
	IpT_QoS_Policy_Entry *               policy_entry_ptr;
	OmsT_Qm_IP_Queue_Configuration *     qconfig_ptr = OPC_NIL;
	OmsT_Qm_IP_Classification_Criteria * classify_scheme;
	IpT_QoS_Profile_Entry * profile_entry_ptr;
	
 	/* The function builds and returns a WFQ Queuing profile */
    FIN (ip_qos_xxrr_profile_get (profiles_dbase_ptr, hold_q_capacity,...));
  	
    /* Cache the profile name. */	
	profile_name = qos_mechanism_ptr->profile_name;
	
	/* Cache the xxRR type. Can be MDRR, DWRR or MWRR. */
	rr_type = qos_mechanism_ptr->type;
		
	/* Set the queuing type and the pool type. */
	if (rr_type == IpC_QoS_DWRR)
		{
		queuing_type = IpC_DWRR_Queuing;
		pool_type    = IpT_DWRR_Pool;  
		strcpy (attribute_name, "DWRR Profiles");
		}
	else if (rr_type == IpC_QoS_MDRR) 
		{
		queuing_type = IpC_MDRR_Queuing;
		pool_type    = IpT_MDRR_Pool;
		strcpy (attribute_name, "MDRR Profiles");
		}
	else
		{
		queuing_type = IpC_MWRR_Queuing;
		pool_type    = IpT_MWRR_Pool;
		strcpy (attribute_name, "MWRR Profiles");
		}
	
	/* Check whether the xxRR profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, queuing_type, red_info_ptr);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */
		/* Make a copy of the profile .            */
		
		qm_attr_ptr = ip_qos_profile_q_configs_copy ((OmsT_Qm_Attributes *)
		   	profile_entry_ptr->profile_ptr);
		
		*llq_qm_attr_pptr = ip_qos_profile_q_configs_copy ((OmsT_Qm_Attributes *)
		   	profile_entry_ptr->llq_profile_ptr);
			
		FRET (qm_attr_ptr);
		}
	
	/* The profile is not in the database. Create */
	/* a new profile and add to the database.     */
	
	/* Process RED infromation if any. */
	if (red_info_ptr != OPC_NIL)
		{
		tmp_ptr = ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, red_info_ptr, 
			&red_from_policy);		
		
		if (red_from_policy)
			{
			/* RED is specified from within a policy.      */
			red_policy_pptr = (OmsT_Qm_RED_Queue_Params **) tmp_ptr;
			
			/* Store the first RED profile from that policy. */
			red_params_ptr = red_policy_pptr [0];			
			}
		else
			{
			red_params_ptr = (OmsT_Qm_RED_Queue_Params *) tmp_ptr;
			}
		}

			
	/* Proces the xxRR profile information. */	
			
	/* Get the corresponding DWRR and MDRR Queuing Profiles attribute objid. */
	/* MWRR profiles can be specified only on the global IP QoS utility.     */
	if ((rr_type != IpC_QoS_MWRR) && (profiles_dbase_ptr->attr_objid_ptr [rr_type] == OPC_OBJID_INVALID))
		{
		if (rr_type == IpC_QoS_MDRR)
			{
			status = op_ima_obj_attr_get (qos_attr_objid, "MDRR Profiles" , &rr_profiles_objid);
			if (status == OPC_COMPCODE_FAILURE)
				ip_qos_error ("Unable to get MDRR Profiles attribute.", OPC_NIL);
			}
		else if (rr_type == IpC_QoS_DWRR)
			{
			status = op_ima_obj_attr_get (qos_attr_objid, "DWRR Profiles" , &rr_profiles_objid);
			if (status == OPC_COMPCODE_FAILURE)
				ip_qos_error ("Unable to get DWRR Profiles attribute.", OPC_NIL);
			}
				
		profiles_dbase_ptr->attr_objid_ptr [rr_type] = rr_profiles_objid;
		}
	else
		{
		rr_profiles_objid = profiles_dbase_ptr->attr_objid_ptr [rr_type];
		}
	
	
	/* Global xxRR profiles can be configured only directly on the interface  */
    /* while local xxRR profiles can be specified only from within a policy.  */
	
		
	if (strstr (profile_name, "from_policy:") != OPC_NIL)
		{
		/* This profile is part of a traffic policy. */
		/* It can be either a local MDRR or DWRR.    */ 
		
		/* Cache the list of policy entries. */ 
		policy_list_ptr = qos_mechanism_ptr->policy_list_ptr;
		
		num_entries = op_prg_list_size (policy_list_ptr);
		
		/* Allocate memory for temporary storage of policy entries. */
		prof_name_pptr  = (char **) op_prg_mem_alloc (num_entries * sizeof (char *));
		class_name_pptr = (char **) op_prg_mem_alloc (num_entries * sizeof (char *));
		profile_objid_ptr = (Objid *) op_prg_mem_alloc (num_entries * sizeof (Objid));		
		priority_ptr = (int *) op_prg_mem_alloc (num_entries * sizeof (int));
		
		/* Loop through the policy entries. */
		for (entry_count = 0; entry_count < num_entries; entry_count++)
			{
			policy_entry_ptr = (IpT_QoS_Policy_Entry *) op_prg_list_access (policy_list_ptr, entry_count);
			
			/* Store the profile and class names. */
			prof_name_pptr  [entry_count] = policy_entry_ptr->profile_name;
			class_name_pptr [entry_count] = policy_entry_ptr->class_name;
			
			/* Initialize the objid's and priorities. */
			profile_objid_ptr [entry_count] = OPC_OBJID_INVALID;
			priority_ptr      [entry_count] = 0;
			}
		
		/* Get the number of configured profiles from the compound attribute. */
		num_profiles = op_topo_child_count (rr_profiles_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through the configured profiles to find the profile names from the policy. */
		for (i = 0; i < num_profiles; i++)
			{
			ith_profile_objid = op_topo_child (rr_profiles_objid, OPC_OBJTYPE_GENERIC, i);
			
			op_ima_obj_attr_get (ith_profile_objid, "Name", ith_profile_name);
				
			/* Reset the found entries counter. */
			outstanding_entries = num_entries;
				
			/* Loop through the policy entries. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{			
				if (strcmp (prof_name_pptr [entry_count], ith_profile_name) == 0)
					{
					profile_objid_ptr [entry_count] = ith_profile_objid;
										
					/* Check whether this queue is a LLQ. */
															
					if (rr_type == IpC_QoS_MDRR)
						{
						/* There can be only one LLQ in MDRR  */
						
						if (num_llqs == 0)
							{
							op_ima_obj_attr_get (ith_profile_objid, "Priority", &is_llq);
						
							if (is_llq)
								{
							    /* Set the priority. */
								priority_ptr [entry_count] = 1;
								num_llqs++;
								}
							}						
						}
					else
						{
						/* There can be multiple LLQs in DWRR  */
						op_ima_obj_attr_get (ith_profile_objid, "Priority", &priority);
						
						/* Set the priority. */
						priority_ptr [entry_count] = priority;
						
						if (priority > 0)
							num_llqs++;
						}					
					}
				
				if (profile_objid_ptr [entry_count] != OPC_OBJID_INVALID)
						outstanding_entries--;
				}
			
			if (outstanding_entries == 0)
				break;
			}
		
		if (outstanding_entries > 0)
			{
			/* Some profiles could not be found. */
			/* Write a log message. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{
				if (profile_objid_ptr [entry_count] == OPC_OBJID_INVALID)
					qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
						prof_name_pptr  [entry_count], attribute_name);
				}
			}

		/* Calculate the number of regular (non LLQ) */
		/* queues with valid configuration.          */
		num_regular_queues = num_entries - outstanding_entries - num_llqs;	
		
		if (num_llqs > 0)
			{	
			/* Allocate memory for the LLQ attributes. */
			*llq_qm_attr_pptr = ip_qos_attributes_create (IpT_LLQ_Pool, num_llqs, 
						hold_q_capacity, OPC_TRUE /*create_queue_config*/);
					
			/* Allocate memory for temporary storage of priority labels.  */   	 
			temp_prio_label = (int *) op_prg_mem_alloc (num_llqs * sizeof (int)); 
			
			/* Set the defualt queue to be LLQ if there are no other queues. */
			if (num_regular_queues == 0)
				{
				(*llq_qm_attr_pptr)->default_queue = 0;
				default_queue_assigned = OPC_TRUE;
				}
			}
		else
			{
			*llq_qm_attr_pptr = OPC_NIL;			
			}
						
		if (num_regular_queues > 0)
			{
			qm_attr_ptr = ip_qos_attributes_create (pool_type, num_regular_queues, 
						hold_q_capacity, OPC_TRUE /*create_queue_config*/);
			}
          
	   
		/* Create attributes structure if there is at least one queue. */
		if ((num_regular_queues + num_llqs) > 0)
			{
			/* Loop through the queues. */
			for (entry_count = 0; entry_count < num_entries; entry_count++)
				{
				/* Check whether all the regular queues  */
				/* have already been processed.          */
				if ((reg_queue_index == num_regular_queues) && (llq_queue_index == num_llqs))
					break;
				
				/* Do not consider invalid queues .*/
				if (profile_objid_ptr [entry_count] == OPC_OBJID_INVALID)
					continue;
				
				/* Cache the profile objid. */
				profile_objid = profile_objid_ptr [entry_count];
				
				if (priority_ptr [entry_count] > 0)
					{
					/* This is an LLQ. */
					is_llq = OPC_TRUE;
					
					qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) 
						(*llq_qm_attr_pptr)->queue_configuration [llq_queue_index];	
					
					temp_prio_label [llq_queue_index] = priority_ptr [entry_count];
					
					/* Use the "Default" LLQ Rate Limit burst size. */
					/* Unlike in WFQ, there is no attribute for     */
					/* specifying the burst size for XXRR profiles. */
					qconfig_ptr->burst_size_bytes = -1;
					}
				else
					{
					/* This is a regular queue. */
					is_llq = OPC_FALSE;
					
					qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) 
						qm_attr_ptr->queue_configuration [reg_queue_index];
					
					} 
					
				/* Get the bandwidth type. */
				op_ima_obj_attr_get (profile_objid, "Bandwidth Type",
					&bandwidth_type);
					
				qconfig_ptr->bandwidth_type = bandwidth_type;
					
				/* Weights for Remaining Percentage and      */
				/* Absolute Bandwidth will be recalculated   */
				/* and converted into byte counts at a later */
				/* stage once the interface MTU and total    */
				/* absolute link bandwidth are known.        */
				/*                                           */
				/* In case of LLQ the weight will represent  */
				/* the LLQ rate limit.                       */				
					
				/* Get and set the queue weight. */
				op_ima_obj_attr_get (profile_objid, "Bandwidth Value", 
					&bandwidth_value);
				qconfig_ptr->weight = (double) bandwidth_value;
				
				/* Set the first regular queue to be default queue. */
				if ((default_queue_assigned == OPC_FALSE) && (!is_llq))
					{
					qm_attr_ptr->default_queue = reg_queue_index;
					
					default_queue_assigned = OPC_TRUE;
					}
								
				
				/* Although, this queue is at a certain position in user configuration	*/
				/* it may have a different queue index internally, esp. in LLQ setup.	*/
				qconfig_ptr->q_label = entry_count;
				
				/* Attach a RED profile (if any) to the queue. */
				if (red_info_ptr != OPC_NIL)
					{
					ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, red_policy_pptr, 
						red_info_ptr->policy_list_ptr, class_name_pptr [entry_count]);
					}		
				
				/* Get and store all the attributes of the queue. */
				
				qconfig_ptr->byte_count_number = 0;	
								
				if (rr_type == IpC_QoS_MDRR)
					{
					/* Get the max queue size value. */
					op_ima_obj_attr_get (profile_objid, "Queue Limit",
						&max_queue_size);
					qconfig_ptr->max_size = (double) max_queue_size;
					}
				else if (rr_type == IpC_QoS_DWRR)
					{
					/* Get the Queue Configurateion attribute id. */
					op_ima_obj_attr_get (profile_objid, "Queue Configuration",
						&que_config_objid);
					
					q_config_child_id = op_topo_child (que_config_objid, OPC_OBJTYPE_GENERIC, 0);
					
					/* Get the Queue Limit Type. */
					op_ima_obj_attr_get (q_config_child_id, "Queue Limit Type",
						&queue_limit_type);
					
					if (queue_limit_type == IpC_QoS_Absolute_Limit)
						{						
						/* Get the Queue Limit Value. */
						op_ima_obj_attr_get (q_config_child_id, "Queue Limit Value",
							&max_queue_size);
						
						qconfig_ptr->max_size = (double) max_queue_size;
						
						/* Sanity check. */
						if (qconfig_ptr->max_size <= 1.0)
							qconfig_ptr->max_size = 500.0;
						
						}
					else
						{
						/* Relative Limit, Temporal Delay and Temporal Value are  */
						/* not supported at this time. Use the default limit.     */
						qconfig_ptr->max_size = 500.0;
						}
					}
				
				/*  Obtain clasiification from class name */
				classify_scheme = ip_qos_classify_scheme_mem_alloc();
				classify_scheme->classifier_criteria = 
					ip_qos_class_map_definition_get (profiles_dbase_ptr, 
						class_name_pptr [entry_count], qos_attr_objid);
								
				/* Register the queue index for this set of criteria.	    */
				/* Increment the appropriate queue_index.                   */
				/* Insert this set of criteria with the queue id in a list.	*/
				/* This list contains all the information to enqueue a 		*/
				/* packet in a specific queue. If there is no match in this	*/
				/* list the packet will be put in the default queue.		*/
				if (is_llq)
					{
					classify_scheme->queue_id = llq_queue_index;
					llq_queue_index ++;
					op_prg_list_insert (&(*llq_qm_attr_pptr)->classification_list, 
						classify_scheme, OPC_LISTPOS_TAIL);
					}
				else
					{
					classify_scheme->queue_id = reg_queue_index;
					reg_queue_index ++;
					op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, 
						OPC_LISTPOS_TAIL);
					}					
				}
			}
		
		if (num_llqs > 0)
			{
			/* Obtain the priority to queue_index mapping. */
			(*llq_qm_attr_pptr)->priority_mapping = ip_qos_pq_priority_mapping_obtain (
				temp_prio_label, num_llqs); 

			op_prg_mem_free (temp_prio_label);
			}

		
		/* Free the allocated memory for policy entries. */
		op_prg_mem_free (prof_name_pptr);
		op_prg_mem_free (class_name_pptr);
		op_prg_mem_free (profile_objid_ptr);
		op_prg_mem_free (priority_ptr);
		
		}
	else
		{
		/* This profile is configured directly on the interface.  */
		/* Therefore it must be a global profile.                 */       
		
		/* Search the global profiles database. */
			
		/* Copy the profile name into the local string. */
		strcpy (ith_profile_name, profile_name);
							
		/* Query the global database for the profile name. */
		qm_attr_ptr = (OmsT_Qm_Attributes *) 
			oms_data_def_entry_access ("MWRR Queuing Profiles", ith_profile_name);
					
		/* Query the global database for corresponding LLQ profile. */
		strcat (ith_profile_name, "_llq");
		*llq_qm_attr_pptr = (OmsT_Qm_Attributes *)
			oms_data_def_entry_access ("MWRR Queuing Profiles", ith_profile_name);

		if ((qm_attr_ptr == OPC_NIL) && (*llq_qm_attr_pptr == OPC_NIL))
			{
			/* Profile not found. */
			qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
				profile_name, attribute_name);
			}
		}	
	
	/* Add the new profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
		(void *) *llq_qm_attr_pptr, profiles_dbase_ptr, 
		IpC_QoS_Scheduling_Profile, queuing_type, red_info_ptr);
	
    FRET (qm_attr_ptr);
	} 


static OmsT_Qm_Attributes *
ip_qos_pq_profile_get (IpT_QoS_Profiles_Dbase * profiles_dbase_ptr, int hold_q_capacity,
	IpT_QoS_Mechanism_Info * qos_mechanism_ptr, IpT_QoS_Mechanism_Info * red_info_ptr, 
	Objid qos_attr_objid)
    {
	char *               profile_name; 
	void *               tmp_ptr;
	int                  num_queues;
	int                  num_class_criteria;
	int                  default_queue_id;
	int                  j,k;
	int                  max_queue_size;
	int *                temp_prio_label = OPC_NIL;
	char                 tmp_profile_name [256]; 
	Objid                pq_profiles_objid;	
	Objid                profile_objid;
	Objid                jth_queue_objid;
	Objid                kth_criterion_objid;
	Objid                configuration_objid;
	Objid                match_info_objid;
	Boolean              red_from_policy = OPC_FALSE;
	Compcode             status;
	
	OmsT_Qm_Attributes *                 qm_attr_ptr = OPC_NIL;
	IpT_QoS_Profile_Entry *              profile_entry_ptr;
	OmsT_Qm_RED_Queue_Params *           red_params_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration *     qconfig_ptr = OPC_NIL;
	OmsT_Qm_IP_Classification_Criteria * classify_scheme;
	
 	/* The function builds and returns a Priority Queuing profile */
    FIN (ip_qos_pq_profile_get (profiles_dbase_ptr, hold_q_capacity,...)); 
  
    /* Cache the profile name. */	
	profile_name = qos_mechanism_ptr->profile_name;
	
	/* Check whether the profile already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (profile_name, 
		profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_Priority_Queuing, red_info_ptr);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Profile found in the profiles database. */
		
		qm_attr_ptr = (OmsT_Qm_Attributes *) profile_entry_ptr->profile_ptr;
		
		FRET (qm_attr_ptr);
		}
	
	/* The profile is not in the database. Create */
	/* a new profile and add to the database.     */
	
	/* Process RED infromation if any. */
	if (red_info_ptr != OPC_NIL)
		{
		tmp_ptr = ip_qos_red_profile_get (qos_attr_objid, profiles_dbase_ptr, red_info_ptr, 
			&red_from_policy);		
		
		if (red_from_policy)
			{
			/* RED is specified from within a policy.      */
			/* Use the first RED profile from that policy. */
			red_params_ptr = ((OmsT_Qm_RED_Queue_Params **) tmp_ptr) [0];
			}
		else
			{
			red_params_ptr = (OmsT_Qm_RED_Queue_Params *) tmp_ptr;
			}
		}
	
	/* Proces the PQ profile. */	
	
    /* Priority queuing can be specified only directly */
	/* on the interface. It cannot come from a policy. */
	
	/* This profile is configured directly on the interface. */
	/* Parse in the profile details from the attributes.     */
		
	/* Get the Priority Queuing Profiles attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Priority_Queuing] == OPC_OBJID_INVALID)
		{
		status = op_ima_obj_attr_get (qos_attr_objid, "Priority Queue Profiles" , &pq_profiles_objid);
		if (status == OPC_COMPCODE_FAILURE)
			ip_qos_error ("Unable to get Priority Queuing Profiles attribute.", OPC_NIL);
			
		profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Priority_Queuing] = pq_profiles_objid;
		}
	else
		{
		pq_profiles_objid = profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Priority_Queuing];
		}

	/* Obtain the profile objid */
	profile_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
		profile_name, pq_profiles_objid, "List Number");
	
	if (profile_objid == OPC_OBJID_INVALID)
		{
		/* Search the global profiles database. */
			
		/* Copy the profile name into the local string. */
		strcpy (tmp_profile_name, profile_name);
							
		/* Query the global database for the profile name. */
		qm_attr_ptr = (OmsT_Qm_Attributes *) 
			oms_data_def_entry_access ("Priority Queuing Profiles", tmp_profile_name);
					
		if (qm_attr_ptr == OPC_NIL)
			{
			/* Profile not found. */
			qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
				profile_name, (char*) "Priority Queuing");
			}
		
		/* Add the global profile info into the local profiles database. */
		ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
			OPC_NIL, profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_Priority_Queuing, 
			red_info_ptr);
		
		FRET (qm_attr_ptr);
		}	
				
	/* Get the Default Queue index. */
	op_ima_obj_attr_get (profile_objid, "Default Queue" , &default_queue_id);
		
	/* Get the Configuration compound attribute objid. */
	op_ima_obj_attr_get (profile_objid, "Configuration" , &configuration_objid);
		
	/* Get the number of queues. */
	num_queues = op_topo_child_count (configuration_objid, OPC_OBJTYPE_GENERIC);
		
	if (num_queues == 0)
		{
		/* No queues configured.*/
		qosnl_no_queues_configured (op_id_self(), profile_name);
		FRET (OPC_NIL);
		}
		
	/* Allocate memory for storing the profile details. */
	qm_attr_ptr = ip_qos_attributes_create (IpT_PQ_Pool, num_queues, 
		hold_q_capacity, OPC_TRUE /*create_queue_config*/);
		
	qm_attr_ptr->default_queue = 0;
	
	/* Allocate memory for temporary storage of priority labels.  */   	 
	temp_prio_label = (int *) op_prg_mem_alloc (num_queues * sizeof (int));
	
	/* Loop through the queues. */
	for (j = 0; j < num_queues; j++)
		{
		jth_queue_objid = op_topo_child (configuration_objid, OPC_OBJTYPE_GENERIC, j);
			
		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration [j];

		/* Attach a RED profile (if any) to the queue. */
		if (red_info_ptr != OPC_NIL)
			{
			ip_qos_red_profile_attach (qconfig_ptr, red_params_ptr, OPC_NIL, OPC_NIL, OPC_NIL);
			}
		
		/* Set the internal queue index. */
		qconfig_ptr->q_label = j;
			
		/* Get all the attributes of the queuing information row */
		/* and store them in the data structure.				 */
		qconfig_ptr->weight = 0.0;
		qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
		
		/* Get the priority for this queue. */
		op_ima_obj_attr_get (jth_queue_objid, "Queue Priority", 
			&temp_prio_label[j]);

		if (temp_prio_label [j] == default_queue_id)
			{
			/* This is the default queue. */
			qm_attr_ptr->default_queue  = j;
			}
			
		/* Get the max queue size value. */
		op_ima_obj_attr_get (jth_queue_objid, "Queue Limit",
			&max_queue_size);
		qconfig_ptr->max_size = (double) max_queue_size;
			
		/* Obtain the classification info attribute id. */
		op_ima_obj_attr_get (jth_queue_objid, "Match Info", 
			&match_info_objid);
		
		/* Get the number of classification criteria. */
		num_class_criteria = op_topo_child_count (match_info_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through all the criteria. */ 
		for (k = 0; k < num_class_criteria; k++)
			{
			OmsT_Qm_Class_Map	class_map;
			
			/* Initialize the class name. */
			class_map.class_name = OPC_NIL;
			
			/* Allocate memory for all the criteria available for this queue.	*/
			classify_scheme = ip_qos_classify_scheme_mem_alloc();
			
			kth_criterion_objid = op_topo_child (match_info_objid, OPC_OBJTYPE_GENERIC, k);
			
			class_map.num_of_match_props = 2;
			class_map.property_definition_tbl = (OmsT_Qm_Property_Definition*)
				op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition) * 2);
			class_map.match_type = OmsC_Qm_Match_All;
			
			class_map.property_definition_tbl [0] = ip_qos_property_definition_get (
				kth_criterion_objid, kth_criterion_objid, "Match Property", OPC_NIL, 
				"Match Value", profiles_dbase_ptr);

			class_map.property_definition_tbl [1] = ip_qos_property_definition_get (
				kth_criterion_objid, kth_criterion_objid, "Packet Property", OPC_NIL, 
				"Value", profiles_dbase_ptr);
			
			classify_scheme->classifier_criteria.classifier_type = OmsC_Qm_Classifier_Class_Map;
			classify_scheme->classifier_criteria.classifier_definition.class_map = class_map;
			
			/* Register the queue index for this set of criteria.	*/
			classify_scheme->queue_id = qconfig_ptr->q_label;

			/* Insert this set of criteria with the queue id in a list.	*/
			/* This list contains all the information to enqueue a 		*/
			/* packet in a specific queue. If there is no match in this	*/
			/* list the packet will be put in the default queue.		*/
			op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
			}
		}
    		
	/* Obtain the priority to queue_index mapping. */
	qm_attr_ptr->priority_mapping = ip_qos_pq_priority_mapping_obtain (temp_prio_label, num_queues); 
			
	/* Free memory allocated for temporary storage of priority labels.  */   	 
	op_prg_mem_free (temp_prio_label);
	
	/* Add the new profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (profile_name, (void *) qm_attr_ptr, 
		OPC_NIL, profiles_dbase_ptr, IpC_QoS_Scheduling_Profile, IpC_Priority_Queuing, 
		red_info_ptr);
	
    FRET (qm_attr_ptr);
	}

static Objid
ip_qos_profile_objid_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	char* profile_name, Objid qos_scheme_objid, const char* profile_objid_attr_name)
	{
	void*	dummy_ptr;
	Objid	result_profile_objid = OPC_OBJID_INVALID, *profile_objid_p, ith_profile_objid;
	char	search_profile_name [550], confgd_profile_name [512];
	int		num_profiles, i;
	
	PrgT_String_Hash_Table* htable_ptr = OPC_NIL;

	FIN (ip_qos_profile_objid_get (profiles_dbase_ptr, profile_name, qos_scheme_type));

	/* This hash-table is repository of all profile-names with their objids,*/
	/* for all QoS scheme types (policing, RED, queuing scheme etc..)		*/
	htable_ptr = profiles_dbase_ptr->profile_name_to_objid_htable_ptr;
	
	if (htable_ptr == OPC_NIL)
		{
		htable_ptr = prg_string_hash_table_create (30, 30);
		}
	
	/* The profile-names are stored with their compound-objid to categorize	*/
	/* them based on the scheme type.  										*/		
	sprintf (search_profile_name, "%d_%s", qos_scheme_objid, profile_name);
	profile_objid_p = (Objid*) prg_string_hash_table_item_get (htable_ptr, search_profile_name);
	
	/* All Profile-names of a particular scheme type are stored in	*/
	/* hash-table when first search attempt under a certain scheme 	*/
	/* fails.														*/
	if (profile_objid_p == OPC_NIL)
		{
		/* It is imperative for the qos_scheme_objid be the	*/
		/* compound-objid which lists all profile-names.	*/
		num_profiles = op_topo_child_count (qos_scheme_objid, OPC_OBJTYPE_GENERIC);		
		
		for (i = 0; i < num_profiles; i++)
			{
			ith_profile_objid = op_topo_child (qos_scheme_objid, OPC_OBJTYPE_GENERIC, i);
			
			op_ima_obj_attr_get (ith_profile_objid, profile_objid_attr_name, &confgd_profile_name);
			
			sprintf (search_profile_name, "%d_%s", qos_scheme_objid, confgd_profile_name);			
			
			if (strcmp (profile_name, confgd_profile_name) == 0)
				{
				result_profile_objid = ith_profile_objid;
				}
			
			profile_objid_p = (Objid*) op_prg_mem_alloc (sizeof (Objid));
			*profile_objid_p = ith_profile_objid;
			prg_string_hash_table_item_insert (htable_ptr, 
				search_profile_name, profile_objid_p, &dummy_ptr);
			}
		}
	else
		{
		result_profile_objid = *profile_objid_p;
		}

	FRET (result_profile_objid);
	}

static Boolean
ip_qos_criteria_match (OmsT_Qm_Property_Definition match_def, const IpT_Pkt_Info* pkt_info_ptr)
	{
	Boolean			         match_found = OPC_FALSE;
	IpT_Rte_Module_Data* 	 iprmd_ptr = OPC_NIL;
	
	FIN (ip_qos_criteria_match ());	
	
	switch (match_def.property)
		{
		case OmsC_Qm_Type_of_Service:
		case OmsC_Qm_Dscp:
		    match_found = ip_qos_tos_match ((short) pkt_info_ptr->tos, match_def);
			break;			
		case OmsC_Qm_Ip_Precedence:
		    match_found = ip_qos_precedence_match ((short) pkt_info_ptr->tos, match_def);
			break;
		case OmsC_Qm_Incoming_Interface:
			if ((pkt_info_ptr->incoming_iface == match_def.value.incoming_intf) ||
				( match_def.value.incoming_intf == OMSC_UNASSIGNED)) 
				match_found = OPC_TRUE;
			break;
		case OmsC_Qm_Ip_Packet:
			if (1 == match_def.value.allow_all_ip_pkts)
				match_found = OPC_TRUE;
			break;
		case OmsC_Qm_Packet_Size:
			if (match_def.match_operator == OmsC_Qm_Equals) 
				{
				if (pkt_info_ptr->packet_size == match_def.value.packet_size)
					match_found = OPC_TRUE;
				}
			else if (match_def.match_operator == OmsC_Qm_Gt) 
				{
				if (pkt_info_ptr->packet_size > match_def.value.packet_size)				
					match_found = OPC_TRUE;
				}
			else if (match_def.match_operator == OmsC_Qm_Lt) 
				{
				if (pkt_info_ptr->packet_size < match_def.value.packet_size)				
					match_found = OPC_TRUE;
				}
			break;
		case OmsC_Qm_Ip_Acl:
		    iprmd_ptr = (IpT_Rte_Module_Data*) op_pro_modmem_access ();
			match_found = Inet_Acl_Apply_Packet (iprmd_ptr, 
				(IpT_Acl_List*) match_def.value.ip_acl_lptr, pkt_info_ptr->pkptr, 
				OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL);
			break;
		case OmsC_Qm_Route_Map:
		    iprmd_ptr = (IpT_Rte_Module_Data*) op_pro_modmem_access ();
			match_found = Ip_Rte_Map_Packet_Apply (iprmd_ptr, match_def.value.route_map_name, 
				pkt_info_ptr->pkptr, (IpT_Rte_Map_Packet_Match_Proc) ip_rte_support_packet_match,
				(IpT_Rte_Map_Packet_Alter_Proc) OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, 
				OPC_NIL);			
			break;	
		case OmsC_Qm_Tcp_Port:
			if (pkt_info_ptr->protocol == IpC_Protocol_Tcp)
				match_found = ip_qos_port_number_match (pkt_info_ptr, match_def.value.port_number);
			break;
		case OmsC_Qm_Udp_Port:
			if (pkt_info_ptr->protocol == IpC_Protocol_Udp)
				match_found = ip_qos_port_number_match (pkt_info_ptr, match_def.value.port_number);
			break;		
		case OmsC_Qm_Any_Protocol_Port:
			match_found = ip_qos_port_number_match (pkt_info_ptr, match_def.value.port_number);
			break;
        case OmsC_Qm_Forwarding_Class:
			if (pkt_info_ptr->queue_number == match_def.value.queue_number)
				match_found = OPC_TRUE;
			break;
		case OmsC_Qm_Protocol:
			if (match_def.value.protocol == OMSC_UNASSIGNED) /* wildcard to match against any protocol */
				match_found = OPC_TRUE;
			else if (match_def.match_operator == OmsC_Qm_Equals)
				{
				if (pkt_info_ptr->protocol == match_def.value.protocol)
					match_found = OPC_TRUE;
				}
			else if (match_def.match_operator == OmsC_Qm_Not_Equals)
				{
				if (pkt_info_ptr->protocol != match_def.value.protocol)
					match_found = OPC_TRUE;
				}
			else if (match_def.match_operator == OmsC_Qm_Gt)	
				{
				if (pkt_info_ptr->protocol > match_def.value.protocol)
					match_found = OPC_TRUE;
				}
			else if (match_def.match_operator == OmsC_Qm_Lt)	
				{
				if (pkt_info_ptr->protocol < match_def.value.protocol)
					match_found = OPC_TRUE;
				}
			break;
		case OmsC_Qm_No_Change:
			match_found = OPC_TRUE;
			break;
		default:
			break;
		}
	
	FRET (match_found);
	}

static Boolean
ip_qos_criteria_match_compatibility (OmsT_Qm_Global_Config_Classifier class_def, const IpT_Pkt_Info* pkt_info_ptr)
	{
	Boolean class_match = OPC_FALSE;
	
	FIN (ip_qos_criteria_match_compatibility (<args>));
	
	if ((((pkt_info_ptr->tos != class_def.tos) &&
		(class_def.tos != OMSC_UNASSIGNED))
	|| ((pkt_info_ptr->protocol != class_def.protocol) &&
		(class_def.protocol != OMSC_UNASSIGNED))
	|| (inet_address_range_valid (class_def.src_ip_range) &&
		!(inet_address_range_check (pkt_info_ptr->source_address, &(class_def.src_ip_range))))
	|| (inet_address_range_valid (class_def.dst_ip_range) &&		
		!(inet_address_range_check (pkt_info_ptr->dest_address, &(class_def.dst_ip_range))))
	|| ((pkt_info_ptr->source_port != class_def.source_port) &&
		(class_def.source_port != OMSC_UNASSIGNED))
	|| ((pkt_info_ptr->dest_port != class_def.dest_port) &&
		(class_def.dest_port != OMSC_UNASSIGNED))
    || (OPC_FALSE == ip_qos_global_iface_index_match 
		(pkt_info_ptr->incoming_iface, class_def.incoming_iface)))	
	|| ((class_def.tos == OMSC_UNASSIGNED) &&
		(class_def.protocol == OMSC_UNASSIGNED) &&
		(! inet_address_range_valid (class_def.dst_ip_range)) &&
		(! inet_address_range_valid (class_def.src_ip_range)) &&
		(class_def.source_port == OMSC_UNASSIGNED) &&
		(class_def.dest_port == OMSC_UNASSIGNED)	&&
		(class_def.incoming_iface == OMSC_UNASSIGNED)))	 
		{
		
		class_match = OPC_FALSE;
		
		if (!ip_frag_dropped_msg_print)	
			{
			/* Print a notification message to warn that a packet can not	*/
			/* be put into the right queue according to the tcp/udp port	*/
			/* because the packet is a fragment.							*/
			if ((pkt_info_ptr->pk_fragment)	&& 
				((class_def.source_port != OMSC_UNASSIGNED) || 
				 (class_def.dest_port != OMSC_UNASSIGNED)))
				{	
				wfqnl_protwarn_missing_port (op_pk_id (pkt_info_ptr->pkptr), 
					op_pk_tree_id (pkt_info_ptr->pkptr));
				
				ip_frag_dropped_msg_print = OPC_TRUE;
				}
			}
		}
	else
		{
		/* A queue matches the criteria.	*/
		class_match = OPC_TRUE;
		}
	
	FRET (class_match);
	}


static Boolean
ip_qos_port_number_match (const IpT_Pkt_Info* pkt_info_ptr, short ref_port_number)
	{
	static Boolean fragmented_pk_warning = OPC_FALSE;
	Boolean	match_found = OPC_FALSE;
	
	FIN (ip_qos_port_number_match (<args>));
	
	if ((!fragmented_pk_warning) &&	(pkt_info_ptr->pk_fragment))
		{
		/* Write a warning about the unability for CAR to handle	*/
		/* fragmented packet.										*/
		carnl_protwarn_pk_fragmented (op_pk_id (pkt_info_ptr->pkptr), op_pk_tree_id (pkt_info_ptr->pkptr));

		/* The warning will appear only once.	*/	
		fragmented_pk_warning = OPC_TRUE;
		}
	else if ((pkt_info_ptr->source_port == ref_port_number) ||
			(pkt_info_ptr->dest_port == ref_port_number) ||  
			(ref_port_number == OMSC_UNASSIGNED))
			{
			match_found = OPC_TRUE;
			}
	
	FRET (match_found);
	}

static Boolean
ip_qos_class_name_match (OmsT_Qm_Class_Map class_map, const IpT_Pkt_Info* pkt_info)
	{
	Boolean	match_found = OPC_FALSE;
	
	FIN (ip_qos_class_name_match (<args>));
	
	if ((pkt_info->class_name != OPC_NIL) && (class_map.class_name != OPC_NIL))
		{
		if (pkt_info->class_name == class_map.class_name) 
		match_found = OPC_TRUE;
		}
	
	FRET (match_found);
	}

static 	OmsT_Qm_Classifier_Criteria
ip_qos_match_definition_get (Objid property_objid, Objid value_objid,
	const char* property_attr_name, const char* property_operator_attr_name,
	const char* property_value_attr_name, IpT_QoS_Profiles_Dbase* profiles_dbase_ptr) 
	{
	OmsT_Qm_Classifier_Criteria 	classifier_criteria;
	OmsT_Qm_Property_Definition		prop_def = IP_QOS_DEFAULT_PROPERTY;
	
	FIN (ip_qos_match_definition_get (<args>));
	
	prop_def = ip_qos_property_definition_get (property_objid, value_objid,
		property_attr_name, property_operator_attr_name,
		property_value_attr_name, profiles_dbase_ptr);

	classifier_criteria.classifier_type = OmsC_Qm_Classifier_Single_Match_Property;
	classifier_criteria.classifier_definition.match_definition = prop_def;
	
	FRET (classifier_criteria);
	}

static OmsT_Qm_Classifier_Criteria
ip_qos_class_map_definition_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, 
	char* class_map_name, Objid qos_attr_objid)
	{
	IpT_QoS_Profile_Entry* 		profile_entry_ptr = OPC_NIL;
	OmsT_Qm_Classifier_Criteria classifier_criteria;
	OmsT_Qm_Class_Map* 			class_map_ptr = OPC_NIL;
	
	Objid	class_map_cmpd_objid, class_map_objid;
	Objid	match_info_objid, ith_match_objid;
	int		ith_match;
	
	FIN (ip_qos_class_map_definition_get (<args>));
		
	classifier_criteria.classifier_type = OmsC_Qm_Classifier_Class_Map;
	
	/* Check whether the class-map already exists in the local profiles database. */
	profile_entry_ptr = (IpT_QoS_Profile_Entry *) ip_qos_profile_dbase_access (
		class_map_name, profiles_dbase_ptr, IpC_QoS_Class_Map_Profile, IpC_No_Queuing, OPC_NIL);
		
	if (profile_entry_ptr != OPC_NIL)
		{
		/* Class-map found in the profiles database. */		
		class_map_ptr = (OmsT_Qm_Class_Map*) profile_entry_ptr->profile_ptr;
			
		classifier_criteria.classifier_definition.class_map = *class_map_ptr;
		FRET (classifier_criteria);
		}
	
	/* Class Map profile not found in database, parse attribute and create an entry	*/
	class_map_ptr = (OmsT_Qm_Class_Map* ) op_prg_mem_alloc (sizeof (OmsT_Qm_Class_Map));

	/* Store the class name as a constant string to speed up string comparison */
	class_map_ptr->class_name = (char *) prg_string_const (class_map_name);
	
	/* Add the profile info into the local profiles database. */
	ip_qos_profile_dbase_entry_add (class_map_name, (void*) class_map_ptr, 
		OPC_NIL, profiles_dbase_ptr, IpC_QoS_Class_Map_Profile, IpC_No_Queuing, OPC_NIL);

	/* Get the Traffic Classes compound attribute objid. */
	if (profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Traffic_Class] == OPC_OBJID_INVALID)
		{
		if (op_ima_obj_attr_get (qos_attr_objid, "Traffic Classes" , &class_map_cmpd_objid)
			== OPC_COMPCODE_FAILURE)
		ip_qos_error ("Unable to get Traffic Classes attribute.", OPC_NIL);			

		profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Traffic_Class] = class_map_cmpd_objid;
		}
	else
		{
		class_map_cmpd_objid = profiles_dbase_ptr->attr_objid_ptr [IpC_QoS_Traffic_Class];
		}
	
		
	/*** PARSE Class Map ATTRIBUTES ***/
	
	/* Search for attribute-objid to be parsed, in a local hash table of	*/ 
	/* profile-names and their attribute-objids. 							*/
	class_map_objid = ip_qos_profile_objid_get (profiles_dbase_ptr, 
		class_map_name, class_map_cmpd_objid, "Class Name");
		
	if (class_map_objid != OPC_OBJID_INVALID)
		{
		op_ima_obj_attr_get (class_map_objid, "Match Mode", &class_map_ptr->match_type);
		
	    op_ima_obj_attr_get (class_map_objid, "Match Info", &match_info_objid);
		class_map_ptr->num_of_match_props = op_topo_child_count (
			match_info_objid, OPC_OBJTYPE_GENERIC);
		}
	else
		{
        if (strcmp (class_map_name, "class-default") == 0)
			{
			/* Match all properties. */
			class_map_ptr->num_of_match_props = 0;
			}
	    else
			{	
			char message [1024];
			sprintf (message, "Unable to find a profile definition for %s in the Traffic Classes table", class_map_name);
		    ip_qos_error ("<ip_qos_class_map_get>", message);
			}
		}
		
	/* Check whether there are any match criteria configured. */
	if (class_map_ptr->num_of_match_props > 0)
		{
		class_map_ptr->property_definition_tbl = (OmsT_Qm_Property_Definition*)
			op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition) * class_map_ptr->num_of_match_props);
		 
		for (ith_match = 0; ith_match < class_map_ptr->num_of_match_props; ith_match++)
			{
			ith_match_objid = op_topo_child (match_info_objid, OPC_OBJTYPE_GENERIC, ith_match);
			
			class_map_ptr->property_definition_tbl [ith_match] = 
				ip_qos_property_definition_get (ith_match_objid, ith_match_objid,
					"Match Property", "Match Condition", "Match Value",
					profiles_dbase_ptr);
			}			
		}
	else
		{
		/* No match properties specified. Match all packets. */
		
		class_map_ptr->num_of_match_props = 1;
		
		class_map_ptr->property_definition_tbl = (OmsT_Qm_Property_Definition*)
			op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition));
		
		(class_map_ptr->property_definition_tbl [0]).property = OmsC_Qm_Ip_Packet;
		(class_map_ptr->property_definition_tbl [0]).match_operator = OmsC_Qm_Equals;
		(class_map_ptr->property_definition_tbl [0]).value.allow_all_ip_pkts = 1;
		}
	 
	
	classifier_criteria.classifier_definition.class_map = *class_map_ptr;
		
	FRET (classifier_criteria);
	}		
	

static OmsT_Qm_Property_Definition
ip_qos_property_definition_get (Objid property_objid, Objid value_objid,
	const char* property_attr_name, const char* property_operator_attr_name,
	const char* property_value_attr_name, IpT_QoS_Profiles_Dbase * profiles_dbase_ptr)
	{
	IpT_Rte_Module_Data* 		iprmd_ptr = OPC_NIL;
	OmsT_Qm_Property_Definition	prop_def  = IP_QOS_DEFAULT_PROPERTY;
	char	tmp_str [512];
	int     iface_id;
	void *  dummy_ptr; 
	
	FIN (ip_qos_property_definition_get (<args>));

	/* Get match property, operator and match value */	
	
	/* Typically property and value attributes are sub-attributes 	*/
	/* of a single compound attribute and hence their objids.		*/
	/* Their value may be different (eg; WFQ profile).				*/
	if (property_attr_name)
		op_ima_obj_attr_get (property_objid, property_attr_name,
			&(prop_def.property));
	
	if (property_operator_attr_name)
		{
		op_ima_obj_attr_get (property_objid, property_operator_attr_name, 
			&prop_def.match_operator);
		}
	else
		{
		prop_def.match_operator = OmsC_Qm_Equals;
		}
	
	if (property_value_attr_name)
		op_ima_obj_attr_get (value_objid, property_value_attr_name, &tmp_str);		
	
	
	switch (prop_def.property)
		{
		case OmsC_Qm_Dscp:
		case OmsC_Qm_Ip_Precedence: 
        case OmsC_Qm_Type_of_Service:
			prop_def.value.tos = ip_qos_tos_from_name_get (tmp_str, &prop_def.table); 
			break;
		case OmsC_Qm_Incoming_Interface:
			/* Obtain the interface index from interface name. */
			if (inet_rte_is_local_intf_name (tmp_str, profiles_dbase_ptr->module_data_ptr, &iface_id, 
				(IpT_Interface_Info **) &dummy_ptr, InetC_Addr_Family_Unknown))
				{
				prop_def.value.incoming_intf = (short) iface_id;			
				}
		    else
				{
				/* Interface name not found. */
				qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Iface_Match, op_id_self(), 
					tmp_str, (char *) "N/A");
				
				prop_def.property = (OmsT_Qm_Property_Type) OMSC_UNASSIGNED;
				}
			break;
		case OmsC_Qm_Ip_Acl:
			iprmd_ptr = (IpT_Rte_Module_Data*) op_pro_modmem_access ();
			prop_def.value.ip_acl_lptr = Inet_Acl_Filter_Get
				(iprmd_ptr, tmp_str, IPC_ACL_TYPE_ALL_EXT | IPC_ACL_TYPE_STD);
			if (prop_def.value.ip_acl_lptr == OPC_NIL)
				{
				/* Write a log message. */
				qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_ACL_Name, op_id_self(), 
					tmp_str, (char *) "N/A");
				prop_def.property = (OmsT_Qm_Property_Type) OMSC_UNASSIGNED;
				}
			break;
		case OmsC_Qm_Route_Map:
			prop_def.value.route_map_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (tmp_str) + 1));
			strcpy (prop_def.value.route_map_name, tmp_str);
			break;	
		case OmsC_Qm_Ip_Packet:
			if (!strcmp (tmp_str, "All"))
				prop_def.value.allow_all_ip_pkts = 1;
			else if (!strcmp (tmp_str, "None"))
				prop_def.value.allow_all_ip_pkts = 0;
			break;
		case OmsC_Qm_Packet_Size:
			prop_def.value.packet_size = atoi (tmp_str);
			break;
		case OmsC_Qm_Protocol:
			prop_def.value.protocol = atoi (tmp_str);
			break;
		case OmsC_Qm_Forwarding_Class:
			/* Get the queue enumber from the forwarding class name. */
			prop_def.value.queue_number = ip_qos_q_number_from_fw_class_get (profiles_dbase_ptr, tmp_str);
			break;
		case OmsC_Qm_Any_Protocol_Port:
		case OmsC_Qm_Tcp_Port:
		case OmsC_Qm_Udp_Port:
			prop_def.value.port_number = atoi (tmp_str);
			break;
		case OmsC_Qm_No_Change:
			break;
		default:
			/* Unknown property type */
			prop_def.property = (OmsT_Qm_Property_Type) OMSC_UNASSIGNED;		
			break;
		}

	FRET (prop_def);
	}


static OpT_Packet_Size
ip_qos_pk_info_get (Packet* pkptr, int incoming_interface, IpT_Dgram_Fields* pk_fd_ptr, IpT_Pkt_Info * pkt_info_ptr)
	{
	OpT_Packet_Size  packet_size;
	
	Ici*                            ip_qos_ici_ptr = OPC_NIL;
	IpT_Dgram_Rte_Map_Set_Info *    qos_info_ptr = OPC_NIL; 
	
	/* Obtains and populates the packet info. */
	FIN (ip_qos_pk_info_get (pkptr, incoming_interface, ...));

	if (pk_fd_ptr != OPC_NIL)
		{
        pkt_info_ptr->class_name =  pk_fd_ptr->traffic_class;
		}

	/* Obtain the ICI associated with the packet. */
	ip_qos_ici_ptr = op_pk_ici_get (pkptr);
		
	if (ip_qos_ici_ptr != OPC_NIL)
		{
		/* Check whether the ICI contains any additional QoS info. */
		op_ici_attr_get_ptr (ip_qos_ici_ptr, "rte_map_set_info", (void **) &qos_info_ptr);
		
		if (qos_info_ptr != OPC_NIL)
			{
			/* Store the QoS info. */
			pkt_info_ptr->class_name    = qos_info_ptr->forwarding_class;
			pkt_info_ptr->policer_name  = qos_info_ptr->policer_name;
			pkt_info_ptr->loss_priority = qos_info_ptr->loss_priority;
			pkt_info_ptr->queue_number  = qos_info_ptr->queue_number;
			}
		}
		
	/* Get and set the packet size. */
	packet_size = op_pk_total_size_get (pkptr);
	pkt_info_ptr->packet_size = (int) packet_size;

	/* Set the incoming interface ID. */
	pkt_info_ptr->incoming_iface = incoming_interface;
	
	/* Get the ToS and the protocol from the datagram. */	   
	pkt_info_ptr->tos 	  = (OmsT_Qm_Tos) pk_fd_ptr->tos; 
	pkt_info_ptr->protocol = pk_fd_ptr->protocol;   				    	

	/* Get the source and destination IP addresses.	*/
	pkt_info_ptr->source_address = pk_fd_ptr->src_addr;
	pkt_info_ptr->dest_address = pk_fd_ptr->dest_addr;
	  

	/* Get the application type by getting the source port	*/
	/* and the destination port in the packet field. For	*/
	/* example, HTTP has the port 80.                       */
	ip_qos_application_type_get (pkptr, pk_fd_ptr, 
		&pkt_info_ptr->source_port, &pkt_info_ptr->dest_port);
		
	/* Is this IP datagram a fragment */
	pkt_info_ptr->pk_fragment = pk_fd_ptr->frag;
	pkt_info_ptr->pkptr = pkptr;
		
	FRET (packet_size);
	}


OMSC_EXPORT void
ip_qos_pk_info_init (IpT_Pkt_Info * pkt_info_ptr)
	{
	/* Initialize the pkt_info struct. */
	FIN (ip_qos_pk_info_init (pkt_info_ptr));
	
	pkt_info_ptr->drop_precedence= 0;	
	pkt_info_ptr->tos 			 = OmsC_Qm_Tos_Unspecified; 
	pkt_info_ptr->protocol 		 = OMSC_UNASSIGNED;   				    	
	pkt_info_ptr->source_port 	 = OMSC_UNASSIGNED;
	pkt_info_ptr->dest_port 	 = OMSC_UNASSIGNED;
	pkt_info_ptr->incoming_iface = OMSC_UNASSIGNED;
	pkt_info_ptr->queue_number   = OMSC_UNASSIGNED; 
	pkt_info_ptr->source_address = INETC_ADDRESS_INVALID;
	pkt_info_ptr->dest_address   = INETC_ADDRESS_INVALID;
	pkt_info_ptr->queue_id		 = OMSC_UNASSIGNED;
	pkt_info_ptr->pk_fragment    = OPC_FALSE;
	pkt_info_ptr->loss_priority  = IpC_Dgram_Loss_Priority_Unset;
	pkt_info_ptr->class_name     = OPC_NIL;
	pkt_info_ptr->policer_name   = OPC_NIL;
	pkt_info_ptr->pkptr		     = OPC_NIL;
	
	FOUT;
	}


static OmsT_Qm_Tos 
ip_qos_tos_from_name_get (char * value_name, OmsT_Qm_Values_Table *  table_ptr)
	{
	int       i, value;
	int       num_values, entry_count;
	char *    value_str; 
	List*	  str_lptr;
	Boolean   multiple_values = OPC_FALSE;
	
	OmsT_Qm_Tos  tmp_tos = OmsC_Qm_Best_Effort;
	OmsT_Qm_Tos  tos = OmsC_Qm_Best_Effort;
	
	/* Obtains the ToS from numeric value or symbolic name. */
	FIN (ip_qos_tos_from_name_get (value_name, table_ptr));

	/* Decompose the value name string  */
	str_lptr = op_prg_str_decomp (value_name, ", ");
		
	/* Sanity check. */
	if (str_lptr == OPC_NIL)
		FRET (tos);
		
	/* Get the number of entries. */
	num_values = op_prg_list_size (str_lptr);
	
	if ((num_values > 1) && (table_ptr != OPC_NIL))
		{
		/* Multiple values are passed in. We need to  */
		/* store them in the table. Allocate memory   */
		/* for the table array.                       */
		table_ptr->value_array = (short *) op_prg_mem_alloc (num_values * sizeof (short));
		
		/* Set the number of values in the table. */
		table_ptr->num_entries = num_values;
		
		multiple_values = OPC_TRUE;
		}
	
	/* Loop through the entries. */
	for (entry_count = 0; entry_count < num_values; entry_count++)
		{
		/* Get the value at the beginning of the list. */
		value_str = (char *) op_prg_list_remove (str_lptr, OPC_LISTPOS_HEAD);
		
		/* Check for the special case of numeric zero. Needs to be handled separately. */
		if (strcmp ("0", value_str) == 0)
			{
			tmp_tos = OmsC_Qm_Best_Effort;
			}		
		else
			{
			/* Check whether the value name is an integer. */
			value =  atoi (value_str);
		
			if (value > 0)
				{
				/* The value name is an integer. */
				tmp_tos = (OmsT_Qm_Tos) value;
				}
			else
				{
				/* The value is a symbolic name. */		

				for (i = 0; i < DSCP_Array_Length; i++)
					{
					if (strcmp (DSCP_array_names [i], value_str) == 0)	
						{
						tmp_tos = DSCP_array_values [i];
						break;
						}
					}
				}
			}
		
		/* Store the first value. */
		if (entry_count == 0)
			tos = tmp_tos;
		
		if (multiple_values)
			{
			/* Store the value in the table array. */
			table_ptr->value_array [entry_count] = (short) tmp_tos;
			}
		
		/* Free the memory used by the list entry. */
		op_prg_mem_free (value_str);
		}
	
		
	/* Free the list pointer itself.*/
	op_prg_mem_free (str_lptr);			
		
	FRET (tos);
	}


static short
ip_qos_q_number_from_fw_class_get (IpT_QoS_Profiles_Dbase* profiles_dbase_ptr, char * fw_class_name)
	{
	short  queue_number = OMSC_UNASSIGNED;
	List * fw_class_mapping_lptr = OPC_NIL;
    IpT_QoS_Profile_Entry * list_element_ptr = OPC_NIL;
	IpT_QoS_Profile_Entry   test_element;
	

	/* Obtains the queue number from the forwarding class name. */
	FIN (ip_qos_q_number_from_fw_class_get (<args>));


	if (profiles_dbase_ptr->fw_class_to_q_number_map == OPC_NIL)
		{
        ip_qos_forwarding_classes_parse (profiles_dbase_ptr);
		}
	
	/* Cache the mapping list pointer. */
	fw_class_mapping_lptr = profiles_dbase_ptr->fw_class_to_q_number_map;

	/* Sanity check. */
	if (fw_class_mapping_lptr == OPC_NIL)
		{
		FRET (queue_number);
		}

	/* Set the profile name in the test element. */	
	test_element.profile_name = fw_class_name;
	
    /* Search the mapping list for element with the same forwarding class name. */
	list_element_ptr = (IpT_QoS_Profile_Entry *) op_prg_list_elem_find (fw_class_mapping_lptr, 
			ip_qos_profiles_list_compare_proc, &test_element, OPC_NIL, OPC_NIL); 			
	
	if (list_element_ptr != OPC_NIL)
		{
		if (list_element_ptr->profile_ptr != OPC_NIL)
			{
			/* Get the queue number from the mapping. */
			queue_number = (short) *((short*) list_element_ptr->profile_ptr);
			}
		}
	else
		{
		/* Forwarding class definition not found. */
		qosnl_qos_info_not_resolved (IpC_QoS_Log_Unresolved_Entry_Name, op_id_self(), 
			fw_class_name, (char *) "Forwarding Class");
		}
	
	FRET (queue_number);
	}


static Boolean 
ip_qos_tos_match (short match_value, OmsT_Qm_Property_Definition  property)
	{
	int       i;
	Boolean   match = OPC_FALSE;
	
	/* Matches TOS/DSCP agains the match property.*/
	FIN (ip_qos_tos_match  (match_value, property));
	
	if (property.table.num_entries > 0)
		{
		/* Multiple values specified in the match property. */
		/* Loop through the table and try to find a match.  */
		for (i = 0; i < property.table.num_entries; i++)
			{
			if ((property.table.value_array [i] == OMSC_UNASSIGNED) ||
				(property.table.value_array [i] == match_value))
				{
				match = OPC_TRUE;
				break;
				}
			}
		}
	else 
		{
		/* Match on the single value specified in the property. */ 
		if ((property.value.tos == OMSC_UNASSIGNED) ||
			(property.value.tos == match_value))
			match = OPC_TRUE;
		}
		
	FRET (match);
	}


static Boolean 
ip_qos_precedence_match (short  match_value, OmsT_Qm_Property_Definition  property)
	{
	int       i;
	Boolean   match = OPC_FALSE;
	
	/* Matches precedence agains the match property.*/
	FIN (ip_qos_precedence_match  (match_value, property));
	
	if (property.table.num_entries > 0)
		{
		/* Multiple values specified in the match property. */
		/* Loop through the table and try to find a match.  */
		for (i = 0; i < property.table.num_entries; i++)
			{
			if ((property.table.value_array [i] == OMSC_UNASSIGNED) ||
				IP_PREC_COMPONENT_MATCH (match_value, property.table.value_array [i]))
				{
				match = OPC_TRUE;
				break;
				}
			}
		}
	else 
		{
		/* Match on the single value specified in the property. */ 
		if ((property.value.tos == OMSC_UNASSIGNED) ||
			IP_PREC_COMPONENT_MATCH (match_value, property.value.tos))
			match = OPC_TRUE;
		}
		
	FRET (match);
	}


static Boolean
ip_qos_global_iface_index_match (int iface_index, int match_iface)
	{
	int       global_iface_number;
	
	/* Matches the interface index against the global interface number. */
	FIN (ip_qos_global_iface_index_match (iface_index, match_iface));
	
	if (match_iface == OMSC_UNASSIGNED)
		FRET (OPC_TRUE);	
	
	/* Obtain the interface number from the interface index. */ 
	global_iface_number = ip_rte_intf_ip_addr_index_get (inet_rte_intf_tbl_access 
		((IpT_Rte_Module_Data*) op_pro_modmem_access (), iface_index));
	
	if (global_iface_number == match_iface)
		{
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}


static int
ip_qos_is_intf_congested (double buffer_capacity, double current_buffer_size) 
	{
	static double congestion_threshold = 0.0;

	/** Compares buffer occupancy to a threshold to decide whether the interface is congested **/
	FIN (ip_qos_is_intf_congested (double buffer_capacity, double current_buffer_size));

	/* Initialize the threshold value */
	if (congestion_threshold == 0.0)
		{
		if (op_ima_sim_attr_exists ("Interface Buffer Congestion Threshold"))
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "Interface Buffer Congestion Threshold", &congestion_threshold);
			
			/* Ensure that the threshold has some small value at the minimum */
			if (congestion_threshold == 0.0)
				congestion_threshold = 0.001;
			}
		else 
			{
			congestion_threshold = 0.8;
			}
		}
	
	if (current_buffer_size > congestion_threshold * buffer_capacity)
		{
		FRET (OPC_TRUE);
		}
	else 
		{
		FRET (OPC_FALSE);
		}
	}

static int 
ip_qos_is_llq_under_limit (OmsT_Qm_Queue_Info* q_info_ptr, OmsT_Qm_IP_Queue_Configuration *llq_attribs_ptr, 
	int packet_size_bytes)
	{
	OmsT_Qm_PQ_Vars *pq_vars_ptr;
	double current_time;
	double  num_tokens;

	/** Implements token-bucket-based metering mechanism for limiting the rate into the LLQ. **/
	FIN (ip_qos_is_llq_under_limit (OmsT_Qm_Queue_Info* q_info_ptr));

	pq_vars_ptr	= (OmsT_Qm_PQ_Vars*) q_info_ptr->qscheme_vars_ptr;

	/* Replenish tokens (weight stores the rate in bps, converted to bytes/sec.)*/
	current_time = op_sim_time ();

	/* Calculate the number of tokens in the bucket. */
	num_tokens =  pq_vars_ptr->num_tokens + llq_attribs_ptr->weight * 
		(current_time - pq_vars_ptr->last_update_time);


	/* Check for integer overflows. */
	if (num_tokens >= (double) OPC_INT_INFINITY)
		{
		pq_vars_ptr->num_tokens = OPC_INT_INFINITY;
		}
	else
		{
		pq_vars_ptr->num_tokens = (int) num_tokens;
		}
	
    /* Store the token bucket last update time. */ 
	pq_vars_ptr->last_update_time = current_time;

	
	/* Cap tokens at max. bucket size. */
	if (pq_vars_ptr->num_tokens > llq_attribs_ptr->burst_size_bytes)
		pq_vars_ptr->num_tokens = llq_attribs_ptr->burst_size_bytes;

	/* If there are enough tokens, update bucket and permit packet, else reject packet. */
	if (pq_vars_ptr->num_tokens > packet_size_bytes)
		{
		pq_vars_ptr->num_tokens -= packet_size_bytes;

		FRET (OPC_TRUE);
		}
	else
		FRET (OPC_FALSE);
	}
