/* PROVENANCE: the reference's own process model utilities/oms/oms_buffer_pool_demo.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m oms_buffer_pool_demo -mod_dirs C:\Users\Docker\nlgen_pr
 * (23256 bytes, 734 lines as generated; sha256 d69fc4393624fb1e58c98e3dd89fa3595cdf3c3bdcfd6c87f9f4d7a6337a228c).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_buffer_pool_demo` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: oms_buffer_pool_demo.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_buffer_pool_demo_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA53 6B2AFA53 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "oms_buffer_pk.h"

/* special self-interrupt code */
#define OBDC_TERMINATE	-1

/* Transition conditions */
/* intrpt_type is set in the exit executive of the state */
#define INCOMING_PACKET (intrpt_type == OPC_INTRPT_STRM)
#define TIMER_EXPIRED	((intrpt_type == OPC_INTRPT_SELF) \
					&&   (intrpt_code >= 0))
#define TERMINATE		((intrpt_type == OPC_INTRPT_SELF) \
					&&	 (intrpt_code == OBDC_TERMINATE))
/* structure used for insertion testing */
typedef struct ObdT_Criteria
	{
	OpT_Packet_Size	max_packet_size;
	int	max_prio_size;
	} ObdT_Criteria;

/* Transition executives */
static void create_buffer_pool (void);
static void enqueue (void);
static void process_next (void);
static void process_next_core (OmsT_Buffer_Handle buffer_handle, int index);
static void flush_buffer_pool (void);
static void delete_buffer_pool (void);

/* insertion criterion routine */
static OmsT_Buffer_Insert small_packets_first (OmsT_Buffer_Handle buffer,
	void * insert_pkptr, void * existing_pkptr, 
	double existing_time, void * insert_data_ptr);

/* Flush proc */
static Boolean flush_packet (void * pkptr, double insert_time, 
	void * user_data_ptr);

/* Delete proc */
static void delete_packet (void * pkptr);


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
	OmsT_Buffer_Pool_Handle			buffer_pool                                     ;
	ObdT_Criteria	          		criteria_info                                   ;
	int	                    		processing_rate                                 ;
	int	                    		intrpt_type                                     ;	/* To prevent multiple invocations of op_intrpt_type () in outgoing transitions for wait state  */
	Objid	                  		proc_id                                         ;
	int	                    		intrpt_code                                     ;
	} oms_buffer_pool_demo_state;

