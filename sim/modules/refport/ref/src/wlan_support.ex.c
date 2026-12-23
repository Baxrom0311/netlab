/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wireless_lan/wlan_support.ex.c (47597 bytes, 1308 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wlan_dispatch, wlan_mac_hcf.
 */
/** wlan_support.ex.c				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.							**/
#include <opnet.h>
#include <string.h>
#include "wlan_support.h"


/*  Variables defined for Pooled Memory allocation.        */
static Pmohandle        	wlan_pk_dhstruct_pmh = NULL;
static Pmohandle			wlan_pk_bbstruct_pmh = NULL;
static Pmohandle        	wlan_pk_chstruct_pmh = NULL;

void
wlan_pk_field_indices_initialize (void)
	{
	/** This function is called once per simulation. It initializes	**/
	/** the global, read-only variables that are used as the index	**/
	/** arguments while getting/setting/accessing the fields of the	**/
	/** packet formats of the WLAN frames. Indices are preferred to	**/
	/** field names for faster execution.							**/
	FIN (wlan_pk_field_indices_initialize (void));
	
	/* Populate the global variables that will contain the indices	*/
	/* of the fields of the "wlan_mac" packet format in	order to	*/
	/* set/get packet field values in a quicker way.				*/
	WLANC_DATA_TYPE_FD   = op_pk_name_to_index ("wlan_mac", "Type");
	WLANC_DATA_HEADER_FD = op_pk_name_to_index ("wlan_mac", "Wlan Header");
	WLANC_DATA_QOS_FD    = op_pk_name_to_index ("wlan_mac", "QoS Control");
	WLANC_DATA_BODY_FD   = op_pk_name_to_index ("wlan_mac", "Frame Body");
	WLANC_DATA_ACCEPT_FD = op_pk_name_to_index ("wlan_mac", "Accept");
	WLANC_DATA_PKID_FD   = op_pk_name_to_index ("wlan_mac", "Data Packet ID");
	
	/* Similarly populate the global variables that will contain	*/
	/* the indices of the fields of the "wlan_control" packet		*/
	/* format in order to set/get packet field values in a quicker	*/
	/* way.															*/
	WLANC_CNTL_TYPE_FD   = op_pk_name_to_index ("wlan_control", "Type");
	WLANC_CNTL_HEADER_FD = op_pk_name_to_index ("wlan_control", "Wlan Header");
	WLANC_CNTL_BA_FD     = op_pk_name_to_index ("wlan_control", "Block_ACK_Fields");
	WLANC_CNTL_ACCEPT_FD = op_pk_name_to_index ("wlan_control", "Accept");
	
	/* Repeat the same for the body fields of the management		*/
	/* frames, like beacons and action frames.						*/
	WLANC_BEACON_BODY_FD      = op_pk_name_to_index ("wlan_beacon_body", "Beacon Body");
	WLANC_ACT_MGMT_CAT_ACT_FD = op_pk_name_to_index ("wlan_action_mmpdu_body", "Category and Action");
	WLANC_ACT_MGMT_TID_FD     = op_pk_name_to_index ("wlan_action_mmpdu_body", "TID");
	WLANC_ACT_MGMT_PARAMS_FD  = op_pk_name_to_index ("wlan_action_mmpdu_body", "Action Specific Fields");
	
	FOUT;
	}

WlanT_Data_Header_Fields*
wlan_pk_dhstruct_create (void)
    {
    WlanT_Data_Header_Fields*   pk_dhstruct_ptr;
    
    /**  Allocate memory for packet field structure and initialize  **/
    /**  all components of the data structure. "Pooled" memory is   **/
	/**  used to allocate wlan packet fields data structure         **/
    /**  allocation block since they are frequently created         **/
    /**  and destroyed.                                             **/
    FIN (wlan_pk_dhstruct_create ());

    /*  If the pooled memory object has not yet been defined, do	*/
    /*  so now, prior to allocation.                                */
    if (!wlan_pk_dhstruct_pmh)
        {
        wlan_pk_dhstruct_pmh = op_prg_pmo_define ("wlan packet data headers fields", sizeof (WlanT_Data_Header_Fields), 64);

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("wlan_mac", "Wlan Header", wlan_pk_data_header_pkprint);		
        }

    pk_dhstruct_ptr = (WlanT_Data_Header_Fields *) op_prg_pmo_alloc (wlan_pk_dhstruct_pmh);
 	if (pk_dhstruct_ptr == OPC_NIL)
		 {
		 op_sim_end ("Error in wlan support code:", "Unable to allocate memory for wlan packet fields.", OPC_NIL, OPC_NIL);
		 }
 
	/* Initialize the header fields.								*/
	pk_dhstruct_ptr->more_frag 		  = 0; 
	pk_dhstruct_ptr->retry 			  = OPC_FALSE; 
	pk_dhstruct_ptr->order 			  = 0;
	pk_dhstruct_ptr->tods 			  = 0;
	pk_dhstruct_ptr->fromds 		  = 0;
	pk_dhstruct_ptr->duration 		  = 0;	/* Duration for which the channel is contended 					*/
	pk_dhstruct_ptr->address1 		  = 0;	/* Destination Address of the final recipient(s) of the frame.	*/
	pk_dhstruct_ptr->address2 		  = 0;	/* Source Address from where the frame is originated.			*/
	pk_dhstruct_ptr->address3         = 0;	/* Receiver Address that identifies the immediated recipient	*/
											/* station(s) address.											*/
	pk_dhstruct_ptr->sequence_control = 0; 	/* Sequence control field containing sequence and fragment nums.*/
	pk_dhstruct_ptr->address4         = 0;	/* Transmitter Address of the station that has last transmitted	*/
											/* the frame.													*/	 
	pk_dhstruct_ptr->more_data        = 0;  /* Indicates STA has additional packets to send. Implemented 	*/
	 									   	/* only for PCF 												*/								
	     
	FRET (pk_dhstruct_ptr);
    }  
 
  
WlanT_Control_Header_Fields* 
wlan_pk_chstruct_create () 
    { 
    WlanT_Control_Header_Fields*        pk_chstruct_ptr; 
     
    /**  Allocate memory for packet field structure and initialize	**/ 
    /**  all components of the data structure. "Pooled" memory is	**/ 
    /**  used to allocate wlan packet fields data structure			**/ 
    /**  allocation block since they are frequently created			**/ 
    /**  and destroyed.                                   			**/ 
    FIN (wlan_pk_chstruct_create ()); 
 
    /*  If the pooled memory object has not yet been defined, do    */ 
    /*  so now, prior to allocation.                                */ 
    if (!wlan_pk_chstruct_pmh)
        { 
        wlan_pk_chstruct_pmh = op_prg_pmo_define ("wlan packet control header fields", sizeof (WlanT_Control_Header_Fields), 64); 

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("wlan_control", "Wlan Header", wlan_pk_control_header_pkprint);		 
        } 
 
    pk_chstruct_ptr = (WlanT_Control_Header_Fields *) op_prg_pmo_alloc (wlan_pk_chstruct_pmh); 
 	if (pk_chstruct_ptr == OPC_NIL) 
		{ 
		op_sim_end ("Error in wlan support code:", "Unable to allocate memory for wlan packet fields.", OPC_NIL, OPC_NIL); 
		} 	
 
    /*  Initialize all fields of the packet fields data structure   */ 
	pk_chstruct_ptr->retry     = OPC_FALSE; 
	pk_chstruct_ptr->duration  = 0;		/* Duration for which the channel is contended 					*/
	pk_chstruct_ptr->rx_addr   = 0;    	/* Destination Address of the final recipient(s) of the frame.	*/
	pk_chstruct_ptr->tx_addr   = 0;    	/* Source Address from where the frame is originated.			*/
	 
    FRET (pk_chstruct_ptr); 
    }   
 
 
WlanT_Beacon_Body_Fields* 
wlan_pk_bbstruct_create () 
    { 
    WlanT_Beacon_Body_Fields*   pk_bbstruct_ptr; 
     
    /**  Allocate memory for packet field structure and initialize	**/ 
    /**  all components of the data structure. "Pooled" memory is	**/ 
    /**  used to allocate wlan packet fields data structure    		**/ 
    /**  allocation block since they are frequently created      	**/ 
    /**  and destroyed.                                         	**/ 
    FIN (wlan_pk_bbstruct_create ()); 
 
    /*  If the pooled memory object has not yet been defined, do    */ 
    /*  so now, prior to allocation.                                */ 
    if (!wlan_pk_bbstruct_pmh)
        { 
        wlan_pk_bbstruct_pmh = op_prg_pmo_define ("wlan packet Beacon body fields", sizeof (WlanT_Beacon_Body_Fields), 64); 

		/* Initialize the print procedure for the structures.       */
		op_pk_format_print_proc_set ("wlan_beacon_body", "Beacon Body", wlan_pk_beacon_body_pkprint);		 
        } 
 
    pk_bbstruct_ptr = (WlanT_Beacon_Body_Fields *) op_prg_pmo_alloc (wlan_pk_bbstruct_pmh); 
 	if (pk_bbstruct_ptr == OPC_NIL) 
		 { 
		 op_sim_end ("Error in wlan support code:", "Unable to allocate memory for wlan beacon body fields.", OPC_NIL, OPC_NIL); 
		 } 
 
    /*  Initialize all fields of the packet fields data structure   */ 
	 pk_bbstruct_ptr->timestamp          = 0.0; 			
	 pk_bbstruct_ptr->beacon_intv        = 0.0; 			
	 pk_bbstruct_ptr->non_erp_present    = OPC_FALSE;	
	 pk_bbstruct_ptr->cf_par.cfp_count        = 0;	
	 pk_bbstruct_ptr->cf_par.cfp_period       = 0;
	 pk_bbstruct_ptr->cf_par.cfp_maxduration  = 0;
	 pk_bbstruct_ptr->cf_par.cfp_durremaining = 0;			
	 
    FRET (pk_bbstruct_ptr); 
    } 


void*
wlan_pk_dhstruct_copy (void* pk_dh_ptr, unsigned int size)
    {
    void*  copy_pk_dh_ptr;
 
    /**  Copy the packet field structure.    **/
    FIN (wlan_pk_dhstruct_copy (pk_dh_ptr));
 
    /*  Allocate memory for packet field structure and	*/
    /*  copy it.                                        */
    copy_pk_dh_ptr = op_prg_pmo_alloc (wlan_pk_dhstruct_pmh);
    op_prg_mem_copy (pk_dh_ptr, copy_pk_dh_ptr, size);
 
    FRET (copy_pk_dh_ptr);
    } 
 

void* 
wlan_pk_chstruct_copy (void* pk_ch_ptr, unsigned int size) 
    { 
    void*  copy_pk_ch_ptr; 
  
    /**  Copy the packet field structure.    **/ 
    FIN (wlan_pk_chstruct_copy (pk_ch_ptr)); 
  
    /*  Allocate memory for packet field structure and 	*/ 
    /*  copy it.                                        */ 
    copy_pk_ch_ptr = op_prg_pmo_alloc (wlan_pk_chstruct_pmh); 
    op_prg_mem_copy (pk_ch_ptr, copy_pk_ch_ptr, size); 
  
    FRET (copy_pk_ch_ptr); 
    }  
 
void*
wlan_pk_bbstruct_copy (void* pk_bb_ptr, unsigned int size)
    {
    void*  	copy_pk_bb_ptr;
	
    /** Copy the packet field structure.    			**/
    FIN (wlan_pk_bbstruct_copy (pk_bb_ptr));
 
    /* Allocate memory for packet field structure and 	*/
    /* copy it.                                        	*/
    copy_pk_bb_ptr = op_prg_pmo_alloc (wlan_pk_bbstruct_pmh);
    op_prg_mem_copy (pk_bb_ptr, copy_pk_bb_ptr, size);
 
	/* If exists, also copy the contents of EDCA 		*/
	/* parameter set information.						*/
	if (((WlanT_Beacon_Body_Fields *) pk_bb_ptr)->edca_param_set_arr != OPC_NIL)
		{
		((WlanT_Beacon_Body_Fields *) copy_pk_bb_ptr)->edca_param_set_arr = (WlanT_AC_EDCA_Param_Rec *)
			op_prg_mem_copy_create (((WlanT_Beacon_Body_Fields *) pk_bb_ptr)->edca_param_set_arr, sizeof (WlanT_AC_EDCA_Param_Rec) * WLANC_HCF_AC_COUNT);
		}
	
    FRET (copy_pk_bb_ptr);
    } 

void
wlan_pk_dhstruct_destroy (void* pk_dhstruct_ptr)
    {
    /**  Deallocate the packet structure memory.     **/
    FIN (wlan_pk_dhstruct_destroy (pk_dhstruct_ptr));
     
	/* Destroy frame control field structure         */
    op_prg_mem_free (pk_dhstruct_ptr);
    
    FOUT;
    } 
 

void 
wlan_pk_chstruct_destroy (void* pk_chstruct_ptr) 
    { 
    /*  Deallocate the packet structure memory.     */ 
    FIN (wlan_pk_chstruct_destroy (pk_chstruct_ptr)); 
	 
	/* Destroy frame control field structure         */     
    op_prg_mem_free (pk_chstruct_ptr); 
     
    FOUT; 
    } 


void
wlan_pk_bbstruct_destroy (void* pk_bbstruct_ptr)
    {
    /**  Deallocate the packet structure memory.     **/
    FIN (wlan_pk_bbstruct_destroy (pk_bbstruct_ptr));
     
	/* Destroy frame control field structure         */
	if (((WlanT_Beacon_Body_Fields *) pk_bbstruct_ptr)->edca_param_set_arr != OPC_NIL)
		op_prg_mem_free (((WlanT_Beacon_Body_Fields *) pk_bbstruct_ptr)->edca_param_set_arr);
    op_prg_mem_free (pk_bbstruct_ptr);
    
    FOUT;
    } 


void
wlan_pk_data_header_pkprint (void* structure_ptr, PrgT_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	WlanT_Data_Header_Fields* pk_dh_ptr;
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (wlan_pk_data_header_pkprint (structure_ptr, output_list));

    pk_dh_ptr = (WlanT_Data_Header_Fields *) structure_ptr;

	sprintf(temp_str, "      more_frag        int         %-16d(1)", pk_dh_ptr->more_frag);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      retry            Boolean     %-16d(1)", pk_dh_ptr->retry);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      order            int         %-16d(1)", pk_dh_ptr->order);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      tods             int         %-16d(1)", pk_dh_ptr->tods);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      fromds           int         %-16d(1)", pk_dh_ptr->fromds);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      duration         double      %-16.6f(16)", pk_dh_ptr->duration);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      address1         int64         "OPC_INT64_FMT, pk_dh_ptr->address1);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      address2         int64         "OPC_INT64_FMT, pk_dh_ptr->address2);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      address3         int64         "OPC_INT64_FMT, pk_dh_ptr->address3);	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      sequence_number  int         %-16d(96)", pk_dh_ptr->sequence_control >> WLANC_FRAG_NUM_SIZE);	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      fragment_number  int         %-16d(32)", pk_dh_ptr->sequence_control & WLANC_FRAG_NUM_BIT_MASK);	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      addr4 (omitted)  int 64        "OPC_INT64_FMT, pk_dh_ptr->address4);	
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)		
		
	sprintf(temp_str, "      more_data        int         %-16d(1)", pk_dh_ptr->more_data);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		
	FOUT;
	}

