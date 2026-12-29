/* PROVENANCE: the reference's own process model sna/sna_host.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m sna_host -mod_dirs C:\Users\Docker\nlgen_pr
 * (46857 bytes, 1353 lines as generated; sha256 9a739d0952071da21517c18c13de8dbfdc275156069ed0c4394a1a9711a58263).
 * The installation ships this model as a .pr.m only. Manifest row: model `sna_host` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: sna_host.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char sna_host_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA43 6B2AFA43 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <string.h>
#include <opnet.h>
#include <stdio.h>

#include "oms_pr.h"
#include "sna_support.h"
#include "oms_dist_support.h"
#include "oms_resource_defs.h"

#include "tpal.h"
#include "gna_mgr.h"
#include "gna_support.h"
#include "oms_data_def.h"
#include "oms_bgutil.h"

/****** Transition Macros ******/

/* Maximum number of service types availabe.		*/
#define	SNAC_NUM_SERVICES		2
#define SNAC_MAX_NAME_STRLEN	128

#define QUEUE_EMPTY     (op_q_empty ())
#define SVC_COMPLETION  intrpt_type == OPC_INTRPT_PROCESS && intrpt_code == OMSC_JOB_COMPLETE
#define ARRIVAL         intrpt_type == OPC_INTRPT_STRM
#define CLOSE_IND		intrpt_type == OPC_INTRPT_REMOTE

/****** Data structure definitions ******/

/** SnaT_Host_Service: Record of a service offered by this host.	**/
typedef struct
	{
	char*						name;
	char*						protocol;
	int							port;
	double						pop;
	int							type_of_service;
	} SnaT_Host_Service;

/** SnaT_Host_Serv_Session: Record of a server session **/
typedef struct
	{
	Ici*					ici_ptr;
	List					job_list;
	SnaT_Host_Service*		serv_ptr;
	int						cmd_issued;
	int						session_id;
	Evhandle				next_evhandle;
	List					ev_list;
	int						sess_type;

    /* Flag preserving the tpal CLOSE indication.               */
	Boolean					received_close_indication;

    /* Flag indicating whether the application CLOSE CMD has    */
    /* been received or not. This will be used to send a close  */
    /* confirmation packet. Note that the application close is  */
    /* different than the TPAL close. The application close is  */
    /* initiated first and then the TPAL CLOSE is initiated.    */
    Boolean                 appl_close_rcvd;

	/* Flag set when the server has spawned a gna_client process*/
	/* keep a count of whether the server session be cleaned on */
	/* getting a TPALC_CLOSE_IND or kept till the flag is reset */
	Boolean					invoked_client_exists;

	/* Number of jobs in concurrent mode which tells the server */
	/* whether to remove the session or not on close indication */
	int						total_jobs;

	/* The dimensioned statistics for each session is stored 	*/
	/* here so that even if multiple sessions are open the stat	*/
	/* handle are not lost.										*/ 
	Stathandle*				RESPONSE_GEN_TIME;
	int						appl_index;

	/* Specifies whether the close command was already received by	*/
	/* the current server session and is so the close confirm at	*/
	/* least the statistics for multi-tier application are not		*/
	/* written again.												*/
	Boolean 				close_already_rcvd;

	/* The previous source and destination address keeps the last	*/
	/* transaction record's source-destination pairs.				*/
	char*					prev_src_addr; 
	char*					prev_dest_addr;

	/* Indicates the Application Type of the current server session */
	GnaT_Application_Type	app_type;
	} SnaT_Host_Serv_Session;

/** SnaT_Host_Services_Info: Service information. **/
typedef struct
	{
	char					service_name [128];			/* Name of the supported service.			*/
	OmsT_Dist_Handle		processing_delay_handle;	/* Processing Rate for supported service.	*/
	} SnaT_Host_Services_Info;

/** SnaT_Appl_Desc: defines parameters for each application type.	**/
typedef struct
	{
	SnaT_Application_Name			appl_name;
	char							appl_svc_rate [SNAC_MAX_NAME_STRLEN];
	OmsT_Dist_Handle				service_rate_handle;
	} SnaT_Host_Appl_Desc;

/* SnaT_Host_Job: Record of a job to be processed	*/
/* by the SNA host layer.							*/
typedef struct
	{
	GnaT_Application_Type	app_type;
	double					last_update_time;
	double					service_time;
	Packet*					result;
	int						resp_count;
	int						command;
	double					duration;
	int						cli_sess_id;
	List*					resp_size_lptr;
	int						type_of_request;	/* Indicate whether the packet received by server	*/
												/* is a query or an entry.							*/
	OmsT_Resource_Job_Id	job_id;				
	} SnaT_Host_Job;

/******	Function prototypes	******/
static void				sna_host_sv_init ();
static Boolean			sna_host_segment_insert (Packet** pk_ptr);
static void				sna_host_process_request (Packet* pk_ptr);
static void				sna_host_process_appl_request (Packet* sna_pkptr, Packet* appl_pkptr);
static double			sna_host_appl_processing_delay_get (GnaT_Application_Type app_type);

static void				sna_host_process_close (Packet* pk_ptr);

static SnaT_Host_Job*	sna_host_job_create ();
static void				sna_host_job_destroy (SnaT_Host_Job* job_ptr);

