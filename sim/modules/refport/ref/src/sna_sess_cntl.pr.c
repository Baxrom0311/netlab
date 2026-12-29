/* PROVENANCE: the reference's own process model sna/sna_sess_cntl.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m sna_sess_cntl -mod_dirs C:\Users\Docker\nlgen_pr
 * (51993 bytes, 1448 lines as generated; sha256 d44a11fb9bd93a6ed744d2cef1f910b0c2c63810683a90402bb472e9517c613a).
 * The installation ships this model as a .pr.m only. Manifest row: model `sna_sess_cntl` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: sna_sess_cntl.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char sna_sess_cntl_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA45 6B2AFA45 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Standard C header file for string operations.	*/
#include <string.h>
#include <math.h>
#include "oms_pr.h"
#include "oms_tan.h"
#include "oms_dt.h"
#include "sna_support.h"

/* Address assignment definitions.	*/
#include <oms_auto_addr_support.h>

/* Definitions for SNA-specific datatypes.	*/
#include "sna_tn3270_support.h"


/* Transition primatives */
/*	Code to deifne interrupt code used to schedule	*/
/*	self-interrupt for lower layer synchronization.	*/
#define	LOWER_LAYER_SYNC_CODE	-1
#define	LOWER_LAYER_SYNC		(intrpt_type == OPC_INTRPT_SELF && intrpt_code == LOWER_LAYER_SYNC_CODE)

#define LOWER_LAYER_ARRIVAL		(intrpt_type == OPC_INTRPT_STRM && intrpt_strm != instrm_from_serv)

#define	HIGHER_LAYER_ARRIVAL	(intrpt_type == OPC_INTRPT_STRM && intrpt_strm == instrm_from_serv)


/****** Data structure definitions ******/


/****** Function definitions ******/

static void			sna_sess_cntl_sv_init ();
static void			sna_sess_cntl_stats_register ();
static void			sna_sess_cntl_strm_ids_get ();
static void			sna_sess_cntl_session_open ();
static void			sna_sess_cntl_session_close (Packet* pkptr, SnaT_Ru_Pkt_Fields*	_ptr);
static void			sna_sess_cntl_pkt_forward (SnaT_Lu_Session_Record* sess_ptr, Packet* pkptr, SnaT_Ru_Type ru_type_ind, SnaT_Ru_Cmd cmd_type);
static void			sna_sess_cntl_session_pacing (Packet* ru_pkptr, SnaT_Ru_Pkt_Fields*	_ptr);
static void			sna_sess_cntl_higher_layer_pkt_arrival (Packet*	ptr);
static void			sna_sess_cntl_error (const char* msg1, const char* msg2, const char* msg3);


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
	Objid	                  		my_objid                                        ;	/* Object identifier of the surrounding module  */
	Objid	                  		node_objid                                      ;	/* Object identifier of the surrounding node.  */
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Auto-address assignment handle. Used while auto-address and  */
	                        		                                                	/* destination address selection.                               */
	Boolean	                		host_trace_active                               ;	/* Determines whether any ODB tracing is active.  */
	OmsT_Pr_Handle	         		process_record_handle                           ;	/* Process record handle (in the process registry) for this process.  */
	int	                    		host_address                                    ;	/* Subarea Address: Each NAU address consists of subarea and element address.  */
	Objid	                  		params_attr_objid                               ;
	List*	                  		lu_sess_lptr                                    ;	/* Session list contains information for all active LU sessions  */
	OmsT_Dt_Handle	         		lu_sess_dt_handle                               ;	/* A dispatch table used to manage spawned LU connections.  */
	int	                    		lu_sess_list_size                               ;	/* Session list size  */
	int	                    		instrm_from_pc                                  ;
	int	                    		outstrm_to_pc                                   ;
	int	                    		instrm_from_serv                                ;
	int	                    		outstrm_to_serv                                 ;
	int	                    		element_address                                 ;	/* Element Address.  */
	int	                    		send_session_window_size                        ;	/* Send Session Window size. Used for session pacing.  */
	int	                    		receive_session_window_size                     ;	/* Receive Session Window size. Used for session pacing.  */
	int	                    		num_active_lu                                   ;	/* Counter for total number of active LU's.  */
	Stathandle	             		num_active_lu_stathandle                        ;
	Stathandle	             		inbnd_pacing_stathandle                         ;
	Stathandle	             		outbnd_pacing_stathandle                        ;
	int	                    		my_session_id                                   ;	/* Identifier for each LU session between session control   */
	                        		                                                	/* layer and TN3270 server.                         */
	                        		                                                	/*                                                           */
	char	                   		pid_string [64]                                 ;
	} sna_sess_cntl_state;

