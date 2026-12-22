/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, docsis/docsis_log_support.ex.c
 *   size:   37408 bytes, dated 2008-05-16
 *   taken:  2026-12-23
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for. The only change is this header.
 *
 * It supplies the docsis_log_* procedures docsis_attribute_definer.pr.c reports a bad
 * configuration with.
 */
/* docsis_log_support.ex.c 				*/
/* DOCSIS support package to display 	*/
/* diagnostic information				*/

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
#include <docsis_qos.h>
#include <docsis_log_support.h>
#include <string.h>
#include <docsis_constants.h>
#include <oms_tan.h>

/* Log handles for messages 		*/
static Log_Handle				docsis_results_warn_loghndl;
static Log_Handle				docsis_results_loghndl;
static Log_Handle				docsis_config_error_loghndl;


/* Macro definition for string handling.	*/
#define PKPRINT_STRING_INSERT(str, contents, list)							\
	{																		\
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));\
	strcpy (str, contents);													\
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);						\
	}														


void
docsis_log_serv_type_to_str_convert (DocsisT_QoS_Srvc service_type, char * print_array)
	{
	/** This is a routine that maps the service_type to  	**/ 
	/** a corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_serv_type_to_str_convert (service_type, print_array));

    switch (service_type)
		{
		case DocsisC_QoS_Srvc_Undefined:
			strcpy (print_array, "Undefined            ");
			break;
		case DocsisC_QoS_Srvc_Best_Effort:
			strcpy (print_array, "Best Effort          ");
			break;
		case DocsisC_QoS_Srvc_Non_Real_Time_Polling:
			strcpy (print_array, "Non Real Time Polling");
			break;
		case DocsisC_QoS_Srvc_Real_Time_Polling:
			strcpy (print_array, "Real Time Polling    ");
			break;
		case DocsisC_QoS_Srvc_Unslctd_Grant:
			strcpy (print_array, "Unsolicited Grant    ");
		default:
			break;
		}
	
	FOUT;
    }


void
docsis_log_ie_type_to_str_convert (DocsisT_IE_Type ie_type, char * print_array)
	{
	/** This is a routine that maps the  IE type to a   	**/ 
	/** corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_ie_type_to_str_convert());

    switch (ie_type)
		{
		case DocsisC_IE_Type_Request:
			strcpy (print_array, "Request            ");
			break;
		case DocsisC_IE_Type_Req_Data:
			strcpy (print_array, "Req/Data           ");
			break;
		case DocsisC_IE_Type_Maintenance:
			strcpy (print_array, "Maintenance        ");
			break;
		case DocsisC_IE_Type_Station_Maint:
			strcpy (print_array, "Station Maintenance");
			break;
		case DocsisC_IE_Type_Short_Data_Grant:
			strcpy (print_array, "Short Data Grant   ");
			break;
		case DocsisC_IE_Type_Long_Data_Grant:
			strcpy (print_array, "Long Data Grant    ");
			break;
		case DocsisC_IE_Type_Data_Ack:
			strcpy (print_array, "Data Ack           ");
			break;
		case DocsisC_IE_Type_Zero_Grant:
			strcpy (print_array, "Zero Grant         ");
		default:
			break;
		}
	
	FOUT;
    }
    	

void
docsis_log_frag_type_to_str_convert (DocsisT_Frag_Flag frag_type, char * print_array)
	{
	/** This is a routine that maps the  frag  type to  	**/ 
	/** a corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_frag_type_to_str_convert());

    switch (frag_type)
		{
		case DocsisC_Frag_Flag_None:
			strcpy (print_array, "None  ");
			break;
		case DocsisC_Frag_Flag_First:
			strcpy (print_array, "First ");
			break;
		case DocsisC_Frag_Flag_Last:
			strcpy (print_array, "Last  ");
			break;
		case DocsisC_Frag_Flag_Middle:
			strcpy (print_array, "Middle");
		default:
			break;
		}
	
	FOUT;
    }


void
docsis_log_cont_type_to_str_convert (DocsisT_QoS_Cont cont_type, char * print_array)
	{
	/** This is a routine that maps the  contention type to	**/ 
	/** a corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_cont_type_to_str_convert());

    switch (cont_type)
		{
		case DocsisC_QoS_Req_Only:
			strcpy (print_array, "Request Only    ");
			break;
		case DocsisC_QoS_Data_Only:
			strcpy (print_array, "Data Only       ");
			break;
		case DocsisC_QoS_Req_and_Data:
			strcpy (print_array, "Request and Data");
			break;
		case DocsisC_QoS_None:
			strcpy (print_array, "None            ");
		default:
			break;
		}
	
	FOUT;
    }


void
docsis_log_boolean_type_to_str_convert (Boolean bool_type, char * print_array)
	{
	/** This is a routine that maps the boolean type to  	**/ 
	/** a corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_boolean_type_to_str_convert ());

    switch (bool_type)
		{
		case OPC_FALSE:
			strcpy (print_array, "FALSE");
			break;
		case OPC_TRUE:
			strcpy (print_array, "TRUE");
		default:
			break;
		}
	
	FOUT;
    }


void
docsis_log_mgmt_msg_type_to_str_convert (DocsisT_Mgmt_Msg_Type msg_type, char * print_array)
	{
	/** This is a routine that maps the mgmt msseage type  	**/ 
	/** to a corresponding char array to make the output 	**/
	/** user friendly.										**/	
    FIN (docsis_log_mgmt_msg_type_to_str_convert());

    switch (msg_type)
		{
		case DocsisC_Mgmt_Msg_Type_Undef:
			strcpy (print_array, "Undefined");
			break;
		case DocsisC_Mgmt_Msg_Type_Sync:
			strcpy (print_array, "SYNC");
			break;
		case DocsisC_Mgmt_Msg_Type_Ucd:
			strcpy (print_array, "UCD");
			break;
		case DocsisC_Mgmt_Msg_Type_Map:
			strcpy (print_array, "MAP");
			break;
		case DocsisC_Mgmt_Msg_Type_Rng_Req:
			strcpy (print_array, "Range Req");
			break;
		case DocsisC_Mgmt_Msg_Type_Rng_Rsp:
			strcpy (print_array, "Range Resp");
			break;
		case DocsisC_Mgmt_Msg_Type_Req_Req:
			strcpy (print_array, "Req Req");
			break;
		case DocsisC_Mgmt_Msg_Type_Req_Rsp:
			strcpy (print_array, "Req Resp");
			break;
		case DocsisC_Mgmt_Msg_Type_Data:
			strcpy (print_array, "Data");
		default:
			break;
		}
	
	FOUT;
    }


