/* PROVENANCE: the reference's own process model utilities/oms/oms_packet_discarder.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m oms_packet_discarder -mod_dirs C:\Users\Docker\nlgen_pr
 * (22435 bytes, 665 lines as generated; sha256 e24b510dcad329eea803ab442e4873776f5f408bf001e29b3ad2fa0692c621b8).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_packet_discarder` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: oms_packet_discarder.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_packet_discarder_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA54 6B2AFA54 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Stream numbers coming in, and going out of the surrounding module.	*/
#define	OMS_PKT_DISCARD_INSTRM_0	0
#define	OMS_PKT_DISCARD_INSTRM_1	1
#define	OMS_PKT_DISCARD_OUTSTRM_0	0
#define	OMS_PKT_DISCARD_OUTSTRM_1	1
#define	OMS_PKT_DISCARD_BEGIN		-1
#define	OMS_PKT_DISCARD_END			-2

/* Transition macros.	*/
#define	NO_PKT_DROP		intrpt_type == OPC_INTRPT_STRM && pkt_discard_modeling == OPC_FALSE
#define	PKT_DROP		intrpt_type == OPC_INTRPT_STRM && pkt_discard_modeling == OPC_TRUE

/* Structure to hold information about packet discard patterns.	*/
/* The information input to the "Packet Discard Configuration"	*/
/* attribute is parsed in these data structure and placed in a	*/
/* time-ordered list.											*/
typedef struct
	{
	double		start_time;
	double		end_time;
	int			discard_count;
	} OmsT_Pkt_Discard_Info;


/* Function prototypes.	*/
static void		oms_pkt_discard_sv_init ();
static void		oms_pkt_discard_record_init (Objid packet_discard_comp_attr_objid);
static void		oms_pkt_discard_next_discard_schedule ();
static void		oms_pkt_discard_txn_data_rate_set (Objid my_objid);

