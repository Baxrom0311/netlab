/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/atm_spvx_conf.pr.c (249253 bytes, 6560 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in on sim/atm-spvc, for the ATM SPVC configuration (sim/docs/refport.md, "ATM SPVCs").
 */
/* Process model C form file: atm_spvx_conf.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char atm_spvx_conf_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_basetraf_defs.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <ip_rte_map_support.h>
#include <ip_rte_slot.h>
#include <ip_rte_table_v4.h>
#include <ip_acl_support.h>
#include <ip_support.h>
#include <ip_vrf_table.h>
#include <math.h>
#include <nato.h>
#include <oms_atm_pvc_notif_log_support.h>
#include <oms_dim_stat_support.h>
#include <stdlib.h>

/* Current number of valid fields are 40	*/
#define			NUMBER_OF_VALID_FIELDS		40

/* The connection name is field 0 and connection description is	*/
/* field 1 in the new format while source Fd index is field 0 	*/
/* and destination Fd index is field 1 in the old format. Based */
/* on which format the file is in, an offset will be added to	*/
/* the rest of the field indices								*/
#define			CONNECTION_NAME_FD_INDEX	0 
#define			SOURCE_NODE_FD_INDEX		1
#define			DEST_NODE_FD_INDEX			2
#define			QOS_FD_INDEX				3
#define			IN_PCR_FD_INDEX				4
#define			OUT_PCR_FD_INDEX			5
#define			CDVT_FD_INDEX				6
#define			IN_MCR_FD_INDEX				7
#define			OUT_MCR_FD_INDEX			8
#define			IN_SCR_FD_INDEX				9
#define			OUT_SCR_FD_INDEX			10
#define			IN_MBS_FD_INDEX				11
#define			OUT_MBS_FD_INDEX			12
#define			IN_PPCDV_FD_INDEX			13
#define			OUT_PPCDV_FD_INDEX			14
#define			IN_MAXCTD_FD_INDEX			15
#define			OUT_MAXCTD_FD_INDEX			16
#define			IN_CLR_FD_INDEX				17
#define			OUT_CLR_FD_INDEX			18
#define         AAL_TYPE_FD_INDEX			19
#define         SPVX_TYPE_FD_INDEX			20
#define			START_TIME_FD_INDEX			21
#define			DELETION_TIME_FD_INDEX		22
#define			CONNECTION_WEIGHT_FD_INDEX	23
#define			IN_PCR_CLP0_FD_INDEX		24
#define			OUT_PCR_CLP0_FD_INDEX		25
#define			IN_SCR_CLP0_FD_INDEX		26
#define			OUT_SCR_CLP0_FD_INDEX		27
#define			IN_MBS_CLP0_FD_INDEX		28
#define			OUT_MBS_CLP0_FD_INDEX		29
#define			CONNECTION_DESCR_FD_INDEX	30
#define			PVX_IN_CHAR_NAME_FD_INDEX	31
#define			PVX_OUT_CHAR_NAME_FD_INDEX	32

#define			INGRESS_PORT_FD_INDEX		33
#define			INGRESS_VPI_FD_INDEX		34
#define			INGRESS_VCI_FD_INDEX		35
#define			EGRESS_PORT_FD_INDEX		36
#define			EGRESS_VPI_FD_INDEX			37
#define			EGRESS_VCI_FD_INDEX			38
#define			CONNECTION_ID_FD_INDEX		39
#define			PREF_RTE_START_INDEX		40

/*************************************************************/

/* Macro definitions moved to ams_interfaces_v2.h */
/*#define			PVC_CONNECTION				0 */
/*#define			PVP_CONNECTION			    1 */
#define			CONN_TYPE_PVX				2
#define			CONN_TYPE_SPVX				3

#define			IPAL_OUTPUT_STRM_COUNT		2
#define			CALL_CONTROL_PROCESS_MODEL_NAME "ams_atm_call_control"

#define			SPVX_NAME_STR				"Connection Name"
#define			SPVX_DESCR_STR				"Connection Description"
#define			SPVX_SOURCE_STR				"Source"
#define			SPVX_DEST_STR				"Destination"
#define			SPVX_INGRESS_PARMS_STR		"Source Node Configuration"
#define			SPVX_EGRESS_PARMS_STR		"Destination Node Configuration"
#define			SPVX_PORT_STR				"Port"
#define			SPVX_VPI_STR				"VPI"
#define			SPVX_VCI_STR				"VCI"
#define			SPVX_AAL_TYPE_STR			"AAL Type"
#define			SPVX_TRAF_CONT_STR			"Traffic Contract"

/* These definitions are used for parsing the Hardcoded PVX configuration file. */
/* All the fields have the same INDEX position as that in the SPVx 				*/
/* configuration file. There is no source and destination name so all field 	*/
/* following this upto the start time will have an offset of -2. Also, since 	*/
/* Hardcoded PVXs have no start or deletion time and connection weight, the 	*/
/* fields following these will have a -5 offset applied.						*/
#define			HARD_PVX_NUM_VALID_FIELDS				28
#define			HARD_PVX_AFTER_SOURCE_NAME_OFFSET		-2
#define			HARD_PVX_AFTER_START_TIME_OFFSET		-5

/* A PVX also contains any number of hops.	*/
#define			HOP_DESC_NUM_VALID_FIELDS	8

#define			NODE_NAME_FD_INDEX			0
#define			INCMG_PORT_FD_INDEX			1
#define			INCMG_VPI_FD_INDEX			2
#define			INCMG_VCI_FD_INDEX			3
#define			OUTG_PORT_FD_INDEX			4
#define			OUTG_VPI_FD_INDEX			5
#define			OUTG_VCI_FD_INDEX			6
#define			PVX_HOP_TYPE_FD_INDEX		7

/* A macro to differentiate between hard and soft VCs */
#define			IS_NOT_HARD_VC				OPC_FALSE
#define			IS_HARD_VC					OPC_TRUE

/* A macro needed to differentiate in stitch parsing */
/* if the stitch occurs on last row or first row of  */
/* the hard VC's Circuit Description. 				 */
#define			 FIRST_ROW_CONTEXT			OPC_TRUE
#define			 LAST_ROW_CONTEXT			OPC_FALSE

/* Transitions	*/
#define 		END_SIM_INTRPT	(intrpt_type == OPC_INTRPT_SELF)

#define			LTRACE_ACTIVE	op_prg_odb_ltrace_active ("oms_atm_pvc_info")
#define			LTRACE_STITCH	op_prg_odb_ltrace_active ("atm_vcs_stitch")

/* Define a list to keep the VC ends */
static List 		vc_ends_ordered_list;

/* define the number of spvx config box */
static int                  number_of_spvx_config = 0 ;

#define	atm_spvx_conf_local_ip_interface_pick		ip_rte_local_interface_pick
#define atm_spvx_conf_ip_interfaces_are_compatible	ip_rte_interfaces_are_compatible
static void			oms_atm_pvx_characteristics_parse (const char* category_name);
static void			oms_atm_pvx_add_jitter ();
static void			oms_atm_spvx_reports_parse ();
static void			oms_atm_spvx_demand_seq_parse ();
static void			oms_atm_pvx_conf_data_file_read ();
static Compcode		oms_atm_pvx_conf_read_in_fields (int num_fields, List* pvc_conf_entry_list, \
								AmsT_Traf_Parms* traf_parms_ptr, AmsT_QoS_Parms* qos_parms_ptr, \
								AmsT_PVX_Desc* pvc_element_ptr, int pvc_id, double* max_start_time);
static void			oms_atm_pvx_conf_obtain_default_ppCDV (double* ppCDV, int qos_class);
static void			oms_atm_pvx_conf_obtain_default_maxCTD (double* maxCTD, int qos_class);
static void			oms_atm_pvx_conf_obtain_default_CLR (double* CLR, int qos_class);
static Boolean		oms_atm_pvx_conf_verify_src_dest (const char* pvc_name, char* source_node_name, char* dest_node_name, Objid* src_objid, Objid* dest_objid,
						AmsT_PVX_Endpoint_Info* pvx_src_ptr, AmsT_PVX_Endpoint_Info* pvx_dest_ptr, int conn_type, char** error_str_ptr);

static Boolean		oms_atm_pvx_conf_verify_pref_rte_node (char* node_name);
void				oms_atm_pvx_conf_pref_rte_copy (List* pref_rte_list_ptr, List* pref_rte_list_copy_ptr);
static Boolean		oms_atm_hard_pvx_verify_hop (char* circuit_name, char* node_name, int* node_objid, int* node_atm_address);
static void			oms_atm_pvx_conf_info_print (void);
static void			oms_atm_pvx_conf_wakeup_source_modules();

static Compcode		oms_atm_pvx_conf_obtain_atm_layer_address (const char* pvc_name, Objid src_node_objid, Objid dest_node_objid,
						AmsT_PVX_Endpoint_Info* src_endpoint_ptr, AmsT_PVX_Endpoint_Info* dest_endpoint_ptr, char** error_str_ptr);
static Compcode		oms_atm_spvx_atm_layer_discover (Objid node_id, int* atm_address_ptr);
static Compcode		oms_atm_obtain_atm_layer_address_from_objid (Objid node_id, int* atm_address, char* circuit_name);
static int			atm_spvx_conf_atm_address_from_intf_index_get (IpT_Rte_Module_Data* iprmd_ptr, int intf_tbl_index);
static void			oms_atm_pvx_conf_error (const char* msg1, const char* msg2, const char* msg3);
static void			oms_atm_pvx_conf_warn (const char* msg1, const char* msg2, const char* msg3);
static Objid		oms_atm_pvx_conf_obtain_source_module (Objid source_node_objid, int source_atm_address);
static int			oms_atm_pvx_conf_bandwidth_obtain(AmsT_PVX_Desc*);
static Compcode		oms_atm_one_spvx_attr_parse(Objid pvx_objid, double* max_start_time);
static void			oms_atm_vcs_from_demands_parse (void);

/* Functions used to parse the Hard PVX compound attributes. */
static Compcode     oms_atm_one_hard_pvx_attr_parse (Objid pvx_objid);
static AmsT_Hard_PVX_Desc*		oms_atm_hard_pvx_hop_attrs_parse (Objid hop_id);

/* Functions used to parse the Hard PVX configuration file. */
static void			oms_atm_hard_pvx_data_file_read ();
static int			oms_atm_hard_pvx_hops_read (List*, int, int, AmsT_Hard_PVX_Desc*, int, int);
static void			oms_atm_hard_pvx_read_in_fields (List* pvx_conf_entry_list,	AmsT_Traf_Parms* traf_parms_ptr, \
						AmsT_QoS_Parms* qos_parms_ptr, AmsT_Hard_PVX_Desc* hard_pvx_ptr);
static Boolean		oms_atm_hard_pvx_hop_read_in_fields (List* pvx_conf_entry_list,	AmsT_Hard_PVX_Desc* hard_pvx_ptr, int, int);
static void			oms_atm_pvx_traffic_parameters_fields_read (List* conf_entry_list, AmsT_Traf_Parms* traf_parms_ptr, \
						AmsT_QoS_Parms* qos_parms_ptr, int* qos_class_ptr);
static Boolean		oms_atm_hard_pvx_source_dest_obtain (Objid, char*, char*, char*, Boolean*);
static Boolean      oms_atm_hard_pvx_source_dest_find (List*, int, int, AmsT_PVX_Endpoint_Info*, AmsT_PVX_Endpoint_Info*, char*, char*, char**);
static void			oms_atm_hard_pvx_desc_copy (AmsT_Hard_PVX_Desc* frst_pvx_ptr, AmsT_Hard_PVX_Desc* scnd_pvx_ptr);
static Boolean		oms_atm_is_hop_dummy_stitch (Objid hop_id, char* port_name, int* vpi_ptr, int* vci_ptr, Boolean first_row_context);
static Boolean 		ams_is_extra_parsing_required (void);
static void			atm_spvx_conf_vc_end_populate (AmsT_VC_End* vc_end_ptr, void* vc_ptr, Objid node_objid, 
						char* port_name, int vpi, int vci, Boolean is_hard_vc); 
static void			atm_spvx_conf_vc_ends_list_insert (List* list_ptr, AmsT_VC_End* elem_ptr, 
						int (*compare_func) (const AmsT_VC_End*, const AmsT_VC_End*)); 
static void			atm_spvx_conf_vc_ends_list_remove (List* list_ptr, int pos_index);
static AmsT_VC_End* atm_spvx_conf_stitching_vc_end_get (AmsT_VC_End* vc_end_ptr);
static void			atm_spvx_conf_vc_ends_tie (AmsT_VC_End* vc_end_ptr1, AmsT_VC_End* vc_end_ptr2);
static void			atm_spvx_conf_vcs_stitch (List* ordered_vc_ends_lptr);
static void			atm_spvx_vc_ends_list_print (void);
extern void 		ams_tm_traffic_contract_pvc_connection_set (AmsT_Traf_Contract* traf_cont_ptr, AmsT_Conn_PVC pvc_connection);
static int			atm_pvx_conf_vc_ends_compare (const AmsT_VC_End *one_vc_end_ptr, 
						const AmsT_VC_End *other_vc_end_ptr);


EXTERN_C_BEGIN
/*Functions used as callback procedures */
	
/* Function used to compare AmsT_Hard_PVX_Node_Desc structs.  Used to order lists and find entries. */
static int			oms_atm_hard_pvx_node_comp (const void* first_input_ptr, const void* second_input_ptr);

static void			oms_atm_spvx_conf_logs_write (void* input_ptr, int code);

static int			oms_atm_pvx_conf_compare(const void *value1, const void *value2);


EXTERN_C_END

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	double	                 		pvx_conf_start_time                             ;	/* Start time for beginning the procedure to configure PVX's.  */
	NatoT_Table_Handle	     		global_ip_table_handle                          ;	/* Global table of IP and ATM addresses  */
	Objid	                  		my_id                                           ;	/* Own Objid  */
	int	                    		spvx_order_bandwidth                            ;	/* Indicate whether process higher reserved bandwidth first ( 2 ) or lowest one first (1) or Not Used ( default 0).  */
	int	                    		spvx_order_pvx                                  ;	/* Indicate whether to process SPVC first or SPVP first or random ( default )  */
	int	                    		spvx_qos_rank[5]                                ;	/* Indicate the sequence to process CBR, NRT-VBR, RT-VBR, ABR and UBR or random ( default )  */
	int	                    		number_of_qos_rank                              ;	/* Indicate how many entries in the spvx_qos_rank  */
	int	                    		spvx_preference_rank[4]                         ;	/* Indicate the creteria rank  */
	int	                    		number_of_spvx_rank                             ;	/* Indicate the entries of spvx_preference_rank  */
	Boolean	                		spvx_demand_log_printed                         ;	/* indicate whether we have printed the simulation log or not  */
	List*	                  		node_lptr                                       ;	/* Used in parsing the Hard PVX attributes to hold the node  */
	                        		                                                	/* description of all the nodes hops in various circuits.    */
	double	                 		spvx_start_time_jitter                          ;	/* Jitter value of the start time for the SPVX connetions.    */
	                        		                                                	/* This value keeps accumulating thereby growing the jitter.  */
	                        		                                                	/* This is done due to demand sequencing.                     */
	double	                 		spvx_start_time_spread                          ;	/* Duration over which the SPVx connections will be spread over  */
	Boolean	                		spvx_jitter_flag                                ;	/* Indicates whether jitter is enabled  */
	Boolean	                		spvx_demand_sequencing_output                   ;	/* Flag to indicate whether to print the spvx demand sequence log  */
	Objid	                  		my_node_id                                      ;	/* Object id of the surrounding module  */
	Boolean	                		is_extra_parsing_required                       ;	/* Flag to indicate whether this process has been spawned  */
	                        		                                                	/* from within the root process of the ATM_SPVX_Conf node  */
	                        		                                                	/* - if so, extra parsing of GDF files, sequencing etc is  */
	                        		                                                	/* needed.                                                 */
	double	                 		max_spvx_start_time                             ;	/* What is the most advanced time when an SPVX is being setup  */
	Boolean	                		parsed_demands                                  ;	/* Flag to indicate that this node parsed the demands  */
	} atm_spvx_conf_state;

#define pvx_conf_start_time     		op_sv_ptr->pvx_conf_start_time
#define global_ip_table_handle  		op_sv_ptr->global_ip_table_handle
#define my_id                   		op_sv_ptr->my_id
#define spvx_order_bandwidth    		op_sv_ptr->spvx_order_bandwidth
#define spvx_order_pvx          		op_sv_ptr->spvx_order_pvx
#define spvx_qos_rank           		op_sv_ptr->spvx_qos_rank
#define number_of_qos_rank      		op_sv_ptr->number_of_qos_rank
#define spvx_preference_rank    		op_sv_ptr->spvx_preference_rank
#define number_of_spvx_rank     		op_sv_ptr->number_of_spvx_rank
#define spvx_demand_log_printed 		op_sv_ptr->spvx_demand_log_printed
#define node_lptr               		op_sv_ptr->node_lptr
#define spvx_start_time_jitter  		op_sv_ptr->spvx_start_time_jitter
#define spvx_start_time_spread  		op_sv_ptr->spvx_start_time_spread
#define spvx_jitter_flag        		op_sv_ptr->spvx_jitter_flag
#define spvx_demand_sequencing_output		op_sv_ptr->spvx_demand_sequencing_output
#define my_node_id              		op_sv_ptr->my_node_id
#define is_extra_parsing_required		op_sv_ptr->is_extra_parsing_required
#define max_spvx_start_time     		op_sv_ptr->max_spvx_start_time
#define parsed_demands          		op_sv_ptr->parsed_demands

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	atm_spvx_conf_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((atm_spvx_conf_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_atm_pvx_characteristics_parse (const char* category_name)
	{
	Objid							pvx_char_objid;
	int								num_characteristics;
	int								i_th_char;
	Objid							i_th_char_objid;
	AmsT_Traf_Characteristic_Desc*	i_th_char_desc_ptr;
	char							characteristic_name [256];
	Objid							pvx_char_desc_objid;
	Objid							char_details_objid;
	Objid							char_contents_objid;
	Objid							supported_entry_objid;
	int								count, index;
	char							address [50];
	
	/** Function to parse the SPVX Characteristic definitions:    					**/
	/** Parses attribute information defined for "Traffic Characteristics"	        **/
	/** compound attribute. The parsed information is stored in a data structure	**/
	/** (type AmsT_Traf_Characteristic_Desc) and placed in a global network database	**/
	/** to provide access for different elements in the network.					**/
	FIN (oms_atm_pvx_characteristics_parse (category_name));

	/* Get a handle to the compound attribute SPVX Characteristic Definition. The	*/
	/* different characteristic profiles are defined in this attribute.	 			*/
	op_ima_obj_attr_get (my_id, "Traffic Characteristics", &pvx_char_objid);

	/* Determine the number of defined characteristic profiles 			*/
	num_characteristics = op_topo_child_count (pvx_char_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register them	*/
	/* in the network-wide attribute database.							*/
	for (i_th_char = 0; i_th_char < num_characteristics; i_th_char++)
		{
		/* Obtain the i_th specification.	*/
		i_th_char_objid = op_topo_child (pvx_char_objid, OPC_OBJTYPE_GENERIC, i_th_char);	

		/* Allocate memory to store the information about this pattern.	*/
		i_th_char_desc_ptr = (AmsT_Traf_Characteristic_Desc *) ams_mem_alloc (sizeof (AmsT_Traf_Characteristic_Desc));

		/* Read the information from the attribute and fill the data	*/
		/* structure. Start with the name of the scheme.				*/
		op_ima_obj_attr_get (i_th_char_objid, "Name", characteristic_name);
		i_th_char_desc_ptr->name = (char *) op_prg_mem_alloc ((strlen (characteristic_name) + 1) * sizeof (char));
		strcpy (i_th_char_desc_ptr->name, characteristic_name);

		/* Obtain the attribute specifying the details for this pattern	*/
		op_ima_obj_attr_get (i_th_char_objid, "Characteristics", &pvx_char_desc_objid);
		char_details_objid = op_topo_child (pvx_char_desc_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Parse the supported application type information	*/
		op_ima_obj_attr_get (char_details_objid, "Application Type", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_app_type_count = count;
		i_th_char_desc_ptr->supported_app_type_array = OPC_NIL; 
		
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_app_type_array = (int *) op_prg_mem_alloc (count * sizeof (int));
			

			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Application Types", &i_th_char_desc_ptr->supported_app_type_array [index]);
				}
			}
			

		/* Parse the supported type of service information.	*/
		op_ima_obj_attr_get (char_details_objid, "Type of Service", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_tos_count = count;
		i_th_char_desc_ptr->supported_tos_array = OPC_NIL;

		if (count > 0) 
			{
			i_th_char_desc_ptr->supported_tos_array = (int *) op_prg_mem_alloc (count * sizeof (int));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported TOS", &i_th_char_desc_ptr->supported_tos_array [index]);
				}
			}

		
		/* Parse the supported protocol information.                  	*/
		op_ima_obj_attr_get (char_details_objid, "Protocols", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_protocol_count = count;
		i_th_char_desc_ptr->supported_protocol_array = OPC_NIL; 
		
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_protocol_array = (int *) op_prg_mem_alloc (count * sizeof (int));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Protocols", &i_th_char_desc_ptr->supported_protocol_array [index]);
				}
			}
		

		/* Parse the supported source address information.          	*/
		op_ima_obj_attr_get (char_details_objid, "Source IP Address", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_src_addr_count = count;
		i_th_char_desc_ptr->supported_src_addr_array = OPC_NIL; 
		
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_src_addr_array = (InetT_Address *) op_prg_mem_alloc (count * sizeof (InetT_Address));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Source Addresses", address);
				i_th_char_desc_ptr->supported_src_addr_array [index] = inet_address_create (address, InetC_Addr_Family_v4);
				}
			}
		

		/* Parse the supported destination address information.         */
		op_ima_obj_attr_get (char_details_objid, "Destination IP Address", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_dest_addr_count = count;
		i_th_char_desc_ptr->supported_dest_addr_array = OPC_NIL;
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_dest_addr_array = (InetT_Address *) op_prg_mem_alloc (count * sizeof (InetT_Address));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Destination Addresses", address);
				i_th_char_desc_ptr->supported_dest_addr_array [index] = inet_address_create (address, InetC_Addr_Family_v4);
				}
			}
		

		/* Parse the supported source port number information.			*/
		op_ima_obj_attr_get (char_details_objid, "Source Port Numbers", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_src_port_count = count;
		i_th_char_desc_ptr->supported_src_port_array = OPC_NIL; 
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_src_port_array = (int *) op_prg_mem_alloc (count * sizeof (int));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Source Port Numbers", 
					&i_th_char_desc_ptr->supported_src_port_array [index]);
				}
			}
		

		/* Parse the supported destination port number information.		*/
		op_ima_obj_attr_get (char_details_objid, "Destination Port Numbers", &char_contents_objid);
		count = op_topo_child_count (char_contents_objid, OPC_OBJTYPE_GENERIC);
		i_th_char_desc_ptr->supported_dest_port_count = count;
		i_th_char_desc_ptr->supported_dest_port_array = OPC_NIL; 
		if (count > 0)
			{
			i_th_char_desc_ptr->supported_dest_port_array = (int *) op_prg_mem_alloc (count * sizeof (int));
			for (index = 0; index < count; index++)
				{
				supported_entry_objid = op_topo_child (char_contents_objid, OPC_OBJTYPE_GENERIC, index);
				op_ima_obj_attr_get (supported_entry_objid, "Supported Destination Port Numbers", 
					&i_th_char_desc_ptr->supported_dest_port_array [index]);
				}
			}
		

		/* Now that we have all the information about this PVX pattern	*/
		/* register the information in network-wide attribute database	*/
		/* by passing the pointer to the data structure. That makes		*/
		/* this information accesible for all other objects in the		*/
		/* network (e.g., all ATM hosts/routers)				*/
		oms_data_def_entry_insert (category_name, i_th_char_desc_ptr->name, i_th_char_desc_ptr); 
		}
	
	FOUT;
	}

static int
oms_atm_pvx_conf_bandwidth_obtain (AmsT_PVX_Desc* pvx_sort_ptr)
	{
	int 	bandwidth = 0;
	
	/** This function gets the bandwidth reservation value 	**/
	/** We count only outgoing bandwidth 				  	**/
	FIN (oms_atm_pvx_conf_bandwidth_obtain (pvx_sort_ptr));
	
	switch(pvx_sort_ptr->pvx_qos_class)
		{
	case 0:
		/* CBR->PCR */
		bandwidth = pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.pcr;
		break;
	case 1:
	case 2:
		/* rT-VBR, nrT-VBR->SCR */
		bandwidth = pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.scr;
		break;
	case 3:
		/* ABR->MCR */
		bandwidth = pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.mcr;
		break;
	case 4:
		/* UBR--no bandwidth, so do nothing here */
		break;
	default:
		oms_atm_pvx_conf_error ("Invalid QoS Class Specified", OPC_NIL, OPC_NIL);
		}
	
	FRET (bandwidth);
	}

static int
atm_pvx_conf_vc_ends_compare (const AmsT_VC_End *one_vc_end_ptr, const AmsT_VC_End *other_vc_end_ptr)
	{ 
	/* This function is used to insert VC ends data structures   */
	/* in order in a list. Each VC end will contain information  */
	/* which identifies it uniquely as stitching point: (node    */
	/* objid, port_name, vpi, vci) - the order of this 4-tuple   */
	/* is the order of comparison: first ordering by node objid, */
	/* then within same node objids, by port names etc. Thus at  */
	/* the end, the entries having the same 4-tuple will be next */
	/* to each other. At the same time, the entries with the     */
	/* the same 4-tuple represent the VC ends that stitch. This  */
	/* property is exploited to find paths composed of subsequent*/
	/* stitched VCs. 											 */
	FIN (atm_pvx_conf_vc_ends_compare ()); 
	
	if (one_vc_end_ptr->stitch_id.node_objid < other_vc_end_ptr->stitch_id.node_objid)
		{
		FRET (1); 
		}
	else if (one_vc_end_ptr->stitch_id.node_objid > other_vc_end_ptr->stitch_id.node_objid)
		{
		FRET (-1); 
		}
	else
		{
		if (strcmp(one_vc_end_ptr->stitch_id.port_name, other_vc_end_ptr->stitch_id.port_name) <0)
			{
			FRET (1); 
			}
		else if (strcmp(one_vc_end_ptr->stitch_id.port_name, other_vc_end_ptr->stitch_id.port_name) >0)
			{
			FRET (-1); 
			}
		else
			{
			if (one_vc_end_ptr->stitch_id.vpi < other_vc_end_ptr->stitch_id.vpi)
				{
				FRET (1); 
				}
			else if (one_vc_end_ptr->stitch_id.vpi > other_vc_end_ptr->stitch_id.vpi)
				{
				FRET (-1); 
				}
			else
				{
				if (one_vc_end_ptr->stitch_id.vci < other_vc_end_ptr->stitch_id.vci)
					{
					FRET (1); 
					}
				else if (one_vc_end_ptr->stitch_id.vci > other_vc_end_ptr->stitch_id.vci)
					{
					FRET (-1); 
					}
				else
					{
					FRET (0); 
					}
				}
			}
		}	
	}

static int
oms_atm_pvx_conf_compare (const void *value1, const void *value2)
	{
	AmsT_PVX_Desc*		pvx_sort_ptr = OPC_NIL;
	AmsT_PVX_Desc*		pvx_element_ptr = OPC_NIL;
	int 				rpriority;
	int 				diff_rank = 0;
	int 				rsort = 5;
	int 				rnew = 5;
	int 				rq = 0;
	double 				rnewband = 0;
	double 				rsortband = 0;
	int 				rcount1 = 0;
	
	/** This function compares two elements and sorts them	**/
	/** based on the demand sequencing						**/
	FIN (oms_atm_pvx_conf_compare (<args>));
	
	/* Cast the value1 and value2 to pvx_sort_ptr and pvx_element_ptr */
	pvx_sort_ptr	= (AmsT_PVX_Desc*) value1;
	pvx_element_ptr	= (AmsT_PVX_Desc*) value2;
	
	/* We first compare the start time which is first priority        	*/
	/* rpriority is used to indicate whether the one we want to       	*/
	/* has higher priority (1). diff_rank is used to indicate         	*/
	/* if they have same rank										  	*/
	rpriority = ( pvx_element_ptr->pvx_start_time < pvx_sort_ptr->pvx_start_time );
	diff_rank = ( pvx_element_ptr->pvx_start_time != pvx_sort_ptr->pvx_start_time );
   
	/* We will do more comparison only if they have same start time		*/
	if(pvx_element_ptr->pvx_start_time == pvx_sort_ptr->pvx_start_time)
		{
		
		/* The number of comparison we need to make is the number of	*/
		/* creteria rank specifed (number_of_spvx_rank)					*/
		for(rcount1 = 0; rcount1 < number_of_spvx_rank; rcount1++)
			{
			/* Reset the variables										*/
			diff_rank = 0;
			rsort = 5;
			rnew = 5;
			rq = 0;
			rnewband = 0;
			rsortband = 0;						   
			
			/* Following is used to process each creteria  in the 		*/
			/* creteria rank											*/
			switch (spvx_preference_rank [rcount1])
				{
				case 1:
				
				/* This is for reserved bandwidth comparison			*/
					{
					
					/* Quit if reserved bandwidth comparison method is 	*/
					/* not specifed										*/
					if (spvx_order_bandwidth == 0)
						break;
					
					/* In order to compare, we need get bandwidth first	*/
					rsortband = oms_atm_pvx_conf_bandwidth_obtain(pvx_sort_ptr);
					rnewband = oms_atm_pvx_conf_bandwidth_obtain(pvx_element_ptr);
					
					/* Check the bandwidth allocation priority and 		*/
					/*compare them 										*/
					if (spvx_order_bandwidth == 1)
						
						/* If lowest bandwidth is processed first and	*/
						/* rnewband < rsortband, the the new one has 	*/
						/* higher priority								*/
						rpriority = (rnewband < rsortband);
					else 
						rpriority = (rnewband > rsortband);
					
					/* differ_rank 1 if they have different bandwidth	*/
					/* If differ_rank is 1, we don't need to continue	*/
					/* more comparison.									*/
					diff_rank = (rnewband != rsortband);
					
					break;
					}
					
				case 2:
					{
					
					/* This case is to compare the connection weight	*/
					rpriority = (pvx_element_ptr->pvx_connection_weight > pvx_sort_ptr->pvx_connection_weight);
					diff_rank = (pvx_element_ptr->pvx_connection_weight != pvx_sort_ptr->pvx_connection_weight);
					
					break;
					}
					
				case 3:
					{
					
					/* This case is for QoS comparison					*/
					/* We first get the QoS of the one already in the	*/
					/* list												*/
					for(rq = 0; rq < number_of_qos_rank; rq++)
						{
						if (spvx_qos_rank [rq] == pvx_sort_ptr->pvx_qos_class)
							rsort = rq;										
						}
					
					/* Now we get the QoS of the one we want to insert	*/
					for (rq = 0; rq < number_of_qos_rank; rq++)
						{
						if (spvx_qos_rank [rq] == pvx_element_ptr->pvx_qos_class)
							rnew = rq;									
						}
					
					/* Compare them										*/
					 rpriority = (rnew < rsort);
					 diff_rank = (rnew != rsort);
					 
					 break;
					 }
					
				case 4:
					{
					
					/* This is for SPVX type preference	comparison		*/
					/* We will only do such comparison when the SPVX	*/
					/* preference is specified							*/
					if (spvx_order_pvx >0)
						{
						
						/* Compare them here							*/
						rpriority = ((spvx_order_pvx == 1) && (pvx_element_ptr->spvx_type > pvx_sort_ptr->spvx_type)) || 
									((spvx_order_pvx == 2) && (pvx_element_ptr->spvx_type < pvx_sort_ptr->spvx_type));
						diff_rank = (pvx_element_ptr->spvx_type != pvx_sort_ptr->spvx_type);
						}
					
					break;
					}
					
				default:
					{
					oms_atm_pvx_conf_error ("Invalid Criteria Ranking input", OPC_NIL, OPC_NIL);
					}
				}/* End of switch */
			
			/* If Diff_rank = 1 we don't need more comparison			 */
			if (diff_rank)
				break;
			
			}/* End of for loop */
		
		}/* End of if */
					
	/* Return comparison result											 */
	if(diff_rank) 
		FRET ((rpriority == 1) ? -1:1);
	
	FRET (0);
	}

