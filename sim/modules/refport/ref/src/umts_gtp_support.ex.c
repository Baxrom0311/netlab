/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/umts/umts_gtp_support.ex.c (11178 bytes, 302 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** umts_gtp_support.ex.c									**/
/** Support functions used to interface with the GTP layer 	**/
/** across the UMTS core network RNC, SGSN and GGSN.		**/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */
/*          by OPNET Technology, Inc.                */  
/*            (A Delaware Corporation)         	     */  
/*        7255 Woodmont Av., Suite 250        	     */  
/*     Bethesda, MD 20814, U.S.A.    				 */
/*              All Rights Reserved.                 */  
/*****************************************************/
#include "umts_gtp_support.h"
#include "umts_defs.h"
#include "oms_pr.h"
#include "oms_tan.h"
#include <string.h>

/* Home Locator Register database					*/
PrgT_String_Hash_Table	*hlr_dbase_hash_table = OPC_NIL;

void
umts_gtp_support_ggsn_init (IpT_Rte_Module_Data* module_data)
	{
	Objid		gtp_objid;
	/** If this is a UMTS GGSN (Gateway GPRS Support Node), this 		**/
	/** function sets the GTP status in the curren IP module to TRUE.	**/
	/** GTP child process for this IP module. The GTP process will be	**/
	/** GTP status indicates if this an entry point to a UMTS network	**/
	/** so the IP module can communicate directly with the GTP module	**/
	/** in order to perform a double IP encapsulation (IP-GTP-IP).		**/
	FIN (umts_gtp_support_ggsn_init (IpT_Rte_Module_Data* module_data));

	/* This is a GSN node, check the type.								*/
	if ((gtp_objid = umts_gtp_support_ggsn_discover (module_data->node_id)) == OPC_OBJID_INVALID)
		{
		module_data->gtp_info_ptr = OPC_NIL;
		}
	else
		{
		module_data->gtp_info_ptr = (IpT_Gtp_Info *) op_prg_mem_alloc (sizeof (IpT_Gtp_Info));
		module_data->gtp_info_ptr->gtp_objid = gtp_objid;
		}
	
	FOUT;
	}

Boolean
umts_gtp_support_ggsn_discover (Objid node_objid)
	{
	List			discovered_proc_record_list;
	OmsT_Pr_Handle	proc_record_hdl;
	int	    		proc_count;
	Objid			gtp_mod_objid;
	
	/** This function checks if this IP module is running in a GGSN		**/
	/** node by checking the existence of a GTP module registered as 	**/
	/** GGSN   attributes (GGSN case).									**/
	FIN (umts_gtp_support_ggsn_discover (Objid node_objid));
	
	/* Use process registry to find out if SGSN module is part of this 	*/
	/* node. This is done in order to enable/disable the GTP-SGSN-UMTS	*/
	/* features in this node. 											*/
	op_prg_list_init (&discovered_proc_record_list);
	oms_pr_process_discover (OPC_OBJID_INVALID, &discovered_proc_record_list,
		"node objid",			OMSC_PR_OBJID,			node_objid,
		"umts_protocol",		OMSC_PR_STRING,			"gtp", 
		"gtp_node_type",		OMSC_PR_NUMBER,			(double) UmtsC_Gtp_Ggsn,
		OPC_NIL);

	/* Size of the list is equal to the number of SGSN modules in this	*/
	/* node.															*/
	proc_count = op_prg_list_size (&discovered_proc_record_list);
	
	if (proc_count == 1)
		{	
		/* Retrieve the process record.									*/
		proc_record_hdl = (OmsT_Pr_Handle) op_prg_list_remove (&discovered_proc_record_list, OPC_LISTPOS_HEAD);
		
		/* Obtain the advertised GTP module objid.						*/
		oms_pr_attr_get (proc_record_hdl, "module id",	OMSC_PR_OBJID, &gtp_mod_objid);
		}
	else
		{
		/* Deallocate memory used for process discovery.				*/
		while (op_prg_list_size (&discovered_proc_record_list))
			op_prg_list_remove (&discovered_proc_record_list, OPC_LISTPOS_HEAD);
		
		FRET (OPC_OBJID_INVALID);
		}
	
	FRET (gtp_mod_objid);
	}

void
umts_gtp_support_module_info_get (Objid *gtp_objid, int *input_strm, int *output_strm)
	{
	List			*proc_record_handle_list;
	OmsT_Pr_Handle	process_record_hdle;
	int 			list_size;
	Objid			current_mod_objid;
	
	/** This function obtain the following information that corresponds **/
	/** to the GTP layer neighbor module:								**/
	/**  - module objid													**/
	/**  - input stream index											**/
	/**  - output stream index											**/
	/** The values are returned in the addresses passed as parameters.	**/
	FIN (umts_gtp_support_module_info_get (Objid *gtp_objid, int *input_strm, int *output_strm));

	current_mod_objid = op_id_self ();
	
	/* Find the stream index connect this module to lower layer	module 	*/
	/* (which is udp). Obtain the process registry for the udp process 	*/
	/* model in this node.												*/
	proc_record_handle_list = (List *) op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list,
		"node objid",		OMSC_PR_OBJID,		op_topo_parent (current_mod_objid),
		"umts_protocol",	OMSC_PR_STRING,		"gtp",
			OPC_NIL);

	/* Assume there is only one GTP module in this node.				*/
	list_size = op_prg_list_size (proc_record_handle_list);
	
	if (list_size > 1 || list_size < 1)
		{
		op_sim_end ("Wrong internal node configuration:", "An invalid number of GTP modules has been found.", 
			"If this node supports GTP then exactly one GTP module must be used.", OPC_NIL);
		}
	
	/* Get the process record handle for the higher layer process model.*/
	process_record_hdle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list, OPC_LISTPOS_HEAD);

	/* Obtain the module object id of the udp. 							*/
    oms_pr_attr_get (process_record_hdle, "module objid", OMSC_PR_OBJID, gtp_objid);

	/* Determine the input and output stream indexes.					*/
	oms_tan_neighbor_streams_find (op_id_self(), *gtp_objid, input_strm , output_strm);
	
	/* Empty the list contents.											*/
	while (op_prg_list_size (proc_record_handle_list) > 0)
		op_prg_list_remove (proc_record_handle_list, OPC_LISTPOS_HEAD);
	
	/* Free the memory occupied by the list.							*/
	op_prg_mem_free (proc_record_handle_list);

	FOUT;
	}

