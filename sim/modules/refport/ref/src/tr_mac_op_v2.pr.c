/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tr/tr_mac_op_v2.pr.c (130778 bytes, 3719 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: tr_mac_op_v2.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char tr_mac_op_v2_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Includes */
#include	"tr_addr_resolve_sup.h"
#include	"tr_notif_log_support.h"
#include	"oms_pr.h"
#include	"oms_tan.h"
#include	"tr_support.h"
#include	"oms_auto_addr_support.h"
#include	"oms_pkt_analyzer.h"
#include	"oms_vlan_support.h"
#include	"bridge_header.h"
#include	"hsrp.h"

/* Different types of self intrpts	*/
/* a PDU transmission just ended.	*/
#define TRC_PDU_END			0

/* I flag is now set */
#define TRC_I_SET			1

/* a stack mod is over */
#define TRC_STACKS_MOD		2

/* time to forward token */
#define TRC_FORWARD_TOKEN	3

/* indicator to not change token attrs */
#define TRC_NO_CHANGE		-1

/* field identifiers for packet formats */
/* type of packet -- token or frame		*/
#define TYPE			0

/* TYPE can be either TOKEN or FRAME */
#define TOKEN			0
#define FRAME			1

/* priority of packet */
#define PRIORITY		1

/* reserve level of packet */
#define RESERVE			2

/* source address */
#define SA				3

/* destination address */
#define DA				4

/* last sent MAC identifier field.	*/
#define LSMID			5

/* Transition macro definitions.	*/
#define	UNCONNECTED		(mac_operational_mode == TrC_Mac_Not_Connected)
#define	SHARED_MODE		(mac_operational_mode == TrC_Mac_Shared)
#define	SWITCHED_MODE	(mac_operational_mode == TrC_Mac_Switched)

/* Flags indicating the reason for  */
/* generating simulation logs.		*/
#define SH_TO_SW_MODE   1
#define SW_TO_SH_MODE	2

/* initialization process for switched mode of operation.	*/
#define	SW_MODE_INIT	{tr_switched_mode_init ();}

/* stream index on which frames arrive from physical layer */
#define PHY_IN_STRM		0

/* stream index on which frames arrive from physical layer */
#define PHY_OUT_STRM	0

#define	TRC_BROADCAST_ADDR	-1
#define	TRC_BRIDGE_BROADCAST_ADDR	-2
#define TRC_PVST_BPE_MCAST_ADDR 	-4

/* operations */
/* store token before starting to transmit */
#define XMT_FRAME									\
		{											\
		Tr_THT = op_sim_time ();					\
		Tr_F_MA = 0;								\
		tr_xmt_frame();								\
		}

/* take the packet off the stream and take care of it */
#define RCV_OP										\
		{											\
		Tr_Pkptr = op_pk_get (op_intrpt_strm ());	\
		tr_frame_received ();						\
		op_pk_destroy (Tr_Pkptr);					\
		}

/* enqueue the packet arriving from the llc */
#define ENQ_PDU		{tr_enq_pdu();}

/* return the maximum of two numbers */
#define MAX(A, B)	((A)>(B)?(A):(B))

/* condition mnemonics */
/* true if packet is a token */
#define	IS_TOKEN		(tr_pk_info(TYPE, Tr_Pkptr)==TOKEN)

/* true if packet is a frame */
#define IS_FRAME		(tr_pk_info(TYPE, Tr_Pkptr)==FRAME)

/* the priority of the AC (Access Control) of the received token */
#define	TK_P			(tr_token_priority(Tr_Token))

/* the reservation of the AC (Access Control) of the received token */
#define	TK_R			(tr_token_reserve(Tr_Token))

/* the priority of the AC (Access Control) of the received frame */
#define	FR_P			(tr_frame_priority(Tr_Pkptr))

/* the reservation of the AC (Access Control) of the received frame */
#define	FR_R			(tr_frame_reserve(Tr_Pkptr))

/* priority of frame this station wants to send next.  Referred to in spec as Pm. */
#define	MY_FR_P			(Tr_Pm)

/* condition such that the priority of the frame this station wants to send is */
/* equal to or higher than the token it just received */
#define	FRAME_PRIO_GOOD	((tr_attrs_ptr->Tk_Block_Base_Station == -1) && (Tr_Token != OPC_NIL) && (TK_P <= Tr_Pm))

/* there are no frames to send */
#define	SUBQ_EMPTY		(op_subq_stat (0, OPC_QSTAT_PKSIZE) == 0.0)

/* the top value of the Sx stack */
#define	SX				(Tr_R_Sx)
#define SR				(Tr_R_Sr)

/* transition mnemonics */
/* transition that occurs when a frame is received from physical layer */
#define RCV_FRAME		(tr_phy_arrvl ())

/* checks to see if interrupt was caused by the end of the trans */
/* of a PDU */
#define PDU_END			(tr_pdu_end ())

/* checks to see if interrupt was caused by an I flag set */
#define I_FLAG_SET		(tr_i_flag_set ())

/* determine whether sending another packet can be done */
/* without causing expiration of the token holding timer */
#define TEST_THT		(tr_test_tht ())

/* transitions from state 0: repeat -> other states */
/* transition from repeat -> tx data_fr */
#define	READY_TO_XMT 	(FRAME_PRIO_GOOD)

/* transition from repeat -> tx zeros & modify stacks */
#define	RESTACK_OP		((MY_FR_P<SX) && (TK_P==SX) && (Tr_Token != OPC_NIL) && (tr_attrs_ptr->Tk_Block_Base_Station == -1))	

/* forward the token */
#define FORWARD_TOKEN	(tr_forward_token_test ())

/* xmts are done.  transition from tx data_fr -> tx fill & await MA */
#define TX_DONE			(PDU_END && ((Tr_Tk_Prio > MY_FR_P) || TEST_THT))	

/* transitions from state 2: tx fill & await MA */
/* MA flag set, so forward token */
#define TK_XMIT			(Tr_F_MA)

/* transitions from state 3: tx fill & strip frames -> other states */
/* go back to repeat mode */
#define GO_REPEAT		(I_FLAG_SET)

#define SELF_NOTIFICATION (op_intrpt_type()==OPC_INTRPT_SELF)

/* transition from tx zeros & mod stacks -> tx fill & strip SFS */
/* (this transition is default) */

/* transitions from state 5: tx fill & strip SFS		*/
/* transition from tx fill & strip SFS -> repeat mode	*/
/* (this is a default transition.)						*/

/* Function declarations			*/

/* Called by tr_llc_interface_v2	*/
EXTERN_C_BEGIN
int			tr_pk_info (int what, Packet* pkptr);
OpT_Int64	tr_pk_info_int64 (int what, Packet* pkptr);
EXTERN_C_END
	
/* Local Functions.					*/
static void			tr_spawn_llc_interface (void);
static void			tr_stack (List* stack_ptr, int value);
static int			tr_pop (List* stack_ptr);
static int			tr_stack_top (List* stack_ptr);
static void			tr_issue_token (int priority, int reserve);
static void			tr_frame_received (void);
static void			bit_flip (void);
static int			tr_i_flag_set (void);
static int			tr_test_tht (void);
static int			tr_pdu_end (void);
static int			tr_phy_arrvl (void);
static void			tr_install_PDU_attrs (void);
static void			tr_install_token (void);
static void			tr_install_token_priority (void);
static int			tr_token_priority (Packet* pkptr);
static Packet*		tr_get_PDU (void);
static void			tr_send_packet_to_llc (Packet* pkptr, int forced);
static void			tr_send_packet (Packet* pkptr);
static void			tr_send_original_packet (Packet* pkptr);
static int			tr_forward_token_test (void);
static void			tr_forward_token (void);
static double		tr_determine_round_trip_time (void);
static void			tr_xmt_frame (void);
static void			tr_mac_error (const char* msg0, const char* msg1, const char* msg2);
static void			tr_mac_warn (const char* msg0, const char* msg1, const char* msg2);
static Objid		get_next_node_id(Objid this_node_id, Objid* hub_node_id_ptr, Boolean* stop_traversing_ptr);
static Objid		get_next_link_id(Objid next_node_id, Objid hub_node_id);
static void			tr_switched_mode_init (void);
static void 		tr_mac_endsim_intrpt_process (void* dummy_state, int dummy_code);
static Boolean		tr_mac_virtual_address_check (HsrpT_Mac_Address dest_mac_addr);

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
	double	                 		Tr_THT                                          ;	/* timers                                      */
	                        		                                                	/* value held in timer == time when last reset */
	                        		                                                	/* Timer, Holding token                        */
	int	                    		Tr_F_MA                                         ;	/* flags                                                     */
	                        		                                                	/* MA flag, set upon receipt of SA equal to stations address */
	int	                    		Tr_R_Pr                                         ;	/* registers                                                           */
	                        		                                                	/* Pr register holds value of most recently recieved AC field priority */
	int	                    		Tr_R_Rr                                         ;	/* Rr register holds value of most recently recieved AC field reservation */
	List*	                  		Tr_S_Sr                                         ;	/* these stacks store priority and reservation info */
	List*	                  		Tr_S_Sx                                         ;
	Packet*	                		Tr_Token                                        ;	/* if station doesn't have token, Tr_Token == OPC_NIL */
	                        		                                                	/* otherwise is a pointer to the token packet         */
	Packet*	                		Tr_Pkptr                                        ;	/* pointer to the current packet */
	int	                    		Tr_R_Sr                                         ;	/* value at top of stack */
	int	                    		Tr_R_Sx                                         ;
	Objid	                  		Tr_My_Objid                                     ;	/* stores objid of this module */
	OpT_Int64	              		Tr_My_Address                                   ;	/* stores address of this module */
	int	                    		Tr_My_Ring_Index                                ;	/* stores the relative address of this module */
	                        		                                                	/* in the ring.                               */
	Evhandle	               		init_evh                                        ;	/* handle for the self interrupt that indicates */
	                        		                                                	/* the last phase of the initialization.        */
	Ici*	                   		Tr_To_Llc_Ici_Ptr                               ;	/* stores pointer to the ICI that is used for */
	                        		                                                	/* outgoing to the LLC traffic                */
	int	                    		Tr_Tk_Prio                                      ;	/* stores token's priority */
	int	                    		Tr_Pm                                           ;	/* stores priority of PDU at head of queue */
	double	                 		Tr_PDU_Xmt_Time                                 ;	/* stores how much time it will take to xmt */
	                        		                                                	/* PDU at head of queue                     */
	Evhandle	               		Tr_I_Flag_Hndl                                  ;	/* handles the I flag intrpt */
	int	                    		Tr_I_Flag_Hndl_OK                               ;
	int	                    		Tr_Ring_ID                                      ;	/* for modularity, so that multiple rings */
	                        		                                                	/* can exist in the same network model.   */
	double	                 		Tr_THT_Exp                                      ;	/* Holds the THT expiration value for the station. */
	double	                 		Tr_Mod_Stacks_Time                              ;	/* Holds the mod stacks time for the station. */
	int	                    		promiscuous                                     ;
	TrT_Ring_Attrs*	        		tr_attrs_ptr                                    ;
	Stathandle	             		packet_thru_handle                              ;
	Stathandle	             		bit_thru_handle                                 ;
	Stathandle	             		packet_sec_thru_handle                          ;
	Stathandle	             		bit_sec_thru_handle                             ;
	Stathandle	             		ete_handle                                      ;
	Stathandle	             		global_ete_handle                               ;
	Objid	                  		hub_objid                                       ;
	TrT_Mac_Oper_Mode	      		mac_operational_mode                            ;
	Objid	                  		dest_mac_objid                                  ;
	int	                    		dest_strm_index                                 ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	Boolean	                		mac_is_part_of_bridge                           ;	/* Variable to store the simulation efficiency mode */
	                        		                                                	/* used by the token ring models.                   */
	TrT_Sim_Eff_Mode	       		tr_sim_eff_mode                                 ;
	List*	                  		phys_layer_pkt_list_ptr                         ;
	Stathandle	             		mac_delay_gstathandle                           ;
	int	                    		strm_to_higher_layer                            ;	/* Stream indices to and from the higher layer */
	int	                    		strm_from_higher_layer                          ;
	int	                    		strm_to_ipx                                     ;	/* Stream indices to and from the IPX stack */
	int	                    		strm_from_ipx                                   ;
	Objid	                  		own_node_objid                                  ;	/* Own node Object Identifier */
	Boolean	                		mac_port_of_a_gateway_node                      ;	/* Flag to indicate whether this node is a gateway. */
	List*	                  		ring_mod_objid_list                             ;	/* List of the module object IDs of the stations that are a */
	                        		                                                	/* part of the ring, to which also this station belongs.    */
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Handle to the network-wide station address pool for all */
	                        		                                                	/* layer-2 technologies.                                   */
	Sbhandle	               		reassembly_buffer                               ;	/* Reassembly buffer for packet segments that were segmented */
	                        		                                                	/* by the multi-protocol switch                              */
	OmsT_Pkt_Analyzer_Info*			pkt_capture_info_ptr                            ;	/* Information used for sniffing network data. */
	Objid	                  		mac_comp_objid                                  ;	/* A compound attribute having all token ring mac parameters */
	Objid	                  		mac_attr_objid                                  ;	/* The objid that corresponds to token ring mac parameters */
	HsrpT_Info*	            		hsrp_info_ptr                                   ;
	} tr_mac_op_v2_state;