#define buffer_pool             		op_sv_ptr->buffer_pool
#define criteria_info           		op_sv_ptr->criteria_info
#define processing_rate         		op_sv_ptr->processing_rate
#define intrpt_type             		op_sv_ptr->intrpt_type
#define proc_id                 		op_sv_ptr->proc_id
#define intrpt_code             		op_sv_ptr->intrpt_code

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_buffer_pool_demo_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_buffer_pool_demo_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
create_buffer_pool (void)
	{
	OmsT_Buffer_Stats	stat_array;
	OmsT_Buffer_Create	status;
	double				buffer_size;
	int					num_streams, i;
	int *				processing_ptr;
	char				buffer_name [40];

	/** Retrieve necessary information to create an OMS buffer pool 	**/
	/** then one buffer per input stream.							**/
	FIN (create_buffer_pool (void));
	
	num_streams = op_topo_assoc_count (proc_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);
	if (num_streams == 0)
		{
		op_sim_end ("oms_buffer_pool_demo needs at least one incoming stream", 
			"", "", "");
		}
	
	/* Retrieve stat handles and prepare stat info	*/
	/* for buffer pool creation							*/
	stat_array [OmsC_Buffer_Stat_Overflows].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Overflows].shandle =
		op_stat_reg ("Packets Dropped", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Free_Size_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Free_Size_Bytes].shandle =
		op_stat_reg ("Bytes Available", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Free_Size_Packets].used = OPC_FALSE;
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Bytes].shandle =
		op_stat_reg ("Bytes Used", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Packets].shandle =
		op_stat_reg ("Packets Used", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Packets].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Incoming_Bytes].shandle =
		op_stat_reg ("Bytes Received", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Incoming_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Incoming_Packets].shandle =
		op_stat_reg ("Packets Received", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Incoming_Packets].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Queuing_Delay].shandle =
		op_stat_reg ("Queuing Delay", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_array [OmsC_Buffer_Stat_Queuing_Delay].used = OPC_TRUE;

	op_ima_obj_attr_get (proc_id, "Buffer Size", &buffer_size);
	buffer_pool = oms_buffer_pk_pool_create (buffer_size,
		OmsC_Buffer_Infinite, 
		(OmsT_Buffer_Insertion_Criteria_Proc)small_packets_first,
		&stat_array, "the pool", OPC_NIL, &status);
	if (buffer_pool == OPC_NIL)
		{
		switch (status)
			{
			case OmsC_Buffer_Create_Invalid_Byte_Size:
				{
				char error_msg [100];
			
				sprintf (error_msg,
					"Unable to create oms buffer pool because %g is not a valid data size",
					buffer_size);
				op_sim_message (error_msg, "");
				break;
				}
		   	case OmsC_Buffer_Create_Invalid_Packet_Size:
				/* Won't happen */
				break;
			case OmsC_Buffer_Create_Memory_Alloc_Failed:
			op_sim_message ("Unable to create oms buffer pool due to memory allocation failure", "");
				break;
			}
		op_sim_end ("Unable to continue without oms buffer pool", "","","");
		}

	/* Create a buffer in the set for each input stream */
	/* All of these will only used the bits statistics */
	stat_array [OmsC_Buffer_Stat_Overflows].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Free_Size_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Free_Size_Packets].used = OPC_FALSE;
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Buffer_Size_Packets].used = OPC_FALSE;
	stat_array [OmsC_Buffer_Stat_Incoming_Bytes].used = OPC_TRUE;
	stat_array [OmsC_Buffer_Stat_Incoming_Packets].used = OPC_FALSE;
	stat_array [OmsC_Buffer_Stat_Queuing_Delay].used = OPC_TRUE;
	
	for (i = 0; i < num_streams; ++i)
		{
		/* Dimensioned stats up to 32 */
		if (i < 32)
			{
			stat_array [OmsC_Buffer_Stat_Free_Size_Bytes].shandle =
				op_stat_reg ("Strm Bytes Available", i, OPC_STAT_LOCAL);
			stat_array [OmsC_Buffer_Stat_Buffer_Size_Bytes].shandle =
				op_stat_reg ("Strm Bytes Used", i, OPC_STAT_LOCAL);
			stat_array [OmsC_Buffer_Stat_Incoming_Bytes].shandle =
				op_stat_reg ("Strm Bytes Received", i, OPC_STAT_LOCAL);
			stat_array [OmsC_Buffer_Stat_Queuing_Delay].shandle =
				op_stat_reg ("Strm Queuing Delay", i, OPC_STAT_LOCAL);
			}
		else
			{
			/* no stats if more streams than that */
			stat_array [OmsC_Buffer_Stat_Free_Size_Bytes].used = OPC_FALSE;
			stat_array [OmsC_Buffer_Stat_Buffer_Size_Bytes].used = OPC_FALSE;
			stat_array [OmsC_Buffer_Stat_Incoming_Bytes].used = OPC_FALSE;
			stat_array [OmsC_Buffer_Stat_Queuing_Delay].used = OPC_FALSE;
			}
		
		/* Keep track of buffer processing using a variable stored in	*/
		/* each buffer.													*/
		processing_ptr = (int *)op_prg_mem_alloc (sizeof (int));
		*processing_ptr = OPC_FALSE;
		sprintf (buffer_name, "buffer #%d", i);
		/* Each buffer is allowed to use at most 50% of the shared space */
		oms_buffer_pk_create (buffer_pool, buffer_size / 2,
			OmsC_Buffer_Parent_Limit, oms_buffer_pool_criteria_proc,
			&stat_array, buffer_name, processing_ptr, &status, OPC_NIL);
		}
 
	FOUT;
	}

