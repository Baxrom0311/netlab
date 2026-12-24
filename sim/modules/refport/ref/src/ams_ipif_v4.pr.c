/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_ipif_v4.pr.c (240516 bytes, 6168 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_ipif_v4.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_ipif_v4_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <ip_with_rip_v3.h>
#include <ip_dgram_sup.h>
#include <ip_support.h>
#include <nato.h>
#include <oms_bgutil.h>
#include <lane_v2.h>
#include <pnni_rte_ptypes.h>

/* Transition conditions. */
#define ARRIVAL			(intrpt_type == OPC_INTRPT_STRM)

#define SIGNAL			((intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == AMSC_INTERFACE_SIGNAL))

#define ESTAB			(SIGNAL && (primitive == AMSC_SETUP_Con))

#define INCOMING		(SIGNAL && (primitive == AMSC_SETUP_Ind))

#define CALL_END		(SIGNAL && ((primitive == AMSC_RELEASE_Ind) || (primitive == AMSC_RELEASE_Con)))

#define RELEASE			(SIGNAL && (primitive == AMSC_RELEASE_Req))

#define TERMIN			((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code != AMSC_ARP_CONFIGURE_PHASE_2))

#define NEIGHBOR_NOTIFY	((intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == AMSC_NEIGHBOR_NOTIFY))

#define	ARP_CONFIGURE	((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == AMSC_ARP_CONFIGURE_PHASE_2))

#define	SELF_INTRPT		((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == 0))

#define SPVX_ORIG_NODE  ((conn_dest_addr == dest_addr) && (conn_src_addr == sv_atm_address))

#define SPVX_DEST_NODE 	((conn_dest_addr == sv_atm_address) && (conn_src_addr == dest_addr))

#define	VC_AAL_TYPE		5

#define ATM_ADDR_RESOLVED ((atm_state_ptr->atm_address != AMSC_ATM_ADDR_INVALID))
/* Debugger traces. */
#define LTRACE_ACTIVE 	(debug_mode &&								\
							(op_prg_odb_ltrace_active ("ams") || 	\
							op_prg_odb_ltrace_active ("ams_ipif")))


#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))

#define LTRACE_PVP_ACTIVE		(op_prg_odb_ltrace_active ("pvp"))

/* Timer routines */
#define		AMSC_IPIF_TIMER_START				OPC_TRUE
#define		AMSC_IPIF_TIMER_NO_START			OPC_FALSE

/* Defines for connection state.	*/
#define		AMSC_IPIF_WAIT_EST_CON			0
#define		AMSC_IPIF_CONNECTED				1
#define		AMSC_IPIF_WAIT_REL_CON			2

/* Interrupt code for connection release procedure	*/
/* interrpt.										*/
#define 	AMSC_IPIF_CONN_RELEASE_REQ		10

/* Define for no physical address used when opening */
/* connections where the dest physical address is	*/
/* not known.										*/
#define AMSC_IPIF_NO_PHYS_ADDR		-1

/* Definitions for Max Length of the connection reference number,  	*/
/* and (dest_address + char_name) strings used as keys for			*/
/* the hash tables connection_ref_htable, pvx_connection_set_htable,*/
/* and svc_connection_set_htable. 									*/ 
#define		MAX_CONN_REF_LEN		20
#define 	MAX_CONN_SET_KEY_LEN	256

/* Constant to define a PVX connection type, i.e. it may be 	*/
/* SPVC / 	PVC/SPVP/PVP						*/
#define		AMSC_IPIF_CONN_TYPE_PVX	10

/* Constant to define if the packet is a background utilization	*/
/* tracer packet.												*/
#define	AMSC_IPIF_BGUTIL_PKT	-2

/* This identifier distinguishes the type of address to be translated.	*/
#define	AMSC_ADDR_TYPE_ATM			NATOC_LOWER_LAYER_ADDR_TYPE_1
#define AMSC_ADDR_TYPE_MINOR_PORT	NATOC_LOWER_LAYER_ADDR_TYPE_3

#define	AMSC_ARP_CONFIGURE_PHASE_1			-10
#define	AMSC_ARP_CONFIGURE_PHASE_2			-11

/* Required stream indices for the IP route layer module. 		*/
#define IPIFC_IP_INPUT_STREAM   	from_ip_stream_index
#define IPIFC_IP_OUTPUT_STREAM  	to_ip_stream_index

/* No conn_ref found, used for searching for connections 	*/
/* by conn_ref.												*/
#define AMSC_IPIF_NO_CONN_REF		-1

/* Define the type of hash table from which an element has to be removed */
#define AMSC_CONN_SET_HTABLE	0
#define AMSC_CONN_REF_HTABLE	1

/* Define constant for invalid characteristic name */
#define AMSC_IPIF_CHAR_NAME_INVALID		""

/* Define constant for characteristic not used */
#define AMSC_IPIF_CHAR_NOT_USED		-1

/* Define constant for End of simulation */
#define AMSC_IPIF_END_OF_SIMULATION	-1.0

/* Define constants for default values of the traffic	*/
/* contract parameters.								*/
#define	AMSC_IPIF_DEFAULT_PCR	(1*1000000)/AMSC_ATM_CELL_DATA_SIZE
#define	AMSC_IPIF_DEFAULT_CDVT	1.0
#define	AMSC_IPIF_DEFAULT_MCR	(0*1000000)/AMSC_ATM_CELL_DATA_SIZE
#define	AMSC_IPIF_DEFAULT_SCR	(0.5*1000000)/AMSC_ATM_CELL_DATA_SIZE
#define	AMSC_IPIF_DEFAULT_MBS	10
#define	AMSC_IPIF_DEFAULT_CDV	10
#define	AMSC_IPIF_DEFAULT_CTD	200
#define	AMSC_IPIF_DEFAULT_CLR	3E-07

/* Global variable for connection reference count. */
int	ams_ipif_connection_ref_count = 0;

/***** Globals *****/
extern IpT_Address	IpI_Broadcast_Addr;

/* Flags defining the action to be taken while 		*/
/* finding connections (ams_ipif_conn_find). 		*/
typedef enum AmsT_Ipif_Conn_Find_Flags
	{
	AMSC_IPIF_CONN_DO_NOT_REMOVE,
	AMSC_IPIF_CONN_REMOVE,
	AMSC_IPIF_PKT_FROM_IP,
	AMSC_IPIF_PKT_FROM_IP_REMOVE
	} AmsT_Ipif_Conn_Find_Flags;

/* Constants to define the type of bgutil packet				*/
typedef enum AmsT_Ipif_Bgutil_Pkt_Type
	{
	AMSC_IPIF_NO_PACKET,
	AMSC_IPIF_NOT_BGUTIL,
	AMSC_IPIF_BGUTIL_TRACER,
	AMSC_IPIF_BGUTIL_DST_TO_SRC
	} AmsT_Ipif_Bgutil_Pkt_Type;

/* Flags defining the routines to be executed for	*/
/* destroying pointers and freeing memory.			*/
typedef enum AmsT_Ipif_Destroy_Flags
	{
	AMSC_IPIF_DESTROY_PK_FROM_IP,
	AMSC_IPIF_DESTROY_PK_FROM_AAL
	} AmsT_Ipif_Destroy_Flags;

/* Flags defining the routines to be executed for	*/
/* writing log messages.			*/
typedef enum AmsT_Ipif_Log_Write_Flags
	{
	AMSC_IPIF_SVC_DISABLED_LOG_WRITE
	} AmsT_Ipif_Log_Write_Flags;
	
typedef struct
	{
	List*					packet_queue;
	Evhandle				term_timer;
	int						established;
	int						dest_addr;
	int						local_minor_port;
	AtmT_Connection_Handle 	atm_conn_handle;
	Ici*					ipif_handle_iciptr;
	int						conn_ref;
	int						spvx_deletion_time;

	/* Flag to indicate if this connection should	*/
	/* be released upon getting a establish signal	*/
	Boolean				to_be_released;

	/* Flag indicating that this connection needs 	*/
	/* to be re-opened after it is torn down.		*/
	int					needs_to_be_reestablished;

	/* Flag indicating that this connection is a PVC. 		*/
	/* Currently, this is only used for debugging purposes	*/
	/* and to force background utilization tracer packets	*/
	/* to use PVCs.											*/
	AmsT_Conn_PVC		pvc_connection;
	
	/* Flag that indicates that this connection is a PVP	*/
	Boolean				pvp_connection;
	} AmsT_Ipif_Conn;

/* Structure to store the SVC or PVX connected to a 	*/
/* particular subinterface.								*/
typedef struct
	{
	AmsT_Ipif_Conn*		conn_ptr;
	char*				dest_char;
	} AmsT_Ipif_Conn_Table_Entry;

typedef struct
	{
	Packet*		pkptr;
	Ici*		iciptr;
	int			instrm;
	} AmsT_Ipif_Pk_Struc;

typedef struct
	{
	AmsT_Traf_Contract*		traf_con_ptr;
	AmsT_QoS_Parms*			qos_parms_ptr;
	int						ipif_qos_class;
	} AmsT_Traf_Parm_Config;

typedef struct
	{
	int		connection_ref;
	int 	dest_address;
	int		local_minor_port;
	int		connection_type;
	char*	char_name;
	} AmsT_ATM_Con_Ref;

typedef struct
	{
	int							dest_address;
	PrgT_String_Hash_Table*		svc_htable;
	PrgT_String_Hash_Table*		pvx_htable;
	} AmsT_ATM_Dest_Connections;

/* Procedure declarations. */
static AmsT_Ipif_Bgutil_Pkt_Type 
								ams_ipif_bgutil_pkt_type_get (Packet*, IpT_Qos_Matching_Info*);
static Compcode 				ams_ipif_next_ip_addr_translate (InetT_Address, Packet*, int*, int*, Boolean*, int*);
static void 					ams_ipif_destroy (AmsT_Ipif_Destroy_Flags,Ici*,IpT_Qos_Matching_Info*,Packet*);
static void 					ams_ipif_init ();
static void 					ams_ipif_pk_from_ip_handle (Packet * pkptr, Ici* iciptr);
static void 					ams_ipif_pk_from_aal_handle (Packet * pkptr, Ici* iciptr);
static void 					ams_ipif_svc_default_traf_chars_set (AmsT_Traf_Contract**,AmsT_QoS_Parms**,AmsT_Traf_Characteristic_Desc**,
								AmsT_Traf_Characteristic_Desc**, int*);
static void 					ams_ipif_char_name_list_insert (char*);
static AmsT_Ipif_Conn*			ams_ipif_conn_find_pvx_htable (char*, AmsT_Ipif_Conn_Find_Flags, int);
static AmsT_Ipif_Conn*			ams_ipif_conn_find_cc_conn_list (char*,AmsT_Ipif_Conn_Find_Flags,int,IpT_Qos_Matching_Info*,AmsT_Ipif_Bgutil_Pkt_Type,int);
static AmsT_Ipif_Conn*			ams_ipif_conn_find_svc_htable (char*, AmsT_Ipif_Conn_Find_Flags,char*, AmsT_Ipif_Bgutil_Pkt_Type,int);
static void						ams_ipif_conn_in_conn_htables_remove(int,char*,int,int);
static void						ams_ipif_incoming_conn_setup_req_process (Ici*, AtmT_Connection_Handle);
static Compcode 				ams_ipif_pk_fm_ip_handle_no_conn_exists (AmsT_Ipif_Conn*, Packet*, int, AmsT_Ipif_Bgutil_Pkt_Type, char*, int, IpT_Qos_Matching_Info*);
static Compcode 				ams_ipif_pk_fm_ip_handle_pvc_exists (AmsT_Ipif_Conn*, Packet*);
static Compcode 				ams_ipif_pk_fm_ip_handle_pvp_exists (AmsT_Ipif_Conn*, Packet*, int, AmsT_Ipif_Bgutil_Pkt_Type, int, IpT_Qos_Matching_Info*);
static Compcode 				ams_ipif_pk_fm_ip_handle_svc_exists (AmsT_Ipif_Conn*, Packet*, AmsT_Ipif_Bgutil_Pkt_Type, IpT_Qos_Matching_Info*);
static void						ams_ipif_no_conn_opened_log_write (Packet*, int, IpT_Qos_Matching_Info*, Boolean);

static void 					ams_ipif_app_traffic_contract_parse (Objid);
static void 					ams_ipif_existing_conn_use (AmsT_Ipif_Conn*, AmsT_Ipif_Conn*, AmsT_Traf_Contract*, int, int);
	
static AmsT_Ipif_Conn*			ams_ipif_conn_find (int, int, AmsT_Ipif_Conn_Find_Flags, char*, AmsT_Ipif_Bgutil_Pkt_Type, IpT_Qos_Matching_Info*);
static AmsT_Ipif_Conn*			ams_ipif_vc_in_spvp_find (AtmT_Connection_Handle, char*);
static AmsT_Ipif_Conn*			ams_ipif_conn_find_ref (int, int);
static AmsT_Ipif_Conn*			ams_ipif_conn_open (int, int, Boolean, AmsT_Ipif_Conn*, Boolean, AtmT_Connection_Handle, int, const char*, Boolean);
static AmsT_Ipif_Conn*			ams_ipif_conn_mem_alloc (void);
static void 					ams_ipif_default_traf_contract_create (void);
static void 					ams_ipif_packet_char_name_get (char*, IpT_Qos_Matching_Info*);
static AmsT_Ipif_Conn* 			ams_ipif_spvx_conn_create (AtmT_Connection_Handle, int, int, const char*, AmsT_Ipif_Bgutil_Pkt_Type);

static void				ams_ipif_conn_timer_set (AmsT_Ipif_Conn*, Boolean, Boolean);
static void				ams_ipif_connection_request (AmsT_Ipif_Conn*, AtmT_Connection_Handle, const char*);
static void				ams_ipif_conn_delete_ref (int);
static void				ams_ipif_conn_packets_send (AmsT_Ipif_Conn*);
static void				ams_ipif_packet_arrival_handle ();
static void				ams_ipif_error (const char*, const char*, const char*);
static void				ams_ipif_warn (const char*, const char*, const char*);
static void				ams_ipif_interface_register (int minor_port);
static void				ams_ipif_atm_address_register (InetT_Address ip_network_address, int minor_port);
static Compcode			ams_arp_rtab_phys_addr_get (InetT_Address, int*);
static void				ams_ipif_enqueue_dgram (AmsT_Ipif_Conn*, Packet*);
static void				ams_ipif_configure_spvx (AtmT_Connection_Handle, AmsT_Ipif_Conn*, int, AmsT_Ipif_Bgutil_Pkt_Type);
static void				ams_ipif_spvx_conn_handle_list_get (void);
static char*			ams_ipif_dest_char_get (int dest_addr, const char* char_name);
static Boolean 			ams_ipif_bgutil_check (const char*);
static Compcode			ams_ipif_arp_configure_phase_1 (void);
static void				ams_ipif_arp_configure_phase_2 (void);
static AmsT_QoS_Parms* 	ams_ipif_qos_parms_copy (AmsT_QoS_Parms* qos_parms_ptr);
/* static void				ams_ipif_bgutil_dst_to_src_pkt_deliver (Packet*, InetT_Address, int);*/
static void				ams_ipif_pvx_table_entry_insert (char* dest_char, AmsT_Ipif_Conn* pvx_conn_ptr, int minor_port);
static  AmsT_Ipif_Conn*	ams_ipif_pvx_table_entry_get (char* dest_char, int minor_port);
static void				ams_ipif_svc_table_entry_insert (char* dest_char, AmsT_Ipif_Conn* pvx_conn_ptr, int minor_port);
static  AmsT_Ipif_Conn*	ams_ipif_svc_table_entry_get (char* dest_char, int minor_port);
static void				ams_ipif_conn_info_print (AmsT_Ipif_Conn* conn_ptr);
static AtmT_Connection_Handle ams_ipif_conn_find_cc_conn_by_name (char* atm_pvc_name);
static AmsT_Ipif_Conn** ams_ipif_vc_name_table_get (char* atm_pvc_name);
static void            ams_ipif_vc_name_table_insert (char* atm_pvc_name, AmsT_Ipif_Conn** conn_pptr); 

static AmsT_Ipif_Conn* ams_ipif_conn_by_name_find (char* atm_pvc_name, Boolean* is_layer_2_mapping_used, 
	AmsT_Ipif_Bgutil_Pkt_Type	bgutil_pkt_type);

static void 		   ams_ipif_pk_on_conn_send (Packet* pkptr, AmsT_Ipif_Conn* conn_ptr, int ATM_addr, 
	AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, char* pkt_char_name,
	int local_minor_port, IpT_Qos_Matching_Info* pvx_matching_info_ptr, 
	Boolean is_layer_2_mapping_used);

static void				ams_ipif_bgutil_vc_objid_set (Packet* pkptr, Objid vc_objid);

EXTERN_C_BEGIN
int						atm_pvx_endpoint_compare_proc (const void* endpoint1_ptr, const void* endpoint2_ptr);
static void				ams_ipif_connection_release_req (void*, int);
static void				ams_ipif_nbr_intrpt_proc (AmsT_Neighbor_Data*, AmsT_Neighbor_Desc*, void*);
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
	Objid	                  		my_id                                           ;	/* Object ID of the surrounding IPAL processor.  */
	Objid	                  		my_node_id                                      ;	/* Node object ID of the surrounding node.  */
	Objid	                  		call_control_module_id                          ;	/* Call Control module object ID  */
	List*	                  		packet_list                                     ;	/* Packets arriving before the neighbor discovery is complete.  */
	AmsT_Neighbor_Data*	    		neighbor_data_ptr                               ;	/* Structure containing neighbor information  */
	int	                    		to_call_control_stream_index                    ;	/* IPAL->Call Control Stream index  */
	int	                    		from_call_control_stream_index                  ;	/* IPAL<-Call Control Stream index  */
	int	                    		to_ip_stream_index                              ;	/* IPAL->IP Stream index  */
	int	                    		from_ip_stream_index                            ;	/* IPAL<-IP Stream index  */
	int	                    		debug_mode                                      ;	/* Is OPNET debugger (ODB) ON?  */
	double	                 		inactive_release_time                           ;	/* This value is set by a process model attribute.       */
	                        		                                                	/* Conections will released if they are inactive longer   */
	                        		                                                	/* than this time.                              */
	Boolean	                		dest_addr_info_obtained                         ;	/* Has the ATM destination address information been obtained?  */
	List*	                  		dest_addr_list_ptr [2]                          ;	/* A list of ATM addresses of nodes/interfaces on   */
	                        		                                                	/* an IP network address                            */
	                        		                                                	/* The first element in the array contains the     */
	                        		                                                	/* list of IPv4 destinations while the second       */
	                        		                                                	/* element contains the list of IPv6 destinations.  */
	NatoT_Table_Handle	     		global_ip_table_handle                          ;	/* A handle to the global IP table.  */
	IpT_Interface_Info *	   		local_intf_ptr                                  ;	/* IP Interface details to which this ATM stack is connected  */
	short	                  		local_intf_table_index                          ;
	Boolean	                		log_written                                     ;	/* Have we written a log message, indicating that  */
	                        		                                                	/* IP-ATM address translation has failed?          */
	int	                    		sv_atm_address                                  ;	/* ATM address of this node  */
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* Handle to this process, obtained on registering in the  */
	                        		                                                	/* model-wide process registry.                            */
	Boolean	                		pvc_configuration_complete                      ;	/* Flag that indicates if PVC configuration has been completed  */
	Boolean	                		pvp_configuration_complete                      ;	/* Flag that indicates if PVP configuration has been completed  */
	PrgT_String_Hash_Table*			gbl_net_addr_htable_ptr                         ;	/* Pointer to the global network address hash table,  */
	                        		                                                	/* hashed by  IP network address (string).            */
	AtmT_ATM_State*	        		atm_state_ptr                                   ;	/* ATM state information published by ATM Layer  */
	List*	                  		spvx_conn_handle_lptr                           ;	/* Reference to the list of SPVX connection handles maintained  */
	                        		                                                	/* by call control module.                                      */
	                        		                                                	/* ************* LISTS *************                            */
	List*	                  		atm_conn_char_name_lptr                         ;	/* List of characteristic names of connections from this node  */
	PrgT_String_Hash_Table*			connection_ref_htable                           ;	/* Connection reference hash table  */
	PrgT_String_Hash_Table*			pvx_connection_set_htable                       ;	/* PVX connections set hashed by (dest address +  */
	                        		                                                	/* outgoing characteristic name)                  */
	PrgT_String_Hash_Table*			svc_connection_set_htable                       ;	/* SVC connections set hashed by (dest address +  */
	                        		                                                	/* outgoing characteristic name)                  */
	List*	                  		old_connections_lptr                            ;	/* Contains the connections that are being released.                                        */
	                        		                                                	/* A connection is inserted into this list only when there are parallel connections setup.  */
	AmsT_Ipif_Conn_Table_Entry*			subintf_pvx_conn_ptr_array                      ;	/* Array of PVXs connected to each subinterface.     */
	                        		                                                	/* Note that only a single PVC can be connected to   */
	                        		                                                	/* each subinterface. The number of entries in this  */
	                        		                                                	/* array would be the same as the number of Ip       */
	                        		                                                	/* subinterfaces on this interface                   */
	PrgT_String_Hash_Table**			subintf_svc_htable_ptr_array                    ;	/* The SVCs connected to each subinterface is      */
	                        		                                                	/* stored in a separate hash table. These hash     */
	                        		                                                	/* tables are stored in this array. The number of  */
	                        		                                                	/* entries in this array would be the same as the  */
	                        		                                                	/* number of Ip subinterfaces on this interface    */
	PrgT_String_Hash_Table*			vc_name_htable                                  ;	/* Hash table used for retrieving PVCs by the name used in Layer 2 Mapping. The entriesin  */
	                        		                                                	/* this hash are added as needed from the list of connections maintained by Call Control    */
	                        		                                                	/* ************* LISTS *************                                                         */
	Boolean	                		no_svc_log_written                              ;	/* Have we already written a log notifying  */
	                        		                                                	/* that SVCs are disabled on this node?     */
	IpT_Rte_Module_Data *	  		ip_module_data_ptr                              ;	/* Pointer to the IP module data  */
	PrgT_String_Hash_Table*			svc_traf_contract_htable                        ;	/* Traffic contracts defined in SVC Characteristics on the node  */
	                        		                                                	/* -> hash table with Characteristic name as the key.            */
	Boolean	                		svc_disabled                                    ;	/* Are SVCs disabled on this node?  */
	AmsT_Ipif_Pk_Struc	     		pk_struc                                        ;	/* Structure containing a pointer to the incoming  */
	                        		                                                	/* packet and its ICI & stream information.        */
	char	                   		pid_string [128]                                ;
	char	                   		proc_model_name [50]                            ;
	} ams_ipif_v4_state;

#define my_id                   		op_sv_ptr->my_id
#define my_node_id              		op_sv_ptr->my_node_id
#define call_control_module_id  		op_sv_ptr->call_control_module_id
#define packet_list             		op_sv_ptr->packet_list
#define neighbor_data_ptr       		op_sv_ptr->neighbor_data_ptr
#define to_call_control_stream_index		op_sv_ptr->to_call_control_stream_index
#define from_call_control_stream_index		op_sv_ptr->from_call_control_stream_index
#define to_ip_stream_index      		op_sv_ptr->to_ip_stream_index
#define from_ip_stream_index    		op_sv_ptr->from_ip_stream_index
#define debug_mode              		op_sv_ptr->debug_mode
#define inactive_release_time   		op_sv_ptr->inactive_release_time
#define dest_addr_info_obtained 		op_sv_ptr->dest_addr_info_obtained
#define dest_addr_list_ptr      		op_sv_ptr->dest_addr_list_ptr
#define global_ip_table_handle  		op_sv_ptr->global_ip_table_handle
#define local_intf_ptr          		op_sv_ptr->local_intf_ptr
#define local_intf_table_index  		op_sv_ptr->local_intf_table_index
#define log_written             		op_sv_ptr->log_written
#define sv_atm_address          		op_sv_ptr->sv_atm_address
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define pvc_configuration_complete		op_sv_ptr->pvc_configuration_complete
#define pvp_configuration_complete		op_sv_ptr->pvp_configuration_complete
#define gbl_net_addr_htable_ptr 		op_sv_ptr->gbl_net_addr_htable_ptr
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define spvx_conn_handle_lptr   		op_sv_ptr->spvx_conn_handle_lptr
#define atm_conn_char_name_lptr 		op_sv_ptr->atm_conn_char_name_lptr
#define connection_ref_htable   		op_sv_ptr->connection_ref_htable
#define pvx_connection_set_htable		op_sv_ptr->pvx_connection_set_htable
#define svc_connection_set_htable		op_sv_ptr->svc_connection_set_htable
#define old_connections_lptr    		op_sv_ptr->old_connections_lptr
#define subintf_pvx_conn_ptr_array		op_sv_ptr->subintf_pvx_conn_ptr_array
#define subintf_svc_htable_ptr_array		op_sv_ptr->subintf_svc_htable_ptr_array
#define vc_name_htable          		op_sv_ptr->vc_name_htable
#define no_svc_log_written      		op_sv_ptr->no_svc_log_written
#define ip_module_data_ptr      		op_sv_ptr->ip_module_data_ptr
#define svc_traf_contract_htable		op_sv_ptr->svc_traf_contract_htable
#define svc_disabled            		op_sv_ptr->svc_disabled
#define pk_struc                		op_sv_ptr->pk_struc
#define pid_string              		op_sv_ptr->pid_string
#define proc_model_name         		op_sv_ptr->proc_model_name

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_ipif_v4_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_ipif_v4_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
ams_ipif_init ()
	{
	Objid		atm_ip_parms_objid, atm_ip_parms_child_id;

	/** This function performs the initialization process of IPAL.				**/
	FIN (ams_ipif_init ());
	
	/* Obtain the object ID of the surrounding IPAL processor.					*/
	my_id = op_id_self ();
	
	/* Obtain the node object ID of the surrounding node.						*/
	my_node_id = op_topo_parent (my_id);
	
	/* Initialize the status of the notification log flag 						*/
	log_written = OPC_FALSE;

	/* Initialize the status of the notification log flag 						*/
	no_svc_log_written = OPC_FALSE;

	/* Determine whether or not the simulation is in debug mode.				*/
	debug_mode = op_sim_debug ();
	
	/* Initialize the display string.											*/
	sprintf (pid_string, "ams_ipif_v4 PID (%d)", op_pro_id (op_pro_self ()));
	
	/* Initialize the PVC configuration flag that indicates if PVC 				*/
	/* configuration has been completed											*/
	pvc_configuration_complete = OPC_FALSE;
	
	/* Create the connection ref hash table indexed by the conn_ref number 		*/
	/* assigned to each connection 												*/
	connection_ref_htable = (PrgT_String_Hash_Table*) 
		prg_string_hash_table_create (200, MAX_CONN_REF_LEN);
	
	/* Create PVX connection set hash table 									*/
	pvx_connection_set_htable = (PrgT_String_Hash_Table*) 
		prg_string_hash_table_create (200, MAX_CONN_SET_KEY_LEN);

	/* Create SVC connection set hash table 									*/
	svc_connection_set_htable = (PrgT_String_Hash_Table*) 
		prg_string_hash_table_create (200, MAX_CONN_SET_KEY_LEN);

	/* Create a hash table of PVX connections, with the key being just         */
	/* the name of the PVX connection - this is useful for translating the PVX */
	/* name specified in Layer 2 Mapping into a connection handle.             */
	vc_name_htable = (PrgT_String_Hash_Table*) 
		prg_string_hash_table_create (200, MAX_CONN_SET_KEY_LEN); 	
	
	/* Create a list for storing old connections, i.e. connections not carrying	*/
	/* active traffic (to be released) 											*/ 
	old_connections_lptr = op_prg_list_create ();

	/* Create the hash table for storing the SVC traffic contracts, and qos 	*/
	/* params defined on the node 												*/ 
	svc_traf_contract_htable = (PrgT_String_Hash_Table*) 
		prg_string_hash_table_create (200, MAX_CONN_SET_KEY_LEN);
	
	/* Create the list to store the characteristic names of all	connections 	*/
	/* from this node. 															*/ 
	atm_conn_char_name_lptr = op_prg_list_create ();
	
	/* Create a packet list in which to keep packets that arrive during 		*/
	/* neighbor notification.													*/
	packet_list = op_prg_list_create ();

	if (pvx_connection_set_htable == OPC_NIL || packet_list == OPC_NIL ||
		svc_connection_set_htable == OPC_NIL || connection_ref_htable == OPC_NIL)
		ams_ipif_error ("Unable to create connection list or packet list.", 
			OPC_NIL, OPC_NIL);

	/* Set the AAL module id to the NULL value.									*/
	call_control_module_id = OPC_OBJID_NULL;
	
	/* Obtain neighbor information.												*/
	neighbor_data_ptr = ams_neighbor_data_build ();
	
	/* Obtain the process model name											*/
	op_ima_obj_attr_get (my_id, "process model", &proc_model_name);
	
	/* Register this module in the model-wide process registry					*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register(
		my_node_id,
		my_id, 
		op_pro_self (), 
		proc_model_name);
	
	/* Register the protocol attribute											*/
	oms_pr_attr_set (own_process_record_handle, 
		"protocol", OMSC_PR_STRING, "ipal", 
		OPC_NIL);
	
	/* Read the ATM IP Parameters attribute										*/
	op_ima_obj_attr_get (my_id, "ATM IP Parameters", &atm_ip_parms_objid);
	atm_ip_parms_child_id = op_topo_child (atm_ip_parms_objid, OPC_OBJTYPE_GENERIC, 0);

	/* Parse the Application Traffic Contract compound attribute, insert the 	*/
	/* traffic characteristics into the traffic contract and store them in the	*/
	/* list traf_contract_list_ptr 												*/ 
	ams_ipif_app_traffic_contract_parse (atm_ip_parms_child_id);

	/* Determine the inactivity time after which a connection will be released.	*/
	/* Verify that the value is greater than 0.0.								*/
	if (op_ima_obj_attr_get (atm_ip_parms_child_id, "SVC Inactivity Release Timer",
		&inactive_release_time) == OPC_COMPCODE_FAILURE)
		{
		ams_ipif_error ("Unable to get inactivity release time from attribute.",
			OPC_NIL, OPC_NIL);
		}

	/* Initially the ATM destination address information has not been obtained.	*/
	dest_addr_info_obtained = OPC_FALSE;

	gbl_net_addr_htable_ptr = pnni_rte_net_addr_hash_table_get ();

	FOUT;
	} /* End of ams_ipif_init ()												*/

