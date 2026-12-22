/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_dl.ex.c (7827 bytes, 195 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_dl.ex.c: Generic support functions that can be used to load			*/
/* an external library by any module in DES									*/

/****************************************************************************/
/*        				Copyright (c) 2005-2008          					*/
/*     		OPNET Technologies, Inc. (A Delaware Corporation)  				*/
/*   					7255 Woodmont Av., Suite 250       					*/
/*      				Bethesda, MD 20814, U.S.A.     						*/
/*        	All Rights Reserved. OPNET product names are trademarks  		*/
/*     					of OPNET Technologies, Inc.      					*/
/****************************************************************************/

/***** Includes *****/
/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

#include 	<stdio.h>
#include 	<stdlib.h>
#include	<string.h>
#include	<opnet.h>
#include 	<prg.h>
#include 	<prg_dl.h>
#include	<oms_dl.h>

/* Global function pointer declaration										*/	
Oms_DlT_Default_Metric_Table_Cache_Proc		Oms_Dl_Default_Metric_Cache;
Oms_DlT_Default_Bw_Delay_Table_Cache_Proc	Oms_Dl_Default_Bw_Delay_Cache;
Oms_DlT_Vendor_From_String_Get_Proc			Oms_Dl_Vendor_From_String_Get;
Oms_DlT_Default_Metric_Get_Proc				Oms_Dl_Default_Metric_Get;
Oms_DlT_Default_Bandwidth_Get_Proc			Oms_Dl_Default_Bandwidth_Get;
Oms_DlT_Default_Delay_Get_Proc				Oms_Dl_Default_Delay_Get;

/****************************************************************************/
/* Name: 	Oms_Dl_Get_Symbol_From_Shared_Object							*/
/* Purpose:	To use a function defined in another library					*/
/*																			*/
/* Inputs:	libName 	= Name of the libray where the func is defined		*/
/*			funcName 	= Name of the func we want to call					*/
/*																			*/
/* Outputs:	Handle to the function of interest								*/
/*																			*/	
/* Returns:	A pointer to the function.										*/
/****************************************************************************/
OMSC_EXPORT void *
Oms_Dl_Get_Symbol_From_Shared_Object(const char *libName, const char *funcName)
	{
	void*				funcPtr = PRGC_NIL;
	PrgT_Dl_Shobj 		sharedObj;

	/* This function loads an external library and returns handle to any	*/
	/* function of interest from that library								*/	
	FIN (Oms_Get_Symbol_From_Shared_Object()); 
	
	/* Load the library of interest											*/
	if (prg_dl_shobj_load (libName, &sharedObj) == PrgC_Compcode_Failure)
		FRET (PRGC_NIL);

	/* Get pointer to the function required from this library				*/
	funcPtr = (void *)prg_dl_sym_get (&sharedObj, funcName);
	
	FRET (funcPtr);
	}

/****************************************************************************/
/* Name: 	Oms_Dl_Dci_Redist_Default_Metric_Init							*/
/* Purpose:	To load the DCI redist default metric library and to load		*/
/* 			all the procedures that will be used from this library			*/
/*																			*/
/* Inputs:	void															*/
/*																			*/
/* Outputs:	Compcode, indicating that loading of DCI external library was 	*/
/* 			successful or not												*/
/*																			*/	
/* Returns:	A compcode indicating success or failure						*/
/****************************************************************************/
OMSC_EXPORT Compcode
Oms_Dl_Dci_Redist_Default_Metric_Init()
	{
	PrgT_Dl_Shobj 						sharedObj;
	static Boolean						dci_redist_dl_load = OPC_FALSE;

	/* This function loads an external DCI redist default metric library	*/
	/* and cache all the useful procedures that can be used by simulation	*/
	FIN (Oms_Dl_Dci_Redist_Default_Metric_Init ()); 

	/* Do not do anything if this library has already been loaded			*/
	if (dci_redist_dl_load == OPC_TRUE)
		FRET (OPC_COMPCODE_SUCCESS);
		
	/* Load the library of interest											*/
	if (prg_dl_shobj_load ("dci_common_apis", &sharedObj) == PrgC_Compcode_Failure)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"External library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Set the flag that library has been loaded successfully				*/
	dci_redist_dl_load = OPC_TRUE;

	/* Get handle to default metric cache procedure							*/
	Oms_Dl_Default_Metric_Cache = (Oms_DlT_Default_Metric_Table_Cache_Proc) 
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Default_Metric_Cache_Init");

	/* Make sure handle is valid											*/
	if (Oms_Dl_Default_Metric_Cache == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Default_Metric_Cache_Init> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}
		
	/* Cache the default metrics from tables in GDF file					*/
	Oms_Dl_Default_Metric_Cache ();

	/* Get handle to default delay and bandwidth cache procedure			*/
	Oms_Dl_Default_Bw_Delay_Cache = (Oms_DlT_Default_Bw_Delay_Table_Cache_Proc) 
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Default_Bandwidth_And_Delay_Cache_Init");

	/* Make sure handle is valid											*/
	if (Oms_Dl_Default_Bw_Delay_Cache == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Default_Bandwidth_And_Delay_Cache_Init> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Cache the default metrics from tables in GDF file					*/
	Oms_Dl_Default_Bw_Delay_Cache ();

	/* Get handle to default metric cache procedure							*/
	Oms_Dl_Vendor_From_String_Get = (Oms_DlT_Vendor_From_String_Get_Proc)
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Vendor_From_String_Get");

	/* Make sure handle is valid											*/
	if (Oms_Dl_Vendor_From_String_Get == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Vendor_From_String_Get> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Get handle to default metric get procedure							*/
	Oms_Dl_Default_Metric_Get = (Oms_DlT_Default_Metric_Get_Proc)
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Default_Metric_Get");

/* Make sure handle is valid											*/
	if (Oms_Dl_Default_Metric_Get == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Default_Metric_Get> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Get handle to default bandwidth get procedure						*/
	Oms_Dl_Default_Bandwidth_Get = (Oms_DlT_Default_Bandwidth_Get_Proc)
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Default_Bandwidth_From_Iface_Type_Get");

	/* Make sure handle is valid											*/
	if (Oms_Dl_Default_Bandwidth_Get == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Default_Bandwidth_From_Iface_Type_Get> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Get handle to default delay get procedure							*/
	Oms_Dl_Default_Delay_Get = (Oms_DlT_Default_Delay_Get_Proc)
										prg_dl_sym_get (&sharedObj, "Dci_Redist_Default_Delay_From_Iface_Type_Get");

	/* Make sure handle is valid											*/
	if (Oms_Dl_Default_Delay_Get == OPC_NIL)
		{
#ifndef OPD_NO_DEBUG
		op_sim_error (OPC_SIM_ERROR_WARNING, "In function Oms_Dl_Dci_Redist_Default_Metric_Init",
			"Procedure <Dci_Redist_Default_Delay_From_Iface_Type_Get> from external library <dci_common_apis> could not be loaded.");
#endif
		FRET (OPC_COMPCODE_FAILURE);
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

