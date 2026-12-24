/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_pk_support.ex.c (14353 bytes, 417 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** ams_pk_support.ex.c				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc. 	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.							**/
#include <opnet.h>
#include <string.h>
#include <ams_pk_support.h>

/*  Variables defined for Pooled Memeory allocation.        */
static Boolean          pk_fdstruct_pmo_defined = OPC_FALSE;
static Pmohandle        atm_pk_fdstruct_pmh;

/*  Variables defined for Pooled Memory allocation for atm cell.	*/
static Boolean          ams_atm_cell_fdstruct_pmo_defined = OPC_FALSE;
static Pmohandle        ams_atm_cell_fdstruct_pmh;

/* Macro definition for string handling.                            */
#define PKPRINT_STRING_INSERT(str, contents, list)                             \
	{                                                                          \
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));  \
	strcpy (str, contents);                                                    \
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                          \
	}

AtmT_Frame_Fields*
atm_pk_fdstruct_create ()
    {
    AtmT_Frame_Fields*          pk_fdstruct_ptr;

    /*  Allocate memory for packet field structure and initialize   */
    /*  all components of the data structure. "Pooled" memory is    */
    /*  used to allocate atm packet fields data structure      */
    /*  allocation block since they are frequently created          */
    /*  and destroyed.                                              */
    FIN (atm_pk_fdstruct_create ());

    /*  If the pooled memory object has not yet been defined, do    */
    /*  so now, prior to allocation.                                */
    if (pk_fdstruct_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.                    */
        pk_fdstruct_pmo_defined = OPC_TRUE;

        atm_pk_fdstruct_pmh = op_prg_pmo_define ("ATM packet fields", sizeof (AtmT_Frame_Fields), 1000);

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("ams_atm_rm", "fields", atm_pk_fields_pkprint);
        }

    pk_fdstruct_ptr = (AtmT_Frame_Fields *) op_prg_pmo_alloc (atm_pk_fdstruct_pmh);
 	if (pk_fdstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in ATM packet support code:",
					 "Unable to allocate memory for ATM Frame fields.",
					 OPC_NIL, OPC_NIL);
		 }


    /*  Initialize all fields of the packet fields data structure   */
    pk_fdstruct_ptr->ID           	= -1;
    pk_fdstruct_ptr->DIR           	= -1;
    pk_fdstruct_ptr->BN             = -1;
    pk_fdstruct_ptr->CI             = -1;
    pk_fdstruct_ptr->NI   			= -1;
    pk_fdstruct_ptr->RA   			= -1;
    pk_fdstruct_ptr->Reserved   	= -1;
    pk_fdstruct_ptr->ER   			= -1;
    pk_fdstruct_ptr->CCR   			= -1;
    pk_fdstruct_ptr->MCR   			= -1;
    pk_fdstruct_ptr->QL   			= -1;
    pk_fdstruct_ptr->SN   			= -1;
    pk_fdstruct_ptr->CRC  		= -1;

    FRET (pk_fdstruct_ptr);
    }  
 
AtmT_Frame_Fields*
atm_pk_fdstruct_copy (AtmT_Frame_Fields* pk_fd_ptr)
    {
    AtmT_Frame_Fields*  copy_pk_fd_ptr;
 
    /*  Copy the packet field structure.    */
    FIN (atm_pk_fdstruct_copy (pk_fd_ptr));
 
    /*  Allocate memeory for packet field structure and */
    /*  copy it.                                        */
    copy_pk_fd_ptr = (AtmT_Frame_Fields *) op_prg_pmo_alloc (atm_pk_fdstruct_pmh);
 	if (copy_pk_fd_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in ATM packet support code:",
					 "Unable to allocate memory for copying ATM Frame fields.",
					 OPC_NIL, OPC_NIL);
		 }
    op_prg_mem_copy (pk_fd_ptr, copy_pk_fd_ptr, sizeof(AtmT_Frame_Fields));
 
    FRET (copy_pk_fd_ptr);
    }
 
void
atm_pk_fdstruct_destroy (AtmT_Frame_Fields* pk_fdstruct_ptr)
    {
    /*  Deallocate the packet structure memory.     */
    FIN (atm_pk_fdstruct_destroy (pk_fdstruct_ptr));
    
    op_prg_mem_free (pk_fdstruct_ptr);
    
    FOUT;
    }
					 