static OmsT_Buffer_Insert 
small_packets_first (OmsT_Buffer_Handle buffer, void * insert_pkptr_v,
	void * existing_pkptr_v, double existing_time, void * insert_data_ptr)
	{
	ObdT_Criteria *	criteria_ptr = (ObdT_Criteria *)insert_data_ptr;
	OpT_Packet_Size		insert_pksize;
	OpT_Packet_Size		existing_pksize;
	Packet *	insert_pkptr = (Packet *)insert_pkptr_v;
	Packet *	existing_pkptr = (Packet *)existing_pkptr_v;
	
	FIN (small_packets_first (buffer, insert_pkptr, existing_pkptr, 
		existing_time, insert_data_ptr));
	
	insert_pksize = op_pk_total_size_get (insert_pkptr);
	if (insert_pksize > criteria_ptr->max_packet_size)
		{
		/* Past the allowed limit, drop it */
		FRET (OmsC_Buffer_Insert_Ignore_Packet);
		}
	
	if (insert_pksize > criteria_ptr->max_prio_size)
		{
		/* "big" packet, just put at the end of the queue */
		FRET (OmsC_Buffer_Insert_After);
		}
	
	if (existing_pkptr == OPC_NIL)
		{
		/* empty queue */
		FRET (OmsC_Buffer_Insert_Before);
		}
	
	existing_pksize = op_pk_total_size_get (existing_pkptr);
	if (existing_pksize <= criteria_ptr->max_prio_size)
		{
		/* Both are "small" packets, append after the existing one */
		FRET (OmsC_Buffer_Insert_After);
		}
	
	/* Existing is "big", insert is "small", keep moving */
	FRET (OmsC_Buffer_Insert_Continue);
	}


static void 
enqueue (void)
	{
	OmsT_Buffer_Enqueue	enqueue_result;
	OmsT_Buffer_Handle	buffer_handle;
	char	msg1 [100], msg2 [100];
	Packet *	pkptr;
	int strm_index;
	int * processing_ptr;
	
	/** A packet has been received, try to enqueue it in the appropriate buffer **/
	FIN (enqueue ());
	
	strm_index = op_intrpt_strm ();
	pkptr = op_pk_get (strm_index);
	buffer_handle = oms_buffer_pool_buffer_get (buffer_pool, strm_index);
	enqueue_result = oms_buffer_enqueue (buffer_handle, pkptr, &criteria_info, op_sim_time ());
	
	switch (enqueue_result)
		{	
		case OmsC_Buffer_Enqueue_Success:
			/* fine */
			break;
		case OmsC_Buffer_Enqueue_Bytes_Overflow:
			sprintf (msg1, "Packet " SIMC_PK_ID_FMT " not queued to queue #%d", 
				op_pk_id (pkptr), strm_index);
			sprintf (msg2, " Packet size (" OPC_PACKET_SIZE_FMT ") larger than free space (%g)",
				op_pk_total_size_get (pkptr), 
				oms_buffer_pool_free_bytes_get (buffer_pool));
			op_sim_message (msg1, msg2);
			
			/* Strange machine: when running out of space, flush everything */
			op_sim_message ("Flushing oms buffer pool", "");
			flush_buffer_pool();
			FOUT;
		case OmsC_Buffer_Enqueue_Packets_Overflow:
			/* won't happen, no packet limit */
			break;
		case OmsC_Buffer_Enqueue_Insert_Criteria_Ignore:
			/* Packet was too big */
			sprintf (msg1, "Packet " SIMC_PK_ID_FMT " not queued to queue #%d", 
				op_pk_id (pkptr), strm_index);
			sprintf (msg2, " Packet size (" OPC_PACKET_SIZE_FMT ") larger than maximum allowed (" OPC_PACKET_SIZE_FMT ")",
				op_pk_total_size_get (pkptr), criteria_info.max_packet_size);
			op_sim_message (msg1, msg2);
			FOUT;
		case OmsC_Buffer_Enqueue_Null_Packet:
			op_sim_message ("OMS buffer enqueue failed because of NULL packet ptr", "");
			FOUT;
		case OmsC_Buffer_Enqueue_Null_Handle:
			/* null buffer, shouldn't happen */
			break;
		}
	
	/* If no packet processing is going on, start it */
	processing_ptr = (int *)oms_buffer_user_data_get (buffer_handle);
	if (*processing_ptr == OPC_FALSE)
		process_next_core (buffer_handle, strm_index);
	
	FOUT;
	}