static void
oms_atm_spvx_reports_parse ()
	{
	Objid			vc_reports_objid, vc_reports_child_objid;
	Boolean			vc_routes_report_flag = OPC_FALSE;
	Boolean			spvx_routed_conn_report_flag = OPC_FALSE;
	Boolean			spvx_unrouted_conn_report_flag = OPC_FALSE;
	Boolean			vc_record_route_flag = OPC_FALSE;
	
	/** This function sets the report values	**/
	/** in the global definition.				**/
	FIN (oms_atm_spvx_reports_parse (void));
	
	op_ima_obj_attr_get (my_id, "ATM VC Reports", &vc_reports_objid);
	vc_reports_child_objid = op_topo_child (vc_reports_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the ATM VC Routes Report	*/
	op_ima_obj_attr_get (vc_reports_child_objid, "ATM VC Routes", &vc_routes_report_flag);
	
	/* Get the ATM Routed Connections Report	*/
	op_ima_obj_attr_get (vc_reports_child_objid, "SPVX Routed Connections", &spvx_routed_conn_report_flag);
	
	/* Get the ATM Unrouted Connections Report	*/
	op_ima_obj_attr_get (vc_reports_child_objid, "SPVX Unrouted Connections", &spvx_unrouted_conn_report_flag);
	
	/* Get the Record Route Option	*/
	op_ima_obj_attr_get (vc_reports_child_objid, "ATM VC Record Routes", &vc_record_route_flag);
	
	/* Set the flags in the global definition file	*/
	ams_atm_vc_routes_export_set (vc_routes_report_flag);
	ams_atm_spvx_routed_conn_export_set (spvx_routed_conn_report_flag);
	ams_atm_spvx_unrouted_conn_export_set (spvx_unrouted_conn_report_flag);
	ams_atm_record_routes_set (vc_record_route_flag);
	
	FOUT;
	}

static void
oms_atm_pvx_add_jitter (void)
	{
	int					num_pvx_confs, i;
	double				jitter_range;
	AmsT_PVX_Desc*		pvx_element_ptr = OPC_NIL;
	
	/** This function adds a jitter to the	**/
	/** SPVx connection start time. The 	**/
	/** jitter is increasing to accomodate	**/
	/** demand sequencing					**/
	FIN (oms_atm_pvx_add_jitter (void));
	
	/* Initialize the number of VC's configured	*/
	num_pvx_confs = op_prg_list_size (pvx_list_ptr);
	
	/* Jitter outcome range	*/
	jitter_range = spvx_start_time_spread/num_pvx_confs;

	/* Search through the PVX list and obtain the	*/
	/* source node name								*/
	for (i = 0; i < num_pvx_confs; i++)
		{
		/* Access the ith element of the PVX list	*/
		pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_list_access (pvx_list_ptr, i);
		
		/* The jitter is increasing with each connection	*/
		/* to accomodate demand sequencing to conform to 	*/
		/* the order of the demand sequence.				*/
		spvx_start_time_jitter += op_dist_uniform (jitter_range);
		
		pvx_element_ptr->pvx_start_time += spvx_start_time_jitter;
		}
	
	FOUT;
	}
	
	
static void
oms_atm_spvx_demand_seq_parse ()
	{
	Objid					spvx_child_objid;
	
	Objid					spvx_setup_preference_id;
	Objid					spvx_child2_objid;
	
	Objid					spvx_setup_ordering_id;
	
	Objid					spvx_child3_qos_objid;
	
	Objid					spvx_child3_rank_objid;
	
	Objid					spvx_qos_rank_id;
	Objid					spvx_preference_rank_id;
	int 					tmp_rank;

	
	/** This function obtains the SPVX configuration and 	**/
	/** SPVX Demand Sequencing from the compound attribute	**/
	/** table												**/
	FIN (oms_atm_spvx_demand_seq_parse ());
	
	/* Obtain the SPVX Demand Sequencing compound attribute ID 		*/
	op_ima_obj_attr_get (op_id_self (), "SPVX Demand Sequencing", &spvx_child_objid);
	spvx_setup_preference_id = op_topo_child (spvx_child_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Obtain the SPVC Ordering compound attribut ID	 				*/
	op_ima_obj_attr_get (spvx_setup_preference_id, "Ordering", &spvx_child2_objid);
	spvx_setup_ordering_id = op_topo_child (spvx_child2_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Obtain the SPVX QoS ranking compound attribute ID				*/
	op_ima_obj_attr_get (spvx_setup_ordering_id, "QoS Criteria", &spvx_child3_qos_objid);
	
	/* Obtain the SPVX Reserved Bandwidth creteria						*/
	op_ima_obj_attr_get (spvx_setup_ordering_id, "Reserved Bandwidth Criteria", &spvx_order_bandwidth);
	
	/* Obtain the PVX ordering. 0: disabled, 1: pvp first, 2: pvx first */
	op_ima_obj_attr_get (spvx_setup_ordering_id, "SPVX Criteria", &spvx_order_pvx);
	
	/* Obtain the creteria ranking compound child id 					*/
	op_ima_obj_attr_get (spvx_setup_ordering_id, "Criteria Ranking", &spvx_child3_rank_objid);
	
	/* Obtain the SPVX QoS ranking compound attribute ID and ranks		*/
	spvx_qos_rank_id = op_topo_child (spvx_child3_qos_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (spvx_qos_rank_id, "First Preference",  &tmp_rank);
	
	/* Set number of qos rank to 0 at the beginning						*/
	number_of_qos_rank = 0;
	if (tmp_rank != -1)
		/* If the rank is not -1, we put it in our arry and increase number of ranks by 1	*/
		spvx_qos_rank [number_of_qos_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_qos_rank_id, "Second Preference", &tmp_rank);
	if (tmp_rank != -1)
		spvx_qos_rank [number_of_qos_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_qos_rank_id, "Third Preference",  &tmp_rank);
	if (tmp_rank != -1)
		spvx_qos_rank [number_of_qos_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_qos_rank_id, "Fourth Preference", &tmp_rank);
	if (tmp_rank != -1)
		spvx_qos_rank [number_of_qos_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_qos_rank_id, "Fifth Preference",  &tmp_rank);	
	if (tmp_rank != -1)
		spvx_qos_rank [number_of_qos_rank++] = tmp_rank;

	/* Obtain the SPVX criteria ranking compound attribute ID and ranks	*/
	spvx_preference_rank_id = op_topo_child (spvx_child3_rank_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (spvx_preference_rank_id, "First Preference",  &tmp_rank);
	number_of_spvx_rank = 0;
	if (tmp_rank != 0)
		/* If the rank is not 0, we put it in our arry and increase number of ranks	by 1*/
		spvx_preference_rank [number_of_spvx_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_preference_rank_id, "Second Preference", &tmp_rank);
	if (tmp_rank != 0)
		spvx_preference_rank [number_of_spvx_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_preference_rank_id, "Third Preference",  &tmp_rank);
	if (tmp_rank != 0)
		spvx_preference_rank [number_of_spvx_rank++] = tmp_rank;
	op_ima_obj_attr_get (spvx_preference_rank_id, "Fourth Preference", &tmp_rank);
	if (tmp_rank != 0)
		spvx_preference_rank [number_of_spvx_rank++] = tmp_rank;
			
	FOUT;
	}

static void
oms_atm_pvx_conf_data_file_read ()
	{
	char					pvx_filename[128];
	int						num_pvx_confs;
	char*					pvx_conf_entry;
	List*					pvx_conf_entry_list;
	int						num_fields, i;
	AmsT_Traf_Parms*		traf_parms_ptr;
	AmsT_QoS_Parms*			qos_parms_ptr;
	AmsT_PVX_Desc*			pvx_element_ptr;
	List*					pvx_conf_list;
	Boolean					read_in_status = OPC_COMPCODE_FAILURE;

	/** This function reads in a gdf file that contains pvx	**/
	/** information. Parsed information is stored in a pvx	**/
	/** element and saved in the global pvx list. If both	**/
	/** the compound attribute and the gdf file are 		**/
	/** used, the pvx's list contains both the entries		**/
	FIN (oms_atm_pvx_conf_data_file_read ());

	/* Read in the gdf file name */
	op_ima_obj_attr_get (op_id_self (), "SPVX Configuration File", pvx_filename);

	/* Make sure the file exists.	*/
	if (strcmp (pvx_filename, "NOT_USED") != 0)
		{
		/* Read in pvxs specified in the file.		*/
		pvx_conf_list = op_prg_gdf_read (pvx_filename);
		if (pvx_conf_list == OPC_NIL)
			{
			oms_atm_pvx_conf_error ("Invalid SPVX configuration file encountered",
				"Ensure that the filename specified is a valid file", OPC_NIL);
			}

		/* Count the number of pvx Configurations.	*/
		num_pvx_confs = op_prg_list_size (pvx_conf_list);

		/* Read in each entry in the list.			*/
		for (i=0; i < num_pvx_confs; i++)
			{
			/*	Obtain the ith configuration entry.	*/
			pvx_conf_entry = (char *) op_prg_list_access (pvx_conf_list, i);

			/* Decompose the entry into its individual components.	*/
			pvx_conf_entry_list = op_prg_str_decomp (pvx_conf_entry, ",");

			/* Make sure the proper number of fields exist before attempting to	*/
			/* each individual field.											*/
			num_fields = op_prg_list_size (pvx_conf_entry_list);

			/* The valid number of fields are as follows :				*/
			/* Current format	->	NUMBER_OF_VALID_FIELDS				*/
			/* If num_fields is greater than NUMBER_OF_VALID_FIELDS, 	*/
			/* it is assumed that preferred route has been specified. 	*/
			if (num_fields < NUMBER_OF_VALID_FIELDS)
				{
				/* This is an invalid entry. Generate a simulation log message.				*/
				oms_atm_pvc_invalid_num_fields_log_write (num_fields, NUMBER_OF_VALID_FIELDS, i);
				}
			else
				{
				/* Allocate memory for the traffic and QoS parameters	*/
				traf_parms_ptr = (AmsT_Traf_Parms *) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
				qos_parms_ptr = (AmsT_QoS_Parms *) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
				if ((traf_parms_ptr == OPC_NIL) || (qos_parms_ptr == OPC_NIL))
					{
					oms_atm_pvx_conf_error ("Attempt to allocate memory for traffic and QoS parameters failed",
						OPC_NIL, OPC_NIL);
					}

				/* Create a structure to store the SPVX information 		*/
				pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_mem_alloc (sizeof (AmsT_PVX_Desc));
				if (pvx_element_ptr == OPC_NIL)
					{
					oms_atm_pvx_conf_error ("Attempt to allocate memory for the SPVx element failed",
						OPC_NIL, OPC_NIL);
					}

				read_in_status = oms_atm_pvx_conf_read_in_fields (num_fields, pvx_conf_entry_list, 
															traf_parms_ptr, qos_parms_ptr, 
															pvx_element_ptr, i, &max_spvx_start_time);

				if (read_in_status == OPC_COMPCODE_SUCCESS)
					{
					/* Insert the pvx to the end of list	*/
					op_prg_list_insert_sorted (pvx_list_ptr, pvx_element_ptr, oms_atm_pvx_conf_compare);
					}
				else
					op_prg_mem_free (pvx_element_ptr);
				}
			}
		}


	FOUT;
	}

static Compcode
oms_atm_pvx_conf_read_in_fields (int num_fields, List* pvx_conf_entry_list,
	AmsT_Traf_Parms* traf_parms_ptr, AmsT_QoS_Parms* qos_parms_ptr,
	AmsT_PVX_Desc* pvx_element_ptr, int pvc_id, double* max_start_time)
	{
	char*					temp_source_node_name = OPC_NIL;
	char*					temp_dest_node_name = OPC_NIL;
	Boolean					src_dest_are_valid = OPC_FALSE;
	Objid					source_node_objid;
	Objid					dest_node_objid;
	AmsT_PVX_Endpoint_Info	src_endpoint_info;
	AmsT_PVX_Endpoint_Info	dest_endpoint_info;
	AmsT_Traf_Contract*		traf_cont_ptr = OPC_NIL;
	int						qos_class = OPC_INT_UNDEF;
	char*					qos_class_string = OPC_NIL;
	char*					input_string = OPC_NIL;
	char					str0[128];
	char*					cnxn_name = OPC_NIL;
	char*					spvx_desc = OPC_NIL;
	int						connection_weight = 0;
	char					in_char_name [256] = "default";
	char					out_char_name [256] = "default";
	int						i, j, no_nodes_in_pref_rte = 0;
	char*					pref_rte_node = OPC_NIL;
	char*					pref_rte_node_name = OPC_NIL;
	char*					pref_rte_port_name = OPC_NIL;
	List*					pref_rte_list_ptr = OPC_NIL;
	List*					temp_pref_rte_list_ptr = OPC_NIL;
	List*					pref_rte_node_info_list_ptr = OPC_NIL;
	AmsT_Pref_Node			*pref_rte_node_ptr = OPC_NIL; 
	char*					error_str = OPC_NIL;
	
	/** This function parses individual fields of a single	**/
	/** line from the GDF file and stores the fields into	**/
	/** the requested variables								**/
	FIN (oms_atm_pvx_conf_read_in_fields ());

	/* The first field would be connection name			*/
	cnxn_name = (char*) op_prg_list_access (pvx_conf_entry_list, CONNECTION_NAME_FD_INDEX);

	/* Read the source node name	*/
	temp_source_node_name = (char*) op_prg_list_access (pvx_conf_entry_list, SOURCE_NODE_FD_INDEX);
	
	/* Read in the destination node name */
	temp_dest_node_name = (char*) op_prg_list_access (pvx_conf_entry_list, DEST_NODE_FD_INDEX);
	
	/* Read the connection description	*/
	spvx_desc = (char*) op_prg_list_access (pvx_conf_entry_list, CONNECTION_DESCR_FD_INDEX);

	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		sprintf (str0, "Reading Source (%s) Destination (%s) pair (From File)", 
						temp_source_node_name, temp_dest_node_name);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* Verify if the source and destination are valid			*/
	src_dest_are_valid = oms_atm_pvx_conf_verify_src_dest (cnxn_name, temp_source_node_name, 
		temp_dest_node_name, &source_node_objid, &dest_node_objid,
	  	&src_endpoint_info, &dest_endpoint_info, CONN_TYPE_SPVX, &error_str);

	/* If the source and destination are invalid, write a log 	*/
	/* message and ignore this PVX entry						*/
	if (!src_dest_are_valid)
		{
		/* Deallocate the PVC element pointer so that it will	*/
		/* not be inserted in the main PVC list					*/
		op_prg_mem_free (pvx_element_ptr);
		pvx_element_ptr = OPC_NIL;

		/* Print some debugging information */
		/* Issue a notification log indicating that the PVC		*/
		/* was invalid and is being ignored						*/
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "Source (%s) Destination (%s) pair is an invalid entry", temp_source_node_name, temp_dest_node_name);
			op_prg_odb_print_minor (str0, "Ignoring PVC entry", OPC_NIL);
			}

		oms_atm_pvx_invalid_src_dest_log_write (temp_source_node_name, temp_dest_node_name, pvc_id, error_str);

		/* Free the memory allocated to the error string		*/
		op_prg_mem_free (error_str);
	
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* The source and destination are valid. 								*/
	/* The source and destination are valid. 								*/
	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		sprintf (str0, "Source (%s) Destination (%s) pair is a valid entry", 
			temp_source_node_name, temp_dest_node_name);
		op_prg_odb_print_minor (str0, OPC_NIL);
		}

	/* Obtain the traffic contract parameters' values.	*/
	/* Read in the requested QoS category */
	qos_class_string = (char*) op_prg_list_access (pvx_conf_entry_list, QOS_FD_INDEX);
	ams_qos_class_char_to_index_convert (qos_class_string, &qos_class);

	/* Read in the incoming PCR value	*/
	traf_parms_ptr->in_pcr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, IN_PCR_FD_INDEX));

	/* Convert Incoming PCR from Mbps to cells/sec */
	traf_parms_ptr->in_pcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing PCR value	*/
	traf_parms_ptr->out_pcr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, OUT_PCR_FD_INDEX));

	/* Convert Outgoing PCR from Mbps to cells/sec */
	traf_parms_ptr->out_pcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the CDVT value			*/
	traf_parms_ptr->cdvt = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, CDVT_FD_INDEX));

	/* Read in the incoming MCR value	*/
	traf_parms_ptr->in_mcr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, IN_MCR_FD_INDEX));
		
	/* Convert Incoming MCR from Mbps to cells/sec */
	traf_parms_ptr->in_mcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing MCR value	*/
	traf_parms_ptr->out_mcr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, OUT_MCR_FD_INDEX));

	/* Convert Outgoing MCR from Mbps to cells/sec */
	traf_parms_ptr->out_mcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the incoming SCR value	*/
	traf_parms_ptr->in_scr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, IN_SCR_FD_INDEX));

	/* Convert Incoming SCR from Mbps to cells/sec */
	traf_parms_ptr->in_scr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing SCR value	*/
	traf_parms_ptr->out_scr = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, OUT_SCR_FD_INDEX));

	/* Convert Outgoing SCR from Mbps to cells/sec */
	traf_parms_ptr->out_scr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the incoming MBS value	*/
	traf_parms_ptr->in_mbs = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, IN_MBS_FD_INDEX));

	/* Read in the outgoing MBS value	*/
	traf_parms_ptr->out_mbs = atof ((const char*) op_prg_list_access (pvx_conf_entry_list, OUT_MBS_FD_INDEX));

	/* Read in the incoming ppCDV QoS parameter	*/
	input_string = (char*) op_prg_list_access (pvx_conf_entry_list, IN_PPCDV_FD_INDEX);
	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_ppCDV (&qos_parms_ptr->in_ppCDV, qos_class);
		}
	else 
		{
		qos_parms_ptr->in_ppCDV = atof (input_string);
		}

	/* Read in the outgoing ppCDV QoS parameter	*/
	input_string= (char *) op_prg_list_access (pvx_conf_entry_list, OUT_PPCDV_FD_INDEX);
	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_ppCDV (&qos_parms_ptr->out_ppCDV, qos_class);
		}
	else 
		{
		qos_parms_ptr->out_ppCDV = atof (input_string);
		}

	/* Read in the incoming maxCTD QoS parameter	*/
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, IN_MAXCTD_FD_INDEX);
	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_maxCTD (&qos_parms_ptr->in_maxCTD, qos_class);
		}
	else 
		{
		qos_parms_ptr->in_maxCTD = atof (input_string);
		}

	/* Read in the outgoing maxCTD QoS parameter	*/
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, OUT_MAXCTD_FD_INDEX);

	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_maxCTD (&qos_parms_ptr->out_maxCTD, qos_class);
		}
	else 
		{
		qos_parms_ptr->out_maxCTD = atof (input_string);
		}

	/* Read in the incoming CLR QoS parameter	*/
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, IN_CLR_FD_INDEX);
	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_CLR (&qos_parms_ptr->in_CLR, qos_class);
		}
	else 
		{
		qos_parms_ptr->in_CLR = atof (input_string);
		}

	/* Read in the outgoing CLR QoS parameter	*/
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, OUT_CLR_FD_INDEX);
	if (!strcmp (input_string, "default"))
		{
		oms_atm_pvx_conf_obtain_default_CLR (&qos_parms_ptr->out_CLR, qos_class);
		}
	else 
		{
		qos_parms_ptr->out_CLR = atof (input_string);
		}
	
	/* Read in the AAL Type */
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, AAL_TYPE_FD_INDEX);
	
	if (!strcmp (input_string, "AAL1"))
		{
		pvx_element_ptr->pvx_aal_type = AMSC_AAL_1;
		}	
	else if (!strcmp (input_string, "AAL2"))
		{
		pvx_element_ptr->pvx_aal_type = AMSC_AAL_2;
		}
	else if (!strcmp (input_string, "AAL34"))
		{
		pvx_element_ptr->pvx_aal_type = AMSC_AAL_34;
		}
	else if (!strcmp (input_string, "AAL5"))
		{
		pvx_element_ptr->pvx_aal_type = AMSC_AAL_5;
		}
	else
		{
		/* Warn the user about unsupported AAL Type */
		sprintf (str0, "AAL Type %s is not supported for SPVx between %s and %s", 
			input_string, temp_source_node_name, temp_dest_node_name);
			
		oms_atm_pvx_conf_warn  (str0, "Forcing this SPVx specification to use AAL5 as default", OPC_NIL);
			
		/* Forcing the attribute to use AAL5 as other AALs cannot be selected */
		pvx_element_ptr->pvx_aal_type = AMSC_AAL_5;
		}
	
	/* Read in the start time of the SPVx	*/
	pvx_element_ptr->pvx_start_time = atof ((const char *) op_prg_list_access (pvx_conf_entry_list, START_TIME_FD_INDEX));
	
	if (*max_start_time < pvx_element_ptr->pvx_start_time) 
		*max_start_time = pvx_element_ptr->pvx_start_time; 
	
	/* Read in the Deletion time of the SPVx	*/
	pvx_element_ptr->pvx_stop_time = atof ((const char *) op_prg_list_access (pvx_conf_entry_list, DELETION_TIME_FD_INDEX));
	
	/* If the number of fields is equal to NUMBER_OF_VALID_FIELDS,		*/
	/* no preferred routes	have been specified.  						*/
	/* If the number of fields is greater than NUMBER_OF_VALID_FIELDS,	*/
	/* preferred routes	have been specified.							*/
	if (num_fields >= NUMBER_OF_VALID_FIELDS)
		{
		/* Read connection weight 								*/
		connection_weight = atoi ((const char*) op_prg_list_access (pvx_conf_entry_list, CONNECTION_WEIGHT_FD_INDEX));

		if (connection_weight < 0)
			{
			/* Forcing this Connection Weight to be 0	*/
			connection_weight = 0;
				
			/* Warn the user about negative connection weight and use 0 by default */
			sprintf (str0, "Connection Weight has to be a non-negative integer.");
			oms_atm_pvx_conf_warn (str0, "Forcing this Connection Weight to be 0", OPC_NIL);
			}
			
		/* Read in the Incoming PCR value for CLP=0 traffic.	*/
		/* Default uses the incoming PCR for aggregate traffic.	*/
		input_string = (char *) op_prg_list_access (pvx_conf_entry_list, IN_PCR_CLP0_FD_INDEX);
		if (!strcmp (input_string, "default"))
			traf_parms_ptr->in_pcr0 = traf_parms_ptr->in_pcr;
		else 
			traf_parms_ptr->in_pcr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

		/* Read in the Outgoing PCR value for CLP=0 traffic.	*/
		/* Default uses the outgoing PCR for aggregate traffic.	*/
		input_string= (char *) op_prg_list_access (pvx_conf_entry_list, OUT_PCR_CLP0_FD_INDEX);

		if (!strcmp (input_string, "default"))
			traf_parms_ptr->out_pcr0 = traf_parms_ptr->out_pcr;
		else 
			traf_parms_ptr->out_pcr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

		/* Read in the Incoming SCR value for CLP=0 traffic.	*/
		/* Default uses the incoming SCR for aggregate traffic.	*/
		input_string= (char *) op_prg_list_access (pvx_conf_entry_list, IN_SCR_CLP0_FD_INDEX);

		if (!strcmp (input_string, "default"))
			traf_parms_ptr->in_scr0 = traf_parms_ptr->in_scr;
		else 
			traf_parms_ptr->in_scr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

		/* Read in the Outgoing SCR value for CLP=0 traffic.	*/
		/* Default uses the outgoing SCR for aggregate traffic.	*/
		input_string= (char *) op_prg_list_access (pvx_conf_entry_list, OUT_SCR_CLP0_FD_INDEX);
		if (!strcmp (input_string, "default"))
			traf_parms_ptr->out_scr0 = traf_parms_ptr->out_scr;
		else 
			traf_parms_ptr->out_scr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;
		
		/* Read in the Incoming MBS value for CLP=0 traffic.	*/
		/* Default uses the incoming MBS for aggregate traffic.	*/
		input_string= (char *) op_prg_list_access (pvx_conf_entry_list, IN_MBS_CLP0_FD_INDEX);
		if (!strcmp (input_string, "default"))
			traf_parms_ptr->in_mbs0 = traf_parms_ptr->in_mbs;
		else 
			traf_parms_ptr->in_mbs0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

		/* Read in the Outgoing MBS value for CLP=0 traffic.	*/
		/* Default uses the outgoing MBS for aggregate traffic.	*/
		input_string= (char *) op_prg_list_access (pvx_conf_entry_list, OUT_MBS_CLP0_FD_INDEX);
		if (!strcmp (input_string, "default"))
			traf_parms_ptr->out_mbs0 = traf_parms_ptr->out_mbs;
		else 
			traf_parms_ptr->out_mbs0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;
		
		/* Read in the Characteristic Names for the SPVx*/
		strcpy (in_char_name, (const char *)op_prg_list_access (pvx_conf_entry_list, PVX_IN_CHAR_NAME_FD_INDEX));
		strcpy (out_char_name, (const char *)op_prg_list_access (pvx_conf_entry_list, PVX_OUT_CHAR_NAME_FD_INDEX));
		
		/* Check if Outgoing characteristic name is Default 	*/
		if (!strcmp (out_char_name, "default"))
			strcpy (out_char_name, "Default");

		/* Default Incoming is Same as Outgoing 				*/
		if (!strcmp (in_char_name, "default"))
			strcpy (in_char_name, out_char_name);
		
		/* If the Ingress Port is set to default, no port configuration	*/
		/* will be performed at the Source. 							*/
		input_string = 	(char *) op_prg_list_access (pvx_conf_entry_list, INGRESS_PORT_FD_INDEX);
		if (strcmp (input_string, "default") == 0)
			{
			sprintf (pvx_element_ptr->source_port_name, "Unassigned");
			pvx_element_ptr->source_vpi = -1;
			pvx_element_ptr->source_vci = -1;
			}
		else
			{
			strcpy (pvx_element_ptr->source_port_name, input_string);

			input_string= (char *) op_prg_list_access (pvx_conf_entry_list, INGRESS_VPI_FD_INDEX);
			pvx_element_ptr->source_vpi = atoi (input_string);

			input_string= (char *) op_prg_list_access (pvx_conf_entry_list, INGRESS_VCI_FD_INDEX);
			pvx_element_ptr->source_vci = atoi (input_string);
			}
		
		/* If the Egress Port is set to default, no port configuration	*/
		/* will be performed at the Destination. 						*/
		input_string = 	(char *) op_prg_list_access (pvx_conf_entry_list, EGRESS_PORT_FD_INDEX);
		if (strcmp (input_string, "default") == 0)
			{
			sprintf (pvx_element_ptr->dest_port_name, "Unassigned");
			pvx_element_ptr->dest_vpi = -1;
			pvx_element_ptr->dest_vci = -1;
			}
		else
			{
			strcpy (pvx_element_ptr->dest_port_name, input_string);

			input_string= (char *) op_prg_list_access (pvx_conf_entry_list, EGRESS_VPI_FD_INDEX);
			pvx_element_ptr->dest_vpi = atoi (input_string);

			input_string= (char *) op_prg_list_access (pvx_conf_entry_list, EGRESS_VCI_FD_INDEX);
			pvx_element_ptr->dest_vci = atoi (input_string);
			}
		}
	
	/* Read in the Preferred Route, if specified.	*/
	if (num_fields > PREF_RTE_START_INDEX)
		{
		pref_rte_list_ptr = op_prg_list_create ();
		no_nodes_in_pref_rte = num_fields - PREF_RTE_START_INDEX;
		
		for (i = PREF_RTE_START_INDEX; i < num_fields; i++)
			{
			pref_rte_node = (char *) op_prg_list_access (pvx_conf_entry_list, i);
				
	   		pref_rte_node_info_list_ptr = op_prg_str_decomp (pref_rte_node, ":");
			
			/* The user can specify a pre-configured preferred	*/
			/* DTL or configure one here. Check for a ":" 		*/	
			/* separator to distinguish between these two cases	*/									
			if (op_prg_list_size (pref_rte_node_info_list_ptr) == 1)
				{
				/* De-allocate memory not required anymore.	*/
				op_prg_mem_free (pref_rte_node_info_list_ptr);
				
				/* Remove whitespace */
				sscanf (pref_rte_node, "%s", str0);
					
				/* Obtain the pre-configured preferred DTL specified by the user	*/
				if ((temp_pref_rte_list_ptr = (List*) oms_data_def_entry_access ("preferred_dtl", str0)) == OPC_NIL)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (str0, "Verify that the preferred route %s has been configured in the", pref_rte_node);
						op_prg_odb_print_major  ("Invalid preferred route", str0, 
													"Preferred DTL Configuration attribute", OPC_NIL);
						}
					}
				else
					{
					/* Check if the user has already specified other nodes in the preferred DTL	*/						
					if (op_prg_list_size (pref_rte_list_ptr) > 0)
						{
						/* Print a message that the pre-configured preferred	*/
						/*  DTL will be added to the current preferred route.	*/
						sprintf (str0, "The nodes in the preferred DTL [%s]", pref_rte_node);
						op_prg_odb_print_major (str0, "will be appended to the file specified preferred route", OPC_NIL);
						}
						
					oms_atm_pvx_conf_pref_rte_copy (temp_pref_rte_list_ptr, pref_rte_list_ptr);
					}																											
				}
			else
				{
				/* User is specifying all the nodes in the preferred route	*/		
				
				if (!pref_rte_node_info_list_ptr || (op_prg_list_size (pref_rte_node_info_list_ptr) != 2))
					{
					oms_atm_pref_route_invalid_node_log_write (pref_rte_node);
					}
			
				pref_rte_node_name = (char*) op_prg_list_remove (pref_rte_node_info_list_ptr, OPC_LISTPOS_HEAD);
				pref_rte_port_name = (char*) op_prg_list_remove (pref_rte_node_info_list_ptr, OPC_LISTPOS_HEAD);			
			
				/* Check the node name to make sure that it is a valid node.		*/
				/* If not valid, write out a sim log message, and skip this entry.	*/
				if (oms_atm_pvx_conf_verify_pref_rte_node (pref_rte_node_name) == OPC_FALSE)
					{
					oms_atm_pref_route_invalid_node_log_write (pref_rte_node_name);
					continue;
					}
				
				pref_rte_node_ptr = (AmsT_Pref_Node*) op_prg_mem_alloc (sizeof (AmsT_Pref_Node));
				strcpy (pref_rte_node_ptr->pref_node_name, pref_rte_node_name);
				strcpy (pref_rte_node_ptr->pref_port_name, pref_rte_port_name);					
					
				/* Insert this into the pref_rte_list_ptr list.	*/
				op_prg_list_insert (pref_rte_list_ptr, pref_rte_node_ptr, OPC_LISTPOS_TAIL);
					
				/* De-allocate memory not required anymore.	*/
				op_prg_mem_free (pref_rte_node_info_list_ptr);
				op_prg_mem_free (pref_rte_node_name);
				op_prg_mem_free (pref_rte_port_name);	
				}
			} /* end for */
				
		/* If the pref_rte_list_ptr has no elements, de-allocate that memory.	*/
		if ((pref_rte_list_ptr == OPC_NIL) || (op_prg_list_size (pref_rte_list_ptr) < 1))
			{
			op_prg_mem_free (pref_rte_list_ptr);
			}			
		else
			{
			/* Print debugging information */
			if (op_prg_odb_ltrace_active ("dtl"))
				{						
				op_prg_odb_print_major ("Preferred Route: ", OPC_NIL);
				
				no_nodes_in_pref_rte = op_prg_list_size (pref_rte_list_ptr);
				
				for (j = 0; j < no_nodes_in_pref_rte; j++)
					{				  
					pref_rte_node_ptr = (AmsT_Pref_Node*) op_prg_list_access (pref_rte_list_ptr, j);							
					sprintf (str0, "\t Node %s \t Port %s", pref_rte_node_ptr->pref_node_name, 
						pref_rte_node_ptr->pref_port_name);
					op_prg_odb_print_major (str0, OPC_NIL);
					}
				}
			}		  	
		} /* if (num_fields > PREF_RTE_START_INDEX) */
		
	/* Verify the input traffic parameters and terminate the	*/
	/* simulation if any of the entries are invalid				*/
	ams_tm_verify_traffic_parameters (qos_class_string, traf_parms_ptr->cdvt, 
		traf_parms_ptr->in_pcr0, traf_parms_ptr->in_pcr, traf_parms_ptr->out_pcr0, 
		traf_parms_ptr->out_pcr, traf_parms_ptr->in_mcr, traf_parms_ptr->out_mcr, 
		traf_parms_ptr->in_scr0, traf_parms_ptr->in_scr, traf_parms_ptr->out_scr0, 
		traf_parms_ptr->out_scr, traf_parms_ptr->in_mbs0, traf_parms_ptr->in_mbs, 
		traf_parms_ptr->out_mbs0, traf_parms_ptr->out_mbs,
		qos_parms_ptr->in_CLR, qos_parms_ptr->out_CLR);

	pvx_element_ptr->source_node_objid 	= source_node_objid;
	pvx_element_ptr->source_atm_address = src_endpoint_info.atm_addr;
	pvx_element_ptr->source_minor_port 	= src_endpoint_info.minor_port;
	pvx_element_ptr->dest_node_objid 	= dest_node_objid;
	pvx_element_ptr->dest_atm_address 	= dest_endpoint_info.atm_addr;
	pvx_element_ptr->dest_minor_port 	= dest_endpoint_info.minor_port;
	pvx_element_ptr->pvx_qos_class 		= qos_class;
	pvx_element_ptr->pvx_qos_parms_ptr 	= qos_parms_ptr;
	pvx_element_ptr->pvx_connection_weight	= connection_weight;

	/* Given the traffic parameters, create a traffic		*/
	/* contract that will be used later for setting			*/
	/* up connections										*/
	traf_cont_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
	
	/* Preferred Route list if it exists.	*/
	if (pref_rte_list_ptr != OPC_NIL)
		traf_cont_ptr->pref_rte_list_ptr = pref_rte_list_ptr;
		
	pvx_element_ptr->pvx_traffic_contract_ptr = traf_cont_ptr;

	/* Allocate memory for the characteristic names in the traffic contract */
	traf_cont_ptr->in_char_name = (char *) op_prg_mem_alloc ((strlen (in_char_name) + 1) * sizeof (char));
	traf_cont_ptr->out_char_name = (char *) op_prg_mem_alloc ((strlen (out_char_name) + 1) * sizeof (char));
		
	/* Store them in the Traffic contract */
	strcpy (traf_cont_ptr->in_char_name, in_char_name);
	strcpy (traf_cont_ptr->out_char_name, out_char_name);
		
	/* Read in connection type which can be SPVC or SPVP */
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, SPVX_TYPE_FD_INDEX);
	
	if (!strcmp (input_string, "SPVP"))
		{
		traf_cont_ptr->pvp_connection = OPC_TRUE;
		pvx_element_ptr->spvx_type = PVP_CONNECTION;
		}
	else if (!strcmp (input_string, "SPVC"))
		{
		/* Tag this traffic contract to indicate it is a PVC. 	*/
		/* Because traffic contracts are propagated across 		*/
		/* the network, this enables us to determine at the dest*/
		/* node that this connection is a PVC.					*/
		ams_tm_traffic_contract_pvc_connection_set (traf_cont_ptr, AmsC_Conn_PVC_True);		
		traf_cont_ptr->pvp_connection = OPC_FALSE;
		pvx_element_ptr->spvx_type = PVC_CONNECTION;
		}
	else
		{
		/* Warn the user about unidentified connection type and use SPVC by default */
		sprintf (str0, "Connection Type %s is not support between %s and %s", 
											input_string, temp_source_node_name, temp_dest_node_name);
		oms_atm_pvx_conf_warn (str0, "Forcing this SPVx specification to use SPVC", OPC_NIL);

		/* Force the connection type to SPVC */
		ams_tm_traffic_contract_pvc_connection_set (traf_cont_ptr, AmsC_Conn_PVC_True);		
		traf_cont_ptr->pvp_connection = OPC_FALSE;			
		}
	
	/* Assign the elements of the PVC description						*/
	if (strcmp (cnxn_name, AMSC_SPVX_CONFIG_NOT_USED_STR) != 0)
		{
		pvx_element_ptr->pvx_traffic_contract_ptr->connection_name = prg_string_copy (cnxn_name);
		strcpy (pvx_element_ptr->spvx_name, cnxn_name);
		}
	if (strcmp (spvx_desc, AMSC_SPVX_CONFIG_NOT_USED_STR) != 0)
		{
		pvx_element_ptr->pvx_traffic_contract_ptr->connection_description = prg_string_copy (spvx_desc);
		strcpy (pvx_element_ptr->spvx_desc, spvx_desc);
		}
		
	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
