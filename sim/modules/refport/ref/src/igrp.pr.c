/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/igrp/igrp.pr.c (274776 bytes, 6540 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: igrp.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char igrp_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DF 6B12F4DF 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	<ip_addr_v4.h>
#include	<ip_rte_v4.h>
#include	<ip_cmn_rte_table.h>
#include	<igrp.h>
#include	<nato.h>
#include	<oms_pr.h>
#include	<igrp_notif_log_support.h>
#include 	<ip_higher_layer_proto_reg_sup.h>
#include	<oms_tan.h>
#include	<stdlib.h>
#include	<ip_notif_log_support.h>
#include    <ip_rte_support.h>
#include 	<ip_acl_support.h>
#include 	<ip_rte_map_support.h>

/* OT Reports support headers	*/
#include <igrp_ot_support.h>
#include <oms_ot_support.h>
#include <ip_ot_support.h>

/* Transition Conditions */

/* If we have received a stream interrupt whose ici command field is set to "update", then	*/
/* we want to go to the RESPONSE state to process the update.								*/
#define RESPONSE			((intrpt_type == OPC_INTRPT_STRM) && (command == IGRPC_COMMAND_UPDATE))

/* If we receive a stream interrupte before the process has initialized */
#define PKT_IN_INIT			(intrpt_type == OPC_INTRPT_STRM)

/* If the interrupt we've received indicated that we're sending a regular or triggered 		*/
/* update then we indicate that we need to move to the OUTPUT state to send it.				*/
#define OUTPUT_INTRPT_CODE	((intrpt_code == IGRPC_REGULAR_ROUTE_UPDATE) || (intrpt_code == IGRPC_TRIGGERED_UPDATE))

/* If we've received a self interrupt of a type that requires sending a routing table		*/
/* update, we want to move to the OUTPUT state.												*/
#define OUTPUT_PROCESSING	((intrpt_type == OPC_INTRPT_SELF) && OUTPUT_INTRPT_CODE)

/* If we've received a self interrupt that's not of a type that requires output processing	*/
/* then either the flush, timeout, or holddown timer has expired and we want to move to the	*/
/* DELETE state.																			*/
#define	ROUTE_TIMERS		((intrpt_type == OPC_INTRPT_SELF) && !OUTPUT_INTRPT_CODE)

/* At the beginning of the simulation, when we receive a remote interrupt we want to move	*/
/* from the INIT to INIT_RTE state.															*/
#define IP_NOTIFICATION		((intrpt_type == OPC_INTRPT_REMOTE) && (routing_table_import_export_flag != IP_RTE_TABLE_IMPORT) && (intrpt_code == 0))

/* A remote interrupt from the Common Route Table package denoting an 'external route' that	*/
/* is being imported into IGRP.																*/
#define	EXT_ROUTE			((intrpt_type == OPC_INTRPT_PROCESS) && (intrpt_code == IPC_EXT_RTE_REMOTE_INTRPT_CODE))

/* The process may operate in a routing table import mode.	*/
#define IMPORT_TABLE		((intrpt_type == OPC_INTRPT_REMOTE) && \
							 (routing_table_import_export_flag == IP_RTE_TABLE_IMPORT) && \
							 (intrpt_code == IP_IMPORT_TABLE))

/* Failure or recovery interrupts indicating a change in a node or connected link's status.	*/
#define NODE_FAIL_REC		(node_status_change == OPC_TRUE)
#define LINK_FAIL_REC		(link_status_change == OPC_TRUE)


/* Traces.													*/
#define	LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE (op_prg_odb_ltrace_active ("igrp_failure_recovery")\
											|| op_prg_odb_ltrace_active ("igrp"))


/***** Typedefs *****/

/* The metric computation assumes a fixed topological	*/
/* delay based on the underlying media type.  A list	*/
/* containing elements of the following datatype is		*/
/* used to store this information.						*/
typedef struct
	{
	double			media_speed;	/* Data rate at which the media operates.	*/
									/* This is deifferent than the bandwidth	*/
									/* component use in metric computation.		*/

	double			delay;			/* Topological delay for each network. This	*/
									/* value is derived from the file specified	*/
									/* for the simulation attribute:			*/
									/* IGRP Metric Component Specification File	*/

	double			bandwidth;		/* Indicates inverse bandwidth in bits/sec	*/
									/* scaled by a factor of 1E+10 (e.g., if	*/
									/* the specified network data rate is		*/
									/* "N" Kbps, it is "10000000 / N".)			*/
	} IgrpT_Fixed_Metric_Components;

/* Each interrupt maintains the destination index and	*/
/* the route index information. Store this alongwith	*/
/* the event handle information for later reference.	*/
typedef struct
	{
	Evhandle*		event_handle_ptr;
	Ici*			ici_ptr;
	} IgrpT_Active_Event;

typedef	enum
	{
	IgrpC_Mode_Listen_Only = 0,
	IgrpC_Mode_Listen_Send,
	IgrpC_Mode_Disabled
	} IgrpT_Operational_Mode;

/* Structure to store igrp attributes of each interface	*/
/* or subinterface. 									*/

typedef struct 
	{
	IgrpT_Operational_Mode			operational_mode;
	IpT_Acl_Filter_Info*			filter_ptr;
	double							delay;
	} IgrpT_Interface_Info;

/* Structure to store the IgrpT_Interface_Info of all	*/
/* the interfaces.										*/
typedef struct  IgrpT_Interface_Table
	{
	IgrpT_Interface_Info*			intf_info_array;
	int								num_interfaces;
	} IgrpT_Interface_Table;

/* Structure that contains all of the components used 	*/
/* for metric computation, applied to redistributed	  	*/ 
/* routes from different routing protocols				*/
typedef struct
	{
	double		load;
	double		reliability;
	double		mtu;
	double		bandwidth;
	double		delay;
	} IgrpT_Redist_Set;


/* Interrupt codes for timer management.	*/
#define IGRPC_NO_ROUTE_CODE			10000
#define IGRPC_REGULAR_ROUTE_UPDATE	10001
#define IGRPC_TRIGGERED_UPDATE		10002
#define IGRPC_TIMER_CODE			10003

/* Define the size of a igrp route update (in bits). */
#define	IGRPC_RTE_UPDATE_SIZE		256
#define IGRPC_MAX_NUM_UPDATES		48

/* IGRP timer value definitions. */
#define IGRPC_REGULAR_ROUTE_UPDATE_INTERVAL	update_interval
#define	IGRPC_TIMEOUT_VALUE					timeout_val
#define IGRPC_HOLDDOWN_VALUE				holddown_val
#define IGRPC_FLUSH_VALUE					flush_val
#define	IGRPC_VARIANCE						variance

/* Define bandwidth and delay for loopback interface.	*/
#define	IGRPC_LOOPBACK_IFACE_BANDWIDTH		8000000
#define	IGRPC_LOOPBACK_IFACE_DELAY			500

/* Default value used to determine whether IGRP 	*/
/* Simulation Efficiency Mode is used.				*/
Boolean             	igrp_sim_eff_mode_determined = OPC_FALSE;
IgrpT_Sim_Eff_Mode		igrp_sim_eff_mode;
double					igrp_stop_time;

/* Variables used to read and store component values	*/
/* used in route metric computation.					*/
IgrpT_Fixed_Metric_Components*		igrp_metric_component_table;
int									igrp_metric_component_table_size;
Boolean								igrp_metric_component_table_created = OPC_FALSE;

/* Packet stream numbers. */
#define	IGRP_INSTRM				0	
#define IGRP_OUTSTRM			0

/* Attribute symbols.	  */
#define IGRPC_TIMER_INFINITY		(double) 1E100

/***** Globals *****/
extern IpT_Address		IpI_Broadcast_Addr;
extern IpT_Address		IpI_Default_Addr;

/* Global variables for "IP Routing Table Export/Import":    */ 
/* Selection of the simulation attribute "IP Routing */
/* Table Export/Import"								 */
extern int					routing_table_import_export_flag;

/* Macro Definitions. */
#define		MIN(x,y)				((x)<(y)?(x):(y))
#define		MAX(x,y)				((x)>(y)?(x):(y))
#define		igrp_major_net_address(_addr)	(ip_address_mask ((_addr), ip_default_smask_create (_addr)))

/* Function Prototypes. */
static void					igrp_sv_init (int interrupt_type);
static void					igrp_metric_component_table_create (void);

EXTERN_C_BEGIN
int							igrp_metric_component_compare_proc (const void* metric_info_ptr_a, const void* metric_info_ptr_b);
EXTERN_C_END

static int					igrp_rte_dest_fast_addr_get (IgrpT_Rte_Table_Ptr rte_table, IpT_Address dest_addr);
static IgrpT_Rte_Table_Ptr	igrp_rte_table_create (void);
static void					igrp_rte_route_update (IgrpT_Rte_Table_Ptr rte_table, int ip_internal_addr, 
							IpT_Address src_addr, IgrpT_Rte_Update* update_ptr, int intf_index);
static IgrpT_Destination*	igrp_rte_dest_create (IgrpT_Rte_Table_Ptr rte_table, IpT_Address src_addr, 
							int intf_index, IgrpT_Rte_Update* update_ptr);
static Packet*				igrp_rte_message_create (IgrpT_Rte_Update_Set **igrp_update_set_pptr);
static void					igrp_rte_message_send (int num_rte_entries, IgrpT_Rte_Table_Ptr *rte_table, 
							int intf_index, IgrpT_Interface_Info* igrp_intf_info_ptr, int sec_addr_index);
static void					igrp_rte_message_broadcast (int num_rte_entries, IgrpT_Rte_Table_Ptr *rte_table_ptr);
static IgrpT_Route*			igrp_new_route_create (void);
static double				igrp_metric_compute (double delay, double bandwidth, double reliability, double load);
static double				igrp_new_metric_compute (double delay, double bandwidth, double reliability, double load);
static void					igrp_route_metric_update (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, 
							IgrpT_Route* route_ptr, IgrpT_Rte_Update* update_ptr);
static void					igrp_dest_best_metric_update (int internal_ip_dest_addr);
static void					igrp_route_metric_parameters_update (IgrpT_Route* route_ptr, IgrpT_Rte_Update* update_ptr);
static Compcode				igrp_rte_dest_exists (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, 
							IgrpT_Destination** rte_entry_ptr);
static void					igrp_rte_route_remove (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, int route_index);
static void					igrp_rte_deletion_process_start (IgrpT_Rte_Table_Ptr *rte_table_ptr, int dest_index);
static void					igrp_rte_timers_initialize (int dest_index, int route_index);
static void					igrp_route_list_free (List* route_lptr);
static Packet*				igrp_pk_receive (Ici* if_ici_ptr, IpT_Address* src_addr_ptr, IpT_Address* received_intf_addr_ptr, int* rec_intf_ptr);
static void					igrp_pk_send (Packet *data_pkptr, IpT_Address rem_addr, IpT_Address src_address);
static IgrpT_Rte_Update_Set* igrp_rte_update_set_copy_create (IgrpT_Rte_Update_Set *update_set_ptr, int update_size);
static void					igrp_rte_update_set_destroy (IgrpT_Rte_Update_Set *update_set_ptr);
static IgrpT_Rte_Update_Set* igrp_rte_update_set_create (int num_entries);
static void					igrp_rte_route_table_print (IgrpT_Rte_Table_Ptr rte_table);
static void					igrp_rte_pkt_print (Packet *, IpT_Address, const char*);
static void					igrp_rte_update_set_print (IgrpT_Rte_Update_Set*);
static void					igrp_rcvd_interface_metric_params_update (Ici* if_ici_ptr, int intf_index);
static void					igrp_direct_conn_interface_metric_params_update (IpT_Interface_Info* ip_iface_elem_ptr, IgrpT_Route* route_ptr, int intf_index);
static void					igrp_delay_from_iface_speed_compute (double iface_speed, double* interface_delay_ptr);
static void					igrp_route_free (IgrpT_Route* route_ptr, int former_index, List* route_lptr);
static void					igrp_timer_event_cancel (Evhandle event_handle, List* event_lptr);

static void					igrp_node_fail (void);
static void					igrp_node_recover (void);
static Boolean				igrp_link_fail (int intf_tbl_index);
static Boolean				igrp_link_recover (int intf_tbl_index);
static void					igrp_redist_init (void);
static void					igrp_redist_set (int route_proto, Objid route_proto_child);
static IgrpT_Route 			*igrp_redist_get_best_route (int redist_type, IpT_Cmn_Rte_Table_Entry *ip_route_ptr, IpT_Rte_Proc_Id *ext_rte_proto);
static void					igrp_start_flush (int dest_index);
static void					igrp_packet_destroy (void);
static void					igrp_intf_info_read (IpT_Interface_Info *intf_info_ptr,
								IgrpT_Interface_Info* igrp_intf_info_ptr, Objid intf_info_row_objid);
static Boolean				igrp_enabled_on_intf (IpT_Interface_Info* phys_intf_info_ptr, int table_index);
static void					igrp_init_ip_attrs_get (void);
static void					igrp_dir_conn_rte_add (int intf_index, Boolean cancel_timers);

static void					igrp_rte_table_to_ot_export (void* PRG_ARG_UNUSED(data_ptr), int code );
static int					igrp_redist_metrics_resolve (IgrpT_Route* route_ptr, IgrpT_Redist_Set* redist_set_ptr);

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
	Objid	                  		own_id                                          ;	/* Object identifier of the surrounding module. */
	Objid	                  		own_node_objid                                  ;	/* Object idendifier of the surrounding node. */
	double	                 		start_time                                      ;	/* Time at which IGRP routing process starts after    */
	                        		                                                	/* getting configuration complete indication from IP. */
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* Process registry record handle to publish  */
	                        		                                                	/* and discover process registry information. */
	Boolean	                		igrp_silent_process                             ;	/* Indication on whether IGRP process is active. */
	Distribution*	          		triggered_update_dist                           ;	/* Triggered updates are sent using a uniform disctribution */
	                        		                                                	/* to introduce staggering times at which routing updates   */
	                        		                                                	/* get generated on various routers. This SV represents the */
	                        		                                                	/* distribution used to schedule next update.               */
	Ici*	                   		net_ici_ptr                                     ;	/* Interface control information to communicate with lower layer. */
	                        		                                                	/* It is of the format "ip_encap_req_v4" and contains:            */
	                        		                                                	/*                                                                */
	                        		                                                	/* 1. connection_class                                            */
	                        		                                                	/* 2. dest_addr                                                   */
	                        		                                                	/* 3. multicast_interface_address                                 */
	IgrpT_Sim_Eff_Mode	     		sim_eff_mode                                    ;	/* Indicates the IGRP simulation efficiency mode. When enabled */
	                        		                                                	/* IGRP routing update messages are not sent after the global  */
	                        		                                                	/* "update stop time" specification.                           */
	double	                 		variance                                        ;	/* Specifies the variance allowed on the metrics of    */
	                        		                                                	/* the routes kept in the routing table. If a metric   */
	                        		                                                	/* for a route is calculated to be greater than the    */
	                        		                                                	/* variance times the best metric in the routing table */
	                        		                                                	/* for the route's destination, then it will not be    */
	                        		                                                	/* stored in the routing table.                        */
	                        		                                                	/*                                                     */
	                        		                                                	/* NOTE that with Cisco's release 8.2, the variance    */
	                        		                                                	/* feature was not implemented (i.e., set to 1.0).     */
	                        		                                                	/* Changing it to a higher value may result in         */
	                        		                                                	/* routing loops.                                      */
	double	                 		timeout_val                                     ;	/* Determines the value of the timeout timer. The   */
	                        		                                                	/* expiration of the timeout timer indicates that   */
	                        		                                                	/* the route is no longer valid. It is initialized  */
	                        		                                                	/* when a route is inserted into the routing table, */
	                        		                                                	/* as well as whenever an update for a given route  */
	                        		                                                	/* is received. When the timer expires, the route   */
	                        		                                                	/* is removed from its destination's route list.    */
	double	                 		flush_val                                       ;	/* Flush timer governs how much should be passed before */
	                        		                                                	/* removing a route from the routing table.             */
	double	                 		holddown_val                                    ;	/* Hold-downs are used to prevent regular updates from */
	                        		                                                	/* inappropriately reinstating a route that might have */
	                        		                                                	/* gone bad. This SV specifiesthe value for this timer */
	                        		                                                	/* (typically three times the update period.)          */
	double	                 		update_stop_time                                ;	/* If simulation efficiency is enabled, then this variable   */
	                        		                                                	/* governs the time after which no more update will be sent. */
	double	                 		update_interval                                 ;	/* Used to store how frequently a routing update message */
	                        		                                                	/* is to be sent.                                        */
	Boolean	                		gateway_status                                  ;	/* Indicates if the surrounding node acts like a gateway.   */
	                        		                                                	/* (i.e., has its "IP Gateway Function" attribute enabled.) */
	int	                    		number_rte_table_entries                        ;	/* Total number of entries in the IGRP routing table */
	                        		                                                	/* (indicates how many networks can be reached.)     */
	int	                    		ip_iface_table_size                             ;	/* Total number of entries in the IP interface table     */
	                        		                                                	/* (indicates how many networks are directly connected.) */
	IpT_Rte_Info*	          		igrp_info_ptr                                   ;	/* Routing table information to be registered in the */
	                        		                                                	/* model-wide process registry.                      */
	IgrpT_Rte_Table_Ptr	    		route_table                                     ;	/* The IGRP routing table maintained by the surrounding node. */
	List*	                  		active_event_lptr                               ;	/* List of pending interrupts. */
	Evhandle	               		route_update_timer                              ;	/* Handle for the timer maintained for sending regular */
	                        		                                                	/* routing table updates.                              */
	Evhandle	               		triggered_update_timer                          ;	/* Event handle to maintain when the next triggered update */
	                        		                                                	/* is scheduled.                                           */
	Ici*	                   		interface_ici_ptr                               ;	/* Most recently used interface attributes. Used to receive */
	                        		                                                	/* interface information from the IP layer.                 */
	double	                 		interface_delay                                 ;	/* Topological delay for the interface on which a current   */
	                        		                                                	/* packet has been received. Computed from the global table */
	                        		                                                	/* of values provided in "igrp_metric_compute_support.gdf". */
	double	                 		interface_load                                  ;	/* Current load (measure of channel occupancy) on the    */
	                        		                                                	/* interface over which the existing packet is received. */
	double	                 		interface_bandwidth                             ;	/* Bandwidth of the interface on which a current packet  */
	                        		                                                	/* has been received. Computed from the global table of  */
	                        		                                                	/* values provided in "igrp_metric_compute_support.gdf". */
	double	                 		interface_reliability                           ;	/* Current reliability of the interface over which the */
	                        		                                                	/* existing packet has been received.                  */
	int	                    		interface_mtu                                   ;	/* Maximum transfer unit of the interface on which the */
	                        		                                                	/* existing routing update packet is received.         */
	Boolean	                		debug_mode                                      ;	/* Stored if simulation tracing and debugging is enabled. */
	Boolean	                		sent_traffic_trace_enabled                      ;	/* Used to check if IGRP sent traffic is to be traced. */
	Boolean	                		received_traffic_trace_enabled                  ;	/* Used to check if IGRP received traffic needs to be traced. */
	Stathandle	             		local_bits_sent_hndl                            ;	/* Statistic handle used for recording local statistics */
	                        		                                                	/* on routing update traffic sent in bits/sec.          */
	Stathandle	             		local_bits_received_hndl                        ;	/* Statistic handle used for recording local statistics */
	                        		                                                	/* on routing update traffic received in bits/sec.      */
	Stathandle	             		local_packets_sent_hndl                         ;	/* Statistic handle used for recording local statistics */
	                        		                                                	/* on routing update traffic sent in packets/sec.       */
	Stathandle	             		local_packets_received_hndl                     ;	/* Statistic handle used for recording local statistics */
	                        		                                                	/* on routing update traffic received in packets/sec.   */
	Stathandle	             		global_bits_sent_hndl                           ;	/* Statistic handle used for recording global statistics */
	                        		                                                	/* on routing update traffic sent in bits/sec.           */
	Stathandle	             		global_bits_received_hndl                       ;	/* Statistic handle used for recording global statistics */
	                        		                                                	/* on routing update traffic sent in packets/sec.        */
	IpT_Cmn_Rte_Table*	     		ip_cmn_rte_table                                ;	/* Reference to common route table created by the IP model */
	FILE*	                  		routing_table_file_ptr                          ;	/* File pointer used when exporting the route table into */
	                        		                                                	/* an external file.                                     */
	Boolean	                		clear_routes                                    ;	/* Flag determining whether the node should clear or keep */
	                        		                                                	/* its IGRP routing table after it crashes.               */
	double	                 		K1                                              ;	/* Metric computation coefficient K1. */
	double	                 		K2                                              ;	/* Metric computation coefficient K2. */
	double	                 		K3                                              ;	/* Metric computation coefficient K3. */
	double	                 		K4                                              ;	/* Metric computation coefficient K4. */
	double	                 		K5                                              ;	/* Metric computation coefficient K5. */
	int	                    		admin_distance                                  ;	/* Administrative Distance given to IGRP routes in Common Routing Table */
	Objid	                  		igrp_my_params_attr_id                          ;
	IgrpT_Interface_Table	  		igrp_intf_table                                 ;	/* Structure to store the Igrp related informatiuon for */
	                        		                                                	/* each interface.                                      */
	IpT_Rte_Module_Data*	   		ip_module_data_ptr                              ;	/* Pointer to Module data structure maintained by ip */
	Boolean	                		intf_missing_rows_flag                          ;	/* Keeps track of whether a warning message has already been    */
	                        		                                                	/* printed to the error log stating that a row in the interface */
	                        		                                                	/* information attribute has been omitted.                      */
	Boolean	                		subintf_missing_rows_flag                       ;	/* Keeps track of whether a warning message has already been */
	                        		                                                	/* printed to the error log stating that a row in the sub    */
	                        		                                                	/* interface information attribute has been omitted.         */
	IpT_Acl_Filter_Info*	   		rtr_filter_ptr                                  ;
	Objid	                  		rtr_filter_objid                                ;
	IpT_Rte_Proc_Id	        		igrp_unique_proc_id                             ;
	Objid	                  		igrp_my_proc_params_objid                       ;
	IgrpT_Redist_Set	       		default_metric                                  ;
	List*	                  		igrp_rte_table_export_time_lptr                 ;
	} igrp_state;