void
atm_pk_fields_pkprint (void* pk_fd_ptr_1, Prg_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	AtmT_Frame_Fields* pk_fd_ptr;
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (atm_pk_fields_pkprint (pk_fd_ptr, output_list));

	/* Type cast the packet Field								*/
	pk_fd_ptr = (AtmT_Frame_Fields*) pk_fd_ptr_1;
	
	sprintf(temp_str, "      ID          int         %-16d(48)", pk_fd_ptr->ID);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      DIR	          int         %-16d(48)", pk_fd_ptr->DIR);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      BN              int         %-16d(16)", pk_fd_ptr->BN);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CI               int         %-16d(32)", pk_fd_ptr->CI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      NI  int         %-16d(0)", pk_fd_ptr->NI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      RA  int         %-16d(0)", pk_fd_ptr->RA);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      Reserved  int         %-16d(0)", pk_fd_ptr->Reserved);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      ER       double      %-16.6f(0)", pk_fd_ptr->ER);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CCR       double      %-16.6f(0)", pk_fd_ptr->CCR);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      MCR       double      %-16.6f(0)", pk_fd_ptr->MCR);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      QL  int         %-16d(0)", pk_fd_ptr->QL);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      SN  int         %-16d(0)", pk_fd_ptr->SN);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CRC  int         %-16d(0)", pk_fd_ptr->CRC);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	FOUT;
	}


AtmT_Cell_Header_Fields*
ams_atm_cell_fdstruct_create (void)
    {
    AtmT_Cell_Header_Fields*          pk_fdstruct_ptr;

    /**  Allocate memory for packet field structure and initialize   	**/
    /**  all components of the data structure. "Pooled" memory is    	**/
    /**  used to allocate ATM cell fields data structure      	 	**/
    /**  allocation block since they are frequently created          	**/
    /**  and destroyed.                                              	**/
    FIN (ams_atm_cell_fdstruct_create ());

    /*  If the pooled memory object has not yet been defined, do    */
    /*  so now, prior to allocation.                                */
    if (ams_atm_cell_fdstruct_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.		                    */
        ams_atm_cell_fdstruct_pmo_defined = OPC_TRUE;

        ams_atm_cell_fdstruct_pmh = op_prg_pmo_define ("ATM cell fields", sizeof (AtmT_Cell_Header_Fields), 1000);

		/* Set the packet field print procedure for the 'fields'.	*/
		op_pk_format_print_proc_set ("ams_atm_cell", "header fields", ams_atm_cell_fields_pkprint);

        }

    pk_fdstruct_ptr = (AtmT_Cell_Header_Fields *) op_prg_pmo_alloc (ams_atm_cell_fdstruct_pmh);
	if (pk_fdstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in ATM packet support code",
					 "Unable to allocate memory for ATM Cell Header fields.",
					 OPC_NIL, OPC_NIL);
		 }


    /*  Initialize all fields of the packet fields data structure   */
    pk_fdstruct_ptr->GFC		= 0;
    pk_fdstruct_ptr->VPI        = -1;
    pk_fdstruct_ptr->VCI        = -1;
    pk_fdstruct_ptr->PT         = 0;
	pk_fdstruct_ptr->CLP		= 0;
	pk_fdstruct_ptr->port		= -1;
	pk_fdstruct_ptr->input_Port = -1;
	pk_fdstruct_ptr->input_VPI	= -1;
	pk_fdstruct_ptr->input_VCI	= -1;

    FRET (pk_fdstruct_ptr);
    }  
 
AtmT_Cell_Header_Fields*
ams_atm_cell_fdstruct_copy (AtmT_Cell_Header_Fields* pk_fd_ptr)
    {
    AtmT_Cell_Header_Fields*  copy_pk_fd_ptr;
 
    /**  Copy the packet field structure.    **/
    FIN (ams_atm_cell_fdstruct_copy (pk_fd_ptr));
 
    /*  Allocate memeory for packet field structure and */
    /*  copy it.                                        */
    copy_pk_fd_ptr = (AtmT_Cell_Header_Fields *) op_prg_pmo_alloc (ams_atm_cell_fdstruct_pmh);
	if (copy_pk_fd_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in ATM packet support code",
					 "Unable to allocate memory for copying ATM Cell Header fields.",
					 OPC_NIL, OPC_NIL);
		 }
    op_prg_mem_copy (pk_fd_ptr, copy_pk_fd_ptr, sizeof(AtmT_Cell_Header_Fields));
 
    FRET (copy_pk_fd_ptr);
    }
 
void
ams_atm_cell_fdstruct_destroy (AtmT_Cell_Header_Fields* pk_fdstruct_ptr)
    {
    /**  Deallocate the packet structure memory.     **/
    FIN (ams_atm_cell_fdstruct_destroy (pk_fdstruct_ptr));
    
    op_prg_mem_free (pk_fdstruct_ptr);
    
    FOUT;
    }

void
ams_atm_cell_fdstruct_print (AtmT_Cell_Header_Fields* pk_fdstruct_ptr)
	{
	/**	Print field data structurer.			**/
	FIN (ams_atm_cell_fdstruct_print (AtmT_Cell_Header_Fields* pk_fdstruct_ptr))

	printf("\"fields\" structure from TCP segment\n");
	printf("===================================\n");
	printf ("Fields   : %x\n", (unsigned int) pk_fdstruct_ptr);
	printf ("GFC      : %d\n", pk_fdstruct_ptr->GFC);
	printf ("VPI      : %d\n", pk_fdstruct_ptr->VPI);
	printf ("VCI      : %d\n", pk_fdstruct_ptr->VCI );
	printf ("PT       : %d\n", pk_fdstruct_ptr->PT);
	printf ("CLP      : %d\n", pk_fdstruct_ptr->CLP);       
	printf ("port	  : %d\n", pk_fdstruct_ptr->port); 
	printf ("port	  : %d\n", pk_fdstruct_ptr->input_Port);
	printf ("port	  : %d\n", pk_fdstruct_ptr->input_VPI);
	printf ("port	  : %d\n", pk_fdstruct_ptr->input_VCI);

	FOUT;
	}


