/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_sscop_support.ex.c (19645 bytes, 631 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_sscop_support.ex.c				*/
/* Support functions for SSCOP Process	*/


/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/
#include <opnet.h>
#include <stdarg.h>
#include <string.h>
#include <ams_sscop_defs.h>

/** Pmohandles for PDU params that could have a high **/
/** frequency of being allocated and freed			 **/
static Pmohandle	ams_sscop_sd_pdu_params_pmh;
static Pmohandle	ams_sscop_poll_pdu_params_pmh;
static Pmohandle	ams_sscop_stat_pdu_params_pmh;
static Pmohandle	ams_sscop_ustat_pdu_params_pmh;

/* Macro definition for string handling.			*/                       
#define AMSC_STRING_COPY_INSERT(str, contents, list)                            \
    {                                                                           \
    str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));   \
    strcpy (str, contents);                                                     \
    op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                           \
    } 

static void ams_sscop_sup_fatal_error (const char msg_str1 [80], const char msg_str2 [80]);

void
ams_sscop_sup_init (void)
	{
	static	Boolean		sup_initialized = OPC_FALSE;

	/** Procedure handles intialization of notification logs	**/
	/** pool memory handles and other simulation attributes		**/
	FIN (ams_sscop_sup_init (void))

	/* Check initialization status befor proceeding				*/
	if (sup_initialized == OPC_TRUE)
		{
		FOUT;
		}

	/* If not initialized yet, will be done now					*/
	sup_initialized = OPC_TRUE;

	/** Set the print proc for the PDU parameters				*/
	op_pk_format_print_proc_set ("ams_sscop_pdu", "PDU Parameters", 
									ams_sscop_sup_pdu_params_print_proc);

	/** Intialiation of pool memory objects.					*/
	ams_sscop_sd_pdu_params_pmh		= op_prg_pmo_define ("SSCOP SD PDU Parameters Field", 
											sizeof (AmsT_SSCOP_SD_Pdu_Params), 100);
	ams_sscop_poll_pdu_params_pmh	= op_prg_pmo_define ("SSCOP POLL PDU Parameters Field", 
											sizeof (AmsT_SSCOP_POLL_Pdu_Params), 100);
	ams_sscop_stat_pdu_params_pmh	= op_prg_pmo_define ("SSCOP STAT PDU Parameters Field", 
											sizeof (AmsT_SSCOP_STAT_Pdu_Params), 100);
	ams_sscop_ustat_pdu_params_pmh	= op_prg_pmo_define ("SSCOP USTAT PDU Parameters Field", 
											sizeof (AmsT_SSCOP_USTAT_Pdu_Params),100);

	FOUT;
	}

