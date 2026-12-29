/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/umts/umts_pathloss_file_support.ex.c (23244 bytes, 658 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for umts_layer1_mgr.
 */
/* umts_pathloss_file_support.ex.c 					*/
/* This file contains implementations for functions	*/
/* that are	called by various UMTS process models 	*/
/* when pathloss values	are read in from pathloss 	*/
/* data files (pre-defined format).					*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include "umts_pathloss_file_support.h"
#include "umts_support.h"
#include "umts_defs.h"

#include <opnet.h>
#include <prg_prototypes.h>
#include <prg.h>


/** Global variables and their initializations.		**/
static Prg_List*						global_tmp_pathloss_lptr;
static UmtsT_Pathloss_Datafile_Info*	global_pathloss_info_ptr;

UmtsT_Pathloss_Comp_Mode				global_pathloss_mode;
char*									global_pathloss_dir;


/** Function definition								**/

static Boolean
umts_pathloss_bs_info_file_valid (char* param_buf)
	{
	/** Perfrom a validation of the file contents.	**/
	FIN (umts_pathloss_bs_info_file_valid (param_buf));

	/* The first line in the file starts with 		*/
	/* "BS_Lat".									*/
	if (strncmp (param_buf, "BS_Lat", 6) != 0)
		FRET (OPC_FALSE);

	FRET (OPC_TRUE);
	}

static Boolean
umts_pathloss_global_info_file_valid (char* param_buf)
	{
	/** Perfrom a validation of the file contents.	**/	
	FIN (umts_pathloss_global_info_file_valid (param_buf));

	/* The first line in the file starts with 		*/
	/* "Num_Bin_X".									*/
	if (strncmp (param_buf, "Num_Bin_X", 9) != 0)
		FRET (OPC_FALSE);

	FRET (OPC_TRUE);
	}

char*
umts_pathloss_global_file_param_value_get (Prg_List* file_lptr)
	{
	char*		param_value = OPC_NIL;
	char*		param_ptr = OPC_NIL;
	Prg_List*	param_lptr = OPC_NIL;

	/** This function is used to read the parameter	**/
	/** values from	the global pathloss file. The 	**/
	/** file textlist is passed in.Each line 		**/
	/** consists of 2 tokens (parameter name, and	**/
	/** parameter value) separated by a colon. The 	**/
	/** function returns the parameter value string,**/
	/** which is handled appropriately (and then 	**/
	/** de-allocated) by the caller.				**/
	FIN (umts_pathloss_global_file_param_value_get (Prg_List*));

	param_ptr = (char*) op_prg_list_remove (file_lptr, OPC_LISTPOS_HEAD);
	param_lptr = op_prg_str_decomp (param_ptr, ":");
	param_value = (char*) prg_list_remove (param_lptr, 1);

	op_prg_list_free (param_lptr);
	op_prg_mem_free (param_lptr);
	op_prg_mem_free (param_ptr);

	FRET (param_value);
	}

static PrgT_Compcode 
umts_pathloss_global_info_file_read ()
	{
	char*			param_value = OPC_NIL; 
	List*			file_lptr = OPC_NIL;

	/** There is one file that has global info i.e.	**/
	/** area (lat/long) for which data is available,**/
	/** number of bins, (x, y directions), bin size.**/
	FIN (umts_pathloss_global_info_file_read ());

	file_lptr = op_prg_gdf_read ("globalinfo.pathloss");
	
	if (prg_list_size (file_lptr) < 1)
		FRET (PrgC_Compcode_Failure);

	param_value = umts_pathloss_global_file_param_value_get (file_lptr);
	global_pathloss_info_ptr->num_bin_x = atoi (param_value);
	op_prg_mem_free (param_value);

	param_value = umts_pathloss_global_file_param_value_get (file_lptr);
	global_pathloss_info_ptr->num_bin_y = atoi (param_value);
	op_prg_mem_free (param_value);

	param_value = umts_pathloss_global_file_param_value_get (file_lptr);
	global_pathloss_info_ptr->lat_ul_bin_center = atof (param_value);
	op_prg_mem_free (param_value);

	param_value = umts_pathloss_global_file_param_value_get (file_lptr);
	global_pathloss_info_ptr->long_ul_bin_center = atof (param_value);
	op_prg_mem_free (param_value);

	param_value = umts_pathloss_global_file_param_value_get (file_lptr);
	global_pathloss_info_ptr->bin_size = atoi (param_value);
	op_prg_mem_free (param_value);
	
	/* De-allocate the list and the list ptr.		*/
	op_prg_list_free (file_lptr);
	op_prg_mem_free (file_lptr);

	FRET (PrgC_Compcode_Success);
	}

static PrgT_Compcode 
umts_pathloss_bs_info_file_read (Log_Handle log_handle)
	{
	double			az, bs_long = 0.0, bs_lat = 0.0;
	int				n, num_sectors = 0;
	int				length = 0;
	int				i, j, k, x_dim, y_dim, y_index;
	int				x_num_ul_bin = 0, y_num_ul_bin = 0; 
	int				x_num_lr_bin = 0, y_num_lr_bin = 0;
	int				x_bs_bin, y_bs_bin;
	int				x_bin_count = 0, y_bin_count = 0;
	char			c;
	char*			param_value = OPC_NIL; 
	char			param_buf [2056]; 
	FILE*			pl_fptr = OPC_NIL;
	UmtsT_Cell_Pathloss*	pl_ptr = OPC_NIL;
	Prg_List*		pl_files_lptr = OPC_NIL;
	char*			filename = OPC_NIL;
	char			complete_filename [512];
	int				file_index, num_files = 0, num_valid_files = 0;

	/** Reads the pathloss/base station file. It 	**/
	/** returns the number of sectors that were 	**/
	/** read for this base station.					**/
	FIN (umts_pathloss_bs_info_file_read ());

	pl_files_lptr = prg_dir_contents (global_pathloss_dir);
	num_files = prg_list_size (pl_files_lptr);
	
	x_bin_count = global_pathloss_info_ptr->num_bin_x;
	y_bin_count = global_pathloss_info_ptr->num_bin_y;

	/* Loop through the above files and read 		*/
	/* pathloss files (*.pathloss.bin).				*/
	for (file_index = 0; file_index < num_files; file_index++)
		{
		filename = (char*) op_prg_list_access (pl_files_lptr, file_index);

		/* Do not read GlobalBinInfo.pl.gdf here 	*/
		/* (it has already been read).				*/
		if (strcmp (filename, "globalinfo.pathloss.gdf") == 0)
			{      
			continue;
			}

		if (strcmp ((filename + strlen (filename) - strlen (UMTSC_NODEB_PATHLOSS_FILE_EXT)), 
			UMTSC_NODEB_PATHLOSS_FILE_EXT) != 0)
			{
			continue;
			}

		/* Construct the full name of this file 	*/
		/* (filename + path). Use the apropriate 	*/
		/* symbol to separate directory names 		*/
		/* (\ for Windows systems; / for solaris 	*/
		/* systems).								*/
		if (UMTSC_SLASH)
			sprintf (complete_filename, "%s/%s", global_pathloss_dir, filename);
		else
			sprintf (complete_filename, "%s\\%s", global_pathloss_dir, filename);
		
		/* Open the path loss file for reading. If	*/
		/* the operation fails: continue.			*/
		if ((pl_fptr = fopen (complete_filename, "r")) == OPC_NIL)
			continue;

		/* Basic error checking here -- make sure 	*/
		/* that we are looking at files with 		*/
		/* correct format.							*/
		length = fread (param_buf,1,50,pl_fptr);

		if (!umts_pathloss_bs_info_file_valid (param_buf))
			{
			/* Log message, close the file, and 	*/
			/* continue.							*/
			umts_node_b_pathloss_file_error_log_write (log_handle, complete_filename);

			fclose (pl_fptr);
			continue;
			}

		param_value = param_buf + 30;
		bs_lat = atof (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		bs_long = atof (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		num_sectors = atoi (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		az = atof (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		x_num_ul_bin = atoi (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		y_num_ul_bin = atoi (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		x_num_lr_bin = atoi (param_value);

		length = fread (param_buf,1,50,pl_fptr);
		param_value = param_buf + 30;
		y_num_lr_bin = atoi (param_value);

		/* The x and y bin numbers are relative to	*/
		/* the BS bin. Calculate the BS bin and x	*/
		/* and y bin numbers according to the 		*/
		/* global bins.								*/
		umts_pathloss_location_bin_xy_get (bs_long, bs_lat, &x_bs_bin, &y_bs_bin);

		x_num_ul_bin = (x_bs_bin > x_num_ul_bin ? x_bs_bin - x_num_ul_bin : 0);
		y_num_ul_bin = (y_bs_bin > y_num_ul_bin ? y_bs_bin - y_num_ul_bin : 0);
		x_num_lr_bin = (x_bs_bin + x_num_lr_bin <= x_bin_count ? x_bs_bin + x_num_lr_bin : x_bin_count);
		y_num_lr_bin = (y_bs_bin + y_num_lr_bin <= y_bin_count ? y_bs_bin + y_num_lr_bin : y_bin_count);

		x_dim = x_num_lr_bin - x_num_ul_bin + 1;
		y_dim = y_num_lr_bin - y_num_ul_bin + 1;

		for (n = 0; n < num_sectors; n++)
			{
			pl_ptr = (UmtsT_Cell_Pathloss*) op_prg_mem_alloc (sizeof (UmtsT_Cell_Pathloss));
			pl_ptr->bin_pathloss_array = (char**) op_prg_mem_alloc (sizeof (char*) * y_dim);
			for (y_index = 0; y_index < y_dim; y_index++)
				{
				pl_ptr->bin_pathloss_array [y_index] = (char*) op_prg_mem_alloc (sizeof (char) * x_dim);
				}

			pl_ptr->bs_long = bs_long;
			pl_ptr->bs_lat = bs_lat;
			pl_ptr->sector_id = n + 1;

			pl_ptr->x_num_ul_bin = x_num_ul_bin;
			pl_ptr->y_num_ul_bin = y_num_ul_bin;
			pl_ptr->x_num_lr_bin = x_num_lr_bin;
			pl_ptr->y_num_lr_bin = y_num_lr_bin;

			/* Read the pathloss data for the bins	*/
			for (i = y_dim - 1; i >= 0; i--)
				{
				length = fread (param_buf, 1, x_dim, pl_fptr);

				for (j = 0; j < x_dim; j++)
					{
					c = param_buf [j];
					k = c;				
					pl_ptr->bin_pathloss_array [i][j] = k;
					}
				}

			/* Insert into the global list.			*/
			op_prg_list_insert (global_tmp_pathloss_lptr, pl_ptr, OPC_LISTPOS_TAIL); 
			}

		/* Keep a count of the valid files read.	*/
		num_valid_files++;

		/* Close the file - get ready for the next 	*/
		/* one.										*/
		fclose (pl_fptr);
		}

	if (num_valid_files < 1)
		{
		FRET (PrgC_Compcode_Failure);
		}
	else {
		FRET (PrgC_Compcode_Success);
		}
	}


PrgT_Compcode		
umts_pathloss_datafile_info_init (Log_Handle log_handle)
	{
	/* Read the pathloss information from the 		*/
	/* files: there is	one file with global 		*/
	/* information, and other files that are one 	*/
	/* for each base station -- with pathloss 		*/
	/* values for the different sectors				*/
	FIN (umts_pathloss_datafile_info_init (log_handle));

	if (global_pathloss_info_ptr)
		FRET (PrgC_Compcode_Success);

	if (!global_tmp_pathloss_lptr)
		global_tmp_pathloss_lptr = op_prg_list_create ();

	/* Pathloss data files list	*/
	global_pathloss_info_ptr = (UmtsT_Pathloss_Datafile_Info *) op_prg_mem_alloc (sizeof (UmtsT_Pathloss_Datafile_Info));
	if (umts_pathloss_global_info_file_read () == PrgC_Compcode_Failure)
		{
		/* Write to simulation log and end 			*/
		/* simulation.								*/
		umts_node_b_pathloss_global_file_error_log_write (log_handle);
		op_sim_end ("Error reported by Node-B process model: ",
			"Unable to read global pathloss data file (GlobalBinInfo.pl.gdf).",
			OPC_NIL, OPC_NIL);

		FRET (PrgC_Compcode_Failure);
		}

	if (umts_pathloss_bs_info_file_read (log_handle) == PrgC_Compcode_Failure)
		{
		FRET (PrgC_Compcode_Failure);
		}

	global_pathloss_info_ptr->cell_count = global_cell_count;
	global_pathloss_info_ptr->pathloss_array = (UmtsT_Cell_Pathloss*) op_prg_mem_alloc (
		sizeof (UmtsT_Cell_Pathloss) * global_cell_count);

	FRET (PrgC_Compcode_Success);
	}


void
umts_pathloss_location_bin_xy_get (double longitude, double latitude, int* bin_x_ptr, int* bin_y_ptr)
	{
	double		long_offset_from_ul = 0.0, lat_offset_from_ul = 0.0;
	double		x_dist = 0.0, y_dist = 0.0;

	/** This function is passed in location info (lat/long) and it returns	**/
	/** the bin_x and bin_y values. This function is called for the base	**/
	/** station when reading the lat/long values from the pathoss file, and	**/
	/** for the UE when pathloss values need to be updated for that UE.		**/
	FIN (umts_pathloss_location_bin_xy_get (longitude, latitude, bin_x_ptr, bin_y_ptr));

	/* Initialize bin_x_ptr and bin_y_ptr values							*/
	*bin_x_ptr = -1;
	*bin_y_ptr = -1;

	long_offset_from_ul = longitude - global_pathloss_info_ptr->long_ul_bin_center;
	lat_offset_from_ul = latitude - global_pathloss_info_ptr->lat_ul_bin_center;
	
	/* It is possible that the point is in the outer side of the lower left	*/
	/* or lower-right bin center. In that case the offset will be negative.	*/
	if (long_offset_from_ul > 0.0 && lat_offset_from_ul > 0.0)
		{
		Prg_Geo_Degrees_To_Distances_Convert (longitude, latitude, 
			long_offset_from_ul, lat_offset_from_ul,
			PrgC_Unit_Meters_Type, &x_dist, &y_dist);

		x_dist += global_pathloss_info_ptr->bin_size/2.0;
		y_dist += global_pathloss_info_ptr->bin_size/2.0;

		*bin_x_ptr = ceil (x_dist/global_pathloss_info_ptr->bin_size);
		*bin_y_ptr = ceil (y_dist/global_pathloss_info_ptr->bin_size);
		}

	FOUT;
	}


double		
umts_pathloss_array_value_get (int cell_id_index, int ue_id, 
	double ue_long, double ue_lat, UmtsT_Comm_Direction comm_dir)
	{
	int						bin_x = 0;
	int						bin_y = 0;
	char					pathloss_ch;
	double					pathloss_val = OPC_DBL_INFINITY;
	UmtsT_Cell_Pathloss		cell_pathloss;
	int						i, j;
	char					err_str [128];

	/** This function calculates the bin_x and bin_y for the UE from its	**/
	/** location information. Using that, and the UE ID, it returns the		**/
	/** pathloss value for the specified cell and comm direction i.e.		**/
	/** Uplink/Downlink.	This function is called when the pathloss values**/
	/** need to be updated: (1) when global uplink table is being setup,	**/
	/** and (2) when table update is required due to UE movement.			**/
	FIN (umts_pathloss_array_value_get (cell_id_index, ue_id, ue_long, ue_lat));

	if (!global_pathloss_info_ptr)
		{
		op_sim_end ("Trying to get datafile pathloss information, when none was read.", 
			OPC_NIL, OPC_NIL, OPC_NIL);
		FRET (0);
		}
	
	/* Based on the lat/long of the UE, calculate the bins (x and y)		*/
	umts_pathloss_location_bin_xy_get (ue_long, ue_lat, &bin_x, &bin_y); 
	if (bin_x < 0 || bin_y < 0)
		{
		sprintf (err_str, "UE longitude/latitude (%f/%f)", ue_long, ue_lat);
		op_sim_end (err_str, 
			"lies outside the bin area specified by the globalinfo.pathloss.gdf file.", 
			OPC_NIL, OPC_NIL);
		}

	/* Get the pathloss info corresponding to this cell_id.					*/
	if (cell_id_index >= global_pathloss_info_ptr->cell_count)
		FRET (pathloss_val);

	cell_pathloss = global_pathloss_info_ptr->pathloss_array [cell_id_index];

	if (bin_x < cell_pathloss.x_num_ul_bin || bin_x > cell_pathloss.x_num_lr_bin ||
		bin_y < cell_pathloss.y_num_ul_bin || bin_y > cell_pathloss.y_num_lr_bin)
		FRET (pathloss_val);

	j = bin_x - cell_pathloss.x_num_ul_bin;
	i = bin_y - cell_pathloss.y_num_ul_bin;
	pathloss_ch = cell_pathloss.bin_pathloss_array [i] [j];
	pathloss_val = (double) pathloss_ch;

	if (pathloss_val < 0)
		{
		pathloss_val += 256.0;
		}

	pathloss_val = pow (10, pathloss_val / 10.0); 

	FRET (pathloss_val);
	}


PrgT_Compcode
umts_pathloss_this_cell_info_update (Objid bs_objid, int cell_id_index, int sector_id, 
	Log_Handle log_handle)
	{
	int						i, list_size = 0;
	double					bs_longitude = 0.0, bs_latitude = 0.0;
	UmtsT_Cell_Pathloss*	tmp_pl_ptr = OPC_NIL;
	double					diff_long = 0.0, diff_lat = 0.0;
	double					eps = 0.001;

	/** When the pathloss values are read from the file and placed in	**/
	/** the list global_pathloss_tmp_lptr, they are not in any order. 	**/
	/** They need to be in the pathloss_array, indexed by the 			**/
	/** cell_id_index. Given the bs objid and the sector id, find and 	**/
	/** remove the corresponding element from the pathloss_tmp_list and	**/
	/** place it in the pathloss_array [cell_id_index].					**/
	FIN (umts_pathloss_this_cell_info_update (Objid bs_objid, int cell_id_index, int sector_id));

	if (!global_tmp_pathloss_lptr || !global_pathloss_info_ptr)
		FRET (PrgC_Compcode_Failure);

	/* cell_id_index should be within the size of the pathloss_array.	*/
	if (cell_id_index >= global_pathloss_info_ptr->cell_count)
		FRET (PrgC_Compcode_Failure);

	op_ima_obj_attr_get (bs_objid, "x position", &bs_longitude);
	op_ima_obj_attr_get (bs_objid, "y position", &bs_latitude);

	list_size = op_prg_list_size (global_tmp_pathloss_lptr);
	for (i = 0; i < list_size; i++)
		{
		tmp_pl_ptr = (UmtsT_Cell_Pathloss*) op_prg_list_access (global_tmp_pathloss_lptr, i);

		/* Compare the BS long/lat and the sector id.					*/
		diff_long = fabs (tmp_pl_ptr->bs_long - bs_longitude);
		diff_lat = fabs (tmp_pl_ptr->bs_lat - bs_latitude);

		if (diff_long < eps && diff_lat < eps && tmp_pl_ptr->sector_id == sector_id)
			{
			tmp_pl_ptr = (UmtsT_Cell_Pathloss*) op_prg_list_remove (global_tmp_pathloss_lptr, i);

			/* Insert into the pathloss_array in global_pathloss_array.	*/
			global_pathloss_info_ptr->pathloss_array [cell_id_index] = *tmp_pl_ptr;
			
			FRET (PrgC_Compcode_Success);
			}
		}

	/* Write log message and and return Failure code.					*/ 
	umts_node_b_pathloss_data_missing_error_log_write (log_handle);

	FRET (PrgC_Compcode_Failure);
	}

void
umts_global_tmp_pathloss_list_free ()
	{
	int						i, size = 0;
	UmtsT_Cell_Pathloss*	pl_ptr = OPC_NIL;
	
	/** When the pathloss values are read from the file and placed in	**/
	/** When using pathloss file mode, all pathloss files in the		**/
	/** pathloss file folder are read and info stored in a list. Later,	**/
	/** each cell seeks its corresponding info in the above list and	**/
	/**and places it in array (indexed by cell ID index). Any elements	**/
	/** left in the list need to be removed -- as that implies that		**/
	/** there are no corresponding cells for that. The above is			**/
	/** accomplished by this function.									**/
	FIN (umts_global_tmp_pathloss_list_free ());

	if (!global_tmp_pathloss_lptr)
		FOUT;

	size = op_prg_list_size (global_tmp_pathloss_lptr);
	for (i = 0; i < size; i++)
		{
		pl_ptr = (UmtsT_Cell_Pathloss*) op_prg_list_remove (global_tmp_pathloss_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (pl_ptr);
		}

	op_prg_mem_free (global_tmp_pathloss_lptr);
	global_tmp_pathloss_lptr = OPC_NIL;

	FOUT;
	}


void
umts_node_b_pathloss_file_error_log_write (Log_Handle log_handle, char* pl_filename)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user that a specific pathloss file cannot be	**/
	/** opened or read correctly.									**/
	FIN (umts_node_b_pathloss_file_error_log_write (log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  Error reading Node-B pathloss file (%s).             \n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  When using pathloss from data files, pathloss        \n"
		"  information per Node-B is read from .pathloss.bin    \n"
		"   files in a folder specified by the simulation       \n"
		"  attribute \"UMTS Pathloss File Location\".           \n"
		"  This file either cannot be opened or is not of the   \n"
		"  the correct format.                                  \n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Check that a valid folder has been defined for    \n"
		"  the simulation attribute \"UMTS Pathloss File Location\"\n"
		"  and pathloss files are present in that folder.       \n"
		"  The above folder needs to be a model directory.      \n"
		"  Check that from the Preferences. Also ensure that    \n"
		"  the above files have the expected format.            \n"
		"  2. Use directional antenna based pathloss computation\n"
		"  mode from the simulation attribute \"UMTS Path Loss  \n"
		"  Mode\".                                            	\n"
		"                                                    	\n"			
		"ACTION(S):                                            	\n"
		"  Parsing of the above pathloss data file will be		\n"
		"  skipped.											    \n",
		pl_filename);
	
	FOUT;
	}

void
umts_node_b_pathloss_global_file_error_log_write (Log_Handle log_handle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user that the global info pathloss file cannot	**/
	/** be opened or read correctly.								**/
	FIN (umts_node_b_pathloss_global_file_error_log_write (log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  Error reading Node-B global pathloss information.    \n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  When using pathloss from data files, global          \n"
		"  pathloss information is read from the file           \n"
		"  GlobalBinInfo.pl.gdf in a folder specified by the    \n"
		"  simulation attribute \"UMTS Pathloss File Location\".\n"
		"  This file is either not available, cannot be opened  \n"
		"  or is not of the expected format.                    \n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Check that a valid folder has been defined for    \n"
		"  the simulation attribute \"UMTS Pathloss File Location\"\n"
		"  and globalinfo.pathloss.gdf is present in that folder.\n"
		"  The above folder needs to be a model directory.      \n"
		"  Check that from the Preferences. Also ensure that    \n"
		"  the above file has the expected format.              \n"
		"  2. Use distance-based pathloss computation mode from \n"
		"  the simulation attribute \"UMTS Path Loss Mode\".    \n"
		"                                                      	\n"
		"ACTION(S):                                            	\n"
		"  Reporting process model will terminate the			\n"
		"  simulation.											\n");

	FOUT;
	}

void
umts_node_b_pathloss_data_missing_error_log_write (Log_Handle log_handle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user that the pathloss info for a specific  	**/
	/** Node-B cannot be found in the data read from the pathloss	**/
	/** files in the pathloss folder.								**/
	FIN (umts_node_b_pathloss_data_missing_error_log_write (log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  Pathloss data not found for this Node-B.             \n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  Pathloss information has been read from data files,  \n"
		"  but no information was found for the above Node-B.   \n"
		"  The pathloss files (*.pathloss.bin) are required     \n"
		"  to be in the folder specified by the simulation      \n"
		"  attribute \"UMTS Pathloss File Location\".           \n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Check that a valid folder has been defined for    \n"
		"  the simulation attribute \"UMTS Pathloss File Location\"\n"
		"  and pathloss files are present in that folder.       \n"
		"  The above folder needs to be a model directory.      \n"
		"  Check that from the Preferences. Also ensure that    \n"
		"  the above files have the expected format.            \n"
		"  2. Use directional antenna-based pathloss computation\n"
		"  mode from the simulation attribute \"UMTS Path Loss  \n"
		"  Mode\".                                              \n"
		"                                                      	\n"
		"ACTION(S):                                            	\n"
		"  Reporting process model will terminate the			\n"
		"  simulation.											\n"
		);

	FOUT;
	}

