/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_tm_support.ex.c (71385 bytes, 1920 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* FILENAME:	ams_tm_support.ex.c */
/* FUNCTIONS:	Suppport for ATM traffic management */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/***** Includes *****/
#include "opnet.h"
#include <string.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_aal_interfaces.h>
#include <ams_pk_support.h>

/***** External Globals *****/

/***** Constants *****/

/***** Macros *****/

/***** Typedefs *****/

/***** Procdecs *****/

/***** Base Globals *****/

/***** Procedures *****/
static 	AtmT_Queue_Configuration**	ams_tm_queue_config_create (Objid sw_mod_id, Objid queue_conf_id, 
	int queue_count, double speed, int num_per_vc_queues, Boolean llq_exists);

/*** Diagnostic procedures ***/
static void	ams_tm_error (const char* msg0, const char* msg1, const char* msg2);

/**** Packet field indices for faster lookup ***/
AMS_ATM_CELL_FIELD_EXT_DECS


/********** Begin Functions **********/
ATMC_EXPORT void
ams_tm_traffic_contract_parse (Objid comp_id, AmsT_Traf_Parms* traf_parms_ptr, 
	AmsT_QoS_Parms* qos_parms_ptr, int* aclass)
	{
	Objid				child_id;
	Objid				traf_cont_id, qos_id;
	Objid				pcr_id, mcr_id, scr_id, mbs_id;
	Objid				ppcdv_id, maxctd_id, clr_id;
	char				category_str [256];
	double				in_pcr, in_pcr_clp0, out_pcr, out_pcr_clp0, cdvt;
	double				in_mcr, out_mcr;
	double				in_scr, in_scr_clp0, out_scr, out_scr_clp0;
	double				in_mbs, in_mbs_clp0, out_mbs, out_mbs_clp0;
	double				in_ppcdv, out_ppcdv, in_maxctd, out_maxctd;
	double				in_clr, out_clr;

	/** This function takes as input the object ID	**/
	/** the compound object that specified the 		**/
	/** traffic contract values. The compound object**/
	/** ID is required since each model may have a	**/
	/** different name for the same attribute but 	**/
	/** the elements of the compound will be the 	**/
	/** same										**/
	FIN (ams_tm_traffic_contract_parse ());

	/* Obtain the service category within the contract	*/
	child_id = op_topo_child (comp_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Category", category_str);

	/* Convert the category string to a qos class index	*/
	ams_qos_class_char_to_index_convert (category_str, aclass);

	/* Obtain the traffic parameters					*/
	op_ima_obj_attr_get (child_id, "Requested Traffic Contract", &traf_cont_id);

	/* Obtain the Object ID of the QoS parameters		*/
	op_ima_obj_attr_get (child_id, "Requested QoS", &qos_id);

	/* Parse the traffic parameters compound attributes */
	child_id = op_topo_child (traf_cont_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "PCR", &pcr_id);
	op_ima_obj_attr_get (child_id, "MCR", &mcr_id);
	op_ima_obj_attr_get (child_id, "SCR", &scr_id);
	op_ima_obj_attr_get (child_id, "MBS", &mbs_id);
	
	/* Obtain the PCR values */
   	child_id = op_topo_child (pcr_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_pcr);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_pcr);
	op_ima_obj_attr_get (child_id, "CDVT", &cdvt);
	op_ima_obj_attr_get (child_id, "Incoming CLP=0", &in_pcr_clp0);
	op_ima_obj_attr_get (child_id, "Outgoing CLP=0", &out_pcr_clp0);
	
	/* If any of the PCR rates was set as "Same as ..",	*/
	/* assign the corresponding value. 					*/
	if (out_pcr == AMSC_SAME_AS_INCOMING)
		out_pcr = in_pcr;
	if (in_pcr_clp0 == AMSC_SAME_AS_INCOMING_CLP01)
		in_pcr_clp0 = in_pcr;
	if (out_pcr_clp0 == AMSC_SAME_AS_OUTGOING_CLP01)
		out_pcr_clp0 = out_pcr;
	
	/* Assign the values to the input structure			*/
	/* Params not marked by "0" are CLP = 0 + 1			*/
	traf_parms_ptr->in_pcr = (in_pcr*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->in_pcr0 = (in_pcr_clp0*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->out_pcr = (out_pcr*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->out_pcr0 = (out_pcr_clp0*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->cdvt = cdvt;
	
	/* Obtain the MCR values */
	child_id = op_topo_child (mcr_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_mcr);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_mcr); 
	
	/* if the Outgoing MCR is the same as the Incoming,	*/
	/* assign the incoming value						*/
	if (out_mcr == AMSC_SAME_AS_INCOMING)
		out_mcr = in_mcr;
	
	/* Assign the values to the input structure			*/
	traf_parms_ptr->in_mcr = (in_mcr*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->out_mcr = (out_mcr*1000000)/AMSC_ATM_CELL_SIZE;						 
	
	/* Obtain the SCR values */
   	child_id = op_topo_child (scr_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_scr);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_scr);
	op_ima_obj_attr_get (child_id, "Incoming CLP=0", &in_scr_clp0);
	op_ima_obj_attr_get (child_id, "Outgoing CLP=0", &out_scr_clp0);
	
	/* If any of the SCR rates was set as "Same as ..",	*/
	/* assign the corresponding value. 					*/
	if (out_scr == AMSC_SAME_AS_INCOMING)
		out_scr = in_scr;
	if (in_scr_clp0 == AMSC_SAME_AS_INCOMING_CLP01)
		in_scr_clp0 = in_scr;
	if (out_scr_clp0 == AMSC_SAME_AS_OUTGOING_CLP01)
		out_scr_clp0 = out_scr;

	/* Assign the values to the input structure			*/
	/* Params not marked by "0" are CLP = 0 + 1			*/
	traf_parms_ptr->in_scr = (in_scr*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->in_scr0 = (in_scr_clp0*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->out_scr = (out_scr*1000000)/AMSC_ATM_CELL_SIZE;
	traf_parms_ptr->out_scr0 = (out_scr_clp0*1000000)/AMSC_ATM_CELL_SIZE;
	
	/* Obtain the MBS values */
   	child_id = op_topo_child (mbs_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_mbs);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_mbs);
	op_ima_obj_attr_get (child_id, "Incoming CLP=0", &in_mbs_clp0);
	op_ima_obj_attr_get (child_id, "Outgoing CLP=0", &out_mbs_clp0);
	
	/* If any of the MBS rates was set as "Same as ..",	*/
	/* assign the corresponding value. 					*/
	if (out_mbs == AMSC_SAME_AS_INCOMING)
		out_mbs = in_mbs;
	if (in_mbs_clp0 == AMSC_SAME_AS_INCOMING_CLP01)
		in_mbs_clp0 = in_mbs;
	if (out_mbs_clp0 == AMSC_SAME_AS_OUTGOING_CLP01)
		out_mbs_clp0 = out_mbs;
	
	/* Assign the values to the input structure			*/
	/* Params not marked by "0" are CLP=0+1   			*/
	traf_parms_ptr->in_mbs = in_mbs;
	traf_parms_ptr->in_mbs0 = in_mbs_clp0;
	traf_parms_ptr->out_mbs = out_mbs;
	traf_parms_ptr->out_mbs0 = out_mbs_clp0;
	
	/* Parse the QoS parameters compound attribute		*/
	child_id = op_topo_child (qos_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "ppCDV", &ppcdv_id);
	op_ima_obj_attr_get (child_id, "maxCTD", &maxctd_id);
	op_ima_obj_attr_get (child_id, "CLR", &clr_id);

	/* Obtain the incoming and outgoing ppCDV values	*/
	child_id = op_topo_child (ppcdv_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_ppcdv);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_ppcdv);

	/* if the Outgoing ppCDV is the same as the			*/
	/* incoming, use the outgoing value					*/
	if (out_ppcdv == AMSC_SAME_AS_INCOMING)
		{
		out_ppcdv = in_ppcdv;
		}

	/* Obtain the incoming and outgoing maxCTD values	*/
	child_id = op_topo_child (maxctd_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_maxctd);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_maxctd);

	/* if the Outgoing maxCTD is the same as the		*/
	/* incoming, assign the incoming value				*/
	if (out_maxctd == AMSC_SAME_AS_INCOMING)
		{
		out_maxctd = in_maxctd;
		}


	/* Obtain the incoming and outgoing CLR values		*/
	child_id = op_topo_child (clr_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Incoming", &in_clr);
	op_ima_obj_attr_get (child_id, "Outgoing", &out_clr);

	/* if the Outgoing CLR is the same as the Incoming,	*/
	/* assign the incoming value						*/
	if (out_clr == AMSC_SAME_AS_INCOMING)
		{
		out_clr = in_clr;
		}
	
	/* Set the QoS Parameters	*/
	qos_parms_ptr->in_ppCDV 	= in_ppcdv   * 0.001;
	qos_parms_ptr->out_ppCDV	= out_ppcdv  * 0.001;
	qos_parms_ptr->in_maxCTD 	= in_maxctd  * 0.001;
	qos_parms_ptr->out_maxCTD	= out_maxctd * 0.001;
	qos_parms_ptr->in_CLR 		= in_clr;
	qos_parms_ptr->out_CLR 		= out_clr;
	
	/* Run a check on all the parameters to ensuure that*/
	/* they are accurate								*/
	ams_tm_verify_traffic_parameters (category_str, cdvt, in_pcr_clp0, in_pcr, 
		out_pcr_clp0, out_pcr, in_mcr, out_mcr, in_scr_clp0, in_scr, 
		out_scr_clp0, out_scr, in_mbs_clp0, out_mbs, out_mbs_clp0, out_mbs, 
		qos_parms_ptr->in_CLR, qos_parms_ptr->out_CLR);

	FOUT;
	}

ATMC_EXPORT void
ams_tm_verify_traffic_parameters (char* category_str, double cdvt,
	double in_pcr_clp0, double in_pcr_clp01, double out_pcr_clp0, double out_pcr_clp01,
	double in_mcr, double out_mcr,
	double in_scr_clp0, double in_scr_clp01, double out_scr_clp0, double out_scr_clp01, 
	double in_mbs_clp0, double PRG_ARG_UNUSED(in_mbs_clp01), double out_mbs_clp0, double out_mbs_clp01, 
	double in_clr, double out_clr)
	{
	/** This function ensures that the input traffic	**/
	/** parameters are valid and satisfy the necessary	**/
	/** mathematical requirements						**/
	FIN (ams_tm_verify_traffic_parameters (<args>));

	/* If the category has not been set, print an error */
	if (!strcmp (category_str, "None"))
		{
		ams_tm_error ("Category has not been specified", OPC_NIL, OPC_NIL);
		}

	/* Verify the PVC and CDVT values	*/
	if ((in_pcr_clp0 == AMSC_UNSPECIFIED) || (in_pcr_clp01 == AMSC_UNSPECIFIED) || 
		(out_pcr_clp0 == AMSC_UNSPECIFIED) || (out_pcr_clp01 == AMSC_UNSPECIFIED) ||
		(cdvt == AMSC_UNSPECIFIED))
		{
		ams_tm_error ("Invalid PCR values in the traffic contract", 
			OPC_NIL, OPC_NIL);
		}

	/* Verify the MCR values	*/
	if ((in_mcr == AMSC_UNSPECIFIED) || (out_mcr == AMSC_UNSPECIFIED))
		{
		ams_tm_error ("Invalid MCR values in the traffic contract", 
			OPC_NIL, OPC_NIL);
		}

	/* Verify the SCR values	*/
	if ((in_scr_clp0 == AMSC_UNSPECIFIED) || (in_scr_clp01 == AMSC_UNSPECIFIED) || 
		(out_scr_clp0 == AMSC_UNSPECIFIED) || (out_scr_clp01 == AMSC_UNSPECIFIED))
		{
		ams_tm_error ("Invalid SCR values in the traffic contract", 
			OPC_NIL, OPC_NIL);
		}
	
	/* Verify the MBS values	*/
	if ((in_mbs_clp0 == AMSC_UNSPECIFIED) || (in_scr_clp01== AMSC_UNSPECIFIED) ||
		(out_mbs_clp0 == AMSC_UNSPECIFIED) || (out_mbs_clp01 == AMSC_UNSPECIFIED))
		{
		ams_tm_error ("Invalid MBS values in the traffic contract", 
			OPC_NIL, OPC_NIL);
		}

	/* Ensure that the range of values is appropriate	*/
	if ((in_pcr_clp0 < in_mcr) || (in_pcr_clp01 < in_mcr) || 
		(out_pcr_clp0 < out_mcr) || (out_pcr_clp01 < out_mcr) ||
		(in_pcr_clp0 < in_scr_clp0) || (out_pcr_clp01 < out_pcr_clp01) ||
		(out_pcr_clp0 < out_scr_clp0) || (out_pcr_clp01 < out_scr_clp01))
		{
		ams_tm_error ("PCR should be greater than MCR and SCR", 
			"Please check the PCR value assignment", OPC_NIL);
		}

	/* Verify the CLR values */
	if ((in_clr > 1) || (out_clr > 1))
		{
		ams_tm_error ("Invalid CLR values in the traffic contract",
			"Ensure that CLR is specified and less than one", OPC_NIL);
		}

	FOUT;
	}	

ATMC_EXPORT AmsT_Traf_Contract*
ams_tm_traffic_contract_copy (AmsT_Traf_Contract* traf_cont_ptr)
	{
	AmsT_Traf_Contract*		traf_cont_copy_ptr;

	/** This function creates a copy of the input	**/
	/** traffic contract structure					**/
	FIN (ams_tm_traffic_contract_copy ());

	/* Allocate memory for the copy pointer		*/
	traf_cont_copy_ptr = (AmsT_Traf_Contract*) op_prg_mem_alloc (sizeof (AmsT_Traf_Contract));
	if (traf_cont_copy_ptr == OPC_NIL)
		{
		ams_tm_error ("Unable to copy the requested traffic contract",
			OPC_NIL, OPC_NIL);
		}

	/* Copy the input structure into the new 	*/ 
	/* structure that has been created			*/
	op_prg_mem_copy (traf_cont_ptr, traf_cont_copy_ptr, sizeof (AmsT_Traf_Contract));

	FRET (traf_cont_copy_ptr);
	}

ATMC_EXPORT void
ams_tm_traffic_contract_pvc_connection_set (AmsT_Traf_Contract* traf_cont_ptr,
	AmsT_Conn_PVC pvc_connection)
	{
	/** This is currently only used by the ams_ipif process model. 	**/
	/** Specifies if a connection is a PVC.  It is normal for		**/
	/** traffic contracts outside the context of ams_ipif to have	**/
	/** this field set to AmsC_Conn_PVC_Not_Set.					**/
	FIN (ams_tm_traffic_contract_pvc_connection_set (traf_cont_ptr,	pvc_connection))

	traf_cont_ptr->pvc_connection = pvc_connection;

	FOUT;
	}

ATMC_EXPORT AmsT_Traf_Contract*
ams_tm_traffic_contract_create (AmsT_Traf_Parms* traf_parms_ptr)
	{
	AmsT_Traf_Contract*		traf_cont_ptr;

	/** This function takes the input traffic parameters	**/
	/** and creates a traffic contract structure			**/
	FIN (ams_tm_traffic_contract_create (<args>));

	/* Create the structure to store the traffic contract	*/
	traf_cont_ptr = (AmsT_Traf_Contract*) op_prg_mem_alloc (sizeof (AmsT_Traf_Contract));
	if (traf_cont_ptr == OPC_NIL)
		{
		ams_tm_error ("Unable to allocate memory for traffic contract", OPC_NIL, OPC_NIL);
		}

	/* Read in the parameters one by one to this structure	*/
	traf_cont_ptr->calling_ctd.src_traf_desc.pcr0 = traf_parms_ptr->out_pcr0;
	traf_cont_ptr->calling_ctd.src_traf_desc.pcr = traf_parms_ptr->out_pcr;
	traf_cont_ptr->calling_ctd.src_traf_desc.mcr = traf_parms_ptr->out_mcr;
	traf_cont_ptr->calling_ctd.src_traf_desc.scr0 = traf_parms_ptr->out_scr0;
	traf_cont_ptr->calling_ctd.src_traf_desc.scr = traf_parms_ptr->out_scr;
	traf_cont_ptr->calling_ctd.src_traf_desc.mbs0 = traf_parms_ptr->out_mbs0;
	traf_cont_ptr->calling_ctd.src_traf_desc.mbs = traf_parms_ptr->out_mbs;
	
	traf_cont_ptr->called_ctd.src_traf_desc.pcr0 = traf_parms_ptr->in_pcr0;
	traf_cont_ptr->called_ctd.src_traf_desc.pcr = traf_parms_ptr->in_pcr;
	traf_cont_ptr->called_ctd.src_traf_desc.mcr = traf_parms_ptr->in_mcr;
	traf_cont_ptr->called_ctd.src_traf_desc.scr0 = traf_parms_ptr->in_scr0;
	traf_cont_ptr->called_ctd.src_traf_desc.scr = traf_parms_ptr->in_scr;
	traf_cont_ptr->called_ctd.src_traf_desc.mbs0 = traf_parms_ptr->in_mbs0;
	traf_cont_ptr->called_ctd.src_traf_desc.mbs = traf_parms_ptr->in_mbs;
	
	traf_cont_ptr->calling_ctd.cdv_tolerance = traf_parms_ptr->cdvt;
	traf_cont_ptr->called_ctd.cdv_tolerance = traf_parms_ptr->cdvt;
	
	/* By default, this is not a PVC connection.			*/
	traf_cont_ptr->pvc_connection = AmsC_Conn_PVC_Not_Set;
	
	/* Set the connection name and description to OPC_NIL.	*/
	traf_cont_ptr->connection_name = OPC_NIL;
	traf_cont_ptr->connection_description = OPC_NIL;

	FRET (traf_cont_ptr);
	}

ATMC_EXPORT void
ams_tm_obtain_buffer_configuration (AtmT_Port_Desc* pdesc_ptr, Objid my_id)
	{
	Objid		port_conf_table, port_conf_objid, child_id;
	Objid		admin_wt_cattr_objid, admin_wt_params_objid;
	Objid		queue_parms_id, queue_parms_child_id;
	int			queue_count, i, j, q_type, q_weight;
	int			num_port_configs;
	Boolean		using_default_queue_config = OPC_FALSE;
	Boolean		llq_exists = OPC_FALSE;
	int			num_per_vc_queues = 0;
	int			vc_q_config_index = 0;
	int			cost_as_int	= 0;
	Objid       ch_id, compound_id_tx;
	double      speed, port_buffer_size_bytes;
	Objid		queue_conf_id; 
	double		buffer_size = 0.0;	
	char	    intf_name [64];
	int*      	temp_prio_ptr = OPC_NIL;

	OmsT_Buffer_Create		  status;
	OmsT_Qm_Queue_Pool        *mother_pool_ptr, *sub_pool_ptr;
	OmsT_Qm_Info              *qm_info_ptr;
	OmsT_Qm_Queuing_Scheme    processing_scheme;   	
	AtmT_Queue_Configuration  **queue_config_pptr = OPC_NIL;
	AtmT_Queue_Configuration  *queue_config_ptr = OPC_NIL;
	
	/** This function parses the switch buffer configuration	**/
	/** compound attribute and initializes the necessary buffer	**/
	/** parameters												**/
	FIN (ams_tm_obtain_buffer_configuration (<args>));

	/* Check the ATM Port Configuration corresponding to this port */
	op_ima_obj_attr_get (my_id, "Per-Port Configuration", &port_conf_table);
	
	/* Error handling - in case there are less number of port	*/
	/* configurations than the number of ports in the device	*/
	num_port_configs = op_topo_child_count (port_conf_table, OPC_OBJTYPE_GENERIC);
	
	if (num_port_configs <= pdesc_ptr->port_id)
		{
		/* There aren't enough port configurations specified	 */
		/* Initialize this port with default values				 */
		pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_CBR] 		= 5040;
		pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_RT_VBR] 	= 5040;
		pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_NRT_VBR]	= 5040;
		pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_ABR]		= 5040;
		pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_UBR]		= 5040;
		
		/* Administrative cost and reference bandwidth			 */
		pdesc_ptr->ref_bandwidth	= 1000000.0;
		pdesc_ptr->admin_cost 		= 1.0 + (pdesc_ptr->ref_bandwidth / pdesc_ptr->avail_bandwidth_out);
	
		/* Admit unlimited connections on this port				*/
		pdesc_ptr->max_call_count  = -1;

		/* Set the default processing scheme to be round-robin */
		processing_scheme = OmsC_Qm_RR_Queuing;
		
		/* Set the default buffer size to be 512 Kb */
		port_buffer_size_bytes = 512000;
		
		/* Obtain the default buffer configuration compound attribute ID	*/
		op_ima_obj_attr_get (my_id, "Queue Configuration", &queue_conf_id);
		
		using_default_queue_config = OPC_TRUE;
		}
	else
		{
		/* There is a port configuration entry available for this port 	*/
		/* read it in													*/
		port_conf_objid = op_topo_child (port_conf_table, OPC_OBJTYPE_GENERIC, pdesc_ptr->port_id);

		/* Initialize the administrative weights on this port			*/
		op_ima_obj_attr_get (port_conf_objid, "Administrative Weight", &admin_wt_cattr_objid);
		admin_wt_params_objid = op_topo_child (admin_wt_cattr_objid, OPC_OBJTYPE_GENERIC, 0);

		op_ima_obj_attr_get (admin_wt_params_objid, "CBR", 
			&pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_CBR]);
		op_ima_obj_attr_get (admin_wt_params_objid, "RT-VBR", 
			&pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_RT_VBR]);
		op_ima_obj_attr_get (admin_wt_params_objid, "NRT-VBR", 
			&pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_NRT_VBR]);
		op_ima_obj_attr_get (admin_wt_params_objid, "ABR", 
			&pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_ABR]);
		op_ima_obj_attr_get (admin_wt_params_objid, "UBR", 
			&pdesc_ptr->admin_weight_array [AMSC_QOS_CLASS_UBR]);
	
		/* Initialize administrative cost								*/
		op_ima_obj_attr_get (port_conf_objid, "Administrative Cost", &cost_as_int);
		pdesc_ptr->admin_cost = (double) cost_as_int;

		/* Get the reference BW	for this port. This information is needed */									 
        /* for auto-calculation of admin cost							  */
		op_ima_obj_attr_get (port_conf_objid, "Reference Bandwidth", &pdesc_ptr->ref_bandwidth);

		/* Limit on the number of connections that can be supported on 	*/
		/* this port of this node										*/
		op_ima_obj_attr_get (port_conf_objid, "Connection Limit", &pdesc_ptr->max_call_count);

		/* Get a handle to the buffer/queue configuration for this port	*/
		op_ima_obj_attr_get (port_conf_objid, "Buffer Configuration", &queue_conf_id);
		
		/* Get the Queuing Scheme for this port                         */
		op_ima_obj_attr_get (port_conf_objid, "Queuing Scheme", &processing_scheme);

        /* Get the Max buffer size for this port                        */
		op_ima_obj_attr_get (port_conf_objid, "Buffer Size", &buffer_size);
		
		/* Get the buffer size in bytes from Mbytes                     */
		port_buffer_size_bytes = (double) (buffer_size * 1000000.0);
	
		/* Make sure that buffer size is not infinity or less than 0 	*/
		if ((port_buffer_size_bytes > OPC_DBL_INFINITY) || (port_buffer_size_bytes < 0))
			port_buffer_size_bytes = OPC_DBL_INFINITY;
		
		/* If there is no queue configuration, then use specification 	*/
		/* of "ATM Port Buffer Configuration" - which is the default	*/
		if (op_topo_child_count (queue_conf_id, OPC_OBJTYPE_GENERIC) == 0)
			{
			/* Obtain the buffer configuration compound attribute ID	*/
			op_ima_obj_attr_get (my_id, "Queue Configuration", &queue_conf_id);
			
			using_default_queue_config = OPC_TRUE;
			}
		}

	/* Count the number of configured queues in this attribute	*/
	queue_count = op_topo_child_count (queue_conf_id, OPC_OBJTYPE_GENERIC);
	
	/* If no queue configuration has been specified, print an	*/
	/* error message. This is because signaling traffic can	*/
	/* be supported in an independent queue. However data 		*/
	/* traffic has no queue where it can be buffered			*/
	if (queue_count == 0)
		{
		ams_tm_error ("Switch Buffer Configuration is Unspecified", OPC_NIL, OPC_NIL);
		}
	
	/* Go over all the queues and determine the number of per   */
	/* VC queues.                                               */
	for (i = 0; i < queue_count; i++)
		{
		/* Obtain the child attributes within the queue			*/
		/* configuration attribute								*/
		child_id = op_topo_child (queue_conf_id, OPC_OBJTYPE_GENERIC, i);
		op_ima_obj_attr_get (child_id, "Queue Parameters", &queue_parms_id);
		queue_parms_child_id = op_topo_child (queue_parms_id, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (queue_parms_child_id, "Type", &q_type);
		op_ima_obj_attr_get (queue_parms_child_id, "Weight", &q_weight);

		/* Verify if the queue number is not unspecified 		*/
		if (q_type == AMSC_UNSPECIFIED)
			{
			ams_tm_error ("Invalid queue number", OPC_NIL, OPC_NIL);
			}

		/* Queue 0 is reserved for signaling. Ensure that the	*/
		/* value has not been selected by the user				*/
		if (q_type == AMSC_SIGNALLING_QUEUE)
			{
			ams_tm_error ("Q0 is reserved for signaling", 
				"Please select a different queue", OPC_NIL);
			}
		
		/* Ensure that only a single LLQ has been configured	*/
		if ((q_weight == AMSC_LOW_LATENCY_QUEUE) && (llq_exists == OPC_TRUE))
			{
			ams_tm_error ("Only a single LLQ can be configured", OPC_NIL, OPC_NIL);
			}
		
		/* Encure that a per-VC queue has not been configured as the LLQ	*/
		if ((q_type == AMSC_PER_VC_QUEUE) && (q_weight == AMSC_LOW_LATENCY_QUEUE))
			{
			ams_tm_error ("Per-VC queues cannot be configured as LLQ", OPC_NIL, OPC_NIL);
			}
		
		if (q_weight == AMSC_LOW_LATENCY_QUEUE)
			llq_exists = OPC_TRUE;
		
		if (q_type == AMSC_PER_VC_QUEUE)
			num_per_vc_queues ++;
		}
	
    /* Determine the port speed */
	op_ima_obj_attr_get (pdesc_ptr->pttx_id [0], "channel", &compound_id_tx);
	ch_id = op_topo_child (compound_id_tx, OPC_OBJTYPE_PTTXCH, 0);
	op_ima_obj_attr_get (ch_id, "data rate", &speed);	
	
	/* ----------- OBTAIN QUEUE CONFIG ------------- */
	if (using_default_queue_config)
		{
		/* This port is going to use queue configuration specified	*/
		/* against ATM Port Buffer Configuration attribute.			*/
		
		/* We will parse this attribute once and store it with the 	*/
		/* attribute object state so that it can be reused.			*/
		queue_config_pptr = (AtmT_Queue_Configuration** )
			pdesc_ptr->default_qconfig_pptr;
		
		if (queue_config_pptr == OPC_NIL)
			{
			/* Queue config has not been created for this node yet.	*/

			/* Create the same and set it on the attribute named	*/
			/* ATM Port Buffer Configuration.						*/
			queue_config_pptr =	ams_tm_queue_config_create (my_id, queue_conf_id,
				 queue_count, speed, num_per_vc_queues, llq_exists);

			/* Store this for future reference by other ports (typically switches) */
			pdesc_ptr->default_qconfig_pptr = (void**) queue_config_pptr;
			}
		}
	else
		{
		/* Create the queue configuration based on the attribute	*/
		/* values specified against Buffer Info in "ATM Port		*/
		/* Configuration" of a specific port.						*/
		queue_config_pptr =	ams_tm_queue_config_create (my_id, queue_conf_id,
			 queue_count, speed, num_per_vc_queues, llq_exists);
		}
	
	/* If the processing scheme is priority queuing,	*/
	/* there can be no per-VC queues.					*/
	if ((processing_scheme == OmsC_Qm_Priority_Queuing) &&
		(num_per_vc_queues > 0))
		{
		/* Go through each queue and set them all to 	*/
		/* class based queuing							*/
		for (i = 0; i < queue_count; i++)
			{
			queue_config_ptr = queue_config_pptr [i];
			queue_config_ptr->per_vc_flag = OPC_FALSE;
			}
		
		/* Set the number of per-VC queues to 0	*/
		num_per_vc_queues = 0;
		
		/* Write a log indicating that the per-VC queues	*/
		/* have been set to per-class queues with PQ		*/
		ams_atm_per_vc_with_pq_not_allowed_log_write ();
		}

	
	/** ------ CREATE Queue Manager QM_INFO for this port */
	qm_info_ptr = pdesc_ptr->qm_info = Oms_Qm_Info_Create (pdesc_ptr->port_id, speed, 
		(OmsT_Qm_Info_Assign_Func_Ptr) ams_qm_info_assign, OPC_NIL, 
		processing_scheme, op_pro_self (), OmsC_Qm_ATM, OPC_NIL); 

	/* Set queue managment information. */

	/* Allocate memory for layer type info. */
	qm_info_ptr->layer_type_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	
	/* Set the layer type information. */
	*qm_info_ptr->layer_type_ptr = OmsC_Bgutil_Layer_ATM;
	
	/* Obtain the link static background utilization pointer   */
	/* and the delay layer information from a global database. */
	oms_bgutil_global_info_access (op_topo_parent(op_id_self()), pdesc_ptr->link_id [0], 
		&qm_info_ptr->static_util_ptr, &qm_info_ptr->layer_type_ptr);
	
	/* Sanity check. */
	if ((qm_info_ptr->static_util_ptr != OPC_NIL) && (qm_info_ptr->static_util_ptr->index_max < 0))
		qm_info_ptr->static_util_ptr = OPC_NIL;
	
	
	if (port_buffer_size_bytes < 0.0)
		{
		qm_info_ptr->max_buffer_size = OmsC_Buffer_Infinite;
		}
	else	
		{
		qm_info_ptr->max_buffer_size = (double) port_buffer_size_bytes;
		}
	
	sprintf (intf_name, "Interface #%d", pdesc_ptr->port_id);
    
    /* Allocate shared memory (in bytes) for this port */
	qm_info_ptr->buffer_pool_handle = oms_buffer_pk_pool_create (
		qm_info_ptr->max_buffer_size,   /* number of bytes	 */
		OmsC_Buffer_Infinite,     		/* number of packets */
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
		OPC_NIL, intf_name, qm_info_ptr, &status);
	
	if (status != OmsC_Buffer_Create_Success)
		ams_tm_error ("Unable to create interface memory pool for", 
			(const char*) intf_name, OPC_NIL);
	
	/* Create the root queue pool for a given port. */
	mother_pool_ptr = qm_info_ptr->child_queue_pool_ptr =
		ams_qm_queue_pool_create (qm_info_ptr);
	

	/** ------ CREATE QUEUES or SUB-QUEUE-POOLS under root pool	*/
	/**	------ Also set the pool attributes and queue config	*/
	
	if (num_per_vc_queues == 0)
		{
		/* Only per-class queue exist .Set the boolean to be false. */
		pdesc_ptr->per_vc_queues_used = OPC_FALSE;
		
		/* If LLQ does not exist or if LLQ exists and the processsing	*/
		/* scheme is Priority queuing, we do not need a hierarchical 	*/
		/* queuing structure. Just use a sigle mother pool with all the	*/
		/* queues within the mother pool directly.						*/
		if ((llq_exists == OPC_FALSE) || 
		((llq_exists == OPC_TRUE) && (processing_scheme == OmsC_Qm_Priority_Queuing)))
			{
			/* Initialize and create the attrbutes of the pool */
			mother_pool_ptr->attributes_ptr = ams_qm_attributes_create (AtmT_Mother_Pool, 
				(queue_count + 1), OmsC_Buffer_Infinite, OPC_FALSE);
			
			/* Set the queue configuration in the attribute data structure */
			mother_pool_ptr->attributes_ptr->queue_configuration = (void **) queue_config_pptr;
			
			for (i = 1; i < (queue_count + 1); i++)
				{
				if (queue_config_pptr  [i]->the_class == AMSC_QOS_CLASS_UBR)
					{
					qm_info_ptr->default_queue_pool_ptr = mother_pool_ptr;
				    mother_pool_ptr->attributes_ptr->default_queue = i;	
					break;
					}
				}
			
			/* Setup the priority mapping table if the processing	*/
			/* scheme is set to priority queuing					*/
			if (processing_scheme == OmsC_Qm_Priority_Queuing)
				{
				/* Create a priority array for the queues	*/
				temp_prio_ptr = ams_qm_prio_array_create ((queue_count + 1), mother_pool_ptr);
				
				/* Set the priorities with which the queues are serviced	*/
				mother_pool_ptr->attributes_ptr->priority_mapping = 
						ams_qm_pq_priority_mapping_obtain (temp_prio_ptr, (queue_count + 1), llq_exists);
				
				op_prg_mem_free (temp_prio_ptr);
				}
		
			/* There are no per VC queues, therefore we can create  */
			/* the queues within the mother pool.                   */
			oms_qm_support_queues_create (qm_info_ptr, mother_pool_ptr, 
				(queue_count + 1), ams_qm_get_cell_count);
			}
		else
			{
			/* LLQ exists and the processing scheme is either round	*/
			/* robin or weighted round robin. We will need a		*/
			/* hierarchical queuing structure where the top mother	*/
			/* pool which is priority queuing, and the two child 	*/
			/* pools which are LLQ pool and class based pool are	*/
			/* set to priority queueing and WRR or RR queuing		*/
			/* Initialize and create the attrbutes of the pool 		*/
			mother_pool_ptr->queue_processing_scheme = OmsC_Qm_Priority_Queuing;
			
			mother_pool_ptr->attributes_ptr = ams_qm_attributes_create (AtmT_Mother_Pool, 
				2, OmsC_Buffer_Infinite, OPC_FALSE);
			
			/* As the root pool does not have queues, queue config is not required */
			mother_pool_ptr->attributes_ptr->queue_configuration = OPC_NIL;
			
			/* Since the main pool is serviced with PQ, setup priority mapping */
			mother_pool_ptr->attributes_ptr->priority_mapping = (int *) op_prg_mem_alloc (sizeof (int) * 2);
			
			/* Create sub-pools: one for the LLQ and the other for	*/
			/* all the class based queues that are not LLQs			*/
			ams_qm_qpool_array_create (qm_info_ptr, mother_pool_ptr, 2);
			
			/* Pool with LLQs will be serviced with higher priority */
			/* than normal qpool. Higher the index in the priority 	*/
			/* mapping array, higher the priority. Sub-Queue Pool 	*/
			/* which will have the LLQ will have an index of 0		*/
			mother_pool_ptr->attributes_ptr->priority_mapping [1] = 0;
			
			/* Pool with LLQs will be serviced with higher priority */
			/* than normal qpool. Higher the index in the priority 	*/
			/* mapping array, higher the priority. Sub-Queue Pool 	*/
			/* which will have the other queues has index of 1		*/
			mother_pool_ptr->attributes_ptr->priority_mapping [0] = 1;
			
			/* -- Creating buffer and queue sub-pools for queues in the LLQ scheme -- */
			sub_pool_ptr = mother_pool_ptr->queue_pool_parray [0];
			
			/* The LLQ pool will have the LLQ and the signaling		*/
			/* queue. Set the pool processing scheme to priority	*/
			/* queuing and the signaling queue has a higher priority*/
			sub_pool_ptr->queue_processing_scheme = OmsC_Qm_Priority_Queuing;
			
			/* Initialize and create the attrbutes of the pool 	*/
			/* It has two queues - LLQ and signaling queue		*/
			sub_pool_ptr->attributes_ptr =  ams_qm_attributes_create (AtmT_Per_Class_Pool, 
				2, OmsC_Buffer_Infinite, OPC_FALSE);
			
			/* Set the queue configuration in the attribute data structure */
			sub_pool_ptr->attributes_ptr->queue_configuration = (void **) queue_config_pptr;
			
			/* Since this sub-pool is serviced with PQ, setup priority mapping */
			sub_pool_ptr->attributes_ptr->priority_mapping = (int *) op_prg_mem_alloc (sizeof (int) * 2);
			
			/* The signaling queue will have a higher priority	*/
			/* than the LLQ. Higher the index in the priority 	*/
			/* mapping array, higher the priority. The 			*/
			/* signaling queue will have a index of 0			*/
			sub_pool_ptr->attributes_ptr->priority_mapping [1] = 0;
			
			/* The signaling queue will have a higher priority	*/
			/* than the LLQ. Higher the index in the priority 	*/
			/* mapping array, higher the priority. The LLQ will	*/
			/* have a index of 1								*/
			sub_pool_ptr->attributes_ptr->priority_mapping [0] = 1;
			
			/* Create the signaling queue and the LLQ within	*/
			/* the first sub-pool								*/
			oms_qm_support_queues_create (qm_info_ptr, sub_pool_ptr, 
				2, ams_qm_get_cell_count);
			
			/* -- Creating buffer and queue sub-pools for queues in that are not LLQ -- */
			sub_pool_ptr = mother_pool_ptr->queue_pool_parray [1];
			
			/* Set the queueing scheme for this sub pool as */
			/* specified for the main port.                 */
			sub_pool_ptr->queue_processing_scheme = processing_scheme;
			
			/* Initialize and create the attributes of the pool */
			/* The number of queues are the number of queues	*/
			/* configured except the LLQ						*/
			sub_pool_ptr->attributes_ptr =  ams_qm_attributes_create (AtmT_Per_Class_Pool, 
				(queue_count - 1), OmsC_Buffer_Infinite, OPC_FALSE);
			
			/* Set the queue configuration in the attribute data structure */
			sub_pool_ptr->attributes_ptr->queue_configuration = (void **) &queue_config_pptr [2];
			
			/* Create the data queues except the LLQ within the	*/
			/* second sub-pool.									*/
			/* Do this only if the total number of queues is 	*/
			/* more than 1 or else the LLq will suffice			*/
			if (queue_count > 1)
				{
				oms_qm_support_queues_create (qm_info_ptr, sub_pool_ptr, 
					(queue_count - 1), ams_qm_get_cell_count);
				
				for (i = 2; i < (queue_count + 1); i++)
					{
					if (queue_config_pptr  [i]->the_class == AMSC_QOS_CLASS_UBR)
						{
						qm_info_ptr->default_queue_pool_ptr = sub_pool_ptr;
						sub_pool_ptr->attributes_ptr->default_queue = i - 2;	
						break;
						}
					}				
				}
			}

		/* Initialize qscheme variables that are queue-local,	*/		
		/* pool-local and pool-wide.							*/
		oms_qm_initialize_all_pools (mother_pool_ptr, op_sim_time ());
		}
	else
		{
		/* Set the boolean to be true */
		pdesc_ptr->per_vc_queues_used = OPC_TRUE;
		
		/* Initialize the attributes of the pool. Here the root pool	*/
		/* will have sub-queue-pools instead of queues. Number of sub	*/
		/* queue pools will be number of per-vc-queues + 1 for the per	*/
		/* class queues. 												*/
		mother_pool_ptr->attributes_ptr = ams_qm_attributes_create (AtmT_Mother_Pool, 
			(num_per_vc_queues + 1), OmsC_Buffer_Infinite, OPC_FALSE);
		
		/* As the root pool does not have queues, queue config is not required */
		mother_pool_ptr->attributes_ptr->queue_configuration = OPC_NIL;

		/* Create sub-pools: one for each per_vc_queue and one  */
		/* for all per-class queues including signaling queue.	*/
		ams_qm_qpool_array_create (qm_info_ptr, mother_pool_ptr, (num_per_vc_queues + 1));

		/* Queue Config for per-vc queues are stacked below per-class	*/
		/* queue config in queue_config_pptr. This index will enable to	*/
		/* access queue_config that corresponds to a per-vc pool.		*/	
		/* It is incremented after accessing every per-vc-queue config.	*/
		vc_q_config_index = queue_count - num_per_vc_queues + 1; 		
		
		/* Create queues, attributes and set queue config for each sub-queue-pool */
		
		/* Create all queues required for the per class and the */
		/* signaling queue under the first sub-pool. The rest   */
		/* of the sub-pools remain empty and the queues will be */
		/* create and destroyed on VC setup and teardown.		*/		
		for (i = 0; i < (num_per_vc_queues + 1); i++)
			{
			/* Cache the pointer to the sub pool                */
			sub_pool_ptr = mother_pool_ptr->queue_pool_parray [i];
			
			if (i == 0)
				{
				/******* ------ PER-CLASS SUB-POOL --------- ****/
				
				/* Set the queueing scheme for this sub pool as */
				/* specified for the main port.                 */
				sub_pool_ptr->queue_processing_scheme = processing_scheme;

				/* Initialize and create the attrbutes of the pool */
				sub_pool_ptr->attributes_ptr =  ams_qm_attributes_create (AtmT_Per_Class_Pool, 
					(queue_count - num_per_vc_queues + 1), OmsC_Buffer_Infinite, OPC_FALSE);
				
				/* Set the queue configuration in the attribute data structure */
				sub_pool_ptr->attributes_ptr->queue_configuration = (void **) queue_config_pptr;
				
				/* Setup the priority mapping table if the processing	*/
				/* scheme is set to priority queuing					*/
				if (processing_scheme == OmsC_Qm_Priority_Queuing)
					{
					/* Create a priority array for the queues	*/
					temp_prio_ptr = ams_qm_prio_array_create ((queue_count - num_per_vc_queues + 1), sub_pool_ptr);
			
					/* Set the priorities with which the queues are serviced	*/
					sub_pool_ptr->attributes_ptr->priority_mapping = 
							ams_qm_pq_priority_mapping_obtain (temp_prio_ptr, (queue_count - num_per_vc_queues + 1), llq_exists);
					
					op_prg_mem_free (temp_prio_ptr);
					}
				
				/* Create the per class and signaling queues    */
				/* within the first subpool                     */ 
				oms_qm_support_queues_create (qm_info_ptr, sub_pool_ptr, 
					(queue_count - num_per_vc_queues + 1), ams_qm_get_cell_count);	
				
				for (j = 1; j < (queue_count + 1); j++)
					{
					if (queue_config_pptr  [j]->the_class == AMSC_QOS_CLASS_UBR)
						{
						qm_info_ptr->default_queue_pool_ptr = sub_pool_ptr;
						sub_pool_ptr->attributes_ptr->default_queue = j;	
						break;
						}
					}
				}
			else
				{
				/******* ------- PER-VC SUB-POOL --------	*****/
				
				/* Set the queueing scheme for per VC pool as	*/
				/* Round Robin.					               	*/
				sub_pool_ptr->queue_processing_scheme = OmsC_Qm_RR_Queuing;
				
				/* Initialize and create the attrbutes of the pool */
				sub_pool_ptr->attributes_ptr = ams_qm_attributes_create (AtmT_Per_VC_Pool, 
					0, OmsC_Buffer_Infinite, OPC_FALSE);
				
				/* Set the queue configuration in the attribute data structure 	*/
				/* Only one queue configuration is maintained for every per-VC	*/
				/* sub-pool as all queues in that pool will have same config.	*/
				sub_pool_ptr->attributes_ptr->queue_configuration = 
					(void **) &queue_config_pptr [vc_q_config_index];
				
	            /* Initialize the Q scheme variables for this sub-pool. As a	*/
				/*  special case, perform initialization of qscheme variables	*/
				if (OMS_QSCHEME_VARS_INIT_FUNC (processing_scheme) != OPC_NIL)
					(OMS_QSCHEME_VARS_INIT_FUNC (processing_scheme)) (OPC_NIL, sub_pool_ptr);
				
				/* Increment this counter to prepare for next per-vc pool */
				vc_q_config_index ++;				
				}
			}
		} /* end of else for per-vc pool structure */
	
	
	if (qm_info_ptr->static_util_ptr != OPC_NIL)
		{
		double                 static_util_start_time = OPC_DBL_INFINITY; 
		int 		           default_queue_index;
		OmsT_Qm_Queue_Info*    default_q_info_ptr = OPC_NIL;
		OmsT_Qm_Queue_Pool*	   default_pool_ptr = OPC_NIL;
		OmsT_Bgutil_Static_State *   static_state_ptr;
		
		
		/* Cache the static utilization pointer. */
		static_state_ptr = qm_info_ptr->static_util_ptr;
		
		/* Reset the packet size to ATM cell size. */
		static_state_ptr->avg_pk_size = 424.0;
				
		/* The static background utilization will */
		/* be assigned to the default queue.      */
		
		/* Get the static profile start time. */
		static_util_start_time = static_state_ptr->array [0].time;
						
		/* Obtain the default queue pool pointer. */
		default_pool_ptr = qm_info_ptr->default_queue_pool_ptr;
			
		/* Obtain the default queue info. */
		if (default_pool_ptr != OPC_NIL)
			{
			default_queue_index = default_pool_ptr->attributes_ptr->default_queue;
			default_q_info_ptr = default_pool_ptr->queue_info_parray [default_queue_index];
		
			/* Schedule an interrupt to update the static flow. */
			op_intrpt_schedule_call (static_util_start_time, default_queue_index, 
				oms_qm_static_bgutil_update, default_pool_ptr);
			}
		else
			{
			/* Default queue not found, cannot assign link Background Load. */
			qm_info_ptr->static_util_ptr = OPC_NIL;
			
			/* Write a log message. */
			oms_qm_nl_static_bgutil_queue_not_found ();
			}			
		}
	
	FOUT;
	}

	
