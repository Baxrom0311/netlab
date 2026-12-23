/* PROVENANCE: the reference's own process model docsis/docsis_attribute_definer.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m docsis_attribute_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (60798 bytes, 1449 lines as generated; sha256 254c1ca88543e238dd8c52fb6e69ddf54eac58802a0cbe807b56ff97c6fff666).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_attribute_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: docsis_attribute_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_attribute_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A71 6B2B1A71 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Includes.				**/
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <opnet.h>
#include "docsis_log_support.h"
#include <docsis_qos.h>
#include <docsis_constants.h>
#include <oms_data_def.h>
#include <oms_data_def_ds_defs.h>
#include <oms_pr.h>

/** Define constants.	**/
#define	DOCSISC_TCP_HEADER_SIZE			20.00
#define	DOCSISC_UDP_HEADER_SIZE			8.00
#define	DOCSISC_IP_HEADER_SIZE			20.00
#define	DOCSISC_ETHERNET_HEADER_SIZE 	14.00
#define	DOCSISC_NOT_SUPPRESSED			0.0
#define DOCSISC_BITS_PER_BYTE			8.0

typedef enum
	{
	DocsisC_PHS_TCP = 1,
	DocsisC_PHS_UDP,
	DocsisC_PHS_None
	} DocsisT_PHS_Transport_Type;

/** Function definition.	**/
static void						attr_def_phs_profile_info_parse ();
static void						attr_def_upstream_physical_profile_info_parse ();
static void						attr_def_map_profile_info_parse ();
static void						attr_def_pmd_ohd_profile_info_parse ();
static void					 	attr_def_get_profile_details (const char* attr_name, Objid attr_objid, DocsisT_PMD_Ohd_Profile_Info** pmd_ohd_attr_ptr);
static void						attr_def_modulation_profile_info_parse ();
static void						attr_def_dnstrm_ch_profile_info_parse ();

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_objid                                        ;
	} docsis_attribute_definer_state;

#define my_objid                		op_sv_ptr->my_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_attribute_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_attribute_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/****** Function to parse the PHS Profiles attribute and fill the data structure in the OMS database *****/