static void ams_ipif_app_traffic_contract_parse (Objid atm_ip_child_id)
	{
	int 						num_entries = 0;
	int 						ith_entry;
	Objid						comp_id;
	Objid						child_id;
	Objid						traf_contract_id;
	char						out_char_name [256];
	char						in_char_name [256];
	void*						dummy = OPC_NIL;
	AmsT_Traf_Parms*			traf_parms_ptr = OPC_NIL;
	AmsT_QoS_Parms*				qos_parms_ptr = OPC_NIL;
	AmsT_Traf_Contract*			traf_con_ptr = OPC_NIL;
	AmsT_Traf_Parm_Config*		traf_parm_config_handle = OPC_NIL;
	Boolean						default_traf_contract_exists = OPC_FALSE;
	
	/** This function parses the  compound attribute app_traffic_characteristics**/
	/** which contains the compound attributes -> Traffic characteristics		**/
	/** and Traffic contract 													**/
	FIN (ams_ipif_app_traffic_contract_parse (<args>));
	
	/* Obtain the object id of the compound attribute that contains the traffic	*/
	/* characteristics and traffic contract parameters 							*/
	op_ima_obj_attr_get (atm_ip_child_id, "SVC Characteristics", &comp_id);

	/* Obtain the number of 'Traffic characteristics to Traffic Contract 		*/
	/* Mapping' entries in this compound attribute								*/
	num_entries = op_topo_child_count (comp_id, OPC_OBJTYPE_GENERIC);

	/* If there are no characteristics defined on the node, SVCs will not be 	*/
	/* set-up in absence of any explicitly defined PVX connections.				*/
	if (num_entries == 0)
		{
		svc_disabled = OPC_TRUE;
		
		/* No further parsing is required.										*/
		FOUT;
		}
	else
		{
		svc_disabled = OPC_FALSE;
		}
	
	for (ith_entry = 0; ith_entry < num_entries; ith_entry++)
		{
		/* Get the child id of this application_traffic_contract compound 		*/
		/* attribute. 															*/
		child_id = op_topo_child (comp_id, OPC_OBJTYPE_GENERIC, ith_entry);

		/* Obtain the object ID of the traffic contract parameters.				*/
		op_ima_obj_attr_get (child_id, "Traffic Characteristics", out_char_name);
		
		/* A list, atm_conn_char_name_lptr, is maintained to assign a 			*/
		/* characteristic name to an incoming packet, based on its 				*/
		/* characteristics. Insert this entry into the list.					*/
		ams_ipif_char_name_list_insert (out_char_name);
		
		/* Make Incoming characteristic same as Outgoing, for saving into the 	*/
		/* traffic contract.SVCs, by default will have the same traffic 		*/
		/* characteristics in either direction.									*/ 
		strcpy (in_char_name, out_char_name);

		/* Obtain the object ID of the traffic contract parameters.				*/
		op_ima_obj_attr_get (child_id, "Traffic Contract", &traf_contract_id);

		/* Create a handle to store the traffic parameter configuration, traffic*/
		/* contract pointer and qos parameters pointer	 						*/
		traf_parm_config_handle = (AmsT_Traf_Parm_Config*) 
			ams_mem_alloc (sizeof (AmsT_Traf_Parm_Config));
			
		/* Parse the compound attribute that contains the traffic contract 		*/
		/* information															*/
		traf_parms_ptr = (AmsT_Traf_Parms*) ams_mem_alloc (sizeof (AmsT_Traf_Parms));
		qos_parms_ptr = (AmsT_QoS_Parms*) ams_mem_alloc (sizeof (AmsT_QoS_Parms));

		/* Call the parsing function that will return all the traffic and QoS 	*/
		/* parameters															*/
		ams_tm_traffic_contract_parse (traf_contract_id, traf_parms_ptr, qos_parms_ptr, 
			&traf_parm_config_handle->ipif_qos_class);

		/* Create a traffic contract from the above params						*/
		traf_con_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
		
		/* We don't need traf_parms_ptr any more. Destroy it.					*/
		ams_mem_free (traf_parms_ptr);
		
		/* These connections will be used with SVCs, not PVCs.					*/
		ams_tm_traffic_contract_pvc_connection_set (traf_con_ptr, AmsC_Conn_PVC_False);

		/* These connections will be used with SVCs, not PVPs.					*/
		traf_con_ptr->pvp_connection = OPC_FALSE;

		/* Allocate memory for the characteristic names in the traffic contract	*/
		traf_con_ptr->in_char_name = (char *) op_prg_mem_alloc 
		((strlen (in_char_name) + 1) * sizeof (char));
		traf_con_ptr->out_char_name = (char *) op_prg_mem_alloc 
			((strlen (out_char_name) + 1) * sizeof (char));

		/* Store Characteristic names in the traffic contract					*/
		strcpy (traf_con_ptr->in_char_name, in_char_name);
		strcpy (traf_con_ptr->out_char_name, out_char_name);
		
		/* Create the handle for traffic parameters configuration 				*/
		traf_parm_config_handle->traf_con_ptr = traf_con_ptr;
		traf_parm_config_handle->qos_parms_ptr = qos_parms_ptr;
		
	   	/* Insert the traffic contract into the traffic contracts hash table. 	*/
		/* This table is looked-up, and the mapped traffic contract obtained 	*/
		/* when a new connection is created 									*/  
		prg_string_hash_table_item_insert (svc_traf_contract_htable, 
			out_char_name, traf_parm_config_handle, &dummy);
		
		if (!strcmp(out_char_name, "Default"))
			{
			default_traf_contract_exists = OPC_TRUE;
			}
		}
	
	/* If default characteristics and traffic contract are not specified, 		*/
	/* create default traffic contract. 										*/
	if (!default_traf_contract_exists)
		{
		ams_ipif_default_traf_contract_create ();
		}
	
	FOUT;
	} /* End ams_ipif_app_traffic_contract_parse (<args>) 						*/

static void
ams_ipif_packet_arrival_handle ()
	{
	int						intrpt_stream;
	
	/** Handle a stream interrupt.If the packet is from the AAL, pass it up.	**/
	/** If it is from IP_RTE, determine if an appropriate connection exists.	**/
	/** If the connection exists, send the packet.Otherwise, initiate a			**/
	/** connection and queue the packet for transmission once the connection	**/
	/** has been established.													**/
	FIN (ams_ipif_packet_arrival_handle ());

	/* Handle packet arrival. 													*/
	intrpt_stream = pk_struc.instrm;
	
	if (intrpt_stream == IPIFC_IP_INPUT_STREAM)
		{
		/* Handle the packet received from IP.									*/
		ams_ipif_pk_from_ip_handle (pk_struc.pkptr, pk_struc.iciptr);
		}
	else
		{
		/* Handle the packet received from AAL.									*/
		ams_ipif_pk_from_aal_handle (pk_struc.pkptr, pk_struc.iciptr);
		}
	
	FOUT;
	}	/* End of ams_ipif_packet_arrival_handle ()								*/	


static AmsT_Ipif_Conn** 
ams_ipif_vc_name_table_get (char* atm_pvc_name)
	{
	AmsT_Ipif_Conn** conn_pptr = OPC_NIL; 
	
	/* Returns a connection handle from the name-based hash  */
	/* of connections maintained locally by this process.    */
	FIN(ams_ipif_vc_name_table_get(atm_pvc_name)); 
	
	conn_pptr = (AmsT_Ipif_Conn**) prg_string_hash_table_item_get(vc_name_htable, atm_pvc_name); 
	
	FRET (conn_pptr); 
	}


static void
ams_ipif_vc_name_table_insert (char* atm_pvc_name, AmsT_Ipif_Conn** conn_pptr)
	{
	void* dummy; 
	
	/* Insert a connection handle into the name-based hash  */
	/* of connections maintained locally by this process.    */
	FIN (ams_ipif_vc_name_table_insert (atm_pvc_name, conn_ptr)); 
	
	prg_string_hash_table_item_insert (vc_name_htable, atm_pvc_name, conn_pptr, &dummy); 
	
	FOUT;	
	}


static AtmT_Connection_Handle 
ams_ipif_conn_find_cc_conn_by_name (char* atm_pvc_name)
	{
	int num_conns, i; 
	AtmT_Connection_Handle spvx_atm_conn_handle; 
	
	/* Searches for a connection among the list of connections maintained */
	/* by Call Control. Returns the connection, if it exists. Otherwise,  */
    /* returns OPC_NIL. */
		
	FIN (ams_ipif_conn_find_cc_conn_by_name (char* atm_pvc_name)); 
	
	if (spvx_conn_handle_lptr == OPC_NIL)
		FRET(OPC_NIL); 
	
	num_conns = op_prg_list_size (spvx_conn_handle_lptr); 
	
	for (i = 0; i < num_conns; i++)
		{
		spvx_atm_conn_handle = (AtmT_Connection_Handle) op_prg_list_access (spvx_conn_handle_lptr, i); 
		if ((spvx_atm_conn_handle->conn_name != OPC_NIL) && (strcmp (spvx_atm_conn_handle->conn_name, atm_pvc_name) == 0))
			break; 
		}
   
	if (i < num_conns)
		{
		FRET (spvx_atm_conn_handle); 
		}
   
	FRET (OPC_NIL);
	}


static AmsT_Ipif_Conn* 
ams_ipif_conn_by_name_find (char* atm_pvc_name, Boolean* is_layer_2_mapping_used, 
	AmsT_Ipif_Bgutil_Pkt_Type	bgutil_pkt_type)
	{	
	AmsT_Ipif_Conn**			conn_pptr; 
	AtmT_Connection_Handle		atm_conn_hndl;
	AmsT_Ipif_Conn*				 conn_ptr; 
	
	
	FIN (ams_ipif_conn_by_name_find (atm_pvc_name));
	
	/* Search in a hash table hashed by VC name to find the connection   */
	/* corresponding to the VC name specified against layer 2 mapping.   */
	/* The hash table keeps a double pointer to a connection against     */
	/* each VC name - the reason for the double pointer is to allow for  */
	/* storage of dummy entry against some VC names. A dummy entry will  */
	/* be a non-NIL pointer, whose contents will be the NIL pointer.     */
	conn_pptr = ams_ipif_vc_name_table_get (atm_pvc_name);
			
	if (conn_pptr == OPC_NIL)
		{
		/* No entry has been found against the atm_pvc_name in the hash. */
		/* There are two ways to proceed from here: 					 */
				
		/* 1. it is possible that a connection with this atm_pvc_name    */
		/*    exists in the list maintained by Call Control. If we find  */
		/*    one in this list, we will create an valid entry and add it */
		/*    in the name-based hash table against atm_pvc_name.         */
		
		/* 2. no connection is found in the Call Control list with this  */
		/*    atm_pvc_name. We will create a dummy entry and add it in   */
		/*    in the name-based hash table against atm_pvc_name.         */   
				
		/* In either case, we need to prepare a new entry for insertion   */
		/* into the name-based hash. 									  */
		conn_pptr = (AmsT_Ipif_Conn**) op_prg_mem_alloc (sizeof (AmsT_Ipif_Conn*)); 
				
		/* Look in the list of connections maintained by Call Control */
		atm_conn_hndl = ams_ipif_conn_find_cc_conn_by_name (atm_pvc_name);

		if (atm_conn_hndl != OPC_NIL)
			{
			/* A connection was found in Call Control. Add a valid  */
			/* entry into the name-based hash for later reference.  */
			conn_ptr = ams_ipif_spvx_conn_create (atm_conn_hndl, 
				atm_conn_hndl->called_party_address, atm_conn_hndl->local_minor_port, 
				atm_conn_hndl->out_char_desc_ptr->name, bgutil_pkt_type);
			
			*conn_pptr = conn_ptr; 
			}
		else
			{ 
			/* No connection was found in Call Control - we will      */
			/* introduce a dummy in the hash table to avoid searching */
			/* again in Call Control for the same connection name.    */
			*conn_pptr = OPC_NIL; 
			conn_ptr = OPC_NIL; 
			}
		
		/* Insert the new entry into the hash, be it dummy or not. */
		ams_ipif_vc_name_table_insert (atm_pvc_name, conn_pptr); 	
		}
	else
		{
		/* Dereference hash entry from double pointer to single */
		/* pointer to a connection before proceeding further.   */
		conn_ptr = *conn_pptr; 
		}
	
	/* If a valid connection has been chosen for data transfer	*/
	/* set a flag indicating that connection was chosen based 	*/
	/* on layer-2 mapping. This connection may be VP and hence	*/
	/* VCs within this VP should be re-used if possible.		*/
	/* This extra step will not be involved when layer-2 map	*/
	/* is not used. In those cases, the VC handle will be		*/
	/* obtained directly.										*/
	if (*conn_pptr != OPC_NIL)
		*is_layer_2_mapping_used = OPC_TRUE;
	
	FRET (conn_ptr); 
	}


static void
ams_ipif_pk_on_conn_send (Packet* pkptr, AmsT_Ipif_Conn* conn_ptr, int ATM_addr, 
	AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, char* pkt_char_name,
	int local_minor_port, IpT_Qos_Matching_Info* pvx_matching_info_ptr, 
	Boolean is_layer_2_mapping_used)
	{
	char*						dest_char= OPC_NIL; 
	AmsT_Ipif_Conn*				svc_conn_ptr = OPC_NIL;
	
	/* This function performs the task of sending */
	/* a packet on a given connection. 			  */
	/* Various other parameters are needed.		  */
	FIN (ams_ipif_pk_on_conn_send(pkptr, conn_ptr)); 

	/* Following are the possibilities:										*/
	/* 1.No connection is found:ams_ipif_pk_fm_ip_handle_no_conn_exists		*/
	/* 2.Connection found is an SVC:ams_ipif_pk_fm_ip_handle_svc_exists		*/
	/* 3.Connection found is an (S)PVC:ams_ipif_pk_fm_ip_handle_pvc_exists	*/
	/* 4.Connection found is a (S)PVP:ams_ipif_pk_fm_ip_handle_pvp_exists	*/
	if (conn_ptr == OPC_NIL)
		{
		/* 1.Create a new connection 	*/
		if (ams_ipif_pk_fm_ip_handle_no_conn_exists (conn_ptr, pkptr,
			ATM_addr, bgutil_pkt_type, pkt_char_name, local_minor_port, 
			pvx_matching_info_ptr) == OPC_COMPCODE_FAILURE)
			{
			ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		/* If link usage report export is enabled, then we must copy the PVC	*/
		/* objid into the tracer packet so that the VC information can be 		*/
		/* reported.															*/
		ams_ipif_bgutil_vc_objid_set (pkptr, conn_ptr->atm_conn_handle->traffic_contract_ptr->vc_objid);

		switch (conn_ptr->atm_conn_handle->conn_type)
			{
			case AtmC_Conn_Type_SVC:
				{
				/* 2. If established, send the packet over the SVC, else 	*/
				/* enqueue it												*/
				if (ams_ipif_pk_fm_ip_handle_svc_exists (conn_ptr, pkptr,
					bgutil_pkt_type, pvx_matching_info_ptr) == OPC_COMPCODE_FAILURE)
					{
					ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
					}
				break;
				}
			
			case AtmC_Conn_Type_SPVC:
			case AtmC_Conn_Type_PVC:
				{
				/* 3. Send the packet over the (S)PVC found.				*/
				if (ams_ipif_pk_fm_ip_handle_pvc_exists (conn_ptr, pkptr) == OPC_COMPCODE_FAILURE)
					{
					ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
					}
				break;
				}
			
			case AtmC_Conn_Type_SPVP:
			case AtmC_Conn_Type_PVP:
				{
				if (is_layer_2_mapping_used)
					{
					/* Get the key which will be used to search the connection hash tables.		*/
					dest_char = (char*) ams_ipif_dest_char_get (ATM_addr, pkt_char_name);
				
					/* Check if there is a usable SVC within the (S)PVP.	*/
					svc_conn_ptr = ams_ipif_vc_in_spvp_find (conn_ptr->atm_conn_handle, dest_char);
					}
			
				if (svc_conn_ptr != OPC_NIL)
					{
					/* Found a SVC within the (S)PVP	*/
					if (ams_ipif_pk_fm_ip_handle_svc_exists (svc_conn_ptr, pkptr,
						bgutil_pkt_type, pvx_matching_info_ptr) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
						}
					}
				else 
					{
					/* 4. Create a VC within the PVP, and enqueue the packet	*/
					if (ams_ipif_pk_fm_ip_handle_pvp_exists (conn_ptr,pkptr,ATM_addr,bgutil_pkt_type, 
						local_minor_port, pvx_matching_info_ptr) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
						}
					}
				break;
				}
			
			default:
				{
				ams_ipif_error ("Unable to process the packet from IP.", OPC_NIL, OPC_NIL);
				break;
				}
			
		 	}
		}
	
	FOUT; 
	}

static void
ams_ipif_pk_from_ip_handle (Packet * pkptr, Ici * iciptr)
	{
	Packet*						pk_copy = OPC_NIL;
	InetT_Address				next_addr;
	InetT_Address*				inet_next_addr_ptr;
	int							ATM_addr, valid_addr_list_size;
	int							j;
	AmsT_Ipif_Conn*				conn_ptr = OPC_NIL;
	Boolean						broadcast_flag = OPC_FALSE;
	IpT_Qos_Matching_Info*		pvx_matching_info_ptr = OPC_NIL;
	char						pkt_char_name [MAX_CONN_SET_KEY_LEN] = "";
	AmsT_Ipif_Bgutil_Pkt_Type	bgutil_pkt_type;
	int 						local_minor_port;
	AmsT_PVX_Endpoint_Info*		endpoint_ptr;
	
	IpT_Interface_Info* 		ip_intf_info_ptr;   
	Boolean						is_layer_2_mapping_used = OPC_FALSE;
	int							conn_src_addr, conn_dest_addr;
	InetT_Addr_Family			addr_family;
	
	/** This function processes the packet that has arrived from IP. Determine	**/
	/** if an appropriate connection exists. If yes, send the packet over that 	**/
	/** connection. Otherwise, initiate a connection and queue the packet for 	**/
	/** transmission once the connection has been established.					**/
	FIN (ams_ipif_pk_from_ip_handle (pkptr, iciptr));
	
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Received datagram from IP.", OPC_NIL);
		}
	
	if (iciptr == OPC_NIL)
		ams_ipif_error ("Required ICI not received.", OPC_NIL, OPC_NIL);
	
	/* From the received IP datagram, obtain the IP QoS information required to */
	/* match a connection.														*/
	pvx_matching_info_ptr = ip_characteristic_match_info_create ();
	ip_characteristic_match_info_init (pkptr, pvx_matching_info_ptr); 
	
	/* Get the name defining these characteristics, from the list of 			*/
	/* characteristics supported on this node (for SVCs), and by the existing	*/
	/* (S)PVX connections.														*/
	ams_ipif_packet_char_name_get (pkt_char_name, pvx_matching_info_ptr);
	
	/* We need to find if this is a background traffic packet, since 		*/
	/* connections carrying this traffic require special treatment, e.g. 	*/
	/* they cannot be deleted for the entire duration of conversation pair	*/
	/* traffic. This may also be a background traffic set-up packet which	*/
	/* should not be allowed to go over a VC connection.					*/
	bgutil_pkt_type = 
		ams_ipif_bgutil_pkt_type_get (pkptr, pvx_matching_info_ptr);
	
	if (bgutil_pkt_type == AMSC_IPIF_BGUTIL_DST_TO_SRC)
		{
		/* This is a background traffic set-up packet. Deliver this packet 	*/
		/* to the destination IPAL without creating or using a virtual 		*/
		/* connection. 														*/
		
		/* Not delivering the packet as in case if there are duplicate		*/
		/* addresses in the network then Nato table lookup will have messed	*/
		/* up ATM address													*/	
		/* ams_ipif_bgutil_dst_to_src_pkt_deliver (pkptr, next_addr, ATM_addr); */
		
		/* It is safe to exit, since there is no possibility of this packet	*/
		/* being sent to other destinations. 								*/
		/* Free the memory, destroy the pointers and the packet.			*/
		ams_ipif_destroy (AMSC_IPIF_DESTROY_PK_FROM_IP, iciptr, 
			pvx_matching_info_ptr, pkptr);
		
		FOUT;
		}
	
	/* Obtain the next IP address. 											*/
	if (op_ici_attr_get_ptr (iciptr, "next_addr", (void**) &inet_next_addr_ptr) == OPC_COMPCODE_FAILURE)
		{
		ams_ipif_error ("Unable to get next IP address from ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Get the next Ip Address												*/
	next_addr = *inet_next_addr_ptr;

	/* Get the address family.												*/
	addr_family = inet_address_family_get (inet_next_addr_ptr);
	
	/* Obtain the local minor port 											*/
	if (op_ici_attr_get_int32 (iciptr, "minor_port", &local_minor_port)	== OPC_COMPCODE_FAILURE)
		{
		ams_ipif_error ("Unable to get minor_port from ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Retrieve the interface data */ 
	ip_intf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, local_minor_port); 
	
	/* Consider the address to be a broadcast address, even if it is a		*/
	/* multicast address, since ATM multicast connections are not 			*/
	/* currently supported.													*/
	/* Check if the destination address is the broadcast address for 		*/
	/* this sub-interface or if destination is a multicast address			*/		
	if ((inet_address_equal (next_addr, InetI_Broadcast_v4_Addr)) || (inet_address_is_multicast (next_addr)) ||
		((ip_rte_intf_ipv4_active (ip_intf_info_ptr) && inet_address_is_broadcast_for_interface (next_addr, ip_intf_info_ptr))))
		{
		/* Set the broadcast flag to true.									*/
		broadcast_flag = OPC_TRUE;
		}
			
	/* Check for existence of Layer 2 Mapping specification on this iface	*/
	if (ip_intf_info_ptr->layer2_mappings.num_atm_pvcs > 0)
		{
		/* There is at least one Layer 2 Mapping specification on this iface*/
		if (broadcast_flag == OPC_TRUE)
			{
			/* If this is a broadcast packet, we need to send a copy of the */
			/* packet on each of the VCs configured in the Layer 2 Mapping. */

			/* Keep a handle to the original IP packet.						*/
			pk_copy = pkptr;

			for (j = 0; j < ip_intf_info_ptr->layer2_mappings.num_atm_pvcs; j++)
				{
				/* Translate VC name into corresponding connection. 		*/
				conn_ptr = ams_ipif_conn_by_name_find (
					ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].vc_name, 
					&is_layer_2_mapping_used, bgutil_pkt_type); 
				
				if (conn_ptr == OPC_NIL)
					{
					/* A connection is not specified against the layer 2 mapping.  */
					/* Our approach is not to set up any other VC to replace the   */
					/* VC that was explicitly named in the layer 2 mapping. Hence  */
					/* the packet needs to be dropped in this case. 			   */
					
					/* Write a log message to warn that the name specified in the    */
					/* layer 2 mapping does not correspond to an existant connection */
					ams_ipif_vc_name_obsolete_log_write (pkptr, next_addr, ip_intf_info_ptr->full_name,
						ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].vc_name); 
					}
				else
					{
					/* Determine the ATM-address for the node at the other end of	*/
					/* this connection and send the broadcast packet.				*/ 
					ams_atm_conn_param_get (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR,
						&conn_dest_addr);		
					ams_atm_conn_param_get (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR,
						&conn_src_addr);		
					
					/* Get the ATM address											*/
					ATM_addr = (conn_dest_addr == sv_atm_address) ? conn_src_addr : conn_dest_addr; 					
					
					/* Unless this is the last VC, create a copy of the packet.		*/
					if (j != ip_intf_info_ptr->layer2_mappings.num_atm_pvcs - 1)
						{
						pkptr = op_pk_copy (pk_copy); 
						}
					else
						{
						/* this is the last VC. use the original packet itself.		*/
						pkptr = pk_copy;
						}

					/* Send packet on connection thus found. */
					ams_ipif_pk_on_conn_send (pkptr, conn_ptr, ATM_addr, bgutil_pkt_type, 
						pkt_char_name, local_minor_port, pvx_matching_info_ptr, is_layer_2_mapping_used);
					}
				}	
			/* Set pk_copy to NIL to ensure that we don't try to destroy it.		*/
			pk_copy = OPC_NIL;
			}
		else
			{
			/* This is a unicast packet. There are 2 possibilities:     */
			/* 1. We find a VC in L2Mapping matching the destination    */
			/* 	  IP address of our packet. Then we send it on this VC. */
			/*															*/
			/* 2. We do not find a VC in L2M matching the destination   */
			/*    IP address of our packet. The packet will be dropped  */
			/*    and a log message will be written out.                */
			for (j = 0; j < ip_intf_info_ptr->layer2_mappings.num_atm_pvcs; j++)
				{
				if (inet_address_equal (ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].ip_dest_addr,
					next_addr))
					{
					break;
					}
				
				/* Check for a wildcard.								*/
				if (inet_address_equal (ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].ip_dest_addr, 
					InetI_Default_v4_Addr))
					{
					break; 
					}
				}
			
			if (j < ip_intf_info_ptr->layer2_mappings.num_atm_pvcs)
				{
				/* Case 1 - found VC corresp. to dest IP address. Use it */
				/* Translate VC name into corresponding connection.*/
				conn_ptr = ams_ipif_conn_by_name_find (
					ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].vc_name, 
					&is_layer_2_mapping_used, bgutil_pkt_type); 

				if (conn_ptr == OPC_NIL)
					{
					/* A connection is not specified against the layer 2 mapping.  */
					/* Our approach is not to set up any other VC to replace the   */
					/* VC that was explicitly named in the layer 2 mapping. Hence  */
					/* the packet needs to be dropped in this case. 			   */
	
					/* Write a log message to warn that the name specified in the    */
					/* layer 2 mapping does not correspond to an existant connection */
					ams_ipif_vc_name_obsolete_log_write (pkptr, next_addr, ip_intf_info_ptr->full_name,
						ip_intf_info_ptr->layer2_mappings.atm_pvc_set [j].vc_name); 
	
					/* Free the memory, and destroy the pointers						*/
					ams_ipif_destroy (AMSC_IPIF_DESTROY_PK_FROM_IP, iciptr, pvx_matching_info_ptr, pkptr);
				
					FOUT;
					}
				
				/* Send packet on connection thus found. */
				ams_ipif_pk_on_conn_send (pkptr, conn_ptr, conn_ptr->dest_addr, bgutil_pkt_type, 
					pkt_char_name, local_minor_port, pvx_matching_info_ptr, is_layer_2_mapping_used);
				}
			else
				{
				/* Case 2 - no VC corresp. to dest IP address.  */
				/* The packet will be dropped and a log message */
				/* will be written out stating that no VC       */
				/* configured in L2Mapping matches the dest. No */
				/* attempt is made to find another VC since the */
				/* user explicitly mandated through L2Mapping   */
				/* that only a particular set of VCs be used.   */
				
				/* Write the log message. 						*/
				ams_ipif_no_layer2_map_found_log_write (pkptr, next_addr, ip_intf_info_ptr->full_name); 

				/* Free the memory, and destroy the pointers						*/
			    ams_ipif_destroy (AMSC_IPIF_DESTROY_PK_FROM_IP, iciptr, pvx_matching_info_ptr, pkptr);
				
				FOUT; 
				}
			}
		}
	else
		{
		/* From the next hop IP address, determine the corresponding ATM address*/
		/* If this is a broadcast address, we will have a list of ATM addresses.*/
		if (ams_ipif_next_ip_addr_translate 
			(next_addr, pkptr, &valid_addr_list_size, &ATM_addr, &broadcast_flag,
				&local_minor_port) == OPC_COMPCODE_FAILURE)
			{	
			/*  Force the next hop to be a broadcast ATM						*/
			ATM_addr = IPC_PHYS_ADDR_BROADCAST;
			valid_addr_list_size = op_prg_list_size (dest_addr_list_ptr [addr_family]);
			local_minor_port = IPC_SUBINTF_PHYS_INTF;
			broadcast_flag = OPC_TRUE;
			}

		/* There is no Layer 2 Mapping specified on this interface. */
		if (broadcast_flag == OPC_TRUE)
			{
			/* If this is a broadcast packet, we need to send a copy */
			/* to each destination ATM address. To that effect, we   */
			/* use existent VC (if any), or we create new ones.      */
			for (j = 0; j < valid_addr_list_size; j++)
				{
				/* Obtain the ATM destination address from the address list */
				endpoint_ptr = (AmsT_PVX_Endpoint_Info*) op_prg_list_access (dest_addr_list_ptr [addr_family], j);
				ATM_addr = endpoint_ptr->atm_addr;
				
				if (j == 0)
					{
					/* Make the initial packet copy which can then */
					/* be further copied to send out packets. 	   */
					pk_copy = pkptr; 
					}
				
				/* Skip to the next address if this one is same as the source 		*/
				/* address															*/
				if (ATM_addr == sv_atm_address)
					{
					/* Make sure that we do not try to send the	packet to this node	*/
					/* itself														*/
					continue;
					}
				
				/* Make a copy of the packet to send to each ATM destination address */
				pkptr = op_pk_copy (pk_copy); 
				
				/* Look outside Layer 2 Mapping for a connection */
				conn_ptr = ams_ipif_conn_find (ATM_addr, local_minor_port, 
					AMSC_IPIF_PKT_FROM_IP, pkt_char_name, bgutil_pkt_type, pvx_matching_info_ptr);
				
				/* Send packet on connection thus found. */
				ams_ipif_pk_on_conn_send (pkptr, conn_ptr, ATM_addr, bgutil_pkt_type, 
					pkt_char_name, local_minor_port, pvx_matching_info_ptr, OPC_FALSE);

				}
			}
		else
			{
			/* This is a unicast packet. We will look for an existent */
			/* VC (if any), or will create a new one to send this pk  */
			/* to its destination. 									  */
			
			/* Look outside Layer 2 Mapping for a connection */
			conn_ptr = ams_ipif_conn_find (ATM_addr, local_minor_port, 
				AMSC_IPIF_PKT_FROM_IP, pkt_char_name, bgutil_pkt_type, pvx_matching_info_ptr);
			
			/* Send packet on connection thus found. */
			ams_ipif_pk_on_conn_send (pkptr, conn_ptr, ATM_addr, bgutil_pkt_type, 
				pkt_char_name, local_minor_port, pvx_matching_info_ptr, OPC_FALSE);
			}
		}
	
	/* Free the memory, and destroy the pointers								*/
	ams_ipif_destroy (AMSC_IPIF_DESTROY_PK_FROM_IP, iciptr, pvx_matching_info_ptr, pk_copy);
	
	FOUT;
	} /* End of ams_ipif_pk_from_ip_handle () */


