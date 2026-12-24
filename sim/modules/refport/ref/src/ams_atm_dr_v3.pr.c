/* PROVENANCE: the reference's own process model atm/ams_atm_dr_v3.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ams_atm_dr_v3 -mod_dirs C:\Users\Docker\nlgen_pr
 * (87736 bytes, 2501 lines as generated; sha256 1217850aaf0e92766b03e9e7bfcb0e76080b7847fb8d2878a496a61539d9497e).
 * The installation ships this model as a .pr.m only. Manifest row: model `ams_atm_dr_v3` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ams_atm_dr_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_dr_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A4A 6B2B1A4A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_pk_support.h>
#include <ams_atm_api.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_sim_attr_cache.h>
#include <oms_pr.h>
#include <pnni_rte_ptypes.h>
#include <ams_atm_ima_support.h>

/* Transition macros */
#define ARP				(inv_type == AMSC_ATM_DR_INV_PACKET  && pk_type == AMSC_ATM_DR_PK_TYPE_ARP)
#define RTE_AD			(inv_type == AMSC_ATM_DR_INV_PACKET  && pk_type == AMSC_ATM_DR_PK_TYPE_RTE_AD)
#define UPDATE			(inv_type == AMSC_ATM_DR_INV_UPDATE)
#define FAILURE			(intrpt_type == OPC_INTRPT_FAIL)
#define RECOVERY		(intrpt_type == OPC_INTRPT_RECOVER)

#define NOTIFY_COMPLETE (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)

#define NEIGHBOR_NOTIFY	((op_intrpt_type () == OPC_INTRPT_REMOTE) && \
						 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define LTRACE_ACTIVE 	(debug_mode &&									\
						 (op_prg_odb_ltrace_active ("ams") || 			\
						  op_prg_odb_ltrace_active ("ams_atm") || 		\
						  op_prg_odb_ltrace_active ("ams_atm_dr") ||	\
						  op_prg_odb_trace_active ()))

extern AtmT_ATM_State* 	ams_atm_state_info_get (Objid);
static double 			ams_atm_dr_vp_cost (AtmT_Port_Desc*, AtmT_VP_Desc*);
static Compcode			ams_atm_dr_interface_type_find (Objid neighbor_node_id);
static void				ams_atm_dr_pk_send (Packet*, int);
static void				ams_atm_dr_route_inc (AtmT_Dr_Node_Addr, Packet*,int);
static void				ams_atm_dr_routes_scrub (double);
static void				ams_atm_dr_bcast_arps (void);
static void				ams_atm_dr_costs_learn (void);
static AtmT_Dr_Route*	ams_atm_dr_route_list_query (AtmT_Dr_Node_Addr);
static void 			ams_atm_dr_failure_handle (void);
static void				ams_atm_dr_interfaces_print (void);
static void				ams_atm_dr_error (const char*, const char*, const char*);
static void				ams_atm_dr_next_node_order_find (AtmT_Dr_Node_Addr, int, int);
static Boolean			ams_atm_dr_class_cost_update (AtmT_Dr_Route*, int, int, double);
static void 			ams_atm_dr_route_advertise (AtmT_Dr_Route*, int);
static void				ams_atm_dr_port_failure_handle (int);
static void				ams_atm_dr_internal_end_stn_address_reg (int, int, int, Objid);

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
	Objid	                  		my_id                                           ;
	Objid	                  		my_pro_id                                       ;
	Objid	                  		my_node_id                                      ;
	Prohandle	              		my_prohandle                                    ;
	Objid	                  		call_control_module_id                          ;	/* Object ID and streams indices for communication to  */
	                        		                                                	/* and from call control.                       */
	int	                    		to_call_control_stream_index                    ;
	int	                    		from_call_control_stream_index                  ;
	AtmT_Dr_Node_Addr	      		loc_node_addr                                   ;
	AtmT_Trace_Info	        		tr_info                                         ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;	/* State information gathered during neighbor   */
	                        		                                                	/* notification process.                   */
	List	                   		stored_event_list                               ;	/* There can be events scheduled for this module  */
	                        		                                                	/* before the neighbor notification is complete  */
	                        		                                                	/* The stored_event_list will hold these events  */
	Boolean	                		stored_event_pending                            ;
	AtmT_Connection_Handle*			conn_handle_pptr                                ;	/* Array to hold the connection handles for    */
	                        		                                                	/* the ATM Vitual Circuits that will be used   */
	                        		                                                	/* for data transfer.                    */
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* Handle returned by the process registry when  */
	                        		                                                	/* this process.                          */
	int	                    		node_type                                       ;	/* Information related to the routing data and   */
	                        		                                                	/* routing tables.                        */
	List*	                  		route_list                                      ;
	List*	                  		destination_address_list                        ;
	AtmT_Dr_Intf*	          		interface_table                                 ;
	int	                    		num_interfaces                                  ;
	char	                   		proc_model_name [128]                           ;
	char	                   		pid_string [128]                                ;
	AtmT_ATM_State*	        		atm_state_ptr                                   ;
	int	                    		to_layer_stream_index                           ;
	Boolean	                		passive_failure_detection                       ;
	Boolean	                		debug_mode                                      ;
	double	                 		regular_route_update                            ;
	AtmT_Dr_Route_Info*	    		route_info_ptr                                  ;
	List*	                  		gbl_end_station_address_map_list_ptr            ;
	Boolean	                		rte_sim_efficiency_enabled                      ;
	double	                 		rte_stop_time                                   ;
	Objid	                  		sigmod_objid                                    ;	/* Object ID of the signaling module on this stack  */
	Objid	                  		dv_rte_child_params                             ;	/* Objid ID of the child Distance Vector Parameters attribute  */
	} ams_atm_dr_v3_state;

#define my_id                   		op_sv_ptr->my_id
#define my_pro_id               		op_sv_ptr->my_pro_id
#define my_node_id              		op_sv_ptr->my_node_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define call_control_module_id  		op_sv_ptr->call_control_module_id
#define to_call_control_stream_index		op_sv_ptr->to_call_control_stream_index
#define from_call_control_stream_index		op_sv_ptr->from_call_control_stream_index
#define loc_node_addr           		op_sv_ptr->loc_node_addr
#define tr_info                 		op_sv_ptr->tr_info
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define stored_event_list       		op_sv_ptr->stored_event_list
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define conn_handle_pptr        		op_sv_ptr->conn_handle_pptr
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define node_type               		op_sv_ptr->node_type
#define route_list              		op_sv_ptr->route_list
#define destination_address_list		op_sv_ptr->destination_address_list
#define interface_table         		op_sv_ptr->interface_table
#define num_interfaces          		op_sv_ptr->num_interfaces
#define proc_model_name         		op_sv_ptr->proc_model_name
#define pid_string              		op_sv_ptr->pid_string
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define to_layer_stream_index   		op_sv_ptr->to_layer_stream_index
#define passive_failure_detection		op_sv_ptr->passive_failure_detection
#define debug_mode              		op_sv_ptr->debug_mode
#define regular_route_update    		op_sv_ptr->regular_route_update
#define route_info_ptr          		op_sv_ptr->route_info_ptr
#define gbl_end_station_address_map_list_ptr		op_sv_ptr->gbl_end_station_address_map_list_ptr
#define rte_sim_efficiency_enabled		op_sv_ptr->rte_sim_efficiency_enabled
#define rte_stop_time           		op_sv_ptr->rte_stop_time
#define sigmod_objid            		op_sv_ptr->sigmod_objid
#define dv_rte_child_params     		op_sv_ptr->dv_rte_child_params

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_dr_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_dr_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_rte_mod_sv_init ()
	{
	/** This procedure initializes the state variables used	**/
	/** to keep track of the AMS module object IDs and 		**/
	/** stream indices.										**/
	FIN (ams_atm_rte_mod_sv_init ());

	/* Obtain the module's object ID. */
	my_id = op_id_self ();

	/* Register the ATM mgmt process in the model-wide registry.	*/
	/* Obtain the node's objid. */
	my_node_id = op_topo_parent (my_id);

	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (op_pro_self ());

	/* Obtain the process's prohandle. */
	my_prohandle = op_pro_self ();

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_routing PID (%d)", my_pro_id);

	/* Obtain the name of the process. It is the "process model" attribute of the module. */
	op_ima_obj_attr_get (my_id, "process model", proc_model_name);

	/* Initialize the variables. */
	call_control_module_id 			= OPC_OBJID_NULL;
	to_call_control_stream_index 	= OPC_INT_UNDEF;
	from_call_control_stream_index 	= OPC_INT_UNDEF;

	/* Trace information for message sending. */
	tr_info.pid_str = pid_string;

	/* Create the route list.					*/
	route_list = op_prg_list_create ();
	
	/* Create the list for reachable addresses	*/
	destination_address_list = op_prg_list_create ();
	if (destination_address_list == OPC_NIL)
		ams_atm_dr_error ("Unable to allocate ATM destination address list.", OPC_NIL, OPC_NIL);

	/* Initialize variables required for event storage. */
	op_prg_list_init (&stored_event_list);
	stored_event_pending = OPC_FALSE;

	/* Store state of debug mode. */
	debug_mode = op_sim_debug ();

	FOUT;
	}


static void
ams_atm_rte_nbr_intrpt_proc (AmsT_Neighbor_Data * ndata_ptr, AmsT_Neighbor_Desc * ndesc_ptr, void * state_ptr)
	{
	AmsT_Neighbor_Verify_Desc	vdesc;
		
	/** This procedure handles a neighbor notification event in an AMS	**/
	/** ATM mgmt specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_atm_rte_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_CALL_CONTROL:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &call_control_module_id;
			vdesc.mod_name 		= "ATM Routing";
			vdesc.nbr_name 		= "ATM Call Control";
			vdesc.nbr_type 		= AMSC_MTYPE_CALL_CONTROL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_call_control_stream_index;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_call_control_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.  Issue error message. */
			ams_atm_dr_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if (call_control_module_id == OPC_OBJID_NULL)
			{
			/* At least one of the required module types is missing. Issue	*/
			/* error message.												*/
			ams_atm_dr_error ("Did not receive neighbor notifications from ",
				"required module types, which is AMSC_MTYPE_CALLC_ONTROL",
				OPC_NIL);
			}
 		}

	FOUT;
	}


