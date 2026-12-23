/* PROVENANCE: the reference's own process model fddi/fddi_mac_v4.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m fddi_mac_v4 -mod_dirs C:\Users\Docker\nlgen_pr
 * (191694 bytes, 5042 lines as generated; sha256 f06174def077f70828cbef54f5179f11ea354bda556572807cd55e925a4ecf3b).
 * The installation ships this model as a .pr.m only. Manifest row: model `fddi_mac_v4` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: fddi_mac_v4.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char fddi_mac_v4_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA32 6B2AFA32 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	"fddi_addr_resolve_sup_v4.h"
#include	"fddi_notif_log_support.h"
#include 	"fddi.h"
#include	"oms_pr.h"
#include	"oms_tan.h"
#include	"oms_basetraf_ext.h"
#include	"oms_auto_addr_support.h"
#include	"oms_vlan_support.h"
#include	"bridge_header.h"
#include	"hsrp.h"

/* Include declarations of C math library functions. */
#include <math.h>

/* Define the codes related to MAC's operational mode and hub   */
/* connectivity.                                                */
typedef enum FddiT_Mac_Oper_Mode
    {
    FddiC_Mac_Shared = 0,
    FddiC_Mac_Switched,
    FddiC_Mac_Connected_To_Hub,
    FddiC_Mac_Not_Connected
    } FddiT_Mac_Oper_Mode;
 
/* Define a timer structure used to implement the	*/
/* TRT and THT timers.  The primitives defined to	*/
/* operate on these timers can be found in the		*/
/* function block of this process model.			*/

/* Scratch strings for trace statements */
static char		str0 [512], str1 [512];

/* Possible values for the frame control field. */
#define FDDI_FC_FRAME				0
#define FDDI_FC_TOKEN				1

/* Possible service classes for frames. */
#define FDDI_SVC_ASYNC				0
#define FDDI_SVC_SYNC				1

/* Input stream indices. */
#define FDDI_PHY_STRM_IN			0  

/* Output stream indices. */
#define FDDI_PHY_STRM_OUT			0  

/* Token classes. */
#define FDDI_TK_NONRESTRICTED		0
#define FDDI_TK_RESTRICTED			1

/* define subqueue classes */
#define FDDI_SUBQ_BOTH				0
#define FDDI_SUBQ_ASYNC				0
#define FDDI_SUBQ_SYNC				1

/* Ring constants. */
#define FDDI_TX_RATE				1.0e+08
#define FDDI_SA_SCAN_TIME			28.0e-08

/* Token transmission time: based on 6 symbols plus 16 symbols of preamble. */
#define FDDIC_TOKEN_TX_TIME			88.0e-08

/* Constant that specifies that the VLAN ID is not 	*/
/* set.												*/
#define TAG_IS_NOT_SET				-5

/* "fddi_tk_unblock ()" function uses the following	*/
/* constant to calculate elapsed hop count since	*/
/* the time a token was last passed in the FDDI		*/
/* ring. The constant helps in ensuring that an		*/
/* integer value does not overflow due to a large	*/
/* double value.									*/
/* (Note that 2147483647 corresponds to "2^31 - 1")	*/	
#define	FDDIC_DBL_MAX_INT_VALUE		(double) (2147483647)

/* Codes used to differentiate remote interrupts. */
#define FDDIC_TRT_EXPIRE			0
#define FDDIC_TK_INJECT				1

#define	FDDIC_BROADCAST_ADDR		-1
#define BRIDGE_BROADCAST_ADDR		-2
#define PVST_BPE_MCAST_ADDR			-4

/* Symbolic expressions used on transition	*/
/* conditions and in executive statements.	*/
#define	UNCONNECTED		(mac_operational_mode == FddiC_Mac_Not_Connected)
#define	SHARED_MODE		(mac_operational_mode == FddiC_Mac_Shared)
#define	SWITCHED_MODE	(mac_operational_mode == FddiC_Mac_Switched)

#define TRT_EXPIRE      (intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == FDDIC_TRT_EXPIRE)

#define TK_RECEIVED		(phy_arrival && frame_control == FDDI_FC_TOKEN)

#define RC_FRAME		(phy_arrival && frame_control == FDDI_FC_FRAME)

#define FRAME_ARRIVAL   (intrpt_type == OPC_INTRPT_STRM && ((intrpt_strm == strm_from_higher_layer) || (intrpt_strm == strm_from_ipx))) 

#define STRIP			(my_address == src_addr)

#define	FORWARD			((dest_addr == my_address) || (promiscuous == OPC_TRUE) || \
						((promiscuous == OPC_TRUE) && (dest_addr == BRIDGE_BROADCAST_ADDR)) || \
						(dest_addr == FDDIC_BROADCAST_ADDR))

#define SELF_PACKET		((mac_id == my_objid) && (dest_addr != my_address) && \
						(dest_addr != FDDIC_BROADCAST_ADDR))

#define	REPEAT			(dest_addr != my_address) || (efficient_strip == OPC_FALSE)

#define SELF_NOTIFICATION (intrpt_type == OPC_INTRPT_SELF)

/* This code is used to indicate that a packet transmission ended	*/
/* and that the higher layer (if bridge) needs to be notified.)		*/
#define		FddiC_Txn_Status_Notify		-99

/* Code to indicate that a transmisison has ended -- used when the	*/
/* FDDI MAC is operating in the switched mode.						*/
#define		FddiC_Tx_End				-100
#define		FddiC_Reception_End_Notify	-101

/* Declare the operative TTRT value 'T_Opr' which is the final		*/
/* negotiated value of TTRT.  This value is shared by all stations	*/
/* on a ring so that all agree on its value.						*/
#define		Fddi_T_Opr					(fddi_attrs_ptr->fddi_t_opr)		

/* This flag indicates that the negotiation for the final TTRT	*/
/* has not yet begun.  It is statically initialized here, and	*/
/* is reset by the first station which modifies T_Opr.			*/
/* Initialize to 1 for all rings.								*/
#define		Fddi_Claim_Start			(fddi_attrs_ptr->fddi_claim_start)

/* Declare station latency parameters.							*/
/* These are true globals, so they do not need to be arrays.	*/
/* Initialize these variables to invalid values so that we do	*/
/* not read these in multiple times.							*/
#define		FDDIC_ST_LATENCY_INVALID	-1.0	
static double		Fddi_St_Latency = FDDIC_ST_LATENCY_INVALID;

#define		FDDIC_PROP_DELAY_INVALID	-1.0
static double		Fddi_Prop_Delay = FDDIC_PROP_DELAY_INVALID;

/* Declare globals for Token and Transmission Acceleration mechaninsm	*/
/* Hop delay, token and transmission acceleration are true globals.		*/
double		Fddi_Tk_Hop_Delay;
int			Fddi_Tk_Accelerate = 1;

/* These are actually values shared by all nodes on a ring,	*/
/* so they must be defined as arrays.						*/
#define		Fddi_Tk_Block_Base_Time		(fddi_attrs_ptr->fddi_tk_block_base_time)

#define		Fddi_Tk_Block_Base_Station	(fddi_attrs_ptr->fddi_tk_block_base_station)

#define		Fddi_Tk_Blocked				(fddi_attrs_ptr->fddi_tk_blocked)

#define		Fddi_Min_Station			(fddi_attrs_ptr->fddi_min_station)

#define		Fddi_Num_Stations			(fddi_attrs_ptr->fddi_num_stations)

#define		Fddi_Num_Registered			(fddi_attrs_ptr->fddi_num_registered)

#define		Fddi_Address_Table			(fddi_attrs_ptr->fddi_address_table)

/* Station addresses may begin at any integer value; however for the		*/
/* arrays that are indexed by station address, a normalization is 			*/
/* defined by shifting the addresses into the range [0, num_stations-1].	*/
/* The following two macros are used to convert to and from normalized		*/
/* address form.															*/
#define FDDI_ADDR_NORM(a)		(a - Fddi_Min_Station)
#define FDDI_ADDR_DENORM(a)		(a + Fddi_Min_Station)

/* Event handles for the TRT are maintained at a global level to 	*/
/* allow token acceleration mechanism to adjust these as necessary 	*/
/* when blocking and reinjecting the token. TRT_handle simply 		*/
/* represents the TRT for the local MAC								*/
#define		Fddi_Trt_Handle				(fddi_attrs_ptr->fddi_trt_handle)
#define 	TRT_handle					Fddi_Trt_Handle[FDDI_ADDR_NORM ((int) my_address)]

/* Similarly, the TRT data structure is maintained on a global level. */
#define 		Fddi_Trt					(fddi_attrs_ptr->fddi_trt)
#define 		TRT							Fddi_Trt[FDDI_ADDR_NORM ((int) my_address)]

/* Registers to record the expiration time of each TRT when token is blocked. */
#define 	Fddi_Trt_Exp_Time			(fddi_attrs_ptr->fddi_trt_exp_time)

/* the 'Late_Ct' flag is declared on a global level so that it can be 	*/
/* set at the time where the token is injected back into the ring. 		*/
#define		Fddi_Late_Ct				(fddi_attrs_ptr->fddi_late_ct)
#define 	Late_Ct						Fddi_Late_Ct [FDDI_ADDR_NORM ((int) my_address)]

/* Flags to indicate the reason while logging messages					*/
#define		TTRT_OUTOF_RANGE			1
#define		T_OPR_EXCEEDS_CONSTRAINT	2

/* Variables to help measure global media access dleay. */
static Boolean		mac_delay_measurement = OPC_FALSE;
static double		token_wait_start_time = 0.0;
static double		total_packets_in_system = 0.0;

/* Function block declarations. */
static void			fddi_trt_set (int station_id, double abs_time);
static void			fddi_timer_disable (FddiT_Timer * timer_ptr);
static void			fddi_timer_enable (FddiT_Timer * timer_ptr);
static int			fddi_timer_expired (FddiT_Timer * timer_ptr);
static double		fddi_timer_remaining (FddiT_Timer * timer_ptr);
static double		fddi_timer_value (FddiT_Timer * timer_ptr);
static void			fddi_timer_set_value (FddiT_Timer * timer_ptr, double value);
static void			fddi_timer_copy (FddiT_Timer * from_timer_ptr, FddiT_Timer * to_timer_ptr);
static void			fddi_timer_set (FddiT_Timer * timer_ptr, double duration);
static FddiT_Timer*	fddi_timer_create ();
static void			fddi_timer_init (FddiT_Timer * timer_ptr);
static void			fddi_station_register (OpT_Int64 address);
static void			fddi_station_address_map (Objid address, int objid);
static void			fddi_tk_register ();
static void			fddi_tk_deregister ();
static void			fddi_tk_indicate_no_data (Packet * token, OpT_Int64 address, double delay);
static void			fddi_tk_block (Packet * token, OpT_Int64 address);
static void			fddi_tk_unblock ();
static void			fddi_tk_inject (int address, double arv_time);
static void			fddi_load_frame_attrs (OpT_Int64 * dest_addr_ptr, int * svc_class_ptr, int * pri_level_ptr);
static void			fddi_mac_error (const char* msg1, const char* msg2,const char* msg3);
static void			fddi_mac_warn  (const char* msg1, const char* msg2,const char* msg3);
static Objid		fddi_get_next_node_id (Objid this_node_id, Objid* hub_node_id_ptr, Boolean* stop_traversing_ptr);
static Objid		fddi_get_next_link_id (Objid next_node_id, Objid hub_node_id);
static void			fddi_mac_load_stat_update (double bit_load);
static void			fddi_mac_thru_stat_update (double bit_thru);
static void			fddi_mac_llc_pk_accept ();
static void			fddi_mac_switched_mode_pkt_send (Packet* mac_frame_ptr);
static void			fddi_mac_send_pk_to_llc ();
static void			fddi_mac_switched_phys_pk_accept ();
static void			fddi_start_measuring_mac_delay ();
static double		fddi_stop_measuring_mac_delay ();
static int			fddi_spawn_station_offset_sim_attr_get (Boolean);
static Boolean		fddi_mac_virtual_address_check (HsrpT_Mac_Address dest_mac_addr);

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
	int	                    		ring_id                                         ;	/* Ring ID for this station. */
	FddiT_Timer*	           		THT                                             ;	/* Timer-Related state variables */
	double	                 		T_Req                                           ;
	double	                 		T_Pri [8]                                       ;	/* Priority indirection table mapping integer */
	                        		                                                	/* priority classes to THT thresholds.        */
	Objid	                  		my_objid                                        ;	/* Initialization and Identification */
	int	                    		spawn_token                                     ;
	OpT_Int64	              		my_address                                      ;
	FddiT_Mac_Oper_Mode	    		mac_operational_mode                            ;
	Packet*	                		tk_pkptr                                        ;	/* Packet representing token */
	double	                 		sync_bandwidth                                  ;	/* Synchronous Bandwidth Allocation */
	double	                 		sync_pc                                         ;
	int	                    		restricted                                      ;	/* Restricted Token Mode Variables */
	OpT_Int64	              		res_peer                                        ;
	int	                    		tk_registered                                   ;	/* Token Acceleration. */
	Ici*	                   		to_llc_ici_ptr                                  ;	/* Interface to LLC */
	int	                    		tk_trace_on                                     ;	/* Tracing (not part of state but making it an SV */
	                        		                                                	/* allows it to be used in the FB).               */
	int	                    		promiscuous                                     ;	/* Flags for promiscuous and encapsulation modes */
	int	                    		separate_sync_queueing                          ;	/* Number of subqueues to use (1 or 2).  When           */
	                        		                                                	/* separate_sync_queueing is enabled, asynchronous      */
	                        		                                                	/* frames are queued up in subqueue 0 and synchronous   */
	                        		                                                	/* frames are queued up in subqueue 1.  When            */
	                        		                                                	/* separate_sync_queueing is disabled, both synchronous */
	                        		                                                	/* and asynchronous frames are queued up in subqueue 0. */
	FddiT_Ring_Attrs*	      		fddi_attrs_ptr                                  ;
	Stathandle	             		packet_load_handle                              ;
	Stathandle	             		bit_load_handle                                 ;
	Stathandle	             		packet_sec_load_handle                          ;
	Stathandle	             		bit_sec_load_handle                             ;
	Stathandle	             		packet_thru_handle                              ;
	Stathandle	             		bit_thru_handle                                 ;
	Stathandle	             		packet_sec_thru_handle                          ;
	Stathandle	             		bit_sec_thru_handle                             ;
	Stathandle	             		ete_handle                                      ;
	Stathandle	             		global_ete_handle                               ;
	Boolean	                		efficient_strip                                 ;
	Objid	                  		dest_mac_objid                                  ;
	int	                    		dest_strm_index                                 ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	double	                 		txn_channel_idle_time                           ;	/* Time at which channel becomes free -- used in switched mode. */
	double	                 		last_transmission                               ;
	Boolean	                		mac_is_bridge_port                              ;	/* Variable to indicate if the MAC is part of a bridge node. */
	List*	                  		fddi_frame_list_ptr                             ;
	Boolean	                		t_opr_value_changed                             ;	/* Flag to indicate that T_Opr value is changed to the minimum */
	                        		                                                	/* of Requested TTRT.                                          */
	double	                 		total_sync_bandwidth                            ;	/* Sum of synchronous bandwidth allocations to the nodes */
	                        		                                                	/* connected to the ring                                 */
	Stathandle	             		mac_delay_gstathandle                           ;
	int	                    		strm_to_higher_layer                            ;	/* Stream indices to and from the higher layer */
	int	                    		strm_from_higher_layer                          ;
	int	                    		strm_to_ipx                                     ;	/* Stream indices to and from the IPX stack */
	int	                    		strm_from_ipx                                   ;
	Objid	                  		own_node_objid                                  ;	/* Node Object Identifier */
	Boolean	                		mac_port_of_a_gateway_node                      ;	/* Flag to indicate whether the node is a gateway. */
	List*	                  		ring_mod_objid_list                             ;	/* List of the module object IDs of the stations that are a */
	                        		                                                	/* part of the ring, to which also this station belongs.    */
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Handle to the network-wide station address pool for all */
	                        		                                                	/* layer-2 technologies.                                   */
	Sbhandle	               		reassembly_buffer                               ;	/* Reassembly buffer for packet segments that were segmented */
	                        		                                                	/* by the multi-protocol switch                              */
	Objid	                  		mac_comp_objid                                  ;	/* A compound variable to store all ethernet mac parameters */
	                        		                                                	/* pertaining to one fddi interface                         */
	Objid	                  		mac_attr_objid                                  ;	/* The objid that corresponds to fddi mac parameters */
	HsrpT_Info*	            		hsrp_info_ptr                                   ;
	} fddi_mac_v4_state;

#define ring_id                 		op_sv_ptr->ring_id
#define THT                     		op_sv_ptr->THT
#define T_Req                   		op_sv_ptr->T_Req
#define T_Pri                   		op_sv_ptr->T_Pri
#define my_objid                		op_sv_ptr->my_objid
#define spawn_token             		op_sv_ptr->spawn_token
#define my_address              		op_sv_ptr->my_address
#define mac_operational_mode    		op_sv_ptr->mac_operational_mode
#define tk_pkptr                		op_sv_ptr->tk_pkptr
#define sync_bandwidth          		op_sv_ptr->sync_bandwidth
#define sync_pc                 		op_sv_ptr->sync_pc
#define restricted              		op_sv_ptr->restricted
#define res_peer                		op_sv_ptr->res_peer
#define tk_registered           		op_sv_ptr->tk_registered
#define to_llc_ici_ptr          		op_sv_ptr->to_llc_ici_ptr
#define tk_trace_on             		op_sv_ptr->tk_trace_on
#define promiscuous             		op_sv_ptr->promiscuous
#define separate_sync_queueing  		op_sv_ptr->separate_sync_queueing
#define fddi_attrs_ptr          		op_sv_ptr->fddi_attrs_ptr
#define packet_load_handle      		op_sv_ptr->packet_load_handle
#define bit_load_handle         		op_sv_ptr->bit_load_handle
#define packet_sec_load_handle  		op_sv_ptr->packet_sec_load_handle
#define bit_sec_load_handle     		op_sv_ptr->bit_sec_load_handle
#define packet_thru_handle      		op_sv_ptr->packet_thru_handle
#define bit_thru_handle         		op_sv_ptr->bit_thru_handle
#define packet_sec_thru_handle  		op_sv_ptr->packet_sec_thru_handle
#define bit_sec_thru_handle     		op_sv_ptr->bit_sec_thru_handle
#define ete_handle              		op_sv_ptr->ete_handle
#define global_ete_handle       		op_sv_ptr->global_ete_handle
#define efficient_strip         		op_sv_ptr->efficient_strip
#define dest_mac_objid          		op_sv_ptr->dest_mac_objid
#define dest_strm_index         		op_sv_ptr->dest_strm_index
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define txn_channel_idle_time   		op_sv_ptr->txn_channel_idle_time
#define last_transmission       		op_sv_ptr->last_transmission
#define mac_is_bridge_port      		op_sv_ptr->mac_is_bridge_port
#define fddi_frame_list_ptr     		op_sv_ptr->fddi_frame_list_ptr
#define t_opr_value_changed     		op_sv_ptr->t_opr_value_changed
#define total_sync_bandwidth    		op_sv_ptr->total_sync_bandwidth
#define mac_delay_gstathandle   		op_sv_ptr->mac_delay_gstathandle
#define strm_to_higher_layer    		op_sv_ptr->strm_to_higher_layer
#define strm_from_higher_layer  		op_sv_ptr->strm_from_higher_layer
#define strm_to_ipx             		op_sv_ptr->strm_to_ipx
#define strm_from_ipx           		op_sv_ptr->strm_from_ipx
#define own_node_objid          		op_sv_ptr->own_node_objid
#define mac_port_of_a_gateway_node		op_sv_ptr->mac_port_of_a_gateway_node
#define ring_mod_objid_list     		op_sv_ptr->ring_mod_objid_list
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define reassembly_buffer       		op_sv_ptr->reassembly_buffer
#define mac_comp_objid          		op_sv_ptr->mac_comp_objid
#define mac_attr_objid          		op_sv_ptr->mac_attr_objid
#define hsrp_info_ptr           		op_sv_ptr->hsrp_info_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	fddi_mac_v4_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((fddi_mac_v4_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/** The procedures defined in this section serve to simplify	**/
/** the code in the main body of the process models by			**/
/** providing primitives for timer manipulation.				**/

static void
fddi_trt_set (int station_id, double abs_time)
	{
	/** Set TRT for a given station and absolute time. */
	FIN (fddi_trt_set (station_id, abs_time));
                                                                                      
	fddi_timer_set (Fddi_Trt [FDDI_ADDR_NORM (station_id)], abs_time - op_sim_time());
	Fddi_Trt_Handle [FDDI_ADDR_NORM (station_id)] =
		op_intrpt_schedule_remote (abs_time, FDDIC_TRT_EXPIRE,
			Fddi_Address_Table [FDDI_ADDR_NORM (station_id)]);

	if (op_ev_valid (Fddi_Trt_Handle [FDDI_ADDR_NORM (station_id)]) == OPC_FALSE)	
		fddi_mac_error ("Unable to schedule TRT expiration.", OPC_NIL, OPC_NIL);

	FOUT;
	}

static void
fddi_timer_disable (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_disable (timer_ptr));

	/* If the timer is already disabled, do nothing. */
	if (timer_ptr->enabled)
		{
		/* Disable the timer. */
		timer_ptr->enabled = 0;

		/* Reassign the accumulated time so far. */
		timer_ptr->accum = op_sim_time () - timer_ptr->start_time;
		}

	FOUT;
	}


static void
fddi_timer_enable (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_enable (timer_ptr));

	/* If the timer is already enabled, simply return. */
	if (!timer_ptr->enabled)
		{
		/* Reenable the timer. */
		timer_ptr->enabled = 1;

		/* Set the start time to the current time	*/
		/* less the accumulated time so far.		*/
		timer_ptr->start_time = op_sim_time () - timer_ptr->accum;
		}

	FOUT;
	}


static int
fddi_timer_expired (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_expired (timer_ptr));
	FRET (fddi_timer_remaining (timer_ptr) <= 0.0);
	}