#define Tr_THT                  		op_sv_ptr->Tr_THT
#define Tr_F_MA                 		op_sv_ptr->Tr_F_MA
#define Tr_R_Pr                 		op_sv_ptr->Tr_R_Pr
#define Tr_R_Rr                 		op_sv_ptr->Tr_R_Rr
#define Tr_S_Sr                 		op_sv_ptr->Tr_S_Sr
#define Tr_S_Sx                 		op_sv_ptr->Tr_S_Sx
#define Tr_Token                		op_sv_ptr->Tr_Token
#define Tr_Pkptr                		op_sv_ptr->Tr_Pkptr
#define Tr_R_Sr                 		op_sv_ptr->Tr_R_Sr
#define Tr_R_Sx                 		op_sv_ptr->Tr_R_Sx
#define Tr_My_Objid             		op_sv_ptr->Tr_My_Objid
#define Tr_My_Address           		op_sv_ptr->Tr_My_Address
#define Tr_My_Ring_Index        		op_sv_ptr->Tr_My_Ring_Index
#define init_evh                		op_sv_ptr->init_evh
#define Tr_To_Llc_Ici_Ptr       		op_sv_ptr->Tr_To_Llc_Ici_Ptr
#define Tr_Tk_Prio              		op_sv_ptr->Tr_Tk_Prio
#define Tr_Pm                   		op_sv_ptr->Tr_Pm
#define Tr_PDU_Xmt_Time         		op_sv_ptr->Tr_PDU_Xmt_Time
#define Tr_I_Flag_Hndl          		op_sv_ptr->Tr_I_Flag_Hndl
#define Tr_I_Flag_Hndl_OK       		op_sv_ptr->Tr_I_Flag_Hndl_OK
#define Tr_Ring_ID              		op_sv_ptr->Tr_Ring_ID
#define Tr_THT_Exp              		op_sv_ptr->Tr_THT_Exp
#define Tr_Mod_Stacks_Time      		op_sv_ptr->Tr_Mod_Stacks_Time
#define promiscuous             		op_sv_ptr->promiscuous
#define tr_attrs_ptr            		op_sv_ptr->tr_attrs_ptr
#define packet_thru_handle      		op_sv_ptr->packet_thru_handle
#define bit_thru_handle         		op_sv_ptr->bit_thru_handle
#define packet_sec_thru_handle  		op_sv_ptr->packet_sec_thru_handle
#define bit_sec_thru_handle     		op_sv_ptr->bit_sec_thru_handle
#define ete_handle              		op_sv_ptr->ete_handle
#define global_ete_handle       		op_sv_ptr->global_ete_handle
#define hub_objid               		op_sv_ptr->hub_objid
#define mac_operational_mode    		op_sv_ptr->mac_operational_mode
#define dest_mac_objid          		op_sv_ptr->dest_mac_objid
#define dest_strm_index         		op_sv_ptr->dest_strm_index
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define mac_is_part_of_bridge   		op_sv_ptr->mac_is_part_of_bridge
#define tr_sim_eff_mode         		op_sv_ptr->tr_sim_eff_mode
#define phys_layer_pkt_list_ptr 		op_sv_ptr->phys_layer_pkt_list_ptr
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
#define pkt_capture_info_ptr    		op_sv_ptr->pkt_capture_info_ptr
#define mac_comp_objid          		op_sv_ptr->mac_comp_objid
#define mac_attr_objid          		op_sv_ptr->mac_attr_objid
#define hsrp_info_ptr           		op_sv_ptr->hsrp_info_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	tr_mac_op_v2_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((tr_mac_op_v2_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
tr_spawn_llc_interface ()
	{
	TrT_Share*	share;
	Prohandle	the_prohandle;

	/** Spawn a process to collect packets from the LLC. **/
	FIN (tr_spawn_llc_interface ());

	/* Allocate memory for the structure. */
	share = (TrT_Share *) op_prg_mem_alloc (sizeof (TrT_Share));
	if (share == OPC_NIL)
		{
		tr_mac_error ("Unable to allocate shared structure.", OPC_NIL, OPC_NIL);
		}

	/* Insert necessary info into structure. */
	share->Pm_Ptr            = &Tr_Pm;
	share->PDU_Xmt_Time_Ptr  = &Tr_PDU_Xmt_Time;
	share->Ring              = tr_attrs_ptr;
	share->My_Address        = Tr_My_Address;
	share->promisc           = promiscuous;
	share->mac_objid		 = Tr_My_Objid;
	share->mac_op_mode		 = mac_operational_mode;
	share->bridge_port		 = mac_is_part_of_bridge;
	share->higher_layer_strm = strm_from_higher_layer;
	share->hsrp_info_ptr_ptr = &hsrp_info_ptr;
	
	/* Create the sub-process to handle incoming packets from the llc. */
	the_prohandle = op_pro_create ("tr_llc_interface_v2", share);
	if (op_pro_valid (the_prohandle) == OPC_FALSE)
		{
		tr_mac_error ("Unable to create child tr_llc_interface_v2 process.", OPC_NIL, OPC_NIL);
		}

	/* Invoke the sub-process to execute its init state. */	
	if (op_pro_invoke (the_prohandle, OPC_NIL) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_error ("Unable to invoke child tr_llc_interface_v2 process.", OPC_NIL, OPC_NIL);
        }

	/* Cause all stream interupts caused by packets		*/
	/* coming from the llc to go to the sub-process.	*/
	if (strm_from_higher_layer != OPC_INT_UNDEF)
		{
		op_intrpt_port_register (OPC_PORT_TYPE_STRM, strm_from_higher_layer, the_prohandle);
		}
	if (strm_from_ipx != OPC_INT_UNDEF)
		{
		op_intrpt_port_register (OPC_PORT_TYPE_STRM, strm_from_ipx, the_prohandle);
		}

	FOUT;
	}

static void
tr_switched_mode_init ()
	{
	/**	The MAC operates in switched mode. This procedure	**/
	/**	initializes use of this mode.						**/
	FIN (tr_switched_mode_init ());

	/*	Create a list for storing the packets arriving from lower layer.	*/
	phys_layer_pkt_list_ptr = op_prg_list_create ();
	
	/* Spawn a process to collect packets from LLC layer.	*/
	tr_spawn_llc_interface ();


	FOUT;
	}

static void
tr_stack (List* stack_ptr, int value)
	{
	int*		value_ptr;

	/** Puts a value at the top of the given stack. **/
	FIN (tr_stack (stack_ptr, value));

	/* Allocate memory for the value, and stuff value into memory. */
	value_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	if (value_ptr == OPC_NIL)
		{
		tr_mac_error ("Unable to allocate memory for stack entry.",
			OPC_NIL, OPC_NIL);
		}
	*value_ptr = value;

	/* Insert the value onto top of stack. */
	op_prg_list_insert (stack_ptr, value_ptr, OPC_LISTPOS_TAIL);

	/* Update the appropriate top-of-stack variable. */              
	if (stack_ptr == Tr_S_Sx)
		Tr_R_Sx = value;

	if (stack_ptr == Tr_S_Sr)
		Tr_R_Sr = value;

	FOUT;
	}


static int
tr_pop (List* stack_ptr)
	{
	int*		value_ptr;
	int			value;

	/** Take the value off the top of the stack. **/
	FIN (tr_pop (stack_ptr));

	/* Get value from stack. */
	value_ptr = (int*) op_prg_list_remove (stack_ptr, OPC_LISTPOS_TAIL);
	if (value_ptr == OPC_NIL)
		{
		value = -1;
		}
	else
		{
		/* Retrieve the value and free the entry's memory. */
		value = *value_ptr;
		op_prg_mem_free (value_ptr);
		}

	/* Update the appropriate top-of-stack variable. */
	if (stack_ptr == Tr_S_Sx)
		Tr_R_Sx = tr_stack_top (Tr_S_Sx);

	if (stack_ptr == Tr_S_Sr)
		Tr_R_Sr = tr_stack_top (Tr_S_Sr);

	FRET (value);
	}


static int
tr_stack_top (List* stack_ptr)
	{
	int*		value_ptr;

	/** Return the value from the top of the stack. **/
	FIN (tr_stack_top (stack_ptr, value_ptr));

	if (op_prg_list_size (stack_ptr) == 0)
		{
		FRET (-1);
		}

	value_ptr = (int*) op_prg_list_access (stack_ptr, OPC_LISTPOS_TAIL);
	if (value_ptr == OPC_NIL)
		{
		tr_mac_warn ("A NIL value entry is at head of a non-empty stack.",
			"Stack contents seem to be corrupted.", OPC_NIL);
        FRET (-1);
		}
	else
		{
		FRET (*value_ptr);
		}
	}


int
tr_pk_info (int what, Packet* pkptr)
	{
	int			value;
	const char*	field_name;

	/** Return a piece of information about a packet. **/
	FIN (tr_pk_info (what, pkptr));

	/* If the packet is null, return -1. */
    if (pkptr == OPC_NIL)
		{
		FRET (-1);
		}

	/* Depending on what is being looked for, get	*/
	/* an integer value from one of the fields.		*/

	switch (what)
		{
		case PRIORITY:	field_name = "priority"; break;
		
		case RESERVE:	field_name = "reserve"; break;

		case TYPE:		field_name = "type"; break;

		case LSMID:		field_name = "last_sent_MAC_ID"; break;

		default:
			{
			tr_mac_warn ("Invalid info type argument passed to tr_pk_info().",
				OPC_NIL, OPC_NIL);
			FRET (-1);
			}
		}

	if (op_pk_nfd_get (pkptr, field_name, &value) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_warn ("Unable to retrieve requested information from packet.", OPC_NIL, OPC_NIL);
		FRET (-1);
		}

	FRET (value);
	}

OpT_Int64
tr_pk_info_int64 (int what, Packet* pkptr)
	{
	OpT_Int64			value;
	const char*			field_name;

	/** Return a piece of information about a packet. **/
	FIN (tr_pk_info (what, pkptr));

	/* If the packet is null, return -1. */
    if (pkptr == OPC_NIL)
		{
		FRET (-1);
		}

	/* Depending on what is being looked for, get	*/
	/* an integer value from one of the fields.		*/

	switch (what)
		{
		case SA:		field_name = "src_addr"; break;

		case DA:		field_name = "dest_addr"; break;

		default:
			{
			tr_mac_warn ("Invalid info type argument passed to tr_pk_info_int64().",
				OPC_NIL, OPC_NIL);
			FRET (-1);
			}
		}

	if (op_pk_nfd_get (pkptr, field_name, &value) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_warn ("Unable to retrieve requested information from packet.", OPC_NIL, OPC_NIL);
		FRET (-1);
		}

	FRET (value);
	}


static void
tr_issue_token (int priority, int reserve)
	{
	char		prio_name [64];

	
	FIN (tr_issue_token (priority, reserve));

	/* Set the token's Access Control attributes. */
	if (priority != TRC_NO_CHANGE)
		if (op_pk_nfd_set (Tr_Token, "priority", priority) == OPC_COMPCODE_FAILURE)
			{
			tr_mac_error ("Unable to set priority field in token.", OPC_NIL, OPC_NIL);
			}	
	if (reserve != TRC_NO_CHANGE)
		if (op_pk_nfd_set (Tr_Token, "reserve", reserve) == OPC_COMPCODE_FAILURE)
			{
			tr_mac_error ("Unable to set reserve field in token.", OPC_NIL, OPC_NIL);
			}

	/* Get priority from packet. */
	priority = tr_pk_info (PRIORITY, Tr_Token);

	if (tr_attrs_ptr->Last_Written_Prio != priority)
		{
		/* Generate the global statistic name. */	
		sprintf (prio_name, "priority%d", Tr_Ring_ID);

		tr_attrs_ptr->Last_Written_Prio = priority;
		}

	/* If the token is freely circulating and it is		*/
	/* able to be accelerated, accelerate the token.	*/	
	if ((tr_attrs_ptr->Tk_Accelerate) &&
		(tr_attrs_ptr->Tk_Blocked == 0) &&
		(Tr_Tk_Prio==0))
		{
		/* Record the token's time and place of acceleration. */                                                  
		tr_attrs_ptr->Tk_Block_Base_Time = op_sim_time();
		tr_attrs_ptr->Tk_Block_Base_Station = Tr_My_Address;
		if (tr_attrs_ptr->Trace)
			printf ("IssTkAcc -- station: "OPC_INT64_FMT"  time: %1.9lf\n",
				Tr_My_Address, op_sim_time());
		}
	else
		{
		/* Send the packet on its way to the physical medium. */
		if (tr_attrs_ptr->Trace)
			printf ("IssTk    -- station: "OPC_INT64_FMT"  time: %1.9lf\n",
				Tr_My_Address, op_sim_time());
		tr_send_packet (Tr_Token);

		/* Relinquish ownership of token. */
		Tr_Token = OPC_NIL;
		Tr_Tk_Prio = -1;
		}

	FOUT;
	}


static void
tr_frame_received ()
	{
	int			protocol_type;
	Packet *	pkptr;
	Objid		last_sent_objid;
	
	/** Receive a frame from the physical medium. **/
	FIN (tr_frame_received ());

	/* Determine if the incoming packet needs to be passed to the packet analyzer.	*/
	if (pkt_capture_info_ptr->num_specifications > 0)
		{
		/* Obtain the protocol type of the embedded data.	*/
		op_pk_nfd_get (Tr_Pkptr, "protocol_type", &protocol_type);
		
		/* Pass a copy of the data embedded within the ethernet packet.	*/
		if (protocol_type == 0x800)
			{
			op_pk_nfd_get (Tr_Pkptr, "data", &pkptr);
			oms_pkt_analyzer_info_capture (pkt_capture_info_ptr, protocol_type, op_pk_copy (pkptr));
			op_pk_nfd_set (Tr_Pkptr, "data", pkptr);
			}
		}
	
	/* Ignore R-A, which is a report frame condition. */

	/* R-D, Access Control Field Received */
	Tr_R_Pr = tr_pk_info (PRIORITY, Tr_Pkptr);
	Tr_R_Rr = tr_pk_info (RESERVE, Tr_Pkptr);

	if (IS_TOKEN)
		{
		tr_install_token ();

		/* iI there is an R-B, priority level error... */
		if (TK_P < SX)
			{
			printf ("Priority Level Error\n");
			op_prg_list_free (Tr_S_Sr);
			op_prg_list_free (Tr_S_Sx);
			}
		}

	if (IS_FRAME)
		{
		/* R-C, My Address Recieved */
		/* Also determine which mac sent this packet.	*/
		op_pk_nfd_get (Tr_Pkptr, "last_sent_MAC_ID", &last_sent_objid);
		if ((tr_pk_info_int64 (SA, Tr_Pkptr) == Tr_My_Address) || (last_sent_objid == Tr_My_Objid))
			Tr_F_MA = 1;

		/* Ignore R-E, I bit equal zero received. */
		}

	/* Ignore R-F, Start of Frame Sequence received. */

	/* Ignore condition R-G, which is true when (SA == MA) and					*/
	/* (received upstream station address != stored upstream station address).	*/
	
	FOUT;
	}