static 	AtmT_Queue_Configuration**
ams_tm_queue_config_create (Objid sw_mod_id, Objid queue_conf_id, 
	int queue_count, double speed, int num_per_vc_queues, Boolean llq_exists)
	{
	int			q_type, q_size, q_weight, aclass, i;
	double		max_alloc_bw, min_guaran_bw, oversub_percent;
	double		efci_thres;
    double      clp1epd_thres, clp0epd_thres, clp1ppd_thres, clp0ppd_thres;
	double		total_min_guaran_bw = 0;
	Boolean		vsvd_mode = OPC_FALSE;
	Objid		child_id, abr_conf_id;
	Objid		queue_parm_id;
	int			per_vc_queue_index, per_class_queue_index, llq_index;
	char		category_str [64];
	
	AtmT_Queue_Configuration*	signal_queue_config_ptr = OPC_NIL;
	AtmT_Queue_Configuration*	data_queue_config_ptr = OPC_NIL;
	AtmT_Queue_Configuration**	queue_config_pptr = OPC_NIL;

	/* Create an array of queue config pointers for per-class queues,	*/
	/* per-vc queues and an additional signaling queue.					*/	
	FIN (ams_tm_queue_config_create (<args>));
	
	queue_config_pptr = ams_qm_queue_config_mem_alloc (queue_count + 1);
		
	/* We will stored signaling queue in [0] index, followed by	*/		
	/* per-class queues and then finally the per-vc queues.		*/
	
	/* Starting index for per-vc queues in the queue_config array */
	if (num_per_vc_queues > 0)
		per_vc_queue_index = queue_count - num_per_vc_queues + 1;
	
	/* Starting index for per-class queues */
	per_class_queue_index = 1;
	
	/* The LLQ is index [1] if it exists	*/
	/* else the data queues start at 1		*/
	if (llq_exists)
		llq_index = 1;
	else
		llq_index = 0;
	
	signal_queue_config_ptr = queue_config_pptr [0];
	signal_queue_config_ptr->queue_label     = AMSC_SIGNALLING_QUEUE;
	signal_queue_config_ptr->the_class       = AMSC_QOS_CLASS_CBR;
    signal_queue_config_ptr->queue_weight	 = AMSC_SIGNALLING_QUEUE_WEIGHT;
	signal_queue_config_ptr->per_vc_flag     = OPC_FALSE;
	signal_queue_config_ptr->max_bufsize     = 100.0;
	signal_queue_config_ptr->oversub_factor  = 1.0; /* No oversubscription for the signaling queue	*/
	signal_queue_config_ptr->bandwidth_allocation = AtmC_Fixed_Allocation;
	signal_queue_config_ptr->max_alloc_bw    = signal_queue_config_ptr->min_guaran_bw = AMSC_ATM_SIGVP_PCR * speed / 100;
	
	/* For each configured queue, obtain its description and	*/
	/* fill in the necessary traffic and QoS parameters			*/
	for (i = 0; i < queue_count; i++)
		{
		/* Obtain the child attributes within the queue			*/
		/* configuration attribute								*/
		child_id = op_topo_child (queue_conf_id, OPC_OBJTYPE_GENERIC, i);
		op_ima_obj_attr_get (child_id, "Category", category_str);
		op_ima_obj_attr_get (child_id, "Queue Parameters", &queue_parm_id);
		
		/* Convert the category string to a qos class index		*/
		ams_qos_class_char_to_index_convert (category_str, &aclass);

		/* Obtain the child attributes in the queue parameters	*/
		child_id = op_topo_child (queue_parm_id, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (child_id, "Type", &q_type);
		op_ima_obj_attr_get (child_id, "Size", &q_size);
		op_ima_obj_attr_get (child_id, "Weight", &q_weight);
		op_ima_obj_attr_get (child_id, "Max_Avail_BW", &max_alloc_bw);
		op_ima_obj_attr_get (child_id, "Min_Guaran_BW", &min_guaran_bw);
		op_ima_obj_attr_get (child_id, "Oversubscription", &oversub_percent);
		op_ima_obj_attr_get (child_id, "EFCI Threshold", &efci_thres);

              
        /* GL -- Obtain model attributes of EPD/PPD thresholds */
		op_ima_obj_attr_get (child_id, "CLP1EPD Threshold", &clp1epd_thres);
		op_ima_obj_attr_get (child_id, "CLP0EPD Threshold", &clp0epd_thres);
		op_ima_obj_attr_get (child_id, "CLP1PPD Threshold", &clp1ppd_thres);
		op_ima_obj_attr_get (child_id, "CLP0PPD Threshold", &clp0ppd_thres);

		/* Convert the EFCI and EPD thresholds from percentages */
		/* to its actual value.                               	*/      
		/* See Fore Systems netconfig Appendix D for details on */
		/* buffer threshold setup. 								*/
		efci_thres = efci_thres * q_size / 100;
		clp0ppd_thres = (clp0ppd_thres/100) * q_size;
		clp1epd_thres = (clp1epd_thres/100) * clp0ppd_thres;
		clp0epd_thres = ((clp0epd_thres/100) * (clp0ppd_thres - clp1epd_thres)) + clp1epd_thres;
		clp1ppd_thres = ((clp1ppd_thres/100) * (clp0epd_thres - clp1epd_thres)) + clp1epd_thres;
	
		/* Obtain the switch ABR attributes for verification		*/
		op_ima_obj_attr_get (sw_mod_id, "ABR Feedback Scheme", &abr_conf_id);
		child_id = op_topo_child (abr_conf_id, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (child_id, "VSVD", &vsvd_mode);
		
		
		/* Get the queue config structure pointer  */
		/* and store the parameters.               */
		if (q_type != AMSC_PER_VC_QUEUE)
			{
			/* Verify if the class is ABR and VSVD is ON. Per VC queues	*/
			/* should be used in this case								*/
			if ((aclass == AMSC_QOS_CLASS_ABR) && (vsvd_mode == OPC_TRUE))
				{
				/* Write a log if not already written indicating that	*/
				/* per-VC ABR queues are required if VSVD mode is ON	*/
				if (ams_atm_per_vc_with_vsvd_mode_log_get () == OPC_FALSE)
					{
					/* Write the log indicating that there are no		*/
					/* per-VC queues when the VSVD mode is ON			*/
					ams_atm_no_per_vc_queues_with_vsvd_mode_log_write ();
					
					/* Set the log written flag so that this log is		*/
					/* only written once during simulation.				*/
					ams_atm_per_vc_with_vsvd_mode_log_set (OPC_TRUE);
					}
				}
			}
		
		if (q_type == AMSC_PER_VC_QUEUE)
			{			
			/* Per-VC queue configurations are stored in the array	*/
			/* starting from index per_vc_queue_index.				*/
			data_queue_config_ptr = queue_config_pptr [per_vc_queue_index]; 
			data_queue_config_ptr->per_vc_flag = OPC_TRUE;
			
			/* Increment the index to be used for next per-vc queue */
			per_vc_queue_index ++;
			}
		else
			{
			/* As the queue_config at index [0] is reserved for signaling queue	*/
			/* start using queue configs from index [1] onwards for data.		*/
			/* The index [1] is reserved for LLQ if it exists and the data 		*/
			/* queues start at index[2]. Else the data queues start at index[1] */
			if (q_weight == AMSC_LOW_LATENCY_QUEUE)
				{
				data_queue_config_ptr = queue_config_pptr [llq_index];
				}
			else
				{
				data_queue_config_ptr = queue_config_pptr [per_class_queue_index + llq_index];
			
				/* Increment the index to be used for next per-class queue */
				per_class_queue_index ++;
				}
			
			data_queue_config_ptr->per_vc_flag = OPC_FALSE;
			}
		
		/* Accumulate total_min_guaran_bw of all queues to perform a 	*/
		/* check later after finishing all iterations.					*/
		
        /* For CBR, the minimum guarantee is PCR and hence the maximum	*/
		/* allocation. For other categories, the minimum guarantee is	*/
		/* used by call admission										*/
		if (aclass == AMSC_QOS_CLASS_CBR)
			{
			if (max_alloc_bw == AMSC_DYNAMIC_BW_ALLOCATION)
				{
				/* Dynamic allocation for this CBR queue	*/
				data_queue_config_ptr->bandwidth_allocation = AtmC_Dynamic_Allocation;
				
				/* Set the max_alloc_bw to 0 as all 		*/
				/* calculations depend on this being 0		*/
				max_alloc_bw = 0.0;
				min_guaran_bw = 0.0;
				}
			else
				{
				/* Fixed allocation for this queue	*/
				data_queue_config_ptr->bandwidth_allocation = AtmC_Fixed_Allocation;
				}
			
			total_min_guaran_bw = total_min_guaran_bw + max_alloc_bw;
			}
		else
			{
			if (min_guaran_bw == AMSC_DYNAMIC_BW_ALLOCATION)
				{
				/* Dynamic allocation for this CBR queue	*/
				data_queue_config_ptr->bandwidth_allocation = AtmC_Dynamic_Allocation;
				
				/* Set the max_alloc_bw to 0 as all 		*/
				/* calculations depend on this being 0		*/
				min_guaran_bw = 0.0;
				}
			else
				{
				/* Fixed allocation for this queue	*/
				data_queue_config_ptr->bandwidth_allocation = AtmC_Fixed_Allocation;
				}
			
			/* Total the minimum guaranteed bandwidth	*/
			total_min_guaran_bw = total_min_guaran_bw + min_guaran_bw;
			}
		
		/* Store the parameters */
		data_queue_config_ptr->queue_label    = q_type; 
		data_queue_config_ptr->max_bufsize 	  = q_size;
		data_queue_config_ptr->queue_weight	  = q_weight;
		data_queue_config_ptr->max_alloc_bw   = max_alloc_bw;
		data_queue_config_ptr->min_guaran_bw  = min_guaran_bw;
		data_queue_config_ptr->oversub_factor = oversub_percent/100.0;
		data_queue_config_ptr->efci_thres 	  = efci_thres;
		data_queue_config_ptr->epd_thres 	  = -1 /* unused */;
		data_queue_config_ptr->clp0ppd_thres  = clp0ppd_thres;
		data_queue_config_ptr->clp1epd_thres  = clp1epd_thres;
		data_queue_config_ptr->clp0epd_thres  = clp0epd_thres;
		data_queue_config_ptr->clp1ppd_thres  = clp1ppd_thres;  
		data_queue_config_ptr->the_class 	  = aclass;
		} /* end of for loop across all queues */
	
	/* If the total minimum guaranteed bandwidth is greater than 100%	*/
	/* write a log indicating overbooking								*/
	if (total_min_guaran_bw > 100)
		ams_atm_bandwidth_overbook_log_write ();
	
	FRET (queue_config_pptr);
	}

ATMC_EXPORT void
ams_tm_buffer_configuration_print (AtmT_Port_Desc* pdesc_ptr)
	{
	int			queue_count = 0;
	int			subpool_index, q_index;
	OmsT_Qm_Queue_Pool          *mother_pool_ptr = OPC_NIL;
	OmsT_Qm_Attributes			*subpool_attribs_ptr = OPC_NIL;
	AtmT_Queue_Configuration    *queue_config_ptr = OPC_NIL;

	/** This function prints the buffer configuration	**/
	/** for the input port description pointer			**/
	FIN (ams_tm_buffer_configuration_print (<args>));

	/* Get the shortcut for the queue pool for the port */
	mother_pool_ptr = pdesc_ptr->qm_info->child_queue_pool_ptr;
	
	if (pdesc_ptr->per_vc_queues_used)
		{
		/* For each of the sub-pool within this pool    */
		for (subpool_index = 0; subpool_index < mother_pool_ptr->attributes_ptr->no_queues; subpool_index++)
			{
			subpool_attribs_ptr = mother_pool_ptr->queue_pool_parray [subpool_index]->attributes_ptr;

		    /* Get the queues within each sub-pool      */
			for (q_index = 0; q_index < subpool_attribs_ptr->no_queues; q_index++)
				{				
				/* Print the information                */
				queue_config_ptr = (AtmT_Queue_Configuration *)
					subpool_attribs_ptr->queue_configuration[q_index];

				ams_tm_buffer_configuration_print_sub_function (queue_config_ptr);

				queue_count++;
				}
			}
		}
	else
		{
		/* For each queue within this pool              */
		for (q_index = 0; q_index < mother_pool_ptr->attributes_ptr->no_queues; q_index++)
			{
		    /* Print the information                    */
			queue_config_ptr = (AtmT_Queue_Configuration *) 
				mother_pool_ptr->attributes_ptr->queue_configuration[q_index];

			ams_tm_buffer_configuration_print_sub_function (queue_config_ptr);

			queue_count++;
			}
		}
	
	/* Print the total number of queues */
	printf ("Total number of queues :: %d\n", queue_count);
	printf ("\n");

	FOUT;
	}

ATMC_EXPORT void
ams_tm_buffer_configuration_print_sub_function (AtmT_Queue_Configuration *queue_config_ptr)
	{
	
	/** This fucntion prints out the buffer configuration **/
	FIN (ams_tm_buffer_configuration_print_sub_function (AtmT_Queue_Configuration *queue_config_ptr));
	
	/* For every queue, print its configuration	*/
	/* printf ("Queue number %d\n", queue_config_ptr->cell_buffer_no); */
	printf ("Category %d\n", queue_config_ptr->the_class);
	printf ("Maximum queue size %d\n", queue_config_ptr->max_bufsize);
	printf ("Maximum allocated bandwidth %f\n", queue_config_ptr->max_alloc_bw);
	printf ("Minimum guaranteed bandwidth %f\n", queue_config_ptr->min_guaran_bw);
	
	printf ("\n");

	FOUT;

	}

ATMC_EXPORT void
ams_tm_print_traf_parameters (AmsT_Traf_Parms* traf_parms_ptr)
	{
	/** This function prints the input traffic parameters **/
	FIN (ams_tm_print_traf_parameters ());

	/* Print all the input information */
	printf ("\t Incoming PCR CLP=0+1 %f\n", traf_parms_ptr->in_pcr);
	printf ("\t Incoming PCR CLP=0   %f\n", traf_parms_ptr->in_pcr0);
	printf ("\t Outgoing PCR CLP=0+1 %f\n", traf_parms_ptr->out_pcr);
	printf ("\t Outgoing PCR CLP=0   %f\n", traf_parms_ptr->out_pcr0);
	printf ("\t CDVT                 %f\n", traf_parms_ptr->cdvt);
	printf ("\t Incoming MCR         %f\n", traf_parms_ptr->in_mcr);
	printf ("\t Outgoing MCR         %f\n", traf_parms_ptr->out_mcr);
	printf ("\t Incoming SCR CLP=0+1 %f\n", traf_parms_ptr->in_scr);
	printf ("\t Incoming SCR CLP=0   %f\n", traf_parms_ptr->in_scr0);
	printf ("\t Outgoing SCR CLP=0+1 %f\n", traf_parms_ptr->out_scr);
	printf ("\t Outgoing SCR CLP=0   %f\n", traf_parms_ptr->out_scr0);
	printf ("\t Incoming MBS CLP=0+1 %f\n", traf_parms_ptr->in_mbs);
	printf ("\t Incoming MBS CLP=0   %f\n", traf_parms_ptr->in_mbs0);
	printf ("\t Outgoing MBS CLP=0+1 %f\n", traf_parms_ptr->out_mbs);
	printf ("\t Outgoing MBS CLP=0   %f\n", traf_parms_ptr->out_mbs0);

	FOUT;
	}

ATMC_EXPORT void
ams_tm_print_qos_parameters (AmsT_QoS_Parms* qos_parms_ptr)
	{
	/** This function prints the input QoS parameters **/
	FIN (ams_tm_print_qos_parameters ());

	/* Print all the input information */
	if (qos_parms_ptr->in_ppCDV == -1)
		printf ("\t Incoming ppCDV: Unspecified\n");
	else
		printf ("\t Incoming ppCDV: %f\n", qos_parms_ptr->in_ppCDV);

	if (qos_parms_ptr->out_ppCDV == -1)
		printf ("\t Outgoing ppCDV: Unspecified\n");
	else
		printf ("\t Outgoing ppCDV %f\n", qos_parms_ptr->out_ppCDV);

	if (qos_parms_ptr->in_maxCTD == -1)
		printf ("\t Incoming maxCTD: Unspecified\n");
	else
		printf ("\t Incoming maxCTD (msec): %f\n", qos_parms_ptr->in_maxCTD);

	if (qos_parms_ptr->out_maxCTD == -1)
		printf ("\t Outgoing maxCTD: Unspecified\n");
	else
		printf ("\t Outgoing maxCTD (msec): %f\n", qos_parms_ptr->out_maxCTD);

	if (qos_parms_ptr->in_CLR == -1)
		printf ("\t Incoming CLR: Unspecified\n");
	else
	printf ("\t Incoming CLR %f\n", qos_parms_ptr->in_CLR);

	if (qos_parms_ptr->out_CLR == -1)
		printf ("\t Outgoing CLR: Unspecified\n");
	else
		printf ("\t Outgoing CLR %f\n", qos_parms_ptr->out_CLR);

	FOUT;
	}

ATMC_EXPORT OmsT_Qm_Queue_Info*
ams_tm_per_vc_buffer_create (OmsT_Qm_Info *qm_info, int qos_class, int port_value, 
							int vpi_value, int vci_value)
	{
	int						 i, index;
	OmsT_Qm_Queue_Pool       *mother_pool_ptr = OPC_NIL;
	OmsT_Qm_Queue_Info       *qinfo_ptr = OPC_NIL;
	AtmT_Queue_Configuration *queue_config_ptr = OPC_NIL;
	
	/** This function finds a sub-pool which is         **/
	/** specific to a particular per VC queue based on  **/
	/** the input QoS class, QoS parameters and Traffic **/
	/** contract parameters	                            **/
	FIN (ams_tm_per_vc_buffer_create (<args>));

	/* Get the shortcut to the main pool for this port  */
	mother_pool_ptr = qm_info->child_queue_pool_ptr;

	/* Set the initial index of the subpool value to    */
	/* unspecified		                                */
	index = AMSC_UNSPECIFIED;

	/* Loop through all the sub-pools within the mother */
	/* pool and obtain the index of the sub-pool whose  */
	/* QoS and traffic parameters match. Each sub-pool  */
	/* is specific to a particular type of per VC queue */
	/* Once the index is obtained, a new queue within   */
	/* that sub-pool is created.                        */
	/* An important point to be noted here is that the  */
	/* queue config information which is specific to a  */
	/* particular queue within a pool is not duplicated */
	/* in the pools which have per VC queues because    */
	/* all the information is the same.                 */
	/* In other pools which contain queues with         */
	/* different QoS and traffic parameters this info   */
	/* needs to be on the per queue basis.              */

	/* We start with the 1st subpool rather than the 0  */
	/* because the 0 subpool is for the per class queue */
	for (i = 1; i < mother_pool_ptr->attributes_ptr->no_queues; i++)
		{
		/* Get a shortcut to the queue config object    */
		/* The index 0 is used as there is just one obj */
		queue_config_ptr = (AtmT_Queue_Configuration *)
			mother_pool_ptr->queue_pool_parray[i]->attributes_ptr->queue_configuration[0];
		
		/* Ensure that there is a matching category		*/
		if (queue_config_ptr->the_class == qos_class)
			{
			/* A per VC buffer match has been 	*/
			/* found. A per VC queue with with	*/
			/* the matching parameters will be	*/
			/* created							*/
			index = i;
			break;
			}
		}

	/* Create a new per VC buffer and add it to the		*/
	/* existing buffer list								*/
	if (index != AMSC_UNSPECIFIED)
		{
		int		num_queues = 0;
		
   		/* Add one more queue                           */
		ams_qm_queue_add (qm_info, mother_pool_ptr->queue_pool_parray[index]);
	
		/* Update the queue attributes                  */		
        /* Cache the queue index and info pointer       */
		num_queues = mother_pool_ptr->queue_pool_parray[index]->attributes_ptr->no_queues - 1;
		qinfo_ptr  = mother_pool_ptr->queue_pool_parray[index]->queue_info_parray[num_queues];

		/* Update the AtmT_VC_ID pointer array          */
		queue_config_ptr->vc_id_ptr = (AtmT_VC_ID **) ams_qm_vc_id_array_update (
			queue_config_ptr->vc_id_ptr, port_value, vpi_value, vci_value, num_queues);
		
		/* Return the new buffer index					*/
		FRET (qinfo_ptr);
		}

	/* A queue with matching parameters could not be	*/
	/* located. Return an undefined queue number		*/
	FRET (OPC_NIL);
	}


ATMC_EXPORT AtmT_QoS_Level*
ams_tm_find_level_match (AtmT_QoS_Level** qos_level_aptr, int qos_class, 
						AmsT_Traf_Contract* traf_cont_ptr, AmsT_QoS_Parms* qos_parms_ptr, Boolean rev_dir_flag)
	{
	AtmT_QoS_Level*				sup_qos_level_ptr;
	int							i;

	/** This function locates a matching QoS level given a	**/
	/** list of levels, an input QoS class, a traffic 		**/
	/** contract and QoS parameters							**/
	FIN (ams_tm_find_level_match ());

	/* Compare the requested QoS level to the supported	*/
	/* levels in the level list. When a match is found	*/
	/* return the qos level that is matching			*/
	for (i = 0; i < AMSC_QUEUE_COUNT; i++)
		{
		/* Access the QoS level entry from the list and	*/
		/* verify its validity							*/
		sup_qos_level_ptr = qos_level_aptr [i];
		
		if (sup_qos_level_ptr == OPC_NIL)
			continue;
		
		/* Do not consider the signaling queue on VPI=0	*/
		if (sup_qos_level_ptr->queue_type == AMSC_SIGNALLING_QUEUE)
			continue;

		/* Execute the comparison function and if there	*/
		/* is a match, return the QoS level pointer		*/
		if (ams_tm_compare_qos_levels (sup_qos_level_ptr, qos_class, qos_parms_ptr, 
										traf_cont_ptr, rev_dir_flag))
			{
			FRET (sup_qos_level_ptr);
			}
		}

	/* No matching level was found, return a NIL pointer*/
	FRET (OPC_NIL);
	}

ATMC_EXPORT Boolean
ams_tm_compare_qos_levels (AtmT_QoS_Level* qos_level_ptr, int qos_class, 
	AmsT_QoS_Parms* qos_parms_ptr, AmsT_Traf_Contract* PRG_ARG_UNUSED (traf_cont_ptr), Boolean rev_dir_flag)
	{
	/** This function compares two different QoS levels	**/
	/** A level is defined as a combination of the QoS	**/
	/** category, QoS parameters and traffic parameters	**/
	FIN (ams_tm_compare_qos_levels (<args>));

	/* The first comparison is the class. If there is 	*/
	/* is a class match, then compare the QoS parameter	*/
	/* and finally the traffic parameters				*/
	if (qos_level_ptr->qos_class == qos_class)
		{
		/* Execute the QoS parameter comparison function*/
		if (ams_tm_compare_qos_parms (qos_parms_ptr, qos_level_ptr->qos_parms_ptr, rev_dir_flag))
			{
			/* There is a level match. 				*/
			FRET (OPC_TRUE);
			}
		}

	/* There was no matching QoS level that could be	*/
	/* located. Return a FALSE status flag				*/
	FRET (OPC_FALSE);
	}

ATMC_EXPORT Boolean
ams_tm_compare_qos_parms (AmsT_QoS_Parms* qos_parms_ptr1, AmsT_QoS_Parms* qos_parms_ptr2, Boolean rev_dir_flag)
	{
	Boolean			qos_ok;
	
	/** This function compares two sets of QoS parameters 	**/
	/** and returns a TRUE if the first set is less than	**/
	/** the second set										**/
	FIN (ams_tm_compare_qos_parms (AmsT_QoS_Parms* qos_parms_ptr1, AmsT_QoS_Parms* qos_parms_ptr2, Boolean rev_dir_flag));
			
	if (rev_dir_flag)
		{
		/* If the requested peak-to-peak cell delay variation	*/
		/* the maximum cell transfer delay and the cell loss	*/
		/* ratio are less than the supported values, then a		*/
		/* QoS parameter match is assumed for the reverse		*/
		/* direction of the call								*/
		if (((qos_parms_ptr1->in_ppCDV >= qos_parms_ptr2->in_ppCDV) || (qos_parms_ptr1->in_ppCDV == -1.0)) &&
			((qos_parms_ptr1->in_maxCTD >= qos_parms_ptr2->in_maxCTD) || (qos_parms_ptr1->in_maxCTD == -1.0)) &&
			((qos_parms_ptr1->in_CLR >= qos_parms_ptr2->in_CLR) || (qos_parms_ptr1->in_CLR == -1.0)))
			{
			qos_ok = OPC_TRUE;
			}
		else
			{
			/* The QoS comparison has failed, write a message	*/
			/* to the notification log file						*/
			ams_atm_cannot_match_qos_parms_log_write (rev_dir_flag, qos_parms_ptr1, qos_parms_ptr2);
			
			qos_ok = OPC_FALSE;
			}	
		}
	else
		{
		/* If the requested peak-to-peak cell delay variation	*/
		/* the maximum cell transfer delay and the cell loss	*/
		/* ratio are less than the supported values, then a		*/
		/* QoS parameter match is assumed for the forward		*/
		/* direction of the call								*/
		if (((qos_parms_ptr1->out_ppCDV >= qos_parms_ptr2->out_ppCDV) || (qos_parms_ptr1->out_ppCDV == -1.0)) &&
			((qos_parms_ptr1->out_maxCTD >= qos_parms_ptr2->out_maxCTD) || (qos_parms_ptr1->out_maxCTD == -1.0)) &&
			((qos_parms_ptr1->out_CLR >= qos_parms_ptr2->out_CLR) || (qos_parms_ptr1->out_CLR >= -1.0)))
			{
			qos_ok = OPC_TRUE;
			}
		else
			{
			/* The QoS comparison has failed, write a message	*/
			/* to the notification log file						*/
			ams_atm_cannot_match_qos_parms_log_write (rev_dir_flag, qos_parms_ptr1, qos_parms_ptr2);
			
			qos_ok = OPC_FALSE;
			}
		}

	FRET (qos_ok);
	}

ATMC_EXPORT Boolean
ams_tm_compare_traf_parms (AmsT_Traf_Contract* traf_cont_ptr, AmsT_Traf_Parms* traf_parms_ptr, Boolean rev_dir_flag)
	{
	Boolean		traf_ok;
	/** This function compares the input traffic contract	**/
	/** with the traffic parameters supported by the bufer	**/
	FIN (ams_tm_compare_traf_parms ());

	/* Based on the direction, either the calling or the 	*/
	/* called parameters are used in the comparison			*/
	if (rev_dir_flag)
		{
		/* If the peak cell rate, minimum cell rate, sustainable cell	*/
		/* rate and the mean burst size are less than or equal to the	*/
		/* supported values, a call with the given traffic parameters	*/
		/* in the reverse direction will match with the traffic			*/
		/* parameters of this level										*/
		if ((traf_cont_ptr->called_ctd.src_traf_desc.pcr <= traf_parms_ptr->in_pcr) &&
			(traf_cont_ptr->called_ctd.src_traf_desc.mcr <= traf_parms_ptr->in_mcr) &&
			(traf_cont_ptr->called_ctd.src_traf_desc.scr <= traf_parms_ptr->in_scr) &&
			(traf_cont_ptr->called_ctd.src_traf_desc.mbs <= traf_parms_ptr->in_mbs))
			{
			/* The traffic parameters can be supported		*/
			traf_ok = OPC_TRUE;
			}
		else
			{
			/* Write a notification log to indicate that	*/
			/* the traffic parameter match failed			*/
			ams_atm_cannot_match_traf_parms_log_write (rev_dir_flag, traf_cont_ptr, traf_parms_ptr);

			/* The traffic parameters cannot be supported	*/
			traf_ok = OPC_FALSE;
			}
		}
	else
		{
		/* If the peak cell rate, minimum cell rate, sustainable cell	*/
		/* rate and the mean burst size are less than or equal to the	*/
		/* supported values, a call with the given traffic parameters	*/
		/* in the forward direction will match with the traffic			*/
		/* parameters of this level										*/
		if ((traf_cont_ptr->calling_ctd.src_traf_desc.pcr <= traf_parms_ptr->out_pcr) &&
			(traf_cont_ptr->calling_ctd.src_traf_desc.mcr <= traf_parms_ptr->out_mcr) &&
			(traf_cont_ptr->calling_ctd.src_traf_desc.scr <= traf_parms_ptr->out_scr) &&
			(traf_cont_ptr->calling_ctd.src_traf_desc.mbs <= traf_parms_ptr->out_mbs))
			{
			/* The traffic parameters can be supported		*/
			traf_ok = OPC_TRUE;
			}
		else
			{
			/* Write a notification log to indicate that	*/
			/* the traffic parameter match failed			*/
			ams_atm_cannot_match_traf_parms_log_write (rev_dir_flag, traf_cont_ptr, traf_parms_ptr);

			/* The traffic parameters cannot be supported	*/
			traf_ok = OPC_FALSE;
			}
		}

	FRET (traf_ok);
	}

static void
ams_tm_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** This function prints an error message and	**/
	/** exits the simulation						**/
	FIN (ams_tm_error ());

	/* Exit the simulation with the specified error	*/
	op_sim_end ("Error in TM support code (ams_tm_support.ex.c):", msg0, msg1, msg2);

	FOUT;
	}

ATMC_EXPORT void
ams_tm_print_qos_levels (AtmT_VP_Desc* vp_ptr)
	{
	int					i;
	AtmT_QoS_Level*		qos_level_ptr;
	char				qos_class_string [32];

	/** This function prints the QoS levels within a VP **/
	FIN (ams_tm_print_qos_levels ());

	/* Print the contents of each QoS level	*/
	for (i = 0; i < AMSC_QUEUE_COUNT; i++)
		{
		qos_level_ptr = vp_ptr->qos_level_aptr [i];

		if (qos_level_ptr != OPC_NIL)
			{
			/* Convert the category to text		*/
			ams_qos_class_index_to_string_convert (qos_level_ptr->qos_class, qos_class_string);
			
			printf ("\n");
			printf ("\t Supported category %s\n", qos_class_string);
			printf ("\t Maximum allocated bandwidth %f\n", qos_level_ptr->max_alloc_bw);
			printf ("\t Maximum available bandwidth %f\n", qos_level_ptr->max_avail_bw);
			printf ("\t Minimum guaranteed bandwidth %f\n", qos_level_ptr->min_guaran_bw);
			printf ("\t Minimum guaranteed available bandwidth %f\n", qos_level_ptr->min_guaran_avail_bw);
			}
		}

	FOUT;
	}

ATMC_EXPORT Packet*
ams_tm_create_rm (int port_value, int vpi_value, int vci_value, int call_reference, int dir, 
	double ccr, double er, int CI, int NI, int CLP)
	{
	Packet					*pkptr, *final_pkptr;
	AtmT_Frame_Fields*		pk_fd_ptr;
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;

	/** This function creates an RM cell with the input	**/
	/** parameters. The header of the ATM cell is 		**/
	/** copied since the RM cell has to use the same	**/
	/** connection										**/
	FIN (ams_tm_create_rm ());

	/* Create an RM cell format					*/
	pkptr = op_pk_create_fmt ("ams_atm_rm");
	if (pkptr == OPC_NIL)
		{
		ams_tm_error ("Unable to create an RM cell of format (ams_atm_rm)", OPC_NIL, OPC_NIL);
		}

	/* Create a structure to store the fields	*/
	/* in the RM cell							*/
	pk_fd_ptr = atm_pk_fdstruct_create ();

	/* Set the specified parameters	within the	*/
	/* RM cell									*/
	pk_fd_ptr->DIR = dir;
	pk_fd_ptr->CCR = ccr;
	pk_fd_ptr->ER = er;
	pk_fd_ptr->CI = CI;
	pk_fd_ptr->NI = NI;
	pk_fd_ptr->BN = 0;

	/* Set the structure field within the cell	*/
	op_pk_nfd_set (pkptr, "fields", pk_fd_ptr, atm_pk_fdstruct_copy, atm_pk_fdstruct_destroy, sizeof (AtmT_Frame_Fields));

   	/* The RM cell should be encapsulated in	*/
	/* an ATM cell. Create an ATM cell format	*/
	/* and place the RM cell within the payload	*/
	/* portion of the ATM cell					*/
	final_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_CELL);
	if (final_pkptr == OPC_NIL)
		{
		ams_tm_error ("Unable to create an ATM cell of format (ams_atm_cell)", OPC_NIL, OPC_NIL);
		}

	atm_cell_fd_ptr = ams_atm_cell_fdstruct_create ();
	
	/* Set the input VPI, VCI and port values	*/
	atm_cell_fd_ptr->VPI		= vpi_value;
	atm_cell_fd_ptr->VCI		= vci_value;
	atm_cell_fd_ptr->port		= port_value;
	atm_cell_fd_ptr->call_ref 	= call_reference;
	

	/*	Set the CLP bit.		*/
	atm_cell_fd_ptr->CLP	= CLP;

	/* The PT field indicates that this is an	*/
	/* RM cell and the special value 6 is set	*/
	/* within this field (6=binary 110)			*/
	atm_cell_fd_ptr->PT		|= AMSC_ATM_RM;

	/* Set the payload and the CLP bit			*/
	op_pk_nfd_set (final_pkptr, "payload", pkptr);

	/*	Set the fields data structure in the atm cell.	*/
	op_pk_nfd_set (final_pkptr, "header fields", atm_cell_fd_ptr, ams_atm_cell_fdstruct_copy, 
		ams_atm_cell_fdstruct_destroy, sizeof (AtmT_Cell_Header_Fields));

	FRET (final_pkptr);
	}