static double
ams_atm_dr_vp_cost (AtmT_Port_Desc* pdesc_ptr, AtmT_VP_Desc * vp_ptr)
	{
	double 			cost;

	/** This procedure computes the cost for the specified VP. 		**/
	/** The cost is:												**/
	/** 1.0 + (AMSC_ATM_DR_BANDWIDTH_COST_FACTOR / avail_bandwidth)	**/
	/**	1.0 is the cost for one hop.  The factor divided by the		**/
	/** available bandwidth is the cost that increases when less	**/
	/** bandwidth is available.  The factor allows a tradeoff		**/
	/** point to be set: one hop versus some bandwidth factor.		**/
	FIN (ams_atm_dr_vp_cost (<args>));

	/* if the cost is auto assigned, compute it based on the	*/
	/* available bandwidth. Otherwise, use the static value		*/
	if (vp_ptr->cost == AMSC_ATM_ADMIN_COST_AUTO_ASSIGN)
		{
		cost = 1.0 + (pdesc_ptr->ref_bandwidth / vp_ptr->avail_bandwidth);
		}
	else
		{
		cost = vp_ptr->cost;
		}
	
	FRET (cost);
	}

static Compcode
ams_atm_dr_interface_type_find (Objid neighbor_node_id)
	{
    List*           		proc_record_handle_list_ptr = OPC_NIL;
    int             		record_handle_list_size = OPC_INT_UNDEF;
	
	FIN (ams_atm_dr_interface_type_find (nbr_node_id));
	
	/* Obtain the process record handle of the ATM Layer process that resides 	*/
	/* in the neighbor node in the desired interface							*/
    proc_record_handle_list_ptr = op_prg_list_create ();
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      neighbor_node_id,
        "protocol",         OMSC_PR_STRING,     "atm_dr",
        OPC_NIL);
 
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
	if (record_handle_list_size == 0)
		{
		/* Neighbor node is a UNI node */
		FRET (OPC_COMPCODE_FAILURE);
		}
    else
        {
		/* Deallocate the contents of the list */
		while (op_prg_list_size (proc_record_handle_list_ptr))
		   op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	
		/* Deallocate the memory allocated to the list */
		op_prg_mem_free (proc_record_handle_list_ptr);
		
		/* Neighbor node is a NNI node */
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}
	

static void
ams_atm_dr_costs_learn ()
	{
	int				port_value;
	AtmT_Dr_Intf*	intf_ptr;
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	double			lowest_cost, cost;
	int				class_type;
	int				vp_index;

	/** This procedure recomputes the cheapest cost for each**/
	/** class of service for each port.						**/
	FIN (ams_atm_dr_costs_learn ());
	
	/* Loop through each interface/port and update its cost */
	/* for each class of service. 							*/
	/* Presently there is no support for specifying classes	*/
	/* on the VP. This array is preserved for future 		*/
	/* enhancements. The cost value is only used from the 	*/
	/* first array element using the constant				*/
	/* AMSC_ROUTE_COST_ARRAY_INDEX i.e all the ATM models	*/
	/* access only the first array element and do not use 	*/
	/* the remaining elements of the array even though 		*/
	/* they are initialized using the class type			*/
	for (port_value = 0; port_value < num_interfaces; port_value++)
		{
		/* It is not required to learn the costs of UNI interface */
		if (conn_handle_pptr [port_value] == OPC_NIL)
			continue;
		
		/* Obtain the port's interface structure. */
		intf_ptr = &interface_table [port_value];
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];

		/* Loop through the service classes and find the lowest	*/
		/* cost for a matching VP.								*/
		for (class_type = 0; class_type < AMSC_QOS_CLASS_COUNT; class_type++)
			{
			/* Set the cost to INFINITY first. */
			lowest_cost = OPC_DBL_INFINITY;

			/* Ports facing statically failed links have infinite cost. */
			if (OPC_BOOLINT_ENABLED == pdesc_ptr->initial_link_condition)
				{
				/* Loop through the VPs. */
				for (vp_index = 0; vp_index < pdesc_ptr->vp_data.vp_count; vp_index++)
					{
					/* Do not use the signalling VP. */
					/* VJ - Now it is the SIGVP VPI that has the maximum available BW */ 
					/* if (vp_index == AMSC_ATM_SIGVP_VPI)							  */
					/*		continue;												  */

					/* Obtain the index-th VP. */
					vp_ptr = &pdesc_ptr->vp_data.vp_array [vp_index];

					/* Determine if the VP has a matching QoS class. */
					if (vp_ptr->qos_desc.the_class == class_type)
						{
						/* The VP has a matching QoS class.  Obtain */
						/* its cost.								*/
						cost = ams_atm_dr_vp_cost (pdesc_ptr, vp_ptr);

						/* Keep the lowest cost. */
						if (lowest_cost > cost)
							lowest_cost = cost;
						}
					}
				}

			/* Set the cost in the cost array. */
			intf_ptr->cost_array [class_type] = lowest_cost;
			}
		} 

	/* Print info, if required. */
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_major (pid_string, "Computed interface costs:", OPC_NIL);
		ams_atm_dr_interfaces_print ();
		}

	FOUT;
	}


static void
ams_atm_dr_pk_send (Packet * pk_ptr, int port)
	{
	AtmT_Connection_Handle	atm_connection_handle = AMSC_CONN_HANDLE_NIL;
	
	/** Send pk_ptr within a ATM cell out the port specified. **/
	FIN (ams_atm_dr_pk_send (pk_ptr, port));

	/* This function earlier used to create an ATM cell, set its	*/
	/* header fields and send it to the lower layer. Now it will	*/
	/* find the connection handle for that specified port and 		*/
	/* send the packet using the data_send api call.				*/
	atm_connection_handle = (AtmT_Connection_Handle) conn_handle_pptr [port];	
	ams_atm_conn_data_send (atm_connection_handle, pk_ptr);

	FOUT;
	}	