static void 
process_next_core (OmsT_Buffer_Handle buffer_handle, int index)
	{
	Packet *	pkptr;
	int *		processing_ptr;
	
	/** Dequeue and process head of buffer, if any	**/
	FIN (process_next_core (buffer_handle, index));
	
	processing_ptr = (int *)oms_buffer_user_data_get (buffer_handle);
	pkptr = (Packet *)oms_buffer_dequeue (buffer_handle, OmsC_Buffer_Position_Head, op_sim_time());
	if (pkptr != OPC_NIL)
		{
		/* Simulate some processing of the data using the	*/
		/* specified rate.									*/
		double	processing_delay;
		
		processing_delay = ((double)op_pk_total_size_get (pkptr))/processing_rate;
		*processing_ptr = OPC_TRUE;
		op_pk_destroy (pkptr);
		op_intrpt_schedule_self (op_sim_time () + processing_delay, index);
		}
	else
		*processing_ptr = OPC_FALSE;
	
	FOUT;
	}

static void 
process_next (void)
	{
	OmsT_Buffer_Handle	buffer_handle;
	int index;
	
	/** Some buffer is done with its processing, dequeue next packet for processing **/
	FIN (process_next ());
	
	index = op_intrpt_code ();
	buffer_handle = oms_buffer_pool_buffer_get (buffer_pool, index);
	process_next_core (buffer_handle, index);
	
	FOUT;
	}

static Boolean
flush_packet (void * pkptr_v, double insert_time, void * data_ptr)
	{
	double	* current_time = (double *)data_ptr;
	Packet *	pkptr = (Packet *)pkptr_v;

	/** Any packet that has been in the buffer for more than 1 second	**/
	/** is destroyed.													**/
	/** The current time is passed via data_ptr.						**/
	FIN (flush_packet (pkptr, insert_time, data_ptr));

	if (*current_time - insert_time >= 1.0)
		{
		/* User is responsible for destroying packets	*/
		op_pk_destroy (pkptr);
		FRET (OPC_TRUE);
		}

	FRET (OPC_FALSE);
	}


static void 
flush_buffer_pool (void)
	{
	double	current_time;

	/** Clear the buffer pool of packets that have been there for 	**/
	/** more than 1 second.											**/
	FIN (flush_buffer_pool ());

	current_time = op_sim_time ();
	
	oms_buffer_pool_flush (buffer_pool, 
		(OmsT_Buffer_Element_Flush_Proc)flush_packet, &current_time);
		
	FOUT;
	}

static void 
delete_packet (void * pkptr)
	{
	Packet*   pk_ptr;
	
	/** Invoked whenever a packet needs to be deleted	**/
	/** when the queue is flushed or deleted.			**/
	FIN (delete_packet (pkptr));
	
	pk_ptr = (Packet*) pkptr;
	
	op_pk_destroy (pk_ptr);
	
	FOUT;
	}