static void
	ams_ipif_no_conn_opened_log_write (Packet* pkptr, int ATM_addr, 
		IpT_Qos_Matching_Info* pvx_matching_info_ptr, Boolean bgutil_svc)
	{
	char				str0 [128];
	static Boolean		bgutil_pkt_drop_log_written = OPC_FALSE;
	
	/** This function writes a log message based on why the connection could 	**/
	/** not be opened.															**/
	FIN (ams_ipif_no_conn_opened_log_write (pkptr, ATM_addr, pvx_matching_info_ptr, bgutil_svc));
	
	if (bgutil_svc == OPC_TRUE)
		{
		/* The Background traffic characteristics have not been	defined in		*/
		/* the node. This may result in multiple SVCs getting created for 		*/
		/* one Conversation Pair traffic flow.Therefore, drop this tracer 		*/
		/* packet and send an error log message. 								*/
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "Dropping background utilization tracer packet destined to ATM addr (%d)", ATM_addr);
			op_prg_odb_print_minor (str0, "because SVC characteristics are not defined for Background traffic.", OPC_NIL);
			}
		
		/* Send a log message if not already written							*/
		if (bgutil_pkt_drop_log_written != OPC_TRUE)
			{
			ams_ipif_bgutil_over_non_pvc_log_write (pkptr, ATM_addr, pvx_matching_info_ptr);
			bgutil_pkt_drop_log_written = OPC_TRUE;
			}
		}
	else 
		{
		/* SVCs have been disabled. Drop this packet. Write a log message.		*/ 
		if (!no_svc_log_written)
			{
			ams_ipif_svc_disabled_log_write (ATM_addr);
			no_svc_log_written = OPC_TRUE;
			}
		}
	
	/* Drop this packet. 														*/
	op_pk_destroy (pkptr);
	
	FOUT;
	}

static Compcode 
ams_ipif_pk_fm_ip_handle_no_conn_exists (AmsT_Ipif_Conn* conn_ptr, Packet* pkptr,
	int ATM_addr, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, char* pkt_char_name, 
	int local_minor_port, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	Boolean				bgutil_svc = OPC_FALSE;
	
	/** This function creates a new SVC connection for a packet received from 	**/
	/** IP in case no connection exists.										**/
	FIN (ams_ipif_pk_fm_ip_handle_no_conn_exists (<args>));
	
	/* No connection is found, create a new one.								*/
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Connection to destination doesn't exist.", 
			"Initiating a new connection.", OPC_NIL);
		}
	
	if (bgutil_pkt_type == AMSC_IPIF_BGUTIL_TRACER)
		{
		if (LTRACE_ACTIVE)
			{
			char	str0 [128];
			sprintf (str0, "Creating an SVC for background utilization traffic destined for ATM addr (%d)", ATM_addr);
			op_prg_odb_print_minor (str0, OPC_NIL);
			}
		
		/* Set the bgutil_svc flag->this will disable the inactivity connection	*/
		/* termination timer for the connection we are about to create, and  	*/
		/* prevent it from being torn down due to inactivity between the tracer	*/
		/* packets.																*/
		bgutil_svc = OPC_TRUE;
		}
	
	/* A connection will be open only to a valid destination ATM_addr. */
	if (ATM_addr != NATOC_LOWER_LAYER_ADDR_UNDEFINED)
		{
		/* Set up a connection data structure and request a connection from AAL. 	*/
		conn_ptr = ams_ipif_conn_open (ATM_addr, local_minor_port, OPC_TRUE, OPC_NIL, 
			AMSC_IPIF_TIMER_START, OPC_NIL, AtmC_Conn_Type_SVC, pkt_char_name, bgutil_svc);	
		}
	else
		{
		conn_ptr = OPC_NIL; 
		}
	
	if (conn_ptr == OPC_NIL)
		{
		/* The connection could not be opened, either because SVCs are disabled	*/
		/* on this node, or this is a background tracer packet and no traffic 	*/
		/* characteristics for have been defined for such traffic on the node. 	*/
		/* Send out appropriate trace and log messages. 						*/  
		ams_ipif_no_conn_opened_log_write (pkptr, ATM_addr, pvx_matching_info_ptr, bgutil_svc);
		}
	else
		{
		/* It will take some time to open the connection; enqueue packet so 	*/
		/* that it can be sent when the connection is established. 				*/
		ams_ipif_enqueue_dgram (conn_ptr, pkptr);
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	} 	/* End of ams_ipif_pk_fm_ip_handle_no_conn_exists ()					*/

static Compcode 
	ams_ipif_pk_fm_ip_handle_pvc_exists (AmsT_Ipif_Conn* conn_ptr, Packet* pkptr)
	{
	/** This function sends the packet received from IP over the (S)PVC found.	**/ 
	FIN(ams_ipif_pk_fm_ip_handle_pvc_exists (conn_ptr, pkptr));
	
	/* We found a PVC connection. We can assume that it is established, since	*/
	/* PVX connections are setup at the lower ATM layer.						*/
	/* Send the packet out to the ATM stack 									*/
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Sending IP datagram to the AAL over the (S)PVC", OPC_NIL);
		}
		
	ams_atm_conn_data_send (conn_ptr->atm_conn_handle, pkptr);
	
	FRET (OPC_COMPCODE_SUCCESS);
	}	/* End of ams_ipif_pk_fm_ip_handle_pvc_exists ()						*/

static Compcode 
	ams_ipif_pk_fm_ip_handle_pvp_exists (AmsT_Ipif_Conn* conn_ptr, Packet* pkptr,
				int ATM_addr, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, 
				int local_minor_port, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	AmsT_Ipif_Conn*		vc_conn_ptr = OPC_NIL;
	static Boolean		bgutil_vc_in_pvp_pkt_drop_log_written = OPC_FALSE;
	char				str0 [128];
	Boolean				bgutil_svc = OPC_FALSE;

	FIN (ams_ipif_pk_fm_ip_handle_pvp_exists (conn_ptr, pkptr,
				ATM_addr, bgutil_pkt_type, local_minor_port, pvx_matching_info_ptr));
	
	if (LTRACE_PVP_ACTIVE)
		{
		op_prg_odb_print_minor ("Found a PVP connection to destination.",
			"Issuing setup request for a VC in the PVP.",
			"Enqueuing packet until connection is setup.", OPC_NIL);
		}
	
	/* Check if this is a Background utilization tracer	packet					*/
	if (bgutil_pkt_type == AMSC_IPIF_BGUTIL_TRACER)
		{
		/* This is a PVP configured for background traffic. Set	the bgutil_svc 	*/
		/* flag. This flag is used to disable the inactivity connection 		*/
		/* termination timer for the VC carrying background traffic to prevent 	*/
		/* it from being torn down due to inactivity between the tracer 		*/
		/* packets. But first print some debugging information.					*/
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "Creating VC within the PVP configured for background traffic and destined for ATM addr (%d)", ATM_addr);
			op_prg_odb_print_minor (str0, OPC_NIL);
			}
		
		bgutil_svc = OPC_TRUE;
		}
	
	/* VC does not exist in the PVP. Open a new VC connection in the specified	*/
	/* VPI.																		*/
	vc_conn_ptr = ams_ipif_conn_open (ATM_addr, local_minor_port, OPC_TRUE, OPC_NIL, AMSC_IPIF_TIMER_START, 
		conn_ptr->atm_conn_handle, AtmC_Conn_Type_SVC, 
		conn_ptr->atm_conn_handle->out_char_desc_ptr->name, bgutil_svc);
	
	if (vc_conn_ptr != OPC_NIL)
		{
		/* Enqueue the packet until the connection is setup						*/
		ams_ipif_enqueue_dgram (vc_conn_ptr, pkptr);
		}
	else
		{
		if (bgutil_svc == OPC_TRUE)
			{
			/* The Background traffic characteristics have not been	defined in	*/
			/* the node. Drop this tracer packet and send an error log message. */
			if (LTRACE_ACTIVE)
				{
				sprintf (str0, "Dropping background utilization tracer packet destined to ATM addr (%d)", ATM_addr);
				op_prg_odb_print_minor (str0, "because SVC characteristics are not defined for Background traffic.", OPC_NIL);
				}
		
			/* Send a log message if not already written						*/
			if (bgutil_vc_in_pvp_pkt_drop_log_written != OPC_TRUE)
				{
				ams_ipif_bgutil_over_non_pvc_log_write (pkptr, ATM_addr, pvx_matching_info_ptr);
				bgutil_vc_in_pvp_pkt_drop_log_written = OPC_TRUE;
				}
		
			/* Drop this packet. 												*/
			op_pk_destroy (pkptr);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}	/* End of ams_ipif_pk_fm_ip_handle_pvp_exists ()						*/

static Compcode 
ams_ipif_pk_fm_ip_handle_svc_exists (AmsT_Ipif_Conn* conn_ptr, Packet* pkptr,
		AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, IpT_Qos_Matching_Info* PRG_ARG_UNUSED (pvx_matching_info_ptr)) 
	{
	Boolean				bgutil_svc = OPC_FALSE;
	
	/** Send the packet over SVC connection found, if it is established. Else	**/
	/** enqueue it. 															**/
	FIN (ams_ipif_pk_fm_ip_handle_svc_exists (conn_ptr, pkptr, 
				bgutil_pkt_type, pvx_matching_info_ptr));
	
	/* Check if this is a Background utilization tracer	packet, do not reset 	*/
	/* the inactivity connection termination timer								*/
	if (bgutil_pkt_type== AMSC_IPIF_BGUTIL_TRACER)
		{
		/* Make sure the connection termination timer is turned off. 			*/
		/* This is done for cases when the SVC was created by a non-tracer 		*/
		/* packet (say, a routing packet), and the SVC	supports background		*/
		/* traffic also.														*/
		bgutil_svc = OPC_TRUE;
		
		if (op_ev_valid (conn_ptr->term_timer))
			{
			/* Cancel the timer.												*/
			if (op_ev_cancel (conn_ptr->term_timer) == OPC_COMPCODE_FAILURE)
				ams_ipif_warn ("Unable to cancel connection timer.", OPC_NIL, OPC_NIL);
			}
		}
		
	if (conn_ptr->established == AMSC_IPIF_WAIT_REL_CON)
		{
		/* We found a connection.This connection is waiting for a release 		*/
		/* confirmation, so we can't send a packet on this 	connection. 		*/ 
		if (conn_ptr->needs_to_be_reestablished == OPC_TRUE)
			{
			/* This connection will be reopened after receiving	release confirm.*/
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Connection to destination exists, but waiting for Release Confirm.",
					"Flag is set indicating this connection will be re-opened after receiving Release Confirm.",
					"Enqueueing packet.", OPC_NIL);
				}
			}
		else 
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Connection to destination exists, but waiting for Release Confirm.",
					"Setting flag to indicate this connection should be re-opened after receiving Release Confirm.",
					"Enqueueing packet.", OPC_NIL);
				}
			
			/* Set the needs_to_be_reestablished flag to true so that we 		*/
			/* re-open the connection after	receiving the release confirmation.	*/
			conn_ptr->needs_to_be_reestablished = OPC_TRUE;
			}
		
		/* It will take some time until the connectionis re-opened; enqueue the	*/
		/* packet so that it can be sent when the connection is re-established.	*/
		ams_ipif_enqueue_dgram (conn_ptr, pkptr);
		
		FRET (OPC_COMPCODE_SUCCESS);
		}
	
	/* We found a connection and it is not waiting to be released. If the 		*/
	/* connection is not yet established, enqueue the packet.					*/
	/* Send the packet out to the ATM stack 									*/
	if (conn_ptr->established == AMSC_IPIF_WAIT_EST_CON)
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Connection initiated, but not established.", OPC_NIL);
			}
		
		ams_ipif_enqueue_dgram (conn_ptr, pkptr);
		ams_ipif_conn_timer_set (conn_ptr, OPC_FALSE, bgutil_svc);
		}
	else
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Sending IP datagram to the AAL.", OPC_NIL);
			}
		
		ams_atm_conn_data_send (conn_ptr->atm_conn_handle, pkptr);
	
		/* Reset the connection inactivity timer. 								*/
		ams_ipif_conn_timer_set (conn_ptr, OPC_FALSE, bgutil_svc);
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}	/* End of ams_ipif_pk_fm_ip_handle_svc_exists ()						*/
		
static void 
ams_ipif_pk_from_aal_handle (Packet * pkptr, Ici* iciptr)
	{
	int 					local_minor_port;
	AtmT_Connection_Handle	conn_handle;
	IpT_Qos_Matching_Info*	pvx_matching_info_ptr = OPC_NIL;
	Ici*					ip_arp_ind_ici_ptr;
	AmsT_Ipif_Conn*			conn_ptr = OPC_NIL;
	int						dest_addr;
	
	/* This function handles the packet when it is either from AAL (a packet 	*/
	/* that was received on a VC) or a bgutil initialization packet that was 	*/
	/* delivered by the ipif module of a neighboring node. 						*/
	FIN (ams_ipif_pk_from_aal_handle (pkptr, iciptr));
	
	pvx_matching_info_ptr = ip_characteristic_match_info_create ();
	ip_characteristic_match_info_init (pkptr, pvx_matching_info_ptr); 

	/* Check if this is a bgutil destination to source mapping packet.			*/
	if ((pvx_matching_info_ptr->protocol == AMSC_IPIF_BGUTIL_PKT) && 
		(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_FALSE))
		{
		/* This is a bgutil destination to source mapping packet. This packet 	*/
		/* was not received	on a particular connection. So we cannot determine	*/
		/* the subinterface it was received on. Do not associate an ici with it	*/
		ip_arp_ind_ici_ptr = OPC_NIL;
		}
	else
		{
		/* This is packet that was received on an atm connection. Get a pointer	*/
		/* to the connection.													*/
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Received packet from AAL.", 
				"Sending datagram to IP.", OPC_NIL);
			}

		/* Get the connection handle corresponding to the connection on which 	*/
		/* packet was the packet was received									*/
		op_ici_attr_get (iciptr, "atm conn handle", &conn_handle);
		
		ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT, &local_minor_port);
		
		/* Create an ici to send information about the subinterface the 		*/
		/* received on to ip													*/
		ip_arp_ind_ici_ptr = op_ici_create ("ip_arp_ind_v4");
		op_ici_attr_set_int32 (ip_arp_ind_ici_ptr, "minor_port", local_minor_port);

		if (conn_handle->conn_type == AtmC_Conn_Type_SVC)
			{
			/* Get dest_addr to find the connection structure					*/
			if (conn_handle->calling_party_address == sv_atm_address)
				dest_addr = conn_handle->called_party_address;
			else
				dest_addr = conn_handle->calling_party_address;
			
			conn_ptr = ams_ipif_conn_find (dest_addr, local_minor_port, 
			AMSC_IPIF_PKT_FROM_IP, conn_handle->out_char_desc_ptr->name, AMSC_IPIF_NOT_BGUTIL, pvx_matching_info_ptr);
			
			if ((conn_ptr != OPC_NIL) && (conn_ptr->pvc_connection == AmsC_Conn_PVC_False) && 
				(OPC_FALSE == conn_ptr->pvp_connection))
				{
				/* Reset the connection inactivity timer if this is a SVC		*/
				ams_ipif_conn_timer_set (conn_ptr, OPC_FALSE, OPC_FALSE);
				}
			}
		}

	/* The objid of the PVC over which the packet came may be present in the	*/
	/* tracer packet. This is done to generate link utilization reports. If it	*/
	/* is present, then it must be reset since this packet is now going out of	*/
	/* the ATM network and hence must no longer be associated with that PVC.	*/
	ams_ipif_bgutil_vc_objid_set (pkptr, OPC_OBJID_INVALID);
	
	/* Install the ip_arp_ind_v4 ici.											*/
	op_ici_install (ip_arp_ind_ici_ptr);
	
	/* Send the packet to IP.													*/
	op_pk_send (pkptr, IPIFC_IP_OUTPUT_STREAM);

	/* De-install the ici.														*/
	op_ici_install (OPC_NIL);
	
	/* Free the memory, and destroy the pointers								*/
	ams_ipif_destroy (AMSC_IPIF_DESTROY_PK_FROM_AAL, OPC_NIL, pvx_matching_info_ptr, OPC_NIL);
	
	FOUT;
	} 	/* End of ams_ipif_pk_from_aal_handle									*/

static void
ams_ipif_bgutil_vc_objid_set (Packet* pkptr, Objid vc_objid)
	{
	/** Set the VC objid in the bgutil tracer packet (for link reporting purposes).	**/
	/** Needs to be done only if link usage report export is enabled.				**/
	FIN (ams_ipif_bgutil_vc_objid_set ());

	if ((oms_bgutil_link_report_sim_attr_get () != OMSC_BGUTIL_LINK_REPORT_DISABLED) &&
		(op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
		{
		OmsT_Bgutil_Tracer_Packet_Info*  	pk_info_ptr;
		Packet*								bgutil_pkptr;
		
		/* Access the encapsulated bgutil packet.				*/
		op_pk_encap_pk_access (pkptr, "bgutil_tracer", &bgutil_pkptr);

		/* Obtain the trc_pkt_info_ptr from the tracer packet.	*/
		op_pk_nfd_access (bgutil_pkptr, "trac_pkt_info_ptr", &pk_info_ptr);

		pk_info_ptr->vc_objid = vc_objid;
		}

	FOUT;
	}
	
static AmsT_Ipif_Conn*
ams_ipif_conn_find (int dest_addr, int local_minor_port, AmsT_Ipif_Conn_Find_Flags action_flag, 
	char* search_conn_char_name, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, 
	IpT_Qos_Matching_Info*	pvx_matching_info_ptr)
	{
	char*							dest_char = OPC_NIL;
	AmsT_Ipif_Conn*					conn_ptr = OPC_NIL;
	AmsT_Ipif_Conn*					tmp_conn_ptr = OPC_NIL;
	
	/** Find a connection from existing connection lists. First, search for		**/
	/** a PVX connection in the PVX connection set maintained by IPAL. Then 	**/
	/** search the SVCs connection set.	These are hash tables and the search	**/
	/** is performed using the concatenation of dest address and outgoing 		**/
	/** characteristic name as the key. An assumption made here is that a 		**/
	/** connection that matches the destination address and the traffic 		**/
	/** characteristics will match the AAL Type and	QoS Class also. Remove 		**/
	/** the connection from the connection set if the 'action_flag' flag is		**/
	/** set to AMSC_IPIF_CONN_REMOVE.											**/
	FIN (ams_ipif_conn_find (dest_addr, local_minor_port, action_flag, search_conn_char_name, bgutil_pkt_type, pvx_matching_info_ptr));

	if (!strcmp(search_conn_char_name, ""))
		{
		/* We don't have a valid characteristics name for searching	an 			*/
		/* appropriate connection. Lets look for a connection with "Default"	*/
		/* characteristics.														*/
		strcpy (search_conn_char_name, "Default");
		}
	
	/* Get the key which will be used to search the connection hash tables.		*/
	dest_char = (char*) ams_ipif_dest_char_get (dest_addr, search_conn_char_name);
	
	/* Search the (S)PVX connection set maintained by IPAL.						*/
	conn_ptr = ams_ipif_conn_find_pvx_htable (dest_char, action_flag, local_minor_port);
	
	if (conn_ptr != OPC_NIL)
		{
		/* Found a (S)PVC or a VC within a PVP. Note if a PVP is found, but		*/
		/* no VC found within the PVP, the PVP is cached to give preference		*/
		/* to an existing SVC. If no SVC exists, we will return this cached		*/
		/* PVP.																	*/
		if (OPC_TRUE == conn_ptr->pvp_connection)
			{
			/* Cache the PVP connection. Priority will begiven to an 			*/
			/* existing SVC, over creating a new VC within this PVP.			*/
			tmp_conn_ptr = conn_ptr;
			}
		else
			{
			FRET (conn_ptr);
			}
		}
		
	/* Search the list of PVX connections maintained by Call control. We 		*/
	/* need to do this only if no (S)PVP connection was found & cached	on		*/
	/* searching IPAL's PVX	connection set.										*/
	if (OPC_NIL == tmp_conn_ptr)
		{
		conn_ptr = ams_ipif_conn_find_cc_conn_list (search_conn_char_name, action_flag, dest_addr, 
			pvx_matching_info_ptr, bgutil_pkt_type, local_minor_port);
		
		if (conn_ptr != OPC_NIL)
			{
			/* Found a PVX connection and stored it in IPAL's list.				*/	
			if (OPC_TRUE == conn_ptr->pvp_connection)
				{
				/* Cache the PVP connection. Priority will be given to an		*/
				/* existing SVC, over creating a new VC within this PVP.		*/
				tmp_conn_ptr = conn_ptr;
				}
			else
				{
				FRET (conn_ptr);
				}
			}
		}
	
	/* There is no need to search the SVC connection set if searching for a 	*/
	/* connection for background traffic for which no SVC characteristics are 	*/
	/* defined on the node.														*/	
	if ((bgutil_pkt_type == AMSC_IPIF_BGUTIL_TRACER) && (OPC_FALSE == ams_ipif_bgutil_check (search_conn_char_name)))
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Searching for a connection for background traffic.", 
				"Skipping the search through the SVCs connection set since no SVC characteristics",
				"have been defined for such traffic on this node.", OPC_NIL);
			}
		
		FRET (OPC_NIL);
		}
	
	/* No PVX connection was found to the destination in the IPAL connection	*/
	/* set or call control's connection list. Or a PVP may have been found 		*/
	/* with no exisitng VC connection. Check if there is an SVC in the 			*/
	/* connection set.															*/
	conn_ptr = ams_ipif_conn_find_svc_htable (dest_char, action_flag, 
		search_conn_char_name, bgutil_pkt_type, local_minor_port);
	
	if (conn_ptr != OPC_NIL)
		{
		/* Found an SVC															*/
		FRET (conn_ptr);
		}
	
	/* No SVC was found. If there is a PVP cached, return it.					*/
	if (tmp_conn_ptr != OPC_NIL)
		{
		FRET (tmp_conn_ptr);
		}
	
	/* No connection was found 													*/
	FRET (OPC_NIL);
	} 	/* End of ams_ipif_conn_find ()											*/

static AmsT_Ipif_Conn*
ams_ipif_conn_find_pvx_htable (char* dest_char, AmsT_Ipif_Conn_Find_Flags action_flag, int local_minor_port)
	{
	int 				conn_type;
	AmsT_Ipif_Conn*		conn_ptr = OPC_NIL;
	AmsT_Ipif_Conn*		vc_conn_ptr = OPC_NIL;
	
	/** This function searches for a connection in the PVX hash table 			**/
	/** maintained by IPAL.														**/
	FIN (ams_ipif_conn_find_pvx_htable (<args>));
	
	conn_ptr = ams_ipif_pvx_table_entry_get (dest_char, local_minor_port);
		
	if (conn_ptr != OPC_NIL)
		{
		/* Found a matching PVX connection in the connection set. 				*/
		ams_atm_conn_param_get (conn_ptr->atm_conn_handle, 
			AMSC_CONN_PARAM_CONN_TYPE, &conn_type);
		
		if ((conn_type == AtmC_Conn_Type_SPVP) || (conn_type == AtmC_Conn_Type_PVP))
			{
			/* Connection found to the destination is a PVP connection. 		*/
			/* Check if a VC exists to that destination within the PVP.			*/
			vc_conn_ptr = ams_ipif_vc_in_spvp_find (conn_ptr->atm_conn_handle, dest_char);
			
			if (vc_conn_ptr != OPC_NIL)
				{
				/* VC exists within the SPVP. Return the VC connection			*/
				FRET (vc_conn_ptr);
				}
			else
				{
				if (action_flag == AMSC_IPIF_CONN_REMOVE)
					{
					/* Remove the connection from the pvx list 					*/
					ams_ipif_conn_in_conn_htables_remove (AMSC_IPIF_CONN_TYPE_PVX, dest_char, conn_ptr->conn_ref, local_minor_port);
					}
				}
			}
		else
			{
			/* We found a (S)PVC connection 									*/
			if (action_flag == AMSC_IPIF_CONN_REMOVE)
				{
				/* Remove the connection from the pvx list 						*/
				ams_ipif_conn_in_conn_htables_remove (AMSC_IPIF_CONN_TYPE_PVX, dest_char, conn_ptr->conn_ref, local_minor_port);
				}
			
			FRET (conn_ptr);
			}
		}
	
	/* No PVX connection was found.												*/
	FRET (OPC_NIL);	
	} /* End ams_ipif_conn_find_pvx_htable										*/

static AmsT_Ipif_Conn*
ams_ipif_conn_find_cc_conn_list (char* pvx_char_name, AmsT_Ipif_Conn_Find_Flags action_flag,
	int dest_addr, IpT_Qos_Matching_Info* pvx_matching_info_ptr,
	AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, int local_minor_port)
	{
	int						i, num_conns;
	int						conn_src_addr, conn_dest_addr;
	int						conn_local_minor_port;
	Boolean					status = OPC_FALSE;
	Boolean					default_conn_exists = OPC_FALSE;
	AtmT_Connection_Handle	tmp_atm_conn_handle;
	AtmT_Connection_Handle	spvx_atm_conn_handle;
	AmsT_Ipif_Conn*			conn_ptr = OPC_NIL;
	
	/** This function searches for a matching connection in the connections		**/
	/** list maintained by call control.										**/ 
	FIN (ams_ipif_conn_find_cc_conn_list (pvx_char_name, action_flag, 
		dest_addr, pvx_matching_info_ptr, bgutil_pkt_type, local_minor_port));
	
	if (dest_addr != sv_atm_address) 
		{
		/* Search for PVX connections in the list maintained by call 			*/
		/* control. If there is an SPVX, create a connection structure for 		*/
		/* SPVX, configure its parameters and return it to the calling 			*/
		/* function. Scan the list of SPVXs to find a connection that 			*/
		/* matches incoming request. 											*/
		num_conns = op_prg_list_size (spvx_conn_handle_lptr);
		
		for (i = 0; i < num_conns; i++)
			{
			/* Obtain reference to a connection handle in the spvx 				*/
			/* connections list 												*/
			spvx_atm_conn_handle = (AtmT_Connection_Handle) op_prg_list_access (spvx_conn_handle_lptr, i);
			
			/* Obtain connection parameters 									*/
			ams_atm_conn_param_get (spvx_atm_conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR,
				&conn_dest_addr);		
			ams_atm_conn_param_get (spvx_atm_conn_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR,
				&conn_src_addr);					
			ams_atm_conn_param_get (spvx_atm_conn_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT,
				&conn_local_minor_port);
					
			/* Check if all criteria are met for a selected SPVX				*/
			if ((SPVX_ORIG_NODE || SPVX_DEST_NODE) && (local_minor_port == conn_local_minor_port))
				{
				/* If this is the connection source, get outgoing characteristic*/
				/*  name, else (if this is the connection destination) get the	*/
				/* incoming characteristic	name. Get the IP QoS characteristics*/
				/* defined for the connection from the global database.			*/
				if (SPVX_ORIG_NODE)
					{
					if (spvx_atm_conn_handle->out_char_desc_ptr != OPC_NIL)
						{
						if (!strcmp (spvx_atm_conn_handle->out_char_desc_ptr->name, "Default"))
							{
							/* If a connection exists with default characteristics,	*/
							/* it will allow all traffic destined for this 			*/
							/* destination, provided it conforms with the traffic 	*/
							/* contract. But check all the connections to ensure 	*/
							/* no other connection exists, with a more exact match,	*/
							/* for this type of traffic. If it does, use that 		*/
							/* connection; otherwise use the default connection.	*/
							default_conn_exists = OPC_TRUE;
							tmp_atm_conn_handle = spvx_atm_conn_handle;
							}
						else
							{
							if (action_flag == AMSC_IPIF_PKT_FROM_IP)
								{
								/* Make sure the characteristics matching is being	*/
								/* done only when searching for a connection for a 	*/
								/* packet coming from IP, and not when the primitive*/
								/* is AAL Establish. 								*/
								status = ip_characteristic_match (spvx_atm_conn_handle->out_char_desc_ptr, pvx_matching_info_ptr);
								}
						
							if (status)
								{
								strcpy (pvx_char_name, spvx_atm_conn_handle->out_char_desc_ptr->name);
								}
							}
						}
					}
				else 
					{
					/* This is the destination node, match the characteristics 	*/
					/* of the packet with those of the PVX connection.			*/ 
					if (spvx_atm_conn_handle->in_char_desc_ptr != OPC_NIL)
						{
						if (!strcmp (spvx_atm_conn_handle->in_char_desc_ptr->name, "Default"))
							{
							/* Similarly, at the destination node, if a			*/
							/* default connection exists, check all the			*/
							/* other connections first.							*/
							default_conn_exists = OPC_TRUE;
							tmp_atm_conn_handle = spvx_atm_conn_handle;
							}
						else
							{
							if (action_flag == AMSC_IPIF_PKT_FROM_IP)
								status = ip_characteristic_match (spvx_atm_conn_handle->in_char_desc_ptr, pvx_matching_info_ptr);
							
							if (status)
								{
								strcpy (pvx_char_name, spvx_atm_conn_handle->in_char_desc_ptr->name);
								}
							}
						}
					}

				if (status)
					{
					/* Create the connection data structure in IPIF				*/
					conn_ptr = ams_ipif_spvx_conn_create (spvx_atm_conn_handle, dest_addr, local_minor_port, pvx_char_name, bgutil_pkt_type);
					
					if (conn_ptr == OPC_NIL)
						ams_ipif_error ("Could not build the connection data structure.", OPC_NIL, OPC_NIL);
					
					FRET (conn_ptr);
					}
				} /* End of scanning SPVXs										*/
			} /* End of scanning all connections in call control				*/
		
		if (default_conn_exists)
			{
			/* There was a default connection found, use it. 					*/
			conn_ptr = ams_ipif_spvx_conn_create (tmp_atm_conn_handle, dest_addr, local_minor_port, "Default", bgutil_pkt_type);
			
			if (conn_ptr == OPC_NIL)
				ams_ipif_error ("Could not build the connection data structure.", OPC_NIL, OPC_NIL);
			
			FRET (conn_ptr);
			}
		}

	/* No PVX connection found in Call control's list.							*/
	FRET (OPC_NIL);
	} /* End ams_ipif_conn_find_cc_conn_list									*/
	
