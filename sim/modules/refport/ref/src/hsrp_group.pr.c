/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/rrp/hsrp_group.pr.c (137626 bytes, 3728 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: hsrp_group.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char hsrp_group_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DF 6B12F4DF 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <opnet.h>
#include <hsrp.h>
#include <nato.h>
#include <ip_rte_v4.h>
#include <ip_mcast_support.h>
#include <udp_api.h>
#include <oms_pr.h>
#include <oms_auto_addr_support.h>

/* Define traces to be used					*/
#define		LTRACE_ACTIVE			op_prg_odb_ltrace_active ("hsrp")

#define		LTRACE_STATES	op_prg_odb_ltrace_active ("hsrp_states")  || \
									op_prg_odb_ltrace_active ("hsrp")

#define		LTRACE_PACKETS	op_prg_odb_ltrace_active ("hsrp_packets") || \
									op_prg_odb_ltrace_active ("hsrp")

/* Macros Used to Represent Transitions. 	*/
#define		LISTEN			(intrpt_code == HsrpC_Intrpt_Listen)

#define		LEARN			(intrpt_code == HsrpC_Intrpt_Learn)

#define		SPEAK			(intrpt_code == HsrpC_Intrpt_Speak)

#define		STANDBY			(intrpt_code == HsrpC_Intrpt_Standby)

#define		ACTIVE			(intrpt_code == HsrpC_Intrpt_Active)

#define		INITIAL			(intrpt_code == HsrpC_Intrpt_Initial)


#define		START			((intrpt_type == OPC_INTRPT_SELF) && \
									(intrpt_code == HsrpC_Intrpt_Hsrp))
	
typedef struct HsrpT_Group_Pkt_Info
	{
	IpT_Address		src_addr;
	IpT_Address		dest_addr;
	int				intf_num;
	HsrpT_State		hsrp_state;
	Packet*			data_pkptr;
	} HsrpT_Group_Pkt_Info;

/* Variables used							*/
char						temp_addr_str [256];
static HsrpT_Intrpt_Code	intrpt_code 			= HsrpC_Intrpt_Invalid; /* Holds the value of interrupt code		*/
static int					intrpt_type 			= OPC_INT_UNDEF;		/* Holds the value of type of interrupt 	*/
static NatoT_Table_Handle	temp_ip_table_handle 	= OPC_NIL;				/* Hold the handle to IP Nato Table			*/

/* Function declerations					*/		
static void					hsrp_group_info_from_parent_read (void);
static int					hsrp_open_udp_port (void);
static void					hsrp_group_msg_send (HsrpT_State hsrp_state, HsrpT_Op_Code op_code);
static void					hsrp_group_write_code_info (HsrpT_Intrpt_Code intrpt_code);
static HsrpT_Intrpt_Code	hsrp_group_process_incoming_packet (HsrpT_State hsrp_state);
static void					hsrp_group_event_info_get (void);
static int					hsrp_group_packet_send (Packet *data_pkptr, IpT_Address src_addr, 
												IpT_Address dest_addr, int intf_num, HsrpT_State hsrp_state);
static HsrpT_Intrpt_Code	hsrp_group_process_packet_in_learn_state (HsrpT_Message_Fields*	packet_fields_ptr);
static HsrpT_Intrpt_Code	hsrp_group_process_packet_in_listen_state (HsrpT_Message_Fields*	packet_fields_ptr);
static HsrpT_Intrpt_Code	hsrp_group_process_packet_in_speak_state (HsrpT_Message_Fields*	packet_fields_ptr);
static HsrpT_Intrpt_Code	hsrp_group_process_packet_in_standby_state (HsrpT_Message_Fields*	packet_fields_ptr);
static HsrpT_Intrpt_Code	hsrp_group_process_packet_in_active_state (HsrpT_Message_Fields*	packet_fields_ptr);
static HsrpT_Intrpt_Code	hsrp_group_stop (void);
static HsrpT_Intrpt_Code	hsrp_group_restart (void);
static HsrpT_Intrpt_Code	hsrp_group_process_link_fail_rec (void);
static void					hsrp_virtual_addr_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr);
static void					hsrp_parameters_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr);
static void					hsrp_virtual_address_activate (void);
static void					hsrp_virtual_address_deactivate (void);
static void					hsrp_standby_timer_reset (void);
static void					hsrp_active_timer_reset (void);
static void					hsrp_group_same_priority_message_process (HsrpT_Message_Fields* packet_fields_ptr);
static void					hsrp_traffic_sent_stats_write (Packet* data_pkptr);
static void					hsrp_traffic_received_stats_write (Packet* data_pkptr);
static void					hsrp_router_status_active_write ();
static void					hsrp_router_status_standby_write ();
static void					hsrp_group_schedule_preemption ();
static void					hsrp_timers_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr);
static void					hsrp_group_stop_timers ();
static void					hsrp_group_state_string_get (HsrpT_State hsrp_state, char* state_str);
EXTERN_C_BEGIN 
void						hsrp_group_packet_send_proc (void* state_ptr, int PRG_ARG_UNUSED (code));
EXTERN_C_END
static void 				hsrp_group_packet_send_schedule (Packet *data_pkptr, IpT_Address src_addr, IpT_Address dest_addr, int intf_num, HsrpT_State hsrp_state);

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
	HsrpT_Group_Info*	      		hsrp_group_info_ptr                             ;
	Objid	                  		node_objid                                      ;
	Objid	                  		module_objid                                    ;
	Objid	                  		udp_objid                                       ;
	Ici*	                   		command_ici_ptr                                 ;
	int	                    		input_strm                                      ;
	int	                    		output_strm                                     ;
	IpT_Rte_Module_Data*	   		ip_module_data_ptr                              ;
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;
	HsrpT_Virtual_Addr_Info*			sv_virtual_addr_info_ptr                        ;
	Evhandle	               		active_timer_expire_evhandle                    ;
	Evhandle	               		standby_timer_expire_evhandle                   ;
	HsrpT_Event	            		event_info                                      ;
	Packet*	                		hsrp_pkt_ptr                                    ;
	Evhandle	               		hello_timer_expire_evhandle                     ;
	Boolean	                		active_router_selected                          ;
	Prohandle	              		own_prohandle                                   ;
	InetT_Address	          		interface_address                               ;
	InetT_Subnet_Mask	      		interface_mask                                  ;
	HsrpT_Group_Node_Stathandles*			group_local_sth_ptr                             ;
	HsrpT_Group_Stathandles*			group_global_sth_ptr                            ;
	Boolean	                		hsrp_params_known                               ;
	} hsrp_group_state;

#define hsrp_group_info_ptr     		op_sv_ptr->hsrp_group_info_ptr
#define node_objid              		op_sv_ptr->node_objid
#define module_objid            		op_sv_ptr->module_objid
#define udp_objid               		op_sv_ptr->udp_objid
#define command_ici_ptr         		op_sv_ptr->command_ici_ptr
#define input_strm              		op_sv_ptr->input_strm
#define output_strm             		op_sv_ptr->output_strm
#define ip_module_data_ptr      		op_sv_ptr->ip_module_data_ptr
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define sv_virtual_addr_info_ptr		op_sv_ptr->sv_virtual_addr_info_ptr
#define active_timer_expire_evhandle		op_sv_ptr->active_timer_expire_evhandle
#define standby_timer_expire_evhandle		op_sv_ptr->standby_timer_expire_evhandle
#define event_info              		op_sv_ptr->event_info
#define hsrp_pkt_ptr            		op_sv_ptr->hsrp_pkt_ptr
#define hello_timer_expire_evhandle		op_sv_ptr->hello_timer_expire_evhandle
#define active_router_selected  		op_sv_ptr->active_router_selected
#define own_prohandle           		op_sv_ptr->own_prohandle
#define interface_address       		op_sv_ptr->interface_address
#define interface_mask          		op_sv_ptr->interface_mask
#define group_local_sth_ptr     		op_sv_ptr->group_local_sth_ptr
#define group_global_sth_ptr    		op_sv_ptr->group_global_sth_ptr
#define hsrp_params_known       		op_sv_ptr->hsrp_params_known

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	hsrp_group_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((hsrp_group_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/* These are the different state transitions for HSRP, based on events		*/
/* Following text is taken from RFC 2281, that explains the state			*/
/*  transition diagram														*/
/*

State Transitions

   This table describes the state transitions of the state machine.  For
   each event and current state of the router, the router MUST perform
   the set of actions specified and transition to the designated state.
   If no action is specified, no action should be taken.  If no state
   change is specified, no state change should be performed.

   The notation used in this table has the specified set of actions
   listed as letters corresponding to the actions listed in section 5.6.
   The next state is listed as a number as specified in section 5.3.  A
   slash ('/') separates the actions and states.  Certain state
   transitions have alternatives which depend on external state.
   Alternatives are separated by a '|'.  See the attached notes for
   details on these transitions.

                                                 States
+-----+----------+----------+----------+----------+----------+----------+
|     |    1     |     2    |    3     |    4     |    5     |     6    |
|     |  Initial |  Learn   |  Listen  |  Speak   |  Standby |   Active |
+-----+----------+----------+----------+----------+----------+----------+
|Event|                                                                 |
+-----+----------+----------+----------+----------+----------+----------+
|  a  |  AB/2|3+ |          |          |          |          |          |
+-----+----------+----------+----------+----------+----------+----------+
|  b  |          |   CD/1   |   CD/1   |   CD/1   |   CD/1   |   CDH/1  |
+-----+----------+----------+----------+----------+----------+----------+
|  c  |          |          |   AB/4   |          |  CDFI/6  |          |
+-----+----------+----------+----------+----------+----------+----------+
|  d  |          |          |   B/4    |   D/5    |          |          |
+-----+----------+----------+----------+----------+----------+----------+
|  e  |          |          |          |    F     |    F     |    F     |
+-----+----------+----------+----------+----------+----------+----------+
|  f  |          |          |          |   B/3    |   B/3    |          |
+-----+----------+----------+----------+----------+----------+----------+
|  g  |          |   EAB/3  |    EA    |   EA     |   EA     |   AB/4   |
+-----+----------+----------+----------+----------+----------+----------+
|  h  |          |   EAB/3  | A|BGFI/6*| A|BGFI/6*| A|BGFI/6*|    G     |
+-----+----------+----------+----------+----------+----------+----------+
|  i  |          |          |   AB/4   |   A      |  CFI/6   |          |
+-----+----------+----------+----------+----------+----------+----------+
|  j  |          |          |          |          |          |   ABH/4  |
+-----+----------+----------+----------+----------+----------+----------+
|  k  |          |          |    B     |   B/3    |  B/3     |    B     |
+-----+----------+----------+----------+----------+----------+----------+
|  l  |          |          |    B/4   |   D/5    |          |    B     |
+-----+----------+----------+----------+----------+----------+----------+

   Notes

   +   If the virtual IP address is configured, set state 3 (Listen) If
   the virtual IP address is not configured, set state 2 (Learn).  In
   either case do actions A and B.

   *   If the router is configured to preempt do actions B, G, F, and I
   and set state to 6 (Active).  If the router is not configured to
   preempt do actions A with no state change.

5.3 States

   Each router in the group participates in the protocol by implementing
   a simple state machine.  This specification describes the externally
   visible behavior of this state machine.  Implementations MAY vary
   their internal implementations within the functional description of
   the state machine.

   All routers begin in the Initial state.  This section discusses the
   intent of each state.  For specific details on the actions taken in
   each state, please see the state transition table in section 5.7.

   1. Initial

      This is the starting state and indicates that HSRP is not running.
      This state is entered via a configuration change or when an
      interface first comes up.

   2. Learn

      The router has not determined the virtual IP address, and not yet
      seen an authenticated Hello message from the active router.  In
      this state the router is still waiting to hear from the active
      router.

   3. Listen

      The router knows the virtual IP address, but is neither the active
      router nor the standby router.  It listens for Hello messages from
      those routers.

   4. Speak

      The router sends periodic Hello messages and is actively
      participating in the election of the active and/or standby router.
      A router cannot enter Speak state unless it has the virtual IP
      address.

   5. Standby

      The router is a candidate to become the next active router and
      sends periodic Hello messages.  Excluding transient conditions,
      there MUST be at most one router in the group in Standby state.

   6. Active

      The router is currently forwarding packets that are sent to the
      group's virtual MAC address.  The router sends periodic Hello
      messages.  Excluding transient conditions, there MUST be at most
      one router in Active state in the group.

5.4 Timers

   Each router maintains three timers, an Active timer, a Standby timer,
   and a Hello timer.

   The Active timer is used to monitor the active router.  The active
   timer is started anytime an authenticated Hello message is seen from
   the active router.  It is set to expire in the Holdtime seen in the
   Hello message.

   The Standby timer is used to monitor the standby router The Standby
   timer is started anytime an authenticated Hello message is seen from
   the standby router.  It is set to expire in the Holdtime seen in the
   Hello message.

   The Hello timer expires once per Hellotime period.  If the router is
   in Speak, Standby, or Active states, it should generate a Hello
   message upon Hello timer expiry.  The Hello timer MUST be jittered.

5.5 Events

   These are the events in the HSRP finite state machine.

      a - HSRP is configured on an enabled interface.

      b - HSRP is disabled on an interface or the interface is disabled.

      c - Active timer expiry.  The Active timer was set to the Holdtime
      when the last Hello message was seen from the active router.

      d - Standby timer expiry.  The Standby timer was set to the
      Holdtime when the last Hello message was seen from the standby
      router.

      e - Hello timer expiry.  The periodic timer for sending Hello
      messages has expired.

      f - Receipt of a Hello message of higher priority from a router in
      Speak state.

      g - Receipt of a Hello message of higher priority from the active
      router.

      h - Receipt of a Hello message of lower priority from the active
      router.

      i - Receipt of a Resign message from the active router.

      j - Receipt of a Coup message from a higher priority router.

      k - Receipt of a Hello message of higher priority from the standby
      router.

      l - Receipt of a Hello message of lower priority from the standby
      router.

5.6 Actions

   This section specifies the actions to be taken as part of the state
   machine.

      A  Start Active Timer
         If this action occurred as the result of the receipt of a an
         authenticated Hello message from the active router, the Active
         timer is set to the Holdtime field in the Hello message.
         Otherwise the Active timer is set to the current Holdtime value
         in use by this router.  The Active timer is then started.

      B  Start Standby Timer
         If this action occurred as the result of the receipt of an
         authenticated Hello message from the standby router, the
         Standby timer is set to the Holdtime field in the Hello
         message.  Otherwise the Standby timer is set to the current
         hold time value in use by this router.  The Standby timer is
         then started.

      C  Stop Active Timer
         The Active timer is stopped.

      D  Stop Standby Timer
         The Standby timer is stopped.

      E  Learn Parameters
         This action is taken when an authenticated message is received
         from the active router.  If the virtual IP address for this
         group was not manually configured, the virtual IP address MAY
         be learned from the message.  The router MAY learn Hellotime
         and Holdtime values from the message.

      F  Send Hello Message
         The router sends a Hello message with its current State,
         Hellotime and Holdtime.

      G  Send Coup Message
         The router sends a Coup message to inform the active router
         that there is a higher priority router available.

      H  Send Resign Message
         The router sends a Resign message to allow another router to
         become the active router.

      I  Send Gratuitous ARP Message
         The router broadcasts an ARP response packet advertising the
         group's virtual IP address and virtual MAC address.  The packet
         is sent using the virtual MAC address as the source MAC address
         in the link layer header, as well as within the ARP packet.
*/
	   
static void
hsrp_group_info_from_parent_read ()
	{
	/* Reads in parameters passed to this HSRP Group by parent process	*/
	FIN (hsrp_group_info_from_parent_read ());
	
	/* Obtain address of the argument memory block passed by HSRP		*/
	hsrp_group_event_info_get ();
	hsrp_group_info_ptr = event_info.group_info_ptr;
		
	/* Make sure the structure passed by RRP manager is not NIL 		*/
	/* If yes then destroy this process as it cannot do anything		*/
	/* without the HSRP group info										*/
	if (hsrp_group_info_ptr == OPC_NIL)
		op_pro_destroy (own_prohandle);
	else
		{
		/* Get the stathandle pointers									*/
		group_local_sth_ptr = hsrp_group_info_ptr->group_stathandles_ptr;
		group_global_sth_ptr = group_local_sth_ptr->group_stat_handles_ptr;
		}
		
	FOUT;
	}

static int
hsrp_open_udp_port ()
	{
	List								proc_record_handle_list;
	int									record_handle_list_size;
	OmsT_Pr_Handle						process_record_handle;
	int									status_ind;
	
	FIN (hsrp_open_udp_port (<args>));
	
	/* The following code is used to obtain the object id of the UDP	*/
	/* module used to transport HSRP packets over IP. Obtain the process*/
	/* record handle of neighboring udp process.						*/
	
	op_prg_list_init (&proc_record_handle_list);
	oms_pr_process_discover (module_objid, &proc_record_handle_list, 
									"protocol", 	OMSC_PR_STRING, 	"udp", 
									OPC_NIL);

	/* An error should be created if there are zero or more than one	*/
	/* UDP process connected to the rip module.							*/
	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	
	if (record_handle_list_size != 1)
		{
		/* Generate a simulation log message first and end simulation.	*/
		op_sim_end ("Error: Either zero or several udp processes connected to RRP.", "", "", "");
		}
	else
		{
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);
		
		/* Obtain the object id of the udp module.						*/
		oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &udp_objid);
		
		/* Determine the input and output stream indices.				*/
		oms_tan_neighbor_streams_find (module_objid, udp_objid, &input_strm, &output_strm);
		}
	
	/* Deallocate the list pointer.										*/
	while (op_prg_list_size (&proc_record_handle_list) > 0)
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);

	/* Make sure that the UDP command ICI has not already been created	*/
	/* It is possible that other groups running on this node			*/
	/* might have already created this ICI and have created UDP port	*/
	/* In that case we will use the same ICI and same port				*/
	if (*(hsrp_group_info_ptr->udp_command_ici_pptr) == OPC_NIL)
		{
		/* Create a receive port for this application.					*/ 
		if (op_prg_odb_ltrace_active ("udp"))
			op_prg_odb_print_major ("Issuing CREATE_PORT command...", OPC_NIL);
		
		/* Issue the CREATE_PORT command. 								*/
		command_ici_ptr = op_ici_create ("udp_command_v3");
		op_ici_attr_set_int32 (command_ici_ptr, "local_port", HSRPC_UDP_PORT);
		op_ici_install (command_ici_ptr);
		op_intrpt_force_remote (UDPC_COMMAND_CREATE_PORT, udp_objid);
		
		/* Set the ICI Ptr in a pointer that is shared by all other		*/
		/* groups on this node											*/
		*(hsrp_group_info_ptr->udp_command_ici_pptr) = command_ici_ptr;
		}
	else
		command_ici_ptr = *(hsrp_group_info_ptr->udp_command_ici_pptr);
	
	/* Get the status indication from the ici */
	op_ici_attr_get (command_ici_ptr, "status", &status_ind); 
	
	FRET (status_ind);
	}