static void
attr_def_phs_profile_info_parse ()
	{
	int							num_profiles;
	int 						phs_row_index;
	Objid						phs_info_objid;
	Objid						phs_row_objid;
	Objid						sup_details_info_objid;
	Objid						sup_details_row_objid;
	double						suppress_size;
	DocsisT_PHS_Profile_Info*	phs_attr_ptr;
	DocsisT_PHS_Transport_Type	transport_header_sup;
	Boolean						ip_header_sup;
	Boolean						ethernet_header_sup;
	/*	temp_name [] holds the name of the profile temporarily	*/
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation*/
	/*	so that when the user enters more than					*/
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters			*/
	/*	it can be detected and a log message written			*/
	char						temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int							profile_name_alloc_size;
	
	/**	This function reads through the 'PHS Profile' sub attribute. It then	**/
	/**	registers the value with the central database 							**/
	FIN (attr_def_phs_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "PHS Profile"	*/
	op_ima_obj_attr_get (my_objid, "PHS Profiles", &phs_info_objid);
	
	/*	Determine the number of profiles defined under "PHS Profile"	*/
	num_profiles = op_topo_child_count (phs_info_objid, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
	if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT))
		{
		/** Exceed the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("PHS");
		}
	
	/*	Loop through the number of PHS Profile entries and read the values in	*/
	for (phs_row_index = 0; phs_row_index < num_profiles; phs_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (phs_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		phs_attr_ptr = (DocsisT_PHS_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_PHS_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		phs_row_objid = op_topo_child (phs_info_objid, OPC_OBJTYPE_GENERIC, phs_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (phs_row_objid, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "PHS profile");
			
			/*	Restrict the allocate size to the maximum limit	*/
			profile_name_alloc_size = DOCSISC_MAX_PROFILE_NAME_LENGTH;
			
			/*	Allocate memory for the maximum name size	*/
			phs_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (phs_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			phs_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (phs_attr_ptr->profile_name, temp_name);
			}
			
		/*	Get the handle to compound attribute "Suppression Details"	*/
		op_ima_obj_attr_get (phs_row_objid, "Suppression Details", &sup_details_info_objid);
		
		/*	Get access to the sub-attributes of "Suppression Details"	*/
		sup_details_row_objid = op_topo_child (sup_details_info_objid, OPC_OBJTYPE_GENERIC, 0);	
		
		/*	Get the value of "Transport Protocol Header"	*/
		op_ima_obj_attr_get (sup_details_row_objid, "Transport Protocol Header", &transport_header_sup);
		
		/*	Get the value of "Internet Protocol Header"	*/
		op_ima_obj_attr_get (sup_details_row_objid, "Internet Protocol Header", &ip_header_sup);

		/*	Get the value of "Ethernet Header"	*/
		op_ima_obj_attr_get (sup_details_row_objid, "Ethernet Header", &ethernet_header_sup);
		
		/*	The total value of the suppressed header is calculated below	*/
		suppress_size = DOCSISC_NOT_SUPPRESSED;
		
		if	(transport_header_sup == DocsisC_PHS_TCP)
			{
			suppress_size += DOCSISC_TCP_HEADER_SIZE;
			}
		else if (transport_header_sup == DocsisC_PHS_UDP)
			{
			suppress_size += DOCSISC_UDP_HEADER_SIZE;
			}
		if	(ip_header_sup)
			{
			suppress_size += DOCSISC_IP_HEADER_SIZE;
			}
		if	(ethernet_header_sup)
			{
			suppress_size += DOCSISC_ETHERNET_HEADER_SIZE;
			}
		
		/*	store the size to be suppressed into the database	*/
		phs_attr_ptr->header_suppress_size = suppress_size * DOCSISC_BITS_PER_BYTE;
		
		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("PHS Profiles", phs_attr_ptr->profile_name, phs_attr_ptr);
		}
	
	/*	Once all the values are entered, insert a default value that takes care of 	*/
	/*	enteries that the user makes, that are not listed in the profile table		*/
	
	/* Allocate memory for the entry.	*/
	phs_attr_ptr = (DocsisT_PHS_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_PHS_Profile_Info));
	
	phs_attr_ptr->profile_name 			= (char*) op_prg_mem_alloc (strlen ("DefaultPHS#:") + DOCSISC_EOL_SIZE);
	phs_attr_ptr->profile_name 			= (char*)"DefaultPHS#";
	phs_attr_ptr->header_suppress_size 	= DOCSISC_NOT_SUPPRESSED;
	
	/* Finally, insert the entry into the database.	*/
	oms_data_def_entry_insert ("PHS Profiles", phs_attr_ptr->profile_name, phs_attr_ptr);
	
	FOUT;
	}	


/****** Function to parse the Upstream Physical Profiles attribute and fill the data structure in the OMS database *****/
static void
attr_def_upstream_physical_profile_info_parse ()
	{
	int							num_profiles;
	int 						upstream_physical_row_index;
	Objid						temp_objid_level1_info;
	Objid						temp_objid_level2;
	Objid						temp_objid_level2_info;
	Objid						temp_objid_level3;
	Objid						temp_objid_level3_info;
	Objid						temp_objid_level4;
	Objid						temp_objid_level4_info;
	Objid						temp_objid_level5;

	DocsisT_Upstrm_Phy_Profile_Info*	upstream_physical_attr_ptr;
	
	/*	temp_name [] holds the name of the profile temporarily	*/
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation*/
	/*	so that when the user enters more than					*/
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters				*/
	/*	it can be detected and a log message written			*/
	
	
	char						temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int							profile_name_alloc_size;
	int							modulation_name_alloc_size;
	
	char 						ch_modulation[DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EOL_SIZE];
	
	double 						ch_data_rate;
	double 						ch_channel_width;
	double 						ch_center_frequency;
	int							ch_bytes_per_minislot;
	double						ch_ucd_interarrival_time;
	Boolean						ch_frag_support;
	Boolean						ch_conc_support;
	int							ch_min_frag_size;
		
	/**	This function reads through the 'Upstream Physical Profiles' attribute. **/
	/**	It then	registers the value with the central database 					**/
	FIN (attr_def_upstream_physical_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "Upstream Physical Profiles"	*/
	op_ima_obj_attr_get (my_objid, "Upstream Physical Profiles", &temp_objid_level1_info);
	
	/*	Determine the number of profiles defined under "Upstream Physical Profiles"	*/
	num_profiles = op_topo_child_count (temp_objid_level1_info, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
			
	if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT)) 
		{
		/** Exceeded the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("Upstream Phy");
		}
	
	/*	Loop through the number of Upstream Physical Profile entries and read the values in	*/
	for (upstream_physical_row_index = 0; upstream_physical_row_index < num_profiles; upstream_physical_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (upstream_physical_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		upstream_physical_attr_ptr = (DocsisT_Upstrm_Phy_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Upstrm_Phy_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		temp_objid_level2 = op_topo_child (temp_objid_level1_info, OPC_OBJTYPE_GENERIC, upstream_physical_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "Upstream Phy profile");
						
			
			/*	Allocate memory for the maximum name size	*/
			upstream_physical_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (upstream_physical_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			upstream_physical_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (upstream_physical_attr_ptr->profile_name, temp_name);
			}
		
		/*	Get the handle to compound attribute "Channel Details"	*/
		op_ima_obj_attr_get (temp_objid_level2, "Channel Details", &temp_objid_level2_info);
		
		/*	Get access to the sub-attributes of "Channel Details"	*/
		/************************************************************/
		temp_objid_level3 = op_topo_child (temp_objid_level2_info, OPC_OBJTYPE_GENERIC, 0);	
		

		/*	Get the handle to the "Physical Parameters" attribute */
		
		op_ima_obj_attr_get (temp_objid_level3, "Physical Parameters", &temp_objid_level3_info);
		
		/*	Get access to the sub-attributes of "Physical Parameters" attribute*/
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/*	Get the value of "Modulation"	*/
		op_ima_obj_attr_get (temp_objid_level4, "Modulation", ch_modulation);
		
		/*	Get the value of "Data Rate" in bps	*/
		op_ima_obj_attr_get (temp_objid_level4, "Data Rate", &ch_data_rate);
		
		/*	Get the value of "Channel Width" in Hz	*/
		op_ima_obj_attr_get (temp_objid_level4, "Channel Width", &ch_channel_width);
		
		/*	Get the value of "Center Frequency" in Hz	*/
		op_ima_obj_attr_get (temp_objid_level4, "Center Frequency", &ch_center_frequency);
		
		/*	Get the handle to compound attribute "Bytes per Minilsot" */
		op_ima_obj_attr_get (temp_objid_level4, "Bytes per Minislot", &temp_objid_level4_info);
		
		/*	Get access to the sub-attributes of "Bytes per Minislot"	*/
		temp_objid_level5 = op_topo_child (temp_objid_level4_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/* 	Get the value of "Bytes per Minislot" */
		op_ima_obj_attr_get (temp_objid_level5, "Bytes per Minislot", &ch_bytes_per_minislot);
		
		
		/*	Get the handle to the "QoS Parameters" attribute */
		op_ima_obj_attr_get (temp_objid_level3, "QoS Parameters", &temp_objid_level3_info);
		
		/*	Get access to the sub-attributes of "QoS Parameters" attribute*/
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/*	Get the status of "Fragmentation"	*/
		op_ima_obj_attr_get (temp_objid_level4, "Fragmentation", &ch_frag_support);
		
		/*	Get the status of "Concatenation"	*/
		op_ima_obj_attr_get (temp_objid_level4, "Concatenation", &ch_conc_support);

		/*	Get the "Minimum Fragment Size"	*/
		op_ima_obj_attr_get (temp_objid_level4, "Minimum Fragment Size", &ch_min_frag_size);
		
		/*	Get the handle to the "Management Message Intervals" attribute */
		op_ima_obj_attr_get (temp_objid_level3, "Management Message Intervals", &temp_objid_level3_info);
		
		/*	Get access to the sub-attributes of "Management Message Intervals" attribute*/
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/*	Get the value of "UCD Interarrival Time"	*/
		op_ima_obj_attr_get (temp_objid_level4, "UCD Interarrival Time", &ch_ucd_interarrival_time);

			
		/** Storing the attributes for the Upstream Physical Profile in the OMS database**/

		/* 	Modulation Scheme */
		
		/*	Calculate the number of bytes to be allocated */
		modulation_name_alloc_size = strlen (ch_modulation) + DOCSISC_EOL_SIZE;
		upstream_physical_attr_ptr->ch_modulation = (char*) op_prg_mem_alloc (modulation_name_alloc_size);
			
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (upstream_physical_attr_ptr->ch_modulation, ch_modulation);
		
		/* 	Data rate for this upstream physical profile*/
		upstream_physical_attr_ptr->ch_data_rate = ch_data_rate;
		
		/* 	Bandwidth for this upstream physical profile*/
		upstream_physical_attr_ptr->ch_channel_width = ch_channel_width;
		
		
		/* 	Center frequency for this upstream physical profile*/
		upstream_physical_attr_ptr->ch_center_frequency = ch_center_frequency;
		
		/* 	Bytes per Minislot for this upstream physical profile*/
		upstream_physical_attr_ptr->ch_bytes_per_minislot = ch_bytes_per_minislot;
				
		
		/* 	UCD interarrival time for this upstream physical profile*/
		upstream_physical_attr_ptr->ch_ucd_interarrival_time = ch_ucd_interarrival_time;

		
		/* 	Fragmentation support */
		upstream_physical_attr_ptr->ch_frag_support = ch_frag_support;

		/* 	Concatenation support */
		upstream_physical_attr_ptr->ch_conc_support = ch_conc_support;
		
		/* Minimum Fragment Size */
		upstream_physical_attr_ptr->ch_min_frag_size = ch_min_frag_size;

		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("Upstream Physical Profiles", upstream_physical_attr_ptr->profile_name, upstream_physical_attr_ptr);
	} 	/* end of for loop */
	

	/*	Once all the values are entered, insert a default value that takes care of 	*/
	/*	entry that the user makes, that is not listed in the profile table		*/

	/* Allocate memory for the entry.	*/
	
	upstream_physical_attr_ptr 							 = (DocsisT_Upstrm_Phy_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Upstrm_Phy_Profile_Info));
	upstream_physical_attr_ptr->profile_name 			 = (char*) op_prg_mem_alloc (strlen ("Default_Upstrm") + DOCSISC_EOL_SIZE);
	upstream_physical_attr_ptr->profile_name 			 = (char*)"Default_Upstrm"; 
	upstream_physical_attr_ptr->ch_modulation 			 = (char*) op_prg_mem_alloc (strlen (DOCSISC_DEFAULT_UPSTREAM_MODULATION) + DOCSISC_EOL_SIZE);
	upstream_physical_attr_ptr->ch_modulation 			 = (char*) DOCSISC_DEFAULT_UPSTREAM_MODULATION;
	upstream_physical_attr_ptr->ch_data_rate 			 = DOCSISC_DEFAULT_UPSTREAM_DATA_RATE;
	upstream_physical_attr_ptr->ch_channel_width 		 = DOCSISC_DEFAULT_UPSTREAM_BW;
	upstream_physical_attr_ptr->ch_center_frequency 	 = DOCSISC_DEFAULT_UPSTREAM_CFREQ;
	upstream_physical_attr_ptr->ch_frag_support	 		 = DOCSISC_DEFAULT_FRAG;
	upstream_physical_attr_ptr->ch_conc_support	 		 = DOCSISC_DEFAULT_CONC;
	upstream_physical_attr_ptr->ch_min_frag_size	 	 = DOCSISC_DEFAULT_MIN_FRAG;
	upstream_physical_attr_ptr->ch_ucd_interarrival_time = DOCSISC_DEFAULT_UCD_TIME;
	
	/* Finally, insert the entry into the database.	*/
	oms_data_def_entry_insert ("Upstream Physical Profiles", upstream_physical_attr_ptr->profile_name, upstream_physical_attr_ptr);
	
	FOUT;
	}	

/*********************************************************************************************************************/	
/****** Function to parse the MAP Profiles attribute and fill the data structure in the OMS database *****/
static void
attr_def_map_profile_info_parse ()
	{
	int							num_profiles;
	int 						map_row_index;

	Objid						temp_objid_level1_info;
	Objid						temp_objid_level2;
	Objid						temp_objid_level2_info;
	Objid						temp_objid_level3;
	Objid						temp_objid_level3_info;
	Objid						temp_objid_level4;
	
	DocsisT_MAP_Profile_Info*	map_attr_ptr;
	
	/*	temp_name [] holds the name of the profile temporarily	*/
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation*/
	/*	so that when the user enters more than					*/
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters				*/
	/*	it can be detected and a log message written			*/
	
	char		    temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int				profile_name_alloc_size;
	
	Boolean			ch_map_constant_time_used;
	double			ch_map_constant_time;
	double			ch_usg_grant_interval;
	int				ch_data_backoff_start;
	int				ch_data_backoff_end;
	int				ch_num_contention_slots;
	int				ch_init_region;
	double			ch_stn_period;
	int				ch_short_grant_limit;
	int				ch_payload_limit;
	
	/**	This function reads through the 'MAP Profiles' attribute. **/
	/**	It then	registers the value with the central database 	  **/
	FIN (attr_def_map_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "MAP Profiles"	*/
	op_ima_obj_attr_get (my_objid, "MAP Profiles", &temp_objid_level1_info);
	
	/*	Determine the number of profiles defined under "MAP Profile"	*/
	num_profiles = op_topo_child_count (temp_objid_level1_info, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
	
	 if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT)) 
		{
		/** Exceeded the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("MAP");
		}
	
	/*	Loop through the number of MAP Profile entries and read the values in	*/
	for (map_row_index = 0; map_row_index < num_profiles; map_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (map_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		map_attr_ptr = (DocsisT_MAP_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_MAP_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		temp_objid_level2 = op_topo_child (temp_objid_level1_info, OPC_OBJTYPE_GENERIC, map_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "MAP profile");
						
			
			/*	Allocate memory for the maximum name size	*/
			map_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (map_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			map_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (map_attr_ptr->profile_name, temp_name);
			}
		
		/*	Get the handle to compound attribute "Profile Details"	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Details", &temp_objid_level2_info);
		temp_objid_level3 = op_topo_child (temp_objid_level2_info, OPC_OBJTYPE_GENERIC, 0);	
	
		/* Retreive the object id of the "Time Covered by MAP" sub attribute*/
		op_ima_obj_attr_get (temp_objid_level3, "Time Covered by MAP", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Time Covered by MAP", &ch_map_constant_time_used);
	
		op_ima_obj_attr_get (temp_objid_level4, "Map Interarrival Time", &ch_map_constant_time);
	
		op_ima_obj_attr_get (temp_objid_level4, "Grant Interval", &ch_usg_grant_interval);

		/* Retreive the object id of the "Request/Data IE" sub attribute	*/
		op_ima_obj_attr_get (temp_objid_level3, "Request/Data IE", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Data Backoff Start", 	&ch_data_backoff_start);
		op_ima_obj_attr_get (temp_objid_level4, "Data Backoff End", 	&ch_data_backoff_end);
		op_ima_obj_attr_get (temp_objid_level4, "Number of Contention Slots", &ch_num_contention_slots);

		/*Retreive the object id of the "Initial Maintenance IE" sub attribute*/
		op_ima_obj_attr_get (temp_objid_level3, "Initial Maintenance IE", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Initial Maintenance Area", &ch_init_region);

		/* Retreive the object id of the "Station Maintenance IE" sub attribute*/
		op_ima_obj_attr_get (temp_objid_level3, "Station Maintenance IE", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Station Maintenance", &ch_stn_period);

		/* Retreive the object id of the "Short Grant IE" sub attribute*/
		op_ima_obj_attr_get (temp_objid_level3, "Short Grant IE", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Short Grant Limit", 	&ch_short_grant_limit);

		/* Retreive the object id of the "Long Grant IE" sub attribute*/
		op_ima_obj_attr_get (temp_objid_level3, "Long Grant IE", &temp_objid_level3_info);
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	

		/* Get Information from the attribute and assign it to the simulation variables*/
		op_ima_obj_attr_get (temp_objid_level4, "Maximum Payload Size", &ch_payload_limit);

		
		/* 	Storing the attributes for the MAP in the OMS database........ */

		map_attr_ptr->ch_map_constant_time_used 	= ch_map_constant_time_used;
		map_attr_ptr->ch_map_constant_time		 	= ch_map_constant_time;
		map_attr_ptr->ch_usg_grant_interval			= ch_usg_grant_interval;
		map_attr_ptr->ch_data_backoff_start			= ch_data_backoff_start;
		map_attr_ptr->ch_data_backoff_end			= ch_data_backoff_end;
		map_attr_ptr->ch_num_contention_slots		= ch_num_contention_slots;
		map_attr_ptr->ch_init_region				= ch_init_region;
		map_attr_ptr->ch_stn_period					= ch_stn_period;
		map_attr_ptr->ch_short_grant_limit			= ch_short_grant_limit;
		map_attr_ptr->ch_payload_limit				= ch_payload_limit;

		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("MAP Profiles", map_attr_ptr->profile_name, map_attr_ptr);
		
		}	/* end of for loop */
	

		/*	Once all the values are entered, insert a default value that takes care of 	*/
		/*	entry that the user makes, that is not listed in the profile table		*/

		/* Allocate memory for the entry.	*/
	
		map_attr_ptr = (DocsisT_MAP_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_MAP_Profile_Info));
	
		map_attr_ptr->profile_name = (char*) op_prg_mem_alloc (strlen ("Default_MAP") + DOCSISC_EOL_SIZE);
	
		map_attr_ptr->profile_name 					= (char*)"Default_MAP"; 
		map_attr_ptr->ch_map_constant_time_used 	= DOCSISC_DEFAULT_MAP_CONST;
		map_attr_ptr->ch_map_constant_time		 	= DOCSISC_DEFAULT_MAP_TIME;
		map_attr_ptr->ch_usg_grant_interval			= DOCSISC_DEFAULT_USG_TIME;
		map_attr_ptr->ch_data_backoff_start			= DOCSISC_DEFAULT_BACKOFF_START;
		map_attr_ptr->ch_data_backoff_end			= DOCSISC_DEFAULT_BACKOFF_END;
		map_attr_ptr->ch_num_contention_slots		= DOCSISC_DEFAULT_CONTN_SLOTS;
		map_attr_ptr->ch_init_region				= DOCSISC_DEFAULT_INIT_MAINT;
		map_attr_ptr->ch_stn_period					= DOCSISC_DEFAULT_STN_MAINT;
		map_attr_ptr->ch_short_grant_limit			= DOCSISC_DEFAULT_SHORT_GRANT;
		map_attr_ptr->ch_payload_limit				= DOCSISC_DEFAULT_LONG_GRANT;
	
		/* Finally, insert the entry into the database.	*/
		oms_data_def_entry_insert ("MAP Profiles", map_attr_ptr->profile_name, map_attr_ptr);
	
		FOUT;
		}	


/****** Function to parse the Physical Media Overhead Profiles attribute and fill the data structure in the OMS database *****/
static void
attr_def_pmd_ohd_profile_info_parse ()
	{
	int							num_profiles;
	int 						pmd_ohd_row_index;

	Objid						temp_objid_level1_info;
	Objid						temp_objid_level2;
	Objid						temp_objid_level2_info;
	Objid						temp_objid_level3;
	
	DocsisT_PMD_Ohd_Profile_Info*	pmd_ohd_attr_ptr;
	
	/*	temp_name [] holds the name of the profile temporarily	*/
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation*/
	/*	so that when the user enters more than					*/
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters				*/
	/*	it can be detected and a log message written			*/
	
	char		    temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int				profile_name_alloc_size;
	
	/**	This function reads through the 'Physical Media Overhead Profiles' attribute. **/
	/**	It then	registers the value with the central database 					      **/
	FIN (attr_def_pmd_ohd_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "Physical Media Overhead Profiles"	*/
	op_ima_obj_attr_get (my_objid, "Physical Media Overhead Profiles", &temp_objid_level1_info);
	
	/*	Determine the number of profiles defined under "Physical Media Overhead Profiles"	*/
	num_profiles = op_topo_child_count (temp_objid_level1_info, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
	 if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT)) 
		{
		/** Exceeded the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("Physical Overhead");
		}
	
	/*	Loop through the number of Physical Media Overhead Profile entries and read the values in	*/
	for (pmd_ohd_row_index = 0; pmd_ohd_row_index < num_profiles; pmd_ohd_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (pmd_ohd_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		pmd_ohd_attr_ptr = (DocsisT_PMD_Ohd_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_PMD_Ohd_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		temp_objid_level2 = op_topo_child (temp_objid_level1_info, OPC_OBJTYPE_GENERIC, pmd_ohd_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "Physical Overhead profile");
						
			
			/*	Allocate memory for the maximum name size	*/
			pmd_ohd_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (pmd_ohd_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			pmd_ohd_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (pmd_ohd_attr_ptr->profile_name, temp_name);
			}
		
		/*	Get the handle to compound attribute "Overhead Details"	*/
		op_ima_obj_attr_get (temp_objid_level2, "Overhead Details", &temp_objid_level2_info);
		temp_objid_level3 = op_topo_child (temp_objid_level2_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/* Get Information about the sub attributes of the Overhead Details */
		/* and store them in the OMSdatabase								*/
		op_ima_obj_attr_get (temp_objid_level3, "Preamble Length", 	&(pmd_ohd_attr_ptr->preamble));
		op_ima_obj_attr_get (temp_objid_level3, "FEC Error Correction",&(pmd_ohd_attr_ptr->FEC_parity));

		/* Number of parity bytes is twice the number of error that can be corrected, according to Cisco documentation.	*/
		pmd_ohd_attr_ptr->FEC_parity *= 2;
		
		op_ima_obj_attr_get (temp_objid_level3, "FEC Codeword Length",&(pmd_ohd_attr_ptr->FEC_codeword));
		op_ima_obj_attr_get (temp_objid_level3, "Guard Time",&(pmd_ohd_attr_ptr->guard_time));
		op_ima_obj_attr_get (temp_objid_level3, "Last Codeword Mode",&(pmd_ohd_attr_ptr->last_cdwrd_shorten));
		
	
		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("Physical Media Overhead Profiles", pmd_ohd_attr_ptr->profile_name, pmd_ohd_attr_ptr);
		
		}	/* end of for loop */
	

		/*	Once all the values are entered, insert a default value that takes care of 	*/
		/*	entry that the user makes, that is not listed in the profile table		*/

		/* Allocate memory for the entry.	*/
	
		pmd_ohd_attr_ptr = (DocsisT_PMD_Ohd_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_PMD_Ohd_Profile_Info));
	
		pmd_ohd_attr_ptr->profile_name 			= (char*) op_prg_mem_alloc (strlen ("Default_PMD_Ohd") + DOCSISC_EOL_SIZE);
		pmd_ohd_attr_ptr->profile_name			= (char*)"Default_PMD_Ohd"; 
		pmd_ohd_attr_ptr->preamble				=	DOCSISC_DEFAULT_PREAMBLE;
		pmd_ohd_attr_ptr->FEC_parity			= 	DOCSISC_DEFAULT_FEC_PARITY;
		pmd_ohd_attr_ptr->FEC_codeword			=	DOCSISC_DEFAULT_FEC_CODEWORD;
		pmd_ohd_attr_ptr->guard_time			=	DOCSISC_DEFAULT_GUARD_TIME;
		pmd_ohd_attr_ptr->last_cdwrd_shorten	= 	DOCSISC_DEFAULT_LAST_CDWRD_SHORTEN;
	
		/* Finally, insert the entry into the database.	*/
		oms_data_def_entry_insert ("Physical Media Overhead Profiles", pmd_ohd_attr_ptr->profile_name, pmd_ohd_attr_ptr);
	
		FOUT;
		}	


/****** Function to parse the Modulation Profiles attribute and fill the data structure in the OMS database *****/

static void
attr_def_modulation_profile_info_parse ()
	{
	int									num_profiles;
	int 								modulation_row_index;

	Objid								temp_objid_level1_info;
	Objid								temp_objid_level2;
	Objid								temp_objid_level2_info;
	Objid								temp_objid_level3;
	
	DocsisT_Modulation_Profile_Info*	modulation_attr_ptr;
	
	/*	temp_name [] holds the name of the profile temporarily	 */
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation */
	/*	so that when the user enters more than					 */
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters				 */
	/*	it can be detected and a log message written			 */
	
	char		    temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int				profile_name_alloc_size;
	
		
	/**	This function reads through the 'Modulation Profiles' attribute. **/
	/**	It then	registers the value with the central database 			 **/
	FIN (attr_def_modulation_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "Modulation Profiles"	*/
	op_ima_obj_attr_get (my_objid, "Modulation Profiles", &temp_objid_level1_info);
	
	/*	Determine the number of profiles defined under "Modulation Profile"	*/
	num_profiles = op_topo_child_count (temp_objid_level1_info, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
	 if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT)) 
		{
		/** Exceeded the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("Modulation");
		}
	
	/*	Loop through the number of Modulation Profile entries and read the values in	*/
	for (modulation_row_index = 0; modulation_row_index < num_profiles; modulation_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (modulation_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		modulation_attr_ptr = (DocsisT_Modulation_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Modulation_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		temp_objid_level2 = op_topo_child (temp_objid_level1_info, OPC_OBJTYPE_GENERIC, modulation_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "Modulation profile");
						
			
			/*	Allocate memory for the maximum name size	*/
			modulation_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (modulation_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			modulation_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (modulation_attr_ptr->profile_name, temp_name);
			}
		
		/*	Get the handle to compound attribute "Profile Details"	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Details", &temp_objid_level2_info);

		temp_objid_level3 = op_topo_child (temp_objid_level2_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/* Get Information about the sub attributes of the Profile Details*/
		attr_def_get_profile_details ("Request Frames Overhead", temp_objid_level3, &(modulation_attr_ptr->req_frames_ohd));
		attr_def_get_profile_details ("Request/Data Frames Overhead", temp_objid_level3, &(modulation_attr_ptr->req_data_frames_ohd));
		attr_def_get_profile_details ("Short Data Frames Overhead", temp_objid_level3, &(modulation_attr_ptr->short_data_frames_ohd));
		attr_def_get_profile_details ("Long Data Frames Overhead", temp_objid_level3, &(modulation_attr_ptr->long_data_frames_ohd ));
	
		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("Modulation Profiles", modulation_attr_ptr->profile_name, modulation_attr_ptr);
		
		}	/* end of for loop */
	

		/*	Once all the values are entered, insert a default value that takes care of 	*/
		/*	entry that the user makes, that is not listed in the profile table		*/

		/* Allocate memory for the entry.	*/
	
		modulation_attr_ptr = (DocsisT_Modulation_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Modulation_Profile_Info));
	
		modulation_attr_ptr->profile_name = (char*) op_prg_mem_alloc (strlen ("Default_Modulation") + DOCSISC_EOL_SIZE);

		modulation_attr_ptr->profile_name 			= (char*)"Default_Modulation"; 
		modulation_attr_ptr->req_frames_ohd 		=(DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", "Request Frames Overhead");
		modulation_attr_ptr->req_data_frames_ohd 	=(DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", "Request/Data Frames Overhead");
		modulation_attr_ptr->short_data_frames_ohd 	=(DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", "Short Data Frames Overhead");
		modulation_attr_ptr->long_data_frames_ohd 	=(DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", "Long Data Frames Overhead");
		
		/* Finally, insert the entry into the database.	*/
		oms_data_def_entry_insert ("Modulation Profiles", modulation_attr_ptr->profile_name, modulation_attr_ptr);
	
		FOUT;
		}	

/*******************************************************************************************/

static void
attr_def_get_profile_details (const char* attr_name, Objid attr_objid, DocsisT_PMD_Ohd_Profile_Info** pmd_ohd_attr_ptr) 
	{
	char		    				temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int 							name_alloc_size;
	char*							pmd_ohd_profile;
	
	/** This function sets the supplied pointer to point to the structure **/
	/** containing the details for the supplied attribute				  **/
	FIN(attr_def_get_profile_details (attr_name, attr_objid, pmd_ohd_attr_ptr));
	
	/* Get "Physical Media Overhead Profile" attribute.	*/
	op_ima_obj_attr_get (attr_objid, attr_name,temp_name);

	name_alloc_size = strlen(temp_name) + DOCSISC_EOL_SIZE;
	/*	Check if the name length is longer than the set limit	*/
	/*	and if it is longer, write a log message				*/
	if (name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
		{
		/** The name length is more than the set limit	**/
		docsis_log_max_profile_name_length_exceeded (temp_name, "Physical Overhead profile");
		
		/*	Allocate memory for the maximum name size	*/
		pmd_ohd_profile = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
	
		/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
		strncat (pmd_ohd_profile, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
		}
	else
		{
		/**	The name length is less than or equal to the set limit	**/
		
		/*	Allocate memory for the profile name	*/ 
		pmd_ohd_profile = (char*) op_prg_mem_alloc (name_alloc_size);
	
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (pmd_ohd_profile, temp_name);
		}
	/* Get the overhead parameters for this profile */	
	*pmd_ohd_attr_ptr = (DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", pmd_ohd_profile);
	
	if(*pmd_ohd_attr_ptr != OPC_NIL)
		{
		   FOUT;
		}
	else
		{
		/* 	The profile name was not there in the database.				 */
		/* 	Get the upstream channel parameters for the deafult profile  */	
		*pmd_ohd_attr_ptr = (DocsisT_PMD_Ohd_Profile_Info* ) oms_data_def_entry_access("Physical Media Overhead Profiles", "Default_PMD_Ohd");
		
		if(*pmd_ohd_attr_ptr == OPC_NIL)
			{
				docsis_log_no_docsis_conf_object();
		
				/*Terminate the simulation as there is no default entry for the Upstream Physical Profile */
				op_sim_end("Error in the DOCSIS model configuration:",
					"The simulation does not include a",
					"valid DOCSIS Physical Media Overhead Profile.",
					"See log message for details.");
			}
		FOUT;
			
		}
	}
	

/****** Function to parse the Downstream Channel Profiles attribute and fill the data structure in the OMS database *****/
static void
attr_def_dnstrm_ch_profile_info_parse ()
	{
	int							num_profiles;
	int 						dnstrm_ch_row_index;
	Objid						temp_objid_level1_info;
	Objid						temp_objid_level2;
	Objid						temp_objid_level2_info;
	Objid						temp_objid_level3;
	Objid						temp_objid_level3_info;
	Objid						temp_objid_level4;

	DocsisT_Dnstrm_Ch_Profile_Info*	dnstrm_ch_attr_ptr;
	
	/*	temp_name [] holds the name of the profile temporarily	*/
	/*	the value DOCSISC_EXTRA_CHARS is added to the allocation*/
	/*	so that when the user enters more than					*/
	/*	DOCSISC_MAX_PROFILE_NAME_LENGTH characters,				*/
	/*	it can be detected and a log message written			*/
	char						temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int							profile_name_alloc_size;
	double 						ch_data_rate;
	double 						ch_channel_width;
	double 						ch_center_frequency;
	double						ch_interlv_delay;
	
	/**	This function reads through the 'Downstream Channel Profiles' attribute. **/
	/**	It then	registers the value with the central database 					**/
	FIN (attr_def_dnstrm_ch_profile_info_parse ());
	
	/*	Get a handle to the compound attribute "Downstream Channel Profiles"	*/
	op_ima_obj_attr_get (my_objid, "Downstream Channel Profiles", &temp_objid_level1_info);
	
	/*	Determine the number of profiles defined under "Downstream Channel Profiles"	*/
	num_profiles = op_topo_child_count (temp_objid_level1_info, OPC_OBJTYPE_GENERIC);
	
	/*	Check whether the number of profiles is more than the maximum	*/
	/*	after accounting for the default entry(ies)						*/
			
	if (num_profiles > (DOCSISC_MAX_PROFILES- DOCSISC_DEFAULT_ENTRY_COUNT)) 
		{
		/** Exceeded the limit for maximum number of profiles	**/
		
		/*	Write a log message indicating that the number of profiles	*/
		/*	has exceeded the maximum limit set							*/
		docsis_log_max_profile_entries_exceeded ("Downstream Channel");
		}
	
	/*	Loop through the number of Downstream Channel Profile entries and read the values in	*/
	for (dnstrm_ch_row_index = 0; dnstrm_ch_row_index < num_profiles; dnstrm_ch_row_index++)
		{
		/*	If the number of entries inserted is equal to the allowed maximum, 		*/
		/*  end the loop.															*/
		/*	DOCSISC_DEFAULT_ENTRY_COUNT is deducted to account for the default		*/
		/*	entry in the database													*/
		if (dnstrm_ch_row_index == (DOCSISC_MAX_PROFILES - DOCSISC_DEFAULT_ENTRY_COUNT))
			{
			break;
			}
	  
		/*	Allocate memory for the profile pointer	*/
		dnstrm_ch_attr_ptr = (DocsisT_Dnstrm_Ch_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Dnstrm_Ch_Profile_Info));
		
		/*	Get the handle to the row pointed to by the index	*/
		temp_objid_level2 = op_topo_child (temp_objid_level1_info, OPC_OBJTYPE_GENERIC, dnstrm_ch_row_index);
		
		/*	Get the Profile name, which would act as the index for this profile on the database	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Name", temp_name);
		
		/*	Calculate the number of bytes to be allocated. The string length + EOL	*/
		profile_name_alloc_size = strlen (temp_name) + DOCSISC_EOL_SIZE;
		
		/*	Check if the name length is longer than the set limit	*/
		/*	and if it is longer, write a log message				*/
		if (profile_name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
			{
			/** The name length is more than the set limit	**/
							
			/*	Write a log message	*/
			docsis_log_max_profile_name_length_exceeded (temp_name, "Downstream Ch. profile");
						
			
			/*	Allocate memory for the maximum name size	*/
			dnstrm_ch_attr_ptr->profile_name = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
			/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
			strncat (dnstrm_ch_attr_ptr->profile_name, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
			}
		else
			{
			/**	The name length is less than or equal to the set limit	**/
			
			/*	Allocate memory for the profile name	*/ 
			dnstrm_ch_attr_ptr->profile_name = (char*) op_prg_mem_alloc (profile_name_alloc_size);
			
			/*	Copy the value of the profile name to the datastructure	*/
			/*	that will be inserted into the database					*/
			strcpy (dnstrm_ch_attr_ptr->profile_name, temp_name);
			}
		
		/*	Get the handle to compound attribute "Profile Details"	*/
		op_ima_obj_attr_get (temp_objid_level2, "Profile Details", &temp_objid_level2_info);
		
		/*	Get access to the sub-attributes of "Profile Details"	*/
		/************************************************************/
		temp_objid_level3 = op_topo_child (temp_objid_level2_info, OPC_OBJTYPE_GENERIC, 0);	
				
		/*	Get the value of "Data Rate" in bps	*/
		op_ima_obj_attr_get (temp_objid_level3, "Data Rate", &ch_data_rate);
		
		/*	Get the value of "Channel Width" in Hz	*/
		op_ima_obj_attr_get (temp_objid_level3, "Channel Width", &ch_channel_width);
		
		/*	Get the value of "Center Frequency" in Hz	*/
		op_ima_obj_attr_get (temp_objid_level3, "Center Frequency", &ch_center_frequency);
		
		/*	Get the handle to compound attribute "Interleave Latency" */
		op_ima_obj_attr_get (temp_objid_level3, "Interleave Latency", &temp_objid_level3_info);
		
		/*	Get access to the sub-attributes of "Interleave Latency"	*/
		temp_objid_level4 = op_topo_child (temp_objid_level3_info, OPC_OBJTYPE_GENERIC, 0);	
		
		/* 	Get the value of "Latency" */
		op_ima_obj_attr_get (temp_objid_level4, "Latency", &ch_interlv_delay);
		
					
		/** Storing the attributes for the Downstream Channel Profile in the OMS database**/

		/* 	Data rate for this Downstream Channel profile*/
		dnstrm_ch_attr_ptr->dnstrm_data_rate = ch_data_rate;
		
		/* 	Bandwidth for this Downstream Channel profile*/
		dnstrm_ch_attr_ptr->dnstrm_channel_width = ch_channel_width;
				
		/* 	Center frequency for this Downstream Channel profile*/
		dnstrm_ch_attr_ptr->dnstrm_center_frequency = ch_center_frequency;
		
		/* 	Latency for this Downstream Channel profile*/
		dnstrm_ch_attr_ptr->dnstrm_interlv_delay = ch_interlv_delay;
				
				
		/*	Instert the attribute pointer into the database and use the name as the index	*/
		oms_data_def_entry_insert ("Downstream Channel Profiles", dnstrm_ch_attr_ptr->profile_name, dnstrm_ch_attr_ptr);
	} 
	

	/*	Once all the values are entered, insert a default value that takes care of 	*/
	/*	entry that the user makes, that is not listed in the profile table			*/

	/* Allocate memory for the entry.	*/
	
	dnstrm_ch_attr_ptr 							 = (DocsisT_Dnstrm_Ch_Profile_Info*) op_prg_mem_alloc (sizeof (DocsisT_Dnstrm_Ch_Profile_Info));
	dnstrm_ch_attr_ptr->profile_name 			 = (char*) op_prg_mem_alloc (strlen ("Default_Dnstrm") + DOCSISC_EOL_SIZE);
	dnstrm_ch_attr_ptr->profile_name 			 = (char*)"Default_Dnstrm"; 
	dnstrm_ch_attr_ptr->dnstrm_data_rate 		 = DOCSISC_DEFAULT_DNSTREAM_DATA_RATE;
	dnstrm_ch_attr_ptr->dnstrm_channel_width 	 = DOCSISC_DEFAULT_DNSTREAM_BW;
	dnstrm_ch_attr_ptr->dnstrm_center_frequency  = DOCSISC_DEFAULT_DNSTREAM_CFREQ;
	dnstrm_ch_attr_ptr->dnstrm_interlv_delay	 = DOCSISC_DEFAULT_DNSTREAM_INTERLV_DELAY;
	
	/* Finally, insert the entry into the database.	*/
	oms_data_def_entry_insert ("Downstream Channel Profiles", dnstrm_ch_attr_ptr->profile_name, dnstrm_ch_attr_ptr);
	
	FOUT;
	}	

	

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void docsis_attribute_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_attribute_definer_init (int * init_block_ptr);
	void _op_docsis_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_attribute_definer_alloc (VosT_Obtype, int);
	void _op_docsis_attribute_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_attribute_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_attribute_definer ());

		{
		/* Temporary Variables */
		Objid				own_node_objid;
		Prohandle			own_prohandle;
		char 				proc_model_name [128];
		OmsT_Pr_Handle		own_process_record_handle;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("docsis_attribute_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "parse", "docsis_attribute_definer [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_attribute_definer [parse enter execs]", state0_enter_exec)
				{
				/*********************************************************************************/
				/**																				**/
				/**	This state, the only state in the docsis_attribute_definer model, involves	**/
				/**	reading the values from the "DOCSIS Profile" object and registering them	**/
				/**	in a centralized database so that the configured profiles are accesible all **/
				/** through the network.														**/
				/**																				**/
				/*********************************************************************************/
				
				/*	Get the object id of the process and the node	*/
				my_objid       = op_id_self ();
				own_node_objid = op_topo_parent (my_objid);
				
				/*	Get a process handle to self	*/
				own_prohandle  = op_pro_self ();
				
				/*	Read the name of this process model	*/
				op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				
				/* Register the process model into process registery.	*/
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid, 
				                                                                      own_prohandle, proc_model_name);
				
				/*	Set the protocol name in the process registry.	*/
				oms_pr_attr_set (own_process_record_handle,
								"protocol",		OMSC_PR_STRING,		"docsis_profile_attribute_object",
								OPC_NIL);
				
				/*	Read and register the values defined in "PHS Profile" attribute. */
				attr_def_phs_profile_info_parse ();
				
				/*	Read and register the values defined in "Upstream Physical Profiles" attribute. */
				attr_def_upstream_physical_profile_info_parse ();
				
				/*	Read and register the values defined in "MAP Profiles" attribute. */
				attr_def_map_profile_info_parse ();
				
				/*	Read and register the values defined in "PMD Overhead Profiles" attribute. */
				/*	Needs to be done before calling "attr_def_modulation_profile_info_parse ()"*/
				attr_def_pmd_ohd_profile_info_parse ();
				
				/*	Read the "PMD Overhead Profiles" defined in "Modulation Profiles" attribute */
				/*	and register the pointers to them in the OMS database						*/
				attr_def_modulation_profile_info_parse ();
				
				/*	Read and register the values defined in "Downstream Channel Profiles" attribute. */
				attr_def_dnstrm_ch_profile_info_parse ();
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"docsis_attribute_definer")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "parse", "docsis_attribute_definer [parse exit execs]")


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"docsis_attribute_definer")
		}
	}




void
_op_docsis_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_docsis_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_attribute_definer_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_attribute_definer_svar function. */
#undef my_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_attribute_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_attribute_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_attribute_definer)",
		sizeof (docsis_attribute_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_docsis_attribute_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_attribute_definer_state * ptr;
	FIN_MT (_op_docsis_attribute_definer_alloc (obtype))

	ptr = (docsis_attribute_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_attribute_definer [parse enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_attribute_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_attribute_definer_state		*prs_ptr;

	FIN_MT (_op_docsis_attribute_definer_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_attribute_definer_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