#define own_id                  		op_sv_ptr->own_id
#define own_node_objid          		op_sv_ptr->own_node_objid
#define start_time              		op_sv_ptr->start_time
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define igrp_silent_process     		op_sv_ptr->igrp_silent_process
#define triggered_update_dist   		op_sv_ptr->triggered_update_dist
#define net_ici_ptr             		op_sv_ptr->net_ici_ptr
#define sim_eff_mode            		op_sv_ptr->sim_eff_mode
#define variance                		op_sv_ptr->variance
#define timeout_val             		op_sv_ptr->timeout_val
#define flush_val               		op_sv_ptr->flush_val
#define holddown_val            		op_sv_ptr->holddown_val
#define update_stop_time        		op_sv_ptr->update_stop_time
#define update_interval         		op_sv_ptr->update_interval
#define gateway_status          		op_sv_ptr->gateway_status
#define number_rte_table_entries		op_sv_ptr->number_rte_table_entries
#define ip_iface_table_size     		op_sv_ptr->ip_iface_table_size
#define igrp_info_ptr           		op_sv_ptr->igrp_info_ptr
#define route_table             		op_sv_ptr->route_table
#define active_event_lptr       		op_sv_ptr->active_event_lptr
#define route_update_timer      		op_sv_ptr->route_update_timer
#define triggered_update_timer  		op_sv_ptr->triggered_update_timer
#define interface_ici_ptr       		op_sv_ptr->interface_ici_ptr
#define interface_delay         		op_sv_ptr->interface_delay
#define interface_load          		op_sv_ptr->interface_load
#define interface_bandwidth     		op_sv_ptr->interface_bandwidth
#define interface_reliability   		op_sv_ptr->interface_reliability
#define interface_mtu           		op_sv_ptr->interface_mtu
#define debug_mode              		op_sv_ptr->debug_mode
#define sent_traffic_trace_enabled		op_sv_ptr->sent_traffic_trace_enabled
#define received_traffic_trace_enabled		op_sv_ptr->received_traffic_trace_enabled
#define local_bits_sent_hndl    		op_sv_ptr->local_bits_sent_hndl
#define local_bits_received_hndl		op_sv_ptr->local_bits_received_hndl
#define local_packets_sent_hndl 		op_sv_ptr->local_packets_sent_hndl
#define local_packets_received_hndl		op_sv_ptr->local_packets_received_hndl
#define global_bits_sent_hndl   		op_sv_ptr->global_bits_sent_hndl
#define global_bits_received_hndl		op_sv_ptr->global_bits_received_hndl
#define ip_cmn_rte_table        		op_sv_ptr->ip_cmn_rte_table
#define routing_table_file_ptr  		op_sv_ptr->routing_table_file_ptr
#define clear_routes            		op_sv_ptr->clear_routes
#define K1                      		op_sv_ptr->K1
#define K2                      		op_sv_ptr->K2
#define K3                      		op_sv_ptr->K3
#define K4                      		op_sv_ptr->K4
#define K5                      		op_sv_ptr->K5
#define admin_distance          		op_sv_ptr->admin_distance
#define igrp_my_params_attr_id  		op_sv_ptr->igrp_my_params_attr_id
#define igrp_intf_table         		op_sv_ptr->igrp_intf_table
#define ip_module_data_ptr      		op_sv_ptr->ip_module_data_ptr
#define intf_missing_rows_flag  		op_sv_ptr->intf_missing_rows_flag
#define subintf_missing_rows_flag		op_sv_ptr->subintf_missing_rows_flag
#define rtr_filter_ptr          		op_sv_ptr->rtr_filter_ptr
#define rtr_filter_objid        		op_sv_ptr->rtr_filter_objid
#define igrp_unique_proc_id     		op_sv_ptr->igrp_unique_proc_id
#define igrp_my_proc_params_objid		op_sv_ptr->igrp_my_proc_params_objid
#define default_metric          		op_sv_ptr->default_metric
#define igrp_rte_table_export_time_lptr		op_sv_ptr->igrp_rte_table_export_time_lptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	igrp_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((igrp_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
igrp_sv_init (int interrupt_type)
	{
	Prohandle		own_prohandle;
	char			proc_model_name [20];
	char			start_time_str [80];
	OmsT_Dist_Handle start_time_dist_handle;
	Objid			igrp_params_cattr_id;
	Objid			igrp_timers_id, igrp_my_timers_id;
	Objid			comp_attr_objid, metric_comp_attr_objid;
	Objid			processes_comp_objid, process_objid, process_param_comp_objid;
	
		
	/** Initializes the state variables used in this model in	**/
	/** two stages -- one from the "enter execs" of "init" (at	**/
	/** the begining of simulation) and the other from the		**/
	/** "exit execs" of "init" (when IP notifies that the		**/
	/** sorrounding node is using IGRP as its dynamic routing	**/
	/** protocol.)												**/
	FIN (igrp_sv_init (interrupt_type));

	if (interrupt_type == OPC_INTRPT_BEGSIM)
		{
		/* Obtain the object id of the igrp module.					*/
		own_id = op_id_self ();

		/* Obtain the surrounding node's objid.						*/
		own_node_objid = op_topo_parent (own_id);

		/* Obtain the igrp process's prohandle.						*/
		own_prohandle = op_pro_self ();

		/* Initially the route table is empty.						*/
		route_table = OPC_NIL;

		/* Obtain the name of the process -- the "process model"	*/
		/* attribute of the surrounding module.						*/
		op_ima_obj_attr_get (own_id, "process model", proc_model_name);
		
		op_ima_obj_attr_get (own_id, "IGRP Parameters", &igrp_params_cattr_id);
		igrp_my_params_attr_id = op_topo_child (igrp_params_cattr_id, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the object ID that represents the first process parameters 	*/
		op_ima_obj_attr_get (igrp_my_params_attr_id, "Processes", &processes_comp_objid);
		process_objid = op_topo_child (processes_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (process_objid, "Process Parameters", &process_param_comp_objid);
		igrp_my_proc_params_objid = op_topo_child (process_param_comp_objid, OPC_OBJTYPE_GENERIC, 0);

		/* Determine the time to start sending IGRP update messages	*/
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Start Time", start_time_str);
		start_time_dist_handle = oms_dist_load_from_string (start_time_str);
		start_time = oms_dist_outcome (start_time_dist_handle);
		
		/* Register the IGRP process and its start time in the		*/
		/* model-ide process registry.								*/
		own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, 
			own_id, own_prohandle, proc_model_name);

		/* Register the protocol attribute in the registry.			*/
		oms_pr_attr_set (own_process_record_handle, 
			"protocol",				OMSC_PR_STRING,		"igrp",
			"IGRP start time",		OMSC_PR_NUMBER, 	start_time, 
			OPC_NIL);
		
		/* Initialize the physical interface table missing flag		*/
		/* to FALSE.												*/
			intf_missing_rows_flag = OPC_FALSE;
		}
	else
		{
		/* Check if the simulation is run in debug mode.			*/
		debug_mode = op_sim_debug ();

		/* Initialize the sent and receive trace message flags.		*/
		sent_traffic_trace_enabled = OPC_FALSE;
		received_traffic_trace_enabled = OPC_FALSE;

		/* Create the list that is used to keep trace of all active	*/
		/* pending events in the model.	When an event is cancelled, */
		/* we can then use this list to free the event's ICI.		*/
		active_event_lptr = op_prg_list_create ();

		/* Register the statistics that will be maintained by this model.	*/
		local_bits_sent_hndl     	= op_stat_reg ("IGRP.Traffic Sent (bits/sec)",			OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		local_bits_received_hndl	= op_stat_reg ("IGRP.Traffic Received (bits/sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		local_packets_sent_hndl   	= op_stat_reg ("IGRP.Traffic Sent (packets/sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		local_packets_received_hndl = op_stat_reg ("IGRP.Traffic Received (packets/sec)",	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		global_bits_sent_hndl		= op_stat_reg ("IGRP.Traffic Sent (bits/sec)",			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		global_bits_received_hndl	= op_stat_reg ("IGRP.Traffic Received (bits/sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		
		/* Check start time to make sure that its positive */
		if (start_time <= 0)
			{
			/* If start time isn't positive, set it to its default of 5s and write sim log */
			igrp_neg_start_time_log_write (start_time);
			start_time = 5;
			oms_pr_attr_set (own_process_record_handle,
				"IGRP start time",		OMSC_PR_NUMBER, 	start_time,
				OPC_NIL);
			}

		/* Load a uniform distribution between 1 and 5 secs. (used	*/
		/* for sending triggered updates.)							*/
		triggered_update_dist = op_dist_load ("uniform", 1.0, 5.0);

		/* Obtain the sim. efficiency related attribute values.		*/
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Variance",			&variance);
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Stop Time",			&update_stop_time);
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Failure Impact",		&clear_routes); 

		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Timers", &igrp_timers_id);
		igrp_my_timers_id = op_topo_child (igrp_timers_id, OPC_OBJTYPE_GENERIC, 0);

		op_ima_obj_attr_get (igrp_my_timers_id, "Timeout Value", 		&timeout_val);
		op_ima_obj_attr_get (igrp_my_timers_id, "Flush Value",			&flush_val);
		op_ima_obj_attr_get (igrp_my_timers_id, "Holddown Value", 		&holddown_val);
		op_ima_obj_attr_get (igrp_my_timers_id, "Update Interval",		&update_interval);
		
		/* Set the "Administrative Weight" for IGRP to be used when  */
		/* entering routes into the IP Common Routing Table */
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Administrative Weight", &admin_distance);
		
		/* Get a handle to the IP module data structure   */
		ip_module_data_ptr = ip_support_module_data_get (own_node_objid);

		/* Obtain the router settings for "Route Filters" */
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Route Filters", 	&rtr_filter_objid);
		rtr_filter_ptr = Ip_Acl_Filter_Read (ip_module_data_ptr, rtr_filter_objid, OPC_NIL);
		
		/* Get the metric computation constants.	*/
		op_ima_obj_attr_get (igrp_my_proc_params_objid, "Metric Computation Coefficients", &comp_attr_objid);
		metric_comp_attr_objid = op_topo_child (comp_attr_objid, OPC_OBJTYPE_GENERIC, 0);

		op_ima_obj_attr_get (metric_comp_attr_objid, "K1", &K1);
		op_ima_obj_attr_get (metric_comp_attr_objid, "K2", &K2);
		op_ima_obj_attr_get (metric_comp_attr_objid, "K3", &K3);
		op_ima_obj_attr_get (metric_comp_attr_objid, "K4", &K4);
		op_ima_obj_attr_get (metric_comp_attr_objid, "K5", &K5);
		
		/* Create the ICI to carry request information to the IP	*/
		/* layer.													*/
		net_ici_ptr = op_ici_create ("ip_encap_req_v4");

		/* The routing traffic ic considered as CLASS_1 traffic.	*/
		op_ici_attr_set (net_ici_ptr, "connection_class", CONNECTION_CLASS_1);
		}

	FOUT;
	}

	
static void
igrp_metric_component_table_create (void)
	{
	int				i, num_specifications;
	static char		spec_file_name [256] = "igrp_metric_compute_support";
	static Boolean  spec_file_name_read = OPC_FALSE;
	List*			metric_spec_list_ptr;
	char*			i_th_entry;
	List*			metric_component_lptr;
	List*			i_th_entry_lptr;
	IgrpT_Fixed_Metric_Components *	i_th_elem_info_ptr;

	/** Reads the fixed sub-components used for metric computation.	**/
	/** Creates a global that will be used by all IGRP processes to	**/
	/** compute route metrics.										**/
	FIN (igrp_metric_component_table_create ());

	/* Check if file has been speficied as a simulation attribute	*/
	if (! spec_file_name_read)
		{
		/* reset flag so that the sim attr is not re-read */
		spec_file_name_read = OPC_TRUE;
		
		if (op_ima_sim_attr_exists ("IGRP Metric Component Specification File") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_STRING, "IGRP Metric Component Specification File", spec_file_name);
			}
		}

	/* Read in the metric sub-component specification file name.	*/
	metric_spec_list_ptr = op_prg_gdf_read (spec_file_name);

	/* Determine the specification count (i.e., the number of rows)	*/
	num_specifications = op_prg_list_size (metric_spec_list_ptr);

	/* Create list to "IgrpT_Fixed_Metric_Components" elements --	*/
	/* these will be coverted into an array for faster lookup.		*/
	metric_component_lptr = op_prg_list_create ();

	/* Loop through each specificationa and update the global table	*/
	for (i = 0; i < num_specifications; i++)
		{
		/* Access the i_th element from the specification list.		*/
		i_th_entry = (char *) op_prg_list_access (metric_spec_list_ptr, i);

		/* Decompose the contents into corresponding values.		*/
		i_th_entry_lptr = op_prg_str_decomp (i_th_entry, " ,/\t");

		/* Allocate memory to create a new entry in the metric		*/
		/* component list.											*/
		i_th_elem_info_ptr = (IgrpT_Fixed_Metric_Components *) op_prg_mem_alloc (sizeof (IgrpT_Fixed_Metric_Components));

		/* Read the network/link "data rate" specification.			*/
		i_th_elem_info_ptr->media_speed = (double) atoi (
			(const char *)op_prg_list_access (i_th_entry_lptr, 0));

		/* Read the network/link "delay" specification.				*/
		i_th_elem_info_ptr->delay = (double) atoi (
			(const char *)op_prg_list_access (i_th_entry_lptr, 1));

		/* Compute the network/link "bandwidth" based on the speed	*/
		/* specification.											*/
		if (i_th_elem_info_ptr->media_speed <= 0.0)
			i_th_elem_info_ptr->bandwidth = IGRPC_METRIC_INFINITY;
		else
			i_th_elem_info_ptr->bandwidth = (1.0/i_th_elem_info_ptr->media_speed) * IGRPC_BW_NORMALIZATION_FACTOR_KBPS * 1000.0;

		/* Insert the element in th elist -- the insertion is based	*/
		/* decreasing order of "network speed.".					*/
		op_prg_list_insert_sorted (metric_component_lptr, i_th_elem_info_ptr, igrp_metric_component_compare_proc);

		/* Deallocate the temporary list contents.					*/
		op_prg_list_free (i_th_entry_lptr);
		}

	/* Allocate memory to store metric sub-component information.	*/
	igrp_metric_component_table_size = num_specifications;
	igrp_metric_component_table = (IgrpT_Fixed_Metric_Components *) 
			op_prg_mem_alloc (num_specifications * sizeof (IgrpT_Fixed_Metric_Components));

	/* Loop though the "metric_component_lptr" and copy contents	*/
	/* in the above table (array) for faster lookup.				*/
	for (i = 0; i < num_specifications; i++)
		{
		/* Access the i_th element from the specification list.		*/
		i_th_elem_info_ptr = (IgrpT_Fixed_Metric_Components *) op_prg_list_access (metric_component_lptr, i);

		/* Copy its contents to the metric table.					*/
		igrp_metric_component_table [i].media_speed = i_th_elem_info_ptr->media_speed;
		igrp_metric_component_table [i].delay       = i_th_elem_info_ptr->delay;
		igrp_metric_component_table [i].bandwidth   = i_th_elem_info_ptr->bandwidth;
		}

	FOUT;
	}

int
igrp_metric_component_compare_proc (const void* metric_info_ptr_1, const void* metric_info_ptr_2)
	{
	IgrpT_Fixed_Metric_Components* metric_info_ptr_a;
	IgrpT_Fixed_Metric_Components* metric_info_ptr_b;
	
	/** Performs comparison between the two input arguments to provide      **/
	/** information necessary for sorting the lists maintained for keeping  **/
	/** metric computation in a decreasing network speed order. Compares    **/
    /** the following three conditions to determine the location of the     **/
    /** elements w.r.t. each other: 1) element should be placed closer to   **/
    /** the headof the list, 2) closer to the tail, or 3) no-op if the two  **/
    /** elements are equal.                                                 **/
	FIN (igrp_metric_component_compare_proc (metric_info_ptr_a, metric_info_ptr_b));
	
	metric_info_ptr_a = (IgrpT_Fixed_Metric_Components*) metric_info_ptr_1;
	metric_info_ptr_b = (IgrpT_Fixed_Metric_Components*) metric_info_ptr_2;

	if (metric_info_ptr_a->media_speed > metric_info_ptr_b->media_speed)
		{
		/* Pointer a should be included closer to the head of the list. */
		FRET (1);
		}
 
	else if (metric_info_ptr_a->media_speed < metric_info_ptr_b->media_speed)
		{
		/* Pointer b should be included closer to the head of the list. */
		FRET (-1);
		}
 
	else
		{
        FRET (0);
		}
	}


static IgrpT_Sim_Eff_Mode
igrp_sim_eff_mode_determine ()
    {
    int							igrp_sim_eff_status;
 
    /** Obtains the IGRP Simulation Efficiency Attribute. The	**/
	/** following attributes are obtained to be used for IGRP	**/
	/** Sim Efficiency feature.									**/
    /**	1. Obtain the value of the simulation attribute only	**/
	/**    if it has been specified.							**/
    /** 2. If simulation efficiency is used, then determine		**/
    /**	   the value specified to stop sending IGRP updates.	**/
    FIN (igrp_sim_eff_mode_determine ());
 
    /*  If the simulation efficiency has not been determined    */
    /*  determine its value.                                    */
    if (igrp_sim_eff_mode_determined == OPC_FALSE)
        {
        /*  Set a flag to indicate that this value has been     */
        /*  determined.                                         */
        igrp_sim_eff_mode_determined = OPC_TRUE;
 
        /*  Initialize the variable used to determine whether   */
        /*  any TR Simulation Efficiency feature is being used. */
        igrp_sim_eff_status = 1;
 
        /*  Obtain the value of the simulation attribute "TR    */
        /*  Sim Efficiency Mode", if specified.                 */
        if (op_ima_sim_attr_exists ("IGRP Sim Efficiency") == OPC_TRUE)
            {
            /* The simulation attribute has been specified a value. */
            op_ima_sim_attr_get (OPC_IMA_INTEGER, "IGRP Sim Efficiency", &igrp_sim_eff_status);
            }
 
        if (igrp_sim_eff_status == 0)
            {
            /*  The simulation efficiency mode is disabled.		*/
            igrp_sim_eff_mode = IgrpC_Sim_Eff_Disabled;
            }
        else
            {
            /*  The simulation efficiency modes is enabled.		*/
            igrp_sim_eff_mode = IgrpC_Sim_Eff_Enabled;

			/* Obtain the simulation wide attribute set for stopping	*/
			/* IGRP protocol interaction. Since the stop time is also	*/
			/* available as a configurable parameter on each node		*/
			/* (containing IGRP). It is assumed that the greater of the	*/
			/* two stop times is chosen as the time at which IGRP stops	*/
			/* participating.											*/
			if (op_ima_sim_attr_exists ("IGRP Stop Time") == OPC_TRUE)
				{
				/* The simulation attribute has been specified a value.	*/
				op_ima_sim_attr_get (OPC_IMA_DOUBLE, "IGRP Stop Time", &igrp_stop_time);
				}
			}
        }
 
    /*  Return the value of the simulation efficiency mode.         */
    FRET (igrp_sim_eff_mode);
    }

static void
igrp_timer_event_cancel (Evhandle event_handle, List* PRG_ARG_UNUSED(event_lptr))
	{
	Ici*					event_iciptr;

	/** Removes the pending event with the specified event handle	**/
	/** from the active event list. If the event is still pending, 	**/
	/** it is cancelled and its corresponding ici is freed.			**/
	FIN (igrp_timer_event_cancel (event_handle, event_lptr));

	/* Obtain and destroy the ICI associated with this event.	*/
	if (op_ev_valid (event_handle) == OPC_TRUE)
		{
		event_iciptr = op_ev_ici (event_handle);
		op_ici_destroy (event_iciptr);
		if (op_ev_equal (event_handle, op_ev_current ()) == OPC_FALSE)
			{
			op_ev_cancel (event_handle);
			}
		}

	FOUT;
	}
	
static void
igrp_route_free (IgrpT_Route* route_ptr, int former_index, List* route_lptr)
	{
	IgrpT_Route*			changed_route_ptr;
	IgrpT_Active_Event*		event_ptr;
	int						changed_index, i, j;

	/** Frees all of the memory used by the route_ptr.			**/
	/** The route pointer has already been removed from the		**/
	/** route_lptr. The former_index is the index of the route	**/
	/** in the route_lptr before it was removed. This is 		**/
	/** necessary so that all references to route still in the	**/
	/** route_lptr by index can be updated.						**/
	FIN (igrp_route_free (route_ptr, former_index, route_lptr));
 
	/* Cancel the timer if it's still set.	*/
	igrp_timer_event_cancel (route_ptr->timeout_timer, active_event_lptr);

	/* Loop though all of the routes whose indices have changed since the 	*/
	/* removal of the route_ptr from the route_lptr.						*/
	for (i = former_index; i < op_prg_list_size (route_lptr); i++)
		{
		changed_route_ptr = (IgrpT_Route *) op_prg_list_access (route_lptr, i);

		/* Make sure that this route actually has a valid event handle.	*/
		if (op_ev_valid (changed_route_ptr->timeout_timer) == OPC_FALSE)
			continue;

		/* Loop through all of the active events to find the one belonging to this route.	*/
		for (j = 0; j < op_prg_list_size (active_event_lptr); j++)
			{
			event_ptr = (IgrpT_Active_Event *) op_prg_list_access (active_event_lptr, j);
			if (op_ev_valid (*(event_ptr->event_handle_ptr)) == OPC_TRUE)
				{
				if (op_ev_equal (changed_route_ptr->timeout_timer, *(event_ptr->event_handle_ptr)))
					{
					op_ici_attr_get (event_ptr->ici_ptr, "route_index", &changed_index);
					op_ici_attr_set (event_ptr->ici_ptr, "route_index", (changed_index - 1));
					}
				}
			}
		}

	ip_address_destroy (route_ptr->next_net_addr);
	route_ptr->metric = OPC_DBL_INFINITY;
	op_prg_mem_free (route_ptr);

	FOUT;
	}

static int
igrp_dest_route_find (List* route_lptr, IpT_Address ip_addr, IgrpT_Route** route_pptr)
	{
	int				i;

    /** This function takes a list of routes and returns the index of	**/
	/** the route whose next net will contain the passed in address. 	**/
	/** Also, if it find the route, it fills the route_pptr.			**/
	/** If no match is found then IGRPC_NO_ROUTE_CODE is passed back.	**/
	FIN (igrp_dest_route_ind (route_lptr, ip_addr, route_pptr));

	(*route_pptr) = OPC_NIL;

	for (i = 0; i < op_prg_list_size (route_lptr); i++)
		{
		(*route_pptr) = ((IgrpT_Route *) op_prg_list_access (route_lptr, i));
		if (ip_address_equal ((*route_pptr)->next_net_addr, ip_addr))
			FRET (i);
		}

	FRET (IGRPC_NO_ROUTE_CODE);
	}


/** Required table lookup callbacks.	**/

static int
igrp_rte_dest_fast_addr_get (IgrpT_Rte_Table_Ptr rte_table, IpT_Address dest_addr)
	{
	int						dest_index;
	IgrpT_Destination**		dest_ptr_array;

	/** Returns a fast address for a given destination in the routing table. 	**/
	FIN (igrp_rte_route_fast_addr_get (rte_table, dest_addr));

	/* Create a reference to the array of routing table entries.				*/
	dest_ptr_array = rte_table->dest_ptr_array;	

	/* Loop through all the entries to figure out the destination of interest.	*/
	for (dest_index = 0; dest_index < number_rte_table_entries; dest_index++)
		{
		if (ip_address_equal (dest_addr, dest_ptr_array [dest_index]->dest_net_addr))
			{
			/* This is the network of interest - retrun the fast address.		*/
			FRET (dest_index);
			}
		}

	/* None found, so return an invalid fast address.							*/
	FRET (IPC_FAST_ADDR_INVALID);
	}

/** Used in INIT_RTE state.	**/

static IgrpT_Rte_Table_Ptr
igrp_rte_table_create (void)
    {
    int						i;
    IgrpT_Rte_Table_Ptr		rte_table;
    
    /** Creates the IGRP routing table maintained by the surrounding node.	**/ 
    FIN (igrp_rte_table_create ());
    
    /* Allocate memory for the route entry pointers. */
    rte_table = (IgrpT_Rte_Table_Ptr) op_prg_mem_alloc (sizeof (IgrpT_Rte_Table));
    rte_table->num_entries = number_rte_table_entries;
	rte_table->admin      = admin_distance;
	rte_table->routeproc_id = igrp_unique_proc_id;
    rte_table->dest_ptr_array = (IgrpT_Destination **) op_prg_mem_alloc (number_rte_table_entries * sizeof (IgrpT_Destination *));
    
#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("per_prefix_distance"))
		op_prg_odb_print_major ("Parsing per-prefix distance info in IGRP", OPC_NIL);
#endif

	/* Parse the per prefix administrative weight information,		*/
	/* form an array and store it on per-process basis				*/ 
	rte_table->igrp_per_prefix_distance_array_pptr =
								ip_rte_support_per_prefix_admin_weights_parse (igrp_my_proc_params_objid, 
																				ip_module_data_ptr,
																				&(rte_table->igrp_per_prefix_distance_array_size));

    for (i = 0; i < number_rte_table_entries; i++)
		{
		/* Allocate memory for each route entry.	*/
		rte_table->dest_ptr_array [i] = (IgrpT_Destination *) op_prg_mem_alloc (sizeof (IgrpT_Destination));
	
		/* Initialize the destination network address to invalid	*/
		rte_table->dest_ptr_array [i]->dest_net_addr = IPC_ADDR_INVALID;

		/* Initialize that this destination has not been learnt-off yet.	*/
		rte_table->dest_ptr_array [i]->learnt_from = IgrpC_Net_Unknown;

		/* Initialize the valid bit to OPC_FALSE meaning that no route exists to the given destination. */
		rte_table->dest_ptr_array [i]->valid = OPC_FALSE;
	
		/* Initialize the holddown bit to OPC_FALSE. */
		rte_table->dest_ptr_array [i]->holddown = OPC_FALSE;

		/* Initialize the route list to empty.	*/
		rte_table->dest_ptr_array [i]->route_lptr = op_prg_list_create ();
		}
    
    FRET (rte_table);
    }


/** Used in RESPONSE state.	**/

static void
igrp_rte_route_update (IgrpT_Rte_Table_Ptr rte_table, int ip_internal_addr, IpT_Address src_addr,
	IgrpT_Rte_Update* update_ptr, int intf_index)
    {
    IgrpT_Destination**		dest_ptr_array;
    IgrpT_Destination*		dest_ptr;
    IgrpT_Route *			route_ptr;
    int						route_index;
	IpT_Port_Info			port_info;
	
	IpT_Cmn_Rte_Table* 		ip_rte_table_ptr;
	IpT_Rte_Proc_Id 		igrp_id;
	int						admin_dist;
		

    /** This function is used to add new route entries to the IGRP routing table.	**/
    /** This function assumes that a valid destination network entry already exists	**/
	/** for the destination network address, and that the new route's metrics are	**/
	/** within the variance. Also, the destination should not be in holddown. If	**/
	/** the same route that is in the update already exists for the destination,	**/
	/** then the metrics are updated. If not, the route is added. The new best		**/
	/** metric is recomputed, and if this results in an old route falling outside	**/
	/** the variance, it is removed. The timers for the destination and the route	**/
	/** are restarted.																**/
    FIN (igrp_rte_route_update (rte_table, ip_internal_addr, dest_addr, update_ptr));
    
    /* Create a reference to the array of routing table.	*/
    dest_ptr_array = rte_table->dest_ptr_array;
    
    /* Get the destination information						*/
    dest_ptr = dest_ptr_array [ip_internal_addr];
 
    /* See if we can find a route with the same next hop.	*/
    for (route_index = 0; route_index < op_prg_list_size (dest_ptr->route_lptr); route_index++)
		{
		/* Access the i_th route from the list of routes for this dest network.		*/
		route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, route_index);
	
		/* If the next net contains the src address, it means that					*/
		/* there exists an entry for this route and that it should be updated.		*/
		if (ip_address_equal (route_ptr->next_net_addr, src_addr))
			{
			/* We already have an entry for this route. We just need to update the	*/
			/* metric. This also handles recomputing best metric for the dest		*/
			/* and removing those routes that are now above the variance.			*/
			igrp_route_metric_update (rte_table, ip_internal_addr, route_ptr, update_ptr);
			}
		}

	/* The igrp_route_metric_update function may remove some routes with high 		*/
	/* metric values. As a result, the list position of the route whose timers need	*/
	/* to be initialized will change. Loop over the route list for this destination	*/
	/* again, find the route whose metric was updated, and initialize the associated*/
	/* timers.																		*/		
    for (route_index = 0; route_index < op_prg_list_size (dest_ptr->route_lptr); route_index++)
		{
		/* Access the i_th route from the list of routes for this dest network.		*/
		route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, route_index);
	
		/* If the next net contains the src address, it means that					*/
		/* there exists an entry for this route and that it should be updated.		*/
		if (ip_address_equal (route_ptr->next_net_addr, src_addr))
			{
			/* Now we need to restart both timers since we've made an update.		*/
			igrp_rte_timers_initialize (ip_internal_addr, route_index);

			/* This marks the end of processing a route that was present. Exit.		*/
			FOUT;
			}
		}

	/* If we are here, we have a new route to this destination. Process accordingly.*/
    route_ptr = igrp_new_route_create ();
    route_ptr->next_net_addr = ip_address_copy (src_addr);
	route_ptr->out_intf_index = intf_index;
    op_prg_list_insert (dest_ptr->route_lptr, route_ptr, OPC_LISTPOS_TAIL);
    
    /* Now we have to set the route's new metric from the update.					*/
    igrp_route_metric_update (rte_table, ip_internal_addr, route_ptr, update_ptr);
	
	/* We must also add this new route to the IP Common Routing Table so it can be 	*/
	/* used to for routing purposes.												*/
	
    /* Set the port information to reach the next hop.		*/
	ip_rte_addr_local_network (route_ptr->next_net_addr, ip_module_data_ptr, OPC_NIL,
		&port_info, OPC_NIL);
	
	/* Cache to avoid compilation problems with macros and SVs.	*/
	ip_rte_table_ptr = ip_cmn_rte_table;
	igrp_id = igrp_unique_proc_id;
	admin_dist = admin_distance;
	
	Igrp_Support_Cmn_Rte_Table_Entry_Add (ip_rte_table_ptr,
					(void*) dest_ptr, dest_ptr->dest_net_addr, 
					ip_default_smask_create (dest_ptr->dest_net_addr),
					route_ptr->next_net_addr, port_info,
					(int) route_ptr->metric, igrp_id, admin_dist,
					route_table->igrp_per_prefix_distance_array_pptr,
					route_table->igrp_per_prefix_distance_array_size);
	
    /* And, finally, restart the dest and route timeout timers.						*/
	/* We know that the new route is the last one so we can figure out its index.	*/
    igrp_rte_timers_initialize (ip_internal_addr, (op_prg_list_size (dest_ptr->route_lptr) - 1));

    FOUT;
    }

static IgrpT_Destination*
igrp_rte_dest_create (IgrpT_Rte_Table_Ptr rte_table, IpT_Address src_addr, 
	int out_intf_index, IgrpT_Rte_Update* update_ptr)
	{
	IgrpT_Destination **		dest_ptr_array;
	IgrpT_Destination* 			dest_ptr;
	IgrpT_Route*				route_ptr;
	int							dest_fast_addr;

	/** Creates an entry for a new destination with a single route	**/
	/** specified by the update_ptr.								**/
	FIN (igrp_rte_dest_create (rte_table, src_addr, received_intf_addr, update_ptr));

	/* Create a reference to the array of routing table entries.	*/
	dest_ptr_array = rte_table->dest_ptr_array;

	/* Since this is a new entry, we need to determine what it's	*/
	/* fast addr should be.											*/
	dest_fast_addr = ip_rtab_network_convert (update_ptr->dest_net_addr);

	/* Obtain the actual entry for the new destination.				*/
	dest_ptr = dest_ptr_array [dest_fast_addr];
    
	/* Fill in the appropriate destination values.					*/
	dest_ptr->valid         = OPC_TRUE;
	dest_ptr->dest_net_addr = ip_address_copy (update_ptr->dest_net_addr);
	dest_ptr->holddown      = OPC_FALSE;
	dest_ptr->route_lptr    = op_prg_list_create ();
	dest_ptr->best_metric   = IGRPC_METRIC_INFINITY;

	/* Allocate a new route (the first) for this destination.		*/
	route_ptr = igrp_new_route_create ();

	/* Update the network that can be reached and the interface to	*/
	/* use to send traffic to that network.							*/
	route_ptr->next_net_addr = ip_address_copy (src_addr);
	route_ptr->out_intf_index   = out_intf_index;
	op_prg_list_insert (dest_ptr->route_lptr, route_ptr, OPC_LISTPOS_TAIL);
    
	/* Update the metric parameters (BW, delay, reliability etc)	*/
	/* for new route and compute the resultant metric.				*/
	igrp_route_metric_parameters_update (route_ptr, update_ptr);
	
    /* Store the computed metric as destination's best metric */
	/* as this is the first route learnt for this destination.*/
	dest_ptr->best_metric = route_ptr->metric;
	
	/* And, finally, restart the dest and route timeout timers.		*/
	/* We pass in "0" as the route_index because we know that there	*/
	/* is only one route in the destination's list of routes.       */
	igrp_rte_timers_initialize (dest_fast_addr, 0);

	FRET (dest_ptr);
	}

/** Used in OUTPUT state.	**/
	
static Packet*
igrp_rte_message_create (IgrpT_Rte_Update_Set **igrp_update_set_pptr)
	{
	Packet*		pkptr;
	
	/** This function is used to create a igrp message and the	**/
	/**	underlying data structures.								**/
	FIN (igrp_rte_message_create (igrp_update_set_pptr));

	/* Crete a new IGRP routing message.						*/
   	pkptr = op_pk_create_fmt ("igrp_message");
	
	/* The command field should indicate it this is an update.	*/
	op_pk_nfd_set (pkptr, "command", IGRPC_COMMAND_UPDATE);

	/* Allocate memory for the maximum possible number of		*/
	/* updates per IGRP message, as the exact number is not		*/
	/* known at this point.										*/
	(*igrp_update_set_pptr) = igrp_rte_update_set_create (IGRPC_MAX_NUM_UPDATES);

	FRET (pkptr);
	}

static void
igrp_rte_message_send (int num_rte_entries, IgrpT_Rte_Table_Ptr *rte_table, int intf_index,
	IgrpT_Interface_Info* igrp_intf_info_ptr, int sec_addr_index)
    {
	IpT_Interface_Info*		intf_ptr;
    Packet*					pkptr;
    int						i;
	int						rte_update_index;
	int						update_index;
	int						num_routes;
	int						route_counter;
    IgrpT_Rte_Update_Set*	igrp_rte_update_set_ptr;
    IgrpT_Rte_Update_Set*	igrp_rte_temp_set_ptr;
    IgrpT_Destination**		dest_ptr_array;
    IgrpT_Destination*		dest_ptr;
    IgrpT_Route				*best_route_ptr, *temp_route_ptr;
    IpT_Address				pk_dest_addr;
	IpT_Acl_Pre_Override	acl_override;
	IpT_Address_Range*		addr_range_ptr;
	IpT_Address				major_net_addr;
    
    /** This function is used to fill the fields of a igrp routing message and	**/
	/** send it (algorithm from Fig. 7, "An Introduction to IGRP", Figure 7.)	**/
    FIN (igrp_rte_message_send (num_rte_entries, rte_table, intf_ptr, igrp_intf_info_ptr, sec_addr_index));
    
	/* Get a pointer to the IP interface info of the interface.					*/
	intf_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, intf_index);

	/* Get the address range of the specified secondary address.				*/
	addr_range_ptr = ip_rte_intf_secondary_addr_range_get (intf_ptr, sec_addr_index);

	/* Get the major network address of the secondary address from which this	*/
	/* update is being sourced.													*/
	major_net_addr = igrp_major_net_address (ip_rte_intf_secondary_addr_get (intf_ptr, sec_addr_index));

	/* If this update message is being sourced from a secondary address			*/
	/* and the major network addresses of this secondary address is the same	*/
	/* as that of the primary and split horizon is enabled, do not send any		*/
	/* updates at all. Currently we assume that split horizon is always enabled.*/
	/* Note that for secondary addresses, the sec_addr_index will be a value	*/
	/* other than -1.															*/
	if ((-1 != sec_addr_index) &&
		(ip_address_equal (igrp_major_net_address (ip_rte_intf_addr_get (intf_ptr)), major_net_addr)))
		{
		FOUT;
		}

    /* Create reference to entry array.		*/
    dest_ptr_array = (*rte_table)->dest_ptr_array;
    
    /* Create the first igrp message.		*/
    pkptr = (Packet *) igrp_rte_message_create (&igrp_rte_temp_set_ptr);
    
    /* Initialize the update index to 0.	*/
    rte_update_index = 0;

	/* A broadcast on this interface required to create a broadcast			*/
	/* address using the interface address assignments.						*/
    pk_dest_addr = ip_address_node_broadcast_create (addr_range_ptr->address,
		addr_range_ptr->subnet_mask);
    
    /* Loop through the routing table to find out the entries to be sent.	*/
    for (i = 0; i < num_rte_entries; i++)
		{
		/* Dereference the destination information.	*/
		dest_ptr = dest_ptr_array [i];
	
		/* For any update, only the routes that are valid should be sent.	*/
		/* Note that, at initialization, all possible destination networks	*/
		/* are put in the "destination_array" -- then as each network is	*/
		/* learned, it's "valid" flag is set. An unset "valid" flag			*/
		/* indicates that this node has not learn about that network.		*/
		if (dest_ptr->valid == OPC_FALSE)
			{
	    	continue;
			}
		
		/* If this interface is being sourced from a secondary address, 	*/
		/* advertise this route only if its major network address is the	*/
		/* same as that of the secondary address.							*/
		if ((-1 != sec_addr_index) &&
			(! ip_address_equal (igrp_major_net_address (dest_ptr->dest_net_addr), major_net_addr)))
			{
			/* Do not advertise this route.									*/
			continue;
			}

		/* Determine if this route advertisement passes the filters	*/
		/* for this interface if any filters have been configured	*/
		if (igrp_intf_info_ptr->filter_ptr != OPC_NIL)
			{
			if (Ip_Acl_Apply_Route (igrp_intf_info_ptr->filter_ptr->pre_filter_out,
				dest_ptr->dest_net_addr, ip_default_smask_create (dest_ptr->dest_net_addr), &acl_override) == OPC_FALSE)
				continue;
			}
		
		/* Obtain total number of known routes to get to the destination.	*/
		num_routes = op_prg_list_size (dest_ptr->route_lptr);
		
		/* If we're in holddown or just have no entries yet then we want to	*/
		/* send a "poison" update for this destination.						*/
		if ((dest_ptr->holddown == OPC_TRUE) || (num_routes == 0))
			{
			/* Set the fields of the update.								*/
			igrp_rte_temp_set_ptr->update_array [rte_update_index].dest_net_addr = ip_address_copy (dest_ptr->dest_net_addr);

			/* Use a load of 256 to indicate that the metric is infinity.	*/
			igrp_rte_temp_set_ptr->update_array [rte_update_index].load = 256;
			}
		else
			{
			/* Initialize the best_route_ptr to OPC_NIL.							*/
			best_route_ptr = OPC_NIL;

			/* Get the route with the best metric.							*/
			for (route_counter = 0; route_counter < num_routes; route_counter++)
	    		{
				/* Obatin the i_th route.									*/
		    	temp_route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, route_counter);

				/* Check the route's metric against the best metric known.	*/
	    		if (temp_route_ptr->metric == dest_ptr->best_metric)
					{
					/* Found it -- this is route to advertize.				*/
					best_route_ptr = temp_route_ptr;
					break;
					}
				}
			/* Make sure that we found the best route. In cases where the	*/
			/* k coefficients or the redistribution metric values are set to*/
			/* illegal values, It is possible that we might not find a		*/
			/* match. This occurs because the metric ends up being NaN. 	*/
			/* Ignore such entries.											*/
			if (OPC_NIL == best_route_ptr)
				{
				/* Print out a log message.									*/
				igrp_invalid_metric_for_route_log_write (dest_ptr->dest_net_addr);
				continue;
				}

			/* Apply "Split horizon" -- do not advertise if this route was	*/
			/* learned from this interface.									*/

			/* If the next hop address belongs to the same network as the	*/
			/* interface on which the update is being sent, skip this entry	*/
			if (best_route_ptr->out_intf_index == intf_index)
				{
				/* Skip this entry.											*/
				continue;
				}
			
			/* Set the fields of the update. */
			igrp_rte_temp_set_ptr->update_array [rte_update_index].dest_net_addr = ip_address_copy (dest_ptr->dest_net_addr);
			igrp_rte_temp_set_ptr->update_array [rte_update_index].delay         = best_route_ptr->delay;	
			igrp_rte_temp_set_ptr->update_array [rte_update_index].bandwidth     = best_route_ptr->bandwidth;
			igrp_rte_temp_set_ptr->update_array [rte_update_index].mtu           = intf_ptr->mtu;
			igrp_rte_temp_set_ptr->update_array [rte_update_index].reliability   = best_route_ptr->reliability;
			igrp_rte_temp_set_ptr->update_array [rte_update_index].load          = (ip_rte_intf_load_bps_get (intf_ptr)/ip_rte_intf_link_bandwidth_get (intf_ptr)) * 255;
			igrp_rte_temp_set_ptr->update_array [rte_update_index].hopcount      = best_route_ptr->hopcount;
	        }

		/* Increment the update index. Note that the maximum number of		*/
		/* routes that can be sent in a single message is			 		*/
		/* IGRPC_MAX_NUM_UPDATES.											*/
		rte_update_index++;
	
		/* If the update index is IGRPC_MAX_NUM_UPDATES, send out the		*/
		/* message and start a new one.										*/
		if (rte_update_index == IGRPC_MAX_NUM_UPDATES)
	    	{
		    /* The temporary array has the maximum number of elements, so	*/
			/* it can be sent out. Send out the message; create a new one.	*/
	    	op_pk_nfd_set (pkptr, "routing information", igrp_rte_temp_set_ptr, 
				igrp_rte_update_set_copy_create, igrp_rte_update_set_destroy, 
				sizeof (IgrpT_Rte_Update_Set));
	    
		    /* Adjust the size of the message.								*/
		    op_pk_bulk_size_set (pkptr, (rte_update_index * IGRPC_RTE_UPDATE_SIZE));
	    
		    /* Send out the packet. Make sure we use the appropriate		*/
			/* secondary address as the source address.						*/
		    igrp_pk_send (pkptr, ip_address_copy (pk_dest_addr), addr_range_ptr->address);
	    
		    /* Create a new message only if necessary (i.e., when there		*/
			/* are more routing table entries that potentially to be sent.)	*/
		    if (i < (num_rte_entries - 1))
				{
				pkptr = (Packet*) igrp_rte_message_create (&igrp_rte_temp_set_ptr);
				}
		    else
				{
				/* No more routing table entries need to be sent.			*/
				pkptr = OPC_NIL;
				}
	    
		    /* Re-initialize update index to "0".							*/
		    rte_update_index = 0;
	    	} 
        }	
    
    /* Send out a igrp message if it contains at least one entry.			*/
    if (rte_update_index != 0)
		{
		/* As the temporary array has the maximum number of updates			*/
		/* allocated, which might not be all filled in, create a new array	*/
		/* with just the required number of entries.						*/
		igrp_rte_update_set_ptr = igrp_rte_update_set_create (rte_update_index);
	
		/* Copy all the updates that are filled in from the temporary array. */
		for (update_index = 0; update_index < rte_update_index; update_index++)
	    	{
		    igrp_rte_update_set_ptr->update_array [update_index].dest_net_addr = ip_address_copy (igrp_rte_temp_set_ptr->update_array [update_index].dest_net_addr);
		    igrp_rte_update_set_ptr->update_array [update_index].delay         = igrp_rte_temp_set_ptr->update_array [update_index].delay;	
		    igrp_rte_update_set_ptr->update_array [update_index].bandwidth     = igrp_rte_temp_set_ptr->update_array [update_index].bandwidth;	
		    igrp_rte_update_set_ptr->update_array [update_index].mtu           = igrp_rte_temp_set_ptr->update_array [update_index].mtu;	
		    igrp_rte_update_set_ptr->update_array [update_index].reliability   = igrp_rte_temp_set_ptr->update_array [update_index].reliability;	
		    igrp_rte_update_set_ptr->update_array [update_index].load          = igrp_rte_temp_set_ptr->update_array [update_index].load;	
		    igrp_rte_update_set_ptr->update_array [update_index].hopcount      = igrp_rte_temp_set_ptr->update_array [update_index].hopcount;	
	   		}	
	
		/* Set the routing info in the outgoing routing update message.		*/
		op_pk_nfd_set (pkptr, "routing information", igrp_rte_update_set_ptr, 
	    	igrp_rte_update_set_copy_create, igrp_rte_update_set_destroy, 
	    	sizeof (IgrpT_Rte_Update_Set));
	
		/* Adjust the size of the message (based on the number of routes	*/
		/* that are being advertized.)										*/
		op_pk_bulk_size_set (pkptr, (rte_update_index * IGRPC_RTE_UPDATE_SIZE));
	
		/* Send out the packet. */
		igrp_pk_send (pkptr, ip_address_copy (pk_dest_addr), addr_range_ptr->address);
	
		/* Deallocate the memory for the temporary array as it is no longer needed. */
		igrp_rte_update_set_destroy (igrp_rte_temp_set_ptr);
		}

    else if (pkptr != OPC_NIL)
		{
		/* Destroy the message created as it contains no routing updates.	*/
		op_pk_destroy (pkptr);
		}
        
    /* Deallocate the memory allocated for the dest_addr object.			*/
    ip_address_destroy (dest_addr);
    
    FOUT;
    }

static void
igrp_rte_message_broadcast (int num_rte_entries, IgrpT_Rte_Table_Ptr* rte_table_ptr)
    {
    int 						i, num_interfaces;
    IpT_Interface_Info *		intf_ptr;
	IgrpT_Interface_Info*		igrp_intf_info_ptr;
	int							jth_2ndary_addr;
    
    /** This function is used to broadcast an IGRP message to each of the	**/
	/** directly connected networks.										**/
    FIN (igrp_rte_message_broadcast (num_rte_entries, rte_table_ptr));

	/* How many total IP interfaces does the surrounding node specifes?		*/
	num_interfaces = ip_rte_num_interfaces_get (ip_module_data_ptr);

    /* Generate an update message and send it on each of the interfaces.	*/
    for (i = 0; i < num_interfaces; i++)
		{
		/* Obtain the i_th IP interface entry information.					*/
		intf_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, i);
		
		/* Get the IGRP interface information for this IP interface	*/
		igrp_intf_info_ptr = &(igrp_intf_table.intf_info_array [i]);

		/* Perform the broadcast only if this interface has been configured	*/
		/* to run IGRP and the interface is not silent.						*/
		if (IgrpC_Mode_Listen_Send == igrp_intf_table.intf_info_array[i].operational_mode)
			{
			/* The interface is  in listenand send mode.					*/
		
			/* Send an update message containing all the routing information*/
			/* on the primary and secondary addresses.						*/
			for (jth_2ndary_addr = -1; 
				 jth_2ndary_addr < ip_rte_intf_num_secondary_addresses_get (intf_ptr); 
				 jth_2ndary_addr ++)
				{
				igrp_rte_message_send (num_rte_entries, rte_table_ptr, i, igrp_intf_info_ptr, jth_2ndary_addr);
				}
			}
		}

    FOUT;
    }
	 
/** Useful auxiliary procedures.	**/

static void
igrp_rcvd_interface_metric_params_update (Ici* if_ici_ptr, int intf_index)
    {
	double							iface_speed;

	/** Updated interface related statistics used during metric			**/
	/** computation. The delay and bandwidth are calculated by			**/
	/** peforming a lookup in a global metric table.					**/
    FIN (igrp_rcvd_interface_metric_params_update (if_ici_ptr, pkptr));

	/* Determine the interface speed (i.e., the data rate at which		*/
	/* traffic may be sent from this interface.							*/
	op_ici_attr_get (if_ici_ptr, "iface_speed", &iface_speed);
	
	interface_delay = igrp_intf_table.intf_info_array[intf_index].delay;
		
	interface_bandwidth = IGRPC_BW_NORMALIZATION_FACTOR_KBPS / 
		ip_rte_intf_tbl_access (ip_module_data_ptr, intf_index)->user_metrics->bandwidth;
	
	/* Obtain the load from the ICI and scale it to IGRP standards.		*/
	op_ici_attr_get (if_ici_ptr, "iface_load", &interface_load);
	interface_load = (interface_load/iface_speed) * 255.0;

	/* Obtain the reliability from the ICI and scale it to IGRP standards.	*/
	op_ici_attr_get (if_ici_ptr, "iface_reliability", &interface_reliability);
	interface_reliability = interface_reliability * 255;

	/* Determine the maximum amount of unfragmented data that this interface.	*/
	op_ici_attr_get (if_ici_ptr, "iface_mtu", &interface_mtu);

	FOUT;
    }

static void
igrp_direct_conn_interface_metric_params_update (IpT_Interface_Info* ip_iface_elem_ptr, 
	IgrpT_Route* route_ptr, int intf_index)
	{
	FIN (igrp_direct_conn_interface_metric_params_update (ip_iface_elem_ptr, route_ptr, intf_index));
	
	/* Compute delay and bandwidth based on the interface speed (data 	*/
	/* rate).															*/
	interface_delay =  igrp_intf_table.intf_info_array [intf_index].delay;
		
	if (ip_rte_intf_is_loopback (ip_iface_elem_ptr) == OPC_FALSE)
		{
		/* Obtain bandwidth value. This value is in kbps, 	*/
		/* so it has to be normalized by 10000000.0			*/
		interface_bandwidth 	=  (1.0/ip_iface_elem_ptr->user_metrics->bandwidth) * IGRPC_BW_NORMALIZATION_FACTOR_KBPS;
		
		/* Obtain the load and the reliability from the IP interface info	*/
		/* pointer and scale it to EIGRP standards.							*/
		interface_load 			= (double) ip_iface_elem_ptr->user_metrics->load;
		interface_reliability 	= (double) ip_iface_elem_ptr->user_metrics->reliability;
		}
	else
		{
		interface_bandwidth		= IGRPC_BW_NORMALIZATION_FACTOR_KBPS/IGRPC_LOOPBACK_IFACE_BANDWIDTH;
		interface_load 			= 255;
		interface_reliability 	= 255;
		}
	
	/* Store the metric components also in the route record, since we	*/
	/* will pass this information to our neighbors when sending updates.*/
	route_ptr->delay       = interface_delay;
	route_ptr->bandwidth   = interface_bandwidth;
	route_ptr->mtu         = ip_iface_elem_ptr->mtu;
	route_ptr->reliability = interface_reliability;
	route_ptr->load        = interface_load;
	
	FOUT;
	}


static void
igrp_delay_from_iface_speed_compute (double iface_speed, double* delay_ptr)
	{
	int				i_th_entry;

	/** Determines the interface delay and interface bandwidth (inverse	**/
	/** bandwidth) based on the interface speed. The delay is computed	**/
	/** based on a lookup performed on a global table to contain delay	**/
	/** specifications for various network type. At the time of			**/
	/** creating this table, bandwidth has already been computed and	**/
	/** for later reference. NOTE that this table is already sorted		**/
	/** to be in the decreasing order to the interface speeds.			**/
	FIN (igrp_delay_iface_speed_compute (iface_speed, delay_ptr));

	/* Based on the interface speed, figure out the entry in the table	*/
	/* with the closest matching media speed (if an exact match is not	*/
	/* available, then the closest lower end value is chosen.)			*/

	/* Check the two extreme cases first:								*/
	if (iface_speed >= igrp_metric_component_table [0].media_speed)
		{
		/* 1. The input interface speed is greater than the first		*/
		/*    entry in the global table -- we simply use the delay		*/
		/*    and bandwidth associated with the first entry.			*/
		*delay_ptr = igrp_metric_component_table [0].delay;
		
		FOUT;
		}

	else if (iface_speed <= igrp_metric_component_table [igrp_metric_component_table_size-1].media_speed)
		{
		/* 2. The input interface speed is lower than the last entry	*/
		/*    in the global table -- we simply use the delay and		*/
		/*    bandwidth associated with the last entry.					*/
		*delay_ptr = igrp_metric_component_table [igrp_metric_component_table_size-1].delay;
		FOUT;
		}
	else
		{
		/* Loop through rest of the entries to find a best match.		*/
		for (i_th_entry = 1; i_th_entry < igrp_metric_component_table_size-1; i_th_entry++)
			{
			/* Check for interface speed match.							*/
			if (iface_speed >= igrp_metric_component_table [i_th_entry].media_speed)
				{
				/* This is the best match.								*/
				*delay_ptr = igrp_metric_component_table [i_th_entry].delay;

				FOUT;
				}
			}
		}
	}

static IgrpT_Route*
igrp_new_route_create (void)
	{
	IgrpT_Route*	route_ptr;

	/** This function allocates memory for a new route and initializes	**/
	/** all of its fields but the IP address and timers.				**/
	FIN (igrp_new_route_create ());

	/* Allocate memory to contain information about a route.			*/
	route_ptr = (IgrpT_Route *) op_prg_mem_alloc (sizeof (IgrpT_Route));

	/* Initialize the route entry fields.	*/
	route_ptr->metric 		= 0;
	route_ptr->delay 		= 0;
	route_ptr->bandwidth 	= 0;
	route_ptr->mtu 			= 0;
	route_ptr->reliability 	= 255;
	route_ptr->load 		= 0;
	route_ptr->hopcount		= 0;
	route_ptr->remote_metric = 0;

	FRET (route_ptr);
	}

static double
igrp_metric_compute (double delay, double bandwidth, double reliability, double load)
	{
	double				metric;

	/** This function calculated the IGRP metric based on the equation 	**/
	/** in Section 6.3 of "An Introduction to IGRP", assuming that the	**/
	/** vector of metrics passed in has already been updated. Note that	**/
	/** the default values for the constants used in the following		**/
	/** equations are: K1 = 1; K2 = 0; K3 = 1; K4 = 0; K5 = 0.			**/
	FIN (igrp_metric_compute (delay, bandwidth, reliability, load));
	
	/* If all component metrics are invalid, absolute metric is invalid	*/
	if ((delay == IpC_Invalid_Metric) &&
		(bandwidth == IpC_Invalid_Metric) &&
		(reliability == IpC_Invalid_Metric) &&
		(load == IpC_Invalid_Metric))
		{ 
		FRET (IpC_Invalid_Metric);
		}	
	
	/* Bandwidth is stored as a double. However, in metric calculation only its	*/
	/* integer part is used. Thus for metric calculation get an integer part.	*/
	bandwidth = floor (bandwidth);
    
	/* A load of 256 indicates that the metric should be set to infinity.	*/
	if (load == 256)
		{
		metric = IGRPC_METRIC_INFINITY;
		}
	else if (bandwidth >= IGRPC_METRIC_INFINITY)
		{
		metric = IGRPC_METRIC_INFINITY;
		}
	/* If K5 is 0, we leave out the reliability term.	*/
	else if (K5 == 0)
		{
		metric = ((K1 * bandwidth) + ((K2 * bandwidth) / (256 - load)) + (K3 * delay));
		}
	else if (reliability == 0)
		{
		metric = IGRPC_METRIC_INFINITY;
		}
	else
		{
		metric = (((K1 * bandwidth) + ((K2 * bandwidth) / (256 - load)) + (K3 * delay)) * (K5 / (reliability + K4)));
		}

	FRET (metric);
	}

static double
igrp_new_metric_compute (double delay, double bandwidth, double reliability, double load)
	{
	double			new_delay, new_bandwidth, new_reliability, new_load;
	double			new_metric;

	/** This function takes the vector of metrics, and using the interface	**/
	/** information, updates the values and calculates a new new metric.	**/
	/** It is based on Figure 8 in "An Introduction to IGRP" by Charles		**/
	/** Hendrick in the document updated on 08/22/91.						**/
	FIN (igrp_new_metric_compute (delay, bandwidth, reliability, load));

	/* Recompute the metric calculation components. Delay is computed as	*/
	/* the sum of delay from the packet (i.e., until previous hop) plus		*/
	/* the interface delay.													*/
	new_delay = delay + interface_delay;

	/* Note that bandwidth is stored in an inverse form. So we compute the	*/
	/* new composite bandwidth as the maximum of the bandwidth from the		*/
	/* packet (i.e., what the router at the previous hop computed) plus		*/
	/* the interface bandwidth on which this routing update was received.	*/
	new_bandwidth = MAX (bandwidth, interface_bandwidth);

	/* Reliability is measured as the most unreliable link in the route		*/
	/* path -- so it is the minimum of the reliability until the previous	*/
	/* hop and the interface reliability.									*/
	new_reliability = MIN (reliability, interface_reliability);

	/* Likewise, load is measured as the most heavily used link in route	*/
	/* path -- so it is the maximum of the occupancy until the previous hop	*/
	/* and the load of the interface on which this update was received.		*/
	new_load = MAX (load, interface_load);

	/* Recalculate the new metric based on the newly computed components.	*/
	new_metric = igrp_metric_compute (new_delay, new_bandwidth, new_reliability, new_load);

	/* Return the newly computed metric.	*/
	FRET (new_metric);
	}

static void
igrp_route_metric_update (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, 
	IgrpT_Route* route_ptr, IgrpT_Rte_Update* update_ptr)
	{
	int						i_th_route;
	IgrpT_Destination**		dest_ptr_array;
	IgrpT_Destination*		dest_ptr;
	double					pre_metric;
	IpT_Port_Info			port_info;

	/** This function updates the metrics for a route based on the received	**/
	/** updates, recalculates the best metric for the destination, and then	**/
	/** deletes any metrics if they're now outside of the variance.			**/
	/** Assumes that the new metric is not outside the variance already.	**/
	FIN (igrp_route_metric_update (rte_table, internal_ip_dest_addr, route_ptr, update_ptr));

	/* Create a reference to the array of routing table entries.			*/
	dest_ptr_array = rte_table->dest_ptr_array;	
	dest_ptr = dest_ptr_array [internal_ip_dest_addr];

	/* Store the current metric for comparison after update */
	pre_metric = route_ptr->metric;
	
	/* Update the metric parameters (BW, delay, reliability etc) for new route */
	igrp_route_metric_parameters_update (route_ptr, update_ptr);
	
	/* If the metric did not change, exit out of the function				*/
	if (route_ptr->metric == pre_metric)
		{
		FOUT;
		}

	/* We also need to update the entry in the IP Common Route Table 		*/

	/* Since we are not updating the next hop, intitialize the port_info	*/
	/* to an invalid value. It will not be used.							*/
	port_info = ip_rte_port_info_create (IPC_INTF_INDEX_INVALID, OPC_NIL);
	Ip_Cmn_Rte_Table_Entry_Update (ip_cmn_rte_table, dest_ptr->dest_net_addr,
		ip_default_smask_create (dest_ptr->dest_net_addr),
		route_ptr->next_net_addr, igrp_unique_proc_id, IPC_ADDR_INVALID, port_info,
		route_ptr->metric, dest_ptr);

	/* If the new metric is better than the old one, then we set the best	*/
	/* metric as the metric of the new route that was just learned. In		*/
	/* addition, check all the routes for this deatination and remove the	*/
	/* routes that are greater than the metric variability that this router	*/
	/* alloes (computed as "metric*variance").								*/
	if (route_ptr->metric < dest_ptr->best_metric)
		{
		/* New metric is better than the existing best metric. Set the		*/
		/* best metric as the new route metric.								*/
		dest_ptr->best_metric = route_ptr->metric;

		/* Loop thorugh all the routes mainatined for this destination and	*/
		/* remove routes that do not fall within allowed metric variance.	*/
		for (i_th_route = 0; i_th_route < op_prg_list_size (dest_ptr->route_lptr);)
			{
			/* Access the i_th route maintained for destination.			*/
			route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, i_th_route);

			/* If the metric does not fall in the allowed variance, remove	*/
			/* it, else move on to the next route.							*/
			if (route_ptr->metric > (dest_ptr->best_metric * variance))
				igrp_rte_route_remove (rte_table, internal_ip_dest_addr, i_th_route);
			else
				i_th_route++;
			}
		}
	else if ((route_ptr->metric > dest_ptr->best_metric) && (dest_ptr->best_metric == pre_metric))
		{
		/* The former metric of the route is the same as the best metric	*/
		/* and it has now gone up. This does not necessarily mean that the	*/
		/* best metric needs to the updated (there might have been two		*/
		/* routes with the best metric). But call the function that will	*/
		/* update the best metric if necessary.								*/
		igrp_dest_best_metric_update (internal_ip_dest_addr);
		}

	FOUT;
	}