static double
fddi_timer_remaining (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_remaining (timer_ptr));

	/* If the timer is enabled, update the accumulated time. */
	if (timer_ptr->enabled)
		{
		timer_ptr->accum = op_sim_time () - timer_ptr->start_time;
   		}

	/* Return the time remaining before expiration.		*/
	/* A non-positive value indicates an expired timer.	*/
	FRET (timer_ptr->target_accum - timer_ptr->accum);
	}


static double
fddi_timer_value (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_value (timer_ptr));

	/* If the timer is enabled, update the accumulated time. */
	if (timer_ptr->enabled)
		{
		timer_ptr->accum = op_sim_time () - timer_ptr->start_time;
   		}

	FRET (timer_ptr->accum);
	}


static void
fddi_timer_set_value (FddiT_Timer * timer_ptr, double value)
	{
	FIN (fddi_timer_set_value (timer_ptr, value));

	timer_ptr->accum = value;

	FOUT;
	}


static void
fddi_timer_copy (FddiT_Timer * from_timer_ptr, FddiT_Timer * to_timer_ptr)
	{
	FIN (fddi_timer_copy (from_timer_ptr, to_timer_ptr));

	op_prg_mem_copy (from_timer_ptr, to_timer_ptr, 
		sizeof (FddiT_Timer));

	FOUT;
	}


static void
fddi_timer_set (FddiT_Timer * timer_ptr, double duration)
	{
	FIN (fddi_timer_set (timer_ptr, duration));

	/* Clear out accumulated time. */ 
	timer_ptr->accum = 0.0;

	/* Assign the timer duration. */
	timer_ptr->target_accum = duration;

	/* Assign the current time. */
	timer_ptr->start_time = op_sim_time ();

	/* Enable the timer. */
	timer_ptr->enabled = 1;

	FOUT;
	}


static FddiT_Timer*
fddi_timer_create ()
	{
	FddiT_Timer*		timer_ptr;

	FIN (fddi_timer_create ());

	/* Allocate memory for a timer structure. */
	timer_ptr = (FddiT_Timer*) op_prg_mem_alloc (sizeof (FddiT_Timer));
	if (timer_ptr == OPC_NIL)
		{
		fddi_mac_error ("Unable to allocate timer structure.",
			OPC_NIL, OPC_NIL);
		}

	/* Initialize the timer in the disabled mode. */
	fddi_timer_init (timer_ptr);

	/* Return the timer's address. */
	FRET (timer_ptr);
	}


static void
fddi_timer_init (FddiT_Timer * timer_ptr)
	{
	FIN (fddi_timer_init (timer_ptr));

	/* The timer is initially disabled. */
	timer_ptr->enabled = 0;

	/* The accumulated time is zero. */
	timer_ptr->accum = 0.0;

	/* The target accumulated time is infinite. */
	timer_ptr->target_accum = VOSC_NA_DBL_INFINITY;

	/* The start time is now. */
	timer_ptr->start_time = op_sim_time ();

	FOUT; 
	}


static void
fddi_station_register (OpT_Int64 address)
	{
	/** Count stations and find the minimum address on the ring. **/
	FIN (fddi_station_register (address));

	/* Keep track of total number of stations on the ring. */
	Fddi_Num_Stations++;

	/* If this is the first station registration, or if this 	*/
	/* station address is the lowest seen yet, update the		*/
	/* minimum station ID. 										*/
	if (Fddi_Num_Stations == 1 || address < Fddi_Min_Station)
		Fddi_Min_Station = address;

	FOUT;
	}


static void
fddi_station_address_map (Objid address, int objid)
	{
	/** Fill an entry in the table which maps	**/
	/** station addresses to OPNET object ID's.	**/
	FIN (fddi_station_address_map (address, objid));

	Fddi_Address_Table [FDDI_ADDR_NORM (address)] = objid;

	FOUT;
	}


static int
fddi_subq_compute (void)
	{
	FIN (fddi_subq_compute (void));
	
	/* Compute the subqueue class based whether separate	*/
	/* synchronous queueing is disabled.  If disabled,		*/
	/* return FDDI_SUBQ_BOTH, which specifies that the next	*/
	/* transmitted frame will be acquired from subqueue 0.	*/
	if (separate_sync_queueing == OPC_FALSE)
		{
		FRET (FDDI_SUBQ_BOTH);
		}
	else
		{
  		/* If separate synchronous queueing is enabled, 	*/
		/* compute the subqueue from which the next frame	*/
		/* will be transmitted.								*/
		if (op_subq_stat (FDDI_SUBQ_SYNC, OPC_QSTAT_PKSIZE) > 0.0)
			{
  			/* If there are frames in synchronous subqueue,	*/
			/* transmit the next frame from the synchronous	*/
			/* subqueue.									*/
			FRET (FDDI_SUBQ_SYNC);
			}
		else
			{
			/* If no frames are present in the synchronous	*/
			/* subqueue, transmit the next frame from the	*/
			/* asynchronous subqueue.  Note: functions that	*/
			/* call fddi_subq_compute must handle the case 	*/
			/* where FDDI_SUBQ_ASYNC is returned and no 	*/
			/* frames exist in the asynchronous (or 		*/
			/* synchronous) subqueue.						*/
			FRET (FDDI_SUBQ_ASYNC);
			}
		}
	}

static void
fddi_tk_register ()
	{
	/** Register the station's intent to use the token. **/
	/** This should be done whenever an unregistered 	**/
	/** station obtains new data to transmit. 			**/
	FIN (fddi_tk_register ());

	/* Increase the number of registered stations. */
	Fddi_Num_Registered++;

	/* Start measuring service start time if no one else is measuring.  */
	fddi_start_measuring_mac_delay ();

	/* If the token is currently blocked, unblock it. */
	if (Fddi_Tk_Blocked && Fddi_Tk_Accelerate)
		{
		fddi_tk_unblock (); 
		}
         
	FOUT;
	}


static void
fddi_tk_deregister ()
	{
	/** Cancel the station's intent to use the token. 	**/
	/** This should be done whenever a registered 		**/
	/** station exhausts its transmittable data.  		**/
	FIN (fddi_tk_deregsister ());

	/* Decrease the number of registered stations. */
	Fddi_Num_Registered--;

	FOUT;
	}


static void
fddi_tk_indicate_no_data (Packet * token, OpT_Int64 address, double delay)
	{
	/** The calling station is indicating that it has captured the	**/
	/** token, but has no data to send.  If no other stations have	**/
	/** data to send either, the token may be blocked to gain		**/
	/** simulation efficiency.										**/
	FIN (fddi_tk_indicate_no_data (token, address, delay));

	if (Fddi_Num_Registered == 0 && fddi_tx_accelerate ())
		{
		fddi_tk_block (token, address);
		}	
	else
		{
	/* If the token cannot be blocked, send it into the ring. */
		if (fddi_tx_accelerate ())
			{
			op_pk_deliver_delayed (
					token,
					dest_mac_objid, 
					dest_strm_index,
					delay + Fddi_Prop_Delay);
			}
		else
			op_pk_send_delayed (token, FDDI_PHY_STRM_OUT, 
			delay + Fddi_Prop_Delay);
		}

	FOUT;
	}