#define my_objid                		op_sv_ptr->my_objid
#define node_objid              		op_sv_ptr->node_objid
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define host_trace_active       		op_sv_ptr->host_trace_active
#define process_record_handle   		op_sv_ptr->process_record_handle
#define host_address            		op_sv_ptr->host_address
#define params_attr_objid       		op_sv_ptr->params_attr_objid
#define lu_sess_lptr            		op_sv_ptr->lu_sess_lptr
#define lu_sess_dt_handle       		op_sv_ptr->lu_sess_dt_handle
#define lu_sess_list_size       		op_sv_ptr->lu_sess_list_size
#define instrm_from_pc          		op_sv_ptr->instrm_from_pc
#define outstrm_to_pc           		op_sv_ptr->outstrm_to_pc
#define instrm_from_serv        		op_sv_ptr->instrm_from_serv
#define outstrm_to_serv         		op_sv_ptr->outstrm_to_serv
#define element_address         		op_sv_ptr->element_address
#define send_session_window_size		op_sv_ptr->send_session_window_size
#define receive_session_window_size		op_sv_ptr->receive_session_window_size
#define num_active_lu           		op_sv_ptr->num_active_lu
#define num_active_lu_stathandle		op_sv_ptr->num_active_lu_stathandle
#define inbnd_pacing_stathandle 		op_sv_ptr->inbnd_pacing_stathandle
#define outbnd_pacing_stathandle		op_sv_ptr->outbnd_pacing_stathandle
#define my_session_id           		op_sv_ptr->my_session_id
#define pid_string              		op_sv_ptr->pid_string

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	sna_sess_cntl_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((sna_sess_cntl_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/***** Initilaization functions. ******/

static void
sna_sess_cntl_sv_init ()
	{
	/** Initilaizes the state variables associated with this model.	**/
	FIN (sna_sess_cntl_sv_init ());

	/* Object identifier of the surrounding module and node. */
	my_objid = op_id_self ();
	node_objid = op_topo_parent (my_objid);

	/* Check for an ODB trace label.					*/
	host_trace_active = op_prg_odb_ltrace_active ("sna") || op_prg_odb_ltrace_active ("sna_host");

	/* Obtain the address assigned to this node.			*/
	oms_aa_handle = oms_aa_address_handle_get ("SNA Host Addresses", "Subarea Address");

	/*	Create session list that contains LU session records.	*/
	lu_sess_lptr = op_prg_list_create ();

	/*	Initialize the list size.	*/
	lu_sess_list_size = 0;

	/* Create a dispatch table to be used to manage		*/
	/* spawned connections.								*/
	lu_sess_dt_handle = oms_dt_table_create ("SNA_SESSION_LAYER", 32);

	/*	Initialize the counter used for element address to 1 as		*/
	/*	address 0 and 1 are reserved for SSCP and PU respectively	*/
	/*	in the host. The first lu address starts from 2.			*/
	element_address = 1;
	
	/*	Initilaize the counter for total number of active LU's.	*/
	num_active_lu = 0;

	/*	Initialize the receive pacing window size.		*/
	receive_session_window_size = 0;

	/*	Initialize the session id.	*/
	my_session_id = -1;
	
    /* Create a debug/ODB tracing string.   */
    sprintf (pid_string, "sna_sess_sntl (%d)", op_pro_id (op_pro_self ()));

	FOUT;
	}

/****** Topology discovery functions	******/

static void
sna_sess_cntl_stats_register ()
	{
	/*	Register the statistcis		*/
	FIN (sna_sess_cntl_stats_register());

	/*	Register stats for number of active LU's in the node.	*/
	num_active_lu_stathandle    = op_stat_reg ("LUs in Use", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	inbnd_pacing_stathandle		= op_stat_reg ("Inbound Pacing", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	outbnd_pacing_stathandle 	= op_stat_reg ("Outbound Pacing", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	FOUT;
	}

static void
sna_sess_cntl_strm_ids_get ()
	{
	List*				proc_record_handle_list_ptr;
	int					record_handle_list_size = 0;
	OmsT_Pr_Handle		proc_record_handle;
#if 0
	Objid				path_control_objid;
#endif
	Objid				server_app_objid;
	/**	Obtain strm ids for the streams connected between 		**/
	/**	the following modules:									**/
	/**		1)	session and path control layers					**/
	/**		2)	session and server application layers			**/
	FIN (sna_sess_cntl_strm_ids_get ());

#if 0
	/*	btain the path control layer module objid, and the output stream	*/
	/*	index from session layer to path control layer module.				*/
	/* 	Obtain information about the path control layer module.				*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (my_objid, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		node_objid, 
		"protocol", 	OMSC_PR_STRING, 	"path control", 
		OPC_NIL);

	/*	Obtain the list size of the discovered processes.		*/
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size > 1)
		{
		/* 	An error should be created if there are more 		*/
		/*	than one path control layer process connected to	*/
		/*	this session layer process. 						*/
		/*	sna_sess_cntl_error ("Several path control layer processes connected.", OPC_NIL, OPC_NIL);	*/	
		}

	else if (record_handle_list_size == 1)
		{
		proc_record_handle = (OmsT_Pr_Handle) 
			op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);

		/* Obtain the module objid for the path control layer module. 			*/
		oms_pr_attr_get (proc_record_handle, "module objid", OMSC_PR_OBJID, &path_control_objid);

		/* 	Deallocate no longer needed process registry 		*/
		/*	information.										*/
		while (op_prg_list_size (proc_record_handle_list_ptr))
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_handle_list_ptr);
		}

	/*	Find the streams connected between session layer and the path control layer.	*/
	if (path_control_objid != OPC_OBJID_INVALID)
		{
		oms_tan_neighbor_streams_find (my_objid, path_control_objid, &instrm_from_pc, &outstrm_to_pc);
		}
	else
		{
		/*	sna_sess_cntl_warn ("No Path Control layer in this model.", OPC_NIL, OPC_NIL);	*/	
		}
#endif

	/*	Obtain the server application layer module objid from the model wide registry. 	*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (my_objid, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		node_objid, 
		"protocol", 	OMSC_PR_STRING, 	"sna_server", 
		OPC_NIL);

	/*	Obtain the list size of the discovered processes.	*/
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size > 1)
		{
		/* 	An error should be created if there are more 		*/
		/*	than one path control layer process connected to	*/
		/*	this session layer process. 						*/
/*		sna_sess_cntl_error ("Several server application processes connected.", OPC_NIL, OPC_NIL);		*/
		}

	else if (record_handle_list_size == 1)
		{
		proc_record_handle = (OmsT_Pr_Handle) 
			op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);

		/* Obtain the module objid for the server application layer module.	*/
		oms_pr_attr_get (proc_record_handle, "module objid", OMSC_PR_OBJID, &server_app_objid);

		/* 	Deallocate no longer needed process registry 	*/
		/*	information.									*/
		while (op_prg_list_size (proc_record_handle_list_ptr))
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_handle_list_ptr);
		}

	/*	Find the streams connected between server application and the session layer.	*/
	if (server_app_objid != OPC_OBJID_INVALID)
		{
		oms_tan_neighbor_streams_find (my_objid, server_app_objid, &instrm_from_serv, &outstrm_to_serv);
		}
	else
		{
		/*	sna_sess_cntl_warn ("No Server Application layer in this model.", OPC_NIL, OPC_NIL);	*/	
		}
	
	FOUT;
	}

