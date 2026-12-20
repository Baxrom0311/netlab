/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_dt.h (3117 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/** oms_dt.h										**/
/** File that defines data structures and constants	**/
/** used in the oms_dt (OMS Dispatch Table) package	**/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */  
/*			by OPNET Technologies, Inc.				 */
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250              */  
/*     Bethesda, MD 20814, U.S.A.       */
/*              All Rights Reserved.                 */  
/*****************************************************/

/* Protect against multiple includes.   */
#ifndef _OMS_DT_H_INCLUDED_
#define _OMS_DT_H_INCLUDED_

/* Symbol for export    */
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Macros.	*/
#define OmsC_Dt_Key_Undefined	4294967295U

/* Defining 2^31 + 1 value	*/
#define OmsC_Dt_Key_Invalid		2147483649U

/* Typedefs to represent "keys" and "items".		*/
typedef unsigned int			OmsT_Dt_Key;
typedef void*					OmsT_Dt_Item;

/* Data structure to represent the dispatch table.	*/
typedef struct
	{
	char*			name;					/* Name of this dispatch table.			*/
	int				size;					/* Current size of the dispatch table.	*/
	int				table_incr_size;		/* Size using which this dispatch		*/
											/* table is increased (resized).		*/
	OmsT_Dt_Item*	item_array;				/* An array of pointers to store item	*/
											/* (address of items) information.		*/
	int*			counter_array;			/* An array of "counters" (part of key	*/
											/* information). Used to ensure that	*/
											/* the item_array information requested	*/
											/* for a supplied key is the same as	*/
											/* what got inserted for that key. This	*/
											/* information might be different when	*/
											/* keys are reused.						*/
	PrgT_List*		free_keys_lptr;			/* List to maintain the free keys. Keys	*/
											/* become free when they are released.	*/
	PrgT_List*		inuse_keys_lptr;		/* List to maintain in-use keys. Keys	*/
											/* are in use if they have a valid item	*/
											/* associated with them.				*/
	int				max_key_index_in_use;	/* Highest key index currently used.	*/
	} OmsT_Dispatch_Table;

typedef OmsT_Dispatch_Table*		OmsT_Dt_Handle;

/* Externally callable function prototypes */
OMSC_EXPORT OmsT_Dt_Handle		oms_dt_table_create  (const char* table_name, int table_incr_size);
OMSC_EXPORT OmsT_Dt_Key			oms_dt_item_insert   (OmsT_Dt_Handle dt_handle, OmsT_Dt_Item item);
OMSC_EXPORT OmsT_Dt_Item		oms_dt_item_info_get (OmsT_Dt_Handle dt_handle, OmsT_Dt_Key key);
OMSC_EXPORT PrgT_List*			oms_dt_inuse_keys_list_get (OmsT_Dt_Handle dt_handle);
OMSC_EXPORT void				oms_dt_item_remove   (OmsT_Dt_Handle dt_handle, OmsT_Dt_Key key);
OMSC_EXPORT void				oms_dt_table_destroy (OmsT_Dt_Handle dt_handle);

/* Internally callable function prototypes	*/
OMSC_EXPORT void				oms_dt_item_table_expand (OmsT_Dt_Handle dt_handle);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* Endif for protection against multiple includes. */
#endif /* _OMS_DT_H_INCLUDED_ */