static int
hsrp_group_packet_send (Packet *data_pkptr, IpT_Address src_addr, IpT_Address dest_addr, int intf_num, HsrpT_State hsrp_state)
	{
	int			ind;
	double		pk_size;	
	char		temp_dest_addr_str [256];
	char		temp_src_addr_str [256];
	char		msg1 [256];
	
	/** Send the HSRP Packet											*/
	FIN (hsrp_group_packet_send (<args>));

	/* Write out the statistics regarding the packet being sent.		*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	
	/* Write debug info													*/
	if (op_prg_odb_ltrace_active ("hsrp_hellos"))
		{
		sprintf (msg1, "HSRP Group (%s:%d): Sending an HSRP Hello Packet of:\nID <%d>\nSize <%f> Src Mac Addr <"OPC_INT64_FMT"> and state sending the packet is <%d>\n", 
							hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
							(int) op_pk_id (data_pkptr), pk_size, sv_virtual_addr_info_ptr->virtual_mac_address, (int) hsrp_state);
		
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Set the required ICIs											*/
	op_ici_attr_set_int32 (command_ici_ptr, "local_port", HSRPC_UDP_PORT);
	op_ici_attr_set_int32 (command_ici_ptr, "rem_port", HSRPC_UDP_PORT);
	op_ici_attr_set_int32 (command_ici_ptr, "rem_addr", dest_addr);
	op_ici_attr_set_int32 (command_ici_ptr, "src_addr", src_addr);
	op_ici_attr_set_int32 (command_ici_ptr, "strm_index", intf_num);
	
	/* Set the HSRP Specific Virtual Addresses only for hello			*/
	/* from active state												*/
	if (hsrp_state == HsrpC_State_Active)
		op_ici_attr_set_int64 (command_ici_ptr, "src_mac_addr", sv_virtual_addr_info_ptr->virtual_mac_address);
	else
		op_ici_attr_set_int64 (command_ici_ptr, "src_mac_addr", -1);

	if ((hsrp_state == HsrpC_State_Active) && 
		(op_prg_odb_ltrace_active ("hsrp_active_hello")))
		{
		/* Convert this ip address to string					*/
		ip_address_print (temp_dest_addr_str, dest_addr);
		ip_address_print (temp_src_addr_str, src_addr);
		
		sprintf (msg1, "HSRP Group (%s:%d): Sending an HSRP Active Hello Packet of:\n\tID <%d>\n\tSize <%f> \n\tSrc Mac Addr <"OPC_INT64_FMT">\n\tSrc Addr <%s>\n\tDest Addr<%s>\n", 
											hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
											(int) op_pk_id (data_pkptr), pk_size, 
											sv_virtual_addr_info_ptr->virtual_mac_address, temp_src_addr_str, 
												temp_dest_addr_str);
				
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Set the connection class to class 1.								*/
	op_ici_attr_set_int32 (command_ici_ptr, "connection_class", CONNECTION_CLASS_1);
	op_ici_install (command_ici_ptr);
	
	/* Write the traffic sent statistics								*/
	hsrp_traffic_sent_stats_write (data_pkptr);
	
	/* Send the packet													*/
	op_pk_send_forced (data_pkptr, output_strm);

	/* Get the status indication from the ici 							*/
	op_ici_attr_get (command_ici_ptr, "status", &ind); 

	/* Uninstall the ICI												*/
	op_ici_install (OPC_NIL);

	FRET (ind);
	}

static void 
hsrp_group_packet_send_schedule (Packet *data_pkptr, IpT_Address src_addr, IpT_Address dest_addr, int intf_num, HsrpT_State hsrp_state)
	{
	HsrpT_Group_Pkt_Info*		pkt_info_ptr;
	
	/** Schedule a packet send event for the current time. This is done	**/
	/** to avoid circular forced interrupts.							**/
	FIN (hsrp_group_packet_send_schedule ());

	pkt_info_ptr = (HsrpT_Group_Pkt_Info *) op_prg_mem_alloc (sizeof (HsrpT_Group_Pkt_Info));
	pkt_info_ptr->data_pkptr = data_pkptr;
	pkt_info_ptr->src_addr = ip_address_copy (src_addr);
	pkt_info_ptr->dest_addr = ip_address_copy (dest_addr);
	pkt_info_ptr->intf_num = intf_num;
	pkt_info_ptr->hsrp_state = hsrp_state;

	op_intrpt_schedule_call (op_sim_time (), OPC_INT_INVALID /* code not used */,
		hsrp_group_packet_send_proc, pkt_info_ptr);

	FOUT;
	}

void
hsrp_group_packet_send_proc (void* state_ptr, int PRG_ARG_UNUSED (code))
	{
	HsrpT_Group_Pkt_Info* 		pkt_info_ptr;
	
	/** Send a packet to lower layer. Used when the process	**/
	/** cannot immediately send_forced due to circular 		**/
	/** invocation issues.									**/	
	FIN (hsrp_group_packet_send_proc ());

	pkt_info_ptr = (HsrpT_Group_Pkt_Info *) state_ptr;
	
	hsrp_group_packet_send (pkt_info_ptr->data_pkptr, pkt_info_ptr->src_addr, pkt_info_ptr->dest_addr,
							pkt_info_ptr->intf_num, pkt_info_ptr->hsrp_state);

	op_prg_mem_free (pkt_info_ptr);

	FOUT;
	}

static void
hsrp_group_msg_send (HsrpT_State hsrp_state, HsrpT_Op_Code op_code)
	{
	Packet*							pkptr 						= OPC_NIL;
	HsrpT_Message_Fields*			hsrp_msg_fields_ptr			= OPC_NIL;
	IpT_Address						dest_addr;
	
	FIN (hsrp_group_msg_send (<args>));
	
	/* Create the active HSRP hello messgae 							*/
	pkptr =  op_pk_create_fmt ("hsrp");
	
	/* Create the message fields										*/	
	hsrp_msg_fields_ptr = (HsrpT_Message_Fields*) op_prg_mem_alloc (sizeof (HsrpT_Message_Fields));
	
	hsrp_msg_fields_ptr->op_code				= op_code;
	hsrp_msg_fields_ptr->state 					= hsrp_state;
	hsrp_msg_fields_ptr->hello_time 			= hsrp_group_info_ptr->hello_interval;
	hsrp_msg_fields_ptr->hold_time 				= hsrp_group_info_ptr->hold_time;
	hsrp_msg_fields_ptr->priority 				= hsrp_group_info_ptr->iface_priority;
	hsrp_msg_fields_ptr->group_id 				= hsrp_group_info_ptr->group_id;
	hsrp_msg_fields_ptr->iface_address			= inet_address_copy (interface_address);
	hsrp_msg_fields_ptr->virtual_address_info_ptr = hsrp_virtual_address_info_copy (sv_virtual_addr_info_ptr);
		
	/* Set the fields inside the packet									*/
	op_pk_nfd_set (pkptr, "fields", hsrp_msg_fields_ptr, hsrp_support_message_fields_copy,
							hsrp_support_message_fields_dealloc, sizeof (HsrpT_Message_Fields));
	
	/* Set the dest address to be multicast address						*/
	dest_addr = ip_address_copy (HsrpI_Mcast_Address);

	/* If the current interrupt is a packet arrival from the lower		*/
	/* layer, then we cannot send a packet in the same event since a 	*/
	/* forced interrupt cannot be used during a forced interrupt. In 	*/
	/* that case, schedule an event for the current time.				*/
	if (op_intrpt_type () == OPC_INTRPT_STRM)
		{
		hsrp_group_packet_send_schedule (pkptr, (inet_ipv4_address_get (sv_virtual_addr_info_ptr->virtual_ip_address)),
							dest_addr, hsrp_group_info_ptr->interface_num, hsrp_state);
		}
	else
		{
		/* Safe to send out packet right away.		*/	
		hsrp_group_packet_send (pkptr, (inet_ipv4_address_get (sv_virtual_addr_info_ptr->virtual_ip_address)), 
							dest_addr, hsrp_group_info_ptr->interface_num, hsrp_state);
		}
	
	/* If the msg just sent was a hello message then schedule next hello*/	
	if (op_code == HsrpC_Op_Code_Hello)
		{
		/* Cancel any pending event for sending Hello Messagee			*/
		if (op_ev_pending (hello_timer_expire_evhandle))
			op_ev_cancel (hello_timer_expire_evhandle);
		
		/* Schedule next hello message send event						*/
		hello_timer_expire_evhandle = op_intrpt_schedule_self (op_sim_time () + hsrp_group_info_ptr->hello_interval, 
																HsrpC_Intrpt_Hello_Expire);
		}
	
	FOUT;				
	}

static HsrpT_Intrpt_Code
hsrp_group_process_incoming_packet (HsrpT_State hsrp_state)
	{
	HsrpT_Message_Fields*	packet_fields_ptr	= OPC_NIL;
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	char					msg1 [256], msg2 [256];
	char					state_name [32];
	
	FIN (hsrp_group_process_incoming_packet (<args>));
	
	/* Get the packet pointer											*/
	hsrp_pkt_ptr = event_info.pkt_ptr;
	
	/* Write the traffic received statistics							*/
	hsrp_traffic_received_stats_write (hsrp_pkt_ptr);
	
	/* Get the fields of the arrived packet.							*/
	op_pk_nfd_access (hsrp_pkt_ptr, "fields", &packet_fields_ptr);

	/* Write Trace information											*/
	if (LTRACE_PACKETS)
		{
		hsrp_group_state_string_get(hsrp_state, state_name);
		sprintf (msg1, "HSRP Group (%s:%d): Received an HSRP packet in state <%s>\n", 
					hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
					state_name);
		sprintf (msg2, "Priority of Node Sending this Packet = <%d>, My Priority = <%d>\n", 
							packet_fields_ptr->priority, hsrp_group_info_ptr->iface_priority);
		
		op_prg_odb_print_major (msg1, msg2, OPC_NIL);
		}
	
	switch (hsrp_state)
		{
		case HsrpC_State_Learn:
			{
			/* Process the packet and get the interrupt code			*/	
			interrupt_code = hsrp_group_process_packet_in_learn_state (packet_fields_ptr);
			break;
			}
		case HsrpC_State_Listen:
			{
			/* Process the packet and get the interrupt code			*/	
			interrupt_code = hsrp_group_process_packet_in_listen_state (packet_fields_ptr);
			break;
			}
		case HsrpC_State_Speak:
			{
			/* Process the packet and get the interrupt code			*/	
			interrupt_code = hsrp_group_process_packet_in_speak_state (packet_fields_ptr);
			break;
			}
		case HsrpC_State_Standby:
			{
			/* Process the packet and get the interrupt code			*/	
			interrupt_code = hsrp_group_process_packet_in_standby_state (packet_fields_ptr);
			break;
			}
		case HsrpC_State_Active:
			{
			/* Process the packet and get the interrupt code			*/	
			interrupt_code = hsrp_group_process_packet_in_active_state (packet_fields_ptr);
			break;
			}
		default:
			break;
		}
	
	/* Destroy the packet received										*/
	op_pk_destroy (hsrp_pkt_ptr);
	
	FRET (interrupt_code);
	}

static void
hsrp_group_event_info_get ()
	{
	HsrpT_Event*		ev_ptr = OPC_NIL;

	FIN (hsrp_group_event_info_get (<args>));
	
	/* Get the event handle containing invocation details.				*/
	ev_ptr = (HsrpT_Event*) op_pro_argmem_access ();
	
	/* Store the information in State variable							*/
	event_info.ev_type 			= ev_ptr->ev_type;
	event_info.pkt_ptr 			= ev_ptr->pkt_ptr;
	event_info.group_info_ptr 	= ev_ptr->group_info_ptr;
	event_info.intf_index 		= ev_ptr->intf_index;
	event_info.iface_name 		= ev_ptr->iface_name;
	
	FOUT;
	}

static void
hsrp_group_write_code_info (HsrpT_Intrpt_Code interrupt_code)
	{
	FIN (hsrp_group_write_code_info (<args>));
	
	switch (interrupt_code)
		{
		case HsrpC_Intrpt_Listen:
			{
			printf ("Code = Listen\n");
			break;
			}
		case HsrpC_Intrpt_Learn:
			{
			printf ("Code = Learn\n");
			break;
			}
		case HsrpC_Intrpt_Speak:
			{
			printf ("Code = Speak\n");
			break;
			}
		case HsrpC_Intrpt_Standby:
			{
			printf ("Code = Standby\n");
			break;
			}
		case HsrpC_Intrpt_Active:
			{
			printf ("Code = Active\n");
			break;
			}
		case HsrpC_Intrpt_Initial:
			{
			printf ("Code = Initial\n");
			break;
			}
		case HsrpC_Intrpt_Hello_Expire:
			{
			printf ("Code = Hello Expire\n");
			break;
			}
		case HsrpC_Intrpt_Active_Expire:
			{
			printf ("Code = Active Expire\n");
			break;
			}
		case HsrpC_Intrpt_Standby_Expire:
			{
			printf ("Code = Standby Expire\n");
			break;
			}
		default:
			printf ("Code = Unknown\n");
		}
		
	FOUT;
	}

static void
hsrp_parameters_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr)
	{
	/* This function is called when thsi node receives packet	*/
	/* from an active router for the first time.				*/
	/* At this time the router should learn what virtual		*/
	/* addresses has been chosen by the active router			*/
	FIN (hsrp_virtual_addr_from_active_learn (<args>));

	/* Check if HSRP params are already known					*/
	if (hsrp_params_known == OPC_TRUE)
		FOUT;
	
	/* learn the virtual address info from active router		*/
	hsrp_virtual_addr_from_active_learn (packet_fields_ptr);
	
	/* learn more params such as timers etc.					*/
	hsrp_timers_from_active_learn (packet_fields_ptr);
		
	/* Set the flag that HSRP params are known from active		*/
	hsrp_params_known = OPC_TRUE;
		
	FOUT;
	}

static void
hsrp_virtual_addr_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr)
	{
	HsrpT_Virtual_Addr_Info*	virtual_address_info_ptr	= OPC_NIL;
	char						temp_addr_str1 [256]			= "None";
	char						msg1 [256], msg2 [256], msg3 [256];
	
	/* This function is called when thsi node receives packet	*/
	/* from an active router for the first time.				*/
	/* At this time the router should learn what virtual		*/
	/* addresses has been chosen by the active router			*/
	FIN (hsrp_virtual_addr_from_active_learn (<args>));

	/* Get the pointer to virtual address						*/
	virtual_address_info_ptr = packet_fields_ptr->virtual_address_info_ptr;
	
	/* Copy the virtual address info							*/
	hsrp_virtual_address_info_dealloc (sv_virtual_addr_info_ptr);
	sv_virtual_addr_info_ptr = hsrp_virtual_address_info_copy (virtual_address_info_ptr);
		
	/* Write debug info											*/
	if (op_prg_odb_ltrace_active ("hsrp_params_learn"))
		{
		inet_address_print (temp_addr_str1, virtual_address_info_ptr->virtual_ip_address);
		sprintf (msg1, "HSRP Group (%s:%d): <hsrp_virtual_addr_from_active_learn>", 
					hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id);
		sprintf (msg2, "Learnt Group VIP Address is <%s>", temp_addr_str1);
		sprintf (msg3, "Learnt Group VMAC Address is <"OPC_INT64_FMT">", virtual_address_info_ptr->virtual_mac_address);
		
		op_prg_odb_print_major (msg1, msg2, msg3, OPC_NIL);
		}
	
	FOUT;
	}