static void 
sna_sess_cntl_session_open (Packet* pkptr, SnaT_Ru_Pkt_Fields*	fd_ptr)
	{
	SnaT_Lu_Session_Record*		sess_record_ptr;
	int							my_element_addr = -1;

	/**	This function creates a LU session record based on the	**/
	/**	cip session id provided by router with CIP.				**/
	/**Assigns session id, subarea and element address to the	**/
	/**	LU. Initialize all arguments in the session structure.	**/
	/**Insert it in the session list.							**/
	FIN (sna_sess_cntl_session_open (pkptr, fd_ptr));

	/*	Increment the session id.	*/
	my_session_id++;

	/*	Each logical unit has a network address. Network Address	*/
	/* 	consists of subarea and element address. The subarea 		*/
	/*	address uniqely identifies the particular subarea in 		*/
	/*	which the logical unit resides. The element address uniquly	*/
	/* 	identifies the logical unit within its subarea.				*/
	/*	Subarea address is already assigned. Assign the element 	*/
	/*	address. 													*/
	my_element_addr = element_address++;

	/*	Create a session record for the given session id.	*/
	sess_record_ptr = (SnaT_Lu_Session_Record *) op_prg_mem_alloc (sizeof (SnaT_Lu_Session_Record));
	
	/*	Initialize elements of session record.	*/
	sess_record_ptr->local_key  	= oms_dt_item_insert (lu_sess_dt_handle, sess_record_ptr);
	sess_record_ptr->remote_key 	= fd_ptr->local_key;
	sess_record_ptr->host_sess_id 	= my_session_id;
	sess_record_ptr->cip_sess_id	= fd_ptr->cip_session_id;
	sess_record_ptr->subarea_addr 	= host_address;
	sess_record_ptr->element_addr 	= my_element_addr;

#if 0
	sess_record_ptr->send_pacing_window_size	= send_session_window_size;
	sess_record_ptr->send_pacing_count			= send_session_window_size;
	sess_record_ptr->pkt_queue_lptr				= op_prg_list_create ();
	sess_record_ptr->pkt_queue_size				= 0;
	sess_record_ptr->receive_pacing_window_size	= receive_session_window_size;
	sess_record_ptr->receive_pacing_count		= 0;
#endif

	/*	Insert session record in the session list.	*/
	op_prg_list_insert (lu_sess_lptr, sess_record_ptr, OPC_QPOS_TAIL);
	
	/*	Increment the session list size.	*/
	lu_sess_list_size++;

	/*	Destroy the session open request packet.	*/
	op_pk_destroy (pkptr);

	/*	Create a "Bind" request packet in 	*/
	/*	order to enable data transmission. 	*/
	/*	Forward it to the lower layer.		*/
	sna_sess_cntl_pkt_forward (sess_record_ptr, OPC_NIL, SnaC_Ru_Req, SnaC_Cmd_Bind);
	
	FOUT;
	}

void
sna_sess_cntl_lower_layer_pkt_arrival (Packet* ru_pkptr, SnaT_Ru_Pkt_Fields* fd_ptr)
	{
#if 0
	Packet*						pacing_resp_pkptr;
	int							i;
	SnaT_Ru_Pkt_Fields*			pacing_resp_pkt_fd_ptr;
#endif
	int							pacing_ind = 0;
	SnaT_Lu_Session_Record*		sess_record_ptr;
	
	/**	Data Packet has arrived from the lower layer. Decapsulate 	**/
	/**	the packet and forward it to the higher layer. Also check 	**/
	/**	if pacing response is required. This can be done by 		**/
	/**	checking if pacing count has reached the window size. 		**/
	/**	If yes, then send pacing response.							**/
	FIN (sna_sess_cntl_lower_layer_pkt_arrival (ru_pkptr, fd_ptr));

	/*	Get pacing request indicator information from the packet.		*/
	op_pk_nfd_get (ru_pkptr, "Pacing_Ind", &pacing_ind);

	/*	Get session information from the packet.	*/
	sess_record_ptr	= (SnaT_Lu_Session_Record *) oms_dt_item_info_get (lu_sess_dt_handle, fd_ptr->remote_key);

	/*	Check if pacing response is required to be sent.	*/
	/*	This can be done by comparing the pacing count with	*/
	/* 	the session window size. 							*/

#if 0
	/*	Check if pacing request indicator is set.	*/
	if (pacing_ind == 1)
		{
		/*	Store this information in the session record.	*/
		sess_record_ptr->pacing_resp_reqd = OPC_TRUE;
		}

	/*	Increment the receive pacing counter.	*/
	sess_record_ptr->receive_pacing_count++;
	
	/*	Check if pacing response is required to be sent.	*/
	if (sess_record_ptr->receive_pacing_count == sess_record_ptr->receive_pacing_window_size)
		{
		if (sess_record_ptr->pacing_resp_reqd == OPC_TRUE)
			{
			/*	Pacing response needs to be sent. Create pacing response.	*/
			pacing_resp_pkptr = op_pk_create_fmt ("sna_ru");
			op_pk_nfd_set (pacing_resp_pkptr, "req_resp_ind", SnaC_Ru_Resp);
			op_pk_nfd_set (pacing_resp_pkptr, "Pacing_Ind", 1);

			/*	Create fields data structure that contains 	*/
			/*	information like session id, destination 	*/
			/*	subarea and element address.				*/
			pacing_resp_pkt_fd_ptr = sna_pkt_fdstruct_create ();
			pacing_resp_pkt_fd_ptr->local_key 		= sess_record_ptr->local_key;
			pacing_resp_pkt_fd_ptr->remote_key 		= sess_record_ptr->remote_key;
			pacing_resp_pkt_fd_ptr->command			= SnaC_Cmd_Undef;

			/*	Set fields data structure in the packet.	*/
			op_pk_nfd_set (pacing_resp_pkptr, "fields", pacing_resp_pkt_fd_ptr, sna_pkt_fdstruct_copy, sna_pkt_fdstruct_destroy, sizeof (SnaT_Ru_Pkt_Fields));

			/*	Send the packet to the path control layer	*/
			op_pk_send (pacing_resp_pkptr, outstrm_to_pc);

			/*	Reset pacing response required indicator.	*/
			sess_record_ptr->pacing_resp_reqd = OPC_FALSE;
			}
		}

#endif
	
	/*	Forward the packet to the higher layer.	*/
	op_pk_send (ru_pkptr, outstrm_to_serv);

	FOUT;
	}