void
docsis_log_frm_cntrl_parm_type_to_str_convert (DocsisT_Frame_Cntrl_Parm param_type, char * print_array)
	{
	/** This is a routine that maps the frag control param 	**/ 
	/** to corresponding char array to make the output user	**/
	/** friendly.											**/	
    FIN (docsis_log_frm_cntrl_parm_type_to_str_convert());

    switch (param_type)
		{
		case DocsisC_Frame_Cntrl_Parm_Unset:
			strcpy (print_array, "Unset");
			break;
		case DocsisC_Frame_Cntrl_Parm_Data:
			strcpy (print_array, "Data");
			break;
		case DocsisC_Frame_Cntrl_Parm_Timing:
			strcpy (print_array, "Timing");
			break;
		case DocsisC_Frame_Cntrl_Parm_Mgmt:
			strcpy (print_array, "Management");
			break;
		case DocsisC_Frame_Cntrl_Parm_Req:
			strcpy (print_array, "Request");
			break;
		case DocsisC_Frame_Cntrl_Parm_Frag:
			strcpy (print_array, "Frag");
			break;
		case DocsisC_Frame_Cntrl_Parm_Concat:
			strcpy (print_array, "Concat");
			break;
		case DocsisC_Frame_Cntrl_Parm_Reserved:
			strcpy (print_array, "Reserved");
		default:
			break;
		}
	
	FOUT;
    }
   	
void
docsis_log_frag_supp_to_str_convert (DocsisT_QoS_Frag frag_type, char * print_array)
	{
	
	FIN (docsis_log_frag_supp_to_str_convert (frag_type, print_array));	
	
	switch (frag_type)
		{
		case DocsisC_QoS_Frag_None:
			strcpy (print_array, "None");
			break;
		case DocsisC_QoS_Frag_Piggyback:
			strcpy (print_array, "Piggyback");
			break;
		case DocsisC_QoS_Frag_Multi:
			strcpy (print_array, "Multi");
			break;
		default:
			strcpy (print_array, "Unspecified");
			break;
		}
	
	FOUT;
	}

void
docsis_log_cmts_map_list_print (List* list_ptr, double slot_time)
	{
    int					i; 
	int					list_size; 
	char				iuc_type [40];
    DocsisT_Map_IE*		ie_ptr; 
	/** This is a routine that prints the individual IEs 	**/ 
	/** in  the MAP. This is called recursively to print	**/
	/** out the entire MAP									**/	
	
	FIN (docsis_log_cmts_map_list_print (list_ptr));
	
    list_size = op_prg_list_size (list_ptr);

	printf	("\nSID   IUC                  Offset      IE Length  End of Frame   Mini SLots\n");
	printf	("----------------------------------------------------------------------------\n");
    for (i = 0; i < list_size; i++) 
		{
		ie_ptr = (DocsisT_Map_IE*) op_prg_list_access (list_ptr, i);
		printf 	("%-4d ", 		ie_ptr->sid);
		docsis_log_ie_type_to_str_convert (ie_ptr->iuc, iuc_type);
		printf 	("%20s", 				iuc_type	);
		printf	("%10.6f  ",			ie_ptr->offset);
		printf	("%10.6f  ",		ie_ptr->ie_length);
		printf	("%10.6f  ",		ie_ptr->offset + ie_ptr->ie_length);
		printf	("%10.2f\n",			ie_ptr->ie_length/slot_time);
		}  
	printf	("----------------------------------------------------------------------------\n");
	
	FOUT;
	}


