/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_basetraf_supp.ex.c (4322 bytes, 130 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_basetraf_supp.ex.c */
/* C file for ATM Model Suite support functions for ATM bgutil attribute parsing */ 


/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250        */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/***** Includes *****/
#include <opnet.h>
#include <stdlib.h>
#include <ams_basetraf_defs.h>

/***** Procedures *****/
ATMC_EXPORT Boolean
atm_basetraf_protocol_parse (void** protocol_info_ptr, Objid dest_objid, 
	Objid bgutil_specs_objid, Objid demand_objid, Boolean is_traffic_from_vc)
    {
    AtmT_Conversation_Info* atm_conv_info_ptr;
    char qos_class_str[32];
	void* dest_net_addr; 
	int * dest_ptr; 
	Boolean dest_set = OPC_FALSE;  

    /* Parse and populate the ATM-specific parameters of the conversation */
    /* data from the traffic agenda. Called in oms_basetraf_agenda_build()*/
	
	/* Returns TRUE if the ATM destination is set successfully */ 
    FIN(atm_basetraf_protocol_parse(protocol_info_ptr, bgutil_specs_objid));

    atm_conv_info_ptr = (AtmT_Conversation_Info*) op_prg_mem_alloc(
        sizeof(AtmT_Conversation_Info));

	if (is_traffic_from_vc)
		{
		Objid	cmp_objid, traf_contract_objid;

		op_ima_obj_attr_get_int32 (demand_objid, "AAL Type",
			&atm_conv_info_ptr->aal_type);

		op_ima_obj_attr_get (demand_objid, "Traffic Contract", &cmp_objid);
		traf_contract_objid = op_topo_child (cmp_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get_str (traf_contract_objid, "Category", 32, qos_class_str);
		ams_qos_class_char_to_index_convert(qos_class_str, &atm_conv_info_ptr->qos_class);
		}	
	else if (bgutil_specs_objid != OPC_OBJID_INVALID)
		{
		op_ima_obj_attr_get(bgutil_specs_objid, "AAL Type",
			&atm_conv_info_ptr->aal_type);
		op_ima_obj_attr_get(bgutil_specs_objid, "Service Category",
			qos_class_str);
		ams_qos_class_char_to_index_convert(qos_class_str, &atm_conv_info_ptr->qos_class);
		}	
	
	dest_set = (oms_basetraf_node_addr_from_objid(dest_objid, OmsC_Protocol_ATM, 
		&dest_net_addr) == OPC_COMPCODE_SUCCESS);
	
	if (dest_set)
		{
		dest_ptr = (int *)dest_net_addr;
		atm_conv_info_ptr->dest_addr =  *dest_ptr; 
		}
	
	/* If the traffic corresponding to this ATM conversation pair  */
	/* is defined on a VC, then we need to remember the VC's objid */
	/* for mapping later the traffic on this VC exclusively.       */
	if (is_traffic_from_vc == OPC_TRUE)
		{
		atm_conv_info_ptr->vc_objid = demand_objid; 
		}
	else
		{
		/* If traffic is not defined on an ATM VC, we will explicitly */
		/* set the vc_objid to a special value, in order to prevent   */
		/* blindly mapping the traffic to a particular VC. 			  */
		atm_conv_info_ptr->vc_objid = OPC_OBJID_INVALID; 
		}
	
	/* Return the ptr to the ATM-specific       */
    /* conversation data in the form of 'void*' */
    *protocol_info_ptr = atm_conv_info_ptr;

    FRET(dest_set); 
    }

ATMC_EXPORT void
ams_basetraf_traffic_on_vp_ignored (char* demand_name)
	{
	static Boolean 		log_handle_created = OPC_FALSE; 
	static Log_Handle	atm_results_log_handle;  
	/** This function writes a log indicating that	**/
	/** traffic defined on a ATM VP (SPVP or PVP)   **/
	/** will be ignored. Currently, only traffic    **/
	/** defined on a VC demand will be taken into   **/
	/** consideration as an ATM traffic flow.       **/
	FIN (ams_basetraf_traffic_on_vp_ignored ());
	
	if (log_handle_created == OPC_FALSE)
		{
		/* Create log handle if not already created */
		atm_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results,
			"ATM", "No Results", 128); 
		log_handle_created = OPC_TRUE; 
		}
	
	/* Write the log	*/
	op_prg_log_entry_write (atm_results_log_handle,
		"SYMPTOM(S):\n"
		" The traffic configured on the ATM VP %s will  \n"
		" be ignored. \n"
		"\n"
		"REASON(S):\n"
		" Currently traffic defined as part of an ATM VP\n"
		" is deliberately ignored, because there is no  \n"
		" simple way to decide on the load of each VC   \n"
		" that is created as part of the existing VP.   \n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Define the same amount traffic on an ATM VC\n"
		" object. \n"
		"\n", demand_name);
	
	FOUT;
	}