void
sna_sess_cntl_session_pacing (Packet* ru_pkptr, SnaT_Ru_Pkt_Fields*	fd_ptr)
	{
	Packet*						ru_req_pkptr;
	Packet*						pkptr;
	SnaT_Lu_Session_Record*		sess_record_ptr;

	/**	Pacing response has been received. Check if there are any	**/
	/** packets enqueued for this session. If yes, encapsulate each	**/
	/** packet and send it to the path control layer. Also set the 	**/
	/**	pacing indicator on in the first packet.					**/
	FIN (sna_sess_cntl_session_pacing (ru_pkptr, fd_ptr));

	/*	Obtain the session record for the given session id from the session list.	*/
	sess_record_ptr = (SnaT_Lu_Session_Record *) oms_dt_item_info_get (lu_sess_dt_handle, fd_ptr->remote_key);

	/*	Pacing response has been received. Set the session	*/
	/* 	pacing count equal to the session window size.		*/
	sess_record_ptr->send_pacing_count = sess_record_ptr->send_pacing_window_size;

	/*	Check if there are any enqueued packets to be sent.	*/
	if (op_prg_list_size (sess_record_ptr->pkt_queue_lptr) > 0)
		{
		/*	Remove the packet from the list.		*/
		pkptr = (Packet *)op_prg_list_remove (sess_record_ptr->pkt_queue_lptr, OPC_LISTPOS_HEAD);

		/*	Create the packet.		*/
		ru_req_pkptr = op_pk_create_fmt ("sna_ru");
		
		/*	Set the req_resp_indicator to 0: Request packet.	*/
		op_pk_nfd_set (ru_req_pkptr, "req_resp_ind", SnaC_Ru_Req);

		/*	Set the data packet.		*/
		op_pk_nfd_set (ru_req_pkptr, "data", ru_pkptr);
		
		/*	Create fields structure that conatins information		*/
		/* 	like session id, subarea address and element address.	*/
		fd_ptr = sna_pkt_fdstruct_create ();
		fd_ptr->local_key 	= sess_record_ptr->local_key;
		fd_ptr->remote_key 	= sess_record_ptr->remote_key;

		/*	Set the structure in the packet.		*/
		op_pk_nfd_set (ru_req_pkptr, "fields", fd_ptr, sna_pkt_fdstruct_copy, sna_pkt_fdstruct_destroy, sizeof (SnaT_Ru_Pkt_Fields));

		/*	Set the pacing indicator in the packet if this is 	*/
		/*	the first packet in the sequence.					*/
		if (sess_record_ptr->send_pacing_count == sess_record_ptr->send_pacing_window_size)
			{
			op_pk_nfd_set (ru_req_pkptr, "Pacing_Ind", 1);
			}
		
		/*	Decrement the pacing count.		*/
		sess_record_ptr->send_pacing_count--;
		
		/*	Forward the packet	*/
		op_pk_send (ru_req_pkptr, outstrm_to_pc);
		}

	/*	Destroy the pacing response.	*/
	op_pk_destroy (ru_pkptr);

	FOUT;
	}

static void
sna_sess_cntl_higher_layer_pkt_arrival (Packet* pkptr)
	{
# if 0
	SnaT_Lu_Session_Record*		sess_ptr;	
	SnaT_Ru_Pkt_Fields*			fd_ptr;
# endif
	
	/**	Packet has arrived from higher layer. Packet is 	**/
	/**	either send to the path control layer or enqueueed	**/
	/** in the session list queue based on the session 		**/
	/**	pacing window.										**/
	FIN (sna_sess_cntl_higher_layer_packet_arrival (pkptr));

	/* Determine the stream from which the packet arrived.	*/
	if (host_trace_active)
		{
		op_prg_odb_print_major (pid_string, 
			"Received packet from higher layer.", 
			"Forwarding it to the connected CIP.", OPC_NIL);
		}

	/* Send packet to the transmitter.						*/
	op_pk_send (pkptr, 0);
	FOUT;
	
#if 0

	/*	Get the session id from the packet.		*/
	op_pk_nfd_access (pkptr, "fields", &fd_ptr);
	
	/* Get the record from the dispatch table based on the	*/
	/* local key retrived from the packet.					*/
	sess_ptr = (SnaT_Lu_Session_Record *) oms_dt_item_info_get (lu_sess_dt_handle, fd_ptr->local_key);

	/*	Call function to create req packet, 	*/
	/*	set its fields and forward the packet 	*/
	/*	to lower layer.							*/	
	sna_sess_cntl_pkt_forward (sess_ptr, pkptr, SnaC_Ru_Req, SnaC_Cmd_Data);
	
	/* Check to see if there is still space */
	/* within the current windowing to send. */
	if (sess_ptr->send_pacing_count > 0)
	    {
		/*	Call function to create req packet, 	*/
		/*	set its fields and forward the packet 	*/
		/*	to lower layer.							*/	
		sna_sess_cntl_pkt_forward (sess_ptr, pkptr, SnaC_Ru_Req, SnaC_Cmd_Data);
	    }
	else
	    {
	    /*	There is no space in the pacing window. Insert the packet in the session queue.	*/
		op_prg_list_insert (sess_ptr->pkt_queue_lptr, pkptr, OPC_LISTPOS_TAIL);
	    }
#endif
	}