ATMC_EXPORT void
ams_tm_initialize_abr_parameters (AtmT_VC_Desc* vc_ptr)
	{

	/** This function initializes ABR parameters	**/
	/** for a VC									**/
	FIN (ams_tm_initialize_abr_parameters ());

	if (vc_ptr != OPC_NIL)
		{
		/* Allocate memory to store the ABR parameters	*/
		vc_ptr->abr_parms = (AtmT_ABR_Parms*) op_prg_mem_alloc (sizeof (AtmT_ABR_Parms));
		if (vc_ptr->abr_parms == OPC_NIL)
			{
			ams_tm_error ("Unable to allocate memory to create ABR parameters", OPC_NIL, OPC_NIL);
			}

		/* Initialize the ABR parameters as specified	*/
		/* by the ATM forum traffic management V4 spec.	*/
		vc_ptr->abr_parms->icr		= vc_ptr->call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.pcr;
		vc_ptr->abr_parms->acr		= vc_ptr->abr_parms->icr;
		vc_ptr->abr_parms->count	= Nrm;
		vc_ptr->abr_parms->CI_VC	= 0;
		vc_ptr->abr_parms->CI_TA	= 0;
		vc_ptr->abr_parms->CI		= 0;
		vc_ptr->abr_parms->unack	= 0;
		vc_ptr->abr_parms->last_RM	= op_sim_time () - (Nrm/vc_ptr->abr_parms->icr);
		vc_ptr->abr_parms->turn_around	= OPC_FALSE;
		vc_ptr->abr_parms->first_turn	= OPC_TRUE;
		vc_ptr->abr_parms->ccr_ta	= 0;
		vc_ptr->abr_parms->mcr_ta	= 0;
		vc_ptr->abr_parms->er_ta	= 0;
		vc_ptr->abr_parms->er		= 0;
		vc_ptr->abr_parms->er_calculated	= OPC_FALSE;
		vc_ptr->abr_parms->NI_TA	= 0;
		vc_ptr->abr_parms->time_to_send	= 0;
		vc_ptr->abr_parms->vc_active	= OPC_FALSE;
		vc_ptr->abr_parms->slot_credit	= 0.0;
		}
	else
		{
		ams_tm_error ("Attempting to initialize ABR parameters for a NIL VC", OPC_NIL, OPC_NIL);
		}

	FOUT;
	}