static Boolean
ams_atm_dr_class_cost_update (AtmT_Dr_Route * route_ptr, int class_type, int port, double cost)
	{
	Boolean				send_route_adv = OPC_FALSE;

	double				orig_best_cost = OPC_DBL_INFINITY;
	double				current_best_cost;
	double				orig_best_set_time = -OPC_DBL_INFINITY;
	double				new_best_set_time = -OPC_DBL_INFINITY;

	double				orig_second_best_cost = OPC_DBL_INFINITY;
	double				current_second_best_cost;
	double				orig_second_best_set_time = -OPC_DBL_INFINITY;
	double				new_second_best_set_time = -OPC_DBL_INFINITY;

	double				class_cost, new_cost;
	List*				cost_list_ptr;
	int					list_index, list_size;
	AtmT_Dr_Cost_Desc*	cost_desc_ptr = OPC_NIL;
	AtmT_Dr_Cost_Desc*	tmp_cost_desc_ptr;
	Boolean				entry_inserted;

	/** This procedure updates the cost for the specified port and class	**/
	/** of service.  Notify the caller with a return value of OPC_TRUE that	**/
	/** route advertisement should be sent, if one or more is true:			**/
	/** 1. The best cost for that class of service has changed.				**/
	/** 2. The best cost is the same value, but it has been some time since	**/
	/**    the cost has been sent.											**/
	/** 3. The second best cost for that class of service has changed.		**/
	/** 4. The second best cost is the same value, but it has been some 	**/
	/**	   time since the cost has been sent.								**/
	/** Note: when a route advertisement is sent, for the port with the		**/
	/** best cost, the second best cost will be sent.						**/
	FIN (ams_atm_dr_class_cost_update (<args>));

	/* Cache the class port cost list pointer and size. */
	cost_list_ptr = &route_ptr->cost_list_array [class_type];
	list_size = op_prg_list_size (cost_list_ptr);

	/* Find the best cost value. */
	if (list_size > 0)
		{
		/* Obtain the best cost from the first element. */
		cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (cost_list_ptr, 0);
		if (cost_desc_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to get first best cost description from list.", OPC_NIL, OPC_NIL);

		/* Store the best cost value. */
		orig_best_cost = cost_desc_ptr->cost;

		/* Store the original set time. */
		orig_best_set_time = cost_desc_ptr->set_time;
		}

	/* Find the second best cost value. */
	if (list_size > 1)
		{
		/* Obtain the best cost from the first element. */
		cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (cost_list_ptr, 1);
		if (cost_desc_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to get second best cost description from list.", OPC_NIL, OPC_NIL);

		/* Store the second best cost value. */
		orig_second_best_cost = cost_desc_ptr->cost;

		/* Store the original set time. */
		orig_second_best_set_time = cost_desc_ptr->set_time;
		}

	/* Find and remove the entry for the port if it exists. */
	for (list_index = 0; list_index < list_size; list_index++)
		{
		/* Obtain the index-th entry. */
		cost_desc_ptr = (AtmT_Dr_Cost_Desc*)
			op_prg_list_access (cost_list_ptr, list_index);

		/* Determine if the class cost is for the same port. */
		if (cost_desc_ptr != OPC_NIL && cost_desc_ptr->port == port)
			{
			/* They are for the same port. Remove the entry	*/
			/* and break out of the loop.					*/
			op_prg_list_remove (cost_list_ptr, list_index);
			list_size--;
			break;
			}
		else cost_desc_ptr = OPC_NIL;
		}

	/* Compute the cost. Obtain the interface's cost for the	*/
	/* class of service. 										*/
	class_cost = interface_table [port].cost_array [class_type];
	if ((class_cost == OPC_DBL_INFINITY) || (cost == OPC_DBL_INFINITY))
		new_cost = OPC_DBL_INFINITY;
	else new_cost = class_cost + cost;

	/* If the new cost is infinite, then just deallocate 	*/
	/* the entry if it exists.								*/
	if (new_cost == OPC_DBL_INFINITY)
		{
		if (cost_desc_ptr != OPC_NIL)
			ams_mem_free (cost_desc_ptr);
		}
	else
		{
		/* Create a new cost desc if required. */
		if (cost_desc_ptr == OPC_NIL)
			{
			/* Allocate and intialize a new cost desc. */
			cost_desc_ptr = (AtmT_Dr_Cost_Desc *)ams_mem_alloc (sizeof (AtmT_Dr_Cost_Desc));
			cost_desc_ptr->port = port;
			}

		/* Set the new cost. */
		cost_desc_ptr->cost = new_cost;

		/* Set the insert time. */
		cost_desc_ptr->set_time = op_sim_time ();

		/* Enter the new value into	the list. */	
		entry_inserted = OPC_FALSE;
		for (list_index = 0; list_index < list_size; list_index++)
			{
			/* Obtain the index-th entry. */
			tmp_cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (cost_list_ptr, list_index);

			/* Determine if the new cost desc goes before current one. */ 
			if (tmp_cost_desc_ptr != OPC_NIL && tmp_cost_desc_ptr->cost > new_cost)
				{
				/* The new one goes before the current one. */
				op_prg_list_insert (cost_list_ptr, cost_desc_ptr, list_index);
				list_size++;
				entry_inserted = OPC_TRUE;

				/* Set the set_time variable, if appropriate. */
				if (list_index == 0)
					new_best_set_time = cost_desc_ptr->set_time;
				else if (list_index == 1)
					new_second_best_set_time = cost_desc_ptr->set_time;

				break;
				}
			}

		/* If the entry was not inserted, put it at the tail of the list. */
		if (entry_inserted == OPC_FALSE)
			{
			op_prg_list_insert (cost_list_ptr, cost_desc_ptr, OPC_LISTPOS_TAIL);
			list_size++;

			/* Set the set_time variable, if appropriate. */
			if (list_size == 1)
				new_best_set_time = cost_desc_ptr->set_time;
			else if (list_size == 2)
				new_second_best_set_time = cost_desc_ptr->set_time;

			}
		}

	/* Find the best cost value. */
	if (list_size > 0)
		{
		/* Obtain the best cost from the first element. */
		tmp_cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (cost_list_ptr, 0);
		if (tmp_cost_desc_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to get best cost from first element in list.",
				OPC_NIL, OPC_NIL);
				
		/* Store the current best cost. */
		current_best_cost = tmp_cost_desc_ptr->cost; 
		}
	else
		{
		/* There is no element, so set the cost to INFINITY. */
		current_best_cost = OPC_DBL_INFINITY;
		}

	/* Find the second best cost value. */
	if (list_size > 1)
		{
		/* Obtain the best cost from the second element. */
		tmp_cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (cost_list_ptr, 1);
		if (tmp_cost_desc_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to get best cost from second element in list.",
				OPC_NIL, OPC_NIL);
		
		/* Store the current second best cost. */
		current_second_best_cost = tmp_cost_desc_ptr->cost; 
		}
	else
		{
		/* There is no element, so set the cost to INFINITY. */
		current_second_best_cost = OPC_DBL_INFINITY;
		}

	/* Compare the original and current best costs. */
	if (current_best_cost != orig_best_cost)
		{
		send_route_adv = OPC_TRUE;
		}

	/* Compare the original and new set times. 	*/
	/* If they are more than half of one update	*/
	/* interval, then indicate that a route		*/
	/* advertisement should be sent.			*/
	else if (new_best_set_time - orig_best_set_time > (0.5 * regular_route_update))
		{
		send_route_adv = OPC_TRUE;
		}

	/* Compare the original and current second best costs. */
	else if (current_second_best_cost != orig_second_best_cost)
		{
		send_route_adv = OPC_TRUE;
		}

	/* Compare the original and new set times. 	*/
	/* If they are more than half of one update	*/
	/* interval, then indicate that a route		*/
	/* advertisement should be sent.			*/
	else if (new_second_best_set_time - orig_second_best_set_time > (0.5 * regular_route_update))
		{
		send_route_adv = OPC_TRUE;
		}

	FRET (send_route_adv);
	}


static void
ams_atm_dr_route_advertise (AtmT_Dr_Route * route_ptr, int excluded_port)
	{
	int					class_type;
	double				cost;
	char				cost_field_name [32];
	AtmT_Dr_Cost_Desc*	cost_desc_ptr;
	Packet*				pk_ptr;
	Packet*				tmp_pk_ptr;
	List*				cost_list_ptr;
	int					list_size;
	int					port_index;
	int					port_count;

	/** This procedure builds and sends a Route Advertisement 	**/
	/** Packet describing the route information. 				**/
	FIN (ams_atm_dr_route_advertise (route_ptr, excluded_port));

	/* Print information, if requested. */
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Due to changes in routing table, broadcasting a new route",
			"advertisement to all neighbors, except the one that forced the changes.", "", OPC_NIL);
		}

	/* Create the rte ad packet. */
	pk_ptr = op_pk_create_fmt ("ams_atm_dr");
	if (pk_ptr == OPC_NIL ||
		op_pk_nfd_set (pk_ptr, "pk_type", 	AMSC_ATM_DR_PK_TYPE_RTE_AD) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pk_ptr, "src_addr", 	loc_node_addr) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pk_ptr, "dest_addr", route_ptr->dest_node_addr) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_dr_error ("Unable to create or initialize route advertisement packet.",
			OPC_NIL, OPC_NIL);
		}

	/* Loop through the ports and send a route advertisement. 	*/
	port_count = atm_state_ptr->port_data.port_count;
	for (port_index = 0; port_index < port_count; port_index++)
		{
		/* Skip the specified excluded_port or if it is on a 	*/
		/* UNI interface.										*/
		if ((port_index == excluded_port) || (conn_handle_pptr [port_index] == OPC_NIL))
			continue;

		/* Loop through the classes and set the costs. */
		for (class_type = 0; class_type < AMSC_QOS_CLASS_COUNT; class_type++)
			{
			/* Construct the field name. */
			sprintf (cost_field_name, "cost_class_%d", class_type);
	
			/* Determine the cost.  There are several rules that specify	*/
			/* the cost to send on port:									*/
			/* 1. If there are no entries, then the cost is infinite. 		*/
			/* 2. If the port is not the one with the best cost, then the	*/
			/*    cost is the best one.										*/
			/* 3. If the port is the one with the best cost and there is	*/
			/*    another entry, then the cost is the second best one.		*/
			/* 4. If the port is the one with the best cost and there is	*/
			/*    no other entry, then the cost is infinite.				*/
			cost_list_ptr = &route_ptr->cost_list_array [class_type];
			list_size = op_prg_list_size (cost_list_ptr);
			if (list_size == 0)
				{
				/* The cost is infinite. (Rule 1 above). */
				cost = OPC_DBL_INFINITY;
				}
			else
				{
				/* Determine if the port is the one with the best cost. */
				cost_desc_ptr = (AtmT_Dr_Cost_Desc*) 
					op_prg_list_access (cost_list_ptr, 0);
				if (cost_desc_ptr == OPC_NIL)
					ams_atm_dr_error ("Unable to get best cost from list.", OPC_NIL, OPC_NIL);

				if (cost_desc_ptr->port != port_index)
					{
					/* Use the best cost. (Rule 2 above). */
					cost = cost_desc_ptr->cost;
					}

				else if (list_size > 1)
					{
					/* Use the second best cost. (Rule 3 above). */
					cost_desc_ptr = (AtmT_Dr_Cost_Desc*) 
						op_prg_list_access (cost_list_ptr, 1);
					if (cost_desc_ptr == OPC_NIL)
						ams_atm_dr_error ("Unable to get second best cost from list.",
							OPC_NIL, OPC_NIL);

					cost = cost_desc_ptr->cost;
					}

				else
					{
					/* The cost is infinite. (Rule 4 above). */
					cost = OPC_DBL_INFINITY;
					}
				}

			/* Set the cost. */
			if (op_pk_nfd_set (pk_ptr, cost_field_name, cost) == OPC_COMPCODE_FAILURE)
				ams_atm_dr_error ("Unable to set cost in route advertisement packet.",
					OPC_NIL, OPC_NIL);
			}

		/* Send a copy of the template packet out the port. */
		tmp_pk_ptr = op_pk_copy (pk_ptr);
		if (tmp_pk_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to copy route advertisement packet.", OPC_NIL, OPC_NIL);

		ams_atm_dr_pk_send (tmp_pk_ptr, port_index);
		}

	/* Destroy the original template packet. */
	op_pk_destroy (pk_ptr);

	FOUT;
	}