void
docsis_log_cmts_master_list_print (List* list_ptr)
	{
    int							i; 
	int							list_size; 
	char						serv_type [40];
    DocsisT_QoS_Master_Entry*	master_ptr; 
	/** This is a routine that prints the master list    	**/ 

	FIN (docsis_log_cmts_master_list_print (list_ptr));
	
    list_size = op_prg_list_size (list_ptr);
	printf 	("\nMaster List\n");
	printf 	("-----------\n");
	
	printf	("\nSID     Service Type            List Index  CM Priority Frag Capability\n");
	printf	("-------------------------------------------------------------------------\n");
    for (i = 0; i < list_size; i++) 
		{
		master_ptr = (DocsisT_QoS_Master_Entry*) op_prg_list_access (list_ptr, i);
		
		printf 	("%d\t", 				master_ptr->SID);
		docsis_log_serv_type_to_str_convert(master_ptr->service_type, serv_type);
		printf 	("%s\t", 				serv_type);
		printf	("%d\t\t",			master_ptr->list_index);
		printf	("%d\t\t",				master_ptr->cm_priority);
		printf	("%d\n",				master_ptr->frag_capability);
		}  
	printf	("-------------------------------------------------------------------------\n");
	
	printf	("\nSID   Grant Required  Grant Pending   State   Last Grant  Return Region\n");
	printf	("-----------------------------------------------------------------------\n");
	for (i = 0; i < list_size; i++) 
		{
		master_ptr = (DocsisT_QoS_Master_Entry*) op_prg_list_access (list_ptr, i);
		
		printf 	("%d\t", 				master_ptr->SID);
		printf	("%d\t\t",				master_ptr->shaping->grant_required);
		printf	("%d\t\t",				master_ptr->shaping->grant_pending);
		printf	("%d\t",				master_ptr->shaping->state);
		printf	("%10.9f\t",			master_ptr->shaping->last_grant);
		printf	("%d\n",				*master_ptr->shaping->return_region);		
		}  
	printf	("-----------------------------------------------------------------------\n");	
		
	FOUT;
	}


void
docsis_log_mac_header_pkprint (void* pk_void_ptr, Prg_List* output_list)
	{
	char			temp_str[128];
	char*			alloc_str;
	char			frame_cntrl_param [64];
	DocsisT_MAC_Header*	pk_ptr;
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "MAC Header" structure into	**/
	/**  a printed list.										**/
	FIN (docsis_log_mac_header_pkprint (pk_ptr, output_list));
	
	pk_ptr = (DocsisT_MAC_Header*) pk_void_ptr;
		
	docsis_log_frm_cntrl_parm_type_to_str_convert (pk_ptr->fc_param, frame_cntrl_param);
	
	sprintf (temp_str, "    fc_param            DocsisT_Frame_Cntrl_Parm   %-8s (8)",frame_cntrl_param);
	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);
	sprintf (temp_str, "    mac_parm            int                        %-7d    (8)", pk_ptr->mac_parm);
	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);
	sprintf (temp_str, "    len_sid             int                        %-7d    (16)\n", pk_ptr->len_sid);
	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);

	FOUT;
	}


void
docsis_log_mac_mgmt_header_pkprint (void* pk_void_ptr, Prg_List* output_list)
	{
	char			temp_str[128];
	char*			alloc_str;
	char			mgmt_msg_type [64];
	DocsisT_Mgmt_Msg_Header* pk_ptr;
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "MAC Managment Header" 		**/
	/** structure into a printed list.							**/
	FIN (docsis_log_mac_mgmt_header_pkprint (pk_ptr, output_list));
	
	pk_ptr = (DocsisT_Mgmt_Msg_Header*) pk_void_ptr;
	
	sprintf (temp_str, "    da                  int                        %-7d    (48)", pk_ptr->da);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);	
	
	sprintf (temp_str, "    sa                  int                        %-7d    (48)", pk_ptr->sa);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);	
	
	sprintf (temp_str, "    ch_id               int                        %-7d        ", pk_ptr->ch_id);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);	
	
	docsis_log_mgmt_msg_type_to_str_convert (pk_ptr->type, mgmt_msg_type);
	sprintf (temp_str, "    type                DocsisT_Mgmt_Msg_Type %12s", mgmt_msg_type);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);	
	
	strcpy (temp_str, "    Other fields take up the remaining 32 bits\n");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list);	
	
	FOUT;
	}

/** Log message functions.                       **/