static void
igrp_dest_best_metric_update (int internal_ip_dest_addr)
	{
	IgrpT_Destination**		dest_ptr_array;
	IgrpT_Destination*		dest_ptr;
	IgrpT_Route*			route_ptr;
	int						i_th_route;

	/** This function recomputes the best_metric for the routes	**/
	/** to a specified destination.								**/

	FIN (igrp_dest_best_metric_update (internal_ip_dest_addr));

	/* Create a reference to the array of routing table entries.			*/
	dest_ptr_array = route_table->dest_ptr_array;	
	dest_ptr = dest_ptr_array [internal_ip_dest_addr];

	/* Handle the case where there are no routes to the destination	*/
	if (op_prg_list_size (dest_ptr->route_lptr) == 0)
		{
		dest_ptr->best_metric = IGRPC_METRIC_INFINITY;
		}
	else
		{
		/* Store the metric of the first route as the best metric.	*/
		/* It will be updated if necessary.							*/
		route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, OPC_LISTPOS_HEAD);
		dest_ptr->best_metric = route_ptr->metric;

		/* Loop through the rest of the routes and update the best	*/
		/* metric if we find a better route.						*/
		for (i_th_route = 1; i_th_route < op_prg_list_size (dest_ptr->route_lptr); i_th_route++)
			{
			/* Access the ith_route.								*/
			route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, i_th_route);

			/* Update the best metric if necessary					*/
			if (route_ptr->metric < dest_ptr->best_metric)
				{
				dest_ptr->best_metric = route_ptr->metric;
				}
			}
		}

	FOUT;
	}



static void
igrp_route_metric_parameters_update (IgrpT_Route* route_ptr, IgrpT_Rte_Update* update_ptr)
	{
	/** Update the metric parameters (BW, delay, reliability etc) for a given route **/
	/** and compute resultant metric.												**/
	FIN (igrp_route_metric_parameters_update (route_ptr, update_ptr));
	
	/* Update the delay as the sum of delay from the update (i.e., until	*/
	/* previous hop) plus the interface delay.								*/
	route_ptr->delay = update_ptr->delay + interface_delay;

	/* Note that bandwidth is stored in an inverse form. So we update the	*/
	/* bandwidth as the maximum of the bandwidth from the update (i.e.,		*/
	/* what the router at the previous hop computed) plus the interface		*/
	/* bandwidth on which this routing update was received.					*/
	route_ptr->bandwidth = MAX (update_ptr->bandwidth, interface_bandwidth);

	/* Reliability is updated to have the most unreliable link in the route	*/
	/* path -- so it is the minimum of the reliability until the previous	*/
	/* hop and the interface reliability.									*/
	route_ptr->reliability = MIN (update_ptr->reliability, interface_reliability);

	/* Likewise, load is updated based on the most heavily used link in the	*/
	/* path -- so it is the maximum of the occupancy until the previous hop	*/
	/* and the load of the interface on which this update was received.		*/
	route_ptr->load = MAX (update_ptr->load, interface_load);

	/* Update maximum transmission unit as the minimum of MTU contained in	*/
	/* the update packet (i.e., MTU till the previous hop) and the MTU		*/
	/* supported by the interfaceon which this update was received.			*/
	route_ptr->mtu = MIN (update_ptr->mtu, interface_mtu);

	/* Increment the hop count as the update has traversed another network.	*/
	route_ptr->hopcount = update_ptr->hopcount + 1;

	/* Recompute the remote metric (i.e., the metric maintained for this	*/
	/* route by th eprevious hop router) -- this can be computed based on	*/
	/* the metric component information contained in the update packet.		*/
	route_ptr->remote_metric = igrp_metric_compute (route_ptr->delay, 
		route_ptr->bandwidth, route_ptr->reliability, route_ptr->load);	

	/* Compute the metric as seen by this router -- this is based on the	*/
	/* updated values for th metric components computed above.				*/
	route_ptr->metric = igrp_metric_compute (route_ptr->delay, 
		route_ptr->bandwidth, route_ptr->reliability, route_ptr->load);
	
	FOUT;
	}
		
		
static Compcode
igrp_rte_dest_exists (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, IgrpT_Destination** rte_entry_ptr)
	{
	IgrpT_Destination**			dest_ptr_array;
    
	/** This function is used to determine whether a valid route the given	**/
	/** destination exists. If an invalid destination (i.e., its fast		**/
	/** address is passed), the function returns a failure indication.		**/
	FIN (igrp_rte_dest_exists (rte_table, internal_ip_dest_addr, rte_entry_ptr));
   
	/* Check for an invalid fast address.							*/
	if (internal_ip_dest_addr == IPC_FAST_ADDR_INVALID)
		{
		/* Return the NIL pointer as the given destination address	*/
		/* is invalid.												*/     
		(*rte_entry_ptr) = OPC_NIL;

		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Create a reference to the array of routing table entries. 	*/
	dest_ptr_array = rte_table->dest_ptr_array;	
 
	/* Check if a valid entry exists.								*/
	if (dest_ptr_array [internal_ip_dest_addr]->valid == OPC_TRUE)
		{
		/* A valid route to the destination exists. Return a		*/
		/* pointer to the route entry.								*/
		(*rte_entry_ptr) = (IgrpT_Destination*) dest_ptr_array [internal_ip_dest_addr];

		FRET (OPC_COMPCODE_SUCCESS);
		}
	else	
		{
		/* Return the NIL pointer as no route exists.				*/       
		(*rte_entry_ptr) = OPC_NIL;

		FRET (OPC_COMPCODE_FAILURE);
		}	
	}

static void
igrp_rte_route_remove (IgrpT_Rte_Table_Ptr rte_table, int internal_ip_dest_addr, int route_index)
	{
	IgrpT_Destination**		dest_ptr_array;
	IgrpT_Destination*		dest_ptr;
	IgrpT_Route*			route_ptr;

    /** Removes the specified route from the destination's list. Recomputes the	**/
    /** new best metric if routes remain, or starts the deletion process if 	**/
    /** there are no remaining routes.											**/
    FIN (igrp_rte_route_remove (dest_ptr, route_index));

    /* Create a reference to the array of routing table entries. */
    dest_ptr_array = rte_table->dest_ptr_array;	

    dest_ptr = dest_ptr_array [internal_ip_dest_addr];

    /* Remove the reference to the route from the list.	*/
    route_ptr = (IgrpT_Route *) op_prg_list_remove (dest_ptr->route_lptr, route_index);
    
    /* Determine if we have any routes to the destination left.	*/
    if (op_prg_list_size (dest_ptr->route_lptr) == 0)
		{
		/* Need to remove the lone route from the IP Common Route Table */
		Ip_Cmn_Rte_Table_Entry_Delete (ip_cmn_rte_table, dest_ptr->dest_net_addr,
					ip_default_smask_create (dest_ptr->dest_net_addr),
					route_ptr->next_net_addr, igrp_unique_proc_id);
		
		
		igrp_rte_deletion_process_start (&rte_table, internal_ip_dest_addr);
		}
    else
		{
		/* Otherwise, we need to see if we removed the best metric.	*/
		if (dest_ptr->best_metric == route_ptr->metric) 
	    	{
		    /* If so, we need to recompute the best metric.	*/
			igrp_dest_best_metric_update (internal_ip_dest_addr);

		    /* Fortunately, if we've removed the best metric, the new metric will be worse.	*/
		    /* This means that all of the routes whose metrics were within the variance before	*/
	    	/* we removed the best metric will still be within the new best metric variance, 	*/
	    	/* and so we don't need to worry about having to remove any other routes.		*/
	    	}
		
		/* If one of the routes was removed, we also need to remove the route entry from 	*/
		/* the IP Common Route Table so it will no longer be used for routing purposes.	  	*/
		/* If only one route is removed, we wait until the timers for the route expire 		*/
		/* before we delete the entire route from the IP Common Route Table.			 	*/
		Ip_Cmn_Rte_Table_Entry_Delete (ip_cmn_rte_table, dest_ptr->dest_net_addr,
					ip_default_smask_create (dest_ptr->dest_net_addr),
					route_ptr->next_net_addr, igrp_unique_proc_id);		
		
		}

    /* Free the memory used by the removed route.	*/
    igrp_route_free (route_ptr, route_index, dest_ptr->route_lptr);

    FOUT;
    }

static void
igrp_rte_deletion_process_start (IgrpT_Rte_Table_Ptr *rte_table_ptr, int dest_index)
    {
    int						route_counter;
    IgrpT_Destination **	dest_ptr_array;
    IgrpT_Destination *		dest_ptr;
    IgrpT_Route*			route_ptr;
	Ici*					timer_ici_ptr;

    /** This procedure is used to start the garbage collection process for a route. **/
    FIN (igrp_rte_deletion_process_start (rte_table_ptr, dest_index));
    
    /* Create reference to entry array. */
    dest_ptr_array = (*rte_table_ptr)->dest_ptr_array;

    dest_ptr = dest_ptr_array [dest_index];

    /* We need to remove all routes from the destination's list.	*/
    for (route_counter = 0; route_counter < op_prg_list_size (dest_ptr->route_lptr); route_counter++)
		{
		/* Remove the reference to the route from the list.	*/
		route_ptr = (IgrpT_Route *) op_prg_list_remove (dest_ptr->route_lptr, route_counter);
		
		/* Remove the Next Hop's from the IP Common Route Table */
		Ip_Cmn_Rte_Table_Entry_Delete (ip_cmn_rte_table, dest_ptr->dest_net_addr,
					ip_default_smask_create (dest_ptr->dest_net_addr),
					route_ptr->next_net_addr, igrp_unique_proc_id);

		/* Free the memory used by the route.	*/
		igrp_route_free (route_ptr, route_counter, dest_ptr->route_lptr);
		}

    /* We keep the flush timer for the destination going.	*/

	/* Create the timer interrupt ICI. Once the timer expires, this ICI will be destroyed.	*/
	timer_ici_ptr = op_ici_create ("igrp_timer");

    /* Start the holddown timer. */
    /* We need to install the ici with info about the destination.	*/
    op_ici_attr_set (timer_ici_ptr, "dest_index", dest_index);
    op_ici_attr_set (timer_ici_ptr, "route_index", IGRPC_NO_ROUTE_CODE);
    op_ici_install (timer_ici_ptr);

	/* Schedule holddown timer to indicate when the route expires. Don't schedule	*/
	/* if IGRP efficiency mode is "on" (indicated by an infinite timer value.)		*/
	if (holddown_val != IGRPC_TIMER_INFINITY)
	    dest_ptr->holddown_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_HOLDDOWN_VALUE, IGRPC_TIMER_CODE);
	
	/* Need to start the flush timer if it wasn't previously started. (Directly Connected Network) */
	if (!op_ev_valid (dest_ptr->flush_timer) && dest_ptr->valid == OPC_TRUE)
		{
		igrp_start_flush (dest_index);
		}
    
    /* Set the holddown flag. */
    dest_ptr->holddown = OPC_TRUE;
	
    /* Set the best metric of the destination to infinity. */
    dest_ptr->best_metric = IGRPC_METRIC_INFINITY;

    FOUT;
    }

static void
igrp_rte_timers_initialize (int dest_index, int route_index)
    {
    IgrpT_Destination*	dest_ptr;
    IgrpT_Route*		route_ptr;
	Ici*				flush_timer_ici_ptr;
	Ici*				timeout_timer_ici_ptr;

    /** This procedure is used to initialize the route 	**/
	/** timeout timer and flush timer. 					**/
    FIN (igrp_rte_timers_initialize (dest_index, route_index));
    
    dest_ptr = route_table->dest_ptr_array [dest_index];

    /* If the flush timer is currently set, cancel and re-start it.				*/
    /* Note that it should never be the holddown timer since we can't modify an	*/
    /* entry while it's in holddown.						*/
	igrp_timer_event_cancel (dest_ptr->flush_timer, active_event_lptr);

	/* Create the flush_timer interrupt ICI. Once the timer expires, this ICI will be destroyed.	*/
	flush_timer_ici_ptr = op_ici_create ("igrp_timer");

    /* We need to install the ici with info about the destination.	*/
    op_ici_attr_set (flush_timer_ici_ptr, "dest_index", dest_index);
    op_ici_attr_set (flush_timer_ici_ptr, "route_index", IGRPC_NO_ROUTE_CODE);
    op_ici_install (flush_timer_ici_ptr);

    /* Restart the flush timer -- don't schedule if IGRP efficiency mode	*/
	/* is "on" (indicated by an infinite timer value.)						*/
	if (flush_val != IGRPC_TIMER_INFINITY)
		dest_ptr->flush_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_FLUSH_VALUE, IGRPC_TIMER_CODE);

    route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, route_index);

    /* If the timeout_timer is currently set, cancel the timer and re-start the timeout timer. 	*/
	igrp_timer_event_cancel (route_ptr->timeout_timer, active_event_lptr);

	/* Create the timeout timer interrupt ICI. Once the timer expires, this ICI will be destroyed.	*/
	timeout_timer_ici_ptr = op_ici_create ("igrp_timer");

    /* We need to install the ici with info about the route.	*/
    op_ici_attr_set (timeout_timer_ici_ptr, "dest_index", dest_index);
    op_ici_attr_set (timeout_timer_ici_ptr, "route_index", route_index);
    op_ici_install (timeout_timer_ici_ptr);

    /* Restart the timeout timer -- don't schedule if IGRP efficiency mode	*/
	/* is "on" (indicated by an infinite timer value.)						*/
	if (timeout_val != IGRPC_TIMER_INFINITY)
		{
	    route_ptr->timeout_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_TIMEOUT_VALUE, IGRPC_TIMER_CODE);
		}
    FOUT;
    }

static void
igrp_route_list_free (List* route_lptr)
    {
    int				i;
    IgrpT_Route*	route_ptr;

    /** Frees the entire route list. Cancels all the timeout timers	**/
    FIN (igrp_route_list_free (route_lptr));

    for (i = 0; i < op_prg_list_size (route_lptr); i++)
		{
		route_ptr = (IgrpT_Route *) op_prg_list_access (route_lptr, i);

		igrp_route_free (route_ptr, i, route_lptr);
		}
	
    /* Don't free the memory allocated to the list descriptor.		*/

    FOUT;
    }


/** Packet send/receive procs.	**/

