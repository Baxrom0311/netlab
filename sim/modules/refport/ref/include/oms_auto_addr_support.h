/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_auto_addr_support.h (5333 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/** oms_auto_addr_support.h				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_AA_SUPPORT_H_INCLUDED_
#define _OMS_AA_SUPPORT_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#define	OMSC_AA_AUTO_ASSIGN		-2
#define	OMSC_AA_UNINIT_ADDR		-3
#define OMSC_AA_BROADCAST		-1
#define OMSC_AA_NO_ATTR			-4

/* Enumerated type to indicate the manner in which	*/
/* different addresses get assigned.				*/
typedef enum
	{
	OmsC_Aa_Dynamic_Assignment,
	OmsC_Aa_Static_Assignment,
	OmsC_Aa_Dynamic_Assignment_No_Attr
	} OmsT_Aa_Assignment_Mode;

/* Enumerated type to indicate the if a particular	*/
/* address is a valid destination for traffic.		*/
typedef enum
	{
	OmsC_Aa_Valid_Destination,
	OmsC_Aa_Invalid_Destination
	} OmsT_Aa_Destination_Status;

/* Data structure used while dynamically resolving addresses.	*/
typedef struct
	{
	int							address;		/* Assigned address.			*/
	OmsT_Aa_Assignment_Mode		type;			/* Static or Dynamic?			*/
	Objid						module_objid;	/* Module identifier defining	*/
												/* the address attribute.		*/
	OmsT_Aa_Destination_Status	dest_status;	/* Flag indicating is this node */
												/* can operate as a destination	*/
	} OmsT_Aa_Address_Info;

/* Data structure for storing information for different	*/
/* types of addresses assigned by the OMS_AA package.	*/
typedef struct
	{
	char					attribute_name [128];	/* Attribute name for which address		*/
													/* assignment is needed.				*/
	int						elem_count;				/* Number of nodes using this address	*/
													/* descriptor.							*/
	OmsT_Aa_Address_Info**	addr_ptr_array;			/* Array of address assignment for this */
													/* descriptor.							*/
	List*					temp_addr_lptr;			/* Temporary list used during initial	*/
													/* address assignments.					*/
	int						assign_count;			/* Number of current assigmnets.		*/
	int						next_dyn_addr;			/* Next spot for dynamic address		*/
													/* assignment.							*/
	List*					temp_ring_list_lptr;	/* Temporary list for the lists of		*/
													/* dynamic ring MAC addresses.			*/
	int						dyn_ring_mac_count;		/* Total size of the lists in the		*/
													/* "temp_ring_list_lptr" list.			*/
	int						unconnected_count;		/* Count of unconnected MACs.			*/
	} OmsT_Aa_Address_Desc;

/* Typedef for the auto-address descriptor for easier reference. */
typedef OmsT_Aa_Address_Desc*	OmsT_Aa_Address_Handle;

/* Data structure for storing information for different	*/
/* address categories in the network. An address categ	*/
/* is like a technology for which addresses are needed.	*/
/* Although, FDDI, TR, Ethernet do not use this package	*/
/* they are typical examples of address categories.		*/
typedef struct
	{
	char						address_category [128];
	OmsT_Aa_Address_Handle		oms_aa_handle;  
	} OmsT_Aa_Address_Handle_Table_Elem;

/* Externally callable function declaration.	*/
OMSC_EXPORT OmsT_Aa_Address_Handle	oms_aa_address_handle_get (const char address_category [128], const char attribute_name [128]);
OMSC_EXPORT void					oms_aa_address_resolve (OmsT_Aa_Address_Handle oms_aa_handle, Objid module_objid, int* address_ptr);
OMSC_EXPORT void					oms_aa_dest_status_set (OmsT_Aa_Address_Handle oms_aa_handle, int address, OmsT_Aa_Destination_Status destination_status);
OMSC_EXPORT Boolean					oms_aa_dest_addr_check (OmsT_Aa_Address_Handle oms_aa_handle, int dest_address);
OMSC_EXPORT void					oms_aa_dest_addr_get_core (OmsT_Aa_Address_Handle oms_aa_handle, int* dest_address_ptr, int source_addr);
OMSC_EXPORT void					oms_aa_dest_addr_from_range_get_core (OmsT_Aa_Address_Handle oms_aa_handle, int* dest_address_ptr, int low, int high, int source_addr);
OMSC_EXPORT void					oms_aa_address_verify_ring (OmsT_Aa_Address_Handle oms_aa_handle, List *module_id_lptr, int first_addr);
OMSC_EXPORT void					oms_aa_address_resolve_ring (OmsT_Aa_Address_Handle oms_aa_handle, List *module_id_lptr);
OMSC_EXPORT void					oms_aa_unconnected_mac_register (OmsT_Aa_Address_Handle oms_aa_handle);
OMSC_EXPORT int						oms_aa_address_find (OmsT_Aa_Address_Handle oms_aa_handle, int address);
OMSC_EXPORT int						oms_aa_addr_get (OmsT_Aa_Address_Handle oms_aa_handle, Objid module_objid);

#define oms_aa_dest_addr_get(handle, dest_ptr)		oms_aa_dest_addr_get_core (handle, dest_ptr, OMSC_AA_UNINIT_ADDR) 
#define oms_aa_dest_addr_from_range_get(handle, dest_ptr, low, high) 	oms_aa_dest_addr_from_range_get_core (handle, dest_ptr, low, high, OMSC_AA_UNINIT_ADDR)

/* Macro based APIs.						*/
#define		oms_aa_min_addr_get(oms_aa_handle)				(oms_aa_handle->addr_ptr_array[0]->address)
#define		oms_aa_max_addr_get(oms_aa_handle)      		(oms_aa_handle->addr_ptr_array[oms_aa_handle->assign_count-1]->addres)
#define		oms_aa_max_addr_index_get(oms_aa_handle)		(oms_aa_handle->assign_count-1)

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_AA_SUPPORT_H_INCLUDED_ */