void
docsis_notif_log_handles_init (void)
	{
    static Boolean	docsis_notif_log_handles_init = OPC_FALSE;

	int				docsis_results_log_limit			= 10;
	int				docsis_results_warn_log_limit 		= 10;
	int				docsis_conf_log_limit				= 10;

	/** This function initializes Log_Handle global vars. and as	**/
	/** a result sets up <Category, Class, Subclass> tuple instances**/
	/** that will be used to output messages to the simulation log	**/
	/** by the docsis process model.									**/
	FIN (docsis_notif_log_handles_init (void));

	if (docsis_notif_log_handles_init == OPC_FALSE)
		{
		docsis_results_loghndl			= op_prg_log_handle_create (
										OpC_Log_Category_Results,
										"DOCSIS",
										"Results",
										docsis_results_log_limit);

		docsis_results_warn_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Results,
										"DOCSIS",
										"Unexpected_Results",
										docsis_results_warn_log_limit);

		docsis_config_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"DOCSIS",
										"Model_Configuration_Error",
										docsis_conf_log_limit);

		
		/* Initialize the print procedure for the structures.       */
		/* Printing 'docsis_data' packet type 	*/
		op_pk_format_print_proc_set ("docsis_data", "MAC Header", docsis_log_mac_header_pkprint);

		op_pk_format_print_proc_set ("docsis_pdu", "PDU Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_mng_map' packet type 	*/
		op_pk_format_print_proc_set ("docsis_mng_map", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_mng_map", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_mng_reg_rng' packet type 	*/
		op_pk_format_print_proc_set ("docsis_mng_reg_rng", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_mng_reg_rng", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_mng_req_rng' packet type 	*/
		op_pk_format_print_proc_set ("docsis_mng_req_rng", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_mng_req_rng", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_mng_sync' packet type 	*/
		op_pk_format_print_proc_set ("docsis_mng_sync", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_mng_sync", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_mng_ucd' packet type 	*/
		op_pk_format_print_proc_set ("docsis_mng_ucd", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_mng_ucd", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);

		/* Printing 'docsis_req' packet type 	*/
		op_pk_format_print_proc_set ("docsis_req", "MAC Header", docsis_log_mac_header_pkprint);
		op_pk_format_print_proc_set ("docsis_req", "MAC Management Header", docsis_log_mac_mgmt_header_pkprint);


		docsis_notif_log_handles_init = OPC_TRUE;
		}

	FOUT;
	}


void
docsis_log_max_number_attempts_exceeded (void)
	{

	FIN (docsis_log_max_number_attempts_exceeded ());
	
	op_prg_log_entry_write (
		docsis_results_loghndl,
		"WARNING(s):\n"
		" DOCSIS MAC process on a cable modem\n"
		" node is destroying all frames queued\n"
		" for contention."
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" 1. High load.\n" 
		" 2. Maximum number of retransmission\n"
		"    attempts has been reached.\n"
		"\n"
		"ACTION(s)\n"
		" The frame will be dropped.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Decrease the load on the cable bus\n"
		" to which this node is connected.\n");

	FOUT;
	}


void
docsis_log_unsuff_grant_size (int avail_bytes, int phy_oh)
	{

	FIN (docsis_log_unsuff_grant_size (avail_bytes, phy_oh));

	op_prg_log_entry_write (
		docsis_results_warn_loghndl,
		"WARNING(s):\n"
		" A grant has been received with\n"
		" no room for physical overhead.\n"
		" Available bytes: 		%d\n"
		" Physical overhead: 	%d\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" Internal model error.\n"
		"\n"
		"ACTION(s)\n"
		" The frame will not be sent.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Contact OPNET Technical support.\n",
		avail_bytes, phy_oh);

	FOUT;
	}


void
docsis_log_map_full_no_grants (void)
	{

	FIN (docsis_log_map_full_no_grants (void));

	op_prg_log_entry_write (
		docsis_results_warn_loghndl,
		"WARNING(s):\n"
		" 1. This CMTS process is unable to\n"
		"    issue all requested grants for\n"
		"    unsolicited grant service and/or\n"
		"    real-time polling.\n"
		" 2. High load on the upstream channel.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The sum of issued grants and requests\n"
		" exceeds the time covered by MAP.\n"
		"\n"
		"ACTION(s)\n"
		" 1. Grants will not be issued. This will\n"
		"    result in data retransmission.\n"
		" 2. MAP will not include any slots for\n"
		"    best effort requests.\n"
		"\n"
		"SUGGESTION(s):\n"
		" 1. This is a normal protocol behavior\n"
		"    during congestion period.\n"
		"    Grants will be issued in subsequent\n"
		"    MAP messages.\n"
		" 2. If this behavior is not desired, \n"
        "    ensure that the individual cable\n"
		"    modems do not request more resources\n"
		"    than available by\n"
		"    - decreasing the number of requested\n"
		"      grants,\n"
		"    - increasing the time covered by MAP.");
	FOUT;
	}


void
docsis_log_map_full_many_cont_slots (void)
	{

	FIN (docsis_log_map_full_many_cont_slots (void));

	op_prg_log_entry_write (
		docsis_results_warn_loghndl,
		"WARNING(s):\n"
		" This CMTS process is not able to\n"
		" issue any grants.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The configured number of contention\n"
		" slots in each MAP is equal or higher\n"
		" than the total number of slots in a MAP.\n"
		"\n"
		"ACTION(s)\n"
		" 1. Grants will not be issued.\n"
		"    This will result in data\n"
		"    retransmission.\n"
		" 2. MAP will not include any \n"
		"    reservation slots.\n"
		"\n"
		"SUGGESTION(s):\n"
		" 1. Decrease the value for \"Number of\n"
		"    Contention Slots\" configured in\n"
		"    \"Request\\Data IE\" attribute.\n"
		"    This value represents the number\n"
		"    of slots that are allocated for\n"
		"    contention in each MAP.\n"
		" 2. Increase the value for\n"
		"    \"Time Covered by MAP\"");
	FOUT;
	}


void
docsis_log_usg_no_slots (int sid, int requested_slots, int available_slots)
	{

	FIN (docsis_log_usg_no_slots (sid, requested_slots, available_slots));

	op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"WARNING(s):\n"
		" This CMTS process is not able to\n"
		" issue unsolicited grant for SID: %d.\n"
		" Number of requested slots: %d\n"
		" Number of available slots: %d\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" 1. The requested number of slots is\n"
		"    unavailable.\n"
		" 2. The sum of all unsolicited grant\n"
		"    requests, contention and maintenance\n"
		"    slots exceeds the total number\n"
		"    of slots in the MAP.\n"
		"\n"
		"ACTION(s)\n"
		" 1. Grants will not be issued in\n"
		"    the current MAP.\n"
		" 2. This may be a normal behavior and\n"
		"    grants will be issued in subsequent\n"
		"    MAP messages.\n"
		"\n"
		"SUGGESTION(s):\n"
		" 1. Decrease \"Number of Contention\n"
		"    Slots\" for \"Request\\Data IE\"\n"
		"    information elements.\n"
		"    This value represents the number\n"
		"    of slots that are allocated for\n"
		"    contention in each MAP.\n"
		" 2. Increase the value for\n"
		"    \"Time Covered by MAP\"",
		sid, requested_slots, available_slots);
	FOUT;
	}


void
docsis_log_total_slots_exceeded (int map_slots, int usg_slots, int req_slots, int num_contention_slots)
	{

	FIN (docsis_log_total_slots_exceeded (map_slots, usg_slots, req_slots, num_contention_slots));
	
		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" This CMTS node is unable to issue\n"
		" all grants requested by individual\n"
		" cable modems.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The sum of requested grants from\n"
		" this CMTS exceeds the number\n"
		" of slots in the MAP.\n"
		" Total number of slots:        %d\n"
		" Number of contention slots:   %d\n"
		" Sum of requested grants\n"
		"    for UGS service:           %d\n"
		" Sum of granted requests\n"
		"   for real-time polling:      %d\n"  
		"\n"
		"ACTION(s)\n"
		" Terminating the simulation.\n"
		"\n"
		"SUGGESTION(s):\n"
		" 1. Increase the total number of slots\n"
		"    in the  MAP by increasing\n"
		"    \"Time Covered by MAP\".\n"
		" 2. Decrease \"Number of Contention\n"
		"    Slots\" for \"Request\\Data IE\".\n"
		"    This value represents the number\n"
		"    of contention slots allocated\n"
		"    in each MAP.\n"
		" 3. Decrease the number of cable\n"
		"    modems connected to this CMTS.\n"
		" 4. Decrease the size of grants.\n"
		"    This is configurable on CM in\n"
		"    \"Grant Size\" attribute.\n",
		map_slots, num_contention_slots, usg_slots, req_slots);

	FOUT;
	}


void
docsis_log_frag_not_supported_slots_needed (int sid, int slots_left, int req_slot)
	{

	FIN (docsis_log_frag_not_supported_slots_needed (sid, slots_left, req_slot));

	op_prg_log_entry_write (
		docsis_results_warn_loghndl,
		"WARNING(s):\n"
		" This CMTS process is not able to\n"
		" grant a best effort request.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The requested number of slots is\n"
		" unavailable.\n"
		" Since the session with SID \"%d\"\n"
		" does not support fragmentation,\n"
		" this CMTS node is unable to issue\n"
		" grants for a portion of the data.\n"
		" Number of requested slots: %d\n"
		" Number of available slots: %d\n"
		"\n"
		"ACTION(s):\n"
		" Requested grants will not be issued\n"
		" in the current MAP message.\n"
		" An attempt will be made to include\n"
		" them in subsequent MAP messages.\n"
		"\n"
		"SUGGESTION(s):\n"
		" This may be a normal protocol behavior\n"
		" resulting in an increased session delay.\n"
		" To decrease the delay:\n"
		" 1. Support fragmentation on the cable\n"
		"    modem with SID: %d.\n"
		" 2. Increase \"Time Covered by MAP\".\n"
		" 3. Decrease the total amount of requested\n"
		"    grants in the network.\n"
		" 4. Decrease the value for \"Number of\n"
		"    Contention Slots\" for \"Request\\Data\"\n"
		"    information elements.\n"
		"    This value represents the number\n"
		"    of slots that are allocated for\n"
		"    contention in each MAP.\n",
		sid, req_slot, slots_left, sid);
	FOUT;
	}


void
docsis_log_cm_not_connected (void)
	{

	FIN (docsis_log_cm_not_connected ());

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" This CM node is not connected to\n"
		" cable network.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The node was not connected to any\n"
		" cable bus.\n"
		"\n"
		"ACTION(s):\n"
		" DOCSIS MAC layer will not be\n"
		" initialized and the process will\n"
		" not start.\n"
		" Higher layer data will not be sent\n"
		" to the network and the node will\n"
		" not receive any data from the network.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Connect the node to a docsis bus.\n");

		FOUT;
	}


void
docsis_log_cmts_not_connected (void)
	{

	FIN (docsis_log_cmts_not_connected ());

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"WARNING(s):\n"
		" The CMTS node is not connected to\n"
		" cable network.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The node was not connected to any\n"
		" cable bus.\n"
		"\n"
		"ACTION(s):\n"
		" DOCSIS MAC layer will not be\n"
		" initialized and the process will\n"
		" not start.\n"
		" Higher layer data will not be sent\n"
		" to the network and the node will\n"
		" not receive any data from the network.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Connect the node to a docsis bus.\n"
		" You may ignore this message, if the\n"
		" CMTS node has multiple docsis\n"
		" interfaces and some of them are left\n"
		" unconnected intentionally.\n");

		FOUT;
	}