static void
sna_sess_cntl_session_close (Packet* pkptr, SnaT_Ru_Pkt_Fields*	fd_ptr)
	{
	int							i;
	SnaT_Lu_Session_Record*		sess_record_ptr;
			
	/**	This is a session close request. Send a 	**/
	/**	positive response back indicating that 		**/
	/**	session is closed. Also remove the session	**/
	/**	information from the session list.			**/
	FIN (sna_sess_cntl_session_close (pkptr, fd_ptr));

	/*	Find the session information from the session list.	*/
	for (i = 0; i < lu_sess_list_size; i++)
		{
		sess_record_ptr = (SnaT_Lu_Session_Record *) op_prg_list_remove (lu_sess_lptr, i);
		
		if (sess_record_ptr->host_sess_id == fd_ptr->host_session_id)
			{
			break;
			}
		}

	/*	Remove this session information from dispatch table.	*/
	oms_dt_item_remove (lu_sess_dt_handle, sess_record_ptr->local_key);
			
	/*	Decrement the session list size.	*/
	lu_sess_list_size--;
			
	/*	Deallocate the memory for the session record.	*/
	op_prg_mem_free (sess_record_ptr);

	/*	Destroy the close request packet.	*/
	op_pk_destroy (pkptr);
		
	FOUT;
	}

static void			
sna_sess_cntl_pkt_forward (SnaT_Lu_Session_Record* sess_ptr, Packet* pkptr, SnaT_Ru_Type ru_type_ind, SnaT_Ru_Cmd cmd_type)
	{
	Packet*						ru_req_pkptr;
	SnaT_Ru_Pkt_Fields*			fd_ptr;
	
	/**	Create SNA request/response unit, set the fields 	**/
	/**	and send it to the lower layer.						**/
	FIN (sna_sess_cntl_pkt_forward (sess_ptr, pkptr, ru_type_ind, cmd_type));

	/*	Encapsulate and send the packet.	*/
	/*	Create the packet.					*/
	ru_req_pkptr = op_pk_create_fmt ("sna_ru");
		
	/*	Set the req_resp_indicator to indicate if this 	*/
	/*	is a request or response packet.				*/	
	op_pk_nfd_set (ru_req_pkptr, "req_resp_ind", ru_type_ind);

	/*	Set the data packet.		*/
	if (pkptr != (Packet*) OPC_NIL)
		{
		op_pk_nfd_set (ru_req_pkptr, "data", pkptr);
		}
		
	/*	Create fields structure that conatins information		*/
	/* 	like session id, subarea address and element address.	*/
	fd_ptr = sna_pkt_fdstruct_create ();
	fd_ptr->cip_session_id 		= sess_ptr->cip_sess_id;
	fd_ptr->host_session_id		= sess_ptr->host_sess_id;
	fd_ptr->local_key			= sess_ptr->local_key;
	fd_ptr->remote_key			= sess_ptr->remote_key;
	fd_ptr->subarea_addr 		= sess_ptr->subarea_addr;
	fd_ptr->element_addr 		= sess_ptr->element_addr;
	fd_ptr->command				= cmd_type;

	/*	Set the structure in the packet.		*/
	op_pk_nfd_set (ru_req_pkptr, "fields", fd_ptr, sna_pkt_fdstruct_copy, sna_pkt_fdstruct_destroy, sizeof (SnaT_Ru_Pkt_Fields));

#if 0
	/*	Set the pacing indicator in the packet if this is 	*/
	/*	the first packet in the sequence.					*/
	if (sess_ptr->send_pacing_count == sess_ptr->send_pacing_window_size)
		{
		op_pk_nfd_set (ru_req_pkptr, "Pacing_Ind", 1);
		}
		
	/*	Decrement the pacing count.		*/
	sess_ptr->send_pacing_count--;
#endif
		
	/*	Forward the packet	*/
	/*	op_pk_send (ru_req_pkptr, outstrm_to_pc);
*/
	op_pk_send (ru_req_pkptr, 0);

	FOUT;
	}

void
sna_sess_cntl_sdt_pkt_send (Packet* ru_pkptr, SnaT_Ru_Pkt_Fields* sna_ru_fd_ptr)
	{
	Packet*					ru_req_pkptr;
	SnaT_Ru_Pkt_Fields*		fd_ptr;

	/**	After receiving bind ack, LU sends a Start Data Traffic (SDT)	**/
 	/**	to the LU in the router. Create SDT packet and forward to the	**/
	/** lower layer.													**/
	FIN (sna_sess_cntl_sdt_pkt_send (ru_pkptr, sna_ru_fd_ptr));

	/*	Encapsulate and send the packet.	*/
	/*	Create the packet.					*/
	ru_req_pkptr = op_pk_create_fmt ("sna_ru");
		
	/*	Set the req_resp_indicator to indicate if this 	*/
	/*	is a request or response packet.				*/	
	op_pk_nfd_set (ru_req_pkptr, "req_resp_ind", SnaC_Ru_Req);

	/*	Create fields structure that conatins information		*/
	/* 	like session id, subarea address and element address.	*/
	fd_ptr = sna_pkt_fdstruct_create ();
	fd_ptr->local_key 	= sna_ru_fd_ptr->local_key;
	fd_ptr->remote_key 	= sna_ru_fd_ptr->remote_key;
	fd_ptr->command		= SnaC_Cmd_Sdt;

	/*	Set the structure in the packet.		*/
	op_pk_nfd_set (ru_req_pkptr, "fields", fd_ptr, sna_pkt_fdstruct_copy, sna_pkt_fdstruct_destroy, sizeof (SnaT_Ru_Pkt_Fields));

	/*	Forward the packet	*/
	op_pk_send (ru_req_pkptr, outstrm_to_pc);

	/*	destroy bind ack packet.	*/
	op_pk_destroy (ru_pkptr);

	FOUT;
	}