void
wlan_pk_control_header_pkprint (void* structure_ptr, PrgT_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	WlanT_Control_Header_Fields* pk_ch_ptr;
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (wlan_pk_control_header_pkprint (structure_ptr, output_list));

	pk_ch_ptr = (WlanT_Control_Header_Fields* ) structure_ptr;

	sprintf(temp_str, "      retry            Boolean     %-16d(1)", pk_ch_ptr->retry);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      duration         double      %-16.6f(16)", pk_ch_ptr->duration);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      rx_addr          int 64        "OPC_INT64_FMT, pk_ch_ptr->rx_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      tx_addr          int64         "OPC_INT64_FMT, pk_ch_ptr->tx_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		
	FOUT;
	}

void
wlan_pk_beacon_body_pkprint (void* structure_ptr, Prg_List* output_list)
	{
	char		temp_str[128];
	char*		alloc_str;
	WlanT_Beacon_Body_Fields* pk_bb_ptr;
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (wlan_pk_beacon_body_pkprint (structure_ptr, output_list));

	pk_bb_ptr = (WlanT_Beacon_Body_Fields* ) structure_ptr;

	sprintf(temp_str, "  timestamp       double      %-16.6f", pk_bb_ptr->timestamp);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "  beacon interval double      %-16.6f", pk_bb_ptr->beacon_intv);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "  CFP count       int         %-16d",   pk_bb_ptr->cf_par.cfp_count);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "  CFP period      int         %-16d",   pk_bb_ptr->cf_par.cfp_period);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list) 

	sprintf(temp_str, "  CFP max dur     double      %-16.6f", pk_bb_ptr->cf_par.cfp_maxduration);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "  CFP dur rem     double      %-16.6f", pk_bb_ptr->cf_par.cfp_durremaining);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		
	sprintf(temp_str, "  non-ERP present Boolean     %-16d",   pk_bb_ptr->non_erp_present);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		
	if (pk_bb_ptr->edca_param_set_arr == OPC_NIL)		
		sprintf(temp_str, "  AC EDCA params  struct arr  \"Unset\"");
	else
		sprintf(temp_str, "  AC EDCA params  struct arr  \"Set\"");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		
	FOUT;
	}

