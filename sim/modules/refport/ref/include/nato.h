/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/nato.h (4859 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* nato.h */
/* Definitions for numerical address table optimization package */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef _NATO_H_INCLUDED_
#define _NATO_H_INCLUDED_

/* Include for the definition of Objid.	*/
#include <p_objid_type.h>
#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Symbolic constant for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#define	NATOC_TWO_COMPONENT_ADDR				2
#define NATOC_ONE_COMPONENT_ADDR				1

#define	NATOC_INDEX_INVALID						-1
#define NATOC_TABLE_FORM_INVALID				-1
#define NATOC_TABLE_FORM_VALID					1
#define NATOC_TABLE_REGISTRATION_VALID			1

#define NATOC_LOWER_LAYER_ADDR_UNDEFINED		-2
#define	NATOC_LOWER_LAYER_ADDR_EXISTS			1
#define	NATOC_LOWER_LAYER_ADDR_DOES_NOT_EXIST	0

#define NATOC_NUM_LOWER_LAYER_ADDRS				4
#define NATOC_LOWER_LAYER_ADDR_TYPE_0			0
#define NATOC_LOWER_LAYER_ADDR_TYPE_1			1
#define NATOC_LOWER_LAYER_ADDR_TYPE_2			2
#define NATOC_LOWER_LAYER_ADDR_TYPE_3			3

#define NATOC_LOWER_LAYER_ADDR_TYPE_INVALID		-3

/* Opaque Data Structures */
typedef struct NatoT_Table_Entry 	NatoT_Table_Entry;
typedef struct NatoT_Table 			NatoT_Table;
typedef	NatoT_Table*				NatoT_Table_Handle;

/* Global variables.	  */
/* Variable that tracks the number of IPv6 nodes	*/
/* without a global address. Used in estimating		*/
/* the size of the IPv6 nato table.					*/
extern int nato_num_ipv6_dynamic_addrs;

/* Procedure Declarations */
OMSC_EXPORT NatoT_Table_Handle	nato_table_build_start(const char*, int);
OMSC_EXPORT void				nato_table_build_complete(NatoT_Table_Handle);
OMSC_EXPORT Boolean				nato_table_one_component_inet_address_entry_exists (NatoT_Table_Handle, InetT_Address*);
OMSC_EXPORT NatoT_Table_Handle	nato_table_handle_get(const char*);
OMSC_EXPORT int					nato_table_inet_address_register(NatoT_Table_Handle, InetT_Address*, int, Objid, Objid);
OMSC_EXPORT int					nato_table_inet_address_to_index(NatoT_Table_Handle, InetT_Address*, int);
OMSC_EXPORT InetT_Address 		nato_table_index_to_major_inet_address (NatoT_Table_Handle table_handle, int addr_index);
OMSC_EXPORT int					nato_table_size(NatoT_Table_Handle);
OMSC_EXPORT int					nato_table_print(NatoT_Table_Handle);
OMSC_EXPORT int					nato_inet_binary_tree_search(const NatoT_Table_Handle, const InetT_Address*, int);
OMSC_EXPORT int					nato_table_lower_layer_address_register (NatoT_Table_Handle, int, OpT_Int64, int);
OMSC_EXPORT OpT_Int64			nato_table_lower_layer_address_lookup_adv (NatoT_Table_Handle, int, int, Boolean *is_dup);
OMSC_EXPORT int					nato_table_lower_layer_address_exists (NatoT_Table_Handle, OpT_Int64, int);
OMSC_EXPORT Objid				nato_table_address_node_objid_get (NatoT_Table_Handle, int);
OMSC_EXPORT NatoT_Table_Entry*	nato_table_entry_get (NatoT_Table_Handle table_handle, int index);
OMSC_EXPORT InetT_Address		nato_table_entry_major_inet_addr_get (NatoT_Table_Entry *table_entry_ptr);
OMSC_EXPORT int					nato_table_entry_minor_addr_get (NatoT_Table_Entry *table_entry_ptr);
OMSC_EXPORT OpT_Int64			nato_table_entry_phys_addr_get (NatoT_Table_Entry *table_entry_ptr, int phys_addr_type);
OMSC_EXPORT Boolean				nato_table_entry_is_duplicate (NatoT_Table_Handle table_handle, int entry_index);
OMSC_EXPORT InetT_Address		nato_nbr_ip_addr_in_range_find_unique (InetT_Address_Range* addr_range_ptr, int* num_addrs_in_range);

/* Older functions for backward compatibility */
OMSC_EXPORT Boolean				nato_table_one_component_address_entry_exists (NatoT_Table_Handle table_handle, int address);
OMSC_EXPORT int					nato_table_address_register(NatoT_Table_Handle, int, int, Objid, Objid);
OMSC_EXPORT int					nato_table_address_to_index(NatoT_Table_Handle, int, int);
OMSC_EXPORT int					nato_binary_tree_search(NatoT_Table_Handle table_handle, int addr_major, int addr_minor);
OMSC_EXPORT int					nato_table_entry_major_addr_get (NatoT_Table_Entry *table_entry_ptr);

#define nato_table_lower_layer_address_lookup(table,fast_addr,addr_type)	(nato_table_lower_layer_address_lookup_adv(table,fast_addr,addr_type,OPC_NIL)) 	
#define nato_table_index_to_major_address(table_handle, addr_index)	(inet_ipv4_address_get \
																	(nato_table_index_to_major_inet_address (table_handle, addr_index)))
#define nato_table_entry_major_addr_get(table_entry_ptr)			(inet_ipv4_address_get \
																	(nato_table_entry_major_inet_addr_get (table_entry_ptr)))
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _NATO_H_INCLUDED_ */