void
umts_gtp_support_iface_ici_uninstall (void)
	{
	/** Uninstalls any existing ici.		**/
	FIN (umts_gtp_iface_ici_uninstall (void));
	
	op_ici_install (OPC_NIL);
	
	FOUT;
	}

void
umts_gtp_support_iface_ici_create_install (int rem_addr, int dest_addr, int tos_type, int msg)
	{
	Ici*						gtp_iface_iciptr;
	UmtsT_Gtp_Iface_Info*		ici_info_field;
	
	/** This function creates the ici used as interface	between		**/
	/** the GTP module and higher layer protocols.					**/
	FIN (umts_gtp_support_iface_ici_create_install (char *teid, int rem_addr, int dest_addr, int tos_type, int msg));

	/* Create the interface to communicate with GTP layer.			*/
	gtp_iface_iciptr = op_ici_create ("umts_gtp_iface");
	 
	/* The ici contains a structure field, allocate memory for it	*/
	/* and assign values to all the fields.				*/
	ici_info_field = (UmtsT_Gtp_Iface_Info *) umts_gtp_support_iface_ici_infromation_field_create (rem_addr, dest_addr, tos_type, msg);
	
	/* Set the Ici attribute.										*/
	op_ici_attr_set (gtp_iface_iciptr, "information", ici_info_field);

	/* Install the Ici so it is assiociated witht the stream 		*/
	/* interrupt caused bby the delivery of the packet.				*/		
	op_ici_install (gtp_iface_iciptr);
	
	FOUT;
	}

UmtsT_Gtp_Iface_Info*
umts_gtp_support_iface_ici_infromation_field_create (int rem_addr, int dest_addr, int tos_type, int msg)
	{
	UmtsT_Gtp_Iface_Info*	info_field_ptr;

	/** Allocates memory for a structure of type "UmtsT_Gtp_Iface_Info",	**/
	/** initializes the structure fields accordingly with the parameters 	**/
	/** passed and return a pointer to the new memory allocation. This 		**/
	/** structure is passed as the information field in the Ici used for	**/
	/** interface with the GTP layer module.								**/
	/** The user is reposible of deallocating the memory once it is not 	**/
	/** used anymore.														**/
	 FIN (umts_gtp_support_iface_ici_infromation_field_create (char *teid, int rem_addr, int dest_addr, int tos_type, int msg));
	 
	/* Allocate memory for the structure.									*/
	info_field_ptr = (UmtsT_Gtp_Iface_Info *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Iface_Info));
	
	info_field_ptr->dest_addr 	= dest_addr;
	info_field_ptr->rem_addr 	= rem_addr;	 
	info_field_ptr->tos_type 	= tos_type;	
	info_field_ptr->msg		 	= msg;		
	
	/* Return the allocated structure.										*/
	FRET (info_field_ptr);
	}