AtmT_Record_Route*
ams_atm_route_info_fdstruct_create (void)
	{
	AtmT_Record_Route*		record_rte_ptr = OPC_NIL;
	
	/** This function allocates memory for the record	**/
	/** route option.									**/
	FIN (ams_atm_route_info_fdstruct_create (<args>));
   
	/* Allocate memory for the route information	*/
	record_rte_ptr = (AtmT_Record_Route*) op_prg_mem_alloc (sizeof (AtmT_Record_Route));
	
	/* Initailize the list pointers	*/
	record_rte_ptr->text_route_list_ptr = OPC_NIL;
	record_rte_ptr->record_route_list_ptr = OPC_NIL;
	
	FRET (record_rte_ptr);
	}

List*
ams_atm_route_info_list_copy (List* route_list_ptr)
	{
	List*		temp_list_ptr = OPC_NIL;	
	char*		temp_str = OPC_NIL;
	int 		i;
	char*		copy_str = OPC_NIL;
	
	/** Make a copy of the list of routes	**/
	FIN (ams_atm_route_info_fdstruct_copy (List* route_list_ptr));

	if (route_list_ptr != OPC_NIL)
		{
		temp_list_ptr = op_prg_list_create ();

		for (i = 0; i < op_prg_list_size (route_list_ptr); i++)
			{
			temp_str = (char *) op_prg_list_access (route_list_ptr, i);
			copy_str = (char *) op_prg_mem_alloc ((strlen (temp_str) +1) * sizeof (char));
			strcpy (copy_str, temp_str);
			op_prg_list_insert (temp_list_ptr, copy_str, OPC_LISTPOS_TAIL);
			}
		}
	
	FRET (temp_list_ptr);
	}


AtmT_Record_Route*
ams_atm_route_info_fdstruct_copy (AtmT_Record_Route* record_route_ptr)
	{
	AtmT_Record_Route*		temp_route_ptr = OPC_NIL;
	
	/** This function makes a copy of the	**/
	/** record route struct in the packet	**/
	FIN (ams_atm_route_info_fdstruct_copy (<args>));
	
	temp_route_ptr = ams_atm_route_info_fdstruct_create ();
	temp_route_ptr->text_route_list_ptr = ams_atm_route_info_list_copy (record_route_ptr->text_route_list_ptr);
	temp_route_ptr->record_route_list_ptr = ams_atm_route_info_list_copy (record_route_ptr->record_route_list_ptr);
	
	FRET (temp_route_ptr);
	}


void
ams_atm_route_info_fdstruct_destroy (AtmT_Record_Route* record_route_ptr)
	{
	/** Destroy the List of routes.	**/
	FIN (ams_atm_route_info_fdstruct_destroy (<args>));
	
	if (record_route_ptr != OPC_NIL)
		{
		if (record_route_ptr->text_route_list_ptr != OPC_NIL)
			{
			op_prg_list_free (record_route_ptr->text_route_list_ptr);
			op_prg_mem_free (record_route_ptr->text_route_list_ptr);
			}
	
		if (record_route_ptr->record_route_list_ptr != OPC_NIL)
			{
			op_prg_list_free (record_route_ptr->record_route_list_ptr);
			op_prg_mem_free (record_route_ptr->record_route_list_ptr);
			}
	
		op_prg_mem_free (record_route_ptr);
		}
	
	FOUT;	
	}


void
ams_atm_cell_fields_pkprint (void* pk_fd_ptr_1, Prg_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	AtmT_Cell_Header_Fields* pk_fd_ptr;
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (ams_atm_cell_fields_pkprint (pk_fd_ptr, output_list));

	/* Type cast the pk field									*/
	pk_fd_ptr = (AtmT_Cell_Header_Fields*) pk_fd_ptr_1;
	
	sprintf(temp_str, "      GFC          int         %-16d(4)", pk_fd_ptr->GFC);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      VPI         int         %-16d(8)", pk_fd_ptr->VPI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      VCI           int         %-16d(16)", pk_fd_ptr->VCI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      PT           int         %-16d(3)", pk_fd_ptr->PT);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CLP           int         %-16d(1)", pk_fd_ptr->CLP);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      port    int         %-16d(0)", pk_fd_ptr->port);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      input_Port    int         %-16d(0)", pk_fd_ptr->input_Port);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      input_VPI    int         %-16d(0)", pk_fd_ptr->input_VPI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      input_VCI    int         %-16d(0)", pk_fd_ptr->input_VCI);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)


	FOUT;
	}