ATMC_EXPORT void
ams_tm_set_efci_indicator (Packet* atm_cell_pkptr, OmsT_Qm_Queue_Info* qinfo_ptr)
	{
	AtmT_Cell_Header_Fields*   atm_cell_pk_fd_ptr;
	int AAL5_frame_info;
	
	int q_index;
	OmsT_Qm_Queue_Pool *pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration *qconfig_ptr = OPC_NIL;
	
	/** This function compares the cell buffer size	**/
	/** with the EFCI threshold and sets the EFCI	**/
	/** bit if the threshold has been exceeded		**/
	FIN (ams_tm_set_efci_indicator (atm_cell_pkptr, qinfo_ptr));

	/* Get the index of the queue                    */
	pool_ptr = qinfo_ptr->parent_queue_pool_ptr;
	q_index = qinfo_ptr->queue_index;
	
	/* Cache the queue config ptr */
	if (pool_ptr->attributes_ptr->pool_type != AtmT_Per_VC_Pool)
		qconfig_ptr = (AtmT_Queue_Configuration *) 
			pool_ptr->attributes_ptr->queue_configuration [q_index];
	else
		qconfig_ptr = (AtmT_Queue_Configuration *) 
			pool_ptr->attributes_ptr->queue_configuration [0];
	
	/* Compare the buffer size with the EFCI threshold	 */
	if (ams_qm_get_cur_bufsize (qinfo_ptr) > qconfig_ptr->efci_thres)
		{
   		/* Obtain the header fields information.	*/
		op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_pk_fd_ptr);
		
		/* Set the EFCI bit in the cell. Preserve AAL5 		*/
		/* frame information for EPD/PPD. 					*/
		AAL5_frame_info = AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(atm_cell_pk_fd_ptr->PT);
	    atm_cell_pk_fd_ptr->PT |= AMSC_EFCI_SET;
		atm_cell_pk_fd_ptr->PT |= AAL5_frame_info;
		}
	else
		{
		/* There is no need to do anything to the PT value since*/
		/* the default implies that it is unset */
		}

	FOUT;
	}

