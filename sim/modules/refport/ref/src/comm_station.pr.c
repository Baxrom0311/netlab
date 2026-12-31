/* PROVENANCE: the reference's own process model jammers/comm_station.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m comm_station -mod_dirs C:\Users\Docker\nlgen_pr
 * (33020 bytes, 1023 lines as generated; sha256 acf1df7c566cae58a391641c9a32ff08615671db8f45488970dc6d85a7ea61e4).
 * The installation ships this model as a .pr.m only. Manifest row: model `comm_station` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: comm_station.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char comm_station_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3A 6B2AFA3A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/***** Includes *****/
#include "jammers.h"
#include <math.h> 

/***** Global Variables *****/
int		set_up_node =0;
Anvid	vid;
Anmid	mid;
int		trace_active;
int		global_packet_load = 0;
int		global_bit_load = 0;
double	global_packet_sec_load;
double	global_bit_sec_load;
int		global_packet_thru = 0;
int		global_bit_thru = 0;
double	global_packet_sec_thru;
double	global_bit_sec_thru;
double	global_ete_delay;
double	global_spec_packet_load = 0.0;
double	global_spec_bit_load = 0.0;

/***** Constants *****/
#define LOW_OUT_STRM 0
#define HIGH_OUT_STRM 1
#define BROADCAST -1
#define RANDOM -2
#define RECEIVER_ONLY -1.0


/***** Macros *****/
#define ADDR_SET (op_intrpt_type() == OPC_INTRPT_SELF)
#define RCV_PKT (op_intrpt_type () == OPC_INTRPT_STRM)
#define SEND_PKT (op_intrpt_type () == OPC_INTRPT_SELF)
#define NOT_BUSY (op_intrpt_type () == OPC_INTRPT_STAT)

/***** Functions Decalartions *****/
static void received_pkt(void);
static void	send_packet (void);
static void schedule_next_send();
static Objid	get_id_from_addr (void);
static Objid	pick_id_from_random (void);
static void	fix_anim_node (void);
static void	jammer_warn (const char * msg);
static void	jammer_error (const char * msg1, const char * msg2);
static void	jammer_trace (const char * msg);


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
	Distribution*	          		ia_dist                                         ;
	Distribution*	          		ran_dist                                        ;
	Objid	                  		dest_id                                         ;
	Objid	                  		my_id                                           ;
	int	                    		pk_size                                         ;
	int	                    		dest_add                                        ;
	int	                    		my_add                                          ;
	char	                   		my_name[256]                                    ;
	int	                    		pkts_sent                                       ;
	int	                    		spec_bit_load                                   ;
	int	                    		spec_packet_load                                ;
	int	                    		bit_load                                        ;
	int	                    		packet_load                                     ;
	int	                    		bit_thru                                        ;
	int	                    		packet_thru                                     ;
	Stathandle	             		packet_load_handle                              ;
	Stathandle	             		global_packet_load_handle                       ;
	Stathandle	             		bit_load_handle                                 ;
	Stathandle	             		global_bit_load_handle                          ;
	Stathandle	             		packet_sec_load_handle                          ;
	Stathandle	             		global_packet_sec_load_handle                   ;
	Stathandle	             		bit_sec_load_handle                             ;
	Stathandle	             		global_bit_sec_load_handle                      ;
	Stathandle	             		packet_thru_handle                              ;
	Stathandle	             		global_packet_thru_handle                       ;
	Stathandle	             		bit_thru_handle                                 ;
	Stathandle	             		global_bit_thru_handle                          ;
	Stathandle	             		packet_sec_thru_handle                          ;
	Stathandle	             		global_packet_sec_thru_handle                   ;
	Stathandle	             		bit_sec_thru_handle                             ;
	Stathandle	             		global_bit_sec_thru_handle                      ;
	Stathandle	             		ete_handle                                      ;
	Stathandle	             		global_ete_handle                               ;
	Stathandle	             		stat_handle1                                    ;
	Stathandle	             		stat_handle2                                    ;
	Stathandle	             		stat_handle3                                    ;
	Stathandle	             		stat_handle4                                    ;
	} comm_station_state;