static Packet*
igrp_pk_receive (Ici* if_ici_ptr, IpT_Address* src_addr_ptr, IpT_Address* received_addr_ptr,
	int* received_intf_index_ptr)
    {
    Packet*				data_pkptr;
	double				pk_size;
	int					ith_intf, intf_list_size;
	IpT_Interface_Info* ip_iface_ptr;
   
    /** Receive the incoming routing update packet.	**/
	/**	Also obtain the source from it it was sent.	**/
    FIN (igrp_pk_receive (src_addr_ptr));
    
    /* Receive the packet on the input stream (0)	*/
    data_pkptr = op_pk_get (IGRP_INSTRM);

    /* Determine where the packet was sent from.	*/
    if (if_ici_ptr == OPC_NIL)
		{
		/* Assume an unspecified source address.	*/
		*src_addr_ptr = IpI_Default_Addr;
		}
    else
		{
		/* Get the source address information.		*/
		op_ici_attr_get (if_ici_ptr, "src_addr", src_addr_ptr);

		/* Obtain the interface on which it arrived	*/
		op_ici_attr_get (if_ici_ptr, "interface_received", received_addr_ptr);
		
		/* Determine which index the packet was received */
		intf_list_size = ip_rte_num_interfaces_get (ip_module_data_ptr);
		for (ith_intf = 0; ith_intf < intf_list_size; ith_intf++)
			{
			ip_iface_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, ith_intf);
			
			if (ip_address_range_check (*received_addr_ptr, ip_rte_intf_addr_range_get (ip_iface_ptr)) == OPC_TRUE)
				{
				*received_intf_index_ptr = ith_intf;
				}
			}
		}    

	/* Print a trace message message if enabled.	*/
    if (received_traffic_trace_enabled == OPC_TRUE)
		{
		igrp_rte_pkt_print (data_pkptr, *src_addr_ptr, "Received IGRP Response Packet from");
		}

	/* Write out the statistics regarding packet receiving.	*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	op_stat_write (local_bits_received_hndl,    pk_size);
	op_stat_write (local_packets_received_hndl, 1.0);
	op_stat_write (global_bits_received_hndl,   pk_size);

	/* Return the received routing update message.	*/
    FRET (data_pkptr);
    }

static void
igrp_pk_send (Packet *data_pkptr, IpT_Address rem_addr, IpT_Address src_addr)
    {
    double			pk_size;
    
    /** Issue a SEND command. Send the IGRP packet to the	**/
	/** IP layer.  Installs an ICI with the destination		**/
	/** address information.								**/
    FIN (igrp_pk_send (data_pkptr, rem_addr, src_addr));
    
	/* Print a trace message if debugging is enabled.		*/
    if (sent_traffic_trace_enabled == OPC_TRUE)
		{
		igrp_rte_pkt_print (data_pkptr, rem_addr, "Sending IGRP Response Packet to");
		}
    
	/* Write out the statistics regarding packet sending.	*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	op_stat_write (local_bits_sent_hndl,    pk_size);
	op_stat_write (local_packets_sent_hndl, 1.0);
	op_stat_write (global_bits_sent_hndl,   pk_size);

    /* We only need to set the destination address. The		*/
	/* connection class has been set in the "init" state.	*/
    op_ici_attr_set (net_ici_ptr, "dest_addr", rem_addr);

	/* Set the source address also.							*/
	op_ici_attr_set (net_ici_ptr, "src_addr", src_addr);

	/* Install the ICI so that IP layer can access the		*/
	/* destination network address information.				*/
    op_ici_install (net_ici_ptr);
    
    /* Send the packet on the default stream (0)			*/
    op_pk_send_forced (data_pkptr, IGRP_OUTSTRM);
    
    FOUT;
    }

/***** Basic Data Structure Operations *****/
static IgrpT_Rte_Update_Set *
igrp_rte_update_set_copy_create (IgrpT_Rte_Update_Set *update_set_ptr, 
	int PRG_ARG_UNUSED(update_size))
    {
    IgrpT_Rte_Update_Set *			copy_update_set_ptr;
    int								num_updates, update_index;
    
    /** Copy constructor for a IGRP routing table update set.  This function is **/
    /** necessary for op_pk_nfd_set() operations involving IGRP updates.        **/
    FIN (igrp_rte_update_set_copy_create (update_set_ptr, update_size));
    
    /* Create a new set with the proper amount of entries. */
    copy_update_set_ptr = igrp_rte_update_set_create (update_set_ptr->num_updates);
    
    /* Loop through the update set and copy the entries into the new update set. */
    num_updates = update_set_ptr->num_updates;
    
    for (update_index = 0; update_index < num_updates; update_index++)
		{
		copy_update_set_ptr->update_array [update_index].dest_net_addr = ip_address_copy (update_set_ptr->update_array [update_index].dest_net_addr);
		copy_update_set_ptr->update_array [update_index].delay         = update_set_ptr->update_array [update_index].delay;
		copy_update_set_ptr->update_array [update_index].bandwidth     = update_set_ptr->update_array [update_index].bandwidth;
		copy_update_set_ptr->update_array [update_index].mtu           = update_set_ptr->update_array [update_index].mtu;
		copy_update_set_ptr->update_array [update_index].reliability   = update_set_ptr->update_array [update_index].reliability;
		copy_update_set_ptr->update_array [update_index].load          = update_set_ptr->update_array [update_index].load;
		copy_update_set_ptr->update_array [update_index].hopcount      = update_set_ptr->update_array [update_index].hopcount;	
		}

    FRET (copy_update_set_ptr);
    }

static void
igrp_rte_update_set_destroy (IgrpT_Rte_Update_Set *update_set_ptr)
    {
    int				num_updates, update_index;
    
    /** Deallocates a routing table update.  This function is necessary **/
    /** for op_pk_nfd_set () operations involving IGRP updates.          **/
    FIN (igrp_rte_update_set_destroy (update_set_ptr));
    
    /* Before deallocate the updates themselves, deallocate */
    /* the destination address in each update element.      */
    num_updates = update_set_ptr->num_updates;
    
    for (update_index = 0; update_index < num_updates; update_index++)
	{
	/* Destroy the IP addresses in each update entry. */
	ip_address_destroy (update_set_ptr->update_array [update_index].dest_addr);
	ip_address_destroy (update_set_ptr->update_array [update_index].subnet_mask);
	}
    
    /* Deallocate the update array. */
    op_prg_mem_free (update_set_ptr->update_array);
    
    /* Deallocate the update set. */
    op_prg_mem_free (update_set_ptr);
    
    FOUT;
    }

static IgrpT_Rte_Update_Set *
igrp_rte_update_set_create (int num_updates)
    {
    IgrpT_Rte_Update_Set *			igrp_update_set_ptr;
    
    /** Creates an igrp update set (a set of routing table updates to be sent to   	**/
    /** a neighboring router).  The number of entries is specified by the client. 	**/
    FIN (igrp_rte_update_set_create (num_updates));
    
    /* Allocate memory for the update. */
    igrp_update_set_ptr = (IgrpT_Rte_Update_Set *)
		op_prg_mem_alloc (sizeof (IgrpT_Rte_Update_Set));
    
    /* Set the number of entries. */
    igrp_update_set_ptr->num_updates = num_updates;
    
    /* Then allocate the proper number of entries in a single array. */
    igrp_update_set_ptr->update_array = (IgrpT_Rte_Update *)
		op_prg_mem_alloc (sizeof (IgrpT_Rte_Update) * num_updates);
    
    FRET (igrp_update_set_ptr);
    }

/** Debugging print procedures.	**/

static void
igrp_rte_route_table_print (IgrpT_Rte_Table_Ptr rte_table)
	{
	int						i, j;
	char					str0 [512];
	char					str1 [512];
	char					dest_addr_str [IPC_ADDR_STR_LEN];
	char					next_addr_str [IPC_ADDR_STR_LEN];
	IgrpT_Destination**		dest_ptr_array;
	IgrpT_Route*			route_ptr;
	int						known_routes;
	Boolean					valid_route_exists = OPC_FALSE;

	/** Prints out the contents of the IGRP routing table in the surrounding node.	**/
	FIN (igrp_rte_route_table_print (rte_table));

	/* Print out the route table information only if the route table exists.		*/
	if (rte_table != OPC_NIL)
		{
		/* Create reference to possible destination entries array.					*/
		dest_ptr_array = rte_table->dest_ptr_array;

		/* Loop through the routing table entries and print information on each.	*/
		for (i = 0; i < number_rte_table_entries; i++)
		    {
			/* Only the valid entries are printed out. Entries are valid if a		*/
			/* route to that destination is known.									*/
			if (dest_ptr_array [i]->valid == OPC_TRUE)
				{
				/* At least one valid route exists.									*/
				if (valid_route_exists == OPC_FALSE)
					{
					valid_route_exists = OPC_TRUE;

					/* Prepare header string for display.							*/
					printf ("\n\tIGRP Routing Table Contents:\n");
					printf ("\t****************************\n\n");
					printf ("\t\tInt Addr   Dest Network    Best Metric   Route #       Next Hop        Metric\n");
					printf ("\t\t--------  ---------------  -----------  ----------  ---------------  ----------\n");
					}

				/* How many routes are known for this destination?					*/
				known_routes = op_prg_list_size (dest_ptr_array [i]->route_lptr);

				/* Obtain the string representation of the destination IP address.	*/
				ip_address_print (dest_addr_str, dest_ptr_array [i]->dest_net_addr);

				if (dest_ptr_array [i]->best_metric != IGRPC_METRIC_INFINITY)
					{	
					/* Print destination information including the best route metric.	*/
					/*sprintf (str0, "   %-3d    %-15s  %-10d   ", i, dest_addr_str, (int) dest_ptr_array [i]->best_metric);*/
					sprintf (str0, "   %-3d    %-15s  %-10f   ", i, dest_addr_str, dest_ptr_array [i]->best_metric);

					}
				else
					{
					/* Print destination information including the best route metric.	*/
					sprintf (str0, "   %-3d    %-15s  %-10s   ", i, dest_addr_str, "unreachable");
					}
				
				if (known_routes == 0)
					printf ("\t\t%s\n", str0);

				/* Print information about all the possible routes to this dest.	*/
				for (j = 0; j < known_routes; j++)
				    {
					/* Access the i_th route to the destination.					*/
					route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr_array [i]->route_lptr, j);

					/* Obtain the string representation of the next hop IP address.	*/
					ip_address_print (next_addr_str, route_ptr->next_net_addr);

					/* Prepare display string based on the route number.			*/
					if (j == 0)
						{
						/* This is the first route to the destination.				*/
						/*sprintf (str1, "%3d of %-3d   %-15s  %-10d", (j + 1), known_routes, next_addr_str, (int) route_ptr->metric);*/
						sprintf (str1, "%3d of %-3d   %-15s  %-10f", (j + 1), known_routes, next_addr_str, route_ptr->metric);

						strcat (str0, str1);
						}
					else
						{
						/* Capture information about the j_th route.				*/
						/*sprintf (str0, "                                        %3d of %-3d   %-15s  %-10d", 
										(j + 1), known_routes, next_addr_str, (int) route_ptr->metric);*/
						sprintf (str0, "                                        %3d of %-3d   %-15s  %-10f", 
										(j + 1), known_routes, next_addr_str, route_ptr->metric);
						
						}

					/* Print the routing table entry.								*/
					printf ("\t\t%s\n", str0);
			    	}
				}
		    }

		/* Print a message is no valid route exists.							*/
		if (valid_route_exists == OPC_FALSE)
			{
			printf ("\n\t*****************************************\n");
			printf ("\tNOTE: No valid routes exist on this node.\n");
			printf ("\t*****************************************\n\n");
			}
		}
    else
		{
		/* Print out an error message saying that the route table does not exist.	*/
		printf ("\n\t*****************************************************\n");
		printf ("\tNOTE: IGRP routing table does not exist on this node.\n");
		printf ("\t*****************************************************\n\n");
		}
 
    FOUT;
    }


static void
igrp_rte_pkt_print (Packet* pkptr, IpT_Address addr, const char* banner_str)
    {
    Packet*					pkcopy;
    int						igrp_cmd;
    IgrpT_Rte_Update_Set*	upd_set_ptr;
    char        			addr_str [IPC_ADDR_STR_LEN];
    char					header_str [512];
    
    /** Prints out the contents of a IGRP packet.	**/
    FIN (igrp_rte_pkt_print (pkptr, dest_addr, banner_str));
    
    /* Get the value of the 'command' field. This procedure should be		*/
    /* invoked only when the value in this field is IGRPC_COMMAND_UPDATE.	*/ 
    op_pk_nfd_get (pkptr, "command", &igrp_cmd);
    
    /* Check the value of the 'command' field.					*/
    if (igrp_cmd == IGRPC_COMMAND_UPDATE)
		{
		/* Create a copy of the packet that is to be printed.			*/
		pkcopy = op_pk_copy (pkptr);
	
		/* Create a string representation of the destination IP address.	*/
		ip_address_print (addr_str, addr);
	
		/* Assemble a header string.										*/
		sprintf (header_str, "         %s [%s].", banner_str, addr_str);
	
		/* Print out the header banner.										*/
		op_prg_odb_print_major ("==============================================================", OPC_NIL);
		op_prg_odb_print_major (header_str, OPC_NIL);
		op_prg_odb_print_major ("==============================================================", OPC_NIL);
	
		/* Get the value in the 'routing information' field. This is a		*/
		/* reference to a IgrpT_Rte_Update_Set object.						*/
		op_pk_nfd_get (pkcopy, "routing information", &upd_set_ptr);
	
		/* Print out information about all route entries in this update set	*/
		igrp_rte_update_set_print (upd_set_ptr);
	
		/* Deallocate the memory used by the update set.					*/
		igrp_rte_update_set_destroy (upd_set_ptr);
	
		/* Destroy the packet copy that was created earlier.				*/
		op_pk_destroy (pkcopy);
		}
    else
		{
		/* If we later support requests, print them out here. 				*/
		}
    
    FOUT;
    }

static void
igrp_rte_update_set_print (IgrpT_Rte_Update_Set *update_set_ptr)
    {
    int 		update_index, num_updates;
    char		dest_addr_str [IPC_ADDR_STR_LEN];
    char		entry_str [128];
    
    /** Prints out a IGRP update set.							**/
    FIN (igrp_rte_update_set_print (update_set_ptr));
    
    /* Print header to display routing message contents.		*/
    op_prg_odb_print_major ("IGRP Update Set Contents", OPC_NIL);
    op_prg_odb_print_minor ("  Dest Network     Delay   Bandwidth  Reliability      Load      Hopcount",
							"-----------------  -----   ---------  -----------   -----------  --------",
							OPC_NIL);

	/* Determine the number of updates carried in this message.	*/
    num_updates = update_set_ptr->num_updates;
    
    /* Loop through each update entry and print a line for each	*/
    for (update_index = 0; update_index < num_updates; update_index++)
		{
		/* Prepare strings to represent destination address and	*/
		/* subnet masks.										*/
		ip_address_print (dest_addr_str, update_set_ptr->update_array [update_index].dest_net_addr);

		/* Prepare string for displaying the complete message	*/
		/* entry contents.										*/
		sprintf (entry_str, " %-15s    %-3d    %-9d  %-9d     %-9d    %-3d", dest_addr_str, 
		    (int) update_set_ptr->update_array [update_index].delay, (int) update_set_ptr->update_array [update_index].bandwidth,
		    (int) update_set_ptr->update_array [update_index].reliability, (int) update_set_ptr->update_array [update_index].load,
		    update_set_ptr->update_array [update_index].hopcount);	   

		/* Print the details.									*/
		op_prg_odb_print_minor (entry_str, OPC_NIL);
		}
    
    FOUT;
    }

	
static void
igrp_node_fail (void)
	{
	int						i, j, k;
	int						number_routes;
	IgrpT_Route*			route_ptr;
	IgrpT_Active_Event *	event_ptr;
	
	/** The function is called after a node surrounding IGRP module fails.	**/
	/** This failure is processed differently depending on whether the node	**/
	/** should "remember" or "forget" its IGRP routing table. This is 		**/
	/** controlled by "Failure Impact" node attribute.						**/
	/** A. 	If the routes should be cleared, 								**/
	/** 	1. Mark all entries in the IGRP routing table invalid, 			**/
	/** 	2. Delete the entry from IP common routing table,				**/
	/**		3. Cancel all pending timers.									**/
	/** B. If the routes should be remembered after the node receovers,	only**/
	/** 	1. Cancell all pending timers.									**/
	FIN (igrp_node_fail (void));
				   
	if (clear_routes == OPC_TRUE)
		{
		/** Attribute "IGRP Recovery Mode" was set to "Clear IGRP Table".		**/
				
		/* Display an ODB message if IGRP trace is enabled.					*/
		if (LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE)
			{
			op_prg_odb_print_major ("The local node has failed.", 
				"Stopping all IGRP activities and flushing out the tables.", OPC_NIL);
			}
				
		/* Remove each destination.												*/
		for (i = 0; i < route_table->num_entries; i++)
			{		
			/* Re-initialize each route.										*/
			
			if (route_table->dest_ptr_array [i]->valid == OPC_TRUE)
				{			
				/* Find the number of destinations.									*/
				number_routes = op_prg_list_size (route_table->dest_ptr_array [i]->route_lptr);
			
				/* Delete each path (route).										*/
				while (number_routes > 0)
					{
					/* Remove the route from the list of routes.	*/
					route_ptr = (IgrpT_Route*) op_prg_list_remove (route_table->dest_ptr_array [i]->route_lptr, OPC_LISTPOS_HEAD);
						
					/* Finally free the memory allocated for the route.	*/
					/* This will also cancell the invalid timer.		*/
					igrp_route_free (route_ptr, 0, route_table->dest_ptr_array [i]->route_lptr);
			
					/* Decrement the number of routes.	*/
					--number_routes;
					}
												
				/** All routes have been deleted.								**/
			
				/* Cancell the holddown and flush timers.	*/
				/* However, since there are no timers for directly connected	*/
				/* interfaces, check whether this is the local interface (the 	*/
				/* metric is then zero).										*/
				if (route_table->dest_ptr_array [i]->best_metric != 0)
					{
					/** Metric is non-zero.	**/
								
					/* Cancell flush timer if any was scheduled.	*/
					igrp_timer_event_cancel (route_table->dest_ptr_array [i]->flush_timer, active_event_lptr);
				
					if (route_table->dest_ptr_array [i]->holddown == OPC_TRUE)
						{
						/* Cancell holddown timer.	*/
						igrp_timer_event_cancel (route_table->dest_ptr_array [i]->holddown_timer, active_event_lptr);
						}
					}
		
				/* Re-initialize the holddown flag so that this entry can be	*/
				/* recycled.													*/
				route_table->dest_ptr_array [i]->holddown 		= OPC_FALSE;
				route_table->dest_ptr_array [i]->best_metric 	= OPC_DBL_INFINITY;
	
				/* Deleting the entry means invalidating the	*/
				/* existence of a route to this destination.	*/
				route_table->dest_ptr_array [i]->valid = OPC_FALSE;
						
				/* Delete the corresponding entry in the "common route table".	*/
				Ip_Cmn_Rte_Table_Route_Delete (ip_cmn_rte_table,
					route_table->dest_ptr_array [i]->dest_net_addr,
					ip_default_smask_create (route_table->dest_ptr_array [i]->dest_net_addr),
					igrp_unique_proc_id);
					}
			}
		}
	else
		{
		/** Routing table should not be cleared.	**/
		
		/** Cancell all pending events.	**/	
		for (i = 0; i < route_table->num_entries; i++)
			{		
			/* Re-initialize each route.										*/
			
			/* Find the number of destinations.									*/
			number_routes = op_prg_list_size (route_table->dest_ptr_array [i]->route_lptr);
		
			for (k = 0; k < number_routes; k++)
				{
				/* Access the route from the route list.	*/
				route_ptr = (IgrpT_Route*) op_prg_list_access (route_table->dest_ptr_array [i]->route_lptr, OPC_LISTPOS_HEAD);
				
				/* Cancell the invalid timer.	*/
				if (op_ev_valid (route_ptr->timeout_timer) == OPC_TRUE) 
					{
					op_ev_cancel (route_ptr->timeout_timer);	
					}
				}
		
			/* Cancell the holddown and flush timers.	*/
			if (route_table->dest_ptr_array [i]->best_metric != 0)
				{
				igrp_timer_event_cancel (route_table->dest_ptr_array [i]->flush_timer, active_event_lptr);
				
				if (route_table->dest_ptr_array [i]->holddown == OPC_TRUE)
					{
					igrp_timer_event_cancel (route_table->dest_ptr_array [i]->holddown_timer, active_event_lptr);
					}
				}
						
			if (route_table->dest_ptr_array [i]->valid == OPC_TRUE)
				{			
				/* Delete the corresponding entry in the "common route table".	*/
				Ip_Cmn_Rte_Table_Route_Delete (ip_cmn_rte_table,
					route_table->dest_ptr_array [i]->dest_net_addr,
					ip_default_smask_create (route_table->dest_ptr_array [i]->dest_net_addr),
					igrp_unique_proc_id);
				}
			}
		}	
				
	/* Loop through all of the active events and delete them.	*/
	for (j = 0; j < op_prg_list_size (active_event_lptr); j++)
		{
		event_ptr = (IgrpT_Active_Event *) op_prg_list_access (active_event_lptr, j);
				
		op_ev_cancel (*(event_ptr->event_handle_ptr));
		}

	/* Cancell route and triggered updated events, if any were scheduled.	*/
	if (op_ev_valid (route_update_timer))
		{
		op_ev_cancel (route_update_timer);
		}
	if (op_ev_valid (triggered_update_timer))
		{
		op_ev_cancel (triggered_update_timer);
		}
	
	FOUT;
	}

static void
igrp_node_recover ()
	{
	int						i_th_iface;
	int						dest_index, route_index; 
	IpT_Interface_Info*		ip_iface_elem_ptr;
	IgrpT_Destination*		dest_ptr;
	IgrpT_Route*			route_ptr;
	IpT_Port_Info			port_info;
	double					update_time;
	Ici*					flush_timer_ici_ptr;
	Ici*					timeout_timer_ici_ptr;
	int						link_condition;
	Boolean					link_changed;
	
	IpT_Cmn_Rte_Table* 		ip_rte_table_ptr;
	IpT_Rte_Proc_Id 		igrp_id;
	int						admin_dist;
	
	/** This function is called after the node recovers.		**/
	/** Depending on the recovery mode, routing table is either	**/
	/** recovered or created.									**/
	FIN (igrp_node_recover (void));

	/* Display an ODB message if IGRP trace is enabled.			*/
	if (LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE)
		{
		op_prg_odb_print_major ("The local node has recovered", 
								"Restarting all IGRP activities by sending update messages",
								"via all IGRP running interfaces.", OPC_NIL);
		}
	   
	/** Add directly reachable destinations to the IP common routing table.	**/
		
	/* Loop through the local interfaces and create route entries for	*/
	/* the local networks for which the routing protocol is IGRP.		*/
	for (i_th_iface = 0; i_th_iface < ip_iface_table_size; i_th_iface++)
		{
		/* Obtain the i_th IP interface element.						*/
		ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, i_th_iface);
			
		/* Before entering the entry into routing table make sure that 	*/
		/* the link is up. (This would happen if a node fails,			*/
		/* then the connected link fails and the node recovers, but the */
		/* link is still down.											*/
		/* NOTE: If this is a loopback interface is has no connected	*/
		/* link object to fail so just assign condition to ENABLED		*/
		if (ip_rte_intf_is_loopback (ip_iface_elem_ptr) ||
			(ip_rte_intf_conn_link_objid_get (ip_iface_elem_ptr) == OPC_OBJID_INVALID))
			{
			link_condition = OPC_BOOLINT_ENABLED;
			}
		/* Check for the condition of the link only if it is a physical	*/
		/* interface. For subinterfaces, this variable would have been	*/
		/* initialized when we looped through the parent interface.		*/
		else if (ip_rte_intf_is_physical (ip_iface_elem_ptr))
			{
			/* Get the objid of the connected link.						*/
			op_ima_obj_attr_get (ip_rte_intf_conn_link_objid_get (ip_iface_elem_ptr), "condition", &link_condition);
			}
		/* If the link is still failed, skip this interfaces and also	*/
		/* subinterfaces that this interface might have.				*/
		if (OPC_BOOLINT_DISABLED == link_condition)
			{
			if (clear_routes != OPC_TRUE)
				{
				/** Attribute "Failure Impact" was set to "Retain Route Table".		**/				
				
				/* Fail the link. If we only recovered it here,the entry*/
				/* would not be	consistent with the peer entry in the 	*/
				/* routing table of a neighbor.							*/
				link_changed = igrp_link_fail (i_th_iface);
				}
				
			/* Increment i_th_iface by the number of subinterfaces		*/
			/* so that we do not repeat this check for subinterfaces.	*/
			i_th_iface += ip_rte_num_subinterfaces_get (ip_iface_elem_ptr);
			continue;
			}

		/* If IGRP is enabled on the interface, add entries to the		*/
		/* networks connected to the primary and secondary addresses.	*/
		if (igrp_intf_table.intf_info_array[i_th_iface].operational_mode != IgrpC_Mode_Disabled)
			{
			igrp_dir_conn_rte_add (i_th_iface, OPC_FALSE);
			}
		}

	if (clear_routes != OPC_TRUE)
		{
		/** Attribute "Failure Impact" was set to "Retain Route Table".		**/
		
		for (dest_index = 0; dest_index <  route_table->num_entries; dest_index++)
			{	
			dest_ptr = route_table->dest_ptr_array [dest_index];
						
			if ((dest_ptr->best_metric != 0) && (dest_ptr->best_metric != IGRPC_METRIC_INFINITY))
				{
				/** This entry was not created locally (e.i. the destination is not	**/
				/** directly reachable). No timers are scheduled for directly 		**/
				/** reachable destinations.											**/
										
				/* Restart the flush timer -- don't schedule if IGRP efficiency mode	*/
				/* is "on" (indicated by an infinite timer value.)						*/
				if (flush_val != IGRPC_TIMER_INFINITY)
					{
					/* Create the flush_timer interrupt ICI. Once the 	*/
					/* timer expires, this ICI will be destroyed.		*/
					flush_timer_ici_ptr = op_ici_create ("igrp_timer");

					/* Install the ici with info about the destination.	*/
					op_ici_attr_set (flush_timer_ici_ptr, "dest_index", dest_index);
					op_ici_attr_set (flush_timer_ici_ptr, "route_index", IGRPC_NO_ROUTE_CODE);
					op_ici_install (flush_timer_ici_ptr);
		
					dest_ptr->flush_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_FLUSH_VALUE, IGRPC_TIMER_CODE);
					}
			
				/* Restart the timeout timer -- don't schedule if IGRP efficiency mode	*/
				/* is "on" (indicated by an infinite timer value.)						*/
				if (timeout_val != IGRPC_TIMER_INFINITY)
					{
					for (route_index = 0; route_index < op_prg_list_size (dest_ptr->route_lptr); route_index++)
						{
						route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, route_index);

						/* Create the timeout timer interrupt ICI. Once the 	*/
						/* timer expires, this ICI will be destroyed.		*/
						timeout_timer_ici_ptr = op_ici_create ("igrp_timer");

						/* We need to install the ici with info about the route.	*/
						op_ici_attr_set (timeout_timer_ici_ptr, "dest_index", dest_index);
						op_ici_attr_set (timeout_timer_ici_ptr, "route_index", route_index);
						op_ici_install (timeout_timer_ici_ptr);
				
						route_ptr->timeout_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_TIMEOUT_VALUE, IGRPC_TIMER_CODE);
    					/* Set the port information to reach the next hop.		*/
						ip_rte_addr_local_network (route_ptr->next_net_addr, ip_module_data_ptr, OPC_NIL,
							&port_info, OPC_NIL);

						/* Cache to avoid compilation problems with macros and SVs.	*/
						ip_rte_table_ptr = ip_cmn_rte_table;
						igrp_id = igrp_unique_proc_id;
						admin_dist = admin_distance;
	
						/* Add a corresponding entry to the common route table. We use	*/
						/* zero to denote the "metric" for this entry and the outgoing	*/
						/* interface (the second zero below).							*/
						Igrp_Support_Cmn_Rte_Table_Entry_Add (
							ip_rte_table_ptr, (void*) dest_ptr,
							dest_ptr->dest_net_addr,
							ip_default_smask_create (dest_ptr->dest_net_addr),
							route_ptr->next_net_addr,
							port_info, route_ptr->metric, igrp_id,
							admin_dist,
							route_table->igrp_per_prefix_distance_array_pptr,
							route_table->igrp_per_prefix_distance_array_size);
						}
					}
				}
			}
		}
		
	/** Restart IGRP on the node.	**/

	/* Schedule the triggered routing update after recovering. */
	if (igrp_silent_process == OPC_BOOLINT_DISABLED) 
		{		
		/* Determine time for the next update.	*/
		update_time = op_sim_time () + op_dist_outcome (triggered_update_dist);
		
		if (sim_eff_mode == IgrpC_Sim_Eff_Disabled)
			{
			/** IGRP Sim. Efficiency is disabled.	**/
			
			/* Schedule the update.								*/
			route_update_timer = op_intrpt_schedule_self (update_time, IGRPC_TRIGGERED_UPDATE); 
			}
		else 
			{	
			if (update_time < update_stop_time)
				{
				/* Schedule the update.								*/
				route_update_timer = op_intrpt_schedule_self (update_time, IGRPC_TRIGGERED_UPDATE); 
				}
			else
				{
				/* Write a log message saying that even though the	*/
				/* node recovered, no routing updates will be sent.	*/
				igrp_clear_rte_table_log_write ();
				}
			}
		}
	
	 /* Schedule the periodic route update.	*/
	 if ((sim_eff_mode == IgrpC_Sim_Eff_Disabled) || 
		((sim_eff_mode == IgrpC_Sim_Eff_Enabled) && (op_sim_time () + IGRPC_REGULAR_ROUTE_UPDATE_INTERVAL < update_stop_time)))
		{
		route_update_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_REGULAR_ROUTE_UPDATE_INTERVAL, 
		    IGRPC_REGULAR_ROUTE_UPDATE);
		}

	FOUT;
	}

static Boolean
igrp_link_fail (int intf_tbl_index)
	{
	int						i, j, number_routes, route_counter, counter;
	IgrpT_Route*			route_ptr;
	IgrpT_Route*			test_route_ptr;
	IpT_Interface_Info		*ip_iface_elem_ptr;
	int						*flag_array;
	
	/** The function is invoked after a link connected to the surrounding	**/
	/** node fails. Necessary changes in the IGRP and IP common routing 	**/
	/** tables are done, namely:											**/
	/** If the destination was reached through the failed link (e.g. next 	**/
	/** hop is directly connected through the failed link),					**/
	/** 1. Delete the route from the list of routes, and set the new matric,**/
	/**    and cancell invalid timer.										**/
	/** 2. If there is no other route to the destination:					**/
	/** 	2.1. Mark the destination unreachable.							**/
	/** 	2.2. Delete the entry from the IP common route table.			**/
	/** 	2.3. Cancel any pending events.									**/
	FIN (igrp_link_fail (intf_tbl_index));
	
	/* Display an ODB message if IGRP trace is enabled.	*/
	if (LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE)
		{
		op_prg_odb_print_major ("The link connected to this node has failed.", OPC_NIL);
		}
	
	/* Allocate memory for and Initialize the flag array			*/
	flag_array = (int *) op_prg_mem_alloc (route_table->num_entries * sizeof (int));
	for (i = 0; i < route_table->num_entries; i++)
		flag_array [i] = OPC_FALSE;
	
	/* Loop through the physical interface and the subinterfaces.	*/
	for (counter = intf_tbl_index; counter < ip_iface_table_size; counter ++)
		{
		/* Obtain a pointer to the current interface from the		*/
		/* interface table.											*/
		ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, counter);

		/* Stop if we reach the next physical interface.			*/
		if ((ip_rte_intf_is_physical (ip_iface_elem_ptr)) && (counter > intf_tbl_index))
			{
			break;
			}
		
		/* Loop through the list of destinations and look for any	*/
		/* routes that use this interface to reach the next hop.	*/
		for (i = 0; i < route_table->num_entries; i++)
			{
			/* Find the number of routes.							*/
			number_routes = op_prg_list_size (route_table->dest_ptr_array [i]->route_lptr);

			for (j = 0; j < number_routes; j++)
				{
				/** Search through all routes to find the ones which use the failed link.	**/
			
				/* Get j-th route.	*/
				route_ptr = (IgrpT_Route*) op_prg_list_access (route_table->dest_ptr_array [i]->route_lptr, j);
			
				/* Find whether the next hop for this route is connected to the failed link.	*/
				if (route_ptr->out_intf_index == counter)
					{
					/** Destination can be reached through the failed link.	**/
					/** Remove the route from the list.						**/
				
					/* Check if we removed the best metric.					*/
					if (route_table->dest_ptr_array [i]->best_metric == route_ptr->metric) 
						{
						/* If so, we need to recompute the best metric.	*/
						/* Reset the metric to the current route to infinity	*/
						route_ptr->metric = IGRPC_METRIC_INFINITY;

						for (route_counter = 0; route_counter < number_routes; route_counter++)
							{
							test_route_ptr = (IgrpT_Route *) op_prg_list_access (route_table->dest_ptr_array [i]->route_lptr, route_counter);
							if (route_counter == 0)
								{
								route_table->dest_ptr_array [i]->best_metric = route_ptr->metric;
								}
							else if (route_ptr->metric < route_table->dest_ptr_array [i]->best_metric)
								{
								route_table->dest_ptr_array [i]->best_metric = route_ptr->metric;
								}
							}
						}
				
					/* Remove the route from the list.	*/
					route_ptr = (IgrpT_Route *) op_prg_list_remove (route_table->dest_ptr_array [i]->route_lptr, j);
				
					/* Remove the route from the IP Common Route Table */

					/* For directly connnected routes use Route_Delete	*/
					/* instead of Entry_Delete. This is necessary for	*/
					/* redistribution to work correctly.				*/
					if (IgrpC_Net_Directly_Connected == route_table->dest_ptr_array [i]->learnt_from)
						{
						Ip_Cmn_Rte_Table_Route_Delete (ip_cmn_rte_table, route_table->dest_ptr_array [i]->dest_net_addr,
							ip_default_smask_create (route_table->dest_ptr_array [i]->dest_net_addr), igrp_unique_proc_id);
						}
					else
						{
						Ip_Cmn_Rte_Table_Entry_Delete (ip_cmn_rte_table, route_table->dest_ptr_array [i]->dest_net_addr,
						   ip_default_smask_create (route_table->dest_ptr_array [i]->dest_net_addr),
						   route_ptr->next_net_addr, igrp_unique_proc_id);
						}
				
					/* Finally free the route. This function also destroys the timeout timer.	*/
					igrp_route_free (route_ptr, j, route_table->dest_ptr_array [i]->route_lptr);
												
					/* An entry has been removed. Decrement the indices.	*/
					j = j - 1;
					--number_routes;
					}
				}

			if (op_prg_list_size (route_table->dest_ptr_array [i]->route_lptr) == 0)
				{
				/** There are no routes to the destination.		**/
						
				/* Mark the destination as unreachable. This function will also */
				/* start holddown timer.										*/
				/* Make sure that this function is not called more than once	*/
				/* for a particular routing entry								*/
				if (flag_array [i] == OPC_FALSE)
					{
					igrp_rte_deletion_process_start (&route_table, i);
					flag_array [i] = OPC_TRUE;
					}
				/* else already been through here								*/

				}
   			}
		}
		
	FRET (OPC_TRUE);
	}