oms_atm_pvx_conf_pref_dtl_comp_attr_obtain ()
	{
	Objid					pref_dtl_comp_attr_id;   
	Objid					dtl_child_objid;
	int						i, j, num_dtl_confs = 0;
	char					dtl_name [128];
	Objid					pref_rte_comp_objid;
	Objid					pref_rte_child_objid;
	int						no_nodes_in_pref_rte = 0;
	char					pref_rte_node_name [128];
	char					pref_rte_port_name [128];
	AmsT_Pref_Node*			pref_rte_node = OPC_NIL;
	List*					pref_rte_list_ptr = OPC_NIL;
	
	/** This function obtains the preferred DTL 		**/
	/** configuration from the compound attribute table	**/
	FIN (oms_atm_pvx_conf_pref_dtl_comp_attr_obtain ());

	/* Obtain the Preferred DTL configuration compound attribute ID	*/
	op_ima_obj_attr_get (op_id_self (), "Preferred DTL Configuration", &pref_dtl_comp_attr_id);

	/* Obtain the number of DTLs specified within the		*/
	/* compound attribute									*/
	num_dtl_confs = op_topo_child_count (pref_dtl_comp_attr_id, OPC_OBJTYPE_GENERIC);

	/* Parse the compound attribute table and save each		*/
	/* element into the preferred DTL database				*/
	for (i = 0; i < num_dtl_confs; i++)
		{
		/* Obtain the child object ID that represents one PVX		*/
		dtl_child_objid = op_topo_child (pref_dtl_comp_attr_id, OPC_OBJTYPE_GENERIC, i);
	
		if (dtl_child_objid == OPC_OBJID_INVALID)
			{
			oms_atm_pvx_conf_error ("Invalid Preferred DTL Attribute Object ID",
				"Ensure that the name of the attribute is: Preferred DTL Configuration", OPC_NIL);
			}    
		
		/* Obtain the name of the preferred DTL	*/
		op_ima_obj_attr_get (dtl_child_objid, "Preferred DTL Name", dtl_name);
	
		/* Get the list of preferred nodes, if set by the user.*/
		op_ima_obj_attr_get (dtl_child_objid, "Route Configuration", &pref_rte_comp_objid);
		
		pref_rte_list_ptr = op_prg_list_create ();
		no_nodes_in_pref_rte = op_topo_child_count (pref_rte_comp_objid, OPC_OBJTYPE_GENERIC);
		
		for (j = 0; j < no_nodes_in_pref_rte; j++)
			{
			pref_rte_child_objid = op_topo_child (pref_rte_comp_objid, OPC_OBJTYPE_GENERIC, j);
			if (pref_rte_child_objid == OPC_OBJID_INVALID)
				{
				oms_atm_pvx_conf_error ("Invalid entry for node name in the Preferred Route List.",
					OPC_NIL, OPC_NIL);
				continue;
				}
			
			op_ima_obj_attr_get (pref_rte_child_objid, "Node Name", pref_rte_node_name);
			op_ima_obj_attr_get (pref_rte_child_objid, "Port", &pref_rte_port_name);
			
			/* Check the node name to make sure that it is a valid node.		*/
			/* If not valid, write out a sim log message, and skip this entry.	*/			
			if ((strcmp (pref_rte_node_name, "Unassigned") == 0) || 
					(oms_atm_pvx_conf_verify_pref_rte_node (pref_rte_node_name) == OPC_FALSE))
				{
				oms_atm_pref_route_invalid_node_log_write (pref_rte_node_name);
				continue;
				}
			else 
				{
				pref_rte_node = (AmsT_Pref_Node*) op_prg_mem_alloc (sizeof (AmsT_Pref_Node));
				strcpy (pref_rte_node->pref_node_name, pref_rte_node_name);			
				strcpy (pref_rte_node->pref_port_name, pref_rte_port_name);
				
				op_prg_list_insert (pref_rte_list_ptr, pref_rte_node, OPC_LISTPOS_TAIL);
				}
			}
		
		/* Check that a valid preferred route was specified	*/
		no_nodes_in_pref_rte = op_prg_list_size (pref_rte_list_ptr);
		
		if (no_nodes_in_pref_rte < 1)
			{
			op_prg_mem_free (pref_rte_list_ptr);
			pref_rte_list_ptr = OPC_NIL;
			}
		else
			{
			/* Create a database entry for the preferred DTL */
			oms_data_def_entry_insert ("preferred_dtl", dtl_name, pref_rte_list_ptr);
			}		
		}
   
	FOUT;
	}	

							
void
oms_atm_pvx_conf_pref_rte_copy (List* pref_rte_list_ptr, List* pref_rte_list_copy_ptr)
	{
	AmsT_Pref_Node*		pref_rte_node_ptr = OPC_NIL;
	AmsT_Pref_Node*		pref_rte_node_copy_ptr = OPC_NIL;
	int					i, num_nodes_in_pref_rte;
	
	/** Copies the contents of a preferred DTL route **/
	FIN (oms_atm_pvx_conf_pref_rte_copy (pref_rte_list_ptr, pref_rte_list_copy_ptr));
	
	num_nodes_in_pref_rte = op_prg_list_size (pref_rte_list_ptr);
	
	for (i = 0; i < num_nodes_in_pref_rte; i++)
		{
		pref_rte_node_ptr = (AmsT_Pref_Node*) op_prg_list_access (pref_rte_list_ptr, i);
		
		/* Allocate memory and copy the contents of each preferred node specification */
		pref_rte_node_copy_ptr = (AmsT_Pref_Node*) op_prg_mem_alloc (sizeof (AmsT_Pref_Node));
		strcpy (pref_rte_node_copy_ptr->pref_node_name, pref_rte_node_ptr->pref_node_name);
		strcpy (pref_rte_node_copy_ptr->pref_port_name, pref_rte_node_ptr->pref_port_name);
		
		op_prg_list_insert (pref_rte_list_copy_ptr, pref_rte_node_copy_ptr, OPC_LISTPOS_TAIL);
		}
	
	FOUT;
	}

static void
oms_atm_pvx_conf_obtain_default_ppCDV (double* ppCDV, int qos_class)
	{
	/** This function obtains the default value for		**/
	/** the ppCDV parameter for various QOS categories	**/
	FIN (oms_atm_pvx_conf_obtain_default_ppcdv ());

	/* Based on the category, obtain the appropriate default */
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			*ppCDV = 10.0;
			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			*ppCDV = 10.0;
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			*ppCDV = 500.0;
			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			*ppCDV = 1000.0;
			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			*ppCDV = 1000.0;
			break;
			}
		default:
			{
			op_sim_end ("Invalid QoS class from the SPVx/PVx configuration file", OPC_NIL, OPC_NIL, OPC_NIL);
			}
		}

	FOUT;
	}

static void
oms_atm_pvx_conf_obtain_default_maxCTD (double* maxCTD, int qos_class)
	{
	/** This function obtains the default value for		**/
	/** the maxCTD parameter for various QOS categories	**/
	FIN (oms_atm_pvx_conf_obtain_default_maxCTD ());

	/* Based on the category, obtain the appropriate default */
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			*maxCTD = 200.0;
			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			*maxCTD = 200.0;
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			*maxCTD = 1000.0;
			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			*maxCTD = 5000.0;
			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			*maxCTD = 5000.0;
			break;
			}
		default:
			{
			op_sim_end ("Invalid QoS class from the SPVx/PVx configuration file", OPC_NIL, OPC_NIL, OPC_NIL);
			}
		}

	FOUT;
	}

static void
oms_atm_pvx_conf_obtain_default_CLR (double* CLR, int qos_class)
	{
	/** This function obtains the default value for		**/
	/** the CLR parameter for various QOS categories	**/
	FIN (oms_atm_pvx_conf_obtain_default_CLR ());

	/* Based on the category, obtain the appropriate default */
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			*CLR = 3.0E-07;
			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			*CLR = 3.0E-07;
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			*CLR = 1.0E-05;
			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			*CLR = 1.0E-05;
			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			*CLR = 1.0E-05;
			break;
			}
		default:
			{
			op_sim_end ("Invalid QoS class from the SPVx/PVx configuration file", OPC_NIL, OPC_NIL, OPC_NIL);
			}
		}

	FOUT;
	}


static Boolean
oms_atm_pvx_conf_verify_src_dest (const char* pvc_name, char* source_node_name, char* dest_node_name, 
	Objid* source_objid_ptr, Objid* dest_objid_ptr, AmsT_PVX_Endpoint_Info* pvx_src_ptr, 
	AmsT_PVX_Endpoint_Info* pvx_dest_ptr, int conn_type, char** error_str_ptr)
	{
	int			no_of_source_matches;
	int			no_of_dest_matches;
	int			node_count, i;
	char		temp_node_name [128];
	Objid		node_id;
	Boolean		status;

	/** This function verifies if the source and destination	**/
	/** nodes specified are valid and returns the objid of the	**/
	/** source and destination in the input variables. The		**/
	/** function returns a status flag that can be used to		**/
	/** verify if the source and destination are valid			**/
	FIN (oms_atm_pvx_conf_verify_src_dest (<args>));

	/* Obtain the total count of nodes in the network	*/
	node_count = op_topo_object_count (OPC_OBJTYPE_NDFIX);

	/* Initialize the number of matches obtained		*/
	no_of_source_matches = no_of_dest_matches = 0;

	/* Initialize the source and destination object ID's*/
	*source_objid_ptr = *dest_objid_ptr = OPC_OBJID_INVALID;

	/* Ensure that the source and destination are not	*/
	/* the same											*/
	if (!strcmp (source_node_name, dest_node_name))
		{
		/* Exit the function with a false status		*/
		/* Exit the function with a false status		*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		sprintf (*error_str_ptr, "The source and destination of this PVX are the same");
		FRET (OPC_FALSE);
		}

	/* Check if the source name is the full hierarchical*/
	/* names. If so, obtain the node object ID and		*/
	/* convert the name to a short name					*/
	if (oms_tan_name_is_heirachical (source_node_name))
		{
		/* Obtain the node object ID from the name		*/
		*source_objid_ptr = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, source_node_name);

		/* Save the short name which will be used later	*/
		/* for debugging purposes. The full hierarchical*/
		/* name is no longer necessary as the object ID	*/
		/* will be used									*/
		if (*source_objid_ptr != OPC_OBJID_INVALID)
			{
			no_of_source_matches ++;
			}
		}
	else
		{
		/* Loop through the nodes and ensure that the node	*/
		/* names are valid. Ensure that there is only one	*/
		/* object with the given name						*/
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID	*/
			node_id = op_topo_object (OPC_OBJTYPE_NDFIX, i);

			/* Obtain the node name			*/
			op_ima_obj_attr_get (node_id, "name", temp_node_name);

			/* Compare the node name with 	*/
			/* the source node name			*/
			if (!strcmp (source_node_name, temp_node_name))
				{
				/* Assign the source object ID		*/
				*source_objid_ptr = node_id;

				/* Increment the number of matches	*/
				/* for the source name				*/
				no_of_source_matches ++;
				}
			}
		}

	/* Check if the dest name is the full hierarchical	*/
	/* names. If so, obtain the node object ID and		*/
	/* convert the name to a short name					*/
	if (oms_tan_name_is_heirachical (dest_node_name))
		{
		/* Obtain the node object ID from the name		*/
		*dest_objid_ptr = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, dest_node_name);

		/* Save the short name which will be used later	*/
		/* for debugging purposes. The full hierarchical*/
		/* name is no longer necessary as the object ID	*/
		/* will be used									*/
		if (*dest_objid_ptr != OPC_OBJID_INVALID)
			{
			no_of_dest_matches ++;
			}
		}
	else
		{
		/* Loop through the nodes and ensure that the node	*/
		/* names are valid. Ensure that there is only one	*/
		/* object with the given name						*/
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID	*/
			node_id = op_topo_object (OPC_OBJTYPE_NDFIX, i);

			/* Obtain the node name			*/
			op_ima_obj_attr_get (node_id, "name", temp_node_name);

			/* Compare the node name with 	*/
			/* the destination node name	*/
			if (!strcmp (dest_node_name, temp_node_name))
				{
				/* Assign the source object ID		*/
				*dest_objid_ptr = node_id;

				/* Increment the number of matches	*/
				/* for the destination name			*/
				no_of_dest_matches ++;
				}
			}
		}

	/* Ensure that there is only one source and	*/
	/* destination with the given name and this	*/
	/* name is unique. It is possible that more	*/
	/* that one node in different subnets may	*/
	/* have the same name. Also ensure that at	*/
	/* least one source and destination exist	*/
	if ((no_of_source_matches != 1) || (no_of_dest_matches != 1))
		{
		if (conn_type == CONN_TYPE_SPVX)
			{
			/* Set the object ID's to invalid and	*/
			/* issue a failure status flag			*/
			*source_objid_ptr = OPC_OBJID_INVALID;
			*dest_objid_ptr = OPC_OBJID_INVALID;

			/* Write a warning log message since this	*/
			/* PVx entry will be ignored				*/
			oms_atm_pvx_bad_no_nodes_log_write (no_of_source_matches, no_of_dest_matches,
				source_node_name, dest_node_name);

			/* Fill in the error string					*/
			*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
			sprintf (*error_str_ptr, "   Either the source or destination node name\n"
									 "   is invalid. Refer the previous log entry\n"
								 	 "   for details.\n");
			/* Exit the function with an invalid status */
			FRET (OPC_FALSE);
			}
		else
			{
			/* PVXs do not need a source/dest. */
			FRET (OPC_TRUE);
			}
		}
	else
		{
		/* Locate the ATM layer within this node and */
		/* then attempt to get the ATM address of	 */
		/* the source and destination nodes			 */
		status = oms_atm_pvx_conf_obtain_atm_layer_address (pvc_name, *source_objid_ptr, *dest_objid_ptr, pvx_src_ptr, pvx_dest_ptr, error_str_ptr);

		/* Ensure that the return status is valid	*/
		if (status == OPC_COMPCODE_SUCCESS)
			{
			/* The specified names are valid. Return	*/
			/* with a valid status flag					*/
			FRET (OPC_TRUE);
			}
		else
			{
			/* Issue a notification log message			*/
			/* The error string would have been filled	*/
			/* in appropriately							*/
			FRET (OPC_FALSE);
			}
		}
	}

static Boolean
oms_atm_hard_pvx_verify_hop (char* circuit_name, char* node_name, int* node_objid, int* node_atm_address)
	{
	int			no_of_node_matches;
	int			node_count, i;
	char		temp_node_name [128];
	Objid		node_id;
	Boolean		status;

	/** This function verifies if the node specified is valid	**/
	/**	and returns the objid of the node in the input 			**/
	/**	variables. The function returns a status flag that can 	**/
	/**	be used to verify if the node is valid					**/
	FIN (oms_atm_hard_pvx_verify_hop (<args>));

	/* Obtain the total count of nodes in the network	*/
	node_count = op_topo_object_count (OPC_OBJTYPE_NDFIX);

	/* Initialize the number of matches obtained		*/
	no_of_node_matches = 0;

	/* Initialize the node object ID */
	*node_objid = OPC_OBJID_INVALID;

	/* Check if the node name is the full hierarchical	*/
	/* name. If so, obtain the node object ID and		*/
	/* convert the name to a short name					*/
	if (oms_tan_name_is_heirachical (node_name))
		{
		/* Obtain the node object ID from the name		*/
		*node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, node_name);

		/* Save the short name which will be used later	*/
		/* for debugging purposes. The full hierarchical*/
		/* name is no longer necessary as the object ID	*/
		/* will be used									*/
		if (*node_objid != OPC_OBJID_INVALID)
			{
			no_of_node_matches ++;
			}
		}
	else
		{
		/* Loop through the nodes and ensure that the node	*/
		/* names are valid. Ensure that there is only one	*/
		/* object with the given name						*/
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID	*/
			node_id = op_topo_object (OPC_OBJTYPE_NDFIX, i);

			/* Obtain the node name			*/
			op_ima_obj_attr_get (node_id, "name", temp_node_name);

			/* Compare the node name with 	*/
			/* the source node name			*/
			if (strcmp (node_name, temp_node_name) == 0)
				{
				/* Assign the source object ID		*/
				*node_objid = node_id;

				/* Increment the number of matches	*/
				/* for the source name				*/
				no_of_node_matches ++;
				}
			}
		}

	/* Ensure that there is only one node with the given	*/
	/* name and that this name is unique. It is possible 	*/
	/* that more that one node in different subnets may		*/
	/* have the same name. Also ensure that at least one 	*/
	/* node exist											*/
	if ((no_of_node_matches > 1) || (no_of_node_matches < 1))
		{
		/* Set the object ID to invalid and	*/
		/* issue a failure status flag		*/
		*node_objid = OPC_OBJID_INVALID;

		/* Exit the function with an invalid status */
		FRET (OPC_FALSE);
		}
	else
		{
		/* Locate the ATM layer within this node and */
		/* then attempt to get the ATM address of	 */
		/* the source and destination nodes			 */
		status = oms_atm_obtain_atm_layer_address_from_objid (*node_objid, node_atm_address, circuit_name);

		/* Ensure that the return status is valid	*/
		if (status == OPC_COMPCODE_SUCCESS)
			{
			/* The specified names are valid. Return	*/
			/* with a valid status flag					*/
			FRET (OPC_TRUE);
			}
		else
			{
			/* Issue a notification log message			*/
			FRET (OPC_FALSE);
			}
		}
	}


static Boolean
oms_atm_pvx_conf_verify_pref_rte_node (char* node_name)
	{
	int					no_of_matches = 0;
	int					i, node_count = 0;
	char				temp_node_name [128];
	Objid				node_objid;
	IpT_Rte_Module_Data	*iprmd_ptr;
	
	/** This function verifies if the node specified is a		**/
	/** valid node for specification of preferred route i.e. 	**/
	/** an ATM switch. If yes, it returns TRUE; else FALSE.		**/
	FIN (oms_atm_pvx_conf_verify_pref_rte_node (<args>));

	/* Check if the source name is the full hierarchical*/
	/* names. If so, obtain the node object ID and		*/
	/* convert the name to a short name					*/
	if (oms_tan_name_is_heirachical (node_name))
		{
		/* Obtain the node object ID from the name		*/
		node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, node_name);

		/* Get a handle to the IP module data structure	*/
		/* of this node.								*/
		iprmd_ptr = ip_support_module_data_get (node_objid);

		/* If this is an IP node, iprmd_ptr will be		*/
		/* non-NIL. If so, return false since an atm	*/
		/* switch cannot be an IP node. Ohterwise return*/
		/* true.										*/
		FRET ((Boolean) (OPC_NIL == iprmd_ptr));
		}
	else
		{
		/* Loop through the nodes and ensure that the node	*/
		/* names are valid. Ensure that there is only one	*/
		/* object with the given name						*/
		
		/* Obtain the total count of nodes in the network	*/
		node_count = op_topo_object_count (OPC_OBJTYPE_NDFIX);
		
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID	*/
			node_objid = op_topo_object (OPC_OBJTYPE_NDFIX, i);

			/* Obtain the node name			*/
			op_ima_obj_attr_get (node_objid, "name", temp_node_name);

			/* Compare the node name with 	*/
			/* the source node name			*/
			if (strcmp (node_name, temp_node_name) == 0)
				{
				/* Make sure that this node is a ATM switch.*/
				/* If the node contains the IP module, this	*/
				/* node is not an ATM switch				*/
			
				/* Get a handle to the IP module data structure	*/
				/* of this node.								*/
				iprmd_ptr = ip_support_module_data_get (node_objid);

				/* If this is an ATM switch, iprmd_ptr will be	*/
				/* NIL. If so, increment no_of_matches			*/
				if (OPC_NIL == iprmd_ptr)
					{
					/* The node does not contains an IP module	*/
					/* This is an ATM switch					*/
					no_of_matches++;
					}
				}
			}
		}

	/* Ensure that there is only one match with the given 	*/
	/* name and this name is unique. Also ensure that at 	*/
	/* least one exists.									*/
	FRET ((Boolean) (1 == no_of_matches));
	}


