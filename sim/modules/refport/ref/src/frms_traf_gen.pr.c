/* PROVENANCE: the reference's own process model frelay/frms_traf_gen.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m frms_traf_gen -mod_dirs C:\Users\Docker\nlgen_pr
 * (31142 bytes, 881 lines as generated; sha256 9be55b1c76dac03b313b8fb59d70da56a09d2c3c47645fb7f3fc1cedd0cc8fea).
 * The installation ships this model as a .pr.m only. Manifest row: model `frms_traf_gen` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: frms_traf_gen.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char frms_traf_gen_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA35 6B2AFA35 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/*	Include external header file for definitions of the		*/
/*	common macros used in the frame relay models.			*/
#include	"frms_interfaces_v2.h"
#include	"oms_pr.h"
#include 	"oms_dist_support.h"

/*	Module specific macro definitions.						*/
#define	FRMSC_FR_APPL_TRAF_GEN		10

/*	Transition macros.										*/
#define	GENERATE_DATA	((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == FRMSC_FR_APPL_TRAF_GEN))

/*	Debugging enabling macros.								*/
#define	LTRACE_CONN_ACTIVE	op_prg_odb_ltrace_active ("frms_fr_conn")
#define	LTRACE_DATA_ACTIVE	op_prg_odb_ltrace_active ("frms_fr_data")

/*	Procedure declarations.									*/
static void			frms_traf_gen_sv_init ();
static Boolean		frms_traf_gen_appl_conf_setup ();
static void			frms_appl_strm_conn_info ();
static void			frms_traf_gen_schedule ();
static void			frms_traf_gen_process_registry ();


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
	Objid	                  		my_id                                           ;	/* State variables to store module related information and                     */
	                        		                                                	/* for use while tracing/debugging.                                      */
	Objid	                  		node_objid                                      ;
	Objid	                  		subnet_objid                                    ;
	int	                    		my_pro_id                                       ;
	char	                   		pid_string [128]                                ;
	char	                   		error_string[128]                               ;
	Boolean	                		debug_mode                                      ;
	char	                   		src_app_name [MAX_STR_SIZE]                     ;	/* Variables to store source and destination descriptor  */
	                        		                                                	/* information.                                */
	char	                   		dest_app_name [MAX_STR_SIZE]                    ;
	char	                   		dest_frad_node [MAX_STR_SIZE]                   ;
	double	                 		gen_start_time                                  ;	/* Define variables for indicating the start and stop   */
	                        		                                                	/* times for traffic generation from this module.      */
	double	                 		gen_end_time                                    ;
	OmsT_Dist_Handle	       		pk_size_distptr                                 ;	/* Define variables to denote interarrival and packet size  */
	                        		                                                	/* generation disrtibution parameters.                 */
	OmsT_Dist_Handle	       		int_arrival_distptr                             ;
	FrT_Appl_Dest_Info*	    		dest_info_ptr                                   ;	/* State variable to indicate the data structure to carry  */
	                        		                                                	/* the destination related information.                */
	int	                    		to_frad_strm_index                              ;	/* State variables to store information on the stream   */
	                        		                                                	/* indexes on which to transmit and receive from the    */
	                        		                                                	/* frame relay network.                          */
	int	                    		from_frad_strm_index                            ;
	int	                    		sap_number                                      ;	/* State variables to store the SAP identifier.  */
	int*	                   		sap_value_ptr                                   ;
	OmsT_Pr_Handle	         		appl_process_rechandle                          ;	/* State variables used to determine information on the  */
	                        		                                                	/* application modules/processes.                  */
	} frms_traf_gen_state;