static Boolean
igrp_link_recover (int intf_tbl_index)
	{
	Objid						conn_node_objid;
	int							i, num_assoc_nodes;
	int							conn_node_status;
	Boolean						link_status;
	int							counter;
	IpT_Interface_Info			*phys_intf_info_ptr;
	int							num_subinterfaces;
	int							subintf_index;
	
	/** This function is called when a link recovers.			**/
	/** Event sequence:											**/
	/** 1. Find the corresponding entry in the routing table	**/
	/** 2. Set the metric to 0, and insert the entry in the 	**/
	/**    IP common routing table.								**/
	/** 3. Schedule a routing update.							**/
	FIN (igrp_link_recover (intf_tbl_index));
	
	/* Get a pointer to the interface information of the 		*/
	/* interface												*/
	phys_intf_info_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, intf_tbl_index);

	/* Before recovering the link, make sure that it is up.			*/
	op_ima_obj_attr_get (ip_rte_intf_conn_link_objid_get (phys_intf_info_ptr), "condition", &link_status);

	if (link_status == OPC_BOOLINT_ENABLED)
		{
		/** Link is up.			**/

		/* Before entering the entry into routing table, make sure 	*/
		/* that both connected nodes are up.						*/
		num_assoc_nodes = op_topo_assoc_count (ip_rte_intf_conn_link_objid_get (phys_intf_info_ptr), 
												OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX);

		for (i = 0; i < num_assoc_nodes; i++)
			{
			conn_node_objid = op_topo_assoc (ip_rte_intf_conn_link_objid_get (phys_intf_info_ptr), OPC_TOPO_ASSOC_OUT,
											OPC_OBJTYPE_NDFIX, i);
	
			op_ima_obj_attr_get (conn_node_objid, "condition", &conn_node_status);

			if (conn_node_status == OPC_BOOLINT_DISABLED) 
				{
				/* The connected node is still down.				*/
				/* Display an ODB message if IGRP trace is enabled.	*/
				if (LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE)
					{
					op_prg_odb_print_major ("The local link has recovered", 
											"However, the connected node is down.", 
											"IGRP will not restart on the recovered interface until",
											"all connected nodes recover.", OPC_NIL);
					}
				FRET (OPC_FALSE);
				}
			}
		}
	else
		{
		/* The link is still down. return.							*/
		FRET (OPC_FALSE);
		}
	
	/* Print out a trace message.									*/
	if (LTRACE_IGRP_FAILURE_RECOVERY_ACTIVE)
		{
		op_prg_odb_print_major ("The local link has recovered", 
								"Restarting all IGRP activities by sending update messages",
								"via all IGRP running interfaces.", OPC_NIL);
		}
		
	/* Find out the number of subinterfaces.						*/
	num_subinterfaces = ip_rte_num_subinterfaces_get (phys_intf_info_ptr);

	/* Loop through the physical interface and the subinterfaces and*/
	/* add entries to the connected networks into the routing table.*/
	for (counter = IPC_SUBINTF_PHYS_INTF; counter < num_subinterfaces; counter ++)
		{
		/* Obtain a pointer to the current interface from the		*/
		/* interface table.											*/
		/* Get the index of this subinterface in the global table.	*/
		subintf_index = ip_rte_subintf_index_get (ip_module_data_ptr, intf_tbl_index, counter);

		/* If IGRP is enabled on this interface/subinterface, add	*/
		/* a route to the directly connected network.				*/
		if (igrp_intf_table.intf_info_array[subintf_index].operational_mode != IgrpC_Mode_Disabled)
			{
			/* Indicate that we should cancel any timers.			*/
			igrp_dir_conn_rte_add (subintf_index, OPC_TRUE);
			}
		}

	FRET (OPC_TRUE);
	}

static Compcode
igrp_route_install (int fast_index,  IgrpT_Rte_Table* rte_table, IpT_Cmn_Rte_Table* cmn_rte_table,
	IpT_Address PRG_ARG_UNUSED(dest_addr), IpT_Address PRG_ARG_UNUSED(dest_mask))
	{
	IgrpT_Destination*		dest_ptr;
	int						index, num_routes;
	IgrpT_Route*			route_ptr;
	IpT_Port_Info			port_info;
	IpT_Rte_Proc_Id			igrp_routeproc_id;
	
	/** This function will be called by ip, to install an igrp	**/
	/** route if another routing protocol with a lower admin	**/
	/** weight deleted its route to the same destination. Since	**/
	/** this function might be called by other processes, no	**/
	/** state variables should be accessed in this function		**/
	FIN (igrp_install_proc (int ,IgrpT_Rte_Table*, IpT_Cmn_Rte_Table*, IpT_Address, IpT_Address));
	
	dest_ptr = rte_table->dest_ptr_array [fast_index];
	
	igrp_routeproc_id = rte_table->routeproc_id;
	
	num_routes = op_prg_list_size (dest_ptr->route_lptr);
	
	for (index = 0; index < num_routes; index++)
		{
		route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, index);
		
    	/* Set the port information to reach the next hop.		*/
		ip_rte_addr_local_network (route_ptr->next_net_addr, cmn_rte_table->iprmd_ptr, OPC_NIL,
			&port_info, OPC_NIL);

		Igrp_Support_Cmn_Rte_Table_Entry_Add (cmn_rte_table, (void*) dest_ptr, dest_ptr->dest_net_addr,
			ip_default_smask_create (dest_ptr->dest_net_addr), route_ptr->next_net_addr,
			port_info, route_ptr->metric, igrp_routeproc_id, rte_table->admin,
			rte_table->igrp_per_prefix_distance_array_pptr,
			rte_table->igrp_per_prefix_distance_array_size);
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
igrp_redist_init (void)
	{
	Objid						redist_obj, redist_child;
	Objid						default_metric_obj, default_metric_child;
	Objid						route_proto_obj, route_proto_child;
	int 						i;
	
	/** This procedure is the start for reading all the redistribution  **/
	/** parameters for routing protocols into IGRP						**/
	FIN (igrp_redist_init () );
	
	/* Set up the state variables associated with redistribution */
	op_ima_obj_attr_get (igrp_my_proc_params_objid, "Redistribution", &redist_obj);

	redist_child = op_topo_child (redist_obj, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get (redist_child, "Default Metric", &default_metric_obj);

	default_metric_child = op_topo_child (default_metric_obj, OPC_OBJTYPE_GENERIC, 0);
	
	/* Read the default value of redistribution metric.					*/
	op_ima_obj_attr_get (default_metric_child, "Reliability", &(default_metric.reliability));
	op_ima_obj_attr_get (default_metric_child, "Load", &(default_metric.load));
	op_ima_obj_attr_get (default_metric_child, "MTU", &(default_metric.mtu));
	op_ima_obj_attr_get (default_metric_child, "Bandwidth", &(default_metric.bandwidth));
	op_ima_obj_attr_get (default_metric_child, "Delay", &(default_metric.delay));
	
	/** Read all of the Redistribution parameters for Directly Connected networks **/
	op_ima_obj_attr_get (redist_child, "Routing Protocols", &route_proto_obj);
	
	route_proto_child = op_topo_child (route_proto_obj, OPC_OBJTYPE_GENERIC, 0);
	
	/** Start loop to read all redistribution attributes **/
	for (i=0; i<IPC_DYN_RTE_NUM; i++)
		{
		/* Initialize the route map to NIL				*/
		igrp_redist_set (i, route_proto_child);
		}

   	ip_rte_map_callbacks_register (IPC_DYN_RTE_IGRP,
				(IpT_Rte_Map_Entry_Match_Proc) igrp_support_rte_entry_match,
				(IpT_Rte_Map_Entry_Alter_Proc) igrp_support_rte_entry_alter);
	
	FOUT;
	}


static void
igrp_redist_set (int route_proto, Objid route_proto_child)
	{
	const char *				src_str;
	Objid						redis_obj, redis_child, redis_metric, redis_metric_child;
	double						temp_load, temp_band, temp_delay, temp_mtu, temp_reli;
	Boolean						redist_enable;
	int							as_number;
	IpT_Rte_Proc_Id				redist_routeproc_id;
	int							num_rows, i;
	IgrpT_Redist_Set 			*temp_redist_metric_ptr;
	char						temp_label [256];
	IpT_Rte_Map_Entry* 			rte_map_entry_ptr = OPC_NIL;
	int							bgp_redist_type;
	int							api_default_metric = IpC_Use_Interface_Info_Metric;
	
	/* This value correspond to metric "Not Configured" and "Use Default Metric"	*/
	int							IGRPC_REDIST_METRIC_NOT_CONFIGURED = -1;
	
	/** These procedure will read the redistribution parameters **/
	/** for the routing protocol specified.						**/
	FIN (igrp_redist_set (int route_proto , Objid route_proto_child));	
	
	switch (route_proto)
		{
		case IPC_DYN_RTE_DIRECTLY_CONNECTED:
			src_str = "Directly Connected";
			break;
		case IPC_DYN_RTE_STATIC:
			src_str = "Static";
			break;
		case IPC_DYN_RTE_BGP:
			src_str = "BGP";
			break;
		case IPC_DYN_RTE_OSPF:
			src_str = "OSPF";
			break;
		case IPC_DYN_RTE_EIGRP:
			src_str = "EIGRP";
			break;
		case IPC_DYN_RTE_IGRP:
			src_str = "IGRP";
			break;
		case IPC_DYN_RTE_ISIS:
			src_str = "IS-IS";
			break;
		case IPC_DYN_RTE_RIP:
			src_str = "RIP";
			break;		
		case IPC_DYN_RTE_CUSTOM:
			/* For custom routing protocols, accept the route with	*/
			/* the default metric.									*/
			temp_redist_metric_ptr = &default_metric;
			redist_routeproc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (route_proto, IPC_NO_MULTIPLE_PROC);
		
			/* All redistribution information for this routing process needs to	*/
			/* be kept in a redistribution matrix that will be available to IP.	*/
			/* Create a redistribution matrix entry with the routing process	*/
			/* object just created for IGRP as the TO routing process.  All		*/
			/* routing processes that IGRP will redistribute will be placed in	*/
			/* the corresponding list.											*/	
			Ip_Cmn_Rte_Table_Install_Redist_Matrix_Entry (ip_cmn_rte_table, igrp_unique_proc_id,
				redist_routeproc_id, temp_redist_metric_ptr, IPC_REDIST_NOT_BGP);	

			FOUT;
		default:
			FOUT;
		}
	
	/** Read the redistribution attributes for source indicated by "src_str" **/
	op_ima_obj_attr_get (route_proto_child, src_str, &redis_obj);
	
	/* Determine how many of this protocol's processes are configured for	*/
	/* redistributing into this IGRP process.								*/
	num_rows = op_topo_child_count (redis_obj, OPC_OBJTYPE_GENERIC);
	
	/* Currently only EIGRP and OSPF processes support multiple processes. This  	*/
	/* condition will be removed once more processes do the same.					*/
	if ((num_rows > 1) && (route_proto != IPC_DYN_RTE_EIGRP) && (route_proto != IPC_DYN_RTE_OSPF))
		num_rows = 1;
	
	for (i = 0; i < num_rows; i++)
		{
		redis_child = op_topo_child (redis_obj, OPC_OBJTYPE_GENERIC, i);
		
		/* Read the redistribution enable attribute */
		op_ima_obj_attr_get (redis_child, "Redistribution", &redist_enable);
		
		/* If redistribution is disabled then just continue with next row	*/
		if (redist_enable == OPC_FALSE)
			continue;
		
		/* Some protocols support multiple processes. In that case, the 	*/
		/* process tag of the redistributing process must be read.			*/
		if (route_proto == IPC_DYN_RTE_OSPF)
			{
			/* The attribute name is process tag, and it is a string attribute.	*/
			char	tag_str [256];
			op_ima_obj_attr_get_str (redis_child, "Process Tag", sizeof (tag_str), tag_str);
			
			/* Internal data structures use integers to identify processes.	*/
			as_number = ip_ospf_process_tag_index_get (tag_str);
			} 
		else if (route_proto == IPC_DYN_RTE_EIGRP)
			{
			/* The attribute name is AS number and it is an integer.	*/
			op_ima_obj_attr_get_int32 (redis_child, "AS Number", &as_number);
			}
		else
			as_number = IPC_NO_MULTIPLE_PROC;

		redist_routeproc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (route_proto, as_number);
		
		/* Redistribution of the same routin process is not permitted	*/
		/* so if the route process id of this process is the same as	*/
		/* the one encountered, exit out of this function.				*/
		if (redist_routeproc_id == igrp_unique_proc_id)
			continue;
		
		/* Read the Directly Connected redistribution metric attributes */
		op_ima_obj_attr_get (redis_child, "Metric", &redis_metric);
		redis_metric_child = op_topo_child (redis_metric, OPC_OBJTYPE_GENERIC, 0);
	
		op_ima_obj_attr_get (redis_metric_child, "Bandwidth", &temp_band);
		op_ima_obj_attr_get (redis_metric_child, "Delay", &temp_delay);
		op_ima_obj_attr_get (redis_metric_child, "Reliability", &temp_reli);
		op_ima_obj_attr_get (redis_metric_child, "MTU", &temp_mtu);
		op_ima_obj_attr_get (redis_metric_child, "Load", &temp_load);
		
		/* If ALL of the metrics for redistributing the various networks		 */
		/* have been changed, then use them otherwise leave the default values	 */
		if (temp_band != -1 && temp_delay != -1 && temp_reli != -1 && temp_mtu != -1 && temp_load != -1)
			{
			/* Create the object which will store the redistribution metric info.	*/
			temp_redist_metric_ptr = (IgrpT_Redist_Set *) op_prg_mem_alloc (sizeof (IgrpT_Redist_Set));
			
			temp_redist_metric_ptr->reliability 	= temp_reli;
			temp_redist_metric_ptr->load			= temp_load;
			temp_redist_metric_ptr->mtu				= temp_mtu;
			temp_redist_metric_ptr->bandwidth		= temp_band;
			temp_redist_metric_ptr->delay			= temp_delay;
			}
		else
			{
			/* If we are here then this means that the metrics are either 		*/
			/* configured to "Use Default Metric" or "Not Configured"			*/
			/* Both the two cases will be considered same and will use the top	*/
			/* level configured metrics in redistribution attributes. If even	*/
			/* that attribute is set to "Not Configured" then we will call the	*/
			/* default interface information API to obtain metric components	*/
			if (default_metric.mtu 			== IGRPC_REDIST_METRIC_NOT_CONFIGURED ||
				 default_metric.load 		== IGRPC_REDIST_METRIC_NOT_CONFIGURED ||
   				 default_metric.delay 		== IGRPC_REDIST_METRIC_NOT_CONFIGURED ||
				 default_metric.bandwidth 	== IGRPC_REDIST_METRIC_NOT_CONFIGURED || 
				 default_metric.reliability == IGRPC_REDIST_METRIC_NOT_CONFIGURED)
				{
				/* If the default metric is not configured then call default	*/
				/* redist API to get the default metrics for this source and	*/
				/* destination protocol pair 									*/ 
				api_default_metric = ip_rte_support_default_metric_get (route_proto,
												IPC_DYN_RTE_IGRP, ip_module_data_ptr->vendor_name,
												ip_module_data_ptr->os_version_str);

				/* Interpret the default metric codes obtained from API			*/	
				ip_rte_support_default_metric_interpret (IPC_DYN_RTE_IGRP, &api_default_metric, &redist_enable);

				/* If redist is disabled, then just continue with next row		*/
				if (redist_enable == OPC_FALSE)
					continue;
			
				/* Create the object which will store the redist metric info	*/
				temp_redist_metric_ptr = (IgrpT_Redist_Set *) op_prg_mem_alloc (sizeof (IgrpT_Redist_Set));
				
				/* Use the value returned by API as the new metrics				*/
				temp_redist_metric_ptr->mtu			= api_default_metric;
				temp_redist_metric_ptr->load		= api_default_metric;
				temp_redist_metric_ptr->delay		= api_default_metric;
				temp_redist_metric_ptr->bandwidth	= api_default_metric;
				temp_redist_metric_ptr->reliability = api_default_metric;
				}
			else
				{
				/* Else, check to see if redistribution has been enabled		*/
				/* through the protocol using the Default Metric, but the 		*/
				/* Default Metric hasn't been changed.							*/
				/* If this is the case, write a warning to the simulation log.	*/
				/* Check if we are redistributing with default metric equal zero*/
				/* This can lead to problems w/ redistribution 					*/
				if (default_metric.mtu == 0 &&
					default_metric.load == 0 &&
					default_metric.delay == 0 &&
					default_metric.bandwidth == 0 && 
					default_metric.reliability == 0)
					{
					/* Write a warning that redistribution is enabled without changing default values */
					ipnl_redist_default_warn (route_proto, own_id, "IGRP");
					}
				/* Use the default values								*/
				temp_redist_metric_ptr = &default_metric;
				}
			}
		
		if (route_proto == IPC_DYN_RTE_BGP)
			op_ima_obj_attr_get (redis_child, "Redistribution Type", &bgp_redist_type);
		else
			bgp_redist_type = IPC_REDIST_NOT_BGP;
		
		/* Read the route map label */
		op_ima_obj_attr_get (redis_child, "Route Map / Route Policy", &temp_label);
	
		/* If the route map has been set, save the value */
		if (strcmp (temp_label, "None") != 0)
			{
			/* Obtain the current route map entry from the table of entries 	*/
			rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (ip_module_data_ptr->rte_map_table, temp_label);
			}	

		/* Redistribution will not happen if a valid metric is not set		*/
		/* either through redistribution metric configuration or through	*/
		/* default metric configuration, unless a route-map with 			*/
		/* "set metric" statement is applied.  Check whether a route-map 	*/
		/* "set metric" statement is applied on this redistribution if the	*/
		/* configured metric is invalid										*/
		if (api_default_metric == IpC_Invalid_Metric)
			{
			if ((rte_map_entry_ptr == OPC_NIL) ||
				(Ip_Rte_Map_Has_Set_Metric_Statement (rte_map_entry_ptr) == OPC_FALSE))
				{
				prg_mem_free (temp_redist_metric_ptr);
				continue;
				}			
			}				
		
		/* If this routing protocol is to be redistributed, then it needs	*/
		/* to be entered into the redistribution matrix kept by IP.			*/
		/* This is a continuation of the four step process.					*/
		
		/* All redistribution information for this routing process needs to	*/
		/* be kept in a redistribution matrix that will be available to IP.	*/
		/* Create a redistribution matrix entry with the routing process	*/
		/* object just created for IGRP as the TO routing process.  All		*/
		/* routing processes that IGRP will redistribute will be placed in	*/
		/* the corresponding list.											*/	
		Inet_Cmn_Rte_Table_Install_Redist_Matrix_Entry (ip_cmn_rte_table, igrp_unique_proc_id,
			redist_routeproc_id, temp_redist_metric_ptr, bgp_redist_type, InetC_Addr_Family_v4, rte_map_entry_ptr);	
		}
   
	FOUT;
	}

static IgrpT_Route *
igrp_redist_get_best_route (int redist_type, IpT_Cmn_Rte_Table_Entry *ip_route_ptr, IpT_Rte_Proc_Id *ext_rte_proto)
	{
	IgrpT_Route *			temp_route_ptr = OPC_NIL;
	int						i;
	IpT_Next_Hop_Entry *	ip_next_hop_ptr = OPC_NIL;
	IpT_Backup_Entry *		ip_backup_entry_ptr = OPC_NIL;
	void *					rte_entry_ptr = OPC_NIL;
	Boolean					rte_map_accept;
	IpT_Rte_Proc_Id			temp_proto;
	IpT_Rte_Map_Entry* 		rte_map_entry_ptr = OPC_NIL;
	Boolean					is_edited		= OPC_FALSE;
	IpT_Address				next_hop_net;
	IpT_Port_Info			port_info;
	int						absolute_metric 	= -1;
	
	/** This function will return a IGRP route entry which contains				**/
	/** information on the best redistributed route from the IP table for this	**/
	/** network.  How it finds the best route depends on the redistrbution type	**/
	/** It will also return the routing protocol of the best route in the		**/
	/** ext_rte_proto pointer.													**/
	
	FIN (igrp_redist_get_best_route (redist_type, ip_route_ptr, ext_rte_proto));

	/* Create the new EIGRP dest pointer which will store the information		*/
	/* being sent back.															*/
	
	if (redist_type == IPC_REDIST_TYPE_WITHDRAW)
		{
		/** The redistribution message sent was a withdraw message.  Just		**/
		/** return NIL and exit out of the function.							**/
		
		/* Set the ext_rte_proto pointer										*/
		*ext_rte_proto = ip_route_ptr->route_src_proto;
		
		FRET (OPC_NIL);
		}
	
	else if (redist_type == IPC_REDIST_TYPE_UPDATE_DIRECT)
		{
		/** The redistribution type is an update message, where the routing		**/
		/** protocol in the IP table is a directly connected route.				**/
		
		/* For directly connected routes, there will only be a single next hop.	*/
		/* Get a handle on the information for that single next hop.			*/
		ip_next_hop_ptr = (IpT_Next_Hop_Entry *) op_prg_list_access (ip_route_ptr->next_hop_list, OPC_LISTPOS_HEAD);
		
		/* If this process redistributes directly connected, then the directly	*/
		/* connected route will be used as the best route.  Otherwise, the		*/
		/* protocol with the best admin weight from the backup list will be		*/
		/* used as the best route.												*/
		if (ip_cmn_rte_table_process_redistributes_direct (ip_cmn_rte_table, igrp_unique_proc_id, InetC_Addr_Family_v4))
			{
			/** This process does redistribute directly connected routes.		**/
			/** Make sure that the directly connected route passes the route	**/
			/** filters.														**/
			
			/* Set the temp proto variable to make the code cleaner.			*/
			temp_proto = ip_route_ptr->route_src_proto;
			
			/* Allocate a IgrpT_Route object (the first) for this				*/
			/* destination.														*/
			temp_route_ptr = igrp_new_route_create ();
			
			/* Get the network (IP) address of the next hop of this ext.		*/
			/* route.															*/
			next_hop_net = ip_default_smask_create (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr));

			/* Update the newly create route with the next hop info.			*/
			temp_route_ptr->next_net_addr = IpI_Default_Addr;//ip_address_mask (ip_next_hop_ptr->next_hop, next_hop_net);

			/* Find out the inteface to be used to reach the neighbor.			*/
			ip_rte_addr_local_network (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr),
				ip_module_data_ptr, OPC_NIL, &port_info, OPC_NIL);
			
			temp_route_ptr->out_intf_index = ip_rte_intf_tbl_index_from_port_info_get (ip_module_data_ptr, port_info);
			
			/* Make sure all the metrics fields are known and if not then		*/
			/* calculate them													*/
			absolute_metric = igrp_redist_metrics_resolve (temp_route_ptr,
				(IgrpT_Redist_Set *) Ip_Cmn_Rte_Table_Redist_Metric_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto));
			
			/* If absolute metric should be used (i.e. its not -1) then use		*/
			/* it else use the formula to calculate metrics						*/
			if (absolute_metric != -1)
				temp_route_ptr->metric = absolute_metric;
			else
				temp_route_ptr->metric = igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
												temp_route_ptr->reliability, temp_route_ptr->load);
			
			/* Free the memory allocated by the default subnet mask creation*/
			ip_address_destroy (next_hop_net);

			/* Initialize the rte map result									*/
			rte_map_accept = OPC_TRUE;
			rte_map_entry_ptr = (IpT_Rte_Map_Entry*) Inet_Cmn_Rte_Table_Redist_Rte_Map_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto, InetC_Addr_Family_v4);
	
			if (rte_map_entry_ptr != OPC_NIL)
				{
				/* Get a handle on the route in the originating routing			*/
				/* protocol's routing table.									*/
				rte_entry_ptr = ip_route_ptr;
		
				/* Call the function which will apply the route maps.			*/
				/* If there are no route maps configured, this function will	*/
				/* return TRUE.													*/
				rte_map_accept = (int) Ip_Rte_Map_To_Route_Apply (ip_module_data_ptr->rte_map_table,
														 rte_map_entry_ptr,
														 rte_entry_ptr, 
														 (void *) temp_route_ptr,
														 OPC_TRUE,
														 ip_module_data_ptr->acl_as_path_table,
														 ip_module_data_ptr->acl_comm_table,
														 ip_module_data_ptr->acl_ext_table,
														 ip_module_data_ptr->acl_pre_table,
														 IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (temp_proto),
														 IPC_DYN_RTE_IGRP,
														 &is_edited);
				
				/* Now if rte was edited then cost must be recalculated, given	*/
				/* the new metrics												*/
				if (is_edited == OPC_TRUE)
					temp_route_ptr->metric = igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
						temp_route_ptr->reliability, temp_route_ptr->load);
				}
			
			/* Check if the route has a valid metric.  If not do not accept.	*/
			if (temp_route_ptr->metric == IpC_Invalid_Metric)
				rte_map_accept = OPC_FALSE;			
			
			if (rte_map_accept)
				{
				/** The directly connected route does pass the route filters.	**/
				/** Set the best route to be the directly connected route.		**/
			
				/* Set the source protocol for this route to be directly		*/
				/* connected													*/
				*ext_rte_proto = temp_proto;
				
				/* Return the best route and exit out of the function.			*/
				FRET (temp_route_ptr);
				}
			
			/* No longer need the IGRP route so destroy it.						*/
			op_prg_mem_free (temp_route_ptr);

			}
			
		/** This process does not redistribute directly connected routes.	**/
		/** Go through the backup list for this IP route.  The list is		**/
		/** ordered by admin weight.  The first protocol which passes the	**/
		/** filters/map should be used as the best route and returned.		**/
			
		if ((ip_route_ptr->backup_list != OPC_NIL) &&
			(op_prg_list_size (ip_route_ptr->backup_list) > 0))
			{
			/** There are entries in the backup list.						**/
			
			/* Loop through each entry in the backup list.  Return the		*/
			/* first entry which passes the route filters.					*/
			for (i = 0; i < op_prg_list_size (ip_route_ptr->backup_list); i ++)
				{
				/* Get a handle on the ith backup entry.					*/
				ip_backup_entry_ptr = (IpT_Backup_Entry *) op_prg_list_access (ip_route_ptr->backup_list, i);
					
				/* Set the temp proto variable to make the code cleaner.	*/
				temp_proto = ip_backup_entry_ptr->route_proto;
				
				/* Allocate a IgrpT_Route object (the first) for this			*/
				/* destination.													*/
				temp_route_ptr = igrp_new_route_create ();
			
				/* Get the network (IP) address of the next hop of this ext.	*/
				/* route.														*/
				next_hop_net = ip_default_smask_create (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr));

				/* Update the newly create route with the next hop info.		*/
				temp_route_ptr->next_net_addr = IpI_Default_Addr;//ip_address_mask (ip_next_hop_ptr->next_hop, next_hop_net);

				/* Find out the inteface to be used to reach the neighbor.		*/
				ip_rte_addr_local_network (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr),
					ip_module_data_ptr, OPC_NIL, &port_info, OPC_NIL);
				temp_route_ptr->out_intf_index = ip_rte_intf_tbl_index_from_port_info_get (ip_module_data_ptr, port_info);

				/* Make sure all the metrics fields are known and if not then	*/
				/* calculate them												*/
				absolute_metric = igrp_redist_metrics_resolve (temp_route_ptr,
					(IgrpT_Redist_Set *) Ip_Cmn_Rte_Table_Redist_Metric_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto));
				
				/* If absolute metric should be used (i.e. its not -1) then use	*/
				/* it else use the formula to calculate metrics					*/
				if (absolute_metric != -1)
					temp_route_ptr->metric = absolute_metric;
				else
					temp_route_ptr->metric =  igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
												temp_route_ptr->reliability, temp_route_ptr->load);

				/* Free the memory allocated by the default subnet mask creation*/
				ip_address_destroy (next_hop_net);
				
				rte_map_entry_ptr = (IpT_Rte_Map_Entry*) Inet_Cmn_Rte_Table_Redist_Rte_Map_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto, InetC_Addr_Family_v4);
				/* Initialize the rte map result							*/
				rte_map_accept = OPC_TRUE;					
					
				if (rte_map_entry_ptr != OPC_NIL)
					{
					/* Get a handle on the route in the originating routing			*/
					/* protocol's routing table.									*/
					rte_entry_ptr = ip_backup_entry_ptr->route_src_obj_ptr;
		
					/* Call the function which will apply the route maps.			*/
					/* If there are no route maps configured, this function will	*/
					/* return TRUE.													*/
					rte_map_accept = Ip_Rte_Map_To_Route_Apply (ip_module_data_ptr->rte_map_table,
															 rte_map_entry_ptr,
															 rte_entry_ptr, 
															 (void *) temp_route_ptr,
															 OPC_TRUE,
															 ip_module_data_ptr->acl_as_path_table,
															 ip_module_data_ptr->acl_comm_table,
															 ip_module_data_ptr->acl_ext_table,
															 ip_module_data_ptr->acl_pre_table,
															 IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (temp_proto),
															 IPC_DYN_RTE_IGRP,
															 &is_edited);
					
					/* Now if rte was edited then cost must be recalculated, given	*/
					/* the new metrics												*/
					if (is_edited == OPC_TRUE)
						temp_route_ptr->metric = igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
							temp_route_ptr->reliability, temp_route_ptr->load);
					}		
		
				/* Check if the route has a valid metric.  If not do not accept.	*/
				if (temp_route_ptr->metric == IpC_Invalid_Metric)
					rte_map_accept = OPC_FALSE;			
				
				if (rte_map_accept)
					{
					/** This route does pass the route filters.  Set the	**/
					/** best route as this route and return.				**/
						
					/* Set the source protocol for this route to be this	*/
					/* protocol of this backup entry.						*/
					*ext_rte_proto = temp_proto;
					
					/* Return the best route and exit out of the function.	*/
					FRET (temp_route_ptr);
					}
				/* No longer need the IGRP route so destroy it.						*/
				op_prg_mem_free (temp_route_ptr);
				}
			}
		}
	else
		{
		/** The redist type is either an UPDATE or an ADD.						**/
		/** Instead of searching through the backup list as with directly		**/
		/** connected routes, search through the next hop list.  The first next	**/
		/** hop which passes filters should be used as the best route.			**/
		
		/* Loop through each entry in the next hop list.  Return the first		*/
		/* entry which passes the route filters.								*/
		for (i = 0; i < op_prg_list_size (ip_route_ptr->next_hop_list); i ++)
			{
			/* Get a handle on the ith next hop entry.							*/
			ip_next_hop_ptr = (IpT_Next_Hop_Entry *) op_prg_list_access (ip_route_ptr->next_hop_list, i);
			
			/* Set the temp proto variable to make the code cleaner.			*/
			temp_proto = ip_route_ptr->route_src_proto;
			
			/* Allocate a IgrpT_Route object (the first) for this				*/
			/* destination.														*/
			temp_route_ptr = igrp_new_route_create ();

			/* Get the network (IP) address of the next hop of this ext.	*/
			/* route.														*/
			next_hop_net = ip_default_smask_create (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr));

			/* Update the newly create route with the next hop info.		*/
			temp_route_ptr->next_net_addr = IpI_Default_Addr;//ip_address_mask (ip_next_hop_ptr->next_hop, next_hop_net);

			/* Find out the inteface to be used to reach the neighbor.		*/
			ip_rte_addr_local_network (ip_cmn_rte_table_next_hop_addr_get (ip_next_hop_ptr),
				ip_module_data_ptr, OPC_NIL, &port_info, OPC_NIL);
			temp_route_ptr->out_intf_index = ip_rte_intf_tbl_index_from_port_info_get (ip_module_data_ptr, port_info);

			/* Make sure all the metrics fields are known and if not then		*/
			/* calculate them													*/
			absolute_metric = igrp_redist_metrics_resolve (temp_route_ptr,
									(IgrpT_Redist_Set *) Ip_Cmn_Rte_Table_Redist_Metric_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto));
			
			/* If absolute metric should be used (i.e. its not -1) then use		*/
			/* it else use the formula to calculate metrics						*/
			if (absolute_metric != -1)
				temp_route_ptr->metric = absolute_metric;
			else
				temp_route_ptr->metric = igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
											temp_route_ptr->reliability, temp_route_ptr->load);

			/* Free the memory allocated by the default subnet mask creation*/
			ip_address_destroy (next_hop_net);
			
			/* Initialize the rte map result									*/
			rte_map_accept = OPC_TRUE;
			rte_map_entry_ptr = (IpT_Rte_Map_Entry*) Inet_Cmn_Rte_Table_Redist_Rte_Map_Get (ip_cmn_rte_table, igrp_unique_proc_id, temp_proto, InetC_Addr_Family_v4);
	
			if (rte_map_entry_ptr != OPC_NIL)
				{
				/* Get a handle on the route in the originating routing			*/
				/* protocol's routing table.									*/
				rte_entry_ptr = ip_route_ptr->route_src_obj_ptr;
		
				/* Call the function which will apply the route maps.			*/
				/* If there are no route maps configured, this function will	*/
				/* return TRUE.													*/
				rte_map_accept = Ip_Rte_Map_To_Route_Apply (ip_module_data_ptr->rte_map_table,
														 rte_map_entry_ptr,
														 rte_entry_ptr, 
														 (void *) temp_route_ptr,
														 OPC_TRUE,
														 ip_module_data_ptr->acl_as_path_table,
														 ip_module_data_ptr->acl_comm_table,
														 ip_module_data_ptr->acl_ext_table,
														 ip_module_data_ptr->acl_pre_table,
														 IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (temp_proto),
														 IPC_DYN_RTE_IGRP,
														 &is_edited);
				
				/* Now if rte was edited then cost must be recalculated, given	*/
				/* the new metrics												*/
				if (is_edited == OPC_TRUE)
					temp_route_ptr->metric = igrp_metric_compute (temp_route_ptr->delay, temp_route_ptr->bandwidth,
						temp_route_ptr->reliability, temp_route_ptr->load);
				}
			
			/* Check if the route has a valid metric.  If not do not accept.	*/
			if (temp_route_ptr->metric == IpC_Invalid_Metric)
				rte_map_accept = OPC_FALSE;			
			
		
			if (rte_map_accept)
				{
				/** This route does pass the route filters.  Set the best route	**/
				/** as this route and return.									**/
				
				/* Set the source protocol for this route to be this			*/
				/* protocol of this backup entry.								*/
				*ext_rte_proto = temp_proto;
				
				/* Return the best route and exit out of the function.			*/
				FRET (temp_route_ptr);
				}

			/* No longer need the IGRP route so destroy it.						*/
			op_prg_mem_free (temp_route_ptr);
			}
		}
	
	/** There was no route which passed the route filters.  Return NIL.			**/
	
	FRET (OPC_NIL);
	}
	