static void
hsrp_timers_from_active_learn (HsrpT_Message_Fields* packet_fields_ptr)
	{
	char						msg1 [256], msg2 [256], msg3 [256];
	
	/* This function is called when this node receives packet	*/
	/* from an active router for the first time.				*/
	/* At this time the router should learn what timers	have	*/
	/* been chosen by the active router							*/
	FIN (hsrp_timers_from_active_learn (<args>));
	
	/* Copy the timers info										*/
	hsrp_group_info_ptr->hello_interval = packet_fields_ptr->hello_time;
	hsrp_group_info_ptr->hold_time		= packet_fields_ptr->hold_time;
	
	/* Write debug info											*/
	if (op_prg_odb_ltrace_active ("hsrp_params_learn"))
		{
		sprintf (msg1, "HSRP Group (%s:%d): <hsrp_timers_from_active_learn>", 
					hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id);
		sprintf (msg2, "Learnt Hello Interval is <%f>", hsrp_group_info_ptr->hello_interval);
		sprintf (msg3, "Learnt Hold Time is <%f>", hsrp_group_info_ptr->hold_time);
		op_prg_odb_print_major (msg1, msg2, msg3, OPC_NIL);
		}
	
	FOUT;
	}

static HsrpT_Intrpt_Code
hsrp_group_process_packet_in_learn_state (HsrpT_Message_Fields*	packet_fields_ptr)
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	
	/* This function process the received packet in this state	*/
	/* and set the out going interrupt code that will decide	*/
	/* the next state for this group 							*/
	FIN (hsrp_group_process_packet_in_learn_state (<args>));
	
	/* Default interrupt code to go to Learn state				*/
	interrupt_code = HsrpC_Intrpt_Learn;
	
	/* Check for event "g" or "h", as explained above in state	*/
	/* transition diagram and in RFC 2281						*/
	/* Event "g" is when hello is received from a higher		*/
	/* priority router in Active state							*/
	/* Event "h" is when hello is received from a lower			*/
	/* priority router in Active state							*/
	if ((packet_fields_ptr->state == HsrpC_State_Active) &&
		(packet_fields_ptr->op_code == HsrpC_Op_Code_Hello))
		{
		/* Set the active router selection flag					*/
		active_router_selected = OPC_TRUE;

		/* Perform action "EAB" and go to state "3" (Listen)	*/

		/* E: Learn Unknown Parameters							*/
		hsrp_parameters_from_active_learn (packet_fields_ptr);
		
		/* A: Cancel and restart Active Timer					*/
		hsrp_active_timer_reset ();
		
		/* B: Cancel and restart standby Timer					*/
		hsrp_standby_timer_reset ();
		
		/* Set interrupt code to go to Listen state				*/
		interrupt_code = HsrpC_Intrpt_Listen;
		}
	
	FRET (interrupt_code);
	}

static HsrpT_Intrpt_Code
hsrp_group_process_packet_in_listen_state (HsrpT_Message_Fields*	packet_fields_ptr)
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	int 					ret_value = 0;
	
	/* This function process the received packet in this state	*/
	/* and set the out going interrupt code that will decide	*/
	/* the next state for this group 							*/
	FIN (hsrp_group_process_packet_in_listen_state (<args>));
	
	/* Default interrupt code to go to Listen state				*/
	interrupt_code = HsrpC_Intrpt_Listen;

	/* Check for event "g" or "h", as explained above in state	*/
	/* transition diagram and in RFC 2281						*/
	/* Event "g" is when hello is received from a higher		*/
	/* priority router in Active state							*/
	/* Event "h" is when hello is received from a lower			*/
	/* priority router in Active state							*/
	if ((packet_fields_ptr->state == HsrpC_State_Active) &&
		(packet_fields_ptr->op_code == HsrpC_Op_Code_Hello))
		{
		/* Set the active router selection flag					*/
		active_router_selected = OPC_TRUE;

		if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
			{
			/* Event "g": Perform action "EA" and stay in same state*/
			
			/* E: Learn Unknown Parameters						*/
			hsrp_parameters_from_active_learn (packet_fields_ptr);
			
			/* A: Cancel and restart Active Timer				*/
			hsrp_active_timer_reset ();
			
			/* Set interrupt code to go to Same state			*/
			interrupt_code = HsrpC_Intrpt_Listen;
			}
		else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
			{
			/* Process This message that has same priority as this node	*/
			hsrp_group_same_priority_message_process (packet_fields_ptr);
			
			/* Set interrupt code to go to Same state	*/
			interrupt_code = HsrpC_Intrpt_Listen;
			}
		else
			{
			/* Event "h"										*/
			/* Schedule preemption start if it is enabled	*/
			hsrp_group_schedule_preemption ();
					
			/* Set interrupt code to go to Same state		*/
			interrupt_code = HsrpC_Intrpt_Listen;
				
			}
		}
	
	/* Check for event "k" or "l", as explained above in state	*/
	/* transition diagram and in RFC 2281						*/
	/* Event "k" is when hello is received from a higher		*/
	/* priority router in Standby state							*/
	/* Event "l" is when hello is received from a lower			*/
	/* priority router in Standby state							*/
	else if ((packet_fields_ptr->state == HsrpC_State_Standby) &&
		(packet_fields_ptr->op_code == HsrpC_Op_Code_Hello))
		{
		/* In both event "k" and "l": Perform action "B"		*/
		
		/* B: Cancel and restart standby Timer					*/
		hsrp_standby_timer_reset ();
				
		/* If hello from higher priority then stay in same		*/
		/* state else go to Speak state							*/
		if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
			interrupt_code = HsrpC_Intrpt_Listen;
		else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
			{
			/* Router with higher address wins					*/
			ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
			
			if (ret_value > 0)
				{
				/* Do nothing as the rtr that is sending	*/
				/* message its IP address is more than		*/
				/* this node's IP Address					*/
				interrupt_code = HsrpC_Intrpt_Listen;
				}
			else
				interrupt_code = HsrpC_Intrpt_Speak;
			}
		else
			interrupt_code = HsrpC_Intrpt_Speak;
		}
	
	/* Check for event "i", as explained above in state		*/
	/* transition diagram and in RFC 2281					*/
	/* Event "i" is when resign is received from an active	*/
	/* router.												*/
	else if ((packet_fields_ptr->op_code == HsrpC_Op_Code_Resign) &&
			(packet_fields_ptr->state == HsrpC_State_Active))
		{
		/* Event "i"										*/	
		/* Perform action "AB" and go to speak state		*/
					
		/* A: Cancel and restart Active Timer				*/
		hsrp_active_timer_reset ();
		
		/* B: Cancel and restart standby Timer					*/
		hsrp_standby_timer_reset ();
		
		/* Set interrupt code to go to Same state			*/
		interrupt_code = HsrpC_Intrpt_Speak;
		}
	
	FRET (interrupt_code);
	}