ATMC_EXPORT void
ams_tm_abr_parms_print (AtmT_VC_Desc* vc_ptr)
	{
	/** This function prints the ABR parameters	**/
	/** specified within a VC					**/
	FIN (ams_tm_abr_parms_print ());


	/* Print all the ABR parameters if the pointer	*/
	/* is not set to NIL							*/
	if (vc_ptr->abr_parms != OPC_NIL)
		{
		printf ("ACR %f\n", vc_ptr->abr_parms->acr);
		printf ("ICR %f\n", vc_ptr->abr_parms->icr);
		printf ("Count %d\n", vc_ptr->abr_parms->count);
		printf ("CI_VC %d\n", vc_ptr->abr_parms->CI_VC);
		printf ("CI_TA %d\n", vc_ptr->abr_parms->CI_TA);
		printf ("CI %d\n", vc_ptr->abr_parms->CI);
		printf ("Unack %d\n", vc_ptr->abr_parms->unack);
		printf ("last RM %f\n", vc_ptr->abr_parms->last_RM);
		printf ("Turnaround %d\n", vc_ptr->abr_parms->turn_around);
		printf ("First turn %d\n", vc_ptr->abr_parms->first_turn);
		printf ("CCR TA %f\n", vc_ptr->abr_parms->ccr_ta);
		printf ("MCR TA %f\n", vc_ptr->abr_parms->mcr_ta);
		printf ("ER TA %f\n", vc_ptr->abr_parms->er_ta);
		printf ("NI TA %d\n", vc_ptr->abr_parms->NI_TA);
		printf ("Time to Send %f\n", vc_ptr->abr_parms->time_to_send);
		}
	else
		{
		printf ("ABR parameter pointer is NIL\n");
		printf ("The parameters may not have been initialized\n");
		}

	FOUT;
	}




