static Compcode
oms_atm_pvx_conf_obtain_atm_layer_address (const char* pvc_name, Objid src_node_objid, Objid dest_node_objid, 
	AmsT_PVX_Endpoint_Info* src_endpoint_ptr, AmsT_PVX_Endpoint_Info* dest_endpoint_ptr, char** error_str_ptr)
	{
	int					num_src_interfaces;
	IpT_Rte_Module_Data	*src_ip_rmd_ptr;
	IpT_Interface_Info*	src_iface_info_ptr;
	IpT_Rte_Module_Data	*dest_ip_rmd_ptr;
	IpT_Interface_Info*	dest_iface_info_ptr;
	Boolean				perform_ip_address_match_src;
	Boolean				perform_ip_address_match_dest;
	Boolean				src_intf_found = OPC_FALSE;
	Boolean				dest_intf_found = OPC_FALSE;
	int					src_intf_tbl_index, dest_intf_tbl_index;
	char				src_node_hname [OMSC_HNAME_MAX_LEN];
	char				dest_node_hname [OMSC_HNAME_MAX_LEN];

	/** This function locates the ATM layer module	**/
	/** within a node and obtains the ATM address	**/
	FIN (oms_atm_pvx_conf_obtain_atm_layer_address ());

	/* Initialize the data structures to be returned */
	src_endpoint_ptr->atm_addr 		= OPC_INT_UNDEF;
	dest_endpoint_ptr->atm_addr 	= OPC_INT_UNDEF;
	src_endpoint_ptr->minor_port 	= IPC_SUBINTF_PHYS_INTF;
	dest_endpoint_ptr->minor_port 	= IPC_SUBINTF_PHYS_INTF;
	
	/* Discover all processes registered as the ATM layer for	*/
	/* the source node											*/
	if (OPC_COMPCODE_FAILURE == oms_atm_spvx_atm_layer_discover
	   	(src_node_objid, &(src_endpoint_ptr->atm_addr)))
		{
		/* There are no ATM layers in the source node. Return	*/
		/* Failure.												*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		strcpy (*error_str_ptr, "   The Source node of this PVX is not an ATM node.\n");
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Check if the ATM address has been filled in.				*/
	if (OPC_INT_UNDEF != src_endpoint_ptr->atm_addr)
		{
		/* Set the ip_address match flag to false to indicate	*/
		/* that only one atm layer was found. Note that this	*/
		/* does not necessarily mean that we won't have to do	*/
		/* ip address matching. This node might be a router with*/
		/* a single ATM interface in which case we might still	*/
		/* have to perform IP Address matching to figure out	*/
		/* the correct subinterface to be used.					*/
		perform_ip_address_match_src = OPC_FALSE;
		}
	else
		{
		/* There are more than one ATM layers. This implies that*/
		/* the node is a router or a bridge. An IP level 		*/
		/* address matching has to be made in order to locate	*/
		/* the correct interface ATM address					*/
		perform_ip_address_match_src = OPC_TRUE;
		}

	/* Discover all processes registered as the ATM layer for	*/
	/* the destination node										*/
	if (OPC_COMPCODE_FAILURE == oms_atm_spvx_atm_layer_discover
	   	(dest_node_objid, &(dest_endpoint_ptr->atm_addr)))
		{
		/* There are no ATM layers in the source node. Return	*/
		/* Failure.												*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		strcpy (*error_str_ptr, "   The Destination node of this PVX is not an ATM node.\n");
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Check if the ATM address has been filled in.				*/
	if (OPC_INT_UNDEF != dest_endpoint_ptr->atm_addr)
		{
		/* Set the ip_address match flag to false to indicate	*/
		/* that only one atm layer was found. Note that this	*/
		/* does not necessarily mean that we won't have to do	*/
		/* ip address matching. This node might be a router with*/
		/* a single ATM interface in which case we might still	*/
		/* have to perform IP Address matching to figure out	*/
		/* the correct subinterface to be used.					*/
		perform_ip_address_match_dest = OPC_FALSE;
		}
	else
		{
		/* There are more than one ATM layers. This implies that*/
		/* the node is a router or a bridge. An IP level 		*/
		/* address matching has to be made in order to locate	*/
		/* the correct interface ATM address					*/
		perform_ip_address_match_dest = OPC_TRUE;
		}

	/* Even if we did not find multiple ATM layers in a node, we*/
	/* might have to do a ip address match on that node because	*/
	/* it might be a router with a single ATM interface and 	*/
	/* multiple subinterfaces. So look for an IP module in the	*/
	/* node irrespective of whether or not it has multiple ATM	*/
	/* layers.													*/

	/* Get a handle to the IP module data of the source node.	*/
	/* For non-IP nodes this function will return NIL.			*/
	src_ip_rmd_ptr = ip_support_module_data_get (src_node_objid);

	if (OPC_NIL != src_ip_rmd_ptr)
		{
		/* The source node has an IP module. Set the flag to	*/
		/* indicate that a Ip address match needs to be 		*/
		/* performed on the source.								*/
		perform_ip_address_match_src = OPC_TRUE;
		}
	/* If we encountered multiple ATM layers in a Non-IP node,	*/
	/* it is an error. If we encountered multiple ATM layers	*/
	/* the perform_ip_address_match_src flag will be set.		*/
	else if (perform_ip_address_match_src)
		{
		/* Write out a log message that there is no IP 			*/
		/* module in the source node.							*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		sprintf (*error_str_ptr, "   The source node of this PVX has multiple ATM layers but\n"
								     "   no IP module.\n");
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Get a handle to the IP module data of the source node.	*/
	/* For non-IP nodes this function will return NIL.			*/
	dest_ip_rmd_ptr = ip_support_module_data_get (dest_node_objid);

	if (OPC_NIL != dest_ip_rmd_ptr)
		{
		/* The destination node has an IP module. Set the flag	*/
		/* to indicate that a Ip address match needs to be 		*/
		/* performed on the destination.						*/
		perform_ip_address_match_dest = OPC_TRUE;
		}
	/* If we encountered multiple ATM layers in a Non-IP node,	*/
	/* it is an error. If we encountered multiple ATM layers	*/
	/* the perform_ip_address_match_dest flag will be set.		*/
	else if (perform_ip_address_match_dest)
		{
		/* Write out a log message that there is no IP 			*/
		/* module in the destination node.						*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		sprintf (*error_str_ptr, "   The destination node of this PVX has multiple ATM layers but\n"
								     "   no IP module.\n");
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* If we do not need to do any ip address matching, return	*/
	/* success. Just set the minot port to undefined values		*/
	/* This will be the case if the PVX is being setup between	*/
	/* two ATM switches.										*/
	if (!perform_ip_address_match_src && !perform_ip_address_match_dest)
		{
		src_endpoint_ptr->minor_port = IPC_SUBINTF_PHYS_INTF;
		dest_endpoint_ptr->minor_port = IPC_SUBINTF_PHYS_INTF;
		FRET (OPC_COMPCODE_SUCCESS);
		}

	/* The endpoints of this PVX are ip nodes. If the interfaces*/
	/* to be used are not specified by the user, we need to		*/
	/* figure them out using ip network address matching		*/

	/* If the source or destination ATM node is not				*/
	/* connected to anything, the interface tables will be		*/
	/* blank. In this case, we should not setup any PVx for		*/
	/* this destination
	*/
	if (((src_ip_rmd_ptr != OPC_NIL) && (0 == ip_rte_num_interfaces_get (src_ip_rmd_ptr))) || 
		((dest_ip_rmd_ptr != OPC_NIL) && (0 == ip_rte_num_interfaces_get (dest_ip_rmd_ptr))))
		{
		/* Issue a log message indicating that either the source*/
		/* or destination nodes are not connected at all		*/
		oms_atm_pvx_not_connected_log_write (src_node_objid, dest_node_objid);
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		sprintf (*error_str_ptr, "   Either the source or the destination of this PVX\n"
							     "   is not connected to any other node.\n");
		
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Loop through the all the subinterfaces of the source and	*/
	/* look for one that is configured to be attached to this	*/
	/* PVC.														*/
	
	if (src_ip_rmd_ptr != OPC_NIL)
		{
		src_intf_found = ip_rte_subintf_from_layer2_mapping_get 
			(pvc_name, IpC_Layer2_Mapping_ATM_PVC, src_ip_rmd_ptr, &src_intf_tbl_index);
		}

	/* Loop through the all the subinterfaces of the dest and	*/
	/* look for one that is configured to be attached to this	*/
	/* PVC.														*/
	if (dest_ip_rmd_ptr != OPC_NIL)
		{
		dest_intf_found = ip_rte_subintf_from_layer2_mapping_get
			(pvc_name, IpC_Layer2_Mapping_ATM_PVC, dest_ip_rmd_ptr, &dest_intf_tbl_index);
		}

	/* Handle the special case of a PVC being set up from an ip	*/
	/* node to a non-IP node.									*/
	if ((src_ip_rmd_ptr != OPC_NIL) && (dest_ip_rmd_ptr == OPC_NIL))
		{
		/* Make sure that the source interface was specified	*/
		/* using layer2 mapping.								*/
		if (src_intf_found)
			{
			/* Get the corresponding minor port and ATM address	*/
			src_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
			src_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (src_ip_rmd_ptr, src_intf_tbl_index);

			/* The ATM address of the destination will already	*/
			/* be filled in. Set its minor port.				*/
			dest_endpoint_ptr->minor_port = IPC_SUBINTF_PHYS_INTF;
			}
		else
			{
			/* No layer2 specification on the source. Error.	*/
			*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
			strcpy (*error_str_ptr, "   The source node interface of\n"
									"   for this PVC was not specified.\n");
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	/* Handle the special case of a PVC being set up from an ip	*/
	/* node to a non-IP node.									*/
	else if ((dest_ip_rmd_ptr != OPC_NIL) && (src_ip_rmd_ptr == OPC_NIL))
		{
		/* Make sure that the destination interface was			*/
		/* specified using layer2 mapping.						*/
		if (dest_intf_found)
			{
			/* Get the corresponding minor port and ATM address	*/
			dest_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
			dest_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);

			/* The ATM address of the source will already		*/
			/* be filled in. Set its minor port.				*/
			src_endpoint_ptr->minor_port = IPC_SUBINTF_PHYS_INTF;
			}
		else
			{
			/* No layer2 specification on the destination. Error*/
			*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
			strcpy (*error_str_ptr, "   The destination node interface of\n"
									"   for this PVC was not specified.\n");
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	/* Both source and destination nodes are IP nodes.			*/
	else if (src_intf_found && dest_intf_found)
		{
		/* Both source and destination interfaces have been 	*/
		/* specified.											*/

		/* Get the corresponding minor port and ATM address	*/
		src_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
		src_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
		dest_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
		dest_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);

		/* Make sure that the source and destination interfaces	*/
		/* are compatible. i.e. they have at least one common	*/
		/* IP subnet.											*/
		src_iface_info_ptr = inet_rte_intf_tbl_access (src_ip_rmd_ptr, src_intf_tbl_index);
		dest_iface_info_ptr = inet_rte_intf_tbl_access (dest_ip_rmd_ptr, dest_intf_tbl_index);
		if (! atm_spvx_conf_ip_interfaces_are_compatible (src_iface_info_ptr, dest_iface_info_ptr))
			{
			oms_tan_hname_get (src_node_objid, src_node_hname);
			oms_tan_hname_get (dest_node_objid, dest_node_hname);
			*error_str_ptr = (char*) op_prg_mem_alloc (2500 * sizeof (char));
			sprintf (*error_str_ptr, "1. The source and destination interfaces specified for this\n"
									 "   PVX do not lie in the same IP subnetwork.\n"
									 "2. Either the source or the destination interface\n"
									 "   is unnumbered.\n"
									 "\n"
									 "   Source interface: %s (%s)\n"
									 "   Destination interface: %s (%s)\n",
									 ip_rte_intf_name_get (src_iface_info_ptr), src_node_hname,
									 ip_rte_intf_name_get (dest_iface_info_ptr), dest_node_hname);
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	else if (src_intf_found)
		{
		/* Only the source interface was specified. Find		*/
		/* an interface on the destination node that is			*/
		/* in the same IP subnet as ther source interface.		*/

		/* Get the corresponding minor port and ATM address		*/
		src_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
		src_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (src_ip_rmd_ptr, src_intf_tbl_index);

		/* Get the source interface.							*/
		src_iface_info_ptr = inet_rte_intf_tbl_access (src_ip_rmd_ptr, src_intf_tbl_index);
		if (OPC_COMPCODE_FAILURE == atm_spvx_conf_local_ip_interface_pick (dest_ip_rmd_ptr, src_iface_info_ptr, &dest_intf_tbl_index))
			{
			/* There is no interface on the destination node	*/
			/* that is in the same IP subnet as the src intf	*/
			*error_str_ptr = (char*) op_prg_mem_alloc (1500 * sizeof (char));
			oms_tan_hname_get (src_node_objid, src_node_hname);
			sprintf (*error_str_ptr, "1. There is no interface on the destination node\n"
								     "   of this PVX that is in the same IP subnetwork as\n"
								     "   the specified source interface.\n"
									 "2. The specified source interface is unnumbered.\n"
									 "\n"
									 "   Source interface: %s (%s)\n",
									 ip_rte_intf_name_get (src_iface_info_ptr), src_node_hname);
			FRET (OPC_COMPCODE_FAILURE);
			}
		else
			{
			/* Get the corresponding minor port and ATM address	*/
			dest_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
			dest_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
			}
		}
	else if (dest_intf_found)
		{
		/* Only the destination interface was specified. Find	*/
		/* an interface on the source node that is in the		*/
		/* same IP subnet as ther destination interface.		*/

		/* Get the corresponding minor port and ATM address		*/
		dest_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
		dest_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
	
		/* Only the dest interface was specified. Find an		*/
		/* interface on the source node that is in the same		*/
		/* IP subnet as the dest interface.						*/
		dest_iface_info_ptr = inet_rte_intf_tbl_access (dest_ip_rmd_ptr, dest_intf_tbl_index);
		if (OPC_COMPCODE_FAILURE == atm_spvx_conf_local_ip_interface_pick  (src_ip_rmd_ptr, dest_iface_info_ptr, &src_intf_tbl_index))
			{
			*error_str_ptr = (char*) op_prg_mem_alloc (1500 * sizeof (char));
			oms_tan_hname_get (dest_node_objid, dest_node_hname);
			sprintf (*error_str_ptr, "1. There is no interface on the source node\n"
								     "   of this PVX that is in the same IP subnetwork as\n"
								     "   the specified destination interface.\n"
									 "2. The specified destination interface is unnumbered.\n"
									 "   Destination interface: %s (%s)\n",
									 ip_rte_intf_name_get (dest_iface_info_ptr), dest_node_hname);
			/* There is no interface on the source node	that	*/
			/* is in the same IP subnet as the dest intf		*/
			FRET (OPC_COMPCODE_FAILURE);
			}
		else
			{
			/* Get the corresponding minor port and ATM address	*/
			src_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
			src_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
			}
		}
	else
		{
		/* Neither the src nor the destination interface was	*/
		/* specified. Loop through the IP Interface list on the	*/
		/* source and destination and look for two interfaces	*/
		/* that share a common IP subnet. Note that there may be*/
		/* more than one match given that there can be loops in	*/
		/* the topology. However only the first one will be used*/
		
		/* Loop through each source interface and check if there*/
		/* is a matching interface on the destination node.		*/

		/* Find the number of interfaces.						*/
		num_src_interfaces = inet_rte_num_interfaces_get (src_ip_rmd_ptr);
		for (src_intf_tbl_index = 0; src_intf_tbl_index < num_src_interfaces; src_intf_tbl_index++)
			{
			/* Access the ith element of the interface table	*/
			src_iface_info_ptr = inet_rte_intf_tbl_access (src_ip_rmd_ptr, src_intf_tbl_index);
			
			/* Check to see if the lower layer is ATM. Source and destination may be connected to	*/
			/* more than one common subnet, some of which may not be ATM.							*/
			if (src_iface_info_ptr->phys_intf_info_ptr->lower_layer_type == IpC_Intf_Lower_Layer_ATM)
				{			
				/* Look for a compatible interface on the dest.		*/
				if (OPC_COMPCODE_SUCCESS == atm_spvx_conf_local_ip_interface_pick (dest_ip_rmd_ptr, src_iface_info_ptr, &dest_intf_tbl_index))
					{
					/* Get the corresponding minor port and ATM addr*/
					src_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
					src_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (src_ip_rmd_ptr, src_intf_tbl_index);
					dest_endpoint_ptr->minor_port = ip_rte_minor_port_from_intf_table_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);
					dest_endpoint_ptr->atm_addr = atm_spvx_conf_atm_address_from_intf_index_get (dest_ip_rmd_ptr, dest_intf_tbl_index);

					break;
					}
				}
			}

		/* If we did not matching interfaces on the source and 	*/
		/* destination. Return Failure.							*/
		if (src_intf_tbl_index == num_src_interfaces)
			{
			/* The whitespaces in the error string are needed for correct formating of the sim log message.	*/
			*error_str_ptr = prg_string_copy ("   The source and destination nodes of this SPVX do not have\n   a common IP subnetwork.");
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	/* Make sure that the ATM addresses are valid, It is		*/
	/* possible that we might have picked non-ATM interfaces	*/
	/* through IP subnet matching.								*/
	if ((OPC_INT_UNDEF == src_endpoint_ptr->atm_addr) || (OPC_INT_UNDEF == dest_endpoint_ptr->atm_addr))
		{
		/* Create an error string.								*/
		*error_str_ptr = (char*) op_prg_mem_alloc (256 * sizeof (char));
		strcpy (*error_str_ptr, "Either the source or the destination of\n"
								"this PVC is not an ATM device.\n");
		FRET (OPC_COMPCODE_FAILURE);
		}

	FRET (OPC_COMPCODE_SUCCESS);	
	}

static Compcode
oms_atm_spvx_atm_layer_discover (Objid node_id, int* atm_address_ptr)
	{
	List			process_handle_list;
	int				list_size;
	OmsT_Pr_Handle	process_record_handle;
	Objid			atm_layer_objid;
	Objid			atm_parms_objid, atm_parms_child_id;

	/** Look for processes registered as ATM layer in	**/
	/** the given node. If no such processes are found,	**/
	/** return failure. If only one such process is		**/
	/** found, store its ATM adress also.				**/

	FIN (oms_atm_spvx_atm_layer_discover (node_id, atm_address_ptr));

	/* Initialize the list that will hold the process	*/
	/* handles.											*/
	op_prg_list_init (&process_handle_list);

	oms_pr_process_discover (OPC_OBJID_INVALID, &process_handle_list,
		"node objid", OMSC_PR_OBJID, node_id,
		"protocol", OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER,
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (&process_handle_list);
	if (list_size == 0)
		{
		/* Not an ATM node. Return failure.						*/
		FRET (OPC_COMPCODE_FAILURE);
		}
	else if (list_size == 1)
		{
		/* Access the module object ID of this ATM layer		*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&process_handle_list, OPC_LISTPOS_HEAD);
		oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &atm_layer_objid);

		/* Obtain the ATM address from the ATM layer module		*/
		op_ima_obj_attr_get (atm_layer_objid, "ATM Parameters", &atm_parms_objid);
		atm_parms_child_id = op_topo_child (atm_parms_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (atm_parms_child_id, "Address", atm_address_ptr);
		}
	else
		{
		/* More than one ATM layer. Probably an IP node. Empty	*/
		/* the list and return success. 						*/
		prg_list_clear (&process_handle_list, PRGC_NIL);
		}

	/* We found at least one ATM layer. Return success.			*/
	FRET (OPC_COMPCODE_SUCCESS);
	}

static Compcode
oms_atm_obtain_atm_layer_address_from_objid (Objid node_id, int* atm_address, char* circuit_name)
	{
	IpT_Rte_Module_Data*	ip_rmd_ptr;
	int						intf_tbl_index;

	/** This function locates the ATM layer module	**/
	/** within a node and obtains the ATM address	**/
	FIN (oms_atm_obtain_atm_layer_address_from_objid (<args>));

	/* Initialize the atm address to an invalid value.			*/
	*atm_address = OPC_INT_UNDEF;

	/* Look for an ATM layer in the given node.					*/
	if (OPC_COMPCODE_FAILURE == oms_atm_spvx_atm_layer_discover (node_id, atm_address))
		{
		/* There are no ATM layers in the given node. Return	*/
		/* Failure.												*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* If the atm_address has not been filled in yet, it means	*/
	/* that the node is an IP node with multiple ATM layers.	*/
	if (OPC_INT_UNDEF == *atm_address)
		{
		/* Get the IP module data structure of the node.		*/
		ip_rmd_ptr = ip_support_module_data_get (node_id);

		/* We do not support non-IP nodes with multiple ATM		*/
		/* layers.												*/
		if (OPC_NIL == ip_rmd_ptr)
			{
			FRET (OPC_COMPCODE_FAILURE);
			}

		/* Look for a layer2 mapping specification that will	*/
		/* tell us which ip interface to use.					*/
		if (! ip_rte_subintf_from_layer2_mapping_get 
			(circuit_name, IpC_Layer2_Mapping_ATM_PVC, ip_rmd_ptr, &intf_tbl_index))
			{
			/* No layer2 mapping specification. Return failure.	*/
			FRET (OPC_COMPCODE_FAILURE);
			}

		/* Get the ATM layer address of the specified interface	*/
		*atm_address = atm_spvx_conf_atm_address_from_intf_index_get (ip_rmd_ptr, intf_tbl_index);

		/* If specified interface is a non-ATM interface, return*/
		/* failure.												*/
		if (NATOC_LOWER_LAYER_ADDR_UNDEFINED == *atm_address)
			{
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	/* We have filled in the ATM address. Return success.		*/
	FRET (OPC_COMPCODE_SUCCESS);
	}

static int
atm_spvx_conf_atm_address_from_intf_index_get (IpT_Rte_Module_Data* iprmd_ptr, int intf_tbl_index)
	{
	int					atm_address;
	IpT_Interface_Info*	intf_info_ptr;

	/** This function returns the atm address of a given	**/
	/** Ip interface. If the specified interface is a non-	**/
	/** ATM interface, NATOC_LOWER_LAYER_ADDR_UNDEFINED is	**/
	/** returned.											**/

	FIN (atm_spvx_conf_atm_address_from_intf_index_get (ip_rmd_ptr, intf_tbl_index));
	
	/* Get a handle to the specified IP interface.			*/
	intf_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, intf_tbl_index);

	/* Get the lower layer address for this interface		*/	
	if ((intf_info_ptr != OPC_NIL) && 
		(intf_info_ptr->phys_intf_info_ptr->lower_layer_type == IpC_Intf_Lower_Layer_ATM))
		atm_address = (int) ip_rte_intf_lower_layer_addr_get (intf_info_ptr);
	else
		atm_address = OPC_INT_UNDEF;
	
	/* Return the ATM address of the interface.	*/
	FRET (atm_address);
	}

static void
oms_atm_pvx_conf_info_print ()
	{
	int				i;
	int				num_pvc_confs;
	char			source_node_name [128];
	char			dest_node_name [128];
	AmsT_PVX_Desc*	pvc_element_ptr;
	char			qos_class_string [25];

	/** This function prints the entire PVC configuration	**/
	/** along with the associated traffic parameters		**/
	FIN (oms_atm_pvc_conf_info_print ());

	/* Obtain the total number of valid PVC's specified	*/
	num_pvc_confs = op_prg_list_size (pvx_list_ptr);

	/* Loop through the list and print each PVC info	*/
	for (i = 0; i < num_pvc_confs; i++)
		{ 
		/* Access the ith element	*/
		pvc_element_ptr = (AmsT_PVX_Desc *) op_prg_list_access (pvx_list_ptr, i);

		/* Obtain the source and destination node names	*/
		op_ima_obj_attr_get (pvc_element_ptr->source_node_objid, "name", source_node_name);
		op_ima_obj_attr_get (pvc_element_ptr->dest_node_objid, "name", dest_node_name);

		/* Convert the QoS class to a string */
		ams_qos_class_index_to_string_convert (pvc_element_ptr->pvx_qos_class, qos_class_string);

		/* Print the source and destination names */
		printf ("*****************************************************************\n");
		printf ("PVX INFORMATION for %s --> %s\n", source_node_name, dest_node_name);
		printf ("\t Requested QoS Category: %s\n", qos_class_string);

		/* Print the QoS information		*/
		ams_traffic_contract_print (pvc_element_ptr->pvx_traffic_contract_ptr);
		ams_tm_print_qos_parameters (pvc_element_ptr->pvx_qos_parms_ptr);
		printf ("*****************************************************************\n");
		printf ("\n");
		}

	/* Print a note if there are no PVC's configured */
	if (num_pvc_confs == 0)
		{
		printf ("There are no PVC's configured from this device\n");
		}

	FOUT;
	}


static void
oms_atm_pvx_conf_wakeup_source_modules ()
	{
	int				i, num_pvx_confs;
	AmsT_PVX_Desc*	pvx_element_ptr = OPC_NIL;
	Objid			source_module_objid;
	Ici*			oms_atm_spvx_iciptr = OPC_NIL;

	/** This function parses the PVX list and issues	**/
	/** a remote interrupt to all source to initiate	**/
	/** PVX setup										**/
	FIN (oms_atm_pvx_conf_wakeup_source_modules ());

	/* Initialize the number of VC's configured	*/
	num_pvx_confs = op_prg_list_size (pvx_list_ptr);

	/* Search through the PVX list and obtain the	*/
	/* source node name								*/
	for (i = 0; i < num_pvx_confs; i++)
		{
		/* Access the ith element of the PVX list	*/
		pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_list_access (pvx_list_ptr, i);
		
		/* Locate the AAL client within this source	*/
		/* node. The AAL client may be IPAL, LANE	*/
		/* TPAL or a simple traffic source			*/
		source_module_objid = oms_atm_pvx_conf_obtain_source_module (pvx_element_ptr->source_node_objid, 
																	pvx_element_ptr->source_atm_address);
		
		if (source_module_objid != OPC_OBJID_INVALID)
			{

			/* Create an ICI to send the list index of 	*/
			/* the SPVX that needs to be setup			*/
			oms_atm_spvx_iciptr = op_ici_create ("oms_atm_spvx_config");
			
			/* Set the list index in the ICI.			*/
			op_ici_attr_set (oms_atm_spvx_iciptr, "list_index", i);
			
			/* Associate the ICI with the remote interrupt	*/
			op_ici_install (oms_atm_spvx_iciptr);
			
			/* Issue the remote interrupt to the module	*/
			if (pvx_element_ptr->spvx_type == PVP_CONNECTION)
				{
				op_intrpt_schedule_remote (op_sim_time () + pvx_element_ptr->pvx_start_time, 
											PVP_CONFIG_INTRPT_CODE, source_module_objid);
				}
			else
				{
				op_intrpt_schedule_remote (op_sim_time () + pvx_element_ptr->pvx_start_time, 
											PVC_CONFIG_INTRPT_CODE, source_module_objid);
				}
			
			/* Deinstall the ICI to prevent it from		*/
			/* being associated with other interrupts	*/
			op_ici_install (OPC_NIL);
			}
		else
			{
			if (pvx_element_ptr->spvx_type == PVP_CONNECTION)
				{
				/* Issue a notification log indicating that	*/
				/* the source node could not be woken up	*/
				oms_atm_pvx_invalid_src_node ();

				/* Remove the existing element from the PVC	*/
				/* table. This is done to ensure that the	*/
				/* source does not parse this entry and		*/
				/* attempt a connection setup by itself. It	*/
				/* is possible that the source is invalid or*/
				/* in certain cases, the destination		*/
				pvx_element_ptr = (AmsT_PVX_Desc *) op_prg_list_remove (pvx_list_ptr, i);
				i--;
				num_pvx_confs--;
				op_prg_mem_free (pvx_element_ptr);
				}
			else
				{
				/* Issue a notification log indicating that	*/
				/* the source node could not be woken up	*/
				oms_atm_pvx_invalid_src_node ();
				
				/* Remove the existing element from the PVC	*/
				/* table. This is done to ensure that the	*/
				/* source does not parse this entry and		*/
				/* attempt a connection setup by itself. It	*/
				/* is possible that the source is invalid or*/
				/* in certain cases, the destination		*/
				pvx_element_ptr = (AmsT_PVX_Desc *) op_prg_list_remove (pvx_list_ptr, i);
				i--;
				num_pvx_confs--;
				op_prg_mem_free (pvx_element_ptr);
				}
			}
		}
	
	FOUT;
	}


static Objid
oms_atm_pvx_conf_obtain_source_module (Objid source_node_objid, int source_atm_address)
	{
	Objid			source_module_objid;
	List*			process_handle_list_ptr = OPC_NIL;
	int				list_size, i, strm_count;
	int				temp_atm_address;
	OmsT_Pr_Handle	process_record_handle;
	Objid			IPAL_module_objid = OPC_OBJID_INVALID;
	Objid			strm_objid;
	char			process_model_name[256];
	
	/** This function obtains the AAL client module	**/
	/** object ID given the node object ID. The AAL	**/
	/** client can be the IPAL layer, LANE, TPAL or	**/
	/** the simple traffic source					**/
	FIN (oms_atm_pvx_conf_obtain_source_module (<args>));
	
	/* Create a list for storing all the discovered processes	*/
	process_handle_list_ptr = op_prg_list_create ();

	/* For now, treat call control like another process            		*/
	/* Once this works, only the call control (not IPIF, TPAL IF, etc.) */
	/* will be returned here.                                           */
	/* Discover all processes registered as the call control process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
		"node objid", OMSC_PR_OBJID, source_node_objid,
		"protocol", OMSC_PR_STRING, AMSC_MOD_PROTO_CALL_CONTROL,
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	if (list_size == 1)
		{
		/* Access the module object ID of this source module	*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr, OPC_LISTPOS_HEAD);
		oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &source_module_objid);

		if (LTRACE_ACTIVE)
			{
			/* Print some debugging information */
			op_prg_odb_print_major ("Located a call control module  within source of PVX", OPC_NIL);
			}

		/* Return the source module ID */
		FRET (source_module_objid);
		}
	else if (list_size > 1)
		{
		/* There are multiple atm call control modules in the node. */
		/* We need to identify the correct one. First identify the  */
		/* IPAL module with the correct atm address.                */
		
		oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
			"node objid", OMSC_PR_OBJID, source_node_objid,
			"protocol", OMSC_PR_STRING, "ipal",
			OPC_NIL);
		
		list_size = op_prg_list_size (process_handle_list_ptr);

		for (i = 0; i < list_size; i++)
			{
			process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr, i);
			oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &IPAL_module_objid);
			oms_pr_attr_get (process_record_handle, "atm_address" , OMSC_PR_INT32, &temp_atm_address);
			
			if(temp_atm_address == source_atm_address)
			   {
			   /* Break out of the loop if the address matches the  */
			   /* atm address we are looking for.                   */
			   if (LTRACE_ACTIVE)
				   {
				   op_prg_odb_print_minor ("Found the correct IPAL module", OPC_NIL);
				   }
			   break;
			   }
			}
		if ((OPC_OBJID_INVALID == IPAL_module_objid) || (i == list_size))
			{
			/* to do: print some debugging info */
			/* If there were no IPAL modules or if we did not find */
			/* one with the specified address, return a failure    */
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Unable to locate correct IPAL module within device for PVX setup", OPC_NIL);
				}
			FRET (OPC_OBJID_INVALID);
			}
		
		/* Now we need to obtain the objid of the call control */
		/* module connected to this IPAL module                */
		/* First make sure there are only 2 output streams from*/
		/* the IPAL module. Otherwise this code has to be      */
		/* modified.                                           */
		
		strm_count = op_topo_assoc_count (IPAL_module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
		if (strm_count != IPAL_OUTPUT_STRM_COUNT)
			{
			op_sim_end ("Cannot proceed: Incorrect number of out streams from the IPAL module", OPC_NIL, OPC_NIL, OPC_NIL);
			}
		
		for (i=0; i<strm_count; i++)
			{
			/* For each of the output streams, obtain the objid  */
			/* of the module at the other end and check if it is */
			/* a call control module. If it is, return its objid.*/
			
			strm_objid = op_topo_assoc (IPAL_module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
			source_module_objid = op_topo_assoc (strm_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PROC, 0);
					
			op_ima_obj_attr_get (source_module_objid, "process model", process_model_name);
			if (strcmp (process_model_name, CALL_CONTROL_PROCESS_MODEL_NAME) == 0)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_minor ("Found the call control module.", OPC_NIL);
					}
				FRET (source_module_objid);
				}
			}
		
		/* The call control module could not be found */
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Unable to locate call control module", OPC_NIL);
			}
		FRET (OPC_OBJID_INVALID);
			
		} /* else if(list_size > 1) */
	
	/* Empty the list	*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	
	while (list_size >0) 
		{
		op_prg_list_remove(process_handle_list_ptr, OPC_LISTPOS_TAIL);
		list_size--; 
		}
	
	/* There were no call control modules */
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Unable to locate call control within device for PVX setup", OPC_NIL);
		}
   	FRET (OPC_OBJID_INVALID);
	}


static void
oms_atm_pvx_conf_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** This function terminates the simulation	**/
	/** with an error message.					**/
	FIN (oms_atm_pvx_conf_error ());

	/* Terminate the simulation with an error */
	op_sim_end ("ERROR (oms_atm_pvc_conf.pr.m)", msg1, msg2, msg3);

	FOUT;
	}


static void
oms_atm_pvx_conf_warn (const char* msg1, const char* msg2, const char* msg3)
	{
	/** This function terminates the simulation	**/
	/** with an error message.					**/
	FIN (oms_atm_pvx_conf_warn ());

	/* Terminate the simulation with an error */
	op_sim_end ("ERROR (oms_atm_pvc_conf.pr.m)", msg1, msg2, msg3);

	FOUT;
	}


static int
oms_atm_hard_pvx_node_comp (const void* first_input_ptr, const void* second_input_ptr)
	{
	AmsT_Hard_PVX_Node_Desc* 		first_node_ptr;
	AmsT_Hard_PVX_Node_Desc* 		second_node_ptr;
	
	/** This functions compares two AmsT_Hard_PVX_Node_Desc* in the same manner as strcmp.	**/
	/**	If First Node has a greater ATM address, 1 is returned.  If First Node has a 		**/
	/**	smaller ATM address, -1 is retuned.  If the two ATM address are equal, 0 is returned**/
	FIN (oms_atm_hard_pvx_node_comp (first_node_ptr, second_node_ptr));
	
	first_node_ptr = (AmsT_Hard_PVX_Node_Desc*) first_input_ptr;
	second_node_ptr = (AmsT_Hard_PVX_Node_Desc*) second_input_ptr;
	
	if (first_node_ptr->atm_address > second_node_ptr->atm_address)
		{
		FRET (1);
		}
	else if (first_node_ptr->atm_address < second_node_ptr->atm_address)
		{
		FRET (-1);
		}

	/* The two address must be equal. */
	FRET (0);
	}


static AmsT_Hard_PVX_Desc*
oms_atm_hard_pvx_hop_attrs_parse (Objid hop_id)
	{
	Objid					input_compid;
	Objid					input_id;
	Objid					output_compid;
	Objid					output_id;
	char					in_port_name [128];
	char					out_port_name [128];
	AmsT_Hard_PVX_Desc*		hard_pvx_ptr = OPC_NIL;
	char					special_value_ptr [256];

	/** Parse the compound attributes describing the Hard PVXs.		**/
	/**	The information for each node will be gathered into list.	**/
	FIN (oms_atm_hard_pvx_hop_attrs_parse (<args>));

	hard_pvx_ptr = (AmsT_Hard_PVX_Desc*) op_prg_mem_alloc (sizeof (AmsT_Hard_PVX_Desc));

	op_ima_obj_attr_get (hop_id, "Input Parameters", &input_compid);
	/* The Input Parameter compound attribute only has one row.	*/
	input_id = op_topo_child (input_compid, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get (input_id, "Special Value", special_value_ptr);
	if (strcmp (special_value_ptr, AMSC_HARD_PVX_SOURCE) == 0)
		{
		hard_pvx_ptr->source = OPC_TRUE;
		sprintf (hard_pvx_ptr->incmg_port_name, "Unassigned");
		hard_pvx_ptr->incmg_vpi = OPC_INT_UNDEF;
		hard_pvx_ptr->incmg_vci = OPC_INT_UNDEF;
		}
	else
		{
		hard_pvx_ptr->source = OPC_FALSE;
		op_ima_obj_attr_get (input_id, SPVX_PORT_STR, &in_port_name);		
		strcpy (hard_pvx_ptr->incmg_port_name, in_port_name);
		op_ima_obj_attr_get (input_id, SPVX_VPI_STR, &hard_pvx_ptr->incmg_vpi);
		op_ima_obj_attr_get (input_id, SPVX_VCI_STR, &hard_pvx_ptr->incmg_vci);
		}

	op_ima_obj_attr_get (hop_id, "Output Parameters", &output_compid);
   
	/* The Output Parameter compound attribute only has one row.	*/
	output_id = op_topo_child (output_compid, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get (output_id, "Special Value", special_value_ptr);
	if (strcmp (special_value_ptr, AMSC_HARD_PVX_DESTINATION) == 0)
		{
		hard_pvx_ptr->destination = OPC_TRUE;
		sprintf (hard_pvx_ptr->outg_port_name, "Unassigned");
		hard_pvx_ptr->outg_vpi = OPC_INT_UNDEF;
		hard_pvx_ptr->outg_vci = OPC_INT_UNDEF;
		}
	else	
		{
		hard_pvx_ptr->destination = OPC_FALSE;
		op_ima_obj_attr_get (output_id, SPVX_PORT_STR, &out_port_name);
		strcpy (hard_pvx_ptr->outg_port_name, out_port_name);
		op_ima_obj_attr_get (output_id, SPVX_VPI_STR, &hard_pvx_ptr->outg_vpi);
		op_ima_obj_attr_get (output_id, SPVX_VCI_STR, &hard_pvx_ptr->outg_vci);
		}

	FRET (hard_pvx_ptr);
	}


static void
oms_atm_hard_pvx_wakeup_source_modules ()
	{
	AmsT_Hard_PVX_Node_Desc*	node_desc_ptr = OPC_NIL;
	Ici*						pvx_ici_ptr = OPC_NIL;
	int							num_nodes, i;

	/** This function parses the Node list and issues	**/
	/** a remote interrupt to all sources to initiate	**/
	/** Hard PVX setup									**/
	FIN (oms_atm_hard_pvx_wakeup_source_modules ());

	num_nodes = op_prg_list_size (node_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		node_desc_ptr = (AmsT_Hard_PVX_Node_Desc*) op_prg_list_access (node_lptr, i);

		/* Before scheduling the interupt, the hard pvx list must be associateed to an ICI. */
		pvx_ici_ptr = op_ici_create ("oms_atm_pvx_config");
		op_ici_attr_set (pvx_ici_ptr, "type", HARDCODED_PVX_CONFIG_INTRPT_CODE);
		op_ici_attr_set (pvx_ici_ptr, "Hard PVX Node Description", node_desc_ptr->hard_pvx_lptr);
		op_ici_install (pvx_ici_ptr);

		op_intrpt_force_remote (HARDCODED_PVX_CONFIG_INTRPT_CODE, node_desc_ptr->call_cntrl_objid);
		}

	FOUT;
	}


static void
oms_atm_hard_pvx_data_file_read ()
	{
	char					pvx_filename[128];
	char*					pvx_conf_entry = OPC_NIL;
	List*					pvx_conf_entry_list = OPC_NIL;
	int						num_lines, line_count, num_fields;
	AmsT_Traf_Parms*		traf_parms_ptr = OPC_NIL;
	AmsT_QoS_Parms*			qos_parms_ptr = OPC_NIL;
	AmsT_Hard_PVX_Desc*		hard_pvx_ptr = OPC_NIL;
	List*					pvx_conf_list = OPC_NIL;
	Boolean					result = OPC_FALSE;
	AmsT_PVX_Endpoint_Info	pvx_src_endpoint;
	AmsT_PVX_Endpoint_Info	pvx_dest_endpoint;
	int						pvx_id = 0;
	char					pvx_name [512];
	char*					error_str = OPC_NIL;

	/** This function reads in a gdf file that contains PVC	**/
	/** information. Parsed information is stored in a PVC	**/
	/** element and saved in the global PVC list. If both	**/
	/** the compound attribute and the gdf file are 		**/
	/** used, the PVC's list contains both the entries		**/
	FIN (oms_atm_hard_pvx_data_file_read ());

	/* Read in the gdf file name */
	op_ima_obj_attr_get (op_id_self (), "PVX Configuration File", pvx_filename);

	/* Make sure the file exists.	*/
	if (strcmp (pvx_filename, "NOT_USED") == 0)
		{
		FOUT;
		}

	/* Create the list to hold all the nodal lists, if not already created. */
	if (node_lptr == OPC_NIL)
		node_lptr = op_prg_list_create ();

	/* Read in PVCs specified in the file.		*/
	pvx_conf_list = op_prg_gdf_read (pvx_filename);
	if (pvx_conf_list == OPC_NIL)
		{
		oms_atm_pvx_conf_error ("Invalid PVX configuration file encountered",
			"Ensure that the filename specified is a valid file", OPC_NIL);
		}

	/* Each PVX Circuit will be described by one entry outlining the consistent	*/
	/* attributes followed by several entries describing the individual hops.	*/
	num_lines = op_prg_list_size (pvx_conf_list);
	for (line_count = 0; line_count < num_lines; )
		{
		/*	Obtain the next configuration entry.	*/
		pvx_conf_entry = (char *) op_prg_list_access (pvx_conf_list, line_count);

		/* Decompose the entry into its individual components.	*/
		pvx_conf_entry_list = op_prg_str_decomp (pvx_conf_entry, ",");

		/* Make sure the proper number of fields exist for circuit description	*/
		num_fields = op_prg_list_size (pvx_conf_entry_list);
		if (num_fields != HARD_PVX_NUM_VALID_FIELDS)
			{
			/* Generate a simulation log message. */
			oms_atm_pvx_invalid_num_crkt_fields_log_write (num_fields, HARD_PVX_NUM_VALID_FIELDS, pvx_id);
			
			/* Increment the line count	*/
			line_count++;
			}
		else
			{
			pvx_id++;
			
			/* Allocate memory for the traffic and QoS parameters	*/
			traf_parms_ptr = (AmsT_Traf_Parms *) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
			qos_parms_ptr = (AmsT_QoS_Parms *) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
			if ((traf_parms_ptr == OPC_NIL) || (qos_parms_ptr == OPC_NIL))
				{
				oms_atm_pvx_conf_error ("Attempt to allocate memory for traffic and QoS parameters failed",
					OPC_NIL, OPC_NIL);
				}

			/* Create a structure to store the PVX information 		*/
			hard_pvx_ptr = (AmsT_Hard_PVX_Desc*) op_prg_mem_alloc (sizeof (AmsT_Hard_PVX_Desc));

			/* Parse the general PVX description and increment line count to the next line */
			oms_atm_hard_pvx_read_in_fields (pvx_conf_entry_list, traf_parms_ptr, 
				qos_parms_ptr, hard_pvx_ptr);
			line_count++;

			/* Construct the PVX name & description string, to be used in any log messages. */
			sprintf (pvx_name, "%s (%s)", hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->ckt_desc_str);
			
			/* Check whether a source and destination have been configured */
			result = oms_atm_hard_pvx_source_dest_find (pvx_conf_list, line_count, num_lines, &pvx_src_endpoint, 
						&pvx_dest_endpoint, pvx_name, hard_pvx_ptr->ckt_name_str, &error_str);
			if (result == OPC_TRUE)
				{
				hard_pvx_ptr->source_atm_address = pvx_src_endpoint.atm_addr;
                hard_pvx_ptr->dest_atm_address = pvx_dest_endpoint.atm_addr;
				}
			
			/* Read in the hops configuration */
			line_count = oms_atm_hard_pvx_hops_read (pvx_conf_list, line_count, num_lines, 
				hard_pvx_ptr, pvx_src_endpoint.minor_port, pvx_dest_endpoint.minor_port);
			} 
		}  /* end for loop */

	FOUT;
	}


static int
oms_atm_hard_pvx_hops_read (List* pvx_conf_list, int line_count, int num_lines, 
							AmsT_Hard_PVX_Desc* base_hard_pvx_ptr, int src_minor_port, 
							int dest_minor_port)
	{
	AmsT_Hard_PVX_Desc* 	hard_pvx_ptr = OPC_NIL;
	char*					pvx_conf_entry = OPC_NIL;
	List*					pvx_conf_entry_list = OPC_NIL;
	int						num_fields;

	/** Parse all the hops for the given PVX Circuit.	**/
	/** Return the line position reached, so the main	**/
	/**	parser can resume at the correct position.		**/
	FIN (oms_atm_hard_pvx_hops_read (<args>));
	
	for (; line_count < num_lines; line_count++)
		{
		/*	Obtain the next configuration entry.	*/
		pvx_conf_entry = (char *) op_prg_list_access (pvx_conf_list, line_count);

		/* Decompose the entry into its individual components.	*/
		pvx_conf_entry_list = op_prg_str_decomp (pvx_conf_entry, ",");

		/* Make sure the proper number of fields exist for circuit description	*/
		/* before attempting to extract each individual field.					*/
		num_fields = op_prg_list_size (pvx_conf_entry_list);
		if (num_fields == HOP_DESC_NUM_VALID_FIELDS)
			{
			/* Create a structure to store the PVX information 		*/
			hard_pvx_ptr = (AmsT_Hard_PVX_Desc*) op_prg_mem_alloc (sizeof (AmsT_Hard_PVX_Desc));
			
			/* Update the new PVX Desccription with the known information. */
			oms_atm_hard_pvx_desc_copy (base_hard_pvx_ptr, hard_pvx_ptr);
			oms_atm_hard_pvx_hop_read_in_fields (pvx_conf_entry_list, hard_pvx_ptr, 
				src_minor_port, dest_minor_port);
			}
		else
			{
			/* This is not a hop configuration.  Return with the current line position */
			FRET (line_count);
			}
		}
	
	/* Reached the last line of the PVX config file.  Return with the line position */
	FRET (line_count);
	}


static void
oms_atm_hard_pvx_read_in_fields (List* pvx_conf_entry_list, AmsT_Traf_Parms* traf_parms_ptr, 
								AmsT_QoS_Parms* qos_parms_ptr, AmsT_Hard_PVX_Desc* hard_pvx_ptr)
	{
	char*					circuit_name = OPC_NIL;
	char*					circuit_desc = OPC_NIL;
	int						qos_class = OPC_INT_UNDEF;
	char*					input_string = OPC_NIL;
	char					str0[128];
	
	/** This function parses individual fields of a single	**/
	/** line from the GDF file and stores the fields into	**/
	/** the requested variabled								**/
	FIN (oms_atm_hard_pvx_read_in_fields (<args>));

	/* Read in the connection name	*/
	circuit_name = (char *) op_prg_list_access (pvx_conf_entry_list, CONNECTION_NAME_FD_INDEX);
	
	/* Read in the connection description */
	circuit_desc = (char *) op_prg_list_access (pvx_conf_entry_list, CONNECTION_DESCR_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);

	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		sprintf (str0, "Reading PVX Circuit (%s): (%s) (from File)", circuit_name, circuit_desc);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* Extract the Traffic Contract and QoS Parameters from the proper fields. */
	oms_atm_pvx_traffic_parameters_fields_read (pvx_conf_entry_list, traf_parms_ptr, qos_parms_ptr, &qos_class);

	/* Assign the elements of the PVX description */
	strcpy (hard_pvx_ptr->ckt_name_str, circuit_name);
	strcpy (hard_pvx_ptr->ckt_desc_str, circuit_desc);
	hard_pvx_ptr->qos_class 		= qos_class;
	hard_pvx_ptr->qos_parms_ptr 	= qos_parms_ptr;	
	hard_pvx_ptr->traf_parms_ptr	= traf_parms_ptr;

	/* Read in the Characteristic Names for the PVx*/
	strcpy (hard_pvx_ptr->in_char_name, (const char *)op_prg_list_access (pvx_conf_entry_list, PVX_IN_CHAR_NAME_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET));
	strcpy (hard_pvx_ptr->out_char_name, (const char *)op_prg_list_access (pvx_conf_entry_list, PVX_OUT_CHAR_NAME_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET));
		
	/* Check if Outgoing characteristic name is Default 	*/
	if (!strcmp (hard_pvx_ptr->out_char_name, "default"))
		strcpy (hard_pvx_ptr->out_char_name, "Default");

	/* Default Incoming is Same as Outgoing 				*/
	if (!strcmp (hard_pvx_ptr->in_char_name, "default"))
		strcpy (hard_pvx_ptr->in_char_name, hard_pvx_ptr->out_char_name);
		
	/* Read in the AAL Type */
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, AAL_TYPE_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);

	if (strcmp (input_string, "AAL1") == 0)
		{
		hard_pvx_ptr->aal_type = AMSC_AAL_1;
		}
	else if (strcmp (input_string, "AAL2") == 0)
		{
		hard_pvx_ptr->aal_type = AMSC_AAL_2;
		}
	else if (strcmp (input_string, "AAL34") == 0)
		{
		hard_pvx_ptr->aal_type = AMSC_AAL_34;
		}	
	else if (strcmp (input_string, "AAL5") == 0)
		{
		hard_pvx_ptr->aal_type = AMSC_AAL_5;
		}
	else
		{
		/* Warn the user about unsupported AAL Type */
		sprintf (str0, "AAL Type %s is not supported for PVXs", input_string);
		oms_atm_pvx_conf_warn  (str0, "Forcing this PVX specification to use AAL5 as default", OPC_NIL);

		/* Forcing the attribute to use AAL5 as other AALs cannot be selected */
		hard_pvx_ptr->aal_type = AMSC_AAL_5;
		}

	/* Read in connection type which can be PVC or PVP */
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, SPVX_TYPE_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "PVP") == 0)
		{
		hard_pvx_ptr->pvx_type = PVP_CONNECTION;
		}
	else if (strcmp (input_string, "PVC") == 0)
		{
		hard_pvx_ptr->pvx_type = PVC_CONNECTION;
		}
	else
		{
		/* Warn the user about unidentified connection type and use PVC by default */
		sprintf (str0, "Connection Type %s is not supported", input_string);
		oms_atm_pvx_conf_warn (str0, "Forcing this PVX specification to use PVC", OPC_NIL);

		/* Force the connection type to PVC */
		hard_pvx_ptr->pvx_type = PVC_CONNECTION;
		}

	FOUT;
	}


static Boolean
oms_atm_hard_pvx_hop_read_in_fields (List* pvx_conf_entry_list,	AmsT_Hard_PVX_Desc* hard_pvx_ptr, 
										int src_minor_port, int dest_minor_port)
	{
	char*						node_name = OPC_NIL;
	char*						input_string = OPC_NIL;
	char						str0[128];
	int							hop_atm_address;
	int							hop_objid;
	Boolean						result;
	int							dummy;
	char						pvx_name [512];
	AmsT_Hard_PVX_Node_Desc*	node_elem_ptr = OPC_NIL;
	AmsT_Hard_PVX_Node_Desc		tmp_node_elem;
	
	/** This function parses individual fields of a single	**/
	/** line from the GDF file and stores the fields into	**/
	/** the requested variabled								**/
	FIN (oms_atm_hard_pvx_hop_read_in_fields (<args>));

	node_name = (char *) op_prg_list_access (pvx_conf_entry_list, NODE_NAME_FD_INDEX);
	result = oms_atm_hard_pvx_verify_hop (hard_pvx_ptr->ckt_name_str, node_name, &hop_objid, &hop_atm_address);
	if (result == OPC_FALSE)
		{
		/* Issue a log message then continue to the next PVX Circuit. */
		sprintf (pvx_name, "%s (%s)", hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->ckt_desc_str);
		oms_atm_hard_pvx_bad_node_log_write (pvx_name, node_name);
		FRET (OPC_FALSE);
		}

	tmp_node_elem.atm_address = hop_atm_address;
	node_elem_ptr = (AmsT_Hard_PVX_Node_Desc*) op_prg_list_elem_find (node_lptr, oms_atm_hard_pvx_node_comp, &tmp_node_elem, &dummy, &dummy);
	if (node_elem_ptr == OPC_NIL)
		{
		node_elem_ptr = (AmsT_Hard_PVX_Node_Desc*) op_prg_mem_alloc (sizeof (AmsT_Hard_PVX_Node_Desc));
		node_elem_ptr->atm_address = hop_atm_address;
		node_elem_ptr->hard_pvx_lptr = op_prg_list_create ();

		/* Get the objid for the atm call control module on that node. */
		node_elem_ptr->call_cntrl_objid = oms_atm_pvx_conf_obtain_source_module (hop_objid, hop_atm_address);
		if (node_elem_ptr->call_cntrl_objid == OPC_OBJID_INVALID)
			{
			sprintf (str0, "Could not find a valid ATM Call Control Module within Node %s", node_name);
			oms_atm_pvx_conf_error (str0, OPC_NIL, OPC_NIL);
			}

		/* Insert the node desc into the state list. */
		op_prg_list_insert_sorted (node_lptr, node_elem_ptr, oms_atm_hard_pvx_node_comp);
		}

	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		sprintf (str0, "Reading PVX Circuit Hop at node (%s) (from File)", node_name);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* Read in the Hop Type.  This could contain the special value AMSC_HARD_PVX_SOURCE 	*/
	/* or AMSC_HARD_PVX_DESTINATION.  If this is not the source, read in the input 			*/
	/* parameters.  If this is not the destination, read in the output parameters.			*/
	input_string = (char *) op_prg_list_access (pvx_conf_entry_list, PVX_HOP_TYPE_FD_INDEX);
	if (strcmp (input_string, AMSC_HARD_PVX_SOURCE) == 0)
		{
		hard_pvx_ptr->source = OPC_TRUE;
		hard_pvx_ptr->minor_port = src_minor_port;
		sprintf (hard_pvx_ptr->incmg_port_name, "Unassigned");
		hard_pvx_ptr->incmg_vpi = OPC_INT_UNDEF;
		hard_pvx_ptr->incmg_vci = OPC_INT_UNDEF;
		}
	else
		{
		hard_pvx_ptr->source = OPC_FALSE;
		strcpy (hard_pvx_ptr->incmg_port_name,(char *) op_prg_list_access (pvx_conf_entry_list, INCMG_PORT_FD_INDEX));
		hard_pvx_ptr->incmg_vpi = atoi ((char *) op_prg_list_access (pvx_conf_entry_list, INCMG_VPI_FD_INDEX));
		hard_pvx_ptr->incmg_vci = atoi ((char *) op_prg_list_access (pvx_conf_entry_list, INCMG_VCI_FD_INDEX));
		}
	
	if (strcmp (input_string, AMSC_HARD_PVX_DESTINATION) == 0)
		{
		hard_pvx_ptr->destination = OPC_TRUE;
		hard_pvx_ptr->minor_port  = dest_minor_port;
		sprintf (hard_pvx_ptr->outg_port_name, "Unassigned");
		hard_pvx_ptr->outg_vpi = OPC_INT_UNDEF;
		hard_pvx_ptr->outg_vci = OPC_INT_UNDEF;
		}
	else
		{
		hard_pvx_ptr->destination = OPC_FALSE;
		strcpy (hard_pvx_ptr->outg_port_name, (char *) op_prg_list_access (pvx_conf_entry_list, OUTG_PORT_FD_INDEX));
		hard_pvx_ptr->outg_vpi = atoi ((char *) op_prg_list_access (pvx_conf_entry_list, OUTG_VPI_FD_INDEX));
		hard_pvx_ptr->outg_vci = atoi ((char *) op_prg_list_access (pvx_conf_entry_list, OUTG_VCI_FD_INDEX));
		}

	/* Insert the Hard PVX into the node's list. PVPs should	*/
	/* be inserted at the head of the list and PVCs should be	*/
	/* inserted at the tail of the list. This is so that PVPs 	*/
	/* are created before PVCs and will support multiple VCs	*/
	/* on the same VPI value.									*/
	if (hard_pvx_ptr->pvx_type == PVC_CONNECTION)
		{
		op_prg_list_insert (node_elem_ptr->hard_pvx_lptr, hard_pvx_ptr, OPC_LISTPOS_TAIL);
		}
	else
		{
		op_prg_list_insert (node_elem_ptr->hard_pvx_lptr, hard_pvx_ptr, OPC_LISTPOS_HEAD);
		}
	
	FRET (OPC_TRUE);
	}

static void
oms_atm_pvx_traffic_parameters_fields_read (List* conf_entry_list, AmsT_Traf_Parms* traf_parms_ptr,
		AmsT_QoS_Parms* qos_parms_ptr, int* qos_class_ptr)
	{
	char*					qos_class_string = OPC_NIL;
	char*					input_string = OPC_NIL;

	/** Read in the Traffic Contract & QoS fields from the given	**/
	/** SPVX/PVX fields list pointer.								**/
	/** Assumes the traffic contract and qos parameters have		**/
	/** already been allocated.										**/
	FIN (oms_atm_pvx_traffic_parameters_fields_read (<args>));

	/* Read in the requested QoS category */
	qos_class_string = (char*) op_prg_list_access (conf_entry_list, QOS_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	ams_qos_class_char_to_index_convert (qos_class_string, qos_class_ptr);

	/* Read in the incoming PCR value	*/
	traf_parms_ptr->in_pcr = atof ((const char*) op_prg_list_access (conf_entry_list, IN_PCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Convert Incoming PCR from Mbps to cells/sec */
	traf_parms_ptr->in_pcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing PCR value	*/
	traf_parms_ptr->out_pcr = atof ((const char*) op_prg_list_access (conf_entry_list, OUT_PCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Convert Outgoing PCR from Mbps to cells/sec */
	traf_parms_ptr->out_pcr *= 1e6/AMSC_ATM_CELL_SIZE;
	
	/* Read in the CDVT value			*/
	traf_parms_ptr->cdvt = atof ((const char*) op_prg_list_access (conf_entry_list, CDVT_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Read in the incoming MCR value	*/
	traf_parms_ptr->in_mcr = atof ((const char*) op_prg_list_access (conf_entry_list, IN_MCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));
		
	/* Convert Incoming MCR from Mbps to cells/sec */
	traf_parms_ptr->in_mcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing MCR value	*/
	traf_parms_ptr->out_mcr = atof ((const char*) op_prg_list_access (conf_entry_list, OUT_MCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Convert Outgoing MCR from Mbps to cells/sec */
	traf_parms_ptr->out_mcr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the incoming SCR value	*/
	traf_parms_ptr->in_scr = atof ((const char*) op_prg_list_access (conf_entry_list, IN_SCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Convert Incoming SCR from Mbps to cells/sec */
	traf_parms_ptr->in_scr *= 1e6/AMSC_ATM_CELL_SIZE;

	/* Read in the outgoing SCR value	*/
	traf_parms_ptr->out_scr = atof ((const char*) op_prg_list_access (conf_entry_list, OUT_SCR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Convert Outgoing SCR from Mbps to cells/sec */
	traf_parms_ptr->out_scr *= 1e6/AMSC_ATM_CELL_SIZE;
	
	/* Read in the incoming MBS value	*/
	traf_parms_ptr->in_mbs = atof ((const char*) op_prg_list_access (conf_entry_list, IN_MBS_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));

	/* Read in the outgoing MBS value	*/
	traf_parms_ptr->out_mbs = atof ((const char*) op_prg_list_access (conf_entry_list, OUT_MBS_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET));
	
	/* Read in the incoming ppCDV QoS parameter	*/
	input_string = (char*) op_prg_list_access (conf_entry_list, IN_PPCDV_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
    if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_ppCDV (&qos_parms_ptr->in_ppCDV, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->in_ppCDV = atof (input_string);
		}

	/* Read in the outgoing ppCDV QoS parameter	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, OUT_PPCDV_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_ppCDV (&qos_parms_ptr->out_ppCDV, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->out_ppCDV = atof (input_string);
		}

	/* Read in the incoming maxCTD QoS parameter	*/
	input_string = (char *) op_prg_list_access (conf_entry_list, IN_MAXCTD_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_maxCTD (&qos_parms_ptr->in_maxCTD, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->in_maxCTD = atof (input_string);
		}

	/* Read in the outgoing maxCTD QoS parameter	*/
	input_string = (char *) op_prg_list_access (conf_entry_list, OUT_MAXCTD_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_maxCTD (&qos_parms_ptr->out_maxCTD, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->out_maxCTD = atof (input_string);
		}

	/* Read in the incoming CLR QoS parameter	*/
	input_string = (char *) op_prg_list_access (conf_entry_list, IN_CLR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_CLR (&qos_parms_ptr->in_CLR, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->in_CLR = atof (input_string);
		}

	/* Read in the outgoing CLR QoS parameter	*/
	input_string = (char *) op_prg_list_access (conf_entry_list, OUT_CLR_FD_INDEX + HARD_PVX_AFTER_SOURCE_NAME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		{
		oms_atm_pvx_conf_obtain_default_CLR (&qos_parms_ptr->out_CLR, *qos_class_ptr);
		}
	else 
		{
		qos_parms_ptr->out_CLR = atof (input_string);
		}

	/* Read in the Incoming PCR value for CLP=0 traffic.	*/
	/* Default uses the incoming PCR for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, IN_PCR_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->in_pcr0 = traf_parms_ptr->in_pcr;
	else 
		traf_parms_ptr->in_pcr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;
	
	/* Read in the Outgoing PCR value for CLP=0 traffic.	*/
	/* Default uses the outgoing PCR for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, OUT_PCR_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->out_pcr0 = traf_parms_ptr->out_pcr;
	else 
		traf_parms_ptr->out_pcr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;
	
	/* Read in the Incoming SCR value for CLP=0 traffic.	*/
	/* Default uses the incoming SCR for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, IN_SCR_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->in_scr0 = traf_parms_ptr->in_scr;
	else 
		traf_parms_ptr->in_scr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;
	
	/* Read in the Outgoing SCR value for CLP=0 traffic.	*/
	/* Default uses the outgoing SCR for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, OUT_SCR_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->out_scr0 = traf_parms_ptr->out_scr;
	else 
		traf_parms_ptr->out_scr0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

	/* Read in the Incoming MBS value for CLP=0 traffic.	*/
	/* Default uses the incoming MBS for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, IN_MBS_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->in_mbs0 = traf_parms_ptr->in_mbs;
	else 
		traf_parms_ptr->in_mbs0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

	/* Read in the Outgoing MBS value for CLP=0 traffic.	*/
	/* Default uses the outgoing MBS for aggregate traffic.	*/
	input_string= (char *) op_prg_list_access (conf_entry_list, OUT_MBS_CLP0_FD_INDEX + HARD_PVX_AFTER_START_TIME_OFFSET);
	if (strcmp (input_string, "default") == 0)
		traf_parms_ptr->out_mbs0 = traf_parms_ptr->out_mbs;
	else 
		traf_parms_ptr->out_mbs0 = (atof(input_string) * 1e6)/AMSC_ATM_CELL_SIZE;

	/* Verify the input traffic parameters and terminate the	*/
	/* simulation if any of the entries are invalid				*/
	ams_tm_verify_traffic_parameters (qos_class_string, traf_parms_ptr->cdvt, 
			traf_parms_ptr->in_pcr0, traf_parms_ptr->in_pcr, traf_parms_ptr->out_pcr0, traf_parms_ptr->out_pcr, 
			traf_parms_ptr->in_mcr, traf_parms_ptr->out_mcr, 
			traf_parms_ptr->in_scr0, traf_parms_ptr->in_scr, traf_parms_ptr->out_scr0, traf_parms_ptr->out_scr, 
			traf_parms_ptr->in_mbs0, traf_parms_ptr->in_mbs, traf_parms_ptr->out_mbs0, traf_parms_ptr->out_mbs,
			qos_parms_ptr->in_CLR, qos_parms_ptr->out_CLR);

	FOUT;
	}

static Boolean
oms_atm_hard_pvx_source_dest_obtain (Objid crct_compid, char* source_name_ptr, char* dest_name_ptr, 
									char* pvx_name, Boolean* verify_src_dest)
	{
	int				num_src = 0, num_dest = 0;
	int				num_hops, i;
	Objid			hop_id;
	Objid			input_compid;
	Objid			output_compid;
	Objid			input_id;
	Objid			output_id;
	char			special_value_ptr [256];

	/** Search all the rows in the PVX Description to find the source and destination	**/
	/** of the PVX Circuit.  The names go into the provided variables.					**/
	FIN (oms_atm_hard_pvx_source_dest_obtain (<args>));

	/* One by one, examine each hop of the PVX. */
	num_hops = op_topo_child_count (crct_compid, OPC_OBJTYPE_GENERIC);
	for (i = 0; i < num_hops; i++)
		{
		hop_id = op_topo_child (crct_compid, OPC_OBJTYPE_GENERIC, i);

		/* Examine the Input parameters to determine if this is the source. */
		op_ima_obj_attr_get (hop_id, "Input Parameters", &input_compid);
		
		/* The Input Parameter compound attribute only has one row.	*/
		input_id = op_topo_child (input_compid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (input_id, "Special Value", special_value_ptr);
		
		if (strcmp (special_value_ptr, AMSC_HARD_PVX_SOURCE) == 0)
			{
			if (++num_src > 1)
				{
				/* Two sources specified.  Return FALSE and enter a log message */
				oms_atm_hard_pvx_duplicate_src_dest_log_write (pvx_name);
				FRET (OPC_FALSE);
				}
			op_ima_obj_attr_get (hop_id, "Node", source_name_ptr);
			continue;
			}

		/* Examine the Output parameters to determine if this is the destination. */
		op_ima_obj_attr_get (hop_id, "Output Parameters", &output_compid);
		
		/* The Output Parameter compound attribute only has one row.	*/
		output_id = op_topo_child (output_compid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (output_id, "Special Value", special_value_ptr);
		
		if (strcmp (special_value_ptr, AMSC_HARD_PVX_DESTINATION) == 0)
			{
			if (++num_dest > 1)
				{
				/* Two destinations specified.  Return FALSE and enter a log message */
				oms_atm_hard_pvx_duplicate_src_dest_log_write (pvx_name);
				FRET (OPC_FALSE);
				}
			op_ima_obj_attr_get (hop_id, "Node", dest_name_ptr);
			continue;
			}
		}
	
	/* If no source or destination have been configured	*/
	/* do not verisy the source and destination.		*/
	if ((num_src == 0) && (num_dest == 0))
		*verify_src_dest = OPC_FALSE;
	else
		*verify_src_dest = OPC_TRUE;
			

	/* If 0 or 1 source and dest are found, return TRUE. Note that	*/
	/* hard PVXs do not need a source and dest node specified.	 	*/
	FRET (OPC_TRUE);
	}

static Boolean
oms_atm_hard_pvx_source_dest_find (List* pvx_conf_list, int line_count, int num_lines, 
	AmsT_PVX_Endpoint_Info* pvx_src_ptr, AmsT_PVX_Endpoint_Info* pvx_dest_ptr, 
	char* pvx_name, char* conn_name, char** error_str_ptr)
    {
    char*           pvx_conf_entry = OPC_NIL;
    List*           pvx_conf_entry_list = OPC_NIL;
    char*           hop_type_ptr = OPC_NIL;
    char*           source_name_ptr = OPC_NIL;
    char*           dest_name_ptr = OPC_NIL;
    Objid           source_node_objid;
    Objid           dest_node_objid;
    Boolean         result = OPC_FALSE;
    int             num_src  = 0;
	int				num_dest = 0;
    int             num_fields;

    /** Step through all the hops of this PVX Circuit.  Retrieve the Source and Destination.    **/
    /** If either is missing, FAILURE will be returned.                                         **/
    FIN (oms_atm_hard_pvx_source_dest_find (<args>));

	for (; line_count < num_lines; line_count++)
		{
		/*	Obtain the next configuration entry.	*/
		pvx_conf_entry = (char *) op_prg_list_access (pvx_conf_list, line_count);

        /* Decompose the entry into its individual components.  */
        pvx_conf_entry_list = op_prg_str_decomp (pvx_conf_entry, ",");

        /* Make sure the proper number of fields exist for circuit description  */
        /* before attempting to each individual field.                          */
        num_fields = op_prg_list_size (pvx_conf_entry_list);
        if (num_fields == HOP_DESC_NUM_VALID_FIELDS)
            {
            hop_type_ptr = (char*) op_prg_list_access (pvx_conf_entry_list, PVX_HOP_TYPE_FD_INDEX);
            if (strcmp (hop_type_ptr, AMSC_HARD_PVX_SOURCE) == 0)
                {
                if (++num_src > 1)
                    {
                    /* Two sources specified.  Return FALSE and enter a log message */
                    oms_atm_hard_pvx_duplicate_src_dest_log_write (pvx_name);
					
                    FRET (OPC_FALSE);
                    }
				source_name_ptr = (char*) op_prg_list_access (pvx_conf_entry_list, NODE_NAME_FD_INDEX);
                }
            else if (strcmp (hop_type_ptr, AMSC_HARD_PVX_DESTINATION) == 0)
                {
                if (++num_dest > 1)
                    {
                    /* Two destinations specified.  Return FALSE and enter a log message */
                    oms_atm_hard_pvx_duplicate_src_dest_log_write (pvx_name);
					
                    FRET (OPC_FALSE);
                    }
				
                dest_name_ptr = (char*) op_prg_list_access (pvx_conf_entry_list, NODE_NAME_FD_INDEX);
                }
            }
		else
			{
			/* All hops for this circuit have been processed */
			break;
			}
        } 

    /* If a source and a destination have been found, validate them */
    if (source_name_ptr && dest_name_ptr)
        {
        result = oms_atm_pvx_conf_verify_src_dest (conn_name, source_name_ptr, dest_name_ptr, &source_node_objid, 
						&dest_node_objid, pvx_src_ptr, pvx_dest_ptr, CONN_TYPE_PVX, error_str_ptr);
		
        if (result == OPC_TRUE)
            {
            FRET (OPC_TRUE);
            }
        else
            {
            oms_atm_hard_pvx_invalid_src_dest_log_write (source_name_ptr, dest_name_ptr, pvx_name, *error_str_ptr);
			/* Free the memory allocated to the error string		*/
			op_prg_mem_free (*error_str_ptr);
            FRET (OPC_FALSE);
            }
        }

    FRET (OPC_TRUE);
    }


static void
oms_atm_hard_pvx_desc_copy (AmsT_Hard_PVX_Desc* frst_pvx_ptr, AmsT_Hard_PVX_Desc* scnd_pvx_ptr)
	{
	AmsT_Traf_Parms*		traf_parms_ptr = OPC_NIL;
	AmsT_QoS_Parms*			qos_parms_ptr = OPC_NIL;

	/** Copies the information in frst_pvx_ptr into scnd_pvx_ptr;	**/
	FIN (oms_atm_hard_pvx_desc_copy (<args>));

	/* If either of the two pvx descriptions are NIL, simply return. */
	if (!frst_pvx_ptr || !scnd_pvx_ptr)
		FOUT;

	/* If the second description contains a traffic parameters	*/
	/* or QoS parameters, deallocate those. 					*/
	if (scnd_pvx_ptr->traf_parms_ptr)
		op_prg_mem_free (scnd_pvx_ptr->qos_parms_ptr);
	if (scnd_pvx_ptr->qos_parms_ptr)
		op_prg_mem_free (scnd_pvx_ptr->qos_parms_ptr);

	/* Copy the traffic parameters of the first description. */
	if (frst_pvx_ptr->traf_parms_ptr)
		{
		traf_parms_ptr = (AmsT_Traf_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
		op_prg_mem_copy (frst_pvx_ptr->traf_parms_ptr, traf_parms_ptr, sizeof (AmsT_Traf_Parms));
		}

	/* Copy the QoS parameters of the first description. */
	if (frst_pvx_ptr->qos_parms_ptr)
		{
		qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
		op_prg_mem_copy (frst_pvx_ptr->qos_parms_ptr, qos_parms_ptr, sizeof (AmsT_QoS_Parms));
		}

	op_prg_mem_copy (frst_pvx_ptr, scnd_pvx_ptr, sizeof (AmsT_Hard_PVX_Desc));
	scnd_pvx_ptr->traf_parms_ptr = traf_parms_ptr;
	scnd_pvx_ptr->qos_parms_ptr = qos_parms_ptr;

	FOUT;
	}

static Compcode
oms_atm_one_spvx_attr_parse (Objid pvx_objid,double* max_start_time)
	{
	char		spvx_name [128];
	char    	spvx_desc [128];
	Objid   	src_objid, dest_objid; 
	Compcode	status;
	char		str0 [128];
	int 		j;
	
	AmsT_PVX_Endpoint_Info pvx_src_endpoint;
	AmsT_PVX_Endpoint_Info pvx_dest_endpoint; 
	
	Objid		source_compid;
	Objid		source_id;
	Objid		dest_compid;
	Objid		dest_id; 
	
	char		source_node_name [OMSC_HNAME_MAX_LEN]; 
	char		dest_node_name   [OMSC_HNAME_MAX_LEN];
	char*		error_str = OPC_NIL;
	
	char		source_port [128];
	int			source_vpi;
	int			source_vci;
	
	char		dest_port [128];
	int			dest_vpi; 
	int			dest_vci;
	
	int			type;
	int			AAL_type;
	double		start_time = 0.0;
	double		stop_time;
	int			connection_weight;
	
	Objid		traf_contract_objid; 
	Objid		child_id; 
	Objid		char_name_objid;
	
	char		in_char_name [256];
	char		out_char_name [256];
	
	AmsT_Traf_Parms*	traf_parms_ptr = OPC_NIL; 
	AmsT_QoS_Parms*		qos_parms_ptr  = OPC_NIL; 
	int					qos_class; 
	AmsT_Traf_Contract*	traf_cont_ptr  = OPC_NIL; 
	
	char				pref_rte_name [128];
	List				*pref_rte_list_ptr = OPC_NIL;
	List				*temp_pref_rte_list_ptr = OPC_NIL; 
	int					no_nodes_in_pref_rte = 0;
	AmsT_Pref_Node*		pref_rte_node = OPC_NIL;
	int					num_rows;
	Objid				pref_rte_objid, pref_rte_child_id;
	Objid				path_config_objid, path_config_child_id;
	
	AmsT_PVX_Desc*		pvx_element_ptr;
	
	
	AmsT_VC_End*				vc_first_end_ptr; 
	AmsT_VC_End*				vc_second_end_ptr; 
	Boolean						first_end_stump = OPC_FALSE; 
	Boolean						second_end_stump = OPC_FALSE; 
	
	/* This function parses one spvx demand object  */
	/* and retains the attribute in the appropriate */
	/* state variables. */
	FIN(oms_atm_one_spvx_attr_parse (Objid pvx_objid));
	
	/* Get the connection name. */
	op_ima_obj_attr_get (pvx_objid, "name", spvx_name);
	
	/* Obtain the SPVX Connection description */
	op_ima_obj_attr_get (pvx_objid, SPVX_DESCR_STR, spvx_desc);
	
	/* Explore the topology to obtain the object id */
	/* of the source node of the spvx demand object.*/
	src_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
	if (src_objid == OPC_OBJID_INVALID)
		{
		FRET(OPC_COMPCODE_FAILURE); 
		}	
	oms_tan_hname_get (src_objid, source_node_name); 
	
	/* Explore the topology to obtain the object id of */
	/* the destination node of the spvx demand object. */
	dest_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0); 
	if (dest_objid == OPC_OBJID_INVALID)
   		{
   		FRET(OPC_COMPCODE_FAILURE); 
   		}
   	oms_tan_hname_get (dest_objid, dest_node_name);
	
	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		sprintf (str0, "Reading Source (%s) Destination (%s) pair", source_node_name, dest_node_name);
		op_prg_odb_print_major (str0, OPC_NIL);
		}
		
	/* Get the atm addresses of the endpoints of this SPVx */
	status = oms_atm_pvx_conf_obtain_atm_layer_address (spvx_name, src_objid, dest_objid,
		&pvx_src_endpoint, &pvx_dest_endpoint, &error_str);
	
	/* Issue a warning log if the source or    */
	/* destination atm addresses are not found */
	if (OPC_COMPCODE_FAILURE == status)
		{
		oms_atm_soft_pvx_invalid_src_dest_log_write (spvx_name, error_str); 

   		/* Free the memory that was allocated to the error		*/
   		/* string in the function atm_layer_addresses_obtain	*/
		op_prg_mem_free (error_str);
	   	
	   	FRET (OPC_COMPCODE_FAILURE); 
		}
    /* If the atm addresses of the source and destination are successfully */
   	/* retrieved, obtain traffic contract values. Otherwise, ignore this   */
	/* PVC entry														   */
	else
		{
   		/* Print some debugging information */
   		if (LTRACE_ACTIVE)
   			{
   			sprintf (str0, "Source (%s) Destination (%s) pair is a valid entry", source_node_name, dest_node_name);
   			op_prg_odb_print_minor (str0, OPC_NIL);
   			}
   		}
	
	/* Obtain the Source Parameters for the SPVX. */
	op_ima_obj_attr_get (pvx_objid, SPVX_INGRESS_PARMS_STR, &source_compid);
	
	/* The Source Parameter compound attribute only has one row.	*/
	source_id = op_topo_child (source_compid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (source_id, "Port", &source_port);
	op_ima_obj_attr_get (source_id, "VPI", &source_vpi);
	op_ima_obj_attr_get (source_id, "VCI", &source_vci);
	
	/* Obtain the Destination Parameters for the SPVX. */
	op_ima_obj_attr_get (pvx_objid, SPVX_EGRESS_PARMS_STR, &dest_compid);
		
   	/* The Destination Parameter compound attribute only has one row.	*/
   	dest_id = op_topo_child (dest_compid, OPC_OBJTYPE_GENERIC, 0);
   	op_ima_obj_attr_get (dest_id, "Port", &dest_port);
   	op_ima_obj_attr_get (dest_id, "VPI", &dest_vpi);
   	op_ima_obj_attr_get (dest_id, "VCI", &dest_vci);
	
	/* Obtain whether the specified entry is a PVC or PVP		*/
   	op_ima_obj_attr_get (pvx_objid, "SPVX Type", &type);
   	
   	/* Obtain the type oa AAL this PVX Supports	*/
   	op_ima_obj_attr_get (pvx_objid, "AAL Type", &AAL_type);
   	
   	/* Obtain the PVX start time. This time should be set	*/
   	/* to a value greater than what it takes for ATM routing*/
   	/* to complete across the network. PVX setup requires	*/
   	/* that the routing table be completely initialized		*/
   	op_ima_obj_attr_get (pvx_objid, "Start Time", &start_time);
		
   	/* Obtain the PVX stop time at which this PVX needs to 	*/
   	/* be deleted.											*/
   	op_ima_obj_attr_get (pvx_objid, "Deletion Time", &stop_time);
   	
   	/* Obtain the connection weight for this PVX			*/
   	op_ima_obj_attr_get (pvx_objid, "Connection Weight", &connection_weight);
	
	/* Make sure that the stop time is greater than the start time	*/
	if (stop_time <= start_time)
		{
		/* Set the stop time to end of simulation.	*/
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "Deletion time of SPVx (%f) is less than or equal to the start time (%f)", stop_time, start_time);
			op_prg_odb_print_minor (str0, "Setting Deletion Time to End of Simulation for this SPVx", OPC_NIL);
			}
		
		stop_time = -1.0;
		}
	
	/* Obtain the object ID of the traffic contract			*/
	/* compound attribute and call the parsing function		*/
	/* in order to fill the traffic and QoS structures		*/
	op_ima_obj_attr_get (pvx_objid, "Traffic Contract", &traf_contract_objid);
	if (traf_contract_objid == OPC_OBJID_INVALID)
		{
		oms_atm_pvx_conf_error ("Invalid traffic contract object ID",
			"Ensure that the SPVX Configuration has a sub-attribute called: Traffic Contract", OPC_NIL);
		}

	/* Obtain the child objid of traffic contract			*/
   	child_id = op_topo_child (traf_contract_objid, OPC_OBJTYPE_GENERIC, 0);
   
   	/* The 'Traffic Characteristics' attribute of a soft VC need not be parsed */
	/* in the absence of the ATM SPVX Config node. The purpose of parsing the  */
	/* Traffic Characteristics attribute on a VC is to match it later against  */
	/* the values defined in the ATM SPVX Config node - if the latter is       */
	/* missing the matching obviously will not be possible. Hence, we might as */
	/* well not parse the Traffic Characteristics at all.                      */
	if (is_extra_parsing_required == OPC_TRUE)
		{
		/* Obtain the Object ID of Characteristic Name compound attribute */
		op_ima_obj_attr_get (child_id, "Traffic Characteristics", &char_name_objid);
   
		/* Obtain the incoming & outgoing Characteristic Names 	*/
		child_id = op_topo_child (char_name_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (child_id, "Incoming", in_char_name);
		op_ima_obj_attr_get (child_id, "Outgoing", out_char_name);
	
		/* Default Incoming is same as Outgoing 				*/
		if (!strcmp (in_char_name, "Same as Outgoing"))
			strcpy (in_char_name, out_char_name);
		}
	else
		{
		/* In case the ATM SPVX Config node is missing, just    */
		/* assume the default setting for both characteristics. */
		strcpy (in_char_name, "Default"); 
		strcpy (out_char_name, "Default"); 
		}
	
	/* Allocate memory for the traffic and QoS parameters	*/
	traf_parms_ptr = (AmsT_Traf_Parms *) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
	qos_parms_ptr = (AmsT_QoS_Parms *) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
	if ((traf_parms_ptr == OPC_NIL) || (qos_parms_ptr == OPC_NIL))
		{
		oms_atm_pvx_conf_error ("Attempt to allocate memory for traffic and QoS parameters failed",
			OPC_NIL, OPC_NIL);
		}
	
	/* Fill in the traffic contract and QoS structures		*/
	ams_tm_traffic_contract_parse (traf_contract_objid, traf_parms_ptr, qos_parms_ptr, &qos_class);
	
	/* Given the traffic parameters, create a traffic		*/
	/* contract that will be used later for setting			*/
	/* up connections										*/
	traf_cont_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
	
	/* Oncethe traffic contract is created, */
	/* the traffic parameters are no longer */
	/* needed. */
	op_prg_mem_free (traf_parms_ptr); 
	
	if (traf_cont_ptr == OPC_NIL)
	   {
	   oms_atm_pvx_conf_error ("Unable to create a traffic contract given the traffic parameters",
		   OPC_NIL, OPC_NIL);
	   }
	
	if (type == PVC_CONNECTION)
		{
		/* Tag this traffic contract to indicate it is a PVC. 	*/
		/* Because traffic contracts are propagated across 		*/
		/* the network, this enables us to determine at the dest*/
		/* node that this connection is a PVC.					*/
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("It is a PVC connection", OPC_NIL);
			}
		
		ams_tm_traffic_contract_pvc_connection_set (traf_cont_ptr, AmsC_Conn_PVC_True);
		traf_cont_ptr->pvp_connection = OPC_FALSE;
		
		/* Get preferred route compound attribute	*/
		op_ima_obj_attr_get (pvx_objid, "Preferred Routes", &pref_rte_objid);
		pref_rte_child_id = op_topo_child (pref_rte_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the preferred route configured	*/
		op_ima_obj_attr_get (pref_rte_child_id, "Path Configuration", &path_config_objid);
		num_rows = op_topo_child_count (path_config_objid, OPC_OBJTYPE_GENERIC);
		
		if (num_rows > 0)
			{
			/* The preferred route configured is always the first row	*/
			path_config_child_id = op_topo_child (path_config_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Read in the name for the preferred route	*/
			op_ima_obj_attr_get (path_config_child_id, "Name", &pref_rte_name);
		
			if (strcmp (pref_rte_name, "Select Preferred Route...") != 0)
				{
				if ((temp_pref_rte_list_ptr = (List*) oms_data_def_entry_access ("preferred_dtl", pref_rte_name)) == OPC_NIL)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (str0, "Verify that the preferred route %s has been configured in the", pref_rte_name);
						op_prg_odb_print_major  ("Invalid preferred route", str0, 
							"Preferred DTL Configuration attribute", OPC_NIL);
						}
					}
				else
					{
					pref_rte_list_ptr = op_prg_list_create();
					oms_atm_pvx_conf_pref_rte_copy (temp_pref_rte_list_ptr, pref_rte_list_ptr);
				
					traf_cont_ptr->pref_rte_list_ptr = pref_rte_list_ptr;
					
					/* Print debugging information */
					if (op_prg_odb_ltrace_active ("dtl"))
						{						
						sprintf (str0, "Preferred Route %s", pref_rte_name);
						op_prg_odb_print_major (str0, OPC_NIL);
					
						no_nodes_in_pref_rte = op_prg_list_size (pref_rte_list_ptr);
					
						for (j = 0; j < no_nodes_in_pref_rte; j++)
							{				  
							pref_rte_node = (AmsT_Pref_Node*) op_prg_list_access (pref_rte_list_ptr, j);							
							sprintf (str0, "\t Node %s \t Port %s", pref_rte_node->pref_node_name, 
								pref_rte_node->pref_port_name);
							op_prg_odb_print_major (str0, OPC_NIL);
							}
						}
					}
				}
			}
		}
	else
		{
		traf_cont_ptr->pvp_connection = OPC_TRUE;
		}
	
	/* Create a structure to store the PVX information and		*/
	/* assign the elements of the structure						*/
	pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_mem_alloc (sizeof (AmsT_PVX_Desc));
	pvx_element_ptr->vc_objid = pvx_objid; 
	
	/* Only assign the name and description if they are specified.	*/
	if (!strcmp (spvx_name, AMSC_SPVX_CONFIG_NOT_USED_STR))
		traf_cont_ptr->connection_name = OPC_NIL;
	else
		{
		traf_cont_ptr->connection_name = 
			(char*) op_prg_mem_alloc (sizeof (char)* (strlen (spvx_name) + 1));
			
		strcpy (traf_cont_ptr->connection_name, spvx_name);
		}
	
	if (!strcmp(spvx_desc, AMSC_SPVX_CONFIG_NOT_USED_STR))
		traf_cont_ptr->connection_description = OPC_NIL;
	else
		{
		traf_cont_ptr->connection_description = (char*) op_prg_mem_alloc (sizeof (char)* (strlen (spvx_desc) + 1));
		strcpy (traf_cont_ptr->connection_description, spvx_desc);
		}
	
	/* Allocate memory for the characteristic names in the traffic contract */
	traf_cont_ptr->in_char_name = (char *) op_prg_mem_alloc ((strlen (in_char_name) + 1) * sizeof (char));
	traf_cont_ptr->out_char_name = (char *) op_prg_mem_alloc ((strlen (out_char_name) + 1) * sizeof (char));
	
	/* Store Characteristic names in the traffic contract */
	strcpy (traf_cont_ptr->in_char_name, in_char_name);
	strcpy (traf_cont_ptr->out_char_name, out_char_name);
	
	strcpy (pvx_element_ptr->spvx_name,		 	spvx_name);
	strcpy (pvx_element_ptr->spvx_desc, 		spvx_desc);
	strcpy (pvx_element_ptr->source_port_name,	source_port);
	strcpy (pvx_element_ptr->dest_port_name, 	dest_port);
	
	pvx_element_ptr->source_node_objid 		= src_objid;
	pvx_element_ptr->source_atm_address 	= pvx_src_endpoint.atm_addr;
	pvx_element_ptr->source_minor_port		= pvx_src_endpoint.minor_port;
	pvx_element_ptr->source_vpi				= source_vpi;
	pvx_element_ptr->source_vci				= source_vci;
	pvx_element_ptr->dest_node_objid 		= dest_objid;
	pvx_element_ptr->dest_atm_address		= pvx_dest_endpoint.atm_addr;
	pvx_element_ptr->dest_minor_port		= pvx_dest_endpoint.minor_port;
	pvx_element_ptr->dest_vpi				= dest_vpi;
	pvx_element_ptr->dest_vci				= dest_vci;
	pvx_element_ptr->pvx_qos_class 			= qos_class;
	pvx_element_ptr->pvx_aal_type 			= AAL_type;
	pvx_element_ptr->pvx_start_time 		= start_time;
	pvx_element_ptr->pvx_stop_time 			= stop_time;
	pvx_element_ptr->pvx_traffic_contract_ptr = traf_cont_ptr;
	pvx_element_ptr->pvx_qos_parms_ptr 		= qos_parms_ptr;
	pvx_element_ptr->pvx_connection_weight 	= connection_weight;
	pvx_element_ptr->spvx_type 				= type;
	
	if (*max_start_time < start_time)
		*max_start_time = start_time; 

	/* Find out if the two ends are "stumps" or "stitches" */
	first_end_stump = (strcmp (source_port, "Unassigned") == 0);
	second_end_stump = (strcmp (dest_port, "Unassigned") == 0);
	
	if ((first_end_stump && second_end_stump) == OPC_FALSE)
		{
		/* Do not consider VCs that cannot stitch at either end */
	
		/* Allocate memory to store info about the two VC ends */
		/* for the purpose of stitching VCs into paths.       */
		vc_first_end_ptr = (AmsT_VC_End*) op_prg_mem_alloc (sizeof (AmsT_VC_End)); 
		vc_second_end_ptr = (AmsT_VC_End*) op_prg_mem_alloc (sizeof (AmsT_VC_End)); 
	
		/* Tie the two ends of the VC together through internal pointers */
		vc_first_end_ptr->other_end_ptr = vc_second_end_ptr; 
		vc_second_end_ptr->other_end_ptr = vc_first_end_ptr; 
	
		/* Populate the internal members of each VC end ptr */
		if (first_end_stump == OPC_TRUE)
			{
			/* If the first VC end is a "stump" (i.e. it cannot stitch to  */
			/* another VC end) set its node_objid to be OPC_OBJID_INVALID. */
			atm_spvx_conf_vc_end_populate (vc_first_end_ptr, (void*) pvx_element_ptr, OPC_OBJID_INVALID, 
				source_port, source_vpi, source_vci, IS_NOT_HARD_VC); 
			}
		else
			{
			atm_spvx_conf_vc_end_populate (vc_first_end_ptr, (void*) pvx_element_ptr, src_objid, 
				source_port, source_vpi, source_vci, IS_NOT_HARD_VC); 
			}
	
		if (second_end_stump == OPC_TRUE)
			{
			/* If the second VC end is a "stump" (i.e. it cannot stitch to */
			/* another VC end) set its node_objid to be OPC_OBJID_INVALID. */
			atm_spvx_conf_vc_end_populate (vc_second_end_ptr, (void*) pvx_element_ptr, OPC_OBJID_INVALID, 
				dest_port, dest_vpi, dest_vci, IS_NOT_HARD_VC); 
			}
		else
			{
			atm_spvx_conf_vc_end_populate (vc_second_end_ptr, (void*) pvx_element_ptr, dest_objid, 
				dest_port, dest_vpi, dest_vci, IS_NOT_HARD_VC);
			}
	
		/* Insert the two VC end pointers into the lists */
		atm_spvx_conf_vc_ends_list_insert (&vc_ends_ordered_list, vc_first_end_ptr, atm_pvx_conf_vc_ends_compare);
		atm_spvx_conf_vc_ends_list_insert (&vc_ends_ordered_list, vc_second_end_ptr, atm_pvx_conf_vc_ends_compare);
		}
	
	/* Insert the PVX element to the sorted list 					*/
	op_prg_list_insert_sorted (pvx_list_ptr, pvx_element_ptr, oms_atm_pvx_conf_compare);
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


static Boolean
oms_atm_is_hop_dummy_stitch (Objid hop_id, char* port_name, int* vpi_ptr, int* vci_ptr, 
	Boolean first_row_context)
	{
	Boolean ret_val = OPC_FALSE; 
	Objid   input_params_comp_id, output_params_comp_id; 
	Objid   params_child_objid; 
	char    special_value_str [256];
	
	/* Returns whether this hop in PVX Circuit stands	  */
	/* for a "dummy" stitch point.       			  	  */
  
	/* A hop stands for a stitch point, if it contains    */
	/* information - either in the Input Parameters or    */
	/* in the Output Parameters - information that can    */
	/* be used to stitch an end of the VC to another VC   */
	
	/* A hop that stands for a stitch point is referred   */
	/* to as "dummy", if the information it contains      */
	/* cannot be used to chain stitched VCs together in   */
	/* such a way as to form a single connection of sub-  */
	/* sequent stitched VCs. The motivation of this       */
	/* definition arises from the fact that by default,   */
	/* each VC is parsed separately, and for each single  */
	/* VC one and only one ATM connection is created.     */
	/* When traffic is to be sent on the connection, the  */
	/* destination ATM address of the ATM VC is checked.  */
	/* By default, the destination ATM address is set to  */
	/* the end-of-VC node, not to the node at the end of  */
	/* the whole stitched VCs' sequence (yet traffic that */
	/* enters the first VC in the sequence has no choice  */
	/* but to proceed to the end of entire sequence of    */
	/* stitched VCs). In order to eliminate the disparity */
	/* between the advertised destination of the first VC */
	/* in a stitched sequence (by default, set to the end */
	/* of this VC) and the actual destination a packet    */
	/* entering the this first VC in the sequence is to   */
	/* eventually reach (which is the destination of the  */
	/* last VC in the sequence), we need to set the dest. */
	/* of the first VC in the sequence to that of the last*/
	/* VC in the sequence. That is what is meant by chain-*/
	/* ing stitched VCs together so as to form a single   */
	/* connection. 										  */
	
	/* It is possible to denote a hop as stitching point  */
	/* without specifying all the information required to */
	/* be able to connect the destination ATM address of  */
	/* the first VC in the stitched sequence to the dest. */
	/* of the last VC in the sequence. We refer to that   */
	/* case as a dummy stitching point. 				  */
	
	/* By convention, a hard VC is extended one  */
	/* more hop to meet with a stitching VC. in  */
	/* this extra hop, the port, vpi and vci of  */
	/* the stitching end of the other VC are re- */
	/* peated either in the Input Parameters (if */
	/* the extension occurs at the last hop) or  */
	/* Output Parameters (if the extension occurs*/
	/* at the beginning hop). This repetition is */
	/* instrumental in building a path out of a  */
	/* chain of subsequent stitched VCs - it is  */
	/* not a requirement, however. 				 */
	FIN(oms_atm_is_hop_dummy_stitch()); 
	
	if (first_row_context == OPC_TRUE) 
		{
		if (op_ima_obj_attr_exists (hop_id, "Input Parameters"))
			{
			op_ima_obj_attr_get (hop_id, "Input Parameters", &input_params_comp_id);
			params_child_objid = op_topo_child (input_params_comp_id, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get(params_child_objid, "Special Value", special_value_str);
			if (strcmp (special_value_str, "Stitch") == 0)
				{
				ret_val = OPC_TRUE; 
			
				/* If the Input Parameters are Stitch, the Output Parameters */
				/* may contain valid port, vpi and vci specifications.       */ 
				op_ima_obj_attr_get (hop_id, "Output Parameters", &output_params_comp_id); 
				params_child_objid = op_topo_child (output_params_comp_id, OPC_OBJTYPE_GENERIC, 0); 
				op_ima_obj_attr_get (params_child_objid, "Special Value", special_value_str); 
				if (strcmp (special_value_str, "Transit") == 0)
					{
					op_ima_obj_attr_get (params_child_objid, "Port", port_name); 
					op_ima_obj_attr_get (params_child_objid, "VPI", vpi_ptr); 
					op_ima_obj_attr_get (params_child_objid, "VCI", vci_ptr); 
					}
				}
			else 
				{
				/* The Input Parameters are not Stitch, check if they are transit */
				if (strcmp (special_value_str, "Transit") == 0)
					{
					/* Having the Input Parameters as Transit is by itself   */
					/* an indication that this hop is stitch. Otherwise, the */
					/* Input Parameters would be PVX Origin. 				 */
					/* ret_val = OPC_TRUE; */
					/* Actually we want to return FALSE, so this row will be */
					/* parsed, only totally dummy stitched rows should not be */
					/* parsed at all. */
					ret_val = OPC_FALSE; 
				
					/* Get the valid port, vpi, vci values */
					op_ima_obj_attr_get (params_child_objid, "Port", port_name); 
					op_ima_obj_attr_get (params_child_objid, "VPI", vpi_ptr); 
					op_ima_obj_attr_get (params_child_objid, "VCI", vci_ptr); 
					}
				}
			}
		}
	else
		{
		/* When the hard VC is joining another hard VC */
		/* the first hard VC will have a Cross Connect */
		/* for the Output Parameters of the last hop.  */
		if (op_ima_obj_attr_exists (hop_id, "Output Parameters"))
			{
			op_ima_obj_attr_get (hop_id, "Output Parameters", &output_params_comp_id);
			params_child_objid = op_topo_child (output_params_comp_id, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get(params_child_objid, "Special Value", special_value_str);
			if (strcmp (special_value_str, "Stitch") == 0)
				{
				ret_val = OPC_TRUE; 
				op_ima_obj_attr_get (hop_id, "Input Parameters", &input_params_comp_id);
				params_child_objid = op_topo_child (input_params_comp_id, OPC_OBJTYPE_GENERIC, 0);
				op_ima_obj_attr_get(params_child_objid, "Special Value", special_value_str);
				if (strcmp (special_value_str, "Transit") == 0)
					{
					op_ima_obj_attr_get (params_child_objid, "Port", port_name); 
					op_ima_obj_attr_get (params_child_objid, "VPI", vpi_ptr); 
					op_ima_obj_attr_get (params_child_objid, "VCI", vci_ptr); 
					}
				}
			else if (strcmp (special_value_str, "Transit") == 0)
				{
				/* Allow also the hard VC to terminate without a stitch extension */
				/* node, in order to accomodate the case of 1 hop VCs stitched    */
				/* together. */
				ret_val = OPC_FALSE; 
				params_child_objid = op_topo_child (output_params_comp_id, OPC_OBJTYPE_GENERIC, 0); 
				op_ima_obj_attr_get (params_child_objid, "Port", port_name); 
				op_ima_obj_attr_get (params_child_objid, "VPI", vpi_ptr); 
				op_ima_obj_attr_get (params_child_objid, "VCI", vci_ptr);
				}			
			}
		
		}

	FRET (ret_val);
    }

static Compcode
oms_atm_one_hard_pvx_attr_parse (Objid pvx_objid)
	{
	Objid		src_objid, dest_objid;
	
	char		pvx_name_ptr [256];
	char		pvx_desc_ptr [256];
	Objid		pvx_compid;
	
	char 		pvx_name [512];
	
	int			num_hops;
	
	char		source_node_name [OMSC_HNAME_MAX_LEN];
	char		dest_node_name   [OMSC_HNAME_MAX_LEN];
	
	Compcode	status;
	
	AmsT_PVX_Endpoint_Info pvx_src_endpoint;
	AmsT_PVX_Endpoint_Info pvx_dest_endpoint;
	
	char*		error_str = OPC_NIL;
	
	int			j;
	
	Objid		hop_id, hop_node_id;
	char		hop_name [OMSC_HNAME_MAX_LEN];
	int			hop_atm_address;
	
	AmsT_Hard_PVX_Node_Desc* node_elem_ptr = OPC_NIL;
	AmsT_Hard_PVX_Node_Desc	 tmp_node_elem;
	
	int			dummy, start_index;
	
	AmsT_Hard_PVX_Desc*		hard_pvx_ptr = OPC_NIL;
	
	Objid		traf_con_comp_id;
	Objid		child_id; 
	Objid		char_name_objid; 
	Objid 		subnet_id; 

	AmsT_VC_End* vc_first_end_ptr 	= OPC_NIL; 
	AmsT_VC_End* vc_second_end_ptr = OPC_NIL; 
	
	Boolean		ignore_vc_ends = OPC_FALSE; 
	int 		stitch_src_objid, stitch_dest_objid; 
	char		first_end_port_name [256] = "Unassigned"; 
	char       	second_end_port_name [256] = "Unassigned"; 
	int			first_end_vpi, first_end_vci;
	int			second_end_vpi, second_end_vci; 
	AmsT_Hard_PVX_Desc* first_hard_vc_desc_ptr = OPC_NIL; 
	AmsT_Hard_PVX_Desc* last_hard_vc_desc_ptr = OPC_NIL; 
	Objid   	pvx_src_objid;
	
	
	/* This function parses the attributes in a demand  */
	/* corresponding to a hard pvc. It accepts as       */
	/* parameter the object id of the said demand.      */
	FIN(oms_atm_one_hard_pvx_attr_parse(pvx_objid));
	
	/* Initialize the variables related to getting the */
	/* information about each end of this VCs. Such    */
	/* information is needed in order to match the     */
	/* stitched VCs into end-to-end ATM channels.      */
	first_end_vpi = OPC_INT_UNDEF; 
	first_end_vci = OPC_INT_UNDEF; 
	second_end_vpi = OPC_INT_UNDEF; 
	second_end_vci = OPC_INT_UNDEF; 	
	
	/* Create the list to hold all the nodal lists, if not already created */
	if (node_lptr == OPC_NIL )
		node_lptr = op_prg_list_create();
	
	/* Explore the topology to obtain the object id */
	/* of the source node of the spvx demand object.*/
	pvx_src_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
	if (pvx_src_objid == OPC_OBJID_INVALID)
		{
		FRET(OPC_COMPCODE_FAILURE); 
		}

	subnet_id = op_topo_parent (pvx_src_objid);
	op_ima_obj_attr_get (pvx_objid, "name", pvx_name_ptr);
	op_ima_obj_attr_get (pvx_objid, "Connection Description", pvx_desc_ptr);
	op_ima_obj_attr_get (pvx_objid, "PVX Circuit", &pvx_compid);

	/* Create the PVX name/description string to be used in any log messages. */
	sprintf (pvx_name, "%s (%s)", pvx_name_ptr, pvx_desc_ptr);
	
	/* Set the start index for looping over all PVX Circuit hops */
	start_index = 0;
	
	/* Find how many hops there are in this PVX Circuit attribute */
	num_hops = op_topo_child_count (pvx_compid, OPC_OBJTYPE_GENERIC);
	
	/* If the PVX Circuit attribute does not contain any hops, */
	/* we will simply ignore this PVX. We will not issue any   */
	/* warning message. 									   */
	if (num_hops == 0)
		{
		FRET(OPC_COMPCODE_FAILURE);  
		}
	
	/* We need to retrieve the source and destination of the PVX   */
	/* - these do not always coincide to the end nodes of the      */
	/* demand object representing the PVX - therefore, they will   */ 
	/* not be found in the topology, but in the PVX Circuit attrib.*/
	hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, 0);
	
	if (oms_atm_is_hop_dummy_stitch (hop_id, first_end_port_name, 
		&first_end_vpi, &first_end_vci, FIRST_ROW_CONTEXT) == OPC_TRUE)
		{
		/* First hop is a dummy place holder for a PVx - SPVx stitch */
		/* - ignore it when looping over the hops in PVX Circuit.    */
		start_index = 1;
		
		if ((first_end_vpi == OPC_INT_UNDEF) || (first_end_vci == OPC_INT_UNDEF))
			{
			/* Valid values for port name, vpi and vci have */
			/* not been found. This would happen if the VC  */
			/* contains an extra hop for stitching, but     */
			/* neither then Input nor the Output Parameters */
			/* specify any port, vpi, vci that can be used  */
			/* putting together stitched VCs in a path.     */
			/* In this case, we are setting a flag to avoid */
			/* further consideration of this VC's ends for  */
			/* stitching purposes. */
			ignore_vc_ends = OPC_TRUE; 
			}
		
		if (ignore_vc_ends == OPC_FALSE)
			{
			/* The node objid used in the 4-tuple (node objid, port name, */
			/* vpi, vci) always needs to be the node objid of the node    */
			/* named in the row corresponding to the stitch.              */
			/* Stitch rows can be either the first row or the last row in */
			/* PVX Circuit table. This is a first-row stitch - it gives   */
			/* the node objid for the first end stitch. 				  */
			hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get (hop_id, "Node", source_node_name); 
			if (oms_tan_name_is_hierarchical (source_node_name))
				{
				stitch_src_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, source_node_name);
				}
			else
				{
				stitch_src_objid = oms_tan_objid_from_hname_get (subnet_id, OPC_OBJTYPE_NDFIX, source_node_name); 
				}
			}
		
		if (op_topo_child_count (pvx_compid, OPC_OBJTYPE_GENERIC) == 2)
			{
			/* if this is a one-hop PVC (between a x-connect and src/dest)	*/
			/* set the src name to that of the x-connect.					*/
			
			/* Get the source objid as the objid of the demand's starting node */
			src_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
			oms_tan_hname_get (src_objid, source_node_name);
			}
		else
			{
			/* Get the source objid from the hop name found in PVX Circuit */
			hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, 1);
			op_ima_obj_attr_get (hop_id, "Node", source_node_name); 
			if (oms_tan_name_is_hierarchical (source_node_name))
				{
				src_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, source_node_name); 
				}
			else
				{
				src_objid = oms_tan_objid_from_hname_get (subnet_id, OPC_OBJTYPE_NDFIX, source_node_name);
				}
			}
		}
	else
		{
		/* Get the source objid as the objid of the demand's starting node */
		src_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
        
		/* Since we are exploiting the topology itself to get the source objid   */
		/* and source node name, we need to impose a sanity check against faulty */
		/* topology configuration. Namely, it can happen that a VC is created    */
		/* that is attached only at one end, but not at the other end. In such   */
		/* case, ignore the VC altogether. 										 */
		if (src_objid == OPC_OBJID_INVALID)
			{
			FRET(OPC_COMPCODE_FAILURE);
			}
		
		/* To cover the case when a hard VC starts with a valid Input Parameters (not Origin) in */
		/* the first hop, we need to set the node objid used for identifying a first end stitch. */
		stitch_src_objid = src_objid; 
		oms_tan_hname_get (src_objid, source_node_name);
		}
	
	hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, num_hops - 1);
	if (oms_atm_is_hop_dummy_stitch (hop_id, second_end_port_name, 
		&second_end_vpi, &second_end_vci, LAST_ROW_CONTEXT) == OPC_TRUE)
		{
		/* Last hop is a dummy place holder for a PVx - SPVx stitch */
		/* - ignore it when looping over the hops in PVX Circuit.    */
		num_hops--; 
		
		if ((!ignore_vc_ends) && ((second_end_vpi == OPC_INT_UNDEF) || (second_end_vci == OPC_INT_UNDEF)))
			{
			/* Valid values for port name, vpi and vci have */
			/* not been found. This would happen if the VC  */
			/* contains an extra hop for stitching, but     */
			/* neither then Input nor the Output Parameters */
			/* specify any port, vpi, vci that can be used  */
			/* putting together stitched VCs in a path.     */
			/* In this case, if we have not already done it,*/
			/* we set a flag to ignore this VC's ends for   */
			/* stitching. */
			ignore_vc_ends = OPC_TRUE; 
			}
		
		/* The node objid used in the 4-tuple (node objid, port name, */
		/* vpi, vci) always needs to be the node objid of the node    */
		/* named in the row corresponding to the stitch.              */
		/* Stitch rows can be either the first row or the last row in */
		/* PVX Circuit table. This is a last-row stitch - it gives    */
		/* the node objid for the second end stitch. 				  */
		hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, num_hops); 
		op_ima_obj_attr_get (hop_id, "Node", dest_node_name); 
		if (oms_tan_name_is_hierarchical (source_node_name))
			{
			stitch_dest_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, dest_node_name);
			}
		else
			{
			stitch_dest_objid = oms_tan_objid_from_hname_get (subnet_id, OPC_OBJTYPE_NDFIX, dest_node_name); 
			}

		if (op_topo_child_count (pvx_compid, OPC_OBJTYPE_GENERIC) == 2)
			{
			/* if this is a one-hop PVC (between a src/dest and x-connect)	*/
			/* set the dest name to that of the x-connect.					*/
			
			/* Get the destination objid as the objid of the demand's starting node */
			dest_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0); 
			oms_tan_hname_get (dest_objid, dest_node_name);
			}
		else
			{
			/* Get the destination objid from PVX Circuit hop name */ 
			hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, num_hops-1);
			op_ima_obj_attr_get (hop_id, "Node", dest_node_name);
			if (oms_tan_name_is_hierarchical (dest_node_name))
				{
				dest_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, dest_node_name); 
				}
			else
				{
				dest_objid = oms_tan_objid_from_hname_get (subnet_id, OPC_OBJTYPE_NDFIX, dest_node_name);
				}
			}
		}
	else
		{
		/* Get the destination objid as the objid of the demand's ending node */
		dest_objid = op_topo_assoc (pvx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0); 
		
		/* Since we are exploiting the topology itself to get the dest. objid    */
		/* and dest. node name, we need to impose a sanity check against faulty  */
		/* topology configuration. Namely, it can happen that a VC is created    */
		/* that is attached only at one end, but not at the other end. In such   */
		/* case, ignore the VC altogether. 										 */
		if (dest_objid == OPC_OBJID_INVALID)
			{
			FRET(OPC_COMPCODE_FAILURE);
			}
		
		/* To cover the case when a hard VC ends with a valid Output Parameters (not Termination) */
		/* in the last hop, we need to set the node objid used for identifying a 2nd end stitch.  */
		stitch_dest_objid = dest_objid;
		oms_tan_hname_get (dest_objid, dest_node_name);
		}
	
	if ((src_objid == OPC_OBJID_INVALID) || (dest_objid == OPC_OBJID_INVALID))
		{
		FRET(OPC_COMPCODE_FAILURE); 
		}
	
	/* First, get the ATM addresses of the Source and Destination of this circuit. 	*/	
	status = oms_atm_pvx_conf_obtain_atm_layer_address (pvx_name_ptr, src_objid, dest_objid, &pvx_src_endpoint, 
		&pvx_dest_endpoint, &error_str);
	
	if (status == OPC_COMPCODE_FAILURE)
		{
		/* Issue a log message and stop parsing for this PVX Circuit. */
		oms_atm_hard_pvx_invalid_src_dest_log_write (source_node_name, dest_node_name, pvx_name, error_str);
        
		/* Clean up the error string */
		if (error_str != OPC_NIL)
			op_prg_mem_free (error_str);
		
		FRET(OPC_COMPCODE_FAILURE);
		}

	for (j = start_index; j < num_hops; j++)
		{
		hop_id = op_topo_child (pvx_compid, OPC_OBJTYPE_GENERIC, j);
		op_ima_obj_attr_get (hop_id, "Node", hop_name);
		hop_node_id = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, hop_name);
		
		/* We need to retrieve the ATM address of each hop.   */
		/* The retrieved ATM address will be used to find     */
		/* the node_elem_ptr corresponding to an ATM module   */
		/* along the path of the VC. Each ATM module needs    */
		/* to accumulate in its corresponding node_elem_ptr   */
		/* a list of all the hard VCs passing through the     */
		/* ATM module. Ultimately, each ATM module will get   */
		/* a wakeup interrupt with the complete list in order */
		/* to set up the state for each hard VC in the list.  */ 
		/* We can retrieve the ATM address in 3 ways:         */
		/* 1. if this is the src of the VC, its ATM address   */
		/* has been already determined, just retrieve it.     */
		/* 2. if this is the dest. of the VC, its ATM address */
		/* has been already determined, just retrieve it.     */
		/* 3. otherwise, the ATM address needs to be inferred */
		/* from the hop information. 						  */
		if (j == start_index)
			{
			/* 1. This is the source of the VC. Retrieve */
			/* the already determined ATM address. 		 */
			hop_atm_address = pvx_src_endpoint.atm_addr; 
			}
		else if (j == num_hops -1)
			{
			/* 2. This is the dest. of the VC. Retrieve */
			/* the already determined ATM address.      */
			hop_atm_address = pvx_dest_endpoint.atm_addr; 
			}
		else
			{
			/* 3. This is neither the dest. nor the source of the VC. */				
			status = oms_atm_obtain_atm_layer_address_from_objid (hop_node_id, &hop_atm_address, pvx_name_ptr); 
			if (status == OPC_COMPCODE_FAILURE)
				{
				/* Issue a log message and stop parsing for this PVX */
				oms_atm_hard_pvx_bad_node_log_write (pvx_name, hop_name);
				FRET (OPC_COMPCODE_FAILURE);
				}
			}
		
		tmp_node_elem.atm_address = hop_atm_address;
		node_elem_ptr = (AmsT_Hard_PVX_Node_Desc*) op_prg_list_elem_find (node_lptr, 
			oms_atm_hard_pvx_node_comp, &tmp_node_elem, &dummy, &dummy);
		
		if (node_elem_ptr == OPC_NIL)
			{
			node_elem_ptr = (AmsT_Hard_PVX_Node_Desc*) op_prg_mem_alloc (sizeof (AmsT_Hard_PVX_Node_Desc));
			node_elem_ptr->atm_address = hop_atm_address;
			node_elem_ptr->hard_pvx_lptr = op_prg_list_create ();
			
			/* Get the objid for the atm call control module on that node. */
			node_elem_ptr->call_cntrl_objid = oms_atm_pvx_conf_obtain_source_module (hop_node_id, hop_atm_address);
			if (node_elem_ptr->call_cntrl_objid == OPC_OBJID_INVALID)
				{
				char	tmp_str [1088];
				sprintf (tmp_str, "Could not find a valid ATM Call Control Module within Node %s", hop_name);
				oms_atm_pvx_conf_error (tmp_str, OPC_NIL, OPC_NIL);
				}
			
			/* Insert the node desc into the state list. */
			op_prg_list_insert_sorted (node_lptr, node_elem_ptr, oms_atm_hard_pvx_node_comp);
			}
		
		
		/* Parse the remaining attributes into the hard PVX description.	*/
		/* Then store that in the nodes hop list.							*/
		hard_pvx_ptr = oms_atm_hard_pvx_hop_attrs_parse (hop_id);	
		
		/* Remember the PVX descriptions of this hard VC */
		/* corresponding to the first and the last hops. */
		/* This will prove useful during a subsequent    */
		/* stage where we will join the stitched ATM VCs */
		/* into bigger ATM channels. */
		if (ignore_vc_ends == OPC_FALSE)
			{
			if (j == start_index)
				{
				first_hard_vc_desc_ptr = hard_pvx_ptr; 
				}
		   
			if (j == num_hops - 1)
				{
				last_hard_vc_desc_ptr = hard_pvx_ptr; 
				}
			}
			
		hard_pvx_ptr->source_atm_address = pvx_src_endpoint.atm_addr;
		hard_pvx_ptr->dest_atm_address = pvx_dest_endpoint.atm_addr;
		hard_pvx_ptr->vc_objid = pvx_objid; 
		
		/* If this is the source of the hard PVC, store the source	*/
		/* minor port.												*/
		if (hard_pvx_ptr->source)
			{
			hard_pvx_ptr->minor_port = pvx_src_endpoint.minor_port;
			}
		else if (hard_pvx_ptr->destination)
			{
			/* If this is the destination, store the destination	*/
			/* minor port.											*/
			hard_pvx_ptr->minor_port = pvx_dest_endpoint.minor_port;
			}
		else
			{
			/* We don't have to worry about minor port values for	*/
			/* intermediate nodes. Set it to an undefined value		*/
			hard_pvx_ptr->minor_port = IPC_SUBINTF_INDEX_INVALID;
			}
					
		/* Parse the Circuit level Attributes describing the Hard PVX. */
		strcpy (hard_pvx_ptr->ckt_name_str, pvx_name_ptr);
		strcpy (hard_pvx_ptr->ckt_desc_str, pvx_desc_ptr);
		op_ima_obj_attr_get (pvx_objid, SPVX_AAL_TYPE_STR, &hard_pvx_ptr->aal_type);
		op_ima_obj_attr_get (pvx_objid, "PVX Type", &hard_pvx_ptr->pvx_type);
		
		/* Parse the compound attribute that contains the traffic	*/
		/* contract information										*/
		hard_pvx_ptr->traf_parms_ptr = (AmsT_Traf_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
		hard_pvx_ptr->qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
			
		op_ima_obj_attr_get (pvx_objid, SPVX_TRAF_CONT_STR, &traf_con_comp_id);
		
		/* Obtain the child objid of traffic contract */
		child_id = op_topo_child (traf_con_comp_id, OPC_OBJTYPE_GENERIC, 0);
		
		/* Obtain the Object ID of Characteristic Name compound attribute */
		op_ima_obj_attr_get (child_id, "Traffic Characteristics", &char_name_objid);
		
		/* The 'Traffic Characteristics' attribute of a hard VC need not be parsed */
		/* in the absence of the ATM SPVX Config node. The purpose of parsing the  */
		/* Traffic Characteristics attribute on a VC is to match it later against  */
		/* the values defined in the ATM SPVX Config node - if the latter is       */
		/* missing the matching obviously will not be possible. Hence, we might as */
		/* well not parse the Traffic Characteristics at all.                      */
		if (is_extra_parsing_required == OPC_TRUE)
			{
			/* Obtain the incoming & outgoing Characteristic Names 	*/
			child_id = op_topo_child (char_name_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (child_id, "Outgoing", hard_pvx_ptr->out_char_name);
			op_ima_obj_attr_get (child_id, "Incoming", hard_pvx_ptr->in_char_name);
		
			/* Default Incoming is same as Outgoing 				*/
			if (!strcmp (hard_pvx_ptr->in_char_name, "Same as Outgoing"))
				strcpy (hard_pvx_ptr->in_char_name, hard_pvx_ptr->out_char_name);
			}
		else
			{
			/* In the absence of the ATM SPVX Config node, we will assume */
			/* the default setting for both characteristics.              */
			strcpy (hard_pvx_ptr->in_char_name, "Default"); 
			strcpy (hard_pvx_ptr->out_char_name, "Default"); 
			}
		
		ams_tm_traffic_contract_parse (traf_con_comp_id, hard_pvx_ptr->traf_parms_ptr, 
			hard_pvx_ptr->qos_parms_ptr, &hard_pvx_ptr->qos_class);
		
		/* Insert the Hard PVX into the node's list. PVPs should	*/
		/* be inserted at the head of the list and PVCs should be	*/
		/* inserted at the tail of the list. This is so that PVPs 	*/
		/* are created before PVCs and will support multiple VCs	*/
		/* on the same VPI value.									*/
		if (hard_pvx_ptr->pvx_type == PVC_CONNECTION)
			{
			op_prg_list_insert (node_elem_ptr->hard_pvx_lptr, hard_pvx_ptr, OPC_LISTPOS_TAIL);
			}
		else
			{
			op_prg_list_insert (node_elem_ptr->hard_pvx_lptr, hard_pvx_ptr, OPC_LISTPOS_HEAD);
			}
		
		}/* This hop is done. */
	
	if (ignore_vc_ends == OPC_FALSE)
		{
		Boolean		first_end_stump = OPC_FALSE;
		Boolean		second_end_stump = OPC_FALSE; 

		/* Check if the two ends are "stumps". */
		first_end_stump = (strcmp (first_end_port_name, "Unassigned") == 0);
		second_end_stump = (strcmp (second_end_port_name, "Unassigned") == 0); 
	
		/* If we found valid values for the 4-tuple (node id, port name, vpi, vci) */
		/* for both ends of this hard VC, allocate the corresponding structs and   */
		/* insert them in the ordered list of VC ends. This list is used later for */
		/* finding an ATM channel composed of subsequent stitched VCs. */
		
		/*  For the purpose of  finding a sequence  */
		/*  of stitched VCs, we need not consider   */
		/*  a VC whose both ends are "stumps". 		*/
		if ((first_end_stump && second_end_stump) == OPC_FALSE)
			{
			/* Allocate memory to store info about the two VC ends */
			/* for the purpose of stitching VCs into paths.       */
			vc_first_end_ptr = (AmsT_VC_End*) op_prg_mem_alloc (sizeof (AmsT_VC_End)); 
			vc_second_end_ptr = (AmsT_VC_End*) op_prg_mem_alloc (sizeof (AmsT_VC_End)); 
	
			/* Tie the two ends of the VC together through internal pointers */
			vc_first_end_ptr->other_end_ptr = vc_second_end_ptr; 
			vc_second_end_ptr->other_end_ptr = vc_first_end_ptr; 
		
			/* Populate the internal members of each VC end ptr */
			if (first_end_stump == OPC_TRUE)
				{
				atm_spvx_conf_vc_end_populate (vc_first_end_ptr, (void*) first_hard_vc_desc_ptr, OPC_OBJID_INVALID, 
					first_end_port_name, first_end_vpi, first_end_vci, IS_HARD_VC);
				}
			else
				{		
				atm_spvx_conf_vc_end_populate (vc_first_end_ptr, (void*) first_hard_vc_desc_ptr, stitch_src_objid, 
					first_end_port_name, first_end_vpi, first_end_vci, IS_HARD_VC);
				}
		
			if (second_end_stump == OPC_TRUE)
				{
				atm_spvx_conf_vc_end_populate (vc_second_end_ptr, (void*) last_hard_vc_desc_ptr, OPC_OBJID_INVALID, 
					second_end_port_name, second_end_vpi, second_end_vci, IS_HARD_VC); 
				}
			else
				{
				atm_spvx_conf_vc_end_populate (vc_second_end_ptr, (void*) last_hard_vc_desc_ptr, stitch_dest_objid, 
					second_end_port_name, second_end_vpi, second_end_vci, IS_HARD_VC); 
				}

			/* Insert the VC end ptrs for both ends in a list */
			atm_spvx_conf_vc_ends_list_insert (&vc_ends_ordered_list, vc_first_end_ptr, atm_pvx_conf_vc_ends_compare);
			atm_spvx_conf_vc_ends_list_insert (&vc_ends_ordered_list, vc_second_end_ptr, atm_pvx_conf_vc_ends_compare);
			}
		}
	
	FRET(OPC_COMPCODE_SUCCESS);
	} /* This pvx is done. */


static Boolean 
is_vc_end_stump (AmsT_VC_End vc_end)
	{
	Boolean ret_val; 
	
	FIN (is_vc_end_stump()); 
	
	ret_val = (vc_end.stitch_id.node_objid == OPC_OBJID_INVALID); 
	
	FRET (ret_val); 
	}


static void
atm_spvx_conf_vc_ends_list_remove (List* list_ptr, int pos_index)
	{
	int   num_elem; 
	AmsT_VC_End* prev_elem_ptr; 
	AmsT_VC_End* next_elem_ptr; 
	
	/* Removes elements from a double-linked list, making  */
	/* sure to preserve the consistency of the pointers to */
	/* the previous and the next locations in the list.    */
	/* Note the somewhat unusual circumstances of this list*/
	/* - it is a List type, for which one can have access  */
	/* to any position inside the list. Yet, each element  */
	/* in the list keeps its own internal pointers to the  */
	/* previous and next elements. While these two indices */
	/* - classical for double linked lists - seem not to be*/
	/* necessary for the List type, they actually are: in  */
	/* the List type, one can move from one position to the*/
	/* next, provided one knows the position index. In our */
	/* application, after sorting, the position indices of */
	/* the list elements are not known. That is why we need*/
	/* to keep a direct index to the next/prev. element.   */
	FIN (atm_spvx_conf_vc_ends_list_remove()); 
	
	num_elem = op_prg_list_size (list_ptr); 
	
	if (pos_index >= num_elem)
		{
		FOUT; 
		}
	else if (pos_index == 0)
		{
		/* Removing from the beginning of the list */
		next_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, 1); 
		if (next_elem_ptr != OPC_NIL)
			{
			next_elem_ptr->prev_pos_ptr = OPC_NIL; 
			}
		op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD); 
		}
	else if (pos_index == num_elem - 1)
		{
		/* Removing from the end of the list */
		prev_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, pos_index - 1); 
		if (prev_elem_ptr != OPC_NIL)
			{
			prev_elem_ptr->next_pos_ptr = OPC_NIL; 
			}
		op_prg_list_remove (list_ptr, OPC_LISTPOS_TAIL); 
		}
	else
		{
		/* Removing from somewhere in the middle of the list */
		prev_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, pos_index - 1); 
		next_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, pos_index + 1); 
		prev_elem_ptr->next_pos_ptr = next_elem_ptr; 
		next_elem_ptr->prev_pos_ptr = prev_elem_ptr; 
		op_prg_list_remove (list_ptr, pos_index); 
		}	
	
	FOUT; 
	}

static void
atm_spvx_conf_vc_ends_list_insert (List* list_ptr, AmsT_VC_End* elem_ptr, 
	int (*compare_func) (const AmsT_VC_End*, const AmsT_VC_End*))
	{
	int 					i_low, i_mid, i_high;
	int						list_size; 
	int 					comparison_result; 
	AmsT_VC_End* 			cur_elem_ptr; 
	
	AmsT_VC_End* 			prev_elem_ptr;
	AmsT_VC_End*      		next_elem_ptr; 
	
	/* Inserts a VC end element into the ordered list of VC ends.     */
	/* After insertion, it takes care to connect the double-linked    */
	/* list pointers for the previous and next element in the list.   */
	/* Note that a List type offers a method of accessing its elem.   */
	/* at any location (much like an array). However, our application */
	/* requires that we advance or retreat from the current position  */
	/* by one position, which can be done with a List type if we know */
	/* the index of the current position. However, in our application,*/
	/* we do not know the final indices of each element, therefore to */
	/* move from one element to another we maintain a pair of pointers*/
	/* as in the double-linked lists. This function makes sure the    */
	/* consistency of the prev and next pointers is preserved upon    */
	/* insertion. */
	FIN (atm_spvx_conf_vc_ends_list_insert (list_ptr, elem_ptr, compare_func)); 
	
	if (list_ptr != OPC_NIL) 
		{
		/* Need to do binary search in order to find the index */
		/* at which the new element should be inserted.        */
		i_low = 0; 
		i_mid = 0; 
		list_size = op_prg_list_size (list_ptr); 
		i_high = list_size -1; 
		
		while ((i_low <= i_high) && (i_high >= 0))
			{
			i_mid = (i_low + i_high)/2; 			
			cur_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, i_mid); 
			comparison_result = compare_func (cur_elem_ptr, elem_ptr); 
			
			if (comparison_result == 1)
				{
				/* cur_elem < elem_ptr */
				i_low = i_mid + 1; 
				}
			else if (comparison_result == -1)
				{
				/* cur_elem > elem_ptr */
				i_high = i_mid - 1; 
				}
			else
				{
				/* cur_elem = elem_ptr */
				i_low = i_mid; 
				break; 
				}
			}
		
		/* Insert at postion i_mid - now the list */
		/* size becomes the old list_size + 1     */
		op_prg_list_insert (list_ptr, elem_ptr, i_low); 
		list_size++; 
					
		/* As a result of insertion, the double-linked list   */
		/* next and previous ptrs of the inserted element     */
		/* and of the two neighbors on either side need to be */
		/* updated. */
		if (i_low == 0)
			{
			/* Insertion at the beginning */
			elem_ptr->prev_pos_ptr = OPC_NIL; 
			if (list_size > 1) 
				{
				next_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, i_low + 1);  
				elem_ptr->next_pos_ptr = next_elem_ptr; 
				}
			else
				{
				next_elem_ptr = OPC_NIL; 
				elem_ptr->next_pos_ptr = OPC_NIL; 
				}
			
			if (next_elem_ptr != OPC_NIL)
				{
				next_elem_ptr->prev_pos_ptr = elem_ptr; 
				}				
			}
		else if (i_low == list_size - 1)
			{
			/* Insertion at the end */
			elem_ptr->next_pos_ptr = OPC_NIL; 
			
			if (i_low -1 >= 0)
				{
				prev_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, i_low - 1); 
				elem_ptr->prev_pos_ptr = prev_elem_ptr;
				}
			else
				{
				prev_elem_ptr = OPC_NIL; 
				elem_ptr->prev_pos_ptr = OPC_NIL; 
				}
			
			if (prev_elem_ptr != OPC_NIL)
				{
				prev_elem_ptr->next_pos_ptr = elem_ptr; 
				}
			}
		else 
			{
			/* Insertion in the middle */
			prev_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, i_low - 1); 
			next_elem_ptr = (AmsT_VC_End*) op_prg_list_access (list_ptr, i_low + 1); 
			
			elem_ptr->prev_pos_ptr = prev_elem_ptr; 
			elem_ptr->next_pos_ptr = next_elem_ptr; 
			
			if (prev_elem_ptr != OPC_NIL)
				{
				prev_elem_ptr->next_pos_ptr = elem_ptr; 
				}
			
			if (next_elem_ptr != OPC_NIL)
				{
				next_elem_ptr->prev_pos_ptr = elem_ptr; 
				}			
			}
		}
	
	FOUT; 
	}

static AmsT_VC_End*
atm_spvx_conf_stitching_vc_end_get (AmsT_VC_End* vc_end_ptr)
	{
	FIN (atm_spvx_conf_stitching_vc_end_get ()); 
	
	if (vc_end_ptr == OPC_NIL)
		FRET (OPC_NIL); 
	
	if (vc_end_ptr->prev_pos_ptr != OPC_NIL)
		{
		if (atm_pvx_conf_vc_ends_compare (vc_end_ptr, vc_end_ptr->prev_pos_ptr) == 0)
			{
			FRET (vc_end_ptr->prev_pos_ptr); 
			}
		}
	
	if (vc_end_ptr->next_pos_ptr != OPC_NIL)
		{
		if (atm_pvx_conf_vc_ends_compare (vc_end_ptr, vc_end_ptr->next_pos_ptr) == 0)
			{
			FRET (vc_end_ptr->next_pos_ptr); 
			}		
		}
	
	FRET (OPC_NIL); 
	}

static Boolean
atm_spvx_conf_is_spvc_source (AmsT_PVX_Desc* soft_vc_ptr)
	{
	Boolean ret_val = OPC_FALSE; 
	/* Returns TRUE if this soft VC's ingress node      */
	/* accepts traffic from higher layer AND its egress */
	/* node is a stitch. Returns FALSE, otherwise.      */
	FIN (atm_spvx_conf_is_spvc_source (soft_vc_ptr)); 
	
	ret_val = (soft_vc_ptr->source_vpi == -1) || (soft_vc_ptr->source_vci == -1); 
	
	FRET (ret_val); 
	}
		
static void
atm_spvx_conf_vc_ends_tie (AmsT_VC_End* vc_end_ptr1, AmsT_VC_End* vc_end_ptr2)
	{
	AmsT_Hard_PVX_Desc*		hard_vc_ptr1 = OPC_NIL; 
	AmsT_Hard_PVX_Desc* 	hard_vc_ptr2 = OPC_NIL; 
	char					ltrace_msg [256];
	
	/* This is the essential operation that needs to be done     */
	/* in order to relate the ends of a stitch VC path to one    */
	/* another in such a way that for the purpose of sending     */
	/* traffic on the stitched path of VCs, the stitching will   */
	/* be transparent. More specifically, it involves setting    */
	/* the final ATM address of one VC to be the end of the      */
	/* whole stitched path, rather than the end of the VC itself */
	
	/* We currently support only sequences of stitched VCs that  */
	/* 1. start and end with a hard VC 							 */
	/* 				AND 										 */
	/* 2. do not have any soft-to-soft VC stitch in the middle   */

	/* That's why, for the purpose of this function (tying the   */
	/* ATM addresses of the VCs at either end of the sequence),  */
	/* it suffices to implement the "tying" between the ends of  */
	/* hard VCs (since only hard VCs can start or end a sequence */
	/* according to condition 1.)								 */
	FIN (atm_spvx_conf_vc_ends_tie (vc_end_ptr1, vc_end_ptr2)); 
	
	/* If for some reason there are no references to valid VC pointers */
	/* in either vc_end_ptr1 or vc_end_ptr2, do not proceed further.   */
	if ((vc_end_ptr1->vc_ptr == OPC_NIL) || (vc_end_ptr2->vc_ptr == OPC_NIL))
		{
		FOUT; 
		}
	
	if (vc_end_ptr1->is_hard_vc == OPC_TRUE)
		{
		hard_vc_ptr1 = (AmsT_Hard_PVX_Desc*) vc_end_ptr1->vc_ptr; 

		if (vc_end_ptr2->is_hard_vc == OPC_TRUE)
			{
			/* HARD VC + HARD VC */
			hard_vc_ptr2 = (AmsT_Hard_PVX_Desc*) vc_end_ptr2->vc_ptr; 
			
			/* Tie the two ends together by assigning: */
			/* 1. source/destination ATM addresses     */
			
			/* Set the far end address on each side   */
			/* to the local address on the other side */
			if (hard_vc_ptr1->source == OPC_TRUE)
				{
				if (hard_vc_ptr2->destination == OPC_TRUE)
					{
					hard_vc_ptr1->dest_atm_address = hard_vc_ptr2->dest_atm_address;
					hard_vc_ptr2->source_atm_address = hard_vc_ptr1->source_atm_address; 
					
					if (LTRACE_STITCH)
						{
						sprintf (ltrace_msg, "Dest VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr1->ckt_name_str, hard_vc_ptr2->ckt_name_str,
							hard_vc_ptr2->dest_atm_address); 
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL); 
						
						sprintf (ltrace_msg, "Src VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr2->ckt_name_str, hard_vc_ptr1->ckt_name_str,
							hard_vc_ptr1->source_atm_address); 
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL);
						}	
					}
				else if (hard_vc_ptr2->source == OPC_TRUE) 
					{
					hard_vc_ptr1->dest_atm_address = hard_vc_ptr2->source_atm_address; 					
					hard_vc_ptr2->dest_atm_address = hard_vc_ptr1->source_atm_address; 
					
					if (LTRACE_STITCH)
						{
						sprintf (ltrace_msg, "Dest VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr1->ckt_name_str, hard_vc_ptr2->ckt_name_str, 
							hard_vc_ptr2->source_atm_address); 
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL); 
						
						sprintf (ltrace_msg, "Src VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr2->ckt_name_str, hard_vc_ptr1->ckt_name_str,
							hard_vc_ptr1->source_atm_address); 
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL);
						}
					}
				}
			else if (hard_vc_ptr1->destination == OPC_TRUE)
				{
				if (hard_vc_ptr2->destination == OPC_TRUE)
					{
					hard_vc_ptr1->source_atm_address = hard_vc_ptr2->dest_atm_address; 
					hard_vc_ptr2->source_atm_address = hard_vc_ptr1->dest_atm_address; 
					
					if (LTRACE_STITCH)
						{
						sprintf (ltrace_msg, "Dest VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr1->ckt_name_str, hard_vc_ptr2->ckt_name_str, 
							hard_vc_ptr2->dest_atm_address); 						
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL); 
						
						sprintf (ltrace_msg, "Src VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr2->ckt_name_str, hard_vc_ptr1->ckt_name_str, 
							hard_vc_ptr1->dest_atm_address); 						
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL);
						}
					}
				else if (hard_vc_ptr2->source == OPC_TRUE)
					{
					hard_vc_ptr1->source_atm_address = hard_vc_ptr2->source_atm_address; 
					hard_vc_ptr2->dest_atm_address = hard_vc_ptr1->dest_atm_address; 
					
					if (LTRACE_STITCH)
						{
						sprintf (ltrace_msg, "Dest VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr1->ckt_name_str, hard_vc_ptr2->ckt_name_str, 
							hard_vc_ptr2->source_atm_address); 											
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL); 
						
						sprintf (ltrace_msg, "Src VC [%s] <- Dest VC [%s] = %d",
							hard_vc_ptr1->ckt_name_str, hard_vc_ptr2->ckt_name_str, 
							hard_vc_ptr1->dest_atm_address); 										
						op_prg_odb_print_minor (ltrace_msg, OPC_NIL);
						}
					}
				}
			}
		}
		
	FOUT; 
	}