static void
ams_atm_dr_route_inc (AtmT_Dr_Node_Addr dest_node_addr, Packet * rte_ad_pk_ptr, int port)
	{
	AtmT_Dr_Route*		route_ptr;
	AtmT_Addr_Info*		atm_address_information_ptr;
	int					class_type;
	Boolean				send_rte_ad = OPC_FALSE;
	double				cost;
	char				cost_field_name [32];
	char				msg_str [128];

	/** Consider the specified route for inclusion in the routing table.			**/
	/** If the route best cost is changed, broadcast a Route Advertisement Packet.	**/
	FIN (ams_atm_dr_route_inc (dest_node_addr, rte_ad_pk_ptr, port));

	if (LTRACE_ACTIVE)
		{
		sprintf (msg_str, "Considering route: node (%d) -> node (%d) via port (%d)",
			loc_node_addr, dest_node_addr, port);
		op_prg_odb_print_minor (msg_str, OPC_NIL);
		}
			
	route_ptr = ams_atm_dr_route_list_query (dest_node_addr);

	if (route_ptr == OPC_NIL)
		{
		/* No other route to the destination is known; add the route to the routing table. */
		route_ptr = (AtmT_Dr_Route *) ams_mem_alloc (sizeof (AtmT_Dr_Route));
		route_ptr->dest_node_addr = dest_node_addr;

		/* Initialize the routes lists. */
		for (class_type = 0; class_type < AMSC_QOS_CLASS_COUNT; class_type++)
			op_prg_list_init (&route_ptr->cost_list_array [class_type]);

		/* Insert the route into the route list. */
		op_prg_list_insert (route_list, route_ptr, OPC_LISTPOS_TAIL);

		/* Also insert the destination address into the destination address list. */
		atm_address_information_ptr = (AtmT_Addr_Info*) ams_mem_alloc (sizeof (AtmT_Addr_Info));
		atm_address_information_ptr->destination = dest_node_addr;
		op_prg_list_insert (destination_address_list, atm_address_information_ptr, OPC_LISTPOS_TAIL);

		if (LTRACE_ACTIVE)
			op_prg_odb_print_minor ("\tRoute accepted - no other route known.", OPC_NIL);
		}

	/* For each class of service, obtain the cost to the destination and update the	*/
	/* entry for the class of service.  If the lowest cost changed, then a route	*/
	/* advertisement must be broadcasted to the other neighbor nodes, so that they	*/
	/* can update their tables.														*/

	/* Loop through the classes and update the costs. */
	for (class_type = 0; class_type < AMSC_QOS_CLASS_COUNT; class_type++)
		{
		/* Construct the field name. */
		sprintf (cost_field_name, "cost_class_%d", class_type);

		/* Obtain the cost. */
		if (op_pk_nfd_get (rte_ad_pk_ptr, cost_field_name, &cost) == OPC_COMPCODE_FAILURE)
			ams_atm_dr_error ("Unable to get cost from route advertisement packet.",
				OPC_NIL, OPC_NIL);

		/* Update the cost and determine if a route ad packet is to be sent. */
		if (ams_atm_dr_class_cost_update (route_ptr, class_type, port, cost) == OPC_TRUE)
			send_rte_ad = OPC_TRUE;
		}

	/* If the route's best cost for any class of service has changed, then	*/
	/* broadcast the new route class costs.									*/
	if (send_rte_ad == OPC_TRUE)
		{
		/* Send the route advertisement. */
		ams_atm_dr_route_advertise (route_ptr, port);
		}

	FOUT;
	}

static void
ams_atm_dr_next_node_order_find (AtmT_Dr_Node_Addr src_node_addr, int src_node_type, int port)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	char 				disp_string[128];

	FIN (ams_atm_dr_next_node_order_find (src_node_addr, src_node_type, port))

	pdesc_ptr = &atm_state_ptr->port_data.port_array[port];

	/* Compare the node types first. Network  */
	/* node get a higher precedence than User */
	/* nodes.Network nodes are ones which can */
	/* spawn 'call_net' and 'call_src' and    */
	/* 'call_dst precesses, while User nodes  */ 
	/* spawn only call_src and call_dst 	  */
	/* processes. If they are of the same type*/
	/* the one with higher ATM address takes  */
	/* precedence.							  */

	/* We initialize this only once for '1'   */
	/* as the first update will contain the   */
	/* neighbors only.						  */
	if (pdesc_ptr->next_node_order == AMSC_ATM_NEXT_NODE_ORDER_UNSET)
		{
		
		if (LTRACE_ACTIVE)
		{
			sprintf (disp_string, "received arp data from %d of type %d through port %d",
					src_node_addr, src_node_type, port );
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL, OPC_NIL);
		}

		if (src_node_type > node_type)
			{
			pdesc_ptr->next_node_order = AMSC_ATM_NEXT_NODE_ORDER_HIGHER;
			}
		else if (src_node_type < node_type)
			{
			pdesc_ptr->next_node_order = AMSC_ATM_NEXT_NODE_ORDER_LOWER;
			}
		else if (src_node_addr > loc_node_addr)
			{
			pdesc_ptr->next_node_order = AMSC_ATM_NEXT_NODE_ORDER_HIGHER;
			}
		else
			{
			pdesc_ptr->next_node_order = AMSC_ATM_NEXT_NODE_ORDER_LOWER;
			}
		}
	
	FOUT;
	}

static AtmT_Dr_Route*
ams_atm_dr_route_list_query (AtmT_Dr_Node_Addr dest_node_addr)
	{
	PrgT_List_Cell	* cell_ptr;

	FIN (ams_atm_dr_route_list_query (dest_node_addr));

	for (cell_ptr = prg_list_head_cell_get (route_list);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		AtmT_Dr_Route * route_ptr = (AtmT_Dr_Route *) prg_list_cell_data_get (cell_ptr);
		if (route_ptr && route_ptr->dest_node_addr == dest_node_addr)
			{
			FRET (route_ptr);
			}
		}

	FRET (OPC_NIL);
	}


static void	
ams_atm_dr_routes_scrub (double scrub_time)
	{
	int					route_index, class_type, cost_index; 
	int					num_routes, num_port_costs;
	AtmT_Dr_Route*		route_ptr;
	AtmT_Dr_Cost_Desc*	cost_desc_ptr;
	List*				class_list_ptr;		
	double				remove_time;
	char				msg_str [128];
	Boolean				send_rte_ad;

	/** This procedure removes any route entries that have 	**/
	/** not been updated in the last 'scrub_time' seconds.	**/
	FIN (ams_atm_dr_routes_scrub (scrub_time));
	
	/* Display information, if requested. */
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_major (pid_string, 
			"Removing routes that have not been updated recently enough.", OPC_NIL);
		}

	/* Compute the set time before which an entry will be removed. */
	remove_time = op_sim_time () - scrub_time;

	/* Loop through the route data structures. */
	num_routes = op_prg_list_size (route_list);
	for (route_index = 0; route_index < num_routes; route_index++)
		{
		/* Obtain the i-th route. */
		route_ptr = (AtmT_Dr_Route *) op_prg_list_access (route_list, route_index);
		if (route_ptr == OPC_NIL)
			ams_atm_dr_error ("Unable to get route from list.", OPC_NIL, OPC_NIL);

		/* Loop through the classes of service. */
		send_rte_ad = OPC_FALSE;
		for (class_type = 0; class_type < AMSC_QOS_CLASS_COUNT; class_type++)
			{
			class_list_ptr = &route_ptr->cost_list_array [class_type];
			num_port_costs = op_prg_list_size (class_list_ptr);
			for (cost_index = 0; cost_index < num_port_costs; cost_index++)
				{
				cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (class_list_ptr, cost_index);
				if (cost_desc_ptr != OPC_NIL && cost_desc_ptr->set_time < remove_time)
					{
					/* Display information if requested. */
					if (LTRACE_ACTIVE)
						{
						sprintf (msg_str, "Removed route to node (%d) over port (%d).",
							route_ptr->dest_node_addr, cost_desc_ptr->port);
						op_prg_odb_print_minor (msg_str, OPC_NIL);
						}

					/* Send a route advertisement if the entry	*/
					/* is the current best.						*/
					if (cost_index == 0)
						send_rte_ad = OPC_TRUE;

					/* Remove this entry. */
					op_prg_list_remove (class_list_ptr, cost_index);
					ams_mem_free (cost_desc_ptr);
					cost_index--;
					num_port_costs--;
					}
				}
			}
		
		/* If one of the best costs changed, broadcast a route advertisement. */
		if (send_rte_ad == OPC_TRUE)
			ams_atm_dr_route_advertise (route_ptr, -1);
		}

	FOUT;
	}


static void
ams_atm_dr_bcast_arps ()
	{
	int							port_value;
	Packet*						pkptr;
	AtmT_Port_Desc*				pdesc_ptr;

	FIN (ams_atm_dr_bcast_arps ());

	for (port_value = 0; port_value < num_interfaces; port_value++)
		{
		/* Do not send any packets on the UNI interfaces */
		if (conn_handle_pptr [port_value] == OPC_NIL)
			continue;
		
		/* See if the port has actually failed before sending out updates. */
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
		if (pdesc_ptr->logical_port)
			{
			if (pdesc_ptr->ima_desc_ptr->current_total_bandwidth == 0.0)
				{
				/* Completely failed port. */
				continue;
				}
			}

		/* Form an address resolution packet. */
		pkptr = op_pk_create_fmt ("ams_atm_dr");
		if (pkptr == OPC_NIL ||
			op_pk_nfd_set (pkptr, "pk_type", AMSC_ATM_DR_PK_TYPE_ARP) == OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (pkptr, "src_node_type", node_type)== OPC_COMPCODE_FAILURE		  ||
			op_pk_nfd_set (pkptr, "src_addr", loc_node_addr) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_dr_error ("Unable to create or initialize address resolution packet.",
				OPC_NIL, OPC_NIL);
			}

		/* Send the routing data through the ATM Connecction		*/
		ams_atm_conn_data_send (conn_handle_pptr [port_value], pkptr);
		}

	FOUT;
	}


static void
ams_atm_dr_interfaces_print ()
	{
	AtmT_Dr_Intf*		intf_ptr;
	int					i, class_index;
	char				msg_str [128];
	char				class_str [32];

	/** This procedure prints the interfaces' info. **/
	FIN (ams_atm_dr_interfaces_print ());

	for (i = 0; i < num_interfaces; i++)
		{
		intf_ptr = &interface_table [i];
	
		sprintf (msg_str, "Interface (%d): link through port (%d)", 
			i, intf_ptr->port);
		op_prg_odb_print_minor (msg_str, OPC_NIL);

		for (class_index = 0; class_index <= AMSC_ROUTE_COST_ARRAY_INDEX; class_index++)
			{
			strcpy (class_str, "Computed link cost");
			sprintf (msg_str, "    %s cost = %g", class_str, 
				intf_ptr->cost_array [class_index]);
			op_prg_odb_print_minor (msg_str, OPC_NIL);
			}

		printf ("\n");
		}

	FOUT;
	}

// Debugging aid
void
ams_atm_dr_info_print (void);