void
docsis_log_no_master_list_entry (int sid)
	{

	FIN (docsis_log_no_master_list_entry (sid));

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" The SID - %d does not have an entry \n"
		" in the CMTS master list.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" Internal Error.\n"
		"\n"
		"ACTION(s):\n"
		" Simulation will be terminated.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Contact OPNET Technical Support.\n", sid);

		FOUT;
	}

void
docsis_log_max_profile_name_length_exceeded (const char* profile_name_ptr, const char* profile_ptr)
	{

	FIN (docsis_log_max_profile_name_length_exceeded (profile_name_ptr, profile_ptr));

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"WARNING(s):\n"
		" The specified %s\n"
		" name (%s)\n"
		" is longer than the allowed maximum\n"
		" number of characters.\n"
		"\n"
		"ACTION(s):\n"
		" The profile name would be truncated.\n"
		" This may lead to multiple\n"
		" profiles having the same name.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Rename the profile name so as it\n"
		" contains less than (%d) characters.\n", profile_ptr,
		profile_name_ptr, (DOCSISC_MAX_PROFILE_NAME_LENGTH-1));
	
		FOUT;
	}

void
docsis_log_max_profile_entries_exceeded (const char* profile_ptr)
	{

	FIN (docsis_log_max_profile_entries_exceeded (profile_ptr));

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"WARNING(s):\n"
		" Defined number of %s\n"
		" profiles is higher than\n"
		" the allowed maximum.\n"
		"\n"
		"ACTION(s):\n"
		"Only (%d) entries will be registered.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Limit the number of defined \n"
		" %s profiles to (%d).\n", profile_ptr, 
		(DOCSISC_MAX_PROFILES-1), profile_ptr, (DOCSISC_MAX_PROFILES-1));
	FOUT;
	}