static HsrpT_Intrpt_Code
hsrp_group_process_packet_in_speak_state (HsrpT_Message_Fields*	packet_fields_ptr)
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	int 					ret_value = 0;
	
	/* This function process the received packet in this state	*/
	/* and set the out going interrupt code that will decide	*/
	/* the next state for this group 							*/
	FIN (hsrp_group_process_packet_in_speak_state (<args>));
	
	/* Default interrupt code to go to Speak state				*/
	interrupt_code = HsrpC_Intrpt_Speak;
	
	/* Check if the packet received is a hello packet			*/
	if (packet_fields_ptr->op_code == HsrpC_Op_Code_Hello)
		{
		/* Check for event "f", as explained above in state		*/
		/* transition diagram and in RFC 2281					*/
		/* Event "f" is when hello is received from a higher	*/
		/* priority router in Speak state						*/
		if (packet_fields_ptr->state == HsrpC_State_Speak)
			{
			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Perform action "B" & go to state "3" (Listen)*/
				
				/* Cancel the event for Hello expire			*/
				op_ev_cancel (hello_timer_expire_evhandle);
				
				/* B: Cancel and restart standby Timer			*/
				hsrp_standby_timer_reset ();
				
				/* Set interrupt code to go to Listen state		*/
				interrupt_code = HsrpC_Intrpt_Listen;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Router with higher address wins					*/
				ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
				if (ret_value > 0)
					{
					/* Go to Listen State as rtr sending the	*/
					/* message has IP address more than			*/
					/* this node's IP Address					*/
					interrupt_code = HsrpC_Intrpt_Listen;
					}
				else
					interrupt_code = HsrpC_Intrpt_Speak;
				}
			}
		
		/* Check for event "g"/"h", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "g" is when hello is received from a higher	*/
		/* priority router in Active state						*/
		/* Event "h" is when hello is received from a lower		*/
		/* priority router in Active state						*/
		else if (packet_fields_ptr->state == HsrpC_State_Active)
			{
			/* Set the active router selection flag				*/
			active_router_selected = OPC_TRUE;

			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Event "g"									*/	
				/* Perform action "EA" and stay in same state	*/

				/* E: Learn Unknown Parameters					*/
				hsrp_parameters_from_active_learn (packet_fields_ptr);
				
				/* A: Cancel and restart Active Timer			*/
				hsrp_active_timer_reset ();
				
				/* Set interrupt code to go to Same state		*/
				interrupt_code = HsrpC_Intrpt_Speak;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Process This message that has same priority as this node	*/
				hsrp_group_same_priority_message_process (packet_fields_ptr);
				
				/* Set interrupt code to go to Same state	*/
				interrupt_code = HsrpC_Intrpt_Speak;
				}
			else
				{
				/* Event "h"									*/
				/* Schedule preemption start if it is enabled	*/
				hsrp_group_schedule_preemption ();
						
				/* Set interrupt code to go to Same state	*/
				interrupt_code = HsrpC_Intrpt_Speak;
				}
			}
		
		/* Check for event "k"/"l", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "k" is when hello is received from a higher	*/
		/* priority router in Standby state						*/
		/* Event "l" is when hello is received from a lower		*/
		/* priority router in Standby state						*/
		else if (packet_fields_ptr->state == HsrpC_State_Standby)
			{
			/* If hello from higher priority then stay in same	*/
			/* state else go to Speak state						*/
			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Event "k": Do "B" and go to Listen state		*/
				/* B: Cancel and restart standby Timer			*/
				hsrp_standby_timer_reset ();
				
				/* Go to Listen state							*/
				interrupt_code = HsrpC_Intrpt_Listen;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Router with higher address wins				*/
				ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
				if (ret_value > 0)
					{
					/* Go to Listen State as rtr sending the	*/
					/* message has IP address more than			*/
					/* this node's IP Address					*/
					interrupt_code = HsrpC_Intrpt_Listen;
					}
				else
					{
					/* Event "l": Do "D" and go to Standby state*/
					/* D: Cancel standby Timer					*/
					/* Cancel the event for standby expire		*/
					if (op_ev_pending (standby_timer_expire_evhandle))
						op_ev_cancel (standby_timer_expire_evhandle);
					
					/* Event "l": Do "D" and go to Standby state*/
					interrupt_code = HsrpC_Intrpt_Standby;
					}
				}
			else
				{
				/* Event "l": Do "D" and go to Standby state	*/
				/* D: Cancel standby Timer						*/
				/* Cancel the event for standby expire			*/
				if (op_ev_pending (standby_timer_expire_evhandle))
					op_ev_cancel (standby_timer_expire_evhandle);
				
				/* Event "l": Do "D" and go to Standby state	*/
				interrupt_code = HsrpC_Intrpt_Standby;
				}
			}	
		}

	/* Check for event "i", as explained above in state		*/
	/* transition diagram and in RFC 2281					*/
	/* Event "i" is when resign is received from an active	*/
	/* router.												*/
	else if ((packet_fields_ptr->op_code == HsrpC_Op_Code_Resign) &&
			(packet_fields_ptr->state == HsrpC_State_Active))
		{
		/* Event "i"										*/	
		/* Perform action "A" and stay in same state*/
					
		/* A: Cancel and restart Active Timer		*/
		hsrp_active_timer_reset ();
		
		/* Set interrupt code to go to Same state	*/
		interrupt_code = HsrpC_Intrpt_Speak;
		}
			
	FRET (interrupt_code);
	}

static HsrpT_Intrpt_Code
hsrp_group_process_packet_in_standby_state (HsrpT_Message_Fields*	packet_fields_ptr)
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	int 					ret_value = 0;
	
	/* This function process the received packet in this state	*/
	/* and set the out going interrupt code that will decide	*/
	/* the next state for this group 							*/
	FIN (hsrp_group_process_packet_in_standby_state (<args>));
	
	/* Default interrupt code to go to Standby state			*/
	interrupt_code = HsrpC_Intrpt_Standby;
	
	/* Check if the packet received is a hello packet			*/
	if (packet_fields_ptr->op_code == HsrpC_Op_Code_Hello)
		{
		/* Check for event "f", as explained above in state		*/
		/* transition diagram and in RFc 2281					*/
		/* Event "f" is when hello is received from a higher	*/
		/* priority router in Speak state						*/
		if (packet_fields_ptr->state == HsrpC_State_Speak)
			{
			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Perform action "B" and go to state "3" (Listen*/
				
				/* Cancel the event for Hello expire			*/
				op_ev_cancel (hello_timer_expire_evhandle);
				
				/* B: Cancel and restart standby Timer			*/
				hsrp_standby_timer_reset ();
				
				/* Set interrupt code to go to Listen state		*/
				interrupt_code = HsrpC_Intrpt_Listen;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Router with higher address wins				*/
				ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
				if (ret_value > 0)
					{
					/* Go to Listen State as rtr sending the	*/
					/* message has IP address more than			*/
					/* this node's IP Address					*/
					/* Perform action "B" and go to state "3" (Listen*/
				
					/* Cancel the event for Hello expire			*/
					op_ev_cancel (hello_timer_expire_evhandle);
					
					/* B: Cancel and restart standby Timer			*/
					hsrp_standby_timer_reset ();
					
					/* Set interrupt code to go to Listen state		*/
					interrupt_code = HsrpC_Intrpt_Listen;
					}
				}
			}
		
		/* Check for event "g"/"h", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "g" is when hello is received from a higher	*/
		/* priority router in Active state						*/
		/* Event "h" is when hello is received from a lower		*/
		/* priority router in Active state						*/
		else if (packet_fields_ptr->state == HsrpC_State_Active)
			{
			/* Set the active router selection flag				*/
			active_router_selected = OPC_TRUE;

			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Event "g"									*/	
				/* Perform action "EA" and stay in same state	*/

				/* E: Learn Unknown Parameters					*/
				hsrp_parameters_from_active_learn (packet_fields_ptr);
				
				/* A: Cancel and restart Active Timer			*/
				hsrp_active_timer_reset ();
				
				/* Set interrupt code to go to Same state		*/
				interrupt_code = HsrpC_Intrpt_Standby;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Process This message that has same priority as this node	*/
				hsrp_group_same_priority_message_process (packet_fields_ptr);
				
				/* Set interrupt code to go to Same state	*/
				interrupt_code = HsrpC_Intrpt_Standby;
				}
			else
				{
				/* Event "h"									*/
				/* Schedule preemption start if it is enabled	*/
				hsrp_group_schedule_preemption ();
						
				/* Set interrupt code to go to Same state	*/
				interrupt_code = HsrpC_Intrpt_Standby;
				}
			}
		
		/* Check for event "k"/"l", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "k" is when hello is received from a higher	*/
		/* priority router in Standby state						*/
		/* Event "l" is when hello is received from a lower		*/
		/* priority router in Standby state						*/
		else if (packet_fields_ptr->state == HsrpC_State_Standby)
			{
			/* If hello from higher priority then stay in same	*/
			/* state else go to Speak state						*/
			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Event "k": Do "B" and go to Listen state		*/
				/* B: Cancel and restart standby Timer			*/
				hsrp_standby_timer_reset ();
				
				/* Go to Listen state							*/
				interrupt_code = HsrpC_Intrpt_Listen;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Router with higher address wins				*/
				ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
				if (ret_value > 0)
					{
					/* Event "k": Do "B" and go to Listen state		*/
					/* B: Cancel and restart standby Timer			*/
					hsrp_standby_timer_reset ();
					
					/* Go to Listen state							*/
					interrupt_code = HsrpC_Intrpt_Listen;
					}
				else
					{
					/* Event "l": Do "D" and go to Standby state*/
					interrupt_code = HsrpC_Intrpt_Standby;
					}
				}
			else
				{
				/* Event "l": Do nothing & stay in Standby state*/
				interrupt_code = HsrpC_Intrpt_Standby;
				}
			}	
		}
	
	/* Check for event "i", as explained above in state		*/
	/* transition diagram and in RFC 2281					*/
	/* Event "i" is when resign is received from an active	*/
	/* router.												*/
	else if ((packet_fields_ptr->op_code == HsrpC_Op_Code_Resign) &&
			(packet_fields_ptr->state == HsrpC_State_Active))
		{
		/* Event "i"										*/	
		/* Perform action "CFI" and go to Active state		*/			
		
		/* C: Cancel the event for Active expire			*/
		if (op_ev_pending (active_timer_expire_evhandle))
			op_ev_cancel (active_timer_expire_evhandle);
				
		/* F: Send a Hello Message							*/
		/* Sending hello as if from an active state			*/
		/* will also perform action "I", as the msg			*/
		/* will use groups virtual mac and IP as			*/
		/* the source addresses								*/
		hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Hello);
		
		/* Activate the virtual address for lower layers	*/
		hsrp_virtual_address_activate ();
		
		/* Set interrupt code to go to Active state	*/
		interrupt_code = HsrpC_Intrpt_Active;
		}
		
	FRET (interrupt_code);
	}

static HsrpT_Intrpt_Code
hsrp_group_process_packet_in_active_state (HsrpT_Message_Fields*	packet_fields_ptr)
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	int						ret_value			= 0;
	
	/* This function process the received packet in this state	*/
	/* and set the out going interrupt code that will decide	*/
	/* the next state for this group 							*/
	FIN (hsrp_group_process_packet_in_active_state (<args>));
	
	/* Default interrupt code to go to Active state				*/
	interrupt_code = HsrpC_Intrpt_Active;
				
	/* Check for event "g", as explained above in state			*/
	/* transition diagram and in RFC 2281						*/
	/* Event "g" is when hello is received from a higher		*/
	/* priority router in Active state							*/
	if (packet_fields_ptr->op_code == HsrpC_Op_Code_Hello)
		{
		/* Check for event "g"/"h", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "g" is when hello is received from a higher	*/
		/* priority router in Active state						*/
		/* Event "h" is when hello is received from a lower		*/
		/* priority router in Active state						*/
		if (packet_fields_ptr->state == HsrpC_State_Active)
			{
			if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
				{
				/* Event "g"									*/	
				/* Perform action "AB" and go to Speak state	*/
				
				/* A: Cancel and restart Active Timer			*/
				hsrp_active_timer_reset ();
				
				/* B: Cancel and restart standby Timer			*/
				hsrp_standby_timer_reset ();
				
				/* Set interrupt code to go to Speak state		*/
				interrupt_code = HsrpC_Intrpt_Speak;
				}
			else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
				{
				/* Router with higher address wins				*/
				ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
				if (ret_value > 0)
					{
					/* Event "g"								*/	
					/* Perform action "AB" and go to Speak state*/
					
					/* A: Cancel and restart Active Timer		*/
					hsrp_active_timer_reset ();
					
					/* B: Cancel and restart standby Timer		*/
					hsrp_standby_timer_reset ();
					
					/* Set interrupt code to go to Speak state	*/
					interrupt_code = HsrpC_Intrpt_Speak;
					}
				else
					{
					/* Set intrpt code to go to stay in same state	*/
					interrupt_code = HsrpC_Intrpt_Active;
					}
				}
			else
				{
				/* Event "h"									*/
				/* Perform action "G" and stay in same state	*/
				
				/* G: Send a Coup message						*/
				hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Coup);
					
				/* Set intrpt code to go to stay in same state	*/
				interrupt_code = HsrpC_Intrpt_Active;
				}
			}
		
		/* Check for event "k"/"l", as explained above in state	*/
		/* transition diagram and in RFC 2281					*/
		/* Event "k" is when hello is received from a higher	*/
		/* priority router in Standby state						*/
		/* Event "l" is when hello is received from a lower		*/
		/* priority router in Standby state						*/
		else if (packet_fields_ptr->state == HsrpC_State_Standby)
			{
			/* In both events "k" and "l": Do "B" and stay in 	*/
			/* Active state										*/
			
			/* B: Cancel and restart standby Timer				*/
			hsrp_standby_timer_reset ();
			
			/* Stay in Active state								*/
			interrupt_code = HsrpC_Intrpt_Active;
			}	
		}
	
	/* Check for event "j", as explained above in state		*/
	/* transition diagram and in RFC 2281					*/
	/* Event "j" is when coup is received from a higher		*/
	/* priority router.										*/

	else if (packet_fields_ptr->op_code == HsrpC_Op_Code_Coup)
		{
		if ((packet_fields_ptr->priority) > (hsrp_group_info_ptr->iface_priority))
			{
			/* Event "j"									*/	
			/* Perform action "ABH" and go to Speak state	*/
			/* A: Cancel and restart Active Timer			*/
			hsrp_active_timer_reset ();
			
			/* B: Cancel and restart standby Timer			*/
			hsrp_standby_timer_reset ();
			
			/* H: Send a resign message						*/
			hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Resign);
			
			/* De-activate its virtual addr from lower layer*/
			hsrp_virtual_address_deactivate ();
			
			/* Set interrupt code to go to Speak state		*/
			interrupt_code = HsrpC_Intrpt_Speak;
			}
		else if ((packet_fields_ptr->priority) == (hsrp_group_info_ptr->iface_priority))
			{
			/* Router with higher address wins				*/
			ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);

			if (ret_value < 0)
				{
				/* Do nothing as the rtr that is sending	*/
				/* coup message its IP address is less than	*/
				/* this node's IP Address					*/
				
				/* Stay in Active state						*/
				interrupt_code = HsrpC_Intrpt_Active;
				}
			else
				{
				/* Event "j"								*/	
				/* Router rtr that is sending				*/
				/* coup message its IP address is less than	*/
				/* this node's IP Address					*/
				
				/* Perform action "ABH" and go to Speak state*/
				/* A: Cancel and restart Active Timer		*/
				hsrp_active_timer_reset ();
				
				/* B: Cancel and restart standby Timer		*/
				hsrp_standby_timer_reset ();
				
				/* H: Send a resign message					*/
				hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Resign);
				
				/* De-activate its virtual addr from lower	*/
				/* layer									*/
				hsrp_virtual_address_deactivate ();
				
				/* Set interrupt code to go to Speak state	*/
				interrupt_code = HsrpC_Intrpt_Speak;
				}
			}
				
		}
	
	/* Check ifthis is a resign message						*/
	/* Event "i", send a hello message						*/
	/* This cann happen if in case this node fails then		*/
	/* some other node will become active. Now when this	*/
	/* node recover again it will recover in this state		*/
	/* and will send a coup message. After that other node	*/
	/* receive coup it will send resign message.			*/
	else if ((packet_fields_ptr->op_code == HsrpC_Op_Code_Resign) &&
			(packet_fields_ptr->state == HsrpC_State_Active))
		hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Hello);
		
	FRET (interrupt_code);
	}