/****** Error handling functions ******/

static void
sna_sess_cntl_error (const char* msg1, const char* msg2, const char* msg3)
	{
	FIN (sna_sess_cntl_error (msg1, msg2, msg3));

	op_sim_end ("SNA Error in the Host node:",
				msg1, msg2, msg3);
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
	void sna_sess_cntl (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_sna_sess_cntl_init (int * init_block_ptr);
	void _op_sna_sess_cntl_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_sna_sess_cntl_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_sna_sess_cntl_alloc (VosT_Obtype, int);
	void _op_sna_sess_cntl_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
sna_sess_cntl (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (sna_sess_cntl ());

		{
		/* Temporary Variables */
		/* Track interrupt types.	*/
		int						intrpt_type = OPC_INT_UNDEF;
		int						intrpt_code = OPC_INT_UNDEF;
		int						intrpt_strm = OPC_INT_UNDEF;
		
		/* Host initialization.		*/
		Prohandle				proc_handle;
		char					proc_model_name [128];
		Evhandle				lower_layer_sync_evh;
		Evhandle				evh, serv_reg_evh;
		Packet*					ru_pkptr;
		SnaT_Ru_Type			req_resp_indicator = (SnaT_Ru_Type)-1;
		SnaT_Ru_Pkt_Fields*		sna_ru_fd_ptr;
		Boolean					pacing_indicator;
		/* End of Temporary Variables */


		FSM_ENTER ("sna_sess_cntl")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "wait", state0_enter_exec, "sna_sess_cntl [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [wait enter execs]", state0_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"sna_sess_cntl")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "wait", "sna_sess_cntl [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [wait exit execs]", state0_exit_exec)
				{
				/*	Check for an ODB trace label.			*/
				host_trace_active = op_prg_odb_ltrace_active ("sna") || op_prg_odb_ltrace_active ("sna_host");
				
				/*	Get interrupt parameters.				*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type != OPC_INTRPT_STRM)
					{
					intrpt_code = op_intrpt_code ();
					intrpt_strm = OPC_INT_UNDEF;
					}
				else
					{
					intrpt_code = OPC_INT_UNDEF;
					intrpt_strm = op_intrpt_strm ();
					}
				
				switch (intrpt_type)
					{
					case OPC_INTRPT_SELF:
					case OPC_INTRPT_ENDSIM:
						{
						/* Do nothing. */
						break;
						}
				
					case OPC_INTRPT_REMOTE:
						{
						/* Do nothing. */
						break;
						}
				
					case OPC_INTRPT_STRM:
						{
						/* The server process has received a packet. It could	*/
						/* be sent either by a remote client or a connected		*/
						/* host. Details on how to handle this packet are		*/
						/* contained in the packet, itself.						*/
				
						/* Obtain the packet from the incoming stream index.	*/
						ru_pkptr = op_pk_get (intrpt_strm);
						
						break;
						}
				
					default:
						{
						sna_sess_cntl_error ("Received unexpected interrupt in wait state.", OPC_NIL, OPC_NIL);
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("sna_sess_cntl [wait trans conditions]", state0_trans_conds)
			FSM_INIT_COND (HIGHER_LAYER_ARRIVAL)
			FSM_TEST_COND (LOWER_LAYER_ARRIVAL)
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "HIGHER_LAYER_ARRIVAL", "", "wait", "pk_from_higher", "tr_2", "sna_sess_cntl [wait -> pk_from_higher : HIGHER_LAYER_ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "LOWER_LAYER_ARRIVAL", "", "wait", "pk_from_lower", "tr_5", "sna_sess_cntl [wait -> pk_from_lower : LOWER_LAYER_ARRIVAL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (pk_from_higher) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "pk_from_higher", state1_enter_exec, "sna_sess_cntl [pk_from_higher enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [pk_from_higher enter execs]", state1_enter_exec)
				{
				/**	Packet has arrived from the higher layer. The process takes	**/
				/** the information and maps to the general session and 		**/
				/**	session pacing information. Encapsulate the packet and		**/
				/** send it to the lower layer if the session pacing permits. 	**/
				/**	Otherwise queue	the packet till there is room in the 		**/
				/**	pacing window.												**/
				
				/*	Call the function to process the incoming packet.	*/
				sna_sess_cntl_higher_layer_pkt_arrival (ru_pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (pk_from_higher) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "pk_from_higher", "sna_sess_cntl [pk_from_higher exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [pk_from_higher exit execs]", state1_exit_exec)
				{
				/********************************************************************/
				/*  sna_sc_v10                                                      */
				/*                                                                  */
				/*  pk_from_higher/exit Executives                                  */
				/*                                                                  */
				/*  Revision History                                                */
				/*  30/11/98 - MIL3 * Initial Development                           */
				/********************************************************************/
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (pk_from_higher) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "pk_from_higher", "wait", "tr_14", "sna_sess_cntl [pk_from_higher -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (pk_from_lower) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "pk_from_lower", state2_enter_exec, "sna_sess_cntl [pk_from_lower enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [pk_from_lower enter execs]", state2_enter_exec)
				{
				/**	Packet has arrived from the lower layer. It can be one	**/
				/** of the following types:									**/
				/**		a) 	Session open request							**/
				/**		b)	Pacing response									**/
				/**		c)	Data packet										**/
				/**	If it is session open request, a new LU is activated.	**/
				/** Assign network address to the LU.  Create session		**/
				/** information record and insert it in the session list.	**/
				/** Create "Bind" packet and set LU subarea and element		**/
				/** address. If it is a pacing response for a session, then	**/
				/**	update the session pacing information and send any		**/
				/** queued packets for the given session based on the new	**/
				/** pacing window size. If it is a data packet, forward it	**/
				/** to the higher layer.									**/
				
				/* Determine the stream from which the packet arrived.	*/
				if (host_trace_active)
					{
					op_prg_odb_print_major (pid_string, "Received packet from lower layer:", OPC_NIL);
					}
				
				/* Check to see if this is a response or request packet.	*/
				op_pk_nfd_get (ru_pkptr, "req_resp_ind", &req_resp_indicator);
				
				/*	Obtain the session related information from the packet.	*/
				op_pk_nfd_access (ru_pkptr, "fields", &sna_ru_fd_ptr);
				
				/* Switch to the correct function to process the packet. */
				if (req_resp_indicator == SnaC_Ru_Req)
				    {
					/*	This is a request packet. Check to see if this is a	*/
					/*	data packet or session open or close request.		*/
					if (sna_ru_fd_ptr->command == SnaC_Cmd_Sess_Open)
						{
						/*	This is a session open request. Call 	*/
						/*	function to process the session open 	*/
						/*	request.								*/
						sna_sess_cntl_session_open (ru_pkptr, sna_ru_fd_ptr);
						}
				
					else if (sna_ru_fd_ptr->command == SnaC_Cmd_Data)
						{
						/*	This is a data packet. Decapsulate the		*/
						/*	packet and forward it to the higher layer.	*/
						sna_sess_cntl_lower_layer_pkt_arrival (ru_pkptr, sna_ru_fd_ptr);
						}
				
					else if (sna_ru_fd_ptr->command == SnaC_Cmd_Unbind)
						{
						/*	This is a session close request. Remove 		*/
						/*	the session information from the session list.	*/
						sna_sess_cntl_session_close (ru_pkptr, sna_ru_fd_ptr);
						}	
					
					else if (sna_ru_fd_ptr->command == SnaC_Cmd_Unavail)
						{
						/*	Destroy the packet.	*/
						op_pk_destroy (ru_pkptr);
						}
					}
				else
					{
					/*	This is a response packet. It can be either 	*/
					/*	"Bind" or pacing response.						*/
					if (sna_ru_fd_ptr->command == SnaC_Cmd_Bind_Ack)
						{
						/*	This is ack for Bind request. Create "Start Data Traffic" 	*/
						/*	packet and send it to the lower layer.						*/
						sna_sess_cntl_sdt_pkt_send (ru_pkptr, sna_ru_fd_ptr);
						}
					else
						{
						/*	This is a pacing response packet.	*/
						op_pk_nfd_access (ru_pkptr, "pacing_ind", &pacing_indicator);
				
						if (pacing_indicator == 1)
							{
							/*	This is a pacing response.	*/	
							/*	Call function to process 	*/
							/*	the pacing response.		*/
							sna_sess_cntl_session_pacing (ru_pkptr, sna_ru_fd_ptr);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (pk_from_lower) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "pk_from_lower", "sna_sess_cntl [pk_from_lower exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [pk_from_lower exit execs]", state2_exit_exec)
				{
				/********************************************************************/
				/*  sna_sc_v10                                                      */
				/*                                                                  */
				/*  pk_from_lower/exit Executives                                   */
				/*                                                                  */
				/*  Description                                                     */
				/*  None.                                                           */
				/*                                                                  */
				/*  Revision History                                                */
				/*  30/11/98 - MIL3 * Initial Development                           */
				/********************************************************************/
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (pk_from_lower) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "pk_from_lower", "wait", "tr_64", "sna_sess_cntl [pk_from_lower -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (3, "init", "sna_sess_cntl [init enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [init enter execs]", state3_enter_exec)
				{
				/* Initialize state variables used by this process.	*/
				sna_sess_cntl_sv_init ();
				
				/*	Register this SNA host in process registry. */
				op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				proc_handle = op_pro_self ();	
				process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (
											node_objid,	
											my_objid,
											proc_handle,
											proc_model_name);
				
				/* Adevrtize this process as a "sna_host".	*/
				oms_pr_attr_set (process_record_handle, "protocol", OMSC_PR_STRING, "sna_host", OPC_NIL);
				
				/*	Register all the statistics.	*/
				/*	sna_sess_cntl_stats_register ();	*/
				
				/*	Schedule a self-interrupt to allow lower layers	*/
				/*	to be configured.								*/
				lower_layer_sync_evh = op_intrpt_schedule_self (op_sim_time (), 0);
				if (op_ev_valid (lower_layer_sync_evh) == OPC_FALSE)
					sna_sess_cntl_error ("Unable to schedule self interrupt to synchronize lower layer initialization.", OPC_NIL, OPC_NIL);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"sna_sess_cntl")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "init", "sna_sess_cntl [init exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [init exit execs]", state3_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Obtain the address assigned to this host.		*/
				op_ima_obj_attr_get (my_objid, "Subarea Address", &host_address);
				
				/* Perform auto-addressing for the MAC address. Apart	*/
				/* from dynamically addresses, if auto-assigned, the	*/
				/* address resolution function also detects duplicate	*/
				/* static assignments.									*/
				oms_aa_address_resolve (oms_aa_handle, my_objid, &host_address);
				
				/*	Get the strm ids.	*/
				sna_sess_cntl_strm_ids_get ();
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "init", "init_too", "tr_44", "sna_sess_cntl [init -> init_too : default / ]")
				/*---------------------------------------------------------*/



			/** state (reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "reg", state4_enter_exec, "sna_sess_cntl [reg enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [reg enter execs]", state4_enter_exec)
				{
				/* Schedule the service registration. */
				serv_reg_evh = op_intrpt_schedule_self (0.0, 0); 
				if (op_ev_valid (serv_reg_evh) == OPC_FALSE)
					sna_sess_cntl_error ("Unable to schedule self interrupt to register TN3270 services.", OPC_NIL, OPC_NIL);
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"sna_sess_cntl")


			/** state (reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "reg", "sna_sess_cntl [reg exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [reg exit execs]", state4_exit_exec)
				{
				/*	Get interrupt parameters.				*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (reg) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "reg", "wait", "tr_69", "sna_sess_cntl [reg -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_too) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "init_too", state5_enter_exec, "sna_sess_cntl [init_too enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [init_too enter execs]", state5_enter_exec)
				{
				/*	Schedule a self-interrupt to allow lower layers	*/
				/*	to be configured.								*/
				if (intrpt_code != LOWER_LAYER_SYNC_CODE)
					{
					evh = op_intrpt_schedule_self (op_sim_time (), LOWER_LAYER_SYNC_CODE);
					if (op_ev_valid (evh) == OPC_FALSE)
						sna_sess_cntl_error ("Unable to schedule self interrupt to synchronize lower layer initialization.", OPC_NIL, OPC_NIL);
					}
				else
					{
					evh = op_intrpt_schedule_self (op_sim_time (), 0);
					if (op_ev_valid (evh) == OPC_FALSE)
						sna_sess_cntl_error ("Unable to schedule self interrupt to synchronize lower layer initialization.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"sna_sess_cntl")


			/** state (init_too) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "init_too", "sna_sess_cntl [init_too exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_sess_cntl [init_too exit execs]", state5_exit_exec)
				{
				/*	Get interrupt parameters.				*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Obtain the host address; note that this is required as	*/
				/* it may have changed during auto-addressing.				*/
				op_ima_obj_attr_get (my_objid, "Subarea Address", &host_address);
				oms_aa_dest_status_set (oms_aa_handle, host_address, OmsC_Aa_Valid_Destination);
				
				/* Adevrtize the host address also.	*/
				oms_pr_attr_set (process_record_handle, "address", OMSC_PR_NUMBER, (double) host_address, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (init_too) transition processing **/
			FSM_PROFILE_SECTION_IN ("sna_sess_cntl [init_too trans conditions]", state5_trans_conds)
			FSM_INIT_COND (LOWER_LAYER_SYNC)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init_too")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "LOWER_LAYER_SYNC", "", "init_too", "init_too", "tr_115", "sna_sess_cntl [init_too -> init_too : LOWER_LAYER_SYNC / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "default", "", "init_too", "reg", "tr_45", "sna_sess_cntl [init_too -> reg : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (3,"sna_sess_cntl")
		}
	}




void
_op_sna_sess_cntl_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_sna_sess_cntl_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_sna_sess_cntl_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		/********************************************************************/
		/*  sna_sc_v10                                                      */
		/*                                                                  */
		/*  Termination Block                                               */
		/*                                                                  */
		/*  Revision History                                                */
		/*  30/11/98 - MIL3 * Initial Development                           */
		/********************************************************************/
		
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_sna_sess_cntl_svar function. */
#undef my_objid
#undef node_objid
#undef oms_aa_handle
#undef host_trace_active
#undef process_record_handle
#undef host_address
#undef params_attr_objid
#undef lu_sess_lptr
#undef lu_sess_dt_handle
#undef lu_sess_list_size
#undef instrm_from_pc
#undef outstrm_to_pc
#undef instrm_from_serv
#undef outstrm_to_serv
#undef element_address
#undef send_session_window_size
#undef receive_session_window_size
#undef num_active_lu
#undef num_active_lu_stathandle
#undef inbnd_pacing_stathandle
#undef outbnd_pacing_stathandle
#undef my_session_id
#undef pid_string

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_sna_sess_cntl_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_sna_sess_cntl_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (sna_sess_cntl)",
		sizeof (sna_sess_cntl_state));
	*init_block_ptr = 6;

	FRET (obtype)
	}

VosT_Address
_op_sna_sess_cntl_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	sna_sess_cntl_state * ptr;
	FIN_MT (_op_sna_sess_cntl_alloc (obtype))

	ptr = (sna_sess_cntl_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "sna_sess_cntl [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_sna_sess_cntl_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	sna_sess_cntl_state		*prs_ptr;

	FIN_MT (_op_sna_sess_cntl_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (sna_sess_cntl_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	if (strcmp ("host_trace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->host_trace_active);
		FOUT
		}
	if (strcmp ("process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->process_record_handle);
		FOUT
		}
	if (strcmp ("host_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->host_address);
		FOUT
		}
	if (strcmp ("params_attr_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->params_attr_objid);
		FOUT
		}
	if (strcmp ("lu_sess_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lu_sess_lptr);
		FOUT
		}
	if (strcmp ("lu_sess_dt_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lu_sess_dt_handle);
		FOUT
		}
	if (strcmp ("lu_sess_list_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lu_sess_list_size);
		FOUT
		}
	if (strcmp ("instrm_from_pc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_pc);
		FOUT
		}
	if (strcmp ("outstrm_to_pc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_pc);
		FOUT
		}
	if (strcmp ("instrm_from_serv" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_serv);
		FOUT
		}
	if (strcmp ("outstrm_to_serv" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_serv);
		FOUT
		}
	if (strcmp ("element_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->element_address);
		FOUT
		}
	if (strcmp ("send_session_window_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->send_session_window_size);
		FOUT
		}
	if (strcmp ("receive_session_window_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->receive_session_window_size);
		FOUT
		}
	if (strcmp ("num_active_lu" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_active_lu);
		FOUT
		}
	if (strcmp ("num_active_lu_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_active_lu_stathandle);
		FOUT
		}
	if (strcmp ("inbnd_pacing_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inbnd_pacing_stathandle);
		FOUT
		}
	if (strcmp ("outbnd_pacing_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outbnd_pacing_stathandle);
		FOUT
		}
	if (strcmp ("my_session_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_session_id);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

