/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/docsis/docsis_support.ex.c (11849 bytes, 349 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for docsis_cmts, docsis_cmts_txctl.
 */
/* docsis_msg_support.ex.c 				*/
/* DOCSIS support package to create, 	*/
/* process and destroy DOCSIS messages.	*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/***** Include *****/
#include <opnet.h>
#include <docsis.h>
#include <docsis_frame.h>
#include <docsis_support.h>
#include <docsis_log_support.h>
#include <docsis_constants.h>
#include <prg.h>
#include <oms_data_def_ds_defs.h>
#include <oms_data_def.h>

int 
docsis_int_div_up (int numerator, int denominator)
    {  
    int quotient;
    
	/** Finds the quotient of two positive integers. It differs	**/
	/** from standard division in that it always rounds up.		**/
    FIN (docsis_int_div_up (numerator, denominator));

    if (numerator == 0)
		{
      	quotient = 0;
		}
    else
		{
      	quotient = (numerator - 1)/denominator +1;
		}
    
    FRET (quotient);
    }


int
docsis_compute_upstream_phy_oh (int msg_size, int FEC_codeword, int FEC_parity,
			int preamble, int guard_time, DocsisT_Phy_Last_Cdwrd last_cdwrd_shorten)
    {
    double 		full_cdwrd_size;
    double 		last_cdwrd_size;
    int 		num_cw;
    int 		k1, k2; 			/* temporary values for shortened codeword mode */
    int			total_size;			/* in bytes */

	/** Compute the physical overhead of an upstream frame.						**/
	/** It returns the total frame size including the phy overhead in bytes.	**/
	/** NOTE the following units:												**/
	/**    msg_size        [bytes]												**/
	/**    FEC_codeword    [bytes]												**/
	/**    FEC_parity      [bytes]												**/
	/**    preamble        [bits]												**/
	/**    guard_time       [bits]												**/
	/** Do all calcs as bytes since this is the way that the Reed-Solomon 		**/
	/** encoder will work. 														**/
	/** The message consists of codewords, preamble and guardtime.				**/
	/** Each codeword consists of data and FEC parity field. In addition, the	**/
	/** last codeword can be shortened.											**/
    FIN (docsis_compute_upstream_phy_oh (msg_size, FEC_codeword, FEC_parity, preamble, guard_time, last_cdwrd_shorten));
	
    if (FEC_parity != 0)
		{
		if (last_cdwrd_shorten == DocsisC_Phy_Last_Cdwrd_Fixed_Length)
			{
			/** Last codeword has a fixed length.		**/
			
			/* Find the number of codewords.	*/
			num_cw = docsis_int_div_up (msg_size, FEC_codeword - FEC_parity);
			
			/* Message size is then the number of codewords multiplied by a codeword size.	*/
			msg_size = num_cw * FEC_codeword;
			}
		else
			{
			/** Last codeword should be shortened.	**/
			
			/* Calculate the number of codewords.	*/
			num_cw = msg_size / (FEC_codeword - FEC_parity);
			
			/* Get the number of full codewords.	*/
			full_cdwrd_size = (int) num_cw * FEC_codeword;
	    
			/* Get the remeinder.	*/
			k1 = msg_size%(FEC_codeword - FEC_parity);
			
			/* Now calculate the size of the last codeword.	*/
			if (k1 == 0)
				{
				k2 = 0;
				}
			else if (k1 < 16)
				{
				k2 = 16;
				}
			else
				{
				k2 = k1;
				}
	    
			if (k2 != 0)
				{
				last_cdwrd_size = k2 + FEC_parity;
				}
			else
				{
				last_cdwrd_size = 0;
				}
	    
			/* Message size is then the size of full codewords 	*/
			/* plus the size of the shortened codeword.			*/
			msg_size = full_cdwrd_size + last_cdwrd_size;
			}
		}

	
	/* Finally add preamble amd guard time.	*/
    total_size = msg_size + docsis_int_div_up (preamble + guard_time, 8);
    
    FRET (total_size);
    }

void
docsis_phs_suppress (Packet* pk_ptr, char* profile_name)
	{
	double								temp_size;
	double*								suppress_size_ptr;
	static PrgT_String_Hash_Table*		profile_name_hash_ptr;
	static Boolean						hash_table_created = OPC_FALSE;
	void*								dummy_fourth_argument;
	DocsisT_PHS_Profile_Info*			phs_attr_ptr;
	char								msg1 [80], msg2 [80], msg3 [80];
	
	/**	This funtion is used to check whether the PHS is used and if it is	**/
	/**	used, then suppress the corresponding size from the payload header	**/
	/**	The PHS information is locally stored in a hash table, which is 	**/
	/**	filled in from the values from the central database containing		**/
	/**	values for "PHS Profile". The values input to this function is the	**/
	/**	the packet pointer of the packet and the profile name of the PHS	**/
	/**	scheme. The parameter that is modified in this funtion is the total	**/
	/**	size of the packet depending on its PHS profile. This function does	**/
	/**	not return any value.												**/
	FIN (docsis_phs_suppress (Packet* pk_ptr, const char* profile_name));
	
		
	/*	The first step is to create a hash table for local look-up for	*/
	/*	this function. This way the database look-up needs to be done 	*/
	/*	only during the first time. This is a static has table and 	   	*/
	/*	when the function is called for the first time. The variable	*/
	/*	'create_hash_table' takes care of that condition. It is set		*/
	/*	to true once the table is created								*/
	
	if (hash_table_created == OPC_FALSE)
		{
		/**	Hash table not created	**/
		
		/*	Create a hash table	*/
		profile_name_hash_ptr = prg_string_hash_table_create (DOCSISC_MAX_PROFILES, DOCSISC_MAX_PROFILE_NAME_LENGTH);
		
		/*	Set the flag to true as hash table is already created	*/
		hash_table_created = OPC_TRUE;
		
		}

	/*	This step involves checking whether the 'Profile Name' already	*/
	/*	exists in the hash table. If it does, then the suppress size	*/
	/*	value is stored in the suppress_size_ptr value and is used for	*/
	/*	changing the packet size. Else it is retreived from the central	*/
	/*	database and stored in the hash table							*/
	suppress_size_ptr = (double*) prg_string_hash_table_item_get (profile_name_hash_ptr, profile_name);
		
	if (suppress_size_ptr == PRGC_NIL)
		{
		/**	Profile name was not found in the hash table.	**/
		
		/*	Access it from the central database for "PHS Profiles"		*/
		phs_attr_ptr = (DocsisT_PHS_Profile_Info*) oms_data_def_entry_access ("PHS Profiles", profile_name);
		
		if (phs_attr_ptr != OPC_NIL)
			{
			/**	The profile name has an entry in the central database	**/
			
			/*	Store the suppression size in the corresponsing entry 	*/
			/*	into the hash table locally								*/
			suppress_size_ptr = &phs_attr_ptr->header_suppress_size;
			
			prg_string_hash_table_item_insert (profile_name_hash_ptr, profile_name, suppress_size_ptr, &dummy_fourth_argument);
			
			}
		else
			{
			/** The profile name was not there in the central database	**/
			
			/*	Get the default entry in the PHS profile table		*/
			/*	This profile does not suppress the payload headers	*/
			phs_attr_ptr = (DocsisT_PHS_Profile_Info*) oms_data_def_entry_access ("PHS Profiles", "DefaultPHS#");
			
			
			if (phs_attr_ptr == OPC_NIL)
				{
				/** No default entry, implies that PHS profile was notplaced in the network	**/

				/* Write a log message. */
				docsis_log_no_docsis_conf_object ();
				
				/*	Terminate the simulation as there is no entry for PHS profile	*/
				op_sim_end ("Error in the DOCSIS model configuration:", 
					"The simulation does not include",
					"    DOCSIS Profile object.",
					"See log message for details.");
				FOUT;
				}
			else
				{			
				/*	Enter the default entry "DefaultPHS#", which 					*/
				/*	is present in the "PHS Profiles" table to take care of user 	*/
				/*	entries that are not present in the	main database and insert 	*/
				/*	it into the hash table so that it is not looked-up in the 		*/
				/*	database each time												*/
				suppress_size_ptr = &phs_attr_ptr->header_suppress_size;	
			
				/*	Insert the profile details in the local hash table	*/
				prg_string_hash_table_item_insert (profile_name_hash_ptr, profile_name, suppress_size_ptr, &dummy_fourth_argument);
				
				}
			}
		}
		
	/*	If trace enabled, print trace information	*/
	
	if (op_prg_odb_ltrace_active ("docsis_phs"))
		{
		sprintf (msg1, 	"Size before PHS 	: " OPC_PACKET_SIZE_FMT, 	 op_pk_total_size_get (pk_ptr));
		sprintf (msg2,	"PHS profile name 	: %s", 	profile_name);
		sprintf (msg3,	"Suppress size 		: %f ", 	*suppress_size_ptr);
		op_prg_odb_print_major ("Payload Header Suppression Details","----------------------------------", OPC_NIL);
		op_prg_odb_print_minor ( msg2, msg3, msg1, OPC_NIL);		
		}
	
	/*	This part of the code deals with the core part of PHS:					*/ 
	/*	Check whether the suppress_size_ptr points has DOCSISC_PHS_NOT_ENABLED 	*/
	/*	If so, it means the PHS is not enabled. Else deduct the corresponding	*/
	/*	size and add DOCSISC_PHS_INDEX_SIZE to take care of the PHS Index. The 	*/
	/*	value of total size is changed, to account for PHS						*/
	
	if (*suppress_size_ptr != DOCSISC_PHS_NOT_ENABLED)
		{
		/**	PHS is enabled, so the payload header will be suppressed	*/
		
		/*	Get the packet's total size	*/
		temp_size = (double) op_pk_total_size_get (pk_ptr);
		
		/*	Calculate the new size of the packet after reducing the suppress size	*/
		/*	and adding the PHS Index size to it										*/
		temp_size = (temp_size - *suppress_size_ptr) + DOCSISC_PHS_INDEX_SIZE;

		if (temp_size <= 0)
			{
			/** Packet size after suppression is less or equal to 0.   **/

			/* Do not suppress and write a log message.   */
			docsis_log_suppress_size_negative (profile_name);
			}
		else
			{		
			/* Decrease the size of the packet based on PHS. Use a negative bulk size to reduce the size.	*/
			/* This helps to isolate the various components of the packet size. The bulk size will be used	*/
			/* to denote PHS savings.																		*/					
			op_pk_bulk_size_set (pk_ptr, (OpT_Packet_Size) (-1 * temp_size));
			}
		}
	else
		{
		/**	PHS is not enabled	**/
		
		/*	Trace information	*/
		if (op_prg_odb_ltrace_active ("docsis_phs"))
			{
			op_prg_odb_print_minor ("PHS will not be performed:","No valid PHS profiles defined, or the defined", 
				"profile is not configured for suppression", OPC_NIL);
			}
		}
	
	/*	If trace enabled, print trace information	*/
	
	if (op_prg_odb_ltrace_active ("docsis_phs"))
		{
		sprintf (msg3, 	"Size after PHS 		: " OPC_PACKET_SIZE_FMT, 	op_pk_total_size_get (pk_ptr));
		op_prg_odb_print_minor (msg3, OPC_NIL);
		}

		
	FOUT;
	}

Objid
docsis_support_conn_bus_objid_get (Objid mod_objid)
	{
	int 	i, num_strm, num_tx, num_bus;
	Objid	strm_objid, tx_objid;
	Objid	conn_bus_objid;
	
	/** Get an object ID of the conencted bus link. 		**/
	/** It will eb later used to register bus statistics.	**/
	FIN (docsis_support_conn_bus_objid_get ());

	/* Initialize the object ID of the connected bus.	*/
	conn_bus_objid = OPC_OBJID_INVALID;

	/* Get the object ID of the connected bus.	*/
	num_strm = op_topo_assoc_count (mod_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);

	for (i = 0; i < num_strm; i++)
		{
		/* Get stream object ID.	*/
		strm_objid = op_topo_assoc (mod_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
	
		/* Get the number of bus transmitters associated with the stream. There should be 0 or 1.	*/
		num_tx = op_topo_assoc_count (strm_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_BUTX);
	
		if (num_tx == 1)
			{
			/* This stream connects to the bus transmitter. Get OBJID of the transmitter.	*/
			tx_objid = op_topo_assoc (strm_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_BUTX, 0);

			/* Get object ID of the bus to which the transmitter connects.				*/
			/* There should be 1. If the is 0, it means that the CMTS is unconencted.	*/
			num_bus = op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS);
		
			if (num_bus == 1)
				{
				conn_bus_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS, 0);
				}
			break;
			}
		}
	FRET (conn_bus_objid);
	}