static void
igrp_start_flush (int dest_index)
	{
	IgrpT_Destination*	dest_ptr;
	Ici*				flush_timer_ici_ptr;

	/* This function will start the flush timer for the given destination in IGRPs route table */
   	/* Necessary for directly connected networks that never have the flush timer started.	*/
	FIN (igrp_start_flush (int dest_index));
	
	dest_ptr = route_table->dest_ptr_array [dest_index];
	
	/* Create the flush_timer interrupt ICI. Once the timer expires, this ICI will be destroyed.	*/
	flush_timer_ici_ptr = op_ici_create ("igrp_timer");

    /* We need to install the ici with info about the destination.	*/
    op_ici_attr_set (flush_timer_ici_ptr, "dest_index", dest_index);
    op_ici_attr_set (flush_timer_ici_ptr, "route_index", IGRPC_NO_ROUTE_CODE);
    op_ici_install (flush_timer_ici_ptr);

    /* Restart the flush timer -- don't schedule if IGRP efficiency mode	*/
	/* is "on" (indicated by an infinite timer value.)						*/
	if (flush_val != IGRPC_TIMER_INFINITY)
		dest_ptr->flush_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_FLUSH_VALUE, IGRPC_TIMER_CODE);
	FOUT;

	}

static void
igrp_packet_destroy (void)
	{
	Packet*					pkptr;
	Ici*					intrpt_ici_ptr;
	IgrpT_Rte_Update_Set*	route_update_set_ptr;
	
	/* Destroy a packet received before this process initializes */
	FIN (igrp_packet_destroy () );
	
	/* Obtain the packet to be destroyed */
	pkptr = op_pk_get (IGRP_INSTRM);
	
	/* Must destroy ICI with packet */
	intrpt_ici_ptr = op_intrpt_ici ();
	op_ici_destroy (intrpt_ici_ptr);
	
	/* If the packet contains route information, destroy it */
	op_pk_nfd_get (pkptr, "routing information", &route_update_set_ptr);
	igrp_rte_update_set_destroy (route_update_set_ptr);
	
	op_pk_destroy (pkptr);
	
	FOUT;
	}

static void
igrp_intf_info_read (IpT_Interface_Info *intf_info_ptr, IgrpT_Interface_Info* igrp_intf_info_ptr, Objid row_objid)
	{
	Objid						intf_filter_objid;

	/** Function to read in the information stored in a row of the	**/
	/** Interface Information or the Subinterface Information		**/
	/** compound attribute under IGRP Parameters					**/
	
	FIN (igrp_intf_info_read (intf_info_ptr, igrp_intf_info_ptr, row_objid));

	if (OPC_OBJID_INVALID == row_objid)
		{
		/* There we insufficient rows under the IGRP parameters		*/
		/* attribute just assign default values for all attributes	*/
		igrp_intf_info_ptr->operational_mode = IgrpC_Mode_Listen_Send;
		igrp_intf_info_ptr->filter_ptr = Ip_Acl_Filter_Read (ip_module_data_ptr, OPC_OBJID_INVALID, rtr_filter_ptr);

		/* Print message in simulation log explaining to user that	*/
		/* a row is missing from the interface (or subinterface)	*/
		/* information attribute.									*/
		if (ip_rte_intf_is_physical (intf_info_ptr))
			{
			if (!intf_missing_rows_flag)
				igrp_intf_table_attr_log_write ();
			
			/* Make sure that this message is only printed once.	*/
			intf_missing_rows_flag = OPC_TRUE;
			}
		else
			{
			/* This is a subinterface, so the interface row number	*/
			/* needs to be sent along also.							*/
			if (!subintf_missing_rows_flag)
				igrp_subintf_table_attr_log_write (ip_rte_intf_name_get (intf_info_ptr));
		
		    /* Make sure that this message is only printed once		*/
			/* for each physical interface.							*/
			subintf_missing_rows_flag = OPC_TRUE;
			}
		}
	else
		{
		op_ima_obj_attr_get (row_objid, "Silent Mode", &(igrp_intf_info_ptr->operational_mode));

		/* Read the "Route Filters" attribute */
		op_ima_obj_attr_get (row_objid, "Route Filters", &intf_filter_objid);
		igrp_intf_info_ptr->filter_ptr = Ip_Acl_Filter_Read (ip_module_data_ptr, intf_filter_objid, rtr_filter_ptr);
		
		if (intf_info_ptr->user_metrics->delay == -1.0)
			{
			/* The delay attribute in Metric table is just "Default".	*/
			/* Compute delay using igrp_metric_support.gdf based 		*/
			/* on physical interface speed .							*/
			igrp_delay_from_iface_speed_compute (
				intf_info_ptr->phys_intf_info_ptr->link_bandwidth, &igrp_intf_info_ptr->delay);
			}
		else
			{
			/* Delay was specified by the user */
			igrp_intf_info_ptr->delay = intf_info_ptr->user_metrics->delay;			
			}
		
		/* Special treatment for unconnected interfaces. Unconnected interface should appear in the	*/
		/* protocol's routing table, but no routing messages should be sent out on it. This is 		*/
		/* equivalent to setting the interface to a passive mode.									*/
		if (intf_info_ptr->phys_intf_info_ptr->intf_status == IpC_Intf_Status_Unconnected)
			{
			igrp_intf_info_ptr->operational_mode = IgrpC_Mode_Listen_Only;
			}
		}

	FOUT;
	}

static Boolean
igrp_enabled_on_intf (IpT_Interface_Info* phys_intf_info_ptr, int table_index)
	{
	int 				subintf_index;
	int					intf_index;

	/** Function to determine whether IGRP is enabled a physical**/
	/** interface or any of its subinterfaces.					**/
	
	FIN (igrp_enabled_on_intf (phys_intf_info_ptr, table_index));

	/* Make sure that the given interface is a physical interface*/
	if (! ip_rte_intf_is_physical (phys_intf_info_ptr))
		{
		op_sim_end ("Error in IGRP:", "In igrp_enabled_on_intf, the interface",
					"specified is not a physical interface.", OPC_NIL);
		}

	/* Loop through the physical interface and its subinterfaces*/
	/* and check if IGRP is enabled on any of them.				*/
	for (subintf_index = IPC_SUBINTF_PHYS_INTF;
		 subintf_index < ip_rte_num_subinterfaces_get (phys_intf_info_ptr);
		 subintf_index++)
		{
		/* Get the intf_index corresponding to this subinterface*/
		intf_index = ip_rte_subintf_index_get (ip_module_data_ptr, table_index, subintf_index);
		if (igrp_intf_table.intf_info_array[intf_index].operational_mode != IgrpC_Mode_Disabled)
			{
			/* IGRP is enabled on this interface. Return true	*/
			FRET (OPC_TRUE);
			}
		}

	/* IGRP is not enabled on the physical interface or any of	*/
	/* the subinterfaces, Return false.							*/
	FRET (OPC_FALSE);
	}

static void
igrp_init_ip_attrs_get (void)
	{
	List						proc_record_handle_list;
	int							record_handle_list_size;
	OmsT_Pr_Handle				process_record_handle;

	/** Function to discover the ip process and initialize the 		**/
	/** appropriate state variables.								**/

	FIN (igrp_init_ip_attrs_get (void));

	/* Obtain the process record handle of the ip process in the local node.	*/
	op_prg_list_init (&proc_record_handle_list);
	
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list, 
		"node objid", 		OMSC_PR_OBJID, 		own_node_objid, 
		"protocol", 		OMSC_PR_STRING, 	"ip",
		"gateway node", 	OMSC_PR_STRING, 	"gateway", 
		OPC_NIL);

	/* An error should be created if there is more than one ip process in the 	*/
	/* local node, or if no match is found.										*/
	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	if (record_handle_list_size != 1)
		{
		igrp_ip_conf_err_log_write ();
		op_sim_end ("Error: either zero or several ip processes found in the local node", "", "", "");
		}
	else
		{
		/* The local node is a gateway.			*/
		gateway_status = OPC_TRUE;

		/* Access the process record handle.	*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);
		
		/* Obtain the reference to the 'common route table'				*/
		/* instantiated and published by IP.							*/
		oms_pr_attr_get (process_record_handle, "ip route table", OMSC_PR_POINTER, &ip_cmn_rte_table);
		
		/* Obtain a pointer to the Module data structure maintained by ip*/
		oms_pr_attr_get (process_record_handle, "module data", OMSC_PR_POINTER, &ip_module_data_ptr);
		
		/* Assign a unique name to this IGRP process.  It will include	*/
		/* the name of the routin protocol, which in this case is IGRP,	*/
		/* and the AS number of this process.							*/
		/* Once the unique name is obtained, this process can be		*/
		/* registered in IPs list of all routing processes.				*/
		igrp_unique_proc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_IGRP, IPC_NO_MULTIPLE_PROC);
		Ip_Cmn_Rte_Table_Install_Routing_Proc (ip_cmn_rte_table, igrp_unique_proc_id, op_pro_self ());		

		/* Obtain IGRP's redistribution parameters */
		igrp_redist_init();

		/* Make sure that the IGRP silent mode is not active. 	*/
		/* For all gateways the silent mode must be disabled.	*/
		if (igrp_silent_process == OPC_BOOLINT_ENABLED)
			{
			/* Generate a simulation log message, warning the	*/
			/* user of this condition just in case this is		*/
			/* being done in error.								*/
			igrp_silent_attr_log_write ();
			}
		}

	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	/* Deallocate the tempopary list pointer.   */
	while (record_handle_list_size > 0)
		{
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
		record_handle_list_size --;
		}

	FOUT;
	}

static void
igrp_dir_conn_rte_add (int intf_index, Boolean cancel_timers)
	{
	int					ip_internal_address;
	IgrpT_Destination*	dest_ptr;
	IgrpT_Route*		route_ptr;
	IpT_Port_Info		port_info;
	IpT_Address_Range*	addr_range_ptr;
	IpT_Address			network_address;
	IpT_Interface_Info*	ip_iface_elem_ptr;
	int					jth_2ndary_addr;
	int					k, number_routes;
	
	IpT_Cmn_Rte_Table* 		ip_rte_table_ptr;
	IpT_Rte_Proc_Id 		igrp_id;
	int						admin_dist;

	/** Adds a route to the networks connected to the primary	**/
	/** and secondary addresses of the specified interface.		**/

	FIN (igrp_dir_conn_rte_add (intf_index));

	/* Obtain a pointer to the interface information of the		*/
	/* specified interface.										*/
	ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, intf_index);

	/* Create a port_info structure that will be used while		*/
	/* adding routes to the IP common route table.				*/
	port_info = ip_rte_port_info_create (intf_index, ip_rte_intf_name_get (ip_iface_elem_ptr));

	/* Add a routing entry for the primary address and each secondary address	*/
	/* Note that a secondary addr index of -1 refers to the primary address.	*/
	for (jth_2ndary_addr = -1; 
		 jth_2ndary_addr < ip_rte_intf_num_secondary_addresses_get (ip_iface_elem_ptr); 
		 jth_2ndary_addr ++)
		{
		/* Obtain reference to address_range */
		addr_range_ptr = 
			ip_rte_intf_secondary_addr_range_get (ip_iface_elem_ptr, jth_2ndary_addr);
		
		/* Obtain the network address and convert it to fast address */
		network_address = ip_address_mask (addr_range_ptr->address, addr_range_ptr->subnet_mask);
		ip_internal_address = ip_rtab_network_convert (network_address);

		dest_ptr = route_table->dest_ptr_array [ip_internal_address];

		/* If the cancel_timers flag is set, cancel any timers associated		*/
		/* with this destination.												*/
		if (cancel_timers)
			{
			/* Since this is a local interface, there is no need to restart timers.	*/
			/* However, we might need to cancell them.								*/
			/* Find the number of destinations.									*/
			number_routes = op_prg_list_size (dest_ptr->route_lptr);
	
			for (k = 0; k < number_routes; k++)
				{
				/* Access the route from the route list.	*/
				route_ptr = (IgrpT_Route*) op_prg_list_access (dest_ptr->route_lptr, k);
			
				/* Cancell the invalid timer.	*/
				if (op_ev_valid (route_ptr->timeout_timer) == OPC_TRUE) 
					{
					op_ev_cancel (route_ptr->timeout_timer);	
					}
				}
	
			/* Cancell the holddown and flush timers.	*/
			igrp_timer_event_cancel (dest_ptr->flush_timer, active_event_lptr);
			
			if (dest_ptr->holddown == OPC_TRUE)
				{
				igrp_timer_event_cancel (dest_ptr->holddown_timer, active_event_lptr);
				}
			}

		/* Note that IGRP routing protocol did not have anything to do	*/
		/* with learning of this network as it is locally connected.	*/
		dest_ptr->learnt_from = IgrpC_Net_Directly_Connected;

		/* Store the destination network information.					*/
		dest_ptr->dest_net_addr = ip_address_copy (network_address);

		/* Indicate that this is a valid dest network for this router.	*/
		dest_ptr->valid = OPC_TRUE;

		/* The route information about this network is not in holddown.	*/
		dest_ptr->holddown = OPC_FALSE;

		/* Add a zero-metric route to the destination's list. The dest	*/
		/* network is the same as the next hop for adjacent gateways.	*/
		route_ptr = igrp_new_route_create ();
		route_ptr->next_net_addr = addr_range_ptr->address;
		route_ptr->out_intf_index = intf_index;

		/* Set the metric parameters for this directly connected interface */
		igrp_direct_conn_interface_metric_params_update (ip_iface_elem_ptr, route_ptr, intf_index);

		route_ptr->metric = igrp_metric_compute (route_ptr->delay, route_ptr->bandwidth, route_ptr->reliability, route_ptr->load);
		dest_ptr->best_metric = route_ptr->metric;
		
		/* Insert the new route in the destination path list.			*/
		op_prg_list_insert (dest_ptr->route_lptr, route_ptr, OPC_LISTPOS_TAIL);

		/* Cache to avoid compilation problems with macros and SVs.	*/
		ip_rte_table_ptr = ip_cmn_rte_table;
		igrp_id = igrp_unique_proc_id;
		admin_dist = admin_distance;
		
		/* Add an entry in the routing table */
		Igrp_Support_Cmn_Rte_Table_Entry_Add (
			ip_rte_table_ptr, (void*) dest_ptr, network_address,
			ip_default_smask_create (network_address), addr_range_ptr->address,
			port_info, 0, igrp_id, admin_dist,
			route_table->igrp_per_prefix_distance_array_pptr,
			route_table->igrp_per_prefix_distance_array_size);
		}
	
	FOUT;
	}
	
static void
igrp_rte_table_to_ot_export (void* PRG_ARG_UNUSED(data_ptr), int code )
	{
	char						this_node_name [OMSC_HNAME_MAX_LEN];
	
	/** Export the contents of the IGRP route table as a OT Reports.	**/
	FIN (igrp_rte_table_to_ot_export (data_ptr, code));
	
	/* Check if this function is being called for the first time		*/
	/* by this model.													*/
	if (igrp_rte_table_export_time_lptr == OPC_NIL)
		{
		/* Get the Export times for this table							*/
		igrp_rte_table_export_time_lptr = Oms_Ot_Table_Export_Time_Get (own_id, "IGRP Routing Table");
		
		/* If the export times are not configured then return 			*/
		if (igrp_rte_table_export_time_lptr == OPC_NIL)
			FOUT;
		
		/* Open the OT file where all the tables willn be written		*/
		Oms_Ot_File_Open ();
		
		/* Trace for opening the file									*/
		if (op_prg_odb_ltrace_active ("igrp_ot") == OPC_TRUE)
			op_prg_odb_print_major ("Opening OT File", OPC_NIL);
		
		/* Schedule an interrupt to call the export table function 		*/
		/* at next export time configured								*/
		Oms_Ot_Export_Intrpt_Schedule (igrp_rte_table_export_time_lptr, (OmsT_Table_Export_Proc) igrp_rte_table_to_ot_export);
		}
	else
		{
		/* Get own hierarchical name  		*/
		oms_tan_hname_get (own_node_objid, this_node_name);
	
		/* This is an interrupt where we need to export routing table.	*/
		/* Call the function to export IGRP rte table to OT reports		*/
		/* Note: Fourth argument is the "AS Number". For now 			*/
		/* Use the default "AS Number". Replace it with 				*/
		/* actual "AS Number", once multiple processes is implemented	*/
		igrp_ot_rte_table_export (route_table, ip_module_data_ptr, this_node_name, code, IPC_DEFAULT_PROCESS_ID);
			
		/* Trace for exporting to the OT file							*/
		if (op_prg_odb_ltrace_active ("igrp_ot") == OPC_TRUE)
				op_prg_odb_print_major ("Exporting to OT File", OPC_NIL);
		
		/* Check if a next export needs to be scheduled?				*/
		if (op_prg_list_size (igrp_rte_table_export_time_lptr) <= 0)
			{
			op_prg_mem_free (igrp_rte_table_export_time_lptr);
			
			/* Close the OT file when all the tables are written		*/
			Oms_Ot_File_Close ();
		
			/* Trace for closing the file								*/
			if (op_prg_odb_ltrace_active ("igrp_ot") == OPC_TRUE)
				op_prg_odb_print_major ("Closing OT File", OPC_NIL);
		
			FOUT;
			}
		
		/* Schedule an interrupt to call the export table function 		*/
		/* at next export time configured								*/
		Oms_Ot_Export_Intrpt_Schedule (igrp_rte_table_export_time_lptr, (OmsT_Table_Export_Proc) igrp_rte_table_to_ot_export);
		}

	FOUT;
	}