static AmsT_Ipif_Conn*
ams_ipif_conn_find_svc_htable (char* dest_char, AmsT_Ipif_Conn_Find_Flags action_flag,
	char* conn_char_name, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type, int local_minor_port)
	{
	AmsT_Ipif_Conn*		conn_ptr = OPC_NIL;
	
	/** This function searches for a matching connection in the SVC 			**/
	/** connections maintained in IPAL's connection table.						**/
	FIN (ams_ipif_conn_find_svc_htable (dest_char, action_flag, conn_char_name, bgutil_pkt_type, local_minor_port));
	
	conn_ptr = ams_ipif_svc_table_entry_get (dest_char, local_minor_port);
		
	if (conn_ptr != OPC_NIL)
		{
		/* Found a matching SVC to the destination in the connection set. 		*/
		if (LTRACE_ACTIVE)
			op_prg_odb_print_major ("ams_ipif_conn_find ()",
				"Found an SVC to the destination", OPC_NIL);
		
		if (action_flag == AMSC_IPIF_CONN_REMOVE)
			{
			/* Remove the connection from the PVX list.							*/
			ams_ipif_conn_in_conn_htables_remove 
				(AtmC_Conn_Type_SVC, dest_char, conn_ptr->conn_ref, local_minor_port);
			}
		/* If an SVC with "Default" characteristics is found for a bgutil 		*/
		/* tracer packet, return NIL. Background traffic is not allowed over	*/
		/* "Default" SVCs.														*/
		if ((action_flag ==AMSC_IPIF_PKT_FROM_IP) && (bgutil_pkt_type == AMSC_IPIF_BGUTIL_TRACER) && 
			strcmp(conn_char_name, "Default") == 0)
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major ("ams_ipif_conn_find ()",
					"Found SVC with Default characteristics. But background traffic is",
					"not allowed over Default SVCs. Returning NIL.", OPC_NIL);
				}
			
			strcpy (conn_char_name, AMSC_IPIF_CHAR_NAME_INVALID);
				
			FRET (OPC_NIL);
			}
		
		FRET (conn_ptr);
		}
	
	/* No SVC found.															*/
	FRET (OPC_NIL);
	} /* End ams_ipif_conn_find_svc_htable										*/

static AmsT_Ipif_Conn*
ams_ipif_conn_open (int dest_addr, int local_minor_port, Boolean send_request, AmsT_Ipif_Conn* connection_ptr,
	Boolean timer_set, AtmT_Connection_Handle pvp_connection_handle, int connection_type, const char* char_name, Boolean bgutil_svc)
	{
	AmsT_Ipif_Conn*					conn_ptr = OPC_NIL;
	AmsT_ATM_Con_Ref*				connection_ref_ptr = OPC_NIL;
	void*							dummy = OPC_NIL;
	char*							dest_char = OPC_NIL;
	char							conn_ref_str[MAX_CONN_REF_LEN];
	AmsT_Ipif_Conn*					tmp_conn_ptr = OPC_NIL;
	AmsT_Traf_Parm_Config*			traf_parm_config_handle = OPC_NIL;
	
	/** This procedure sets up a connection data structure and requests a 		**/
	/** connection from the aal, if specified. If send_request is true, the 	**/
	/** traffic contract for the connection is obtained from the ATM SVC 		**/
	/** characteristics configured on the node.									**/
	FIN (ams_ipif_conn_open (dest_addr, local_minor_port, send_request, connection_ptr, ...));

	/* Create a new connection pointer only if an old one is not to be re-used.	*/
	if (connection_ptr == OPC_NIL)
		{
		/* Add the connection to the connection set. Five types of connections 	*/
		/* are maintained in this set (SVCs, SPVPs, SPVCs, PVCs, PVPs). While 	*/
		/* scanning this list, the first connection that meets requirement will	*/
		/* be used.																*/
		/* Get the key which will be used to insert the connection into the 	*/
		/* connections hash table. This	is a string = destination address 		*/
		/* concatenated	with the characteristic name. 							*/
		dest_char = (char*) ams_ipif_dest_char_get (dest_addr, char_name);
		
		/* Get the connections data structure for this destination address.		*/
		/* Based on the connection type, insert this connection into the 		*/
		/* SVC/PVX connections hash table in the connection set.				*/ 
		if ((connection_type == AtmC_Conn_Type_PVC)	|| 
			(connection_type == AtmC_Conn_Type_SPVC)||
			(connection_type == AtmC_Conn_Type_PVP)	||
			(connection_type == AtmC_Conn_Type_SPVP))
			{
			/* Allocate memory for a new connection structure 					*/
			conn_ptr = ams_ipif_conn_mem_alloc ();
		
			/* Its a PVC or a PVP. Insert into the pvx table					*/
			ams_ipif_pvx_table_entry_insert (dest_char, conn_ptr, local_minor_port);
			}
		else 
			{
			/* Its a request for an SVC. But does this node support SVCs? 		*/
			/* If yes, does it support the requested traffic characteristics?	*/
			/* Note that this check is not done if this is the destination node	*/
			/* accepting an incoming connection request.						*/
			if (send_request)
				{
				/* If no traffic contract has been defined (No SVC 				*/
				/* Characteristics)	on this node, SVCs are disabled. Do not 	*/
				/* create the SVC. 												*/
				if (svc_disabled)
					{
					/* Unable to create SVCs since SVCs have been disabled on 	*/
					/* this	node.Write a log message.							*/ 
					if (!no_svc_log_written)
						{
						ams_ipif_svc_disabled_log_write (dest_addr);
						no_svc_log_written = OPC_TRUE;
						}
			
					FRET (OPC_NIL);
					}
			
				/* If this connection is to carry background traffic, does it 	*/
				/* support this type of traffic.								*/
				if (bgutil_svc) 
					{
					if (OPC_FALSE == ams_ipif_bgutil_check (char_name))
						{
						if (LTRACE_ACTIVE)
						op_prg_odb_print_minor ("Cannot create an SVC with Default characteristics for Background traffic.", OPC_NIL);
					
						FRET (OPC_NIL);
						}
					
					traf_parm_config_handle = (AmsT_Traf_Parm_Config*) 
						prg_string_hash_table_item_get (svc_traf_contract_htable, char_name);
					if (OPC_NIL == traf_parm_config_handle)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("No VC Traffic Contract defined on the node in SVC Characteristics",
								"mapped to PVP's characteristics. Trying to create default SVC.", 
								"But cannot create an SVC with Default characteristics for Background traffic.", OPC_NIL);
							}
					
						FRET (OPC_NIL);
						}
					}
				}
			
			/* Allocate memory for a new connection structure 					*/
			conn_ptr = ams_ipif_conn_mem_alloc ();
			
			/* Make sure there is no connection	in the connection tables with 	*/
			/* this key.If there is one, get it and insert into the old			*/
			/* connections list.												*/
			tmp_conn_ptr = ams_ipif_svc_table_entry_get (dest_char, local_minor_port);
			if (tmp_conn_ptr != OPC_NIL)
				{
				op_prg_list_insert (old_connections_lptr, tmp_conn_ptr, OPC_LISTPOS_TAIL);
				}
		
			/* Insert into the svc table 										*/
			ams_ipif_svc_table_entry_insert (dest_char, conn_ptr, local_minor_port);
			}
				
		/* Allocate memory for the connections reference structure for this		*/
		/* connection 															*/
		connection_ref_ptr = (AmsT_ATM_Con_Ref*) ams_mem_alloc (sizeof (AmsT_ATM_Con_Ref));
		connection_ref_ptr->connection_ref = conn_ptr->conn_ref;
		connection_ref_ptr->dest_address = dest_addr;
		connection_ref_ptr->local_minor_port = local_minor_port;
		connection_ref_ptr->connection_type = connection_type;
		
		connection_ref_ptr->char_name = (char*) op_prg_mem_alloc ((strlen (char_name) + 1) * sizeof (char));
		strcpy (connection_ref_ptr->char_name, char_name);

		/* Convert conn_ref to a string to be used as a key	in the hash table.	*/
		sprintf (conn_ref_str, "%d", connection_ref_ptr->connection_ref);
		prg_string_hash_table_item_insert (connection_ref_htable, conn_ref_str, connection_ref_ptr, &dummy);
		
		/* Free the memory used by the old entry in the Hash table, if any.		*/
		if (dummy != OPC_NIL)
			{
			op_prg_mem_free (((AmsT_ATM_Con_Ref *)dummy)->char_name);
			op_prg_mem_free (dummy);
			}
		}
	
	else
		{
		/* Re-use an older connection structure 								*/
		conn_ptr = connection_ptr;
		}

	/* Set a termination timer in order to delete the connection after a period	*/
	/* of inactivity. If the connection was opened with a specific address then	*/
	/* this is the source of the connection, so start the timer.				*/
	if ((dest_addr != AMSC_IPIF_NO_PHYS_ADDR) && timer_set)
		ams_ipif_conn_timer_set (conn_ptr, OPC_TRUE, bgutil_svc);

	/* Initialize some of the connection structure parameters that are 			*/
	/* independent of the connection type.										*/
	conn_ptr->needs_to_be_reestablished = OPC_FALSE;
	conn_ptr->dest_addr = dest_addr;
	conn_ptr->local_minor_port = local_minor_port;
	
	/* Request a connection, only if flagged.									*/
	if (send_request)
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Sending AAL ESTABLISH Request signal to the AAL.", OPC_NIL);
			}
	
		/* Begin the procedure to actually open an ATM virtual channel. 		*/
		ams_ipif_connection_request (conn_ptr, pvp_connection_handle, char_name);
		}
	
	FRET (conn_ptr);
	}	/* End of ams_ipif_conn_open ()											*/

static void
ams_ipif_connection_request (AmsT_Ipif_Conn* conn_ptr, AtmT_Connection_Handle pvp_connection_handle,
	const char* conn_char_name)
	{
	int								i;
	int								remote_minor_port;
	int								qos_class;
	AmsT_Traf_Characteristic_Desc* 	traf_in_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc* 	traf_out_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc* 	tmp_traf_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Parm_Config*			traf_parm_config_handle = OPC_NIL;
	AmsT_QoS_Parms *				qos_parms_ptr = OPC_NIL;
	AmsT_Traf_Contract*				traf_contract_ptr = OPC_NIL;
	AmsT_PVX_Endpoint_Info*			endpoint_ptr;
	Boolean							use_pvp = OPC_FALSE;
	static Boolean					no_vc_in_pvp_log_written = OPC_FALSE;
	int								addr_family;
	
	/** Request a connection from the AAL.										**/
	FIN (ams_ipif_connection_request (conn_ptr, pvp_connection_handle, conn_char_name));

	/* Once the request is sent, the connection will be waiting for an 			*/
	/* establish confirm signal from the AAL.									*/
	conn_ptr->established = AMSC_IPIF_WAIT_EST_CON;

	if (pvp_connection_handle != OPC_NIL)
		{
		/* We need to create a VC within the PVP. Set the traffic 				*/
		/* characteristics to be the same as those of the PVP.					*/
		traf_out_char_desc_ptr = ams_traffic_characteristics_copy (pvp_connection_handle->out_char_desc_ptr);
		traf_in_char_desc_ptr = ams_traffic_characteristics_copy (pvp_connection_handle->in_char_desc_ptr);
		
		/* The traffic contract for VCs within the PVP must be defined on 		*/
		/* the node in SVC characteristics; the characteristics should be		*/
		/* the same as those of the PVP. If not defined, create an SVC with		*/
		/* Default traffic contract.											*/
		traf_parm_config_handle = (AmsT_Traf_Parm_Config*) 
			prg_string_hash_table_item_get (svc_traf_contract_htable, conn_char_name);
		
		if (traf_parm_config_handle != OPC_NIL)
			{
			use_pvp = OPC_TRUE;
			
			/* A trace message	*/
			if ((LTRACE_ACTIVE) || (LTRACE_PVP_ACTIVE))
				{
				op_prg_odb_print_minor ("Creating VC within the PVP, using traffic contract defined on the node",
					"mapped to PVP's characteristics.", OPC_NIL);
				}
			
			traf_contract_ptr = ams_traffic_contract_copy (traf_parm_config_handle->traf_con_ptr);
			qos_parms_ptr = ams_ipif_qos_parms_copy(traf_parm_config_handle->qos_parms_ptr);
			qos_class = traf_parm_config_handle->ipif_qos_class;
			
			/* Free the characteristics names, if any, since they will be		*/
			/* overwritten below.												*/
			if (traf_contract_ptr->in_char_name != OPC_NIL)
				op_prg_mem_free (traf_contract_ptr->in_char_name);
			if (traf_contract_ptr->out_char_name != OPC_NIL)
				op_prg_mem_free (traf_contract_ptr->out_char_name);
			}
		else
			{
			/* The characteristics used by the PVP have not been defined 		*/
			/* for SVCs on the node. Ignore the PVP_connection_handle, and 		*/
			/* create an SVC with default characteristics 						*/
			use_pvp = OPC_FALSE;
			
			/* A trace message													*/
			if ((LTRACE_ACTIVE) || (LTRACE_PVP_ACTIVE))
				{
				op_prg_odb_print_minor ("No VC Traffic Contract defined on the node in SVC Characteristics",
					"mapped to PVP's characteristics. Creating default SVC.", OPC_NIL);
				}
			
			/* Write a Warning log message										*/
			if (no_vc_in_pvp_log_written == OPC_FALSE)
				{
				ams_ipif_no_vc_in_pvp_log_write (conn_ptr->dest_addr);
				no_vc_in_pvp_log_written = OPC_TRUE;
				}
			
			/* Set default SVC Traffic characteristics							*/
			ams_ipif_svc_default_traf_chars_set (&traf_contract_ptr, &qos_parms_ptr, 
				&traf_out_char_desc_ptr, &traf_in_char_desc_ptr, &qos_class);
			}
		}
	else
		{
		/* Obtain the characteristics & traffic contract for this SVC as 		*/
		/* defined on the node.													*/
		traf_parm_config_handle = (AmsT_Traf_Parm_Config*) 
			prg_string_hash_table_item_get (svc_traf_contract_htable, conn_char_name);
			
		if (traf_parm_config_handle != OPC_NIL)
			{
			/* We need to get the characteristics defined by conn_char_name,	*/
			/* since these are later set in the atm_connection_handle			*/
			tmp_traf_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
				oms_data_def_entry_access ("Traffic Characteristics Definition", conn_char_name);
			
			if (OPC_NIL == tmp_traf_char_desc_ptr)
				{
				/* The default traffic characteristics are not defined in		*/
				/* Configuration object, or there is no configu object in 		*/
				/* the network. Use the hard-coded default values.				*/ 							
				traf_out_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
				traf_in_char_desc_ptr = ams_traffic_characteristics_copy (traf_out_char_desc_ptr);
				}
			else
				{
				/* Make a copy of the traffic characteristics to pass down		*/
				traf_out_char_desc_ptr = ams_traffic_characteristics_copy (tmp_traf_char_desc_ptr);
				traf_in_char_desc_ptr = ams_traffic_characteristics_copy (traf_out_char_desc_ptr);
				}
			
			/* Make a copy of the traffic contract & qos parameters to pass		*/
			/* down.															*/
			traf_contract_ptr = ams_traffic_contract_copy (traf_parm_config_handle->traf_con_ptr);
			qos_parms_ptr = ams_ipif_qos_parms_copy(traf_parm_config_handle->qos_parms_ptr);
			qos_class = traf_parm_config_handle->ipif_qos_class;
			
			/* Free the characteristics names, if any, since they will be		*/
			/* overwritten below.												*/
			if (traf_contract_ptr->in_char_name != OPC_NIL)
				op_prg_mem_free (traf_contract_ptr->in_char_name);
			if (traf_contract_ptr->out_char_name != OPC_NIL)
				op_prg_mem_free (traf_contract_ptr->out_char_name);
			}
		else
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Unable to find a Traffic Contract matching the Traffic Characteristics. Using default SVC.", OPC_NIL);
				}
				
			ams_ipif_svc_default_traf_chars_set (&traf_contract_ptr, &qos_parms_ptr, 
				&traf_out_char_desc_ptr, &traf_in_char_desc_ptr, &qos_class);
			}
		}
	
	/* Create & set attributes on the IP interface ICI							*/
	conn_ptr->ipif_handle_iciptr = op_ici_create ("ams_ipif_handle");
	
	if ((conn_ptr->ipif_handle_iciptr == OPC_NIL) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "connection reference", conn_ptr->conn_ref) == OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "dest addr", conn_ptr->dest_addr)           == OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "local minor port", conn_ptr->local_minor_port)	== OPC_COMPCODE_FAILURE))
		{
		ams_ipif_error ("Unable to create or initialize IP interface handle ICI.",
			OPC_NIL, OPC_NIL);
		}
	
	/* Create a connection handle for this connection 							*/
	conn_ptr->atm_conn_handle = ams_atm_conn_handle_create (neighbor_data_ptr);

	/* Register this process to be a traffic source on this connection			*/
	ams_atm_conn_client_register (conn_ptr->atm_conn_handle, neighbor_data_ptr);
	
	/* Check if this connection uses a SPVP 									*/
	if ((pvp_connection_handle != OPC_NIL) && (use_pvp == OPC_TRUE))
		{
		if (pvp_connection_handle->vpi_value >= AMSC_ATM_DEFAULT_VPI)
			{
			/* Set the VPI value in the VC connection handle					*/
			ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE, pvp_connection_handle->vpi_value);
			}
		}

	/* Store the atm_ip ICI in the connection handle 							*/
	ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE,
							conn_ptr->ipif_handle_iciptr);

	/* Allocate memory for the characteristic names in the traffic contract		*/
	traf_contract_ptr->in_char_name = (char*) op_prg_mem_alloc ((strlen (traf_in_char_desc_ptr->name) + 1) * sizeof (char));
	traf_contract_ptr->out_char_name = (char*) op_prg_mem_alloc ((strlen (traf_out_char_desc_ptr->name) + 1) * sizeof (char));
		
	/* Set the traffic characteristic names in the traffic contract 			*/
	strcpy (traf_contract_ptr->in_char_name, traf_in_char_desc_ptr->name);
	strcpy (traf_contract_ptr->out_char_name, traf_out_char_desc_ptr->name);

	/* Set the connection type & traffic characteristics in the connection		*/
	/* handle 																	*/
	if ((conn_ptr->pvc_connection == AmsC_Conn_PVC_False) && (conn_ptr->pvp_connection == OPC_FALSE))
		{
		ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SVC);
		ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR, traf_out_char_desc_ptr);
		ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_IN_CHAR_DESC_PTR, traf_in_char_desc_ptr);
		}
	else if ((conn_ptr->pvc_connection == AmsC_Conn_PVC_False) && (conn_ptr->pvp_connection == OPC_TRUE))
		ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SPVP);
	else
		ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SPVC);

	/* Figure out the remote minor port for the connection.					*/
	/* We need to loop through the list of destinations reachable 			*/
	/* through the physical	interface and find out the minor port			*/
	/* corresponding to the entry with the specified destination 			*/
	/* address.	Loop through the list of destinations and look for the		*/
	/* one with the matching address.										*/

	/* Initialize the remote_minor port to an invalid value.				*/
	remote_minor_port = IPC_SUBINTF_INDEX_INVALID;

	/* Consider both IPv4 and IPv6 lists.									*/
	for (addr_family = InetC_Addr_Family_v4; addr_family <= InetC_Addr_Family_v6; addr_family++)
		{
		if (dest_addr_list_ptr [addr_family] != OPC_NIL)
			{
			for (i = 0; i < op_prg_list_size (dest_addr_list_ptr [addr_family]); i++)
				{
				endpoint_ptr = (AmsT_PVX_Endpoint_Info*) op_prg_list_access (dest_addr_list_ptr [addr_family], i);
				
				/* Check whether the address matches						*/
				if (conn_ptr->dest_addr == endpoint_ptr->atm_addr)
					{
					/* We have found the correct entry.						*/
					remote_minor_port = endpoint_ptr->minor_port;
					break;
					}
				}
			/* If we broke out of the inner loop because we found a match	*/
			/* break out of the outer loop also.							*/
			if (IPC_SUBINTF_INDEX_INVALID != remote_minor_port)
				{
				break;
				}
			}
		}

	/* If we could not determine the remote minor port, terminate the		*/
	/* simulation.															*/
	if (IPC_SUBINTF_INDEX_INVALID == remote_minor_port)
		{
		/* We looped through the entire list but did not find a match.		*/
		ams_ipif_error ("The Specified destination is not reachable",
			"through the physical interface.", "");
		}
	
	/* Create connections. Issue the ESTAB request.								*/
	ams_atm_conn_on_subinterface_create (conn_ptr->atm_conn_handle, conn_ptr->dest_addr, 
		AMSC_AAL_SAP_ANY, remote_minor_port, sv_atm_address, 
		conn_ptr->local_minor_port, VC_AAL_TYPE, qos_class, OPC_NIL, 
		traf_contract_ptr, qos_parms_ptr, AMSC_AAL_SSCOP_DISABLED);
		
	FOUT;
	} /* End of ams_ipif_connection_request ()									*/

static void
	ams_ipif_incoming_conn_setup_req_process (Ici* iciptr, AtmT_Connection_Handle atm_connection_handle)
	{
	AmsT_Traf_Contract*		tmp_traf_con_ptr = OPC_NIL;
	int						dest_address = OPC_INT_UNDEF;
	int						conn_type;
	int						local_minor_port;
	int						remote_minor_port;
	AmsT_Ipif_Conn*			existing_conn_ptr = OPC_NIL;
	AmsT_Ipif_Conn*			conn_ptr = OPC_NIL;
	List*					temp_list_ptr = OPC_NIL;
	Boolean					bgutil_svc = OPC_FALSE;

	/** This function processes an incoming request for SVC connection set-up 	**/
	/** from a remote node. 													**/
	FIN (ams_ipif_incoming_conn_setup_req_process ());

	/* Create a new connection and install the reference number in the ICI.		*/
	/* We must NOT destroy the interface ICI.									*/
	/* Get the traffic contract. Determine conn class. 							*/
	if (op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
		{
		ams_ipif_error ("Unable to get ATM connection handle from ICI.", OPC_NIL, OPC_NIL);
		}

	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, &tmp_traf_con_ptr);

	/* Obtain the calling party address from the ICI							*/
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &dest_address);

	/* Get the connection type of this connection								*/
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, &conn_type);

	/* Get the local and remote minor ports										*/
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT, &local_minor_port);
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_REMOTE_MINOR_PORT, &remote_minor_port);

	/* Search for an existing connection to the remote ATM node. 				*/
	existing_conn_ptr = ams_ipif_conn_find (dest_address, local_minor_port, 
		AMSC_IPIF_CONN_DO_NOT_REMOVE, tmp_traf_con_ptr->in_char_name, AMSC_IPIF_NO_PACKET, OPC_NIL);

	/* If this is a new SVC being created for background traffic, set the 		*/
	/* bgutil_svc flag 															*/
	if ((existing_conn_ptr == OPC_NIL) && (conn_type == AtmC_Conn_Type_SVC))
		{
		if (OPC_TRUE == ams_ipif_bgutil_check (tmp_traf_con_ptr->in_char_name))
			bgutil_svc = OPC_TRUE;
		else
			bgutil_svc = OPC_FALSE;
		}
	
	/* Even if there exists a call to the same destination we have to accept	*/
	/* the new call and immediately release it if required. So create a new 	*/
	/* connection.																*/
	conn_ptr = ams_ipif_conn_open (dest_address, local_minor_port, OPC_FALSE, OPC_NIL, 
		AMSC_IPIF_TIMER_START, OPC_NIL,conn_type, tmp_traf_con_ptr->in_char_name, bgutil_svc);

	if (conn_ptr == OPC_NIL)
		{
		/* Either SVCs have been disabled on this node or the request is for a	*/
		/* background traffic SVC but no traffic characteristics have been 		*/
		/* defined on this node to support it. Cannot accept the incoming call.	*/
		/* Send out a log message, and a trace message.							*/
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Unable to accept the incoming call, because SVCs are disabled on this node, OR",
				"this is a request for a connection supporting background traffic and no traffic contract has",
				"been defined on this node for such traffic.", OPC_NIL);
			}
		
		FOUT;
		}

	/* Store the ATM Connection handle in the conn info							*/
	conn_ptr->atm_conn_handle = atm_connection_handle;

	/* Register this process as the client(data source) for this atm connection.*/
	ams_atm_conn_client_register (conn_ptr->atm_conn_handle, neighbor_data_ptr);

	/* Record the connection details in the newly created conn_ptr.				*/
	conn_ptr->established = AMSC_IPIF_CONNECTED;
	conn_ptr->dest_addr = dest_address;
	conn_ptr->local_minor_port = local_minor_port;
	conn_ptr->to_be_released = OPC_FALSE;

	/* Set the PVC flag in connection pointer from the traffic contract. 		*/
	conn_ptr->pvc_connection = tmp_traf_con_ptr->pvc_connection;

	/* Set the PVP flag in connection pointer from the traffic contract.		*/
	conn_ptr->pvp_connection = tmp_traf_con_ptr->pvp_connection;

	/* Create an IPIF ICI and install the conn reference & IP interface handle.	*/
	conn_ptr->ipif_handle_iciptr = op_ici_create ("ams_ipif_handle");

	/* Create the IPIF handle.													*/
	if ((conn_ptr->ipif_handle_iciptr == OPC_NIL) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "connection reference", conn_ptr->conn_ref)
			== OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "dest addr", dest_address) 
		== OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (conn_ptr->ipif_handle_iciptr, "local minor port", local_minor_port) 
			== OPC_COMPCODE_FAILURE))
		{
		ams_ipif_error ("Unable to create or initialize IP interface ICI.", OPC_NIL, OPC_NIL);
		}

	/* Install the ipif_ici in the ATM connection handle						*/
	ams_atm_conn_param_set (conn_ptr->atm_conn_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, conn_ptr->ipif_handle_iciptr);

	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_major (pid_string, "Received SETUP Indication.",
			"Connection established:", OPC_NIL, OPC_NIL);
		}

	if (existing_conn_ptr != OPC_NIL)
		{
		/* There already exists a connection to the destination. Find out the 	*/
		/* connection that needs to be held and the connection that needs to be	*/
		/* released.				 											*/
		if 	(existing_conn_ptr->established == AMSC_IPIF_WAIT_EST_CON) 
			{
			/* The connection is waiting for a connect confirm check the 		*/
			/* precedence and release the connection that should not exist.		*/	
			/* Connection intiated by the node with the lower ATM address gets	*/
			/* higher precedence.				 								*/
			if (existing_conn_ptr->dest_addr < sv_atm_address)
				{
				/* The new connection gets precendence. Release the Old 		*/
				/* connection.					 								*/
				existing_conn_ptr->to_be_released = OPC_TRUE;

				/* Move the packets from the existing connection that is to be	*/
				/* released to the new connection. 								*/
				temp_list_ptr = (List*) conn_ptr->packet_queue;
				conn_ptr->packet_queue = (List*) existing_conn_ptr->packet_queue;
				existing_conn_ptr->packet_queue = temp_list_ptr;
				
				/* Release the packets through the connection that is existing.	*/
				ams_ipif_conn_packets_send (conn_ptr);
				}
			else
				{
				/* Release the current call. The current call may not have any 	*/
				/* queued packets and it comes after the valid existing conn-	*/
				/* ection in the call list. No further processing is required 	*/
				conn_ptr->to_be_released = OPC_TRUE;
			
				/* Use the existing connection. 								*/
				ams_ipif_existing_conn_use (existing_conn_ptr, conn_ptr, 
					tmp_traf_con_ptr, dest_address, local_minor_port);
				}
			}
		else
			{
			if (existing_conn_ptr->atm_conn_handle->conn_type == AtmC_Conn_Type_SVC)
				{
				/* The existing connection could be a PVP. If it is an SVC, 	*/
				/* release the new connection without evaluating the precendence*/
				/* The current connection may not have any queued packets and 	*/
				/* it comes	after the valid existing connection in the call 	*/
				/* list. No further	processing is required. 					*/
				conn_ptr->to_be_released = OPC_TRUE;
				
				/* Use the existing connection. 								*/
				ams_ipif_existing_conn_use (existing_conn_ptr, conn_ptr, 
					tmp_traf_con_ptr, dest_address, local_minor_port);
				}	
			}
		}
	
	FOUT;
	}	/* End of ams_ipif_incoming_connection_setup_req_process ()				*/
  
static void
ams_ipif_conn_timer_set (AmsT_Ipif_Conn* conn_ptr, Boolean force, Boolean bgutil_svc)
	{

	/** Set the connection timer.												**/
	FIN (ams_ipif_conn_timer_set (conn_ptr, force, bgutil_svc));

	/* If a timer is already scheduled, cancel the event. 						*/
	if (op_ev_valid (conn_ptr->term_timer) == OPC_TRUE)
		{
		/* Cancel the timer. 													*/
		if (op_ev_cancel (conn_ptr->term_timer) == OPC_COMPCODE_FAILURE)
			ams_ipif_warn ("Unable to cancel connection timer.", OPC_NIL, OPC_NIL);

		/* Override the flag to start a new timer. 								*/
		force = OPC_TRUE;
		}

	if (force)
		{
		/* Do not set the connection termination timer if this	connection is 	*/
		/* to carry Backgound traffic. 											*/
		if (bgutil_svc == OPC_FALSE)
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Setting connection timer.", OPC_NIL);
				}
			
			conn_ptr->term_timer = op_intrpt_schedule_self (op_sim_time () + inactive_release_time,
				conn_ptr->conn_ref);
			
			if (op_ev_valid (conn_ptr->term_timer) == OPC_FALSE)
				ams_ipif_warn ("Unable to schedule connection timer.", OPC_NIL, OPC_NIL);
			}
		}

	FOUT;
	}	/* End of ams_ipif_conn_timer_set ()									*/

static void 
	ams_ipif_char_name_list_insert (char* char_name)
	{
	int 	index, char_name_list_size;
	char*	tmp_conn_char_name = OPC_NIL;
	char*	new_char_name = OPC_NIL;
	
	/** This function inserts a new characteristic name into the list, that is	**/
	/** used to assign a characteristic name to an incoming packet, based on 	**/
	/** its	characteristics.													**/
	FIN (ams_ipif_char_name_list_insert (char_name));
	
	/* Make sure there isn't a duplicate entry defined for a characteristic 	*/
	/* name in the node attributes.												*/
	char_name_list_size = op_prg_list_size (atm_conn_char_name_lptr);
	
	for (index=0; index < char_name_list_size; index++)
		{
		tmp_conn_char_name = (char*) op_prg_list_access (atm_conn_char_name_lptr, index);
		
		if (!strcmp (tmp_conn_char_name, char_name))
			{
			/* This characteristic already exists in the list. Exit	without 	*/
			/* any further processing.											*/
			FOUT;
			}
		}
	
	/* Allocate memory to the char_name to be inserted in the list.				*/
	new_char_name = (char *) op_prg_mem_alloc ((strlen (char_name) + 1) * sizeof (char));
	
	/* Make a copy & insert it into the characteristic names' list				*/
	strcpy (new_char_name, char_name);
	
	op_prg_list_insert (atm_conn_char_name_lptr, new_char_name, OPC_LISTPOS_TAIL);
	
	FOUT;
	} /* End of ams_ipif_char_name_list_insert ()								*/