static void
atm_spvx_conf_vcs_stitch (List* ordered_vc_ends_lptr)
	{
	int				  list_size; 
	AmsT_VC_End* start_vc_end_ptr; 
	AmsT_VC_End* cur_vc_end_ptr;
	
	int				  cur_stump_pos; 		
	/* This function will traverse a list of VC ends ordered */
	/* by the 4-tuple (node_objid, port_name, vpi, vci).     */
	/* Each VC end is characterized by this 4-tuple. The VC  */
	/* ends can be split in two broad categories: those VC   */
	/* ends that do not stitch to other VC ends ("stumps")   */
	/* and those VC ends that stitch to other VC ends.       */ 
	/* ("stitches"). Each "stitch" VC end will stitch with   */
	/* one and only one other "stitch" VC end. When two VC   */
	/* ends stitch, their 4-tuples must be identical - and   */
	/* conversely, when 4-tuples are identical, the VC ends  */
	/* stitch. Since only two VC ends can stitch, it follows */
	/* that in the ordered list, among "stitch" VC ends, for */
	/* any given 4-tuple, there can be one and only one other*/
	/* identical 4-tuple. Also, note: as a corrolary of the  */
	/* ordering by 4-tuples, the "stumps" VC ends will be all*/
	/* grouped at the beginning of the list - this happens   */
	/* because the node_objid of the "stumps" are set to     */
	/* special values. */
		
	FIN (atm_spvx_conf_vcs_stitch ()); 
	
	list_size = op_prg_list_size (ordered_vc_ends_lptr);  
	
	if (list_size == 0)
		{ 
		/* There is nothing to do */
		FOUT; 
		}

	/* Start with the first VC end, which should be a "stump" VC end */
	cur_stump_pos = 0;
	/* Mark "stumps" so we will not consider a path twice */
	start_vc_end_ptr = (AmsT_VC_End*) op_prg_list_access (ordered_vc_ends_lptr, cur_stump_pos); 
	
	/* As long as there are "stump" VC ends in the ordered list ... */
	while ((start_vc_end_ptr != OPC_NIL) && (is_vc_end_stump (*start_vc_end_ptr) == OPC_TRUE))
		{
		start_vc_end_ptr->already_visited = OPC_TRUE; 
		
		/* Advance to the other VC end of this VC */
		cur_vc_end_ptr = start_vc_end_ptr->other_end_ptr; 
		
		while ((cur_vc_end_ptr != OPC_NIL) && (is_vc_end_stump (*cur_vc_end_ptr) == OPC_FALSE))
			{
			/* Get the "stitch" that stitches to the current VC end */
			cur_vc_end_ptr = atm_spvx_conf_stitching_vc_end_get (cur_vc_end_ptr);
			if (cur_vc_end_ptr != OPC_NIL)
				{
				/* Follow the "stitch" VC to its other end */
				cur_vc_end_ptr = cur_vc_end_ptr->other_end_ptr; 
				}
			}
		
		if (cur_vc_end_ptr != OPC_NIL)
			{
			/* We finished exploring one path - starting  */
			/* from a "stump" and ending in a "stump".    */
			atm_spvx_conf_vc_ends_tie (start_vc_end_ptr, cur_vc_end_ptr); 
			
			/* Mark the stump to avoid exploring this path twice */
			cur_vc_end_ptr->already_visited = OPC_TRUE; 
			}
		
		/* Move to the next "stump" that has not already been visited */
	    cur_stump_pos ++; 
		start_vc_end_ptr = (AmsT_VC_End*) op_prg_list_access (ordered_vc_ends_lptr, cur_stump_pos); 
		while ((cur_stump_pos < list_size) && (start_vc_end_ptr->already_visited == OPC_TRUE))
			{
			cur_stump_pos++; 
		    start_vc_end_ptr = (AmsT_VC_End*) op_prg_list_access (ordered_vc_ends_lptr, cur_stump_pos); 
			}
		}
	
	/* No more "stump" VC ends are left in */
	/* the ordered list, so we are done.   */
	/* Clean up the entire list of VC ends.*/
	while (op_prg_list_size (ordered_vc_ends_lptr) > 0)
		{
		cur_vc_end_ptr = (AmsT_VC_End*) op_prg_list_remove (ordered_vc_ends_lptr, OPC_LISTPOS_HEAD); 
		if ((cur_vc_end_ptr != OPC_NIL) && (cur_vc_end_ptr->stitch_id.port_name != OPC_NIL))
			{
			op_prg_mem_free (cur_vc_end_ptr->stitch_id.port_name); 
			}
		op_prg_mem_free (cur_vc_end_ptr); 
		}
	
	/* The list itself is not allocated in dynamic memory */
	/* so there is no reason to op_prg_mem_free its lptr. */
	
	FOUT; 
	}