static void
fddi_tk_block (Packet * token, OpT_Int64 address)  	
	{
	int				i;

	FIN (fddi_tk_block (token, address));

	/* Record the address of the blocking station and blocking time. */
	Fddi_Tk_Block_Base_Time = op_sim_time ();
	Fddi_Tk_Block_Base_Station = address;	

	if (tk_trace_on == OPC_TRUE)
		{
		sprintf (str0, "Blocking Token: station ("OPC_INT64_FMT"), time (%.9f)", 
				Fddi_Tk_Block_Base_Station, Fddi_Tk_Block_Base_Time);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* Indicate that the token is blocked. */
	Fddi_Tk_Blocked = 1;

	/* Discard the token packet; another one will	*/
	/* be created when the token is unblocked.		*/
	op_pk_destroy (token);

	/* Cancel TRT timers at all MAC interfaces; otherwise	*/
	/* these timers may continue to expire during the idle	*/
	/* period, generating unnecessary events.				*/
	if (tk_trace_on == OPC_TRUE)
		{
		sprintf (str0, "Canceling timers for (%d) stations", Fddi_Num_Stations);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	for (i = 0; i < Fddi_Num_Stations; i++)
		{
		/* Retain the time at which the TRT would have	*/
		/* expired; this is used for calculations when	*/
		/* the token is reinjected into the ring.		*/
		Fddi_Trt_Exp_Time [i] = op_ev_time (Fddi_Trt_Handle [i]);
		if (Fddi_Trt_Exp_Time [i] == OPC_TIME_INVALID)
			fddi_mac_error ("Unable to retrieve time of TRT expiration.",
				OPC_NIL, OPC_NIL);		

		/* Cancel the TRT expiration event. */
		if (op_ev_cancel (Fddi_Trt_Handle [i]) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_warn ("Unable to cancel TRT expiration event.", OPC_NIL, OPC_NIL); 
			}
		} 	

	FOUT;
	}


static void
fddi_tk_unblock ()
	{
	double			elapsed_time, first_tk_rx, last_tk_rx;
	double			tk_lap_time, next_time, current_time;
	double			dbl_num_hops, num_tk_rx;
	int				i, num_hops, next_station;

	FIN (fddi_tk_unblock ());

	/* Reset the blocking indicator. */
	Fddi_Tk_Blocked = 0;

	/* Get the current time, used for many calculations below. */
	current_time = op_sim_time ();

	if (tk_trace_on == OPC_TRUE)
		{
		sprintf (str0, "Unblocking token for ring (%d)", ring_id);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* For all stations on the ring, adjust TRT timer and Late_Ct flag. */
	for (i = 0; i < Fddi_Num_Stations; i++)
		{
		if (tk_trace_on == OPC_TRUE)
			{
			sprintf (str0, "adjusting state of station (%d)", FDDI_ADDR_DENORM (i));
			op_prg_odb_print_minor ("", str0, OPC_NIL);
			}

		/* Calculate number of hops separating station i from block base station. 	*/
		/* In special case where i is the base station, the token must run a full	*/
		/* lap before returning.													*/
		if (i != FDDI_ADDR_NORM ((int) Fddi_Tk_Block_Base_Station))
			{
			num_hops = (i - FDDI_ADDR_NORM ((int) Fddi_Tk_Block_Base_Station)) % Fddi_Num_Stations;
			if (num_hops < 0)
				num_hops = Fddi_Num_Stations + num_hops;
			}
		else
			num_hops = Fddi_Num_Stations;

		/* Calculate first time at which token would have been received by station i. 	*/
		/* Note that initial release of token from base station takes a different		*/
		/* amount of time than repeating of token by other stations. Thus, the first	*/
		/* hop is assumed, and the base time is augmented by the time required to 		*/
		/* complete it. 																*/
		first_tk_rx = Fddi_Tk_Block_Base_Time + FDDIC_TOKEN_TX_TIME + Fddi_Prop_Delay +
			(num_hops - 1) * Fddi_Tk_Hop_Delay;

		if (tk_trace_on == OPC_TRUE)
			{
			sprintf (str0, "station is (%d) hops from base", num_hops);
			sprintf (str1, "first receipt of token would be at (%.9f)", first_tk_rx);
			op_prg_odb_print_minor (str0, str1, OPC_NIL);
			}

		/* Case 1: the token would not yet have been received by station i. */
		if (first_tk_rx > current_time)
			{
			/* Case 1a: the TRT at station i would not yet have expired. */
			if (Fddi_Trt_Exp_Time [i] > current_time)
				{
				/* Late_Ct remains at its original value; only the TRT needs 	*/
				/* to be started again, with the same expiration time.			*/
				fddi_trt_set (FDDI_ADDR_DENORM (i), Fddi_Trt_Exp_Time [i]);

				if (tk_trace_on == OPC_TRUE)
					{
					sprintf (str0, "Restoring TRT to previous exp. time (%.9f)", Fddi_Trt_Exp_Time [i]);
					op_prg_odb_print_minor ("Token would not be received and TRT not expired", str0, OPC_NIL);
					}
				}
			/* Case 1b: the TRT at station i would have expired. */
			else
				{
				/* Late_Ct would have been set; also the timer would have been rescheduled 	*/
				/* for an entire TTRT at the time of expiration. 							*/
				Fddi_Late_Ct [i] = 1;
				fddi_trt_set (FDDI_ADDR_DENORM (i), (Fddi_T_Opr + Fddi_Trt_Exp_Time [i]));

				if (tk_trace_on == OPC_TRUE)
					{
					sprintf (str0, "Restoring TRT to proper exp. time (%.9f)", Fddi_T_Opr + Fddi_Trt_Exp_Time [i]);
					op_prg_odb_print_minor ("Token would not be received and TRT would have expired", str0, OPC_NIL);
					}
				}
			}

		/* Case 2: the token would have been received (perhaps more than once). */
		else
			{
			/* Calculate the number of times the token would have	*/
			/* been received, not including the first receipt. 		*/
			tk_lap_time = Fddi_Tk_Hop_Delay * Fddi_Num_Stations;
			num_tk_rx = floor ((current_time - first_tk_rx) / tk_lap_time); 

			/* Calculate the latest time at which the token would have been received. */
			last_tk_rx = first_tk_rx + (num_tk_rx * tk_lap_time);		

			/* Clear Late_Ct and schedule timer to expire	*/
			/* at last receipt of token plus one full TTRT. */
			Fddi_Late_Ct [i] = 0;
			fddi_trt_set (FDDI_ADDR_DENORM (i), (last_tk_rx + Fddi_T_Opr)); 			

			if (tk_trace_on == OPC_TRUE)
				{
	   			sprintf (str0, "token received (%g) times, last receipt at (%.9f)",
					num_tk_rx + 1.0, last_tk_rx);
				sprintf (str1, "Restoring TRT to proper exp. time (%.9f)",
					last_tk_rx + Fddi_T_Opr);
				op_prg_odb_print_minor ("Token would have been received; Late_Ct is cleared",
					str1, str0, OPC_NIL);
				}
			}
		}

	/* Compute the time since the token was blocked. */
	elapsed_time = current_time - Fddi_Tk_Block_Base_Time;
	
	/* Compute the number of hops completed on the ring. For the first hop 		*/
	/* the token is transmitted directly, not repeated. For all remaining 		*/
	/* hops, the delay is the station latency plus the propagation delay. 		*/
	/* Thus, the first hop is assumed, and the remaining time for additional	*/
	/* hops is computed beginning at the time where the token enters the 		*/
	/* base station's downstream neighbor. 										*/
	dbl_num_hops = 1.0 + ((elapsed_time - FDDIC_TOKEN_TX_TIME - Fddi_Prop_Delay) / Fddi_Tk_Hop_Delay);
	
	/* If the token was unblocked in less time than it would have taken to 	*/
	/* be fully transmitted by the base station, dbl_num_hops will be 		*/
	/* negative. However, 1 full hop would still be required before the 	*/
	/* token could be used, since the station had already committed to 		*/
	/* issuing the token. Thus, the actual of number of hops should never	*/
	/* be less than 1. If it is, round it to 1. 							*/
	if (dbl_num_hops < 1.0)
		dbl_num_hops = 1.0;
	else
		{
		/* In all other cases, round the number of hops up to the nearest	*/
		/* integer value. If already an integer, then leave as is. 			*/
		dbl_num_hops = ceil (dbl_num_hops);
		}

	/* Obtain an integer equivalent of dbl_num_hops. In order to get this,	*/
	/* ensure that the "double" value of "dbl_num_hops" is not larger than	*/
	/* than what an "integer" can hold.  If so, then set the "dbl_num_hops"	*/
	/* to "1.0" meaning that the token is being reused after one full hop.	*/
	num_hops = (dbl_num_hops < FDDIC_DBL_MAX_INT_VALUE) ? dbl_num_hops : 1.0;

	/* Based on the number of hops and the base station, compute	*/
	/* the next station where the token will appear.				*/
	next_station = FDDI_ADDR_DENORM ((num_hops + 
						FDDI_ADDR_NORM ((int) Fddi_Tk_Block_Base_Station)) % Fddi_Num_Stations);

	/* Compute the time at which the token will appear there. 	*/
	/* Again, assume the first hop occurred, and measure time	*/
	/* from there forward. 										*/
	next_time = Fddi_Tk_Block_Base_Time + (FDDIC_TOKEN_TX_TIME + Fddi_Prop_Delay) + 
						(dbl_num_hops - 1.0) * Fddi_Tk_Hop_Delay; 

	if (tk_trace_on == OPC_TRUE)
		{
		sprintf (str0, "Re-introducing token at station (%d), at time (%.9f)",
			 next_station, next_time);
		op_prg_odb_print_minor (str0, OPC_NIL);
		}

	/* Reinject the token at that station. */
	fddi_tk_inject (next_station, next_time);

	FOUT;
	}


static void
fddi_tk_inject (int address, double arv_time)
	{
	Evhandle		evh;

	/** Re-insert the token into the ring after an idle period. **/
	FIN (fddi_tk_inject (address, arv_time));

	/* The token is recreated and reinserted onto the ring at the	*/
	/* specified station, which is not necesssarily	the station now	*/
	/* requesting the token.  The station which will reinsert the	*/
	/* token is asked to do so by means of a remote interrupt.		*/
	evh = op_intrpt_schedule_remote (arv_time, FDDIC_TK_INJECT,
			Fddi_Address_Table [FDDI_ADDR_NORM (address)]);
	if (op_ev_valid (evh) == OPC_FALSE)
		{
		fddi_mac_error ("Unable to schedule token reinsertion request.",
			OPC_NIL, OPC_NIL);
		}

	FOUT;
	}


static void
fddi_load_frame_attrs (OpT_Int64 * dest_addr_ptr, int * svc_class_ptr, int * pri_level_ptr)
	{
	Packet*			pkptr;
	int				subq_class;

	FIN (fddi_load_frame_attrs (dest_addr_ptr, svc_class_ptr, pri_level_ptr));

	/* Remove next packet in queue. */
	/* Call the fddi_subq_compute function to determine		*/
	/* from which subqueue the next trasmitted frame will	*/
	/* be acquired.											*/
	subq_class = fddi_subq_compute ();
	pkptr = op_subq_pk_access (subq_class, OPC_QPOS_HEAD);
	if (pkptr == OPC_NIL)
		{
		fddi_mac_warn ("Unable to retrieve packet from head of queue.",
			OPC_NIL, OPC_NIL);
		FOUT;
		}		
	
	/* Extract the fields of interest. */
	if (op_pk_nfd_get_int64 (pkptr, "dest_addr", dest_addr_ptr) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_get (pkptr, "svc_class", svc_class_ptr) == OPC_COMPCODE_FAILURE)
		{
		fddi_mac_warn ("Unable to get destination address or service class from frame.",
			OPC_NIL, OPC_NIL);
		}

	/* Only read priority level if frame is asynchronous. */
	if (*svc_class_ptr == FDDI_SVC_ASYNC)
		if (op_pk_nfd_get (pkptr, "pri", pri_level_ptr) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_warn ("Unable to get priority from asynchronous frame.",
				OPC_NIL, OPC_NIL);
			}

	FOUT;	
	}


static void
fddi_mac_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/ 
	FIN (fddi_mac_error (msg0, msg1, msg2));

	op_sim_end ("Error in FDDI medium access control model (fddi_mac_v4):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
fddi_mac_warn (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print a warning message and resume. **/
	FIN (fddi_mac_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from FDDI medium access control model (fddi_mac_v4):",
		msg0, msg1, msg2, OPC_NIL);

	FOUT;
	}

static Objid
fddi_get_next_node_id (Objid this_node_id, Objid* hub_node_id_ptr, Boolean* stop_traversing_ptr)
	{
	Objid		link_id;
	Objid		next_node_rx_id;
	Objid		next_node_id;
	Objid		hub_rx_id;
	Objid		hub_tx_id;
	Objid		port_proc_id;
	Objid		hub_node_id;
	Objid		next_mac_comp_objid;
   	Objid 		next_mac_attr_objid;
    int     	proc_count;
    int     	queue_count;
	Boolean		continue_traversing = OPC_FALSE;
	int			i, j, hub_tx_connect_count;

	/** This function is used to the get the object id of the next client in	**/
	/** line on a FDDI network which might have many FDDI hubs.					**/
	/** The function will return the next connected MAC ID and will place  		**/
	/** the ID of the previously connected node (in the ring) in the as the  	**/
	/** second argument to the function.  This could be a hub, LAN, or even  	**/
	/** a MAC.                                                               	**/
	FIN	(fddi_get_next_node_id (this_node_id, hub_node_id_ptr, stop_traversing_ptr));
	
	/* Get the hub node object idenifier.	*/
	hub_node_id = *hub_node_id_ptr;

	/* Get the Objid of the link between the hub and the station.	*/
	link_id = op_topo_connect (this_node_id, hub_node_id, OPC_OBJMTYPE_LINK, 0);

	/* Get the Objid of the hub receiver the above link is connected to.	*/
	hub_rx_id = op_topo_assoc (link_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
	if (op_topo_parent (hub_rx_id) != hub_node_id)
		hub_rx_id = op_topo_assoc (link_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);

	/* In order to detect the case where the user may not have connected	*/
	/* this node to a hub:													*/
	/* a.   Determine the number of processor objects that are output		*/
	/*      associations of hub_rx_id. Presence of a processor object		*/
	/*		indicates that the neighbor is either a hub or a LAN object.	*/
	/* b.   If there are no processors, check for a queue.					*/
	/* c.   If a queue is found, this is a directly connected MAC, return	*/
	/*      this objid.														*/
	proc_count = op_topo_assoc_count (hub_rx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PROC);
	if (proc_count != 1)
		{
		/* Instead of being a hub, this may actually be a node with a mac	*/
		/* interface.  We can return this node as the next_node.			*/
		queue_count = op_topo_assoc_count (hub_rx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE);

		if (queue_count != 1)
			{
			/* This is neither a hub or LAN (proc) or mac(queue) - terminate.	*/
			fddi_mac_error ("Unable to locate neighbor node", OPC_NIL, OPC_NIL);
			}
		else
			{
			/* The next node is a directly connected MAC.	*/
			next_node_id = op_topo_parent (hub_rx_id);

			/* Because there is no actual hub in this connection, the hub ID 	*/
			/* will be changed to the original node id.  						*/
			/* This node ID will be subsequently used to find the link which	*/
			/* was used to connect to that node.								*/
			*hub_node_id_ptr = this_node_id;

			FRET (next_node_id);
			}
		}
	else
		{
		/* We must be connected to a hub or a LAN node. Get the objid of	*/
		/* the processor connected to the hub receiver						*/
		port_proc_id = op_topo_assoc (hub_rx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PROC, 0);

		/*	Check for the existence of a non-hub, non-tr_station node (for	*/
		/*	example a LAN node.) ### -- this determination can be further	*/
		/* robustified, if necessary.										*/
		if (op_ima_obj_attr_exists (port_proc_id, "MAC Parameters") == OPC_TRUE)
			{
			/* Obtain the compound attribute id of the node 				*/
			op_ima_obj_attr_get (port_proc_id, "MAC Parameters", &next_mac_comp_objid);
			next_mac_attr_objid = op_topo_child(next_mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Check for the existence of an operational mode 				*/
			if (op_ima_obj_attr_exists (next_mac_attr_objid, "Operational Mode"))
				{		
				/*	Although a weak assumption, this indicates a LAN node.		*/
				*hub_node_id_ptr = this_node_id;

				/*	Since the LAN operates in a switched mode, make sure that the	*/
				/*	calling procedure understands this, and does not try to loop	*/
				/*	through all the LAN associations to configure the ring.			*/
				*stop_traversing_ptr = OPC_TRUE;

				FRET (op_topo_parent (port_proc_id));
				}
			}
		else
			{
			/* We can now assume that a hub has been discovered.  Since hubs only   */
			/* support duplex link, we will need to obtain some more information.   */
			/* Get the objid of the hub transmitter the above link is connected to. */
			hub_tx_id = op_topo_assoc (link_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
			if (op_topo_parent (hub_tx_id) != hub_node_id)
				hub_tx_id = op_topo_assoc (link_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);

			/* Loop until a MAC module is found.	*/
			while (OPC_TRUE)
				{
				/* Obtain a count on the number of transmitters connected to this   */
				/* module.  Hubs only support duplex links so we can use this to    */
				/* our advantage.                                                   */
				hub_tx_connect_count = op_topo_assoc_count (port_proc_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
		
				/* Use the built-in association ordering to determine the next MAC  */
				/* address.  We will start by first determining where we are now    */
				/* and continuing the discovery from here.                          */
				for (i = 0; i < hub_tx_connect_count; i++)
					{
					/* Access the ith transmitter and determine if this transmitter */
					/* is the transmitter connected to the incoming link.           */
					if (hub_tx_id == op_topo_assoc (port_proc_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, i))
						{
						/* Set the index to the transmitter beyond the found        */
						/* transmitter.  This provides a place to begin the         */
						/* traversal.                                               */
						i++;
						break;
						}
					}

				/* We now know that the index i provides us a starting point.       */
				/* Since the discovery possibly starts in the middle of the set of  */
				/* possible transmitters, we need to be aware when i matches the    */
				/* count of the number of transmitters at this node, we will need   */
				/* to wrap i around (set to 0 and begin counting from 0).           */
				for (j = 0; j < hub_tx_connect_count; j++)
					{
					/* Make sure to wrap around i when we run out of index space.   */
					if (i == hub_tx_connect_count)
						i = 0;

					/* Obtain the ith transmitter object ID.                        */
					hub_tx_id = op_topo_assoc (port_proc_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, i);

					/* Check to see if there is a link connecting this transmitter  */
					/* to a remote node.  If so, obtain information about the       */
					/* remote node.                                                 */
					if (op_topo_assoc_count(hub_tx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) > 0)
						{
						/* A link exists, determine and return the object id of		*/
						/* the client at the other end.								*/
						next_node_rx_id = op_topo_assoc(hub_tx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX,0);
						next_node_id = op_topo_parent (next_node_rx_id);

						/* The discovered node may be another hub.  Recurse	*/
						/* if necessary.									*/
						if (op_topo_assoc_count (next_node_rx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE) == 0)
							{
							/* There is no queue attached to this receiver, so this	*/
							/* must be another hub. Call this function recusively.	*/
							hub_node_id = next_node_id;
							next_node_id = op_topo_parent (hub_tx_id);
							next_node_id = fddi_get_next_node_id (next_node_id, &hub_node_id, &continue_traversing);
							*hub_node_id_ptr = hub_node_id;
					
							/* A MAC has been discovered.  Return the	*/
							/* object ID associated with the MAC.		*/
							FRET (next_node_id);
							}
						else
							{
							/* A MAC has been discovered.  Return the	*/
							/* object ID associated with the MAC.		*/
							FRET (next_node_id);
							}
						}
					else
						{
						/* Continue to the next port since this port does not have  */
						/* a valid MAC at the remote end.                           */
						i++;
						}
					}
				}
			}
		}

	FRET (OPC_OBJID_INVALID);
	}

static Objid
fddi_get_next_link_id (Objid next_node_id, Objid hub_node_id)
	{
	Objid	link_id;
	
	/* This function is used to get the Objid of the link between	*/
	/* the next node and the hub. 									*/
	FIN	(get_next_link_id(next_node_id, hub_node_id))

	/* Using the Objid of the next client in line, get the Objid of	*/
	/* the link between the two. 									*/
	/* Check in both directions, as this may be a simplex link.		*/
	if (op_topo_connect_count (hub_node_id, next_node_id, OPC_OBJMTYPE_LINK) > 0)
		link_id = op_topo_connect (hub_node_id, next_node_id, OPC_OBJMTYPE_LINK, 0);
	else
		link_id = op_topo_connect (next_node_id, hub_node_id, OPC_OBJMTYPE_LINK, 0);

	FRET (link_id)
	}

static void
fddi_mac_llc_pk_accept ()
	{
	Packet*			pkptr;
	double			bit_load;
	Ici*			ici_ptr;
	int				svc_class;
	OpT_Int64		dest_addr;
	int				req_pri;
	int				req_tk_class;
	OpT_Int64		src_addr;
	Packet*			mac_frame_ptr;
	double			current_time;
	char			pk_type [255];
	int				protocol_type = -1;
	int				vid;
	OmsT_Vlan_Tag*	tag_ptr = OPC_NIL;
	OpT_Int64		vmac_addr = -1;
	
	/**	Accepts packets from the higher layers.						**/
	FIN (fddi_mac_llc_pk_accept ());

	/*	Get the packet from the incoming stream.					*/
	pkptr = op_pk_get (op_intrpt_strm ());

	/* Calculate and write statistics */
	bit_load = (double) op_pk_total_size_get (pkptr);
	fddi_mac_load_stat_update (bit_load);

	/* If frame encapsulation mode is ON, then the higher layer		*/
	/* frame needs to be encapsulated within a FDDI frame.			*/

	/* BPDU packets from the switch need to be encapsulated.	*/
	/* They are two kinds of BPDU packets: bpdu_format and		*/
	/* tcn_bpdu. Also non-fddi packets within a multi-protocol	*/
	/* switch need to be encapsulated.							*/
	op_pk_format (pkptr, pk_type);
	if (strcmp (pk_type, "fddi_mac_fr") != 0)
		{
		/* Get the associated interface control information. It carries	*/
		/* information about the incoming frame' destination.			*/
		ici_ptr = op_intrpt_ici ();
		if (ici_ptr == OPC_NIL)
			{
			fddi_mac_error ("Did not receive ICI with packet from higher layer.", OPC_NIL, OPC_NIL);
			}

		/* Extract the requested service class: synchronous or asynchronous. */
		if (op_ici_attr_exists (ici_ptr, "svc_class"))
			{
			if (op_ici_attr_get (ici_ptr, "svc_class", &svc_class) == OPC_COMPCODE_FAILURE)
				{
				fddi_mac_error ("Unable to get service class field from ICI.",
					"The field does exist, but the get call failed.", OPC_NIL);
				}
			}
		else 
			{
			svc_class = FDDI_SVC_ASYNC;
			}

		/* Extract the destination address.								*/
		if (op_ici_attr_get_int64 (ici_ptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to get destination address field from ICI.", OPC_NIL, OPC_NIL);
			}

		/* Extract the protocol type information from the ICI			*/
		if (op_ici_attr_get (ici_ptr, "protocol_type", &protocol_type) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to get protocol type field from ICI.", OPC_NIL, OPC_NIL);
			}
		
		/* Check whether the ICI associated with the stream interrupt	*/
		/* conveying any VLAN classification. If we are in a			*/
		/* bridge/switch node, then the ICI may contain a tag with VLAN	*/
		/* information. If the packet is coming from ARP then the ICI	*/
		/* may contain a valid VID indicating the packet's VLAN			*/
		/* classification.												*/
		if (op_ici_attr_exists (ici_ptr, "vlan_id") == OPC_TRUE)
			{
			/* Get the VID from the ICI.								*/
			op_ici_attr_get (ici_ptr, "vlan_id", &vid);
		
			/* If it is a valid VID create a tag that will be the		*/
			/* section of the Ethernet header and carry VLAN			*/
			/* information.												*/
			if (vid != OMSC_VLAN_NULL_VID)
				{
				tag_ptr      = oms_vlan_mac_pk_tagstruct_create ();
				tag_ptr->VID = vid;
				}
			}		
		else if (op_ici_attr_exists (ici_ptr, "vlan_tag") == OPC_TRUE)
			{
			/* Get the tag from the ICI. If the ICI doesn't contain any	*/
			/* tag then the ICI field will contain OPC_NIL.				*/
			op_ici_attr_get (ici_ptr, "vlan_tag", &tag_ptr);
			}

		/* If the frame is asynchronous, the priority and requested		*/
		/* token class parameter may be specified.						*/
		if (svc_class == FDDI_SVC_ASYNC)
			{
			/* Extract the requested priority level.					*/
			if (op_ici_attr_exists (ici_ptr, "pri"))
				{
				if (op_ici_attr_get (ici_ptr, "pri", &req_pri) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to get priority field from ICI.",
						"The field does exist, but the get call failed.", OPC_NIL);
					}
				}
			else
				{
				req_pri = 0;
				}
   	
			/* Extract the token class (restricted or non-restricted). */
			if (op_ici_attr_exists (ici_ptr, "tk_class"))
				{
				if (op_ici_attr_get (ici_ptr, "tk_class", &req_tk_class) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to get token class field from ICI.",
						"The field does exist, but the get call failed.", OPC_NIL);
					}
				}
			else
				{
				req_tk_class = FDDI_TK_NONRESTRICTED;
				}
			}

		/* Check if ICI field for Virtual MAC address is set			*/
		op_ici_attr_get_int64 (ici_ptr,  "src_mac_addr", &vmac_addr);
		
		/* If Virtual Mac address is set then use it else check for		*/
		/* other conditions												*/	
		if (vmac_addr != -1)
			{
			/* Set the source Mac address as Virtual Mac address		*/	
			src_addr = vmac_addr;
			
			/* This ICI will also contain the HSRP info. Extract	*/
			/* that information if not already available			*/
			if ((hsrp_info_ptr == OPC_NIL) && (op_ici_attr_exists (ici_ptr,  "hsrp_info")))
				op_ici_attr_get (ici_ptr,  "hsrp_info", &hsrp_info_ptr);
			}
		else 
			{			
			/* Determine the source address that will be associated	with	*/
			/* the packet. If we are operating in a switch/bridge node,		*/
			/* then we will obtain this information from the ICI.			*/
			if (mac_is_bridge_port == OPC_TRUE)
				{
				op_ici_attr_get_int64 (ici_ptr, "src_addr", &src_addr);
				}
			else
				{
				src_addr = my_address;
				}
			}

		/* Compose a FDDI mac frame from all these elements.			*/
		mac_frame_ptr = op_pk_create_fmt ("fddi_mac_fr");
		if (op_pk_nfd_set (mac_frame_ptr, "svc_class",			svc_class)	== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (mac_frame_ptr, "dest_addr",			dest_addr)	== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (mac_frame_ptr, "src_addr",			src_addr)	== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (mac_frame_ptr, "data",				pkptr)		== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID",	my_objid)	== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (mac_frame_ptr, "type",				protocol_type) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to set field in new MAC frame.", OPC_NIL, OPC_NIL);
			}
		
		/* Set the VLAN ID if valid										*/
		if (tag_ptr != OPC_NIL)
			{
			op_pk_nfd_set (mac_frame_ptr, "tag", tag_ptr, 
							oms_vlan_mac_pk_tagstruct_copy,
							oms_vlan_mac_pk_tagstruct_destroy,
							sizeof (OmsT_Vlan_Tag));
			}
		
		/* Stamp the packet. This is later used for delay calculations.	*/
		op_pk_stamp (mac_frame_ptr);

		if (svc_class == FDDI_SVC_ASYNC)
			{
			if (op_pk_nfd_set (mac_frame_ptr, "tk_class", req_tk_class) == OPC_COMPCODE_FAILURE ||
				op_pk_nfd_set (mac_frame_ptr, "pri", req_pri) == OPC_COMPCODE_FAILURE)
				{
				fddi_mac_error ("Unable to set field in new, asynchronous MAC frame.",
					OPC_NIL, OPC_NIL);
				}
			}

		/* Assign the frame control field, which in the model is used to	*/
		/* distinguish between tokens and ordinary frames on the ring.		*/
		if (op_pk_nfd_set (mac_frame_ptr, "fc", FDDI_FC_FRAME) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to set frame control field in new MAC frame.",
				OPC_NIL, OPC_NIL);
			}

		}
	else
		{
		/* No encapsulation is to be performed. Get the whole frame from	*/
		/* the stream -- this frame will be passed as is.					*/
		mac_frame_ptr = pkptr;

		/* Set the field that indicates that this MAC last sent the packet.	*/
		op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", my_objid);
		}

	/* Obtain the current simulation time.									*/
	current_time = op_sim_time ();

	/* Is the first packet in the queue? If yes, then we can directly send	*/
	/* the packet out.														*/
	if (op_q_empty () == OPC_TRUE)
		{
		if (current_time >= txn_channel_idle_time)
			{
			/* Send the packet and compute the time at which the			*/
			/* transmitter would again be free to transmit another frame.	*/
			fddi_mac_switched_mode_pkt_send (mac_frame_ptr);
			}
		else
			{
			/* Queue the current frame.										*/
			if (op_subq_pk_insert (0, mac_frame_ptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
				{
				/* Generate a log message indicating data loss due to 		*/
				/* limited buffer capacity.									*/
				fddi_notif_pkt_insertion_log_write ();

				fddi_mac_warn ("Unable to insert outgoing frame into queue.",
					"Discarding this frame and resuming.", OPC_NIL);

				op_pk_destroy (mac_frame_ptr);
				}

			/* Schedule an interupt when the channel	*/
			/* becomes idle after transmitting the		*/
			/* previous frame.							*/
			op_intrpt_schedule_self (txn_channel_idle_time, FddiC_Tx_End);
			}	
		}
	else
		{
		/* Queue the current frame.						*/
		if (op_subq_pk_insert (0, mac_frame_ptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
			{
			/* Generate a log message indicating data loss due to 		*/
			/* limited buffer capacity.									*/
			fddi_notif_pkt_insertion_log_write ();
		
			fddi_mac_warn ("Unable to insert outgoing frame into queue.",
				"Discarding this frame and resuming.", OPC_NIL);
			
			op_pk_destroy (mac_frame_ptr);
			}
		}

	FOUT;
	}


static void
fddi_mac_switched_mode_pkt_send (Packet* mac_frame_ptr)
	{
	double		pkt_size;
	double		tx_delay;
	double		tx_time;

	/**	Sends packets when MAC operates in switched mode.	**/
	/**	Accounts for the txdel_zero and propdel_zero usage	**/
	/**	in the pipeline stages. Also stores the next 		**/
	/**	available time to transmit another frame.			**/
	FIN (fddi_mac_switched_mode_pkt_send (mac_frame_pkptr));

	/* Obtain the packet size.								*/
	pkt_size = (double) op_pk_total_size_get (mac_frame_ptr);

	/* Calculate transmission delay for this frame.			*/
	tx_delay = pkt_size * (1.0/100000000.0);

	/* Calculate total time the following frame would need	*/
	/* to wait until it can be transmitted.					*/
	tx_time = tx_delay + Fddi_Prop_Delay;
	txn_channel_idle_time = op_sim_time () + tx_time;

	/* Send the packet to the physical medium. Account for	*/
	/* the fact that the pipeline stages will not compute	*/
	/* any transmission/propagation delays.					*/
	if (fddi_tx_accelerate ())
		{
		op_pk_deliver_delayed (mac_frame_ptr, dest_mac_objid, dest_strm_index, tx_time);
		}
	else
		{
		op_pk_send_delayed (mac_frame_ptr, 0, tx_time);
		}

	FOUT;
	}

static void
fddi_mac_thru_stat_update (double bit_thru)
	{
	/** The bits/sec or packets/sec statistics are recorded in		**/
	/** bits and packets, and then the OPNET statistic "capture		**/
	/** mode" is used to obtain a bucketized sum over time.			**/
	/** Record extra 0.0 data-points to enable proper computation	**/
	/** of the "sum/time" based statistics.							**/
	FIN (fddi_mac_load_stat_update (bit_thru));

	/* Record bit and bits/sec statistics.							*/
	op_stat_write (bit_thru_handle, bit_thru);
	op_stat_write (bit_sec_thru_handle, bit_thru);
	op_stat_write (bit_sec_thru_handle, 0.0);

	/* Record packet and packets/sec statistics.					*/
	op_stat_write (packet_thru_handle, 1.0);
	op_stat_write (packet_sec_thru_handle, 1.0);
	op_stat_write (packet_sec_thru_handle, 0.0);

	FOUT;
	}

static void
fddi_mac_load_stat_update (double bit_load)
	{
	/** The bits/sec or packets/sec statistics are recorded in		**/
	/** bits and packets, and then the OPNET statistic "capture		**/
	/** mode" is used to obtain a bucketized sum over time.			**/
	/** Record extra 0.0 data-points to enable proper computation	**/
	/** of the "sum/time" based statistics.							**/
	FIN (fddi_mac_load_stat_update (bit_load));

	/* Record bit and bits/sec statistics.							*/
	op_stat_write (bit_load_handle, bit_load);
	op_stat_write (bit_sec_load_handle, bit_load);
	op_stat_write (bit_sec_load_handle, 0.0);

	/* Record packet and packets/sec statistics.					*/
	op_stat_write (packet_load_handle, 1.0);
	op_stat_write (packet_sec_load_handle, 1.0);
	op_stat_write (packet_sec_load_handle, 0.0);

	FOUT;
	}

static void
fddi_mac_switched_phys_pk_accept ()
	{
	OpT_Int64			dest_addr;
	double				fddi_pk_size;
	Objid				lsmid;
	Packet*				pkptr;
	double				tx_delay = 0.0;
	Boolean				accept = OPC_FALSE;
	int					list_size;

	/**	Accepts incoming packets from the physical layer.	**/
	FIN (fddi_mac_switched_phys_pk_accept ());

	/*	Get the packet from the incoming stream.			*/
	pkptr = op_pk_get (FDDI_PHY_STRM_IN);

	/*	Obtain the source and destination address.			*/
	op_pk_nfd_get_int64 (pkptr, "dest_addr", &dest_addr);

	/* Determine the ID of the last MAC entity that sent this		*/
	/* frame. This includes relaying the frame and is therefore not	*/
	/* necessarily the same MAC that originated the frame.			*/
	op_pk_nfd_get (pkptr, "last_sent_MAC_ID", &lsmid);

	/* Determine whether or not to accept the packet. Send it up	*/
	/* to the higher layers, if destined for this node.				*/
	/* If the destination address is my address, accept it.			*/
	if (dest_addr == my_address)
		{
		accept = OPC_TRUE;
		}
	else if (fddi_mac_virtual_address_check ((HsrpT_Mac_Address)dest_addr))
		accept = OPC_TRUE;
		
	/* If in promiscuous mode and this packet was not sent by this	*/
	/* MAC, accept it.												*/
	else if ((promiscuous == OPC_TRUE) && (lsmid != my_objid))
		{
		/* If the node is a gateway, accept all packets. We suppose that this	*/
		/* router is a one-armed router. All incoming traffic from the network	*/
		/* will be accepted and sent back if the packet is destinated for the	*/
		/* same network it is coming from.										*/
		if (mac_port_of_a_gateway_node == OPC_TRUE)
			{
			/* Don't accept BPDU packets. The gateway should not return BPDU	*/
			/* packets otherwise the STA algorithm will disable the loop link.	*/
			if (dest_addr != BRIDGE_BROADCAST_ADDR)
				{
				accept = OPC_TRUE;
				}
			}

		else
			{
			accept = OPC_TRUE;
			}
		}

	/* If the packet is a broadcast packet and the packet was not	*/
	/* sent by this MAC, accept it.									*/
	if ((dest_addr == FDDIC_BROADCAST_ADDR) && (lsmid != my_objid))
		{
		accept = OPC_TRUE;
		}

	/* If this packet is not acceptable by this MAC, destroy it.	*/
	if (accept == OPC_FALSE)
		{
		op_pk_destroy (pkptr);
		}
	else
		{
		/*	The packet is acceptable. Check to see if this is the	*/
		/*	only packet in this MAC, in which case it can be		*/
		/*	serviced directly.										*/
		list_size = op_prg_list_size (fddi_frame_list_ptr);
		if (list_size == 0)
			{
			/*	This is the only packet.							*/
			fddi_pk_size = (double) op_pk_total_size_get (pkptr);

			/*	Compute its transmission delay. This is done as the	*/
			/*	pipeline stage files for FDDI compute it as zero.	*/ 
			tx_delay = fddi_pk_size / FDDI_TX_RATE;

			/*	Schedule an interrupt to indicate actual "complete"	*/
			/*	reception time.										*/
			op_intrpt_schedule_self (op_sim_time (), FddiC_Reception_End_Notify);
			}

		/*	There is another packet in reception -- insert the	*/
		/*	packet in pending reception frame list.				*/
		op_prg_list_insert (fddi_frame_list_ptr, pkptr, OPC_LISTPOS_TAIL);
		}

	FOUT;
	}

static void
fddi_mac_send_pk_to_llc ()
	{
	Packet*			pkptr;
	Packet*			data_pkptr;
	double			pk_len = 0;
	double			tx_time	= 0;
	OpT_Int64		src_addr;
	OpT_Int64		dest_addr;
	int				protocol_type = -1;
	double			ete_delay = 0.0;
	double			bit_thru;
	OmsT_Vlan_Tag*	tag_ptr;

	/**	Remove the packet from the list. Install ICI	**/
	/**	and record statistics and send the packet.		**/
	FIN (fddi_mac_send_pk_to_llc ());

	pkptr = (Packet *) op_prg_list_remove (fddi_frame_list_ptr, OPC_LISTPOS_HEAD);

	op_pk_nfd_get_int64 (pkptr, "src_addr", &src_addr);
	op_pk_nfd_get_int64 (pkptr, "dest_addr", &dest_addr);
	op_pk_nfd_get (pkptr, "type", &protocol_type);

	/*	Determine the packet size.							*/
	pk_len = (double) op_pk_total_size_get (pkptr);

	/* Since decapsulation of the frame data contents has	*/
	/* occured, the original MAC frame length is used to	*/
	/* calculate delay.										*/
	tx_time = (((double) pk_len - 0.01)) / FDDI_TX_RATE;

	/* Incoming frame should be forwarded to the LLC layer.		*/
	/* Check whether the received packet is tagged. If yes,		*/
	/* then the tag will contain VLAN classification			*/
	/* information of the packet, which we also need to pass to	*/
	/* higher layer later within the MAC indication ICI (unless	*/
	/* the MAC is operating in a bridge/switch node, since, in	*/
	/* that case, the bridge module itself will decide the VLAN	*/
	/* classification of the message either from its tag it may	*/
	/* have or from its arrival port).							*/
	if (mac_is_bridge_port == OPC_FALSE)
		{
		if (op_pk_nfd_is_set (pkptr, "tag") == OPC_TRUE)
			{
			/* The packet is tagged. Get the VLAN information	*/
			/* and insert into the ICI.							*/
			op_pk_nfd_access (pkptr, "tag", &tag_ptr);
			op_ici_attr_set (to_llc_ici_ptr, "vlan_id", tag_ptr->VID);
			}
		else
			op_ici_attr_set (to_llc_ici_ptr, "vlan_id", OMSC_VLAN_NULL_VID);
		}
	
	/* Determine if the MAC needs to perform any decapsulation	*/
	/* of the incoming frame. BPDU packets need to be			*/
	/* decapsulated before being sent to the higher layer. BPDU	*/
	/* packets are the ones which have a bridge broadcast		*/
	/* address. PVSTP BPDUs are also treated like data packets 	*/
	/* and they are	decapsulated later in the pvst_bpe process 	*/
	/* model.													*/
	if ((!mac_is_bridge_port && dest_addr != PVST_BPE_MCAST_ADDR) || 
		dest_addr == BRIDGE_BROADCAST_ADDR)
		{
		/*	Decapsulation needs to be performed.				*/
		if (op_pk_nfd_get (pkptr, "data", &data_pkptr) == OPC_COMPCODE_FAILURE || data_pkptr == OPC_NIL)
			{
			fddi_mac_error ("Unable to decapsulate data from incoming frame.", OPC_NIL, OPC_NIL);
			}

		/* If the decapsulated packet is a frame segment then place	it into	*/
		/* segmentation buffer for reassembly. If this segment completes a	*/
		/* packet then retrieve it from the SAR buffer and continue with	*/
		/* regular processing. Otherwise terminate the function since the	*/
		/* frame is not complete yet.										*/
		if (op_sar_pk_is_segment (data_pkptr) == OPC_TRUE)
			{
			op_sar_rsmbuf_seg_insert (reassembly_buffer, data_pkptr);

			/* Check whether the segment comleted a frame.					*/
			if (op_sar_rsmbuf_pk_count (reassembly_buffer) >= 1)
				{
				data_pkptr = op_sar_rsmbuf_pk_remove (reassembly_buffer);
				}
			else
				{
				/* We don't have a complete packet yet. Destroy the FDDI	*/
				/* frame and terminate the function.						*/
				op_pk_destroy (pkptr);
				FOUT;
				}
			}

		/* The source and destination address are placed in the	*/
		/* LLC's ICI before delivering the frame's contents.	*/
		if (op_ici_attr_set_int64 (to_llc_ici_ptr, "src_addr", src_addr)   == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set_int64 (to_llc_ici_ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set (to_llc_ici_ptr, "protocol_type", protocol_type) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to set source or destination address in LLC ICI.", OPC_NIL, OPC_NIL);
			}
		else
			{
			/* Install the ICI.									*/
			op_ici_install (to_llc_ici_ptr);
    		}

		/*	Record the end-to-end delay statistic.				*/
		ete_delay = (op_sim_time () - op_pk_stamp_time_get (pkptr) + tx_time);	
		op_stat_write (ete_handle, ete_delay);
		op_stat_write (global_ete_handle, ete_delay);

		/*	Record throughput statistics.						*/
		bit_thru = (double) op_pk_total_size_get (data_pkptr);
		fddi_mac_thru_stat_update (bit_thru);

		/*	Destroy the FDDI MAC frame.							*/
		op_pk_destroy (pkptr);
		}
	else
		{
		/* The source and destination address are placed in the	*/
		/* LLC's ICI before delivering the frame's contents.	*/
		if (op_ici_attr_set_int64 (to_llc_ici_ptr, "src_addr", src_addr)   == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set_int64 (to_llc_ici_ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set (to_llc_ici_ptr, "protocol_type", protocol_type) == OPC_COMPCODE_FAILURE)
			{
			fddi_mac_error ("Unable to set source or destination address in LLC ICI.", OPC_NIL, OPC_NIL);
			}
		else
			{
			/* Install the ICI.									*/
			op_ici_install (to_llc_ici_ptr);
    		}

		/*	No decapsulation required.							*/
		data_pkptr = pkptr;
		}

	/* Check the value obtained from the 'type' field of the packet.	*/
	/* Two values defined. A value of 0x800 indicates that the packet	*/
	/* should be sent to the IP network layer or a generic source, and  */
	/* a value of 0x900	indicates that the packet should be sent to the */
	/* IPX network layer. Depending on the result of the check on the   */
	/* 'type' field	the corresponding output stream index is checked to */
	/* see if this module has discovered a neighbor that accepts 		*/
	/* packets of this 'type' (note: if we are operating in a			*/
	/* bridge/switch node there is simply only one stream to higher		*/
	/* layer).															*/
	if ((mac_is_bridge_port == OPC_FALSE) && (protocol_type == 0x900))
		{
		if (strm_to_ipx != OPC_INT_UNDEF)
			{
			op_pk_send (data_pkptr, strm_to_ipx);
			}
		else
			{
			op_pk_destroy (data_pkptr);
			}
		}
	else
		{
		op_pk_send (data_pkptr, strm_to_higher_layer);
		}

	FOUT;
	}


static void
fddi_start_measuring_mac_delay ()
	{
	/** Marks the time at which a given packet in the system	**/
	/**	starts waiting for a token.								**/
	FIN (fddi_start_measuring_mac_delay ());

	if (mac_delay_measurement == OPC_FALSE)
		{
		mac_delay_measurement = OPC_TRUE;
		token_wait_start_time = op_sim_time ();
		}

	FOUT;
	}

static double
fddi_stop_measuring_mac_delay ()
	{
	double      mac_delay = 0.0;

	FIN (fddi_stop_measuring_mac_delay ());

	mac_delay_measurement = OPC_FALSE;
	mac_delay = op_sim_time () - token_wait_start_time;

	FRET (mac_delay);
	}

static int			
fddi_spawn_station_offset_sim_attr_get (Boolean trace_active)
	{
	static 	int					sim_attr_val 			= 0;
	static 	Boolean	   			val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Dynamic Routing Protocol								*/
	FIN (fddi_spawn_station_offset_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("FDDI Spawn Station Offset") ||
			! op_ima_sim_attr_get (OPC_IMA_INTEGER, "FDDI Spawn Station Offset", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: FDDI Spawn Station Offset", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End fddi_spawn_station_offset_sim_attr_get () */

static Boolean
fddi_mac_virtual_address_check (HsrpT_Mac_Address dest_mac_addr)
	{
	HsrpT_Virtual_Addr_Info*			virtual_addr_info_ptr = OPC_NIL;
	int 								index = 0;
	
	FIN (fddi_mac_virtual_address_check (<args>));
	
	/* The following code is used to obtain the handle to list 			*/
	/* of virtual address info on this interface. This handle is		*/
	/* obtained just once for first packet and then reused for all		*/
	/* other packets. Once the handle is available check is done if		*/
	/* destinations mac address is there in the virtual address list	*/
	/* and if it is active. If active then this function returns TRUE	*/
	/* else FALSE.														*/
	
	/* Check if we have HSRP info else return false						*/
	if (hsrp_info_ptr == OPC_NIL)
		FRET (OPC_FALSE);
		
	/* Check for the validity of list									*/
	if ((hsrp_info_ptr->virtual_addrs_array_ptr == OPC_NIL) || (hsrp_info_ptr->num_groups <= 0))
		FRET (OPC_FALSE);
	
	for (index = 0; index < hsrp_info_ptr->num_groups; index++)
		{
		/* Initialize Virtual address									*/
		virtual_addr_info_ptr = OPC_NIL;
		
		/* Get the next virtual address info ptr						*/
		virtual_addr_info_ptr = (HsrpT_Virtual_Addr_Info*) hsrp_info_ptr->virtual_addrs_array_ptr [index];
		
		/* Check if this is a matching valid virtual address			*/
		if ((virtual_addr_info_ptr != OPC_NIL) &&
			(virtual_addr_info_ptr->virtual_mac_address == dest_mac_addr) &&
			(virtual_addr_info_ptr->addr_active	== OPC_TRUE))
			FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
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
	void fddi_mac_v4 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_fddi_mac_v4_init (int * init_block_ptr);
	void _op_fddi_mac_v4_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_fddi_mac_v4_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_fddi_mac_v4_alloc (VosT_Obtype, int);
	void _op_fddi_mac_v4_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
fddi_mac_v4 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (fddi_mac_v4 ());

		{
		/* Temporary Variables */
		/* Packets and ICI's */
		Packet*			mac_frame_ptr;
		Packet*			pdu_ptr;
		Packet*			pkptr;
		Packet*			tmp_pkptr;
		Packet*			data_pkptr;
		Ici*			ici_ptr;
		
		/* Packet Fields and Attributes */
		int				req_pri, svc_class, req_tk_class;
		int				frame_control; 
		OpT_Int64		src_addr, dest_addr;
		int				pri_level, type;
		double			pk_len;
		OmsT_Vlan_Tag*	tag_ptr = OPC_NIL;
		
		/* Token - Related */
		int				tk_usable, res_station, tk_class;
		int				current_tk_class;
		double			accum_sync;
		
		/* Timer - Related */
		double			tx_time, accum_bandwidth;
		double			tht_value, trt_value;
		
		/* Subqueue class */
		int				subq_class;
		
		/* Miscellaneous */
		int				i, vid;
		Boolean			mode = OPC_TRUE;
		int				phy_arrival;
		int				num_frames_sent;
		double 			num_bits_sent;
		Evhandle		evh;
		List			pr_query_list;
		double			bit_thru;
		double			ete_delay;
		Boolean			neighbor_op_mode = OPC_FALSE;
		List			proc_record_handle_list;
		List			proc_record_list;
		Boolean			fddi_trace_active;
		
		/* Used to register the ring */
		int				status;
		int				lowest_addr;
		Objid			next_node_objid;
		Objid			next_mac_node_objid;
		Objid			next_link_objid;
		Objid			rx_objid;
		Objid			*mac_objid_ptr;
		Objid			tx_objid;
		Objid			mod_objid;
		Prohandle		mac_prohandle;
		char			proc_model_name[256];
		int				address;
		OmsT_Pr_Handle  proc_record_handle;
		
		/* ID of the MAC */
		int				mac_id;
		
		int				number_of_links_connected;
		Boolean			continue_traversing = OPC_FALSE;
		int				intrpt_type = -1;
		int				intrpt_strm = -1;
		int				intrpt_code = -1;
		
		/*	Strings for error messages.	*/
		char			msg0 [256];
		
		/*	Statistics collection variable.	*/
		double			bit_load = 0.0;
		
		int				fddi_pk_list_size;
		double			tx_delay;
		double			current_time;
		double			pk_size;
		char			pk_format [256];
		Objid			neighbor_mac_comp_objid;
		Objid			neighbor_mac_attr_objid;
		
		int				integer_mac_address = OMSC_AA_NO_ATTR;
		/* End of Temporary Variables */


		FSM_ENTER ("fddi_mac_v4")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED (0, "INIT", state0_enter_exec, "fddi_mac_v4 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [INIT enter execs]", state0_enter_exec)
				{
				/* Now that all stations have been counted and minimum address	*/
				/* determined (done in CLAIM state), construct a table mapping	*/
				/* addresses to MAC module object ID's.							*/
				fddi_station_address_map ((int) my_address, my_objid);
				
				/* Obtain the address										   	*/
				op_ima_obj_attr_get (mac_attr_objid, "Address", &address);
				
				/* The T_Pri [] state variable array supports priority assignments	*/
				/* on a station by station basis by establishing a correspondence	*/
				/* between integer priority levels assigned to frames and the		*/
				/* maximum values of the token holding timer (THT) which would		*/
				/* allow packets to be sent.  Eight levels are supported here, but	*/
				/* this can easily be changed by redimensioning the priority array. */
				/* By default all levels are identical here, allowing any frame to	*/
				/* use the token, so priority levels are not used by default.		*/
				for (i = 0; i < 8; i++)
					{
					T_Pri [i] = Fddi_T_Opr;
					} 
				
				/* Create the token holding timer (THT) used to restrict	*/
				/* the asynchronous bandwidth consumption of the station.	*/
				THT = fddi_timer_create ();
				
				/* Create the token rotation timer (TRT) used to measure the	*/
				/* rotations of the token, detect late tokens and initialize	*/
				/* the THT timer before asynchronous tranmsmissions.			*/
				TRT = fddi_timer_create ();
				
				/* Set the TRT timer to expire in one TTRT. */
				fddi_trt_set ((int) my_address, op_sim_time () + Fddi_T_Opr);
				
				/* Initialize the Late_Ct variable which keeps	*/
				/* track of the number of TRT expirations.		*/
				Late_Ct = 0;
				
				/* Initially the ring operates in nonrestricted mode. */
				restricted = 0;
				
				/* The 'tk_registered' variable indicates if the station	*/
				/* has registered its intent to use the token.				*/
				tk_registered = 0;
				
				/* Determine if the model is to make use of the token	*/
				/* 'acceleration' mechanism.  If not, every passing of	*/
				/* the token will be explicitly modeled, leading to a	*/
				/* large number of events being scheduled when the ring	*/
				/* is idle (i.e, no stations have data to send).		*/
				
				/* By default, the model uses token acceleration.		*/
				Fddi_Tk_Accelerate = 1;
				
				/* The following commented code is provided in case you	*/
				/* want to control the above feature at simulation run	*/
				/* time using a simulation attribute.					*/
				/* Fddi_Tk_Accelerate = 1;								*/
				/* if (op_ima_sim_attr_exists ("FDDI Sim Acceleration"))	*/
				/*	op_ima_sim_attr_get (OPC_IMA_INTEGER, "FDDI Sim Acceleration", &Fddi_Tk_Accelerate); */
				
				/* Obtain the number of subqueues to use to queue up frames. 			*/
				/* If one subqueue is specified, all frames regardless of service 		*/
				/* type (synchronous or asynchronous) will queued up in one subqueue. 	*/
				/* If two subqueues is specified, all synchronous frames will be 		*/
				/* queued up in subqueue (1) and all asynchronous frames will be 		*/
				/* queued up in subqueue (0). 											*/
				op_ima_obj_attr_get (mac_attr_objid, "Separate Synchronous Queuing", &separate_sync_queueing);
				
				/* Obtain the synchronous bandwidth assigned to this station.  It is	*/
				/* expressed as a percentage of TTRT, and then converted to seconds.	*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Synchronous Bandwidth", &sync_pc)
					== OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read process attribute (Synchronous Bandwidth).",
						OPC_NIL, OPC_NIL);
					}
				
				sync_bandwidth = sync_pc * Fddi_T_Opr;
				
				/* Only one station in the ring is selected to introduce the first	*/
				/* token.  That station is the station on the ring which has a		*/
				/* station address that is offset from the lowest station on the	*/
				/* ring by the value of the 'spawn_station' simulation attribute.	*/
				/* Test if this station is it.  If so, set the 'spawn_token' flag.	*/
				spawn_token = (fddi_spawn_station_offset_sim_attr_get (OPC_FALSE) == FDDI_ADDR_NORM ((int) my_address));
				
				/* If the station is to spawn the token, create	*/
				/* the packet which represents the token.		*/
				if (spawn_token)
					{
					tk_pkptr = op_pk_create_fmt ("fddi_mac_tk");
					if (tk_pkptr == OPC_NIL)
						{
						fddi_mac_error ("Unable to create token.", OPC_NIL, OPC_NIL);
						}
				
					/* Assign its frame control field. */
					if (op_pk_nfd_set (tk_pkptr, "fc", FDDI_FC_TOKEN) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to set frame control field in token.",
							OPC_NIL, OPC_NIL);
						}
				
					/* The first token issued is non-restricted. */
					if (op_pk_nfd_set (tk_pkptr, "class", FDDI_TK_NONRESTRICTED) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to set class field in token.", OPC_NIL, OPC_NIL);
						}
				
					/* The transition will be made into the ISSU_TK	*/
					/* state where the tk_usable variable is used.	*/
					/* In case any data has been generated, preset	*/
					/* this variable to one.						*/
					tk_usable = 1;
					}
				
				/* When sending packets the variable accum_bandwidth is		*/
				/* used as a scheduling base.  Init this value to zero.		*/
				/* This statement is required in case this is the spawning	*/
				/* station, and the next state entered is ISSUE_TK.			*/
				accum_bandwidth = 0.0;
				
				/*					--"Efficient Stripping" Feature--				*/
				/* Determine if any other device on this ring is promiscuous.		*/
				/* If so, then we cannot strip frames when we are the destination*/
				/* of an FDDI frame, since some other downstream FDDI interface		*/
				/* may require receipt of the frame. This happens, for example, in 	*/
				/* the case where there is a bridge attached to the ring. In such	*/
				/* cases, the model must operate according to the strict spec. which*/
				/* says that frames are stripped at the originating FDDI interface.	*/
				/* If there are no promiscuous stations, it is more efficient to 	*/
				/* strip at the destination, and there are no behavioral differences*/
				
				/* Each MAC indicates whether it is promiscuous or not when it		*/
				/* registers in the global process registry. Query the registry to	*/
				/* obtain a list of MAC interfaces that are on the same ring and	*/
				/* that are promiscuous. 											*/
				oms_pr_process_discover (OPC_OBJID_INVALID, &pr_query_list, 
					"identifier", 	OMSC_PR_NUMBER,  	(double) ring_id,
					"promiscuous", 	OMSC_PR_NUMBER, 	(double) OPC_TRUE,
					OPC_NIL); 
				
				/* If the list is empty, then there are no promiscuos interfaces	*/
				/* on the same ring as this interface. Therefore, efficient			*/
				/* stripping can be used. 											*/
				if (op_prg_list_size (&pr_query_list) == 0)
					efficient_strip = OPC_TRUE;
				else efficient_strip = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "fddi_mac_v4 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [INIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (spawn_token)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "spawn_token", "", "INIT", "ISSUE_TK", " ", "fddi_mac_v4 [INIT -> ISSUE_TK : spawn_token / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "INIT", "IDLE", " ", "fddi_mac_v4 [INIT -> IDLE : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (IDLE) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "IDLE", state1_enter_exec, "fddi_mac_v4 [IDLE enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"fddi_mac_v4")


			/** state (IDLE) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "IDLE", "fddi_mac_v4 [IDLE exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [IDLE exit execs]", state1_exit_exec)
				{
				/* Determine if a trace is activated for the FDDI model. */
				tk_trace_on = op_prg_odb_ltrace_active ("fddi_tk");    
				
				/* Determine this event' information.	*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				else
					{
					intrpt_code = op_intrpt_code ();
					}
				
				/* Trap packets arriving from physical layer so that their 	*/
				/* FC field can be extracted before evaluating conditions. 	*/
				if (intrpt_type == OPC_INTRPT_STRM && intrpt_strm != strm_from_higher_layer && intrpt_strm != strm_from_ipx)
					{
					/* Acquire the arriving packet. */
					pkptr = op_pk_get (FDDI_PHY_STRM_IN);
					if (pkptr == OPC_NIL)
						{
						fddi_mac_warn (
							"Current event seems to be a packet arrival from the physical layer,",
							"but no packet is available in the input stream.", OPC_NIL);
						phy_arrival = 0;	 
						}
					else
						{
						/* Determine the type of packet by		*/
						/* extracting the frame control field.	*/
						if (op_pk_nfd_get (pkptr, "fc", &frame_control) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_warn (
								"Unable to determine type of packet arriving from physical layer.",
								"Discarding packet and resuming.", OPC_NIL);
							op_pk_destroy (pkptr);
							phy_arrival = 0;
							}
						else
							{
							/* Physical layer arrival flag is set. */
							phy_arrival = 1;
							}
						}
					}
				else
					{
					/* The interrupt is not due to a physical layer arrival. */
					phy_arrival = 0;
				
					/* If the interrupt is a remote interrupt with specified code,  it signifies 	*/
					/* the reinsertion of the token into the ring after an idle period. This only	*/
					/* occurs if the token acceleration mechanism is active. 						*/
					if (intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == FDDIC_TK_INJECT)
						{
						/* Create a new token. */
						tk_pkptr = op_pk_create_fmt ("fddi_mac_tk");
						if (tk_pkptr == OPC_NIL)
							{
							fddi_mac_error ("Unable to create new token.", OPC_NIL, OPC_NIL);
							}
				
						/* Assign its frame control field. */
						if (op_pk_nfd_set (tk_pkptr, "fc", FDDI_FC_TOKEN) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to set frame control field in new token.",
								OPC_NIL, OPC_NIL);
							}
				
						/* The token is non-restricted. */
						if (op_pk_nfd_set (tk_pkptr, "class", FDDI_TK_NONRESTRICTED) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to set class field in new token.",
								OPC_NIL, OPC_NIL);
							}
				
						/* Insert it into the ring. */
						if (fddi_tx_accelerate ())
							{
							op_pk_deliver (tk_pkptr, dest_mac_objid, dest_strm_index);
							}
						else 
							op_pk_send (tk_pkptr, FDDI_PHY_STRM_OUT);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (IDLE) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [IDLE trans conditions]", state1_trans_conds)
			FSM_INIT_COND (TK_RECEIVED)
			FSM_TEST_COND (RC_FRAME)
			FSM_TEST_COND (TRT_EXPIRE)
			FSM_TEST_COND (FRAME_ARRIVAL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("IDLE")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "TK_RECEIVED", "", "IDLE", "RCV_TK", " ", "fddi_mac_v4 [IDLE -> RCV_TK : TK_RECEIVED / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "RC_FRAME", "", "IDLE", "FR_RCV", " ", "fddi_mac_v4 [IDLE -> FR_RCV : RC_FRAME / ]")
				FSM_CASE_TRANSIT (2, 7, state7_enter_exec, ;, "TRT_EXPIRE", "", "IDLE", "TRT_EXP", " ", "fddi_mac_v4 [IDLE -> TRT_EXP : TRT_EXPIRE / ]")
				FSM_CASE_TRANSIT (3, 8, state8_enter_exec, ;, "FRAME_ARRIVAL", "", "IDLE", "ENCAP", " ", "fddi_mac_v4 [IDLE -> ENCAP : FRAME_ARRIVAL / ]")
				FSM_CASE_TRANSIT (4, 1, state1_enter_exec, ;, "default", "", "IDLE", "IDLE", " ", "fddi_mac_v4 [IDLE -> IDLE : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ISSUE_TK) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "ISSUE_TK", state2_enter_exec, "fddi_mac_v4 [ISSUE_TK enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [ISSUE_TK enter execs]", state2_enter_exec)
				{
				/* If the token is sent without having been used, and the station has	*/
				/* no data to send, then indicate this fact to the token acceleration	*/
				/* mechanism, which may have an opportunity to block the token.			*/
				if (!tk_usable && op_q_stat (OPC_QSTAT_PKSIZE) == 0.0)
					{
					/* Note that if the token cannot be blocked, this	*/
					/* procedure will forward the token physically.		*/
					fddi_tk_indicate_no_data (tk_pkptr, my_address, accum_bandwidth);
					}
				else
					{
					if (tk_trace_on == OPC_TRUE)
						{
						sprintf (str0, "Issuing token. accum_bw (%.9f), prop_del (%.9f)",
							accum_bandwidth, Fddi_Prop_Delay);
						op_prg_odb_print_major (str0, OPC_NIL);
						}
				
					/* Send the token packet, using the accumulated consumed bandwidth	*/
					/* as a scheduling base.  In the case of the initial spawning of	*/
					/* the token this will be zero; otherwise this variable will		*/
					/* reflect the bandwidth consumed since the last capture of the		*/
					/* usable token. Propagation delay is also accounted for.			*/
					if (fddi_tx_accelerate ())
							{
							op_pk_deliver_delayed (
										tk_pkptr,
										dest_mac_objid, 
										dest_strm_index,
										accum_bandwidth + Fddi_Prop_Delay);
							}
					else 
						{
						op_pk_send_delayed (tk_pkptr, FDDI_PHY_STRM_OUT, 
								accum_bandwidth + Fddi_Prop_Delay);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (ISSUE_TK) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "ISSUE_TK", "fddi_mac_v4 [ISSUE_TK exit execs]")


			/** state (ISSUE_TK) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "ISSUE_TK", "IDLE", " ", "fddi_mac_v4 [ISSUE_TK -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (RCV_TK) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "RCV_TK", state3_enter_exec, "fddi_mac_v4 [RCV_TK enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [RCV_TK enter execs]", state3_enter_exec)
				{
				/* The arriving packet, when received in the IDLE state, is	*/
				/* placed in the variable 'pkptr'.  Since it is now known	*/
				/* that it is a token, it can be placed in 'tk_pkptr'.		*/
				tk_pkptr = pkptr;
				
				/* Load the token's class into the temporary variable 'tk_class'. */
				if (op_pk_nfd_get (pkptr, "class", &tk_class) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to get class field from token.", OPC_NIL, OPC_NIL);
					}
				
				/* If the token is restricted, determine for which station. */
				if (tk_class == FDDI_TK_RESTRICTED)
					{
					/* Place the station address in the variable 'res_station'		*/
					/* which may factor into the determination of token usability.	*/
					if (op_pk_nfd_get (tk_pkptr, "res_station", &res_station)
						== OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to get restricted station address field from token.",
							OPC_NIL, OPC_NIL);
						}
					}
				
				
				/* Determine if the token is usable:		*/
				/* assume by default that it is not.		*/
				/* Subsequent conditions may override this. */
				tk_usable = 0;
				
				
				/* The token can only be usable if there are frames enqueued. */
				if (op_q_stat (OPC_QSTAT_PKSIZE) > 0.0)
					{
					/* Examine the attributes of the packet at the head of the queue. */
					fddi_load_frame_attrs (&dest_addr, &svc_class, &pri_level);
				
					/* If synchronous data is queued, the token is			*/
					/* necessarily usable, regardless of timing conditions.	*/
					if (svc_class == FDDI_SVC_SYNC)
						{
						tk_usable = 1;
						}
					else
						{
						/* Otherwise, if asynchronous data is queued, it must	*/
						/* meet several criteria for the token to be usable. 	*/
				
						/* The token is usable only if it is early. */
						if (Late_Ct == 0)
							{
							/* The token's class must be nonrestricted, unless		*/
							/* this station is involved in the restricted transfer.	*/
							if (tk_class == FDDI_TK_NONRESTRICTED ||
								res_station == my_address || restricted)
								{
								/* Test the frame's priority assignment against the current TRT.	*/
								/* This test uses the priority indirection table T_Pri so that only	*/
								/* packets whose T_Pri [pri_level] exceeds the TRT can be			*/
								/* transmitted.  In other words, by assigning lower values to T_Pri	*/
								/* for a given priority level, packets of that level will be		*/
								/* further restricted from using the ring bandwidth.				*/
								if (T_Pri [pri_level] >= fddi_timer_value (TRT))
									{
									tk_usable = 1;		
									}
								}
							}
						}
					}	 
				
				
				
				/* If the token is usable, timers must be readjusted. */
				if (tk_usable)
					{                                                            
					/* The timer adjustment depends on whether the token is early or late. */
					if (Late_Ct == 0)
						{
						/* Transfer the contents of TRT into THT. */
						fddi_timer_copy (TRT, THT);
				
						/* Disable the THT timer. */
						fddi_timer_disable (THT);
				
						/* Reset TRT to time the next rotation. */
						if (op_ev_cancel (TRT_handle) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_warn ("Unable to cancel TRT event.", OPC_NIL, OPC_NIL);
							}
				
						fddi_trt_set ((int) my_address, op_sim_time () + Fddi_T_Opr);
						}
					else
						{
						/* If the token is late, set the THT to its expired	*/
						/* value, and disable it.  This will prevent any	*/
						/* asynchronous transmissions from occuring.		*/
						fddi_timer_set_value (THT, Fddi_T_Opr);
						fddi_timer_disable (THT);
				
						/* Clear the late token counter.  Note that TRT is not modified,	*/
						/* so that less than a full TTRT remains before TRT expires again.	*/
						Late_Ct = 0;
						}
					}		
				
				/* If the token is not usable, different adjustments are made. */
				else
					{
					/* Again, the adjustments depend on the lateness of the token. */
					if (Late_Ct == 0)
						{
						/* If the token is not late, the TRT is reset to time the next rotation. */
						if (op_ev_cancel (TRT_handle) == OPC_COMPCODE_FAILURE)
							{
					        fddi_mac_warn ("Unable to cancel TRT event.", OPC_NIL, OPC_NIL);
							}
						fddi_trt_set ((int) my_address, op_sim_time () + Fddi_T_Opr);
						}
					else
						{
						/* Clear the late token counter.  Note that TRT is not modified,	*/
						/* so that less than a full TTRT remains before TRT expires again.	*/
						Late_Ct = 0;
						}
				
					/* Also, account for the time needed by the token to	*/
					/* traverse the station, since it is about to be sent. 	*/
					/* Note that station latency is not inclusive of token 	*/
					/* transmission time, but only of the time required to 	*/
					/* process and repeat the token's symbols.	 			*/ 
					accum_bandwidth = Fddi_St_Latency;
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (RCV_TK) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "RCV_TK", "fddi_mac_v4 [RCV_TK exit execs]")


			/** state (RCV_TK) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [RCV_TK trans conditions]", state3_trans_conds)
			FSM_INIT_COND (tk_usable)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("RCV_TK")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ;, "tk_usable", "", "RCV_TK", "TX_DATA", " ", "fddi_mac_v4 [RCV_TK -> TX_DATA : tk_usable / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "RCV_TK", "ISSUE_TK", " ", "fddi_mac_v4 [RCV_TK -> ISSUE_TK : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (FR_RCV) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "FR_RCV", state4_enter_exec, "fddi_mac_v4 [FR_RCV enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [FR_RCV enter execs]", state4_enter_exec)
				{
				/* A frame has been received from the physical layer.  Note that	*/
				/* at this time, only the leading edge of the frame has arrived.	*/
				
				/* Extract the frame's source address.  This will be used to	*/
				/* determine whether or not to strip the frame from the ring.	*/
				if (op_pk_nfd_get_int64 (pkptr, "src_addr", &src_addr) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read source address field in incoming frame.",
						OPC_NIL, OPC_NIL);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (FR_RCV) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "FR_RCV", "fddi_mac_v4 [FR_RCV exit execs]")


			/** state (FR_RCV) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [FR_RCV trans conditions]", state4_trans_conds)
			FSM_INIT_COND (STRIP)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("FR_RCV")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "STRIP", "", "FR_RCV", "FR_STRIP", " ", "fddi_mac_v4 [FR_RCV -> FR_STRIP : STRIP / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "default", "", "FR_RCV", "FR_REPEAT", " ", "fddi_mac_v4 [FR_RCV -> FR_REPEAT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (FR_STRIP) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "FR_STRIP", state5_enter_exec, "fddi_mac_v4 [FR_STRIP enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [FR_STRIP enter execs]", state5_enter_exec)
				{
				/* Destroy the frame which has now circulated the entire ring. */
				op_pk_destroy (pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (FR_STRIP) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "FR_STRIP", "fddi_mac_v4 [FR_STRIP exit execs]")


			/** state (FR_STRIP) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "FR_STRIP", "IDLE", " ", "fddi_mac_v4 [FR_STRIP -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (FR_REPEAT) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "FR_REPEAT", state6_enter_exec, "fddi_mac_v4 [FR_REPEAT enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [FR_REPEAT enter execs]", state6_enter_exec)
				{
				/* Extract the destination address of the frame. */
				if (op_pk_nfd_get_int64 (pkptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read destination address field in incoming frame.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Extract the type field from the frame		*/
				if (op_pk_nfd_get (pkptr, "type", &type) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read type field in the incoming frame.",
						OPC_NIL, OPC_NIL);
					}	
				
				/* Record total size of the frame, including data. */
				pk_len = op_pk_total_size_get (pkptr);
				
				/* Determine the ID of the last MAC entity that sent this frame. 	*/
				/* This includes relaying the frame and is therefore not nec. the	*/
				/* same ID as the MAC that originated the frame.					*/
				op_pk_nfd_get (pkptr, "last_sent_MAC_ID", &mac_id);
				
				/* Because, as noted in the FR_RCV state, only the frame's leading edge	*/
				/* has arrived at this time, the complete frame can only be	delivered	*/
				/* to the higher layer after the frame's transmission delay has			*/
				/* elapsed.  Since decapsulation of the frame data contents has			*/
				/* occured, the original MAC frame length is used to calculate delay.	*/
				tx_time = ((pk_len - 0.01)) / FDDI_TX_RATE;
				
				/* If the incoming frame is destined for this station,	*/
				/* or if this station is operating in promiscuous mode,	*/
				/* then this packet (or its decapsulated data contents)	*/
				/* will be forwarded to the higher layer.				*/
				if (FORWARD)
					{
					/* If the original frame is to be repeated on the ring, make	*/
					/* copy of the original. Otherwise the original will be used.	*/
					if (REPEAT)
						{
						tmp_pkptr = op_pk_copy (pkptr);
						if (tmp_pkptr == OPC_NIL)
							{
							fddi_mac_error ("Unable to make copy of incoming frame.",
								OPC_NIL, OPC_NIL);
							}
						}
					else
						{
						tmp_pkptr = pkptr;
						}
				
					/* Check whether the received packet is tagged. If yes, then	*/
					/* the tag will contain VLAN classification information of the	*/
					/* packet, which we also need to pass to higher layer later		*/
					/* within the MAC indication ICI (unless the MAC is operating	*/
					/* in a bridge/switch node, since, in that case, the bridge		*/
					/* module itself will decide the VLAN classification of the		*/
					/* message either from its tag it may have or from its arrival	*/
					/* port).														*/
					if (mac_is_bridge_port == OPC_FALSE)
						{
						if (op_pk_nfd_is_set (tmp_pkptr, "tag") == OPC_TRUE)
							{
							/* The packet is tagged. Get the VLAN information	*/
							/* and insert into the ICI.							*/
							op_pk_nfd_access (tmp_pkptr, "tag", &tag_ptr);
							op_ici_attr_set (to_llc_ici_ptr, "vlan_id", tag_ptr->VID);
							}
						else
							op_ici_attr_set (to_llc_ici_ptr, "vlan_id", OMSC_VLAN_NULL_VID);
						}
				
					/* If decapsulation is to be performed, retrieve the data		*/
					/* contents of the frame. BPDU packets need to be decapsulated	*/
					/* before being sent to the higher layer. BPDU packets are the	*/
					/* ones which have a bridge broadcast address.					*/
					if ((!mac_is_bridge_port) || (dest_addr == BRIDGE_BROADCAST_ADDR))
						{
						/* Decapsulate the data contents of the frame. */
						if (op_pk_nfd_get (tmp_pkptr, "data", &data_pkptr) == OPC_COMPCODE_FAILURE ||
							data_pkptr == OPC_NIL)
							{
							fddi_mac_error ("Unable to decapsulate data from incoming frame.",
								OPC_NIL, OPC_NIL);
							}
				
						/* The source and destination address are placed in the	*/
						/* LLC's ICI before delivering the frame's contents.	*/
						if (op_ici_attr_set_int64 (to_llc_ici_ptr, "src_addr", src_addr)   == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set_int64 (to_llc_ici_ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (to_llc_ici_ptr, "protocol_type", type) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to set source address, destination address or type field in LLC ICI.",
								OPC_NIL, OPC_NIL);
							}
						op_ici_install (to_llc_ici_ptr);
				
						/* Note that the standard specifies that the original frame should	*/
						/* be passed along until the originating station receives it, at	*/
						/* which point it is stripped from the ring.  However, in this		*/
						/* model, there is no interest in letting the frame continue past	*/
						/* its destination unless group addresses are used, so that the		*/
						/* same frame could be destined for several stations.  Here the		*/
						/* frame is stripped for efficiency as it reaches the destination;	*/
						/* if the model is modified to include group addresses, this should	*/
						/* be changed so the frame is copied and the original repeated.		*/
						/* Logic is already present for stripping the frame at the origin.	*/
						if (!SELF_PACKET)
							{
							/* Calculate Stats */
							bit_thru = (double) op_pk_total_size_get(data_pkptr);
							ete_delay = (op_sim_time() - op_pk_stamp_time_get(pkptr) + tx_time);	
					
							/* Write Stats */
							op_stat_write (packet_thru_handle, 1.0);
							op_stat_write (bit_thru_handle, bit_thru);
				
							/* The bits/sec or packets/sec statistics are recorded in			*/
							/* bits and packets, and then the OPNET statistic "capture			*/
							/* mode" is used to obtain a bucketized sum over time.				*/
							/* Record extra 0.0 data-points to enable proper computation of		*/
							/* the "sum/time" based statistics.									*/
							op_stat_write (packet_sec_thru_handle, 1.0);
							op_stat_write (packet_sec_thru_handle, 0.0);
				
							op_stat_write (bit_sec_thru_handle,bit_thru);
							op_stat_write (bit_sec_thru_handle, 0.0);
				
							op_stat_write (ete_handle, ete_delay);
							op_stat_write (global_ete_handle, ete_delay);
							}
				
						op_pk_destroy (tmp_pkptr);
						}		
					/* If decapsulation is not to be performed, the	*/
					/* frame is sent to the higher layer "as-is".	*/ 
					else
						{
						data_pkptr = tmp_pkptr;
				             
						/* The source and destination address are placed in the */
						/* LLC's ICI before delivering the frame's contents.    */
						if (op_ici_attr_set_int64 (to_llc_ici_ptr, "src_addr", src_addr)   == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set_int64 (to_llc_ici_ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (to_llc_ici_ptr, "protocol_type", type) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to set source address, destination address or type field in LLC ICI.", 
								OPC_NIL, OPC_NIL);
							}
						else
							{
							/* Install the ICI.		*/
							op_ici_install (to_llc_ici_ptr);
							}
				
						if (!SELF_PACKET)
							{
							/* Calculate Stats */
							/* The bits/sec or packets/sec statistics are recorded in			*/
							/* bits and packets, and then the OPNET statistic "capture			*/
							/* mode" is used to obtain a bucketized sum over time.				*/
							/* Record extra 0.0 data-points to enable proper computation of		*/
							/* the "sum/time" based statistics.									*/
							bit_thru = op_pk_total_size_get(data_pkptr);
							ete_delay = (op_sim_time() - op_pk_stamp_time_get (pkptr) + tx_time);
					
							/* Write Stats */
							op_stat_write (packet_thru_handle, 1.0);
							op_stat_write (bit_thru_handle,bit_thru);
				
							op_stat_write (packet_sec_thru_handle, 1.0);
							op_stat_write (packet_sec_thru_handle, 0.0);
				
							op_stat_write (bit_sec_thru_handle,bit_thru);
							op_stat_write (bit_sec_thru_handle, 0.0);
				
							op_stat_write (ete_handle, ete_delay);
							op_stat_write (global_ete_handle, ete_delay);
							}
						}
				
					/* The frame is not sent to the LLC if this MAC has just sent it onto the ring.		*/
					/* This prevents packets that are relayed by a MAC entity (e.g., in a bridge) from 	*/
					/* being captured again and redundantly relayed. Note that the source address 		*/
					/* cannot be used in this case, since a MAC other than the source can perform 		*/
					/* transmission onto the ring. 														*/ 	
					if (SELF_PACKET)
						{
						op_pk_destroy (data_pkptr);
						}
					else if (type == 0x900)
						{
						if (strm_to_ipx != OPC_INT_UNDEF)
							{
							op_pk_send_delayed (data_pkptr, strm_to_ipx, tx_time);
							}
						else
							{
							op_pk_destroy (data_pkptr);
							}
						}
					else
						{
						op_pk_send_delayed (data_pkptr, strm_to_higher_layer, tx_time);
						}	
				
					}
				
				/* Repeating occurs only under certain conditions. The first factor to	*/
				/* consider is if the station performs efficient stripping (explained	*/
				/* earlier). If efficient stripping is possible, then the frame can		*/
				/* be stripped by the destination station. Otherwise, it can only be 	*/
				/* stripped by the originating station. 								*/
				if (REPEAT)
					{
					/* Repeat the original frame on the ring and account for the latency	*/
					/* through the station and the propagation delay for a single hop.		*/
					/* Only the originating station can strip the frame.					*/
					
				    /* The frame is not repeated it was last touched (i.e., sent or relayed)	*/
					/* by this MAC. Eventhough this is not necessarily the actual source		*/
					/* address of the frame, it does indicate that the frame has travelled 		*/
					/* fully around the ring and there is no use in letting it continue. 		*/
					op_pk_nfd_get (pkptr, "last_sent_MAC_ID", &mac_id);
					if (mac_id == op_id_self())
						{
						op_pk_destroy (pkptr);
						}
					else
						{
						if (fddi_tx_accelerate ())
							{
							op_pk_deliver_delayed (
									pkptr,
									dest_mac_objid, 
									dest_strm_index,
									Fddi_St_Latency + Fddi_Prop_Delay);
							}
						else
							{
							op_pk_send_delayed (pkptr, FDDI_PHY_STRM_OUT, 
							Fddi_St_Latency + Fddi_Prop_Delay);
							}
						}
					}
				
				/* If not repeating, the original packet has already	*/
				/* been sent to the higher layer or destroyed.			*/	
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (FR_REPEAT) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "FR_REPEAT", "fddi_mac_v4 [FR_REPEAT exit execs]")


			/** state (FR_REPEAT) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "FR_REPEAT", "IDLE", " ", "fddi_mac_v4 [FR_REPEAT -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (TRT_EXP) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "TRT_EXP", state7_enter_exec, "fddi_mac_v4 [TRT_EXP enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [TRT_EXP enter execs]", state7_enter_exec)
				{
				/* The timer is reset and allowed to continue running. */
				fddi_trt_set ((int) my_address, op_sim_time () + Fddi_T_Opr);
				
				/* The late token counter is incremented.  This will 	*/
				/* prevent this station from making any asynchronous 	*/
				/* transmissions when it next captures the token. 		*/
				Late_Ct++;
				
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (TRT_EXP) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "TRT_EXP", "fddi_mac_v4 [TRT_EXP exit execs]")


			/** state (TRT_EXP) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "TRT_EXP", "IDLE", " ", "fddi_mac_v4 [TRT_EXP -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (ENCAP) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "ENCAP", state8_enter_exec, "fddi_mac_v4 [ENCAP enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [ENCAP enter execs]", state8_enter_exec)
				{
				/* A frame has arrived from a higher layer. */
				
				/* Get the packet from the higher layer.	*/
				pkptr = op_pk_get (intrpt_strm);
				
				if (pkptr == OPC_NIL)
					{
					fddi_mac_error ("Unable to get packet from higher layer.", OPC_NIL, OPC_NIL);
					}
				
				/* Get the packet format. If the packet is a		*/
				/* BPDU packet in a switch, then the packet			*/
				/* will need to be encapsulated. Also non-fddi 		*/
				/* packets within a multi-protocol switch need to 	*/
				/* be encapsulated.									*/
				
				op_pk_format (pkptr, pk_format);
				
				/* Also get the interface control information	*/
				/* associated with the new frame.				*/
				ici_ptr = op_intrpt_ici ();
				if (ici_ptr == OPC_NIL)
					{
					fddi_mac_error ("Did not receive ICI with packet from higher layer.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Excepting for bridges, encapsulation is to be	*/
				/* to be performed.  Place the frame in 'pdu_ptr'.	*/
				if ((!mac_is_bridge_port) || (strcmp (pk_format, "bpdu_format") == 0) 
					|| (strcmp (pk_format, "tcn_bpdu") == 0) || (strcmp (pk_format, "fddi_mac_fr") != 0))
					{
					pdu_ptr = pkptr;
				
					/* Calculate and write statistics */
					bit_load = (double) op_pk_total_size_get (pdu_ptr);
					fddi_mac_load_stat_update (bit_load);
				
					/* Extract the requested service class: synchronous or asynchronous. */
					if (op_ici_attr_exists (ici_ptr, "svc_class"))
						{
						if (op_ici_attr_get (ici_ptr, "svc_class", &svc_class) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to get service class field from ICI.",
								"The field does exist, but the get call failed.", OPC_NIL);
							}
						}
					else 
						{
						svc_class = FDDI_SVC_ASYNC;
				        }
				
					/* Extract the destination address. */
					if (op_ici_attr_get_int64 (ici_ptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to get destination address field from ICI.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Extract the protocol_type */
					if (op_ici_attr_get (ici_ptr, "protocol_type", &type) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to get protocol type field from ICI.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Extract the VLAN ID from the ICI								*/
					if (op_ici_attr_exists (ici_ptr, "vlan_id") == OPC_TRUE)
						{
						/* Get the VID from the ICI.								*/
						op_ici_attr_get (ici_ptr, "vlan_id", &vid);
					
						/* If it is a valid VID create a tag that will be the		*/
						/* section of the Ethernet header and carry VLAN			*/
						/* information.												*/
						if (vid != OMSC_VLAN_NULL_VID)
							{
							tag_ptr      = oms_vlan_mac_pk_tagstruct_create ();
							tag_ptr->VID = vid;
							}
						}		
					else if (op_ici_attr_exists (ici_ptr, "vlan_tag") == OPC_TRUE)
						{
						/* Get the tag from the ICI. If the ICI doesn't contain any	*/
						/* tag then the ICI field will contain OPC_NIL.				*/
						op_ici_attr_get (ici_ptr, "vlan_tag", &tag_ptr);
						}
					
					/* If the frame is asynchronous, the priority and		*/
					/* requested token class parameter may be specified.	*/
					if (svc_class == FDDI_SVC_ASYNC)
						{
						/* Extract the requested priority level. */
						if (op_ici_attr_exists (ici_ptr, "pri"))
							{
							if (op_ici_attr_get (ici_ptr, "pri", &req_pri) == OPC_COMPCODE_FAILURE)
								{
								fddi_mac_error ("Unable to get priority field from ICI.",
									"The field does exist, but the get call failed.", OPC_NIL);
								}
							}
						else 
							{
							req_pri = 0;
							}
				   	
						/* Extract the token class (restricted or non-restricted). */
						if (op_ici_attr_exists (ici_ptr, "tk_class"))
							{
							if (op_ici_attr_get (ici_ptr, "tk_class", &req_tk_class) == OPC_COMPCODE_FAILURE)
								{
								fddi_mac_error ("Unable to get token class field from ICI.",
									"The field does exist, but the get call failed.", OPC_NIL);
								}
							}
						else 
							{
							req_tk_class = FDDI_TK_NONRESTRICTED;
							}
						}
				
					/* Compose a mac frame from all these elements. */
					mac_frame_ptr = op_pk_create_fmt ("fddi_mac_fr");
					if (mac_frame_ptr == OPC_NIL)
						{
						fddi_mac_error ("Unable to create MAC frame.", OPC_NIL, OPC_NIL);
						}
				
					/* Stamp the packet */
					op_pk_stamp (mac_frame_ptr);
				
					if (op_pk_nfd_set (mac_frame_ptr, "svc_class", 			svc_class) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_set (mac_frame_ptr, "dest_addr", 	dest_addr) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_set (mac_frame_ptr, "src_addr", 	my_address) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_set (mac_frame_ptr, "data", 				pdu_ptr) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_set (mac_frame_ptr, "type", 				type) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", 	op_id_self()) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to set field in new MAC frame.", OPC_NIL, OPC_NIL);
						}
					
					/* Set the VLAN ID if valid										*/
					if (tag_ptr != OPC_NIL)
						{
						op_pk_nfd_set (mac_frame_ptr, "tag", tag_ptr, 
											oms_vlan_mac_pk_tagstruct_copy,
											oms_vlan_mac_pk_tagstruct_destroy,
											sizeof (OmsT_Vlan_Tag));
						}
				
					if (svc_class == FDDI_SVC_ASYNC)
						{
						if (op_pk_nfd_set (mac_frame_ptr, "tk_class", req_tk_class) == OPC_COMPCODE_FAILURE ||
							op_pk_nfd_set (mac_frame_ptr, "pri", req_pri) == OPC_COMPCODE_FAILURE)
							{
							fddi_mac_error ("Unable to set field in new, asynchronous MAC frame.",
								OPC_NIL, OPC_NIL);
							}
						}
				
				
					/* Assign the frame control field, which in the model is used to	*/
					/* distinguish between tokens and ordinary frames on the ring.		*/
					if (op_pk_nfd_set (mac_frame_ptr, "fc", FDDI_FC_FRAME) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to set frame control field in new MAC frame.",
							OPC_NIL, OPC_NIL);
						}
					}
				else
					{
					/* No encapsulation is to be performed.	*/
					/* Get the whole frame from the stream.	*/
					mac_frame_ptr = pkptr;
				
					/* However, the frame must be "stamped" with	*/
					/* this station's source address.  Otherwise,	*/
					/* there is no guarantee that the frame will	*/
					/* be eventually stripped from the ring.		*/
					if (op_pk_nfd_set (mac_frame_ptr, "src_addr", my_address) == OPC_COMPCODE_FAILURE) 
						{
						fddi_mac_error ("Unable to set source address field in MAC frame.", OPC_NIL, OPC_NIL);
						}
				
					/* Set the field that indicates that this MAC last sent the packet */
					op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", my_objid);
				
					/* Calculate Stats */
					bit_load = op_pk_total_size_get (mac_frame_ptr);
					
					/* Write Stats */
					/* The bits/sec or packets/sec statistics are recorded in			*/
					/* bits and packets, and then the OPNET statistic "capture			*/
					/* mode" is used to obtain a bucketized sum over time.				*/
					/* Record extra 0.0 data-points to enable proper computation of		*/
					/* the "sum/time" based statistics.									*/
					op_stat_write (packet_load_handle, 1.0);
					op_stat_write (bit_load_handle, bit_load);
				
					op_stat_write (packet_sec_load_handle, 1.0);
					op_stat_write (packet_sec_load_handle, 0.0);
				
					op_stat_write (bit_sec_load_handle, bit_load);
					op_stat_write (bit_sec_load_handle, 0.0);
				
					/* Extract the requested service class */
					/* (e.g, synchronous or asynchronous). */
					if (op_ici_attr_exists (ici_ptr, "svc_class"))
						op_ici_attr_get (ici_ptr, "svc_class", &svc_class);
					else 
						{
						svc_class = FDDI_SVC_ASYNC;
						}
					}
					
				/* Compute the subqueue to enqueue mac_frame_ptr	*/
				/* onto based on whether separate synchronous		*/
				/* queueing has been enabled or disabled.			*/
				if (separate_sync_queueing == OPC_FALSE)
					{
					subq_class = FDDI_SUBQ_BOTH;
					}
				else
					{
					/* If separate synchronous queueing has been	*/
					/* enabled, compute the subqueue to enqueue		*/
					/* mac_frame_ptr onto based on the service		*/
					/* class of mac_frame_ptr.						*/
					if (svc_class == FDDI_SVC_ASYNC)
						subq_class = FDDI_SUBQ_ASYNC;
					else 
						subq_class = FDDI_SUBQ_SYNC;
					}
				
				/* Enqueue the frame at the tail of the appropriate queue. */
				if (op_subq_pk_insert (subq_class, mac_frame_ptr, OPC_QPOS_TAIL) == OPC_QINS_OK)
					{
					/* Increment the total number of packets in the system.	*/
					total_packets_in_system++;
				
					/* If this station has not yet registered its intent to use	*/
					/* the token, it may do so now, since it has data to send.	*/
					if (!tk_registered)
						{
						fddi_tk_register ();
						tk_registered = 1;
						}
					}
				else
					{
					/* Generate a log message indicating data loss due to 		*/
					/* limited buffer capacity.									*/
					fddi_notif_pkt_insertion_log_write ();
				
					fddi_mac_warn ("Unable to insert MAC frame at tail of queue.",
						"Discarding MAC frame.", OPC_NIL);
				
					op_pk_destroy (mac_frame_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (ENCAP) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "ENCAP", "fddi_mac_v4 [ENCAP exit execs]")


			/** state (ENCAP) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "ENCAP", "IDLE", " ", "fddi_mac_v4 [ENCAP -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (TX_DATA) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "TX_DATA", state9_enter_exec, "fddi_mac_v4 [TX_DATA enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [TX_DATA enter execs]", state9_enter_exec)
				{
				/* In this state, frames are transmitted until the token is no longer	*/
				/* usable.  Frames are taken from the single input queue in FIFO order.	*/
				
				/* Reset the accumulator used to keep track of bandwidth consumed by	*/
				/* the transmissions.  Because all the transmissions are scheduled to	*/
				/* happen at the appropriate times, but these schedulings occur			*/
				/* instantly, this accumulator serves as the scheduling base for the	*/
				/* transmissions.  In other words, each successively transmitted frame	*/
				/* is delayed relative to the previous one by the time which the latter	*/
				/* took to send.  At the end of transmission (e.g, when the token is no	*/
				/* longer usable), this accumulator delays the forwarding of the token.	*/  
				accum_bandwidth = 0.0;
				
				/* Note that because all tranmsmissions are scheduled, the value of the	*/
				/* THT timer will not progress between schedulings (these all happen in	*/
				/* zero time), so the variable 'tht_value' is used to emulate the		*/
				/* timer's progress.													*/
				tht_value = fddi_timer_value (THT);
				
				/* Similarly, the value of the TRT timer will not progress.	*/
				/* The variable 'trt_value' is used to emulate the timer's	*/
				/* progress.												*/
				trt_value = fddi_timer_value (TRT);
				
				/* Reset an accumulator which reflects the consumed synchronous bandwidth. */
				accum_sync = 0.0;
				
				/* Reset counters for transmitted frames and bits. */
				num_frames_sent = 0;
				num_bits_sent = 0;
				
				/* Compute the variable subq_class before entering the			*/
				/* loop.  subq_class specifies which subqueue should be			*/
				/* used to obtain the frame that is going to be transmitted.	*/
				/* subq_class may get modified during the course of the loop.	*/
				subq_class = fddi_subq_compute ();
				
				/* The transmission sequence must end if the input queue becomes		*/
				/* exhausted.  Other termination conditions are embedded in the loop.	*/
				while (op_subq_empty (subq_class) == OPC_FALSE)
					{
					/* Remove the next frame for transmission. */
					pkptr = op_subq_pk_access (subq_class, OPC_QPOS_HEAD);
					if (pkptr == OPC_NIL)
						{
						fddi_mac_error ("Unable to get packet from head of nonempty queue.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Obtain the frame's service class. */
					if (op_pk_nfd_get (pkptr, "svc_class", &svc_class) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to get service class field from packet at head of queue.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Synchronous and asynchronous frames are treated differently. */
					if (svc_class == FDDI_SVC_SYNC)
						{
						/* Obtain the frame's length, and compute	*/
						/* the time required to transmit it.		*/
						pk_len = op_pk_total_size_get (pkptr);
						tx_time = (double) pk_len / FDDI_TX_RATE;
				
						/* Check if synchronous bandwidth allocation for this station	*/
						/* would be exceeded if this frame were transmitted. */
						if (accum_sync + tx_time > sync_bandwidth || trt_value >= Fddi_T_Opr )
							{
							/* If separate synchronous queueing is enabled, leave	*/
							/* the synchronous frame enqueued, and continue to the	*/
							/* next iteration of the transmission loop if there are	*/
				            /* any packets queued up in the asynchronous subqueue.	*/
							if (separate_sync_queueing == OPC_TRUE &&
								op_subq_stat (FDDI_SUBQ_ASYNC, OPC_QSTAT_PKSIZE) > 0.0)
								{
								subq_class = FDDI_SUBQ_ASYNC;
								continue;
								}
							else
								{
								/* If separate synchronous queueing is disabled, or		*/
								/* there are no asynchronous packets to transmit (in	*/
								/* the case where synchronous queueing is enabled),then	*/
								/* exit the transmission loop.							*/
								break;
								}
							} 
						else
							{
							/* Actually dequeue the frame so that it can be sent */
							pkptr = op_subq_pk_remove (subq_class, OPC_QPOS_HEAD);
				
							/* Determine the madia access delay data point value.	*/
							total_packets_in_system--;
							op_stat_write (mac_delay_gstathandle, (double) fddi_stop_measuring_mac_delay ());
							if (total_packets_in_system > 0)
								{
								fddi_start_measuring_mac_delay ();
								}
				
							/* Send the frame into the ring after other frames have completed.	*/
							/* Also, account for its propagation delay; because the token		*/
							/* propagation delay and the frame propagation delay must be		*/
							/* consistent, and the token propagation delay is specified as a	*/
							/* ring parameter (i.e, stations are assumed to be equally spaced),	*/
							/* the ring is intended to run with the "delay" attributes of		*/
							/* point-to-point links set at zero.								*/
							if (fddi_tx_accelerate ())
								{
								op_pk_deliver_delayed (
										pkptr,
										dest_mac_objid, 
										dest_strm_index,
										accum_bandwidth + Fddi_Prop_Delay);
								}
							else
								{
								op_pk_send_delayed (pkptr, FDDI_PHY_STRM_OUT,
									accum_bandwidth + Fddi_Prop_Delay);
								}
				
							/* Increase the consumed bandwidth to reflect this			*/
							/* transmission.  Also increase synchronous consumption.	*/
							accum_bandwidth += tx_time;
							accum_sync += tx_time;
							trt_value += tx_time;
				
							/* Increase counters for transmitted bits and frames. */
							num_frames_sent++;
							num_bits_sent += pk_len;
				
							/* Calculate the new subqueue class from which the next frame	*/
							/* will be obtained for transmission.							*/
							subq_class = fddi_subq_compute ();
							}
						}
				 	else
						{	
						/* The request at the head of the queue is asynchronous.	*/
						/* It may only be honored if the THT timer has not expired.	*/
						if (tht_value >= Fddi_T_Opr ||
							trt_value >= Fddi_T_Opr)
							{
							break;
							} 
						else
							{
							/* Obtain the priority assignment of the frame. */
							if (op_pk_nfd_get (pkptr, "pri", &pri_level) == OPC_COMPCODE_FAILURE)
								{
								fddi_mac_error ("Unable to get priority field from frame.",
									OPC_NIL, OPC_NIL);
								}
				
							/* If the packet's assigned priority level is too low for it to be	*/
							/* serviced, exit the loop after replacing the packet in the queue.	*/
							if (T_Pri [pri_level] < tht_value)
								{
								break;
								}
				
							/* Obtain the frame's length and compute	*/
							/* the time required to transmit it.		*/
							pk_len = op_pk_total_size_get (pkptr);
							tx_time = (double) pk_len / FDDI_TX_RATE;
				
							/* Determine the requested token class to be */
							/* released after this frame is transmitted. */
							if (op_pk_nfd_get (pkptr, "tk_class", &tk_class) == OPC_COMPCODE_FAILURE)
								{
								fddi_mac_error ("Unable to determine token class of frame.",
									OPC_NIL, OPC_NIL);
								}
				
							/* If the station is in restricted mode, then it may	*/
							/* exit this mode if the class is now nonrestricted		*/
							/* or if the restricted peer is not the addressee.		*/
							if (restricted)
								{
								/* Determine the destination address for the new packet. */
								if (op_pk_nfd_get_int64 (pkptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
									{
									fddi_mac_error ("Unable to determine destination address for frame.",
										OPC_NIL, OPC_NIL);
									}
				
								if (tk_class == FDDI_TK_NONRESTRICTED || res_peer != dest_addr)
									{
									/* Exit restricted mode */
									restricted = 0;
				
									/* Modify the token to reflect the mode change. */
									if (op_pk_nfd_set (tk_pkptr, "class", FDDI_TK_NONRESTRICTED)
										== OPC_COMPCODE_FAILURE)
										{
										fddi_mac_error ("Unable to set class field in token.",
											OPC_NIL, OPC_NIL);
										}
									} 
								}
							else
								{
								/* Determine the class of the current captured token. */
								if (op_pk_nfd_get (tk_pkptr, "class", &current_tk_class)
									== OPC_COMPCODE_FAILURE)
									{
									fddi_mac_error ("Unable to get class of captured token.", OPC_NIL, OPC_NIL);
									}
					
								/* When not in restricted mode, this mode may be entered if the	*/
								/* passed packet has the appropriate token class requested and	*/
								/* the token is not already restricted.							*/
								if (tk_class == FDDI_TK_RESTRICTED
									&& current_tk_class != FDDI_TK_RESTRICTED)
									{
									/* Enter restricted mode. */
									restricted = 1;
				
									/* Store the address of the resticted peer station. */
									if (op_pk_nfd_get_int64 (pkptr, "dest_addr", &res_peer)
										== OPC_COMPCODE_FAILURE)
										{
										fddi_mac_error ("Unable to get destination address from packet.",
											OPC_NIL, OPC_NIL);
										}		
				
									/* Modify the token to reflect the mode change. */
									if (op_pk_nfd_set (tk_pkptr, "class", FDDI_TK_RESTRICTED) == OPC_COMPCODE_FAILURE ||
										op_pk_nfd_set (tk_pkptr, "res_station", res_peer)     == OPC_COMPCODE_FAILURE)
										{
										fddi_mac_error ("Unable to modify token to reflect mode change.", OPC_NIL, OPC_NIL);
										}
									}		
								}
				
							/* Extract the frame from the queue so that it can be sent */
							pkptr = op_subq_pk_remove (subq_class, OPC_QPOS_HEAD);
				
							/* Determine the madia access delay data point value.	*/
							total_packets_in_system--;
							op_stat_write (mac_delay_gstathandle, (double) fddi_stop_measuring_mac_delay ());
							if (total_packets_in_system > 0)
								{
								fddi_start_measuring_mac_delay ();
								}
				
							/* Send the frame once previous transmissions have		*/
							/* completed.  Account for propagation delay as well.	*/
							if (fddi_tx_accelerate ())
								{
								op_pk_deliver_delayed (
										pkptr,
										dest_mac_objid, 
										dest_strm_index,
										accum_bandwidth + Fddi_Prop_Delay);
								}
								else
									{
									op_pk_send_delayed (pkptr, FDDI_PHY_STRM_OUT,
										accum_bandwidth + Fddi_Prop_Delay);
									}
				 
							/* Increment THT emulation variable and consumed bandwidth accumulator. */
							tht_value += tx_time;
							trt_value += tx_time;
							accum_bandwidth += tx_time;
				
							/* Increase counters for transmitted bits and frames. */
							num_frames_sent++;
							num_bits_sent += pk_len;
				
							/* In the case where separate synchronous queueing is enabled,	*/
							/* the model attempts to transmit synchronous frames before 	*/
							/* transmitting asynchronous frames.  All synchronous trans-	*/
							/* mission for one particular transmitting session is complete	*/
							/* before the any asynchronous transmissions begin.  Therefore, */
							/* if there are no more asynchronous frames left to transmit,	*/
							/* exit the transmission loop.									*/
							if (separate_sync_queueing == OPC_TRUE &&
								op_subq_stat (subq_class, OPC_QSTAT_PKSIZE) <= 0.0)
								break;
							}
						}
					}
				
				
				/* Since the token is about to be sent, its transmission time	*/
				/* must be reflected in the accumulated bandwidth. This is not	*/
				/* done in the ISSUE_TK state because when the token is merely	*/
				/* repeated, full transmission delay is not required, only		*/
				/* a small delay for repeating.									*/
				accum_bandwidth += FDDIC_TOKEN_TX_TIME;
				
				/* If the station has no more data to send (synchronous or asynchronous),	*/
				/* it should indicate this to the token acceleration mechanism by			*/
				/* by deregistering its interest in the token.								*/
				if (tk_registered && op_subq_empty (0))
					{
					tk_registered = 0;
					fddi_tk_deregister ();
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (TX_DATA) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "TX_DATA", "fddi_mac_v4 [TX_DATA exit execs]")


			/** state (TX_DATA) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "TX_DATA", "ISSUE_TK", " ", "fddi_mac_v4 [TX_DATA -> ISSUE_TK : default / ]")
				/*---------------------------------------------------------*/



			/** state (CLAIM) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "CLAIM", state10_enter_exec, "fddi_mac_v4 [CLAIM enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [CLAIM enter execs]", state10_enter_exec)
				{
				/* Initialize ring variable values if this is the	*/
				/* first station to start up in this ring. 			*/
				if (Fddi_Num_Stations == 0)
					{
					Fddi_Tk_Blocked = 0;
					Fddi_Num_Registered = 0;
					Fddi_Min_Station = 0;
					}
				
				/* Register the station's object id in a global table.  This	*/
				/* table is used by the mechanism which improves simulation		*/
				/* efficiency by 'jumping over' idle periods rather than		*/
				/* circulating an unusable token. */
				fddi_station_register (my_address);
				
				/* Determine if token passing activities are to be traced. 	*/
				tk_trace_on = op_prg_odb_ltrace_active ("fddi_tk");
				
				/* Using the object and attribute id, obtain the value of  	*/
				/* the value of TTRT requested by this station. 			*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Requested TTRT", &T_Req)	== OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read requested TTRT attribute.", OPC_NIL, OPC_NIL);
					}
				
				t_opr_value_changed = OPC_FALSE;
				
				if (Fddi_Claim_Start)
					{
					/* T_Opr variable is initialized when first start */
					Fddi_T_Opr = T_Req;
				
					/* The flag indicating that the claim process is just */
					/* beginning may now be cleared. */
					Fddi_Claim_Start = 0;
				 	}
				
				/* The lowest value of T_Req becomes T_Opr for the ring as a whole. */
				if (T_Req < Fddi_T_Opr)
					{
					/* The T_Req for this station is lower than any other to date */
					/* so it is installed in the T_Opr variable. */
					Fddi_T_Opr = T_Req;
				
					/* Set a flag to indicate that t_opr value has changed */
					t_opr_value_changed = OPC_TRUE;
				 	}
				
				/* Request a self interrupt from the Simulation Kernel at the current */
				/* time so that after all stations have executed their claim states, */
				/* they can proceed with initializations.  This is necessary */
				/* because some initializations are based in the value of T_Opr */
				/* and it must therefore be known that all stations have settled */
				/* on a final value. */
				evh = op_intrpt_schedule_self (op_sim_time (), 0);
				if (op_ev_valid (evh) == OPC_FALSE)
					{
					fddi_mac_error ("Unable to schedule self interrupt for initialization.",
						OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"fddi_mac_v4")


			/** state (CLAIM) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "CLAIM", "fddi_mac_v4 [CLAIM exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [CLAIM exit execs]", state10_exit_exec)
				{
				/* Generate a log message indicating that the operative value of TTRT	*/
				/* for this ring has been set to the minimum of all TTRTs sepcified		*/
				/* by the nodes connected to this ring.									*/
				if (t_opr_value_changed == OPC_TRUE)
					fddi_notif_treq_minimum_log_write (ring_id, fddi_attrs_ptr->fddi_t_opr);
				
				/* Generate a log message if the TTRT value is less than sum of			*/
				/* following variables.													*/
				/*		1. Sum of sync.bandwidth allocations.							*/
				/*		2. Maximum Size frame transmission time.						*/
				/*		3. Total Ring Latency.											*/
				/* OR  																	*/
				/* if TTRT is not in the following range                   				*/
				/*         T_min (4ms) < TTRT < T_max (165 ms)             				*/
				/*if (Fddi_T_Opr <															*/
				/*		(total_sync_bandwidth * Fddi_T_Opr) +								*/
				/*		(36000/FDDI_TX_RATE) +												*/
				/*		(Fddi_Num_Stations * Fddi_St_Latency) +								*/
				/*		((Fddi_Num_Stations+1) * Fddi_Prop_Delay))							*/
				/*	{																		*/
				/*	fddi_notif_ttrt_error_log_write (Fddi_T_Opr, T_OPR_EXCEEDS_CONSTRAINT);	*/
				/*	}																		*/
				
				if ((Fddi_T_Opr < 0.004) || (Fddi_T_Opr > 0.165))
					{
					fddi_notif_ttrt_error_log_write (Fddi_T_Opr, TTRT_OUTOF_RANGE);
					}
				}
				FSM_PROFILE_SECTION_OUT (state10_exit_exec)


			/** state (CLAIM) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "CLAIM", "INIT", " ", "fddi_mac_v4 [CLAIM -> INIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (REG) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "REG", state11_enter_exec, "fddi_mac_v4 [REG enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [REG enter execs]", state11_enter_exec)
				{
				/* The first station to initialize assigns a unique ring ID		*/
				/* and a unique station address for all stations on the ring.	*/
				
				/* Determine if ODB tracing is active.							*/
				if (op_sim_debug ())
					fddi_trace_active = op_prg_odb_ltrace_active ("fddi");
				
				
				/* The MAC is connected to a neighboring node.  The			*/
				/* different kinds of neighbors that it can have are:		*/
				/*	1.Hub: indicates that the surrounding node shares the	*/
				/*	  the available bandwidth with other nodes connected	*/
				/*	  to the hub. Change the "operational mode" of this		*/
				/*	  MAC to "Shared" if set to "Switched".					*/
				/*															*/
				/*	2.Another Node: in this case, the working of this		*/
				/*	  process depends upon the "operational mode" of that	*/
				/*	  neighbor.												*/
				/*	    this_mac_op_mode	neighbor_op_mode	action		*/
				/*	    ----------------	----------------	------		*/
				/*	  1. Shared				Shared				nothing		*/
				/*	  2. Shared				Switched			change this MAC to switched.		*/
				/*	  3. Switched			Shared				<neighbor will change to switched.>	*/
				/*	  4. Switched			Switched			nothing.	*/
				/*															*/
				/*	3.LAN node: The LAN node always operates in switched	*/
				/*	  mode. Change the "operational mode" of this MAC to	*/
				/*	  "Switched", if set to "Shared". If it is connected to	*/
				/*	  a LAN which is not of FDDI technology, simply			*/
				/*	  disable this MAC (i.e., treat it like not connected.)	*/
				
				/* Obtain the node MAC attribute id 					*/
				op_ima_obj_attr_get (my_objid, "MAC Parameters", &mac_comp_objid);
				mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				
				/* Determine the mode in which this MAC operates.			*/
				op_ima_obj_attr_get (mac_attr_objid, "Operational Mode", &mode);
				mac_operational_mode = (mode == OPC_TRUE) ? FddiC_Mac_Switched : FddiC_Mac_Shared;
					
				/* Obtain the destination mac "module" information. Apart	*/
				/* from being useful for determining its operational mode,	*/
				/* it will also be used while using the "transmission		*/
				/* efficiency" simulation efficiency feature.				*/
				oms_tan_destination_info_obtain (my_objid, OMSC_TAN_STRM_INVALID, &dest_mac_objid, &dest_strm_index);
				
				/* Check if the destination MAC defines the "operational	*/
				/* mode" attribute.											*/
				if (op_ima_obj_attr_exists (dest_mac_objid, "MAC Parameters") == OPC_TRUE)
					{
					op_ima_obj_attr_get (dest_mac_objid, "MAC Parameters", &neighbor_mac_comp_objid);
					neighbor_mac_attr_objid = op_topo_child (neighbor_mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
						
					/* Obtain the operational mode of the neighboring node	*/
					op_ima_obj_attr_get (neighbor_mac_attr_objid, "Operational Mode", &neighbor_op_mode);
						
					if (neighbor_op_mode != mac_operational_mode)
						{
						/*	Set the MAC operation mode to "switched" for	*/
						/*	both the MACs. This node will just set its own	*/
						/*	operational mode to "switched", if not already.	*/
						/*	The other node will set its operational mode	*/
						/*	it gets to this stage in its event processing.	*/
						if (mac_operational_mode == FddiC_Mac_Shared)
							{
							if (fddi_trace_active == OPC_TRUE)
								{
								op_prg_odb_print_major ("Note from FDDI MAC layer process:",
									"Changing operational mode from \"Shared\" mode to \"Switched\".",
									"(this is because this node is connected to a node which",
									"operates in the \"Switched\" mode.)",
									OPC_NIL);
								}
				
							/* Generate a log message indicating the operational mode */
							fddi_notif_mode_change_log_write (1);
				
							/* Set the operational mode of the to switched.	*/
							mac_operational_mode = FddiC_Mac_Switched;
							op_ima_obj_attr_set (mac_attr_objid, "Operational Mode", FddiC_Mac_Switched);
							}
						}
					}
				else
					{
					/* The following is not a very robust assumption: The	*/
					/* neighbor must be HUB node. This will be detected,	*/
					/* caught,and reported in a future test. Set the MAC'	*/	
					/* operational mode to "Shared" as the hub shares the	*/
					/* bandwidth amongst all of its connected nodes.		*/
					if (mac_operational_mode == FddiC_Mac_Switched)
						{
						if (fddi_trace_active == OPC_TRUE)
							{
							op_prg_odb_print_major ("Note from FDDI MAC layer process:",
								"Changing operational mode from \"Switched\" mode to \"Shared\".",
								"(this is because this node is connected to a hub node which",
								"always operates in the \"Shared\" mode.)",
								OPC_NIL);
							}
				
						/* Generate a log message indicating the operational mode */
						fddi_notif_mode_change_log_write (2);
				
						/* Set the operational mode of the to shared.		*/
						mac_operational_mode = FddiC_Mac_Shared;
						op_ima_obj_attr_set (mac_attr_objid, "Operational Mode", FddiC_Mac_Shared);
						}
					}
				
				/* Obtain the ring ID. 										*/
				op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &ring_id);
					
				/* Determine whether this ring has already been registered.	*/
				/* This ring should only be registered if it has not		*/
				/* already been done. 										*/
				status = fddi_ring_register_status_get (ring_id, my_objid);
				if (status != RING_ALREADY_REGISTERED)
					{	
					/* Create a list of module object id's on the ring.		*/
					ring_mod_objid_list = op_prg_list_create ();
					
					/* Enter the local MAC module object id into the list.	*/
					op_prg_list_insert (ring_mod_objid_list, &my_objid, OPC_LISTPOS_TAIL);
						
					/* Check the type of destination node.  If this is a LAN,	*/
					/* then do not treat it as a node through which traffic can	*/
					/* be switched.												*/
					op_prg_list_init (&proc_record_list);
					oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_list,
						"node objid",	OMSC_PR_OBJID,	op_topo_parent (dest_mac_objid),
						"module objid",	OMSC_PR_OBJID,	dest_mac_objid,
						"node_type",	OMSC_PR_STRING,	"lan_mac",
						OPC_NIL);
				
					if (mac_operational_mode == FddiC_Mac_Shared || 
						op_prg_list_size (&proc_record_list) > 0)
						{
						/* Find the transmitter, which will identify any link connected.*/
						tx_objid = op_topo_assoc (my_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
						
						/* Obtain the neigboring node object id (with a MAC). 	*/
						if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
							fddi_mac_error ("Error in ring registration.",
								"Incomplete Ring configuration.", 
								"No outgoing FDDI link from a MAC this node.");
						next_link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
						next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
						
						/* There are two possible outbound associations for 	*/
						/* duplex links											*/
						if (next_node_objid == own_node_objid)
							next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 1);
						
						/* This function will return the next node containing 	*/
						/* a MAC module on this ring.  It also resturns an		*/
						/* indication for continue traversing through the nodes	*/
						/* to find the neighbor MAC.							*/
						continue_traversing = OPC_FALSE;
						next_mac_node_objid = fddi_get_next_node_id (own_node_objid, &next_node_objid, &continue_traversing);
						}
						
					if (continue_traversing == OPC_TRUE)
						{
						/* We don't need to continue traversing through		*/
						/* the next MAC to find all member sof this ring.	*/
						}
					else
						{
						if (mac_operational_mode == FddiC_Mac_Switched &&
							op_prg_list_size (&proc_record_list) == 0)
							{
							/* Insert the found MAC objid into the list.		*/
							mac_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid));
							*mac_objid_ptr = dest_mac_objid;
							op_prg_list_insert (ring_mod_objid_list, mac_objid_ptr, OPC_LISTPOS_TAIL);
							}
						else
							{
							/* This function will return the link which was used to	*/
							/* get to this node.									*/
							next_link_objid = fddi_get_next_link_id (next_mac_node_objid, next_node_objid);
						
							/* The stations on the ring are traversed to find the 	*/
							/* objid of the mac modules.							*/
							while (next_mac_node_objid != own_node_objid)
								{
								/* Obtain the mac module object id by associating	*/
								/* the pt-to-pt tx and rx. 							*/
								rx_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
								if (op_topo_parent (rx_objid) != next_mac_node_objid)
									rx_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
								
								/* Insert the found MAC objid into the list.		*/
								mac_objid_ptr = (Objid*) op_prg_mem_alloc (sizeof (Objid));
								*mac_objid_ptr = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE, 0);
								op_prg_list_insert (ring_mod_objid_list, mac_objid_ptr, OPC_LISTPOS_TAIL);
						
								tx_objid = op_topo_assoc (*mac_objid_ptr, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);	
								if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
									fddi_mac_error ("Error in ring registration.",
										"Incomplete Ring configuration.", 
										"No outgoing FDDI link from a MAC this node.");
								next_link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
								next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
								
								/* There are two possible outbound associations for	*/
								/* duplex links										*/
								if (next_node_objid == next_mac_node_objid)
									next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 1);
								
								/* This function will return the next node 			*/
								/* containing a MAC module on this ring.			*/
								next_mac_node_objid = fddi_get_next_node_id (next_mac_node_objid, &next_node_objid, &continue_traversing);
								
								/* This function will return the link which was used*/
								/* to get to this node.								*/
								next_link_objid = fddi_get_next_link_id (next_mac_node_objid, next_node_objid);
								}
							}
						}
					
					/* Register the ring id's for all the stations on the	*/
					/* same ring.											*/
					status = RING_REGISTER;
					fddi_ring_id_resolve (&ring_id, "Ring ID", ring_mod_objid_list, &status);
					
					/* Now that the ring id's have been registered for all	*/
					/* the stations along a ring, the station addresses can	*/
					/* be registered.										*/
					lowest_addr = fddi_address_resolve (ring_mod_objid_list, "Address", ring_id, ADDR_REGISTER);		
					
					/* Register the addresses of the stations on the ring to	*/
					/* the global MAC address pool. We will call a different	*/
					/* function if all the addresses dynamically assigned, so	*/
					/* that they can be re-assigned if necessary.				*/
					if (lowest_addr == ADDR_DYNAMIC)
						oms_aa_address_resolve_ring (oms_aa_handle, ring_mod_objid_list);
					else
						oms_aa_address_verify_ring (oms_aa_handle, ring_mod_objid_list, lowest_addr);
						
					/* Assign any synchronous bandwidth proprotions, if auto-calculation was chosen.    */
					total_sync_bandwidth = fddi_sync_bandwidth_assign ("Synchronous Bandwidth", ring_mod_objid_list, ring_id);
					}
					
				/* Determine if background traffic is in play in this simulation. We will provide	*/
				/* notification to the user that s/he should not expect background traffic to change*/
				/* the utilization, thoughput, and delays of the FDDI layers of the network. 		*/
				if (oms_basetraf_set_bgutil_for_demands())
					{
					/* Obtain access to the simulation log prior to reporting on the 		*/
					/* interaction (or lack thereof) between FDDI and bkg traffic.			*/
					/* (Note: these functions are already safe against redundant calls, so 	*/
					/* no need to implement a check for that here. 							*/
					fddi_notif_log_handles_init ();
					fddi_notif_tim_exists_write ();
					}
				
				/* If operating in switched mode, create a list for the frames that are	*/
				/* received from the lower layer and waiting to be serviced.			*/
				if (mac_operational_mode == FddiC_Mac_Switched)
					fddi_frame_list_ptr = op_prg_list_create ();
				
				/* Register the operation mode into process registry to be read, if		*/
				/* any, by a neighbor bridge/switch module running RSTP.				*/
				if (mac_operational_mode == FddiC_Mac_Switched)
					oms_pr_attr_set (own_process_record_handle, "operation_mode", OMSC_PR_INT32, StbC_Full_Duplex_Mac, OPC_NIL);
				else
					oms_pr_attr_set (own_process_record_handle, "operation_mode", OMSC_PR_INT32, StbC_Half_Duplex_Mac, OPC_NIL);
				
				/* Schedule a self interrupt for this module to allow other		*/
				/* FDDI rings to register their rings.							*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"fddi_mac_v4")


			/** state (REG) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "REG", "fddi_mac_v4 [REG exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [REG exit execs]", state11_exit_exec)
				{
				/* Check if this FDDI MAC is for a port in a bridge or switch	*/
				/* node.  In this case, the MAC will not participate in any		*/
				/* encapsulation/decapsulation of frames, nor will it record	*/
				/* any statistics.												*/
				op_prg_list_init (&proc_record_handle_list);
				oms_pr_process_discover (OPC_OBJID_INVALID, 	&proc_record_handle_list, 
							"node objid", 	OMSC_PR_OBJID, 		own_node_objid, 
							"protocol", 	OMSC_PR_STRING, 	"bridge",
							OPC_NIL);
				
				/* If the surrounding node is a bridge/switch node, the list */
				/* will contain an element to indicate that another process in	*/
				/* this node has registered itself as a bridge/switch.			*/
				if (op_prg_list_size (&proc_record_handle_list) == 1)
					{
					mac_is_bridge_port = OPC_TRUE;
					}
				
				/* Deallocate process registry information.	*/
				while (op_prg_list_size (&proc_record_handle_list))
					op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
				/* Check if this FDDI MAC is for a port in a gateway node.	*/
				op_prg_list_init (&proc_record_handle_list);
				oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list, 
					"node objid", 		OMSC_PR_OBJID, 		own_node_objid, 
					"gateway node", 	OMSC_PR_STRING, 	"gateway",
					OPC_NIL);
				
				/* If the surrounding node is a gateway node, the list			*/
				/* will contain an element to indicate that another process in	*/
				/* this node has registered itself as a gateway.				*/
				mac_port_of_a_gateway_node = OPC_FALSE;
				if (op_prg_list_size (&proc_record_handle_list) > 0)
					{
					mac_port_of_a_gateway_node = OPC_TRUE;
					}
				
				/* Deallocate process registry information.						*/
				while (op_prg_list_size (&proc_record_handle_list))
					op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
				/* Obtain the station's address.  This is an attribute of this	*/
				/* process. Addressing is simplified by simply using integers,	*/
				/* and only one mode.  This mode is 16 bit addressing unless	*/
				/* the packet format 'fddi_mac_fr' is modified.					*/
				mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				if (op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_mac_address) == OPC_COMPCODE_FAILURE)
					{
					fddi_mac_error ("Unable to read station address attribute.", OPC_NIL, OPC_NIL);
					}
				
				my_address = integer_mac_address;
				
				/* Register station's MAC address into model-wide 			*/
				/* registery, since the address assignment is final now.	*/
				oms_pr_attr_set (own_process_record_handle, 
					"address",		OMSC_PR_INT64,		my_address,
					"mc_address",	OMSC_PR_POINTER, 	&my_address,
					OPC_NIL);
				
				if (mac_operational_mode != FddiC_Mac_Not_Connected)
					{
					/* Using the object id, obtain the ring id.  The	*/
					/* ring id is used by macros defined in the	header	*/
					/* block to obtain "ring-global" values shared by	*/
					/* all stations on a ring.							*/
					if (op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &ring_id) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to get Ring ID attribute.", OPC_NIL, OPC_NIL);
						}
					
					/* Determine if the mac layer will operate in "promiscuous mode".	*/
					/* If enabled, this process receives every packet placed on the		*/
					/* ring and sends a copy of it to the higher layer.					*/
					if (op_ima_obj_attr_get (mac_attr_objid, "Promiscuous Mode", &promiscuous) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error ("Unable to read process attribute (promiscuous).", OPC_NIL, OPC_NIL);
						}
				
					/* Register the protocol attribute and the station address of this process into the model-wide registry. */
					oms_pr_attr_set (own_process_record_handle,
									"identifier",	OMSC_PR_NUMBER,		(double) ring_id,
									"promiscuous",	OMSC_PR_NUMBER,		(double) promiscuous,
									 OPC_NIL);
				
					/* Obtain the data structure for FDDI Ring Attributes. */
					fddi_attrs_ptr = (FddiT_Ring_Attrs*) fddi_ring_attr_ptr_get (ring_id);
				
					/* Obtain the station latency for tokens and	*/
					/* frames.  Default value is 100 nanoseconds.	*/
					/* Read in the attribute only if it hasn't been	*/
					/* read in already								*/
					if (FDDIC_ST_LATENCY_INVALID == Fddi_St_Latency)
						{
						if (op_ima_sim_attr_exists ("FDDI Station Latency"))
							{
							op_ima_sim_attr_get (OPC_IMA_DOUBLE, "FDDI Station Latency", &Fddi_St_Latency);
							}
						else
							{
							Fddi_St_Latency = 100.0e-09;
							}
						}
					
					/* Obtain the propagation delay separating stations.  This	*/
					/* value is in seconds with default value 3.3 microseconds. */
					/* Read in the attribute only if it hasn't been	*/
					/* read in already								*/
					if (FDDIC_PROP_DELAY_INVALID == Fddi_Prop_Delay)
						{
						if (op_ima_sim_attr_exists ("FDDI Hop Propagation Delay"))
							{
							op_ima_sim_attr_get (OPC_IMA_DOUBLE, "FDDI Hop Propagation Delay", &Fddi_Prop_Delay);
							}
						else
							{
							Fddi_Prop_Delay = 3.3e-06;
							}
						}
					
					/* Derive the Delay for a 'hop' of a freely circulating packet. */
					Fddi_Tk_Hop_Delay = Fddi_Prop_Delay + Fddi_St_Latency;
				
					/* 	Determine if the model is to make use of the 	*/
					/* 'transmission efficiency' mechanism.  If yes, 	*/ 
					/* 	packet will be delivered to the destination MAC	*/
					/* 	directly instead of going through different 	*/ 
					/*	objects like transmitter, link, receiver etc.	*/				
					fddi_tx_accelerate_attr_read ();
				
					/* Create an Interface Control Information structure	*/
					/* to use when delivering received frames to the LLC.	*/
					to_llc_ici_ptr = op_ici_create ("fddi_mac_ind");
					if (to_llc_ici_ptr == OPC_NIL)
						{
						fddi_mac_error ("Unable to create ICI for frame delivery to LLC.", OPC_NIL, OPC_NIL);
						}
				
					/* Register Stat Handles */
					packet_load_handle 		= op_stat_reg ("FDDI.Load (packets)", 						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_load_handle			= op_stat_reg ("FDDI.Load (bits)", 							OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					packet_sec_load_handle 	= op_stat_reg ("FDDI.Load (packets/sec)",					OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_sec_load_handle		= op_stat_reg ("FDDI.Load (bits/sec)",   					OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					packet_thru_handle		= op_stat_reg ("FDDI.Traffic Received (packets)",			OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_thru_handle 		= op_stat_reg ("FDDI.Traffic Received (bits)",   			OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					packet_sec_thru_handle 	= op_stat_reg ("FDDI.Traffic Received (packets/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_sec_thru_handle 	= op_stat_reg ("FDDI.Traffic Received (bits/sec)",   		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					ete_handle 				= op_stat_reg ("FDDI.Delay (sec)", 			  				OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					global_ete_handle 		= op_stat_reg ("FDDI.Delay (sec)", 			  				OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
					mac_delay_gstathandle	= op_stat_reg ("FDDI.Media Access Delay (sec)",				OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
					/* If we are a part of a bridge or switch node, then we can	*/
					/* not be the final destination of a MAC frame. Hence,		*/
					/* update our status in the address pool.					*/
					if (mac_is_bridge_port == OPC_TRUE)
						oms_aa_dest_status_set (oms_aa_handle, (int) my_address, OmsC_Aa_Invalid_Destination);
					}
				
				/************************************************************************/
				/* This process can be simultaneously used to send/receive packets both	*/
				/* from IP and IPX. Since IP and IPX are implemented as separate stacks	*/
				/* each network layer can have a pair of streams associated with the	*/
				/* surrounding module. Use the OMS Process Registry to find out if both	*/
				/* or just one of the two are present in this node. For each network	*/
				/* layer implementation that is present, determine the incoming and		*/
				/* outgoing packet stream index.										*/
				/************************************************************************/
				
				
				/************************************************************************/
				/*					Find out if the IPX stack is present.				*/
				/************************************************************************/
				
				/* Discover all processes that are neighbors of the parent module and	*/
				/* that have registered a value of 'ipx_bcast_intf' for the value of	*/
				/* the 'protocol' attribute.											*/
				op_prg_list_init (&proc_record_handle_list);
				oms_pr_process_discover (my_objid, &proc_record_handle_list,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (my_objid)),
					"protocol",  		OMSC_PR_STRING, "ipx_bcast_intf",
					OPC_NIL);
					
				/* For each ethernet data link implementation, there should be just one	*/
				/* neighbor module hosting the 'ipx_bcast_intf' process. If this is		*/
				/* true then obtain the object ID of that neighbor module.				*/
				if (op_prg_list_size (&proc_record_handle_list) == 1)
					{
					/* Else, access the single process record handle.					*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
					/* Obtain the value of the 'protocol' attribute published by the	*/
					/* IPX process.														*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
						OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Determine the input and output stream indices to be used when	*/
					/* sending/receiving packets from the IPX network layer.			*/
					if (oms_tan_neighbor_streams_find (
						my_objid, mod_objid, &strm_from_ipx, &strm_to_ipx) ==
						OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error (
							"Failed to determine the input and output streams from and to",
							"the IPX network layer implementation.", OPC_NIL);
						}
					}
				
				else if (op_prg_list_size (&proc_record_handle_list) == 0)
					{
					/* If there is no neighbor module hosting the ipx_bcast_intf process	*/
					/* set the values of the I/P and O/P stream state vars to OPC_INT_UNDEF */
					strm_to_ipx		= OPC_INT_UNDEF;
					strm_from_ipx	= OPC_INT_UNDEF;
					}
				
				/* If more than one neighbor module was found then flag the error and	*/
				/* exit the simulation.													*/
				else if (op_prg_list_size (&proc_record_handle_list) > 1)
					{
					fddi_mac_error (
						"Found more than one IPX Broadcast Intf. process registered in OMS PR.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (&proc_record_handle_list))
					op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
				
				/********************************************************************/
				/* Determine if an IP stack or a generic source is present  		*/
				/********************************************************************/
				
				/* Discover all processes that are neighbors of the parent module and		*/
				/* that have registered a value of 'mac_if' for the value of the 'location'	*/
				/* attribute.																*/
				op_prg_list_init (&proc_record_handle_list);
				oms_pr_process_discover (my_objid, &proc_record_handle_list,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (my_objid)),
					"location",  		OMSC_PR_STRING, "mac_if",
					OPC_NIL);
				
				/* For each FDDI data link implementation, there should be just one		*/
				/* neighbor module hosting the 'mac_if' process. If this is true then	*/
				/* obtain the object ID of that neighbor module.						*/
				if (op_prg_list_size (&proc_record_handle_list) == 1)
					{
					/* Access the single process record handle.							*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
					/* Obtain the value of the 'module objid' attribute published by	*/
					/* the mac_interface process.										*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
							OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
					
					/* Determine the input and output stream indices to be used when	*/	
					/* sending/receiving packets from the mac interface layer.			*/
					if (oms_tan_neighbor_streams_find (my_objid, mod_objid, 
							&strm_from_higher_layer, &strm_to_higher_layer) == OPC_COMPCODE_FAILURE)
						{
						fddi_mac_error (
							"Failed to determine the I/P and O/P streams from and to the mac interface",
							"network layer implementation.", OPC_NIL);
						}
				 	}
				else if (op_prg_list_size (&proc_record_handle_list) == 0)
					{
					/* If there is no neighbor module hosting the mac_if process			 */
					/* set the values of the I/P and O/P stream state vars. to OPC_INT_UNDEF */
					/* and flag an error and exit the simulation							 */
					strm_to_higher_layer		= OPC_INT_UNDEF;
					strm_from_higher_layer		= OPC_INT_UNDEF;
					}
				else if (op_prg_list_size (&proc_record_handle_list) > 1)
					{
					/* If more than one neighbor module was found then flag the error and	*/
					/* exit the simulation.													*/
					fddi_mac_error (
						"Found more than one MAC Interface process above the MAC layer", 
						"registered in the process registry", OPC_NIL);
					}
				
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (&proc_record_handle_list))
					op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				}
				FSM_PROFILE_SECTION_OUT (state11_exit_exec)


			/** state (REG) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [REG trans conditions]", state11_trans_conds)
			FSM_INIT_COND (SHARED_MODE)
			FSM_TEST_COND (SWITCHED_MODE)
			FSM_TEST_LOGIC ("REG")
			FSM_PROFILE_SECTION_OUT (state11_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 10, state10_enter_exec, ;, "SHARED_MODE", "", "REG", "CLAIM", "tr_113", "fddi_mac_v4 [REG -> CLAIM : SHARED_MODE / ]")
				FSM_CASE_TRANSIT (1, 12, state12_enter_exec, ;, "SWITCHED_MODE", "", "REG", "SWITCHED", "tr_190", "fddi_mac_v4 [REG -> SWITCHED : SWITCHED_MODE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (SWITCHED) enter executives **/
			FSM_STATE_ENTER_UNFORCED (12, "SWITCHED", state12_enter_exec, "fddi_mac_v4 [SWITCHED enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [SWITCHED enter execs]", state12_enter_exec)
				{
				/** The MAC operates in "Switched" mode. This means that	**/
				/**	the pair of FDDI MACs will have independent control of	**/
				/**	100 Mbps bandwidth available on the link. Note that all	**/
				/**	actions performed in this state are present in the		**/
				/**	"exit executives" of this state.						**/
				
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (25,"fddi_mac_v4")


			/** state (SWITCHED) exit executives **/
			FSM_STATE_EXIT_UNFORCED (12, "SWITCHED", "fddi_mac_v4 [SWITCHED exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [SWITCHED exit execs]", state12_exit_exec)
				{
				/* Obtain information about the current event.					*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/*	Determine the stream index which caused this interrupt.	*/
					intrpt_strm = op_intrpt_strm ();
					}
				else
					{
					intrpt_code = op_intrpt_code ();
					}
				
				switch (intrpt_type)
					{
					case OPC_INTRPT_STRM:
						{
						/* If the event was an arrival from the physical	*/
						/* layer, accept the packet.						*/
						if (intrpt_strm == FDDI_PHY_STRM_IN)
							{
							fddi_mac_switched_phys_pk_accept ();
							}
						else
							{
							/* Otherwise, if the event is an arrival from the	*/
							/* higher layer, accept the packet and enqueue it.	*/
							fddi_mac_llc_pk_accept ();
							}
						
						break;
						}
				
					case OPC_INTRPT_SELF:
						{
						/*	This indicates a packet transmission completion	*/
						if (intrpt_code == FddiC_Reception_End_Notify)
							{
							/*	Send the packet to higher layer.			*/
							fddi_mac_send_pk_to_llc ();
				
							/*	Check the size of frame list to see if more	*/
							/*	packets need service.						*/
							fddi_pk_list_size = op_prg_list_size (fddi_frame_list_ptr);
				
							/*	If there is atleast one packet, service it	*/
							/*	based on its transmission delay and schedule*/
							/*	its reception end notification.				*/
							if (fddi_pk_list_size > 0)
								{
								pkptr = (Packet*) op_prg_list_access (fddi_frame_list_ptr, OPC_LISTPOS_HEAD);
				
								pk_size = (double) op_pk_total_size_get (pkptr);
				
								tx_delay = pk_size / FDDI_TX_RATE;
				
								current_time = op_sim_time ();
				
								op_intrpt_schedule_self (current_time + tx_delay, FddiC_Reception_End_Notify);
								}
							}
						else
							{
							/*	Get the packet from the sub queue.				*/
							pkptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
						
							/*	Send the packet and record last tx time.		*/
							fddi_mac_switched_mode_pkt_send (pkptr);
						
							/*	Check if there are any packets waiting in 		*/
							/*	the queue. Schedule self intrpt to send 		*/
							/*	the packet.										*/
							if (op_q_empty () != OPC_TRUE)
								{
								op_intrpt_schedule_self (txn_channel_idle_time, FddiC_Tx_End);
								}
							}
						
						break;
						}
				
					default:
						{
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state12_exit_exec)


			/** state (SWITCHED) transition processing **/
			FSM_TRANSIT_FORCE (12, state12_enter_exec, ;, "default", "", "SWITCHED", "SWITCHED", "tr_192", "fddi_mac_v4 [SWITCHED -> SWITCHED : default / ]")
				/*---------------------------------------------------------*/



			/** state (START) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (13, "START", "fddi_mac_v4 [START enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [START enter execs]", state13_enter_exec)
				{
				/* Initialize few state variables and publish this process model*/
				/* in the process registry. Also, create address handle.		*/
				
				/* Obtain this station'/ object id, which is used to access		*/
				/* the station's attribute assignments.							*/
				my_objid = op_id_self ();
				
				/* Find the transmitter, which will identify any link connected.*/
				tx_objid = op_topo_assoc (my_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
				
				/* Find out the number of links connected to the transmitter.	*/
				number_of_links_connected = op_topo_assoc_count (tx_objid, 
					OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
				
				/* If there is no link, then do not register this node.			*/
				if (number_of_links_connected == 0)
					{
					mac_operational_mode = FddiC_Mac_Not_Connected;
					
					/* Address is not registered for this node */
					oms_aa_handle = OPC_NIL;
					}
				else
					{
					/* Initialize the reassembly buffer -- to be used when this MAC	*/
					/* receive segments (rather than complete packets). This is a	*/
					/* typical condition in a multiprotocol switched environment	*/
					/* (e.g., FDDI frame segments coming to Token Ring).			*/
					reassembly_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);
				
					/* Initialize simulation logging package						*/
					fddi_notif_log_handles_init ();
				
					/* Get a handle to the network-wide layer-2 address pool.		*/
					oms_aa_handle = oms_aa_address_handle_get ("MAC Addresses", "Address");
				
					/* Initialize the HSRP virtual address Info pointer					*/
					hsrp_info_ptr = OPC_NIL;
				
					/* Initialize the node to be neither bridge or router */
					mac_is_bridge_port = OPC_FALSE;
					mac_port_of_a_gateway_node = OPC_FALSE;
					own_node_objid = op_topo_parent (my_objid);
				
					/* Obtain the process's process handle.							*/
					mac_prohandle = op_pro_root (my_objid);
				
					/* Obtain the process's node objid.								*/
					next_mac_node_objid = op_topo_parent (my_objid);
					
					/* Obtain the name of the process.								*/
					op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				
					/* Register this MAC process in the model-wide registry.		*/
					own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (next_mac_node_objid,
						my_objid, mac_prohandle, proc_model_name);
				
					/* Register this protocol attribute and the MAC type of this	*/
					/* process along with the auto address handle into the			*/
					/* model-wide registry.											*/
					oms_pr_attr_set (own_process_record_handle, 
									"protocol",				OMSC_PR_STRING,		"mac",
									"mac_type",				OMSC_PR_STRING,		"fddi",
									"auto address handle", 	OMSC_PR_POINTER, 	oms_aa_handle,
									OPC_NIL);
					}
				
				/* Schedule an interrupt to move to the second phase of the		*/
				/* initialization.												*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state13_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (27,"fddi_mac_v4")


			/** state (START) exit executives **/
			FSM_STATE_EXIT_UNFORCED (13, "START", "fddi_mac_v4 [START exit execs]")


			/** state (START) transition processing **/
			FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [START trans conditions]", state13_trans_conds)
			FSM_INIT_COND (!UNCONNECTED)
			FSM_TEST_COND (UNCONNECTED)
			FSM_TEST_LOGIC ("START")
			FSM_PROFILE_SECTION_OUT (state13_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 11, state11_enter_exec, ;, "!UNCONNECTED", "", "START", "REG", "tr_194", "fddi_mac_v4 [START -> REG : !UNCONNECTED / ]")
				FSM_CASE_TRANSIT (1, 14, state14_enter_exec, ;, "UNCONNECTED", "", "START", "UNCONN", "tr_115", "fddi_mac_v4 [START -> UNCONN : UNCONNECTED / ]")
				}
				/*---------------------------------------------------------*/



			/** state (UNCONN) enter executives **/
			FSM_STATE_ENTER_UNFORCED (14, "UNCONN", state14_enter_exec, "fddi_mac_v4 [UNCONN enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [UNCONN enter execs]", state14_enter_exec)
				{
				/* Determine if ODB tracing is active.							*/
				if (op_sim_debug ())
					fddi_trace_active = op_prg_odb_ltrace_active ("fddi");
				
				/* There is no link connected to the tranceivers of this MAC. This	*/
				/* is allowed if the MAC is inside of a bridge or switch node.		*/
				/* Verify this.														*/
				if (mac_is_bridge_port == OPC_TRUE || mac_port_of_a_gateway_node == OPC_TRUE)
					{
					/* We are inside of a bridge/switch. Display a message.			*/	
					if (fddi_trace_active)
						{
						sprintf (msg0, 
							"The FDDI MAC module (objid %d) is entering the state", my_objid);
						op_prg_odb_print_minor (msg0, 
							"corresponding to a case when the MAC protocol features", 
							"for this module are not used. It may be a bridge port",
							"which is not associated with any physical ring.", OPC_NIL);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state14_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (29,"fddi_mac_v4")


			/** state (UNCONN) exit executives **/
			FSM_STATE_EXIT_UNFORCED (14, "UNCONN", "fddi_mac_v4 [UNCONN exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_v4 [UNCONN exit execs]", state14_exit_exec)
				{
				/* Ideally this FSM should remain in the enter	*/
				/* executive of this state when unconnected.	*/
				/* However, if there are spurious interrupts,it	*/
				/* will enter exit executive, where we have to 	*/
				/* handle various possibilities.				*/
				
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					/* If a packet arrives, accept and destroy */
					op_pk_destroy (op_pk_get (op_intrpt_strm ()));
					}
				}
				FSM_PROFILE_SECTION_OUT (state14_exit_exec)


			/** state (UNCONN) transition processing **/
			FSM_TRANSIT_FORCE (14, state14_enter_exec, ;, "default", "", "UNCONN", "UNCONN", "tr_116", "fddi_mac_v4 [UNCONN -> UNCONN : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (13,"fddi_mac_v4")
		}
	}




void
_op_fddi_mac_v4_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_fddi_mac_v4_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Print out values of timers, and late token counter. 				*/
		/* Also print out data about restricted mode. 						*/
		/* Also indicate if this station is operating in promiscuous mode.	*/ 
		/* (This code may be executed by the simulation debugger 			*/
		/* by invoking the command 'prodiag'). 								*/
		
		sprintf (str0, "Timers (count upwards):  TRT (%.9g), THT (%.9g)", 
			fddi_timer_value (TRT), fddi_timer_value (THT));
		sprintf (str1, "Late_ct (%d)", Late_Ct);
		op_prg_odb_print_major (str0, str1, OPC_NIL);
		
		if (restricted)
			sprintf (str0, "token is in restricted dialog with ("OPC_INT64_FMT")\n",  res_peer);
		else
			strcpy (str0, "token is unrestricted\n");
		op_prg_odb_print_major (str0, OPC_NIL);
		
		if (promiscuous == OPC_TRUE)
			{
			strcpy (str0, "station is operating in promiscuous mode\n");
			op_prg_odb_print_major (str0, OPC_NIL);
			}
		
		if (mac_is_bridge_port)
			{
			strcpy (str0, "station is not operating in encapsulation mode\n");
			op_prg_odb_print_major (str0, OPC_NIL);
			}
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_fddi_mac_v4_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_fddi_mac_v4_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_fddi_mac_v4_svar function. */
#undef ring_id
#undef THT
#undef T_Req
#undef T_Pri
#undef my_objid
#undef spawn_token
#undef my_address
#undef mac_operational_mode
#undef tk_pkptr
#undef sync_bandwidth
#undef sync_pc
#undef restricted
#undef res_peer
#undef tk_registered
#undef to_llc_ici_ptr
#undef tk_trace_on
#undef promiscuous
#undef separate_sync_queueing
#undef fddi_attrs_ptr
#undef packet_load_handle
#undef bit_load_handle
#undef packet_sec_load_handle
#undef bit_sec_load_handle
#undef packet_thru_handle
#undef bit_thru_handle
#undef packet_sec_thru_handle
#undef bit_sec_thru_handle
#undef ete_handle
#undef global_ete_handle
#undef efficient_strip
#undef dest_mac_objid
#undef dest_strm_index
#undef own_process_record_handle
#undef txn_channel_idle_time
#undef last_transmission
#undef mac_is_bridge_port
#undef fddi_frame_list_ptr
#undef t_opr_value_changed
#undef total_sync_bandwidth
#undef mac_delay_gstathandle
#undef strm_to_higher_layer
#undef strm_from_higher_layer
#undef strm_to_ipx
#undef strm_from_ipx
#undef own_node_objid
#undef mac_port_of_a_gateway_node
#undef ring_mod_objid_list
#undef oms_aa_handle
#undef reassembly_buffer
#undef mac_comp_objid
#undef mac_attr_objid
#undef hsrp_info_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_fddi_mac_v4_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_fddi_mac_v4_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (fddi_mac_v4)",
		sizeof (fddi_mac_v4_state));
	*init_block_ptr = 26;

	FRET (obtype)
	}

VosT_Address
_op_fddi_mac_v4_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	fddi_mac_v4_state * ptr;
	FIN_MT (_op_fddi_mac_v4_alloc (obtype))

	ptr = (fddi_mac_v4_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "fddi_mac_v4 [START enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_fddi_mac_v4_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	fddi_mac_v4_state		*prs_ptr;

	FIN_MT (_op_fddi_mac_v4_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (fddi_mac_v4_state *)gen_ptr;

	if (strcmp ("ring_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ring_id);
		FOUT
		}
	if (strcmp ("THT" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->THT);
		FOUT
		}
	if (strcmp ("T_Req" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T_Req);
		FOUT
		}
	if (strcmp ("T_Pri" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->T_Pri);
		FOUT
		}
	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("spawn_token" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spawn_token);
		FOUT
		}
	if (strcmp ("my_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_address);
		FOUT
		}
	if (strcmp ("mac_operational_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_operational_mode);
		FOUT
		}
	if (strcmp ("tk_pkptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tk_pkptr);
		FOUT
		}
	if (strcmp ("sync_bandwidth" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sync_bandwidth);
		FOUT
		}
	if (strcmp ("sync_pc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sync_pc);
		FOUT
		}
	if (strcmp ("restricted" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->restricted);
		FOUT
		}
	if (strcmp ("res_peer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->res_peer);
		FOUT
		}
	if (strcmp ("tk_registered" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tk_registered);
		FOUT
		}
	if (strcmp ("to_llc_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_llc_ici_ptr);
		FOUT
		}
	if (strcmp ("tk_trace_on" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tk_trace_on);
		FOUT
		}
	if (strcmp ("promiscuous" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->promiscuous);
		FOUT
		}
	if (strcmp ("separate_sync_queueing" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->separate_sync_queueing);
		FOUT
		}
	if (strcmp ("fddi_attrs_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->fddi_attrs_ptr);
		FOUT
		}
	if (strcmp ("packet_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_load_handle);
		FOUT
		}
	if (strcmp ("bit_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_load_handle);
		FOUT
		}
	if (strcmp ("packet_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_load_handle);
		FOUT
		}
	if (strcmp ("bit_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_load_handle);
		FOUT
		}
	if (strcmp ("packet_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_thru_handle);
		FOUT
		}
	if (strcmp ("bit_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_thru_handle);
		FOUT
		}
	if (strcmp ("packet_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_thru_handle);
		FOUT
		}
	if (strcmp ("bit_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_thru_handle);
		FOUT
		}
	if (strcmp ("ete_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_handle);
		FOUT
		}
	if (strcmp ("global_ete_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_handle);
		FOUT
		}
	if (strcmp ("efficient_strip" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->efficient_strip);
		FOUT
		}
	if (strcmp ("dest_mac_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_mac_objid);
		FOUT
		}
	if (strcmp ("dest_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_strm_index);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("txn_channel_idle_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->txn_channel_idle_time);
		FOUT
		}
	if (strcmp ("last_transmission" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->last_transmission);
		FOUT
		}
	if (strcmp ("mac_is_bridge_port" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_is_bridge_port);
		FOUT
		}
	if (strcmp ("fddi_frame_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->fddi_frame_list_ptr);
		FOUT
		}
	if (strcmp ("t_opr_value_changed" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->t_opr_value_changed);
		FOUT
		}
	if (strcmp ("total_sync_bandwidth" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->total_sync_bandwidth);
		FOUT
		}
	if (strcmp ("mac_delay_gstathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_delay_gstathandle);
		FOUT
		}
	if (strcmp ("strm_to_higher_layer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_to_higher_layer);
		FOUT
		}
	if (strcmp ("strm_from_higher_layer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_from_higher_layer);
		FOUT
		}
	if (strcmp ("strm_to_ipx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_to_ipx);
		FOUT
		}
	if (strcmp ("strm_from_ipx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_from_ipx);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("mac_port_of_a_gateway_node" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_port_of_a_gateway_node);
		FOUT
		}
	if (strcmp ("ring_mod_objid_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ring_mod_objid_list);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	if (strcmp ("reassembly_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reassembly_buffer);
		FOUT
		}
	if (strcmp ("mac_comp_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_comp_objid);
		FOUT
		}
	if (strcmp ("mac_attr_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_attr_objid);
		FOUT
		}
	if (strcmp ("hsrp_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_info_ptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