static void 
delete_buffer_pool (void)
	{
	int *	data_ptr;
	OmsT_Buffer_Handle	buffer_handle;
	
	/** Delete the OMS buffer, writing out what was lost **/
	FIN (delete_buffer_pool ());
	
	op_sim_message ("Deleting buffer pool", "");
	
	/* To be clean, make sure to destroy each buffer individually to	*/
	/* be able to destroy the associated memory */
	while (oms_buffer_pool_num_packets_get (buffer_pool) > 0)
		{
		buffer_handle = oms_buffer_pool_buffer_get (buffer_pool, 0);
		data_ptr = (int *)oms_buffer_destroy (buffer_handle);
		op_prg_mem_free (data_ptr);
		}
	
	oms_buffer_pool_destroy (buffer_pool);
	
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
	void oms_buffer_pool_demo (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_buffer_pool_demo_init (int * init_block_ptr);
	void _op_oms_buffer_pool_demo_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_buffer_pool_demo_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_buffer_pool_demo_alloc (VosT_Obtype, int);
	void _op_oms_buffer_pool_demo_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_buffer_pool_demo (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_buffer_pool_demo ());

		{


		FSM_ENTER ("oms_buffer_pool_demo")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "oms_buffer_pool_demo [init enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_buffer_pool_demo [init enter execs]", state0_enter_exec)
				{
				proc_id = op_id_self ();
				
				op_ima_obj_attr_get (proc_id, "Maximum Allowed Packet Size",
					&(criteria_info.max_packet_size));
				op_ima_obj_attr_get (proc_id, "Packet Priority Size",
					&(criteria_info.max_prio_size));
				op_ima_obj_attr_get (proc_id, "Byte Processing Rate",
					&processing_rate);
				
				/* destroy buffer set at specified time */
				{
				double	destroy_time;
				
				op_ima_obj_attr_get (proc_id, "Destruction Time", 
					&destroy_time);
				if (destroy_time > 0.0)
					op_intrpt_schedule_self (destroy_time, OBDC_TERMINATE);
				}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "oms_buffer_pool_demo [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, create_buffer_pool();, "default", "create_buffer_pool()", "init", "wait", "tr_1", "oms_buffer_pool_demo [init -> wait : default / create_buffer_pool()]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "oms_buffer_pool_demo [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"oms_buffer_pool_demo")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "oms_buffer_pool_demo [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("oms_buffer_pool_demo [wait exit execs]", state1_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_SELF)
					intrpt_code = op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("oms_buffer_pool_demo [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (INCOMING_PACKET)
			FSM_TEST_COND (TIMER_EXPIRED)
			FSM_TEST_COND (TERMINATE)
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, enqueue();, "INCOMING_PACKET", "enqueue()", "wait", "wait", "tr_2", "oms_buffer_pool_demo [wait -> wait : INCOMING_PACKET / enqueue()]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, process_next();, "TIMER_EXPIRED", "process_next()", "wait", "wait", "tr_4", "oms_buffer_pool_demo [wait -> wait : TIMER_EXPIRED / process_next()]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, delete_buffer_pool();, "TERMINATE", "delete_buffer_pool()", "wait", "end", "tr_7", "oms_buffer_pool_demo [wait -> end : TERMINATE / delete_buffer_pool()]")
				}
				/*---------------------------------------------------------*/



			/** state (end) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "end", state2_enter_exec, "oms_buffer_pool_demo [end enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"oms_buffer_pool_demo")


			/** state (end) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "end", "oms_buffer_pool_demo [end exit execs]")


			/** state (end) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "end", "end", "tr_11", "oms_buffer_pool_demo [end -> end : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_buffer_pool_demo")
		}
	}




void
_op_oms_buffer_pool_demo_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_buffer_pool_demo_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_buffer_pool_demo_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_buffer_pool_demo_svar function. */
#undef buffer_pool
#undef criteria_info
#undef processing_rate
#undef intrpt_type
#undef proc_id
#undef intrpt_code

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_buffer_pool_demo_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_buffer_pool_demo_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_buffer_pool_demo)",
		sizeof (oms_buffer_pool_demo_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_buffer_pool_demo_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_buffer_pool_demo_state * ptr;
	FIN_MT (_op_oms_buffer_pool_demo_alloc (obtype))

	ptr = (oms_buffer_pool_demo_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_buffer_pool_demo [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_buffer_pool_demo_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_buffer_pool_demo_state		*prs_ptr;

	FIN_MT (_op_oms_buffer_pool_demo_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_buffer_pool_demo_state *)gen_ptr;

	if (strcmp ("buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->buffer_pool);
		FOUT
		}
	if (strcmp ("criteria_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->criteria_info);
		FOUT
		}
	if (strcmp ("processing_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->processing_rate);
		FOUT
		}
	if (strcmp ("intrpt_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_type);
		FOUT
		}
	if (strcmp ("proc_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_id);
		FOUT
		}
	if (strcmp ("intrpt_code" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_code);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