static void
oms_atm_vcs_from_demands_parse (void)
	{
	int 	total_conn_num, i;
	Objid	conn_objid;
	char	read_str [50];
	
	/* This function will loop through all the demands of   */
	/* type connection found in the network - among these,  */
	/* the demands with the 'technology' field set to ATM   */
	/* are by definition either SPVx or PVx. Each such      */
	/* demand will be parsed appropriately based on whether */ 
	/* it is a PVx or a SPVx. 								*/
	
	FIN(oms_atm_vcs_from_demands_parse());
	
	/* Initialize the list of VC ends */
	/* used for finding stiched VCs.  */
	op_prg_list_init (&vc_ends_ordered_list);  
	
	total_conn_num = op_topo_object_count (OPC_OBJTYPE_DEMAND_CONN);
	
	/* Loop through all the demands of connection type */
	for (i = 0; i < total_conn_num; i++)
		{
		conn_objid = op_topo_object (OPC_OBJTYPE_DEMAND_CONN, i);
		op_ima_obj_attr_get (conn_objid, "technology", read_str);
		
	    /* Check if this is an ATM PVx or an ATM SPVx */
		if (strcmp(read_str, "ATM SPVx") == 0)
			{
			oms_atm_one_spvx_attr_parse (conn_objid, &max_spvx_start_time);
			}
		else if (strcmp (read_str, "ATM PVx") == 0)
			{
			oms_atm_one_hard_pvx_attr_parse (conn_objid);
			}		 
		}
	
	if (LTRACE_STITCH)
		{
		atm_spvx_vc_ends_list_print (); 
		}
	
	/* Now that all the ATM VCs in the network have been parsed */
	/* we need to take care of joining subsequently stitched    */
	/* hard VCs into one VC channel. */
	atm_spvx_conf_vcs_stitch (&vc_ends_ordered_list); 
	
	FOUT;
	}
  