void
wlan_frame_type_conv (WlanT_Mac_Frame_Type frame_type, char *frame_type_name) 
	{
	/** This routine converts a frame type to a string			**/
	/** containing the type name.								**/
	FIN (wlan_frame_type_conv (frame_type, frame_type_name));
	
	switch (frame_type)
		{
		case WlanC_Beac:
			{
			strcpy (frame_type_name, "Beacon");
			break;
			}
		case WlanC_Action:
			{
			strcpy (frame_type_name, "Action");
			break;
			}
		case WlanC_BAR:
			{
			strcpy (frame_type_name, "WLAN BAR");
			break;
			}
		case WlanC_BA:
			{
			strcpy (frame_type_name, "WLAN BA");
			break;
			}
		case WlanC_Rts:
			{
			strcpy (frame_type_name, "WLAN RTS");
			break;
			}
		case WlanC_Cts:
			{
			strcpy (frame_type_name, "WLAN CTS");
			break;
			}
		case WlanC_Ack:
			{
			strcpy (frame_type_name, "WLAN ACK");
			break;
			}
		case WlanC_Cf_End:
			{
			strcpy (frame_type_name, "CF-End");
			break;
			}
		case WlanC_Cf_End_A:
			{
			strcpy (frame_type_name, "CF-End+ACK");
			break;
			}
		case WlanC_Data:
			{
			strcpy (frame_type_name, "WLAN Data");
			break;
			}
		case WlanC_QoS_Data:
			{
			strcpy (frame_type_name, "WLAN QoS Data");
			break;
			}
		case WlanC_Data_Ack:
			{
			strcpy (frame_type_name, "Data+CF-ACK");
			break;
			}
		case WlanC_Data_Poll:
			{
			strcpy (frame_type_name, "Data+CF-Poll");
			break;
			}
		case WlanC_Data_A_P:
			{
			strcpy (frame_type_name, "Data+CF-ACK+CF-Poll");
			break;
			}
		case WlanC_Data_Null:
			{
			strcpy (frame_type_name, "Null (no data)");
			break;
			}
		case WlanC_Cf_Ack:
			{
			strcpy (frame_type_name, "CF-ACK");
			break;
			}
		case WlanC_Cf_Poll:
			{
			strcpy (frame_type_name, "CF-Poll");
			break;
			}
		case WlanC_Cf_A_P:
			{
			strcpy (frame_type_name, "CF-ACK+CF-Poll");
			break;
			}
		case WlanC_None:
			{
			strcpy (frame_type_name, "WlanC_None");
			break;
			}
		default:
			{
			wlan_error_print ("Unknown frame type: unable to convert to char", OPC_NIL, OPC_NIL);
			break;
			}
		}
	
	FOUT;			
	}


