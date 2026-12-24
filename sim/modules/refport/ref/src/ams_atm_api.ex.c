/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_api.ex.c (42602 bytes, 1144 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Application Programmer's Interface to the OPNET ATM Layer.   	*/
/* The APIs in this package can be used to by an application to		*/
/* create, destroy and send packets through an ATM Virtual Circuit.	*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*     by OPNET Technologies Inc.		*/
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/***** Includes *****/
#include "opnet.h"
#include <stdarg.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <oms_pr.h>
#include <oms_tan.h>

static void		ams_atm_api_warn  (const char* msg_str1);		
static void		ams_atm_api_error (const char* msg_str1, const char* msg_str2);		


ATMC_EXPORT void
ams_atm_conn_client_register (AtmT_Connection_Handle atm_conn_handle, AmsT_Neighbor_Data* nbr_data_ptr)
    {
    AmsT_Neighbor_Desc*		neighbor_desc_ptr;
    Objid					apl_to_cc_strm_id = OPC_OBJID_INVALID;
    Objid					cc_to_apl_strm_id = OPC_OBJID_INVALID;

    /** This procedure will create an interface handle that any	client	**/
    /** that wants to access ATM services will use.						**/
    FIN (ams_atm_conn_client_register (AmsT_Neighbor_Data* nbr_data_ptr));

    /* The connection handle stores information required for processing	*/
    /* the connection setup/teardown requests and the connection data.	*/

    /* Task 2: Get the ID (module) of the call control layer connected	*/
    /* to this client node that is registering. This information is		*/
    /* available in the neighbor data.									*/
    if (atm_conn_handle->call_control_mod_id == OPC_OBJID_INVALID)
		{
		if (nbr_data_ptr != OPC_NIL)
			{
	    	neighbor_desc_ptr = ams_neighbor_desc_get_from_mtype (nbr_data_ptr, AMSC_MTYPE_CALL_CONTROL);
	    
	    	/* Set the CALL CONTROL's module id in the connection handle */
	    	atm_conn_handle->call_control_mod_id = neighbor_desc_ptr->module_objid;
	    	}
		else
			{
	    	/* This is an error condition.The call control object ID is	*/
	    	/* still NIL while no neighbor data has been passed in		*/
	    	ams_atm_api_error ("Error in function client_register",
				"Call Control Module could not be located");
	    	}
		}

    /* Set the application module id, available in the neighbor data.	*/
    atm_conn_handle->apl_mod_id = nbr_data_ptr->local_objid;

    /* We should also store the streams indices for data transfer.		*/
    /* We can be sure that there is a stream connection between the APL	*/
    /* and call control, as the neighbor notification goes through only	*/
    /* if there is a connecting stream.					*/
    if (atm_conn_handle->apl_mod_id != atm_conn_handle->call_control_mod_id)
		{
		/* Call control is not the source of traffic.		*/
		apl_to_cc_strm_id = op_topo_connect (
			atm_conn_handle->apl_mod_id, atm_conn_handle->call_control_mod_id, 
			OPC_OBJTYPE_STRM, 0);

		op_ima_obj_attr_get (apl_to_cc_strm_id, "src stream", 
			&(atm_conn_handle->from_apl_to_cc_stream_index));

		cc_to_apl_strm_id = op_topo_connect (
			atm_conn_handle->call_control_mod_id, atm_conn_handle->apl_mod_id,
			OPC_OBJTYPE_STRM, 0);

		op_ima_obj_attr_get (cc_to_apl_strm_id, "src stream", 
			&(atm_conn_handle->from_cc_to_apl_stream_index));
		}
    else
		{
		/* Call control is the source of traffic.  However, there is no invalid		*/
		/* stream constant, so this condition will be noted just by the	equality of	*/
		/* atm_conn_handle->apl_mod_id and atm_conn_handle->call_control_mod_id		*/
		}
	

	/* Set the registration status to true */
	ams_atm_conn_param_set (atm_conn_handle, AMSC_CONN_PARAM_CLIENT_REG_STATUS, OPC_TRUE);

    /* Return the connection handle	*/
    FOUT;
    }

ATMC_EXPORT Boolean
ams_atm_conn_client_register_status_check (AtmT_Connection_Handle conn_handle)
	{
	Boolean reg_status = OPC_FALSE;
	
	/** Sets the client registration flag	**/
	FIN (ams_atm_conn_client_register_status_check (AtmT_Connection_Handle conn_handle));
	
	/* Get the registration status */	
	ams_atm_conn_param_get (conn_handle, 
		AMSC_CONN_PARAM_CLIENT_REG_STATUS, &reg_status);
	
	if (reg_status)
		{FRET (OPC_TRUE);}
	else
		{FRET (OPC_FALSE);}
	}

ATMC_EXPORT AtmT_Connection_Handle
ams_atm_conn_handle_create (AmsT_Neighbor_Data* nbr_data_ptr)
    {
    AtmT_Connection_Handle	atm_conn_handle = OPC_NIL;
    AmsT_Neighbor_Desc*	neighbor_desc_ptr = OPC_NIL;
    Objid			my_objid;
    char			my_model_name [256];

    /** This procedure allocates memory to store the connection info	**/
    /** and returns a handle to the block of memory.					**/
    FIN (ams_atm_conn_handle_create (void));

    /* Task 1: Allocate memory for the connection handle				*/
    /* and make sure that the allocation was successful					*/
    atm_conn_handle = (AtmT_Connection_Handle) op_prg_mem_alloc (sizeof (AtmT_Conn_Info));
    if (atm_conn_handle == OPC_NIL)
		{
		ams_atm_api_error ("In function ams_atm_conn_handle_create",
			"Unable to create a connection handle");
		}

    /*Initialize all the object IDs to invalid values as the default	*/
    /* value will be zero which is a valid object ID.					*/
    atm_conn_handle->apl_mod_id				= OPC_OBJID_INVALID;
    atm_conn_handle->call_control_mod_id	= OPC_OBJID_INVALID;
	atm_conn_handle->svcc_connection		= OPC_FALSE;
	
	/* Initialize stream indices between Call Control and Application. */
	atm_conn_handle->from_cc_to_apl_stream_index = AMSC_ATM_STRM_UNSET; 
	atm_conn_handle->from_apl_to_cc_stream_index = AMSC_ATM_STRM_UNSET; 
	
	/* Initialize the VPI value to be 0. A different value will be set	*/
	/* later on if the request is made for a specific VPI/VCI value		*/
	atm_conn_handle->vpi_value 				= 0;		
	atm_conn_handle->vci_value 				= AMSC_ATM_VCI_UNSET;		

    /* Initialize the SPVX deletion time to negative infinity.  If PVC or SPVP		*/
    /* connection, will be set to deletion time by at setup time.			*/
    atm_conn_handle->spvx_deletion_time		= OPC_DBL_NEG_INFINITY;

    /* Initialize the ingress and egress parameters if the connection	*/
	strcpy (atm_conn_handle->ingress_port_name, "Unassigned");
	atm_conn_handle->ingress_vpi			= -1;
	atm_conn_handle->ingress_vci			= -1;
	strcpy (atm_conn_handle->egress_port_name, "Unassigned");
	atm_conn_handle->egress_vpi				= -1;
	atm_conn_handle->egress_vci				= -1;	

    /* Task 2: Get the ID (module) of the call control layer connected	*/
    /* to this client node that is registering. This information is		*/
    /* available in the neighbor data.									*/
    /* First check to see if this module is the call control module		*/
    my_objid = op_id_self ();
    op_ima_obj_attr_get (my_objid, "process model", my_model_name);
    if (strcmp (my_model_name, AMSC_MOD_NAME_CALL_CONTROL) != 0)
		{
		/* This module is not the call control module, so find it in the neighbor data	*/
		if (nbr_data_ptr != OPC_NIL)
	    neighbor_desc_ptr = ams_neighbor_desc_get_from_mtype (nbr_data_ptr, AMSC_MTYPE_CALL_CONTROL);

		if (neighbor_desc_ptr != OPC_NIL)
			{
			/* Set the CALL CONTROL's module id in the connection handle.		*/
			atm_conn_handle->call_control_mod_id = neighbor_desc_ptr->module_objid;
			}
		else
			atm_conn_handle->call_control_mod_id = OPC_OBJID_INVALID;
		}
    else
		{
		/* This module is the call control module, so set up the connection	*/
		/* handle appropriately						*/
		atm_conn_handle->call_control_mod_id = my_objid;
		}

	/* Set the client registration flag to FALSE */
	atm_conn_handle->client_reg_status = OPC_FALSE;
	
    FRET (atm_conn_handle);
    }

ATMC_EXPORT void
ams_atm_conn_handle_destroy (AtmT_Connection_Handle atm_conn_handle)
	{
	/** This procedure de-allocates memory used for connection handle	**/
	FIN (ams_atm_conn_handle_destroy (atm_conn_handle))

	/* Change the status of the connection to released					*/
	if (atm_conn_handle != AMSC_CONN_HANDLE_NIL)
		{
		atm_conn_handle->conn_status = AtmC_Conn_Status_Release;

        /* Free memory if it has been allocated for statistic */
		/* handles. This is allocated by ams_atm_layer process*/
		if (atm_conn_handle->conn_stat_handles_ptr != OPC_NIL)
			op_prg_mem_free (atm_conn_handle->conn_stat_handles_ptr);
		
		/* Destroy the traffic contract if set. */
		if (atm_conn_handle->traffic_contract_ptr != OPC_NIL)
			ams_traffic_contract_destroy (atm_conn_handle->traffic_contract_ptr);

		/* Destroy the QoS Parms				*/
		if (atm_conn_handle->qos_params_ptr != OPC_NIL)
			ams_qos_parms_destroy (atm_conn_handle->qos_params_ptr);

		/* Free memory if it has been allocated to characteristics 	*/
		/* description pointers. This is allocated by ams_atm_call_control 	*/
		if (atm_conn_handle->in_char_desc_ptr != OPC_NIL)
			ams_ip_characteristics_destroy (atm_conn_handle->in_char_desc_ptr);

		if (atm_conn_handle->out_char_desc_ptr != OPC_NIL)
			ams_ip_characteristics_destroy (atm_conn_handle->out_char_desc_ptr);
		
		if (atm_conn_handle->calling_party_node_id != OPC_NIL)
            op_prg_mem_free (atm_conn_handle->calling_party_node_id);

        if (atm_conn_handle->called_party_node_id != OPC_NIL)
            op_prg_mem_free (atm_conn_handle->called_party_node_id);
		
		op_prg_mem_free (atm_conn_handle);
		}

	FOUT;
	}

ATMC_EXPORT	void							
ams_atm_conn_on_subinterface_create  (AtmT_Connection_Handle atm_conn_handle, int dest_addr, int dest_sap, int remote_minor_port,
    int src_addr, int local_minor_port, int aal_type, int qos_class, Ici* aal_params_iciptr, 
    AmsT_Traf_Contract* traffic_contract_ptr, AmsT_QoS_Parms* qos_params_ptr,
    int sscop_status)
    {
    Ici*	if_iciptr = OPC_NIL;
    double	current_time;

    /** This procedure sets all the relavant information in the			**/
    /** connection handle and issues a SETUP request to SIG LAYER		**/
    FIN (ams_atm_connection_on_subinterface_create (atm_conn_handle, dest_addr, ...));

	/* Store the current simulation time into a local variable.			*/
	current_time = op_sim_time ();
	
    /* Set the connection status to call proceeding.					*/
    atm_conn_handle->conn_status = AtmC_Conn_Status_Call_Proc;

    /* Set the connection specific information in the connection handle	*/
    atm_conn_handle->called_party_address		= dest_addr;
	atm_conn_handle->remote_minor_port			= remote_minor_port;
    atm_conn_handle->calling_party_address		= src_addr;
    atm_conn_handle->local_minor_port			= local_minor_port;
    atm_conn_handle->called_party_sap			= dest_sap;

    /* AAL specific information											*/
    atm_conn_handle->aal_type				= aal_type;
    atm_conn_handle->aal_params_iciptr		= aal_params_iciptr;
    atm_conn_handle->sscop_status			= sscop_status;

    /* QoS and Traffic contract information.							*/
    atm_conn_handle->qos_class				= qos_class;
    atm_conn_handle->qos_params_ptr			= qos_params_ptr;
    atm_conn_handle->traffic_contract_ptr	= traffic_contract_ptr;

    /* Set the call start time											*/
    atm_conn_handle->call_start_time		= current_time;

    /* Initialize connection-based stat handles group data structure    */
    atm_conn_handle->conn_stat_handles_ptr 	= OPC_NIL;

    /* Now that all the information have been copied into the connection*/
    /* handle, issue an remote interrupt to the call control process.	*/
    /* The call control is the actual interface between the APL, AAL	*/
    /* and the signaling layers. The connection handle will be used as	*/
    /* a common messaging unit between these layers.					*/
    if_iciptr = op_ici_create (AMSC_CONN_ICI);
    if (if_iciptr == OPC_NIL ||
		op_ici_attr_set (if_iciptr, "primitive", AMSC_SETUP_Req) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_api_error ("In function ams_atm_conn_create",
			"Unable to create/initialize interface ICI for ATM.");
		}

    op_ici_install (if_iciptr);
    op_intrpt_schedule_remote (current_time, AMSC_INTERFACE_SIGNAL, 
		atm_conn_handle->call_control_mod_id);

    FOUT;
    }

ATMC_EXPORT	void							
ams_atm_control_conn_create  (AtmT_Connection_Handle atm_conn_handle, 
    int vpi, int vci, int aal_type, int port,
    int sscop_status)
	{
	Ici*	if_iciptr = OPC_NIL;
	double	current_time;
	AtmT_Call_Desc*	call_desc_ptr 	= OPC_NIL;
	AtmT_ATM_State* atm_state_ptr	= OPC_NIL;
	AtmT_Port_Desc*	pdesc_ptr		= OPC_NIL;

	/** This procedure sets all the relavant information in the			**/
	/** connection handle and issues a SETUP request to SIG LAYER		**/
	FIN (ams_atm_control_conn_create (atm_conn_handle, dest_addr, ...))

	/* Store the current simulation time into a local variable.			*/
	current_time = op_sim_time ();
	
	/* Set the connection status to Established and the dest addr		*/
	atm_conn_handle->conn_status			= AtmC_Conn_Status_Established;
	atm_conn_handle->called_party_address	= AMSC_ATM_DEST_NEIGHBOR;

	/* Set the connection specific information in the connection handle	*/
	atm_conn_handle->vc_handle_ptr = op_ici_create ("ams_atm_handle");
	
	/* Find the traffic contract and the QoS parameters of the control	*/
	/* channels. This is available from that atm state information		*/
	if ((atm_conn_handle->apl_mod_id != OPC_OBJID_NULL) &&
		(vpi == AMSC_ATM_SIGVP_VPI))
		{
		/* Get the state information pertaining to this stack			*/	
		atm_state_ptr = ams_atm_state_info_get (atm_conn_handle->apl_mod_id);
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port];
		
		/* Get the traffic contract and set it in the connection handle	*/
		atm_conn_handle->traffic_contract_ptr	= pdesc_ptr->sigc_traf_con_ptr;
		}
	else
		{
		/* Either there is no valid application or an attempt is being	*/
		/* made to create a control channel connection on a non 0 VPI	*/
		ams_atm_api_error ("In function ams_atm_control_conn_create",
							"Attempting to create connection on Non-Zero VPI");
		}

	/* Create a call desciption for this call.							*/
	call_desc_ptr = ams_atm_call_desc_create ();

	/* Set the VPI, VCI and to_dest_port values in the call descriptor.	*/
	call_desc_ptr->dest_atm_addr	= atm_conn_handle->called_party_address;
	call_desc_ptr->to_dest_vpi		= atm_conn_handle->vpi_value = vpi;
	call_desc_ptr->to_dest_vci		= atm_conn_handle->vci_value = vci;
	call_desc_ptr->to_dest_port		= atm_conn_handle->port_value = port;

	/* Set the call descriptor in the vc handle							*/
	op_ici_attr_set (atm_conn_handle->vc_handle_ptr, "call desc pointer", 
					 call_desc_ptr);

	/* AAL specific information											*/
	atm_conn_handle->aal_type				= aal_type;
	atm_conn_handle->sscop_status			= sscop_status;

	/* The QoS class and the traffic contract for the well known		*/
	/* circuits are all predefined and setup during the initialization	*/
	/* of the port buffers of the switch process.						*/

	/* Set the call start time                                          */
	atm_conn_handle->call_start_time        = current_time;

	/* The Call Control process has to notified about this connection.	*/
	/* The Call Control will issue a request to the AAL to create a		*/
	/* AAL connection process to provide the CPS functionalities for	*/
	/* this circuit.													*/
	if_iciptr = op_ici_create (AMSC_CONN_ICI);
	if (if_iciptr == OPC_NIL ||
		op_ici_attr_set (if_iciptr, "primitive", AMSC_AA_ESTAB_Req) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_api_error ("In function ams_atm_aal_conn_create",
							"Unable to create/initialize interface ICI for ATM.");
		}

	op_ici_install (if_iciptr);
	op_intrpt_schedule_remote (current_time, AMSC_INTERFACE_SIGNAL, 
								atm_conn_handle->call_control_mod_id);

	FOUT;
	}