static void	atm_spvx_vc_ends_list_print (void)
	{
	int 				i; 
	int 				list_size; 
	AmsT_VC_End* 		vc_end_ptr; 
	char				node_name [OMSC_HNAME_MAX_LEN]; 
	char				elem_msg [512]; 
	
	/* Prints ordered list of VC ends for debugging purposes */
	FIN (atm_spvx_vc_ends_list_print); 
	
	list_size = op_prg_list_size (&vc_ends_ordered_list); 

	op_prg_odb_print_major ("Ordered List of VC Ends (for stitching purposes):", OPC_NIL); 
	for (i = 0; i < list_size; i++)
		{
		vc_end_ptr = (AmsT_VC_End*) op_prg_list_access (
			&vc_ends_ordered_list, i); 
		
		if (vc_end_ptr->stitch_id.node_objid != OPC_OBJID_INVALID)
			{
			oms_tan_hname_get (vc_end_ptr->stitch_id.node_objid, node_name);
			}
		else
			{
			strcpy (node_name, "end of stitched VC sequence"); 
			}
		
		sprintf (elem_msg, "Element %d: node (%d/%s) port (%s), vpi (%d), vci (%d)", 
			i, vc_end_ptr->stitch_id.node_objid, node_name, vc_end_ptr->stitch_id.port_name, 
			vc_end_ptr->stitch_id.vpi, vc_end_ptr->stitch_id.vci);		
		op_prg_odb_print_minor (elem_msg, OPC_NIL); 
		}
	
	FOUT; 
	}