static void
ams_ipif_conn_in_conn_htables_remove 
	(int conn_type, char* dest_char, int conn_ref, int local_minor_port)
	{
	char							str_ref[MAX_CONN_REF_LEN];
	AmsT_ATM_Con_Ref*				connection_ref_ptr = OPC_NIL;
	
	/** This function removes a connection from the specified connection hash	**/
	/** table (PVX or SVC), and the conn_ref hash table.						**/
	FIN (ams_ipif_conn_in_conn_htables_remove (int conn_type,dest_char,conn_ref,local_minor_port));
	
	if (conn_type == AtmC_Conn_Type_SVC)
		{
		/* Remove the connection from SVC hash table by replacing it with NIL.	*/
		ams_ipif_svc_table_entry_insert (dest_char, OPC_NIL, local_minor_port);
		}
	else
		{
		/* Remove the connection from PVX hash table by replacing it with NIL.	*/
		ams_ipif_pvx_table_entry_insert (dest_char, OPC_NIL, local_minor_port);
		}
	
	/* Convert the connection ref into a string. 								*/
	sprintf (str_ref, "%d", conn_ref);
	
	/* Remove the connection reference from the conn_ref list and free the		*/
	/* memory used by it.														*/
	connection_ref_ptr = (AmsT_ATM_Con_Ref *) prg_string_hash_table_item_remove (connection_ref_htable, str_ref);
	op_prg_mem_free (connection_ref_ptr->char_name);
	op_prg_mem_free (connection_ref_ptr);
	
	FOUT;
	}
	
static AmsT_Ipif_Bgutil_Pkt_Type 
ams_ipif_bgutil_pkt_type_get (Packet* pkptr, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	AmsT_Ipif_Bgutil_Pkt_Type	bgutil_pkt_type;
	
	/** This function determines if a packet is a background traffic tracer or	**/
	/** set-up packet, or an explicit traffic packet. If its a background 		**/
	/** traffic set-up packet, it is delivered to its destination - without 	**/
	/** using any VC connection.												**/
	FIN (ams_ipif_bgutil_pkt_type_get (pkptr, pvx_matching_info_ptr));
	
	/* When background traffic is configured, packets are sent from the 		*/
	/* destination to the source of background traffic at sim_time = Background	*/
	/* Traffic start delay.	This packet has the protocol set to basetraf (-2), 	*/
	/* but the encap flag OMSC_BGUTIL_ENCAP_FLAG_INDEX is not set. 				*/
	/* op_pk_encap_flag_is_set() checks to see if this packet or an encapsulated*/
	/* packet has a tag indicating that it contains a background utilization 	*/
	/* tracer packet.Since its not desirable that this packet create or use a	*/
	/* VC, we will deliver it to the IPAL module of the	conversation pair 		*/
	/* traffic source. Use a flag to distinguish this packet from actual		*/
	/* conversation pair traffic configured.									*/
	if (pvx_matching_info_ptr->protocol == AMSC_IPIF_BGUTIL_PKT)
		{
		if (op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE)
			{
			/* This is a bgutil tracer packet.									*/
			bgutil_pkt_type = AMSC_IPIF_BGUTIL_TRACER;
			}
		/* Security packets are also of the same protocol type as bgutil, but	*/
		/* they use a different encap flag. These packets must be treated as	*/
		/* ordinary (non-bgutil) packets.										*/
		else if (op_pk_encap_flag_is_set (pkptr, OMSC_SECURITY_ENCAP_FLAG_INDEX) == OPC_TRUE)
			{
			/* Treat this is an ordinary non-bgutil packet.	*/
			bgutil_pkt_type = AMSC_IPIF_NOT_BGUTIL;
			}
		else
			{
			/* This is a destination to source mapping packet.					*/
			bgutil_pkt_type = AMSC_IPIF_BGUTIL_DST_TO_SRC;
			}
		}
	else
		/* This is not a bgutil tracer packet.									*/			
		bgutil_pkt_type = AMSC_IPIF_NOT_BGUTIL;
	
	FRET (bgutil_pkt_type);
	} /* End ams_ipif_bgutil_pkt_type_get ()									*/

static Compcode 
ams_ipif_next_ip_addr_translate (InetT_Address next_addr, Packet* pkptr,
	int* valid_addr_list_size, int* ATM_addr, Boolean * broadcast_flag,
	int* local_minor_port)
	{
	Compcode	status;
#ifndef OPD_NO_DEBUG
	char		str0 [128];
	char		str1 [128];
#endif
	IpT_Interface_Info*	sub_intf_info_ptr;
	
	/** This function determines the destination ATM address(es) corresponding	**/
	/** to the next hop IP address of the packet.								**/ 
	FIN (ams_ipif_next_ip_addr_translate (next_addr, pkptr, valid_addr_list_size, 
		ATM_addr, local_minor_port));

	/* If the IP  address is a broadcast address, the packet will be sent  */
	/* to all possible ATM destinations in the ATM mesh. 				   */
	*broadcast_flag = OPC_FALSE;

	/* Get a handle to the subinterface on which the packet is being sent	*/
	/* out.																	*/
	sub_intf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, *local_minor_port);

	/* Consider the address to be a broadcast address, even if it is a	*/
	/* multicast address, since ATM multicast connections are not 		*/
	/* currently supported.												*/
	/* Check if the destination address is the broadcast address for 	*/
	/* this sub-interface or if destination is a multicast address		*/		
	if ((inet_address_equal (next_addr, InetI_Broadcast_v4_Addr)) || (inet_address_is_multicast (next_addr)) ||
		((ip_rte_intf_ipv4_active (sub_intf_info_ptr) && inet_address_is_broadcast_for_interface (next_addr, sub_intf_info_ptr))))
		{
		/* Set the broadcast flag to true.								*/
		*broadcast_flag = OPC_TRUE;

		/* Set the ATM address to broadcast.							*/
		*ATM_addr = IPC_PHYS_ADDR_BROADCAST;

		/* Broadcasts/multicast on sub-interfaces without layer-2 mapping*/
		/* is not supported. Setting valid_addr_list_size variable to 0 */
		/* or -1 will inhibit broadcasting by the calling function.		*/
		if (*local_minor_port != IPC_SUBINTF_PHYS_INTF)
			{
			*valid_addr_list_size = -1;
			status = OPC_COMPCODE_SUCCESS;
			}
		else
			{
			/* Obtain a list of possible ATM destination addresses		*/
			/* that are connected to this interface. If the list is		*/
			/* empty, destroy the packet.								*/
			*valid_addr_list_size = op_prg_list_size (dest_addr_list_ptr [inet_address_family_get (&(next_addr))]);

			 if (0 == *valid_addr_list_size)
				 {
				 status = OPC_COMPCODE_FAILURE;
				 }
			else
				{
				status = OPC_COMPCODE_SUCCESS;			
				}
			}
		}
		
	else 
		{
		/* Destination address is a UNICAST address */
		
		/* Determine the corresponding ATM address.							*/
		status = ams_arp_rtab_phys_addr_get (next_addr, ATM_addr);

		/* In the case of unicast addresses, a packet should only be	*/
		/* sent to the specified destination. 							*/
		*valid_addr_list_size = 1;
		
#ifndef OPD_NO_DEBUG
		if (LTRACE_ACTIVE)
			{
			char		next_addr_str [INETC_ADDR_STR_LEN];
			inet_address_print (next_addr_str, next_addr);
			sprintf (str0, "Attempting to send packet to IP Address %s", next_addr_str);
			sprintf (str1, "Mapped IP Address to ATM Address %d", *ATM_addr);
			op_prg_odb_print_major (str0, str1, OPC_NIL);
			}				
#endif
		}
	
	/* If the address translation failed, issue an error message.				*/
	if (status == OPC_COMPCODE_FAILURE)
		{
		char		next_addr_str [INETC_ADDR_STR_LEN];
		inet_address_print (next_addr_str, next_addr);
		
#ifndef OPD_NO_DEBUG
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "IPAL: discarding unmappable packet (" SIMC_PK_ID_FMT ")", op_pk_id (pkptr));
			sprintf (str1, "IP Address: (%s)", next_addr_str);
			op_prg_odb_print_major (str0, str1, OPC_NIL);
			}
#endif
			
		/* Write a message to the notification log indicating the problem		*/
		if (!log_written)
			{
			ams_atm_discard_unmapped_pkt_log_write (next_addr_str);
			log_written = OPC_TRUE;
			}
		}
	
	FRET (status);
	} /* End of ams_ipif_next_ip_addr_translate ()								*/

static void 
ams_ipif_destroy (AmsT_Ipif_Destroy_Flags destroy_routine, Ici* iciptr,
	IpT_Qos_Matching_Info* pvx_matching_info_ptr, Packet* pkptr)
	{
	/** This function contains routines for destroying pointers, and freeing-up	**/
	/** memory. New routines (cases) may be added (to this switch statement) by	**/
	/** defining a new enumerated constant in AmsT_Ipif_Destroy_Flags.			**/
	FIN(ams_ipif_destroy (destroy_routine,iciptr, pvx_matching_info_ptr, pkptr));
	
	switch (destroy_routine)
		{
		case AMSC_IPIF_DESTROY_PK_FROM_IP:
			{
			/* Destroy the accompanying ICI if necessary.						*/
			ip_rte_arp_req_ici_destroy (iciptr);
	
			/* Destroy the pvx matching info pointer.							*/
			ip_characteristic_match_info_destroy (pvx_matching_info_ptr);

			/* Destroy the packet copy if it is not NIL.						*/
			if (pkptr != OPC_NIL)
				{
				op_pk_destroy (pkptr);
				}
				
			break;
			}
		
		case AMSC_IPIF_DESTROY_PK_FROM_AAL:
			{
			/* Destroy the pvx matching info pointer.							*/
			ip_characteristic_match_info_destroy (pvx_matching_info_ptr);
			}
			
		default:
			{
			break;
			}
		}
	
	FOUT;
	} /* End of ams_ipif_destroy ()												*/
	
static Boolean 
ams_ipif_bgutil_check (const char* characteristic_name)
	{
	int								index = 0;
	int								protocol_count = 0;
	AmsT_Traf_Characteristic_Desc* 	char_desc_ptr = OPC_NIL;
	
	/** This function checks if characteristics defined by the specified 		**/
	/** characteristic_name support background traffic. 						**/
	FIN (ams_ipif_bgutil_check (characteristic_name));
	
	/* Read the characteristic description from the global database 			*/
	char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
		oms_data_def_entry_access ("Traffic Characteristics Definition", characteristic_name);

	if (char_desc_ptr!= OPC_NIL)
		{
		protocol_count  = char_desc_ptr->supported_protocol_count;
	
		for (index = 0; index < protocol_count; index++)
			{
			if (char_desc_ptr->supported_protocol_array [index] == AMSC_IPIF_BGUTIL_PKT)
				{
				/* Supports background traffic.									*/
				FRET (OPC_TRUE);
				}
			}
		}
	
	/* Does not support background traffic.										*/
	FRET (OPC_FALSE);
	} 	/* End of ams_ipif_bgutil_check ()										*/

static void ams_ipif_default_traf_contract_create ()
	{
	void*					dummy = OPC_NIL;
	AmsT_Traf_Parms*		traf_parms_ptr = OPC_NIL;
	AmsT_Traf_Contract*		default_traf_contract_ptr = OPC_NIL;
	AmsT_QoS_Parms*			default_qos_parms_ptr = OPC_NIL;
	AmsT_Traf_Parm_Config*	traf_parm_config_handle = OPC_NIL;
	
	/** This function creates the default traffic contract and qos parameters.	**/
	FIN (ams_ipif_default_traf_contract_create ());
	
	/* Allocate memory for the default traffic contract & qos pointers. 		*/
	default_traf_contract_ptr = (AmsT_Traf_Contract*) ams_mem_alloc (sizeof (AmsT_Traf_Contract));
	default_qos_parms_ptr = (AmsT_QoS_Parms *) ams_mem_alloc (sizeof (AmsT_QoS_Parms));
	
	/* Allocate memory for the traf_parms_ptr									*/
	traf_parms_ptr = (AmsT_Traf_Parms *) ams_mem_alloc (sizeof (AmsT_Traf_Parms));
	
	/* Assign default values to traffic parameters. Assign default PCR values.	*/
	traf_parms_ptr->in_pcr = AMSC_IPIF_DEFAULT_PCR;
	traf_parms_ptr->in_pcr0 = traf_parms_ptr->in_pcr;
	traf_parms_ptr->out_pcr = traf_parms_ptr->in_pcr;
	traf_parms_ptr->out_pcr0 = traf_parms_ptr->out_pcr;
	traf_parms_ptr->cdvt = AMSC_IPIF_DEFAULT_CDVT;
	
	/* Assign the default MCR values 											*/
	traf_parms_ptr->in_mcr = AMSC_IPIF_DEFAULT_MCR;
	traf_parms_ptr->out_mcr = traf_parms_ptr->in_mcr;						 
	
	/* Assign the values to the input structure. Params not marked by "0" are 	*/
	/* CLP = 0 + 1																*/
	traf_parms_ptr->in_scr = AMSC_IPIF_DEFAULT_SCR;
	traf_parms_ptr->in_scr0 = traf_parms_ptr->in_scr;
	traf_parms_ptr->out_scr = traf_parms_ptr->in_scr;
	traf_parms_ptr->out_scr0 = traf_parms_ptr->out_scr;
	
	/* Assign the default MBS values to the input structure. Params not marked	*/
	/* by "0" are CLP=0+1   													*/
	traf_parms_ptr->in_mbs = AMSC_IPIF_DEFAULT_MBS;
	traf_parms_ptr->in_mbs0 = traf_parms_ptr->in_mbs;
	traf_parms_ptr->out_mbs = traf_parms_ptr->in_mbs;
	traf_parms_ptr->out_mbs0 = traf_parms_ptr->out_mbs;
	
	/* Assign default values to qos parameters 									*/
	default_qos_parms_ptr->in_ppCDV = AMSC_IPIF_DEFAULT_CDV;
	default_qos_parms_ptr->out_ppCDV = default_qos_parms_ptr->in_ppCDV;

	default_qos_parms_ptr->in_maxCTD = AMSC_IPIF_DEFAULT_CTD;
	default_qos_parms_ptr->out_maxCTD = default_qos_parms_ptr->in_maxCTD;
	
	default_qos_parms_ptr->in_CLR = AMSC_IPIF_DEFAULT_CLR;
	default_qos_parms_ptr->out_CLR = default_qos_parms_ptr->in_CLR;

	/* Create a traffic contract from the above parameters						*/
	default_traf_contract_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
	
	/* We don't need traf_parms_ptr any more. Destroy it.						*/
	ams_mem_free (traf_parms_ptr);
		
	/* These connections will be used with SVCs, not PVCs. 						*/
	ams_tm_traffic_contract_pvc_connection_set (default_traf_contract_ptr, AmsC_Conn_PVC_False);

	/* These connections will be used with SVCs, not PVPs. 						*/
	default_traf_contract_ptr->pvp_connection = OPC_FALSE;

	/* Allocate memory for the characteristic names in the traffic contract   	*/
	default_traf_contract_ptr->in_char_name = (char *) op_prg_mem_alloc ((strlen ("Default") + 1) * sizeof (char));
	default_traf_contract_ptr->out_char_name = (char *) op_prg_mem_alloc ((strlen ("Default") + 1) * sizeof (char));

	/* Store Characteristic names in the traffic contract						*/
	strcpy (default_traf_contract_ptr->in_char_name, "Default");
	strcpy (default_traf_contract_ptr->out_char_name, "Default");
	
	/* Create the handle for traffic parameters configuration 					*/
	traf_parm_config_handle = (AmsT_Traf_Parm_Config*) ams_mem_alloc (sizeof (AmsT_Traf_Parm_Config));
		
	/* Set the traffic parameters in the handle									*/
	traf_parm_config_handle->traf_con_ptr = default_traf_contract_ptr;
	traf_parm_config_handle->qos_parms_ptr = default_qos_parms_ptr;
	traf_parm_config_handle->ipif_qos_class = AMSC_QOS_CLASS_UBR;
	
	/* Insert the traffic parameters handle into the traffic contracts hash 	*/
	/* table. This table is looked-up, and the mapped traffic contract obtained	*/
	/* when a new connection is created. 										*/  
	prg_string_hash_table_item_insert (svc_traf_contract_htable, "Default", traf_parm_config_handle, &dummy);
	
	FOUT;
	}	

static void 
ams_ipif_existing_conn_use (AmsT_Ipif_Conn* old_conn_ptr, AmsT_Ipif_Conn* new_conn_ptr, 
	AmsT_Traf_Contract* traf_contract_ptr, int dest_address, int local_minor_port)
	{
	AmsT_Ipif_Conn*					tmp_conn_ptr = OPC_NIL;
	AmsT_ATM_Con_Ref*				connection_ref_ptr = OPC_NIL;
	void*							dummy = OPC_NIL;
	int								i;
	char							str_ref[MAX_CONN_REF_LEN];
	int								num_entries;
	char* 							dest_char; 
	
	/** This function removes the new connection from the connections hash 		**/
	/** table and restores the old connection 									**/	
	FIN (ams_ipif_existing_conn_use (old_conn_ptr, new_conn_ptr, 
		traf_contract_ptr, dest_address, local_minor_port));
	
	/* If new_conn_ptr is an SVC, remove it from the svc_conn_set_htable, insert*/
	/* it into the old connections list & if the existing connection is an SVC,	*/
	/* remove it from the old_connections list and re-insert it into the SVC 	*/
	/* hash table. Also the connection_ref_htable will have to be updated 		*/
	if (new_conn_ptr->atm_conn_handle->conn_type == AtmC_Conn_Type_SVC)
		{
		ams_ipif_conn_find_ref (new_conn_ptr->conn_ref, OPC_TRUE);
		op_prg_list_insert (old_connections_lptr, new_conn_ptr, OPC_LISTPOS_HEAD);
		}
			
	/* Get the key, dest_char, to search the connection	set hash tables.		*/
	dest_char = (char*) ams_ipif_dest_char_get (dest_address, traf_contract_ptr->in_char_name);
		
	if (old_conn_ptr->atm_conn_handle->conn_type == AtmC_Conn_Type_SVC)
		{
		/* If the SVC is connected to the physical interface. Insert it into the*/
		/* svc hash table. Otherwise store it in the array of subinterface SVCs.*/
		ams_ipif_svc_table_entry_insert (dest_char, old_conn_ptr, local_minor_port);

		/* Allocate memory for the connections reference structure for this 	*/
		/* connection 															*/
		connection_ref_ptr = (AmsT_ATM_Con_Ref*) ams_mem_alloc (sizeof (AmsT_ATM_Con_Ref));
		connection_ref_ptr->connection_ref = old_conn_ptr->conn_ref;
		connection_ref_ptr->dest_address = dest_address;
		connection_ref_ptr->local_minor_port = local_minor_port;
		connection_ref_ptr->connection_type = old_conn_ptr->atm_conn_handle->conn_type;
		
		connection_ref_ptr->char_name = (char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->in_char_name) + 1) * sizeof (char));
		strcpy (connection_ref_ptr->char_name, traf_contract_ptr->in_char_name);

		sprintf (str_ref, "%d", connection_ref_ptr->connection_ref);
		prg_string_hash_table_item_insert (connection_ref_htable, str_ref, connection_ref_ptr, &dummy);
		
		/* Free the memory used by the old entry in the Hash table.				*/
		if (dummy != OPC_NIL)
			{
			op_prg_mem_free (((AmsT_ATM_Con_Ref *)dummy)->char_name);
			op_prg_mem_free (dummy);
			}
		
		/* Remove it from the old connections list 								*/
		num_entries = op_prg_list_size (old_connections_lptr);
		for (i=0; i<num_entries; i++)
			{
			tmp_conn_ptr = (AmsT_Ipif_Conn*) op_prg_list_access (old_connections_lptr, i);
			if (tmp_conn_ptr->conn_ref == old_conn_ptr->conn_ref)
				{
				op_prg_list_remove (old_connections_lptr, i);
				break;
				}
			}
		}
	FOUT;
	} 	/* End of ams_ipif_existing_conn_use ()									*/

static AmsT_Ipif_Conn*
ams_ipif_conn_mem_alloc (void)
	{
	AmsT_Ipif_Conn* 			conn_ptr = OPC_NIL;
	
	/** Function used to allocate memory to connection structure.This structure	**/
	/** is maintained in the connection_set list by this IPIF process. 			**/
	FIN (ams_ipif_conn_mem_alloc (void));
	
	/* Allocate a new connection structure.										*/
	conn_ptr = (AmsT_Ipif_Conn*) ams_mem_alloc (sizeof (AmsT_Ipif_Conn));

	/* Assign a unique reference number to this connection.						*/
	conn_ptr->conn_ref = ams_ipif_connection_ref_count++;
	conn_ptr->to_be_released = OPC_FALSE;

	/* Allocate a list to queue packets that arrive before the connection is	*/
	/* established.																*/
	conn_ptr->packet_queue = op_prg_list_create ();
	
	if (conn_ptr->packet_queue == OPC_NIL)
		ams_ipif_error ("Unable to create list to queue packets before connection is established.",
						OPC_NIL, OPC_NIL);

	/* By default, connections are not PVCs. 									*/
	conn_ptr->pvc_connection = AmsC_Conn_PVC_False;
		
	/* By default, connections are not PVP's 									*/
	conn_ptr->pvp_connection = OPC_FALSE;
	
	FRET (conn_ptr);
	}

static AmsT_QoS_Parms* 
ams_ipif_qos_parms_copy (AmsT_QoS_Parms* qos_parms_ptr)
	{
	AmsT_QoS_Parms*		qos_parms_copy_ptr;
	
	/** This function makes a copy of the qos parameters						**/
	FIN (ams_ipif_qos_parms_copy (AmsT_QoS_Parms* qos_parms_ptr));
	
	/* Allocate memory for the qos_parms_ptr 									*/
	qos_parms_copy_ptr = (AmsT_QoS_Parms*) ams_mem_alloc (sizeof (AmsT_QoS_Parms));
	if (qos_parms_copy_ptr == OPC_NIL)
		ams_ipif_error ("Unable to allocate memory for QoS Parameters", OPC_NIL, OPC_NIL);
					
	/* Set the default values for qos_parms_ptr 								*/
	qos_parms_copy_ptr->in_ppCDV = qos_parms_ptr->in_ppCDV;
	qos_parms_copy_ptr->out_ppCDV = qos_parms_ptr->out_ppCDV;
	qos_parms_copy_ptr->in_maxCTD = qos_parms_ptr->in_maxCTD;
	qos_parms_copy_ptr->out_maxCTD = qos_parms_ptr->out_maxCTD;
	qos_parms_copy_ptr->in_CLR = qos_parms_ptr->in_CLR;
	qos_parms_copy_ptr->out_CLR = qos_parms_ptr->out_CLR;
	
	FRET (qos_parms_copy_ptr);
	}

static void 
ams_ipif_svc_default_traf_chars_set (AmsT_Traf_Contract** traf_contract_pptr, AmsT_QoS_Parms** qos_parms_pptr, 
	AmsT_Traf_Characteristic_Desc** traf_out_char_desc_pptr, 
	AmsT_Traf_Characteristic_Desc** traf_in_char_desc_pptr, int* qos_class)
	{
	AmsT_Traf_Characteristic_Desc*		tmp_traf_char_desc_ptr;
	AmsT_Traf_Parm_Config*				traf_parm_config_handle;
	
	/** This function sets the default values for traffic characteristics,		**/
	/** traffic contract, qos parameters, and the qos class.					**/
	FIN (ams_ipif_svc_default_traf_chars_set (traf_contract_pptr, qos_parms_pptr, 
				traf_out_char_desc_pptr, traf_in_char_desc_pptr, &qos_class));

	/* Obtain the structure containing the default SVC characteristics as 		*/
	/* defined on the node.														*/
	traf_parm_config_handle = (AmsT_Traf_Parm_Config*) 
		prg_string_hash_table_item_get (svc_traf_contract_htable, "Default");
	
	if (traf_parm_config_handle != OPC_NIL)
		{
		/* Get the default characteristics defined 								*/
		tmp_traf_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
			oms_data_def_entry_access ("Traffic Characteristics Definition", "Default");
			
		/* Make a copy of the traffic characteristics & traffic contract 		*/
		/* to pass down.														*/
		if (tmp_traf_char_desc_ptr != OPC_NIL)
			{
			*traf_out_char_desc_pptr = ams_traffic_characteristics_copy (tmp_traf_char_desc_ptr);
			*traf_in_char_desc_pptr = ams_traffic_characteristics_copy (*traf_out_char_desc_pptr);
			}
		else
			{
			/* The default traffic characteristics are not defined in			*/
			/* Configuration object. Use the hard-coded default values.			*/ 							
			*traf_out_char_desc_pptr = ams_atm_default_ip_characteristics_set ();
			*traf_in_char_desc_pptr = ams_traffic_characteristics_copy (*traf_out_char_desc_pptr);
			}
	
		*traf_contract_pptr = ams_traffic_contract_copy (traf_parm_config_handle->traf_con_ptr);
		*qos_parms_pptr = ams_ipif_qos_parms_copy(traf_parm_config_handle->qos_parms_ptr);
		*qos_class = traf_parm_config_handle->ipif_qos_class;
		
		FOUT;
		}
	
	/* We can only reach here if SVCs are disabled; But if they are 			*/
	/* disabled, we should not even come into this function. Write a trace		*/
	/* message, and exit.														*/
	if (LTRACE_ACTIVE)
		{
		ams_ipif_error ("Error trying to set Default SVC Traffic characteristics.", OPC_NIL, OPC_NIL);
		}
	
	FOUT;
	} 	/* End of ams_ipif_svc_default_traf_chars_set ()						*/
	
static void 
ams_ipif_packet_char_name_get (char* pkt_char_name, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	char *							con_char_name = OPC_NIL;
	AmsT_Traf_Characteristic_Desc*	char_desc_ptr = OPC_NIL;
	int 							num_chars = 0;
	int								i = 0;
	Boolean							status = OPC_FALSE;
	Boolean							default_conn_exists = OPC_FALSE;
	
	/** This function gets the name defining the IP QoS characteristics of		**/
	/** this packet. This is done by matching its characteristics with 			**/
	/** those of the existing connections.										**/
	FIN (ams_ipif_packet_char_name_get ());
	
	num_chars = op_prg_list_size (atm_conn_char_name_lptr);
		
	for (i=0; i<num_chars; i++)
		{
		con_char_name = (char*) op_prg_list_access (atm_conn_char_name_lptr, i);
		if (con_char_name != OPC_NIL)
			{
			char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
				oms_data_def_entry_access ("Traffic Characteristics Definition", con_char_name);
			
			if (char_desc_ptr != OPC_NIL)
				{
				status = ip_characteristic_match (char_desc_ptr, pvx_matching_info_ptr);

				if (status)
					{
					strcpy (pkt_char_name, con_char_name);
					
					if (!strcmp (pkt_char_name, "Default"))
						{
						/* All characteristics match the default character-		*/
						/* istics.So try to find an exact match before 			*/
						/* returning Default.									*/
						default_conn_exists = OPC_TRUE;
						}
					else
						{
						FOUT;
						}
					}
				}
			}
		}
	
	if (default_conn_exists == OPC_FALSE)
		{
		/* Could not match characteristics with any of the existing 			*/
		/* connections in IPAL. 												*/
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_major (
				"Could not find matching characteristics in IPAL for this type of traffic.",OPC_NIL);
			}
		}
	
	FOUT;
	} 	/* End of ams_ipif_packet_char_name_get ()								*/

static char*
ams_ipif_dest_char_get (int dest_addr, const char* char_name)
	{
	static char			dest_char [MAX_CONN_SET_KEY_LEN] = "";
	char				dest_addr_str[MAX_CONN_SET_KEY_LEN];
	
	/** This function creates the key for searching	the connection set hash		**/
	/** tables by concatenating destination address and characteristic name.	**/
	FIN (ams_ipif_dest_char_get (int dest_addr, char* char_name));
	
	sprintf (dest_addr_str, "%d", dest_addr);
	
	if (char_name != OPC_NIL)
		{
		strcpy (dest_char, dest_addr_str);
		strcat (dest_char, char_name);
		
		FRET (dest_char);
		}
	else
		FRET (OPC_NIL);
	} 	/* End of ams_ipif_dest_char_get ()										*/
		
static AmsT_Ipif_Conn* 
ams_ipif_spvx_conn_create (AtmT_Connection_Handle atm_connection_handle,
	int dest_addr, int local_minor_port, const char* pvx_char_name, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type)
	{
	int								conn_status;
	int								conn_type;
	AmsT_Ipif_Conn*					conn_ptr = OPC_NIL;
	AmsT_Ipif_Conn*					vc_conn_ptr = OPC_NIL;
	char*							dest_char = OPC_NIL;
	
	/** This function creates the connection data structure	for the 			**/
	/** connection handle. 														**/
	FIN (ams_ipif_spvx_conn_create (atm_connection_handle, dest_addr, 
		local_minor_port, pvx_char_name, bgutil_pkt_type));
	
	/* Obtain connection parameters 											*/
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE,
			&conn_type);
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS,
			&conn_status);
				
	/* If this is a PVP connection, obtain reference to VC 						*/
	if (((conn_type == AtmC_Conn_Type_SPVP) || (conn_type == AtmC_Conn_Type_PVP))
		&& (conn_status != AtmC_Conn_Status_Release))			
		{
		/* Connection found to the destination is a PVP connection. Find if		*/
		/* a VC exists to that destination within the PVP.						*/
		dest_char = (char*) ams_ipif_dest_char_get (dest_addr, pvx_char_name);
		vc_conn_ptr = ams_ipif_vc_in_spvp_find (atm_connection_handle, dest_char);
	
		if (vc_conn_ptr != OPC_NIL)
			{
			/* VC exists within the SPVP. Return the VC connection.				*/
			FRET (vc_conn_ptr);
			}
		else
			{
			/* Create a connection structure for SPVP and return a reference	*/
			/* for the same 													*/
			conn_ptr = ams_ipif_conn_open (dest_addr, local_minor_port, OPC_FALSE, OPC_NIL,
				AMSC_IPIF_TIMER_NO_START, OPC_NIL, conn_type, pvx_char_name, OPC_FALSE);
							
			/* Encapsulate SPVP connection handle in the connection				*/
			/* structure and initialize the SPVP's connection 					*/
			/* structure parameters.											*/
			ams_ipif_configure_spvx (atm_connection_handle, conn_ptr, conn_type, bgutil_pkt_type);
							
			/* No VC was found within the SPVP.Return the SPVP connection 		*/
			/* pointer.															*/
			FRET (conn_ptr);
			}
		}
	else 
		{
		/* Found a SPVC/PVC Connection to the destination which is 				*/
		/* established.	Create a connection structure for SPVC/PVC 				*/
		/* and return a reference for the same. 								*/
		conn_ptr = ams_ipif_conn_open (dest_addr, local_minor_port, OPC_FALSE, OPC_NIL, 
					AMSC_IPIF_TIMER_NO_START, OPC_NIL, conn_type, pvx_char_name, OPC_FALSE);
							
		/* Encapsulate SPVC's connection handle in the connection 				*/
		/* structure and initialize the SPVC's connection structure				*/
		/* parameters.															*/
		ams_ipif_configure_spvx (atm_connection_handle, conn_ptr, conn_type, bgutil_pkt_type);
						
		FRET (conn_ptr);
		}
	}	/* End of ams_ipif_spvx_conn_create ()									*/