#define ia_dist                 		op_sv_ptr->ia_dist
#define ran_dist                		op_sv_ptr->ran_dist
#define dest_id                 		op_sv_ptr->dest_id
#define my_id                   		op_sv_ptr->my_id
#define pk_size                 		op_sv_ptr->pk_size
#define dest_add                		op_sv_ptr->dest_add
#define my_add                  		op_sv_ptr->my_add
#define my_name                 		op_sv_ptr->my_name
#define pkts_sent               		op_sv_ptr->pkts_sent
#define spec_bit_load           		op_sv_ptr->spec_bit_load
#define spec_packet_load        		op_sv_ptr->spec_packet_load
#define bit_load                		op_sv_ptr->bit_load
#define packet_load             		op_sv_ptr->packet_load
#define bit_thru                		op_sv_ptr->bit_thru
#define packet_thru             		op_sv_ptr->packet_thru
#define packet_load_handle      		op_sv_ptr->packet_load_handle
#define global_packet_load_handle		op_sv_ptr->global_packet_load_handle
#define bit_load_handle         		op_sv_ptr->bit_load_handle
#define global_bit_load_handle  		op_sv_ptr->global_bit_load_handle
#define packet_sec_load_handle  		op_sv_ptr->packet_sec_load_handle
#define global_packet_sec_load_handle		op_sv_ptr->global_packet_sec_load_handle
#define bit_sec_load_handle     		op_sv_ptr->bit_sec_load_handle
#define global_bit_sec_load_handle		op_sv_ptr->global_bit_sec_load_handle
#define packet_thru_handle      		op_sv_ptr->packet_thru_handle
#define global_packet_thru_handle		op_sv_ptr->global_packet_thru_handle
#define bit_thru_handle         		op_sv_ptr->bit_thru_handle
#define global_bit_thru_handle  		op_sv_ptr->global_bit_thru_handle
#define packet_sec_thru_handle  		op_sv_ptr->packet_sec_thru_handle
#define global_packet_sec_thru_handle		op_sv_ptr->global_packet_sec_thru_handle
#define bit_sec_thru_handle     		op_sv_ptr->bit_sec_thru_handle
#define global_bit_sec_thru_handle		op_sv_ptr->global_bit_sec_thru_handle
#define ete_handle              		op_sv_ptr->ete_handle
#define global_ete_handle       		op_sv_ptr->global_ete_handle
#define stat_handle1            		op_sv_ptr->stat_handle1
#define stat_handle2            		op_sv_ptr->stat_handle2
#define stat_handle3            		op_sv_ptr->stat_handle3
#define stat_handle4            		op_sv_ptr->stat_handle4

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	comm_station_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((comm_station_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
received_pkt(void)
	{
	Packet *pkt;
	int		size;
	int		num_bits;
	double	ete_delay;

	FIN (received_pkt())

	jammer_trace ("Received Packet");

	/* Get the packet off the stream. */	
	pkt = op_pk_get (op_intrpt_strm());
	
    if (pkt == OPC_NIL)
		jammer_error ("Unable to access packet. ", OPC_NIL);


	/* Calculate Stats */
	packet_thru++;
    num_bits = op_pk_total_size_get(pkt);
	global_packet_thru ++;
	ete_delay = op_sim_time() - op_pk_creation_time_get(pkt);
	global_ete_delay = ete_delay;
	
	/* Write Stats */
	op_stat_write (packet_thru_handle, packet_thru);
	op_stat_write (bit_thru_handle, bit_thru);
	op_stat_write (packet_sec_thru_handle, 1);
	op_stat_write (packet_sec_thru_handle, 0);
	op_stat_write (bit_sec_thru_handle, num_bits);
	op_stat_write (bit_sec_thru_handle, 0);
	op_stat_write (ete_handle, ete_delay);
	op_stat_write (global_packet_thru_handle, global_packet_thru);
	op_stat_write (global_bit_thru_handle,global_bit_thru);
	op_stat_write (global_packet_sec_thru_handle, 1);
	op_stat_write (global_packet_sec_thru_handle, 0);
	op_stat_write (global_bit_sec_thru_handle, num_bits);
	op_stat_write (global_bit_sec_thru_handle, 0);
	op_stat_write (global_ete_handle, global_ete_delay);



	/* Get the total size of the packet. */
	size = op_pk_total_size_get (pkt);

	/* Destroy the packet. */		
	op_pk_destroy(pkt);

	
	FOUT
	}

static void
send_packet(void)
	{
	Objid	rn_dest_id;
	Packet*	pkt;
    char	msg[256];
	double	packet_sec_load;
	double	bit_sec_load;

	
	FIN (send_packet())
	
    /* Create the packet */
	pkt = op_pk_create (pk_size);
	if (pkt == OPC_NIL)
		{
		sprintf (msg, "Unable to create packet of size = %d", pk_size);
		jammer_error (msg, OPC_NIL);
		}

	/* Set the corresponding encapsulation bit to		*/
	/* indicate that this unformatted packet is created	*/
	/* by a jammer node.								*/
	op_pk_encap_flag_set (pkt, OMSC_JAMMER_ENCAP_FLAG_INDEX);

	/* Check to see if the packet should be bcast unique. */
	if (dest_add == RANDOM)
		{
		rn_dest_id = pick_id_from_random ();
		sprintf (msg, "Sending Random Packet to Node with Objid %d", rn_dest_id);
		jammer_trace (msg);
		op_pk_bcast_unique (pkt, rn_dest_id);
		}
	else if (dest_add != BROADCAST)
		{
		sprintf (msg, "Sending Packet to Node with Objid %d", dest_id);
		jammer_trace (msg);
		op_pk_bcast_unique (pkt, dest_id);
		}
	else
		{
		}

	/* Calculate Stats */
	packet_load++;
	bit_load += op_pk_total_size_get(pkt);
	packet_sec_load = packet_load / op_sim_time();
	bit_sec_load = bit_load / op_sim_time();
	global_packet_load ++;
	global_bit_load += op_pk_total_size_get(pkt);
	global_packet_sec_load = global_packet_load / op_sim_time();
	global_bit_sec_load = global_bit_load / op_sim_time();
	
	/* Write Stats */
	op_stat_write (packet_load_handle, packet_load);
	op_stat_write (bit_load_handle,bit_load);
	op_stat_write (packet_sec_load_handle, packet_sec_load);
	op_stat_write (bit_sec_load_handle,bit_sec_load);
	op_stat_write (global_packet_load_handle, global_packet_load);
	op_stat_write (global_bit_load_handle,global_bit_load);
	op_stat_write (global_packet_sec_load_handle, global_packet_sec_load);
	op_stat_write (global_bit_sec_load_handle,global_bit_sec_load);
	
	/* Send the packet along the outstream. */
	op_pk_send (pkt, LOW_OUT_STRM);
	
	/* Schedule the next time to send the packet */
	schedule_next_send ();
	
	FOUT
	}

static void
schedule_next_send (void)
	{
	double	next_creation_time;
	/* Schedule the next self for sending the packets.*/
	FIN (schedule_next_send ())

	next_creation_time = op_dist_outcome (ia_dist);
	op_intrpt_schedule_self (op_sim_time () + next_creation_time, 0);

	FOUT
	}

static Objid
get_id_from_addr (void)
	{
	Addr_Info	*temp;
	List		*temp_list;
	int			list_size, i;	
	
	FIN (get_id_from_addr ())
	
	/* Obtain the static list from the function. */
	temp_list = jam_address_resolve (OPC_OBJID_INVALID, OPC_NIL, GET_LIST);
	
	/* Get the list size and loop through the list. */
	list_size = op_prg_list_size (temp_list);
	for (i = 0; i < list_size; i++)
		{
		temp = (Addr_Info *) op_prg_list_access (temp_list, i);
		if (temp->address == dest_add)
			FRET (op_topo_parent (temp->module_id))
		}
	FRET (OPC_OBJID_INVALID)
	} 	

static Objid
pick_id_from_random (void)
	{
	int 		node_number;
	Addr_Info 	*temp;
	List 		*temp_list;	

	FIN (pick_id_from_random())
	/* Obtain the list from the function. */
	temp_list = jam_address_resolve (OPC_OBJID_INVALID, OPC_NIL, GET_LIST); 
	
	/* Loop until a suitable destination is found. */
	while (1)
		{
		node_number = (int) op_dist_outcome (ran_dist);
		temp = (Addr_Info *) op_prg_list_access (temp_list, node_number);
		if (temp->address != my_add)
			FRET (op_topo_parent (temp->module_id))
		}
	}

static void
fix_anim_node (void)
	{
	/* Sometimes the custom animation will not reset the node after */
	/* jamming is done. Reset the value of the node. */

	FIN (fix_anim_node ())

	/* Swap the icon. */
	op_anim_ime_nobj_update (vid, OPC_ANIM_OBJTYPE_NODE, my_name, OPC_ANIM_OBJ_ATTR_ICON, "sat_dish", OPC_EOL);

	FOUT
	}

static void
jammer_warn (const char * msg)
	{

	FIN (jammer_warn (msg))
	
	op_sim_message (msg, OPC_NIL);
	
	FOUT
	}

static void
jammer_error (const char * msg, const char * msg2)
	{
	
	FIN (jammer_error (msg))
	
	op_sim_end (msg, msg2, OPC_NIL, OPC_NIL);

	FOUT
	}	
	
static void
jammer_trace (const char * msg)
	{

	FIN (jammer_trace (msg))

	if (trace_active || op_prg_odb_trace_active ())
		op_prg_odb_print_minor (msg, OPC_NIL);
	
	FOUT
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
	void comm_station (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_comm_station_init (int * init_block_ptr);
	void _op_comm_station_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_comm_station_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_comm_station_alloc (VosT_Obtype, int);
	void _op_comm_station_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
comm_station (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (comm_station ());

		{
		/* Temporary Variables */
		char		network_name[256];
		List*		temp_list;
		int			num_nodes;
		char		msg [256];
		char		ia_pdf [256];
		double		arrv_rate;
		/* End of Temporary Variables */


		FSM_ENTER ("comm_station")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED (0, "init", state0_enter_exec, "comm_station [init enter execs]")
				FSM_PROFILE_SECTION_IN ("comm_station [init enter execs]", state0_enter_exec)
				{
				 /* The custom animation provided does not always change back the */
				/* icon when the receiver is not busy. It appears that the animation */
				/* expects each packet to go through the ecc stage. Some packets */
				/* tagged as noise never get there. All this process does is change */
				/* back the icon when the receiver is not busy. */
				op_ima_obj_attr_get (op_topo_parent (my_id), "name", my_name);
				
				/* Get the process model attributes. */
				if (op_ima_obj_attr_get (my_id, "Arrival Rate", &arrv_rate) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (my_id, "Packet Size", &pk_size) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (my_id, "Target Address", &dest_add) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (my_id, "Interarrival PDF", ia_pdf) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (my_id, "Address", &my_add) == OPC_COMPCODE_FAILURE)
					{
					jammer_error ("INIT Stage:", "Unable to get process model attributes.");
					}
				
				/* Register Stat Handles */
				packet_load_handle = op_stat_reg ("Comm_Station.Actual Load (packets)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_packet_load_handle = op_stat_reg ("Comm_Station.Actual Load (packets)", OPC_STAT_INDEX_NONE,
												 (SimT_Stat_Scope) OPC_STAT_GLOBAL);
				bit_load_handle = op_stat_reg ("Comm_Station.Actual Load (bits)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_bit_load_handle = op_stat_reg ("Comm_Station.Actual Load (bits)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				packet_sec_load_handle = op_stat_reg ("Comm_Station.Actual Load (packets/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_packet_sec_load_handle = op_stat_reg ("Comm_Station.Actual Load (packets/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				bit_sec_load_handle = op_stat_reg ("Comm_Station.Actual Load (bits/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_bit_sec_load_handle = op_stat_reg ("Comm_Station.Actual Load (bits/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				packet_thru_handle = op_stat_reg ("Comm_Station.Throughput (packets)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_packet_thru_handle = op_stat_reg ("Comm_Station.Throughput (packets)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				bit_thru_handle = op_stat_reg ("Comm_Station.Throughput (bits)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_bit_thru_handle = op_stat_reg ("Comm_Station.Throughput (bits)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				packet_sec_thru_handle = op_stat_reg ("Comm_Station.Throughput (packets/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_packet_sec_thru_handle = op_stat_reg ("Comm_Station.Throughput (packets/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				bit_sec_thru_handle = op_stat_reg ("Comm_Station.Throughput (bits/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_bit_sec_thru_handle = op_stat_reg ("Comm_Station.Throughput (bits/sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				ete_handle = op_stat_reg ("Comm_Station.End to End Delay (sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_LOCAL);
				global_ete_handle = op_stat_reg ("Comm_Station.End to End Delay (sec)", OPC_STAT_INDEX_NONE,
												 OPC_STAT_GLOBAL);
				stat_handle1 = op_stat_reg ("Comm_Station.Specified Load (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				stat_handle2 = op_stat_reg ("Comm_Station.Specified Load (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				stat_handle3 = op_stat_reg ("Comm_Station.Specified Load (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				stat_handle4 = op_stat_reg ("Comm_Station.Specified Load (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/* Statistics */
				bit_load = 0;
				packet_load = 0;
				bit_thru = 0;
				packet_thru = 0;
				
				if (arrv_rate != RECEIVER_ONLY && arrv_rate != 0.0 && pk_size != RECEIVER_ONLY)
					{
					/* Calculate the distributions. */
					ia_dist = op_dist_load (ia_pdf, (1.0/arrv_rate), 0.0);
				
					spec_bit_load = pk_size * arrv_rate;
					spec_packet_load = arrv_rate;
					}
				else
					{
					spec_bit_load = 0;
					spec_packet_load = 0;
					}
				
				global_spec_packet_load += spec_packet_load;
				global_spec_bit_load += spec_bit_load;
				
				op_stat_write (stat_handle3, spec_packet_load);
				op_stat_write (stat_handle1, spec_bit_load);
				op_stat_write (stat_handle4, global_spec_packet_load);
				op_stat_write (stat_handle2, global_spec_bit_load);
				
				if (set_up_node == 0)
					{
					set_up_node++;
					/* Define trace active */
					trace_active = op_prg_odb_ltrace_active ("jammer");
				
					/* Open up an animation viewer. */
					vid = op_anim_lprobe_anvid ("Jamming Scenario");
					
					op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, network_name);
				
					/* Load in the network model view. */
					op_anim_ime_nmod_draw (vid, OPC_ANIM_MODTYPE_NETWORK, network_name, "subnet_0", 
					OPC_ANIM_MOD_OPTION_NONE, OPC_ANIM_DEFPROPS);
				
				
					/* Set up macro for drawing lines of message transmission */
					mid = op_anim_macro_create ("line_draw");
				
					/* Load the tx position into reg B and reg C */
					op_anim_mme_nobj_pos (mid, OPC_ANIM_OBJTYPE_NODE, OPC_ANIM_REG_A_STR,
					OPC_ANIM_REG_B_INT, OPC_ANIM_REG_C_INT, OPC_ANIM_VERTEX_ICON_CTR);
				
					/* Load the rx position into reg E and reg F */
					op_anim_mme_nobj_pos (mid, OPC_ANIM_OBJTYPE_NODE, OPC_ANIM_REG_D_STR,
						OPC_ANIM_REG_E_INT, OPC_ANIM_REG_F_INT, OPC_ANIM_VERTEX_ICON_CTR);
				
					op_anim_mgp_setup_end (mid);
				
					op_anim_mgp_line_draw (mid, OPC_ANIM_COLOR_RED | OPC_ANIM_PIXOP_XOR,
						OPC_ANIM_REG_B_INT, OPC_ANIM_REG_C_INT,
						OPC_ANIM_REG_E_INT, OPC_ANIM_REG_F_INT);
				
					op_anim_macro_close (mid);	
					
					}
				
				/* Get the list. */
				temp_list = jam_address_resolve (OPC_OBJID_INVALID, OPC_NIL, GET_LIST);
				num_nodes = op_prg_list_size (temp_list);
				
				
				/* report what the address is. */
				sprintf (msg, "My Address is %d, my Destination Address is %d", my_add, dest_add);
				jammer_trace (msg); 
				
				/* Check to see if my address == dest address */
				if (my_add == dest_add)
					{
					jammer_warn ("Destination Address was set to my Address; Defaulting to Random");
					dest_add = RANDOM;
					}
				
				/* If this node is not only a receiver. */
				if ((arrv_rate != RECEIVER_ONLY) && (pk_size != RECEIVER_ONLY))
					{
					schedule_next_send ();
				
					/* Set up the values used for address. */
					if (dest_add == RANDOM)
						ran_dist = op_dist_load ("uniform", (double) num_nodes, 0.0);
					else if (dest_add != BROADCAST)
						{
						dest_id = get_id_from_addr ();
				    	if (dest_id == OPC_OBJID_INVALID)
							{
							jammer_warn ("Specified Address is invalid; Defaulting to BROADCAST");
							dest_add = BROADCAST;
							}
						}
					}	
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "comm_station [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "tx/rx", "tr_0", "comm_station [init -> tx/rx : default / ]")
				/*---------------------------------------------------------*/



			/** state (tx/rx) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "tx/rx", state1_enter_exec, "comm_station [tx/rx enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"comm_station")


			/** state (tx/rx) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "tx/rx", "comm_station [tx/rx exit execs]")


			/** state (tx/rx) transition processing **/
			FSM_PROFILE_SECTION_IN ("comm_station [tx/rx trans conditions]", state1_trans_conds)
			FSM_INIT_COND (RCV_PKT)
			FSM_TEST_COND (SEND_PKT)
			FSM_TEST_COND (NOT_BUSY)
			FSM_TEST_LOGIC ("tx/rx")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, received_pkt();, "RCV_PKT", "received_pkt()", "tx/rx", "tx/rx", "tr_2", "comm_station [tx/rx -> tx/rx : RCV_PKT / received_pkt()]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, send_packet();, "SEND_PKT", "send_packet()", "tx/rx", "tx/rx", "tr_4", "comm_station [tx/rx -> tx/rx : SEND_PKT / send_packet()]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, fix_anim_node();, "NOT_BUSY", "fix_anim_node()", "tx/rx", "tx/rx", "tr_8", "comm_station [tx/rx -> tx/rx : NOT_BUSY / fix_anim_node()]")
				}
				/*---------------------------------------------------------*/



			/** state (auto_addr_setup) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (2, "auto_addr_setup", "comm_station [auto_addr_setup enter execs]")
				FSM_PROFILE_SECTION_IN ("comm_station [auto_addr_setup enter execs]", state2_enter_exec)
				{
				/* Get this module id and the process model attributes. */
				my_id = op_id_self();
				
				/* Call to Auto Addressing. */
				jam_address_resolve (my_id, "Address", REGISTRATION);
				
				/* Schedule an intrpt to mark the end of the auto addressing. */
				op_intrpt_schedule_self (0.0, 0);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"comm_station")


			/** state (auto_addr_setup) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "auto_addr_setup", "comm_station [auto_addr_setup exit execs]")


			/** state (auto_addr_setup) transition processing **/
			FSM_TRANSIT_ONLY ((ADDR_SET), 0, state0_enter_exec, ;, auto_addr_setup, "ADDR_SET", "", "auto_addr_setup", "init", "tr_6", "comm_station [auto_addr_setup -> init : ADDR_SET / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (2,"comm_station")
		}
	}




void
_op_comm_station_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_comm_station_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_comm_station_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_comm_station_svar function. */
#undef ia_dist
#undef ran_dist
#undef dest_id
#undef my_id
#undef pk_size
#undef dest_add
#undef my_add
#undef my_name
#undef pkts_sent
#undef spec_bit_load
#undef spec_packet_load
#undef bit_load
#undef packet_load
#undef bit_thru
#undef packet_thru
#undef packet_load_handle
#undef global_packet_load_handle
#undef bit_load_handle
#undef global_bit_load_handle
#undef packet_sec_load_handle
#undef global_packet_sec_load_handle
#undef bit_sec_load_handle
#undef global_bit_sec_load_handle
#undef packet_thru_handle
#undef global_packet_thru_handle
#undef bit_thru_handle
#undef global_bit_thru_handle
#undef packet_sec_thru_handle
#undef global_packet_sec_thru_handle
#undef bit_sec_thru_handle
#undef global_bit_sec_thru_handle
#undef ete_handle
#undef global_ete_handle
#undef stat_handle1
#undef stat_handle2
#undef stat_handle3
#undef stat_handle4

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_comm_station_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_comm_station_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (comm_station)",
		sizeof (comm_station_state));
	*init_block_ptr = 4;

	FRET (obtype)
	}

VosT_Address
_op_comm_station_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	comm_station_state * ptr;
	FIN_MT (_op_comm_station_alloc (obtype))

	ptr = (comm_station_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "comm_station [auto_addr_setup enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_comm_station_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	comm_station_state		*prs_ptr;

	FIN_MT (_op_comm_station_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (comm_station_state *)gen_ptr;

	if (strcmp ("ia_dist" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ia_dist);
		FOUT
		}
	if (strcmp ("ran_dist" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ran_dist);
		FOUT
		}
	if (strcmp ("dest_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_id);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("pk_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_size);
		FOUT
		}
	if (strcmp ("dest_add" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_add);
		FOUT
		}
	if (strcmp ("my_add" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_add);
		FOUT
		}
	if (strcmp ("my_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->my_name);
		FOUT
		}
	if (strcmp ("pkts_sent" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkts_sent);
		FOUT
		}
	if (strcmp ("spec_bit_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spec_bit_load);
		FOUT
		}
	if (strcmp ("spec_packet_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spec_packet_load);
		FOUT
		}
	if (strcmp ("bit_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_load);
		FOUT
		}
	if (strcmp ("packet_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_load);
		FOUT
		}
	if (strcmp ("bit_thru" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_thru);
		FOUT
		}
	if (strcmp ("packet_thru" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_thru);
		FOUT
		}
	if (strcmp ("packet_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_load_handle);
		FOUT
		}
	if (strcmp ("global_packet_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_packet_load_handle);
		FOUT
		}
	if (strcmp ("bit_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_load_handle);
		FOUT
		}
	if (strcmp ("global_bit_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bit_load_handle);
		FOUT
		}
	if (strcmp ("packet_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_load_handle);
		FOUT
		}
	if (strcmp ("global_packet_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_packet_sec_load_handle);
		FOUT
		}
	if (strcmp ("bit_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_load_handle);
		FOUT
		}
	if (strcmp ("global_bit_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bit_sec_load_handle);
		FOUT
		}
	if (strcmp ("packet_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_thru_handle);
		FOUT
		}
	if (strcmp ("global_packet_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_packet_thru_handle);
		FOUT
		}
	if (strcmp ("bit_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_thru_handle);
		FOUT
		}
	if (strcmp ("global_bit_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bit_thru_handle);
		FOUT
		}
	if (strcmp ("packet_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_thru_handle);
		FOUT
		}
	if (strcmp ("global_packet_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_packet_sec_thru_handle);
		FOUT
		}
	if (strcmp ("bit_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_thru_handle);
		FOUT
		}
	if (strcmp ("global_bit_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bit_sec_thru_handle);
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
	if (strcmp ("stat_handle1" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_handle1);
		FOUT
		}
	if (strcmp ("stat_handle2" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_handle2);
		FOUT
		}
	if (strcmp ("stat_handle3" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_handle3);
		FOUT
		}
	if (strcmp ("stat_handle4" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_handle4);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