ATMC_EXPORT	void							
ams_atm_conn_data_send (AtmT_Connection_Handle atm_conn_handle, 
						Packet* pkptr)
	{
	Ici*	if_iciptr = OPC_NIL;
	
	/** This procedure sets all the relavant information in the			**/
	/** connection handle and issues a SETUP request to SIG LAYER		**/
	/** This procedure MUST NOT be called from the call_control	module!	**/
	FIN (ams_atm_conn_data_send (AtmT_Conn_Handle atm_conn_handle, Packet* pkptr))

	/* Create an ICI. Set the connection handle and the primitive in it */
	/* and forward it to the call control module						*/
	if (atm_conn_handle->conn_iciptr == OPC_NIL)
		{
		/* Create a connection ICI that will be used for all data xfers	*/
		/* on this connection.											*/
		if_iciptr = op_ici_create (AMSC_CONN_ICI);
		if (if_iciptr == OPC_NIL ||
			op_ici_attr_set (if_iciptr, "primitive", AMSC_AA_DATA_Req) == OPC_COMPCODE_FAILURE ||
			op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_api_error ("In function ams_atm_conn_data_send",
							"Unable to create/initialize interface ICI for ATM.");
			}

		/* Store this ICI in the connection handle.						*/
		atm_conn_handle->conn_iciptr = if_iciptr;
		}	

	op_ici_install (atm_conn_handle->conn_iciptr);

	if (atm_conn_handle->apl_mod_id != atm_conn_handle->call_control_mod_id)
	    {
	    /* Only send the packet if call_control module is not the source	*/
	    op_pk_send (pkptr, atm_conn_handle->from_apl_to_cc_stream_index);
	    }
	else
		{
		/* dhm: Log error	*/
		}

	FOUT;
	}