int
wlan_bss_id_list_manage (int bssid, WlanT_Phy_Type bss_phy_type, const char* operation)
	{
	static List*	bss_id_11a_lptr = OPC_NIL;
	static List*	bss_id_11b_lptr = OPC_NIL;
	List*			bss_id_lptr;
	int				list_size;
	int				low, medium, high;
	Boolean			found;
	int*			list_elem_ptr;
	
	/** This function is responsible with the management of physical layer	**/
	/** technology specific BSS ID lists that are global to all instances	**/
	/** of this process model. These lists are used while assigning			**/
	/** channels to BSSs to obtain consecutive BSS indices for efficient	**/
	/** assignment of the channels. Since the lists are needed only during	**/
	/** the initialization process, they are destroyed in the last phase of	**/
	/** initialization. The function accepts only three types of operation:	**/
	/** "add", "get_index" and "destroy_list". In case of "get_index"		**/
	/** operation, the index of given BSS ID within its list is returned.	**/
	/** For other operations, the return value should be ignored.			**/
	FIN (wlan_bss_id_list_manage (bssid, operation));
	
	/* First determine which list we will be using.							*/
	bss_id_lptr = (bss_phy_type == WlanC_11a_PHY) ? bss_id_11a_lptr : bss_id_11b_lptr;
		
	/* Perform the requested operation.										*/
	if (strcmp (operation, "destroy_list") == 0)
		{
		/* As requested, destroy the BSS ID list and its elements, which	*/
		/* indicates assignments of channels to BSSs is complete.			*/
		if (bss_id_lptr != OPC_NIL)
			{
			for (list_size = op_prg_list_size (bss_id_lptr); list_size > 0; list_size--)
				op_prg_mem_free (op_prg_list_remove (bss_id_lptr, OPC_LISTPOS_HEAD));
		
			op_prg_mem_free (bss_id_lptr);
			if (bss_phy_type == WlanC_11a_PHY)
				bss_id_11a_lptr = OPC_NIL;
			else
				bss_id_11b_lptr = OPC_NIL;
			}
		}
	else
		{
		/* Either "add" or "get_index" operation is requested. First create	*/
		/* the list unless it has been already done.						*/
		if (bss_id_lptr == OPC_NIL)
			{
			bss_id_lptr = op_prg_list_create ();
			if (bss_phy_type == WlanC_11a_PHY)
				bss_id_11a_lptr = bss_id_lptr;
			else
				bss_id_11b_lptr = bss_id_lptr;
			}
		
		/* Search for the given BSS ID in the list using binary search.		*/
		for (low = 0, high = op_prg_list_size (bss_id_lptr) - 1, found = OPC_FALSE; low <= high && !found; )
			{
			medium = (low + high) / 2;
			list_elem_ptr = (int *) op_prg_list_access (bss_id_lptr, medium);
	
			if (*list_elem_ptr < bssid)
				low = medium + 1;
			else if (*list_elem_ptr > bssid)
				high = medium - 1;
			else
				found = OPC_TRUE;
			}
		
		/* Perform the requested operation using the search results.		*/
		if (strcmp (operation, "add") == 0)
			{
			/* We add the BSS ID into the list if it isn't already there.	*/
			if (!found)
				{
				list_elem_ptr  = (int *) op_prg_mem_alloc (sizeof (int));
				*list_elem_ptr = bssid;
				op_prg_list_insert (bss_id_lptr, list_elem_ptr, low);
				}
			}
		else if (strcmp (operation, "get_index") == 0)
			{
			/* Return the position of the given BSS ID in the list. If it	*/
			/* is not found, then it is an error condition.					*/
			if (found)
				{
				FRET (medium);
				}
			else
				wlan_error_print ("Index of an unknown BSS ID requested (internal error).", OPC_NIL, OPC_NIL);
			}
		else
			{
			/* No other operation is expected.								*/
			wlan_error_print ("Unknown operation on BSS ID list is requested (internal error).", OPC_NIL, OPC_NIL);
			}
		}
	
	/* Unless it is "get_index" operation, the return value is not			*/
	/* important.															*/
	FRET (1);
	}

