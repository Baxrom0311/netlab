/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_vlan_support.ex.c (4753 bytes, 135 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package	*/
/* VLAN Support  sub-package	*/
/* oms_vlan_suport.ex.c	      	*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#define OMSC_EXPORT DLLEXPORT

/* -------- (SECTION_INC) Include Directives -------- */

#include			<opnet.h>
#include			<string.h>
#include			"oms_vlan_support.h"

/*  Variables defined for Pooled Memeory allocation.	*/
static Boolean          pk_tagstruct_pmo_defined = OPC_FALSE;
static Pmohandle        pk_tagstruct_pmh;

/* Macro definition for string handling.                            */
#define PKPRINT_STRING_INSERT(str, contents, list)                             \
	{                                                                          \
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));  \
	strcpy (str, contents);                                                    \
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                          \
	}

/*  ----------- External Functions ------------------ */

OMSC_EXPORT OmsT_Vlan_Tag*
oms_vlan_mac_pk_tagstruct_create ()
    {
    OmsT_Vlan_Tag*          pk_tagstruct_ptr;

    /**  Allocates memory for packet tag structure and initialize	**/
    /**  all components of the data structure. "Pooled" memory is	**/
    /**  used to allocate MAC-layer packet tag data structure		**/
    /**  allocation block since they are frequently created			**/
    /**  and destroyed.												**/
    FIN (oms_vlan_mac_pk_tagstruct_create ());

    /*  If the pooled memory object has not yet been defined, do    */
    /*  so now, prior to allocation.                                */
    if (pk_tagstruct_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.	*/
        pk_tagstruct_pmo_defined = OPC_TRUE;

        pk_tagstruct_pmh = op_prg_pmo_define ("packet VLAN tag", sizeof (OmsT_Vlan_Tag), 1000);

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("ethernet_v2", "tag", oms_vlan_mac_pk_tag_pkprint);
        }

    pk_tagstruct_ptr = (OmsT_Vlan_Tag *) op_prg_pmo_alloc (pk_tagstruct_pmh);
 	if (pk_tagstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in VLAN support code:",
					 "Unable to allocate memory for packet VLAN tag.",
					 OPC_NIL, OPC_NIL);
		 }

    /*  Initialize all fields of the packet fields data structure   */
    pk_tagstruct_ptr->priority = -1;
    pk_tagstruct_ptr->VID      = -1;

    FRET (pk_tagstruct_ptr);
    }  
 
OMSC_EXPORT OmsT_Vlan_Tag*
oms_vlan_mac_pk_tagstruct_copy (OmsT_Vlan_Tag* pk_tag_ptr)
    {
    OmsT_Vlan_Tag*  copy_pk_tag_ptr;
 
    /**  Copy the packet tag structure.    **/
    FIN (oms_vlan_mac_pk_tagstruct_copy (pk_tag_ptr));
 
    /*  Allocate memeory for packet tag structure and */
    /*  copy it.                                        */
    copy_pk_tag_ptr = (OmsT_Vlan_Tag *) op_prg_pmo_alloc (pk_tagstruct_pmh);
 	if (copy_pk_tag_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in VLAN support code:",
					 "Unable to allocate memory for copying VLAN packet tag.",
					 OPC_NIL, OPC_NIL);
		 }
    op_prg_mem_copy (pk_tag_ptr, copy_pk_tag_ptr, sizeof (OmsT_Vlan_Tag));
 
    FRET (copy_pk_tag_ptr);
    }
 
OMSC_EXPORT void
oms_vlan_mac_pk_tagstruct_destroy (OmsT_Vlan_Tag* pk_tagstruct_ptr)
    {
    /**  Deallocate the packet structure memory.     **/
    FIN (oms_vlan_mac_pk_tagstruct_destroy (pk_tagstruct_ptr));
    
    op_prg_mem_free (pk_tagstruct_ptr);
    
    FOUT;
    }
					 
OMSC_EXPORT void
oms_vlan_mac_pk_tag_pkprint (void* structure_ptr, PrgT_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
    OmsT_Vlan_Tag* pk_tag_ptr;
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "tag" structure into a		**/
	/** printed list.											**/
	FIN (oms_vlan_mac_pk_tag_pkprint (pk_tag_ptr, output_list));

    pk_tag_ptr =  (OmsT_Vlan_Tag*) structure_ptr;

	sprintf(temp_str, "      TPID              info        %-16s", "16 bits");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      priority          int         %-16d(3)", pk_tag_ptr->priority);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CFI               info        %-16s", "1 bit");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      VLAN ID           int         %-16d(12)", pk_tag_ptr->VID);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	FOUT;
	}