/* Callback functions		*/
#if defined (__cplusplus)
extern "C" {
#endif

static	int		oms_pkt_discard_start_time_comp_proc (const void* pkt_discard_1_ptr, const void* pkt_discard_2_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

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
	List*	                  		pkt_discard_list_ptr                            ;	/* Stores information specified for each row in the  */
	                        		                                                	/* packet discard configuration attribute.           */
	Boolean	                		pkt_discard_modeling                            ;	/* Determines whether packet discards is being modeled or not  */
	int	                    		num_pkts_to_discard                             ;	/* Number of packets to discard for the current packet  */
	                        		                                                	/* discard time range.                                  */
	} oms_packet_discarder_state;

#define pkt_discard_list_ptr    		op_sv_ptr->pkt_discard_list_ptr
#define pkt_discard_modeling    		op_sv_ptr->pkt_discard_modeling
#define num_pkts_to_discard     		op_sv_ptr->num_pkts_to_discard

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_packet_discarder_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_packet_discarder_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_pkt_discard_sv_init ()
	{
	/** Initializes the state variable used for this model.	**/
	FIN (oms_pkt_discard_sv_init ());

	/* Create a list to store information specified for each row in	*/
	/* the packet discard configuration attribute.					*/
    pkt_discard_list_ptr = op_prg_list_create ();

	/* Reset the packet discard modeling flag. It will be set when	*/
	/* we have to model packet discards.							*/
	pkt_discard_modeling = OPC_FALSE;

	FOUT;
	}


static void
oms_pkt_discard_txn_data_rate_set (Objid my_objid)
	{
	int			i, transmitter_count;
	Objid		transmitter_objid;
	Objid		tx_comp_attr_objid;
	Objid		tx_channel_objid;

	/** Sets the data rate on the transmitters as infinity.	*/
	FIN (oms_pkt_discard_txn_data_rate_set ());

	/* Determine the number of connected clients by counting the 	*/
	/* number of connected receivers								*/
	transmitter_count = op_topo_assoc_count (my_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);

	for (i = 0; i < transmitter_count; i++)
		{
		transmitter_objid = op_topo_assoc (my_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, i);
		if (op_topo_assoc_count (transmitter_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) > 0)
			{
			op_ima_obj_attr_get (transmitter_objid, "channel", &tx_comp_attr_objid);
			tx_channel_objid = op_topo_child (tx_comp_attr_objid, OPC_OBJTYPE_PTTXCH, 0);
			op_ima_obj_attr_set (tx_channel_objid, "data rate", OPC_DBL_INFINITY);
			}
		}

	FOUT;
	}	


static void
oms_pkt_discard_record_init (Objid packet_discard_comp_attr_objid)
	{
	int			i, num_entries;
	Objid		pkt_discard_entry_objid;
	double		previous_start_time = OPC_DBL_UNDEF;
	Boolean		list_reordering_required;
	OmsT_Pkt_Discard_Info* pkt_discard_info_ptr;

	/** Updates information from different rows specified on the	**/
	/** surrounding object. A list time-ordered information record	**/
	/** is created to contain information on when and how many		**/
	/** packets to drop.											**/
	FIN (oms_pkt_discard_record_init (packet_discard_comp_attr_objid));

	/* Obtain the number of specifications provided for packet	*/
	/* discarding -- this is the count attribute of the			*/
	/* Packet Discarding Configuration" compound attribute.		*/
	num_entries = op_topo_child_count (packet_discard_comp_attr_objid, OPC_OBJTYPE_GENERIC);

	/* Loop through each specification and create information	*/
	/* elements that will need to be processed.					*/
	for (i = 0; i < num_entries; i++)
		{
		/* Allocate memory to store packet discard information.	*/
		pkt_discard_info_ptr = (OmsT_Pkt_Discard_Info *) op_prg_mem_alloc (sizeof (OmsT_Pkt_Discard_Info));

		/* Obtain the object identifier for each entry (i.e., row)	*/
		/* in the packet discard configuration table.				*/
		pkt_discard_entry_objid = op_topo_child (packet_discard_comp_attr_objid, OPC_OBJTYPE_GENERIC, i);
 
		/* Determine the time at which the specified object needs	*/
		/* to start and end discarding.								*/
		op_ima_obj_attr_get (pkt_discard_entry_objid, "Start Time", &(pkt_discard_info_ptr->start_time));
		op_ima_obj_attr_get (pkt_discard_entry_objid, "End Time", &(pkt_discard_info_ptr->end_time));

		/* Check if the end time is lower than the start time.	*/
		if (pkt_discard_info_ptr->end_time < pkt_discard_info_ptr->start_time)
			{
			/* Ignore this entry.	*/
			continue;
			}

		/* How many packets needs to be dropped during this time.	*/
		op_ima_obj_attr_get (pkt_discard_entry_objid, "Discard Count", &(pkt_discard_info_ptr->discard_count));

		/* Insert this record in the list of other packet discard	*/
		/* entries.													*/
		op_prg_list_insert (pkt_discard_list_ptr, pkt_discard_info_ptr, OPC_LISTPOS_TAIL);

		/* Check if we need to sort this list to get a time-ordered	*/
		/* packet discarding specification.							*/
		if (previous_start_time == OPC_DBL_UNDEF)
			{
			/* This is the first entry. */
			previous_start_time = pkt_discard_info_ptr->start_time;

			/* List re-ordering is not required yet.	*/
			list_reordering_required = OPC_FALSE;
			}
		else
			{
			if (pkt_discard_info_ptr->start_time < previous_start_time)
				{
				/* The input specification is not time-ordered. Set	*/
				/* a flag to indicate that time-ordering is needed.	*/
				list_reordering_required = OPC_TRUE;
				}
			}
		}

	/* Now that all the entries (i.e., number of rows) specified for the    */
	/* current controller node have been read, check if reordering of the   */
	/* packet discard table is required.									*/
	if (list_reordering_required == OPC_TRUE)
		{
		/* Sort the list in time order (so that while discarding packets,	*/
		/* we can safely assume that what is at the head of the list needs	*/
		/* to get executed.)												*/
        op_prg_list_sort (pkt_discard_list_ptr, oms_pkt_discard_start_time_comp_proc);
		}

	FOUT;
	}

static int
oms_pkt_discard_start_time_comp_proc (const void* pkt_discard_1_ptr, const void* pkt_discard_2_ptr)
	{
	OmsT_Pkt_Discard_Info* pkt_discard_a_ptr;
	OmsT_Pkt_Discard_Info* pkt_discard_b_ptr;
	
	/** Performs comparison between the two input arguments to provide		**/
	/** information necessary for sorting the lists maintained for keeping	**/
	/** packet discard action items in a start_time-ordered manner.			**/
	/** Compares the following three conditions to determine the location	**/
	/** of the elements w.r.t. each other:									**/
	/**  1) element should be placed closer to the headof the list,			**/
	/**  2) closer to the tail, or 											**/
	/**  3) no-op if the two elements are equal.							**/
	FIN (oms_pkt_discard_start_time_comp_proc (pkt_discard_1_ptr, pkt_discard_2_ptr));
	
	pkt_discard_a_ptr = (OmsT_Pkt_Discard_Info *) pkt_discard_1_ptr;
	pkt_discard_b_ptr = (OmsT_Pkt_Discard_Info *) pkt_discard_2_ptr;
 
	if (pkt_discard_a_ptr->start_time < pkt_discard_b_ptr->start_time)
		{
		/* Pointer 1 should be included closer to the head of the list. 	*/
		FRET (1);
		}
 
	else if (pkt_discard_a_ptr->start_time > pkt_discard_b_ptr->start_time)
		{
		/* Pointer 2 should be included closer to the head of the list. 	*/
		FRET (-1);
		}
 
	else /* pkt_discard_a_ptr->start_time == pkt_discard_b_ptr->start_time.	*/
		{
		FRET (0);
		}
	}

static void
oms_pkt_discard_next_discard_schedule ()
	{
	OmsT_Pkt_Discard_Info*		pkt_discard_info_ptr;

	/** Schedules the next packet drop cycle.	**/
	FIN (oms_pkt_discard_next_discard_schedule ());

	/* If there are any valid records for packet discard, schedule one.	*/
	if (op_prg_list_size (pkt_discard_list_ptr) > 0)
		{
		/* Remove the head of the list record.	*/
		pkt_discard_info_ptr = (OmsT_Pkt_Discard_Info *) op_prg_list_remove (pkt_discard_list_ptr, OPC_LISTPOS_HEAD);

		/* Set the number of packet to be discarded for this specification.	*/
		num_pkts_to_discard = pkt_discard_info_ptr->discard_count;

		/* Schedule the time at which packet discards should begin.	*/
		op_intrpt_schedule_self (pkt_discard_info_ptr->start_time, OMS_PKT_DISCARD_BEGIN);

		/* Schedule the time at which packet discards should end.	*/
		op_intrpt_schedule_self (pkt_discard_info_ptr->end_time, OMS_PKT_DISCARD_END);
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
	void oms_packet_discarder (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_packet_discarder_init (int * init_block_ptr);
	void _op_oms_packet_discarder_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_packet_discarder_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_packet_discarder_alloc (VosT_Obtype, int);
	void _op_oms_packet_discarder_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_packet_discarder (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_packet_discarder ());

		{
		/* Temporary Variables */
		Objid		my_objid;
		Objid		packet_discard_comp_attr_objid;
		Packet*		pkptr;
		int			intrpt_type = OPC_INT_UNDEF;
		int			intrpt_strm = OPC_INT_UNDEF;
		int			intrpt_code = OPC_INT_UNDEF;
		char		debug_string [128];
		
		/* End of Temporary Variables */


		FSM_ENTER ("oms_packet_discarder")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "oms_packet_discarder [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_packet_discarder [INIT enter execs]", state0_enter_exec)
				{
				/* Obtain the object identifier of the supporunding module	*/
				my_objid = op_id_self ();
				
				/* Check to see if this node is being used to model packet	*/
				/* discards.												*/
				op_ima_obj_attr_get (my_objid, "Packet Discard Modeling", &pkt_discard_modeling);
				
				/* Set the data rate of transmitters available on	*/
				/* the surrounding node model to have infinite data	*/
				/* rate -- this is required to model only one		*/
				/* transmission delay between the node sending		*/
				/* packet sot this node and the node to which this	*/
				/* node is sending packets.							*/
				oms_pkt_discard_txn_data_rate_set (my_objid);
				
				/* Perform further actions only if this node	*/
				/* is being used to model packet drop cases.	*/
				if (pkt_discard_modeling == OPC_TRUE)
					{
					/* Initialize state variables used in this model.	*/
					oms_pkt_discard_sv_init ();
				
					/* Obtain the object identifier of the packet discard	*/
					/* configuration specification compound attribute.		*/	
					op_ima_obj_attr_get (my_objid, "Packet Discard Configuration", &packet_discard_comp_attr_objid);
				
					/* Initialize the failure recovery handler package with the	*/
					/* information available at this node.						*/
					oms_pkt_discard_record_init (packet_discard_comp_attr_objid);
				
					/* Schedule the first packet drop event.	*/
					oms_pkt_discard_next_discard_schedule ();
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "oms_packet_discarder [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "INIT", "WAIT", "tr_0", "oms_packet_discarder [INIT -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "WAIT", state1_enter_exec, "oms_packet_discarder [WAIT enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"oms_packet_discarder")


			/** state (WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "WAIT", "oms_packet_discarder [WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("oms_packet_discarder [WAIT exit execs]", state1_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Obtain the stream on which the packet arrived.	*/
					intrpt_strm = op_intrpt_strm ();
					}
				else
					{
					/* Obtain the code for which the interrupt occured.	*/
					intrpt_code = op_intrpt_code ();
				
					if (intrpt_code == OMS_PKT_DISCARD_BEGIN)
						{
						/* Packet discarding should begin.	*/
						pkt_discard_modeling = OPC_TRUE;
						}
					else if (intrpt_code == OMS_PKT_DISCARD_END)
						{
						/* Packet discarding should begin.	*/
						pkt_discard_modeling = OPC_FALSE;
				
						/* Scehdule the next packet discard cycle.	*/
						oms_pkt_discard_next_discard_schedule ();
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("oms_packet_discarder [WAIT trans conditions]", state1_trans_conds)
			FSM_INIT_COND (PKT_DROP)
			FSM_TEST_COND (NO_PKT_DROP)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("WAIT")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "PKT_DROP", "", "WAIT", "DROP", "tr_2", "oms_packet_discarder [WAIT -> DROP : PKT_DROP / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "NO_PKT_DROP", "", "WAIT", "IDLE", "tr_4", "oms_packet_discarder [WAIT -> IDLE : NO_PKT_DROP / ]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, ;, "default", "", "WAIT", "WAIT", "tr_10", "oms_packet_discarder [WAIT -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (IDLE) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "IDLE", state2_enter_exec, "oms_packet_discarder [IDLE enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_packet_discarder [IDLE enter execs]", state2_enter_exec)
				{
				/* In this state, all packets are simply forwarded on	*/
				/* to the next link.									*/
				pkptr = op_pk_get (intrpt_strm);
				if (intrpt_strm == OMS_PKT_DISCARD_INSTRM_0)
					{
					op_pk_send (pkptr, OMS_PKT_DISCARD_OUTSTRM_1);
					}
				else
					{
					op_pk_send (pkptr, OMS_PKT_DISCARD_OUTSTRM_0);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (IDLE) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "IDLE", "oms_packet_discarder [IDLE exit execs]")


			/** state (IDLE) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "IDLE", "WAIT", "tr_5", "oms_packet_discarder [IDLE -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (DROP) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "DROP", state3_enter_exec, "oms_packet_discarder [DROP enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_packet_discarder [DROP enter execs]", state3_enter_exec)
				{
				/* In this state, all packets are simply dropped on	*/
				/* to the next link.								*/
				pkptr = op_pk_get (intrpt_strm);
				
				/* Discard this packet if all packets have been specified	*/
				/* to be discarded while in the packet drop time range OR	*/
				/* if the count of the number of packets to be discarded	*/
				/* is greater than zero.									*/
				if ((num_pkts_to_discard < 0) || (num_pkts_to_discard > 0))
					{
					if (op_prg_odb_ltrace_active ("oms_pkt_discard"))
						{
						sprintf (debug_string, "Dropping Packet ID " SIMC_PK_ID_FMT ".", op_pk_id (pkptr));
						op_prg_odb_print_major (debug_string, OPC_NIL);
						}
				
					/* Destroy the packet.	*/
					op_pk_destroy (pkptr);
				
					/* Decrement the number of packets tobe discarded counter.	*/
					num_pkts_to_discard--;
					}
				else
					{
					if (intrpt_strm == OMS_PKT_DISCARD_INSTRM_0)
						{
						op_pk_send (pkptr, OMS_PKT_DISCARD_OUTSTRM_1);
						}
					else
						{
						op_pk_send (pkptr, OMS_PKT_DISCARD_OUTSTRM_0);
						}	
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (DROP) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "DROP", "oms_packet_discarder [DROP exit execs]")


			/** state (DROP) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "DROP", "WAIT", "tr_3", "oms_packet_discarder [DROP -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_packet_discarder")
		}
	}




void
_op_oms_packet_discarder_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_packet_discarder_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_packet_discarder_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_packet_discarder_svar function. */
#undef pkt_discard_list_ptr
#undef pkt_discard_modeling
#undef num_pkts_to_discard

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_packet_discarder_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_packet_discarder_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_packet_discarder)",
		sizeof (oms_packet_discarder_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_packet_discarder_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_packet_discarder_state * ptr;
	FIN_MT (_op_oms_packet_discarder_alloc (obtype))

	ptr = (oms_packet_discarder_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_packet_discarder [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_packet_discarder_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_packet_discarder_state		*prs_ptr;

	FIN_MT (_op_oms_packet_discarder_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_packet_discarder_state *)gen_ptr;

	if (strcmp ("pkt_discard_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkt_discard_list_ptr);
		FOUT
		}
	if (strcmp ("pkt_discard_modeling" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkt_discard_modeling);
		FOUT
		}
	if (strcmp ("num_pkts_to_discard" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_pkts_to_discard);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