void
wlan_rxgroup_reduce (Objid txch_objid, WlanT_Phy_Char_Code txch_phy, WlanT_Roam_State_Info* mac_roam_info_ptr)
	{
	unsigned int			old_rxch_count, new_rxch_count = 0;
	int						rxch_index, i;
	Objid*					old_rxch_objid_arr;
	Objid*					temp_rxch_objid_arr;
	Objid*					new_rxch_objid_arr = OPC_NIL;
	WlanT_Phy_Char_Code		rx_phy_char_code;
	double					tx_bandwidth, rx_bandwidth, tx_min_freq, rx_min_freq;	
	WlanT_Rx_State_Info*	rxch_state_ptr;
	List*					proc_record_lptr;
	static int				rxgroup_config_count = -1;
	
	/** This function is called after the channel/frequency			**/
	/** assignments are finalized in order to reduce the receiver	**/
	/** group of our transmitter channel by excluding the receiver	**/
	/** channels with non-overlapping frequency bands, which we can	**/
	/** neither interfere nor communicate with, for simulation		**/
    /** efficiency purposes. Receiver channels whose WLAN nodes		**/
	/** have roaming functionality enabled are not excluded in any	**/
	/** case since they can change their channels during the		**/
	/** simulation. Similarly, we will not remove any receiver from	**/
	/** the receiver group, if roaming is enabled for our own node.	**/
	/** The receivers that follow a different standard (i.e. we		**/
	/** operate in 802.11/11b/11g mode while the receiver in		**/
	/** question operates in 802.11a mode) will be excluded			**/
	/** regardless of our and their roaming functionality			**/
	/** configuration.												**/
	FIN (wlan_rxgroup_reduce (txch_objid, txch_phy, mac_roam_info_ptr));
	
	/* First check whether a dynamic receiver group configuration	*/
	/* utility object exists in the network. If it does, we will	*/
	/* not perform any changes in our transmitter's receiver group	*/
	/* and rely on user's configuration using that utility object.	*/
	/* Search the network-wide process registery to find out. There	*/
	/* is no need to do the search again, if it is already one by	*/
	/* another WLAN MAC process.									*/
	if (rxgroup_config_count < 0)
		{
		proc_record_lptr = op_prg_list_create ();
		oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_lptr, 
								 "protocol", OMSC_PR_STRING, "rx_group_config", OPC_NIL);
	
		/* The size of the list is equal to the number of objects	*/
		/* in the network that we are looking for.					*/
		rxgroup_config_count = op_prg_list_size (proc_record_lptr);
		
		/* Destroy the list and its elements.						*/
		for (i = rxgroup_config_count; i > 0; i--)
			op_prg_list_remove (proc_record_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_lptr);
		}

	/* Quit if receiver group configuration utility object count is	*/
	/* more than 0.													*/
	if (rxgroup_config_count > 0)
		{
		FOUT;
		}
	
	/* Get the current rxgroup set of our transmitter channel.		*/
	op_radio_txch_rxgroup_get (txch_objid, &old_rxch_count, &old_rxch_objid_arr);
	
	/* Quit if the initial receiver group is already empty.			*/
	if (old_rxch_count == 0)
		{
		FOUT;
		}
		
	/* Retrieve the channel settings of our transmitter channel.	*/
	op_ima_obj_attr_get (txch_objid, "min frequency", &tx_min_freq);
	op_ima_obj_attr_get (txch_objid, "bandwidth",     &tx_bandwidth);
	
	/* Convert the bandwidth from KHz to MHz.						*/
	tx_bandwidth /= 1000.0;
	
	/* Create a temporary array to store the receiver channel IDs	*/
	/* that are kept in the receiver group. Set the size of the		*/
	/* array considering the extreme case where none of the current	*/
	/* receiver channels are eliminated.							*/
	temp_rxch_objid_arr = (Objid *) op_prg_mem_alloc (old_rxch_count * sizeof (Objid));
	
	/* For every receiver channel in the group, check whether it	*/
	/* needs to be kept or removed from the group.					*/
	for (rxch_index = 0; rxch_index < old_rxch_count; rxch_index++)
		{
		/* Obtain the channel settings of the receiver channel.		*/
		op_ima_obj_attr_get (old_rxch_objid_arr [rxch_index], "min frequency", &rx_min_freq);
		op_ima_obj_attr_get (old_rxch_objid_arr [rxch_index], "bandwidth",     &rx_bandwidth);

		/* Convert the bandwidth from KHz to MHz.					*/
		rx_bandwidth /= 1000.0;
		
		/* Check for an overlap between the frequency bands.		*/
		if (tx_min_freq + tx_bandwidth > rx_min_freq && rx_min_freq + rx_bandwidth > tx_min_freq)
			{
			/* Because of overlap, we will keep the current 		*/
			/* receiver channel in the group.						*/
			temp_rxch_objid_arr [new_rxch_count++] = old_rxch_objid_arr [rxch_index];
			}
		else
			{
			/* Even though there is no overlap, don't exclude the	*/
			/* receiver if our node or its node has the roaming		*/
			/* functionality enabled. Check this by accessing the	*/
			/* receiver channel's state information. Identify the	*/
			/* channel as a WLAN receiver channel by checking its	*/
			/* first 4 bytes (state_info_id) of its state			*/
			/* information.											*/
			rxch_state_ptr = (WlanT_Rx_State_Info *) op_ima_obj_state_get (old_rxch_objid_arr [rxch_index]);
			if (rxch_state_ptr != OPC_NIL && rxch_state_ptr->state_info_id == WLANC_RXCH_STATE_ID && 
				rxch_state_ptr->roaming_info_ptr->enable_roaming)
				{
				/* The receiver's node is roaming capable.			*/
				/* Determine whether it operates 802.11a or			*/
				/* 802.11/11b/11g. Use DSSS to represent any		*/
				/* non-11a physical layer.							*/
				rx_phy_char_code = (rx_min_freq <= WLANC_11b_LAST_CHNL_MAX_FREQ) ? WlanC_Direct_Sequence : WlanC_OFDM_11a;
				
				/* Check whether our node is roaming capable.		*/
				if (mac_roam_info_ptr->enable_roaming)
					{
					/* Keep the receiver in the list if both nodes	*/
					/* use the same WLAN channel set.				*/
					if ((rx_phy_char_code == WlanC_OFDM_11a && txch_phy == WlanC_OFDM_11a) ||
						(rx_phy_char_code != WlanC_OFDM_11a && txch_phy != WlanC_OFDM_11a))
						temp_rxch_objid_arr [new_rxch_count++] = old_rxch_objid_arr [rxch_index];
					}
				else
					{
					/* Keep the receiver in the list if there is a	*/
					/* potential overlap due to its roaming			*/
					/* capability.									*/
					if ((rx_phy_char_code == WlanC_OFDM_11a && tx_min_freq + tx_bandwidth > WLANC_11a_FIRST_CHNL_MIN_FREQ) ||
						(rx_phy_char_code != WlanC_OFDM_11a && tx_min_freq < WLANC_11b_LAST_CHNL_MAX_FREQ))
						temp_rxch_objid_arr [new_rxch_count++] = old_rxch_objid_arr [rxch_index];
					}
				}
			else if (mac_roam_info_ptr->enable_roaming)
				{
				/* Our node is roaming capable, while the			*/
				/* receiver's node is not. Keep the receiver in the	*/
				/* rxgroup if there is potential overlap due to our	*/
				/* roaming capability.								*/
				if ((txch_phy == WlanC_OFDM_11a && rx_min_freq + rx_bandwidth > WLANC_11a_FIRST_CHNL_MIN_FREQ) ||
					(txch_phy != WlanC_OFDM_11a && rx_min_freq < WLANC_11b_LAST_CHNL_MAX_FREQ))
					temp_rxch_objid_arr [new_rxch_count++] = old_rxch_objid_arr [rxch_index];
				}
			}
		}
	
	/* Create an array that will hold the list of object IDs of the	*/
	/* receiver channels that are kept in the receiver group.		*/
	if (new_rxch_count != 0)
		{
		new_rxch_objid_arr = (Objid *) op_prg_mem_alloc (new_rxch_count * sizeof (Objid));
		
		/* Copy the object IDs from temporary list to the final		*/
		/* list.													*/
		op_prg_mem_copy (temp_rxch_objid_arr, new_rxch_objid_arr, new_rxch_count * sizeof (Objid));
		}
	
	/* Set the new list as the receiver group of our transmitter	*/
	/* channel.														*/
	op_radio_txch_rxgroup_set (txch_objid, new_rxch_count, new_rxch_objid_arr);
	
	/* Destroy the object ID arrays used in this function.			*/
	op_prg_mem_free (old_rxch_objid_arr);
	op_prg_mem_free (temp_rxch_objid_arr);
	op_prg_mem_free (new_rxch_objid_arr);
		
	FOUT;
	}

double
wlan_ctrl_response_drate_determine (double rcvd_data_rate)
	{
	/** This function computes and returns the data rate that needs to be	**/
	/** used for the transmission of a control response frame based on the	**/
	/** given data rate of last received frame, which is being responded.	**/
	/** The selection follows the rules of section 9.6 of the 802.11		**/
	/** standard and picks from mandatory 11a and 11g data rates.			**/
	FIN (wlan_ctrl_response_drate_determine (rcvd_data_rate));
	
	/* For high data rates, return the highest mandatory data rate: 24 Mbps.*/
	if (rcvd_data_rate >= 24000000.0)
		{
		FRET (24000000.0);
		}

	/* For any data rate below or equal to 12 Mbps, use the same data rate	*/
	/* (except 9 Mbps).														*/
	else if (rcvd_data_rate <= 12000000.0 && rcvd_data_rate != 9000000)
		{
		FRET (rcvd_data_rate);
		}
	
	/* Return 12 Mbps and 6 Mbps for 18 Mbps and 9 Mbps, respectively.		*/
	else if (rcvd_data_rate == 18000000.0)
		{
		FRET (12000000.0);
		}
	else
		{
		FRET (6000000.0);
		}
	}	