static AmsT_Ipif_Conn*
ams_ipif_vc_in_spvp_find (AtmT_Connection_Handle conn_handle, char* dest_char)
	{
	AtmT_Port_Desc*					pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*					vp_ptr = OPC_NIL;
	int								vc_count;
	AmsT_Ipif_Conn*					vc_conn_ptr = OPC_NIL;
	int								vpi_value;
	int								port_index;
	int								local_minor_port;

	/** This function finds a VC connection pointer	within a SPVP that is		**/
	/** not waiting to be released.												**/
	FIN (ams_ipif_vc_in_spvp_find (conn_handle, dest_char));
	
	/* Obtain values of VPI and Port numbers from connection handle				*/
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_PORT_VALUE, &port_index);
			
	/* Also obtain the local minor port											*/
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT, &local_minor_port);
	
	/* Obtain references to the VP of interest 									*/
	pdesc_ptr 	= &atm_state_ptr->port_data.port_array [port_index];
	vp_ptr 		= &pdesc_ptr->vp_data.vp_array [vpi_value];
	vc_count 	= vp_ptr->vc_count;
		
	/* If there is an SVC within this PVP, get it from the svc_connection_		*/
	/* hash_table.																*/
	vc_conn_ptr = ams_ipif_svc_table_entry_get (dest_char, local_minor_port);
				
	/* If an SVC exists within the PVP, make sure that it does not have to 		*/
	/* be re-established														*/
	if ((vc_conn_ptr != OPC_NIL) && (vc_conn_ptr->atm_conn_handle != OPC_NIL) && 
		(vc_conn_ptr->atm_conn_handle->vpi_value == vpi_value) &&
		(vc_conn_ptr->established != AMSC_IPIF_WAIT_REL_CON))
		FRET (vc_conn_ptr);
	
	/* No SVC was found in the PVP 												*/
	FRET (OPC_NIL);
	}


static AmsT_Ipif_Conn*
ams_ipif_conn_find_ref (int conn_ref, int remove)
	{
	AmsT_Ipif_Conn*				conn_ptr = OPC_NIL;
	AmsT_Ipif_Conn**			conn_pptr = OPC_NIL;
	int							i;
	AmsT_ATM_Con_Ref*			connection_ref_ptr = OPC_NIL;
	int							num_conns = 0;
	char*						dest_char;
	int							local_minor_port;
	char						str_ref[MAX_CONN_REF_LEN];
	IpT_Interface_Info* 		ip_intf_info_ptr; 
	char						atm_pvc_name [256];
	
	/** Find a connection data structure by its	connection reference value.		**/
	FIN (ams_ipif_conn_find_ref (conn_ref, remove));

	/* First check the list of old connections. This list contains conn-		*/
	/* ections to be deleted. 													*/
	num_conns = op_prg_list_size (old_connections_lptr);
	for (i=0; i<num_conns; i++)
		{
		conn_ptr = (AmsT_Ipif_Conn*) op_prg_list_access (old_connections_lptr, i);
		if (conn_ptr->conn_ref == conn_ref)
			{
			if (remove == OPC_TRUE)
				op_prg_list_remove (old_connections_lptr, i);
			FRET (conn_ptr);
			}
		}
	
	/* Check the connection reference hash table by conn_ref. If it is 			*/
	/* found, look at the dest_address, and search the connection_set_htable	*/
	sprintf (str_ref, "%d", conn_ref);
	connection_ref_ptr = (AmsT_ATM_Con_Ref*) 
		prg_string_hash_table_item_get (connection_ref_htable, str_ref);
		
	if (connection_ref_ptr != PRGC_NIL)
		{
		/* Get the key which will be used to find the connection in the 		*/
		/* connections hash table. This is a string = destination address 		*/
		/* concatenated with the characteristic name 							*/
		dest_char = (char*) ams_ipif_dest_char_get (connection_ref_ptr->dest_address, 
			connection_ref_ptr->char_name);
		
		/* Also get the local minor port value									*/
		local_minor_port = connection_ref_ptr->local_minor_port;

		/* Find the connection in the connection set hash table 				*/
		if ((connection_ref_ptr->connection_type == AtmC_Conn_Type_SPVC) ||
			(connection_ref_ptr->connection_type == AtmC_Conn_Type_PVC) ||
			(connection_ref_ptr->connection_type == AtmC_Conn_Type_SPVP) ||
			(connection_ref_ptr->connection_type == AtmC_Conn_Type_PVP))
			{
			conn_ptr = ams_ipif_pvx_table_entry_get (dest_char, local_minor_port);

			if (conn_ptr != OPC_NIL)
				{
				if (conn_ptr->conn_ref == conn_ref)
					{
					if (remove == OPC_TRUE)
						{
						/* Remove the connection from the pvx list.				*/
						ams_ipif_conn_in_conn_htables_remove (AMSC_IPIF_CONN_TYPE_PVX, dest_char, conn_ptr->conn_ref, local_minor_port);
						}
					}
				}
			}
		else
			{
			conn_ptr = ams_ipif_svc_table_entry_get (dest_char, local_minor_port);

			if ((conn_ptr != OPC_NIL) && (conn_ptr->conn_ref == conn_ref))
				{
				if (remove == OPC_TRUE)
					{
					/* Remove the connection from the SVC hash table 			*/
					ams_ipif_conn_in_conn_htables_remove 
						(AtmC_Conn_Type_SVC, dest_char, conn_ptr->conn_ref, local_minor_port);
					}
				}
			}
		}
	
	if (remove == OPC_TRUE)
		{		
		/* We need to remove the connection from the hash table used	*/
		/* for layer-2 mapping of the PVX connections					*/
		ip_intf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, local_minor_port); 
		
		/* Check for layer 2 mapping for this subinterface.   */
		/* If layer 2 mapping exists, look through all the    */
		/* connections that are specified a VC name from the  */
		/* layer 2 mapping of this interface. For any such    */
		/* connection, check its conn_ref to decide if its    */
		/* entry in the layer 2 mapping hash should be removed*/
		if ((ip_intf_info_ptr != OPC_NIL) &&
			(ip_intf_info_ptr->layer2_mappings.num_atm_pvcs > 0))
			{
			/*  Some layer 2 mapping is specfied on this interface. */
			for (i = 0; i < ip_intf_info_ptr->layer2_mappings.num_atm_pvcs; i ++)
				{
				/* Loop through all the PVC names from the layer 2 mapping of this interface */
				strcpy (atm_pvc_name, ip_intf_info_ptr->layer2_mappings.atm_pvc_set [i].vc_name); 
				
				/* For each pvc name, retrieve the connection from the name-based hash */
				conn_pptr = ams_ipif_vc_name_table_get (atm_pvc_name);

				if ((conn_pptr != OPC_NIL) && (*conn_pptr != OPC_NIL) && 
					((*conn_pptr)->conn_ref == conn_ref))
					{
					/* Remove connection from name-based hash    */
					/* by leaving a dummy conn_pptr in its place */
					*conn_pptr = OPC_NIL; 
					break; 
					}
				}
			}
		}
	
	FRET (conn_ptr);
	}	/* ams_ipif_conn_find_ref ()											*/
	
static void
ams_ipif_enqueue_dgram (AmsT_Ipif_Conn* conn_ptr, Packet* pkptr)
	{
	/** Enqueue a datagram for transmission. This is done when a connection		**/
	/** is not yet set up.														**/
	FIN (ams_ipif_enqueue_dgram (conn_ptr, pkptr));

	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Enqueuing IP datagram.", OPC_NIL);
		}

	op_prg_list_insert (conn_ptr->packet_queue, pkptr, OPC_QPOS_TAIL);

	FOUT;
	}	/* End of ams_ipif_enqueue_dgram ()										*/


static void
ams_ipif_conn_delete_ref (int conn_ref)
	{
	AmsT_Ipif_Conn*	conn_ptr;
	Packet*			pk_ptr;

	/** Delete the connection from the connection set.If the connection 		**/
	/** isn't found, it is not one originated in this node.						**/
	FIN (ams_ipif_conn_delete_ref (conn_ref));

	/* Search for the connection based on its address, and remove if found. 	*/
	conn_ptr = ams_ipif_conn_find_ref (conn_ref, OPC_TRUE);

	/* If the connection was found, perform removal operations. 				*/
	if (conn_ptr != OPC_NIL)
		{
		/* Flush packets remaining in connection queue. 						*/
		while (op_prg_list_size (conn_ptr->packet_queue))
			{
			pk_ptr = (Packet*) op_prg_list_remove (conn_ptr->packet_queue, OPC_LISTPOS_HEAD);
			if (pk_ptr != OPC_NIL)
				op_pk_destroy (pk_ptr);
			}
		ams_mem_free (conn_ptr->packet_queue);
		
		/* Check if there are any pending "timer" related events. If such 		*/
		/* an event exist, then cancel it.										*/
		if (op_ev_valid (conn_ptr->term_timer))
			{
			op_ev_cancel (conn_ptr->term_timer);
			}

		/* Free the interface ICI												*/	
		op_ici_destroy (conn_ptr->ipif_handle_iciptr);
		
		/* If the SVC was carrying background traffic, update the statistics	*/
		if (ams_ipif_bgutil_check (conn_ptr->atm_conn_handle->out_char_desc_ptr->name))
			{
			/* Update the ATM VC statistics for this connection					*/
			ams_atm_vc_pk_stats_conn_update (atm_state_ptr, conn_ptr->atm_conn_handle);
			}

		/* Destroy the ATM Connection handle									*/
		ams_atm_conn_handle_destroy (conn_ptr->atm_conn_handle);

		/* Deallocate connection memory 										*/
		ams_mem_free (conn_ptr);
		}

	FOUT;
	} /* End of ams_ipif_conn_delete_ref (conn_ref)								*/
	

static void
ams_ipif_connection_release_req (void* conn_ptr1, int conn_ref)
	{
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*		vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		vc_ptr = OPC_NIL;
	AmsT_Ipif_Conn* 	conn_ptr;

	int					vc_count;
	int					count;
	int					vc_conn_ref;
	Ici*				ipif_handle_iciptr = OPC_NIL;
	AmsT_Ipif_Conn*		vc_conn_ptr = OPC_NIL;
	int					vpi_value;
	int					port_index;

	/** Request a connection release from the AAL.								**/
    FIN (ams_ipif_connection_release_req ());
	
	/* Initialize the parameters.    */
	conn_ptr = (AmsT_Ipif_Conn*) conn_ptr1;

	if (conn_ptr == OPC_NIL)
		/* Search for the connection based on its address.						*/
		conn_ptr = ams_ipif_conn_find_ref (conn_ref, OPC_FALSE);
     
	if (conn_ptr != OPC_NIL)
		{
		/* Perform release only if connection exists. 							*/
		if (conn_ptr->established == AMSC_IPIF_CONNECTED)
            {
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("Sending AAL RELEASE Request signal to AAL.", OPC_NIL);
				}

			if (conn_ptr->pvp_connection)
				{
				/* A SPVP Teardown request has been received. All VC's 			*/
				/* within that SPVP also need to be torndown.					*/
				/* Obtain the VPI and VCI details 								*/
				ams_atm_conn_param_get 
					(conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
				ams_atm_conn_param_get 
					(conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_PORT_VALUE, &port_index);
		
				pdesc_ptr 	= &atm_state_ptr->port_data.port_array [port_index];
				vp_ptr 		= &pdesc_ptr->vp_data.vp_array [vpi_value];
				vc_count 	= vp_ptr->vc_count;
		
				for (count = 0; count < vc_count; count++)
					{
					/* Access each VC within the SPVP							*/
					vc_ptr = vp_ptr->vc_array [count];
			
					if (vc_ptr->status == AMSC_VC_IN_USE)
						{
						ams_atm_conn_param_get (vc_ptr->connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, 
										&ipif_handle_iciptr);
				
						op_ici_attr_get_int32 (ipif_handle_iciptr, "connection reference", &vc_conn_ref);

						vc_conn_ptr = ams_ipif_conn_find_ref (vc_conn_ref, OPC_FALSE);
				
						/* Send an request for connection teardown of the		*/
						/* calls.												*/
						ams_atm_conn_teardown (vc_conn_ptr->atm_conn_handle);
						vc_conn_ptr->established = AMSC_IPIF_WAIT_REL_CON;
						}
					}
				}
			
			/* Issue the teardown request for SPVP/SPVC/SVC 					*/
			ams_atm_conn_teardown (conn_ptr->atm_conn_handle);
			conn_ptr->established = AMSC_IPIF_WAIT_REL_CON;
			}
		}
	else
		{
		//AKP: ams_ipif_error ("Connection to be released doesn't exist.", OPC_NIL, OPC_NIL);
		}

    FOUT;
	}	/* End of ams_ipif_connection_release_req ()							*/


static void
ams_ipif_conn_packets_send (AmsT_Ipif_Conn* conn_ptr)
	{
	Packet*				pk_ptr;

	/** Send packets queued for a connection. This is done when the 			**/
	/** connection opens.														**/
	FIN (ams_ipif_conn_packets_send (conn_ptr));

	/* Send all the packets enqueued in the connection in FIFO order. 			*/
	while (op_prg_list_size (conn_ptr->packet_queue) > 0)
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("Sending queued IP datagram.", OPC_NIL);
			}

		pk_ptr = (Packet*) op_prg_list_remove (conn_ptr->packet_queue, OPC_LISTPOS_HEAD);
		if (pk_ptr != OPC_NIL)
			ams_atm_conn_data_send (conn_ptr->atm_conn_handle, pk_ptr);
	  	}

	FOUT;
	} 	/* End of ams_ipif_conn_packets_send ()									*/	


static void
ams_ipif_nbr_intrpt_proc (AmsT_Neighbor_Data* PRG_ARG_UNUSED (ndata_ptr),
	AmsT_Neighbor_Desc* ndesc_ptr, void* PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;

	/** This procedure handles a neighbor notification event in an AMS traf		**/
	/** gen specific manner.  It determines the neighbor's object ID and 		**/
	/** type, and verifies that there are a correct number of 					**/
	/** interconnections.														**/
	FIN (ams_ipif_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. 											*/
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_CALL_CONTROL:
			{
			/* Build the verify desc data structure. 							*/
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &call_control_module_id;
			vdesc.mod_name 		= "AMS IPIF";
			vdesc.nbr_name 		= "AAL";
			vdesc.nbr_type 		= AMSC_MTYPE_CALL_CONTROL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_call_control_stream_index; 
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_call_control_stream_index;

			/* Verify that the neighbor has the correct	characteristics.		*/
			ams_neighbor_verify (&vdesc);

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification. Issue error message.*/
			ams_ipif_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	FOUT;
	} /* End of ams_ipif_nbr_intrpt_proc ()										*/

#if 0
static void
ams_ipif_bgutil_dst_to_src_pkt_deliver (Packet* pkptr, InetT_Address next_addr, int ATM_addr)
	{
	int						src_from_cc_strm_index;
	int						src_to_cc_strm_index;
	char					str0 [128];
	Objid					src_node_objid;
	Objid					src_cc_module_id;
	Objid					src_ipal_module_id;
	Objid					src_fripif_module_id;
	List					proc_record_handle_list;
	OmsT_Pr_Handle			src_ipif_proc_handle;
	char					msg_str[255];
	
	/** This function delivers the packet used for destination to source 		**/
	/** mapping of background utilization traffic, to the conversation pair		**/
	/** traffic source. 														**/		
	FIN (ams_ipif_bgutil_dst_to_src_pkt_deliver (pkptr, next_addr, int ATM_addr));
	
	/* We need to get the node objid of the source for this conversation 		*/
	/* pair traffic in order to get the remote IPAL module ID.					*/
	src_node_objid = inet_support_node_id_from_ip_address_get (next_addr);
	
	/* Discover IPAL processes registered with this atm_address. There 			*/
	/* should be exactly one such process. First, intialize the list to store	*/
	/* the processes discovered.												*/		 
	op_prg_list_init (&proc_record_handle_list);
	
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		src_node_objid,
		"protocol",		OMSC_PR_STRING,		"ipal",	
		"atm_address", 	OMSC_PR_INT32,		ATM_addr,
		OPC_NIL); 
						
	if (op_prg_list_size (&proc_record_handle_list) == 0)
		{
		/* The destination might be a FR interface. We have to check if this 	*/
		/* is the case. If a destination is found, deliver the packet to this 	*/
		/* interface. Otherwise, End simulation and display an error Message.  	*/
		oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		src_node_objid,
		"Type", OMSC_PR_STRING,  "fripif",	
		OPC_NIL); 

		if (op_prg_list_size (&proc_record_handle_list) == 0)
			{
			sprintf (msg_str, "No FRIPIF module or IPAL module exists with the current ATM address: %d",
				ATM_addr);
			ams_ipif_error (msg_str, OPC_NIL, OPC_NIL);
			}
		
		else
			{
			/* Get the ipif process handle 											*/
			src_ipif_proc_handle = (OmsT_Pr_Handle) op_prg_list_remove 
				(&proc_record_handle_list, OPC_LISTPOS_HEAD);
		
			/* Get the FRIPIF module id												*/
			if (oms_pr_attr_get (src_ipif_proc_handle, "module objid", OMSC_PR_OBJID, 
				&src_fripif_module_id) == OPC_COMPCODE_FAILURE)
				{
				ams_ipif_error ("Unable to discover HPVx connection handle list_1", 
						OPC_NIL, OPC_NIL);
				}
			
					
			/* Get the neighboring FRAD module id							*/
			if (oms_pr_attr_get (src_ipif_proc_handle, "frad_objid", OMSC_PR_OBJID, 
				&src_cc_module_id) == OPC_COMPCODE_FAILURE)
				{
				ams_ipif_error ("Unable to discover HPVx connection handle list_2", 
					OPC_NIL, OPC_NIL);
				}
		
			/* Get the stream index of the remote FRIPIF on which the packet 		*/
			/* needs to be delivered. 												*/
			if (oms_tan_neighbor_streams_find (src_fripif_module_id, src_cc_module_id, 
				&src_from_cc_strm_index, &src_to_cc_strm_index) == OPC_COMPCODE_FAILURE)
				{
				ams_ipif_error ("Unable to discover HPVx connection handle list_3", 
					OPC_NIL, OPC_NIL);
			
				}
			
			if (LTRACE_ACTIVE)
				{
				strcpy (str0, "Received bgutil packet from IP for destination to source mapping.");
				op_prg_odb_print_minor (str0, "Delivering it to the Conversation pair traffic source FRIPIF", OPC_NIL);
				}
							
			/* Deliver the packet to the source IPAL								*/
			op_pk_deliver (pkptr, src_fripif_module_id, src_from_cc_strm_index);
			
			/* Free the remaining cells in the list. 	*/
			while (op_prg_list_size (&proc_record_handle_list) > 0)
				op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
			
			/* TODO: What if the first element in the list is an FR interface			*/
			/* that is NOT on the other end of this demand?								*/

			FOUT;
			
			}
		}
	
	else if (op_prg_list_size (&proc_record_handle_list) > 1)
		{ 
		sprintf (msg_str, "More than one IPAL modules exist with the same ATM address: %d",	ATM_addr);
		ams_ipif_error (msg_str, OPC_NIL, OPC_NIL);
		}
	
	else 
		{
		/* Get the ipif process handle 											*/
		src_ipif_proc_handle = (OmsT_Pr_Handle) op_prg_list_remove 
			(&proc_record_handle_list, OPC_LISTPOS_HEAD);
							
		/* Get the IPAL module id												*/
		if (oms_pr_attr_get (src_ipif_proc_handle, "module objid", OMSC_PR_OBJID, 
			&src_ipal_module_id) == OPC_COMPCODE_FAILURE)
			{
			ams_ipif_error ("Unable to discover SPVx connection handle list", 
				OPC_NIL, OPC_NIL);
			}
						
		/* Get the neighboring call control module id							*/
		if (oms_pr_attr_get (src_ipif_proc_handle, "nbr_call_control_module", OMSC_PR_OBJID, 
			&src_cc_module_id) == OPC_COMPCODE_FAILURE)
			{
			ams_ipif_error ("Unable to discover SPVx connection handle list", 
				OPC_NIL, OPC_NIL);
			}
		
		/* Get the stream index of the remote IPAL on which the packet 			*/
		/* needs to be delivered. 												*/
		if (oms_tan_neighbor_streams_find (src_ipal_module_id, src_cc_module_id, 
			&src_from_cc_strm_index, &src_to_cc_strm_index) == OPC_COMPCODE_FAILURE)
			{
			ams_ipif_error ("Unable to discover SPVx connection handle list", 
				OPC_NIL, OPC_NIL);
			}
		
		if (LTRACE_ACTIVE)
			{
			strcpy (str0, "Received bgutil packet from IP for destination to source mapping.");
			op_prg_odb_print_minor (str0, "Delivering it to the Conversation pair traffic source IPAL", OPC_NIL);
			}
							
		/* Deliver the packet to the source IPAL								*/
		op_pk_deliver (pkptr, src_ipal_module_id, src_from_cc_strm_index);
		
		/* The only cell in the list has been removed. Nothing else to free.	*/
		}
	
	FOUT;
	}	/* End of ams_ipif_bgutil_dst_to_src_pkt_deliver ()						*/

#endif

static void
ams_ipif_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. 						**/
	FIN (ams_ipif_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM IP interface process (ams_ipif):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
ams_ipif_warn (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print a warn ing message and resume. 									**/
	FIN (ams_ipif_warn (msg0, msg1, msg2));

	op_prg_odb_print_major ("Warning from ATM IP interface process (ams_ipif_v3):",
		msg0, msg1, msg2, OPC_NIL);

	FOUT;
	}

static void
ams_ipif_interface_register (int minor_port)
	{
	IpT_Interface_Info*		intf_info_ptr;
	int						i, num_ipv6_gbl_addrs;
	InetT_Address			net_addr;

	/** This function registers the atm address in the global network 			**/
	/** address hash table.														**/
	FIN (ams_ipif_interface_register (minor_port));
	
	/* Get a handle to the specified subinterface.								*/
	intf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, minor_port);

	/* If the interface has a valid IPv4 address, register it.					*/
	if ((ip_rte_intf_ipv4_active (intf_info_ptr)) &&
		(! ip_rte_intf_no_ip_address (intf_info_ptr)))
		{
		ams_ipif_atm_address_register (inet_rte_v4intf_network_address_get (intf_info_ptr), minor_port);
		}

	/* If IPv6 is active register all IPv6 global addresses.					*/
	if (ip_rte_intf_ipv6_active (intf_info_ptr))
		{
		/* Loop through all the global addresses of this interface and register	*/
		/* each one.															*/
		num_ipv6_gbl_addrs = ip_rte_intf_num_ipv6_gbl_addrs_get (intf_info_ptr);

		for (i = 0; i < num_ipv6_gbl_addrs; i++)
			{
			/* Get the ith network address.										*/
			net_addr = ip_rte_intf_ith_gbl_ipv6_ntwk_addr_get (intf_info_ptr, i);

			/* Register the address.											*/
			ams_ipif_atm_address_register (net_addr, minor_port);

			/* Free the memory allocated to the address.						*/
			ip_address_destroy (net_addr);
			}
		}

	FOUT;
	}