void
ams_atm_dr_info_print ()
	{
	char				msg_str [128];
	int					i, j, k, num_routes, num_port_costs;
	AtmT_Dr_Route*		route_ptr;
	AtmT_Dr_Cost_Desc*	cost_desc_ptr;
	List*				class_list_ptr;		
	char				qos_class_str [64];

	/** This procedure prints out the route information stored by 	**/
	/** this routing process.										**/
	FIN (ams_atm_dr_info_print ());

	sprintf (msg_str, "Node (%d) status:", loc_node_addr);
	op_prg_odb_print_major (msg_str, "List of interfaces:", OPC_NIL);
	ams_atm_dr_interfaces_print ();
		
	num_routes = op_prg_list_size (route_list);
	sprintf (msg_str, "Number of routes known: %d", num_routes);
	op_prg_odb_print_minor (msg_str, OPC_NIL);
	if (num_routes != 0)
		{
		op_prg_odb_print_minor ("Contents of routing table:", OPC_NIL);
		for (i = 0; i < num_routes; i++)
			{
			route_ptr = (AtmT_Dr_Route *) op_prg_list_access (route_list, i);
			if (route_ptr == OPC_NIL)
				{
				op_prg_odb_print_minor ("*** NULL route ***", OPC_NIL);
				continue;
				}
			sprintf (msg_str, "Destination Node (%d)", route_ptr->dest_node_addr);
			op_prg_odb_print_minor (msg_str, OPC_NIL);

			for (j = 0; j < AMSC_QOS_CLASS_COUNT; j++)
				{
				/* Generate the QoS class string. */
				ams_qos_class_index_to_string_convert (j, qos_class_str);

				sprintf (msg_str, "QoS Class (%s)", qos_class_str);
				op_prg_odb_print_minor (msg_str, OPC_NIL);

				class_list_ptr = &route_ptr->cost_list_array [j];
				num_port_costs = op_prg_list_size (class_list_ptr);
				for (k = 0; k < num_port_costs; k++)
					{
					cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (class_list_ptr, k);
					if (cost_desc_ptr == OPC_NIL)
						{
						op_prg_odb_print_minor ("*** NULL cost structure ***", OPC_NIL);
						continue;
						}
					sprintf (msg_str, "    Port (%d), Cost (%g)", cost_desc_ptr->port,
						cost_desc_ptr->cost);
					op_prg_odb_print_minor (msg_str, OPC_NIL);
					}
				}
			printf ("\n");
			}
		}	

	FOUT;
	}


static void
ams_atm_dr_port_failure_handle (int port_index)
	{
	int					route_index, class_index, cost_index;
	int					num_routes, num_port_costs;
	AtmT_Dr_Route*		route_ptr;
	AtmT_Dr_Cost_Desc*	cost_desc_ptr;
	List*				class_list_ptr;		
	char				msg_str [128];
	Boolean				send_rte_ad;
	Boolean				first_entry;
	double				best_cost;

	/** This procedure notifies the neighbors of the failure. **/
	FIN (ams_atm_dr_port_failure_handle (port_index));

	/* Display information, if requested. */
	if (LTRACE_ACTIVE)
		{
		sprintf (msg_str, "Removing routes via port (%d) due to node or link failure.", port_index);
		op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
		}

	/* Loop through the route data structures. */
	num_routes = op_prg_list_size (route_list);
	for (route_index = 0; route_index < num_routes; route_index++)
		{
		/* Obtain the i-th route. */
		route_ptr = (AtmT_Dr_Route *) op_prg_list_access (route_list, route_index);
		if (route_ptr == OPC_NIL)
			continue;

		/* Loop through the classes of service. */
		send_rte_ad = OPC_FALSE;
		for (class_index = 0; class_index < AMSC_QOS_CLASS_COUNT; class_index++)
			{
			class_list_ptr = &route_ptr->cost_list_array [class_index];
			num_port_costs = op_prg_list_size (class_list_ptr);
			best_cost = OPC_DBL_INFINITY;
			first_entry = OPC_TRUE;

			for (cost_index = 0; cost_index < num_port_costs; cost_index++)
				{
				cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (class_list_ptr, cost_index);
				if (cost_desc_ptr == OPC_NIL)
					continue;

				/* If this is the first one, then note the cost. */
				if (first_entry == OPC_TRUE)
					{	
					best_cost = cost_desc_ptr->cost;
					first_entry = OPC_FALSE;
					}

				if (cost_desc_ptr->port == port_index)
					{
					/* Display information if requested. */
					if (LTRACE_ACTIVE)
						{
						sprintf (msg_str, "Removed route to node (%d) over port (%d).",
							route_ptr->dest_node_addr, cost_desc_ptr->port);
						op_prg_odb_print_minor (msg_str, OPC_NIL);
						}

					/* Remove this entry. */
					op_prg_list_remove (class_list_ptr, cost_index);
					ams_mem_free (cost_desc_ptr);
					cost_index--;
					num_port_costs--;
					}
				}

			/* If the best cost changed or there are none left, then	*/
			/* the changes must be broadcast via route advertisements.	*/
			if (best_cost != OPC_DBL_INFINITY)
				{
				/* If there no elements left, then a rte ad is required.	*/
				if (op_prg_list_size (class_list_ptr) == 0)
					send_rte_ad = OPC_TRUE;
			
				/* If the value has changed, then a rte ad is required.		*/
				else 
					{
					/* Obtain the current best.	*/
					cost_desc_ptr = (AtmT_Dr_Cost_Desc*) op_prg_list_access (class_list_ptr, 0);
					if (cost_desc_ptr != OPC_NIL && cost_desc_ptr->cost != best_cost)
						send_rte_ad = OPC_TRUE;
					}
				}
			}

		/* If the best cost changed for any class of service, a route 	*/
		/* advertisement packet must be sent.							*/
		if (send_rte_ad == OPC_TRUE)
			ams_atm_dr_route_advertise (route_ptr, port_index);
		}

	FOUT;
	}


static void
ams_atm_dr_failure_handle ()
	{
	Objid			failure_objid;
	int				port_index;
	AtmT_Port_Desc*	pdesc_ptr;
	Boolean			complete_failure;

	/** A node or link failed in the network.  Determine if it is		**/
	/** a direct neighbor.  If so, then remove the routes via that		**/
	/** port and send out route advertisements with infinite costs 		**/
	/** for those destinations that are no longer accessible via the	**/
	/** current node or new cost values if the node is still 			**/
	/** reachable, but via a higher cost route.							**/
	FIN (ams_atm_dr_failure_handle ());

	/* Obtain the failure information. */
	failure_objid = op_intrpt_source ();
	if (failure_objid == OPC_OBJID_INVALID)
		ams_atm_dr_error ("Unable to get object ID of node or link that failed.", OPC_NIL, OPC_NIL);

	/* Loop through the ports looking for a match. */
	for (port_index = 0; port_index < atm_state_ptr->port_data.port_count; port_index++)
		{
		/* Obtain the index-th port pointer. */
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_index];

		/* Check the object ID. */
		if (pdesc_ptr->node_id == failure_objid)
			{
			/* A match was found. */
			/* Remove routes via this port. */
			ams_atm_dr_port_failure_handle (port_index);
			
			/* Signals the ATM_sig process to drop all calls through the port. */
			ams_atm_failure_signal_to_sigmod (sigmod_objid, port_index, OPC_OBJID_INVALID);
			
			break;
			}
		
		if (!pdesc_ptr->logical_port)
			{
			if (pdesc_ptr->link_id [0] == failure_objid)
				{
				/* A match was found. */
				/* Remove routes via this port. */
				ams_atm_dr_port_failure_handle (port_index);
			
				/* Signals the ATM_sig process to drop all calls through the port. */
				ams_atm_failure_signal_to_sigmod (sigmod_objid, port_index, failure_objid);
				
				break;
				}
			}
		else
			{
			/* This is a logical link with multiple links associated with it. */
			if (ams_atm_ima_check_link_failure (pdesc_ptr, failure_objid, &complete_failure) == 
				OPC_COMPCODE_SUCCESS)
				{
				/* The link failure affects this port. */
				ams_atm_failure_signal_to_sigmod (sigmod_objid, port_index, failure_objid);
			
				/* But was it a complete failure? */
				if (complete_failure == OPC_TRUE)
					{
					/* Remove routes via this port. */
					ams_atm_dr_port_failure_handle (port_index);
					}
				
				break;
				}
			}
		}

	FOUT;
	}


static void
ams_atm_dr_internal_end_stn_address_reg (int nbr_faddr, int nni_node_faddr,
				int nni_port_id, 			/* port id connected to the end-station */
				Objid nni_node_objid		/* NNI node connected to end-station	*/)
	{
	PnniT_End_Stn_Info*		end_stn_info_ptr = OPC_NIL;
	
	/** This function assigns a hierarchical address to the end-station node.	**/
	/** It also registers the end-station's flat address : hierarchical address	**/
	/** in a network-wide table.												**/ 
	FIN (ams_atm_dr_internal_end_stn_address_reg (nbr_faddr, nni_node_faddr, nni_port_id, nni_node_objid));

	/* Allocate memory to store information about the end station	*/
	end_stn_info_ptr = (PnniT_End_Stn_Info*) op_prg_mem_alloc (sizeof (PnniT_End_Stn_Info));
	
	/* Set the port number	*/
	end_stn_info_ptr->port_id = nni_port_id;
	
	/* Set the End Station Node ID. Replace the ATM address part of 	*/
	/* this Node Id with end-station's ATM address. This will be the 	*/
	/* new hierarchical address for the end station.					*/
	end_stn_info_ptr->end_stn_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
	/* op_prg_mem_copy (atm_node_id_ptr_array [0], end_stn_info_ptr->end_stn_node_id, sizeof (AtmT_Node_Id)); */
	end_stn_info_ptr->end_stn_node_id->atm_address = nbr_faddr;
	
	/* Set the end station ATM state	*/
	/* end_stn_info_ptr->end_stn_atm_state_ptr = nbr_atm_state_ptr; */
	
	/* Set the ATM address of the end station	*/
	end_stn_info_ptr->end_stn_atm_addr = nbr_faddr;
	
	/* Set the link Status	*/
	end_stn_info_ptr->status = PnniC_Reachable;
	
	/* Set the link type	*/
	end_stn_info_ptr->type = PnniC_Interior_Stn;
	
	/* Set the objid of the NNI node */
    end_stn_info_ptr->ntwk_node_objid = nni_node_objid;
        
    /* Set the ATM address of the NNI node */
    end_stn_info_ptr->ntwk_node_atm_addr = nni_node_faddr;
	
	/* Set the Outgoing RAIG	*/
	end_stn_info_ptr->outgoing_raig_lptr = pnni_support_raig_list_build (atm_state_ptr, nni_port_id);
	
	/* Set the Incoming RAIG	*/
	/* end_stn_info_ptr->incoming_raig_lptr = pnni_support_raig_list_build (nbr_atm_state_ptr, end_stn_port_num); */
	
	/* Insert the end station in a global list of all end stations in the network	*/ 
	op_prg_list_insert (gbl_end_station_address_map_list_ptr, end_stn_info_ptr, OPC_LISTPOS_TAIL);	

	FOUT;
	}