static HsrpT_Intrpt_Code
hsrp_group_process_link_fail_rec ()
	{
	HsrpT_Tracking_Info*	iface_tracking_info_ptr = OPC_NIL;
	HsrpT_Intrpt_Code		interrupt_code			= HsrpC_Intrpt_Invalid;
	int						tracked_iface_index		= 0;
	char					msg1 [256];
	
	/* This function process the failure recovery of a link		*/
	/* First a check is made if the interface that is running	*/
	/* this HSRP group itself has failed/recovered.	If yes then	*/
	/* Group should be stopped or started accordinly			*/
	
	/* Then, if the link that failed/recovered is being tracked */
	/* by this group then the group's priority is decremented	*/
	/* or incremented accordingly.								*/
	FIN (hsrp_group_process_link_fail_rec (<args>));
	
	/* First a check is made if the interface that is running	*/
	/* this HSRP group itself has failed/recovered.	If yes then	*/
	/* Group should be stopped or started accordinly			*/
	if (strcmp (hsrp_group_info_ptr->interface_name, event_info.iface_name) == 0)
		{
		/* The iface running HSRP itself has failed/recovered	*/
		/* If the link failed then stop the group				*/
		if (event_info.ev_type == HsrpC_Event_Link_Fail)
			{
			interrupt_code = hsrp_group_stop ();
			
			/* Write debug info											*/
			if ((op_prg_odb_ltrace_active ("hsrp_fail_rec")) || LTRACE_ACTIVE)
				{
				sprintf (msg1, "HSRP Group (%s:%d): Received an interrupt that HSRP host link <%s> failed\n",
					hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id, event_info.iface_name);
				
				op_prg_odb_print_major (msg1, OPC_NIL);
				}
			}
			
		/* Else if the link recovered then restart the group	*/
		else if (event_info.ev_type == HsrpC_Event_Link_Rec)
			{
			interrupt_code = hsrp_group_restart ();
			
			/* Write debug info											*/
			if ((op_prg_odb_ltrace_active ("hsrp_fail_rec")) || LTRACE_ACTIVE)
				{
				sprintf (msg1, "HSRP Group (%s:%d): Received an interrupt that HSRP host link <%s> Recovered\n",
					hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id, event_info.iface_name);
				
				op_prg_odb_print_major (msg1, OPC_NIL);
				}
			}
				
		/* Return out of this function							*/
		FRET (interrupt_code);
		}
	
	/* Then, if the link that failed/recovered is being tracked */
	/* by this group then the group's priority is decremented	*/
	/* or incremented accordingly.								*/
	
	/* Loop through the ifaces that are being tracked and 		*/
	/* find the priority decrement number						*/
	for (tracked_iface_index = 0; tracked_iface_index < hsrp_group_info_ptr->num_ifaces_tracked; tracked_iface_index++)
		{
		/* get the next iface tracking info						*/
		iface_tracking_info_ptr = OPC_NIL;
		iface_tracking_info_ptr = hsrp_group_info_ptr->iface_tracking_array_ptr [tracked_iface_index];
		
		/* Check if this is the iface that the group is			*/
		/* tracking if yes then get priority decrement number	*/
		if ((iface_tracking_info_ptr != OPC_NIL) && 
			(strcmp (iface_tracking_info_ptr->iface_name, event_info.iface_name) == 0))
			{
			
			/* Get priority decrement number					*/
			/* and decrement the iface priority for this group	*/
			if (event_info.ev_type == HsrpC_Event_Link_Fail)
				{
				/* Decrement the priority						*/
				hsrp_group_info_ptr->iface_priority -= iface_tracking_info_ptr->iface_dec_priority;
				
				/* Write debug info								*/
				if ((op_prg_odb_ltrace_active ("hsrp_fail_rec")) || LTRACE_ACTIVE)
					{
					sprintf (msg1, "HSRP Group (%s:%d): Decremented Group priority during failure of iface <%s> from <%d> to <%d>\n",
						hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
						iface_tracking_info_ptr->iface_name, (hsrp_group_info_ptr->iface_priority + iface_tracking_info_ptr->iface_dec_priority),
						hsrp_group_info_ptr->iface_priority);
					
					op_prg_odb_print_major (msg1, OPC_NIL);
					}
				}
			
			/* Else, get priority decrement number				*/
			/* and increment the iface priority for this group	*/
			else if (event_info.ev_type == HsrpC_Event_Link_Rec)
				{
				/* Increment the priority						*/
				hsrp_group_info_ptr->iface_priority += iface_tracking_info_ptr->iface_dec_priority;
				
				/* Write debug info								*/
				if ((op_prg_odb_ltrace_active ("hsrp_fail_rec")) || LTRACE_ACTIVE)
					{
					sprintf (msg1, "HSRP Group (%s:%d): Incremented Group priority during recovery of iface <%s> from <%d> to <%d>\n",
						hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
						iface_tracking_info_ptr->iface_name, (hsrp_group_info_ptr->iface_priority - iface_tracking_info_ptr->iface_dec_priority),
						hsrp_group_info_ptr->iface_priority);
					
					op_prg_odb_print_major (msg1, OPC_NIL);
					}
				}
			}
		}
		
	FRET (interrupt_code);
	}
	
static HsrpT_Intrpt_Code
hsrp_group_stop ()
	{
	/* This function is called when node that house this group	*/
	/* fails. Stop all the timers and go to	initial state. 	    */
	FIN (hsrp_group_stop ());

	/* Perform action C and D and go to state "Initial"			*/
	
	/* Stop all the timers										*/
	hsrp_group_stop_timers ();
	
	/* Deactivate the virtual address in lower layers			*/
	hsrp_virtual_address_deactivate ();
	
	FRET (HsrpC_Intrpt_Initial);
	}

static void
hsrp_group_stop_timers ()
	{
	/* This function stops all the pending timers				*/
	FIN (hsrp_group_stop_timers (<args>));
	
	/* Cancel the event for Active expire						*/
	if (op_ev_pending (active_timer_expire_evhandle))
		op_ev_cancel (active_timer_expire_evhandle);
		
	/* Cancel the event for standby expire						*/
	if (op_ev_pending (standby_timer_expire_evhandle))
		op_ev_cancel (standby_timer_expire_evhandle);
		
	/* Cancel the event for hello expire						*/
	if (op_ev_pending (hello_timer_expire_evhandle))
		op_ev_cancel (hello_timer_expire_evhandle);
	
	FOUT;
	}
static HsrpT_Intrpt_Code
hsrp_group_restart ()
	{
	/* This function is called when the group that was		*/
	/* stopped earlier need to be restarted					*/
	FIN (hsrp_group_restart (<args>));

	/* A: Cancel and restart Active Timer					*/
	hsrp_active_timer_reset ();
	
	/* B: Cancel and restart standby Timer					*/
	hsrp_standby_timer_reset ();
		
	FRET (HsrpC_Intrpt_Listen);
	}

static void
hsrp_virtual_address_activate ()
	{
	HsrpT_Virtual_Addr_Info* 	virtual_addr_info_ptr 	= OPC_NIL;
	char						temp_addr_str1 [256]			= "None";
	char						msg1 [256];
	
	/* Ativates the virtual address of this group so that		*/
	/* lower layer does accept any packet for this address		*/
	FIN (hsrp_virtual_address_activate (<args>));
	
	/* Get the virtual addresse info from the Array of			*/
	/* virtual addresses										*/
	virtual_addr_info_ptr = hsrp_group_info_ptr->virtual_addrs_array_ptr [hsrp_group_info_ptr->virtual_addrs_array_index];
	
	/* If virtual address info does not exist then create it	*/	
	if (virtual_addr_info_ptr == OPC_NIL)
		{
		/* Copy the virtual address info*/	
		virtual_addr_info_ptr = hsrp_virtual_address_info_copy (sv_virtual_addr_info_ptr);
		
		/* Insert into the global array							*/
		hsrp_group_info_ptr->virtual_addrs_array_ptr [hsrp_group_info_ptr->virtual_addrs_array_index] = virtual_addr_info_ptr;
		}
	
	/* Activate the virtual address								*/
	virtual_addr_info_ptr->addr_active = OPC_TRUE;
		
	/* Write debug info											*/
	if (LTRACE_ACTIVE || op_prg_odb_ltrace_active ("hsrp_addr"))
		{
		inet_address_print (temp_addr_str1, virtual_addr_info_ptr->virtual_ip_address);
		
		sprintf (msg1, "HSRP Group (%s:%d): Activated Virtual IP Address <%s> : Virtual Mac Address <"OPC_INT64_FMT">\n",
						hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
						temp_addr_str1, virtual_addr_info_ptr->virtual_mac_address);
		
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	FOUT;
	}

static void
hsrp_virtual_address_deactivate ()
	{
	HsrpT_Virtual_Addr_Info* 	virtual_addr_info_ptr 	= OPC_NIL;
	
	/* Dectivates the virtual address of this group so that		*/
	/* lower layer does not accept any packet for this address	*/
	FIN (hsrp_virtual_address_deactivate (<args>));
	
	/* Get the virtual addresse info from the Array of			*/
	/* virtual addresses										*/
	virtual_addr_info_ptr = hsrp_group_info_ptr->virtual_addrs_array_ptr [hsrp_group_info_ptr->virtual_addrs_array_index];
	
	/* If virtual addr info does not exist then exit from here	*/
	if (virtual_addr_info_ptr == OPC_NIL)
		FOUT;

	/* Deactivate the virtual address							*/
	virtual_addr_info_ptr->addr_active = OPC_FALSE;
		
	/* Write debug info											*/
	if (LTRACE_ACTIVE || op_prg_odb_ltrace_active ("hsrp_addr"))
		{
		char	temp_addr_str1 [256], msg1 [512];
		
		inet_address_print (temp_addr_str1, virtual_addr_info_ptr->virtual_ip_address);
		
		sprintf (msg1, "HSRP Group (%s:%d): DeActivated Virtual IP Address <%s> : Virtual Mac Address <"OPC_INT64_FMT">\n",
						hsrp_group_info_ptr->interface_name, (int) hsrp_group_info_ptr->group_id,
						temp_addr_str1, virtual_addr_info_ptr->virtual_mac_address);
		
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	FOUT;
	}

static void
hsrp_standby_timer_reset ()
	{
	HsrpT_Intrpt_Code	interrupt_code = HsrpC_Intrpt_Invalid;
	
	/* This function reset any standby timer. i.e. cancel		*/
	/* any pending standby timer and restart the new timer		*/
	FIN (hsrp_standby_timer_reset (<args>));
	
	/* Cancel the event for standby expire						*/
	if (op_ev_pending (standby_timer_expire_evhandle))
		op_ev_cancel (standby_timer_expire_evhandle);
	
	/* Start the Standby Timer									*/
	interrupt_code = HsrpC_Intrpt_Standby_Expire;
	standby_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->hold_time), 
		interrupt_code);
	
	FOUT;
	}

static void
hsrp_active_timer_reset ()
	{
	HsrpT_Intrpt_Code	interrupt_code = HsrpC_Intrpt_Invalid;
	
	/* This function reset any active timer. i.e. cancel		*/
	/* any pending active timer and restart the new timer		*/
	FIN (hsrp_active_timer_reset (<args>));
	
	/* Cancel the event for active expire						*/
	if (op_ev_pending (active_timer_expire_evhandle))
		op_ev_cancel (active_timer_expire_evhandle);
	
	/* Start the active Timer									*/
	interrupt_code = HsrpC_Intrpt_Active_Expire;
	active_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->hold_time), 
		interrupt_code);
	
	FOUT;
	}

static HsrpT_Intrpt_Code
hsrp_preemption_start (HsrpT_State hsrp_state)
	{
	/* Perform action "BGFI" and go to Active state	*/
	FIN (hsrp_preemption_start (hsrp_state));
			
	/* If the state is already active then there	*/
	/* is no need to preempt again					*/
	if (hsrp_state == HsrpC_State_Active)
		FRET (HsrpC_Intrpt_Active);
		
	/* B: Cancel and restart standby Timer			*/
	hsrp_standby_timer_reset ();
	
	/* G: Send a Coup message						*/
	hsrp_group_msg_send (hsrp_state, HsrpC_Op_Code_Coup);
	
	/* F: Send a Hello Message						*/
	/* Sending this hello as if from an active state*/
	/* will also perform action "I", as the message	*/
	/* will use groups virtual mac and IP as		*/
	/* the source addresses							*/
	hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Hello);
	
	/* Activate the virtual address for lower layers*/
	hsrp_virtual_address_activate ();

	/* Return intrpt code as Active so that this	*/
	/* rtr goes to Active state						*/
	FRET (HsrpC_Intrpt_Active);
	}

static void
hsrp_group_same_priority_message_process (HsrpT_Message_Fields* packet_fields_ptr)
	{
	int 					ret_value = 0;
	
	/* This function process the packet with same	*/
	/* priority as the node that received it		*/	
	FIN (hsrp_group_same_priority_message_process (<args>));
	
	/* Router with higher address wins				*/
	ret_value = inet_address_ptr_compare (&(packet_fields_ptr->iface_address), &interface_address);
				
	if (ret_value > 0)
		{
		/* Do nothing as the rtr that is sending	*/
		/* message its IP address is more than		*/
		/* this node's IP Address					*/
		
		/* Perform action "EA" and stay in same state	*/

		/* E: Learn Unknown Parameters					*/
		hsrp_parameters_from_active_learn (packet_fields_ptr);
				
		/* A: Cancel and restart Active Timer			*/
		hsrp_active_timer_reset ();
		}
	else
		{
		/* Schedule preemption start if it is enabled	*/
		hsrp_group_schedule_preemption ();
		}
	FOUT;
	}

static void
hsrp_group_schedule_preemption ()
	{
	HsrpT_Intrpt_Code		interrupt_code 		= HsrpC_Intrpt_Invalid;
	
	/* This function schedules preemption interrupt	*/
	/* if it is enabled								*/
	FIN (hsrp_group_schedule_preemption ());
	
	/* Check if preemption is not enabled			*/
	if (hsrp_group_info_ptr->preempt_delay == -1)
		{
		/* Preemption is not enabled as delay is	*/
		/* set to -1								*/
		
		/* Perform action "A" and stay in same state*/
		
		/* A: Cancel and restart Active Timer		*/
		hsrp_active_timer_reset ();
		}
	else
		{
		/* Preemption is enabled as delay is set	*/
		/* to some value other than -1				*/
		
		/* A: Cancel and restart Active Timer		*/
		/* This is being done because this node has	*/
		/* received a valid hello from active		*/
		/* router and this node is configured to	*/
		/* preempt at a later time. Until that time	*/
		/* this node need to maintain valid active	*/
		/* timer									*/
		hsrp_active_timer_reset ();
		
		/* Schedule an interrupt to start preemption*/
		/* after the preempt delay is complete. Set	*/
		/* interrupt code to start preemption		*/
		interrupt_code = HsrpC_Intrpt_Start_Preempt;
		op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->preempt_delay), interrupt_code);
		}
	
	FOUT;
	}
	