static void				sna_host_warn (const char* msg);
static void				sna_host_error (const char* msg);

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
	int	                    		server_busy                                     ;
	Objid	                  		own_id                                          ;
	Objid	                  		own_node_id                                     ;
	SnaT_Host_Appl_Desc*	   		host_appl_list_ptr                              ;
	int	                    		host_appl_list_size                             ;
	List*	                  		supported_services_lptr                         ;
	int	                    		supported_services_count                        ;
	SnaT_Host_Services_Info*			supported_servcies_info_ptr                     ;
	OmsT_Resource_Handle	   		cpu_resource_hndl                               ;	/* Handle to the shared CPU (resource) for this node  */
	Boolean	                		ltrace_active                                   ;
	Sbhandle	               		reassembly_buf_handle                           ;
	List*	                  		job_list_ptr                                    ;
	char	                   		pid_string [64]                                 ;
	} sna_host_state;

#define server_busy             		op_sv_ptr->server_busy
#define own_id                  		op_sv_ptr->own_id
#define own_node_id             		op_sv_ptr->own_node_id
#define host_appl_list_ptr      		op_sv_ptr->host_appl_list_ptr
#define host_appl_list_size     		op_sv_ptr->host_appl_list_size
#define supported_services_lptr 		op_sv_ptr->supported_services_lptr
#define supported_services_count		op_sv_ptr->supported_services_count
#define supported_servcies_info_ptr		op_sv_ptr->supported_servcies_info_ptr
#define cpu_resource_hndl       		op_sv_ptr->cpu_resource_hndl
#define ltrace_active           		op_sv_ptr->ltrace_active
#define reassembly_buf_handle   		op_sv_ptr->reassembly_buf_handle
#define job_list_ptr            		op_sv_ptr->job_list_ptr
#define pid_string              		op_sv_ptr->pid_string

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	sna_host_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((sna_host_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
sna_host_sv_init ()
	{
	Objid						supported_svcs_comp_attr_objid;
	Objid						i_th_service_objid;
	int							i_th_service;
	Prohandle					proc_handle;
	char						proc_model_name [128];
	OmsT_Pr_Handle				process_record_handle;
	char						processing_delay_string [256];
	
	/** Initializes state variables used by this process.	**/
	FIN (sna_host_sv_init ());

	/* initially the server is idle 	*/
	server_busy = 0;

	/* get queue module's own object id	*/
	own_id = op_id_self ();
	own_node_id = op_topo_parent (own_id);

	/* Create a list to supported services.	*/
	supported_services_lptr = op_prg_list_create ();

	/* Create a list to contain active jobs.	*/
	job_list_ptr = op_prg_list_create ();
	
	/* Obtain the list of supported services.	*/
	op_ima_obj_attr_get (own_id, "Supported Services", &supported_svcs_comp_attr_objid);

	/* Determine the number of servcies configured on this node.	*/
	supported_services_count = op_topo_child_count (supported_svcs_comp_attr_objid, OPC_OBJTYPE_GENERIC);

	/* Allocate memory for containing supported services information.	*/
	if (supported_services_count > 0)
		{
		supported_servcies_info_ptr = (SnaT_Host_Services_Info *) op_prg_mem_alloc (supported_services_count * sizeof (SnaT_Host_Services_Info));
		}

    /* Loop through all the entries in the servcies specifications.	*/
    for (i_th_service = 0; i_th_service < supported_services_count; i_th_service++)
        {
		/* Obtain the object identifier for each entry row (i.e., CIP)	*/
        i_th_service_objid = op_topo_child (supported_svcs_comp_attr_objid, OPC_OBJTYPE_GENERIC, i_th_service);

		/* Cache the specified information.	*/
		op_ima_obj_attr_get (i_th_service_objid, "Service Name", &(supported_servcies_info_ptr [i_th_service].service_name));
		op_ima_obj_attr_get (i_th_service_objid, "Processing Delay", &(processing_delay_string));
		supported_servcies_info_ptr [i_th_service].processing_delay_handle = (OmsT_Dist_Handle) oms_dist_load_from_string (processing_delay_string);

		/* Insert the supported servcie name in the list of supported services.	*/
		op_prg_list_insert (supported_services_lptr, supported_servcies_info_ptr [i_th_service].service_name, OPC_LISTPOS_TAIL);
		}

	/*	Register this SNA host in process registry. */
	op_ima_obj_attr_get (own_id, "process model", proc_model_name);
	proc_handle = op_pro_self ();	
	process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (
							own_node_id,	
							own_id,
							proc_handle,
							proc_model_name);

    /* Create a debug/ODB tracing string.   */
    sprintf (pid_string, "sna_host (%d)", op_pro_id (proc_handle));

	/* Adevrtize this process as a "sna_host".	*/
	oms_pr_attr_set (process_record_handle, "protocol", OMSC_PR_STRING, "sna_server", OPC_NIL);
	
	/* Create and initialize the reassembly buffer which will hold the	*/
	/* application data segments till a complete application packet can	*/
	/* be created and processed.										*/
	reassembly_buf_handle = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);

	/* Create a service resource for generating service times.	*/
	cpu_resource_hndl = Oms_Resource_Handle_Get (own_node_id, own_id, "CPU");

	FOUT;
	}

/***** Incoming packet processing functions. ****/
static void
sna_host_process_request (Packet* sna_pkptr)
	{
	Packet*		appl_pkptr;
	Boolean		further_processing_required = OPC_FALSE;
	
	/** Processes the request represented by pk_ptr and	**/
	/** processes it according to information contained	**/
	/** in the packet.									**/
	FIN (sna_host_process_request (sna_pkptr));

	/* Access the application packet contained in the SNA packet.	*/
	op_pk_nfd_get (sna_pkptr, "data", &appl_pkptr);
	
	/* Insert the packet into the reassemble buffer. Do it only if 	*/
	/* the received packet is a segment of larger packet.			*/			
	if (op_sar_pk_is_segment (appl_pkptr) == OPC_TRUE)
		{
		further_processing_required = sna_host_segment_insert (&appl_pkptr);	
		}
	else
		{
		/*	The received packet is self-contained. Set a flag to	*/
		/*	indicate that the packet requires further processing	*/
		/*	(e.g., updating statistics, processing the request,.)	*/

		further_processing_required = OPC_TRUE;
		}

	/* Since a complete packet has arrived or is formed from the 	*/
	/* segments, the packet has to be processed to record the stats	*/
	/* related to the packet's application and also to generate 	*/
	/* responses if required.										*/
	if (further_processing_required == OPC_TRUE)
		{
		sna_host_process_appl_request (sna_pkptr, appl_pkptr);
		}
	else
		{
		op_pk_destroy (sna_pkptr);
		}
	
	FOUT;
	}

static Boolean
sna_host_segment_insert (Packet** pk_pptr)
	{
	Boolean		proc_required = OPC_FALSE;

	/** The function inserts the segment into reassembly buffer		**/
	/** and then if the buffer has completely formed packets then	**/
	/** set the proc_required flag to TRUE. 						**/
	FIN (sna_host_segment_insert (pk_pptr));

	/*  Packet is a segment from a SAR buffer. Insert it in a   */
	/*  reassembly buffer until complete packet is received.    */
	op_sar_rsmbuf_seg_insert (reassembly_buf_handle, *pk_pptr);

	/* Check if there is a completly formed packet inside the   */
	/* buffer.                                                  */
	if (op_sar_rsmbuf_pk_count (reassembly_buf_handle) > 0)
		{
		/*  Set a flag to indicate that the packet requires     */
		/*  further processing (e.g., updating statistics,      */
		/*  processing the request, etc.)                       */
		proc_required = OPC_TRUE;

		/*  Insertion of the previous segment caused a packet   */
		/*  completion. Remove this packet.                     */
		*pk_pptr = op_sar_rsmbuf_pk_remove (reassembly_buf_handle);

		/*  Generate trace info, if requested.                  */
		if (ltrace_active)
			{
			op_prg_odb_print_major ("Received request:", OPC_NIL);
			op_pk_print (*pk_pptr);
			}
		}
	
	FRET (proc_required);
	}

static void
sna_host_process_appl_request (Packet* sna_pkptr, Packet* appl_pkptr)
	{
	int						type_of_request = GnaC_Unspec;
	GnaT_Application_Type	app_type;
	OpT_Packet_Size			pk_size;
	int						response_count;
	Packet*					response_pk_ptr;
	List*					resp_size_lptr = OPC_NIL;
	double					response_size;
    char					msg_string1 [256];
    char					msg_string2 [256];

	SnaT_Host_Job*			job_ptr = OPC_NIL;
	int						command;
	double					service_time;
	double*					temp_size;

	/** Processes the request represented by the application packet.	**/
	FIN (sna_host_process_appl_request (sna_pkptr, appl_pkptr));
	
	/* Get the application type from the gna packet				*/
	if (op_pk_nfd_get (appl_pkptr, "type_of_request", &type_of_request) == OPC_COMPCODE_FAILURE)
		sna_host_error ("Unable to get type_of_request field from received packet");
	
	/* Get the application type from the gna packet				*/
	if (op_pk_fd_get (appl_pkptr, 0, &app_type) == OPC_COMPCODE_FAILURE)
		sna_host_error ("Unable to get service type field from received packet");
	
	/* Get the size of the whole packet in bits to calculate the	*/
	/* time required to service this packet. 						*/
	pk_size = op_pk_total_size_get (appl_pkptr);

	/* Fetch the response count from the incoming packet to 		*/
	/* determine whether a response needs to be generated or not	*/
	if (op_pk_nfd_get (appl_pkptr, "response count", &response_count) == OPC_COMPCODE_FAILURE)
		sna_host_error ("Unable to get response count field from received packet.");

	/* Get the application command from the gna packet				*/
	if (op_pk_nfd_get (appl_pkptr, "command", &command) == OPC_COMPCODE_FAILURE)
		sna_host_error ("Unable to get command field from received packet");

	/* An explicit response has to be sent back after modeling the 	*/
	/* service time delay for each packet.							*/
	if (response_count-- > 0)
		{
		/* Determine the response size.	*/
		if (op_pk_nfd_get (appl_pkptr, "response size", &response_size) == OPC_COMPCODE_FAILURE)
			sna_host_error ("Unable to get response information field from received packet.");
	
		/* Get the size of the responce packet */
		if (resp_size_lptr != OPC_NIL)
			{
			temp_size = (double *)op_prg_list_remove (resp_size_lptr, OPC_LISTPOS_HEAD);	
			response_size = *temp_size * 8.0; 		
			op_prg_mem_free (temp_size);
			}
		
		/* Create the response packet containing the stamp time of	*/
		/* the original packet. This is done to record the end to	*/
		/* end delay for the packet.								*/
		response_pk_ptr = op_pk_copy (appl_pkptr);

		/* Set the size of the response packet to the response size */
		/* sent by the sender										*/
		op_pk_total_size_set (response_pk_ptr, (OpT_Packet_Size) response_size);
		}
	else
		{
		/* As no Response has to be sent back, the response			*/
		/* packet pointer is marked OPC_NIL							*/
		response_pk_ptr = OPC_NIL;

		/* Set the response size to be equal to zero.				*/
		/* This will make the response time for the close packets	*/
		/* to be equal to zero, as the close packets come with a 	*/
		/* response count of zero. The application that will be		*/
		/* affected is only db_query as it is the only application	*/
		/* that could have a reponse count of zero and would use	*/
		/* the response size to calculate the service completion	*/
		/* time.													*/
		response_size = 0.0;
		}

	/* Determine the service time for this application.	*/
	service_time = sna_host_appl_processing_delay_get (app_type);
   
   /* We choose not to model the service time for the CLOSE packet by itself.	*/
   /* It depends upon the sending client application to specify how CLOSE is	*/
   /* modeled: 1) using close command as part of the data packet, or 			*/
   /*          2) explicitly send a "1 byte" close command packet.				*/
   if ((response_size == 0.0 || response_pk_ptr == OPC_NIL) && 
	   (pk_size == 8) && (command == TPALC_CMD_CLOSE))
	   {
	   /* Destroy the previous packet to avoid memory build-up. 	*/
	   op_pk_destroy (appl_pkptr);
		
	   /* Send a close confirmation packet to the client node which initiated it.		*/
	   appl_pkptr = op_pk_create_fmt ("gna");

	   /* Close Confirm packet has been set to a minimum size of 64 bits as some lower	*/
	   /* layers like TCP require a minimum of 8 bytes segment to transmit data.		*/
	   op_pk_total_size_set (appl_pkptr, 64);
	   op_pk_nfd_set (appl_pkptr, "command", TPALC_CMD_CLOSE_CONFIRM);

	   /* Set the application packet in the SNA packet.	*/
	   op_pk_nfd_set (sna_pkptr, "data", appl_pkptr);

	   /* Send the SNA packet to the session layer.	*/
	   op_pk_send_forced (sna_pkptr, 0);
	   }	
   else 			
	   {
	   /* Schedule a job, only if the packet received was a data packet with no 		*/
	   /* command, non zero service time and a valid response packet to be generated	*/
	   if ((service_time >= 0.0 || command != 0) && 
		   (response_pk_ptr != OPC_NIL))
		   {
		   /* Create a new job and add it to the session job list.	*/
		   job_ptr = sna_host_job_create ();
		   
		   /* op_prg_list_insert (job_list_ptr, job_ptr, OPC_LISTPOS_TAIL); */

		   /* Set the application packet in the SNA packet.	*/
		   op_pk_nfd_set (sna_pkptr, "data", response_pk_ptr);

		   /* Fill in the job information which would be required 	*/
		   /* by the sna_host_compl_recompute procedure and at the time	*/
		   /* of job completion to generate response of particular	*/
		   /* size and with particular command						*/
		   job_ptr->app_type 		= app_type;
		   job_ptr->service_time 	= service_time;
		   job_ptr->resp_count 		= response_count;
		   job_ptr->result 			= sna_pkptr;
		   job_ptr->command 		= command;
		   job_ptr->duration 		= op_sim_time ();
		   job_ptr->cli_sess_id 	= 0;
		   job_ptr->type_of_request	= type_of_request;
			
		   /* If the client provided a list with specified sizes for the response */
		   /* packets, copy the list into the job structure.					   */
		   if (resp_size_lptr != OPC_NIL)
			   {
			   if (op_prg_list_size (resp_size_lptr) > 0)
				   {
				   job_ptr->resp_size_lptr = op_prg_list_create ();
				   op_prg_list_elems_copy (resp_size_lptr, job_ptr->resp_size_lptr); 					
				   }
			   }
		   else
			   {
			   job_ptr->resp_size_lptr = OPC_NIL;
			   }
		   
		   /* Print debugging information. */
		   if (ltrace_active)
			   {
			   sprintf (msg_string1, "Scheduling a new job at time: %.4f", op_sim_time ());
			   sprintf (msg_string2, "Job servicing requires %.4f seconds.", job_ptr->service_time);
			   op_prg_odb_print_major (pid_string, msg_string1, msg_string2, OPC_NIL);
			   }

		   /* Insert the job into the processor	*/	
		   job_ptr->job_id = Oms_Resource_Job_Insert (
			   cpu_resource_hndl, op_pro_self (), job_ptr, job_ptr->service_time);
		   }
	   else
		   {
		   /* If the processing time is 0.0 and no response is	*/
		   /* required, the job is done. Write statistics.		*/
		   }
	   
	   /* We're done with the request packet; destroy it. 		*/
	   op_pk_destroy (appl_pkptr);
	   }
	
   FOUT;
   }

/**** Service tiem computation *****/

static double
sna_host_appl_processing_delay_get (GnaT_Application_Type app_type)
	{
	const char	* 	appl_name;
	double			service_time = 0.0;
	int				i_th_service;
	
	/** Compute application processing delays based on application type.	**/
	FIN (sna_host_appl_processing_delay_get (app_type));
	
	if (app_type == GnaC_App_Type_Custom_Application)
		{
		appl_name = "Custom";
		}
	
	else if (app_type == GnaC_App_Type_Email_Send || app_type == GnaC_App_Type_Email_Send)
		{
		appl_name = "Email";
		}
	
	else if (app_type == GnaC_App_Type_Ftp_Get || app_type == GnaC_App_Type_Ftp_Put)
		{
		appl_name = "File Transfer";
		}
	
	else if (app_type == GnaC_App_Type_Database)
		{
		appl_name = "DB2";
		}
	
	else if (app_type == GnaC_App_Type_Remote_Login)
		{
		appl_name = "Rlogin";
		}
	
	else if (app_type == GnaC_App_Type_Print)
		{
		appl_name = "Print";
		}
	else
		appl_name = "";
	
    /* Loop through all the entries in the servcies specifications.	*/
    for (i_th_service = 0; i_th_service < supported_services_count; i_th_service++)
        {
		/* Check if it is the same service.	*/
		if (strcmp (supported_servcies_info_ptr [i_th_service].service_name, appl_name) == 0)
			{
			service_time = oms_dist_outcome (supported_servcies_info_ptr [i_th_service].processing_delay_handle);
			}
		}
	
	FRET (service_time);
	}



/***** Job creation/destruction *****/

static SnaT_Host_Job*
sna_host_job_create ()
	{
	SnaT_Host_Job*			job_ptr;
	static Pmohandle		job_pmh;
	static int				job_defined = 0;

	/** Create a new SNA host job record structure. **/
	FIN (sna_host_job_create ());

	/* Define the memory type if necessary. */
	if (!job_defined)
		{
		job_pmh = op_prg_pmo_define ("SNA Host job structure", sizeof (SnaT_Host_Job), 16);
		job_defined = 1;
		}

	/* Allocate and initialize a job structure. */
	job_ptr = (SnaT_Host_Job *) op_prg_pmo_alloc (job_pmh);
	if (job_ptr == OPC_NIL)
		{
		sna_host_error ("Unable to allocate GNA server job structure.");
		}
	else
		{
		job_ptr->service_time 		= 0.0;
		job_ptr->last_update_time 	= -1.0;
		job_ptr->result 			= (Packet *) OPC_NIL;
		job_ptr->command 			= 0;
		}
	
	FRET (job_ptr);
	}


static void
sna_host_job_destroy (SnaT_Host_Job* job_ptr)
	{
	/** Deallocate the given job structure and its contents. **/
	FIN (sna_host_job_destroy (job_ptr));

	/* If the result packet is non-NIL, destroy it. */
	if (job_ptr->result != OPC_NIL)
		op_pk_destroy (job_ptr->result);

	/* We've freed the contents.  Now free the structure itself. */
	op_prg_mem_free (job_ptr);

	FOUT;
	}

/***** Session closing processing *****/

static void
sna_host_process_close (Packet* pk_ptr)
	{
	/** This function processes a close command that was sent 	**/
	/** by the client.  It will forward a close comamnd to TPAL	**/
	/** to close the session and connection.					**/
	FIN (sna_host_process_close (pk_ptr));
	
	/* Destroy the previous packet so that the system does not run out of memory 	*/
	op_pk_destroy (pk_ptr);
	
	/* Send a close confirmation packet to the client node which initiated it.		*/
	pk_ptr = op_pk_create_fmt ("gna");

	/* Close Confirm packet has been set to a minimum size of 64 bits as some lower	*/
	/* layers like TCP require a minimum of 8 bytes segment to transmit data.		*/
	op_pk_total_size_set (pk_ptr, 64);
	op_pk_nfd_set (pk_ptr, "command", TPALC_CMD_CLOSE_CONFIRM);
	
	/* As all the information has been added to the packet, send it to session layer. */
	op_pk_send_forced (pk_ptr, 0);
	
	FOUT;
	}

/***** Erro rhandling functions. *****/
static void
sna_host_error (const char* msg)
	{
	/** Print an error message and exit the simulation. **/
	op_sim_end ("Error in sna host (sna_host):", msg, OPC_NIL, OPC_NIL);
	}


static void
sna_host_warn (const char* msg)
	{
	/** Print a warning message and resume. **/
	op_prg_odb_print_major ("Warning from sna host (sna_host):", msg, OPC_NIL);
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
	void sna_host (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_sna_host_init (int * init_block_ptr);
	void _op_sna_host_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_sna_host_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_sna_host_alloc (VosT_Obtype, int);
	void _op_sna_host_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
sna_host (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (sna_host ());

		{
		/* Temporary Variables */
		/* Interrupt parameters.	*/
		int						intrpt_type = OPC_INT_UNDEF;
		int						intrpt_code = OPC_INT_UNDEF;
		int						intrpt_strm = OPC_INT_UNDEF;
		
		OmsT_Resource_Job_Id	job_id;
		SnaT_Host_Job*			job_ptr;
		double*					temp_size;
		double					response_size;
		
		char					msg_string1 [256];
		char					msg_string2 [256];
		
		Packet*					sna_pkptr = OPC_NIL;
		Packet*					appl_pkptr = OPC_NIL;
		Packet*					new_appl_pkptr = OPC_NIL;
		Packet*					pk_ptr = OPC_NIL;
		List*					pr_discovery_lptr;
		int						list_size;
		OmsT_Pr_Handle			pr_record_handle;
		
		Ici*					ici_ptr = OPC_NIL;
		/* End of Temporary Variables */


		FSM_ENTER ("sna_host")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (0, "arrival", state0_enter_exec, "sna_host [arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [arrival enter execs]", state0_enter_exec)
				{
				/* Get the new packet in the arrival state and check its validity	*/
				pk_ptr = op_pk_get (intrpt_strm);
				if (pk_ptr == OPC_NIL)
					{
					sna_host_error ("Unable to get packet from incoming stream.");
					}
				else
					{
					/* The host process has received a packet sent by the client.		*/
					/* Details on how to treat this packet are contained in the packet	*/
					/* This information includes the type of application the request	*/
					/* belongs to, if the request needs to be replied with a response,	*/
					/* the response size and response count. The last packet of the		*/
					/* request usually has a CLOSE command embedded in it and the		*/
					/* host responds with a CLOSE CONFIRM.								*/
					sna_host_process_request (pk_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "arrival", "sna_host [arrival exit execs]")


			/** state (arrival) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "arrival", "idle", "tr_4", "sna_host [arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "sna_host [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"sna_host")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "sna_host [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [idle exit execs]", state1_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				else
					{
					intrpt_code = op_intrpt_code ();
					}
				
				/* Check if debugging/tracing is enabled.	*/
				ltrace_active = op_prg_odb_ltrace_active ("sna") || op_prg_odb_ltrace_active ("sna_host");
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("sna_host [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_TEST_COND (SVC_COMPLETION)
			FSM_TEST_COND (CLOSE_IND)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "ARRIVAL", "", "idle", "arrival", "tr_5", "sna_host [idle -> arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "SVC_COMPLETION", "", "idle", "svc_compl", "tr_6", "sna_host [idle -> svc_compl : SVC_COMPLETION / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "CLOSE_IND", "", "idle", "close", "tr_62", "sna_host [idle -> close : CLOSE_IND / ]")
				}
				/*---------------------------------------------------------*/



			/** state (svc_compl) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "svc_compl", state2_enter_exec, "sna_host [svc_compl enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [svc_compl enter execs]", state2_enter_exec)
				{
				/** This state marks the completion of a job that this server has been	**/
				/** processing. Next, it works on generating a response for the just	**/
				/** processed request. It also schedules processing of pending jobs, if	**/
				/** any. 																**/
				
				/* Get an ici from the recource manager */
				ici_ptr = op_intrpt_ici ();
				
				/* Get session pointer from the ici installed by the resource package. */
				if ((ici_ptr == OPC_NIL) ||
					(op_ici_attr_get (ici_ptr, "job data", &job_ptr) == OPC_COMPCODE_FAILURE) ||
					(op_ici_attr_get (ici_ptr, "job id", &job_id) == OPC_COMPCODE_FAILURE))		
				   {
				   sna_host_error ("Unable to get session information from ICI.");
				   }
				
				/* Print debugging information. */
				if (ltrace_active)
				   {
				   sprintf (msg_string1, "  Originally scheduled at: %.4f for %.4f seconds", job_ptr->duration, job_ptr->service_time);
				   sprintf (msg_string2, "  Actually took %.4f seconds to complete.", op_sim_time () - job_ptr->duration);
				   op_prg_odb_print_major (pid_string, "Job Completed:", msg_string1, msg_string2, OPC_NIL);
				   }
				
#if 0
				/* Get number of pending jobs for session.	*/
				number_of_jobs = op_prg_list_size (job_list_ptr);
				
				/* Loop thorugh the list of jobs and find the completed job.	*/
				for (i_th_job = 0; i_th_job < number_of_jobs; i_th_job ++)
					{
					/* Access ith job record.	*/
					job_ptr = (SnaT_Host_Job *) op_prg_list_access (job_list_ptr, i_th_job);
					if (job_ptr == OPC_NIL)
						sna_host_error ("Unable to get completed job from job list.");
					
					/* Check whether job IDs match.	*/
					if (Oms_Resource_Job_Id_Equal (job_id, job_ptr->job_id) == OPC_TRUE)
						{
						/* This job is completed.	*/
						break;
						}
					}
				
				/* Destroy job ID.	*/
				op_prg_mem_free (job_id);
#endif
				
				/* If a response packet is to be sent, do so. The request				*/
				/* might require more than one response.If so, the additional			*/
				/* responses must be processed before the job is finished.				*/
				if (job_ptr->result != OPC_NIL)
					{
					/* Reserve the response packet. 									*/
					sna_pkptr = job_ptr->result;
					op_pk_nfd_get (sna_pkptr, "data", &appl_pkptr);
					
					/* If there is another response is required, create it and 			*/
					/* store in the job information data structure.			   			*/
					/* The response count always carries the remaning number of 		*/
					/* responses to be sent and so should be decremented if a 			*/
					/* response has been created and stored as the result.				*/
					if (job_ptr->resp_count-- > 0)
						{
						/* Store a copy of the first response as the second				*/
						/* response. The response is created as a copy in order 		*/
						/* to retain the stamp time of the request packet.				*/
						job_ptr->result = op_pk_copy (sna_pkptr);
						new_appl_pkptr = op_pk_copy (appl_pkptr);
						
						/* Fetch the response size from the packet serviced. Use this 	*/
						/* response size for subsequent response packets also           */
						if (op_pk_nfd_get (new_appl_pkptr, "response size", &response_size) == OPC_COMPCODE_FAILURE)
							{
							sna_host_error ("Unable to get response information field from received packet.");
							}
				
						/* If list of sizes is specified, use its values */
						if (job_ptr->resp_size_lptr != OPC_NIL)
							{
							if (op_prg_list_size (job_ptr->resp_size_lptr) > 0)
								{
								temp_size = (double *) op_prg_list_remove (job_ptr->resp_size_lptr, OPC_LISTPOS_HEAD);
								response_size = *temp_size * 8.0;				  
								op_prg_mem_free (temp_size);
								}
							}
				
						/* Set the size of the response packet. */
						op_pk_total_size_set (new_appl_pkptr, response_size);
						op_pk_nfd_set (job_ptr->result, "data", new_appl_pkptr);
						
						/* Compute the service time for this packet, unless	the application */
						/* is custom, because service time is specified explicitly for the  */
						/* custom application.												*/
						job_ptr->service_time = sna_host_appl_processing_delay_get (GnaC_App_Type_Custom_Application);
				;
							
						/* Reset the last update time to the current time.				*/
						job_ptr->last_update_time = op_sim_time ();						
						}
					else
						{
						/* No more responses are required. This job is complete. 		*/
						job_ptr->result = (Packet *) OPC_NIL;
						}
				
					/* Get the size of the response packet 								*/
					response_size = op_pk_total_size_get (appl_pkptr);
					
					/* Make sure response size is greater than 0 */
					if (response_size <= 0)
						{
						response_size = 16.0;
						op_pk_total_size_set (appl_pkptr, response_size);
						}
				
					/* Print debugging information, if enabled. */
					if (ltrace_active)
						{
						sprintf (msg_string1, "  Application pkt (" SIMC_PK_ID_FMT ") in SNA pkt (" SIMC_PK_ID_FMT ")", 
							op_pk_id (appl_pkptr), op_pk_id (sna_pkptr));
						sprintf (msg_string2, "  Application data packet size: %d bytes", (int) response_size / 8);
						op_prg_odb_print_major (pid_string, "Sending response:", msg_string1, msg_string2, OPC_NIL);
						}
					
					/* The packet size is less than the segment size and can be 	*/
					/* sent without any segmentation on to the server. 				*/
					op_pk_nfd_set (sna_pkptr, "data", appl_pkptr);
					op_pk_send (sna_pkptr, 0);			
					}
				
				/* If the job's complete, clean up. */
				if (job_ptr->result == OPC_NIL)
					{
					/* Deallocate response size list */
					if (job_ptr->resp_size_lptr != OPC_NIL)
						{
						op_prg_list_free (job_ptr->resp_size_lptr);
						op_prg_mem_free (job_ptr->resp_size_lptr);
						}
					
					/* Obtain the jobs in the current server session. This would    */
					/* be useful to decide whether to send the CLOSE confirm if the */
					/* CLOSE CMD is received from the other side and no response is */
					/* required.                                                    */
				
#if 0	
					/* From the job list size obtain the current number of jobs */
					/* for the current server session.                          */
					cur_session_jobs = op_prg_list_size (job_list_ptr);
				
				    /* If there is no pending job for the current session which has */
				    /* already received a CLOSE from the peer application, then send*/
				    /* the close confirmation packet to acknowledge the application */
				    /* close.                                                       */
					if (cur_session_jobs == 1 || job_ptr->command == TPALC_CMD_CLOSE)
				        {
				        /* Send a close confirmation packet. */
				        pk_ptr = op_pk_create_fmt ("gna");
				
				        op_pk_total_size_set (pk_ptr, 64);
				        op_pk_nfd_set (pk_ptr, "command", TPALC_CMD_CLOSE_CONFIRM);
				
						/* Now send the packet. */
						op_pk_send (pk_ptr, 0);
				        }
				
					/* Remove job.	*/
					op_prg_list_remove (job_list_ptr, i_th_job);
					sna_host_job_destroy (job_ptr);
#endif	
					}
				
				/* Job is not done yet. Schedule next job */
				else
					{
					/* Print debugging information. */
					if (ltrace_active)
					   {
					   sprintf (msg_string1, "  Scheduling another job at time: %.4f", op_sim_time ());
					   sprintf (msg_string2, "  Job servicing requires %.4f seconds.", job_ptr->service_time);
					   op_prg_odb_print_major (pid_string, "Job scheduled:", msg_string1, msg_string2, OPC_NIL);
					   }
				
					/* Recompute the job scheduling time if the processing mode is Simulate Contention.		*/
					/* Insert the job into the processor	*/		   
					job_ptr->job_id = Oms_Resource_Job_Insert (cpu_resource_hndl, op_pro_self (), job_ptr, job_ptr->service_time);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (svc_compl) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "svc_compl", "sna_host [svc_compl exit execs]")


			/** state (svc_compl) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "svc_compl", "idle", "tr_9", "sna_host [svc_compl -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (init1) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (3, "init1", "sna_host [init1 enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [init1 enter execs]", state3_enter_exec)
				{
				/*	Initilize state variables.	*/
				sna_host_sv_init ();
				
				/*	Register statistcis.	*/
				/* sna_host_stats_reg (); */
				
				/*	Schedule a self-interrupt to allow lower layers	*/
				/*	to be configured.								*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"sna_host")


			/** state (init1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "init1", "sna_host [init1 exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [init1 exit execs]", state3_exit_exec)
				{
				/* Find host's information using process discovery.	*/
				pr_discovery_lptr = op_prg_list_create ();
				if (oms_pr_process_discover (OPC_OBJID_INVALID, pr_discovery_lptr, 
					"node objid",	OMSC_PR_OBJID,		own_node_id,
					"protocol",		OMSC_PR_STRING,		"sna_host",
					OPC_NIL) == OPC_COMPCODE_SUCCESS)
					{
					/* There were registered objects found.	*/
					list_size = op_prg_list_size (pr_discovery_lptr);
					if (list_size == 1)
						{
						/* Access the host's session process handle.	*/
						pr_record_handle = (OmsT_Pr_Handle) op_prg_list_access (pr_discovery_lptr, OPC_LISTPOS_HEAD);
				
						/* Advertize the list of services supported by this host.	*/
						oms_pr_attr_set (pr_record_handle, "supported_services", OMSC_PR_POINTER, supported_services_lptr, OPC_NIL);
						}
					}
				
				/* Free the memory allocated for the proc_handle list.	*/
				while (op_prg_list_size (pr_discovery_lptr))
					op_prg_list_remove (pr_discovery_lptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (pr_discovery_lptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (init1) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init1", "idle", "tr_64", "sna_host [init1 -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (close) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "close", state4_enter_exec, "sna_host [close enter execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [close enter execs]", state4_enter_exec)
				{
				/** The close state is invoked when the passive server session gets a 	**/
				/** close confirmation from the TPAL. The idea here is to remove all	**/
				/** the memory associated with current session so that the system does	**/
				/** run out of memory. 													**/
				
				/* This function would check if the session has to be terminated*/
				/* It does not terminate the session only if it is a scripted   */
				/* application session and there is a processing job yet to be  */
				/* completed. Anyhow it does not affect the performance of the  */
				/* system at all as the TPAL has already closed the connection  */
				/* sna_host_session_cleanup (job_completion_recomputation_required);	 */
				
				/* Destroy the indication ICI (created by TPAL)                 */
				if (ici_ptr != OPC_NIL)
					op_ici_destroy (ici_ptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (close) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "close", "sna_host [close exit execs]")
				FSM_PROFILE_SECTION_IN ("sna_host [close exit execs]", state4_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (close) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "close", "idle", "tr_190", "sna_host [close -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (3,"sna_host")
		}
	}




void
_op_sna_host_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_sna_host_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_sna_host_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_sna_host_svar function. */
#undef server_busy
#undef own_id
#undef own_node_id
#undef host_appl_list_ptr
#undef host_appl_list_size
#undef supported_services_lptr
#undef supported_services_count
#undef supported_servcies_info_ptr
#undef cpu_resource_hndl
#undef ltrace_active
#undef reassembly_buf_handle
#undef job_list_ptr
#undef pid_string

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_sna_host_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_sna_host_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (sna_host)",
		sizeof (sna_host_state));
	*init_block_ptr = 6;

	FRET (obtype)
	}

VosT_Address
_op_sna_host_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	sna_host_state * ptr;
	FIN_MT (_op_sna_host_alloc (obtype))

	ptr = (sna_host_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "sna_host [init1 enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_sna_host_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	sna_host_state		*prs_ptr;

	FIN_MT (_op_sna_host_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (sna_host_state *)gen_ptr;

	if (strcmp ("server_busy" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_busy);
		FOUT
		}
	if (strcmp ("own_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_id);
		FOUT
		}
	if (strcmp ("own_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_id);
		FOUT
		}
	if (strcmp ("host_appl_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->host_appl_list_ptr);
		FOUT
		}
	if (strcmp ("host_appl_list_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->host_appl_list_size);
		FOUT
		}
	if (strcmp ("supported_services_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->supported_services_lptr);
		FOUT
		}
	if (strcmp ("supported_services_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->supported_services_count);
		FOUT
		}
	if (strcmp ("supported_servcies_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->supported_servcies_info_ptr);
		FOUT
		}
	if (strcmp ("cpu_resource_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cpu_resource_hndl);
		FOUT
		}
	if (strcmp ("ltrace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ltrace_active);
		FOUT
		}
	if (strcmp ("reassembly_buf_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reassembly_buf_handle);
		FOUT
		}
	if (strcmp ("job_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->job_list_ptr);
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