static void
bit_flip ()
	{
	Packet*		pkptr;

	/** A packet has arrived on the physical medium; it	**/
	/** is either an unusable token or a frame.  Test	**/
	/** to see if any bits need to be flipped.			**/
	FIN (bit_flip ());

	/* If it is an unusable token, treat it as a frame. */
	if (Tr_Token != OPC_NIL)
		{
		Tr_Pkptr = Tr_Token;
		Tr_Token = OPC_NIL;
		Tr_Tk_Prio = -1;
		}

	/* If the reserve bits of the packet	*/
	/* need to be changed, do so here.		*/
	if (Tr_R_Rr < Tr_Pm)
		{
		if (op_pk_nfd_set (Tr_Pkptr, "reserve", Tr_Pm) == OPC_COMPCODE_FAILURE)
			{
			tr_mac_warn ("Unable to change reserve bit.", OPC_NIL, OPC_NIL);
			}
		}

	/* The error bit will never be set. */

	/* Determine whether or not to copy the frame and send it to the LLC. */
	if (IS_FRAME)
		{
		if (promiscuous)
			{
			pkptr = op_pk_copy (Tr_Pkptr);
			tr_send_packet_to_llc (pkptr, OPC_FALSE);
			tr_send_packet (Tr_Pkptr);
			Tr_Pkptr = OPC_NIL;
			FOUT;
			}

		if (tr_pk_info_int64 (DA, Tr_Pkptr) == Tr_My_Address || 
			tr_pk_info_int64 (DA, Tr_Pkptr) == TRC_BROADCAST_ADDR)
			{
			pkptr = op_pk_copy (Tr_Pkptr);
			if (pkptr == OPC_NIL)
				{
				tr_mac_error ("Unable to make copy of frame to send to LLC.",
					OPC_NIL, OPC_NIL);
				}
			tr_send_packet_to_llc (pkptr, OPC_FALSE);
			}
		}

	/* If the frame was copied, set the	*/
	/* appropriate bit in the packet.	*/

	/* Pass on the packet. */
	if (IS_TOKEN)
		{
		tr_frame_received ();
		tr_issue_token (TRC_NO_CHANGE, TRC_NO_CHANGE);
		}
	  else
		{
		tr_send_packet (Tr_Pkptr);
		Tr_Pkptr = OPC_NIL;
		}

	FOUT;
	}


static int
tr_i_flag_set ()
	{
	/** Determine whether intrpt was caused by an I flag set. **/
	FIN (tr_i_flag_set ());
	
	if (op_intrpt_type () == OPC_INTRPT_SELF &&
		op_intrpt_code () == TRC_I_SET)
		{
		FRET (1);
		}
	else
		{
		FRET (0);
		}
	}

static int
tr_test_tht ()
	{
	/** Determine whether sending another packet	**/
	/** can be done without expiring the THT. 		**/
	FIN (tr_test_tht ());

	if (op_subq_empty (0) == OPC_FALSE &&
		Tr_THT + Tr_THT_Exp > op_sim_time() + Tr_PDU_Xmt_Time)
		{
		FRET (0);
		}
	else
		{
		FRET (1);
		}
	} 


static int
tr_pdu_end ()
	{
	/** Determine whether intrpt was caused	**/
	/** by the end of a PDU xmt.			**/
	FIN (tr_pdu_end ());
	
	if (op_intrpt_type () == OPC_INTRPT_SELF &&
		op_intrpt_code () == TRC_PDU_END)
		{
		FRET (1);
		}
	else
		{
		FRET(0);
		}
	}


static int
tr_phy_arrvl ()
	{
	/** Determine whether intrpt was from a packet	**/
	/** arriving at the physical layer. 			**/
	FIN (tr_phy_arrvl ());
	
	if (op_intrpt_type () == OPC_INTRPT_STRM &&
		op_intrpt_strm () == PHY_IN_STRM)
		{
		FRET (1);
		}
	else
        {
		FRET (0);
		}
	}


static void
tr_install_PDU_attrs ()
	{
	Packet*		pkptr;
	
	/** Install critical attrs of PDU at	**/
	/** head of queue into state vars.		**/
	FIN (tr_install_PDU_attrs ());

    if (op_subq_empty (0) == OPC_FALSE)
		{	
		pkptr = op_subq_pk_access (0, OPC_QPOS_HEAD);
		if (pkptr == OPC_NIL)
			{
			tr_mac_warn ("A NIL packet is at the head of a nonempty subqueue.",
				"Ignoring NIL packet and resuming.", OPC_NIL);
			FOUT;
			}

		/* Store the priority of the PDU. */
	    Tr_Pm = tr_pk_info (PRIORITY, pkptr); 

		/* Store how much time it will take to transmit the packet. */
		Tr_PDU_Xmt_Time = (double) op_pk_total_size_get (pkptr) / tr_attrs_ptr->BPS;
		}
	else
		{
		/* Install null values into state variables. */
		Tr_Pm = -1;
		Tr_PDU_Xmt_Time = -1.0;
		}

	FOUT;
	}


static void
tr_install_token ()
	{
	/** Update state vars when a token arrives. **/
	FIN (tr_install_token ());
	
	Tr_Token = Tr_Pkptr;
	Tr_Pkptr = OPC_NIL;
	
	tr_install_token_priority ();

	FOUT;
	}


static void
tr_install_token_priority ()
	{
	/** Install the token priority into a state variable. **/
	FIN (tr_install_token_priority ());

	if (Tr_Token != OPC_NIL)
		{
		Tr_Tk_Prio = tr_pk_info (PRIORITY, Tr_Token);
		}
	else
		{
		Tr_Tk_Prio = -1;
		}

	FOUT;
	}


static int
tr_token_priority (Packet* pkptr)
	{
	/** Return priority of the token. **/
	FIN (tr_token_priority ());

    if (pkptr != OPC_NIL && tr_pk_info (TYPE, pkptr) == TOKEN)
		{
		FRET (tr_pk_info (PRIORITY, pkptr));
		}
	else
		{
		FRET (-1);
		}
	}


static int
tr_token_reserve (Packet* pkptr)
	{
	/** Return reserve of the token. **/
	FIN (tr_token_reserve ());

    if (pkptr != OPC_NIL && tr_pk_info (TYPE, pkptr) == TOKEN)
		{
		FRET (tr_pk_info (RESERVE, pkptr));
		}
	else
		{
		FRET(-1);
		}
	}


static int
tr_frame_priority (Packet* pkptr)
	{
	/** Return priority of the frame. **/
	FIN (tr_frame_priority ());

    if (pkptr != OPC_NIL && tr_pk_info (TYPE, pkptr) == FRAME)
		{
		FRET (tr_pk_info (PRIORITY, pkptr));
		}
	else
		{
		FRET (-1);
		}
	}


static int
tr_frame_reserve (Packet* pkptr)
	{
	/** Return reserve of the frame. **/
	FIN (tr_frame_reserve ());

    if (pkptr != OPC_NIL && tr_pk_info (TYPE, pkptr) == FRAME)
		{
		FRET (tr_pk_info (RESERVE, pkptr));
		}
	else
		{
		FRET (-1);
		}
	}


static Packet*
tr_get_PDU ()
	{
	Packet*		pkptr;
	
	/** Return the PDU at the head of the queue. **/
	FIN (tr_get_PDU ());

	if (op_subq_empty (0) == OPC_FALSE)
		{
		/* Remove the PDU from the head of the queue. */
		pkptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
		if (pkptr == OPC_NIL)
			{
			tr_mac_warn ("A NIL packet is at the head of a nonempty subqueue.",
				"Ignoring NIL packet and resuming.", OPC_NIL);
			FRET (OPC_NIL);
			}

		/* Decrement the 'packets left to send on the ring' counter. */
		tr_attrs_ptr->Tk_Blocked--;

		/* Install the attribute of the PDU now at the head of the list. */
		tr_install_PDU_attrs ();

		FRET (pkptr);
		}
	
	FRET(OPC_NIL);
	}