static int
igrp_redist_metrics_resolve (IgrpT_Route* route_ptr, IgrpT_Redist_Set* redist_set_ptr)
	{
	IpT_Interface_Info*		ip_iface_elem_ptr 	= OPC_NIL;
	int						dci_default_mtu		= 1500;	
	double					dci_default_delay	= -1.0;
	double					dci_default_bw		= -1.0;
	int						absolute_metric 	= -1;
	
	/* This function makes sure that all the metric components		*/
	/* are known if anything is set to be used depending on			*/
	/* interface then figure it out based on interface being		*/
	/* redistributed												*/
	FIN (igrp_redist_metrics_resolve (<args>));

	/* Check if the redistribution is from static route to EIGRP	*/
	/* In that case API would have returned 1 as default metrics	*/
	if ((redist_set_ptr->delay 			== 1) &&
		(redist_set_ptr->bandwidth 		== 1) &&
		(redist_set_ptr->reliability 	== 1) &&
		(redist_set_ptr->load 			== 1) &&
		(redist_set_ptr->mtu 			== 1))
		{
		/* Yes, API returned 1 that is why all the metric			*/
		/* components are set to 1. Thus in this case, use			*/
		/* an absolute metric of 1 and do not calculate meric		*/
		/* using any formula										*/
		absolute_metric		= 1;
		FRET (absolute_metric);
		}
	
	/* If default metric is invalid need to use metric from route-map*/
	if ((redist_set_ptr->delay == IpC_Invalid_Metric) &&
		(redist_set_ptr->bandwidth == IpC_Invalid_Metric) &&
		(redist_set_ptr->reliability == IpC_Invalid_Metric) &&
		(redist_set_ptr->load == IpC_Invalid_Metric) &&
		(redist_set_ptr->mtu == IpC_Invalid_Metric))
		{
		route_ptr->delay           	= IpC_Invalid_Metric;
		route_ptr->bandwidth       	= IpC_Invalid_Metric;
		route_ptr->reliability 		= IpC_Invalid_Metric;
		route_ptr->mtu             	= IpC_Invalid_Metric;
		route_ptr->load            	= IpC_Invalid_Metric;		
		FRET (IpC_Invalid_Metric);		
		}	
	
	/* If we have valid value for all metric components then use them*/ 		
	if ((redist_set_ptr->delay != IpC_Use_Interface_Info_Metric) &&
		(redist_set_ptr->bandwidth != IpC_Use_Interface_Info_Metric) &&
		(redist_set_ptr->reliability != IpC_Use_Interface_Info_Metric) &&
		(redist_set_ptr->load != IpC_Use_Interface_Info_Metric) &&
		(redist_set_ptr->mtu != IpC_Use_Interface_Info_Metric))
		{
		route_ptr->delay           = redist_set_ptr->delay;
		route_ptr->mtu             = redist_set_ptr->mtu;
	
		if (redist_set_ptr->bandwidth <= 0.0)
			route_ptr->bandwidth = IGRPC_METRIC_INFINITY;
		else
			route_ptr->bandwidth       = ( 1 / redist_set_ptr->bandwidth) * IGRPC_BW_NORMALIZATION_FACTOR_KBPS;
		
		if (redist_set_ptr->reliability <= 0.0)
			route_ptr->reliability = IGRPC_METRIC_INFINITY;
		else
			route_ptr->reliability = redist_set_ptr->reliability;
		
		if (redist_set_ptr->load >= 256.0)
			route_ptr->load = IGRPC_METRIC_INFINITY;
		else
			route_ptr->load = redist_set_ptr->load;
		
		FRET (absolute_metric);
		}
	
	/* Atleast one of the metric value is set to "Use Interface" or	*/
	/* "Not Configured"												*/
	
	/* Consider all values as "Not Configured" and use interface	*/
	/* values or API values											*/
	
	/* Get pointers to the ip and eigrp interface info structures	*/
	/* of the specified interface.									*/
	ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, route_ptr->out_intf_index);
	
	/* Get the interface default information for					*/
	/* this interface, including MTU, Delay and BW info				*/
	ip_rte_support_dci_iface_info_get (ip_iface_elem_ptr, &dci_default_mtu, &dci_default_delay, &dci_default_bw);
		
	/* Resolve the delay value										*/
	/* Make sure iface has valid delay								*/
	if ((ip_iface_elem_ptr->user_metrics != OPC_NIL) &&
		(ip_iface_elem_ptr->user_metrics->delay != -1.0))
		{
		/* Delay was set.											*/
		route_ptr->delay = ip_iface_elem_ptr->user_metrics->delay;
		}
	else
		{
		/* Call the API to figure out default delay value			*/
		/* Divide delay by 10 to change it to "10s of microsecond)	*/
		route_ptr->delay = (dci_default_delay / 10);
		}
	
	/* Resolve the Bandwidth value									*/
	/* Make sure iface has valid bandwidth							*/
	if ((ip_iface_elem_ptr->user_metrics != OPC_NIL) &&
		(ip_iface_elem_ptr->user_metrics->bandwidth != IPC_INTF_SPEED_AUTO_CALCULATE) &&
		(ip_iface_elem_ptr->user_metrics->bandwidth != IPC_UNSPECIFIED_RATE))
		{
		/* Bandwidth was set.									*/
		route_ptr->bandwidth = (1.0 / ip_iface_elem_ptr->user_metrics->bandwidth) * IGRPC_BW_NORMALIZATION_FACTOR_KBPS;
		}
	else
		{
		/* Call the API to figure out default Bandwidth value	*/
		route_ptr->bandwidth = (1.0 / dci_default_bw) * IGRPC_BW_NORMALIZATION_FACTOR_KBPS;
		}
	
	/* Resolve the Load value										*/
	/* Make sure iface has valid load							*/
	if ((ip_iface_elem_ptr->user_metrics != OPC_NIL) &&
		(ip_iface_elem_ptr->user_metrics->load >= 0) &&
		(ip_iface_elem_ptr->user_metrics->load <= 255))
		{
		/* Load was set.										*/
		route_ptr->load = ip_iface_elem_ptr->user_metrics->load;
		}
	else
		{
		/* Use the well known default value of load				*/
		route_ptr->load = 255;
		}
	
	/* Resolve the reliability value								*/
	/* Make sure iface has valid reliability					*/
	if ((ip_iface_elem_ptr->user_metrics != OPC_NIL) &&
		(ip_iface_elem_ptr->user_metrics->reliability >= 0) &&
		(ip_iface_elem_ptr->user_metrics->reliability <= 255))
		{
		/* Reliability was set.									*/
		route_ptr->reliability = ip_iface_elem_ptr->user_metrics->reliability;
		}
	else
		{
		/* Use the well known default value of reliability		*/
		route_ptr->reliability = 255;
		}
	
	/* Resolve the mtu value										*/
	/* Make sure iface has valid mtu							*/
	if (ip_iface_elem_ptr->mtu > 20)
		{
		/* MTU was set.											*/
		route_ptr->mtu = ip_iface_elem_ptr->mtu;
		}
	else
		{
		/* Use the MTU value depending on interface type		*/
		route_ptr->mtu = dci_default_mtu;
		}
		
	FRET (absolute_metric);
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
	void igrp (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_igrp_init (int * init_block_ptr);
	void _op_igrp_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_igrp_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_igrp_alloc (VosT_Obtype, int);
	void _op_igrp_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
igrp (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (igrp ());

		{
		/* Temporary Variables */
		/* Used in IP_NOTIF				*/
		Objid 								intf_info_cattr_objid;
		Objid 								intf_attr_objid;	
		IpT_Intf_Name_Objid_Table_Handle	intf_name_lookup_table;
		
		
		/* Interrupt information vars.	*/
		int							intrpt_type = OPC_INT_UNDEF;
		int							intrpt_code = OPC_INT_UNDEF;
		
		/* Used in INIT. */
		double						new_stop_time;
		int							higher_layer_protocol_type;
		
		/* Filled in WAIT. */
		int							command;
		Packet*						pkptr;
		IpT_Address					src_addr;
		int							i_th_iface;
		IpT_Address					received_intf_addr;
		Ici*						iface_ici_ptr;
		int							received_intf_index;
		
		/* Filled in RESPONSE. */
		int							igrp_total_message_length_bytes;
		IgrpT_Rte_Update_Ptr		route_update_ptr;
		IgrpT_Rte_Update_Set *		route_update_set_ptr;
		int							num_route_updates;
		IpT_Port_Info				port_info;
		
		IpT_Interface_Info*			ip_iface_elem_ptr;
		IgrpT_Destination*			dest_ptr;
		IgrpT_Route*				route_ptr;
		Boolean						trigger_update_signal;
		double						neighbor_metric, metric;
		int							i;
		int							dest_fast_addr, route_index, dest_index;
		Ici*						timer_ici_ptr = OPC_NIL;
		int							intf_index;
		int							interface_table_marker;
		
		/* Used in ExtRoute.	*/
		Ici*						ext_route_iciptr;
		IpT_Redist_Ici_Info *		redist_info_ptr	= OPC_NIL;
		IpT_Cmn_Rte_Table_Entry *	ip_route_ptr = OPC_NIL;
		int							redist_type;
		IpT_Address					dest;
		IpT_Address					dest_mask;
		Boolean						ignore_route;
		IgrpT_Route*				best_igrp_route_ptr;
		IgrpT_Route*				current_route_ptr;
		int							current_route_index;
		IpT_Rte_Proc_Id				ext_rte_proto;
		int							list_size;
		Boolean						odb_message;
		int							old_best_metric;
		
		
		/* Used in failure/recovery.	*/
		Boolean						node_status_change, link_status_change, status_change;
		Objid						fail_rec_obj_id, conn_link_objid;
		double						update_time;
		IgrpT_Interface_Info		igrp_intf_info;
		IpT_Acl_Pre_Override		acl_override;
		/* End of Temporary Variables */


		FSM_ENTER ("igrp")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "INIT", state0_enter_exec, "igrp [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [INIT enter execs]", state0_enter_exec)
				{
				/* Initialize the state variables used in this model. Pass	*/
				/* in the argument signifying that only the state variable	*/
				/* requiring initializations at this time be initialized;	*/
				/* others will be initialized if IGRP is used as a dynamic	*/
				/* routing protocol by the surrounding node.				*/
				igrp_sv_init (OPC_INTRPT_BEGSIM);
				
				/** Register this higher layer protocol with the label	**/
				/** "igrp" and id IpC_Protocol_Igrp.					**/
				
				/* Set the protocol type.							*/
				higher_layer_protocol_type = IpC_Protocol_Igrp;
				
				/* Register this higher layer protocol label with	*/
				/* the given higher layer protocol type.			*/
				Ip_Higher_Layer_Protocol_Register ("igrp", &higher_layer_protocol_type);
				
				/* Read the simulation attribute "IP Routing Table Export/Import" 	*/
				/* The global var. into which this value is store, is initialized	*/
				/* to IP_RTE_TABLE_NON_DET. Checking for this value, eliminates 	*/
				/* multiple calls to op_ima_sim_attr_get ().						*/ 										
				if (routing_table_import_export_flag == IP_RTE_TABLE_NON_DET)
					{
					if (op_ima_sim_attr_exists ("IP Routing Table Export/Import") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_INTEGER, "IP Routing Table Export/Import",
							&routing_table_import_export_flag);
						}
					else
						{
						/* Set it to default */
						routing_table_import_export_flag = IP_RTE_TABLE_EXPORT_IMPORT_NOT_USED;
						}
					}
				op_intrpt_disable (OPC_INTRPT_FAIL,    0, OPC_FALSE);
				op_intrpt_disable (OPC_INTRPT_RECOVER, 0, OPC_FALSE);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"igrp")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "INIT", "igrp [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [INIT exit execs]", state0_exit_exec)
				{
				/* Determine the interrupt details.						*/
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					igrp_packet_destroy ();
					}
				else if ((intrpt_type != OPC_INTRPT_FAIL) && (intrpt_type != OPC_INTRPT_RECOVER))
					{
					intrpt_code = op_intrpt_code ();
				
					/* Initialize the simulation notification log.			*/
					igrp_notification_log_init ();
				
					/* Initialize the state variables used in this model.	*/
					igrp_sv_init (intrpt_type);
				
					/* Obtain the specified delay component value for		*/
					/* computing route metrics. This is provided in form of	*/
					/* an external data file.								*/
					if (igrp_metric_component_table_created == OPC_FALSE)
						{
						/* This global table has not yet been created.		*/
						igrp_metric_component_table_create ();
				
						/* Set flag to indicate that theglobal table has	*/
						/* been created.									*/
						igrp_metric_component_table_created = OPC_TRUE;
						}
				
					/* If we are operating in th eimport mode, we do not	*/
					/* need to perform the following operations.			*/
					if (!IMPORT_TABLE)
						{
						/* Determine if IGRP simulation efficiency is used.		*/
						sim_eff_mode = igrp_sim_eff_mode_determine ();
				
						/* Check for proper specification of timer related values.	*/
						/* Note that if "IGRP Sim Efficiency" is "Enabled", then	*/
						/* appropriate values must be specified to the timers.		*/
						if (sim_eff_mode == IgrpC_Sim_Eff_Enabled)
							{
							/* Generate a simulation log message to indicate that	*/
							/* routing update messages will not be sent after		*/
							/* "IGRP Stop Time".									*/
							igrp_sim_eff_log_write ();
				
							/* Set the stop time to the default, since efficiency	*/
							/* mode is enabled.										*/
							update_stop_time = 365.0;
				
							/* The simulation efficiency mode is enabled. Set the	*/
							/* timeout and garbage collection timer values so that	*/
							/* the model does not generate periodic updates.		*/
							if ((timeout_val != IGRPC_TIMER_INFINITY) || (flush_val != IGRPC_TIMER_INFINITY) || (holddown_val != IGRPC_TIMER_INFINITY))
								{
								timeout_val = IGRPC_TIMER_INFINITY;
								flush_val = IGRPC_TIMER_INFINITY;
								holddown_val = IGRPC_TIMER_INFINITY;
								}
				
							/* Also, make sure that at least a few routing updates	*/
							/* are generated before the stop time.					*/
							if (update_interval >= update_stop_time)
								{
								/* Generate a simulation log message, and set the	*/
								/* stop time to be greater than the update interval	*/
								new_stop_time = (update_interval * 2) + 5.0;
								igrp_stop_time_attr_log_write (update_interval, update_stop_time, new_stop_time);
								update_stop_time = new_stop_time;
								}
				
							/* Set the update stop time based on the model attribute	*/
							/* and simulation attribute comparison.						*/
							if (igrp_stop_time > update_stop_time)
								{
								/*	Modify update stop time as the value assigned to 	*/
								/*	the simulation attribute is greater than the object	*/
								/*	attribute value set at the surrounding node.		*/
								update_stop_time = igrp_stop_time;
								}
							}
						else	
							{
							/* The simulation efficiency mode is disabled.				*/
							if ((timeout_val == IGRPC_TIMER_INFINITY) || (flush_val == IGRPC_TIMER_INFINITY) || (holddown_val == IGRPC_TIMER_INFINITY))
								{
								/* Generate a simulation log message to indicate that	*/
								/* attribute assignments ar ebeing overwritten.			*/
								igrp_timeout_attrs_log_write ();
				
								/* Set the values appropriately.						*/
								timeout_val  = (timeout_val  == IGRPC_TIMER_INFINITY) ? 270.0 : timeout_val;
								flush_val    = (flush_val    == IGRPC_TIMER_INFINITY) ? 630.0 : flush_val;
								holddown_val = (holddown_val == IGRPC_TIMER_INFINITY) ? 270.0 : holddown_val;
								}
							}
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("igrp [INIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (IP_NOTIFICATION)
			FSM_TEST_COND (IMPORT_TABLE)
			FSM_TEST_COND (PKT_IN_INIT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "IP_NOTIFICATION", "", "INIT", "IP_NOTIF", "tr_13", "igrp [INIT -> IP_NOTIF : IP_NOTIFICATION / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "IMPORT_TABLE", "", "INIT", "IMPORT", "tr_97", "igrp [INIT -> IMPORT : IMPORT_TABLE / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "PKT_IN_INIT", "", "INIT", "INIT", "tr_109", "igrp [INIT -> INIT : PKT_IN_INIT / ]")
				FSM_CASE_TRANSIT (3, 0, state0_enter_exec, ;, "default", "", "INIT", "INIT", "tr_105", "igrp [INIT -> INIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (OUTPUT) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "OUTPUT", state1_enter_exec, "igrp [OUTPUT enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [OUTPUT enter execs]", state1_enter_exec)
				{
				/* Output processing is triggered by:												*/
				/*	1) Regular routing updates, which are sent every 90 seconds to each neighboring	*/
				/*	   gateway. Regular updates contain the best path for each destination in the	*/
				/*     routing table.																*/
				/*	2) Triggered updates. Whenever a metric for a route is changed, an update is	*/
				/*     triggered. (This includes the deletion of a destination).					*/
				/*	Unlike in RIP, these updates also contain a path for each destination in the	*/
				/*	routing table, as opposed to only those paths that have changed.				*/
				
				/* In the output state, either a regular or triggered update is generated and sent	*/
				/* out.  In the case of a regular update, the next regular routing update is		*/
				/* scheduled. For both updates, split horizon with poison reverse processing is		*/
				/* done.  This means that all routes whose next gateway is the destination address	*/
				/* of this update are included in the message with a metric of infinity.			*/
				
				/* In the case of a regular update, the next update is scheduled.					*/
				if (intrpt_code == IGRPC_REGULAR_ROUTE_UPDATE)
				    {
				    /*	IGRP update messages are sent in either of the following two cases:			*/
				    /*	 1. IGRP Simulation Efficiency is Disabled									*/
				    /*	 2. IGRP Simulation Efficiency is on but "update stop time" is not exceeded	*/
				 	if ((sim_eff_mode == IgrpC_Sim_Eff_Disabled) || 
						((sim_eff_mode == IgrpC_Sim_Eff_Enabled) && (op_sim_time () + IGRPC_REGULAR_ROUTE_UPDATE_INTERVAL < update_stop_time)))
						{
						route_update_timer = op_intrpt_schedule_self (op_sim_time () + IGRPC_REGULAR_ROUTE_UPDATE_INTERVAL, 
						    IGRPC_REGULAR_ROUTE_UPDATE);
						}
				    }
				
				/* Broadcast the current contents of the maintained IGRP routing table.				*/
				igrp_rte_message_broadcast (number_rte_table_entries, &route_table);
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (OUTPUT) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "OUTPUT", "igrp [OUTPUT exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [OUTPUT exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (OUTPUT) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "OUTPUT", "wait", "tr_22", "igrp [OUTPUT -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (IP_NOTIF) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "IP_NOTIF", state2_enter_exec, "igrp [IP_NOTIF enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [IP_NOTIF enter execs]", state2_enter_exec)
				{
				/* In the init_rte_table state, the IP Interface Table pointer is obtained.	*/
				/* Additionally, a reference to the common route table published by IP is	*/
				/* also obtained - this is a reference to an object of type					*/
				/* IpT_Cmn_Rte_Table. For each route that is added/deleted by IGRP in its	*/
				/* own route table, a corresponding route is added/deleted by IGRP in this	*/
				/* common route table also.													*/
				/* The IGRP routing table is created and initialized with zero-cost routes	*/
				/* (corresponding to adjacent destinations) obtained from the IP interface	*/
				/* table. Zero-cost destinations include all the IP addresses of the local	*/
				/* IP module.																*/
				
				/* A pointer to the IGRP routing table and a function used to select the	*/
				/* next gateway given an IP destination address are registered in the		*/
				/* process's record to make them available to IP. The first regular IGRP	*/
				/*	update is scheduled to send out updates containing zero-cost routes.	*/
				
				/* Call the function that would discover the ip process and initialize the	*/
				/* state variables accordingly.												*/
				igrp_init_ip_attrs_get ();
				
				/* If the local node is a gateway, create the IGRP routing table. */
				if (gateway_status == OPC_TRUE)
				    {
				    /* Obtain the size of the ip interface table.						*/
				    ip_iface_table_size = ip_rte_num_interfaces_get (ip_module_data_ptr);
				
					/* Allocate enough memory for the igrp interface table	*/
					igrp_intf_table.intf_info_array = (IgrpT_Interface_Info*)
						op_prg_mem_alloc (ip_iface_table_size * sizeof (IgrpT_Interface_Info));
					igrp_intf_table.num_interfaces = ip_iface_table_size;
				
				    /* Create the igrp routing table. Since eventually this router will	*/
					/* know about each of the networks present in the network, set the	*/
					/* size of the routing table to be equal to the number of networks	*/
					/* addresses registered in the global IP networks table. 			*/
				    number_rte_table_entries = ip_rtab_num_networks_registered ();
				    route_table = (IgrpT_Rte_Table_Ptr) igrp_rte_table_create ();
				
					/* Get the objid if the Interface Information attrubute under IGRP	*/
					op_ima_obj_attr_get (igrp_my_params_attr_id, "Interface Information", &intf_info_cattr_objid);
				
					/* Build a table to do the lookup between an interface name and	*/
					/* the objid of the corresponding row under the interface 		*/
					/* info attributes under IGRP Parameters. This table will		*/
					/* include entries under Interface Information, Loopback		*/
					/* Interfaces and Tunnel Interfaces.							*/	
					intf_name_lookup_table = ip_rte_proto_intf_attr_objid_table_build (igrp_my_params_attr_id);
					
					/* Loop through the local interfaces and create route entries for	*/
					/* the local networks for which (IGRP on this router) is the		*/
					/* routing protocol.												*/
				    for (i_th_iface = 0; i_th_iface < ip_iface_table_size; i_th_iface++)
						{
						/* Obtain the i_th IP interface element.						*/
						ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, i_th_iface);
				
						/* Initialize the missing row flag for subinterfaces on	*/
						/* this physical interface to FALSE.  This way, if		*/
						/* there are multiple rows missing in the subinterface	*/
						/* interface information, there will only be one error	*/
						/* message printed out.									*/
						if (ip_rte_intf_is_physical (ip_iface_elem_ptr))
							subintf_missing_rows_flag = OPC_FALSE;
						
						/* Get the objid of the row of the compound attribute 			*/
						/* corresponding to this interface.								*/
						intf_attr_objid = ip_rte_proto_intf_attr_objid_table_lookup
								(intf_name_lookup_table, ip_iface_elem_ptr);
						
						/* Is IGRP enabled on this interface?							*/
						if (ip_interface_routing_protocols_contains (ip_rte_intf_routing_prot_get (ip_iface_elem_ptr), IpC_Rte_Igrp) == OPC_TRUE)
							{
							/* If this not a loopback interface, read in the igrp related 	*/
							/* information for this interface. For loopback interfaces, just*/
							/* set the igrp mode to Listen only.							*/
							if (ip_rte_intf_is_loopback (ip_iface_elem_ptr))
								{
								igrp_intf_table.intf_info_array[i_th_iface].operational_mode 	= IgrpC_Mode_Listen_Only;
								igrp_intf_table.intf_info_array[i_th_iface].delay 				= IGRPC_LOOPBACK_IFACE_DELAY;
								}
							else
								{
								igrp_intf_info_read (ip_iface_elem_ptr, &(igrp_intf_table.intf_info_array[i_th_iface]), intf_attr_objid);
								}
								
							/* Add entries to the network connected to the primary and	*/
							/* secondary addresses to the common route table.			*/
							igrp_dir_conn_rte_add (i_th_iface, OPC_FALSE);
							}
						else
							{
							/* IGRP is not enabled on this interface. Set the igrp mode		*/
							/* to disabled.													*/
							igrp_intf_table.intf_info_array[i_th_iface].operational_mode = IgrpC_Mode_Disabled;
							}
				    	}
					
					/* Destroy the lookup table.									*/
					ip_rte_proto_intf_attr_objid_table_destroy (intf_name_lookup_table);
				
				    /* IGRP needs to make its routing table pointer and a function to	*/
					/* select a route available to IP. This is done by registering the	*/
					/* attribute "routing information" in the IGRP process's record		*/
					/* which may be accessed by other processes.						*/
				
				    /* Allocate memory for the data structure whose pointer is			*/
					/* registered in the model-wide process registry.					*/
				    igrp_info_ptr = ip_dyn_rte_info_create ();
					
				    /* Set the elements of the structure: a pointer to the igrp route	*/
					/* table and a pointer to a function used to select a route for a	*/
					/* given destination. 												*/
				    igrp_info_ptr->table_handle   = route_table;
					igrp_info_ptr->install_proc	  = (IpT_Rte_Table_Install_Proc) igrp_route_install;
				
					/* Set the routing information to be accessed by other protocols.	*/
				    oms_pr_attr_set (own_process_record_handle, "routing information", OMSC_PR_POINTER, igrp_info_ptr, OPC_NIL);
				
				    /* Schedule the first periodic routing update. Silent processes do	*/
					/* not send regular routing updates.								*/
				    if (igrp_silent_process == OPC_BOOLINT_DISABLED) 
						{
						/* Schedule the first update to occur at the IGRP start time.	*/
						route_update_timer = op_intrpt_schedule_self (op_sim_time () + start_time, IGRPC_REGULAR_ROUTE_UPDATE); 
						}
				    }
				
				/* Check if IGRP route table has been configured to export to OT reports*/
				/* If yes then schedule calls at different times to write the OT Reports*/
				igrp_rte_table_to_ot_export (OPC_NIL, 0);
						
				op_intrpt_enable (OPC_INTRPT_FAIL,		0);
				op_intrpt_enable (OPC_INTRPT_RECOVER,	0);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (IP_NOTIF) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "IP_NOTIF", "igrp [IP_NOTIF exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [IP_NOTIF exit execs]", state2_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (IP_NOTIF) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "IP_NOTIF", "wait", "tr_20", "igrp [IP_NOTIF -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (DELETE) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "DELETE", state3_enter_exec, "igrp [DELETE enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [DELETE enter execs]", state3_enter_exec)
				{
				/* Three self interrupts can cause the process to enter this state:		*/
				/*			1) Route timeout timer 										*/
				/*			2) Holddown timer											*/
				/*			3) Destination flush timer									*/
				/* The route timeout timer is associated with each route. The garbage	*/
				/* collection and holddown timers are associated with each destination	*/
				/* (section pp. 14-15 of "An Introduction to IGRP"). When the timeout	*/
				/* for a route expires, the route is no longer valid and the deletion	*/
				/* process is started. The route is deleted from the destinations list.	*/
				/* If the route was the last in	the destinations list, then the			*/
				/* destination's metric is set to "unreachable" and put into holddown.	*/
				/* (This is handled in the route deletion process.) The route is		*/
				/* retained in the IGRP routing table for the duration of the holddown	*/
				/* timer so that neighbors can be notified that the route has become	*/
				/* invalid. When the holddown timer expires, that destination can again	*/
				/* be updated. If, however, it is an unreachable destination and the	*/
				/* flush timer expires on it, the destination is removed from the table	*/
				/* In the existing implementation, the valid bit for the route is set	*/
				/* to OPC_FALSE to remove it.											*/
				
				/* Obtain the interrupt's ici to determine the route and dest indices.	*/
				timer_ici_ptr = op_intrpt_ici ();
				op_ici_attr_get (timer_ici_ptr, "route_index", &route_index);
				op_ici_attr_get (timer_ici_ptr, "dest_index",  &dest_index);
				
				if (op_prg_odb_trace_active())
					printf ("this is the dest index %d \n", dest_index);
				
				/* The blocks below will handle destroying the ICI.						*/
				
				/* Get the destination that the interrupt indicates needs processing.	*/
				dest_ptr = route_table->dest_ptr_array [dest_index];
				
				/* Check if there is a route in the destination that needs processing.	*/
				if (route_index == IGRPC_NO_ROUTE_CODE)
					{
					/* If the holddown timer expired, remove the destination from		*/
					/* holddown.														*/
					if (dest_ptr->holddown == OPC_TRUE)
						{
						/* Re-initialize the holddown flag so that this entry can be	*/
						/* recycled.													*/
						dest_ptr->holddown = OPC_FALSE;
				
						/* Even though the holddown timer is no longer running, we need	*/
						/* to free the record of it in the pending event list and		*/
						/* destroy its control information.								*/
						igrp_timer_event_cancel (dest_ptr->holddown_timer, active_event_lptr);
						}
					else
						{
						/* The flush timer expired, as we have no other route timers.	*/
						/* Remove the destination entry from the table.					*/
				
						/* Re-initialize the holddown flag so that this entry can be	*/
						/* recycled.													*/
						dest_ptr->holddown = OPC_FALSE;
						dest_ptr->best_metric = OPC_DBL_INFINITY;
				
						/* Generate a simulation log message.							*/
						igrp_dest_timeout_log_write (dest_ptr);
					
						/* Destroy the list of routes maintained for this destination.	*/
						if (dest_ptr->valid == OPC_TRUE)
							{
							igrp_route_list_free (dest_ptr->route_lptr);
				
							/* Deleting the entry means setting the invalidating the	*/
							/* existence of a route to this destination.				*/
							dest_ptr->valid = OPC_FALSE;
							}
				
						/* Even though the flush timer is no longer running, we need to */
						/* free the record of it in the pending event list and destroy	*/
						/* its control information.										*/
						igrp_timer_event_cancel (dest_ptr->flush_timer, active_event_lptr);	
				
						/* Delete the corresponding entry in the "common route table".	*/
						Ip_Cmn_Rte_Table_Route_Delete (ip_cmn_rte_table,
							dest_ptr->dest_net_addr,
							ip_default_smask_create (dest_ptr->dest_net_addr),
							igrp_unique_proc_id);
						}
				    }
				else	
				    {
				    /* The timeout timer for the route has expired. No update needs to be	*/
					/* triggered here. Route delete will trigger one if necessary.			*/
					    
				    /* Generate a simulation log message.									*/
				    igrp_timeout_log_write (dest_ptr, route_index);
				    
				    /* The route needs to be deleted, possible starting the destination		*/
					/* deletion process.													*/
					/* Additionally, this will free the route, which will take care of 		*/
					/* removing its registered events and icis.								*/
				    igrp_rte_route_remove (route_table, dest_index, route_index);
				
					/* Re-initialize the holddown flag so that this entry can be recycled.	*/
					dest_ptr->holddown = OPC_FALSE;
				    }
						
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (DELETE) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "DELETE", "igrp [DELETE exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [DELETE exit execs]", state3_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (DELETE) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "DELETE", "wait", "tr_28", "igrp [DELETE -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "wait", state4_enter_exec, "igrp [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [wait enter execs]", state4_enter_exec)
				{
				/* In the wait state, the process waits for four possible events to occur:	*/
				/*		1) Arrival of a response (regular or triggered updates).	*/
				/*		2) Arrival of a specific request.				*/
				/*		3) Expiration of either a regular or triggered update timer	*/
				/*			(output processing).					*/
				/*		4) Expiration of a route timer which can be either the timeout	*/
				/*			timer for a route or the flush timer for a particular 	*/
				/*			destination.						*/
				/*		5) Expiration of the holddown timer for a destination, at	*/
				/*			which point we remove the destination from holddown.	*/
				/* Note that requests (2) are not generated and processed in this IGRP model. 	*/
								 
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"igrp")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "wait", "igrp [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [wait exit execs]", state4_exit_exec)
				{
				/* Determine the interrupt details -- these are used	*/
				/* to determine transition decisions from this state.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Initialize the Booleans that will be used in the state			*/
				/* transition.														*/
				node_status_change = OPC_FALSE;
				link_status_change = OPC_FALSE;
				interface_table_marker = -1;
				
				/* If the simulation is run in debug mode, then check	*/
				/* if the traces have been enabled.						*/
				if (debug_mode == OPC_TRUE)
					{
					sent_traffic_trace_enabled = (op_prg_odb_ltrace_active ("igrp_send") || op_prg_odb_ltrace_active ("igrp"));
					received_traffic_trace_enabled = (op_prg_odb_ltrace_active ("igrp_receive") || op_prg_odb_ltrace_active ("igrp"));
					}
				
				/* Check the interrupt type of the current interrupt.	*/
				/* In the case of a stream interrupt, check the command	*/
				/* field in the packet to distinguish between requests	*/
				/* and responses. Also, update the statistics for the	*/
				/* interface on which the update arrived.				*/
				
				/* NOTE: This is the lazy method. In the future, we	may	*/
				/* want to update the interface metrics on receiving	*/
				/* updates, sending updates, and queries for best		*/
				/* routes, meaning we never store local metric info,	*/
				/* and therefore have to compute it each time.			*/
				if (intrpt_type == OPC_INTRPT_STRM)
				    {
					/* There is also an ICI associated with the current	*/
					/* stream interrupt.								*/
				    iface_ici_ptr = op_intrpt_ici ();
				    
					/* Receive the incoming packet and obtain its		*/
					/* source address and the interface on which the	*/
					/* packet arrived.									*/
				    pkptr = igrp_pk_receive (iface_ici_ptr, &src_addr, &received_intf_addr, &received_intf_index);
				
					/* Determine the purpose of this packet arrival.	*/
					/* (is it a request or a response?)					*/
				    op_pk_nfd_get (pkptr, "command", &command);
				
					/* We now update the global statistics about the last interface	*/
					/* that was used to send us a packet, which is the interface we	*/
					/* just recieved a packet from.	This information is used when	*/
					/* recalculating the metrics for the routes in an update.		*/
				    igrp_rcvd_interface_metric_params_update (iface_ici_ptr, received_intf_index);
				
					/* Destroy the ICI associated with the interrupt.	*/
					op_ici_destroy (iface_ici_ptr);
				    }
				/* In case of a failure or recovery interrupt determine the type of	*/
				/* the object.														*/
				else if ((intrpt_type == OPC_INTRPT_FAIL) || (intrpt_type == OPC_INTRPT_RECOVER))
					{
					/** This a failure or recovery interrupt.	**/
						
					/* Obtain the ID of the failed/recovered object.				*/
					fail_rec_obj_id = op_intrpt_source ();
					
					/* Check whether it is a duplex link or the parent node model.	*/
					if (op_id_to_type (fail_rec_obj_id) == OPC_OBJTYPE_LKDUP)
						{
						/** Failed or recovered object is a duplex link.			**/
						/** Find whether the failed link is connected to this node.	**/
						
						/* Search through the list of object IDs of connected links in interface table.	*/
						for (i = 0; i < ip_iface_table_size; i++)
							{
							/* Get an interface information from interface list.	*/
							ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, i);
							
							/* Make sure that this is a physical interface, and not	*/
							/* a subinterface.										*/
							if (ip_rte_intf_is_physical (ip_iface_elem_ptr))
								{
								if (ip_rte_intf_conn_link_objid_get (ip_iface_elem_ptr) == fail_rec_obj_id)
									{
									/** The failing link is a connected one. 	**/
								
									/* Make sure IGRP is run on this interface.	*/
									if (igrp_enabled_on_intf (ip_iface_elem_ptr, i))
										{
										/** IGRP is run on this interface, or	**/
										/** at least one of the subinterfaces.	**/
								
										/* Switch the flag indicating that the link status has changed.	*/
										link_status_change = OPC_TRUE;
										/* Mark which entry in the interface table this corresponds to	*/
										interface_table_marker = i;
										}
								
									/* Break from the loop as there cannot be more than 1 matching interface.	*/
									break;
									}
								}
							}
						}
					else
						{
						/** The failed or recovered object is a node.	**/
							
						if (fail_rec_obj_id == own_node_objid)
							{
							/** Failed or recovered object is this node.	*/
						
							node_status_change = OPC_TRUE;
							}
						else
							{
							/** Failed or recovered object is not this node, but it 	**/
							/** can still be the link connected to the node.			**/
							
							/** Find out whether the node is connected to this node.	**/
							if (op_topo_connect_count (fail_rec_obj_id, own_node_objid, OPC_OBJTYPE_LKDUP) > 0)
								{
								/** The failed node is directly connected to this node.	**/
								
								/* To find the interface, at first find the object ID of the connecting link.	*/
								conn_link_objid = op_topo_connect (fail_rec_obj_id, own_node_objid, OPC_OBJTYPE_LKDUP, 0);
							
								if (conn_link_objid != OPC_OBJID_INVALID)
									{
									/** There is a link connecting this node and a failed node.	**/
							
									/* Search through the interface table to find the link.	*/
									for (i = 0; i < ip_iface_table_size; i++)
										{
										/* Get an interface information from interface list.	*/
										ip_iface_elem_ptr = ip_rte_intf_tbl_access (ip_module_data_ptr, i);
										
							
										/* Make sure that this is a physical interface, and not	*/
										/* a subinterface.										*/
										if (ip_rte_intf_is_physical (ip_iface_elem_ptr))
											{						
											if (ip_rte_intf_conn_link_objid_get (ip_iface_elem_ptr) == conn_link_objid)
												{
												/** The connecting link was found.	**/
												if (igrp_enabled_on_intf (ip_iface_elem_ptr, i))
													{
													/** IGRP is run on this interface, or	**/
													/** at least one of the subinterfaces.	**/
												
													/* Set the flag indicating that link status has changed.	*/
													link_status_change = OPC_TRUE;
													/* Mark which entry in the interface table this corresponds to	*/
													interface_table_marker = i;									
													}
										
												/* Link was found.	*/
												break;
												}
											}
										}
									}
							   }
							}
						}	
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("igrp [wait trans conditions]", state4_trans_conds)
			FSM_INIT_COND (OUTPUT_PROCESSING)
			FSM_TEST_COND (ROUTE_TIMERS)
			FSM_TEST_COND (EXT_ROUTE)
			FSM_TEST_COND (NODE_FAIL_REC)
			FSM_TEST_COND (LINK_FAIL_REC)
			FSM_TEST_COND (RESPONSE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "OUTPUT_PROCESSING", "", "wait", "OUTPUT", "tr_21", "igrp [wait -> OUTPUT : OUTPUT_PROCESSING / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "ROUTE_TIMERS", "", "wait", "DELETE", "tr_27", "igrp [wait -> DELETE : ROUTE_TIMERS / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "EXT_ROUTE", "", "wait", "EXT_ROUTE", "tr_88", "igrp [wait -> EXT_ROUTE : EXT_ROUTE / ]")
				FSM_CASE_TRANSIT (3, 7, state7_enter_exec, ;, "NODE_FAIL_REC", "", "wait", "node_fail_rec", "tr_113", "igrp [wait -> node_fail_rec : NODE_FAIL_REC / ]")
				FSM_CASE_TRANSIT (4, 8, state8_enter_exec, ;, "LINK_FAIL_REC", "", "wait", "link_fail_rec", "tr_121", "igrp [wait -> link_fail_rec : LINK_FAIL_REC / ]")
				FSM_CASE_TRANSIT (5, 9, state9_enter_exec, ;, "RESPONSE", "", "wait", "RESPONSE", "tr_23", "igrp [wait -> RESPONSE : RESPONSE / ]")
				FSM_CASE_TRANSIT (6, 4, state4_enter_exec, ;, "default", "", "wait", "wait", "tr_103", "igrp [wait -> wait : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (EXT_ROUTE) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "EXT_ROUTE", state5_enter_exec, "igrp [EXT_ROUTE enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [EXT_ROUTE enter execs]", state5_enter_exec)
				{
				/** This state represents the 'importing' of an 'external' route by IGRP	**/
				/** on this router. The two well known means by which IGRP learns of		**/
				/** destinations in the network are:										**/
				/**		1.	From local IP interfaces it learns of the networks to which this**/
				/**			router is connected.											**/
				/**		2.	From IGRP Updates received from neighboring IGRP routers it		**/
				/**			learns of other (non-local) networks.							**/
				/** The third means IGRP can learn of destinations is by 'importing' this	**/
				/** information from other routing protocols running in this router. This	**/
				/** facilitated by the IP Common Route Table package. All routing protocols	**/
				/** configured in any router input an entry into the 'common route table'	**/
				/** (which is implemented as an object of type IpT_Cmn_Rte_Table) for every	**/
				/** destination that they learn from their peers. For each such destination	**/
				/** the common route table package examines the 'other' routing protocols	**/
				/** configured in the router and 'injects' this information via a			**/
				/** remote-interrupt mechanism. This state represents the processing of		**/
				/** such an interrupt.														**/
				
				/* Obtain a reference to the ICI that should be associated with this int.	*/
				ext_route_iciptr = op_intrpt_ici ();
				
				/* Obtain references to the information elements that constitute an			*/
				/* external route from the ICI attributes. The current implementation of	*/
				/* IGRP supports only class-based subnet masks. That is, the subnet mask	*/
				/* associated with an IP address is determined by the class of the IP addr.	*/
				/* As such, we do not need to obtain the subnet mask associated with the	*/
				/* destination IP address of the external route. We still do that however	*/
				/* for future compatibility reasons.										*/
				
				/* Obtain references to the information elements that compose the external 	*/
				/* route from the ICI attributes.											*/
				op_ici_attr_get (ext_route_iciptr, "redist info", &redist_info_ptr);
				
				/* Get the information contained in the IpT_Redist_Ici_Info structure	*/
				ip_route_ptr = redist_info_ptr->rte_table_entry;
				redist_type = redist_info_ptr->redist_type;
					
				/* Get the information from the IP Common Route Table Entry.			*/
				dest = ip_cmn_rte_table_entry_dest_get (ip_route_ptr);
				dest_mask = ip_cmn_rte_table_entry_mask_get (ip_route_ptr);
				
				/* Send the redistributed routes through route filters and	*/
				/* determine which route has the best metric.				*/
				/* Returns NIL if none passed the filters or if this is a	*/
				/* withdrawal message.										*/
				best_igrp_route_ptr = igrp_redist_get_best_route (redist_type, ip_route_ptr, &ext_rte_proto);
				
				/* Initialize the ignore route flag to FALSE.				*/
				ignore_route = OPC_FALSE;
				
				/* There is a possibility that IGRP may already know of this 'external'		*/
				/* destination. Run a check on this.										*/
				
				/* This check requires using the 'fast lookup index'. Determine	this index	*/
				/* for this destination.													*/
				dest_index = ip_rtab_network_convert (dest);
				
				/* Check to see if there is a valid route to this destination in the IGRP	*/
				/* route table.																*/
				if ((dest_index != IPC_FAST_ADDR_INVALID) &&
					(igrp_rte_dest_exists (route_table, dest_index, &dest_ptr) == OPC_COMPCODE_FAILURE))
					{
					/** IGRP either does not know about this route, or the route**/
					/** it does have has a metric of INFINITY which means that	**/
					/** it is not being used.									**/
					
					/* Based on whether or not a route passed through the route	*/
					/* filters, either add the new route, or do nothing.		*/
					if (best_igrp_route_ptr == OPC_NIL)
						{
						/** No route passed through the route filters.  Since	**/
						/** there is no route to this destination, nothing can	**/
						/** be withdrawn, so ignore this route.					**/
						
						ignore_route = OPC_TRUE;
						}
					else
						{
						/** There was a route which passed through the route	**/
						/** filters, so add it to the route table for IGRP.		**/
						
						/* Obtain a reference to the corresponding pre-allocated entry	*/
						/* in IGRP's routing table.										*/
						dest_ptr = route_table->dest_ptr_array [dest_index];
				    
						/* Fill in the appropriate destination values.					*/
						dest_ptr->valid         = OPC_TRUE;
						dest_ptr->dest_net_addr = ip_address_copy (dest);
						dest_ptr->holddown      = OPC_FALSE;
						dest_ptr->route_lptr    = op_prg_list_create ();
						dest_ptr->best_metric   = best_igrp_route_ptr->metric;
				
						op_prg_list_insert (dest_ptr->route_lptr, best_igrp_route_ptr, OPC_LISTPOS_TAIL);
						
						if (op_prg_odb_ltrace_active ("ip_redist"))
							{
							ip_cmn_rte_table_redist_proto_add_message (igrp_unique_proc_id, ext_rte_proto, dest,
								ip_smask_length_count (dest_mask), best_igrp_route_ptr->next_net_addr, best_igrp_route_ptr->metric);
							}
						}
					}
				else if (dest_index != IPC_FAST_ADDR_INVALID)
					{
					/** IGRP does know about a route to this destination.  If	**/
					/** the route is a redistributed route, then update it.  If	**/
					/** the route is not redistributed, then attempt to replace	**/
					/** it with the new redistributed route.					**/
					
					/* Determine if there is a redistributed route to the		*/
					/* destination in the list of routes.						*/
					current_route_ptr = OPC_NIL;
					
					/* Loop through the list of routes to the destination.		*/
					for (i = 0; i < op_prg_list_size (dest_ptr->route_lptr); i++)
						{
						/* Get a handle on the ith route.						*/
						route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, i);
						
						if (ip_address_equal (route_ptr->next_net_addr, IpI_Default_Addr))
							{
							/** A redistributed route to this destination was	**/
							/** found.  Break out of the loop.					**/
							current_route_ptr = route_ptr;
							current_route_index = i;
							break;
							}
						}
					
					if (best_igrp_route_ptr == OPC_NIL)
						{
						/** There was no route which passed through the route	**/
						/** filters.  If there is a redistributed route to this	**/
						/** destination, then remove it.  Otherwise do nothing.	**/
						
						if (current_route_ptr == OPC_NIL)
							{
							/** There is no redistributed route to this 		**/
							/** destination, therefore there is no route that	**/
							/** needs to be withdrawn.  Ignore this route.		**/
							
							ignore_route = OPC_TRUE;
							}
						else
							{
							/** There is a redistributed route which is no		**/
							/** longer available.  Withdraw this route.			**/
							
							if (op_prg_odb_ltrace_active ("ip_redist"))
								{
								ip_cmn_rte_table_redist_proto_withdraw_message (igrp_unique_proc_id, ext_rte_proto, dest,
									ip_smask_length_count (dest_mask), current_route_ptr->next_net_addr);
								}
							
							route_ptr = (IgrpT_Route *) op_prg_list_remove (dest_ptr->route_lptr, current_route_index);
							
							/* Finally free the route. This function also destroys the timeout timer.	*/
							igrp_route_free (route_ptr, current_route_index, dest_ptr->route_lptr);
							
							/* If there are no longer any routes to this destination, then	*/
							/* poison the destination and send out an update.				*/
							if (op_prg_list_size (dest_ptr->route_lptr) == 0)
								{
								/** The only route to this destination was removed.  Poison	**/
								/** the route.												**/
																
								/* Cancell the holddown and flush timers.	*/
								/* However, since there are no timers for directly connected	*/
								/* interfaces, check whether this is the local interface (the 	*/
								/* metric is then zero).										*/
								if (dest_ptr->best_metric != 0)
									{
									/** Metric is non-zero.	**/
												
									/* Cancell flush timer if any was scheduled.	*/
									igrp_timer_event_cancel (dest_ptr->flush_timer, active_event_lptr);
								
									if (dest_ptr->holddown == OPC_TRUE)
										{
										/* Cancell holddown timer.	*/
										igrp_timer_event_cancel (dest_ptr->holddown_timer, active_event_lptr);
										}
									}
						
								/* Re-initialize the holddown flag so that this entry can be	*/
								/* recycled.													*/
								dest_ptr->holddown = OPC_FALSE;
								dest_ptr->best_metric = OPC_DBL_INFINITY;
					
								/* Deleting the entry means invalidating the	*/
								/* existence of a route to this destination.	*/
								dest_ptr->valid = OPC_FALSE;
								}
							else
								{
								/** The route with the best metric may have been removed.		**/
								/** So recompute the best metric for this destination.			**/
								
								old_best_metric = dest_ptr->best_metric;
								
								igrp_dest_best_metric_update (dest_index);
								
								/* If the metric of this route did not change, then there is no	*/
								/* reason to send a triggered update.  Set ignore flag to TRUE.	*/
								if (dest_ptr->best_metric == old_best_metric)
									ignore_route = OPC_TRUE;
								}
							}
						}
					else
						{
						/** There was a route which passed through the route	**/
						/** filters.  If there is a redistributed route to this	**/
						/** destination, then update the route.  Otherwise, try	**/
						/** to add it to the route table.						**/
						
						if (current_route_ptr != OPC_NIL)
							{
							/** There is a redistributed route to this dest.	**/
							/** Remove it from the list, and the destination	**/
							/** will be updated after inserting the new route.	**/
							
							if (op_prg_odb_ltrace_active ("ip_redist"))
								{
								ip_cmn_rte_table_redist_proto_update_message (igrp_unique_proc_id, ext_rte_proto, dest,
									ip_smask_length_count (dest_mask), best_igrp_route_ptr->next_net_addr, best_igrp_route_ptr->metric);
								}
				
							/* First, remove the old redistributed route from	*/
							/* the list of routes for this destination.			*/
							/* Only remove the route if there was a redistribute*/
							/* route to begin with.								*/
							current_route_ptr->metric = best_igrp_route_ptr->metric;
							current_route_ptr->delay = best_igrp_route_ptr->delay;
							current_route_ptr->bandwidth = best_igrp_route_ptr->bandwidth;
							current_route_ptr->reliability = best_igrp_route_ptr->reliability;
							current_route_ptr->load = best_igrp_route_ptr->load;
							current_route_ptr->out_intf_index = best_igrp_route_ptr->out_intf_index;			
							}
						else
							{
							/** There is no redistributed route to this dest	**/
							/** so just add the new one to the list, and it will**/
							/** be weeded out if necessary later.				**/
							
							/* Second, insert the new redistributed route into	*/
							/* the list of routes.								*/
							op_prg_list_insert (dest_ptr->route_lptr, best_igrp_route_ptr, OPC_LISTPOS_TAIL);
							}
						
						old_best_metric = dest_ptr->best_metric;
						
						/* Update the best cost for this destination.		*/
						igrp_dest_best_metric_update (dest_index);
						
						/* If the metric of this route did not change, then there is no	*/
						/* reason to send a triggered update.  Set ignore flag to TRUE.	*/
						if (dest_ptr->best_metric == old_best_metric)
							ignore_route = OPC_TRUE;
							
						/* Get the current size of the destination's	*/
						/* route list.									*/
						list_size = op_prg_list_size (dest_ptr->route_lptr);
						
						odb_message = OPC_TRUE;
							
						for (i = 0; i < list_size; i++)
							{
							/* Access the i_th route maintained for destination.			*/
							route_ptr = (IgrpT_Route *) op_prg_list_access (dest_ptr->route_lptr, i);
				
							if (route_ptr->metric > (dest_ptr->best_metric * variance))
								{
								/** The metric of this route is no		**/
								/** longer within the legal range.		**/
								
								if (ip_address_equal (route_ptr->next_net_addr, IpI_Default_Addr))
									{
									odb_message = OPC_FALSE;
									route_ptr = (IgrpT_Route *) op_prg_list_remove (dest_ptr->route_lptr, i);
									igrp_route_free (route_ptr, i, dest_ptr->route_lptr);
									list_size = list_size - 1;
									}
								else
									{				
									igrp_rte_route_remove (route_table, dest_index, i);
									list_size = list_size - 1;
									}
								}
							}
						
						if (odb_message == OPC_TRUE)
							{
							if (current_route_ptr == OPC_NIL)
								{
								if (op_prg_odb_ltrace_active ("ip_redist"))
									{
									ip_cmn_rte_table_redist_proto_add_message (igrp_unique_proc_id, ext_rte_proto, dest,
										ip_smask_length_count (dest_mask), best_igrp_route_ptr->next_net_addr, best_igrp_route_ptr->metric);
									}
								}
							}
						}
					}
				else
					{
					/** This is an invalid address.  Ignore this route.			**/
					
					ignore_route = OPC_TRUE;
					}
				
				/* If this route was added to the IGRP route table, then an 	*/
				/* update needs to be sent out.  So if this route was not		*/
				/* ignored, send the update.									*/
				if (ignore_route == OPC_FALSE)
					{    
					/* The timeout, holddown and flush timers are not started for	*/
					/* 'externally imported' routes.								*/
												 
					/* The output process must be signaled to trigger an update.	*/
					if (igrp_silent_process == OPC_BOOLINT_DISABLED)
						{
						/* Schedule it unless it is already scheduled.				*/
						if (!op_ev_valid (triggered_update_timer))
							{
							/* Schedule a triggered update timer to expire in a		*/
							/* random time between 1 and 5 seconds. 				*/
							triggered_update_timer = op_intrpt_schedule_self (op_sim_time () + op_dist_outcome (triggered_update_dist), IGRPC_TRIGGERED_UPDATE);
							}
						}
					}
				
				/* Destroy the ICI associated with the exterior route, since we don't need it anymore */
				op_ici_destroy (ext_route_iciptr);
				
				ip_cmn_rte_table_redist_ici_info_destroy (redist_info_ptr);
				
				
#if 0
				
				NEW ROUTE:
							/* The address of the next IP network (from this router's point	*/
							/* of view) in the path to this destination is set to a good	*/
							/* default value. This is the address of an IP network to which	*/
							/* one of this router's interfaces is connected and is running	*/
							/* a routing protocol that is not IGRP. We do the same for the	*/
							/* local interface to be used when forwarding packets along		*/
							/* this route.													*/
							/*	NOTE:	When packets for this destination are received by	*/
							/*			this router, the entry in the 'common route table' 	*/
							/*			that is used is one that was input by another		*/
							/*			routing protocol We are adding this information to	*/
							/*			IGRP's routing state so that it can be propagated	*/
							/*			to other IGRP peers such that they will think that	*/
							/*			this is a destination to which this router is		*/
							/*			locally attached.									*/
				
				
				
				
#endif
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (EXT_ROUTE) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "EXT_ROUTE", "igrp [EXT_ROUTE exit execs]")


			/** state (EXT_ROUTE) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "EXT_ROUTE", "wait", "tr_89", "igrp [EXT_ROUTE -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (IMPORT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "IMPORT", state6_enter_exec, "igrp [IMPORT enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [IMPORT enter execs]", state6_enter_exec)
				{
				/* This state is entered when the simulation attribute "IP Routing	*/
				/* Table Export/Import" is set to "Import". It is invoked by force	*/
				/* interrupt sent by IP process. No operation required by IGRP		*/
				
				op_intrpt_disable (OPC_INTRPT_FAIL, 0, OPC_FALSE);
				op_intrpt_disable (OPC_INTRPT_RECOVER, 0, OPC_FALSE);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"igrp")


			/** state (IMPORT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "IMPORT", "igrp [IMPORT exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [IMPORT exit execs]", state6_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (IMPORT) transition processing **/
			FSM_TRANSIT_MISSING ("IMPORT")
				/*---------------------------------------------------------*/



			/** state (node_fail_rec) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "node_fail_rec", state7_enter_exec, "igrp [node_fail_rec enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [node_fail_rec enter execs]", state7_enter_exec)
				{
				/** This state is entered if the parent node model containing this 		**/
				/** process model changes its condition, i.e. if it fails or recovers. 	**/
				/** The processing for failure and recovery depends on whether the IGRP **/
				/** routing table should be deleted or preserved (controlled by 		**/
				/** Failure Impact attribute).											**/
				
				/* Determine whether the surrounding node failed or recovered.		*/ 
				if (intrpt_type == OPC_INTRPT_FAIL)
					{
					/** The parent node model failed.	**/
					
					/* Depending on IGRP Recovery Mode, clear IGRP routing 	*/
					/* table and cancel pending events.						*/
					igrp_node_fail ();
					}
				else
					{
					/** The local node model has recovered. 				**/
					
					/* Recover or recreate the routing table on this node.	*/
					/* This function alos schedule the next IGRP update.	*/
					igrp_node_recover ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (node_fail_rec) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "node_fail_rec", "igrp [node_fail_rec exit execs]")


			/** state (node_fail_rec) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "node_fail_rec", "wait", "tr_115", "igrp [node_fail_rec -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (link_fail_rec) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "link_fail_rec", state8_enter_exec, "igrp [link_fail_rec enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [link_fail_rec enter execs]", state8_enter_exec)
				{
				/** This state is entered when a link connected to this node or	**/
				/** a directly connected router fails/recovers. In both	cases	**/
				/** the link status is changed.									**/
				/** Link failure leads to setting the metric for the entries in **/
				/** the IGRP routing table for which the next hop was reachable **/
				/** through the failed interface to infinite.					**/
				/** Link recovery inserts the route to the directly connected	**/
				/** destination on the recovered link to the routing table.		**/
				/** Both cases trigger sending of update IGRP route messages.	**/
				
				/* Determine the interrupt type.	*/
				if (intrpt_type == OPC_INTRPT_FAIL)
					{
					/** Link has failed.	**/
					
					/* Handle the failure of the connected link.			*/
					status_change = igrp_link_fail (interface_table_marker);
					}
				else
					{
					/** Link has recovered.	**/	
					
					/* Handle the recovery of the connected link.			*/
					status_change = igrp_link_recover (interface_table_marker);
					}
				
				/* Routing table has changed. Schedule generation of  		*/
				/* refresh  messages.										*/
				if ((status_change == OPC_TRUE) && (igrp_silent_process == OPC_BOOLINT_DISABLED)) 
					{
					/* Determine time for the next update.	*/
					update_time = op_sim_time () + op_dist_outcome (triggered_update_dist);
					
					if (sim_eff_mode == IgrpC_Sim_Eff_Disabled)
						{
						/* Schedule the update.								*/
						triggered_update_timer = op_intrpt_schedule_self (update_time, IGRPC_TRIGGERED_UPDATE); 
						}
					else 
						{		
						if (update_time < update_stop_time)
							{
							/* Schedule the update.								*/
							triggered_update_timer = op_intrpt_schedule_self (update_time, IGRPC_TRIGGERED_UPDATE); 
							}
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (link_fail_rec) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "link_fail_rec", "igrp [link_fail_rec exit execs]")


			/** state (link_fail_rec) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "link_fail_rec", "wait", "tr_122", "igrp [link_fail_rec -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (RESPONSE) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "RESPONSE", state9_enter_exec, "igrp [RESPONSE enter execs]")
				FSM_PROFILE_SECTION_IN ("igrp [RESPONSE enter execs]", state9_enter_exec)
				{
				/* In this state, the arriving response is processed. Reponses can be received for		*/
				/* several different reasons:															*/
				/*	1) Regular updates																	*/
				/*	2) Triggered updates triggered by a metric change									*/
				/* 	3) Response to a specific query (not implemented)									*/
				
				/* How are the incoming routing updates processed?										*/
				/*  1) The destination entries in the response message are processed one by one.  		*/
				/*  2) The route metric for the entry is computed by combining the vector of individual	*/
				/*     metrics for the path with information about the interface the update arrived on	*/
				/*     to create a new composite metric.												*/
				/*  3) If no route to the given destination address exists in the IGRP routing table, 	*/
				/*     a destination entry is added, unless the computed metric is infinity.			*/
				/*  4) The next hop of the route is set to the source address of the response message.	*/
				/*  5) The timeout timer for the new route and destination is restarted and the output	*/
				/*     process is signaled to trigger an update.										*/
				/*  6) If a route to the given destination already exists, we check to see if the 		*/
				/*     destination is in holddown. If so, we skip the route. Otherwise, the next hops	*/
				/*     (gateways) are compared.															*/
				/*       6.1) If the response message is from the same gateway as the gateway in the	*/
				/*            existing route entry, the timeout timer is restarted for this route		*/
				/*            destination.																*/
				/*       6.2) If the gateways are the same, the metrics are compared. If the newly		*/
				/*            computed metric is better than the metric in the route table entry, the	*/
				/*            old best metric to the given destination is replaced by the new one.		*/
				/*       6.3) If the new route's metric is under the allowed variance, it is added to	*/
				/*            the list. If the new metric is greater than the allowed variance, then	*/
				/*            that route is poisoned by being removed.									*/ 
				/*   7) The timeout timers for the route and destination are restarted and the output 	*/
				/*      process is signaled to trigger an update.										*/ 
				/*   8) If the metric is infinity, the route is deleted from the destination's list. 	*/
				/*   9) If it is the last route in the list, the deletion process for the destination	*/
				/*      is started by starting the holddown timer for the given destination. This		*/
				/*      route is no longer used to route packets.										*/
				/*  10) In all other cases, the existing route is considered at least as good as the	*/
				/*      one in the update message, and the route is only added if it's within the given	*/
				/*      variance of the best metric.													*/
				/*  11) If the output process has been signaled to trigger an update, a timer is		*/
				/*      scheduled to expire in a random time between 1 and 5 seconds to generate and	*/
				/*      send out the triggered update.													*/
				
				/* Process this update only if this node is a gateway and the source address is not one	*/
				/* of the interfaces of this router itself.												*/
				if ((gateway_status == OPC_TRUE) &&
					(OPC_FALSE == ip_rte_is_local_address (src_addr, ip_module_data_ptr, &ip_iface_elem_ptr, &intf_index)))
					{
					/* Define variables to cache state variable values while using 	*/
					/*for a Macro within a macro to avoid compliation errors 		*/
					IpT_Cmn_Rte_Table* 		ip_rte_table_ptr;
					IpT_Rte_Proc_Id 		igrp_id;
					int						admin_dist;
					
					/* Continue processing.																*/
				
					/* Initialize the triggered update signal flag (used to determine whether a			*/
					/* triggered update should be sent.)												*/
				    trigger_update_signal = OPC_FALSE;
				    
				    /* Determine the total length of the message in bytes. This is used to compute the	*/
					/* total number of route updates contained in the message.							*/
					igrp_total_message_length_bytes = (int) op_pk_total_size_get (pkptr)/ 8;
				
					/* Determine the number of route updates contained in the message -- the IGRP		*/
					/* message header is 12 bytes, and each update is 32 bytes.							*/
					num_route_updates = (igrp_total_message_length_bytes - 12) / 32;
				    
					/* Obtain the routing information contained in the incoming update message.			*/
					op_pk_nfd_get (pkptr, "routing information", &route_update_set_ptr);
					route_update_ptr = route_update_set_ptr->update_array;
				    
					/* Find out the interface on which this update was received.						*/
					ip_rte_is_local_address (received_intf_addr, ip_module_data_ptr, &ip_iface_elem_ptr, &intf_index);
				
					/** The algorithm below is adapted from "An Introduction to IGRP" (Figure 5.)		**/
				    
					/* Make sure that the source address of the packet falls in the same IP subnet as	*/
					/* the interface the packet was received on.										*/
					if (ip_rte_next_hop_address_range_check (src_addr, ip_iface_elem_ptr))
						{
						/* Loop through all the route updates to infer routing information from each.		*/
						for (i = 0; i < num_route_updates; i++)
							{
							/* Calculate the remote composite metric.										*/
							metric = igrp_new_metric_compute (route_update_ptr [i].delay, route_update_ptr [i].bandwidth, 
								route_update_ptr [i].reliability, route_update_ptr [i].load);
				
							/* Skip this entry if the destination advertised is the network connection		*/
							/* this router and the node that originated this update message.				*/
							if (ip_address_equal (route_update_ptr[i].dest_net_addr, ip_rte_intf_network_address_get (ip_iface_elem_ptr)))
								{
								/* Move on to the next entry												*/
								continue;
								}
							
							/* Check the incoming route updates against any route filters that  */
							/* may have been configured on this interface or the router.		*/
												
							/* Obtain the information unique to this interface */
							igrp_intf_info = igrp_intf_table.intf_info_array [intf_index];
				
							/* Apply filter if configured */
							if (igrp_intf_info.filter_ptr != OPC_NIL)
								{
								if (Ip_Acl_Apply_Route (igrp_intf_info.filter_ptr->pre_filter_in,
									route_update_ptr [i].dest_net_addr, ip_default_smask_create (route_update_ptr [i].dest_net_addr), &acl_override) == OPC_FALSE)
									continue;
								}
				
							/* Determine the fast addr from the destination network address.				*/
							dest_fast_addr = igrp_rte_dest_fast_addr_get (route_table, route_update_ptr[i].dest_net_addr);
				
							/* Check to see if there is no entry for the given destination.					*/
							if (igrp_rte_dest_exists (route_table, dest_fast_addr, &dest_ptr) == OPC_COMPCODE_FAILURE)
								{
								/* If no entry is found, enter a new destination if the cost is finite.		*/
								if (metric != IGRPC_METRIC_INFINITY)
									{
									/* Create a new entry for this destination network.						*/
									dest_ptr = igrp_rte_dest_create (route_table, src_addr, intf_index, &route_update_ptr [i]);
							
									/* Before adding an entry into the common routing table, we need to		*/
									/* obtain a reference to the IgrpT_Destination object that was just		*/
									/* created.																*/
									
									/* Set the port information to reach the next hop.		*/
									ip_rte_addr_local_network (src_addr, ip_module_data_ptr, OPC_NIL, &port_info, OPC_NIL);
									
									/* Cache to avoid compilation errors with macro and State variables */
									ip_rte_table_ptr = ip_cmn_rte_table;
									igrp_id = igrp_unique_proc_id;
									admin_dist = admin_distance;
									
									/*Add an entry to the common route table.								*/
									Igrp_Support_Cmn_Rte_Table_Entry_Add (
										ip_rte_table_ptr,
										(void*) dest_ptr,
										route_update_ptr[i].dest_net_addr,
										ip_default_smask_create (route_update_ptr[i].dest_net_addr),
										src_addr, port_info, metric, igrp_id, admin_dist,
										route_table->igrp_per_prefix_distance_array_pptr,
										route_table->igrp_per_prefix_distance_array_size);
				
									/* The output process must be signaled to trigger an update.			*/
									trigger_update_signal = OPC_TRUE;
									}
								}
							else
								{
								/* If the destination is in holddown, skip this entry.						*/
								if (dest_ptr->holddown == OPC_TRUE)	
									continue;	
							
								/* Compute the neighbor's metric to reach the destination. This will be used*/
								/* to perform a feasibility check. A route is considered to be unfeasible if*/
								/* the neighbor's metric to reach a destination is more than the best metric*/
								/* of this route.															*/
								neighbor_metric  = igrp_metric_compute (route_update_ptr[i].delay, route_update_ptr[i].bandwidth, 
									route_update_ptr[i].reliability, route_update_ptr[i].load);
							
								/* Try to find this route in the destination's list.						*/
								route_index = igrp_dest_route_find (dest_ptr->route_lptr, src_addr, &route_ptr);
				
								/* Although split horizon (i.e., not sending a route back to the direction	*/
								/* from which it came) prevents loops between adjacent gateways, "route		*/
								/* poisoning" is intended to break larger loops. WHen an update shows the	*/
								/* metric for an existing route to have increased substantially, it assumes	*/
								/* that there is a loop somewhere. The route should be removed and put in	*/
								/* "holddown". The rule followed (as in Cisco release 8.2) is that a route	*/
								/* is removed if the metric increases by more than a factor of "1.1".		*/
								/* The variance attribute should be set to "1.1" if this is to be modeled.	*/
								if ((metric == IGRPC_METRIC_INFINITY) || (metric > (variance * dest_ptr->best_metric)) ||
									(neighbor_metric >= dest_ptr->best_metric) ||
									((route_index != IGRPC_NO_ROUTE_CODE) && ((route_update_ptr[i].hopcount) > (route_ptr->hopcount + 2))))
									{
									if (route_index != IGRPC_NO_ROUTE_CODE)
										{
										trigger_update_signal = OPC_TRUE;
										
										/* So, if we actually had an entry for this route, we remove it.	*/
										igrp_rte_route_remove (route_table, dest_fast_addr, route_index);
										}
									}
								else
									{
									/* This indicates that we have a valid route update. The update			*/
									/* procedure will add the route, recompute the best metric, and restart	*/
									/* the necessary timers.												*/
									igrp_rte_route_update (route_table, dest_fast_addr, src_addr, &route_update_ptr [i], intf_index);
									}
								}
							}
				
						/* Signal the output process to trigger an update by scheduling a self interrupt. */
						if (igrp_silent_process == OPC_BOOLINT_DISABLED)
							{
							/* Triggered updates are not scheduled for silent igrp processes. */
							if (trigger_update_signal && !op_ev_valid (triggered_update_timer))
								{
								/* Schedule a triggered update timer to expire in a random time between 1 and 5 seconds. */
								triggered_update_timer = op_intrpt_schedule_self (op_sim_time () + op_dist_outcome (triggered_update_dist), IGRPC_TRIGGERED_UPDATE);
								}
							}
						}
				    
				    /* Destroy the message. */
				    op_pk_destroy (pkptr);
				    
				    /* Deallocate memory used for the route update set structure. */
				    igrp_rte_update_set_destroy (route_update_set_ptr);
				    }
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (RESPONSE) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "RESPONSE", "igrp [RESPONSE exit execs]")
				FSM_PROFILE_SECTION_IN ("igrp [RESPONSE exit execs]", state9_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (RESPONSE) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "RESPONSE", "wait", "tr_24", "igrp [RESPONSE -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"igrp")
		}
	}




void
_op_igrp_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_igrp_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		int i;
		
		/* Print out the contents of the routing table		*/
		/* maintained by the surrounding node.				*/
		if (op_prg_odb_ltrace_active ("igrp_route_table") == OPC_TRUE)
			{
			igrp_rte_route_table_print (route_table);
			}
		
		/* Print out the global delay-bandwidth metric		*/
		/* computation table.								*/
		if (op_prg_odb_ltrace_active ("igrp_global_metric_defaults") == OPC_TRUE)
			{
			/* Loop though the entries in the global table	*/
			/* and print out their values.					*/
		
			printf ("\n\tIGRP Defaults for Metric Computation:\n");
			printf ("\t*************************************\n\n");
			printf ("\t\tInterface Speed        Delay        Bandwidth\n");
			printf ("\t\t---------------      ----------     ---------\n");
			printf ("\t\t  (bits/sec)           (10us)      (1E+10/bps)\n\n");
		
			for (i = 0; i < igrp_metric_component_table_size; i++)
				{
				printf ("\t\t %-14d       %-8d       %-10d\n",  (int) igrp_metric_component_table [i].media_speed, 
																(int) igrp_metric_component_table [i].delay, 
																(int) igrp_metric_component_table [i].bandwidth);
				}
		
			}
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_igrp_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_igrp_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_igrp_svar function. */
#undef own_id
#undef own_node_objid
#undef start_time
#undef own_process_record_handle
#undef igrp_silent_process
#undef triggered_update_dist
#undef net_ici_ptr
#undef sim_eff_mode
#undef variance
#undef timeout_val
#undef flush_val
#undef holddown_val
#undef update_stop_time
#undef update_interval
#undef gateway_status
#undef number_rte_table_entries
#undef ip_iface_table_size
#undef igrp_info_ptr
#undef route_table
#undef active_event_lptr
#undef route_update_timer
#undef triggered_update_timer
#undef interface_ici_ptr
#undef interface_delay
#undef interface_load
#undef interface_bandwidth
#undef interface_reliability
#undef interface_mtu
#undef debug_mode
#undef sent_traffic_trace_enabled
#undef received_traffic_trace_enabled
#undef local_bits_sent_hndl
#undef local_bits_received_hndl
#undef local_packets_sent_hndl
#undef local_packets_received_hndl
#undef global_bits_sent_hndl
#undef global_bits_received_hndl
#undef ip_cmn_rte_table
#undef routing_table_file_ptr
#undef clear_routes
#undef K1
#undef K2
#undef K3
#undef K4
#undef K5
#undef admin_distance
#undef igrp_my_params_attr_id
#undef igrp_intf_table
#undef ip_module_data_ptr
#undef intf_missing_rows_flag
#undef subintf_missing_rows_flag
#undef rtr_filter_ptr
#undef rtr_filter_objid
#undef igrp_unique_proc_id
#undef igrp_my_proc_params_objid
#undef default_metric
#undef igrp_rte_table_export_time_lptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_igrp_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_igrp_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (igrp)",
		sizeof (igrp_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_igrp_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	igrp_state * ptr;
	FIN_MT (_op_igrp_alloc (obtype))

	ptr = (igrp_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "igrp [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_igrp_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	igrp_state		*prs_ptr;

	FIN_MT (_op_igrp_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (igrp_state *)gen_ptr;

	if (strcmp ("own_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_id);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->start_time);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("igrp_silent_process" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_silent_process);
		FOUT
		}
	if (strcmp ("triggered_update_dist" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->triggered_update_dist);
		FOUT
		}
	if (strcmp ("net_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->net_ici_ptr);
		FOUT
		}
	if (strcmp ("sim_eff_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sim_eff_mode);
		FOUT
		}
	if (strcmp ("variance" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->variance);
		FOUT
		}
	if (strcmp ("timeout_val" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timeout_val);
		FOUT
		}
	if (strcmp ("flush_val" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flush_val);
		FOUT
		}
	if (strcmp ("holddown_val" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->holddown_val);
		FOUT
		}
	if (strcmp ("update_stop_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->update_stop_time);
		FOUT
		}
	if (strcmp ("update_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->update_interval);
		FOUT
		}
	if (strcmp ("gateway_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gateway_status);
		FOUT
		}
	if (strcmp ("number_rte_table_entries" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_rte_table_entries);
		FOUT
		}
	if (strcmp ("ip_iface_table_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_iface_table_size);
		FOUT
		}
	if (strcmp ("igrp_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_info_ptr);
		FOUT
		}
	if (strcmp ("route_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_table);
		FOUT
		}
	if (strcmp ("active_event_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_event_lptr);
		FOUT
		}
	if (strcmp ("route_update_timer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_update_timer);
		FOUT
		}
	if (strcmp ("triggered_update_timer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->triggered_update_timer);
		FOUT
		}
	if (strcmp ("interface_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_ici_ptr);
		FOUT
		}
	if (strcmp ("interface_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_delay);
		FOUT
		}
	if (strcmp ("interface_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_load);
		FOUT
		}
	if (strcmp ("interface_bandwidth" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_bandwidth);
		FOUT
		}
	if (strcmp ("interface_reliability" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_reliability);
		FOUT
		}
	if (strcmp ("interface_mtu" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_mtu);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("sent_traffic_trace_enabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sent_traffic_trace_enabled);
		FOUT
		}
	if (strcmp ("received_traffic_trace_enabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->received_traffic_trace_enabled);
		FOUT
		}
	if (strcmp ("local_bits_sent_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_bits_sent_hndl);
		FOUT
		}
	if (strcmp ("local_bits_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_bits_received_hndl);
		FOUT
		}
	if (strcmp ("local_packets_sent_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_packets_sent_hndl);
		FOUT
		}
	if (strcmp ("local_packets_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_packets_received_hndl);
		FOUT
		}
	if (strcmp ("global_bits_sent_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bits_sent_hndl);
		FOUT
		}
	if (strcmp ("global_bits_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bits_received_hndl);
		FOUT
		}
	if (strcmp ("ip_cmn_rte_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_cmn_rte_table);
		FOUT
		}
	if (strcmp ("routing_table_file_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->routing_table_file_ptr);
		FOUT
		}
	if (strcmp ("clear_routes" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->clear_routes);
		FOUT
		}
	if (strcmp ("K1" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->K1);
		FOUT
		}
	if (strcmp ("K2" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->K2);
		FOUT
		}
	if (strcmp ("K3" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->K3);
		FOUT
		}
	if (strcmp ("K4" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->K4);
		FOUT
		}
	if (strcmp ("K5" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->K5);
		FOUT
		}
	if (strcmp ("admin_distance" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->admin_distance);
		FOUT
		}
	if (strcmp ("igrp_my_params_attr_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_my_params_attr_id);
		FOUT
		}
	if (strcmp ("igrp_intf_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_intf_table);
		FOUT
		}
	if (strcmp ("ip_module_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_data_ptr);
		FOUT
		}
	if (strcmp ("intf_missing_rows_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intf_missing_rows_flag);
		FOUT
		}
	if (strcmp ("subintf_missing_rows_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subintf_missing_rows_flag);
		FOUT
		}
	if (strcmp ("rtr_filter_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rtr_filter_ptr);
		FOUT
		}
	if (strcmp ("rtr_filter_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rtr_filter_objid);
		FOUT
		}
	if (strcmp ("igrp_unique_proc_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_unique_proc_id);
		FOUT
		}
	if (strcmp ("igrp_my_proc_params_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_my_proc_params_objid);
		FOUT
		}
	if (strcmp ("default_metric" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->default_metric);
		FOUT
		}
	if (strcmp ("igrp_rte_table_export_time_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->igrp_rte_table_export_time_lptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