static void
hsrp_traffic_sent_stats_write (Packet* data_pkptr)
	{
	double pk_size = 0.0;
	
	/* Write the traffic sent statistics				*/
	FIN (hsrp_traffic_sent_stats_write (<args>));
	
	/* Get the size of the packet						*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	
	/* Write out Traffic-send local statistics for		*/
	/* outgoing	traffic									*/
	if (op_stat_valid (group_local_sth_ptr->traffic_sent_bps_sth) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->traffic_sent_bps_sth, pk_size);
		op_stat_write (group_local_sth_ptr->traffic_sent_bps_sth, 0);
		}
	
	if (op_stat_valid (group_local_sth_ptr->traffic_sent_pps_sth) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->traffic_sent_pps_sth, 1);
		op_stat_write (group_local_sth_ptr->traffic_sent_pps_sth, 0);
		}
	
	/* Write out Traffic-send global statistics for		*/
	/* outgoing	traffic									*/
	if (op_stat_valid (group_global_sth_ptr->total_traffic_sent_bps_sth) == OPC_TRUE)
		{
		op_stat_write (group_global_sth_ptr->total_traffic_sent_bps_sth, pk_size);
		op_stat_write (group_global_sth_ptr->total_traffic_sent_bps_sth, 0);
		}
	
	if (op_stat_valid (group_global_sth_ptr->total_traffic_sent_pps_sth) == OPC_TRUE)
		{
		op_stat_write (group_global_sth_ptr->total_traffic_sent_pps_sth, 1);
		op_stat_write (group_global_sth_ptr->total_traffic_sent_pps_sth, 0);
		}
	
	FOUT;
	}
	
static void
hsrp_traffic_received_stats_write (Packet* data_pkptr)
	{
	double pk_size = 0.0;
	
	/* Write the traffic received statistics				*/
	FIN (hsrp_traffic_received_stats_write (<args>));
	
	/* Get the size of the packet						*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	
	/* Write out Traffic-send local statistics for		*/
	/* outgoing	traffic									*/
	if (op_stat_valid (group_local_sth_ptr->traffic_received_bps_sth) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->traffic_received_bps_sth, pk_size);
		op_stat_write (group_local_sth_ptr->traffic_received_bps_sth, 0);
		}
	
	if (op_stat_valid (group_local_sth_ptr->traffic_received_pps_sth) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->traffic_received_pps_sth, 1);
		op_stat_write (group_local_sth_ptr->traffic_received_pps_sth, 0);
		}
	
	/* Write out Traffic-send global statistics for		*/
	/* outgoing	traffic									*/
	if (op_stat_valid (group_global_sth_ptr->total_traffic_received_bps_sth) == OPC_TRUE)
		{
		op_stat_write (group_global_sth_ptr->total_traffic_received_bps_sth, pk_size);
		op_stat_write (group_global_sth_ptr->total_traffic_received_bps_sth, 0);
		}
	
	if (op_stat_valid (group_global_sth_ptr->total_traffic_received_pps_sth) == OPC_TRUE)
		{
		op_stat_write (group_global_sth_ptr->total_traffic_received_pps_sth, 1);
		op_stat_write (group_global_sth_ptr->total_traffic_received_pps_sth, 0);
		}
	
	FOUT;
	}

static void
hsrp_router_status_active_write ()
	{
	/* Write the router status to be active				*/
	FIN (hsrp_router_status_active_write (<args>));
	
	/* Write out router status as active i.e. 1			*/
	if (op_stat_valid (group_local_sth_ptr->router_status_sth [0]) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->router_status_sth [0], 1);
		}
	
	/* Write out router status as not standby i.e. 0	*/
	if (op_stat_valid (group_local_sth_ptr->router_status_sth [1]) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->router_status_sth [1], 0);
		}
	
	FOUT;
	}

static void
hsrp_router_status_standby_write ()
	{
	/* Write the router status to be standby				*/
	FIN (hsrp_router_status_standby_write (<args>));
	
	/* Write out router status as standby i.e. 1			*/
	if (op_stat_valid (group_local_sth_ptr->router_status_sth [1]) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->router_status_sth [1], 1);
		}
	
	/* Write out router status as not active i.e. 0			*/
	if (op_stat_valid (group_local_sth_ptr->router_status_sth [0]) == OPC_TRUE)
		{
		op_stat_write (group_local_sth_ptr->router_status_sth [0], 0);
		}
	
	FOUT;
	}