static void
ams_ipif_atm_address_register (InetT_Address network_address, int minor_port)
	{
	AmsT_PVX_Endpoint_Info*	endpoint_info_ptr;
	char					net_addr_str [INETC_ADDR_STR_LEN];
	void*					dummy;
	List*					atm_address_list_ptr;

	/** Register the given network address in the global table.					**/

	FIN (ams_ipif_atm_address_register (netwokr_address, minor_port));

	/* Allocate memory for the endpoint info struct								*/
	endpoint_info_ptr = (AmsT_PVX_Endpoint_Info*)
		op_prg_mem_alloc (sizeof (AmsT_PVX_Endpoint_Info));

	/* Set the fields in the structure.											*/
	endpoint_info_ptr->atm_addr = sv_atm_address;
	endpoint_info_ptr->minor_port = minor_port;

	/* Allocate memory for the network address string and Convert the 			*/
	/* network address to a string												*/
	inet_address_print (net_addr_str, network_address);
	
	/* Get the list of ATM addresses that correspond to this network address	*/
	atm_address_list_ptr = (List *) 
		prg_string_hash_table_item_get (gbl_net_addr_htable_ptr, net_addr_str);

	if (atm_address_list_ptr == OPC_NIL)
		{
		/* This network address does not exist in the hash table. Create		*/
		/* a new list.															*/
		atm_address_list_ptr = op_prg_list_create ();

		/* Insert the ATM address into the list and insert the list into 		*/
		/* the global hash table.												*/
		op_prg_list_insert (atm_address_list_ptr, endpoint_info_ptr, OPC_LISTPOS_TAIL);
	
		prg_string_hash_table_item_insert (gbl_net_addr_htable_ptr, net_addr_str, 
			atm_address_list_ptr, &dummy);
		
		/* Note that we should not free the memory allocated to the 			*/
		/* net_address string. because the hash table would	be using it.		*/
		FOUT;
		}

	/* The network address already exists in the hash table. Just insert 		*/
	/* the ATM address into the list											*/
	op_prg_list_insert (atm_address_list_ptr, endpoint_info_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}	/* End of ams_ipif_atm_address_register ()								*/

static Compcode
ams_arp_rtab_phys_addr_get (InetT_Address ip_addr, int* atm_addr_ptr)
	{
	int					fast_addr;
	IpT_Addr_Status		addr_status = IPC_ADDR_STATUS_UNIQUE;
	
	/** This function is used to convert the IP address to the 					**/
	/** corresponding ATM layer address.										**/
	FIN (ams_arp_rtab_phys_addr_get (ip_addr, atm_addr_ptr));

	/* Get the fast address for this ip address									*/
    fast_addr = inet_rtab_unique_addr_convert (ip_addr, &addr_status);

	/* If the fast address obtained is invalid or if the address we are			*/
	/* looking for has duplicates in this network then return failure			*/
	if ((fast_addr == IPC_FAST_ADDR_INVALID) || (addr_status == IPC_ADDR_STATUS_DUPLICATE))
		FRET (OPC_COMPCODE_FAILURE);
		
	/* An error message is printed out if the table handle is OPC_NIL. 			*/
	if (global_ip_table_handle == OPC_NIL)
		{
		op_sim_end ("Error at function ams_arp_rtab_phys_addr_get: global_ip_table_handle is invalid", "", "", "");
		}
	else
		{
		(*atm_addr_ptr) = (int) nato_table_lower_layer_address_lookup (global_ip_table_handle, fast_addr, AMSC_ADDR_TYPE_ATM);
		}
	
	/* An error message should be printed if the lower layer address is 		*/
	/* undefined. If we reached here the lookup was successful, return 			*/
	/* success																	*/
	FRET (OPC_COMPCODE_SUCCESS);
	}	/* End of ams_arp_rtab_phys_addr_get ()									*/

static void
ams_ipif_spvx_conn_handle_list_get (void)
	{
	List 			proc_record_handle_list;
	OmsT_Pr_Handle	proc_rec_handle;
	
	/** Function used to discover the list of SPVXs connection handles			**/
	/** registered and maintained by the call control module.					**/
	FIN (ams_ipif_spvx_conn_handle_list_get (void));
	
	/* If there is no SVC to the destination, search for an SPVx in the 		*/
	/* list maintained by the call control module.								*/		 
    op_prg_list_init (&proc_record_handle_list);  
	
    /* Discover the list of SPVxs maintained by adjacent call control module	*/
	oms_pr_process_discover (my_id, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		my_node_id,
		"protocol", 	OMSC_PR_STRING,		AMSC_MOD_PROTO_CALL_CONTROL,
		OPC_NIL); 
		
	if (op_prg_list_size (&proc_record_handle_list) != 1)
		ams_ipif_error ("None or more than one call control module attached to IPAL",
						OPC_NIL, OPC_NIL);
	
	proc_rec_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
	
	if (oms_pr_attr_get (proc_rec_handle, 			
			"pvx conn handle list", OMSC_PR_POINTER, 	&spvx_conn_handle_lptr,
			OPC_NIL) == OPC_COMPCODE_FAILURE)
		ams_ipif_error ("Unable to discover SPVx connection handle list", 
						OPC_NIL, OPC_NIL);
			
	/* Only cell in the list has been removed. Nothing else to free.	*/
		   
	FOUT;	   
		   
	}


static void
ams_ipif_configure_spvx (AtmT_Connection_Handle spvx_conn_handle,  
	AmsT_Ipif_Conn* spvx_conn_ptr, int spvx_conn_type, AmsT_Ipif_Bgutil_Pkt_Type bgutil_pkt_type)
	{
	double			spvx_del_time;
	
	/** This function is used to set the parameters of the connection 			**/
	/** structure, created for an SPVX.											**/
	FIN (ams_ipif_configure_spvx (spvx_conn_handle,spvx_conn_ptr, spvx_conn_type, bgutil_pkt_type));

	/* Set the connection type													*/
	if ((spvx_conn_type == AtmC_Conn_Type_SPVP) || (spvx_conn_type == AtmC_Conn_Type_PVP))
		{
		spvx_conn_ptr->pvp_connection = OPC_TRUE;
		spvx_conn_ptr->pvc_connection = AmsC_Conn_PVC_False;
		}
	else if ((spvx_conn_type == AtmC_Conn_Type_SPVC) || (spvx_conn_type == AtmC_Conn_Type_PVC))
		{
		spvx_conn_ptr->pvp_connection = OPC_FALSE;
		spvx_conn_ptr->pvc_connection = AmsC_Conn_PVC_True;
		}
	
	/* Insert the characteristic name into the list of Connection char 			*/
	/* names, if it doesn't exist. This list is used to get the name for 		*/
	/* the traffic characteristics of the incoming packet. 						*/
	ams_ipif_char_name_list_insert (spvx_conn_handle->out_char_desc_ptr->name);
	
	/* Set the status of the connection to be established 						*/
	spvx_conn_ptr->established = AMSC_IPIF_CONNECTED;
	
	/* Obtain the deletion time for the SPVX connection 						*/
	ams_atm_conn_param_get (spvx_conn_handle, AMSC_CONN_INFO_SPVX_DEL_TIME, &spvx_del_time);

	/* If this is a PVC carrying background traffic, and with a deletion 		*/
	/* time other than end of simulation, set the deletion time to end of 		*/
	/* simulation.																*/
	if (((spvx_conn_type == AtmC_Conn_Type_SPVC) || (spvx_conn_type == AtmC_Conn_Type_PVC)) &&
		(bgutil_pkt_type == AMSC_IPIF_BGUTIL_TRACER) && 
		(spvx_del_time != AMSC_IPIF_END_OF_SIMULATION))
		{
		spvx_del_time = AMSC_IPIF_END_OF_SIMULATION;
		ams_atm_conn_param_set (spvx_conn_handle, AMSC_CONN_INFO_SPVX_DEL_TIME, spvx_del_time);
		}
	
	/* Set the deletion time 													*/
	spvx_conn_ptr->spvx_deletion_time = spvx_del_time;
		
	/* Create the upper layer handle and store the connection reference and		*/
	/* destination																*/
	spvx_conn_ptr->ipif_handle_iciptr = op_ici_create ("ams_ipif_handle");
		
	if ((spvx_conn_ptr->ipif_handle_iciptr == OPC_NIL) ||
		(op_ici_attr_set_int32 (spvx_conn_ptr->ipif_handle_iciptr, "connection reference", spvx_conn_ptr->conn_ref) 		== OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (spvx_conn_ptr->ipif_handle_iciptr, "dest addr", spvx_conn_ptr->dest_addr)           		== OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set_int32 (spvx_conn_ptr->ipif_handle_iciptr, "local minor port", spvx_conn_ptr->local_minor_port)	== OPC_COMPCODE_FAILURE))
		{
		ams_ipif_error ("Unable to create or initialize IP interface handle ICI for an SPVX",
						OPC_NIL, OPC_NIL);
		}

	/* Print some debugging information											*/
	if ((LTRACE_ACTIVE) || (LTRACE_PVP_ACTIVE))
		{
		op_prg_odb_print_minor ("Using an existing SPVx", OPC_NIL);
		}

	/* Set the SPVX connection handle in the connection structure 				*/
	spvx_conn_ptr->atm_conn_handle = spvx_conn_handle;
	
	/* Register this process to be a traffic source on this connection			*/
	ams_atm_conn_client_register (spvx_conn_ptr->atm_conn_handle, neighbor_data_ptr);
	
	/* Install the IPIF interface info in the connection handle					*/
	ams_atm_conn_param_set (spvx_conn_ptr->atm_conn_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, 
							spvx_conn_ptr->ipif_handle_iciptr);
		
	FOUT;
	} /* End of ams_ipif_configure_spvx											*/

static Compcode
ams_ipif_arp_configure_phase_1 (void)
	{
	int						record_handle_list_size;
	int						num_subinterfaces;
	List					proc_record_handle_list;
	int						outstrm;
	int						instrm;
	Boolean					ip_addrs_found;
	IpT_Interface_Info*		ip_iface_elem_ptr;
	OmsT_Pr_Handle			process_record_handle;
	Objid					ip_module_objid;
	int						i,ip_iface_table_size;

	 /** ARP uses the nato tables, created by IP layer, to perform the 		**/
	/** lookup between IP addresses and ATM addresses. In this state, the 	**/
	/** lookup structure is created by entering the ATM addresses for the	**/
	/** local node into the nato table. 									**/
	/** Ipif has two stages of ARP initialization. In the first stage, ipif	**/
	/** registers its addresses in the global ip table handle.Once all ipif	**/
	/** modules have completed this initialization, the	second stage can 	**/
	/** begin; finding out who all are connected to	same Ip subnetwork(s).	**/

	FIN (ams_ipif_arp_configure_phase_1 (void));

	/* Obtain the IP interface information for the local ip process from 	*/
	/* the model-wide registry. 											*/
	op_prg_list_init (&proc_record_handle_list);
	
	oms_pr_process_discover (my_id, &proc_record_handle_list, "protocol",
		OMSC_PR_STRING, "ip", "node objid", OMSC_PR_OBJID, my_node_id, OPC_NIL);
	
	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	
	if (record_handle_list_size != 1)
		{
		/* An error should be created if there are more than one ip process	*/
		/* connected to ams_ipif2, or if no match is found. 				*/
		ams_ipif_error ("either zero or several ip processes connected to ams_ipif2", OPC_NIL, OPC_NIL);
		}
	else
		{
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list,
			OPC_LISTPOS_HEAD);
		/* Obtain a pointer to the ip module data.							*/
		oms_pr_attr_get (process_record_handle,	"module data", OMSC_PR_POINTER, &ip_module_data_ptr);		
		
		/* Obtain the module objid for the IP module. 						*/
		oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &ip_module_objid);
		
		/* Also obtain a handle to the global IP table.						*/
		oms_pr_attr_get (process_record_handle, "ip table handle", OMSC_PR_POINTER, &global_ip_table_handle);
		}

	/* The only cell in the list has been removed. Nothing else to free.	*/
	
	/* Determine the output stream number from the IP module to the IPAL module.*/
	if (oms_tan_neighbor_streams_find (ip_module_objid, my_id, &instrm, &outstrm) == OPC_COMPCODE_FAILURE)
		{
		ams_ipif_error ("ams_ipif_v4 module and IP module are not connected at all", "", "");
		}
	
	/*	Obtain the output stream index from IPAL to IP rte module.			*/
	oms_tan_neighbor_streams_find (my_id, ip_module_objid, &from_ip_stream_index, &to_ip_stream_index);
	
	/* Look for the local IP address corresponding to the above port number.*/
	ip_iface_table_size = inet_rte_num_interfaces_get (ip_module_data_ptr);
	
	/* Initialize the flag that stores whether or not we found the correct	*/
	/* interface to false. It will be set to true if we find it.			*/
	ip_addrs_found = OPC_FALSE;
	for (i=0; i < ip_iface_table_size; i++)
		{
		ip_iface_elem_ptr = inet_rte_intf_tbl_access (ip_module_data_ptr, i);
		
		if (ip_iface_elem_ptr->phys_intf_info_ptr->port_num == outstrm)
			{
			ip_addrs_found = OPC_TRUE;
			
			/* Save a reference to the interface on which this ARP belongs. */
			local_intf_ptr = ip_iface_elem_ptr;
			local_intf_table_index = i;
			break;
			}
		i += ip_rte_num_subinterfaces_get (ip_iface_elem_ptr);
		}
	
	if (OPC_FALSE == ip_addrs_found)
		{
		/* If the flag ip_addrs_found is still false, it means that this	*/
		/* interface is not connected return failure						*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Find out the number of subinterfaces									*/
	num_subinterfaces = ip_rte_num_subinterfaces_get (local_intf_ptr);
	
	/* Now that we know how many subinterfaces are present on the interface	*/
	/* We can allocate memory for the array that would hold the PVXs and	*/
	/* SVCs connected to each.												*/
	if (num_subinterfaces > 0)
		{
		subintf_pvx_conn_ptr_array = (AmsT_Ipif_Conn_Table_Entry*) op_prg_mem_alloc (num_subinterfaces * sizeof (AmsT_Ipif_Conn_Table_Entry));
		subintf_svc_htable_ptr_array = (PrgT_String_Hash_Table**) op_prg_mem_alloc (num_subinterfaces * sizeof (PrgT_String_Hash_Table*));
		}
	else
		{
		/* If there are no subinterfaces, set these arrays to OPC_NIL.		*/
		subintf_pvx_conn_ptr_array = OPC_NIL;
		subintf_svc_htable_ptr_array = OPC_NIL;
		}

	/* Register the ATM address and minor port corresponding to all the		*/
	/* addresses of this interface and any subinterfaces.					*/
	ip_rtab_intf_lower_layer_address_register (local_intf_ptr, sv_atm_address, AMSC_ADDR_TYPE_ATM);

	/* Also register the atm address in the IP subnet connected to the		*/
	/* physical interface.													*/
	ams_ipif_interface_register (IPC_SUBINTF_PHYS_INTF);

	for (i = 0; i < num_subinterfaces; i++)
		{
		/* Register the network address.									*/
		ams_ipif_interface_register (i);

		/* Initialize the PVX connected to this subinterface to NIL			*/
		subintf_pvx_conn_ptr_array[i].conn_ptr = OPC_NIL;
		/* Create the hashtable that would store the SVCs connected to this	*/
		/* subinterface.													*/
		subintf_svc_htable_ptr_array[i] = prg_string_hash_table_create (20, MAX_CONN_SET_KEY_LEN);
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
ams_ipif_arp_configure_phase_2 (void)
	{
	char					net_addr_str[INETC_ADDR_STR_LEN];
	AmsT_Ipif_Pk_Struc*		pk_struc_copy = OPC_NIL;
	InetT_Address			net_addr;
	IpT_Interface_Info*		phys_intf_ptr;
	int						i, num_global_addrs;
	List*					ith_dest_lptr;
	int						j, num_dests;
	AmsT_PVX_Endpoint_Info*	endpoint_info_ptr;
	
	/** The SV dest_addr_list_ptr contains the list of other ATM interfaces	**/
	/** connected to the physical interface. Initialize this list			**/
	/** appropriately.														**/
	/** The first element in the array contains the list of IPv4 			**/
	/** destinations while the second element in the list contains the list	**/
	/** of IPv6 destinations.												**/
	
	FIN (ams_ipif_arp_configure_phase_2 (void));
	
	/* Passing an SV to ip_rte_intf_no_ip_address causes a compilation error*/
	phys_intf_ptr = local_intf_ptr;

	/* Get the list of atm addresses reachable through the physical 		*/
	/* interface.															*/

	/* If this node has a valid IPv4 address, use the list of ATM interfaces*/
	/* that are part of the corresponding IPv4 subnet.						*/
	if ((ip_rte_intf_ipv4_active (phys_intf_ptr)) &&
		(! ip_rte_intf_no_ip_address (phys_intf_ptr)))
		{
		ip_address_print (net_addr_str, local_intf_ptr->network_address);
		dest_addr_list_ptr [InetC_Addr_Family_v4] =
			(List*) prg_string_hash_table_item_get (gbl_net_addr_htable_ptr, net_addr_str);
		}
	else
		{
		/* IPv4 is not active. Set the corresponding list to NIL.			*/
		dest_addr_list_ptr [InetC_Addr_Family_v4] = OPC_NIL;
		}

	/* Now check if IPv6 is active on the physical interface.				*/
	if (ip_rte_intf_ipv6_active (phys_intf_ptr))
		{
		/* IPv6 is active on the physical interface. Check the number of	*/
		/* global addresses.												*/
		switch (ip_rte_intf_num_ipv6_gbl_addrs_get (phys_intf_ptr))
			{
			case 0:
				/* No global addresses. Create an empty list.				*/
				dest_addr_list_ptr [InetC_Addr_Family_v6] = op_prg_list_create ();
				break;

			case 1:
				/* Only one global address. Use the list of destinations	*/
				/* that are in the same IP subnet as the only global address*/

				/* Get the global network address.							*/
				net_addr = ip_rte_intf_ith_gbl_ipv6_ntwk_addr_get (phys_intf_ptr, 0);

				/* Convert the address to a string so that we can perform	*/
				/* the lookup in the hash table.							*/
				inet_address_print (net_addr_str, net_addr);
				dest_addr_list_ptr [InetC_Addr_Family_v6] =
					(List*) prg_string_hash_table_item_get (gbl_net_addr_htable_ptr, net_addr_str);

				/* Free the memory allocated to the network address.		*/
				inet_address_destroy (net_addr);
				break;

			default:
				/* More than 1 global address. We need to merge the lists	*/
				/* corresponding to each global address.					*/

				/* Create an empty list.									*/
				dest_addr_list_ptr [InetC_Addr_Family_v6] = op_prg_list_create ();

				/* Loop through each global address and add the				*/
				/* corresponding elements to the list. Make sure that we	*/
				/* don't add duplicate entries.								*/
				num_global_addrs = ip_rte_intf_num_ipv6_gbl_addrs_get (phys_intf_ptr);
				for (i = 0; i < num_global_addrs; i++)
					{
					/* Get the ith global network address.					*/
					net_addr = ip_rte_intf_ith_gbl_ipv6_ntwk_addr_get (phys_intf_ptr, i);

					/* Convert the address to a string so that we can perform*/
					/* the lookup in the hash table.						*/
					inet_address_print (net_addr_str, net_addr);
					ith_dest_lptr = (List*) prg_string_hash_table_item_get (gbl_net_addr_htable_ptr, net_addr_str);

					/* Loop through each element in the list and add it to	*/
					/* dest_addr_list_ptr if it is not already present.		*/
					num_dests = op_prg_list_size (ith_dest_lptr);
					for (j = 0; j < num_dests; j++)
						{
						/* Get the jth element in the list.					*/
						endpoint_info_ptr = (AmsT_PVX_Endpoint_Info*) op_prg_list_access (ith_dest_lptr, j);

						/* If it doesn't already exist in the list, add it	*/
						/* to the list.										*/
						if (OPC_NIL == op_prg_list_elem_find (dest_addr_list_ptr [InetC_Addr_Family_v6],
							atm_pvx_endpoint_compare_proc, endpoint_info_ptr, OPC_NIL, OPC_NIL))
							{
							/* The element does not exist. Add it.			*/
							op_prg_list_insert (dest_addr_list_ptr [InetC_Addr_Family_v6], endpoint_info_ptr, OPC_LISTPOS_TAIL);
							}
						}

					/* Free the memory allocated to the network address.	*/
					inet_address_destroy (net_addr);
					}
				break;
			}
		} /* if (ip_rte_intf_ipv6_active ...) */
	else
		{
		/* IPv6 is not active. Set the corresponding list to NIL.			*/
		dest_addr_list_ptr [InetC_Addr_Family_v6] = OPC_NIL;
		}

	/* Initialize members of pk_struc										*/
	pk_struc.pkptr = OPC_NIL;
	
	/* Deal with the packets queued in the 'packet_list'.					*/
	while (op_prg_list_size (packet_list) > 0)
		{
		pk_struc_copy = (AmsT_Ipif_Pk_Struc*) op_prg_list_remove (packet_list, OPC_LISTPOS_HEAD);
		
		if (pk_struc_copy != OPC_NIL)
			{
			pk_struc.pkptr = pk_struc_copy->pkptr;
			pk_struc.iciptr = pk_struc_copy->iciptr;
			pk_struc.instrm = pk_struc_copy->instrm;
			
			ams_mem_free (pk_struc_copy);
			
			if (pk_struc.pkptr != OPC_NIL)
				ams_ipif_packet_arrival_handle ();
			}
		} 
	FOUT;
	}

int
atm_pvx_endpoint_compare_proc (const void* endpoint1_ptr, const void* endpoint2_ptr)
	{
	/** Compare two given PVX endpoint structures. If they are equal,		**/
	/** this function will return 0. Otherwise 1.							**/

	FIN (atm_pvx_endpoint_compare_proc (endpoint1_ptr, endpoint2_ptr));

	if ((((AmsT_PVX_Endpoint_Info*) endpoint1_ptr)->atm_addr == ((AmsT_PVX_Endpoint_Info*) endpoint2_ptr)->atm_addr) &&
		(((AmsT_PVX_Endpoint_Info*) endpoint1_ptr)->minor_port == ((AmsT_PVX_Endpoint_Info*) endpoint2_ptr)->minor_port))
		{
		/* The two end points are the same. Return 0.						*/
		FRET (0);
		}
	else
		{
		/* They are not the same. return 1.									*/
		FRET (1);
		}
	}

static void				
ams_ipif_pvx_table_entry_insert (char* dest_char, AmsT_Ipif_Conn* pvx_conn_ptr, int minor_port)
	{
	void*						dummy;

	/** This function inserts the specified PVX into the PVX table. If 		**/
	/** the PVX is connected to the physical interface, it is inserted into	**/
	/** the hashtable. Otherwise it is inserted into the array of PVXs 		**/
	/** connected to subinterfaces.											**/
	FIN (ams_ipif_pvx_table_entry_insert (dest_char, pvx_conn_ptr, minor_port));

	/* Check whether the PVC is connected to the physical interface or to	*/
	/* one of the subinterfaces.											*/
	if ((IPC_SUBINTF_PHYS_INTF == minor_port) || (OPC_INT_UNDEF == minor_port))		
		{
		/* The PVX is connected to the physical interface.					*/
		prg_string_hash_table_item_insert (pvx_connection_set_htable, dest_char, pvx_conn_ptr, &dummy);
		}
	else
		{
		/* The PVX is connected to a subinterface. Store the Connection 	*/
		/* and the dest_char in the appropriate element of the subintf_pvc	*/
		/* _conn_ptr_array SV												*/
		subintf_pvx_conn_ptr_array[minor_port].conn_ptr = pvx_conn_ptr;
		subintf_pvx_conn_ptr_array[minor_port].dest_char = prg_string_copy (dest_char);
		}
	FOUT;
	}

static  AmsT_Ipif_Conn*	
ams_ipif_pvx_table_entry_get (char* dest_char, int minor_port)
	{
	/** This function returns the PVX that matches the specified dest_char	**/
	/** and is connected to the specified subinterface.	OPC_NIL would be 	**/
	/** returned if no such PVX is found.									**/

	FIN (ams_ipif_pvx_table_entry_get (dest_char, minor_port));

	/* Check whether the PVX is connected to the physical interface or a 	*/
	/* subinterface. If it is connected to the physical	interface, look for	*/
	/* it in the PVX hash table. Otherwise return the PVC connected to the	*/
	/* appropriate subinterface												*/
	if ((IPC_SUBINTF_PHYS_INTF == minor_port) || (OPC_INT_UNDEF == minor_port))
		{
		/* The PVX is connected to the physical interface.					*/
		FRET ((AmsT_Ipif_Conn*) prg_string_hash_table_item_get (pvx_connection_set_htable, dest_char));
		}
	else
		{
		/* The PVX is connected to a subinterface. If there is no PVX 		*/
		/* connected to the specified subinterface or the dest_char of the	*/
		/* PVX does not match the specified dest_char, return OPC_NIL.		*/
		if ((OPC_NIL == subintf_pvx_conn_ptr_array[minor_port].conn_ptr) ||
			(strcmp (dest_char, subintf_pvx_conn_ptr_array[minor_port].dest_char)))
			{
			FRET (OPC_NIL);
			}
		else
			{
			/* There is an PVX connected to the subinterface and its 		*/
			/* dest_char matches the specified dest_char. Return a pointer	*/
			/* to the connection.											*/
			FRET (subintf_pvx_conn_ptr_array[minor_port].conn_ptr);
			}
		}
	}

static void				
ams_ipif_svc_table_entry_insert (char* dest_char, AmsT_Ipif_Conn* svc_conn_ptr, int minor_port)
	{
	void*						dummy;

	/** This function inserts the specified SVC into the SVC table. The SVC	**/
	/** is inserted into the appropriate hashtable depending on which 		**/
	/** subinterface it is connected to.									**/

	FIN (ams_ipif_svc_table_entry_insert (dest_char, svc_conn_ptr, minor_port));

	/* Check whether the SVC is connected to the physical interface	or to 	*/
	/* one of the subinterfaces.											*/
	if ((IPC_SUBINTF_PHYS_INTF == minor_port) || (OPC_INT_UNDEF == minor_port))		
		{
		/* The SVC is connected to the physical interface.					*/
		prg_string_hash_table_item_insert (svc_connection_set_htable, dest_char, svc_conn_ptr, &dummy);
		}
	else
		{
		/* The SVC is connected to a subinterface.							*/
		/* Store the Connection and the dest_char in the appropriate		*/
		/* hashtable.														*/
		prg_string_hash_table_item_insert (subintf_svc_htable_ptr_array[minor_port], dest_char, svc_conn_ptr, &dummy);
		}
	FOUT;
	}

static  AmsT_Ipif_Conn*	
ams_ipif_svc_table_entry_get (char* dest_char, int minor_port)
	{
	AmsT_Ipif_Conn*				conn_ptr;
	/** This function returns the SVC that matches the specified			**/
	/** dest_char and is connected to the specified subinterface.			**/
	/** OPC_NIL would be returned if no such PVX is found.					**/

	FIN (ams_ipif_svc_table_entry_get (dest_char, minor_port));

	/* Check whether the SVC is connected to the physical interface			*/
	/* or a subinterface. If it is connected to the physical				*/
	/* interface, look for it in the PVX hash table. Otherwise				*/
	/* return the PVC connected to the appropriate subinterface				*/
	if ((IPC_SUBINTF_PHYS_INTF == minor_port) || (OPC_INT_UNDEF == minor_port))
		{
		/* The SVC is connected to the physical interface.					*/
		conn_ptr = (AmsT_Ipif_Conn*) prg_string_hash_table_item_get (svc_connection_set_htable, dest_char);
		}
	else
		{
		/* The SVC is connected to a subinterface.							*/
		/* Look for a matching SVC in the appropriate hash table			*/
		conn_ptr = (AmsT_Ipif_Conn*) prg_string_hash_table_item_get (subintf_svc_htable_ptr_array[minor_port], dest_char);
		}
	FRET (conn_ptr);
	}

static void
ams_ipif_conn_info_print (AmsT_Ipif_Conn* conn_ptr)
	{
	/** This functions prints out information about a particular			**/
	/** connection to the standard output. This function is used in			**/
	/** the diagnostic block.												**/

	FIN (ams_ipif_conn_info_print (AmsT_Ipif_Conn* conn_ptr));
	if (conn_ptr == OPC_NIL)
		{
		printf ("\n\nUnable to get connection record from the connection set.\n");
		FOUT;
		}

	switch (conn_ptr->atm_conn_handle->conn_type)
		{
		case AtmC_Conn_Type_Unknown:
			printf ("Unknown Connection type: ");
			break;
		case AtmC_Conn_Type_SVC:
			printf ("SVC : ");
			break;
		case AtmC_Conn_Type_SVP:
			printf ("SVP : ");
			break;
		case AtmC_Conn_Type_PVC:	
			printf ("PVC : ");
			break;
		case AtmC_Conn_Type_PVP:
			printf ("PVP : ");	
			break;
		case AtmC_Conn_Type_SPVC:	
			printf ("SPVC : ");
			break;
		case AtmC_Conn_Type_SPVP:
			printf ("SPVP : ");
			break;
		}

	printf ("\tdest address (%d)\n", conn_ptr->dest_addr);
	printf ("\tdest minor port (%d)\n", conn_ptr->atm_conn_handle->remote_minor_port);
	printf ("\tTraffic characteristics (%s)\n", conn_ptr->atm_conn_handle->out_char_desc_ptr->name);
	printf ("\testablished (%d)\n", conn_ptr->established);
	printf ("\tconnection ref: (%d)\n", conn_ptr->conn_ref);
	printf ("\tneeds_to_be_reestablished: (%d)\n", conn_ptr->needs_to_be_reestablished);
	printf ("\tTo be Released on Establishment: (%d)\n", conn_ptr->to_be_released);		
	printf ("\tPVC (%d)\n", conn_ptr->pvc_connection);
	printf ("\tpkt queue size (%d)\n",
		op_prg_list_size (conn_ptr->packet_queue));
	printf ("\n");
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
	void ams_ipif_v4 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_ipif_v4_init (int * init_block_ptr);
	void _op_ams_ipif_v4_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_ipif_v4_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_ipif_v4_alloc (VosT_Obtype, int);
	void _op_ams_ipif_v4_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_ipif_v4 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_ipif_v4 ());

		{
		/* Temporary Variables */
		Ici*					iciptr = OPC_NIL;
		Ici*					ipif_handle_iciptr = OPC_NIL;
		int						dest_addr = -1;
		int						conn_type = -1;
		Boolean					bgutil_svc = OPC_FALSE;
			
		AmsT_Ipif_Conn*			conn_ptr = OPC_NIL;
		AtmT_Connection_Handle	atm_connection_handle = AMSC_CONN_HANDLE_NIL;
		AmsT_Ipif_Pk_Struc*		pk_struc_copy = OPC_NIL;
		
		int						primitive = -1;
		int						conn_ref = -1;
		
		/* Interrupt type and code for transition evaluation	*/
		int						intrpt_type = OPC_INT_UNDEF;
		int						intrpt_code = OPC_INT_UNDEF;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_ipif_v4")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "WAIT", state0_enter_exec, "ams_ipif_v4 [WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [WAIT enter execs]", state0_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_ipif_v4")


			/** state (WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "WAIT", "ams_ipif_v4 [WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [WAIT exit execs]", state0_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				
				if (SIGNAL)
					{
					/* This is an interface signal from the AAL.	*/
					iciptr = op_intrpt_ici ();
					if (iciptr == OPC_NIL ||
						op_ici_attr_get (iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get signal primitive from ICI.", OPC_NIL, OPC_NIL);
						}
					}
				
				
					
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [WAIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_TEST_COND (ESTAB)
			FSM_TEST_COND (TERMIN || RELEASE)
			FSM_TEST_COND (CALL_END)
			FSM_TEST_COND (INCOMING)
			FSM_TEST_COND (ARP_CONFIGURE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("WAIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ARRIVAL", "", "WAIT", "ARRIVAL", "tr_18", "ams_ipif_v4 [WAIT -> ARRIVAL : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "ESTAB", "", "WAIT", "ESTAB", "tr_19", "ams_ipif_v4 [WAIT -> ESTAB : ESTAB / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "TERMIN || RELEASE", "", "WAIT", "TERMIN", "tr_20", "ams_ipif_v4 [WAIT -> TERMIN : TERMIN || RELEASE / ]")
				FSM_CASE_TRANSIT (3, 6, state6_enter_exec, ;, "CALL_END", "", "WAIT", "END", "tr_28", "ams_ipif_v4 [WAIT -> END : CALL_END / ]")
				FSM_CASE_TRANSIT (4, 7, state7_enter_exec, ;, "INCOMING", "", "WAIT", "INCOMING", "tr_30", "ams_ipif_v4 [WAIT -> INCOMING : INCOMING / ]")
				FSM_CASE_TRANSIT (5, 13, state13_enter_exec, ;, "ARP_CONFIGURE", "", "WAIT", "arp_config_2", "tr_35", "ams_ipif_v4 [WAIT -> arp_config_2 : ARP_CONFIGURE / ]")
				FSM_CASE_TRANSIT (6, 4, state4_enter_exec, ;, "default", "", "WAIT", "ERROR", "tr_25", "ams_ipif_v4 [WAIT -> ERROR : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ARRIVAL) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "ARRIVAL", state1_enter_exec, "ams_ipif_v4 [ARRIVAL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ARRIVAL enter execs]", state1_enter_exec)
				{
				/* An IP packet has arrived.										*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, OPC_NIL);
					}
				
				/* Initialize the members of pk_struct.								*/
				pk_struc.pkptr = OPC_NIL;
				pk_struc.iciptr = OPC_NIL;
				
				/* Store the packet in a Pk Struc and send it to the connection.	*/
				/* If necessary, establish the connection.							*/
				pk_struc.pkptr = op_pk_get (op_intrpt_strm ());
				if (pk_struc.pkptr == OPC_NIL)
					ams_ipif_error ("Unable to get packet from input stream.", OPC_NIL, OPC_NIL);
				
				/* ICI is checked for validity in ams_ipif_packet_arrival_handle (). */
				pk_struc.iciptr = op_intrpt_ici ();
				pk_struc.instrm = op_intrpt_strm ();
				
				/* Process the packet based on whether it came from IP or AAL.		 */	 
				ams_ipif_packet_arrival_handle ();
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (ARRIVAL) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "ARRIVAL", "ams_ipif_v4 [ARRIVAL exit execs]")


			/** state (ARRIVAL) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "ARRIVAL", "WAIT", "tr_21", "ams_ipif_v4 [ARRIVAL -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (ESTAB) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "ESTAB", state2_enter_exec, "ams_ipif_v4 [ESTAB enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ESTAB enter execs]", state2_enter_exec)
				{
				/* A connection has been established (for now this  */
				/* is indicated by a remote interrupt and the ICI 	*/
				/* specifies the connection dest addr.)				*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received AAL ESTABLISH Confirm signal.", OPC_NIL);
					}
				
				/* Obtain the ICIs which contain the dest_addr. */
				iciptr = op_intrpt_ici ();
				if (iciptr == OPC_NIL ||
					op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
					{
					ams_ipif_error ("Unable to get upper layer handle or destination address from ICI.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Get the ipif ICI from the connection handle	*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, &ipif_handle_iciptr);
				
				if (ipif_handle_iciptr == OPC_NIL ||
					op_ici_attr_get (ipif_handle_iciptr, "dest addr", &dest_addr) == OPC_COMPCODE_FAILURE ||
					op_ici_attr_get (ipif_handle_iciptr, "connection reference", &conn_ref) == OPC_COMPCODE_FAILURE)
					{
					ams_ipif_error ("Unable to get upper layer handle or destination address from ICI.", 
									OPC_NIL, OPC_NIL);
					}
				
				/* Find the connection in the connection set. */
				conn_ptr = ams_ipif_conn_find_ref (conn_ref, OPC_FALSE);
				
				/* If it is found, perform establishment operations. */
				if ((conn_ptr != OPC_NIL) && (conn_ptr->to_be_released == OPC_FALSE))
					{
					if (LTRACE_ACTIVE)
						{
						char	str0[512];
						sprintf (str0, "Destination address (%d).", conn_ptr->dest_addr);
						op_prg_odb_print_minor (str0, "Connection established.", OPC_NIL);
						}
					
					/* Set the ATM Connection handle in the conn_ptr	*/
					conn_ptr->atm_conn_handle = atm_connection_handle;
					conn_ptr->established = AMSC_IPIF_CONNECTED;
					
					/* Release the packets that have queued so far. */
					ams_ipif_conn_packets_send (conn_ptr);
					}
				
				else if ((conn_ptr != OPC_NIL) && (conn_ptr->to_be_released == OPC_TRUE))
					{
					/* Set the ATM Connection handle in the conn_ptr	*/
					conn_ptr->atm_conn_handle = atm_connection_handle;
					conn_ptr->established = AMSC_IPIF_CONNECTED;
					
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("Releasing connection.", OPC_NIL, OPC_NIL);
						}
					
					/* Check if the connection should be released. This	*/
					/* could be the case that two parallel connections	*/
					/* were setup between the destinations.				*/
					op_intrpt_schedule_call (op_sim_time (), conn_ref, 
						ams_ipif_connection_release_req, conn_ptr);
					}
					
				else
					{
					ams_ipif_error ("In enter executives of state (ESTAB), connection doesn't exist.",
						OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (ESTAB) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "ESTAB", "ams_ipif_v4 [ESTAB exit execs]")


			/** state (ESTAB) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "ESTAB", "WAIT", "tr_22", "ams_ipif_v4 [ESTAB -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (TERMIN) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "TERMIN", state3_enter_exec, "ams_ipif_v4 [TERMIN enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [TERMIN enter execs]", state3_enter_exec)
				{
				if (TERMIN)
					{
					/* An inactivity timer has gone off; delete the 		*/
					/* corresponding connection. The connection reference is*/
					/* sepcified by the interrupt code.						*/
					conn_ref = op_intrpt_code ();
					
					if (LTRACE_ACTIVE)
						{
						char	str0[512];
						sprintf (str0, "Connection ID (%d).", conn_ref);
						op_prg_odb_print_major (pid_string, "Connection timed out.", str0, OPC_NIL);
						}
				
					/* Send a RELEASE Request to Call Control */
					ams_ipif_connection_release_req (OPC_NIL, conn_ref);
					}
				else if (RELEASE)
					{
					/* Received a release request from call control module,  */
					/* as an SPVX needs to be deleted.						 */
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "Received RELEASE Request for an SPVX from Call Control", OPC_NIL);
						}
					
					/* Obtain the ICI */
					iciptr = op_intrpt_ici ();
					if (iciptr == OPC_NIL ||
						op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get ATM Connection Handle from ATM_CONN_ICI ",
										OPC_NIL, OPC_NIL);
						}
				
					/* Get the ipif ICI from the connection handle	*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, &ipif_handle_iciptr);
				
					if (ipif_handle_iciptr == OPC_NIL ||
						op_ici_attr_get (ipif_handle_iciptr, "connection reference", &conn_ref) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get upper layer handle or connection reference from upper layer handle", 
										OPC_NIL, OPC_NIL);
						}
				
					/* Send a RELEASE Request to Call Control */
					ams_ipif_connection_release_req (OPC_NIL, conn_ref);	
					}
				
					
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (TERMIN) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "TERMIN", "ams_ipif_v4 [TERMIN exit execs]")


			/** state (TERMIN) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "TERMIN", "WAIT", "tr_23", "ams_ipif_v4 [TERMIN -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (ERROR) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "ERROR", state4_enter_exec, "ams_ipif_v4 [ERROR enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ERROR enter execs]", state4_enter_exec)
				{
				/* This is an invalid event.		*/
				ams_ipif_error ("Invalid interrupt received.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (ERROR) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "ERROR", "ams_ipif_v4 [ERROR exit execs]")


			/** state (ERROR) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "ERROR", "WAIT", "tr_24", "ams_ipif_v4 [ERROR -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "INIT", state5_enter_exec, "ams_ipif_v4 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [INIT enter execs]", state5_enter_exec)
				{
				/* Perform the initialization process	*/
				ams_ipif_init ();
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_ipif_v4")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "INIT", "ams_ipif_v4 [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [INIT exit execs]", state5_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				
				/* Ams_ipif expects either a neighbor notification interrupt.		*/
				if (NEIGHBOR_NOTIFY)
					{
					/* This is a 'neighbor notify' signal.							*/
					if (LTRACE_ACTIVE)
						{
				    	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification.							*/
					ams_neighbor_interrupt_handle (neighbor_data_ptr, ams_ipif_nbr_intrpt_proc, OPC_NIL);
				
					/* Send neighbor notification to the AAL.			*/
					if (call_control_module_id != OPC_OBJID_NULL)
						{
						/* Notify the AAL module of this module's AMS type. 	*/
						/* Other modules, such as an IP router module, are not	*/
						/* notified, since they do not use the neighbor notify	*/
						/* interface created for the AMS models.				*/ 
						ams_neighbor_notify_single (call_control_module_id, AMSC_MTYPE_ATM_CLIENT);
				
						/* Register the call control module id	*/
						oms_pr_attr_set (own_process_record_handle, 
							"nbr_call_control_module", OMSC_PR_OBJID, call_control_module_id, 
							OPC_NIL);
				
						/* Deal with the packets queued in the 'packet_list'.	*/
						while (op_prg_list_size (packet_list) > 0)
							{
							pk_struc_copy = (AmsT_Ipif_Pk_Struc*) op_prg_list_remove (packet_list, OPC_LISTPOS_HEAD);
							if (pk_struc_copy != OPC_NIL) 
								{
								pk_struc.pkptr = pk_struc_copy->pkptr;
								pk_struc.iciptr = pk_struc_copy->iciptr;
								pk_struc.instrm = pk_struc_copy->instrm;
								
								ams_mem_free (pk_struc_copy);
							
								if (pk_struc.pkptr != OPC_NIL)
									ams_ipif_packet_arrival_handle ();
								}
							}
						}
					else
						{
						ams_ipif_error ("In exit executives of state (config), invalid neighbor notification received.",
							OPC_NIL, OPC_NIL);
						}
					}
				else if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* This is a packet.								*/
					/* At time zero, only packets from the upper layer	*/
					/* can arrive.										*/
					/* Store this packet and the relevant event			*/
					/* information in a Pk Struc, and queue this Pk		*/
					/* Struc.											*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "Received packet.", 
							"Queueing the packet until neighbor notification is complete.", OPC_NIL);
						}
				
					pk_struc_copy = (AmsT_Ipif_Pk_Struc*) ams_mem_alloc (sizeof (AmsT_Ipif_Pk_Struc));
				
					pk_struc_copy->pkptr = op_pk_get (op_intrpt_strm ());
					if (pk_struc_copy->pkptr == OPC_NIL)
						ams_ipif_error ("Unable to get packet from input stream.", OPC_NIL, OPC_NIL);
					pk_struc_copy->iciptr = op_intrpt_ici ();
					pk_struc_copy->instrm = op_intrpt_strm ();
					
					op_prg_list_insert (packet_list, pk_struc_copy, OPC_LISTPOS_TAIL);
					}
				else
					{
					ams_ipif_error ("In exit executives of state (config), invalid interrupt received.",
						OPC_NIL, OPC_NIL);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [INIT trans conditions]", state5_trans_conds)
			FSM_INIT_COND (NEIGHBOR_NOTIFY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "NEIGHBOR_NOTIFY", "", "INIT", "cc_sync", "tr_26", "ams_ipif_v4 [INIT -> cc_sync : NEIGHBOR_NOTIFY / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "default", "", "INIT", "INIT", "tr_27", "ams_ipif_v4 [INIT -> INIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (END) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "END", state6_enter_exec, "ams_ipif_v4 [END enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [END enter execs]", state6_enter_exec)
				{
				/* The connection is over.  If we need to reestablish this connection, do so.  		*/
				/* Otherwise, remove the connection structure from our connection set.				*/
				
				if (LTRACE_ACTIVE)
					{
					if (primitive == AMSC_RELEASE_Ind)
						{
						op_prg_odb_print_major (pid_string, "Received RELEASE Indication signal.", 
							"Connection terminated.", OPC_NIL);
						}
					else if (primitive == AMSC_RELEASE_Con)
						{
						op_prg_odb_print_major (pid_string, "Received RELEASE Confirm signal.", 
							"Connection terminated.", OPC_NIL);
						}
					}
				
				if (primitive == AMSC_RELEASE_Con)
					{
					/* Obtain the ICIs which contain the dest_addr. */
					iciptr = op_intrpt_ici ();
					if (iciptr == OPC_NIL ||
						op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get ATM Connection handle from interface ICI.",
							OPC_NIL, OPC_NIL);
						}
					
					/* retrieve the ipif connection handle				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, &ipif_handle_iciptr);
					
					if (ipif_handle_iciptr == OPC_NIL ||
						op_ici_attr_get (ipif_handle_iciptr, "connection reference", &conn_ref) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to connection reference from ipif ICI.",
									OPC_NIL, OPC_NIL);
						}
				
					/* Search for the connection based on connection reference, but do not remove if found. */
					conn_ptr = ams_ipif_conn_find_ref (conn_ref, OPC_FALSE);
					
					if (conn_ptr == OPC_NIL)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("No connection found corresponding to this Release Confirmation.", OPC_NIL);
							}
						}
					else
						{
						if (conn_ptr->needs_to_be_reestablished == OPC_TRUE)
							{
							/* We have a release confirmation for a connection we planned on reopening. */
							/* Re-use the connection pointer to open a new connection with the correct 	*/
							/* connection class. 														*/
							if (LTRACE_ACTIVE)
								{
								op_prg_odb_print_minor ("This connection needs to be reestablished.", OPC_NIL);
								}
							
							/* Check if this is a connection carrying background traffic. If yes, set 	*/
							/* the bgutil_svc flag. 													*/
							if (ams_ipif_bgutil_check (conn_ptr->atm_conn_handle->out_char_desc_ptr->name))
								bgutil_svc = OPC_TRUE;
							
							ams_ipif_conn_open (conn_ptr->dest_addr, conn_ptr->local_minor_port, OPC_TRUE, conn_ptr,
								AMSC_IPIF_TIMER_START, conn_ptr->atm_conn_handle, OPC_NIL, OPC_NIL, bgutil_svc);
							}
						else
							{
							/* Delete this connection. */
							ams_ipif_conn_delete_ref (conn_ref);
							}
						}
					}
				
				else if (primitive == AMSC_RELEASE_Ind)
					{
					/* Obtain the ICIs which contain the connection reference. */
					iciptr = op_intrpt_ici ();
					if (iciptr == OPC_NIL ||
						op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get ATM Connection handle from interface ICI.",
							OPC_NIL, OPC_NIL);
						}
					
					/* Get the connection type of this connection	*/
				 	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE,&conn_type);
				
					/* retrieve the ipif connection handle				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, &ipif_handle_iciptr);
				
					/* This may be a RELEASE Indication for a connection that	*/
					/* was never established at the application (i.e., IPIF)	*/
					/* layer.  This will be a case if the "upper layer handle"	*/
					/* passed in the ICI from the lower (i.e., AAL) layer is	*/
					/* unset (i.e., OPC_NIL).  If the RELEASE Indication is for	*/
					/* a connection that was never set, then do not attempt to	*/
					/* delete any references from the connection table.			*/
					if (ipif_handle_iciptr != OPC_NIL)
						{
						op_ici_attr_get (ipif_handle_iciptr, "connection reference", &conn_ref);
				
						/* Search for the connection based on its reference, but do not remove if found. */
						conn_ptr = ams_ipif_conn_find_ref (conn_ref, OPC_FALSE);
					
						if (conn_ptr == OPC_NIL)
							{
							if (LTRACE_ACTIVE)
								{
								op_prg_odb_print_minor ("No connection found corresponding to this Release Indication.", OPC_NIL);
								}
							}
						else
							{
							if (conn_ptr->needs_to_be_reestablished == OPC_TRUE)
								{
								/* We have a release indication for a connection we planned on reopening. 	*/
								/* Re-use the connection pointer to open a new connection with the correct 	*/
								/* connection class. 														*/
								if (LTRACE_ACTIVE)
									{
									op_prg_odb_print_minor ("This connection needs to be reestablished.", OPC_NIL);
									}
								
								/* Check if this is a connection carrying background traffic. If yes, set 	*/
								/* the bgutil_svc flag. 													*/
								ams_ipif_bgutil_check (conn_ptr->atm_conn_handle->out_char_desc_ptr->name);
							
								ams_ipif_conn_open (conn_ptr->dest_addr, conn_ptr->local_minor_port, OPC_TRUE, 
									conn_ptr, AMSC_IPIF_TIMER_START, conn_ptr->atm_conn_handle, OPC_NIL, OPC_NIL, bgutil_svc);
								}
							else
								{
								/* Delete this connection. */
								ams_ipif_conn_delete_ref (conn_ref);
								}
							}
						}
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (END) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "END", "ams_ipif_v4 [END exit execs]")


			/** state (END) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "END", "WAIT", "tr_29", "ams_ipif_v4 [END -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (INCOMING) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "INCOMING", state7_enter_exec, "ams_ipif_v4 [INCOMING enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [INCOMING enter execs]", state7_enter_exec)
				{
				/* This is a forced interrupt from the AAL.			*/
				/* The primitive is AAL ESTABLISH Indication.		*/
				/* Get the connection handle. 						*/
					if (op_ici_attr_get (iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
						{
						ams_ipif_error ("Unable to get ATM connection handle from ICI.", OPC_NIL, OPC_NIL);
						}
				/* Process the request for connection set-up.		*/
				ams_ipif_incoming_conn_setup_req_process (iciptr, atm_connection_handle);
				
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (INCOMING) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "INCOMING", "ams_ipif_v4 [INCOMING exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [INCOMING exit execs]", state7_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (INCOMING) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "INCOMING", "WAIT", "tr_31", "ams_ipif_v4 [INCOMING -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (cc_sync) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "cc_sync", state8_enter_exec, "ams_ipif_v4 [cc_sync enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [cc_sync enter execs]", state8_enter_exec)
				{
				/* Discover ATM	state information from process */
				/* registry as published by ATM Layer.		   */
				atm_state_ptr = ams_atm_state_info_get (my_id);
				
				/* Discover the SPVX connection list maintained by call control module	*/
				ams_ipif_spvx_conn_handle_list_get ();
				
				/* Schedule a self interrupt to move into the 'wait' state.				*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"ams_ipif_v4")


			/** state (cc_sync) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "cc_sync", "ams_ipif_v4 [cc_sync exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [cc_sync exit execs]", state8_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (cc_sync) transition processing **/
			FSM_TRANSIT_ONLY ((SELF_INTRPT), 9, state9_enter_exec, ;, cc_sync, "SELF_INTRPT", "", "cc_sync", "layer_sync", "tr_114", "ams_ipif_v4 [cc_sync -> layer_sync : SELF_INTRPT / ]")
				/*---------------------------------------------------------*/



			/** state (layer_sync) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "layer_sync", state9_enter_exec, "ams_ipif_v4 [layer_sync enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [layer_sync enter execs]", state9_enter_exec)
				{
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"ams_ipif_v4")


			/** state (layer_sync) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "layer_sync", "ams_ipif_v4 [layer_sync exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [layer_sync exit execs]", state9_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				
				if (atm_state_ptr->atm_address != AMSC_ATM_ADDR_INVALID)
					{
					/* Obtain the ATM address of this interface								*/
					sv_atm_address = atm_state_ptr->atm_address;
				
					/* Print some debugging information										*/
					if (LTRACE_ACTIVE)
						{
						char	str0[512];
						sprintf (str0, "Interface ATM Address (%d)", sv_atm_address);
						op_prg_odb_print_minor (str0, OPC_NIL);
						}
				
					/* Register this ATM address with the global process registry			*/
					oms_pr_attr_set (own_process_record_handle, "atm_address", OMSC_PR_INT32, sv_atm_address, OPC_NIL);
					
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (layer_sync) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [layer_sync trans conditions]", state9_trans_conds)
			FSM_INIT_COND (ATM_ADDR_RESOLVED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("layer_sync")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 11, state11_enter_exec, ;, "ATM_ADDR_RESOLVED", "", "layer_sync", "ip_sync_1", "tr_21_0", "ams_ipif_v4 [layer_sync -> ip_sync_1 : ATM_ADDR_RESOLVED / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "default", "", "layer_sync", "layer_sync", "tr_19_0", "ams_ipif_v4 [layer_sync -> layer_sync : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (arp_config_1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "arp_config_1", state10_enter_exec, "ams_ipif_v4 [arp_config_1 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [arp_config_1 enter execs]", state10_enter_exec)
				{
				/* Ipif has two stages of ARP initialization.	*/
				
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"ams_ipif_v4")


			/** state (arp_config_1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "arp_config_1", "ams_ipif_v4 [arp_config_1 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [arp_config_1 exit execs]", state10_exit_exec)
				{
				/* In the first stage, ipif registers its 		*/
				/* addresses in the global ip table (NATO).		*/
				if (OPC_COMPCODE_SUCCESS == ams_ipif_arp_configure_phase_1 ())
					op_intrpt_schedule_self (op_sim_time (), AMSC_ARP_CONFIGURE_PHASE_2);
				
				/* Store the interupt type and code				*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state10_exit_exec)


			/** state (arp_config_1) transition processing **/
			FSM_TRANSIT_ONLY ((SELF_INTRPT), 0, state0_enter_exec, ;, arp_config_1, "SELF_INTRPT", "", "arp_config_1", "WAIT", "tr_36", "ams_ipif_v4 [arp_config_1 -> WAIT : SELF_INTRPT / ]")
				/*---------------------------------------------------------*/



			/** state (ip_sync_1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "ip_sync_1", state11_enter_exec, "ams_ipif_v4 [ip_sync_1 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ip_sync_1 enter execs]", state11_enter_exec)
				{
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"ams_ipif_v4")


			/** state (ip_sync_1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "ip_sync_1", "ams_ipif_v4 [ip_sync_1 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ip_sync_1 exit execs]", state11_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state11_exit_exec)


			/** state (ip_sync_1) transition processing **/
			FSM_TRANSIT_ONLY ((SELF_INTRPT), 12, state12_enter_exec, ;, ip_sync_1, "SELF_INTRPT", "", "ip_sync_1", "ip_sync_2", "tr_32", "ams_ipif_v4 [ip_sync_1 -> ip_sync_2 : SELF_INTRPT / ]")
				/*---------------------------------------------------------*/



			/** state (ip_sync_2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (12, "ip_sync_2", state12_enter_exec, "ams_ipif_v4 [ip_sync_2 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ip_sync_2 enter execs]", state12_enter_exec)
				{
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (25,"ams_ipif_v4")


			/** state (ip_sync_2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (12, "ip_sync_2", "ams_ipif_v4 [ip_sync_2 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [ip_sync_2 exit execs]", state12_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state12_exit_exec)


			/** state (ip_sync_2) transition processing **/
			FSM_TRANSIT_ONLY ((SELF_INTRPT), 10, state10_enter_exec, ;, ip_sync_2, "SELF_INTRPT", "", "ip_sync_2", "arp_config_1", "tr_33", "ams_ipif_v4 [ip_sync_2 -> arp_config_1 : SELF_INTRPT / ]")
				/*---------------------------------------------------------*/



			/** state (arp_config_2) enter executives **/
			FSM_STATE_ENTER_FORCED (13, "arp_config_2", state13_enter_exec, "ams_ipif_v4 [arp_config_2 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [arp_config_2 enter execs]", state13_enter_exec)
				{
				
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state13_enter_exec)

			/** state (arp_config_2) exit executives **/
			FSM_STATE_EXIT_FORCED (13, "arp_config_2", "ams_ipif_v4 [arp_config_2 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_ipif_v4 [arp_config_2 exit execs]", state13_exit_exec)
				{
				/* Second stage is to find all nodes connected	*/
				/* to same Ip subnetwork(s)						*/
				ams_ipif_arp_configure_phase_2 ();
				
				
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state13_exit_exec)


			/** state (arp_config_2) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "arp_config_2", "WAIT", "tr_34", "ams_ipif_v4 [arp_config_2 -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (5,"ams_ipif_v4")
		}
	}




void
_op_ams_ipif_v4_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_ipif_v4_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		PrgT_List*			connection_hash_table_keys_lptr = OPC_NIL;
		char*				diag_dest_char = OPC_NIL;
		int					i = -1;
		AmsT_Ipif_Conn*			conn_ptr = OPC_NIL;
		
		/* Print the list of active connections. */
		
		/* Print the list of active PVX connections connected to the physical interface	*/
		if (pvx_connection_set_htable != OPC_NIL)
			{
			connection_hash_table_keys_lptr = (PrgT_List*) prg_string_hash_table_keys_get (pvx_connection_set_htable);
		
			if (connection_hash_table_keys_lptr != OPC_NIL)
				{
				if (op_prg_list_size (connection_hash_table_keys_lptr) == 0)
					printf ("There are no active PVXs connected to the physical interface.\n");
				else
					printf ("\n\n****Physical Interface PVX Connections****\n");
				
				for (i = 0; i < op_prg_list_size (connection_hash_table_keys_lptr); i++)
					{
					diag_dest_char = (char*) op_prg_list_access (connection_hash_table_keys_lptr, i);
					if (diag_dest_char != OPC_NIL)
						{
						conn_ptr = (AmsT_Ipif_Conn*) prg_string_hash_table_item_get (pvx_connection_set_htable, diag_dest_char);
						
						printf ("Connection Index (%d)\n", i);
						ams_ipif_conn_info_print (conn_ptr);
						}
					}
				}
			}
		/* Now print out the PVXs connected to Subinterfaces.	*/
		
		/* Check if there are any subinterfaces					*/
		if (0 == local_intf_ptr->phys_intf_info_ptr->num_subinterfaces)
			{
			/* There are no subinterfaces.						*/
			printf ("There are no subinterfaces under this interface\n\n");
			}
		else
			{
			int					num_subinterfaces;
			IpT_Interface_Info*	subintf_info_ptr;
		
			printf ("\n\n****Subinterface PVX Connections****\n\n");
		
			/* Loop through the subinterfaces (if any) and print	*/
			/* out information about the PVX connected to each		*/
			num_subinterfaces = ip_rte_num_subinterfaces_get (local_intf_ptr);
			for (i = 0; i < num_subinterfaces; i++);
				{
				subintf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, i);
		
				/* The minor port value associated with each		*/
				/* subinterface might not always be same as the		*/
				/* subintf_addr_index. The values will be different	*/
				/* if there are shutdown or invalid subinterfaces.	*/
				/* Print out the minor port value corresponding to 	*/
				/* each subinterface.								*/
				printf ("Subinterface: %s (Minor port = %d)\n", ip_rte_intf_name_get (subintf_info_ptr), i);
		
				/* Check if there is a PVC connected to this		*/
				/* subinterface										*/
				if (OPC_NIL == subintf_pvx_conn_ptr_array[i].conn_ptr)
					{
					/* There is no PVX connected to this subinterface	*/
					printf ("There is no PVX connected to this subinterface.\n\n");
					}
				else
					{
					ams_ipif_conn_info_print (subintf_pvx_conn_ptr_array[i].conn_ptr);
					}
				}
			}
		
		/* Print the list of active SVC connections */
		if (svc_connection_set_htable != OPC_NIL)
			{
			connection_hash_table_keys_lptr = (PrgT_List*) prg_string_hash_table_keys_get (svc_connection_set_htable);
		
			if (connection_hash_table_keys_lptr != OPC_NIL)
				{
				if (op_prg_list_size (connection_hash_table_keys_lptr) == 0)
					printf ("There are no active SVCs connected to the physical interface.\n");
				else
					printf ("\n\n****SVC Connections****\n");
				
				for (i = 0; i < op_prg_list_size (connection_hash_table_keys_lptr); i++)
					{
					diag_dest_char = (char*) op_prg_list_access (connection_hash_table_keys_lptr, i);
					if (diag_dest_char != OPC_NIL)
						{
						conn_ptr = (AmsT_Ipif_Conn*) prg_string_hash_table_item_get (svc_connection_set_htable, diag_dest_char);
						
						printf ("Connection Index (%d)\n", i);
						ams_ipif_conn_info_print (conn_ptr);
						}
					}
				}
			}
		
		/* Now print out the SVCs connected to Subinterfaces.	*/
		
		/* Check if there are any subinterfaces					*/
		if (0 != local_intf_ptr->phys_intf_info_ptr->num_subinterfaces)
			{
			int					num_subinterfaces;
			IpT_Interface_Info*	subintf_info_ptr;
		
			printf ("\n\n****Subinterface SVC Connections****\n\n");
		
			/* Loop through the subinterfaces (if any) and print	*/
			/* out information about the PVX connected to each		*/
			num_subinterfaces = ip_rte_num_subinterfaces_get (local_intf_ptr);
			for (i = 0; i < num_subinterfaces; i++);
				{
				subintf_info_ptr = ip_rte_ith_subintf_info_get (local_intf_ptr, i);
		
				/* The minor port value associated with each		*/
				/* subinterface might not always be same as the		*/
				/* subintf_addr_index. The values will be different	*/
				/* if there are shutdown or invalid subinterfaces.	*/
				/* Print out the minor port value corresponding to 	*/
				/* each subinterface.								*/
				printf ("Subinterface: %s (Minor port = %d)\n", ip_rte_intf_name_get (subintf_info_ptr), i);
		
				/* Check if there are any SVCs connected to this	*/
				/* subinterface										*/
				connection_hash_table_keys_lptr = (PrgT_List*) prg_string_hash_table_keys_get (subintf_svc_htable_ptr_array[i]);
		
				if (connection_hash_table_keys_lptr != OPC_NIL) 
					{
					if (op_prg_list_size (connection_hash_table_keys_lptr) == 0)
						printf ("There are no active SVCs connected to this subinterface.\n");
					else
						{
						for (i = 0; i < op_prg_list_size (connection_hash_table_keys_lptr); i++)
							{
							diag_dest_char = (char*) op_prg_list_access (connection_hash_table_keys_lptr, i);
							if (diag_dest_char != OPC_NIL)
								{
								conn_ptr = (AmsT_Ipif_Conn*) prg_string_hash_table_item_get (subintf_svc_htable_ptr_array[i], diag_dest_char);
						
								printf ("Connection Index (%d)\n", i);
								ams_ipif_conn_info_print (conn_ptr);
								}
							}
						}
					}
				}
			}
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (neighbor_data_ptr, ams_neighbor_desc_print_noop);
			}	
		
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_ipif_v4_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_ipif_v4_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_ipif_v4_svar function. */
#undef my_id
#undef my_node_id
#undef call_control_module_id
#undef packet_list
#undef neighbor_data_ptr
#undef to_call_control_stream_index
#undef from_call_control_stream_index
#undef to_ip_stream_index
#undef from_ip_stream_index
#undef debug_mode
#undef inactive_release_time
#undef dest_addr_info_obtained
#undef dest_addr_list_ptr
#undef global_ip_table_handle
#undef local_intf_ptr
#undef local_intf_table_index
#undef log_written
#undef sv_atm_address
#undef own_process_record_handle
#undef pvc_configuration_complete
#undef pvp_configuration_complete
#undef gbl_net_addr_htable_ptr
#undef atm_state_ptr
#undef spvx_conn_handle_lptr
#undef atm_conn_char_name_lptr
#undef connection_ref_htable
#undef pvx_connection_set_htable
#undef svc_connection_set_htable
#undef old_connections_lptr
#undef subintf_pvx_conn_ptr_array
#undef subintf_svc_htable_ptr_array
#undef vc_name_htable
#undef no_svc_log_written
#undef ip_module_data_ptr
#undef svc_traf_contract_htable
#undef svc_disabled
#undef pk_struc
#undef pid_string
#undef proc_model_name

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_ipif_v4_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_ipif_v4_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_ipif_v4)",
		sizeof (ams_ipif_v4_state));
	*init_block_ptr = 10;

	FRET (obtype)
	}

VosT_Address
_op_ams_ipif_v4_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_ipif_v4_state * ptr;
	FIN_MT (_op_ams_ipif_v4_alloc (obtype))

	ptr = (ams_ipif_v4_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_ipif_v4 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_ipif_v4_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_ipif_v4_state		*prs_ptr;

	FIN_MT (_op_ams_ipif_v4_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_ipif_v4_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("call_control_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_control_module_id);
		FOUT
		}
	if (strcmp ("packet_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_list);
		FOUT
		}
	if (strcmp ("neighbor_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->neighbor_data_ptr);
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
	if (strcmp ("to_ip_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_ip_stream_index);
		FOUT
		}
	if (strcmp ("from_ip_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_ip_stream_index);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("inactive_release_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inactive_release_time);
		FOUT
		}
	if (strcmp ("dest_addr_info_obtained" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_addr_info_obtained);
		FOUT
		}
	if (strcmp ("dest_addr_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->dest_addr_list_ptr);
		FOUT
		}
	if (strcmp ("global_ip_table_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ip_table_handle);
		FOUT
		}
	if (strcmp ("local_intf_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_intf_ptr);
		FOUT
		}
	if (strcmp ("local_intf_table_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_intf_table_index);
		FOUT
		}
	if (strcmp ("log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_written);
		FOUT
		}
	if (strcmp ("sv_atm_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_atm_address);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("pvc_configuration_complete" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvc_configuration_complete);
		FOUT
		}
	if (strcmp ("pvp_configuration_complete" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvp_configuration_complete);
		FOUT
		}
	if (strcmp ("gbl_net_addr_htable_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_net_addr_htable_ptr);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("spvx_conn_handle_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_conn_handle_lptr);
		FOUT
		}
	if (strcmp ("atm_conn_char_name_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_conn_char_name_lptr);
		FOUT
		}
	if (strcmp ("connection_ref_htable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->connection_ref_htable);
		FOUT
		}
	if (strcmp ("pvx_connection_set_htable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvx_connection_set_htable);
		FOUT
		}
	if (strcmp ("svc_connection_set_htable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->svc_connection_set_htable);
		FOUT
		}
	if (strcmp ("old_connections_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->old_connections_lptr);
		FOUT
		}
	if (strcmp ("subintf_pvx_conn_ptr_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subintf_pvx_conn_ptr_array);
		FOUT
		}
	if (strcmp ("subintf_svc_htable_ptr_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subintf_svc_htable_ptr_array);
		FOUT
		}
	if (strcmp ("vc_name_htable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vc_name_htable);
		FOUT
		}
	if (strcmp ("no_svc_log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->no_svc_log_written);
		FOUT
		}
	if (strcmp ("ip_module_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_data_ptr);
		FOUT
		}
	if (strcmp ("svc_traf_contract_htable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->svc_traf_contract_htable);
		FOUT
		}
	if (strcmp ("svc_disabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->svc_disabled);
		FOUT
		}
	if (strcmp ("pk_struc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_struc);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

