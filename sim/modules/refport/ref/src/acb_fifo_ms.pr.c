/* PROVENANCE: the reference's own process model base/acb_fifo_ms.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m acb_fifo_ms -mod_dirs C:\Users\Docker\nlgen_pr
 * (20163 bytes, 641 lines as generated; sha256 f51a8da2d594c775af24072f1666cddc82e3b70c98d0174e6d04afe809b320d6).
 * The installation ships this model as a .pr.m only. Manifest row: model `acb_fifo_ms` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: acb_fifo_ms.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char acb_fifo_ms_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A67 6B2B1A67 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#define QUEUE_EMPTY     (op_q_empty ())
#define SVC_COMPLETION  op_intrpt_type () == OPC_INTRPT_SELF
#define ARRIVAL         op_intrpt_type () == OPC_INTRPT_STRM

#define STATUS_FREE		0
#define STATUS_BUSY		1

#define SERVERS_AVAILABLE (num_free_servers > 0)

#define PK_STATUS_WAITING	0.0
#define PK_STATUS_INSVC		1.0
#define PK_STATUS_DONESVC	2.0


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
	int*	                   		server_status_table                             ;
	SimT_Pk_Id*	            		server_pkid_table                               ;
	int	                    		num_servers                                     ;
	double	                 		service_rate                                    ;
	Objid	                  		own_id                                          ;
	int	                    		num_free_servers                                ;
	int	                    		num_waiting_pks                                 ;
	int	                    		strict_fifo                                     ;
	} acb_fifo_ms_state;

#define server_status_table     		op_sv_ptr->server_status_table
#define server_pkid_table       		op_sv_ptr->server_pkid_table
#define num_servers             		op_sv_ptr->num_servers
#define service_rate            		op_sv_ptr->service_rate
#define own_id                  		op_sv_ptr->own_id
#define num_free_servers        		op_sv_ptr->num_free_servers
#define num_waiting_pks         		op_sv_ptr->num_waiting_pks
#define strict_fifo             		op_sv_ptr->strict_fifo

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	acb_fifo_ms_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((acb_fifo_ms_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* No Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ };
#endif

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
	void acb_fifo_ms (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_acb_fifo_ms_init (int * init_block_ptr);
	void _op_acb_fifo_ms_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_acb_fifo_ms_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_acb_fifo_ms_alloc (VosT_Obtype, int);
	void _op_acb_fifo_ms_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
acb_fifo_ms (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (acb_fifo_ms ());

		{
		/* Temporary Variables */
		Packet*         pkptr;
		OpT_Packet_Size             pk_len;
		double          pk_svc_time;
		int             insert_ok;
		int				i, j, k;
		int				num_pks;        		
		int				server_index;
		/* End of Temporary Variables */


		FSM_ENTER ("acb_fifo_ms")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "acb_fifo_ms [init enter execs]")
				FSM_PROFILE_SECTION_IN ("acb_fifo_ms [init enter execs]", state0_enter_exec)
				{
				/* get queue module's own object id */
				own_id = op_id_self ();
				
				/* determine number of servers (test for legal value) */
				op_ima_obj_attr_get (own_id, "num_servers", &num_servers);
				if (num_servers < 1) 
					num_servers = 1;
				
				/* get assigned value of server processing rate */
				op_ima_obj_attr_get (own_id, "service_rate", &service_rate);
				
				/* see if queue is configured as a strict multi-server */
				/* fifo or simply a fcfs fifo. */
				op_ima_obj_attr_get (own_id, "strict_fifo", &strict_fifo);
				
				/* allocate a table of status flags - one entry per server */
				server_status_table = (int*) op_prg_mem_alloc (sizeof (int) * num_servers);
				
				/* also allocate and init a table mapping servers */
				/* to the id's of the packets they are serving */
				server_pkid_table = (SimT_Pk_Id*) op_prg_mem_alloc (sizeof (SimT_Pk_Id) * num_servers);
				for (i = 0; i < num_servers; i++)
					server_pkid_table [i] = -1;
				
				/* initially all servers are free */
				for (i = 0; i < num_servers; i++)
					server_status_table [i] = STATUS_FREE;
				
				/* init the number of free servers */
				num_free_servers = num_servers;
				
				/*init the number of waiting pks */
				num_waiting_pks = 0;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "acb_fifo_ms [init exit execs]")


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("acb_fifo_ms [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ARRIVAL", "", "init", "arrival", "tr_1", "acb_fifo_ms [init -> arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "init", "idle", "tr_2", "acb_fifo_ms [init -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "arrival", state1_enter_exec, "acb_fifo_ms [arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("acb_fifo_ms [arrival enter execs]", state1_enter_exec)
				{
				
				/* acquire the arriving packet */
				/* multiple arriving streams are supported. */
				pkptr = op_pk_get (op_intrpt_strm ());
				
				/* new packets are stamped to */
				/* indicate the packet is waiting for service. */
				op_pk_priority_set (pkptr, PK_STATUS_WAITING);
				
				/* attempt to enqueue the packet at tail of subqueue 0 */
				if (op_subq_pk_insert (0, pkptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
				    {
				    /* the inserton failed (due to to a full queue) */
				    /* deallocate the packet */
				    op_pk_destroy (pkptr);
				
					/* set flag indicating insertion failed */
					/* this flag is used to determine transition */
					/* out of this state */
				    insert_ok = 0;
				    }
				else{
					/* insertion was successful */
				    insert_ok = 1;
				
					/* increase the number of waiting packets */
					/* which are not currently in service */
					num_waiting_pks++;
				    }
				
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "arrival", "acb_fifo_ms [arrival exit execs]")


			/** state (arrival) transition processing **/
			FSM_PROFILE_SECTION_IN ("acb_fifo_ms [arrival trans conditions]", state1_trans_conds)
			FSM_INIT_COND (SERVERS_AVAILABLE && insert_ok)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("arrival")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "SERVERS_AVAILABLE && insert_ok", "", "arrival", "svc_start", "tr_3", "acb_fifo_ms [arrival -> svc_start : SERVERS_AVAILABLE && insert_ok / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "arrival", "idle", "tr_4", "acb_fifo_ms [arrival -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "idle", state2_enter_exec, "acb_fifo_ms [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"acb_fifo_ms")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "idle", "acb_fifo_ms [idle exit execs]")


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("acb_fifo_ms [idle trans conditions]", state2_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_TEST_COND (SVC_COMPLETION)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ARRIVAL", "", "idle", "arrival", "tr_5", "acb_fifo_ms [idle -> arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "SVC_COMPLETION", "", "idle", "svc_compl", "tr_6", "acb_fifo_ms [idle -> svc_compl : SVC_COMPLETION / ]")
				}
				/*---------------------------------------------------------*/



			/** state (svc_start) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "svc_start", state3_enter_exec, "acb_fifo_ms [svc_start enter execs]")
				FSM_PROFILE_SECTION_IN ("acb_fifo_ms [svc_start enter execs]", state3_enter_exec)
				{
				/* find the first packet which is waiting for service */
				/* these packets are stamped with appropriate prioririty */
				num_pks = op_subq_stat (0, OPC_QSTAT_PKSIZE);
				for (i = 0; i < num_pks; i++)
					{
					pkptr = op_subq_pk_access (0, i);
					if (op_pk_priority_get (pkptr) == PK_STATUS_WAITING)
						break;		
					}
				
				/* determine the packet's length (in bits) */
				pk_len = op_pk_total_size_get (pkptr);
				
				/* determine the time required to complete */
				/* service of the packet */
				pk_svc_time = (double) pk_len / service_rate;
				
				/* once a packet begins service its priority level is */
				/* changed to reflect this */
				op_pk_priority_set (pkptr, PK_STATUS_INSVC);
				
				/* find a free server to process the packet */
				for (i = 0; i < num_servers; i++)
					{
					if (server_status_table [i] == STATUS_FREE)
						{
						/* schedule an interrupt for this server */
						/* at the time where service ends. */
						op_intrpt_schedule_self (op_sim_time () + pk_svc_time, i);
				
						/* the server is now busy. */
						server_status_table [i] = STATUS_BUSY;
				
						/* reduce the number of free servers */
						num_free_servers--;
				
						/* decrease the number of waiting packets */
						num_waiting_pks--;
				
						/* establish a corespondence between the server */
						/* and the packet which it is serving */
						server_pkid_table [i] = op_pk_id (pkptr);
				
						/* stop search for free server */
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (svc_start) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "svc_start", "acb_fifo_ms [svc_start exit execs]")


			/** state (svc_start) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "svc_start", "idle", "tr_7", "acb_fifo_ms [svc_start -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (svc_compl) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "svc_compl", state4_enter_exec, "acb_fifo_ms [svc_compl enter execs]")
				FSM_PROFILE_SECTION_IN ("acb_fifo_ms [svc_compl enter execs]", state4_enter_exec)
				{
				/* Determine which server is completing service. */
				/* This is passed as the code associated with */
				/* the service completion interrupt. */
				server_index = op_intrpt_code ();
				
				/* find the packet which was being served */
				num_pks = op_subq_stat (0, OPC_QSTAT_PKSIZE);
				for (i = 0; i < num_pks; i++)
					{
					pkptr = op_subq_pk_access (0, i);
					if (op_pk_id (pkptr) == server_pkid_table [server_index])
						{
						/* the packet completing service is number 'i' */
				
						/* server is free again. */
						server_status_table [server_index] = STATUS_FREE;
						num_free_servers++;
				
						/* if this is not the first packet in the subqueue */
						/* then pulling it out would, in a strict sense, not */
						/* model a fifo. Two methodologies are supported here: */
						/* the "strict" methodolgy accurately maintains fifo */
						/* discipline; the second maintains only a first-come- */
						/* first-serve discipline with service completion times */
						/* not necessarily tracking the order of service start times. */
						if (!strict_fifo)
							{
							/* remove it from the queue */
							pkptr = op_subq_pk_remove (0, i);
				
							/* forward the packet on stream 0, */
							/* causing an immediate interrupt at dest. */
							op_pk_send_forced (pkptr, 0);
							}
						else{
							if (i == 0)
								{
								/* all contiguous packets which have completed service */
								/* and are at the head of the queue may be removed and */
								/* forwarded.  Count how many such packets there are. */
								for (j = 1; j < num_pks; j++)
									{
									pkptr = op_subq_pk_access (0, j);
									if (op_pk_priority_get (pkptr) != PK_STATUS_DONESVC)
										break;
									}
								
								/* the number of packets to be pulled is 'j' */
								/* send all but the last one quietly */
								for (k = 0; k < j - 1; k++)
									{
									/* pull the head off from the queue and send it quietly */	
									pkptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
									op_pk_send_quiet (pkptr, 0);
									}
								
								/* send the last one forced, to cause an interrupt */
								pkptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
								op_pk_send_forced (pkptr, 0);
								}
							else{
								/* the service of this packet can be considered complete */
								/* but the packet can not be forwarded until ones ahead */
								/* of it are completely serviced as well.  The packet is */
								/* tagged as 'blocked' by setting its priority to -1.0 */
				         		op_pk_priority_set (pkptr, PK_STATUS_DONESVC); 
								}
				        	}
				
						/* stop the search */
						break;
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (svc_compl) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "svc_compl", "acb_fifo_ms [svc_compl exit execs]")


			/** state (svc_compl) transition processing **/
			FSM_PROFILE_SECTION_IN ("acb_fifo_ms [svc_compl trans conditions]", state4_trans_conds)
			FSM_INIT_COND (num_waiting_pks > 0)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("svc_compl")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "num_waiting_pks > 0", "", "svc_compl", "svc_start", "tr_8", "acb_fifo_ms [svc_compl -> svc_start : num_waiting_pks > 0 / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "svc_compl", "idle", "tr_9", "acb_fifo_ms [svc_compl -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"acb_fifo_ms")
		}
	}




void
_op_acb_fifo_ms_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_acb_fifo_ms_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		int a;
		
		printf ("					configuration:\n");
		printf ("						discipline: %s\n", (strict_fifo) ? "strict fifo" : "fcfs");
		printf ("						# servers:	%d\n", num_servers);
		printf ("						svc rate:	%g\n", service_rate);
		printf ("\n");
		
		printf ("					Server Table\n");
		for (a = 0; a < num_servers; a++)
			{
			if (server_status_table [a] == STATUS_FREE)
				printf ("				%d) FREE\n", a);
			else{
				printf ("				%d) BUSY, servicing pk (" SIMC_PK_ID_FMT ")\n", 
					a, server_pkid_table [a]);
				}
			}
		printf ("\n");
		printf ("					num free servers:	%d\n", num_free_servers);
		printf ("					num waiting pks:  	%d\n", num_waiting_pks);
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_acb_fifo_ms_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_acb_fifo_ms_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_acb_fifo_ms_svar function. */
#undef server_status_table
#undef server_pkid_table
#undef num_servers
#undef service_rate
#undef own_id
#undef num_free_servers
#undef num_waiting_pks
#undef strict_fifo

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_acb_fifo_ms_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_acb_fifo_ms_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (acb_fifo_ms)",
		sizeof (acb_fifo_ms_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_acb_fifo_ms_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	acb_fifo_ms_state * ptr;
	FIN_MT (_op_acb_fifo_ms_alloc (obtype))

	ptr = (acb_fifo_ms_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "acb_fifo_ms [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_acb_fifo_ms_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	acb_fifo_ms_state		*prs_ptr;

	FIN_MT (_op_acb_fifo_ms_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (acb_fifo_ms_state *)gen_ptr;

	if (strcmp ("server_status_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_status_table);
		FOUT
		}
	if (strcmp ("server_pkid_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_pkid_table);
		FOUT
		}
	if (strcmp ("num_servers" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_servers);
		FOUT
		}
	if (strcmp ("service_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->service_rate);
		FOUT
		}
	if (strcmp ("own_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_id);
		FOUT
		}
	if (strcmp ("num_free_servers" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_free_servers);
		FOUT
		}
	if (strcmp ("num_waiting_pks" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_waiting_pks);
		FOUT
		}
	if (strcmp ("strict_fifo" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strict_fifo);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