#define my_id                   		op_sv_ptr->my_id
#define node_objid              		op_sv_ptr->node_objid
#define subnet_objid            		op_sv_ptr->subnet_objid
#define my_pro_id               		op_sv_ptr->my_pro_id
#define pid_string              		op_sv_ptr->pid_string
#define error_string            		op_sv_ptr->error_string
#define debug_mode              		op_sv_ptr->debug_mode
#define src_app_name            		op_sv_ptr->src_app_name
#define dest_app_name           		op_sv_ptr->dest_app_name
#define dest_frad_node          		op_sv_ptr->dest_frad_node
#define gen_start_time          		op_sv_ptr->gen_start_time
#define gen_end_time            		op_sv_ptr->gen_end_time
#define pk_size_distptr         		op_sv_ptr->pk_size_distptr
#define int_arrival_distptr     		op_sv_ptr->int_arrival_distptr
#define dest_info_ptr           		op_sv_ptr->dest_info_ptr
#define to_frad_strm_index      		op_sv_ptr->to_frad_strm_index
#define from_frad_strm_index    		op_sv_ptr->from_frad_strm_index
#define sap_number              		op_sv_ptr->sap_number
#define sap_value_ptr           		op_sv_ptr->sap_value_ptr
#define appl_process_rechandle  		op_sv_ptr->appl_process_rechandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	frms_traf_gen_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((frms_traf_gen_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
frms_traf_gen_sv_init ()
	{
	/**	This procedure initializes the state variables	**/
	/**	used to keep track of the FRMS module objids	**/
	/**	and to generate debugging string information.	**/
	FIN (frms_traf_gen_sv_init ());

	/*	Obtain objid of this process' parent module.	*/
	my_id = op_id_self ();

	/*	Obtain the node and the subnet objid of the		*/
	/*	current node.									*/
	node_objid   = op_topo_parent (my_id);
	subnet_objid = op_topo_parent (node_objid);

	/* 	Obtain process ID of this process. 				*/
	my_pro_id = op_pro_id (op_pro_self ());

	/* 	Set the process ID string, to be later used for	*/
	/*	trace and debugging information.				*/
	sprintf (pid_string, "frms_traf_gen PID (%d)", my_pro_id);

	/*	Record the status of the mode of simulation 	*/
	/*	execution (i.e., whether it is in debug mode).	*/
	debug_mode = op_sim_debug ();

	/*	Set the SAP number to be equal to an undefined	*/
	/*	value.											*/
	sap_number = FRMSC_SAP_UNSET;

	/*	Allocate memory for the data structure to carry	*/
	/*	the destination specific information.			*/
	dest_info_ptr = (FrT_Appl_Dest_Info *) op_prg_mem_alloc (sizeof (FrT_Appl_Dest_Info));

	/*	Set this module/node related information in 	*/
	/*	this data structure.							*/
	op_ima_obj_attr_get (node_objid, "name", dest_info_ptr->src_FRAD_node);

	FOUT;
	}

