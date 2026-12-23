/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/sna/sna_support.ex.c (5647 bytes, 159 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for sna_sess_cntl.
 */
/** sna_support.ex.c					**/
/** SNA Model suite support package.	**/
 
/****************************************/
/*  	Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Include files */
#include <opnet.h>
#include <string.h>
#include "sna_support.h"

/* Macro definition for string handling.                            */
#define PKPRINT_STRING_INSERT(str, contents, list)                             \
	{                                                                          \
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));  \
	strcpy (str, contents);                                                    \
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                          \
	}
				 

/*  Variables defined for Pooled Memory allocation.        */
static Boolean          pk_fdstruct_pmo_defined = OPC_FALSE;
static Pmohandle        sna_pkt_fdstruct_pmh;


SnaT_Ru_Pkt_Fields*
sna_pkt_fdstruct_create (void)
    {
    SnaT_Ru_Pkt_Fields*          pk_fdstruct_ptr;

    /**  Allocate memory for packet field structure and initialize   **/
    /**  all components of the data structure. "Pooled" memory is    **/
    /**  used to allocate sna packet fields data structure      	 **/
    /**  allocation block since they are frequently created          **/
    /**  and destroyed.                                              **/
    FIN (sna_pkt_fdstruct_create ());

    /*  If the pooled memory object has not yet been defined, do    */
    /*  so now, prior to allocation.                                */
    if (pk_fdstruct_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.		                    */
        pk_fdstruct_pmo_defined = OPC_TRUE;

        sna_pkt_fdstruct_pmh = op_prg_pmo_define ("SNA packet fields", sizeof (SnaT_Ru_Pkt_Fields), 1000);

		/* Set the packet field print procedure for the 'fields'.	*/
		op_pk_format_print_proc_set ("sna_ru", "fields", sna_pkt_fields_pkprint);

        }

	pk_fdstruct_ptr = (SnaT_Ru_Pkt_Fields *) op_prg_pmo_alloc (sna_pkt_fdstruct_pmh);
	if (pk_fdstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in SNA packet support code:",
					 "Unable to allocate memory for SNA packet fields.",
					 OPC_NIL, OPC_NIL);
		 }


    /*  Initialize all fields of the packet fields data structure   */
    pk_fdstruct_ptr->cip_session_id = -1;
    pk_fdstruct_ptr->local_key	   	= -1;
    pk_fdstruct_ptr->remote_key		= -1;
	pk_fdstruct_ptr->host_session_id = -1;
	pk_fdstruct_ptr->subarea_addr	= -1;
	pk_fdstruct_ptr->element_addr	= -1;

    FRET (pk_fdstruct_ptr);
    }  
 
SnaT_Ru_Pkt_Fields*
sna_pkt_fdstruct_copy (SnaT_Ru_Pkt_Fields* pk_fd_ptr)
    {
    SnaT_Ru_Pkt_Fields*  copy_pk_fd_ptr;
 
    /**  Copy the packet field structure.    **/
    FIN (sna_pkt_fdstruct_copy (pk_fd_ptr));
 
    /*  Allocate memeory for packet field structure and */
    /*  copy it.                                        */
    copy_pk_fd_ptr = (SnaT_Ru_Pkt_Fields *) op_prg_pmo_alloc (sna_pkt_fdstruct_pmh);
	 if (copy_pk_fd_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in SNA packet support code:",
					 "Unable to allocate memory for copying SNA packet fields.",
					 OPC_NIL, OPC_NIL);
		 }
    op_prg_mem_copy (pk_fd_ptr, copy_pk_fd_ptr, sizeof (SnaT_Ru_Pkt_Fields));
 
    FRET (copy_pk_fd_ptr);
    }
 
void
sna_pkt_fdstruct_destroy (SnaT_Ru_Pkt_Fields* pk_fdstruct_ptr)
    {
    /**  Deallocate the packet structure memory.     **/
    FIN (sna_pkt_fdstruct_destroy (pk_fdstruct_ptr));
    
    op_prg_mem_free (pk_fdstruct_ptr);
    
    FOUT;
    }

void
sna_pkt_fdstruct_print (SnaT_Ru_Pkt_Fields* pk_fdstruct_ptr)
	{
	/**	Print field data structurer.			**/
	FIN (sna_pkt_fdstruct_print (pk_fdstruct_ptr));

	printf("\"fields\" structure from SNA packet\n");
	printf("===================================\n");
	printf ("Fields			: %x\n", (unsigned int) pk_fdstruct_ptr);
	printf ("CIP session_id		: %d\n", pk_fdstruct_ptr->cip_session_id);
	printf ("Host session_id     : %d\n", pk_fdstruct_ptr->host_session_id);
	printf ("local_key	: %d\n", pk_fdstruct_ptr->local_key);
	printf ("remote_key	: %d\n", pk_fdstruct_ptr->remote_key);  
	printf ("command		: %d\n", pk_fdstruct_ptr->command );
	
	FOUT;
	}


void
sna_pkt_fields_pkprint (void* arg_field_ptr, Prg_List* output_list)
	{
	char					temp_str[128];
	char*					alloc_str;
	SnaT_Ru_Pkt_Fields* 	pk_fd_ptr = (SnaT_Ru_Pkt_Fields *) arg_field_ptr;

	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (sna_pkt_fields_pkprint (arg_field_ptr, output_list));

	sprintf(temp_str, "      cip_session_id       int         %-16d", pk_fd_ptr->cip_session_id);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      host_session_id      int         %-16d", pk_fd_ptr->host_session_id);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      local_key         OmsT_Dt_Key         %-16d", pk_fd_ptr->local_key);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      remote_key         OmsT_Dt_Key         %-16d", pk_fd_ptr->remote_key);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      command              SnaT_Ru_Cmd %-16d", pk_fd_ptr->command);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	FOUT;
	}