void
wlan_frame_tx_phy_info_set (Packet* frame_ptr, double tx_data_rate, WlanT_Phy_Type phy_type, WlanT_Phy_Char_Code phy_tech)
	{
	/** This function populates the "PHY Info" and "Tx Data Rate" fields	**/
	/** of the given frame, which is prepared for transmission.				**/
	FIN (wlan_frame_tx_phy_info_set (frame_ptr, tx_data_rate, phy_type, phy_tech));
	
	/* Set the physical layer technology information configured for this	*/
	/* node. If we are a MAC operating in 11g mode, then use DSSS instead	*/
	/* of ERP-OFDM if the transmission will be done in one of the			*/
	/* 802.11/11b data rates, so that also non-ERP STAs can decode our 		*/
	/* transmission.														*/
	if (phy_type == WlanC_11g_PHY && (tx_data_rate < 6000000.0 || tx_data_rate == 11000000.0))
		op_pk_nfd_set_int32 (frame_ptr, "PHY Info", WlanC_Direct_Sequence);
	else
		op_pk_nfd_set_int32 (frame_ptr, "PHY Info", phy_tech);
	
	/* Also set the data rate information to be used by the pipeline stages.*/
	op_pk_nfd_set_dbl (frame_ptr, "Tx Data Rate", tx_data_rate);
	
	FOUT;
	}

void
wlan_rcvd_pkt_higher_layer_forward (Packet* pkptr, Boolean bridge_mac, Sbhandle mac_client_reasmbl_buf, int hl_strm)
	{
	/** This function forwards the given packets to the higher		**/
	/** layer. It assures that only non-segments are forwarded		**/
	/** unless it is operating within a switch/bridge node. In that	**/
	/** case, the segment is inserted into the SAR buffer for		**/
	/** reassembly. If it completes a packet, then that packet is	**/
	/** forwarded.													**/
	FIN (wlan_rcvd_pkt_higher_layer_forward (pkptr, bridge_mac, mac_client_reasmbl_buf, hl_strm));
	
	/* If this MAC is a part of an end-node, i.e. not operating in	*/
	/* a bridge	or switch node, then we try to reassemble the		*/
	/* packet if it is a SAR segment. Such segments can be created	*/
	/* in multiprotocol bridge/switch nodes if the forwarded packet	*/
	/* is larger than the maximum frame size of the output port's	*/
	/* layer-2 technology.											*/
	if (bridge_mac == OPC_FALSE && op_sar_pk_is_segment (pkptr) == OPC_TRUE)
		{
		/* This is a segment. Insert into the reassembly buffer.	*/
		op_sar_rsmbuf_seg_insert (mac_client_reasmbl_buf, pkptr);
		
		/* Check whether this segment completes any packet.			*/
		if (op_sar_rsmbuf_pk_count (mac_client_reasmbl_buf) >= 1)
			{
			/* Forward the completed packet.						*/
			op_pk_send (op_sar_rsmbuf_pk_remove (mac_client_reasmbl_buf), hl_strm);
			}
		}
	else
		/* Packet is not a segment. Simply forward it.				*/
		op_pk_send (pkptr, hl_strm);
	
	FOUT;
	}

double
wlan_min_freq_for_chan (int chan_num, WlanT_Phy_Type phy_type)
	{
	double frequency;

	/** This function computes and returns the minimum frequency of the		**/
	/** channel whose channel number is provided based on whether the MAC	**/
	/** is operating over an 802.11a or 802.11/11b/11g physical layer.		**/
	FIN (wlan_min_freq_for_chan (chan_num, phy_type));
	
	/* Determine the physical layer technology.								*/
	if (phy_type == WlanC_11a_PHY)
		{
		/* In case of 802.11a, retrieve the channel' minimum frequency from	*/
		/* the read-only global array (channel numbering starts at 1).		*/
		frequency = WLANC_11a_CHNL_MIN_FREQ_ARRAY [chan_num - 1];
		}
	else
		{
		/* In case of 802.11/11b/11g, frequencies are centered at 5 MHz		*/
		/* intervals starting at 2.412 GHz. Therefore, the minimum			*/
		/* frequency for channel 1 is 2.401 GHz = 2.412 - 0.022/2, where	*/
		/* 0.022 GHz = 22 MHz is the bandwidth for 802.11/11b/11g PHY		*/
		/* (constants used below are defined based on these values).		*/
		frequency = WLANC_11b_FIRST_CHNL_MIN_FREQ + (chan_num - 1) * WLANC_11b_CHNL_SPACING;
		}
	
	FRET (frequency);
	}


Boolean					
wlan_11a_channel_is_regular (double frequency, int* channel_num_ptr)
	{
	int		chan_index;
	
	/** This function searches the given frequency value in the array of	**/
	/** minimum frequencies of 802.11a operation channels to check whether	**/
	/** the given channel matches with one of standard 802.11a channels.	**/
	/** If found OPC_TRUE and the number (array index + 1) of matching		**/
	/** channel are returned, otherwise OPC_FALSE is returned.				**/
	FIN (wlan_11a_channel_is_regular (frequency, channel_num_ptr));
	
	/* Search the read-only array that holds the minimum frequencies of the	*/
	/* standard 802.11a channels. Although the search is sequential it is	*/
	/* executed only once per 802.11a MAC and the size of the array is		*/
	/* small (12 according to the standard).								*/
	for (chan_index = 0; chan_index < WLANC_11a_OPER_CHNL_COUNT; chan_index++)
		{
		if (WLANC_11a_CHNL_MIN_FREQ_ARRAY [chan_index] == frequency)
			{
			/* The given frequency matched with a standard channel. Return	*/
			/* TRUE and the number of matching channel (numbering starts at	*/
			/* 1).															*/
			*channel_num_ptr = chan_index + 1;
			FRET (OPC_TRUE);
			}
		}
	
	/* The given frequency didn't match with any standard channel.			*/
	*channel_num_ptr = 0;
	FRET (OPC_FALSE);
	}

void
wlan_set_transceiver_channel (int chan_num, WlanT_Phy_Type phy_type, Objid txch_objid, Objid rxch_objid)
	{
	double frequency;

	/** Switch the transmitter and receiver to a new frequency channel.		**/
	/** Note that unless the AP is deemed reliable, no transmissions made.	**/
	/** The STA passively listens to the new channel for beacons. 			**/
	FIN (wlan_set_transceiver_channel (int chan_num, phy_type, txch_objid, rxch_objid));
	
	/* Based on the given channel number, determine the lower bound of our	*/
	/* frequency band.														*/
	frequency = wlan_min_freq_for_chan (chan_num, phy_type);

	/* Configure our transmitter and receiver channels accordingly.			*/
	op_ima_obj_attr_set (txch_objid, "min frequency", frequency);
	op_ima_obj_attr_set (rxch_objid, "min frequency", frequency);

	FOUT;
	}