static Boolean
frms_traf_gen_appl_conf_setup ()
	{
	Objid					app_conf_comp_attr_objid;
	Objid					app_conf_objid;
	char					iat_pdf_name    [MAX_STR_SIZE];
	char					pksize_pdf_name [MAX_STR_SIZE];

	/** This procedure loads the application configuration from	the	**/
	/** compound model attribute "Application Configuration."		**/
	FIN (frms_traf_gen_appl_conf_setup ());

    /* Obtain the application configuration compound attribute.		*/
	op_ima_obj_attr_get (my_id, "Application Configuration", &app_conf_comp_attr_objid);

	/*	Obtain the first configuration entry.						*/
	app_conf_objid = op_topo_child (app_conf_comp_attr_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Set the source application name.								*/
	strcpy (src_app_name, "generic");

	/* Set the destination application.								*/
	strcpy (dest_app_name, "generic");

	/* Read the destination FRAD.									*/
	op_ima_obj_attr_get (app_conf_objid, FRMSC_APPL_DEST_FRAD, dest_frad_node);

	/*	If the destination FRAD node has not been specified, then	*/
	/*	this node will not generate any traffic, it will only		*/
	/*	receive and destroy traffic.								*/
	if (strcmp (dest_frad_node, "NONE") == 0)
		{
		/*	Return value should indicate that it is not required to	*/
		/*	generate traffic from this application.					*/
		FRET (OPC_FALSE);
		}
	else
		{
		/*	Obtain the start and end times for packet generations from 	*/
		/*	this application process.									*/
		op_ima_obj_attr_get (app_conf_objid, FRMSC_APPL_START_TIME, &gen_start_time);
		op_ima_obj_attr_get (app_conf_objid, FRMSC_APPL_END_TIME,   &gen_end_time);

		/* Read the packet size PDF.									*/
		op_ima_obj_attr_get (app_conf_objid, FRMSC_APPL_PKSIZE_PDF, pksize_pdf_name);

		if (strcmp (pksize_pdf_name, "NONE") != 0)
			{
			pk_size_distptr = oms_dist_load_from_string (pksize_pdf_name);
			}
		else
			{
			/* Packet size is not specified */
			FRET (OPC_FALSE);
			}

		/* Read the packet interarrival PDF.							*/
		op_ima_obj_attr_get (app_conf_objid, FRMSC_APPL_IAT_PDF, iat_pdf_name);

		if (strcmp (iat_pdf_name,"NONE") != 0)
			int_arrival_distptr = oms_dist_load_from_string (iat_pdf_name);
		else 
			int_arrival_distptr = oms_dist_load_from_string ("constant (0)");

		/*	Load information about the destination address for packets	*/
		/*	generated from this application module.						*/
		strcpy (dest_info_ptr->src_APPL_name,  src_app_name);
		strcpy (dest_info_ptr->dest_APPL_name, dest_app_name);
		strcpy (dest_info_ptr->dest_FRAD_node, dest_frad_node);
	
		/*	Check if the destination related information is valid. The	*/
		/*	<destination FRAD> node should be different that the		*/
		/*	surrounding FRAD node.										*/
		if (strcmp (dest_info_ptr->dest_FRAD_node, dest_info_ptr->src_FRAD_node) == 0)
			{
			/*	An incorrect destination FRAD node has been specified.	*/
			/*	Indicate this by generating an error and terminating	*/
			/*	the simulation.											*/
			op_sim_end ("  Reason: The \"Destination FRAD Node\" attribute of this module",
					"          has been incorrectly specified as its own node.",
					"Solution: Specify a \"Destination FRAD node\" different from this",
					"          node (pick from a valid node as specified in the <.gdf> file).");
			}

		/*	Indicate that this node will generate traffic.				*/
		FRET (OPC_TRUE);
		}
	}

static void
frms_traf_gen_process_registry ()
	{
	/**	This function registers the application process	**/
	/**	in the model-wide registry using some of its	**/
	/**	vital attributes for ease in subsequent access.	**/	 
	FIN (frms_appl_process_registry ());

	/*	Assign a pointer to the SAP number to be 		*/
	/*	registered in the process model registry to be	*/
	/*	later set by the FRAD module to a designated	*/
	/*	SAP number.										*/
	sap_value_ptr = &sap_number;

	/*	Create a record handle for this process.		*/
	appl_process_rechandle = (OmsT_Pr_Handle) oms_pr_process_register (
					node_objid,
					my_id,
					op_pro_self (),
					"frms_traf_gen");

	/*	Register the application process' descriptors 	*/
	/*	in the process registry.						*/
	oms_pr_attr_set (appl_process_rechandle, 
					"FR appl name", OMSC_PR_STRING,  "generic", 
					"SAP",          OMSC_PR_POINTER, sap_value_ptr, OPC_NIL);

	FOUT;
	}

static void
frms_appl_strm_conn_info ()
	{
	Objid		frad_id;
	Objid		strm_id;

	/**	This function obtains the stream number mapping to and	**/
	/**	from this application modules to the FRAD module. This 	**/
	/**	also denotes the stream indexes on which data will be 	**/
	/**	received from (and transmitted to) the FR network.		**/
	FIN (frms_appl_strm_conn_info ());

	/*	Find the objid of the FRAD module.						*/
	frad_id = op_topo_assoc (my_id, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_QPS, 0);

	/*	Find the object id of the stream from the FRAD module 	*/
	/*	to this application module.								*/
	strm_id = op_topo_connect (frad_id, my_id, OPC_OBJTYPE_STRM, 0);

	/*	Find the dest stream attribute of this stream as this 	*/
	/*	will be the index on which the application will receive	*/
	/*	data from the FRAD module.								*/
	op_ima_obj_attr_get (strm_id, "dest stream", &from_frad_strm_index);

	/*	Find the object id of the stream connecting this module	*/
	/*	to the FRAD module.										*/
	strm_id = op_topo_connect (my_id, frad_id, OPC_OBJTYPE_STRM, 0);

	/*	Find the src stream attribute of this stream as this 	*/
	/*	will be the index on which it will forward data to the 	*/
	/*	FRAD module.											*/
	op_ima_obj_attr_get (strm_id, "src stream", &to_frad_strm_index);

	FOUT;
	}

static void
frms_traf_gen_schedule ()
	{
	double		next_pk_arrvl_time;
	
	/**	Schedule a self-interrupt based on the outcome of the	**/
	/**	inter-arrival distribution pointer loaded from the		**/
	/**	specified parameters with a code to indicate that the	**/
	/**	interrupt denotes a traffic generation event.			**/
	FIN (frms_appl_traf_gen_schedule ());
	
	/*	Determine the time at which to schedule the interrupt.	*/
	next_pk_arrvl_time = op_sim_time () + oms_dist_outcome (int_arrival_distptr);

	/*	Check to verify that this time is within the end time	*/
	/*	specification for this module.							*/
	if ((next_pk_arrvl_time < gen_end_time) ||
		(gen_end_time == FRMSC_APPL_END_OF_SIM))
		{
		/*	Schedule the self-interrupt.						*/
		op_intrpt_schedule_self (next_pk_arrvl_time, FRMSC_FR_APPL_TRAF_GEN);
		}
	else
		{
		/*	Print diagnostic/trace information.					*/
		if (LTRACE_DATA_ACTIVE)
			op_prg_odb_print_minor (
				"The self-interrupt cannot be scheduled as the next packet",
				"arrival time will exceed the \"end_time\" attribute for traffic",
				"generation from this module.", OPC_NIL);
		}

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
	void frms_traf_gen (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_frms_traf_gen_init (int * init_block_ptr);
	void _op_frms_traf_gen_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_frms_traf_gen_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_frms_traf_gen_alloc (VosT_Obtype, int);
	void _op_frms_traf_gen_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
frms_traf_gen (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (frms_traf_gen ());

		{
		/* Temporary Variables */
		/*	Variable to define an ICI for conveying the destination	*/
		/*	specific information to the FRAD module.				*/
		Ici*					dest_info_iciptr;
		FrT_Appl_Dest_Info*		temp_dest_info_ptr;
		
		/*	Temporary variable to denote the size of the packet to	*/
		/*	be generated from the application module.				*/
		int						pksize;
		        		
		/*	Temporary variable to denote the application packet.	*/
		Packet*					appl_pkptr;
		
		/*	Temoporary variables to denote the message generation	*/
		/*	bufferes for printing diagnostic/trace information.		*/
		char					msg_string1 [128];
		char					msg_string2 [128];
		
		/*	Variable to indicate events -- used in HB for computing	*/
		/*	state transmistions macros.								*/
		int						intrpt_type = -1;
		int						intrpt_code = -1;
		int						intrpt_strm = -1;
		
		/*	variable to check if this node generates any traffic.	*/
		Boolean					generate_traffic = OPC_FALSE;
		/* End of Temporary Variables */


		FSM_ENTER ("frms_traf_gen")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "frms_traf_gen [init enter execs]")
				FSM_PROFILE_SECTION_IN ("frms_traf_gen [init enter execs]", state0_enter_exec)
				{
				/*	Initialize the state variables for this module.		*/
				frms_traf_gen_sv_init ();
				
				/*	Initialize the stream number mapping to and from 	*/
				/*	this application module to the FRAD module.			*/
				frms_appl_strm_conn_info ();
				
				/*	Initiate process registry procedures - this information	*/
				/*	will be used by other processes in the model to access	*/
				/*	useful information about this application process.		*/
				frms_traf_gen_process_registry (); 
				
				/*	Call function to setup and parse the specified 		*/
				/*	application configuration parameters. This is		*/
				/*	specified using the "Application Configuraion"		*/
				/*	attribute.											*/
				generate_traffic = frms_traf_gen_appl_conf_setup ();
				
				if (generate_traffic == OPC_TRUE)
					{
					/*	Schedule the first interrupt for traffic (packet)	*/
					/*	generation.											*/
					op_intrpt_schedule_self (gen_start_time, FRMSC_FR_APPL_TRAF_GEN);
				
					/*	Print diagnostic/trace information.					*/
					if (LTRACE_DATA_ACTIVE)
						{
						sprintf (msg_string1, "packet at the specified \"start_time\" = %f\n", gen_start_time);
						op_prg_odb_print_major (pid_string,
							"Scheduling a self-interrupt to generate an application data", 
							msg_string1, OPC_NIL);
						}
					}
				else
					{
					/*	This not will not generate any traffic -- it can	*/
					/*	only act like a destination application (receiving	*/
					/*	and destroying packets.)							*/
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "frms_traf_gen [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "idle", "tr_0", "frms_traf_gen [init -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "frms_traf_gen [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"frms_traf_gen")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "frms_traf_gen [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("frms_traf_gen [idle exit execs]", state1_exit_exec)
				{
				/**	This process will be invoked by either a self interrupt	**/
				/**	for generating traffic or when its parent process 		**/
				/**	(frms_appl_mgr) invokes it to handle a data packet		**/
				/**	arrival for this process.								**/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				else
					{
					intrpt_code = op_intrpt_code ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("frms_traf_gen [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (GENERATE_DATA)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "GENERATE_DATA", "", "idle", "generate", "tr_5", "frms_traf_gen [idle -> generate : GENERATE_DATA / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "idle", "receive", "tr_1", "frms_traf_gen [idle -> receive : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (generate) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "generate", state2_enter_exec, "frms_traf_gen [generate enter execs]")
				FSM_PROFILE_SECTION_IN ("frms_traf_gen [generate enter execs]", state2_enter_exec)
				{
				/*	A self-interrupt requesting generation of a data packet	*/
				/*	has occured. Generate a data packet using the packet 	*/
				/*	generation distributions. Make sure that the generated 	*/
				/*	data packet is not of zero length.						*/
				do
					{
					pksize = 8 * (int) oms_dist_outcome (pk_size_distptr);
					} while (pksize == 0);
				
				/*	Print diagnostic/trace information.						*/
				if (LTRACE_DATA_ACTIVE)
					{
					/*	Create a message string.							*/
					sprintf (msg_string1, "Application process (\"%s\") creating the following data packet:", 
											src_app_name);
				
					/*	Print message.										*/
					op_prg_odb_print_major (pid_string,
						"Received a self-interrupt to generate an application data packet.",
						msg_string1, OPC_NIL);
					}
				
				/*	Create an unformatted packet using this packet length.	*/
				appl_pkptr = op_pk_create (pksize);
				
				/*	Create an ICI to carry the destination specific			*/
				/*	information data structure to the FRAD module.			*/
				dest_info_iciptr = op_ici_create (FRMSC_FR_DEST_INFO_ICIFMT);
				
				/*	Assign the destination related information in the ICI	*/
				/*	defined to carry this information.						*/
				op_ici_attr_set (dest_info_iciptr, "SAP", sap_number);
				temp_dest_info_ptr = (FrT_Appl_Dest_Info *) op_prg_mem_alloc (sizeof (FrT_Appl_Dest_Info));
				op_prg_mem_copy (dest_info_ptr, temp_dest_info_ptr, sizeof (FrT_Appl_Dest_Info));
				op_ici_attr_set (dest_info_iciptr, "destination address", temp_dest_info_ptr);
				
				/*	Associate the ICI with the packet to carry the  		*/
				/*	destination related information to the FRAD module.		*/
				op_pk_ici_set (appl_pkptr, dest_info_iciptr);
				
				/*	Print diagnostic/trace information.						*/
				if (LTRACE_DATA_ACTIVE)
					{
					/*	Create a message string.							*/
					sprintf (msg_string1, "\tPacket ID: " SIMC_PK_ID_FMT "    of   Packet Size:  %d bytes", 
										op_pk_id (appl_pkptr), (int ) pksize/8);
				
					/*	Print message.										*/
					op_prg_odb_print_minor (msg_string1,
								"Forwarding this data packet to the FRAD module.", OPC_NIL); 
					}
				
				/*	Send the packet to the FRAD module for encapsulation	*/
				/*	into a frame relay frame format before sending it to 	*/
				/*	the FR network.											*/
				op_pk_send_forced (appl_pkptr, to_frad_strm_index);
				
				/*	Print diagnostic/trace information.						*/
				if (LTRACE_DATA_ACTIVE)
					{
					op_prg_odb_print_minor (
						"Scheduling a self-interrupt to generate the next data packet.", OPC_NIL);
					}
				
				/*	Schedule the next packet generation at this module.		*/
				frms_traf_gen_schedule ();
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (generate) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "generate", "frms_traf_gen [generate exit execs]")


			/** state (generate) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "generate", "idle", "tr_6", "frms_traf_gen [generate -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (receive) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "receive", state3_enter_exec, "frms_traf_gen [receive enter execs]")
				FSM_PROFILE_SECTION_IN ("frms_traf_gen [receive enter execs]", state3_enter_exec)
				{
				/*	A stream interrupt occured in this module indicating 	*/
				/*	that there is an application data packet from a distant	*/
				/*	application process. The application manager forwarded	*/
				/*	thia packet to this application connection process.		*/
				/*	Obtain the packet passed in from the root process.		*/
				appl_pkptr = op_pk_get (intrpt_strm);
				
				/*	Print trace/diagnodtic information.						*/
				if (LTRACE_DATA_ACTIVE)
					{
					/*	Craete a message string.							*/
					sprintf (msg_string1, "Application process (\"%s\") received a data packet destined for itself.",
											src_app_name);
					sprintf (msg_string2, "\tPacket ID: " SIMC_PK_ID_FMT "    of   Packet Size:  %d  bytes", 
										op_pk_id (appl_pkptr), (int ) op_pk_total_size_get (appl_pkptr)/8);
				
					/*	Print message.										*/
					op_prg_odb_print_major (pid_string, msg_string1, msg_string2, 
						"Destroying the packet since it has reached its final destination.", OPC_NIL);
					}
					
				/*	Destroy the received packet.							*/
				op_pk_destroy (appl_pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (receive) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "receive", "frms_traf_gen [receive exit execs]")


			/** state (receive) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "receive", "idle", "tr_2", "frms_traf_gen [receive -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"frms_traf_gen")
		}
	}




void
_op_frms_traf_gen_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_frms_traf_gen_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_frms_traf_gen_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_frms_traf_gen_svar function. */
#undef my_id
#undef node_objid
#undef subnet_objid
#undef my_pro_id
#undef pid_string
#undef error_string
#undef debug_mode
#undef src_app_name
#undef dest_app_name
#undef dest_frad_node
#undef gen_start_time
#undef gen_end_time
#undef pk_size_distptr
#undef int_arrival_distptr
#undef dest_info_ptr
#undef to_frad_strm_index
#undef from_frad_strm_index
#undef sap_number
#undef sap_value_ptr
#undef appl_process_rechandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_frms_traf_gen_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_frms_traf_gen_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (frms_traf_gen)",
		sizeof (frms_traf_gen_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_frms_traf_gen_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	frms_traf_gen_state * ptr;
	FIN_MT (_op_frms_traf_gen_alloc (obtype))

	ptr = (frms_traf_gen_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "frms_traf_gen [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_frms_traf_gen_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	frms_traf_gen_state		*prs_ptr;

	FIN_MT (_op_frms_traf_gen_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (frms_traf_gen_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("subnet_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subnet_objid);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("error_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->error_string);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("src_app_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->src_app_name);
		FOUT
		}
	if (strcmp ("dest_app_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->dest_app_name);
		FOUT
		}
	if (strcmp ("dest_frad_node" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->dest_frad_node);
		FOUT
		}
	if (strcmp ("gen_start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gen_start_time);
		FOUT
		}
	if (strcmp ("gen_end_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gen_end_time);
		FOUT
		}
	if (strcmp ("pk_size_distptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_size_distptr);
		FOUT
		}
	if (strcmp ("int_arrival_distptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->int_arrival_distptr);
		FOUT
		}
	if (strcmp ("dest_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_info_ptr);
		FOUT
		}
	if (strcmp ("to_frad_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_frad_strm_index);
		FOUT
		}
	if (strcmp ("from_frad_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_frad_strm_index);
		FOUT
		}
	if (strcmp ("sap_number" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sap_number);
		FOUT
		}
	if (strcmp ("sap_value_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sap_value_ptr);
		FOUT
		}
	if (strcmp ("appl_process_rechandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->appl_process_rechandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