void
docsis_log_no_docsis_conf_object (void)
	{

	FIN (docsis_log_no_docsis_conf_object ());

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" The network model does not contain\n"
		" DOCSIS attribute configuration object.\n"
		" Certain DOCSIS attributes cannot be\n"
		" resolved due to missing object.\n"
		"\n"
		"ACTION(s):\n"
		" Terminating the simulation.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Include the DOCSIS configuration object\n"
		" in the network.\n"
		" The object can be found in the DOCSIS\n"
		" object palette.\n");

	FOUT;
	}

void
docsis_log_undefined_profile (const char* profile_type, const char* profile_name)
	{

	FIN (docsis_log_undefined_profile (profile_type));

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" The profile %s being used for \n"
		" %s has not been \n"
		" defined in the DOCSIS attribute \n" 
		" configuration object.\n"
		"\n"
		"ACTION(s):\n"
		" Using a default profile for\n"
		" %s.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Ensure that the profile names being\n"
		" used for %s\n"
		" are defined in the DOCSIS attribute \n" 
		" configuration object.\n", profile_name, profile_type, profile_type, profile_type);

	FOUT;
	}

void
docsis_log_suppress_size_negative (char* profile_name)
	{

	FIN (docsis_log_suppress_size_negative (profile_name));

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" The packet size after suppression is\n"
		" negative.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
        " Problem in the suppression scheme\n"
        " definition.\n"
        " Used suppression scheme: (%s)\n"
		"\n"
		"ACTION(s):\n"
		" The packet headers will not be\n"
        " suppressed.\n"
		"\n"
		"SUGGESTION(s):\n"
        " 1. Re-define the used suppression scheme.\n"
        " 2. Ensure that the model suppresses only\n"
        "    the headers contained in each DOCSIS frame.\n"
        " 3. If the model suppresses transport header,\n"
        "    make sure that the correct header is\n"
        "    suppressed.\n",
		profile_name);
	  
	FOUT;
	}


