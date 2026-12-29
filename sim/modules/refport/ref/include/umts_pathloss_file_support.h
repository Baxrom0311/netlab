/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/umts_pathloss_file_support.h (3089 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of umts_layer1_mgr, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* umts_pathloss_file_support.h */
/* This file contains definitions for	*/
/* functions that will support the UMTS	*/
/* path loss data file use. 			*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


#ifndef _UMTS_PATHLOSS_FILE_SUPPORT_H_INCLUDED_
#define _UMTS_PATHLOSS_FILE_SUPPORT_H_INCLUDED_

#include <opnet.h>
#include "umts_defs.h"
#include "umts_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Obtain the host type so the 			*/
/* appropriate slash character is used.	*/
/* If Solaris host is defined set slash	*/
/* to true, otherwise set it to false	*/
/* (this means a backslash must be 		*/
/* used).								*/		
#if defined(HOST_SUN_SPARC_SOLAR)
#   define UMTSC_SLASH  OPC_TRUE
#else
#   define UMTSC_SLASH OPC_FALSE
#endif

/* Macro definitions 					*/

/* Extension for the pathloss files		*/	
#define UMTSC_NODEB_PATHLOSS_FILE_EXT	".pathloss.bin"
#define UMTSC_GLOBAL_PATHLOSS_FILE_EXT	".pathloss.gdf"

/* Type definitions	*/

/* Store the Node Bs path loss 			*/
/* information.							*/
typedef struct UmtsT_Bs_Pathloss
	{
	double			bs_long;
	double			bs_lat;
	int				x_num_ul_bin;
	int				y_num_ul_bin;
	int				x_num_lr_bin;
	int				y_num_lr_bin;
	int				sector_id;
	char**			bin_pathloss_array;			/* 2d array w. dimensions: num_bin_x, num_bin_y	*/
	} UmtsT_Cell_Pathloss;

/* Structure used to store the			*/
/* information contained in the global	*/
/* path loss file.						*/
typedef struct UmtsT_Pathloss_Datafile_Info
	{
	int				cell_count;
	int				num_bin_x;
	int				num_bin_y;
	double			lat_ul_bin_center;
	double			long_ul_bin_center;
	double			lat_lr_bin_center;
	double			long_lr_bin_center;
	double			bin_size;					/* in meters	*/
	UmtsT_Cell_Pathloss*	pathloss_array;		/* Array size is total_cell_count	*/
	} UmtsT_Pathloss_Datafile_Info;

/* Prototypes for functions defined 	*/
/* in umts_pathloss_file_support.ex.c.	*/

PrgT_Compcode	umts_pathloss_datafile_info_init (Log_Handle log_handle);
void			umts_pathloss_location_bin_xy_get (double longitude, double latitude, int* bin_x_ptr, int* bin_y_ptr);
double			umts_pathloss_array_value_get (int cell_id, int ue_id, double ue_long, double ue_lat, UmtsT_Comm_Direction comm_dir);
PrgT_Compcode	umts_pathloss_this_cell_info_update (Objid bs_objid, int cell_id_index, int sector_id, Log_Handle log_handle);
void			umts_global_tmp_pathloss_list_free ();

/* Functions for writing to the 		*/
/* Simulation Log.						*/
void			umts_node_b_pathloss_file_error_log_write (Log_Handle log_handle, char* pl_filename);
void			umts_node_b_pathloss_global_file_error_log_write (Log_Handle log_handle);
void			umts_node_b_pathloss_data_missing_error_log_write (Log_Handle log_handle);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


#endif /* _UMTS_PATHLOSS_FILE_SUPPORT_H_INCLUDED_ */