void
umts_gtp_support_command_send (int gtp_msg, IpT_Address ue_addr, int qos_type, int end_point_address, int status, UmtsT_Comm_Direction comm_dir, int cause, Objid dest_layer_objid)
	{
	Ici*					cmd_iciptr;
	
	/** This function allow the SGSN process to send	**/
	/** GTP signaling messages to the GTP process at 	**/
	/** IP module.										**/
	FIN(umts_gtp_support_command_send (int gtp_msg, unsigned int ue_ptmsi, int qos_type, int end_point_address, int status, UmtsT_Comm_Direction comm_dir, Objid gtp_layer_objid));
	

	/* Create an ici to carry the information of this 	*/
	/* command.											*/
	cmd_iciptr = op_ici_create ("umts_gtp_command");
	
	op_ici_attr_set (cmd_iciptr, "msg",					gtp_msg);		
	op_ici_attr_set (cmd_iciptr, "address",  			(int) ue_addr);
	op_ici_attr_set (cmd_iciptr, "qos_type", 			qos_type);
	op_ici_attr_set (cmd_iciptr, "cause",				cause);		
	op_ici_attr_set (cmd_iciptr, "end_point_address", 	end_point_address);	
	op_ici_attr_set (cmd_iciptr, "status", 				status);	
	op_ici_attr_set (cmd_iciptr, "comm_dir", 			(int) comm_dir);	
	
	op_ici_install (cmd_iciptr);
	
	/* Send this IP packet to higher layer.				*/
	op_intrpt_schedule_remote (op_sim_time (), UMTSC_GTP_HIGHER_LAYER_MSG, dest_layer_objid);
	
	op_ici_install (OPC_NIL);

	FOUT;
	}

Boolean
umts_gtp_support_hlr_entry_find (IpT_Address ip_address)
	{
	char ip_address_str [UMTSC_TEID_STR_SIZE];
	UmtsT_Hlr_Record*	hlr_record;
	
	/** This function search for an IP address match in the 	**/
	/** HLR.													**/
	FIN (umts_gtp_support_hlr_entry_find (IpT_Address ip_address));

	/* Use the destination address to create the hash key to 	*/
	/* look for this entry in the HLR.							*/
	sprintf (ip_address_str, "%u", ip_address);

	/* Access the element that corresponds to the hash key.		*/
	hlr_record = (UmtsT_Hlr_Record *) prg_string_hash_table_item_get (hlr_dbase_hash_table, ip_address_str);
	
	/* Return the appropriate value.							*/
	if (hlr_record != OPC_NIL)
		{
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}

void
umts_gtp_support_gtp_pdu_send (Packet *pkptr, Objid gtp_objid)
	{
	/** This function is called by the IP module in 	**/
	/** order to delivery an IP packet to the GTP 		**/
	/** module.											**/	
	/** This is only valid in a GGSN node in order to 	**/
	/** perform double IP encapsulation. When a packet	**/
	/** arrives to GGSN node comming from outside the 	**/
	/** UMTS network (e.g. Internet), if the IP module 	**/
	/** of GGSN detects that the destination address 	**/
	/** belongs to any UE served in the UMTS network, 	**/
	/** then the IP module directly delivers the IP 	**/
	/** packet to the GTP layer so it can be tunneled	**/
	/** appropriately:									**/
	/**													**/
	/**   ____________________________________________	**/
	/**  | IP | UDP | GTP | IP | TCP or UDP | PAYLOAD |	**/
	/**   --------------------------------------------	**/
	/**  | Added to cross |  Original IP packet       |	**/
	/**  | the UMTS core  | 						  |	**/	
	FIN (umts_gtp_support_gtp_pdu_send (Packet *pkptr, Objid gtp_objid));

	/* Deliver the packet to the GTP module.			*/	
	op_pk_deliver (pkptr, gtp_objid, UMTSC_GTP_FROM_IP_STRM);

	FOUT;
	}
