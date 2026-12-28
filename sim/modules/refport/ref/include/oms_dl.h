/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_dl.h (2922 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_dl.h: Type definition for generic support functions that can be used	*/
/*  to load an external library by any module in DES						*/


/****************************************************************************/
/*        				Copyright (c) 2005-2008          					*/
/*     		OPNET Technologies, Inc. (A Delaware Corporation)  				*/
/*   					7255 Woodmont Av., Suite 250       					*/
/*      				Bethesda, MD 20814, U.S.A.     						*/
/*        	All Rights Reserved. OPNET product names are trademarks  		*/
/*     					of OPNET Technologies, Inc.      					*/
/****************************************************************************/

#ifndef	_OMS_DL_H_INCLUDED_
#define _OMS_DL_H_INCLUDED_

#include <opnet.h>
#include <dci_redistribution.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Symbol for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* Function pointer type declaration										*/	
typedef void 				(*Oms_DlT_Default_Metric_Table_Cache_Proc) (void);
typedef void 				(*Oms_DlT_Default_Bw_Delay_Table_Cache_Proc) (void);
typedef DciT_Vendor 		(*Oms_DlT_Vendor_From_String_Get_Proc) (char* vendor_name);
typedef double 				(*Oms_DlT_Default_Delay_Get_Proc) (DciT_Iface_Type iface_type);
typedef double 				(*Oms_DlT_Default_Bandwidth_Get_Proc) (DciT_Iface_Type iface_type);
typedef int 				(*Oms_DlT_Default_Metric_Get_Proc) (DciT_Protocol source_protocol, 
														DciT_Protocol target_protocol, 
														DciT_Vendor vendor, char* os_version);

/* Function pointer declaration												*/	
extern Oms_DlT_Default_Metric_Table_Cache_Proc		Oms_Dl_Default_Metric_Cache;
extern Oms_DlT_Default_Bw_Delay_Table_Cache_Proc	Oms_Dl_Default_Bw_Delay_Cache;
extern Oms_DlT_Vendor_From_String_Get_Proc			Oms_Dl_Vendor_From_String_Get;
extern Oms_DlT_Default_Metric_Get_Proc				Oms_Dl_Default_Metric_Get;
extern Oms_DlT_Default_Delay_Get_Proc				Oms_Dl_Default_Delay_Get;
extern Oms_DlT_Default_Bandwidth_Get_Proc			Oms_Dl_Default_Bandwidth_Get;

/* Function pointer macros													*/	
#define Oms_Device_Default_Metric_Cache()						(Oms_Dl_Default_Metric_Cache())
#define Oms_Device_Default_Bw_Delay_Cache()						(Oms_Dl_Default_Bw_Delay_Cache())
#define Oms_Device_Vendor_From_String_Get(_vendor_name)			(Oms_Dl_Vendor_From_String_Get(_vendor_name))
#define Oms_Device_Default_Delay_Get(_iface_type)				(Oms_Dl_Default_Delay_Get(_iface_type))
#define Oms_Device_Default_Bandwidth_Get(_iface_type)			Oms_Dl_Default_Bandwidth_Get(_iface_type)
#define Oms_Device_Default_Metric_Get(_src_proto,_target_proto,_vendor,_os_version) (Oms_Dl_Default_Metric_Get(_src_proto,_target_proto,_vendor,_os_version))

/* Function prototypes	*/
OMSC_EXPORT	void*		Oms_Dl_Get_Symbol_From_Shared_Object (const char *libName, const char *funcName);
OMSC_EXPORT Compcode	Oms_Dl_Dci_Redist_Default_Metric_Init (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