static void
ams_atm_dr_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_dr_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM route table management process (ams_atm_dr):",
		msg0, msg1, msg2);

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
	void ams_atm_dr_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_dr_v3_init (int * init_block_ptr);
	void _op_ams_atm_dr_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_dr_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_dr_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_dr_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_dr_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_dr_v3 ());

		{
		/* Temporary Variables */
		int							i;
		double						dr_start_time = OPC_DBL_UNDEF;
		int							inv_type, intrpt_type;
		Packet*						pk_ptr;
		int							pk_type;
		AtmT_Dr_Node_Addr			dest_node_addr;
		AtmT_Dr_Node_Addr			src_node_addr;
		int							src_node_type = -1;
		AtmT_Port_Desc*				pdesc_ptr;
		AtmT_Dr_Route*				route_ptr;
		AtmT_Dr_Intf*				intf_ptr;
		int							port;
		char						msg_str [128];
		Boolean						active_failure_detection;
		Evhandle					evh;
		double						next_rte_update_time;
		
		/* ICI and connection handles	*/
		Ici*						intrpt_iciptr = OPC_NIL;
		AtmT_Connection_Handle		connection_handle = AMSC_CONN_HANDLE_NIL;
		
		/* Variables used for setting node precedences */
		AtmT_ATM_State*				nbr_atm_state_ptr = OPC_NIL;
		int							nbr_port_id;
		AtmT_Port_Desc*				nbr_port_desc_ptr = OPC_NIL;
		
		/* Variables to read the attributes	*/
		Objid						atm_rte_params;
		Objid						atm_rte_child_parms;
		Objid						dv_rte_params;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_dr_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "WAIT", state0_enter_exec, "ams_atm_dr_v3 [WAIT enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_atm_dr_v3")


			/** state (WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "WAIT", "ams_atm_dr_v3 [WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [WAIT exit execs]", state0_exit_exec)
				{
				/* Obtain invocation arguments. */
				intrpt_type = op_intrpt_type ();
				switch (intrpt_type)
					{
					case OPC_INTRPT_SELF:
						{
						/* Self interrupt indicates UPDATE. */
						inv_type = AMSC_ATM_DR_INV_UPDATE;
				
						next_rte_update_time = op_sim_time () + regular_route_update;
				
						/* Schedule next routing update interrupt, only if next routing update */
						/* lies within the routing stop time when efficiency is enabled 	   */
						if ((next_rte_update_time < rte_stop_time) || (rte_sim_efficiency_enabled == OPC_BOOLINT_DISABLED))
							{
							/* Schedule the next routing update. */
							evh = op_intrpt_schedule_self (next_rte_update_time, AMSC_ATM_DR_INV_UPDATE);
							if (op_ev_valid (evh) == OPC_FALSE)
								ams_atm_dr_error ("Unable to schedule self interrupt for next routing update.",
									OPC_NIL, OPC_NIL);
							}
				
				
						break;
						}
				
					case OPC_INTRPT_FAIL:
					case OPC_INTRPT_RECOVER:
						{
						/* Failure or recovery interrupt indicates no invocation operation. */
						inv_type = AMSC_ATM_DR_INV_OTHER;
						break;
						}
				
					/* vjeya: 11/29/99 Adding case intrpt stream.Now the routing 	*/
					/* package will directly receive the stream interrupt. There	*/
					/* is no parent child process relationship.						*/
					case OPC_INTRPT_STRM:
						{
						/* Set the type of invocation from the argument memory. */
						/* If a packet has arrived, set up its type and stream. */
						inv_type = AMSC_ATM_DR_INV_PACKET;
						
						/* Extract the packet's type. */
						pk_ptr = op_pk_get (op_intrpt_strm ());
						if (op_pk_nfd_get (pk_ptr, "pk_type", &pk_type) == OPC_COMPCODE_FAILURE)
							{
							ams_atm_dr_error ("Unable to get type from packet.", OPC_NIL, OPC_NIL);
							}
						
						/* Obtain the connection handle that accompanied packet	*/
						intrpt_iciptr = op_intrpt_ici ();
						op_ici_attr_get (intrpt_iciptr, "atm conn handle", &connection_handle);
				
						/* The communication port number is available in the	*/
						/* connection handle as a connection parameter.			*/
						ams_atm_conn_param_get (connection_handle, AMSC_CONN_PARAM_PORT_VALUE, &port);	
				
						break;
						}
						
					default:
						{
						/* Just ignore other types of interrupts */
						inv_type = AMSC_ATM_DR_INV_OTHER;
						break;
						}
						
					}	
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [WAIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (RTE_AD)
			FSM_TEST_COND (ARP)
			FSM_TEST_COND (UPDATE)
			FSM_TEST_COND (FAILURE)
			FSM_TEST_COND (RECOVERY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("WAIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "RTE_AD", "", "WAIT", "ADVERT", "tr_3", "ams_atm_dr_v3 [WAIT -> ADVERT : RTE_AD / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "ARP", "", "WAIT", "ARP", "tr_4", "ams_atm_dr_v3 [WAIT -> ARP : ARP / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "UPDATE", "", "WAIT", "UPDATE", "tr_55", "ams_atm_dr_v3 [WAIT -> UPDATE : UPDATE / ]")
				FSM_CASE_TRANSIT (3, 5, state5_enter_exec, ;, "FAILURE", "", "WAIT", "FAILURE", "tr_58", "ams_atm_dr_v3 [WAIT -> FAILURE : FAILURE / ]")
				FSM_CASE_TRANSIT (4, 6, state6_enter_exec, ;, "RECOVERY", "", "WAIT", "RECOVERY", "tr_60", "ams_atm_dr_v3 [WAIT -> RECOVERY : RECOVERY / ]")
				FSM_CASE_TRANSIT (5, 0, state0_enter_exec, ;, "default", "", "WAIT", "WAIT", "tr_84", "ams_atm_dr_v3 [WAIT -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ADVERT) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "ADVERT", state1_enter_exec, "ams_atm_dr_v3 [ADVERT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [ADVERT enter execs]", state1_enter_exec)
				{
				/* Process the received Route Advertisement Packet. */
				if (op_pk_nfd_get (pk_ptr, "src_addr", 	&src_node_addr) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (pk_ptr, "dest_addr", &dest_node_addr) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_dr_error ("Unable to get source or destination address",
						"from route advertisement packet.", OPC_NIL);
					}
				
				if (LTRACE_ACTIVE)
					{
					sprintf (msg_str, "Node (%d) received a Route Advertisement: node (%d) -> node (%d)",
						loc_node_addr, src_node_addr, dest_node_addr);
					op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
					}
				
				if ((src_node_addr == loc_node_addr) || (dest_node_addr == loc_node_addr))
					{
					if (LTRACE_ACTIVE)
						op_prg_odb_print_minor ("Advertisement ignored: route would contain a loop", OPC_NIL);
					}
				else
					{
					route_ptr = ams_atm_dr_route_list_query (src_node_addr);
					if (route_ptr == OPC_NIL)
						{
						if (LTRACE_ACTIVE)
							{
							sprintf (msg_str, "Advertisement ignored: no route known to node (%d)", src_node_addr);
							op_prg_odb_print_minor (msg_str, OPC_NIL);
							}
						}
					else 
						{
						/* Use the route advertisement to update the routes. */
						ams_atm_dr_route_inc (dest_node_addr, pk_ptr, port);
						}
					}
				
				/* Destroy the route advertisement packet. */
				op_pk_destroy (pk_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (ADVERT) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "ADVERT", "ams_atm_dr_v3 [ADVERT exit execs]")


			/** state (ADVERT) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "ADVERT", "WAIT", "tr_8", "ams_atm_dr_v3 [ADVERT -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (ARP) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "ARP", state2_enter_exec, "ams_atm_dr_v3 [ARP enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [ARP enter execs]", state2_enter_exec)
				{
				/* Process the received Address Resolution Packet. */
				if (op_pk_nfd_get (pk_ptr, "src_addr", &src_node_addr) == OPC_COMPCODE_FAILURE)
					ams_atm_dr_error ("Unable to get source address from received address resolution packet.",
						OPC_NIL, OPC_NIL);
				
				if (op_pk_nfd_get (pk_ptr, "src_node_type", &src_node_type) == OPC_COMPCODE_FAILURE)
					ams_atm_dr_error ("Unable to get source node type from received address resolution packet.",
						OPC_NIL, OPC_NIL);
				
				if (LTRACE_ACTIVE)
					{
					sprintf (msg_str, "Node (%d) received an Address Resolution Packet from node (%d)",
						loc_node_addr, src_node_addr);
					op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
					}
				
				if (loc_node_addr == src_node_addr)
					{
					if (LTRACE_ACTIVE)
						op_prg_odb_print_minor ("Packet from self ignored", OPC_NIL);
					}
				else
					{
					/* Add the information to the routing table. */
					ams_atm_dr_route_inc (src_node_addr, pk_ptr, port);
				
					/* When the packet comes for the first time  */
					/* it means that it has come from one of its */
					/* immediate neighbors and the next node type*/
					/* needs to be set. Checking for the first 	 */
					/* arrival will be done by the procedure when*/
					/* it checks if the next node type is already*/
					/* set. If so, there willbe no update else   */
					/* the type will be entered.				 */
					ams_atm_dr_next_node_order_find(src_node_addr, src_node_type, port);
				
					}
				
				/* Destroy the ARP packet. */
				op_pk_destroy (pk_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (ARP) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "ARP", "ams_atm_dr_v3 [ARP exit execs]")


			/** state (ARP) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "ARP", "WAIT", "tr_9", "ams_atm_dr_v3 [ARP -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (UPDATE) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "UPDATE", state3_enter_exec, "ams_atm_dr_v3 [UPDATE enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [UPDATE enter execs]", state3_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Performing routing table update procedures.", OPC_NIL);
					}
				
				/* Remove any routes that have not been updated in 			*/
				/* twice the regular update period if in passive failure	*/
				/* detection mode.											*/
				if (passive_failure_detection == OPC_BOOLINT_ENABLED)
					ams_atm_dr_routes_scrub (2.0 * regular_route_update);
				
				/* Re-learn costs of all interfaces. */
				ams_atm_dr_costs_learn ();
				
				/* Send address resolution packets on all interfaces	*/
				/* to restart routing table construction process.		*/
				ams_atm_dr_bcast_arps ();
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (UPDATE) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "UPDATE", "ams_atm_dr_v3 [UPDATE exit execs]")


			/** state (UPDATE) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "UPDATE", "WAIT", "tr_56", "ams_atm_dr_v3 [UPDATE -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT 2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "INIT 2", state4_enter_exec, "ams_atm_dr_v3 [INIT 2 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [INIT 2 enter execs]", state4_enter_exec)
				{
				/* Get the ATM routing parameters attribute	*/
				op_ima_obj_attr_get (my_id, "ATM Routing Parameters", &atm_rte_params);
				atm_rte_child_parms = op_topo_child (atm_rte_params, OPC_OBJTYPE_GENERIC, 0);
				
				/* Get the Distance Vector parameters attribute	*/
				op_ima_obj_attr_get (atm_rte_child_parms, "Distance Vector Parameters", &dv_rte_params);
				dv_rte_child_params = op_topo_child (dv_rte_params, OPC_OBJTYPE_GENERIC, 0);
				
				/* Get the time for the start of routing	*/
				if (op_ima_obj_attr_get (dv_rte_child_params, "Start Time", &dr_start_time) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_dr_error ("Unable to get start time for routing process", OPC_NIL, OPC_NIL);
					}
				
				/* Schedule a self interrupt for start time	*/
				op_intrpt_schedule_self (dr_start_time, AMSC_ATM_DR_INV_START);
				
				/* Obtain reference to global variable. This*/
				/* variable is used to store a list of end  */
				/* station address list mapping.			*/
				gbl_end_station_address_map_list_ptr = pnni_rte_support_address_map_get ();
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"ams_atm_dr_v3")


			/** state (INIT 2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "INIT 2", "ams_atm_dr_v3 [INIT 2 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [INIT 2 exit execs]", state4_exit_exec)
				{
				/* Read the local node address from parent process' ATM state data structure. 	*/
				/* Obtain pointer to ATM state data structure and then obtain address value 	*/
				/* and other interface information.												*/
				atm_state_ptr = ams_atm_state_info_get (my_id);
				loc_node_addr = atm_state_ptr->atm_address;
				
				/* Generate PID string. */
				sprintf (pid_string, "ams_atm_dr PID (%d)", op_pro_id (my_prohandle));
				
				/* Obtain the regular routing update timeout value and failure detection modes. */
				if (op_ima_obj_attr_get (dv_rte_child_params, "Routing Update Interval", &regular_route_update)
						== OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (dv_rte_child_params, "Active Failure Detection Mode", &active_failure_detection)
						== OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (dv_rte_child_params, "Passive Failure Detection Mode", &passive_failure_detection)
						== OPC_COMPCODE_FAILURE)
					{
					ams_atm_dr_error ("Unable to get update timeout or failure",
						"detection flags from attributes.", OPC_NIL);
					}
				
				/* Set the active failure interrupt mode, if specified. */
				if (active_failure_detection == OPC_BOOLINT_ENABLED)
					{
					if (op_ima_obj_attr_set (my_id, "failure intrpts", OPC_INTRPT_NETWORK_WIDE) == OPC_COMPCODE_FAILURE)
						ams_atm_dr_error ("Unable to set failure intrpts attribute.", OPC_NIL, OPC_NIL);
				
					op_intrpt_type_register (OPC_INTRPT_FAIL, my_prohandle); 
					}
				
				/* This process model needs to reschedule self-interrupts to start	*/
				/* the regular update procedures.									*/
				if (op_ima_obj_attr_set (my_id, "recovery intrpts", OPC_INTRPT_LOCAL_ONLY) == OPC_COMPCODE_FAILURE)
					ams_atm_dr_error ("Unable to set recovery intrpts attribute.", OPC_NIL, OPC_NIL);
				op_intrpt_type_register (OPC_INTRPT_RECOVER, my_prohandle); 
				
				
				/* Initialize the efficiency variable to be enabled */
				rte_sim_efficiency_enabled = OPC_BOOLINT_ENABLED;
				
				rte_stop_time = ams_atm_rte_stop_time_sim_attr_get (OPC_FALSE);
				
				if (rte_stop_time == -1.0)
					{
					/* Routing efficiency is disabled	*/
					rte_sim_efficiency_enabled = OPC_BOOLINT_DISABLED;
					}
				
				/* Get the signaling module object ID	*/
				/* for this stck that the routing 		*/
				/* module is connected to.				*/
				sigmod_objid = ams_atm_sigmod_find (my_id);
				
				
				/* Schedule the first routing update. */
				evh = op_intrpt_schedule_self (op_sim_time () + regular_route_update, AMSC_ATM_DR_INV_UPDATE);
				if (op_ev_valid (evh) == OPC_FALSE)
					ams_atm_dr_error ("Unable to schedule self interrupt for first routing update.", OPC_NIL, OPC_NIL);
				
				/* Determine if debug mode is enabled. */
				debug_mode = op_sim_debug ();
				
				if (LTRACE_ACTIVE)
					{
					sprintf (msg_str, "Initializing node (%d).", loc_node_addr);
					op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
					}
				
				/* Set up routing and interface tables. Also create the ATM destination address list. */
				if (route_list == OPC_NIL)
					ams_atm_dr_error ("Unable to allocate route list.", OPC_NIL, OPC_NIL);
				
				num_interfaces = atm_state_ptr->port_data.port_count;
				if (num_interfaces > 0)
					{
					interface_table = (AtmT_Dr_Intf*) ams_mem_alloc (sizeof (AtmT_Dr_Intf) * num_interfaces);
				
					/* Initialize the array of connection handles used for transporting	*/
					/* the routing data. These connections use VPI = 0/VCI = 6.			*/
					conn_handle_pptr = (AtmT_Connection_Handle*) ams_mem_alloc (num_interfaces*sizeof (AtmT_Connection_Handle));
					}
				
				/* Initializing the node type using the value of num interfaces.   */
				/* If the number of interfaces is  greater thatn '1', then this    */
				/* can act as a NETWORK node (i.e can spawn a 'ams_atm_call_net'   */
				/* process. Otherwise it will just be a USER node which can spawn  */
				/* only either "ams_atm_call_src" or ams_atm_call_dst" process.	   */ 
				if (num_interfaces > 1)
					{
					node_type = AMSC_ATM_NODE_TYPE_NETWORK;
				    }
				else
					{
					node_type = AMSC_ATM_NODE_TYPE_USER;
					}
				
				/* Initialize the node type for the nodes connected to each of the	*/
				/* ports.															*/
				for (i = 0; i < num_interfaces; i++)
					{
					intf_ptr = &interface_table [i];
					intf_ptr->port = i;
				
					/* Initialize the order of the next node reached through this 		*/
					/* port to UNSET. This precedence order is used to control the  	*/
					/* the assignment of VPI/VCI values during call setup.				*/ 
					pdesc_ptr = &atm_state_ptr->port_data.port_array[i];
					
					if(pdesc_ptr != NULL)
						{
						pdesc_ptr->next_node_order = AMSC_ATM_NEXT_NODE_ORDER_UNSET;
						}
				
					if (LTRACE_ACTIVE)
						{
						sprintf (msg_str, "Port (%d): point-to-point link", i);
						op_prg_odb_print_minor (msg_str, OPC_NIL);
						}
				
					/* Determine if this interface is UNI or NNI. UNI nodes do not have */
					/* routing modules. It is considered SUCCESS if an interface is NNI	*/
					if (ams_atm_dr_interface_type_find (pdesc_ptr->node_id) == OPC_COMPCODE_SUCCESS)
						{
						/* Create a connection handle used for the Routing Channel			*/
						conn_handle_pptr [i] = ams_atm_conn_handle_create (nbr_data_ptr);
				
						/* Register this node as the client or service user of this			*/
						/* connection. This node will be recogonized as the data source on	*/
						/* this connection.													*/ 
						ams_atm_conn_client_register (conn_handle_pptr [i], nbr_data_ptr);
				
						/* Also create a connection handle to handle the data transfer on 	*/
						/* these ports. Routing data connection will use the well known		*/
						/* VPI = 0/ VC = 6 connection.										*/
						ams_atm_control_conn_create (conn_handle_pptr [i], AMSC_ATM_SIGVP_VPI, 
													AMSC_ATM_SIGVC_VCI_ROUTE, AMSC_AAL_5, i,
													AMSC_AAL_SSCOP_DISABLED);
						}
					else
						{		
						/* This is a UNI interface						*/
						
						/* Do not create connections on a UNI interface */
						conn_handle_pptr [i] = OPC_NIL;
						
					
						/* Create a end-station map for the UNI node 	*/
						/* This map contains the following information.	*/
						/*		1. End station ATM address				*/
						/*		2. Port number that connects to end stn	*/
						/*		3. The node ID of NNI node connected to */
						/*		   UNI node.							*/
						/* 		4. The link condition.					*/
						ams_atm_dr_internal_end_stn_address_reg (*(pdesc_ptr->nbr_atm_address_ptr), loc_node_addr,	
																	i, my_node_id);
						
						/** Set the node order precedence of this node to be 	**/
						/** in the port description DS of the end-stn node.		**/
						
						/* Obtain reference to end-station node's ATM State DS 	*/
						nbr_atm_state_ptr = pnni_rte_nbr_node_atm_state_discover (*(pdesc_ptr->nbr_atm_address_ptr), 
																					pdesc_ptr->node_id);
						
						/* Determine the port id of the end-station node that	*/
						/* is connected to NNI node 							*/
						nbr_port_id = pnni_rte_nbr_port_id_find (nbr_atm_state_ptr, pdesc_ptr->link_id [0], pdesc_ptr->node_id);
						
						/* Obtain reference to the end-station node's Port Desc DS */
						nbr_port_desc_ptr 	= &nbr_atm_state_ptr->port_data.port_array [nbr_port_id];
						
						/* The end-station node is of lower precedence.			*/
						nbr_port_desc_ptr->next_node_order 	= AMSC_ATM_NEXT_NODE_ORDER_HIGHER;
						
						/* This NNI node's precedence is higher.				*/
						pdesc_ptr->next_node_order 	= AMSC_ATM_NEXT_NODE_ORDER_LOWER;		
						}	
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (INIT 2) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "INIT 2", "UPDATE", "tr_57", "ams_atm_dr_v3 [INIT 2 -> UPDATE : default / ]")
				/*---------------------------------------------------------*/



			/** state (FAILURE) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "FAILURE", state5_enter_exec, "ams_atm_dr_v3 [FAILURE enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [FAILURE enter execs]", state5_enter_exec)
				{
				/* A node or link failed in the network.  Determine if it is	*/
				/* a direct neighbor.  If so, then remove the routes via that	*/
				/* port and send out route advertisements with infinite costs 	*/
				/* for those destinations that are no longer accessible via the	*/
				/* current node or new cost values if the node is still 		*/
				/* reachable, but via a higher cost route.						*/
				
				/* Check if the simulation efficiency mode is enabled. If so	*/
				/* write a log to indicate to disable this attribute			*/
				if (rte_stop_time != -1.0)
					{
					if (ams_atm_rte_sim_eff_log_get () == OPC_FALSE)
						{
						if (rte_stop_time < op_sim_time ())
							{
							/* A failure has occured after the routing stop time	*/
							ams_atm_sim_eff_enabled_log_write ();
							
							/* Set the flag to indicate that the log has been		*/
							/* written so that multiple instances are not written	*/
							ams_atm_rte_sim_eff_log_set (OPC_TRUE);
							}
						}
					}
				
				/* Handle the failure interrupt	*/
				ams_atm_dr_failure_handle ();
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (FAILURE) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "FAILURE", "ams_atm_dr_v3 [FAILURE exit execs]")


			/** state (FAILURE) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "FAILURE", "WAIT", "tr_59", "ams_atm_dr_v3 [FAILURE -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (RECOVERY) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "RECOVERY", state6_enter_exec, "ams_atm_dr_v3 [RECOVERY enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [RECOVERY enter execs]", state6_enter_exec)
				{
				/* On a recovery, restart the update timer and 	*/
				/* start the UPDATE procedures.					*/
				
				/* Schedule the next routing update. */
				evh = op_intrpt_schedule_self (op_sim_time () + regular_route_update, AMSC_ATM_DR_INV_UPDATE);
				if (op_ev_valid (evh) == OPC_FALSE)
					ams_atm_dr_error ("Unable to schedule self interrupt for next routing update.",
						OPC_NIL, OPC_NIL);
				
				/* The transitions will bring the process 		*/
				/* control to the UPDATE state.					*/
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (RECOVERY) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "RECOVERY", "ams_atm_dr_v3 [RECOVERY exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [RECOVERY exit execs]", state6_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (RECOVERY) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "RECOVERY", "UPDATE", "tr_61", "ams_atm_dr_v3 [RECOVERY -> UPDATE : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (7, "INIT", "ams_atm_dr_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [INIT enter execs]", state7_enter_exec)
				{
				/* Initialize module object ID state variables. */
				ams_atm_rte_mod_sv_init ();
				
				/* Obtain and send out neighbor information. */
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_ATM_RTE);
				
				/* Initialize the routing information data element	*/
				/* with the lookup procedure and the routing table	*/
				route_info_ptr = (AtmT_Dr_Route_Info*) op_prg_mem_alloc (sizeof (AtmT_Dr_Route_Info));
				route_info_ptr->rte_lookup_proc 	= ams_atm_route_lookup;
				route_info_ptr->rte_table_handle 	= route_list;
				 
				/* Register the process in the model-wide registry. */
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (my_node_id, my_id,
											my_prohandle, proc_model_name);
				
				/* Register the protocol attribute in the registry. */
				oms_pr_attr_set (own_process_record_handle, 
							"protocol",					OMSC_PR_STRING,		"atm_dr",
							"routing information",		OMSC_PR_POINTER,	&route_info_ptr, 
							"destination address list", OMSC_PR_POINTER,	destination_address_list,
							OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "INIT", "ams_atm_dr_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (8, state8_enter_exec, ;, "default", "", "INIT", "config", "tr_17", "ams_atm_dr_v3 [INIT -> config : default / ]")
				/*---------------------------------------------------------*/



			/** state (config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "config", state8_enter_exec, "ams_atm_dr_v3 [config enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [config enter execs]", state8_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"ams_atm_dr_v3")


			/** state (config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "config", "ams_atm_dr_v3 [config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [config exit execs]", state8_exit_exec)
				{
				if (NEIGHBOR_NOTIFY)
					{
					/* Trace statements. */
					if (LTRACE_ACTIVE)
						{
					   	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification. */
					ams_neighbor_interrupt_handle (nbr_data_ptr, ams_atm_rte_nbr_intrpt_proc, OPC_NIL);
					}
				else
					{
					/* This is not a neighbor notification, so store the	*/
					/* pertinent information for later handling.			*/
					ams_event_store (&stored_event_list);
				
					/* Schedule self interrupt, if this is the first event	*/
					/* to be stored.										*/
					if (stored_event_pending == OPC_FALSE)
						{
						/* Note that events are now pending. */
						stored_event_pending = OPC_TRUE;
				
						/* Schedule the next stored event interrupt. */
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_atm_dr_error ("Unable to schedule self interrupt for stored event.",
								OPC_NIL, OPC_NIL);
						}
					
					/* Issue debug statement if required.				*/
					if (LTRACE_ACTIVE)
						{
				        op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_dr_v3 [config trans conditions]", state8_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("config")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "NOTIFY_COMPLETE", "", "config", "INIT 2", "tr_81", "ams_atm_dr_v3 [config -> INIT 2 : NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 8, state8_enter_exec, ;, "default", "", "config", "config", "tr_53", "ams_atm_dr_v3 [config -> config : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (7,"ams_atm_dr_v3")
		}
	}




void
_op_ams_atm_dr_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_dr_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		ams_atm_dr_info_print ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_dr_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_dr_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_dr_v3_svar function. */
#undef my_id
#undef my_pro_id
#undef my_node_id
#undef my_prohandle
#undef call_control_module_id
#undef to_call_control_stream_index
#undef from_call_control_stream_index
#undef loc_node_addr
#undef tr_info
#undef nbr_data_ptr
#undef stored_event_list
#undef stored_event_pending
#undef conn_handle_pptr
#undef own_process_record_handle
#undef node_type
#undef route_list
#undef destination_address_list
#undef interface_table
#undef num_interfaces
#undef proc_model_name
#undef pid_string
#undef atm_state_ptr
#undef to_layer_stream_index
#undef passive_failure_detection
#undef debug_mode
#undef regular_route_update
#undef route_info_ptr
#undef gbl_end_station_address_map_list_ptr
#undef rte_sim_efficiency_enabled
#undef rte_stop_time
#undef sigmod_objid
#undef dv_rte_child_params

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_dr_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_dr_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_dr_v3)",
		sizeof (ams_atm_dr_v3_state));
	*init_block_ptr = 14;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_dr_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_dr_v3_state * ptr;
	FIN_MT (_op_ams_atm_dr_v3_alloc (obtype))

	ptr = (ams_atm_dr_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_dr_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_dr_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_dr_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_dr_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_dr_v3_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("call_control_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_control_module_id);
		FOUT
		}
	if (strcmp ("to_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_call_control_stream_index);
		FOUT
		}
	if (strcmp ("from_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_call_control_stream_index);
		FOUT
		}
	if (strcmp ("loc_node_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->loc_node_addr);
		FOUT
		}
	if (strcmp ("tr_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_info);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("stored_event_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_list);
		FOUT
		}
	if (strcmp ("stored_event_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_pending);
		FOUT
		}
	if (strcmp ("conn_handle_pptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_handle_pptr);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("node_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_type);
		FOUT
		}
	if (strcmp ("route_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_list);
		FOUT
		}
	if (strcmp ("destination_address_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->destination_address_list);
		FOUT
		}
	if (strcmp ("interface_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_table);
		FOUT
		}
	if (strcmp ("num_interfaces" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_interfaces);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("to_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_layer_stream_index);
		FOUT
		}
	if (strcmp ("passive_failure_detection" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->passive_failure_detection);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("regular_route_update" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->regular_route_update);
		FOUT
		}
	if (strcmp ("route_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_info_ptr);
		FOUT
		}
	if (strcmp ("gbl_end_station_address_map_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_end_station_address_map_list_ptr);
		FOUT
		}
	if (strcmp ("rte_sim_efficiency_enabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rte_sim_efficiency_enabled);
		FOUT
		}
	if (strcmp ("rte_stop_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rte_stop_time);
		FOUT
		}
	if (strcmp ("sigmod_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sigmod_objid);
		FOUT
		}
	if (strcmp ("dv_rte_child_params" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dv_rte_child_params);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