static void
hsrp_group_state_string_get (HsrpT_State hsrp_state, char* state_str)
	{
	FIN (hsrp_group_state_string_get (<args>));
	
	switch (hsrp_state)
		{
		case HsrpC_State_Listen:
			{
			strcpy (state_str, "Listen");
			break;
			}
		case HsrpC_State_Learn:
			{
			strcpy (state_str, "Learn");
			break;
			}
		case HsrpC_State_Speak:
			{
			strcpy (state_str, "Speak");
			break;
			}
		case HsrpC_State_Standby:
			{
			strcpy (state_str, "Standby");
			break;
			}
		case HsrpC_State_Active:
			{
			strcpy (state_str, "Active");
			break;
			}
		case HsrpC_State_Initial:
			{
			strcpy (state_str, "Initial");
			break;
			}
		default:
			strcpy (state_str, "Unknown");
		}
		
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
	void hsrp_group (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_hsrp_group_init (int * init_block_ptr);
	void _op_hsrp_group_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_hsrp_group_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_hsrp_group_alloc (VosT_Obtype, int);
	void _op_hsrp_group_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
hsrp_group (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (hsrp_group ());

		{
		/* Temporary Variables */
		int              		   	status;
		IpT_Address 				virtual_ip_addr;
		int							fast_addr;
		List						ip_proc_rec_handle_list;
		OmsT_Pr_Handle				ip_process_record_handle;
		int							invoke_mode;
		char						tv_msg1 [256], tv_msg2 [256], tv_msg3 [256], tv_msg4 [256];
		int							integer_group_virtual_mac_address = OMSC_AA_NO_ATTR;
		/* End of Temporary Variables */


		FSM_ENTER ("hsrp_group")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Initial) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "Initial", state0_enter_exec, "hsrp_group [Initial enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Initial enter execs]", state0_enter_exec)
				{
				/* Write Trace information												*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Initial Enter Execs", OPC_NIL);
					
				if (intrpt_code == HsrpC_Intrpt_Hsrp)	
					{
					/* This is first invocation of this processes by parent HSRP		*/
					/* Wait for configured jitter, start active and standby timers and	*/
					/* then go to learn or listen state									*/
					
					/* If Virtual IP Address is configured, go to state Listen.			*/
					/* If Virtual IP Address is not configured then go to state Learn	*/
				
					
					/* While scheduling the first Active and Standby timer consider		*/
					/* the initial interface delay timer. The hello timers for active	*/
					/* and standby should be applicable only after the interface has	*/
					/* come up. Thus add this interface load time to initial active		*/
					/* and standby expiry timers										*/
					/* If this iface delay is not initialized yet then it means that	*/
					/* this delay is not configured by user, thus set it to 0			*/
					if (hsrp_group_info_ptr->iface_delay < 0)
						hsrp_group_info_ptr->iface_delay = 0;
					
					/* Start the Active Timer											*/
					intrpt_code = HsrpC_Intrpt_Active_Expire;
					active_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->iface_delay + hsrp_group_info_ptr->hold_time), 
																				intrpt_code);
					
					/* Start the Standby Timer											*/
					intrpt_code = HsrpC_Intrpt_Standby_Expire;
					standby_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->iface_delay + hsrp_group_info_ptr->hold_time), 
																				intrpt_code);
					
					/* Check if Virtual IP address is known. If, yes then go to listen	*/
					/* state, else go to learn state									*/
					if (!inet_address_equal (INETC_ADDRESS_INVALID, sv_virtual_addr_info_ptr->virtual_ip_address))
						{
						/* Virtual IP Address is Known 									*/
					
						/* Get handle to IP Networks Nato table							*/
						temp_ip_table_handle = nato_table_handle_get ("ip_table");	
				
						/* Check to see if this network address has already been		*/
						/* registered. If it has been, then do not register it again.   */
						if ((temp_ip_table_handle != OPC_NIL) &&
							(nato_table_one_component_inet_address_entry_exists (temp_ip_table_handle, &(sv_virtual_addr_info_ptr->virtual_ip_address)) == OPC_FALSE))
							{
							/* The IP network address has not yet been registered.      */
							status = nato_table_inet_address_register(temp_ip_table_handle, 
																		&(sv_virtual_addr_info_ptr->virtual_ip_address),
																		0 /* minor address, not used */, node_objid, module_objid);
							
							/* Write Trace information									*/
							if (LTRACE_ACTIVE)
								{
								/* Convert the specified string into an IP address		*/
								virtual_ip_addr = inet_ipv4_address_get (sv_virtual_addr_info_ptr->virtual_ip_address);
				
								/* Convert this ip address to string					*/
								ip_address_print (temp_addr_str, virtual_ip_addr);
								
								sprintf (tv_msg1, "Registered Virtual IP <%s>", 
														temp_addr_str);
								
								op_prg_odb_print_major ("HSRP Group: Initial Enter Execs", tv_msg1, OPC_NIL);
								
								/* print the nato table									*/
								nato_table_print (temp_ip_table_handle);
								}
							
							/* If the registration was not successful, return an error. */
							if (status == NATOC_TABLE_FORM_INVALID)
								{
								op_sim_end ("Error at HSRP while registering Virtual IP and MAC addresses",
											"Global ip table is in usage mode and no further",
											"registrations can be performed", OPC_NIL);
								}
						
							}
				
						/* Go to Listen State											*/
						intrpt_code = HsrpC_Intrpt_Listen;
						}
					else
						{
						/* Virtual IP Address is not Known, go to learn state 			*/
						intrpt_code = HsrpC_Intrpt_Learn;
						}
				
					/* Schedule a self-interrupt so we can move into the exit			*/
					/* executives of this state.										*/
					if (hsrp_group_info_ptr->iface_delay > 0)
						op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->iface_delay), intrpt_code);
					else
						op_intrpt_schedule_self (op_sim_time (), intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"hsrp_group")


			/** state (Initial) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Initial", "hsrp_group [Initial exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Initial exit execs]", state0_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* If his is the first time we are coming here then get MAC address,	*/
				/* resolve the interface number and register with multicast address		*/
				if (active_router_selected == OPC_FALSE)
					{
					if (hsrp_group_info_ptr->interface_num == IPC_INTF_INDEX_INVALID)
						{
						/* Get the IP Interface table index for this interface name		*/
						int 				intf_num 		= IPC_INTF_INDEX_INVALID;
						IpT_Interface_Info* intf_info_ptr 	= OPC_NIL;
						
						inet_rte_is_local_intf_name (hsrp_group_info_ptr->interface_name, 
														ip_module_data_ptr, &intf_num, 
														OPC_NIL, InetC_Addr_Family_Unknown);
						
						/* Make sure that we have a valid interface. If not then this	*/
						/* means that either the interface is not connected at all or	*/
						/* the interface is not active i.e. shutdown. In that case		*/
						/* stop this hsrp_group as the group cannot do anything if		*/
						/* the interface is not connected or is shut down				*/
						if (intf_num == IPC_INTF_INDEX_INVALID)
							{
							if (LTRACE_ACTIVE)
								{
								sprintf (tv_msg1, "HSRP Group: The group id <%d> is being destroyed as\n", hsrp_group_info_ptr->group_id);
								sprintf (tv_msg2, "the interface <%s> on which \n", hsrp_group_info_ptr->interface_name);
								
								op_prg_odb_print_major (tv_msg1, tv_msg2, "the group is configured is either not", "connected or is a shutdown interface", OPC_NIL);
								}
					
							/* Stop the group, cancel any pending events				*/
							hsrp_group_stop ();
							
							/* Destroy the process										*/
							op_pro_destroy (own_prohandle);
							}
					
						/* Store the interface number									*/
						hsrp_group_info_ptr->interface_num = intf_num;
						
						/* Register Multicast address									*/
						Ip_Address_Multicast_Register (HsrpI_Mcast_Address, hsrp_group_info_ptr->interface_num, HSRPC_UDP_PORT, node_objid);
						
						/* Get the Interface information of the interface on which		*/
						/* the multicast should be enabled								*/
						intf_info_ptr = inet_rte_intf_tbl_access (ip_module_data_ptr, intf_num);
				
						ip_rte_intf_mcast_enabled_set (intf_info_ptr, OPC_TRUE);
						
						/* Get this interface's IP Address and Mask						*/
						inet_support_ip_address_and_mask_from_interface_name_get (ip_module_data_ptr, 
																	hsrp_group_info_ptr->interface_name,
																	&interface_address, &interface_mask);
						}
					}
				
				/* Write Trace information												*/
				if (LTRACE_ACTIVE)
					{
					inet_address_print (temp_addr_str, sv_virtual_addr_info_ptr->virtual_ip_address);
					
					op_prg_odb_print_major ("HSRP Group: Initial Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					
					sprintf (tv_msg1, "This Group's Virtual IP Address is <%s>\n", temp_addr_str);
					sprintf (tv_msg2, "This Group's Virtual MAC Address is <"OPC_INT64_FMT">\n", sv_virtual_addr_info_ptr->virtual_mac_address);
					sprintf (tv_msg3, "This Group's Interface name is <%s>\n", hsrp_group_info_ptr->interface_name);
					sprintf (tv_msg4, "This Group's Interface number is <%d>\n", hsrp_group_info_ptr->interface_num);
					op_prg_odb_print_major (tv_msg1, tv_msg2, tv_msg3, tv_msg4, OPC_NIL);
					
					inet_address_print (temp_addr_str, interface_address);
					sprintf (tv_msg1, "This Group's Interface Address is <%s>\n", temp_addr_str);
					op_prg_odb_print_major (tv_msg1, OPC_NIL);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					if (intrpt_type != OPC_INTRPT_STRM)
						{
						/* Check if the event type is Link failure recovery then		*/
						/* process the event.											*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event							*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
							
							/* If the event processing returned an invalid out code then*/
							/* stay in the same state									*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Initial;
							}
						
						/* Check if this is a node recovery event						*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							{
							/* If there is some reload delay then honour it				*/
							if (hsrp_group_info_ptr->rtr_reload_delay > 0)
								{
								/* Schedule an interrupt to restart group after			*/
								/* the router reload delay is complete. Set interrupt	*/
								/* code to restart										*/
								intrpt_code = HsrpC_Intrpt_Restart;
								op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->rtr_reload_delay), intrpt_code);
				
								/* Stay in the same state								*/
								intrpt_code = HsrpC_Intrpt_Initial;
								}
							
							/* Restart the group right away								*/
							else
								intrpt_code = hsrp_group_restart ();
							}
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Initial;
							}
				
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							intrpt_code = hsrp_group_stop ();
						}
					}
				else
					{
					/* Check if this is an interrupt to restart the group				*/
					if (intrpt_code == HsrpC_Intrpt_Restart)
						intrpt_code = hsrp_group_restart ();
					}
				
				/* If the outgoing interrupt is neither Learn nor listen then set it	*/
				/* to Initial so that control can come back to same state				*/
				if ((intrpt_code != HsrpC_Intrpt_Listen) &&
					(intrpt_code != HsrpC_Intrpt_Learn))
					intrpt_code = HsrpC_Intrpt_Initial;
						
				/* Write Trace information												*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (Initial) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Initial trans conditions]", state0_trans_conds)
			FSM_INIT_COND (LEARN)
			FSM_TEST_COND (LISTEN)
			FSM_TEST_COND (INITIAL)
			FSM_TEST_LOGIC ("Initial")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "LEARN", "", "Initial", "Learn", "tr_13", "hsrp_group [Initial -> Learn : LEARN / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "LISTEN", "", "Initial", "Listen", "tr_18", "hsrp_group [Initial -> Listen : LISTEN / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "INITIAL", "", "Initial", "Initial", "tr_42", "hsrp_group [Initial -> Initial : INITIAL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Standby) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Standby", state1_enter_exec, "hsrp_group [Standby enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Standby enter execs]", state1_enter_exec)
				{
				/* Write Trace information											*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Standby Enter Execs", OPC_NIL);
				
				/* Write statistic that this router is standby now					*/
				hsrp_router_status_standby_write ();
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"hsrp_group")


			/** state (Standby) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Standby", "hsrp_group [Standby exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Standby exit execs]", state1_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* Write Trace information											*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP Group: Standby Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					/* Check if HSRP packet has been received at the node.					*/
					/* If yes then call a function to process the incoming packet			*/
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_code = hsrp_group_process_incoming_packet (HsrpC_State_Standby);
					else
						{
						/* Check if the event type is Link failure recovery then			*/
						/* process the event.												*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event								*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
				
							/* If the event processing returned an invalid out code then	*/
							/* stay in the same state										*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Standby;
							}
						
						/* Check if this is a node recovery event							*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							intrpt_code = hsrp_group_restart ();
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Standby;
							}
				
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							intrpt_code = hsrp_group_stop ();
						}
					}
				else
					{
					if (intrpt_code == HsrpC_Intrpt_Hello_Expire)
						{
						/* Send the hello message											*/
						hsrp_group_msg_send (HsrpC_State_Standby, HsrpC_Op_Code_Hello);
						
						/* Set interrupt code to go to Standby state again					*/
						intrpt_code = HsrpC_Intrpt_Standby;
						}
					else if (intrpt_code == HsrpC_Intrpt_Active_Expire)
						{
						/* Active Timer expired do the following							*/
						/* 	1. Stop Active Timer											*/
						/* 	2. Stop Standby Timer											*/
						/* 	3. Send Hello Message with its current state					*/
						/* 	4. Send Gratuitous ARP Message									*/
						
						/* 1. Active Timer already stopped that is why the intrpt occured	*/
						
						/* 2. Cancel the event for standby expire, if it has not already	*/
						/* occured															*/
						if (op_ev_valid (standby_timer_expire_evhandle))
							op_ev_cancel (standby_timer_expire_evhandle);
						
						/* 3. Send the hello message										*/
						hsrp_group_msg_send (HsrpC_State_Standby, HsrpC_Op_Code_Hello);
						
						/* Activate the virtual address for lower layers					*/
						hsrp_virtual_address_activate ();
						
						/* 4. Go to Active state, this will send the hello message			*/
						/* with its virtual MAC address as the  source address				*/
						/* Set interrupt code to go to Speak state							*/
						intrpt_code = HsrpC_Intrpt_Active;
						}
					else if (intrpt_code == HsrpC_Intrpt_Standby_Expire)
						{
						/* Do not do anything and go back to Standby state					*/
						
						/* Set interrupt code to go to Speak state							*/
						intrpt_code = HsrpC_Intrpt_Standby;
						}
					else if (intrpt_code == HsrpC_Intrpt_Start_Preempt)
						{
						/* If the interrupt is to start preemption then call a function		*/
						/* to start preemption												*/
						intrpt_code = hsrp_preemption_start (HsrpC_State_Standby);
						}
					}
				
				/* Write Trace information													*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* If the out code is not Standby i.e. the next state is not Standby		*/
				/* state, then write out router status as not Standby i.e. 0				*/
				if ((intrpt_code != HsrpC_Intrpt_Standby) &&
					(op_stat_valid (group_local_sth_ptr->router_status_sth [1])))
					{
					op_stat_write (group_local_sth_ptr->router_status_sth [1], 0);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Standby) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Standby trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ACTIVE)
			FSM_TEST_COND (LISTEN)
			FSM_TEST_COND (INITIAL)
			FSM_TEST_COND (STANDBY)
			FSM_TEST_LOGIC ("Standby")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "ACTIVE", "", "Standby", "Active", "tr_25", "hsrp_group [Standby -> Active : ACTIVE / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "LISTEN", "", "Standby", "Listen", "tr_27", "hsrp_group [Standby -> Listen : LISTEN / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "INITIAL", "", "Standby", "Initial", "tr_29", "hsrp_group [Standby -> Initial : INITIAL / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "STANDBY", "", "Standby", "Standby", "tr_30", "hsrp_group [Standby -> Standby : STANDBY / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Active) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "Active", state2_enter_exec, "hsrp_group [Active enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Active enter execs]", state2_enter_exec)
				{
				/* Write Trace information											*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Active Enter Execs", OPC_NIL);
				
				/* Write statistic that this router is active now					*/
				hsrp_router_status_active_write ();
				
				/* Check if active router is selected for the first time			*/
				/* If yes then following steps should only be performed once by the	*/
				/* first selected active router. The steps invlude the following	*/
				/* 		1. Registering Virtual MAC address in the Nato table		*/
				if (active_router_selected == OPC_FALSE)
					{
					/* Set the flag that Active Router has been selected			*/
					active_router_selected = OPC_TRUE;
					
					if (temp_ip_table_handle == OPC_NIL)
						temp_ip_table_handle = nato_table_handle_get ("ip_table");
				
					if (temp_ip_table_handle != OPC_NIL)
						{
						/* Update the mapping of the HSRP virtual IP address to the MAC address of this device.	*/
						/* Get the fast address corresponding to the specified 		*/
						/* IP address.												*/
						
						fast_addr = inet_rtab_addr_convert (sv_virtual_addr_info_ptr->virtual_ip_address);
						
						/* Register the IP and Mac address into Nato table			*/
						status = nato_table_lower_layer_address_register (temp_ip_table_handle, 
																		fast_addr, sv_virtual_addr_info_ptr->virtual_mac_address, 
																		NATOC_LOWER_LAYER_ADDR_TYPE_0);
				
						if (LTRACE_ACTIVE)
							{
							/* Convert the specified string into an IP address		*/
							virtual_ip_addr = inet_ipv4_address_get (sv_virtual_addr_info_ptr->virtual_ip_address);
							
							/* Convert this ip address to string					*/
							ip_address_print (temp_addr_str, virtual_ip_addr);
							
							printf ("              Registered Lower Layer for Virtual IP <%s> and Mac address <"OPC_INT64_FMT"> into the Nato Table\n", 
												temp_addr_str, sv_virtual_addr_info_ptr->virtual_mac_address);
							
							/* Print the nato table									*/
							nato_table_print (temp_ip_table_handle);
							}
						}
					
					/* Create this address information and store it in			*/
					/* the global list of Virtual address that have been		*/
					/* registered by this node									*/
					hsrp_virtual_address_activate ();
					
					/* Send the hello message											*/
					hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Hello);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"hsrp_group")


			/** state (Active) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "Active", "hsrp_group [Active exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Active exit execs]", state2_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* Write Trace information												*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP Group: Active Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					/* Check if HSRP packet has been received at the node.					*/
					/* If yes then call a function to process the incoming packet			*/
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_code = hsrp_group_process_incoming_packet (HsrpC_State_Active);
					else
						{
						/* Check if the event type is Link failure recovery then			*/
						/* process the event.												*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event								*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
				
							/* If the event processing returned an invalid out code then	*/
							/* stay in the same state										*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Active;
							}
						
						/* Check if this is a node recovery event							*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							{
							/* Restart the group and go into speak state					*/
							hsrp_group_restart ();
							intrpt_code = HsrpC_Intrpt_Speak;
							}
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Active;
							}
				
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							{
							/* H: Send a resign message										*/
							hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Resign);
							
							/* CD: Stop the group											*/
							intrpt_code = hsrp_group_stop ();
							}
						}
					}
				else
					{
					if (intrpt_code == HsrpC_Intrpt_Hello_Expire)
						{
						/* Send the hello message										*/
						hsrp_group_msg_send (HsrpC_State_Active, HsrpC_Op_Code_Hello);
						
						/* Set interrupt code to go to Active state again				*/
						intrpt_code = HsrpC_Intrpt_Active;
						}
					else if ((intrpt_code == HsrpC_Intrpt_Active_Expire) ||
						(intrpt_code == HsrpC_Intrpt_Standby_Expire))
						{
						/* Do not do anything and go back to Active state				*/
						
						/* Set interrupt code to go to Active state						*/
						intrpt_code = HsrpC_Intrpt_Active;
						}
					else if (intrpt_code == HsrpC_Intrpt_Start_Preempt)
						{
						/* If the interrupt is to start preemption then stay in same	*/
						/* state as rtr is already in active state						*/
						intrpt_code = HsrpC_Intrpt_Active;
						}
					}
				
				/* Write Trace information												*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* If the out code is not Active i.e. the next state is not Active		*/
				/* state, then write out router status as not active i.e. 0				*/
				if ((intrpt_code != HsrpC_Intrpt_Active) && 
					(op_stat_valid (group_local_sth_ptr->router_status_sth [0])))
					{
					op_stat_write (group_local_sth_ptr->router_status_sth [0], 0);
					}
					
					
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (Active) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Active trans conditions]", state2_trans_conds)
			FSM_INIT_COND (INITIAL)
			FSM_TEST_COND (SPEAK)
			FSM_TEST_COND (ACTIVE)
			FSM_TEST_LOGIC ("Active")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "INITIAL", "", "Active", "Initial", "tr_21", "hsrp_group [Active -> Initial : INITIAL / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "SPEAK", "", "Active", "Speak", "tr_22", "hsrp_group [Active -> Speak : SPEAK / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "ACTIVE", "", "Active", "Active", "tr_26", "hsrp_group [Active -> Active : ACTIVE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Speak) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Speak", state3_enter_exec, "hsrp_group [Speak enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Speak enter execs]", state3_enter_exec)
				{
				/* Write Trace information											*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Speak Enter Execs", OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"hsrp_group")


			/** state (Speak) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Speak", "hsrp_group [Speak exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Speak exit execs]", state3_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* Write Trace information											*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP Group: Speak Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					/* Check if HSRP packet has been received at the node.					*/
					/* If yes then call a function to process the incoming packet			*/
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_code = hsrp_group_process_incoming_packet (HsrpC_State_Speak);
					else
						{
						/* Check if the event type is Link failure recovery then			*/
						/* process the event.												*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event								*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
				
							/* If the event processing returned an invalid out code then	*/
							/* stay in the same state										*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Speak;
							}
						
						/* Check if this is a node recovery event							*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							intrpt_code = hsrp_group_restart ();
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Speak;
							}
				
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							intrpt_code = hsrp_group_stop ();
						}
					}
				else
					{
					if (intrpt_code == HsrpC_Intrpt_Hello_Expire)
						{
						/* Send the hello message											*/
						hsrp_group_msg_send (HsrpC_State_Speak, HsrpC_Op_Code_Hello);
				
						/* Set interrupt code to go to Speak state again					*/
						intrpt_code = HsrpC_Intrpt_Speak;
						}
					else if (intrpt_code == HsrpC_Intrpt_Active_Expire)
						{
						/* Start the Active Timer, so that if in between this router go to	*/
						/* standby state then it will get an Active	expiry intrpt and then	*/
						/* it can move to active state										*/
						intrpt_code = HsrpC_Intrpt_Active_Expire;
						active_timer_expire_evhandle = op_intrpt_schedule_self (
							(op_sim_time () + hsrp_group_info_ptr->hold_time), intrpt_code);
						
						/* Set interrupt code to go to Speak state							*/
						intrpt_code = HsrpC_Intrpt_Speak;
						}
					else if (intrpt_code == HsrpC_Intrpt_Standby_Expire)
						{
						/* Stop standby timer and become standby for this group				*/
					
						/* Set interrupt code to go to Speak state again					*/
						intrpt_code = HsrpC_Intrpt_Standby;
						
						hsrp_virtual_address_deactivate ();
						}
					else if (intrpt_code == HsrpC_Intrpt_Start_Preempt)
						{
						/* If the interrupt is to start preemption then call a function		*/
						/* to start preemption												*/
						intrpt_code = hsrp_preemption_start (HsrpC_State_Speak);
						}
					}
				
					
				/* Write Trace information											*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Speak) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Speak trans conditions]", state3_trans_conds)
			FSM_INIT_COND (LISTEN)
			FSM_TEST_COND (INITIAL)
			FSM_TEST_COND (ACTIVE)
			FSM_TEST_COND (STANDBY)
			FSM_TEST_COND (SPEAK)
			FSM_TEST_LOGIC ("Speak")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "LISTEN", "", "Speak", "Listen", "tr_16", "hsrp_group [Speak -> Listen : LISTEN / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "INITIAL", "", "Speak", "Initial", "tr_20", "hsrp_group [Speak -> Initial : INITIAL / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "ACTIVE", "", "Speak", "Active", "tr_23", "hsrp_group [Speak -> Active : ACTIVE / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "STANDBY", "", "Speak", "Standby", "tr_24", "hsrp_group [Speak -> Standby : STANDBY / ]")
				FSM_CASE_TRANSIT (4, 3, state3_enter_exec, ;, "SPEAK", "", "Speak", "Speak", "tr_31", "hsrp_group [Speak -> Speak : SPEAK / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Learn) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "Learn", state4_enter_exec, "hsrp_group [Learn enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Learn enter execs]", state4_enter_exec)
				{
				/* Write Trace information											*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Learn Enter Execs", OPC_NIL);
					
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"hsrp_group")


			/** state (Learn) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "Learn", "hsrp_group [Learn exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Learn exit execs]", state4_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* Write Trace information											*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP Group: Learn Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					/* Check if HSRP packet has been received at the node.					*/
					/* If yes then call a function to process the incoming packet			*/
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_code = hsrp_group_process_incoming_packet (HsrpC_State_Learn);
					else
						{
						/* Check if the event type is Link failure recovery then			*/
						/* process the event.												*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event								*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
				
							/* If the event processing returned an invalid out code then	*/
							/* stay in the same state										*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Learn;
							}
						
						/* Check if this is a node recovery event							*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							intrpt_code = hsrp_group_restart ();
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Initial;
							}
						
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							intrpt_code = hsrp_group_stop ();
						}
					}
				else
					{
					/* Return to same learn stage & keep waiting for msg from active router	*/
					/* Set interrupt code to go to learn state								*/
					intrpt_code = HsrpC_Intrpt_Learn;
					}
				
				/* Write Trace information													*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (Learn) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Learn trans conditions]", state4_trans_conds)
			FSM_INIT_COND (INITIAL)
			FSM_TEST_COND (LISTEN)
			FSM_TEST_COND (LEARN)
			FSM_TEST_LOGIC ("Learn")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "INITIAL", "", "Learn", "Initial", "tr_14", "hsrp_group [Learn -> Initial : INITIAL / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "LISTEN", "", "Learn", "Listen", "tr_15", "hsrp_group [Learn -> Listen : LISTEN / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "LEARN", "", "Learn", "Learn", "tr_22_0", "hsrp_group [Learn -> Learn : LEARN / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Listen) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "Listen", state5_enter_exec, "hsrp_group [Listen enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Listen enter execs]", state5_enter_exec)
				{
				/* Write Trace information												*/
				if (LTRACE_STATES)
					op_prg_odb_print_major ("HSRP Group: Listen Enter Execs", OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"hsrp_group")


			/** state (Listen) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "Listen", "hsrp_group [Listen exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [Listen exit execs]", state5_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				op_pro_invoker (own_prohandle, &invoke_mode);
				
				/* Write Trace information												*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP Group: Listen Exit Execs.", OPC_NIL);
					printf ("\t  Incoming ");
					hsrp_group_write_code_info (intrpt_code);
					}
				
				/* Check if the process is invoked by kernel due to some interrupt		*/
				/* or has been invoked by other process using op_pro_invoke				*/
				if (invoke_mode == OPC_PROINV_INDIRECT)
					{
					/* Obtain address of the argument memory block passed by HSRP		*/
					hsrp_group_event_info_get ();
					
					/* Check if HSRP packet has been received at the node.					*/
					/* If yes then call a function to process the incoming packet			*/
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_code = hsrp_group_process_incoming_packet (HsrpC_State_Listen);
					else
						{
						/* Check if the event type is Link failure recovery then			*/
						/* process the event.												*/ 
						if ((event_info.ev_type == HsrpC_Event_Link_Fail) ||
							(event_info.ev_type == HsrpC_Event_Link_Rec))
							{
							/* Process the link fail/rec event								*/
							intrpt_code = hsrp_group_process_link_fail_rec ();
				
							/* If the event processing returned an invalid out code then	*/
							/* stay in the same state										*/
							if (intrpt_code == HsrpC_Intrpt_Invalid)
								intrpt_code = HsrpC_Intrpt_Listen;
							}
						
						/* Check if this is a node recovery event							*/
						else if (event_info.ev_type == HsrpC_Event_Node_Rec)
							intrpt_code = hsrp_group_restart ();
						
						/* Check if this is a simulation efficiency enable event			*/
						else if (event_info.ev_type == HsrpC_Event_Stop_Time)
							{
							hsrp_group_stop_timers ();
							intrpt_code = HsrpC_Intrpt_Listen;
							}
				
						/* If it is not a link fail/rec event then either it is node		*/
						/* fail event stop the group and go in initial state				*/
						else
							intrpt_code = hsrp_group_stop ();
						}
					}
				else
					{
					if (intrpt_code == HsrpC_Intrpt_Active_Expire)
						{
						/* Start the Active Timer											*/
						intrpt_code = HsrpC_Intrpt_Active_Expire;
						active_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->hold_time), 
							intrpt_code);
						
						/* Cancel the event for standby expire								*/
						if (op_ev_pending (standby_timer_expire_evhandle))
							op_ev_cancel (standby_timer_expire_evhandle);
						
						/* Start the Standby Timer											*/
						intrpt_code = HsrpC_Intrpt_Standby_Expire;
						standby_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->hold_time), 
							intrpt_code);
						
						/* Set interrupt code to go to Speak state							*/
						intrpt_code = HsrpC_Intrpt_Speak;
						}
					else if (intrpt_code == HsrpC_Intrpt_Standby_Expire)
						{
						/* Start the Standby Timer											*/
						intrpt_code = HsrpC_Intrpt_Standby_Expire;
						standby_timer_expire_evhandle = op_intrpt_schedule_self ((op_sim_time () + hsrp_group_info_ptr->hold_time), 
							intrpt_code);
						
						/* Set interrupt code to go to Speak state							*/
						intrpt_code = HsrpC_Intrpt_Speak;
						}
					else if (intrpt_code == HsrpC_Intrpt_Hello_Expire)
						{
						/* Do not do anything and go back to Listen state					*/
						
						/* Set interrupt code to go to Listen state							*/
						intrpt_code = HsrpC_Intrpt_Listen;
						}
					else if (intrpt_code == HsrpC_Intrpt_Start_Preempt)
						{
						/* If the interrupt is to start preemption then call a function		*/
						/* to start preemption												*/
						intrpt_code = hsrp_preemption_start (HsrpC_State_Listen);
						}
					}
				
				/* sending hello here so that hello timer can start							*/	
				if (intrpt_code == HsrpC_Intrpt_Speak)
					hsrp_group_msg_send (HsrpC_State_Speak, HsrpC_Op_Code_Hello);
				
				/* Write Trace information											*/
				if (LTRACE_ACTIVE)
					{
					printf ("\t  Outgoing ");
					hsrp_group_write_code_info (intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (Listen) transition processing **/
			FSM_PROFILE_SECTION_IN ("hsrp_group [Listen trans conditions]", state5_trans_conds)
			FSM_INIT_COND (SPEAK)
			FSM_TEST_COND (INITIAL)
			FSM_TEST_COND (ACTIVE)
			FSM_TEST_COND (LISTEN)
			FSM_TEST_LOGIC ("Listen")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "SPEAK", "", "Listen", "Speak", "tr_17", "hsrp_group [Listen -> Speak : SPEAK / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "INITIAL", "", "Listen", "Initial", "tr_19", "hsrp_group [Listen -> Initial : INITIAL / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "ACTIVE", "", "Listen", "Active", "tr_28", "hsrp_group [Listen -> Active : ACTIVE / ]")
				FSM_CASE_TRANSIT (3, 5, state5_enter_exec, ;, "LISTEN", "", "Listen", "Listen", "tr_32", "hsrp_group [Listen -> Listen : LISTEN / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init_one) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (6, "init_one", "hsrp_group [init_one enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [init_one enter execs]", state6_enter_exec)
				{
				/**************************************************************	**/
				/** HSRP Group Process: This process is spawned by HSRP for    	**/
				/** each HSRP group configured on the node. This process 		**/
				/** 		1. Participates in HSRP groups active router		**/
				/** 			selection process by sending hello messages.	**/
				/** 		2. Sends periodic hello messages once the router is	**/
				/** 			selected as active or standby router.			**/
				/**			3. Manages the transition in case of active/standby	**/
				/** 			router's failure or recovery					**/
				/*****************************************************************/
				
				/* Write Trace information										*/
				if (LTRACE_ACTIVE)
					op_prg_odb_print_major ("HSRP Group: Here in init_one Enter Execs", OPC_NIL);
					
				/* Initialize the HSRP group info								*/
				hsrp_group_info_ptr = OPC_NIL; 	
				
				/* Obtain the process id of this module.						*/
				module_objid = op_id_self ();
				
				/* Obtain the node ID of the node where this process resides.	*/
				node_objid = op_topo_parent (module_objid);
				
				/* Get self prohandle											*/
				own_prohandle = op_pro_self ();
				
				/* Initialize the active router selection flag					*/
				active_router_selected = OPC_FALSE;
				
				/* Initialize the flag that HSRP params are known from active	*/
				hsrp_params_known = OPC_FALSE;
				
				/* Read the information provided by HSRP parent process			*/
				hsrp_group_info_from_parent_read ();
				
				/* Get handle to IP Module data. 								*/
				/* Obtain the process record handle of the IP process residing	*/
				/* in the local node.											*/
				op_prg_list_init (&ip_proc_rec_handle_list);
				oms_pr_process_discover (OPC_OBJID_INVALID, &ip_proc_rec_handle_list, 
						"node objid", 		OMSC_PR_OBJID, 		node_objid, 
						"protocol", 		OMSC_PR_STRING, 	"ip",
						OPC_NIL);
				
				/* Get the IP Process record handle								*/
				ip_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&ip_proc_rec_handle_list, OPC_LISTPOS_HEAD);
				
				/* Get a reference to the ip module data 						*/
				oms_pr_attr_get (ip_process_record_handle, "module data", OMSC_PR_POINTER, &ip_module_data_ptr);
				
				/* Obtain the address handle assigned to this node. The string	*/
				/* "MAC Addresses" rendezvous with other MACs to guarantee		*/
				/* unique addresses across all MAC types. The OMS_AA package	*/
				/* handles this feature.										*/
				oms_aa_handle = oms_aa_address_handle_get ("MAC Addresses", "Address");
				
				/* Set Interrupt code to interrupt from HSRP					*/
				intrpt_code = HsrpC_Intrpt_Hsrp;
				
				/* Schedule a self interrupt to be able to go not next state	*/	
				op_intrpt_schedule_self (op_sim_time (), intrpt_code);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"hsrp_group")


			/** state (init_one) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "init_one", "hsrp_group [init_one exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [init_one exit execs]", state6_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (init_one) transition processing **/
			FSM_TRANSIT_FORCE (7, state7_enter_exec, ;, "default", "", "init_one", "init_two", "tr_23_0", "hsrp_group [init_one -> init_two : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_two) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "init_two", state7_enter_exec, "hsrp_group [init_two enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [init_two enter execs]", state7_enter_exec)
				{
				sv_virtual_addr_info_ptr = hsrp_group_info_ptr->groups_virtual_addr_info_ptr;
				
				/* Open the UDP port to be used for message traversing				*/
				hsrp_open_udp_port ();
				
				/* Initialize the virtual mac address so that Addressing			*/
				/* API knows that there is no attribute associated with 			*/
				/* this address and this is just an internal dynamic				*/
				/* address useed by code 											*/
				integer_group_virtual_mac_address = OMSC_AA_NO_ATTR;
				
				oms_aa_address_resolve (oms_aa_handle, op_pro_id (own_prohandle), &integer_group_virtual_mac_address);
				
				op_intrpt_schedule_self (op_sim_time (), HsrpC_Intrpt_Hsrp);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"hsrp_group")


			/** state (init_two) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "init_two", "hsrp_group [init_two exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [init_two exit execs]", state7_exit_exec)
				{
				/* Resolve the Mac address from the auto addressing package			*/	
				sv_virtual_addr_info_ptr->virtual_mac_address = 
					(HsrpT_Mac_Address) oms_aa_addr_get (oms_aa_handle, op_pro_id (own_prohandle));
				
				op_intrpt_schedule_self (op_sim_time (), HsrpC_Intrpt_Hsrp);
				
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (init_two) transition processing **/
			FSM_TRANSIT_FORCE (8, state8_enter_exec, ;, "default", "", "init_two", "init_three", "tr_52", "hsrp_group [init_two -> init_three : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_three) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "init_three", state8_enter_exec, "hsrp_group [init_three enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"hsrp_group")


			/** state (init_three) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "init_three", "hsrp_group [init_three exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp_group [init_three exit execs]", state8_exit_exec)
				{
				/* Capture the type/code of interrupt into this place-holder. It is		*/
				/* used in the Header Block (HB) to define the transition out of here.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = (HsrpT_Intrpt_Code) op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (init_three) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init_three", "Initial", "tr_53", "hsrp_group [init_three -> Initial : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (6,"hsrp_group")
		}
	}




void
_op_hsrp_group_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_hsrp_group_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_hsrp_group_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_hsrp_group_svar function. */
#undef hsrp_group_info_ptr
#undef node_objid
#undef module_objid
#undef udp_objid
#undef command_ici_ptr
#undef input_strm
#undef output_strm
#undef ip_module_data_ptr
#undef oms_aa_handle
#undef sv_virtual_addr_info_ptr
#undef active_timer_expire_evhandle
#undef standby_timer_expire_evhandle
#undef event_info
#undef hsrp_pkt_ptr
#undef hello_timer_expire_evhandle
#undef active_router_selected
#undef own_prohandle
#undef interface_address
#undef interface_mask
#undef group_local_sth_ptr
#undef group_global_sth_ptr
#undef hsrp_params_known

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_hsrp_group_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_hsrp_group_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (hsrp_group)",
		sizeof (hsrp_group_state));
	*init_block_ptr = 12;

	FRET (obtype)
	}

VosT_Address
_op_hsrp_group_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	hsrp_group_state * ptr;
	FIN_MT (_op_hsrp_group_alloc (obtype))

	ptr = (hsrp_group_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "hsrp_group [init_one enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_hsrp_group_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	hsrp_group_state		*prs_ptr;

	FIN_MT (_op_hsrp_group_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (hsrp_group_state *)gen_ptr;

	if (strcmp ("hsrp_group_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_group_info_ptr);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("module_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->module_objid);
		FOUT
		}
	if (strcmp ("udp_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->udp_objid);
		FOUT
		}
	if (strcmp ("command_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->command_ici_ptr);
		FOUT
		}
	if (strcmp ("input_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_strm);
		FOUT
		}
	if (strcmp ("output_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->output_strm);
		FOUT
		}
	if (strcmp ("ip_module_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_data_ptr);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	if (strcmp ("sv_virtual_addr_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_virtual_addr_info_ptr);
		FOUT
		}
	if (strcmp ("active_timer_expire_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_timer_expire_evhandle);
		FOUT
		}
	if (strcmp ("standby_timer_expire_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->standby_timer_expire_evhandle);
		FOUT
		}
	if (strcmp ("event_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->event_info);
		FOUT
		}
	if (strcmp ("hsrp_pkt_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_pkt_ptr);
		FOUT
		}
	if (strcmp ("hello_timer_expire_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hello_timer_expire_evhandle);
		FOUT
		}
	if (strcmp ("active_router_selected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_router_selected);
		FOUT
		}
	if (strcmp ("own_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_prohandle);
		FOUT
		}
	if (strcmp ("interface_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_address);
		FOUT
		}
	if (strcmp ("interface_mask" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interface_mask);
		FOUT
		}
	if (strcmp ("group_local_sth_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->group_local_sth_ptr);
		FOUT
		}
	if (strcmp ("group_global_sth_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->group_global_sth_ptr);
		FOUT
		}
	if (strcmp ("hsrp_params_known" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_params_known);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