void
docsis_log_ugs_max_pkt_size_exceeded (void)
	{
	static Boolean    already_printed = OPC_FALSE;

	FIN (docsis_log_ugs_max_pkt_size_exceeded ());

	if (already_printed == OPC_FALSE)
		{
		already_printed = OPC_TRUE;

        op_prg_log_entry_write (
	    docsis_config_error_loghndl,
		"ERROR(s):\n"
	    " This cable modem is unable to send\n"
	    " received packet to the CMTS.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
	    " The packet size received from a higher\n"
	    " layer is greater than the maximum\n"
	    " packet size specified for UGS service.\n"
	    "\n"
		"ACTION(s):\n"
	    " 1. The packet will never be sent.\n"
	    " 2. No other packets received from\n"
	    "    a higher layer and using UGS service\n"
	    "    will be sent.\n"
	    " This log message will not be repeated.\n"
		"\n"
		"SUGGESTION(s):\n"
	    " Ensure that a higher layer never sends\n"
	    " a packet larger than the configured\n"
	    "\"Grant Size\".\n"
	    " 1. Increase the value configured for\n"
        "    \"Grant Size\".\n"
	    " 2. If TCP is used, decrease the maximum\n"
	    "    packet size it sends to a lower layer.\n"
	    "    This value is configured using \n"
	    "    \"TCP Parameters\",\"Maximum Segment \n"
	    "    Size (bytes)\" attribute.\n"
		);
      }
	  
	FOUT;
	}


void
docsis_log_cmts_data_rcvd_before_reg (void)
	{
	static Boolean    already_printed = OPC_FALSE;

	FIN (docsis_log_cmts_data_rcvd_before_reg ());

	if (already_printed == OPC_FALSE)
		{
		already_printed = OPC_TRUE;

		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" CMTS has received unexpected data.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" The process has received data from\n"
		" a higher layer before the registration\n"
		" of individual CMs has been completed.\n"
		"\n"
		"ACTION(s):\n"
		" All received packets will be destroyed.\n"
		" This message will not be repeated.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Ensure that data are sent only\n"
		" after the registration process\n"
		" has been completed.\n"
		" 1. Increase the application start time, or\n"
		" 2. Decrease the end of registration time.\n"
		"    specified in \"DOCSIS CMTS Parameters\".\n"
		"    \"Management Message Intervals\".\"End\n"
		"    \"of Ranging\".\n"
		);
		}
	FOUT;
	}

void
docsis_log_cm_data_rcvd_before_reg (void)
	{
	static Boolean    already_printed = OPC_FALSE;

	FIN (docsis_log_cm_data_rcvd_before_reg ());
	
	if (already_printed == OPC_FALSE)
		{
		/* Make sure that notif handles have been initialized.	*/ 
		docsis_notif_log_handles_init ();
		
		already_printed = OPC_TRUE;
		
		op_prg_log_entry_write (
		docsis_config_error_loghndl,
		"ERROR(s):\n"
		" CM has received unexpected data.\n"
		"\n"
		"POSSIBLE CAUSE(s):\n"
		" 1. The process has received data from\n"
		"    a higher layer before the registration\n"
		"    has been completed.\n"
	    " 2. This CM is connected to a router.\n"
		"    Please note that the current model does\n"
		"    not support this configuration.\n"
		"\n"
		"ACTION(s):\n"
		" All received packets will be destroyed.\n"
		" This message will not be repeated.\n"
		"\n"
		"SUGGESTION(s):\n"
		" Ensure that data are sent only\n"
		" after the registration process\n"
		" has been completed.\n"
		" 1. Increase the application start time.\n"
		" 2. Reconfigure the model so that no CM\n"
		"    connected to a router other than CMTS.\n");
		}
	FOUT;
	}

void
docsis_log_up_dn_ch_overlap (int dn_ch_id, int up_ch_id)
	{

	FIN (docsis_log_up_dn_ch_overlap (dn_ch_id, up_ch_id));

	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" Overlap between Downstream Channel %d\n"
	" and Upstream Channel %d.\n"
	"\n"
	"POSSIBLE CAUSE(s):\n"
	" The channels might have the same center\n"
	" frequency or if the center frequencies\n"
	" are different, their bandwidths could be\n"
	" such that they are resulting in an overlap.\n"
	"\n"
	"ACTION(s):\n"
	" Collision among the packets on these\n"
	" two channels whenever the packets have\n"
	" overlapping transmissions.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Ensure that the center frequency\n"
	" and the bandwidth for these two\n"
	" channels are chosen such that there\n"
	" is no overlap. \n", dn_ch_id, up_ch_id );
	
	FOUT;
	}