void
wlan_support_congestion_area_info_update (Packet* tracer_pkptr, WlanT_Rx_State_Info* rx_state_ptr)
	{
	Boolean		is_congestion_area;
	int			num_flows = 0;
	double		utilization = 0.0;
	char		node_link_name_str [2 * OMSC_HNAME_MAX_LEN];
	
	/** This function is called when a WLAN MAC receives a tracer packet	**/
	/** from the physical layer successfully to update the congestion area	**/
	/** information, if the congestion area modeling is enabled for the		**/
	/** simulation.															**/
	FIN (wlan_support_congestion_area_info_update (tracer_pkptr, rx_state_ptr));
	
	/* Update the congestion are information and check whether the area is	*/
	/* congested.															*/
	is_congestion_area = oms_bgutil_state_info_update (OPC_NIL, rx_state_ptr->data_rate, 
		rx_state_ptr->port_name_ptr, &rx_state_ptr->congestion_area, &num_flows,
		&utilization, &rx_state_ptr->routed_bgutil_state_ptr);

	/* If the area is congested, record this information.					*/
	if (is_congestion_area)
		{
		/* Construct a <node, link> pair string								*/
		sprintf (node_link_name_str, "%s(CONGESTION <util=%.2f num_flows=%d>),None", 
							         rx_state_ptr->node_name_ptr, 100.0 * utilization, num_flows);
		
		/* Update information about traversed node/links if this is a		*/
		/* bgutil tracer packet.											*/
		oms_rr_info_update (tracer_pkptr, node_link_name_str);
		}
	
	FOUT;
	}

void
wlan_ap_position_publish (WlanT_AP_Position_Info* ap_pos_info_ptr)
	{
	/** This function inserts the location of the surrounding node into the	**/
	/** global list of AP positions. This function is called only by the	**/
	/** MAC that are APs.													**/
	FIN (wlan_ap_position_publish (ap_pos_info_ptr));
			
	/* Insert our location information into the linked list. 				*/
	ap_pos_info_ptr->next_ptr = global_ap_pos_info_head;
	global_ap_pos_info_head = ap_pos_info_ptr;
	
	FOUT;
	}

void
wlan_ap_eval_virtual (Objid sta_node_objid, WlanT_Roam_State_Info* sta_roam_info_ptr, WlanT_AP_Position_Info* ap_pos_info_ptr,
					  int channel_num, WlanT_Phy_Type phy_type, double rx_pow_threshold)
	{
	double distance, ap_rx_pow;
	double	lat, lon, alt, x_pos, y_pos, z_pos;

	/** This function puts the given STA in scan mode if its distance to	**/
	/** the connected AP is greater than a certain threshold.				**/
	FIN (wlan_ap_eval_virtual (sta_node_objid, sta_roam_info_ptr, ap_pos_info_ptr, channel_num, phy_type, rx_pow_threshold));

	/* Get current position for comparison with previously cached position. */
	op_ima_obj_pos_get (sta_node_objid, &lat, &lon, &alt, &x_pos, &y_pos, &z_pos);

	/* Need to conduct the distance-based check only if the STA has moved.	*/
	if ((sta_roam_info_ptr->lat != lat) || (sta_roam_info_ptr->lon != lon) || (sta_roam_info_ptr->alt != alt))
		{
		/* Position has been changed. Cache new position. 					*/
		sta_roam_info_ptr->lat = lat;
		sta_roam_info_ptr->lon = lon;
		sta_roam_info_ptr->alt = alt;

		/* Check if new distance is greater than acceptable threshold for	*/
		/* connectivity.													*/
		distance = prg_geo_lat_long_distance_get (lat, lon, alt, ap_pos_info_ptr->lat, ap_pos_info_ptr->lon, ap_pos_info_ptr->alt);
		ap_rx_pow = wlan_ap_signal_strength_calc (distance, ap_pos_info_ptr, channel_num, phy_type);
		if (ap_rx_pow < WLANC_ROAM_SCAN_START_VIRTUAL_THRESH (rx_pow_threshold))
			{
			sta_roam_info_ptr->scan_mode = OPC_TRUE;
			}
		}

	FOUT;
	}

double 
wlan_ap_signal_strength_calc (double prop_distance, WlanT_AP_Position_Info *ap_info_ptr, int channel_num, WlanT_Phy_Type phy_type)
	{
	double lambda, path_loss, rx_power, frequency_mhz;

	/** This functions computes the received power based on the transmit	**/
	/** power of the given AP and given distance.							**/
	FIN (wlan_ap_signal_strength_calc (prop_distance, ap_info_ptr, channel_num, phy_type));

	/* Compute path loss using simple 1/r^2 formula. 						*/
	frequency_mhz = wlan_min_freq_for_chan (channel_num, phy_type);
	lambda = C / (frequency_mhz * 1.0E+6);
	if (prop_distance > 0.0)
		{
		path_loss = (lambda * lambda) / (SIXTEEN_PI_SQ * prop_distance * prop_distance);
		}
	else
		path_loss = 1.0;

	/* Compute received power. 												*/
	rx_power = ap_info_ptr->tx_power * path_loss;

	FRET (rx_power);
	}