static void
tr_send_packet_to_llc (Packet* pkptr, int forced)
	{
	Packet*			data_pkptr;
	OpT_Int64		src_addr;
	OpT_Int64		dest_addr;
	int				type;
	double			tx_time;
	int				mac_id;
	double			ete_delay = 0.0;
	double			bit_thru = 0.0;
	OmsT_Vlan_Tag*	tag_ptr;

	/** Send a packet to the higher layer. **/
	FIN (tr_send_packet_to_llc (pkptr, forced));

	/* Do not send packet if it was originally */
	/* transmitted by this MAC */
	op_pk_nfd_get (pkptr, "last_sent_MAC_ID", &mac_id);
	if (mac_id == Tr_My_Objid)
		{
		op_pk_destroy (pkptr);
		FOUT;
		}

	/* BPDU packets need to be decapsulated before sending to the higher	*/
    /* layers. BPDU packets have a bridge broadcast address. PVSTP BPDUs 	*/
	/* are also treated like data packets and they are decapsulated later 	*/
	/* in the BPE process model if running PVSTP.							*/
	if ((mac_is_part_of_bridge || tr_pk_info_int64 (DA, pkptr) == TRC_PVST_BPE_MCAST_ADDR) && 
		tr_pk_info_int64 (DA, pkptr) != TRC_BRIDGE_BROADCAST_ADDR)
		{
		/* Determine when the end of the packet arrives. 					*/
		tx_time = (((double) op_pk_total_size_get (pkptr)) - 0.01) / tr_attrs_ptr->BPS;

		/* Calculate Stats */
		/* The bits/sec or packets/sec statistics are recorded in			*/
		/* bits and packets, and then the OPNET statistic "capture			*/
		/* mode" is used to obtain a bucketized sum over time.				*/
		/* Record extra 0.0 data-points to enable proper computation of		*/
		/* the "sum/time" based statistics.									*/
		bit_thru = (double) op_pk_total_size_get(pkptr);		
		ete_delay = (op_sim_time() - op_pk_stamp_time_get(pkptr) + tx_time);
			
		op_stat_write (packet_sec_thru_handle, 1.0);
		op_stat_write (packet_sec_thru_handle, 0.0);
			
		op_stat_write (bit_sec_thru_handle, bit_thru);
		op_stat_write (bit_sec_thru_handle, 0.0);
			
		/* Write Stats */
		op_stat_write (packet_thru_handle, 1.0);
		op_stat_write (bit_thru_handle, bit_thru);
		op_stat_write (ete_handle, ete_delay);
		op_stat_write (global_ete_handle, ete_delay);

		/* Place the source and destination addresses in the	*/
		/* LLC's ICI before delivering the frame contents.		*/
		src_addr = tr_pk_info_int64 (SA, pkptr);
		dest_addr = tr_pk_info_int64 (DA, pkptr);
		op_pk_nfd_get (pkptr, "protocol_type", &type);

		if (op_ici_attr_set_int64 (Tr_To_Llc_Ici_Ptr, "src_addr", src_addr) == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set_int64 (Tr_To_Llc_Ici_Ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set (Tr_To_Llc_Ici_Ptr, "protocol_type", type) == OPC_COMPCODE_FAILURE)
			{
			tr_mac_error ("Unable to set source and destination addresses in LLC ICI.",
			OPC_NIL, OPC_NIL);
			}

		op_ici_install (Tr_To_Llc_Ici_Ptr);

		/* Check the value obtained from the 'type' field of the packet.	*/
		/* Two values defined. A value of 0x800 indicates that the packet	*/
		/* should be sent to the IP network layer, and a value of 0x900		*/
		/* indicates that the packet should be sent to the IPX network		*/
		/* layer. Depending on the result of the check on the 'type' field	*/
		/* the corresponding output stream index is checked to see if this	*/
		/* module has discovered a neighbor that accepts packets of this	*/
		/* 'type' (note: if we are operating in a bridge/switch node there	*/
		/* is simply only one stream to higher layer).						*/
		if ((mac_is_part_of_bridge == OPC_FALSE) && (type == 0x900)) 
			{
			if (strm_to_ipx != OPC_INT_UNDEF)
				{
				if (forced == OPC_FALSE)
					{
					op_pk_send_delayed (pkptr, strm_to_ipx, tx_time);
					}
				else
					{
					op_pk_send_forced (pkptr, strm_to_ipx);
					}
				}
			else
				{
				op_pk_destroy (pkptr);
				}
			}
		else
			{
			if (forced == OPC_FALSE)
				{
				op_pk_send_delayed (pkptr, strm_to_higher_layer, tx_time);
				}
			else
				{
				op_pk_send_forced (pkptr, strm_to_higher_layer);
				}
			}

		FOUT;
		}


	/* Place the source and destination addresses in the	*/
	/* LLC's ICI before delivering the frame contents.		*/
	src_addr = tr_pk_info_int64 (SA, pkptr);
	dest_addr = tr_pk_info_int64 (DA, pkptr);
	op_pk_nfd_get (pkptr, "protocol_type", &type);

	if (op_pk_nfd_get (pkptr, "data", &data_pkptr) == OPC_COMPCODE_FAILURE ||
		data_pkptr == OPC_NIL)
		{
		tr_mac_error ("Unable to extract data from frame.", OPC_NIL, OPC_NIL);
		}

	/* If this MAC is a part of a end-node, i.e. not operating in a bridge	*/
	/* or switch node, then we try to reassemble the packet if it is a SAR	*/
	/* segment. If this segment completes a packet then retrieve it from	*/
	/* the SAR buffer and continue with regular processing. Otherwise place	*/
	/* the segment onto the buffer and terminate the function since the		*/
	/* frame is not complete yet.											*/
	if ((mac_is_part_of_bridge == OPC_FALSE) && (op_sar_pk_is_segment (data_pkptr) == OPC_TRUE))
		{
		op_sar_rsmbuf_seg_insert (reassembly_buffer, data_pkptr);
		if (op_sar_rsmbuf_pk_count (reassembly_buffer) >= 1)
			{
			data_pkptr = op_sar_rsmbuf_pk_remove (reassembly_buffer);
			}
		else
			{
			op_pk_destroy (pkptr);
			FOUT;
			}
		}

	/* Check whether the received packet is tagged. If yes,		*/
	/* then the tag will contain VLAN classification			*/
	/* information of the packet, which we also need to pass to	*/
	/* higher layer later within the MAC indication ICI (unless	*/
	/* the MAC is operating in a bridge/switch node, since, in	*/
	/* that case, the bridge module itself will decide the VLAN	*/
	/* classification of the message either from its tag it may	*/
	/* have or from its arrival port).							*/
	if (mac_is_part_of_bridge == OPC_FALSE)
		{
		if (op_pk_nfd_is_set (pkptr, "tag") == OPC_TRUE)
			{
			/* The packet is tagged. Get the VLAN information	*/
			/* and insert into the ICI.							*/
			op_pk_nfd_access (pkptr, "tag", &tag_ptr);
			op_ici_attr_set (Tr_To_Llc_Ici_Ptr, "vlan_id", tag_ptr->VID);
			}
		else
			op_ici_attr_set (Tr_To_Llc_Ici_Ptr, "vlan_id", OMSC_VLAN_NULL_VID);
		}

	/* Also populate the other fields of the MAC indication ICI.*/	
	if (op_ici_attr_set_int64 (Tr_To_Llc_Ici_Ptr, "src_addr", src_addr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set_int64 (Tr_To_Llc_Ici_Ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (Tr_To_Llc_Ici_Ptr, "protocol_type", type) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_error ("Unable to set source and destination addresses in LLC ICI.",
			OPC_NIL, OPC_NIL);
		}
	op_ici_install (Tr_To_Llc_Ici_Ptr);

	/* Determine when the end of the packet arrives. */
	tx_time = (((double) op_pk_total_size_get (pkptr)) - 0.01) / tr_attrs_ptr->BPS;
		
		/* Calculate Stats */
		/* The bits/sec or packets/sec statistics are recorded in			*/
		/* bits and packets, and then the OPNET statistic "capture			*/
		/* mode" is used to obtain a bucketized sum over time.				*/
		/* Record extra 0.0 data-points to enable proper computation of		*/
		/* the "sum/time" based statistics.									*/
		bit_thru = (double) op_pk_total_size_get(data_pkptr);
		ete_delay = (op_sim_time() - op_pk_stamp_time_get(pkptr) + tx_time);
	
		op_stat_write (packet_sec_thru_handle, 1.0);
		op_stat_write (packet_sec_thru_handle, 0.0);
			
		op_stat_write (bit_sec_thru_handle,bit_thru);
		op_stat_write (bit_sec_thru_handle, 0.0);
		
		/* Write Stats */
		op_stat_write (packet_thru_handle, 1.0);
		op_stat_write (bit_thru_handle,bit_thru);
		op_stat_write (ete_handle, ete_delay);
		op_stat_write (global_ete_handle, ete_delay);

		if (forced == OPC_FALSE)
			{
			/* send the packet to the llc so that it gets it at the right time. */
			if (type == 0x900) 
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
		else
			{
			if (type == 0x900)
				{
				if (strm_to_ipx != OPC_INT_UNDEF)
					{
					op_pk_send_forced (data_pkptr, strm_to_ipx);
					}
				else
					{
					op_pk_destroy (data_pkptr);
					}
				}
			else
				{
				op_pk_send_forced (data_pkptr, strm_to_higher_layer);
				}
			}

	/* Destroy the copy of the packet copied in bit_flip. */	
	op_pk_destroy (pkptr);

	FOUT;
	}

static void
tr_send_packet (Packet* pkptr)
	{
	int mac_id;

	/** Send the packet to the physical layer	**/
	/** so that the beginning of the packet		**/
	/** will arrive at the correct time.		**/
	FIN (tr_send_packet (pkptr));

	/* Do not send packet if it was originally transmitted */
	/* by this MAC */
	if ((tr_pk_info(TYPE, pkptr)!=TOKEN))
		{
		op_pk_nfd_get (pkptr, "last_sent_MAC_ID", &mac_id);
		if (mac_id == Tr_My_Objid)
			{
			op_pk_destroy (pkptr);
			FOUT;
			}
		}

	if (Tr_Tx_Accelerate)
		{
		op_pk_deliver_delayed (
				pkptr,
				dest_mac_objid, 
				dest_strm_index,
				tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index]);
		}
	else
		{
		op_pk_send_delayed (pkptr, PHY_OUT_STRM,
		tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index]);
		}

	FOUT;
	}

static void
tr_send_original_packet (Packet* pkptr)
	{

	/** Send the packet to the physical layer	**/
	/** so that the beginning of the packet		**/
	/** will arrive at the correct time.		**/
	FIN (tr_send_original_packet (pkptr));

	/* Determine the madia access delay data point value.   */
	tr_total_packets_in_system--;
	op_stat_write (mac_delay_gstathandle, (double) tr_stop_measuring_mac_delay ());
	if (tr_total_packets_in_system > 0)
		{
		tr_start_measuring_mac_delay ();
		}

	if (Tr_Tx_Accelerate)
			{
			op_pk_deliver_delayed (
					pkptr,
					dest_mac_objid, 
					dest_strm_index,
					tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index]);
			}
	else
		{
		op_pk_send_delayed (pkptr, PHY_OUT_STRM,
		tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index]);
		}

	FOUT;
	}


static int
tr_forward_token_test ()
	{
	/** Determine if the interrupt is for a forward token. **/
	FIN (tr_forward_token_test ());

	if (op_intrpt_type () == OPC_INTRPT_REMOTE &&
		op_intrpt_code () == TRC_FORWARD_TOKEN)
		{
		FRET (1);
		}
	else
		{
		FRET (0);
		}
	}


static void
tr_forward_token ()
	{
	OpT_Int64	dest_address;
	double		dest_time;
	double		current_time;
	OpT_Int64	current_station;
	double		number_of_laps;

	/** Forward an accelerated token to the appropriate place. **/
	FIN (tr_forward_token ());

	number_of_laps = (op_sim_time() - tr_attrs_ptr->Tk_Block_Base_Time) /
		tr_attrs_ptr->Round_Trip_Time;

	/* Set the current time equal to the last time the token was at the blocking station. */
	current_time = tr_attrs_ptr->Tk_Block_Base_Time +
		(double) ((int) number_of_laps) * tr_attrs_ptr->Round_Trip_Time;
	current_station = tr_attrs_ptr->Tk_Block_Base_Station;
	while (current_time < op_sim_time())
		{
		current_time += tr_attrs_ptr->Tk_Hop_Delay [(int) current_station - (int) (tr_attrs_ptr->Min_Address)];
		current_station = (((int) current_station - (int) (tr_attrs_ptr->Min_Address) + 1) % tr_attrs_ptr->Num_Stations) + 
			(int) (tr_attrs_ptr->Min_Address);
		}

	/* Determine where the token should be. */
	dest_address = current_station;

	/* Determine when the token will arrive at that station. */
	dest_time = current_time;

	/* Nullify the variable that holds the address	*/
	/* of the station that accelerated the token.	*/
	tr_attrs_ptr->Tk_Block_Base_Station = -1;

	/* Deliver the token to that station at the appropriate time. */
	op_pk_deliver_delayed (Tr_Token, tr_attrs_ptr->Address_Table [(int) dest_address - (int) (tr_attrs_ptr->Min_Address)],
		PHY_IN_STRM, dest_time - op_sim_time());

	if (tr_attrs_ptr->Trace)
		printf ("TkFor   --station: "OPC_INT64_FMT"  to: "OPC_INT64_FMT"  time: %1.9lf\n",
			Tr_My_Address, dest_address, dest_time);

	/* Relinquish ownership of token. */
	Tr_Token = OPC_NIL;
	Tr_Tk_Prio = -1;

	FOUT;
	}


static double
tr_determine_round_trip_time ()
	{
	double			run_tot = 0.0;
	int				i;

	FIN (tr_determine_round_trip_time ());

	/* Tk_Hop_Delay includes the propogation delay */
	/* and the Station Latency 					   */
	for (i = 0; i < tr_attrs_ptr->Num_Stations; i++)
		{
		run_tot += tr_attrs_ptr->Tk_Hop_Delay [i];
		}

	FRET (run_tot);
	}


static void
tr_xmt_frame ()
	{
	Evhandle		evh;

	FIN (tr_xmt_frame ());
	
	/* Schedule an interrupt for the end of packet transmission. */
	evh = op_intrpt_schedule_self (op_sim_time () + Tr_PDU_Xmt_Time, TRC_PDU_END);
	if (op_ev_valid (evh) == OPC_FALSE)
		{
		tr_mac_error ("Unable to schedule end of packet transmission.", OPC_NIL, OPC_NIL);
		}

	/* If we set an interrupt for the	*/
	/* arrival of an I flag, cancel it.	*/		
	if (Tr_I_Flag_Hndl_OK)
		if (op_ev_cancel (Tr_I_Flag_Hndl) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_warn ("Unable to cancel old I flag arrival interrupt.",
			"Ignoring the failure and scheduling a new interrupt.", OPC_NIL);
		}

	/* Set the new I flag arrival time. */
	Tr_I_Flag_Hndl = op_intrpt_schedule_self (op_sim_time () + Tr_PDU_Xmt_Time +
		tr_attrs_ptr->Round_Trip_Time - 9.0 / tr_attrs_ptr->BPS,
		TRC_I_SET);
	if (op_ev_valid (Tr_I_Flag_Hndl) == OPC_FALSE)
		{
		tr_mac_error ("Unable to schedule interrupt for I flag arrival.", OPC_NIL, OPC_NIL);
		}
	Tr_I_Flag_Hndl_OK = 1;

	/* Get the PDU that we are going to send from the queue. */
	Tr_Pkptr = tr_get_PDU ();

	/* Set the priority and reserve bits appropriately. */                                 
	if (op_pk_nfd_set (Tr_Pkptr, "priority", Tr_R_Pr) == OPC_COMPCODE_FAILURE || 
		op_pk_nfd_set (Tr_Pkptr, "reserve", 0) == OPC_COMPCODE_FAILURE)
		{
		tr_mac_error ("Unable to set priority or reserve bit in outgoing packet.",
			OPC_NIL, OPC_NIL);
		} 

	/* Send the packet to the physical layer. */ 
	tr_send_original_packet (Tr_Pkptr);
	Tr_Pkptr = OPC_NIL;

	FOUT
	}