void
docsis_log_up_up_ch_overlap (int up_ch1_id, int up_ch2_id)
	{

	FIN (docsis_log_up_up_ch_overlap (up_ch1_id, up_ch2_id));

	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" Overlap between the Upstream Channel %d\n"
	" and Upstream Channel %d.\n"
	"\n"
	"POSSIBLE CAUSE(s):\n"
	" The channels might have the same center\n"
	" frequency or if the center frequencies\n"
	" are different, their bandwidths could be\n"
	" such that they are resulting in an overlap.\n"
	"\n"
	"ACTION(s):\n"
	" Collision among the packets on these\n"
	" two channels whenever the packets have\n"
	" overlapping transmissions.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Ensure that the center frequency\n"
	" and the bandwidth for these two\n"
	" channels are chosen such that there\n"
	" is no overlap. \n", up_ch1_id, up_ch2_id);
	
	FOUT;
	}


void
docsis_log_dn_dn_ch_overlap (int dn_ch1_id, int dn_ch2_id)
	{

	FIN (docsis_log_dn_dn_ch_overlap (dn_ch1_id, dn_ch2_id));

	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" Overlap between Downstream Channel %d\n"
	" and Downstream Channel %d.\n"
	"\n"
	"POSSIBLE CAUSE(s):\n"
	" The channels might have the same center\n"
	" frequency or if the center frequencies\n"
	" are different, their bandwidths could be\n"
	" such that they are resulting in an overlap.\n"
	"\n"
	"ACTION(s):\n"
	" Collision among the packets on these\n"
	" two channels whenever the packets have\n"
	" overlapping transmissions.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Ensure that the center frequency\n"
	" and the bandwidth for these two\n"
	" channels are chosen such that there\n"
	" is no overlap. \n", dn_ch1_id, dn_ch2_id);
	
	FOUT;
	}


void
docsis_log_dnstrm_not_exists (void)
	{
	/* This function is called when the user associates a non-existent  */
	/* downstream with an Upstream Channel.								*/ 
	FIN (docsis_log_dnstrm_not_exists (void));

	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" The Downstream Index associated \n"
	" with an Upstream Channel does\n"
	" not exist.\n"
	"\n"
	"ACTION(s):\n"
	" The Default Downstream 0\n"
	" would be associated with the\n"
	" Upstream Channel.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Ensure that the Associated\n"
	" Downstreanm Index specified\n"
	" for an Upstream Channel is\n"
	" less than the number of \n"
	" Downstream Channels defined.\n");
	
	FOUT;
	}

void
docsis_log_cmts_unexpected_pkt_received (void)
	{
	
	/** This function is executed when CMTS node receives	**/
	/** a packet with unexpected format.					**/
	FIN (docsis_log_cmts_unexpected_pkt_received ());
	
	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" The node received a packet with\n"
	" unexpected format.\n"
	"\n"
	"POSSIBLE CAUSE(s):\n"
	" There are multiple CMTSs connected\n"
	" to the same cable bus.\n" 
	"\n"
	"ACTION(s):\n"
	" The packet is destroyed and\n"
	" the simulation is terminated.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Ensure that there is exactly\n"
	" one CMTS connected to each\n"
	" cable bus.\n");

	FOUT;
	}


void
docsis_log_upstrm_not_supp (int channel_id, int num_channels, Objid cm_node_objid)
	{
	char			cm_name [OMSC_HNAME_MAX_LEN];
	
	/* This function is called when the user associates a non-existent  */
	/* downstream with an Upstream Channel.								*/ 
	FIN (docsis_log_upstrm_not_supp (channel_id, num_channels, cm_node_objid));
	
	/* Get the name of the cable modem.	*/
	oms_tan_hname_get (cm_node_objid, cm_name);

	op_prg_log_entry_write (
	docsis_config_error_loghndl,
	"ERROR(s):\n"
	" Cable modem (CM) connected to this CMTS\n"
	" selected an unsupported upstream channel ID.\n"
	" Cable modem name:       %s\n"
	" Specified value:        %d\n"
	" The highest supported upstream channel: %d\n"
	"\n"
	"ACTION(s):\n"
	" CM will be assigned a default channel:  %d\n"
	"\n"
	"SUGGESTION(s):\n"
	" 1. If CMs are allowed to select upstream channels,\n"
	"    ensure that the specified \"Upstream Channel ID\" \n"
    "    is less than the number of upstream channels \n"
	"    supported by this CMTS.\n"
	" 2. If CMTS is responsible for channel assignment,\n"
	"    set \"Channel Assignment\" to \"By CMTS\".\n"
	"    This attribute is configurable under\n"
    "    \"DOCSIS CMTS Parameters.Physical Media Parameters.\n"
    "    Upstream Channels.Channel Assignment\".",
	cm_name, channel_id, num_channels - 1, DOCSISC_DFLT_UPSTRM_CH);
	
	FOUT;
	}