static Boolean ams_is_extra_parsing_required(void)
	{
	Boolean ret_val; 
	void* arg_mem_ptr; 
	/* This function decides if this process occurs inside the node  */
	/* ATM_SPVX_Conf (in which case extra parsing is required for    */
	/* GDF files, sequencing information etc.) or if this process    */
	/* is just spawned from the call control module of an ATM layer  */
	/* (in which case only the parsing of ATM VC demands is required.*/
	
	FIN (ams_is_extra_parsing_required()); 
	/* Check for dummy argmem pointer. By convention, if this process  */
	/* is invoked from the root process of the ATM SPVX Conf node, the */
	/* argmem pointer will be OPC_NIL. Otherwise, if this process is   */
	/* invoked from the call control process, there will be a non-NIL  */
	/* dummy argmem pointer. */
	
	arg_mem_ptr = op_pro_argmem_access();
	if (arg_mem_ptr != OPC_NIL)
		{
		/* This process is called from the call control module */
		/* => extra parsing is not required. 				   */
		ret_val = OPC_FALSE; 
		}
	else
		{
		/* This process is called from within the ATM SPVX Config node */
		/* => extra parsing is required. 							   */
		ret_val = OPC_TRUE; 
		}

	FRET (ret_val); 
	}

static void
oms_atm_spvx_conf_logs_write (void* PRG_ARG_UNUSED (input_ptr), int PRG_ARG_UNUSED (code))
	{
	Boolean			routed_conn_export = OPC_FALSE;
	Boolean			unrouted_conn_export = OPC_FALSE;
	int				calls_attempted = 0;
	int				calls_rejected = 0;
	
	/** Writes log messages at end of simulation	**/
	FIN (oms_atm_spvx_conf_logs_write (<args>));
	
	if (spvx_demand_sequencing_output && !spvx_demand_log_printed && number_of_spvx_config == 0)
		{
		/* Print out simulation log message			*/
		/* When we pass OPC_FALSE to it, the 		*/
		/* fucntion knows it is the end of 			*/
		/* simulation, so it output to simulation	*/
		/* log										*/
		oms_atm_pvx_sorted_list_log_write (OPC_NIL, OPC_FALSE);
	
		/* Set the flag to indicate simulation log 	*/
		/* is printed already to prevent duplicated	*/
		/* print									*/
		spvx_demand_log_printed = OPC_TRUE;
		}

	/* If the routed connections or the unrouted 	*/
	/* connections report is set to export, also	*/
	/* print the log indicating the number of VC's	*/
	/* that were routed								*/
	routed_conn_export = ams_atm_spvx_routed_conn_export_get ();
	unrouted_conn_export = ams_atm_spvx_unrouted_conn_export_get ();

	if (routed_conn_export || unrouted_conn_export)
		{
		/* Print the log indicating the 	*/
		/* number of VC routed				*/
		calls_attempted = ams_atm_total_calls_attempted_get ();
		calls_rejected = ams_atm_total_calls_rejected_get ();
		oms_atm_pvc_number_of_vc_routed_log_write (calls_attempted, calls_rejected);
		}
	
	FOUT;
	}

static void		 
atm_spvx_conf_vc_end_populate (AmsT_VC_End* vc_end_ptr, void* vc_ptr, Objid node_objid, 
				char* port_name, int vpi, int vci, Boolean is_hard_vc)
	{
	/* Populates the internal memebers of the */
	/* vc_end_ptr with specified values.      */
	FIN (atm_spvx_conf_vc_end_populate ()); 
	
	/* Allocate memory for the port name */
	if (port_name != OPC_NIL)
		{
		vc_end_ptr->stitch_id.port_name = (char*) op_prg_mem_alloc (
			(strlen (port_name)+1) * sizeof (char));
		strcpy (vc_end_ptr->stitch_id.port_name, port_name); 
		}
	else
		{
		vc_end_ptr->stitch_id.port_name = (char*) op_prg_mem_alloc (
			sizeof (char)); 
		strcpy (vc_end_ptr->stitch_id.port_name,  ""); 
		}
	
	vc_end_ptr->is_hard_vc = is_hard_vc; 
	vc_end_ptr->vc_ptr = vc_ptr; 
	vc_end_ptr->stitch_id.node_objid = node_objid; 
	vc_end_ptr->stitch_id.vpi = vpi; 
	vc_end_ptr->stitch_id.vci = vci; 
	
	/* For now, initialize list position pointers to NIL */
	/* Once this element is inserted into the list, the  */
	/* position ptrs will be assigned as in a double-    */
	/* linked list. */
	vc_end_ptr->prev_pos_ptr = OPC_NIL; 
	vc_end_ptr->next_pos_ptr = OPC_NIL; 
	
	FOUT; 
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void atm_spvx_conf (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_atm_spvx_conf_init (int * init_block_ptr);
	void _op_atm_spvx_conf_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_atm_spvx_conf_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_atm_spvx_conf_alloc (VosT_Obtype, int);
	void _op_atm_spvx_conf_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
atm_spvx_conf (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (atm_spvx_conf ());

		{
		/* Temporary Variables */
		int 			intrpt_type;
		Objid			jitter_objid;
		Objid			jitter_child_objid;
		Objid			spvx_demand_seq_objid;
		Objid			spvx_demand_seq_child_objid;
		int				spvx_setup_mode;
		
		
		
		 
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("atm_spvx_conf")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "Init", "atm_spvx_conf [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Init enter execs]", state0_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				max_spvx_start_time = 0.0; 
				
				my_id = op_id_self ();
				
				/* Obtain the surrounding node id */
				my_node_id = op_topo_parent (my_id); 
				
				/* Obtain the PVX start time. This time should be set	*/
				/* to a value greater than what it takes for ATM routing*/
				/* to complete across the network. PVX setup requires	*/
				/* that the routing table be completely initialized		*/
				/* op_ima_obj_attr_get (my_id, "SPVX Configuration Start Time", &pvx_conf_start_time); */
				
				/* Initialize the notification log handles */
				oms_atm_pvc_notif_log_init ();
				
				/* Initialize the spvx mode print list and the flag for print status*/
				spvx_demand_log_printed = OPC_FALSE;
				
				/* Initialize the flag to indicate whether this node	*/
				/* parsed the demands.									*/
				parsed_demands = OPC_FALSE;
				
				/* Increase the number of spvx config box number by 1 */
				number_of_spvx_config ++;
				
				/* Initialize the SPVX Start time jitter	*/
				spvx_start_time_jitter = 0.0;
				
				/* Initialize the list	*/
				node_lptr = OPC_NIL;
				
				/* Set the flag to indicate whether the extra parsing involved */
				/* when this process is spawned from the root process of the   */
				/* ATM_SPVX_Config node is required. 						   */
				is_extra_parsing_required = ams_is_extra_parsing_required(); 
				
				if (is_extra_parsing_required)
					{
					/* Get the SPVX Start Time Jitter attribute	*/
					op_ima_obj_attr_get (my_id, "SPVX Start Time Jitter", &jitter_objid);
					jitter_child_objid = op_topo_child (jitter_objid, OPC_OBJTYPE_GENERIC, 0);
				
					op_ima_obj_attr_get (jitter_child_objid, "Jitter", &spvx_jitter_flag);
					op_ima_obj_attr_get (jitter_child_objid, "Spread", &spvx_start_time_spread);
				
					/* Obtain the SPVX Demand Sequencing compound attribute ID 		*/
					op_ima_obj_attr_get (my_id, "SPVX Demand Sequencing", &spvx_demand_seq_objid);
					spvx_demand_seq_child_objid = op_topo_child (spvx_demand_seq_objid, OPC_OBJTYPE_GENERIC, 0);
				
					/* Obtain the SPVC Mode: Simultaneous Mode = 0, Sequential Mode = 1	*/
					op_ima_obj_attr_get (spvx_demand_seq_child_objid, "Mode", &spvx_setup_mode);
					op_ima_obj_attr_get (spvx_demand_seq_child_objid, "Demand Sequencing Output", &spvx_demand_sequencing_output);
					
					/* Set these variables in the global static file	*/
					ams_atm_spvx_setup_mode_set (spvx_setup_mode);
					ams_atm_spvx_demand_seq_log_export_set (spvx_demand_sequencing_output);
				
					/* Read and set the report attributes	*/
					oms_atm_spvx_reports_parse ();
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"atm_spvx_conf")


			/** state (Init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Init", "atm_spvx_conf [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Init", "Wait1", "tr_2", "atm_spvx_conf [Init -> Wait1 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Wait1", state1_enter_exec, "atm_spvx_conf [Wait1 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait1 enter execs]", state1_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"atm_spvx_conf")


			/** state (Wait1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Wait1", "atm_spvx_conf [Wait1 exit execs]")


			/** state (Wait1) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Wait1", "Wait2", "tr_3", "atm_spvx_conf [Wait1 -> Wait2 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "Wait2", state2_enter_exec, "atm_spvx_conf [Wait2 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait2 enter execs]", state2_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"atm_spvx_conf")


			/** state (Wait2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "Wait2", "atm_spvx_conf [Wait2 exit execs]")


			/** state (Wait2) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "Wait2", "Wait3", "tr_13", "atm_spvx_conf [Wait2 -> Wait3 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait3) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Wait3", state3_enter_exec, "atm_spvx_conf [Wait3 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait3 enter execs]", state3_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"atm_spvx_conf")


			/** state (Wait3) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Wait3", "atm_spvx_conf [Wait3 exit execs]")


			/** state (Wait3) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "Wait3", "Wait4", "tr_14", "atm_spvx_conf [Wait3 -> Wait4 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait4) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "Wait4", state4_enter_exec, "atm_spvx_conf [Wait4 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait4 enter execs]", state4_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"atm_spvx_conf")


			/** state (Wait4) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "Wait4", "atm_spvx_conf [Wait4 exit execs]")


			/** state (Wait4) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "Wait4", "Wait5", "tr_17", "atm_spvx_conf [Wait4 -> Wait5 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait5) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "Wait5", state5_enter_exec, "atm_spvx_conf [Wait5 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait5 enter execs]", state5_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"atm_spvx_conf")


			/** state (Wait5) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "Wait5", "atm_spvx_conf [Wait5 exit execs]")


			/** state (Wait5) transition processing **/
			FSM_TRANSIT_FORCE (6, state6_enter_exec, ;, "default", "", "Wait5", "Wait6", "tr_18", "atm_spvx_conf [Wait5 -> Wait6 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait6) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "Wait6", state6_enter_exec, "atm_spvx_conf [Wait6 enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [Wait6 enter execs]", state6_enter_exec)
				{
				/*************************************************************/
				/** Issue a self interrupt to allow all AAL clients such as **/
				/** LANE, IPAL, TPAL and ATM Sources to initialize. PVC		**/
				/** configuration will be initiated subsequent to these 	**/
				/** initial interrupts										**/
				/*************************************************************/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"atm_spvx_conf")


			/** state (Wait6) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "Wait6", "atm_spvx_conf [Wait6 exit execs]")


			/** state (Wait6) transition processing **/
			FSM_TRANSIT_FORCE (7, state7_enter_exec, ;, "default", "", "Wait6", "SPVX_Conf", "tr_19", "atm_spvx_conf [Wait6 -> SPVX_Conf : default / ]")
				/*---------------------------------------------------------*/



			/** state (SPVX_Conf) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "SPVX_Conf", state7_enter_exec, "atm_spvx_conf [SPVX_Conf enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [SPVX_Conf enter execs]", state7_enter_exec)
				{
				/*********************************************************/
				/** The PVC configuration table can be specified as a	**/
				/** compound attribute or in a file. If both are used	**/
				/** the PVC table is built from a combination of both	**/
				/** Duplicate PVC entries and invalid entried will be	**/
				/** ignored and a notification log will be printed		**/
				/** The PVP configuration table can be specified as a	**/
				/** compound attribute. Duplicate PVP entries are		**/
				/** accepted as long as they do not have the same 		**/
				/** traffic contract. Also, there cannot exist a PVC	**/
				/** and a PVP between the same source-destination pair	**/
				/*********************************************************/
				
				/* Initialize the list that will contain PVX 		*/
				/* information. 									*/
				if (pvx_list_ptr == OPC_NIL)
					pvx_list_ptr = op_prg_list_create ();
				
				if (is_extra_parsing_required)
					{
					/* Read the preferred DTLs specified in the comp	*/
					/* attr and record in the oms database 				*/
					oms_atm_pvx_conf_pref_dtl_comp_attr_obtain ();
				
					/* Parse the PVX Characteristics. These are used for*/
					/* PVC selection from a node when there are multiple*/
					/* PVCs to the same destination. 					*/
					oms_atm_pvx_characteristics_parse ("Traffic Characteristics Definition");
				
					/* This parses the SPVX Demand Sequencing. */
					oms_atm_spvx_demand_seq_parse ();
				
					/* Read in the PVC entries from the file if any		*/
					oms_atm_pvx_conf_data_file_read ();
					}
				
				/* Parsing of the demands is required if there are no	*/
				/* ATM config nodes or by the first ATM config node if	*/
				/* there are multiple ATM config nodes					*/
				if ((!is_extra_parsing_required) || ((is_extra_parsing_required) && (!ams_atm_demands_parsed_flag_get())))
					{
					/* Parses all the demands representing ATM VCs  */
					oms_atm_vcs_from_demands_parse();
					
					if (spvx_jitter_flag)
						{
						/* Introduce a jitter in the SPVX start time	*/
						oms_atm_pvx_add_jitter ();
						}
					
					/* Set the flag to indicate that the demands 	*/
					/* have been parsed so that another ATM config	*/
					/* node does not try and parse them again		*/
					ams_atm_demands_parsed_flag_set ();
					
					/* Set the flag to indicate that this node 		*/
					/* parsed the demands in the network			*/
					parsed_demands = OPC_TRUE;
					}
				
				/* When the last spvx config box reaches this state,*/
				/* for all configured PVX's wakeup the source		*/
				/* modules and notify them that they must initiate	*/
				/* PVX setup										*/
				if (--number_of_spvx_config == 0) 
					oms_atm_pvx_conf_wakeup_source_modules ();
				
				/* Schedule an interrupt at endsim to dump any result	*/
				/* related log messages if this node is an SPVX Config	*/
				if (is_extra_parsing_required && parsed_demands)
					{
					/* Schedule an end sim interrupt to dump any log	*/
					/* messages related to demand sequencing or call	*/
					/* blocking ratio output.							*/
					op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, oms_atm_spvx_conf_logs_write, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (SPVX_Conf) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "SPVX_Conf", "atm_spvx_conf [SPVX_Conf exit execs]")


			/** state (SPVX_Conf) transition processing **/
			FSM_TRANSIT_FORCE (8, state8_enter_exec, ;, "default", "", "SPVX_Conf", "PVx_Conf", "tr_15", "atm_spvx_conf [SPVX_Conf -> PVx_Conf : default / ]")
				/*---------------------------------------------------------*/



			/** state (PVx_Conf) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "PVx_Conf", state8_enter_exec, "atm_spvx_conf [PVx_Conf enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [PVx_Conf enter execs]", state8_enter_exec)
				{
				/*********************************************************/
				/** The PVX configuration table can be specified as a	**/
				/** compound attribute or in a file. If both are used	**/
				/** the PVX table is built from a combination of both.	**/
				/** Duplicate PVX entries and invalid entries will be	**/
				/** ignored and a notification log will be printed		**/
				/*********************************************************/
				
				if (is_extra_parsing_required)
					{
					/* Read in the PVX entries from the file if any	*/
					oms_atm_hard_pvx_data_file_read ();
					}
				
				/* For all configured PVX's wakeup the source		*/
				/* modules and notify them that they must initiate	*/
				/* Hard PVX setup									*/
				oms_atm_hard_pvx_wakeup_source_modules ();
				
				if (parsed_demands)
					{
					/* Schedule an interrupt to clear the lists used for VC wakeup   */
					/* - note that only the soft VCs have a start time specified, so */
					/* it is only the soft VC setup time that may occur later than at*/
					/* time zero. We need to make sure we do not clean up the list   */
					/* until after all the VC have been setup.   			         */
					op_intrpt_schedule_self (op_sim_time () + max_spvx_start_time + spvx_start_time_spread + 1.0, 0);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"atm_spvx_conf")


			/** state (PVx_Conf) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "PVx_Conf", "atm_spvx_conf [PVx_Conf exit execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [PVx_Conf exit execs]", state8_exit_exec)
				{
				/* Get interrupt related information	*/	
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (PVx_Conf) transition processing **/
			FSM_TRANSIT_FORCE (9, state9_enter_exec, ;, "default", "", "PVx_Conf", "list_cleanup", "tr_16", "atm_spvx_conf [PVx_Conf -> list_cleanup : default / ]")
				/*---------------------------------------------------------*/



			/** state (list_cleanup) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "list_cleanup", state9_enter_exec, "atm_spvx_conf [list_cleanup enter execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [list_cleanup enter execs]", state9_enter_exec)
				{
				/* Clean up the lists used for VC parsing and source module wakeup */
				
				if (pvx_list_ptr != OPC_NIL)
					{
					op_prg_list_free (pvx_list_ptr); 
					op_prg_mem_free (pvx_list_ptr);
					pvx_list_ptr = OPC_NIL;
					}
				
				
				if (node_lptr != OPC_NIL)
					{
					op_prg_list_free (node_lptr); 
					op_prg_mem_free (node_lptr); 
					}
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"atm_spvx_conf")


			/** state (list_cleanup) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "list_cleanup", "atm_spvx_conf [list_cleanup exit execs]")
				FSM_PROFILE_SECTION_IN ("atm_spvx_conf [list_cleanup exit execs]", state9_exit_exec)
				{
				/* Get interrupt related information	*/	
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (list_cleanup) transition processing **/
			FSM_TRANSIT_MISSING ("list_cleanup")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"atm_spvx_conf")
		}
	}




void
_op_atm_spvx_conf_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_atm_spvx_conf_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Print all the information relating to PVC's */
		if (pvx_list_ptr != OPC_NIL)
			{
			printf ("\n");
			oms_atm_pvx_conf_info_print ();
			}
		else
			{
			printf ("PVC Configuration has not yet taken place\n");
			
			if (pvx_conf_start_time == 0.0)
				printf ("Try this diagnostic at a later time\n");
			else
				printf ("Try this diagnostic after %f seconds\n", pvx_conf_start_time);
			}
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_atm_spvx_conf_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_atm_spvx_conf_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_atm_spvx_conf_svar function. */
#undef pvx_conf_start_time
#undef global_ip_table_handle
#undef my_id
#undef spvx_order_bandwidth
#undef spvx_order_pvx
#undef spvx_qos_rank
#undef number_of_qos_rank
#undef spvx_preference_rank
#undef number_of_spvx_rank
#undef spvx_demand_log_printed
#undef node_lptr
#undef spvx_start_time_jitter
#undef spvx_start_time_spread
#undef spvx_jitter_flag
#undef spvx_demand_sequencing_output
#undef my_node_id
#undef is_extra_parsing_required
#undef max_spvx_start_time
#undef parsed_demands

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_atm_spvx_conf_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_atm_spvx_conf_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (atm_spvx_conf)",
		sizeof (atm_spvx_conf_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_atm_spvx_conf_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	atm_spvx_conf_state * ptr;
	FIN_MT (_op_atm_spvx_conf_alloc (obtype))

	ptr = (atm_spvx_conf_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "atm_spvx_conf [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_atm_spvx_conf_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	atm_spvx_conf_state		*prs_ptr;

	FIN_MT (_op_atm_spvx_conf_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (atm_spvx_conf_state *)gen_ptr;

	if (strcmp ("pvx_conf_start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvx_conf_start_time);
		FOUT
		}
	if (strcmp ("global_ip_table_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ip_table_handle);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("spvx_order_bandwidth" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_order_bandwidth);
		FOUT
		}
	if (strcmp ("spvx_order_pvx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_order_pvx);
		FOUT
		}
	if (strcmp ("spvx_qos_rank" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->spvx_qos_rank);
		FOUT
		}
	if (strcmp ("number_of_qos_rank" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_of_qos_rank);
		FOUT
		}
	if (strcmp ("spvx_preference_rank" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->spvx_preference_rank);
		FOUT
		}
	if (strcmp ("number_of_spvx_rank" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_of_spvx_rank);
		FOUT
		}
	if (strcmp ("spvx_demand_log_printed" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_demand_log_printed);
		FOUT
		}
	if (strcmp ("node_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_lptr);
		FOUT
		}
	if (strcmp ("spvx_start_time_jitter" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_start_time_jitter);
		FOUT
		}
	if (strcmp ("spvx_start_time_spread" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_start_time_spread);
		FOUT
		}
	if (strcmp ("spvx_jitter_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_jitter_flag);
		FOUT
		}
	if (strcmp ("spvx_demand_sequencing_output" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_demand_sequencing_output);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("is_extra_parsing_required" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->is_extra_parsing_required);
		FOUT
		}
	if (strcmp ("max_spvx_start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_spvx_start_time);
		FOUT
		}
	if (strcmp ("parsed_demands" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parsed_demands);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