void*
ams_sscop_sup_pdu_params_create (AmsT_SSCOP_Pdu_Type pdu_type)
	{
	void*	pdu_params_ptr	= OPC_NIL;
	int*	pdu_type_ptr	= OPC_NIL;
	char	err_str [80];
	
	/** Creates a PDU params of the specified type	**/
	FIN (ams_sscop_sup_pdu_params_create (pdu_type))

	/* Now create the PDU specific elements		*/
	switch (pdu_type)
		{
		case AmsC_SSCOP_Pdu_Type_BGN:
			{
			pdu_params_ptr = op_prg_mem_alloc (sizeof (AmsT_SSCOP_BGN_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_BGAK:
			{
			pdu_params_ptr = op_prg_mem_alloc (sizeof (AmsT_SSCOP_BGAK_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_ER:
			{
			pdu_params_ptr = op_prg_mem_alloc (sizeof (AmsT_SSCOP_ER_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_ERAK:
			{
			pdu_params_ptr = op_prg_mem_alloc (sizeof (AmsT_SSCOP_ERAK_Pdu_Params));
			break;
			}

		/* The following PDUs are allocated from pooled memory		*/
		/* as these PDUs can have high occurances of alloc and free	*/
		case AmsC_SSCOP_Pdu_Type_SD:
			{
			pdu_params_ptr = op_prg_pmo_alloc (ams_sscop_sd_pdu_params_pmh);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_POLL:
			{
			pdu_params_ptr = op_prg_pmo_alloc (ams_sscop_poll_pdu_params_pmh);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_STAT:
			{
			pdu_params_ptr = op_prg_pmo_alloc (ams_sscop_stat_pdu_params_pmh);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_USTAT:
			{
			pdu_params_ptr = op_prg_pmo_alloc (ams_sscop_ustat_pdu_params_pmh);
			break;
			}
		default:
			{
			sprintf (err_str, "Error in creating PDU params for %s (pdu_type)", 
					 ams_sscop_sup_pdu_type_to_name_convert (pdu_type));
			ams_sscop_sup_fatal_error (err_str,
							"Specified PDU type does not carry any parameters");
			break;
			}

		/* End of switch */
		}

	/* Ensure that we did get a valid allocation	*/
	if (pdu_params_ptr == OPC_NIL)
		{
		sprintf (err_str, "Error in creating PDU params for %s (pdu_type)", 
					 ams_sscop_sup_pdu_type_to_name_convert (pdu_type));
			ams_sscop_sup_fatal_error (err_str, "Memory allocation failed");
		}

	/* Set the PDU Type in the pdu params element	*/
	pdu_type_ptr  = (int*) pdu_params_ptr;
	*pdu_type_ptr = pdu_type;

	FRET (pdu_params_ptr);
	}

char*
ams_sscop_sup_pdu_type_to_name_convert (AmsT_SSCOP_Pdu_Type pdu_type)
	{
	const int	AmsC_Num_Sscop_Pdu_Types = 16;
	static char	pdu_name [32];
	static const char* sscop_pdu_names_array [] =  
		{
		"None", 
		"BGN",
		"BGAK",
		"END",
		"ENDAK",
		"RS",
		"RSAK",
		"BGREJ",
		"SD",
		"ER",
		"POLL",
		"STAT",
		"USTAT",
		"UD",
		"MD",
		"ERAK"
		};

	/* Procedure for converting the PDU type codes to PDU names.*/
	/* The Pdu Type codes can be directly used as indices into	*/
	/* the static array, defined above, to get the PDU names.	*/
	FIN (ams_sscop_sup_pdu_type_to_name_convert (pdu_type));
	
	if (pdu_type < AmsC_Num_Sscop_Pdu_Types && pdu_type >= 0)
		{
		strcpy (pdu_name, sscop_pdu_names_array [pdu_type]);
		}
	else
		{
		strcpy (pdu_name, "Invalid");
		}

	FRET (pdu_name);
	}

/** Queue management procedures	**/
/* For now all the queues are setup using lists	*/
/* But queue lookups can be costly for larger	*/
/* list sizes and there needs to be somekind of	*/
/* hashing functionality to reduce lookup time	*/
void
ams_sscop_queue_insert (AmsT_SSCOP_Queue_Handle queue, Packet* pdu_ptr)
	{
	/** Places the packet at the tail of the given queue **/
	FIN (ams_sscop_queue_insert (AmsT_SSCOP_Queue_Handle queue, Packet* pdu_ptr))

	/* insert at tail */
	op_prg_list_insert (queue, pdu_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}

Compcode
ams_sscop_queue_lookup (AmsT_SSCOP_Queue_Handle queue, int lookup_seq,
						Packet** result_pdu_pptr, int action)
	{
	int			queue_size							= 0;
	int			q_pos								= 0;
	Packet*		ith_sd_pdu_ptr						= OPC_NIL;
	AmsT_SSCOP_SD_Pdu_Params* ith_sd_pdu_params_ptr = OPC_NIL;

	/** Looksup for a SD PDU with the given seq number	**/
	/** The PDU is left in the queue or removed from it	**/
	/** based on "action". The matching PDU is returned **/
	/** result_pdu_pptr.								**/
	FIN (ams_sscop_queue_lookup (queue, lookup_seq, res_pdu_pptr, action))

	queue_size = op_prg_list_size (queue);
	for (q_pos = 0; q_pos < queue_size; q_pos++)
		{
		/* Only SD PDUs are queued up. */
		ith_sd_pdu_ptr = (Packet*) op_prg_list_access (queue, q_pos);
		op_pk_nfd_access (ith_sd_pdu_ptr, "PDU Parameters", &ith_sd_pdu_params_ptr);

		/* Compare the lookup seq and PDUs seq number	*/
		if (ith_sd_pdu_params_ptr->N_S == lookup_seq)
			{
			/* match found	*/
			*result_pdu_pptr = ith_sd_pdu_ptr;
			
			if (action == AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE)
				{
				op_prg_list_remove (queue, q_pos);
				}

			FRET (OPC_COMPCODE_SUCCESS);
			}

		/* Else keep looking		*/
		}

	/* No match was found if procedure has not returned yet */
	FRET (OPC_COMPCODE_FAILURE);
	}

void
ams_sscop_queue_reset (AmsT_SSCOP_Queue_Handle queue)
	{
	int				queue_size = 0;
	int				q_pos	   = 0;
	Packet*		ith_sd_pdu_ptr = OPC_NIL;

	/** Clears the queue of all its contents **/
	FIN (ams_sscop_queue_reset (AmsT_SSCOP_Queue_Handle queue))

	queue_size = op_prg_list_size (queue);
	for (q_pos = 0; q_pos < queue_size; q_pos++)
		{
		ith_sd_pdu_ptr = (Packet*) op_prg_list_remove (queue, OPC_LISTPOS_HEAD);
		op_pk_destroy (ith_sd_pdu_ptr);
		}

	/* Cleared the queue of all its contents */
	FOUT;
	}

/** Print Procedures for structure type information carried in	**/
/** the SSCOP PDUs												**/
void
ams_sscop_sup_pdu_params_print_proc (void* pdu_params_ptr, List* output_tlist_ptr)
	{
	AmsT_SSCOP_SD_Pdu_Params*		sd_pdu_params_ptr 	= OPC_NIL;
	AmsT_SSCOP_BGN_Pdu_Params*		bgn_pdu_params_ptr 	= OPC_NIL;
	AmsT_SSCOP_BGAK_Pdu_Params*		bgak_pdu_params_ptr	= OPC_NIL;
	AmsT_SSCOP_POLL_Pdu_Params*		poll_pdu_params_ptr = OPC_NIL;
	AmsT_SSCOP_STAT_Pdu_Params*		stat_pdu_params_ptr	= OPC_NIL;
	AmsT_SSCOP_USTAT_Pdu_Params*	ustat_pdu_params_ptr= OPC_NIL;
	AmsT_SSCOP_ER_Pdu_Params*		er_pdu_params_ptr	= OPC_NIL;
	AmsT_SSCOP_ERAK_Pdu_Params*		erak_pdu_params_ptr	= OPC_NIL;
	int*		pdu_type_ptr;
	char*		copy_str = OPC_NIL;
	char		msg_str [80];

	/** This procedure will cast the pdu_params_ptr accordingly	**/
	/** based on the pdu type.									**/
	FIN (ams_sscop_support_pdu_params_print_proc (void* pdu_params_ptr, 
										 List* output_tlist_ptr))

	/* The first element of all the PDU Params is the PDU Type	*/
	/* Cast the structure pointer as an integer pointer to get	*/
	/* the first element.										*/
	pdu_type_ptr = (int*) pdu_params_ptr;
	switch (*pdu_type_ptr)
		{
		case AmsC_SSCOP_Pdu_Type_SD:
			{
			sd_pdu_params_ptr = (AmsT_SSCOP_SD_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.S								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(S)", "int", sd_pdu_params_ptr->N_S);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_POLL:
			{
			poll_pdu_params_ptr = (AmsT_SSCOP_POLL_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.PS								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(PS)", "int", poll_pdu_params_ptr->N_PS);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			/* printing poll sequence N.S								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(S)", "int", poll_pdu_params_ptr->N_S);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_BGN:
			{
			bgn_pdu_params_ptr = (AmsT_SSCOP_BGN_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.SQ								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(SQ)", "int", bgn_pdu_params_ptr->N_SQ);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			/* printing poll sequence N.MR								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(MR)", "int", bgn_pdu_params_ptr->N_MR);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			break;
			}
		case AmsC_SSCOP_Pdu_Type_BGAK:
			{
			bgak_pdu_params_ptr = (AmsT_SSCOP_BGAK_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.MR								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(MR)", "int", bgak_pdu_params_ptr->N_MR);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			break;
			}
		case AmsC_SSCOP_Pdu_Type_ER:
			{
			er_pdu_params_ptr = (AmsT_SSCOP_ER_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.SQ								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(SQ)", "int", er_pdu_params_ptr->N_SQ);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			/* printing poll sequence N.MR								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(MR)", "int", er_pdu_params_ptr->N_MR);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			break;
			}
		case AmsC_SSCOP_Pdu_Type_ERAK:
			{
			erak_pdu_params_ptr = (AmsT_SSCOP_ERAK_Pdu_Params*) pdu_params_ptr;

			/* printing poll sequence N.MR								*/
			sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(MR)", "int", erak_pdu_params_ptr->N_MR);
			AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

			break;
			}
		case AmsC_SSCOP_Pdu_Type_STAT:
			{
			stat_pdu_params_ptr = (AmsT_SSCOP_STAT_Pdu_Params*) pdu_params_ptr;
			ams_sscop_support_stat_pdu_params_print_proc (stat_pdu_params_ptr, output_tlist_ptr);
			break;
			}
		case AmsC_SSCOP_Pdu_Type_USTAT:
			{
			ustat_pdu_params_ptr = (AmsT_SSCOP_USTAT_Pdu_Params*) pdu_params_ptr;
			ams_sscop_support_ustat_pdu_params_print_proc (ustat_pdu_params_ptr, output_tlist_ptr);
			break;
			}
		default:
			{
			/* There should not be any other PDU type that carries PDU	*/
			/* Parameters. Do not generate any error.					*/
			}

		/* End of switch */
		}
	FOUT;
	}


void
ams_sscop_support_stat_pdu_params_print_proc (AmsT_SSCOP_STAT_Pdu_Params* pdu_params_ptr, 
											List* output_tlist_ptr)
	{
	char*		copy_str = OPC_NIL;
	char		msg_str [80];
	char		temp_str [20];
	int			num_elems = 0;
	int			elem_index= 0;
	int*		ith_elem_ptr = OPC_NIL;

	/* The STAT PDU params contains 1. The Poll Sequence number	*/
	/* 2. The MAX Receive state variable 3. The highest in-seq	*/
	/* PDU that was received 4. List of all gaps upto the		*/
	/* the highest received (VR(H)) sequence.					*/
	FIN (ams_sscop_support_stat_pdu_params_print_proc (AmsT_SSCOP_STAT_Pdu_Params* path_attrs_ptr, 
													List* output_tlist_ptr));

	/* Create a string for the members and insert them into 	*/
	/* the output text list.									*/
	/* printing poll sequence N.PS								*/
	sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(PS)", "int",pdu_params_ptr->N_PS);
	AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);
	
	/* Printing Highest in-sequence received (N.R)				*/
	sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(R)", "int", pdu_params_ptr->N_R);
	AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

	/* Printing MAX Receivable sequence N.MR					*/
	sprintf (msg_str, "%-4s%-20s%-12s%-16d","", "N(MR)", "int", pdu_params_ptr->N_MR);
	AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

	/* Printing contents of elems list ptr.						*/
	num_elems = op_prg_list_size (pdu_params_ptr->elem_list_ptr);
	for (elem_index = 0; elem_index < num_elems; elem_index++)
		{
		ith_elem_ptr = (int*) op_prg_list_access (pdu_params_ptr->elem_list_ptr,
												  elem_index);
		sprintf (temp_str, "List Elem#%d", elem_index);
		sprintf (msg_str, "%-4s%-20s%-12s%-16d","", temp_str, "int", *ith_elem_ptr);
		AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);
		}

	/* All entries have been printed							*/
	FOUT;
	}

void
ams_sscop_support_ustat_pdu_params_print_proc (AmsT_SSCOP_USTAT_Pdu_Params* pdu_params_ptr, 
											   List* output_tlist_ptr)
	{
	char*		copy_str = OPC_NIL;
	char		msg_str [80];
	char		temp_str [20];
	int			num_elems = 0;
	int			elem_index= 0;
	int*		ith_elem_ptr = OPC_NIL;

	/* The USTAT PDU params contains:1. The MAX Receive state	*/
	/* variable 2. The highest in-seq PDU that was received		*/
	/* 3. List of all gaps										*/
	FIN (ams_sscop_support_ustat_pdu_params_print_proc (AmsT_SSCOP_USTAT_Pdu_Params* path_attrs_ptr, 
													List* output_tlist_ptr));

	/* Create a string for the members and insert them into 	*/
	/* the output text list.									*/

	/* Printing MAX Receivable sequence N.MR					*/
	sprintf (msg_str, "%-4s%-20s%-12s%-16d", "", "N(MR)", "int", pdu_params_ptr->N_MR);
	AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

	/* Printing Highest in-sequence received (N.R)				*/
	sprintf (msg_str, "%-4s%-20s%-12s%-16d", "", "N(R)", "int", pdu_params_ptr->N_R);
	AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);

	/* Printing contents of elems list ptr.						*/
	num_elems = op_prg_list_size (pdu_params_ptr->elem_list_ptr);
	for (elem_index = 0; elem_index < num_elems; elem_index++)
		{
		ith_elem_ptr = (int*) op_prg_list_access (pdu_params_ptr->elem_list_ptr,
												  elem_index);
		sprintf (temp_str, "List Elem#%d", elem_index);
		sprintf (msg_str, "%-4s%-20s%-12s%-16d","", temp_str, "int", *ith_elem_ptr);
		AMSC_STRING_COPY_INSERT(copy_str, msg_str, output_tlist_ptr);
		}

	/* All entries have been printed							*/
	FOUT;
	}

/** Error Handling	**/

static void
ams_sscop_sup_fatal_error (const char msg_str1 [80], const char msg_str2 [80])
	{
	/** The program cannot proceed on encountering a fatal error **/
	/** stop the simualation									 **/
	FIN (ams_sscop_sup_fatal_error (msg_str1, msg_str2))

	op_sim_end ("From file ams_sscop_support.ex.c",
				msg_str1, msg_str2, OPC_NIL);

	FOUT;
	}

void
ams_sscop_sup_pdu_params_destroy (void* pdu_params_ptr)
	{
	int*					pdu_type_ptr = OPC_NIL;
    AmsT_SSCOP_Pdu_Type		pdu_type;
	char					err_str [80];
	List*   				tmp_lptr = OPC_NIL;

	/** Destroy a PDU params of the specified type	**/
	FIN (ams_sscop_sup_pdu_params_destroy (pdu_params_ptr));

	/* Get the PDU Type in the pdu params element	*/
	pdu_type_ptr  = (int*) pdu_params_ptr;
	pdu_type = (AmsT_SSCOP_Pdu_Type) (*pdu_type_ptr);

	/* Now create the PDU specific elements		*/
	switch (pdu_type)
		{
		case AmsC_SSCOP_Pdu_Type_BGN:
		case AmsC_SSCOP_Pdu_Type_BGAK:
		case AmsC_SSCOP_Pdu_Type_ER:
		case AmsC_SSCOP_Pdu_Type_ERAK:
		case AmsC_SSCOP_Pdu_Type_SD:
		case AmsC_SSCOP_Pdu_Type_POLL:
			{
			op_prg_mem_free (pdu_params_ptr);
			break;
			}

		/* For stat and ustat PDU we need to free the list and the  */
		/* list elements before we free the memory of the structure */
		case AmsC_SSCOP_Pdu_Type_STAT:
			{
			tmp_lptr =  ((AmsT_SSCOP_STAT_Pdu_Params*) pdu_params_ptr)->elem_list_ptr;
			op_prg_list_free (tmp_lptr);
			op_prg_mem_free (tmp_lptr);
			op_prg_mem_free (pdu_params_ptr);
			break;
			}

		case AmsC_SSCOP_Pdu_Type_USTAT:
			{
			tmp_lptr =  ((AmsT_SSCOP_USTAT_Pdu_Params*) pdu_params_ptr)->elem_list_ptr;
			op_prg_list_free (tmp_lptr);
			op_prg_mem_free (tmp_lptr);
			op_prg_mem_free (pdu_params_ptr);
			break;
			}

		default:
			{
			sprintf (err_str, "Error in creating PDU params for %s (pdu_type)", 
					 ams_sscop_sup_pdu_type_to_name_convert (pdu_type));
			ams_sscop_sup_fatal_error (err_str,
							"Specified PDU type does not carry any parameters");
			break;
			}

		/* End of switch */
		}
	FOUT;
	}

void*
ams_sscop_sup_pdu_params_copy (void* from_ptr, int size)
	{
	int*					pdu_type_ptr = OPC_NIL;
	char					err_str [80];
    AmsT_SSCOP_Pdu_Type		pdu_type;
	List*   				tmp_lptr = OPC_NIL;
	List*   				rt_lptr = OPC_NIL;
	void*  				 	rt_ptr = OPC_NIL;

	/** Copy a PDU params of the specified type	**/
	FIN (ams_sscop_sup_pdu_params_copy (from_ptr, size));

	/* Get the PDU Type in the pdu params element	*/
	pdu_type_ptr  = (int*) from_ptr;
	pdu_type = (AmsT_SSCOP_Pdu_Type) (*pdu_type_ptr);

	/* Now copy the PDU specific elements		*/
	switch (pdu_type)
		{
		case AmsC_SSCOP_Pdu_Type_BGN:
		case AmsC_SSCOP_Pdu_Type_BGAK:
		case AmsC_SSCOP_Pdu_Type_ER:
		case AmsC_SSCOP_Pdu_Type_ERAK:
		case AmsC_SSCOP_Pdu_Type_SD:
		case AmsC_SSCOP_Pdu_Type_POLL:
			{
			rt_ptr = op_prg_mem_copy_create (from_ptr, size);
			break;
			}

		/* For stat and ustat PDU we need to copy the list and the  */
		/* list elements of the structure                           */
		case AmsC_SSCOP_Pdu_Type_STAT:
			{
			rt_ptr = op_prg_mem_copy_create (from_ptr, size);
			rt_lptr = ((AmsT_SSCOP_STAT_Pdu_Params*) rt_ptr)->elem_list_ptr = op_prg_list_create ();
			tmp_lptr =  ((AmsT_SSCOP_STAT_Pdu_Params*) from_ptr)->elem_list_ptr;
			op_prg_list_elems_copy (tmp_lptr, rt_lptr);
			break;
			}

		case AmsC_SSCOP_Pdu_Type_USTAT:
			{
			rt_ptr = op_prg_mem_copy_create (from_ptr, size);
			rt_lptr = ((AmsT_SSCOP_USTAT_Pdu_Params*) rt_ptr)->elem_list_ptr = op_prg_list_create ();
			tmp_lptr =  ((AmsT_SSCOP_USTAT_Pdu_Params*) from_ptr)->elem_list_ptr;
			op_prg_list_elems_copy (tmp_lptr, rt_lptr);
			break;
			}

		default:
			{
			sprintf (err_str, "Error in creating PDU params for %s (pdu_type)", 
					 ams_sscop_sup_pdu_type_to_name_convert (pdu_type));
			ams_sscop_sup_fatal_error (err_str,
							"Specified PDU type does not carry any parameters");
			break;
			}

		/* End of switch */
		}

	FRET (rt_ptr);
	}