static void
tr_mac_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (tr_mac_error (msg0, msg1, msg2));

	op_sim_end ("Error in token ring MAC model (tr_mac_op_v2):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
tr_mac_warn (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print a warning message and resume. **/
	FIN (tr_mac_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from token ring MAC model (tr_mac_op_v2):",
		msg0, msg1, msg2, OPC_NIL);

	FOUT;
	}


static void
tr_station_register (int address)
	{
	/** Finds the minimum address on the ring. **/
	FIN (tr_station_register (address))

	/* If this is the first station registration, or if this 	*/
	/* station address is the lowest seen yet, update the		*/
	/* minimum station ID. 										*/
	if (tr_attrs_ptr->Num_Stations == 1 || address < tr_attrs_ptr->Min_Address)
		tr_attrs_ptr->Min_Address = address;

	FOUT
	}

static Objid
get_next_node_id (Objid this_node_id, Objid* hub_node_id_ptr, Boolean* stop_traversing_ptr)
	{
	Objid		link_id;
	Objid		next_node_rx_id;
	Objid		next_node_id;
	Objid		hub_rx_id;
	Objid		hub_tx_id;
	Objid		port_proc_id;
	Objid		hub_node_id;
    int     	proc_count;
    int     	queue_count;
	Boolean		continue_traversing = OPC_FALSE;
	int			i, j, hub_tx_connect_count;

	/** This function is used to the get the object id of the next client in	**/
	/** line on a TR network which might have many TR hubs.						**/
	/** The function will return the next connected MAC ID and will place  		**/
	/** the ID of the previously connected node (in the ring) in the as the  	**/
	/** second argument to the function.  This could be a hub, LAN, or even  	**/
	/** a MAC.                                                               	**/
	FIN	(get_next_node_id (this_node_id, hub_node_id_ptr, stop_traversing_ptr));
	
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
			tr_mac_error ("Unable to locate neighbor node", OPC_NIL, OPC_NIL);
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
			/*	Although a weak assumption, this indicates a LAN node.		*/
			*hub_node_id_ptr = this_node_id;

			/*	Since the LAN operates in a switched mode, make sure that the	*/
			/*	calling procedure understands this, and does not try to loop	*/
			/*	through all the LAN associations to configure the ring.			*/
			*stop_traversing_ptr = OPC_TRUE;

			FRET (op_topo_parent (port_proc_id));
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
							next_node_id = get_next_node_id (next_node_id, &hub_node_id, &continue_traversing);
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
get_next_link_id (Objid next_node_id, Objid hub_node_id)
	{
	Objid	link_id;
	
	/* This function is used to get the Objid of the link between */
	/* the next node and the hub. */
	FIN	(get_next_link_id (next_node_id, hub_node_id))

	/* Using the Objid of the next client in line, get */
	/* the Objid of the link between the two. */
	/* Check in both directions, as this may be a simplex link.	*/
	if (op_topo_connect_count (hub_node_id, next_node_id, OPC_OBJMTYPE_LINK) > 0)
		{
		link_id = op_topo_connect (hub_node_id, next_node_id, OPC_OBJMTYPE_LINK, 0);
		}
	else
		{
		link_id = op_topo_connect (next_node_id, hub_node_id, OPC_OBJMTYPE_LINK, 0);
		}

	FRET (link_id)
	}

static void
tr_mac_endsim_intrpt_process (void * dummy_state, int dummy_code)
	{
	/** This procedure is scheduled for the end of simulation for the 	**/
	/** purpose of closing any files open for packet captures.			**/  
	FIN (tr_mac_endsim_intrpt_process (dummy_state, dummy_code));
	
	/* Close any files open for packet analysis.	*/
	oms_pkt_analyzer_file_close (pkt_capture_info_ptr);
	
    FOUT;
	}
	

static Boolean
tr_mac_virtual_address_check (HsrpT_Mac_Address dest_mac_addr)
	{
	HsrpT_Virtual_Addr_Info*			virtual_addr_info_ptr = OPC_NIL;
	int 								index = 0;
	
	FIN (tr_mac_virtual_address_check (<args>));
	
	/* The following code is used to obtain the handle to list 			*/
	/* of virtual address info on this interface. This handle is		*/
	/* obtained just once for first packet and then reused for all		*/
	/* other packets. Once the handle is available check is done if		*/
	/* destinations mac address is there in the virtual address list	*/
	/* and if it is active. If active then this function returns TRUE	*/
	/* else FALSE.														*/
	
	/* Check if we HSRP info does not exist, the return false			*/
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
	void tr_mac_op_v2 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_tr_mac_op_v2_init (int * init_block_ptr);
	void _op_tr_mac_op_v2_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_tr_mac_op_v2_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_tr_mac_op_v2_alloc (VosT_Obtype, int);
	void _op_tr_mac_op_v2_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
tr_mac_op_v2 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (tr_mac_op_v2 ());

		{
		/* Temporary Variables */
		/* should the station spawn the token */
		int			spawn_token;
		
		/* the station that should spawn the token. */
		int			spawn_station;
		
		/* Holds a propagation delay. */
		double		prop_delay;
		
		/* Holds a station latency. */
		int			st_latency;
		
		/* Temporary event handle. */
		Evhandle	evh;
		
		/* Temps used to register the ring addresses. */
		int			status = 0;
		int			lowest_addr = -1;
		Objid		next_mac_node_objid;
		Objid		next_node_objid;
		Objid		next_link_objid;
		Objid		rx_objid;
		Objid*		mac_objid_ptr;
		Objid		tx_objid;
		Objid		tx_comp_attr_objid;
		Objid		tx_channel_objid;
		Prohandle	mac_prohandle;
		char		proc_model_name[256];
		int			number_of_links_connected;
		Boolean		mode = OPC_FALSE;
		Objid		neighbor_op_mode = OPC_OBJID_INVALID;
		Boolean		accept = OPC_FALSE;
		List*		proc_record_handle_list_ptr;
		OmsT_Pr_Handle	proc_record_handle;
		Objid		mod_objid;
		
		/*	Strings for error messages.	*/
		char		msg0 [256];
		Boolean		tr_ltrace_active = OPC_FALSE;
		
		Boolean		continue_traversing = OPC_FALSE;
		
		double		current_time;
		double		last_transmission;
		double		tx_delay;
		double		tr_pk_size;
		int			list_size;
		
		Objid		dest_mac_comp_objid;
		Objid		dest_mac_attr_objid;	
		
		List		proc_record_list;
		int			integer_mac_address = OMSC_AA_NO_ATTR;
		/* End of Temporary Variables */


		FSM_ENTER ("tr_mac_op_v2")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (repeat) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "repeat", state0_enter_exec, "tr_mac_op_v2 [repeat enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"tr_mac_op_v2")


			/** state (repeat) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "repeat", "tr_mac_op_v2 [repeat exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [repeat exit execs]", state0_exit_exec)
				{
				/* If a frame is arriving from the physical layer... */
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					/* ...get it, store it... */
					Tr_Pkptr = op_pk_get (PHY_IN_STRM);
					if (Tr_Pkptr == OPC_NIL)
						{
						tr_mac_error ("Unable to get arriving frame.", OPC_NIL, OPC_NIL);
						}
				
					/* ...and set some state variables related to it. */
					tr_frame_received ();
					}
				else if (!FORWARD_TOKEN)
					{
					tr_mac_warn ("Unexpected interrupt arrived while in (repeat) state.",
						OPC_NIL, OPC_NIL);
				    }
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (repeat) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [repeat trans conditions]", state0_trans_conds)
			FSM_INIT_COND (RESTACK_OP)
			FSM_TEST_COND (READY_TO_XMT)
			FSM_TEST_COND (FORWARD_TOKEN)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("repeat")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "RESTACK_OP", "", "repeat", "mstacks", "tr_1", "tr_mac_op_v2 [repeat -> mstacks : RESTACK_OP / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, XMT_FRAME;;, "READY_TO_XMT", "XMT_FRAME;", "repeat", "tx frs", "tr_2", "tr_mac_op_v2 [repeat -> tx frs : READY_TO_XMT / XMT_FRAME;]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, tr_forward_token();;, "FORWARD_TOKEN", "tr_forward_token();", "repeat", "repeat", "tr_5", "tr_mac_op_v2 [repeat -> repeat : FORWARD_TOKEN / tr_forward_token();]")
				FSM_CASE_TRANSIT (3, 0, state0_enter_exec, bit_flip();;, "default", "bit_flip();", "repeat", "repeat", "tr_3", "tr_mac_op_v2 [repeat -> repeat : default / bit_flip();]")
				}
				/*---------------------------------------------------------*/



			/** state (tx frs) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "tx frs", state1_enter_exec, "tr_mac_op_v2 [tx frs enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [tx frs enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"tr_mac_op_v2")


			/** state (tx frs) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "tx frs", "tr_mac_op_v2 [tx frs exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [tx frs exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (tx frs) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [tx frs trans conditions]", state1_trans_conds)
			FSM_INIT_COND (TX_DONE && !TK_XMIT)
			FSM_TEST_COND (RCV_FRAME)
			FSM_TEST_COND (TX_DONE && TK_XMIT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("tx frs")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "TX_DONE && !TK_XMIT", "", "tx frs", "await MA", "tr_6", "tr_mac_op_v2 [tx frs -> await MA : TX_DONE && !TK_XMIT / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, RCV_OP;;, "RCV_FRAME", "RCV_OP;", "tx frs", "tx frs", "tr_8", "tr_mac_op_v2 [tx frs -> tx frs : RCV_FRAME / RCV_OP;]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "TX_DONE && TK_XMIT", "", "tx frs", "strip", "tr_10", "tr_mac_op_v2 [tx frs -> strip : TX_DONE && TK_XMIT / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, tr_xmt_frame();;, "default", "tr_xmt_frame();", "tx frs", "tx frs", "tr_7", "tr_mac_op_v2 [tx frs -> tx frs : default / tr_xmt_frame();]")
				}
				/*---------------------------------------------------------*/



			/** state (strip) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "strip", state2_enter_exec, "tr_mac_op_v2 [strip enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [strip enter execs]", state2_enter_exec)
				{
				if (Tr_Token != OPC_NIL)
					{
					if (tr_attrs_ptr->Tk_Block_Base_Station == -1)
						{
						if (Tr_R_Pr >= MAX (Tr_R_Rr, MY_FR_P))
							{
							tr_issue_token (Tr_R_Pr, (MAX (Tr_R_Rr, MY_FR_P)));
							}
						else if (Tr_R_Pr > SX)
							{
							tr_stack (Tr_S_Sr, Tr_R_Pr);
							tr_stack (Tr_S_Sx, (MAX (Tr_R_Rr, MY_FR_P)));
							tr_issue_token (MAX (Tr_R_Rr, MY_FR_P), 0);
							}
						else if (Tr_R_Pr == SX)
							{
							tr_pop (Tr_S_Sx);
							tr_stack (Tr_S_Sx, (MAX (Tr_R_Rr, MY_FR_P)));
							tr_issue_token (MAX (Tr_R_Rr, MY_FR_P), 0);
							}
						else
							{
							printf ("Error: state 2->3\n");
							}
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"tr_mac_op_v2")


			/** state (strip) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "strip", "tr_mac_op_v2 [strip exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [strip exit execs]", state2_exit_exec)
				{
				Tr_I_Flag_Hndl_OK = 0;
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (strip) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [strip trans conditions]", state2_trans_conds)
			FSM_INIT_COND (GO_REPEAT)
			FSM_TEST_COND (RCV_FRAME)
			FSM_TEST_COND (FORWARD_TOKEN)
			FSM_TEST_LOGIC ("strip")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "GO_REPEAT", "", "strip", "repeat", "tr_11", "tr_mac_op_v2 [strip -> repeat : GO_REPEAT / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, RCV_OP;;, "RCV_FRAME", "RCV_OP;", "strip", "strip", "tr_12", "tr_mac_op_v2 [strip -> strip : RCV_FRAME / RCV_OP;]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, tr_forward_token();;, "FORWARD_TOKEN", "tr_forward_token();", "strip", "strip", "tr_14", "tr_mac_op_v2 [strip -> strip : FORWARD_TOKEN / tr_forward_token();]")
				}
				/*---------------------------------------------------------*/



			/** state (restack) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "restack", state3_enter_exec, "tr_mac_op_v2 [restack enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [restack enter execs]", state3_enter_exec)
				{
				if (Tr_R_Rr > Tr_R_Sr)
					{
					tr_stack (Tr_S_Sx, Tr_R_Rr);
					tr_issue_token (Tr_R_Rr, 0);
					}
				else
					{
					tr_issue_token (tr_pop (Tr_S_Sr), Tr_R_Rr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (restack) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "restack", "tr_mac_op_v2 [restack exit execs]")


			/** state (restack) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "restack", "repeat", "tr_15", "tr_mac_op_v2 [restack -> repeat : default / ]")
				/*---------------------------------------------------------*/



			/** state (mstacks) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "mstacks", state4_enter_exec, "tr_mac_op_v2 [mstacks enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [mstacks enter execs]", state4_enter_exec)
				{
				if (tr_attrs_ptr->Trace)
					printf ("Restack --station: "OPC_INT64_FMT"  time: %1.9lf\n", Tr_My_Address, op_sim_time ());
				
				/* This is a restack operation.  Therefore we must	*/
				/* perform a pop operation on the Sx stack...		*/
				tr_pop (Tr_S_Sx);
				
				/* ...and transmit zeros for a specified length of time.	*/
				/* We actually just wait instead of transmitting zeroes.	*/
				evh = op_intrpt_schedule_self (op_sim_time () + Tr_Mod_Stacks_Time, TRC_STACKS_MOD);
				if (op_ev_valid (evh) == OPC_FALSE)
					{
					tr_mac_error ("Unable to schedule end of zero transmission.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"tr_mac_op_v2")


			/** state (mstacks) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "mstacks", "tr_mac_op_v2 [mstacks exit execs]")


			/** state (mstacks) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "mstacks", "restack", "tr_16", "tr_mac_op_v2 [mstacks -> restack : default / ]")
				/*---------------------------------------------------------*/



			/** state (await MA) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "await MA", state5_enter_exec, "tr_mac_op_v2 [await MA enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"tr_mac_op_v2")


			/** state (await MA) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "await MA", "tr_mac_op_v2 [await MA exit execs]")


			/** state (await MA) transition processing **/
			FSM_TRANSIT_ONLY ((RCV_FRAME), 2, state2_enter_exec, RCV_OP;;, await MA, "RCV_FRAME", "RCV_OP;", "await MA", "strip", "tr_18", "tr_mac_op_v2 [await MA -> strip : RCV_FRAME / RCV_OP;]")
				/*---------------------------------------------------------*/



			/** state (shared) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "shared", state6_enter_exec, "tr_mac_op_v2 [shared enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [shared enter execs]", state6_enter_exec)
				{
				/* Determine our MAC address index within our ring, which	*/
				/* we will use to access the Address_Table and Tk_Hop_Delay.*/
				Tr_My_Ring_Index = (int) Tr_My_Address - (int) (tr_attrs_ptr->Min_Address);
				
				/* Get this station's station latency, and propagation		*/
				/* delay.  These are all attributes of this process.		*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Station Latency",       &st_latency) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (mac_attr_objid, "Hop Propagation Delay", &prop_delay) == OPC_COMPCODE_FAILURE)
					{
					tr_mac_error ("Unable to read process attributes.", OPC_NIL, OPC_NIL);
					}
				
				/* Derive the delay for a 'hop' of a freely circulating packet. */
				tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index] = prop_delay + ((double) st_latency / tr_attrs_ptr->BPS);
				
				/* Register the station's object id in a global table.	*/
				/* This table is used by the mechanism which improves	*/
				/* simulation efficiency by 'jumping over' idle periods	*/
				/* rather than circulating an unusable token.			*/
				tr_attrs_ptr->Address_Table [Tr_My_Ring_Index] = Tr_My_Objid;
				
				/* Initialize time when the token was last accelerated. */
				tr_attrs_ptr->Tk_Block_Base_Time = 0.0;
				
				/* Initialize number of jobs waiting to be sent to 0. 	*/
				tr_attrs_ptr->Tk_Blocked = 0;
				
				/* Schedule a self interrupt to complete the initialization.	*/
				init_evh = op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"tr_mac_op_v2")


			/** state (shared) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "shared", "tr_mac_op_v2 [shared exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [shared exit execs]", state6_exit_exec)
				{
				/* Only one station in the ring is selected to	*/
				/* introduce the first token.  Test if it is	*/
				/* this station.  If so, set Tr_Spawn_Token.	*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Spawn Station Offset", 
					&spawn_station) == OPC_COMPCODE_FAILURE)
					{
					tr_mac_error ("Unable to determine if this is the token spawning station.",
						OPC_NIL, OPC_NIL);
					}
				
				spawn_token = (spawn_station == Tr_My_Ring_Index);
				
				/* If station is to spawn the token, create	*/
				/* the packet which represents the token.	*/
				if (spawn_token)
					{
					/* Check if a sinlge station spawns a 	*/
					/* token in this ring.					*/
					if (tr_attrs_ptr->spawn_token_station > 0)
						{
						/* Generate a log if more than one station */
						/* attempts to generate token.			   */	
						tr_notif_spawn_token_log_write (Tr_Ring_ID, own_node_objid);
				
						Tr_Token = OPC_NIL;
						Tr_Tk_Prio = -1;
						}
					else
						{
						/* Set a global value to ensure that*/
						/* only one station in a ring spawns*/
						/* a token.							*/
						tr_attrs_ptr->spawn_token_station ++;
				
						Tr_Token = op_pk_create_fmt ("tr_mac_tk");
						if (Tr_Token == OPC_NIL)
							{
							tr_mac_error ("Token spawning station unable to create token.", OPC_NIL, OPC_NIL);
							}
						tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index] += (24.0 / tr_attrs_ptr->BPS);
				
						/* Assign its Access Control field by assigning	*/
						/* priority and reservation and send it off.	*/
						Tr_Tk_Prio = 0;
						tr_attrs_ptr->Last_Written_Prio = -1;
						tr_issue_token (0, 0);
						}
					}
				else
					{
					Tr_Token = OPC_NIL;
					Tr_Tk_Prio = -1;
					}
				
				/* Reset the state and global variables. */
				Tr_F_MA = Tr_R_Pr = Tr_R_Rr = 0;
				
				/* Set up priority maintenance stacks. */
				Tr_S_Sr = op_prg_list_create ();
				Tr_S_Sx = op_prg_list_create ();
				if (Tr_S_Sr == OPC_NIL || Tr_S_Sx == OPC_NIL)
					{
					tr_mac_error ("Unable to allocate priority maintenance stack.", OPC_NIL, OPC_NIL);
					}
				
				Tr_THT = 0.0;
				Tr_Pkptr = OPC_NIL;
				Tr_R_Sr = Tr_R_Sx = Tr_Pm = -1;
				Tr_PDU_Xmt_Time = -1.0;
				Tr_I_Flag_Hndl_OK = 0;
				
				/* Spawn child process to handle LLC frame arrivals	*/
				tr_spawn_llc_interface ();
				
				/* The round trip time must be calculated once per	*/
				/* ring; have the station with address 0 do it.		*/
				if (Tr_My_Address == tr_attrs_ptr->Min_Address)
					tr_attrs_ptr->Round_Trip_Time = tr_determine_round_trip_time ();
				
				/* If we executed these exit execs of this state	*/
				/* due to a stream interrupt from higher layer		*/
				/* instead of our own self interrupt, then cancel	*/
				/* our own interrupt since we have completed the	*/
				/* initialization.									*/
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					op_ev_cancel (init_evh);
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (shared) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "shared", "repeat", "tr_20", "tr_mac_op_v2 [shared -> repeat : default / ]")
				/*---------------------------------------------------------*/



			/** state (ring_reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "ring_reg", state7_enter_exec, "tr_mac_op_v2 [ring_reg enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [ring_reg enter execs]", state7_enter_exec)
				{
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
				/*	  3. Switched			Shared				<neighbor will change to switched.	*/
				/*	  4. Switched			Switched			nothing.	*/
				/*															*/
				/*	3.LAN node: The LAN node always operates in switched	*/
				/*	  mode. Change the "operational mode" of this MAC to	*/
				/*	  "Switched", if set to "Shared". If it is connected to	*/
				/*	  a LAN which is not of Token Ring technology, simply	*/
				/*	  dissble this MAC (i.e., treat it like not connected.)	*/
				/* Determine whether the operational mode of the mac is 	*/
				/* shared or switched.										*/
				
				/* Determine if ODB tracing is active.							*/
				if (op_sim_debug ())
					tr_ltrace_active = op_prg_odb_ltrace_active ("token_ring");
				
				/* Obtain the node MAC attribute id					*/
				op_ima_obj_attr_get (Tr_My_Objid, "MAC Parameters",&mac_comp_objid); 
				mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				
				/*Obtain the node's operational mode 						*/
				op_ima_obj_attr_get (mac_attr_objid, "Operational Mode", &mode);
				mac_operational_mode = (mode == OPC_TRUE) ? TrC_Mac_Switched : TrC_Mac_Shared;
				
				/* Obtain the destination mac "module" information. Apart	*/
				/* from being useful for determining its operational mode,	*/
				/* it will also be used while using the "transmission		*/
				/* acceleration" simulation efficiency feature.				*/
				oms_tan_destination_info_obtain (Tr_My_Objid, OMSC_TAN_STRM_INVALID, 
					&dest_mac_objid, &dest_strm_index);
				
				/* Check if the destination MAC defines the "operational	*/
				/* mode" attribute.											*/
				if (op_ima_obj_attr_exists (dest_mac_objid, "MAC Parameters") == OPC_TRUE)
					{
					/* Obtain the operational mode of the neighboring node	*/
					op_ima_obj_attr_get (dest_mac_objid, "MAC Parameters",&dest_mac_comp_objid); 
					dest_mac_attr_objid = op_topo_child (dest_mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
					
					/* Obtain the operational mode of the neighboring node	*/
					op_ima_obj_attr_get (dest_mac_attr_objid, "Operational Mode", &neighbor_op_mode);
					if (neighbor_op_mode != mac_operational_mode)
						{
						/*	Set the MAC operation mode to "switched" for	*/
						/*	both the MACs. This node will just set its own	*/
						/*	operational mode to "switched", if not already.	*/
						/*	The other node will set its operational mode	*/
						/*	when it gets to this stage in its event processing.	*/
						if (mac_operational_mode == TrC_Mac_Shared)
							{
							if (tr_ltrace_active == OPC_TRUE)
								{
								op_prg_odb_print_major ("Note from token ring MAC layer process:",
									"Changing operational mode from \"Shared\" mode to \"Switched\".",
									"(this is because this node is connected to a node which",
									"operates in the \"Switched\" mode.)",
									OPC_NIL);
								}
							
							/* Generate a log message notifying the mode	*/
							/* change from "Shared" to "Switched"			*/
							tr_notif_mode_change_log_write (SH_TO_SW_MODE);
				
							/* Set the operational mode of the to switched.	*/
							mac_operational_mode = TrC_Mac_Switched;
							/* Update this node operational mode			*/
							op_ima_obj_attr_set (mac_attr_objid, "Operational Mode", TrC_Mac_Switched);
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
					if (mac_operational_mode == TrC_Mac_Switched)
						{
						if (tr_ltrace_active == OPC_TRUE)
							{
							op_prg_odb_print_major ("Note from token ring MAC layer process:",
								"Changing operational mode from \"Switched\" mode to \"Shared\".",
								"(this is because this node is connected to a hub node which",
								"always operates in the \"Shared\" mode.)",
								OPC_NIL);
							}
				
						/* Generate a log message notifying the mode	  	*/
						/* change from "Shared" to "Switched"			   	*/
						tr_notif_mode_change_log_write (SW_TO_SH_MODE);
				
						/* Set the operational mode of the to shared.		*/
						mac_operational_mode = TrC_Mac_Shared;
						op_ima_obj_attr_set (mac_attr_objid, "Operational Mode", TrC_Mac_Shared);
						}
					}
				
				/* Obtain the ring ID.										*/
				op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &Tr_Ring_ID);
				
				/* This MAC is part of an explicitly modeled token ring		*/
				/* network. Determine whether this ring has already been	*/
				/* registered. This ring should only be registered if it	*/
				/* has not already been done. 								*/
				status = tr_ring_register_status_get (Tr_Ring_ID, Tr_My_Objid);
				if (status != RING_ALREADY_REGISTERED)
					{	
					/* Create a list of module MAC Parameters object id's on the ring.		*/
					ring_mod_objid_list = op_prg_list_create ();
				
					/* Enter the local MAC module object id into the list.		*/
					op_prg_list_insert (ring_mod_objid_list, &Tr_My_Objid, OPC_LISTPOS_TAIL);
					
					/* Initialize the flag that is used in discovering the		*/
					/* neighbor MAC(s).											*/
					continue_traversing = OPC_FALSE;
					
					/* Check the type of destination node.  If this is a LAN,	*/
					/* then do not treat it as a node through which traffic can	*/
					/* be switched.												*/
					op_prg_list_init (&proc_record_list);
					oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_list,
						"node objid",	OMSC_PR_OBJID,	op_topo_parent (dest_mac_objid),
						"module objid",	OMSC_PR_OBJID,	dest_mac_objid,
						"node_type",	OMSC_PR_STRING,	"lan_mac",
						OPC_NIL);
					
					if (mac_operational_mode == TrC_Mac_Shared || 
						op_prg_list_size (&proc_record_list) > 0)
						{
						/* Find the transmitter, which will identify any link connected to this mac */
						tx_objid = op_topo_assoc (Tr_My_Objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
				
						/* Obtain the neigboring node object id (with a MAC). 	*/
						if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
							tr_mac_error ("Error in ring registration.",
								"Incomplete Ring configuration.", 
								"No outgoing Token Ring link from a MAC this node.");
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
						next_mac_node_objid = get_next_node_id (own_node_objid, &next_node_objid, &continue_traversing);
						}
				
					if (continue_traversing == OPC_TRUE)
						{
						/* We don't need to continue traversing through		*/
						/* the next MAC to find all members of this ring.	*/
						}
					else
						{
						if (mac_operational_mode == TrC_Mac_Switched &&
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
							next_link_objid = get_next_link_id (next_mac_node_objid, next_node_objid);
						
							/* The stations on the ring are traversed to find the 	*/
							/* objid of the mac modules.							*/
							while (next_mac_node_objid != own_node_objid)
								{
								/* Obtain the mac module object id by associating	*/
								/* the pt-to-pt tx and rx. 							*/
								rx_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
				
								if (op_topo_parent (rx_objid) != next_mac_node_objid)
									rx_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
												
								mac_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid));
								*mac_objid_ptr = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, 0); 
							 
								/* Insert the found MAC objid into the list.		*/
								op_prg_list_insert (ring_mod_objid_list, mac_objid_ptr, OPC_LISTPOS_TAIL);
				
								tx_objid = op_topo_assoc (*mac_objid_ptr, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);		
								if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
									tr_mac_error ("Error in ring registration.",
										"Incomplete Ring configuration.", 
										"No outgoing TR link from a MAC this node.");
				
								next_link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
								next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
				
								/* There are two possible outbound associations for	*/
								/* duplex links										*/
								if (next_node_objid == next_mac_node_objid)
									next_node_objid = op_topo_assoc (next_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 1);
				
								/* This function will return the next node 			*/
								/* containing a MAC module on this ring.			*/
								continue_traversing = OPC_FALSE;
								next_mac_node_objid = get_next_node_id (next_mac_node_objid, &next_node_objid, &continue_traversing);
				
								/* This function will return the link which was used*/
								/* to get to this node.								*/
								next_link_objid = get_next_link_id (next_mac_node_objid, next_node_objid);
								}
							}
						}
					
					/* Register the ring id's for all the stations on the same	*/
					/* ring.													*/
					status = RING_REGISTER;
					tr_ring_id_resolve (&Tr_Ring_ID, "Ring ID", ring_mod_objid_list, &status);
					
					/* Now that the ring id's have been registered for all the	*/
					/* stations along a ring, the station addresses can be		*/
					/* registered.												*/
					lowest_addr = tr_address_resolve (ring_mod_objid_list, "Address", Tr_Ring_ID, ADDR_REGISTER);
					
					/* Register the addresses of the stations on the ring to	*/
					/* the global MAC address pool. We will call a different	*/
					/* function if all the addresses dynamically assigned, so	*/
					/* that they can be re-assigned if necessary.				*/
					if (lowest_addr == ADDR_DYNAMIC)
						oms_aa_address_resolve_ring (oms_aa_handle, ring_mod_objid_list);
					else
						oms_aa_address_verify_ring (oms_aa_handle, ring_mod_objid_list, lowest_addr);
					}
				
				/* Register the operation mode into process registry to be		*/
				/* read, if any, by a neighbor bridge/switch module running		*/
				/* RSTP.														*/
				if (mac_operational_mode == TrC_Mac_Switched)
					oms_pr_attr_set (own_process_record_handle, "operation_mode", OMSC_PR_INT32, StbC_Full_Duplex_Mac, OPC_NIL);
				else
					oms_pr_attr_set (own_process_record_handle, "operation_mode", OMSC_PR_INT32, StbC_Half_Duplex_Mac, OPC_NIL);
				
				/* Schedule a self interrupt for this module to allow other		*/
				/* Token Rings to register their rings.							*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"tr_mac_op_v2")


			/** state (ring_reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "ring_reg", "tr_mac_op_v2 [ring_reg exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [ring_reg exit execs]", state7_exit_exec)
				{
				/* Obtain our station address which should be final by now.		*/
				op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_mac_address);
				Tr_My_Address = integer_mac_address;
				
				/* Check if this Token Ring MAC is for a port in a bridge/switch*/
				/* node.  In this case, the MAC will not participate in any		*/
				/* encapsulation/decapsulation of frames, nor will it record	*/
				/* any statistics.												*/
				own_node_objid = op_topo_parent (Tr_My_Objid);
				proc_record_handle_list_ptr = op_prg_list_create ();
				oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
						"node objid", 	OMSC_PR_OBJID, 		own_node_objid, 
						"protocol", 	OMSC_PR_STRING, 	"bridge",
						OPC_NIL);
				
				/* If the surrounding node is a bridge/switch node, the list	*/
				/* will contain an element to indicate that another process in	*/
				/* this node has registered itself as a bridge/switch.			*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					mac_is_part_of_bridge = OPC_TRUE;
					}
				else
					{
					mac_is_part_of_bridge = OPC_FALSE;
					}
				
				/* Deallocate process registry information.						*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				/* Check if this TR MAC is for a port in a gateway			*/
				/* node. 													*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
					"node objid", 		OMSC_PR_OBJID, 		own_node_objid, 
					"gateway node", 	OMSC_PR_STRING, 	"gateway",
					OPC_NIL);
				
				/* If the surrounding node is a gateway node, the list			*/
				/* will contain an element to indicate that another process in	*/
				/* this node has registered itself as a gateway.				*/
				mac_port_of_a_gateway_node = OPC_FALSE;
				if (op_prg_list_size (proc_record_handle_list_ptr) > 0)
					{
					mac_port_of_a_gateway_node = OPC_TRUE;
					}
				
				/* Deallocate process registry information.					*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				/* Register station's MAC address into model-wide 			*/
				/* registery, since the address assignment is final now.	*/
				oms_pr_attr_set (own_process_record_handle,
						"address",		OMSC_PR_INT64,		Tr_My_Address,
						"mc_address",	OMSC_PR_POINTER,	&Tr_My_Address,
						OPC_NIL);
				
				if (!UNCONNECTED)
					{
					/* Obtain the ring ID.									*/
					op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &Tr_Ring_ID);
				
					/* Obtain the data structure for Token Ring Attributes.		*/
					tr_attrs_ptr = (TrT_Ring_Attrs *) tr_ring_attr_ptr_get (Tr_Ring_ID);
				
					/* Initialize the variable used to determine whether any 	*/
					/* token ring simulation efficiency feature is being used.	*/
					if (Tx_efficiency_read == OPC_FALSE)
						{
						tr_sim_eff_mode  = tr_sim_eff_mode_determine ();
						Tr_Tx_Accelerate = (tr_sim_eff_mode == TrC_Trans_Efficiency) ? 1 : 0;
				
						Tx_efficiency_read = OPC_TRUE;
						}
				
					/* The following will be gone once the above is implemented. */
					/* Determine if the model is to make use of the token		*/
					/* 'acceleration' mechanism.  If not, every passing of the	*/	
					/* token will be explicitly modeled, leading to large		*/
					/* numbers of events being scheduled when the ring is idle	*/
					/* (i.e., no stations have data to send).					*/
					tr_attrs_ptr->Tk_Accelerate = 1;
				
					/* Create an Interface Control Information structure - used	*/
					/* when delivering received frames to the LLC.				*/
					Tr_To_Llc_Ici_Ptr = op_ici_create ("tr_mac_ind");
					if (Tr_To_Llc_Ici_Ptr == OPC_NIL)
						{
						tr_mac_error ("Unable to create ICI for delivering frames to LLC.", OPC_NIL, OPC_NIL);
						}
				
					/* Determine object identifier of transmitter connecting	*/
					/* this MAC to the ring.									*/
					tx_objid = op_topo_assoc (Tr_My_Objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, PHY_OUT_STRM); 
				 
					/* Get the compound attribute transmitter channel identifier.	*/
					op_ima_obj_attr_get (tx_objid, "channel", &tx_comp_attr_objid);
				
					/* Determine the bitrate used by the transmitter's channel */
					tx_channel_objid = op_topo_child (tx_comp_attr_objid, OPC_OBJTYPE_PTTXCH, 0);
					if (op_ima_obj_attr_get (tx_channel_objid, "data rate", &(tr_attrs_ptr->BPS)) == OPC_COMPCODE_FAILURE)
						{
						tr_mac_error ("Unable to read medium speed.", OPC_NIL, OPC_NIL);
						}
					
					/* Determine if the mac layer will operate in "promiscuous	*/
					/* mode". If enabled, this process receives every packet	*/
					/* placed on the ring and sends a copy of it to LLC.		*/
					op_ima_obj_attr_get (mac_attr_objid, "Promiscuous Mode", &promiscuous);
				
					/* Register ring ID and data rate information into the		*/
					/* model-wide registry.										*/
					oms_pr_attr_set (own_process_record_handle,
							"identifier",	OMSC_PR_NUMBER,		(double) Tr_Ring_ID,
							"link_speed",	OMSC_PR_NUMBER,		tr_attrs_ptr->BPS,
							OPC_NIL);
				
					/* Register throughput statistic handles.					*/
					packet_thru_handle     = op_stat_reg ("Token Ring.Traffic Received (packets)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_thru_handle        = op_stat_reg ("Token Ring.Traffic Received (bits)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					packet_sec_thru_handle = op_stat_reg ("Token Ring.Traffic Received (packets/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					bit_sec_thru_handle    = op_stat_reg ("Token Ring.Traffic Received (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					ete_handle             = op_stat_reg ("Token Ring.Delay (sec)", 					OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					global_ete_handle      = op_stat_reg ("Token Ring.Delay (sec)", 					OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
					mac_delay_gstathandle  = op_stat_reg ("Token Ring.Media Access Delay (sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
					/* If we are a part of a bridge or switch node, then we can	*/
					/* not be the final destination of a MAC frame. Hence,		*/
					/* update our status in the address pool.					*/
					if (mac_is_part_of_bridge == OPC_TRUE)
						oms_aa_dest_status_set (oms_aa_handle, (int) Tr_My_Address, OmsC_Aa_Invalid_Destination);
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
				
				/* Create an instance of the List data structure.						*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				
				/* Discover all processes that are neighbors of the parent module and	*/
				/* that have registered a value of 'ipx_bcast_intf' for the value of	*/
				/* the 'protocol' attribute.											*/
				oms_pr_process_discover (Tr_My_Objid, proc_record_handle_list_ptr,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (Tr_My_Objid)),
					"protocol",  		OMSC_PR_STRING, "ipx_bcast_intf",
					OPC_NIL);
					
				/* For each ethernet data link implementation, there should be just one	*/
				/* neighbor module hosting the 'ipx_bcast_intf' process. If this is		*/
				/* true then obtain the object ID of that neighbor module.				*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					/* Else, access the single process record handle.					*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the value of the 'protocol' attribute published by the	*/
					/* IPX process.														*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
						OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						tr_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Determine the input and output stream indices to be used when	*/
					/* sending/receiving packets from the IPX network layer.			*/
					if (oms_tan_neighbor_streams_find (
						Tr_My_Objid, mod_objid, &strm_from_ipx, &strm_to_ipx) ==
						OPC_COMPCODE_FAILURE)
						{
						tr_mac_error (
							"Failed to determine the input and output streams from and to",
							"the IPX network layer implementation.", OPC_NIL);
						}
					}
				
				else if (op_prg_list_size (proc_record_handle_list_ptr) == 0)
					{
					/* If there is no neighbor module hosting the ipx_bcast_intf process	*/
					/* set the values of the I/P and O/P stream state vars to OPC_INT_UNDEF */
					strm_to_ipx		= OPC_INT_UNDEF;
					strm_from_ipx	= OPC_INT_UNDEF;
					}
				
				/* If more than one neighbor module was found then flag the error and	*/
				/* exit the simulation.													*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) > 1)
					{
					tr_mac_error (
						"Found more than one IPX Broadcast Intf. process registered in OMS PR.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				/*****************************************************************/
				/* Find out if an IP stack or a generic source is present		 */
				/*****************************************************************/
				
				/* Create an instance of the List data structure.	*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				
				/* Discover all processes that are neighbors of the parent module and		*/
				/* that have registered a value of 'mac_if' for the value of the 'location'	*/
				/* attribute.																*/
				oms_pr_process_discover (Tr_My_Objid, proc_record_handle_list_ptr,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (Tr_My_Objid)),
					"location",  		OMSC_PR_STRING, "mac_if",
					OPC_NIL);
					
				/* For each  Token Ring data link implementation, there should be just one		*/
				/* neighbor module hosting the 'mac_if' process. If this is true then	*/
				/* obtain the object ID of that neighbor module.						*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					/* Access the single process record handle.							*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
						
					/* Obtain the value of the 'module objid' attribute published by	*/
					/* the mac_interface process.										*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
						OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						tr_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Determine the input and output stream indices to be used when	*/	
					/* sending/receiving packets from the mac interface layer.			*/
					if (oms_tan_neighbor_streams_find (
						Tr_My_Objid, mod_objid, &strm_from_higher_layer, &strm_to_higher_layer) ==
						OPC_COMPCODE_FAILURE)
						{
						tr_mac_error (
							"Failed to determine the I/P and O/P streams from and to the mac interface",
							"network layer implementation.", OPC_NIL);
						}
					}
				/* If there is no neighbor module hosting the mac_if process			 */
				/* set the values of the I/P and O/P stream state vars. to OPC_INT_UNDEF */
				/* and flag an error and exit the simulation							 */
				else if (op_prg_list_size (proc_record_handle_list_ptr) == 0)
					{
					strm_to_higher_layer		= OPC_INT_UNDEF;
					strm_from_higher_layer		= OPC_INT_UNDEF;
					}
				
				/* If more than one neighbor module was found then flag the error and	*/
				/* exit the simulation.													*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) > 1)
					{
					tr_mac_error (
						"Found more than one MAC Interface process above the MAC layer", 
						"registered in the process registry", OPC_NIL);
					}
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (ring_reg) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [ring_reg trans conditions]", state7_trans_conds)
			FSM_INIT_COND (SWITCHED_MODE)
			FSM_TEST_COND (SHARED_MODE)
			FSM_TEST_LOGIC ("ring_reg")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, SW_MODE_INIT;;, "SWITCHED_MODE", "SW_MODE_INIT;", "ring_reg", "switched", "tr_177", "tr_mac_op_v2 [ring_reg -> switched : SWITCHED_MODE / SW_MODE_INIT;]")
				FSM_CASE_TRANSIT (1, 11, state11_enter_exec, ;, "SHARED_MODE", "", "ring_reg", "shared_init", "tr_184", "tr_mac_op_v2 [ring_reg -> shared_init : SHARED_MODE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (switched) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "switched", state8_enter_exec, "tr_mac_op_v2 [switched enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [switched enter execs]", state8_enter_exec)
				{
				/** The MAC operates in "Switched" mode. Note	**/
				/** that:										**/
				/**	 1.	Packet arrivals from higher layers are	**/
				/**		handled by the llc_interface_v2 child	**/
				/**		process. It obtains and forwards frames	**/
				/**		to and from the LLC layer independently	**/
				/**	 2.	Packet arrivals from lower layers are	**/
				/**		handled by this state.					**/
				/**	All the actions performed in this state are	**/
				/**	written in the "exit executives".			**/
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"tr_mac_op_v2")


			/** state (switched) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "switched", "tr_mac_op_v2 [switched exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [switched exit execs]", state8_exit_exec)
				{
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					/* Accept the incoming packet.								*/
					Tr_Pkptr = op_pk_get (PHY_IN_STRM);
				
					/* Determine whether or not to accept the packet and send it	*/
					/* up to the higher layers.										*/
				
					/* If the packet is a broadcast packet and the packet was not	*/
					/* sent by this MAC, accept it.									*/
					if ((tr_pk_info_int64 (DA, Tr_Pkptr) == TRC_BROADCAST_ADDR) && (tr_pk_info (LSMID, Tr_Pkptr) != Tr_My_Objid))
						{
						accept = OPC_TRUE;
						}
				
					/* If the destination address is my address, accept it.			*/
					if (tr_pk_info_int64 (DA, Tr_Pkptr) == Tr_My_Address)
						{
						accept = OPC_TRUE;
						}
					else if (tr_mac_virtual_address_check ((HsrpT_Mac_Address)tr_pk_info_int64 (DA, Tr_Pkptr)))
						accept = OPC_TRUE;
							
					/* If in promiscuous mode and this packet was not sent by this	*/
					/* MAC, accept it.												*/
					else if ((promiscuous == OPC_TRUE) && (tr_pk_info (LSMID, Tr_Pkptr) != Tr_My_Objid))
						{
						/* If the node is a gateway, accept all packets. We suppose that this	*/
						/* router is a one-armed router. All incoming traffic from the network	*/
						/* will be accepted and sent back if the packet is destinated for the	*/
						/* same network it is coming from.										*/
						if (mac_port_of_a_gateway_node == OPC_TRUE)
							{
							/* Don't accept BPDU packets. The gateway should not return BPDU	*/
							/* packets otherwise the STA algorithm will disable the loop link.	*/
							/* if (tr_pk_info_int64 (DA, Tr_Pkptr) != TRC_BRIDGE_BROADCAST_ADDR)		*/
							if (tr_pk_info_int64 (DA, Tr_Pkptr) != TRC_BRIDGE_BROADCAST_ADDR)
								{
								/* Packet is not a BPDU. Accept it.	*/
								accept = OPC_TRUE;
								}
				        	else
								{
								/* Packet is a BPDU. Refuse it.	*/
								accept = OPC_FALSE;
								}
							}
						else
							{
							accept = OPC_TRUE;
							}
						}
				
					/* If this packet is not acceptable by this MAC, destroy it.	*/
					if (accept == OPC_FALSE)
						{
						op_pk_destroy (Tr_Pkptr);
						}
					else
						{
						list_size = op_prg_list_size (phys_layer_pkt_list_ptr);
						
						if (list_size == 0)
							{
							/*	Compute the transmission delay		*/
							tr_pk_size = (double) op_pk_total_size_get (Tr_Pkptr);
							
							tx_delay = tr_pk_size / tr_attrs_ptr->BPS;
				
							current_time = op_sim_time ();
				
							last_transmission = current_time + tx_delay;
				
							op_intrpt_schedule_self (last_transmission, 0);
							}
				
						op_prg_list_insert (phys_layer_pkt_list_ptr, Tr_Pkptr, OPC_LISTPOS_TAIL);
						}
					}
				else
					{
					/*	dequeue the packet from the list.	*/
					Tr_Pkptr = (Packet*) op_prg_list_remove (phys_layer_pkt_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Incoming frame should be forwarded to the LLC layer.		*/
					tr_send_packet_to_llc (Tr_Pkptr, OPC_TRUE);
				
					list_size = op_prg_list_size (phys_layer_pkt_list_ptr);
				
					if (list_size > 0)
						{
						Tr_Pkptr = (Packet*) op_prg_list_access (phys_layer_pkt_list_ptr, OPC_LISTPOS_HEAD);
				
						/*	Compute the transmission delay		*/
						tr_pk_size = (double) op_pk_total_size_get (Tr_Pkptr);
							
						tx_delay = tr_pk_size / tr_attrs_ptr->BPS;
				
						current_time = op_sim_time ();
				
						last_transmission = current_time + tx_delay;
				
						op_intrpt_schedule_self (last_transmission, 0);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (switched) transition processing **/
			FSM_TRANSIT_FORCE (8, state8_enter_exec, ;, "default", "", "switched", "switched", "tr_181", "tr_mac_op_v2 [switched -> switched : default / ]")
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (9, "init", "tr_mac_op_v2 [init enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [init enter execs]", state9_enter_exec)
				{
				/* The first station to initialize assigns a unique ring ID		*/
				/* and a unique station address for all stations on the ring.	*/
				/* Obtain this module's identifier and node object identifier.	*/
				Tr_My_Objid = op_id_self ();
				own_node_objid = op_topo_parent (Tr_My_Objid);
				
				/* Find the transmitter, which will identify any link connected.*/
				tx_objid = op_topo_assoc (Tr_My_Objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
				
				/* Find out the number of links connected to the transmitter.	*/
				number_of_links_connected = op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
				
				/* Only mac's that are connected should participate in the		*/
				/* registration. If there is no link, then do not register this	*/
				/* node. This port will not be used for any data transmission.	*/
				if (number_of_links_connected == 0)
					{
					mac_operational_mode = TrC_Mac_Not_Connected;
					}
				else
					{
					/* Initialize log handles to enable simulation notification log	*/
					tr_notif_log_handles_init ();
				
					/* Get a handle to the network-wide layer-2 address pool.		*/
					oms_aa_handle = oms_aa_address_handle_get ("MAC Addresses", "Address");
				
					/* Initialize the reassembly buffer -- to be used when this MAC	*/
					/* receive segments (rather than complete packets). This is a	*/
					/* typical condition in a multiprotocol switched environment	*/
					/* (e.g., FDDI frame segments coming to Token Ring).			*/
					reassembly_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, 
						OPC_SAR_BUF_OPT_DEFAULT);
				
					/* Initialize the HSRP virtual address info pointer					*/
					hsrp_info_ptr = OPC_NIL;
				
					/* Irrespective of whether the MAC is operating in "Shared" or	*/
					/* "Switched" mode, register this MAC process in the global		*/
					/* registry. Obtain the process's process handle.				*/
					mac_prohandle = op_pro_root (Tr_My_Objid);
					
					/* Obtain the name of the process.								*/
					op_ima_obj_attr_get (Tr_My_Objid, "process model", proc_model_name);
				
					/* Register this MAC process in the model-wide registry.		*/
					own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid,
						Tr_My_Objid, mac_prohandle, proc_model_name);
				
					/* Register this protocol attribute and the MAC type of this	*/
					/* process along with the auto address handle into the			*/
					/* model-wide registry.											*/
					oms_pr_attr_set (own_process_record_handle,
						"protocol",				OMSC_PR_STRING,		"mac",
						"mac_type",				OMSC_PR_STRING,		"tr",
						"auto address handle", 	OMSC_PR_POINTER, 	oms_aa_handle,
						OPC_NIL);
					}
				
				/* Schedule an interrupt to move to the second phase of the		*/
				/* initialization.												*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"tr_mac_op_v2")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "init", "tr_mac_op_v2 [init exit execs]")


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [init trans conditions]", state9_trans_conds)
			FSM_INIT_COND (!UNCONNECTED)
			FSM_TEST_COND (UNCONNECTED)
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "!UNCONNECTED", "", "init", "ring_reg", "tr_183", "tr_mac_op_v2 [init -> ring_reg : !UNCONNECTED / ]")
				FSM_CASE_TRANSIT (1, 10, state10_enter_exec, ;, "UNCONNECTED", "", "init", "mac_not_used", "tr_102", "tr_mac_op_v2 [init -> mac_not_used : UNCONNECTED / ]")
				}
				/*---------------------------------------------------------*/



			/** state (mac_not_used) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "mac_not_used", state10_enter_exec, "tr_mac_op_v2 [mac_not_used enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [mac_not_used enter execs]", state10_enter_exec)
				{
				/* There is no link connected to the tranceivers of this MAC. This	*/
				/* is allowed if the MAC is inside of a bridge or switch node.		*/
				/* Verify this.														*/
				if (mac_is_part_of_bridge == OPC_TRUE)
					{
					/* We are inside of a bridge/switch. Display a message.			*/
					if (op_prg_odb_trace_active ())
						{
						sprintf (msg0, 
							"The Token Ring MAC module (objid %d) is entering the state", Tr_My_Objid);
				
						op_prg_odb_print_minor (msg0, 
							"corresponding to a case when the MAC protocol features", 
							"for this module are not used. It may be a bridge port",
							"which is not associated with any physical ring or hub.", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"tr_mac_op_v2")


			/** state (mac_not_used) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "mac_not_used", "tr_mac_op_v2 [mac_not_used exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [mac_not_used exit execs]", state10_exit_exec)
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
				FSM_PROFILE_SECTION_OUT (state10_exit_exec)


			/** state (mac_not_used) transition processing **/
			FSM_TRANSIT_FORCE (10, state10_enter_exec, ;, "default", "", "mac_not_used", "mac_not_used", "tr_187", "tr_mac_op_v2 [mac_not_used -> mac_not_used : default / ]")
				/*---------------------------------------------------------*/



			/** state (shared_init) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "shared_init", state11_enter_exec, "tr_mac_op_v2 [shared_init enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_op_v2 [shared_init enter execs]", state11_enter_exec)
				{
				/* Keep track of the station with the lowest address on the		*/
				/* ring.														*/
				tr_attrs_ptr->Num_Stations++;
				tr_station_register (Tr_My_Address);
				
				/* Get the Timer Holding Token time and the time	*/
				/* it takes for a station to modify its own stacks.	*/
				if (op_ima_obj_attr_get (mac_attr_objid, "THT Duration", &Tr_THT_Exp) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (mac_attr_objid, "Stack Modification Time", &Tr_Mod_Stacks_Time) == OPC_COMPCODE_FAILURE)
					{
					tr_mac_error ("Unable to read process attributes.", OPC_NIL, OPC_NIL);
					}
				
				/* Determine if the model is to make use of the token	*/
				/* 'acceleration' mechanism.  If not, every passing of	*/
				/* the token will be explicitly modeled, leading to		*/
				/* large numbers of events being scheduled when the		*/
				/* ring is idle (i.e., no stations have data to send).	*/
				tr_attrs_ptr->Tk_Accelerate = 1;
				
				if (!tr_attrs_ptr->Tk_Accelerate)
					tr_attrs_ptr->Tk_Block_Base_Station = -1;
				
				/* Schedule a self interrupt for the current time so that each station	*/
				/* can calculate its round trip time after all stations have executed	*/
				/* their init enter execs.  This is necessary because round trip time	*/
				/* depends on all propagation delays and station latencies.				*/
				evh = op_intrpt_schedule_self (op_sim_time (), 0);
				if (op_ev_valid (evh) == OPC_FALSE)
					{
					tr_mac_error ("Unable to schedule self interrupt to calculate round trip time.", OPC_NIL, OPC_NIL);
					}
				
				/* Check if the packet analyzer functionality has been		*/
				/* enabled on the surrounding node.							*/
				pkt_capture_info_ptr = oms_pkt_analyzer_info_parse (Tr_My_Objid, "pkt_capture_mode");
				if (pkt_capture_info_ptr->num_specifications > 0)
					{
					/* Schedule a procedure which will be called for this process at the 	*/
					/* end of simulation.													*/
					op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, tr_mac_endsim_intrpt_process, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"tr_mac_op_v2")


			/** state (shared_init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "shared_init", "tr_mac_op_v2 [shared_init exit execs]")


			/** state (shared_init) transition processing **/
			FSM_TRANSIT_FORCE (6, state6_enter_exec, ;, "default", "", "shared_init", "shared", "tr_17", "tr_mac_op_v2 [shared_init -> shared : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (9,"tr_mac_op_v2")
		}
	}




void
_op_tr_mac_op_v2_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_tr_mac_op_v2_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Print out some of the important state variables. */
		printf ("Tr_Ring_ID = %d\n", Tr_Ring_ID);
		printf ("Tr_Tk_Prio = %d\n", Tr_Tk_Prio);
		printf ("Tr_R_Pr    = %d\n", Tr_R_Pr);
		printf ("Tr_R_Rr    = %d\n", Tr_R_Rr);
		printf ("Tr_R_Sx    = %d\n", Tr_R_Sx);
		printf ("Tr_R_Sr    = %d\n", Tr_R_Sr);
		printf ("Tr_Pm      = %d\n", Tr_Pm);
		
		/* Toggle trace mode. */
		tr_attrs_ptr->Trace = !tr_attrs_ptr->Trace;
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_tr_mac_op_v2_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_tr_mac_op_v2_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_tr_mac_op_v2_svar function. */
#undef Tr_THT
#undef Tr_F_MA
#undef Tr_R_Pr
#undef Tr_R_Rr
#undef Tr_S_Sr
#undef Tr_S_Sx
#undef Tr_Token
#undef Tr_Pkptr
#undef Tr_R_Sr
#undef Tr_R_Sx
#undef Tr_My_Objid
#undef Tr_My_Address
#undef Tr_My_Ring_Index
#undef init_evh
#undef Tr_To_Llc_Ici_Ptr
#undef Tr_Tk_Prio
#undef Tr_Pm
#undef Tr_PDU_Xmt_Time
#undef Tr_I_Flag_Hndl
#undef Tr_I_Flag_Hndl_OK
#undef Tr_Ring_ID
#undef Tr_THT_Exp
#undef Tr_Mod_Stacks_Time
#undef promiscuous
#undef tr_attrs_ptr
#undef packet_thru_handle
#undef bit_thru_handle
#undef packet_sec_thru_handle
#undef bit_sec_thru_handle
#undef ete_handle
#undef global_ete_handle
#undef hub_objid
#undef mac_operational_mode
#undef dest_mac_objid
#undef dest_strm_index
#undef own_process_record_handle
#undef mac_is_part_of_bridge
#undef tr_sim_eff_mode
#undef phys_layer_pkt_list_ptr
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
#undef pkt_capture_info_ptr
#undef mac_comp_objid
#undef mac_attr_objid
#undef hsrp_info_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_tr_mac_op_v2_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_tr_mac_op_v2_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (tr_mac_op_v2)",
		sizeof (tr_mac_op_v2_state));
	*init_block_ptr = 18;

	FRET (obtype)
	}

VosT_Address
_op_tr_mac_op_v2_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	tr_mac_op_v2_state * ptr;
	FIN_MT (_op_tr_mac_op_v2_alloc (obtype))

	ptr = (tr_mac_op_v2_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "tr_mac_op_v2 [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_tr_mac_op_v2_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	tr_mac_op_v2_state		*prs_ptr;

	FIN_MT (_op_tr_mac_op_v2_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (tr_mac_op_v2_state *)gen_ptr;

	if (strcmp ("Tr_THT" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_THT);
		FOUT
		}
	if (strcmp ("Tr_F_MA" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_F_MA);
		FOUT
		}
	if (strcmp ("Tr_R_Pr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_R_Pr);
		FOUT
		}
	if (strcmp ("Tr_R_Rr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_R_Rr);
		FOUT
		}
	if (strcmp ("Tr_S_Sr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_S_Sr);
		FOUT
		}
	if (strcmp ("Tr_S_Sx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_S_Sx);
		FOUT
		}
	if (strcmp ("Tr_Token" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Token);
		FOUT
		}
	if (strcmp ("Tr_Pkptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Pkptr);
		FOUT
		}
	if (strcmp ("Tr_R_Sr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_R_Sr);
		FOUT
		}
	if (strcmp ("Tr_R_Sx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_R_Sx);
		FOUT
		}
	if (strcmp ("Tr_My_Objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_My_Objid);
		FOUT
		}
	if (strcmp ("Tr_My_Address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_My_Address);
		FOUT
		}
	if (strcmp ("Tr_My_Ring_Index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_My_Ring_Index);
		FOUT
		}
	if (strcmp ("init_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->init_evh);
		FOUT
		}
	if (strcmp ("Tr_To_Llc_Ici_Ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_To_Llc_Ici_Ptr);
		FOUT
		}
	if (strcmp ("Tr_Tk_Prio" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Tk_Prio);
		FOUT
		}
	if (strcmp ("Tr_Pm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Pm);
		FOUT
		}
	if (strcmp ("Tr_PDU_Xmt_Time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_PDU_Xmt_Time);
		FOUT
		}
	if (strcmp ("Tr_I_Flag_Hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_I_Flag_Hndl);
		FOUT
		}
	if (strcmp ("Tr_I_Flag_Hndl_OK" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_I_Flag_Hndl_OK);
		FOUT
		}
	if (strcmp ("Tr_Ring_ID" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Ring_ID);
		FOUT
		}
	if (strcmp ("Tr_THT_Exp" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_THT_Exp);
		FOUT
		}
	if (strcmp ("Tr_Mod_Stacks_Time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Mod_Stacks_Time);
		FOUT
		}
	if (strcmp ("promiscuous" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->promiscuous);
		FOUT
		}
	if (strcmp ("tr_attrs_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_attrs_ptr);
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
	if (strcmp ("hub_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hub_objid);
		FOUT
		}
	if (strcmp ("mac_operational_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_operational_mode);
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
	if (strcmp ("mac_is_part_of_bridge" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_is_part_of_bridge);
		FOUT
		}
	if (strcmp ("tr_sim_eff_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_sim_eff_mode);
		FOUT
		}
	if (strcmp ("phys_layer_pkt_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->phys_layer_pkt_list_ptr);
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
	if (strcmp ("pkt_capture_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkt_capture_info_ptr);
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