ATMC_EXPORT void
ams_atm_conn_data_send_delayed (AtmT_Connection_Handle atm_conn_handle,
                        Packet* pkptr, double delay)
    {
    Ici*    if_iciptr = OPC_NIL;
   
    /** This procedure sets all the relavant information in the         **/
    /** connection handle and issues a SETUP request to SIG LAYER       **/
    FIN (ams_atm_conn_data_send_delayed (AtmT_Conn_Handle atm_conn_handle, Packet* pkptr))
 
    /* Create an ICI. Set the connection handle and the primitive in it */
    /* an forward it to the call control module                         */
    if (atm_conn_handle->conn_iciptr == OPC_NIL)
        {
        /* Create a connection ICI that will be used for all data xfers */
        /* on this connection.                                          */
        if_iciptr = op_ici_create (AMSC_CONN_ICI);
        if (if_iciptr == OPC_NIL ||
            op_ici_attr_set (if_iciptr, "primitive", AMSC_AA_DATA_Req) == OPC_COMPCODE_FAILURE ||
            op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
            {
            ams_atm_api_error ("In function ams_atm_conn_data_send_delayed",
                            "Unable to create/initialize interface ICI for ATM.");
            }
 
        /* Store this ICI in the connection handle.                     */
        atm_conn_handle->conn_iciptr = if_iciptr;
        }
 
    op_ici_install (atm_conn_handle->conn_iciptr);

    if (atm_conn_handle->apl_mod_id != atm_conn_handle->call_control_mod_id)
		{
		/* Only send the packet if call_control module is not the source	*/
		op_pk_send_delayed (pkptr, atm_conn_handle->from_apl_to_cc_stream_index, delay);
		}
    else
		{
		/* dhm: Log error	*/
		}
 
    FOUT;
    }

ATMC_EXPORT void
ams_atm_conn_teardown (AtmT_Connection_Handle atm_conn_handle)
	{
	/** Procedure to indicate Call Control that the connection is to be	**/
	/* torn down														**/
	FIN (ams_atm_conn_teardown (AtmT_Connection_Handle atm_conn_handle))

	ams_atm_cc_notify (atm_conn_handle, AMSC_RELEASE_Req);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_cc_notify (AtmT_Connection_Handle atm_conn_handle, int primitive)
	{
	Ici* if_iciptr = OPC_NIL;

	/** This procedure will be used by the signaling module to indicate	**/
	/** or confirm connection establishment to the application.			**/
	FIN (ams_atm_cc_notify (AtmT_Connection_Handle atm_conn_handle, int primitive));

	/* Create an ICI. Set the connection handle and the primitive in it */
	/* an forward it to the call control module							*/
	if_iciptr = op_ici_create (AMSC_CONN_ICI);
	if (if_iciptr == OPC_NIL ||
		op_ici_attr_set (if_iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_api_error ("In function ams_atm_cc_notify",
							"Unable to create/initialize interface ICI for ATM.");
		}

	op_ici_install (if_iciptr);
	op_intrpt_schedule_remote (op_sim_time (), AMSC_INTERFACE_SIGNAL, 
								atm_conn_handle->call_control_mod_id);

	FOUT;
	}

ATMC_EXPORT Compcode
ams_atm_conn_param_get (AtmT_Connection_Handle atm_conn_handle,
    int parameter, void* value_ptr)
    {
    char		msg_str1 [128];	
    int*		int_value_ptr;
    double*		dbl_value_ptr;
    Ici**		ici_pptr;
	Boolean* 	bool_value_ptr;
    AmsT_QoS_Parms**		 			qos_params_pptr;
    AmsT_Traf_Contract**	 			traf_contract_pptr;
    AtmT_Conn_Stat_Handles** 			conn_stat_handle_pptr;
	AmsT_Traf_Characteristic_Desc**		in_char_desc_pptr;
	AmsT_Traf_Characteristic_Desc**		out_char_desc_pptr;


    /** This procedure will return the current value of the requested	**/
    /** connection parameter. The different possible connection params	**/
    /** are catalogued in the header file ams_atm_api.h					**/
    FIN (ams_atm_conn_param_get (atm_conn_handle, parameter, return_value_ptr))

	/* Check if the parameter that is being queried falls within the 	*/
	/* list of available parameters.									*/
	if (parameter < AMSC_CONN_PARAM_MIN_VALUE ||
	    parameter > AMSC_CONN_PARAM_MAX_VALUE)
	    {
	    /* Return a failure code and print out an appropriate message	*/
	    sprintf (msg_str1, 
			"No parameter \"%d\" maintained in connection handle", parameter);

	    /* Issue the warning. This message will printed on the stdout	*/
	    ams_atm_api_warn (msg_str1);

	    /* Return a failure code.										*/	
	    FRET (OPC_COMPCODE_FAILURE);
	    }
	else if (value_ptr == OPC_NIL ||
	    atm_conn_handle == OPC_NIL)
	    {
	    /* Return a failure code.										*/
	    FRET (OPC_COMPCODE_FAILURE);
	    }

    /* We have a parameter value that falls within the range of stored	*/
    /* parameters and a value ptr that is not NULL.						*/
    switch (parameter)
		{
		case AMSC_CONN_PARAM_CALLING_PARTY_ADDR:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->calling_party_address;
			break;

		case AMSC_CONN_PARAM_LOCAL_MINOR_PORT:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->local_minor_port;
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_ADDR:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->called_party_address;
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_SAP:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->called_party_sap;
			break;

		case AMSC_CONN_PARAM_REMOTE_MINOR_PORT:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->remote_minor_port;
			break;

		case AMSC_CONN_PARAM_QOS_CLASS:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->qos_class;
			break;

		case AMSC_CONN_PARAM_AAL_TYPE:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->aal_type;
			break;

		case AMSC_CONN_PARAM_SSCOP_STATUS:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->sscop_status;
			break;

		case AMSC_CONN_PARAM_CONN_STATUS:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->conn_status;
			break;
				
		case AMSC_CONN_PARAM_CONN_TYPE:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->conn_type;
			break;
				
		case AMSC_CONN_PARAM_VPI_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->vpi_value;
			break;

		case AMSC_CONN_PARAM_VCI_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->vci_value;
			break;
				
		case AMSC_CONN_PARAM_PORT_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->port_value;
			break;

		case AMSC_CONN_PARAM_QOS_PARAMS_PTR:
			/* Cast return pointer to the data type of this parameter 	*/
			qos_params_pptr 	= (AmsT_QoS_Parms**) value_ptr;	
			*qos_params_pptr	= atm_conn_handle->qos_params_ptr;
			break;

		case AMSC_CONN_PARAM_TRAF_CONTRACT_PTR:
			/* Cast return pointer to the data type of this parameter 	*/
			traf_contract_pptr	= (AmsT_Traf_Contract**) value_ptr;	
			*traf_contract_pptr	= atm_conn_handle->traffic_contract_ptr;
			break;

		case AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR:
			/* Cast the return pointer to the required data type		*/
			ici_pptr				= (Ici**) value_ptr;
			*ici_pptr				= atm_conn_handle->aal_handle_ptr;
			break;

		case AMSC_CONN_PARAM_AAL_PARAMS_ICIPTR:
			/* Cast the return pointer to the required data type		*/
			ici_pptr				= (Ici**) value_ptr;
			*ici_pptr				= atm_conn_handle->aal_params_iciptr;
			break;

		case AMSC_CONN_PARAM_VC_HANDLE_ICIPTR:
			/* Cast the return pointer to the required data type		*/
			ici_pptr				= (Ici**) value_ptr;
			*ici_pptr				= atm_conn_handle->vc_handle_ptr;
			break;
			
		case AMSC_CONN_INFO_CC_TO_APL_STRM:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->from_cc_to_apl_stream_index;
			break;
			
		case AMSC_CONN_INFO_APL_OBJID:
			/* Cast return pointer to the data type of this parameter 	*/
			int_value_ptr  = (int*) value_ptr;
			*int_value_ptr = atm_conn_handle->apl_mod_id;
			break;

		case AMSC_CONN_INFO_APL_LAYER_HANDLE:
			/* Cast return pointer to the data type of this parameter 	*/
			ici_pptr				= (Ici**) value_ptr;
			*ici_pptr				= atm_conn_handle->apl_layer_handle_ptr;
			break;

		case AMSC_CONN_INFO_CALL_START_TIME:
			/* Cast return pointer to the data type of this parameter 	*/
			dbl_value_ptr  = (double*) value_ptr;
			*dbl_value_ptr = atm_conn_handle->call_start_time;
			break;

		case AMSC_CONN_PARAM_STAT_HANDLES:
			/* Cast return pointer to the data type of this parameter 	*/
			conn_stat_handle_pptr  = (AtmT_Conn_Stat_Handles **) value_ptr;
			*conn_stat_handle_pptr = atm_conn_handle->conn_stat_handles_ptr;
			break;

		case AMSC_CONN_INFO_SPVX_DEL_TIME:
			/* Cast return pointer to the data type of this parameter 	*/
			dbl_value_ptr  = (double*) value_ptr;
			*dbl_value_ptr = atm_conn_handle->spvx_deletion_time;
			break;

		case AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID:
			/* Cast return pointer to the data type of this parameter	*/
			int_value_ptr	= (Objid *) value_ptr;
			*int_value_ptr  = atm_conn_handle->src_node_objid;
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID:
			/* Cast return pointer to the data type of this parameter	*/
			int_value_ptr	= (Objid *) value_ptr;
			*int_value_ptr  = atm_conn_handle->dest_node_objid;
			break;		

		case AMSC_CONN_PARAM_CLIENT_REG_STATUS:
			/* Cast return pointer to data type of this parameter */
			bool_value_ptr  = (Boolean *) value_ptr;
			*bool_value_ptr = atm_conn_handle->client_reg_status;
			break;
		
		case AMSC_CONN_PARAM_IN_CHAR_DESC_PTR:
	    /* Cast return pointer to the data type of this parameter 	*/
	    in_char_desc_pptr	= (AmsT_Traf_Characteristic_Desc**) value_ptr;	
	    *in_char_desc_pptr	= atm_conn_handle->in_char_desc_ptr;
	    break;

	case AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR:
	    /* Cast return pointer to the data type of this parameter 	*/
	    out_char_desc_pptr	= (AmsT_Traf_Characteristic_Desc**) value_ptr;	
	    *out_char_desc_pptr	= atm_conn_handle->out_char_desc_ptr;
	    break;
		}

    FRET (OPC_COMPCODE_SUCCESS);
    }
	

ATMC_EXPORT Compcode
ams_atm_conn_param_set (AtmT_Connection_Handle atm_conn_handle,
    int parameter, ...)
    {
    char	msg_str1 [128];	
    va_list	arg_list;
	
    /** This procedure will return the current value of the requested	**/
    /** connection parameter. The different possible connection params	**/
    /** are catalogued in the header file ams_atm_api.h					**/
    FIN (ams_atm_conn_param_set (atm_conn_handle, parameter, ...)) 

	/* Check if the parameter that is being queried falls within the 	*/
	/* list of available parameters.									*/
	if (parameter < AMSC_CONN_PARAM_MIN_VALUE ||
	    parameter > AMSC_CONN_PARAM_MAX_VALUE)
	    {
	    /* Return a failure code and print out an appropriate message	*/
	    sprintf (msg_str1, 
		"No parameter \"%d\" maintained in connection handle", parameter);

	    /* Issue the warning. This message will printed on the stdout	*/
	    ams_atm_api_warn (msg_str1);

	    /* Return a failure code.										*/	
	    FRET (OPC_COMPCODE_FAILURE);
	    }

    /* Initialize the list of arguments. Though a list arguments may	*/
    /* not always be passed this approach will help us identify the		*/
    /* data type of the parameters and appropriately cast it.			*/
    va_start (arg_list, parameter);

    /* get the value that will be set in the connection handle			*/
    switch (parameter)
		{
		case AMSC_CONN_PARAM_CONN_STATUS:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->conn_status = (AtmT_Conn_Status)va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_CONN_TYPE:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->conn_type = (AtmT_Conn_Type)va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_CALLING_PARTY_ADDR:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->calling_party_address = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_LOCAL_MINOR_PORT:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->local_minor_port = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_ADDR:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->called_party_address = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_SAP:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->called_party_sap = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_REMOTE_MINOR_PORT:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->remote_minor_port = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_PORT_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->port_value = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_VCI_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->vci_value = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_VPI_VALUE:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->vpi_value = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_QOS_CLASS:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->qos_class = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_AAL_TYPE:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->aal_type = va_arg (arg_list, int);
			break;

		case AMSC_CONN_PARAM_AAL_PARAMS_ICIPTR:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->aal_params_iciptr = va_arg (arg_list, Ici*);
			break;

		case AMSC_CONN_PARAM_QOS_PARAMS_PTR:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->qos_params_ptr = va_arg (arg_list, AmsT_QoS_Parms*);
			break;

		case AMSC_CONN_PARAM_TRAF_CONTRACT_PTR:
			/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->traffic_contract_ptr = va_arg (arg_list, AmsT_Traf_Contract*);
			break;

		case AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->aal_handle_ptr = va_arg (arg_list, Ici*);
			break;


		case AMSC_CONN_PARAM_VC_HANDLE_ICIPTR:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->vc_handle_ptr = va_arg (arg_list, Ici*);
			break;

			
		case AMSC_CONN_PARAM_SSCOP_STATUS:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->sscop_status = va_arg (arg_list, int);
			break;

		case AMSC_CONN_INFO_APL_OBJID:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->apl_mod_id	  = va_arg (arg_list, int);
			break;

		case AMSC_CONN_INFO_APL_LAYER_HANDLE:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->apl_layer_handle_ptr = va_arg (arg_list, Ici*);
			break;

		case AMSC_CONN_INFO_CALL_START_TIME:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->call_start_time = va_arg (arg_list, double);
			break;

		case AMSC_CONN_PARAM_STAT_HANDLES:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->conn_stat_handles_ptr = 
			va_arg (arg_list, AtmT_Conn_Stat_Handles*);
			break;

		case AMSC_CONN_INFO_SPVX_DEL_TIME:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->spvx_deletion_time = va_arg (arg_list, double);
			break;

		case AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID:
			/* Cast the argument to the data type of this parameter		*/
			/* Set the node objid of the calling party					*/
			atm_conn_handle->src_node_objid = va_arg (arg_list, Objid);
			break;

		case AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID:
			/* Cast the argument to the data type of this parameter		*/
			/* Set the node objid of the called party					*/
			atm_conn_handle->dest_node_objid = va_arg (arg_list, Objid);
			break;

		case AMSC_CONN_PARAM_CLIENT_REG_STATUS:
			/* Cast the argument to the data type of this parameter		*/
			atm_conn_handle->client_reg_status = va_arg (arg_list, Boolean);
			break;
		
		case AMSC_CONN_PARAM_IN_CHAR_DESC_PTR:
	    	/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->in_char_desc_ptr = va_arg (arg_list, AmsT_Traf_Characteristic_Desc*);
	    	break;

		case AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR:
	    	/* Cast return pointer to the data type of this parameter 	*/
			atm_conn_handle->out_char_desc_ptr = va_arg (arg_list, AmsT_Traf_Characteristic_Desc*);
	    	break;
		
		default:
			op_sim_end ("Attempt to set unknown connection handle parameter (ams_atm_api)",
				OPC_NIL, OPC_NIL, OPC_NIL);
			break;
		}

    FRET (OPC_COMPCODE_SUCCESS);
    }


ATMC_EXPORT void
ams_atm_conn_info_print (AtmT_Connection_Handle	atm_conn_hndl)
	{
	/** Procedure that prints out the members of the connection handle.	**/
	FIN (ams_atm_conn_info_print (atm_conn_hndl))

	/* Print to the stdout the information contained in the handle		*/
	printf ("Calling Party Address: %d \n", atm_conn_hndl->calling_party_address);
	printf ("Called  Party Address: %d \n", atm_conn_hndl->called_party_address);
	printf ("Calling Party SAP	 : %d \n", atm_conn_hndl->called_party_sap);


	/* Print ICI using op_ici_print										*/
	op_ici_print (atm_conn_hndl->aal_handle_ptr);
	op_ici_print (atm_conn_hndl->vc_handle_ptr);

	FOUT;
	}

ATMC_EXPORT List*
ams_atm_spvx_list_from_cc_get (Objid neighbor_module_objid, Objid node_objid)
	{ 
	List*						proc_record_handle_lptr;
	int							proc_record_handle_list_size;
	OmsT_Pr_Handle				oms_pr_handle;	
	List*						pvx_conn_handle_lptr;
	int							i;
	
	/** Discover the reference to the list of SPVX connection			**/
	/** handles from the call control module in this node.				**/
	/** This procedure MUST NOT be called from the call_control	module!	**/
	/** Also, as mulitple ATM stacks may be present in a node, the		**/
	/** neighbor_module_objid MUST be the objid of a valid neighbor		**/
	/** module of a call_control module.								**/
	FIN (ams_atm_spvx_list_from_cc_get (neighbor_module_objid, node_objid));

	/* Create list of call control modules in this node.  It will	*/
	/* be populated by oms_pr_process_discover.						*/
    proc_record_handle_lptr = prg_list_create ();
	
    /* First, find the call control module in this node	*/
    oms_pr_process_discover (neighbor_module_objid, proc_record_handle_lptr,
		"node objid", 	OMSC_PR_OBJID, 	node_objid,
		"protocol", 	OMSC_PR_STRING, AMSC_MOD_PROTO_CALL_CONTROL,
		OPC_NIL);

	/* As neighbor_module_objid should represent a valid neighbor of a call_control	*/
	/* module, it is an error condition to find more or less than 1 call_control	*/
	/* module from oms_pr_process_discover.											*/
	proc_record_handle_list_size = prg_list_size (proc_record_handle_lptr);
    if (proc_record_handle_list_size != 1)
		{
		char	node_hname [OMSC_HNAME_MAX_LEN];

		oms_tan_hname_get (node_objid, node_hname);
		if (proc_record_handle_list_size == 0)
			{
			ams_atm_api_error ("While trying to get SPVX list, found no call control modules in node",
				node_hname);
			}
		else
			{
			ams_atm_api_error ("While trying to get SPVX list, found more than one call control module in node",
				node_hname);
			}
		}

	/* Get handle to (single) call control module in node	*/
    oms_pr_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);

    /* Get list of SPVXs from the call control process.		*/
    oms_pr_attr_get (oms_pr_handle,
		"pvx conn handle list", OMSC_PR_POINTER, &pvx_conn_handle_lptr);

	/* Clean up.  Destroy the list, but not the elements.	*/
	for (i = 0; i < proc_record_handle_list_size; i++)
		{
		prg_list_remove (proc_record_handle_lptr, i);
		}

	prg_mem_free (proc_record_handle_lptr);

	FRET (pvx_conn_handle_lptr);
	}

ATMC_EXPORT Compcode
ams_atm_conn_handle_first_match (List* conn_handle_list_ptr, int src_addr,
	int dest_addr, int reqd_aal_type, int reqd_qos_class, int reqd_vc_objid, 
	AtmT_Connection_Handle* first_match_ptr, int* list_index_ptr)
	{
	int						index_i;
	int						list_size;
    AtmT_Connection_Handle	ith_connection_handle	= OPC_NIL;
    int						ith_dest_addr 			= OPC_INT_UNDEF;
    int						ith_src_addr			= OPC_INT_UNDEF;
    int						ith_aal_type			= OPC_INT_UNDEF;
    int						ith_qos_class			= OPC_INT_UNDEF;
	AtmT_Conn_Status		conn_status;	
	Boolean					matches_forward;
	Boolean					matches_backward;
	
    /** Finds the first connection handle in the list after position *list_index_ptr that 	**/
	/** matches the given endpoint addresses, reqd_qos_class, and reqd_aal_type.  			**/
	/** If the reqd_vc_objid has a valid object id, we will match based on given endpoints  **/
	/** and the objid id of the vc, instead of reqd_qos_class and reqd_aal_type - this      **/
	/** exception enables us to match directly traffic defined on a VC to the VC itself.    **/
	/** If a match is found, then OPC_COMPCODE_SUCCESS is returned, and the matching		**/
	/** connection is returned in *first_match_ptr, and its index in the list is returned	**/
	/** in *list_index_ptr.  Thus, if some other computation determines that the returned	**/
	/** connection is not suitable, the list can be re-searched starting from position		**/
	/** (*list_index_ptr) + 1.																**/
	/** If no match is found, then OPC_COMPCODE_FAILURE is returned.						**/

	FIN (ams_atm_conn_handle_first_match (conn_handle_list_ptr, src_addr, dest_addr,
		reqd_aal_type, reqd_qos_class, first_match_ptr, list_index_ptr));
	
	list_size = op_prg_list_size (conn_handle_list_ptr);

	/* Start searching through the list from the given index	*/
    for (index_i = *list_index_ptr; index_i < list_size; index_i++)
		{
		/* Get the ith connectoion handle from the list					*/
		ith_connection_handle = (AtmT_Connection_Handle) 
			op_prg_list_access (conn_handle_list_ptr, index_i);

		/* If the connection is being released/established, do not consider it */
		ams_atm_conn_param_get (ith_connection_handle,
			AMSC_CONN_PARAM_CONN_STATUS, &conn_status);
		
		if (conn_status != AtmC_Conn_Status_Established)
			continue;
		
		if (reqd_vc_objid != OPC_OBJID_INVALID) 
			{
			/* For traffic on VCs, match on vc_objid */
			if (reqd_vc_objid == ith_connection_handle->traffic_contract_ptr->vc_objid)
				{
				/* A match based on the objid of the VC was found */
				*first_match_ptr = ith_connection_handle;
				*list_index_ptr = index_i;
				FRET (OPC_COMPCODE_SUCCESS);
				}
			else
				{
				/* Restrict strict matching by vc_objid */
				continue;
				}
			}

		/* Obtain the calling party, called party addresses, AAL type 	*/
		/* and the QoS Class of the given connection handle				*/
		ams_atm_conn_param_get (ith_connection_handle,
			AMSC_CONN_PARAM_CALLED_PARTY_ADDR, &ith_dest_addr);
		ams_atm_conn_param_get (ith_connection_handle,
			AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &ith_src_addr);
		ams_atm_conn_param_get (ith_connection_handle,
			AMSC_CONN_PARAM_AAL_TYPE, &ith_aal_type);
		ams_atm_conn_param_get (ith_connection_handle,
			AMSC_CONN_PARAM_QOS_CLASS, &ith_qos_class);
		
		/* Compare to find if this connection handle matches the given parameters	*/
		matches_forward  = (ith_dest_addr == dest_addr) && (ith_src_addr == src_addr);
		matches_backward = (ith_dest_addr == src_addr) && (ith_src_addr == dest_addr);
		
		if ((matches_forward || matches_backward) &&
			(ith_qos_class == reqd_qos_class) && 
			(ith_aal_type == reqd_aal_type))
			{
			/* A match based on aal and qos class was found */
			*first_match_ptr = ith_connection_handle;
			*list_index_ptr = index_i;
			
			FRET (OPC_COMPCODE_SUCCESS)
			}
		}	

	/* No matching connection handles, so return failure. */
    FRET (OPC_COMPCODE_FAILURE);
	}

static void
ams_atm_api_warn (const char* msg_str1)
	{
	/** Prints out an error message and ends the simulation.			**/
	FIN (ams_atm_api_warn (char* msg_str));

	/* End the simulation.	*/
	op_sim_message (msg_str1, OPC_NIL);

	FOUT;
	}

static void
ams_atm_api_error (const char* msg_str1, const char* msg_str2)
	{
	/** Prints out an error message and ends the simulation.			**/
	FIN (ams_atm_api_error (char* msg_str));

	/* End the simulation.	*/
	op_sim_end ("Simulation Terminated by the ATM Interface Package",
				msg_str1, msg_str2, OPC_NIL);

	FOUT;
	}