void
wlan_ap_reliability_eval (Packet *beacon_pkptr, int accepted, WlanT_Roam_State_Info *roam_state_ptr)
	{
	WlanT_Data_Header_Fields*	pk_dhstruct_ptr;
	Objid						tx_ch_objid;

	/** Evaluate the reliability of the AP from which a Beacon has been		**/
	/** received. The evaluation criteria depends on whether the STA is		**/
	/** currently connected	to the AP or not. This function is expected to	**/
	/** be called only when beacon simulation efficiency is disabled.		**/
	FIN (wlan_ap_reliability_eval (Packet *beacon_pkptr, int accepted, WlanT_Roam_State_Info *roam_state_ptr));

	/* If the STA is connected to an AP (it is not in scan mode), then the	*/
	/* criteria	for evaluating the whether the connection still exists is	*/
	/* the weighted probability	of beacon reception.						*/
	if (roam_state_ptr->scan_mode == OPC_FALSE)
		{
		/* See if this is a Beacon coming from the current AP. In the		*/
		/* beacon frames, the "address3" field of the frame header contains	*/
		/* the BSS ID of the sending Access Point.							*/
		op_pk_fd_access_read_only_ptr (beacon_pkptr, WLANC_DATA_HEADER_FD, (const void **) &pk_dhstruct_ptr);
		if (roam_state_ptr->current_bss_id != pk_dhstruct_ptr->address3)
			{
			FOUT;		
			}
		
		/* Update the reliability figure based on the status of the Beacon.	*/
		if (accepted)
			{
			roam_state_ptr->ap_reliability = WLANC_AP_RELIABLE;
			}
		else
			{
			roam_state_ptr->ap_reliability = WLANC_AP_RELIABILITY_COEFF * roam_state_ptr->ap_reliability;
			}

		/* If the reliability drops below a threshold, the STA will start	*/
		/* scanning	for a new AP. 											*/
		if (roam_state_ptr->ap_reliability < WLANC_AP_SCAN_START_THRESHOLD)
			{
			roam_state_ptr->scan_mode = OPC_TRUE;
			}
		}
	else
		{
		/* If the STA is in scan mode, then it is not connected to any AP.	*/
		/* In this case, the criteria for an AP to be acceptable is that	*/
		/* all beacons in the scan period are received without error. 		*/
		if (roam_state_ptr->ap_reliability == WLANC_AP_RELIABILITY_UNKNOWN)
			{
			if (accepted)
				{
				/* This is first accepted Beacon in this scan period.		*/
				/* Record the ch_id for next beacon. 						*/
				roam_state_ptr->ap_reliability = WLANC_AP_UNRELIABLE;
				roam_state_ptr->last_accepted_ap_ch_objid = op_td_get_int (beacon_pkptr, OPC_TDA_RA_TX_CH_OBJID);
				}
			}
		else
			{
			/* Second time around. 											*/
			if (accepted)
				{
				tx_ch_objid = op_td_get_int (beacon_pkptr, OPC_TDA_RA_TX_CH_OBJID);
				if (tx_ch_objid == roam_state_ptr->last_accepted_ap_ch_objid)
					{
					/* Second packet is also good. 							*/
					roam_state_ptr->ap_reliability = WLANC_AP_RELIABLE;
					}
				}
			}
		}

	FOUT;
	}

PrgT_Mapping_Handle
wlan_bss_mapping_get (void)
	{
	static PrgT_Mapping_Handle	SV_wlan_bss_mapping_hndl;
	static Boolean 				SV_init_done = OPC_FALSE;

	/** Create and store the mapping handle for bss related information.	**/
	/** Used to store the station addresses belonging to each BSS, etc.		**/
	FIN (wlan_bss_mapping_get ())

	/* The first time this function is called, create top-level mapping.	*/
	if (!SV_init_done)
		{
		SV_wlan_bss_mapping_hndl = prg_mapping_create (wlan_bss_info_get_key, wlan_mapping_int_key_compare, wlan_bss_info_free);
		SV_init_done = OPC_TRUE;
		}

	FRET (SV_wlan_bss_mapping_hndl);
	}

WlanT_Bss_Mapping_Info*
wlan_bss_info_get (int bssid)
	{
	PrgT_Mapping_Handle		wlan_bss_mapping_hndl;
	WlanT_Bss_Mapping_Info*	bss_info_ptr;

	/** This function returns the information record of the BSS whose ID is	**/
	/** provided.															**/
	FIN (wlan_bss_info_get (bssid));

	/* Get the BSS mapping handle (owned by called function as a static		*/
	/* variable).															*/
	wlan_bss_mapping_hndl = wlan_bss_mapping_get ();

	/* Key into the station mapping for this BSS.							*/
	bss_info_ptr = (WlanT_Bss_Mapping_Info *) prg_mapping_value_get (wlan_bss_mapping_hndl, &bssid);
	if (bss_info_ptr != PRGC_NIL)
		{
		/* Return the found information record.								*/
		FRET (bss_info_ptr);
		}
	else
		{
		/* Else terminate with an error message.							*/
		wlan_error_print ("Cannot find a BSS record for the given BSS (internal error).", OPC_NIL, OPC_NIL);
		FRET (OPC_NIL);
		}
	}

OpT_Int64 
wlan_get_ap_sta_addr (int bssid)
	{
	PrgT_Mapping_Handle		wlan_bss_mapping_hndl;
	WlanT_Bss_Mapping_Info*	bss_info_ptr;

	/** This function returns the MAC address of the AP of the given BSS.	**/
	FIN (wlan_get_ap_sta_addr (bssid));

	/* Get the BSS mapping handle (owned by called function as a static		*/
	/* variable).															*/
	wlan_bss_mapping_hndl = wlan_bss_mapping_get ();

	/* Check if this is the first station being mapping into this BSS.		*/
	bss_info_ptr = (WlanT_Bss_Mapping_Info *) prg_mapping_value_get (wlan_bss_mapping_hndl, &bssid);
	if (bss_info_ptr != PRGC_NIL)
		{
		FRET (bss_info_ptr->ap_sta_addr);
		}
	else
		{
		/* Else terminate.													*/
		wlan_error_print ("Cannot find a BSS record for the given BSS (internal error).", OPC_NIL, OPC_NIL);
		FRET (-1);
		}
	}


/****** Error handling procedure ******/

void
wlan_error_print (const char* msg1, const char* msg2, const char* msg3)
	{
	
	/** Terminates simulation with an error message.						**/
	FIN (wlan_error_print (msg1, msg2, msg3));

	op_sim_end ("Error reported by Wireless LAN MAC process:", msg1, msg2, msg3);

	FOUT;
	}


/** Callback Functions.			**/	

void*
wlan_bss_info_get_key (void *value_ptr)
	{
	WlanT_Bss_Mapping_Info *bss_info_ptr;

	/** This function is used as a callback function by prg_mapping			**/
	/** functions. It returns the BSS ID as the key.						**/
	FIN (wlan_bss_info_get_key (void *value_ptr));
	
	bss_info_ptr = (WlanT_Bss_Mapping_Info *) value_ptr;
	
	FRET ((void *) &(bss_info_ptr->bss_idx));
	}

int
wlan_mapping_int_key_compare (void *key_a_ptr, void *key_b_ptr)
	{
	int *int_key_a_ptr, *int_key_b_ptr;

	/** This function is used as a callback function by prg_mapping			**/
	/** functions. It performs simple comparison of integer keys.			**/
	FIN (wlan_mapping_int_key_compare (void *key_a_ptr, void *key_b_ptr));
	
	int_key_a_ptr = (int *) key_a_ptr;
	int_key_b_ptr = (int *) key_b_ptr;

	FRET (*int_key_a_ptr < *int_key_b_ptr ? 1 : 0);
	}

void
wlan_bss_info_free (void *value_ptr)
	{
	/** This function is used as a callback function by prg_mapping			**/
	/** functions. It is a dummy memory free function associated with BSS	**/
	/** to stations mapping, which is not expected to be called.			**/
	FIN (wlan_bss_info_free (void *value_ptr));

	op_prg_mem_free (value_ptr);

	FOUT;
	}
