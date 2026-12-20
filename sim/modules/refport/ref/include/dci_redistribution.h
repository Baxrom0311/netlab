/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/dci_redistribution.h (4172 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** Support for redistribution 	**/
/** Common to DES/FLAN/ND		**/

/****************************************/
/*	Copyright (c)   2000-2005    		*/
/*	  by OPNET Technologies, Inc.		*/
/*		 (A Delaware Corporation)		*/
/*	  7255 Woodmont Av., Suite 250  	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*		 All Rights Reserved.			*/
/****************************************/

/* Protect against multiple includes.   */
#ifndef HDR_DCI_REDISTRIBUTION_H
#define HDR_DCI_REDISTRIBUTION_H

/* Includes */

#if defined (OPD_DES)
#include <opnet.h>
#endif
#include <prg.h>
#include <opnet_types.h>
#include <prg_prototypes.h>
#include <stdlib.h>
#include <string.h>
#include <prg_list_funcs.h>
#include <prg_prototypes.h>
#include <prg_string_hash_funcs.h>
#include <ctype.h>
#include <dci.h>

/* Constantes */

#define DCIC_REDIST_MAX_SRC_PROTO				8
#define DCIC_REDIST_MAX_DEST_PROTO				6
#define DCIC_REDIST_MAX_IF_TYPE					12
#define DCIC_REDIST_MAX_VENDOR					15
#define DCIC_REDIST_INFINITY					1.0E20
#define DciC_Metric_No_Redistribution			-1
#define DciC_Metric_Use_Igp						-2
#define DciC_Metric_Native						-3
#define DciC_Metric_Use_Redistributed_Protocol	-4
#define DciC_Metric_Use_Interface_Info			-5
#define DciC_Metric_Use_RouteMap				-6
#define DciC_Metric_Error						-7

/* Types */

/* function to to case insensitive comparison */
#if defined (HOST_PC_INTEL_WIN32) /* Windows */
#define strnicmp _strnicmp
#else /* unix */
#define strnicmp strncasecmp
#endif

typedef enum
	{
	DciC_Protocol_Bgp = 0,
	DciC_Protocol_Eigrp,
	DciC_Protocol_Igrp,
	DciC_Protocol_Isis,
	DciC_Protocol_Ospf,	
	DciC_Protocol_Rip,
	DciC_Protocol_Connected,
	DciC_Protocol_Static	
	} DciT_Protocol;

typedef enum
	{
	DciC_Ethernet = 0,
	DciC_Fast_Ethernet,
	DciC_Gigabit_Ethernet,
	DciC_Fddi,
	DciC_Token_Ring_4,
	DciC_Token_Ring_16,
	DciC_Atm,
	DciC_Frame_relay,
	DciC_Ip,
	DciC_Tunnel,
	DciC_Loopback,
	DciC_Vlan
	} DciT_Iface_Type;

typedef struct
	{
	double			min_os_version;
	double			max_os_version;
	int				default_metric_table [DCIC_REDIST_MAX_SRC_PROTO] [DCIC_REDIST_MAX_DEST_PROTO];
	} DciT_Redist_Default_Metric;

/* External function prototypes */

EXTERN_C_BEGIN

DLLEXPORT void 
Dci_Redist_Default_Metric_Cache_Startup_Init (void);

DLLEXPORT PrgT_Compcode 
Dci_Redist_Default_Metric_Cache_Init (void);

DLLEXPORT void
Dci_Redist_Default_Metric_Cache_Reset (void);

DLLEXPORT void 
Dci_Redist_Default_Bandwidth_And_Delay_Cache_Startup_Init (void);

DLLEXPORT PrgT_Compcode 
Dci_Redist_Default_Bandwidth_And_Delay_Cache_Init (void);

DLLEXPORT void
Dci_Redist_Default_Bandwidth_And_Delay_Cache_Reset (void);

DLLEXPORT int
Dci_Redist_Default_Metric_Get (DciT_Protocol source_protocol, DciT_Protocol
						target_protocol, DciT_Vendor vendor, char* os_version);

DLLEXPORT double
Dci_Redist_Default_Bandwidth_From_Iface_Type_Get (DciT_Iface_Type iface_type);

DLLEXPORT double
Dci_Redist_Default_Delay_From_Iface_Type_Get (DciT_Iface_Type iface_type);

DLLEXPORT double
Dci_Redist_Os_Version_From_String_Get (char* os_version);

DLLEXPORT void
Dci_Redist_Default_Metric_Cache_Print (void);

DLLEXPORT void
Dci_Redist_Default_Bandwidth_And_Delay_Cache_Print (void);

DLLEXPORT DciT_Vendor
Dci_Redist_Vendor_From_String_Get (char* vendor_str);

char*
Dci_Redist_Vendor_To_String_Convert (DciT_Vendor vendor);

/* Internal function prototypes */

DciT_Redist_Default_Metric*
dci_redist_default_metric_table_get (DciT_Vendor vendor, double version);

PrgT_Compcode
dci_redist_default_metric_from_file_read (char* file_name_str);

PrgT_Compcode
dci_redist_default_bandwidth_and_delay_from_file_read (char* file_name_str);

void
dci_redist_default_metric_vendor_section_parse (PrgT_List* line_lptr, DciT_Vendor vendor_index);

void
dci_redist_default_metric_os_version_section_parse (PrgT_List* line_lptr, DciT_Redist_Default_Metric* default_metric_array);

void
dci_redist_os_version_min_and_max_from_string_get (char* os_version_str,
						double* min_version, double* max_version);

DciT_Redist_Default_Metric*
dci_redist_default_metric_table_from_version_get (PrgT_List* def_metrics_by_os_version_lptr, double version);

EXTERN_C_END

#endif /* HDR_DCI_REDISTRIBUTION_H */
