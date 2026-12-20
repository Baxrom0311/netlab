/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_ptree.h (4257 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/**	oms_ptree.h				**/
/** OPNET Model Support implementation	**/
/** of a path compressed PATRICIA tree.	**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_PTREE_H_INCL_
#define _OMS_PTREE_H_INCL_

/****** Include directives ******/
#include <prg.h>
#include <opnet_types.h>

EXTERN_C_BEGIN

/* Constants.					*/
#define	OMSC_PTREE_ADD_KEEP_ROUTE				1
#define OMSC_PTREE_ENTRY_INDEX_INVALID			((OmsT_Ptree_Entry_Index) PRGC_NIL)
#define OMSC_PTREE_ADDRESS_INVALID				((OmsT_Ptree_Address) PRGC_NIL)

/* Data structures.				*/

/* Type representing a generic address. Addresses are	*/
/* considered to be arrays of 32 bit values.			*/
typedef void*		OmsT_Ptree_Address;

/* Data type to index an entry in the tree.				*/
typedef struct OmsT_Ptree_Node_Stack*	OmsT_Ptree_Entry_Index;

/* Data type representing an entire tree.				*/
typedef struct OmsT_Ptree				OmsT_Ptree;

/* Data type representing an entry in the tree.			*/
typedef struct OmsT_Ptree_Entry			OmsT_Ptree_Entry;

/* Function to free the memory allocated to the			*/
/* source object associated with each entry.			*/
typedef void (* OmsT_Ptree_Entry_Src_Obj_Free_Proc) (void* entry_ptr, void* state_ptr);

/****** Externally Callable Functions ******/
DLLEXPORT OmsT_Ptree*				oms_ptree_create (int addr_len);
DLLEXPORT void						oms_ptree_entry_index_destroy (OmsT_Ptree_Entry_Index entry_index);
DLLEXPORT OmsT_Ptree_Entry_Index	oms_ptree_entry_index_create (OmsT_Ptree* table_ptr);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_entry_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address,
										int prefix_len, void* src_obj_ptr, int options,
										OmsT_Ptree_Entry** old_entry_pptr);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_address_lookup (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address);
DLLEXPORT OmsT_Ptree_Entry_Index	oms_ptree_entry_exists (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address,
										int prefix_len);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_entry_remove (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address,
										int prefix_len);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_entry_remove_by_index (OmsT_Ptree* table_ptr,
										OmsT_Ptree_Entry_Index entry_index);
DLLEXPORT int						oms_ptree_size (OmsT_Ptree* table_ptr);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_entry_access (OmsT_Ptree* table_ptr, int ith_pos);
DLLEXPORT OmsT_Ptree_Entry*			oms_ptree_entry_access_by_index (OmsT_Ptree* table_ptr,
										OmsT_Ptree_Entry_Index entry_index);
DLLEXPORT void						oms_ptree_print (OmsT_Ptree* table_ptr);
DLLEXPORT void						oms_ptree_values_print (OmsT_Ptree* table_ptr);

/* Functions to set/get fields in the OmsT_Ptree_Entry structure.		*/
DLLEXPORT const void*				oms_ptree_entry_address_get (const OmsT_Ptree_Entry* entry_ptr);
DLLEXPORT int						oms_ptree_entry_prefix_len_get (const OmsT_Ptree_Entry* entry_ptr);
DLLEXPORT void*						oms_ptree_entry_src_obj_get (OmsT_Ptree_Entry* entry_ptr);
DLLEXPORT void						oms_ptree_entry_src_obj_set (OmsT_Ptree_Entry* entry_ptr, void* src_obj_ptr);

/* Function to destroy the OmsT_Ptree_Entry structure.					*/
DLLEXPORT void						oms_ptree_entry_destroy (OmsT_Ptree_Entry* entry_ptr,
										OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc, void* state_ptr);
/* Function to remove all entries from the tree.						*/
DLLEXPORT void						oms_ptree_clear (OmsT_Ptree* table_ptr,
										OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc, void* state_ptr);
/* Function to destroy the entire tree.									*/
DLLEXPORT void						oms_ptree_destroy (OmsT_Ptree* table_ptr,
										OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc, void* state_ptr);

/* For shallow strucures allocated using prg_mem functions, the			*/
/* following function can be used as the destroy proc. The state_ptr	*/
/* argument is ignored and may be set to NIL.							*/
DLLEXPORT void						oms_ptree_prg_mem_free (void* entry_ptr, void* state_ptr);

OpT_Boolean oms_ptree_verify (OmsT_Ptree* ptree_ptr);

EXTERN_C_END

#endif
