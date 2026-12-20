/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/dci.h (1571 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* dci.h */
/* This file defines the common typedefs and macros for DCI. */

#ifndef HDR_DCI_H
#define HDR_DCI_H

/***** Typedefs *****/

typedef enum DciT_Boolean
	{
	DciC_False = 0,
	DciC_True = 1
	} DciT_Boolean;

typedef enum DciT_Vendor
	{
	DciC_Vendor_Unknown = 0,
	DciC_Vendor_Cisco,
	DciC_Vendor_Juniper,
	DciC_Vendor_Extreme,
	DciC_Vendor_Foundry,		
	DciC_Vendor_Nortel,
	DciC_Vendor_Ascend,
	DciC_Vendor_Avici,
	DciC_Vendor_Brocade,
	DciC_Vendor_Cabletron,
	DciC_Vendor_Equipe,
	DciC_Vendor_Hp,
	Dci_Vendor_Lucent,
	DciC_Vendor_Nec,
	DciC_Vendor_Newbridge
	} DciT_Vendor;

// * Model Release requirement	* //
#define DCIC_MODEL_REL "14.5.A-January18-2008"

/* Define a DCI constant for unknown integer value.	*/
#define DCIC_VAL_INT_UNKNOWN	-1

/* This defines DCIC_NIL to be the proper value.	*/
/* This is used instead of the platform dependent	*/
/* C/C++ defined NULL.								*/
#if defined(__cplusplus)
#define DCIC_NIL	0
#else
#define DCIC_NIL	(void *)0
#endif

#ifdef DCI_COMMON_PKG_INTERNAL
#  define DCI_COMMON_DLLEXPORT DLLEXPORT
#else
#  define DCI_COMMON_DLLEXPORT DLLIMPORT
#endif

#define DCIC_PREFERENCE_GROUP_NAME_STR 			"DCI -- Model Assistant"
#define DCIC_PREFERENCE_LINK_MA_SHOW_SYMBOL	\
	"model_assistant.data_rate_symbols_show"


#define DCIC_IMPORT_SUBNET_STR      "Imported Network"
#define DCIC_TOP_IMPORT_SUBNET_STR  "top.Imported Network"
//#define DCIC_IMPORT_INFO_HNAME_STR  "top.Imported Network.import_information"
#define DCIC_TOP_STR				"top"
#define DCIC_IMPORT_INFO_HNAME_STR  "top.import_information"

#endif /* HDR_DCI_H */
