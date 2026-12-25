/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ethernet/ethernet_support.ex.c (6148 bytes, 174 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the link closure of llm/llm_mac.pr.c (sim/modules/refport/CMakeLists.txt, "llm/llm_mac.pr.c's link closure").
 */
/** ethernet_support.ex.c				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.							**/
#include <opnet.h>
#include <string.h>
#include "ethernet_support.h"


/*  Variables defined for Pooled Memeory allocation.        */
static Boolean          pk_fdstruct_pmo_defined = OPC_FALSE;
static Pmohandle        ethernet_pk_fdstruct_pmh;

/* Constants */
#define 		ETHC_HUB_OPT 		OPC_FALSE

/* Macro definition for string handling.                            */
#define PKPRINT_STRING_INSERT(str, contents, list)                             \
	{                                                                          \
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));  \
	strcpy (str, contents);                                                    \
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                          \
	}

EthT_Frame_Fields*
ethernet_mac_pk_fdstruct_create ()
    {
    EthT_Frame_Fields*          pk_fdstruct_ptr;

    /*  Allocate memory for packet field structure and initialize   */
    /*  all components of the data structure. "Pooled" memory is    */
    /*  used to allocate ethernet packet fields data structure      */
    /*  allocation block since they are frequently created          */
    /*  and destroyed.                                              */
    FIN (ethernet_mac_pk_fdstruct_create ());

    /*  If the pooled memory object has not yet been defined, do    */
    /*  so now, prior to allocation.                                */
    if (pk_fdstruct_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.                    */
        pk_fdstruct_pmo_defined = OPC_TRUE;

        ethernet_pk_fdstruct_pmh = op_prg_pmo_define ("Ethernet packet fields", sizeof (EthT_Frame_Fields), 1000);

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("ethernet_v2", "fields", ethernet_mac_pk_fields_pkprint);
        }

    pk_fdstruct_ptr = (EthT_Frame_Fields *) op_prg_pmo_alloc (ethernet_pk_fdstruct_pmh);
 	if (pk_fdstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in Ethernet support code:",
					 "Unable to allocate memory for Ethernet packet fields.",
					 OPC_NIL, OPC_NIL);
		 }

    /*  Initialize all fields of the packet fields data structure   */
    pk_fdstruct_ptr->dst_addr           = -1;
    pk_fdstruct_ptr->src_addr           = -1;
    pk_fdstruct_ptr->type               = -1;
    pk_fdstruct_ptr->fcs                = 0;;
    pk_fdstruct_ptr->last_sent_mac_id   = -1;
	pk_fdstruct_ptr->submit_time		= 0.0;

    FRET (pk_fdstruct_ptr);
    }  
 
EthT_Frame_Fields*
ethernet_mac_pk_fdstruct_copy (EthT_Frame_Fields* pk_fd_ptr)
    {
    EthT_Frame_Fields*  copy_pk_fd_ptr;
 
    /*  Copy the packet field structure.    */
    FIN (ethernet_mac_pk_fdstruct_copy (pk_fd_ptr));
 
    /*  Allocate memeory for packet field structure and */
    /*  copy it.                                        */
    copy_pk_fd_ptr = (EthT_Frame_Fields *) op_prg_pmo_alloc (ethernet_pk_fdstruct_pmh);
 	if (copy_pk_fd_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in Ethernet support code:",
					 "Unable to allocate memory for copying Ethernet packet fields.",
					 OPC_NIL, OPC_NIL);
		 }
    op_prg_mem_copy (pk_fd_ptr, copy_pk_fd_ptr, sizeof(EthT_Frame_Fields));
 
    FRET (copy_pk_fd_ptr);
    }
 
void
ethernet_mac_pk_fdstruct_destroy (EthT_Frame_Fields* pk_fdstruct_ptr)
    {
    /*  Deallocate the packet structure memory.     */
    FIN (ethernet_mac_pk_fdstruct_destroy (pk_fdstruct_ptr));
    
    op_prg_mem_free (pk_fdstruct_ptr);
    
    FOUT;
    }
					 
void
ethernet_mac_pk_fields_pkprint (void* structure_ptr, PrgT_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	EthT_Frame_Fields* pk_fd_ptr;
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (ethernet_mac_pk_fields_pkprint (pk_fd_ptr, output_list));
	pk_fd_ptr = (EthT_Frame_Fields* ) structure_ptr; 

	sprintf(temp_str, "      dst_addr          "OPC_INT64_FMT, pk_fd_ptr->dst_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      src_addr          "OPC_INT64_FMT, pk_fd_ptr->src_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      type              int         %-16d(16)", pk_fd_ptr->type);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      fcs               int         %-16d(32)", pk_fd_ptr->fcs);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      last_sent_mac_id  int         %-16d(0)", pk_fd_ptr->last_sent_mac_id);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      submit_time       double      %-16.6f(0)", pk_fd_ptr->submit_time);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	FOUT;
	}


Boolean
ethernet_mac_hub_opt_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= ETHC_HUB_OPT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM SSCOP Sim Efficiency Mode		 								*/
	FIN (ethernet_mac_hub_opt_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("Eth Hub Optimization") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Eth Hub Optimization", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: Eth Hub Optimization", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ethernet_mac_hub_opt_sim_attr_get () */


