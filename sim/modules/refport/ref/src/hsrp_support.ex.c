/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/rrp/hsrp_support.ex.c (5977 bytes, 184 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** hsrp_support.ex.c					**/
/** APIs to support HSRP Package		**/

/** Include directives.					**/
#include	<opnet.h>
#include	<stdlib.h>
#include	<ip_addr_v4.h>
#include 	<string.h>
#include	<hsrp.h>

#define		HSRPC_LOG_LIMIT				25

/* Global HSRP variable visible to all processes that include hsrp.h	*/
IpT_Address			HsrpI_Mcast_Address;

/* Static variables that visible to all functions of this file only.	*/
static Log_Handle	hsrp_config_warn_log_hndl;

void hsrp_log_handles_init (void)
	{
	static Boolean	first_time	= OPC_TRUE;
	
	/** Initialize log handles used to generate errors/warnings etc.	**/
	FIN (hsrp_log_handles_init ());
	
	if (first_time)
		{
		hsrp_config_warn_log_hndl = op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"HSRP",
										"Configuration_Warning",
										HSRPC_LOG_LIMIT);
		first_time = OPC_FALSE;
		}
	FOUT;
	}

HsrpT_Virtual_Addr_Info*
hsrp_virtual_address_info_copy (HsrpT_Virtual_Addr_Info* from_virtual_addr_info_ptr)
	{
	HsrpT_Virtual_Addr_Info*	to_virtual_addr_info_ptr;
	int							num_sec_addrs, ith_sec_addr;
	InetT_Address*				copy_sec_addr_ptr;
	
	/* This function copies HSRP Virtual Address Info			*/
	FIN (hsrp_virtual_address_info_copy (<args>));

	/* Perform a sanity check									*/
	if (from_virtual_addr_info_ptr == OPC_NIL)
		FRET (OPC_NIL);

	to_virtual_addr_info_ptr = (HsrpT_Virtual_Addr_Info*) op_prg_mem_alloc (sizeof (HsrpT_Virtual_Addr_Info));
		
	/* First copy whole memory to the destination and then		*/
    /* 	copy any individual contents							*/
	op_prg_mem_copy (from_virtual_addr_info_ptr, to_virtual_addr_info_ptr, sizeof (HsrpT_Virtual_Addr_Info));
	to_virtual_addr_info_ptr->virtual_ip_address	= inet_address_copy (from_virtual_addr_info_ptr->virtual_ip_address);

	to_virtual_addr_info_ptr->secondary_addr_lptr = op_prg_list_create ();
	
	/* Copy individual elements of the secondary address list.	*/
	num_sec_addrs = op_prg_list_size (from_virtual_addr_info_ptr->secondary_addr_lptr);

	for (ith_sec_addr = 0; ith_sec_addr < num_sec_addrs; ith_sec_addr++)
		{
		copy_sec_addr_ptr = inet_address_copy_dynamic ((InetT_Address *) 
			op_prg_list_access (from_virtual_addr_info_ptr->secondary_addr_lptr, ith_sec_addr));
		op_prg_list_insert (to_virtual_addr_info_ptr->secondary_addr_lptr, copy_sec_addr_ptr, OPC_LISTPOS_TAIL);
		}

	FRET (to_virtual_addr_info_ptr);
	}

void
hsrp_virtual_address_info_dealloc (HsrpT_Virtual_Addr_Info* addr_info_ptr)
	{
	InetT_Address* addr_ptr;
	
	/** Deep destroy all fields.	**/
	FIN (hsrp_virtual_address_info_dealloc ());

	inet_address_destroy (addr_info_ptr->virtual_ip_address);

	while (op_prg_list_size (addr_info_ptr->secondary_addr_lptr) > 0)
		{
		addr_ptr = (InetT_Address *) op_prg_list_remove (addr_info_ptr->secondary_addr_lptr, OPC_LISTPOS_HEAD);
		inet_address_destroy_dynamic (addr_ptr);
		}
	op_prg_mem_free (addr_info_ptr->secondary_addr_lptr);
	op_prg_mem_free (addr_info_ptr);
	
	FOUT;
	}

HsrpT_Message_Fields*
hsrp_support_message_fields_copy (HsrpT_Message_Fields* orig_msg_fields_ptr)
	{
	HsrpT_Message_Fields* 		copy_msg_fields_ptr = OPC_NIL;
	
	/* This function makes a copy of the HSRP packet's message	*/
	/* field and return it										*/
	FIN (hsrp_support_message_fields_copy (<args>));
	
	/* Make sure we have valid original message field			*/
	if (orig_msg_fields_ptr == OPC_NIL)
		FRET (OPC_NIL);
		
	/* Allocate memory for the message fields					*/
	copy_msg_fields_ptr = (HsrpT_Message_Fields*) op_prg_mem_alloc (sizeof (HsrpT_Message_Fields));
	
	/* Make sure we have valid copy message field				*/
	if (copy_msg_fields_ptr != OPC_NIL)
		{
		/* First copy the entire memory							*/
		op_prg_mem_copy (orig_msg_fields_ptr, copy_msg_fields_ptr, sizeof(HsrpT_Message_Fields));
		
		/* Now copy the individual member structures			*/
		
		/* Copy the virtual address info						*/
		copy_msg_fields_ptr->virtual_address_info_ptr = hsrp_virtual_address_info_copy (orig_msg_fields_ptr->virtual_address_info_ptr);
		}
	
	FRET (copy_msg_fields_ptr);
	}

void
hsrp_support_message_fields_dealloc (HsrpT_Message_Fields* msg_fields_ptr)
	{
	/* This function deallocate any memory allocated to 		*/
	/* the HSRP packet's message field							*/
	FIN (hsrp_support_message_fields_dealloc (<args>));
	
	/* Make sure we have valid original message field			*/
	if (msg_fields_ptr == OPC_NIL)
		FOUT;
		
	/* First deallocate and member structures					*/
	hsrp_virtual_address_info_dealloc (msg_fields_ptr->virtual_address_info_ptr);
	
	/* At the end free the msg fields itself					*/
	op_prg_mem_free (msg_fields_ptr);
	
	FOUT;
	}

void
hsrp_switch_sim_eff_log_write (void)
	{
	/** If HSRP sim efficiency is enabled, but the switch sim	**/
	/** efficiency is disabled, we need to generate a log to	**/
	/** warn the user.											**/
	FIN (hsrp_switch_sim_eff_log_write ());
	
	op_prg_log_entry_write (hsrp_config_warn_log_hndl,
		"WARNING: \n"
		" Conflict between HSRP sim efficiency and Switch sim \n"
		" efficiency modes. \n"
		"\n"
		"REASON: \n"
		" The global attribute \"HSRP Sim Efficiency\" has been set \n"
		" to \"Enabled\", but the global attribute \"Switch Sim \n"
		" Efficiency\" has been set to \"Disabled\". This may cause \n"
		" incorrect operation has HSRP Hello messages will not be \n"
		" sent out after the HSRP Stop Time, but the switch table \n"
		" entries will be aged out based on the timer values. \n"
		"\n"
		"SUGGESTION(S):\n"
		" (1) Please ensure that the global attribute \"Switch Sim \n"
		"     Efficiency\" is set to \"Enabled\" when the attribute \"HSRP \n"
		"     Sim Efficiency\" is set to \"Enabled\". \n"
		);
	
	FOUT;
	}
	
