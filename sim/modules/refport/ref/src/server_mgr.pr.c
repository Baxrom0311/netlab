/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/servers/server_mgr.pr.c (128393 bytes, 3195 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: server_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char server_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <oms_pr.h>
#include "oms_resource_defs.h"
#include "oms_dist_support.h"
#include "oms_tps_ia_support.h"
#include "oms_tan.h"

#include "server_support.h"
#include "server_log_support.h"
#include "ip_qos_support.h"

#include <string.h>

/** State transition macros **/

/* A self interrupt is generated to coordinate registration */
#define REGISTERED			(intrpt_type == OPC_INTRPT_SELF)


/* Internal functions */
static void				server_mgr_register (void);
static void				server_mgr_sv_init (void);
static void				server_mgr_process_spawn (void);
static void				server_mgr_specs_parse (void);
static void				server_mgr_specs_parse_paging (Objid cpu_partition_objid, ServerT_Paging_System* paging_system);
static void				server_mgr_calibration_parse (Objid higher_config_objid, ServerT_Calibration * calibration_ptr);
static void				server_mgr_threads_parse (ServerT_Job* job_ptr, Objid job_row_objid);
static void				server_mgr_specs_parse_jobs (Objid adv_server_config_objid);
static void				server_mgr_parse_instance_limits (ServerT_Job *	job, Objid limit_table);
static void				server_mgr_parse_disk_io (ServerT_Job *	job, Objid disk_table);
static void				server_mgr_parse_instance_creation_mechanism (ServerT_Job *	job, Objid job_objid);
static int				server_mgr_identify_num_instances (const char * num_trans_string);

static ServerT_Storage_Usage **		server_mgr_parse_storage_distribution (Objid disk_table, int *num_storage);

static int				server_mgr_find_cpu_partition_index (const char* cpu_partition_name);
static void				server_mgr_single_cpu_partition_parse (Objid cpu_partition_objid, ServerT_CPU_Partition_Description* partition);
static void				server_mgr_cpu_partitions_parse (Objid adv_server_config_objid );

static void				server_mgr_specs_parse_interfaces (Objid iface_params_objid, ServerT_Local_Storage* local_storage_ptr);
static void				server_mgr_specs_parse_disks (Objid disk_params_objid, ServerT_Local_Storage* local_storage_ptr, 
									ServerT_Disk_Interface* iface_ptr, ServerT_Disk_Interface_Channel *iface_channel);

static void				server_mgr_interface_channels_parse (Objid interface_channels_objid, ServerT_Local_Storage* local_storage_ptr, 
									ServerT_Disk_Interface* iface_ptr);

static void				server_mgr_local_storage_subsystem_parse (Objid adv_server_config_objid);

static void				server_mgr_order_replication_information (ServerT_Storage_Partition_Description *storage_partn_ptr, 
																			List *rep_info_list);
static void				server_mgr_replication_parse (Objid storage_partition_objid, 
														ServerT_Storage_Partition_Description *storage_partn_ptr);

static ServerT_Disk*	server_mgr_find_disk_in_list (char *disk_name);
static void				server_mgr_local_storage_partition_parse (Objid storage_partition_objid, 
														ServerT_Storage_Partition_Description *storage_partn_ptr);

static void				server_mgr_measured_storage_partition_parse (Objid storage_partition_objid, 
														ServerT_Storage_Partition_Description *storage_partn_ptr);

static void				server_mgr_remote_storage_partition_parse (Objid storage_partition_objid, 
														ServerT_Storage_Partition_Description *storage_partn_ptr);

static void				server_mgr_storage_partitions_parse (Objid adv_server_config_objid);

/* static int				server_mgr_find_job_index (const char* job_name); */
static void				server_mgr_add_remote_access_job (void);

static void				server_mgr_convert_lists_into_arrays (void);
static void				server_mgr_print_advanced_server_configuration (void);

static void				server_mgr_error (const char* msg1, const char* msg2, const char* msg3);
static void				server_mgr_autocalibration_parse (Objid higher_config_objid);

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
	Objid	                  		my_mod_id                                       ;	/* self module ID */
	Objid	                  		my_node_id                                      ;	/* Self node ID */
	Prohandle	              		my_prohandle                                    ;	/* Self Process Handle */
	int	                    		my_pro_id                                       ;	/* Self process ID */
	char*	                  		my_proc_model_name                              ;	/* Self Process Model Name */
	OmsT_Pr_Handle	         		my_proc_reg_handle                              ;	/* Self Process Registry Handle */
	Prohandle	              		simple_cpu_pro_handle                           ;	/* Process Handle of the Simple CPU process model instance */
	ServerT_Mode	           		compatibility_mode                              ;	/* Determines which server model we run */
	List *	                 		job_list                                        ;	/* The list of job types simulated by this server */
	int	                    		job_count                                       ;	/* The number of jobs in the job_list */
	Objid	                  		generator_object                                ;	/* The Objid of this generator node, used as an entry in the job list */
	int	                    		intrpt_type                                     ;	/* cached op_intrptr_type () value */
	int	                    		intrpt_code                                     ;	/* cached op_intrpt_code () value */
	int	                    		trace_job_manager                               ;	/* True if job_dispatch labelled trace is true */
	double	                 		sim_time                                        ;	/* Cached op_sim_time () value */
	char*	                  		server_type_ptr                                 ;	/* Type of the server as defined in the server_definer object */
	ServerT_Calibration	    		server_wide_calibration                         ;	/* stores the server wide calibration settings */
	int	                    		max_block_size                                  ;	/* Maximum data transfer size */
	int	                    		number_disks                                    ;	/* Running total of the number of disks parsed */
	List*	                  		disks_list                                      ;	/* The disks in the server system */
	int	                    		number_interfaces                               ;	/* Running total of the number of interfaces parsed */
	List*	                  		ifaces_list                                     ;	/* The interfaces contained in the server */
	ServerT_Process_Info*	  		server_info_ptr                                 ;	/* Information passed to the child processes */
	ServerT_CPU_Partition_Description*			cpu_partitions                                  ;	/* CPU partitions defined on this server */
	int	                    		number_cpu_partitions                           ;	/* Number of CPU partitions defined */
	ServerT_Local_Storage*	 		local_storage_subsystems                        ;	/* The Local storage subsystem now consists of multiple      */
	                        		                                                	/* Interface configurations - array of ServerT_Local_Storage */
	int	                    		number_storage_partitions                       ;	/* Number of Storage partitions defined */
	ServerT_Storage_Partition_Description*			storage_partitions                              ;	/* The storage partitions defined on this server */
	ServerT_Job**	          		jobs_on_this_server                             ;	/* Holds the pointers to ServerT_Job's members of job_list */
	int	                    		number_jobs                                     ;	/* Holds the number of Jobs defined on this server */
	ServerT_Disk_Interface**			ifaces_on_this_server                           ;	/* Holds the pointers to ServerT_Disk_Interface's members of ifaces_list */
	ServerT_Disk_Table_Entry**			disks_on_this_server                            ;	/* Holds the pointers to ServerT_Disk_Table_Entry's members of disks_list */
	Cmohandle	              		cmo_handle                                      ;	/* catmem handle */
	Prohandle	              		mainframe_pro_hndl                              ;	/* Handle to the mainframe process model */
	ServerT_Calibration_Params*			server_calibrate_parameters                     ;	/* Structure to hold parameters for PID */
	} server_mgr_state;

#define my_mod_id               		op_sv_ptr->my_mod_id
#define my_node_id              		op_sv_ptr->my_node_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define my_pro_id               		op_sv_ptr->my_pro_id
#define my_proc_model_name      		op_sv_ptr->my_proc_model_name
#define my_proc_reg_handle      		op_sv_ptr->my_proc_reg_handle
#define simple_cpu_pro_handle   		op_sv_ptr->simple_cpu_pro_handle
#define compatibility_mode      		op_sv_ptr->compatibility_mode
#define job_list                		op_sv_ptr->job_list
#define job_count               		op_sv_ptr->job_count
#define generator_object        		op_sv_ptr->generator_object
#define intrpt_type             		op_sv_ptr->intrpt_type
#define intrpt_code             		op_sv_ptr->intrpt_code
#define trace_job_manager       		op_sv_ptr->trace_job_manager
#define sim_time                		op_sv_ptr->sim_time
#define server_type_ptr         		op_sv_ptr->server_type_ptr
#define server_wide_calibration 		op_sv_ptr->server_wide_calibration
#define max_block_size          		op_sv_ptr->max_block_size
#define number_disks            		op_sv_ptr->number_disks
#define disks_list              		op_sv_ptr->disks_list
#define number_interfaces       		op_sv_ptr->number_interfaces
#define ifaces_list             		op_sv_ptr->ifaces_list
#define server_info_ptr         		op_sv_ptr->server_info_ptr
#define cpu_partitions          		op_sv_ptr->cpu_partitions
#define number_cpu_partitions   		op_sv_ptr->number_cpu_partitions
#define local_storage_subsystems		op_sv_ptr->local_storage_subsystems
#define number_storage_partitions		op_sv_ptr->number_storage_partitions
#define storage_partitions      		op_sv_ptr->storage_partitions
#define jobs_on_this_server     		op_sv_ptr->jobs_on_this_server
#define number_jobs             		op_sv_ptr->number_jobs
#define ifaces_on_this_server   		op_sv_ptr->ifaces_on_this_server
#define disks_on_this_server    		op_sv_ptr->disks_on_this_server
#define cmo_handle              		op_sv_ptr->cmo_handle
#define mainframe_pro_hndl      		op_sv_ptr->mainframe_pro_hndl
#define server_calibrate_parameters		op_sv_ptr->server_calibrate_parameters

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	server_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((server_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/*======================================================================*/
/*																		*/
/*	'Job' Description													*/
/*	=================													*/
/*																		*/
/*  Jobs are based on a statistical analysis of the server in question. */
/*  What's known about a job is:                                        */
/*                                                                      */
/*      1. The average amount of CPU used by a job                      */
/*      2. The average number of I/O's performed by a job, for both     */
/*         reads and writes                                             */
/*      3. The distribution of these I/O's across the various disks     */
/*      4. The average size of these I/O's                              */
/*      5. Page fault information, which when combined with the paging  */
/*         tasks info, provides overhead CPU and I/O information.       */
/*                                                                      */
/*  From this information a job is generated.                           */
/*                                                                      */
/*  At the generator, we need to determine what the total CPU usage     */
/*  for this instance might be. The number and type of I/O's are also   */
/*  determined here, and they are uniformly distributed over the CPU    */
/*  time. Finally, paging information, including CPU and I/O require-   */
/*  ments are added in to complete the job.                             */
/*                                                                      */
/*  Where possible, information that's unique to a processing node is   */
/*  deffered until the job reaches that node. For example, time slicing */
/*  is implemented by the CPU node, and not factored in here. Similarly */
/*  it is unecassary for the generator to know what the size of a disk  */
/*  transfer is, or even to which disk. All we're concerned about at    */
/*  this point are items which affect sequencing.                       */
/*                                                                      */
/*  A job is represented as an ICI, called server_job. It contains the  */
/*  following info:                                                     */
/*                                                                      */
/*      1. double creation_time     - time the packet was created       */
/*      2. int job_type             - index into the job description    */
/*                                    table                             */
/*      3. List job_node_list       - a list of the nodes a job must    */
/*                                    visit in order to complete.       */
/*                                                                      */
/*  The job node list is a list of structures representing stages in a  */
/*  jobs processing. It includes an Objid of the node which is to do    */
/*  the actual processing. This alleviates each node from doing any     */
/*  topology searches to find the next node in the processing chain.    */
/*  It will also contain a minimal amount of information about the      */
/*  node reflecting the information which the generator was required    */
/*  to know for job creation. For example, for a CPU node it would      */
/*  include the amount of CPU time required for this portion of the     */
/*  job.                                                                */
/*                                                                      */
/*  As a job passes from one node to the next, the sending node removes */
/*  itself from the list. The result is a list which accurately         */
/*  reflects the tasks which remain uncompleted.                        */
/*                                                                      */
/*  As new capabilities are added, the number of possible nodes will    */
/*  grow. This can include new nodes such as network I/O nodes.         */
/*                                                                      */
/*  The final step along the job processing chain is a return to the    */
/*  generator, which then records the job's final statistics and        */
/*  destroys the ICI.                                                   */
/*                                                                      */
/*	ODB Trace Labels													*/
/*	================													*/
/*																		*/
/*	job_mgr	- traces a job through this processes states		*/
/*                                                                      */
/*======================================================================*/

/*==================================================================*/
/*																	*/
/* Register the generator process. This will include the job table  */
/* which is then shared with the cpu and disk processes.			*/

static void
server_mgr_register (void)
	{
	FIN (server_mgr_register (void));
	
	/*	Register the protocol attribute in the registry.			*/
	/*	This process publishes the job table which describe the		*/
	/*	complete information required to simulate a specific type	*/
	/*	of job.														*/
	oms_pr_attr_set (my_proc_reg_handle, 
		"server process function", 	OMSC_PR_STRING,		"manager",
		OPC_NIL);
	
	/* Save our object ID for use in the job list					*/
	generator_object = my_mod_id;
	
	if (op_prg_odb_ltrace_active ("register"))
		{
		char	debug_string [256];
		
		sprintf (debug_string, "%s registered (%d)", "manager", my_mod_id);
		op_prg_odb_print_minor (debug_string, OPC_NIL);
		}
	
	FOUT;
	}


static void
server_mgr_sv_init (void)
	{
	char 	proc_model_name [64];

	/** Intializes the state of this process. Collects info	on	**/
	/** process. module and node contexts.						**/
	FIN (server_mgr_sv_init (void))

	my_mod_id 	= op_id_self ();
	my_node_id 	= op_topo_parent (my_mod_id);
	my_prohandle= op_pro_self ();
	my_pro_id	= op_pro_id (my_prohandle);
	
	/* Get the process model name		*/
	op_ima_obj_attr_get (my_mod_id, "process model", proc_model_name);
	
	/* Allocate a string of the required length to store the name */
	my_proc_model_name = (char *)
		prg_cmo_alloc (cmo_handle, (strlen (proc_model_name)+1) * sizeof (char));
	strcpy (my_proc_model_name, proc_model_name);

	/**	Register the process in the model-wide registry.				**/
	my_proc_reg_handle = (OmsT_Pr_Handle) oms_pr_process_register 
		(my_node_id, my_mod_id, my_prohandle, my_proc_model_name);
	
	/* Parse our model attributes in preparation for publishing */
	server_mgr_specs_parse ();

	/* Done Initializing the process state */
	FOUT;
	}

static void
server_mgr_process_spawn (void)
	{
	int			partn_i;
	
	/** Depending on the mode we're in, we'll spawn whatever	**/
	/** processes are appropriate								**/
	FIN (server_mgr_process_spawn (void))

	if (compatibility_mode == ServerC_Mode_Detailed)
		{
		if (trace_job_manager)
			{
			op_prg_odb_print_major ("SERVER_MGR: spawning child processes", OPC_NIL);
			}
		
		/* Create the structure to be passed to the children */
		server_info_ptr = (ServerT_Process_Info *) prg_cmo_alloc (cmo_handle, sizeof (ServerT_Process_Info));
		server_info_ptr->server_compatibility_mode = compatibility_mode;
		server_info_ptr->server_type_name_ptr = server_type_ptr;
		
		/* Get the full server name	*/
		server_info_ptr->server_name = (char*) prg_cmo_alloc (cmo_handle, sizeof (char)*512);
		oms_tan_hname_get (my_node_id, server_info_ptr->server_name);
		
		if (local_storage_subsystems != OPC_NIL)
			{
			server_info_ptr->server_blocksize = local_storage_subsystems->maximum_physical_io;
			}
		else
			{
			server_info_ptr->server_blocksize = 0;
			}
		
		server_info_ptr->server_jobs = jobs_on_this_server;
		server_info_ptr->server_num_jobs = number_jobs;		
		server_info_ptr->server_interfaces = ifaces_on_this_server;
		server_info_ptr->server_num_interfaces = number_interfaces;
		server_info_ptr->server_disks = disks_on_this_server;
		server_info_ptr->server_num_disks = number_disks;

		server_info_ptr->server_cpu_partition_info = cpu_partitions;
		server_info_ptr->server_num_cpu_partitions = number_cpu_partitions;
		if (server_info_ptr->server_num_cpu_partitions > 0)
			{
			server_info_ptr->server_paging_system_pptr = (ServerT_Paging_System **) prg_cmo_alloc (cmo_handle,
							sizeof (ServerT_Paging_System *) * server_info_ptr->server_num_cpu_partitions);
			for (partn_i = 0; partn_i < server_info_ptr->server_num_cpu_partitions; partn_i++)
				{
				server_info_ptr->server_paging_system_pptr [partn_i] = 
							server_info_ptr->server_cpu_partition_info [partn_i].partition_paging_system;
				}
			}
		else
			{
			server_info_ptr->server_paging_system_pptr = OPC_NIL;
			}
		
		server_info_ptr->server_local_storage_subsystems = local_storage_subsystems;
		
		server_info_ptr->server_storage_partition_info = storage_partitions;
		server_info_ptr->server_num_storage_partitions = number_storage_partitions;
		
		server_info_ptr->server_calibrate_params = server_calibrate_parameters; 
		
		/* Spawn dispatcher, CPU, Disk, and Pager */
		server_info_ptr->server_dispatch_process = op_pro_create ("server_dispatch", OPC_NIL);
		server_info_ptr->server_cpu_process = op_pro_create ("server_cpu", OPC_NIL);
		server_info_ptr->server_disk_process = op_pro_create ("server_disk", OPC_NIL);
		
		op_pro_invoke (server_info_ptr->server_dispatch_process, server_info_ptr);
		op_pro_invoke (server_info_ptr->server_cpu_process, server_info_ptr);
		op_pro_invoke (server_info_ptr->server_disk_process, server_info_ptr);
		
		/* Test if this this a calibration sim */
		if (server_calibrate_parameters->calibrate_model)
			{
			server_info_ptr->server_calibrate_process = op_pro_create ("server_calibrate", OPC_NIL);
			op_pro_invoke (server_info_ptr->server_calibrate_process, server_info_ptr);
			}
		}
	
	else if (compatibility_mode == ServerC_Mode_Mainframe)
		{
		server_info_ptr = OPC_NIL;
		if (trace_job_manager)
			{
			op_prg_odb_print_major ("SERVER_MGR: spawning mainframe child processes", OPC_NIL);
			}
		
		mainframe_pro_hndl = op_pro_create ("mframe_base", OPC_NIL);
		op_pro_invoke (mainframe_pro_hndl, OPC_NIL);
		}
	
	else
		{
		server_info_ptr = OPC_NIL;
		}
	
	/* Done parsing	*/
	FOUT;
	}

static void				
server_mgr_print_advanced_server_configuration (void)
	{
	ServerT_Local_Storage* 		temp_local;
	ServerT_Disk_Interface* 	temp_iface;
	ServerT_Disk* 				temp_disk;
	int								cpu_partn_i;
	int								str_partn_i;
	int								job_i;
	int								disk_i;
	int								iface_i;
	int								rep_i;
	int								chan_i;
	char 							msg0 [256], msg1 [256], msg2 [256], msg3 [256], msg4 [256], msg5 [256];
	
	FIN (server_mgr_print_advanced_server_configuration (void));

	op_prg_odb_print_major ("SERVER_MGR: Advanced Server Configuration.", OPC_NIL);
	
	op_prg_odb_print_minor ("CPU Partition information", "=========================", OPC_NIL);
	for (cpu_partn_i = 0; cpu_partn_i < number_cpu_partitions; cpu_partn_i++)
		{
		sprintf (msg0, "CPU Partition Index: %d", cpu_partitions [cpu_partn_i].partition_index);
		sprintf (msg1, "\tName: %s", cpu_partitions [cpu_partn_i].partition_name);
		sprintf (msg2, "\tOperating System: %s", cpu_partitions [cpu_partn_i].partition_os);
		
		op_prg_odb_print_minor (msg0, msg1, msg2, OPC_NIL);
		}				
	
	temp_local = local_storage_subsystems;
	sprintf (msg0, "Max Physical IO: %d bytes", temp_local->maximum_physical_io);
	sprintf (msg1, "Number of interfaces: %d", temp_local->num_disk_ifaces);
	op_prg_odb_print_minor ("Local Storage Subsystem", msg0, msg1, OPC_NIL);
	
	for (iface_i = 0; iface_i < temp_local->num_disk_ifaces; iface_i++)
		{				
		temp_iface =  temp_local->disk_ifaces [iface_i];
		sprintf (msg0, "Interface Index: %d", temp_iface->index);
		sprintf (msg1, "\tName: %s", temp_iface->name);
		sprintf (msg2, "\tTransfer rate: %.2f bytes per second", temp_iface->transfer_rate);
		sprintf (msg3, "\tCache Hit Ratio: %.3f", temp_iface->cache_hit_ratio);
		sprintf (msg4, "\tNumber of interface channels: %d", temp_iface->num_iface_channels);
		
		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, msg4, OPC_NIL);
		
		for (chan_i = 0; chan_i < temp_iface->num_iface_channels; chan_i++)
			{	
			sprintf (msg0, "\tInterface Channel Index: %d", temp_iface->iface_channels [chan_i].index);
			sprintf (msg1, "\t\tNumber of Disks attached: %d", 
											temp_iface->iface_channels [chan_i].num_disks_on_channel);
			op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
			
			for (disk_i = 0; disk_i < temp_iface->iface_channels [chan_i].num_disks_on_channel; disk_i++)
				{
				temp_disk = temp_iface->iface_channels [chan_i].disks_on_channel [disk_i];
				sprintf (msg0, "\t\tDisk Index: %d", temp_disk->index);
				sprintf (msg1, "\t\t\tName: %s", temp_disk->name);				
				sprintf (msg2, "\t\t\tAverage Seek time: %f msec", temp_disk->average_seek);
				sprintf (msg3, "\t\t\tTransfer Rate: %d bytes per second", temp_disk->transfer_rate);
				sprintf (msg4, "\t\t\tAverage Latency: %f msec", temp_disk->average_latency);
				sprintf (msg5, "\t\t\tCache hit ratio: %.3f", temp_disk->cache_hit_ratio);
				
				op_prg_odb_print_minor (msg0, msg1, msg2, msg3, msg4, msg5, OPC_NIL);
				}
			}
		}
		
	sprintf (msg0, "Number of interfaces on this server = %d", number_interfaces);
	op_prg_odb_print_minor (msg0, OPC_NIL);	
	
	for (iface_i = 0; iface_i < number_interfaces; iface_i++)
		{
		
		sprintf (msg0, "Interface Index: %d", temp_iface->index);
		sprintf (msg1, "\tName: %s", temp_iface->name);
		sprintf (msg2, "\tNumber of interface channels: %d", temp_iface->num_iface_channels);
		
		op_prg_odb_print_minor (msg0, msg1, msg2, OPC_NIL);
		}
	
	sprintf (msg0, "Number of disks on this server = %d", number_disks);
	op_prg_odb_print_minor (msg0, OPC_NIL);	

	for (disk_i = 0; disk_i < number_disks; disk_i++)
		{
		sprintf (msg0, "Disk Index = %d", disks_on_this_server [disk_i]->disk->index);
		sprintf (msg1, "\tName: %s", disks_on_this_server [disk_i]->disk->name);
		sprintf (msg2, "\tAttached to Interface: %s", disks_on_this_server [disk_i]->iface->name);
		sprintf (msg3, "\tOn Interface channel: %d", disks_on_this_server [disk_i]->iface_channel_index);	

		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, OPC_NIL);
		}
	
	/* print storage partition information parsed	*/
	sprintf (msg0, "Number of Storage Partitions defined = %d", number_storage_partitions);
	op_prg_odb_print_minor ("Storage Partition Information", "=============================", msg0, OPC_NIL);
	for (str_partn_i = 0; str_partn_i < number_storage_partitions; str_partn_i++)
		{
		sprintf (msg0, "Index: %d\tName: %s (has %srequested write caching)", storage_partitions [str_partn_i].partition_index, 
													storage_partitions [str_partn_i].partition_name,
													(storage_partitions [str_partn_i].write_caching ? "" : "NOT "));

		/* print the replication information	*/
		if (storage_partitions [str_partn_i].replication_info != OPC_NIL)
			{
			sprintf (msg0, "\t\tNumber of Rep write, don't await completion = %d", 
							storage_partitions [str_partn_i].replication_info->num_rep_write_no_wait);
			op_prg_odb_print_minor ("\tReplication Requested", msg0, OPC_NIL);
			
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_rep_write_no_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->rep_write_no_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->rep_write_no_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}

			sprintf (msg0, "\t\tNumber of Rep write, await completion = %d\n", 
								storage_partitions [str_partn_i].replication_info->num_rep_write_wait);
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_rep_write_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->rep_write_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->rep_write_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}
		
			sprintf (msg0, "\t\tNumber of write rep, don't await completion = %d\n", 
							storage_partitions [str_partn_i].replication_info->num_write_rep_no_wait);
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_write_rep_no_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->write_rep_no_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->write_rep_no_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}

			sprintf (msg0, "\t\tNumber of write rep, await completion = %d\n", 
								storage_partitions [str_partn_i].replication_info->num_write_rep_wait);
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_write_rep_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->write_rep_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->write_rep_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}
		
			sprintf (msg0, "\t\tNumber of Simul, don't await completion = %d\n", 
							storage_partitions [str_partn_i].replication_info->num_simultaneous_no_wait);
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_simultaneous_no_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->simultaneous_no_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->simultaneous_no_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}

			sprintf (msg0, "\t\tNumber of Simul, await completion = %d\n", 
								storage_partitions [str_partn_i].replication_info->num_simultaneous_wait);
			for (rep_i = 0; rep_i < storage_partitions [str_partn_i].replication_info->num_simultaneous_wait; rep_i++)
				{
				sprintf (msg0, "\t\trow %d remote server %s remote partition %s\n", rep_i,
					storage_partitions [str_partn_i].replication_info->simultaneous_wait [rep_i]->server_name, 
					storage_partitions [str_partn_i].replication_info->simultaneous_wait [rep_i]->partition_name);
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}
			}
		
		switch (storage_partitions [str_partn_i].partition_type)
			{
			case ServerC_Storage_Partition_Local:
			sprintf (msg1, "Local Partition: Number of Disks configured = %d", 
												storage_partitions [str_partn_i].local_storage->num_disks);
			op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
			
			for (disk_i = 0; disk_i < storage_partitions [str_partn_i].local_storage->num_disks; disk_i++)
				{
				sprintf (msg0, "Disk Name: %s \tIndex: %d", 
							storage_partitions [str_partn_i].local_storage->disks [disk_i].disk_name,
							storage_partitions [str_partn_i].local_storage->disks [disk_i].disk_index);
				
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}
			
			switch (storage_partitions [str_partn_i].local_storage->raid_configuration)
				{
				case ServerC_Disk_Raid_None:
				op_prg_odb_print_minor ("Raid Configuration: None", OPC_NIL);
				break;
				case ServerC_Disk_Raid_0:
				op_prg_odb_print_minor ("Raid Configuration: Raid 0", OPC_NIL);
				break;
				case ServerC_Disk_Raid_1:
				op_prg_odb_print_minor ("Raid Configuration: Raid 1", OPC_NIL);
				break;
				case ServerC_Disk_Raid_0plus1:
				op_prg_odb_print_minor ("Raid Configuration: Raid 0+1", OPC_NIL);
				break;
				case ServerC_Disk_Raid_5:
				op_prg_odb_print_minor ("Raid Configuration: Raid 5", OPC_NIL);
				break;
				case ServerC_Disk_Raid_5_Read_Verify:
				op_prg_odb_print_minor ("Raid Configuration: Raid 5 (Read Verify)", OPC_NIL);
				break;
				}
				
			if (storage_partitions [str_partn_i].local_storage->raid_configuration != ServerC_Disk_Raid_None)
				{
				sprintf (msg0, "RAID Stripe Size: %d", storage_partitions [str_partn_i].local_storage->raid_stripe_size);
#if 0
				sprintf (msg1, "RAID Implementation: %s", 
					(storage_partitions [str_partn_i].local_storage->raid_implementation == 0 ? "Hardware" : "Software"));
				sprintf (msg2, "RAID Access Job: %s", 
					(storage_partitions [str_partn_i].local_storage->raid_access_job_name == OPC_NIL ? "None" :
						storage_partitions [str_partn_i].local_storage->raid_access_job_name));
#endif
				sprintf (msg1, "I/O delay scaling factor: %f", 
													storage_partitions [str_partn_i].local_storage->io_delay_scaling_factor);
				
				op_prg_odb_print_minor (msg0, msg1, OPC_NIL, OPC_NIL);
				}
			
			break;
			
			case ServerC_Storage_Partition_Measured:
			sprintf (msg1, "\tMeasured Transfer Rate: %f", storage_partitions [str_partn_i].measured->transfer_rate); 
			
			op_prg_odb_print_minor (msg0, "Measured Access", msg1, OPC_NIL);
			break;
			
			case ServerC_Storage_Partition_Remote:
			sprintf (msg1, "\tRemote Server: %s", storage_partitions [str_partn_i].remote_storage->server_name);
			sprintf (msg2, "\tRemote Partition: %s", storage_partitions [str_partn_i].remote_storage->partition_name);
			
			switch (storage_partitions [str_partn_i].remote_storage->access_method)
				{
				case ServerC_RSA_Method_iSCSI:
				strcpy (msg3, "\tRemote Access Method: iSCSI");
				break;
					
				case ServerC_RSA_Method_FC:
				strcpy (msg3, "\tRemote Access Method: FC");
				break;
				}
			
			sprintf (msg4, "\tRemote Access Transport protocol: %s", 
							storage_partitions [str_partn_i].remote_storage->access_proto_name);
			
			sprintf (msg5, "\tType of Service requested: %s", 
								ip_qos_tos_value_to_tos_name_convert (storage_partitions [str_partn_i].remote_storage->tos));
			
			op_prg_odb_print_minor (msg0, "Remote Access", msg1, msg2, msg3, msg4, msg5, OPC_NIL);
			break;
			}
		}

	sprintf (msg0, "Number of Jobs on this server = %d", number_jobs);
	op_prg_odb_print_minor (msg0, OPC_NIL);
	
	for (job_i = 0; job_i < number_jobs; job_i++)
		{		
		sprintf (msg0, "Job index: %d", jobs_on_this_server [job_i]->index);														
		sprintf (msg1, "\tname: %s", jobs_on_this_server [job_i]->job_name);
		sprintf (msg2, "\tCPU Partition name: %s", jobs_on_this_server [job_i]->cpu_partition_name);
		
		sprintf (msg3, "\tNumber of Read Storage Partition Distributions = %d", 
												jobs_on_this_server [job_i]->num_read_partn_distributions);
		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, OPC_NIL);
		
		for (disk_i = 0; disk_i < jobs_on_this_server [job_i]->num_read_partn_distributions; disk_i++)
			{
			sprintf (msg0, "\tStorage Index: %d", 
				jobs_on_this_server [job_i]->read_partn_distributions [disk_i]->storage_index);
			sprintf (msg1, "\t\tStorage Name: %s", 
				jobs_on_this_server [job_i]->read_partn_distributions [disk_i]->storage_name);
			sprintf (msg2, "\t\tAccess Ratio: %f", 
				jobs_on_this_server [job_i]->read_partn_distributions [disk_i]->ratio);
			
			op_prg_odb_print_minor (msg0, msg1, msg2, OPC_NIL);
			}
		sprintf (msg0, "Number of Write Storage Partition Distributions = %d", 
												jobs_on_this_server [job_i]->num_write_partn_distributions);
		op_prg_odb_print_minor (msg0, OPC_NIL);
		
		for (disk_i = 0; disk_i < jobs_on_this_server [job_i]->num_write_partn_distributions; disk_i++)
			{
			sprintf (msg0, "\tStorage Index: %d", 
				jobs_on_this_server [job_i]->write_partn_distributions [disk_i]->storage_index);
			sprintf (msg1, "\t\tStorage Name: %s", 
				jobs_on_this_server [job_i]->write_partn_distributions [disk_i]->storage_name);
			sprintf (msg2, "\t\tAccess Ratio: %f", 
				jobs_on_this_server [job_i]->write_partn_distributions [disk_i]->ratio);
			
			op_prg_odb_print_minor (msg0, msg1, msg2, OPC_NIL);
			}		
		}
	
	FOUT;
	}

/* Once the Advanced Server Configuration attributes have been parsed, configuration does not	*/
/* change during the simulation run-time. Hence the Job/Interface/Disk lists can be converted	*/
/* to dynamically allocated arrays, this would move the overhead of calling op_prg_list_access	*/
/* during event processing to configuration parse time. 										*/
static void
server_mgr_convert_lists_into_arrays (void)
	{
	int		job_i;
	int		iface_i;
	int		disk_i;
	
	/** convert job_list to an array of ServerT_Job's 					**/ 
	/** convert ifaces_list to an array of ServerT_Disk_Interface's		**/
	/** convert disks_list to an array of ServerT_Disk_Table_Entry's	**/
	FIN (server_mgr_convert_lists_into_arrays (void));
	
	jobs_on_this_server = OPC_NIL;
	ifaces_on_this_server = OPC_NIL;
	disks_on_this_server = OPC_NIL;
	
	if ((number_jobs = op_prg_list_size (job_list)) > 0)
		{
		jobs_on_this_server = (ServerT_Job **) prg_cmo_alloc (cmo_handle,
													sizeof (ServerT_Job *) * number_jobs);
		}	
	for (job_i = 0; job_i < number_jobs; job_i++)
		{
		jobs_on_this_server [job_i] = (ServerT_Job *) op_prg_list_remove (job_list, OPC_LISTPOS_HEAD);
		}
	op_prg_list_free (job_list);
	job_list = OPC_NIL;
	
	if (number_interfaces != op_prg_list_size (ifaces_list))
		{
		/* verify that the number of interfaces in the ifaces_list and the next iface index match */
		server_mgr_error ("Number of interfaces in the ifaces_list and count maintained do not tally.", 
							"Report error to OPNET Technical Support", "");
		}
	
	if (number_interfaces > 0)
		{
		ifaces_on_this_server = (ServerT_Disk_Interface **) prg_cmo_alloc (cmo_handle,
										sizeof (ServerT_Disk_Interface *) * number_interfaces);
		}
	for (iface_i = 0; iface_i < number_interfaces; iface_i++)
		{
		ifaces_on_this_server [iface_i] = (ServerT_Disk_Interface *) op_prg_list_remove (ifaces_list, OPC_LISTPOS_HEAD);
		}
	op_prg_list_free (ifaces_list);
	ifaces_list = OPC_NIL;
	   
	if (number_disks != op_prg_list_size (disks_list))
		{
		/* verify that the number of disks in the disks_list and the next disk index match */
		server_mgr_error ("Number of disks in the ifaces_list and count maintained do not tally.", 
							"Report error to OPNET Technical Support", "");
		}
	
	if (number_disks > 0)
		{
		disks_on_this_server = (ServerT_Disk_Table_Entry **) prg_cmo_alloc (cmo_handle,
										sizeof (ServerT_Disk_Table_Entry *) * number_disks);
		}
	for (disk_i = 0; disk_i < number_disks; disk_i++)
		{
		disks_on_this_server [disk_i] = (ServerT_Disk_Table_Entry *) op_prg_list_remove (disks_list, OPC_LISTPOS_HEAD);
		}
	op_prg_list_free (disks_list);
	disks_list = OPC_NIL;
	
	FOUT;
	}


static void
server_mgr_specs_parse (void)
	{
	Objid       adv_server_config_objid  			= OPC_OBJID_INVALID;
	Objid       adv_server_config_row_objid  		= OPC_OBJID_INVALID;
	char		server_type[1024];

	/** Procedure to parse the specifications of the resource 	**/
	/** that this module characterizes. 						**/
	FIN (server_mgr_specs_parse (void))

	/* What mode are we running in ? */
	op_ima_obj_attr_get (my_mod_id, "Compatibility Mode", &compatibility_mode);

	if (compatibility_mode == ServerC_Mode_Detailed)
		{
		/* parse the Advanced Server Configuration */
		op_ima_obj_attr_get (my_mod_id, "Advanced Server Configuration", &adv_server_config_objid);
		if (adv_server_config_objid == OPC_OBJID_INVALID)
			{
			/* print a log message and end simulation */
			server_log_adv_server_config_error ("Unable to get Advanced Server Configuration");
			server_mgr_error ("Unable to read \"Advanced Server Configuration\" Attribute", 
								"Please refer to the Simulation Log messages for details", OPC_NIL);
			}
		
		adv_server_config_row_objid = op_topo_child (adv_server_config_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the CPU definition */
		op_ima_obj_attr_get (adv_server_config_row_objid, "Server Type", server_type);
		server_type_ptr = (char *) prg_cmo_alloc (cmo_handle, strlen (server_type) + 1);
		strcpy (server_type_ptr, server_type);
		
		/* Parse the CPU partition information contained in the "CPU Partitions" compound attribute */
		server_mgr_cpu_partitions_parse (adv_server_config_row_objid);
		
		/* Parse the "Local Storage Subsystem" compound attribute */
		server_mgr_local_storage_subsystem_parse (adv_server_config_row_objid);

		/* Parse the "Calibration" compound attribute - sets the server_wide_calibration state var	*/
		server_mgr_calibration_parse (adv_server_config_row_objid, &server_wide_calibration);
		
		/* Parse the "Auto-Calibration" compund attribute */
		server_mgr_autocalibration_parse (adv_server_config_row_objid);
		
		/* Get the system job definitions */
		server_mgr_specs_parse_jobs (adv_server_config_row_objid);

		/* Parse the Local/Remote/Measured storage information from the "Storage Partitions" attribute */
		server_mgr_storage_partitions_parse (adv_server_config_row_objid);

		/* all the data has now been parsed, configuration does not change beyond this point		*/
		/* convert the job list, interface list and disk list to dynamically allocated arrays		*/
		/* so that we don't have to call op_prg_list_access, every time we access their elements	*/
		server_mgr_convert_lists_into_arrays ();
		
		if (trace_job_manager)
			{
			server_mgr_print_advanced_server_configuration ();
			}		
		}

	/* Done parsing	*/
	FOUT;
	}


static void
server_mgr_specs_parse_paging (Objid cpu_partition_objid, ServerT_Paging_System* paging_system)
	{
	char		dist_string [256];
	Objid       paging_params_objid  		= OPC_OBJID_INVALID;
	Objid       storage_access_params_objid	= OPC_OBJID_INVALID;
    Objid       ith_row_objid    			= OPC_OBJID_INVALID;

	/** Procedure to parse the specifications of the paging system 	**/
	FIN (server_mgr_specs_parse_paging (cpu_partition_objid, paging_system));

	/* Get a handle to the paging system parameters specification	*/
	op_ima_obj_attr_get (cpu_partition_objid, "Paging System Definitions", &paging_params_objid);
	
	ith_row_objid = op_topo_child (paging_params_objid, OPC_OBJTYPE_GENERIC, 0);
	
    /* Obtain the amount of CPU used by a single paging operation */
    op_ima_obj_attr_get (ith_row_objid, "Average CPU Time", dist_string);
	paging_system->cpu_time = oms_dist_load_from_string (dist_string);
	
	/* Inidicate that the scaling factor as not yet been computed */
	paging_system->scaling_factor = -1;

    /* The average number of reads represented by a single paging operation */
    op_ima_obj_attr_get (ith_row_objid, "Page I/O Read Count", dist_string); 
	paging_system->storage_reads = oms_dist_load_from_string (dist_string);

    /* The average number of writes represented by a single paging operation */
    op_ima_obj_attr_get (ith_row_objid, "Page I/O Write Count", dist_string); 
	paging_system->storage_writes = oms_dist_load_from_string (dist_string);
	
	/* Page sizes are fixed for a given operating system/architecture */
    op_ima_obj_attr_get (ith_row_objid, "Page Size", &(paging_system->page_size));
	
	/* Find out which storage partitions are being accessed */
    op_ima_obj_attr_get (ith_row_objid, "Storage Access Distribution", &storage_access_params_objid);
	paging_system->storage_distributions = server_mgr_parse_storage_distribution (storage_access_params_objid,
																&(paging_system->num_storage_distributions));

	/* Not all page faults generate an I/O */
    op_ima_obj_attr_get (ith_row_objid, "Hard Fault Percentage", &(paging_system->hard_faults));
	
	/* Done parsing	*/
	FOUT;
	}

static void
server_mgr_single_cpu_partition_parse (Objid cpu_partition_objid, 
										ServerT_CPU_Partition_Description* partition)
	{
	Objid       cpu_list_objid  	= OPC_OBJID_INVALID;
	Objid		cpu_range_objid		= OPC_OBJID_INVALID;
	char		attr_string [512];
	int			cpu_list_i;
	int			count;
	int			cpu_index;
	
	
	/** Procedure to parse a single entry of the "CPU Partitions" compound attribute **/
	FIN (server_mgr_single_cpu_partition_parse (cpu_partition_objid, partition));
	
	/* Each Partition is identified by a unique Partition Name */
	op_ima_obj_attr_get (cpu_partition_objid, "Name", attr_string);
	partition->partition_name = (char *)  prg_cmo_alloc (cmo_handle, sizeof (char) * (strlen (attr_string) + 1));
	strcpy (partition->partition_name, attr_string);
	
	op_ima_obj_attr_get (cpu_partition_objid, "CPU List", &cpu_list_objid);
	count = op_topo_child_count (cpu_list_objid, OPC_OBJTYPE_GENERIC);
	if (count == 0)
		{
		server_log_adv_server_config_error ("The CPU List has to have at least one range");
		server_mgr_error ("The CPU List of a CPU Partition definition has to have at least one range", 
						  "Please refer to the Simulation Log messages for details", OPC_NIL);
		}
	   
	partition->partition_cpu_list_size = count;  
	partition->partition_cpus = (ServerT_CPU_Range *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_CPU_Range) * count);
	for (cpu_list_i = 0; cpu_list_i < count; cpu_list_i++)
		{
		cpu_range_objid = op_topo_child (cpu_list_objid, OPC_OBJTYPE_GENERIC, cpu_list_i);
		
		op_ima_obj_attr_get (cpu_range_objid, "Start CPU", &cpu_index);
		partition->partition_cpus [cpu_list_i].start_index = cpu_index;
		
		op_ima_obj_attr_get (cpu_range_objid, "End CPU", &cpu_index);
		partition->partition_cpus [cpu_list_i].end_index = cpu_index;							 
		}
	
	op_ima_obj_attr_get (cpu_partition_objid, "Operating System", attr_string);
	partition->partition_os = (char *)  prg_cmo_alloc (cmo_handle, sizeof (char) * (strlen (attr_string) + 1));
	strcpy (partition->partition_os, attr_string);
	
	partition->partition_paging_system = 
		(ServerT_Paging_System *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Paging_System));
	
	/* Get the paging system specification for this CPU partition */
	server_mgr_specs_parse_paging (cpu_partition_objid, partition->partition_paging_system);
	
	FOUT;	
	}

static void
server_mgr_cpu_partitions_parse (Objid adv_server_config_objid)
	{
	Objid       cpu_partitions_objid  	= OPC_OBJID_INVALID;
    Objid       ith_row_objid    		= OPC_OBJID_INVALID;
	char		msg_string [512];
	int			partn_i;
	int			partn_j;
	Boolean		default_partition_defined = OPC_FALSE;
	
	
	/** Procedure to parse the "CPU Partitions" compound attribute **/
	FIN (server_mgr_cpu_partitions_parse (adv_server_config_objid));
	
	/* Get a handle to the CPU Partitions specification 	*/
	op_ima_obj_attr_get (adv_server_config_objid, "CPU Partitions", &cpu_partitions_objid);
	if (cpu_partitions_objid == OPC_OBJID_INVALID)
		{
		/* print a log message and end simulation */
		server_log_adv_server_config_error ("Unable to get Advanced Server Configuration -> CPU Partitions");
		server_mgr_error ("Unable to read \"Advanced Server Configuration\" -> \"CPU Partitions\" Attribute", 
							"Please refer to the Simulation Log messages for details", OPC_NIL);
		}
	
	number_cpu_partitions = op_topo_child_count (cpu_partitions_objid, OPC_OBJTYPE_GENERIC);
	
	if (number_cpu_partitions == 0)
		{
		server_log_adv_server_config_error ("At least Default CPU partition must be defined");
		server_mgr_error ("No CPU partitions have been defined", 
						  "A Default partition (identified by name = \"Default\") has to be defined",
						  "Please refer to the Simulation Log messages for details");
		}
	
	cpu_partitions = (ServerT_CPU_Partition_Description *)  prg_cmo_alloc (cmo_handle, 
						sizeof (ServerT_CPU_Partition_Description) * number_cpu_partitions);
	
	for (partn_i = 0; partn_i < number_cpu_partitions; partn_i++)
		{		
		/* Each row of this attribute characterizes a CPU partition 	*/
		ith_row_objid = op_topo_child (cpu_partitions_objid, OPC_OBJTYPE_GENERIC, partn_i);
		
		cpu_partitions [partn_i].partition_index = partn_i;
		server_mgr_single_cpu_partition_parse (ith_row_objid, &(cpu_partitions [partn_i]));
		
		/* Check if Partition name is unique */
		for (partn_j = 0; partn_j < partn_i; partn_j++)
			{
			if (strcmp (cpu_partitions [partn_i].partition_name, cpu_partitions [partn_j].partition_name) == 0)
				{
				/* Name not unique, print error log and exit 	*/
				sprintf (msg_string, 
					"CPU Partition Name \"%s\" used more than once.", cpu_partitions [partn_i].partition_name);
				server_log_adv_server_config_error (msg_string);
				server_mgr_error (msg_string, "Please refer to the Simulation Log messages for details", OPC_NIL);
				}
			}
		/* Check if this is the "Default" partition 	*/
		if (strcmp (cpu_partitions [partn_i].partition_name, "Default") == 0)
			{
			default_partition_defined = OPC_TRUE;
			}
		}
	
	/* A Default partition (identified by name = "Default") has to be defined 	*/
	if (default_partition_defined == OPC_FALSE)
		{
		server_log_adv_server_config_error ("Default CPU partition has NOT be defined");
		server_mgr_error ("Default CPU partition has NOT be defined", 
						  "A Default partition (identified by name = \"Default\") has to be defined",
						  "Please refer to the Simulation Log messages for details");
		}
		
	FOUT;
	}

static int				
server_mgr_find_cpu_partition_index (const char* cpu_partition_name)
	{
	int 		index = -1;
	int			partn_i;
	
	/** returns the index of the CPU partition if a partition by name 	**/
	/** 'cpu_partition_name' exists, else returns -1.					**/
	FIN (server_mgr_find_cpu_partition_index (cpu_partition_name));
	
	for (partn_i = 0; partn_i < number_cpu_partitions; partn_i++)
		{
		if (strcmp (cpu_partitions [partn_i].partition_name, cpu_partition_name) == 0)
			{
			index = partn_i;
			break;
			}
		}
	
	FRET (index);
	}

static void				
server_mgr_calibration_parse (Objid higher_config_objid, ServerT_Calibration * calibration_ptr)
	{
	Objid       		calibration_objid  	= OPC_OBJID_INVALID;
	Objid       		row_objid    	= OPC_OBJID_INVALID;
	
	char				dist_string [256];
	double				io_delay;
	
	/** This function is used for reading the Calibration compound attribute	**/
	/** both at the Server-Wide level and for each job. The attribute names are	**/
	/** assumed to be in sync. Further it is assumed that the "Same as Server-	**/
	/** Wide" symbolic names are allowed only at the job level.					**/
	FIN (server_mgr_calibration_parse (higher_config_objid));
	
	if (calibration_ptr == OPC_NIL)
		{
		/* This function sets the calibration settings in the pointer passed	*/
		/* it cannot be null. This should never happen.							*/
		server_mgr_error ("Unable to read Calibration Settings", "Illegal parameter passed to the function", "");
		FOUT;
		}
	
	/* Get a handle to the Calibration specification	*/
	op_ima_obj_attr_get_objid (higher_config_objid, "Calibration", &calibration_objid);
	
	/* The Calibration compound has only one row       */
	row_objid = op_topo_child (calibration_objid, OPC_OBJTYPE_GENERIC, 0);
		
	/* Retrieve the Job Completion Delay */
	op_ima_obj_attr_get_str (row_objid, "Job Completion Delay", 255, dist_string); 
	if (strcmp (dist_string, "ServerWide") == 0)
		{
		/* Use the value specified in the server wide configuration	*/
		calibration_ptr->m_completion_delay_dist_hdl = server_wide_calibration.m_completion_delay_dist_hdl;
		}
	else
		{
		calibration_ptr->m_completion_delay_dist_hdl = oms_dist_load_from_string (dist_string);
		}
	
	/* Obtain the I/O delay scaling factor */
	op_ima_obj_attr_get_dbl (row_objid, "I/O Delay", &io_delay);

	/* Since IO delay value is a double it is not appropriate to check for	*/
	/* the value being equal to 1.0, hence checking for less than 0			*/
	if (io_delay < 0)
		{
		/* Use the value specified in the server wide configuration	*/
		calibration_ptr->m_io_delay_scaling_factor = server_wide_calibration.m_io_delay_scaling_factor;
		}
	else
		{
		/* Save the specified percentage as a scaling factor	*/
		calibration_ptr->m_io_delay_scaling_factor = io_delay / 100.0;
		}
	
	FOUT;
	}

static void				
server_mgr_autocalibration_parse (Objid higher_config_objid)
	{
	Objid       		row_objid    	= OPC_OBJID_INVALID;
	Objid				auto_calibration_objid = OPC_OBJID_INVALID;
	
	FIN (server_mgr_autocalibration_parse (higher_config_objid));
	
	/* Get a handle to the auto-calibration specification */
	op_ima_obj_attr_get_objid (higher_config_objid, "Auto-Calibration", &auto_calibration_objid);
	
	/* The Auto-Calibration only has one row */
	row_objid = op_topo_child (auto_calibration_objid, OPC_OBJTYPE_GENERIC, 0);
	
	server_calibrate_parameters = (ServerT_Calibration_Params *) prg_cmo_alloc (cmo_handle, sizeof (ServerT_Calibration_Params));
	
	/* Obtain calibration simulation flag */
	op_ima_obj_attr_get_int32 (row_objid, "Calibrate", &(server_calibrate_parameters->calibrate_model));
	
	op_ima_obj_attr_get_dbl (row_objid, "Sampling Interval", &(server_calibrate_parameters->sampling_interval));
	op_ima_obj_attr_get_dbl (row_objid, "Proportional Band", &(server_calibrate_parameters->proportional_band));
	op_ima_obj_attr_get_dbl (row_objid, "Integral Constant", &(server_calibrate_parameters->integral_constant));
	op_ima_obj_attr_get_dbl (row_objid, "Derivative Constant", &(server_calibrate_parameters->derivative_constant));
	op_ima_obj_attr_get_dbl (row_objid, "% Error Threshold", &(server_calibrate_parameters->error_threshold));
	op_ima_obj_attr_get_dbl (row_objid, "Max Calibration Time (seconds)", &(server_calibrate_parameters->max_calibration_time));
	
	/* Error threshold is entered as a percent divide by 100 to use internaly */
	server_calibrate_parameters->error_threshold /= 100;
	FOUT;
	}
	
static void
server_mgr_specs_parse_jobs (Objid adv_server_config_objid)
	{
	char				dist_string [256];
	Objid       		job_params_objid  	= OPC_OBJID_INVALID;
    Objid       		ith_row_objid    	= OPC_OBJID_INVALID;
	
	int					count;
	int					job_i;
	char				msg_string [1024];
	
	ServerT_Job*		job;			/* Description of a single job */
	ServerT_Job*		global_job_ptr;	/* Descriptions in the server attributes */
	
	/** Procedure to parse the specifications of the server jobs **/
	FIN (server_mgr_specs_parse_jobs (adv_server_config_objid));
		
	/* Create the empty list */
	job_list = op_prg_list_create ();

	/* Get a handle to the JOb Definition parameters specification	*/
	op_ima_obj_attr_get (adv_server_config_objid, "Job Definitions", &job_params_objid);
	
	/* Create an entry for each entry in the table */
	count = op_topo_child_count (job_params_objid, OPC_OBJTYPE_GENERIC);
	for (job_i = 0; job_i < count; job_i++)
		{
		job = (ServerT_Job *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Job));
	
		/* Each row of this attribute characterizes a resource of       */
		/* specific type. Get the first row.                            */
		ith_row_objid = op_topo_child (job_params_objid, OPC_OBJTYPE_GENERIC, job_i);
		
		/* Retrieve the job name */
		op_ima_obj_attr_get (ith_row_objid, "Name", dist_string); 
		job->job_name = (char *)  prg_cmo_alloc (cmo_handle, (strlen (dist_string) + 1) * sizeof (char));
		strcpy (job->job_name, dist_string);
		
		/* Find the job in the global job table */
		global_job_ptr = server_lookup_job_type (job->job_name);
		if (global_job_ptr == OPC_NIL)
			{
			server_log_job_config (job->job_name);
			server_mgr_error ("Unable to find entry for job", job->job_name, "Entry must exist - See the Simulation Log messages for details");
			}
		
		/* Copy the relavent information */
		job->job_class = global_job_ptr->job_class;
		job->measured_system = global_job_ptr->measured_system;
		job->cpu_time = global_job_ptr->cpu_time;
		job->page_faults = global_job_ptr->page_faults;
		job->disk_reads = global_job_ptr->disk_reads;
		job->disk_writes = global_job_ptr->disk_writes;
		job->read_block_size = global_job_ptr->read_block_size;
		job->write_block_size = global_job_ptr->write_block_size;
		job->memory_size = global_job_ptr->memory_size;
		job->rss = global_job_ptr->rss;
		job->memory_persistence = global_job_ptr->memory_persistence;

		/* Indicate that the scaling factor hasn't yet been computed 	*/
		job->scaling_factor = -1;
		
		/* There are no active job instances							*/
		job->active_count = 0;
		
		/* And none have been created so far.							*/
		job->total_instance_count = 0;
		
		/* Initialize the decimal residue of IO sizes 					*/
		job->n_reads_decimal_residue = 0.0;
		job->n_writes_decimal_residue = 0.0;
		job->n_page_faults_decimal_residue = 0.0;

		/* Identify the CPU Partition to which this job is assigned		*/
		op_ima_obj_attr_get (ith_row_objid, "CPU Partition", dist_string);
		job->cpu_partition_name = 
			(char *)  prg_cmo_alloc (cmo_handle, sizeof (char) * (strlen (dist_string) + 1));
		strcpy (job->cpu_partition_name, dist_string);
		
		/* Identify the CPU Partition's index in the list of CPU Partitions defined on this node	*/
		job->cpu_partition_index = server_mgr_find_cpu_partition_index (job->cpu_partition_name);
		
		if (job->cpu_partition_index == -1)
			{
			/* Invalid CPU partition name specified, report error and exit 	*/
			sprintf (msg_string, 
				"Undefined CPU Partition Name \"%s\" specified for job \"%s\".", 
				job->cpu_partition_name, job->job_name);
			server_log_adv_server_config_error (msg_string);
			server_mgr_error (msg_string, "Please refer to the Simulation Log messages for details", OPC_NIL);
			
			}
		
		/* Obtain the job's priority */
		op_ima_obj_attr_get (ith_row_objid, "Priority", &(job->job_priority));

		/* Read the disk information */
		server_mgr_parse_disk_io (job, ith_row_objid);

		/* Read the instance creation information */
		server_mgr_parse_instance_creation_mechanism (job, ith_row_objid);		

		/* Parse the "Calibration" compound attribute - sets the job level calibration */
		server_mgr_calibration_parse (ith_row_objid, &(job->calibration_settings));

		/* Parse the "Calibration" compound attribute - sets the job level calibration */
		server_mgr_threads_parse (job, ith_row_objid);

		/* Read the instance limit policy	*/
		server_mgr_parse_instance_limits (job, ith_row_objid);
		
		/* Add the job to the list */
		job->index = op_prg_list_size (job_list);
		op_prg_list_insert (job_list, job, OPC_LISTPOS_TAIL);
		}

	/* for now adding the remote access job on all the server nodes, however, 	*/
	/* the job can later be added to only those nodes that export storage		*/
	/* that is some attribute that can tell us if remote_storage_server should	*/
	/* be run on this node.														*/
	server_mgr_add_remote_access_job ();

	/* Done parsing	*/
	FOUT;
	}

static void
server_mgr_threads_parse (ServerT_Job* job_ptr, Objid job_row_objid)
	{
	ServerT_Job_Threads*		job_threads_ptr 	= OPC_NIL;
	ServerT_Thread*				thread_ptr			= OPC_NIL;
	int							i					= 0;
	Objid						threads_attr_objid	= OPC_OBJID_INVALID;
	Objid						thread_spec_objid	= OPC_OBJID_INVALID;
	
	/** This function parses the "Threads" attribute of the Job Definition **/
	FIN (server_mgr_threads_parse (job_ptr, job_row_objid));
	
	/* Get the threads attribute */
	op_ima_obj_attr_get (job_row_objid, "Threads", &threads_attr_objid);

	/* Allocate memory for the threads */
	job_threads_ptr = (ServerT_Job_Threads*) op_prg_cmo_alloc (cmo_handle, sizeof(ServerT_Job_Threads));

	/* Get the number of rows in the threads attribute */
	job_threads_ptr->num_threads = op_topo_child_count (threads_attr_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create an array for the threads */
	job_threads_ptr->threads_pptr = (ServerT_Thread**) op_prg_cmo_alloc (cmo_handle, sizeof(ServerT_Thread*)*(job_threads_ptr->num_threads));
	
	/* Initialize the weight */
	job_threads_ptr->total_weight = 0;
	
	/* Get the specifications for each thread */
	for (i =0; i < job_threads_ptr->num_threads; i++)
		{
		/* Get a thread specification */
		thread_spec_objid = op_topo_child (threads_attr_objid, OPC_OBJTYPE_GENERIC, i);
		
		/* Allocate memory for the thread */
		thread_ptr = (ServerT_Thread*) op_prg_cmo_alloc (cmo_handle, sizeof(ServerT_Thread));

		/* Get the ID of the thread */
		op_ima_obj_attr_get (thread_spec_objid, "ID", &(thread_ptr->id));
		
		/* Get the weight of the thread */
		op_ima_obj_attr_get (thread_spec_objid, "Weight", &(thread_ptr->weight));
		
		/* Set this thread in the job */
		job_threads_ptr->threads_pptr[i] = thread_ptr;
		
		/* Increment the total weight */
		job_threads_ptr->total_weight += thread_ptr->weight;
		}
	
	/* Set the threads in the job */
	job_ptr->job_threads_ptr = job_threads_ptr;
	
	FOUT;
	}

static void				
server_mgr_add_remote_access_job (void)
	{
	ServerT_Job*	job;			/* Description of a single job */
	ServerT_Job*	global_job_ptr;	/* Descriptions in the server attributes */

	/** Add the remote access job, the job will be created by Server_Create_Dynamic_Job		**/
	/** some of the server specific information will be specified by the caller of the api.	**/
	/** This includes Job priority, and Storage Read/Write Access distribution. Other 		**/
	/** attributes need to be initialized here.												**/
	FIN (server_mgr_add_remote_access_job ());
	
	job = (ServerT_Job *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Job));
	job->job_name = (char *)  prg_cmo_alloc (cmo_handle, (strlen (ServerC_Remote_Disk_Access_Job_Name) + 1) * sizeof (char));
	strcpy (job->job_name, ServerC_Remote_Disk_Access_Job_Name);
	
	/* Find the job in the global job table */
	global_job_ptr = server_lookup_job_type (job->job_name);
	if (global_job_ptr == OPC_NIL)
		{
		server_log_job_config (job->job_name);
		server_mgr_error ("Unable to find entry for job", job->job_name, "Entry must exist - See the Simulation Log messages for details");
		}
	
	/* Copy the relavent information */
	job->job_class = global_job_ptr->job_class;
	job->measured_system = global_job_ptr->measured_system;
	job->cpu_time = global_job_ptr->cpu_time;
	job->page_faults = global_job_ptr->page_faults;
	job->disk_reads = global_job_ptr->disk_reads;
	job->disk_writes = global_job_ptr->disk_writes;
	job->read_block_size = global_job_ptr->read_block_size;
	job->write_block_size = global_job_ptr->write_block_size;
	job->memory_size = global_job_ptr->memory_size;
	job->rss = global_job_ptr->rss;
	job->memory_persistence = global_job_ptr->memory_persistence;

	/* The following will be specified in Server_Create_Dynamic_Job	*/	
	job->scaling_factor = -1; /* Indicate that the scaling factor hasn't yet been computed */
	job->active_count = 0; /* and there are no jobs active */
	job->job_priority = 0;
	job->num_read_partn_distributions = 0;
	job->read_partn_distributions = OPC_NIL;
	job->num_write_partn_distributions = 0;
	job->write_partn_distributions = OPC_NIL;
	
	/* Initialize the remaining	*/
	job->cpu_partition_name = 
			(char *)  prg_cmo_alloc (cmo_handle, sizeof (char) * (strlen ("Default") + 1));
	strcpy (job->cpu_partition_name, "Default");
	job->cpu_partition_index = server_mgr_find_cpu_partition_index (job->cpu_partition_name);
	
	/* set the "Job Interarrival Time" to "None"	*/
	job->once_only = OPC_FALSE; 
	job->interarrival = OPC_NIL;
	
	job->calibration_settings = server_wide_calibration;
	
	job->connection_limit = 0; /* Infinite */
	job->connection_policy = ServerC_Connection_Queue_Requests;
	job->interprocess = oms_dist_load_from_string ("constant (0)");

	/* Add the job to the list */
	job->index = op_prg_list_size (job_list);
	op_prg_list_insert (job_list, job, OPC_LISTPOS_TAIL);
	
	FOUT;
	}

static void
server_mgr_parse_instance_limits (ServerT_Job *	job, Objid limit_table)
	{
	Objid       limits_params_objid = OPC_OBJID_INVALID;
	Objid       ith_row_objid       = OPC_OBJID_INVALID;
	int			limits_i;
	int			count;
	char		dist_string [256];

	/** Parse the job's instance limit settings **/
	FIN (server_mgr_parse_instance_limits (job, limit_table))
	
	op_ima_obj_attr_get (limit_table, "Transaction Limits", &limits_params_objid);
	
	/* Step through the table rows */
	count = op_topo_child_count (limits_params_objid, OPC_OBJTYPE_GENERIC);
	for (limits_i = 0; limits_i < count; limits_i++)
		{
		ith_row_objid = op_topo_child (limits_params_objid, OPC_OBJTYPE_GENERIC, limits_i);
		
		/* What is the maximum amount of connections allowed ? */
		op_ima_obj_attr_get (ith_row_objid, "Instance Limit", &(job->connection_limit));
		
		/* What do we do when we reach that limit ? */
		op_ima_obj_attr_get (ith_row_objid, "Instance Limit Policy", &(job->connection_policy));
		
		/* Any wait between the jobs? */
		op_ima_obj_attr_get (ith_row_objid, "Job Interprocess Time", dist_string);
		job->interprocess = oms_dist_load_from_string (dist_string);
		}
	
	FOUT;
	}

static void
server_mgr_parse_instance_creation_mechanism (ServerT_Job *	job, Objid job_objid)
	{
	Objid       		instance_creation_objid = OPC_OBJID_INVALID;
	Objid				ith_row_objid = OPC_OBJID_INVALID;
	OmsT_Dist_Handle	tmp_dist_handle;
	char				dist_string [256];
	char 				tps_string [256];
	char				num_trans_string [256];
	double				duration;	
	char * 				tmp_dist_str;
	
	FIN (server_mgr_parse_instance_creation_mechanism (job, job_objid));
	
	/* Read the Instance Creation compound attribute	*/
	op_ima_obj_attr_get (job_objid, "Transaction Trigger Mechanism", &instance_creation_objid);

	/* The instance creation compound has only one row	*/
	ith_row_objid = op_topo_child (instance_creation_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the start time: first load the distribution, draw a number, destroy dist	*/
	op_ima_obj_attr_get (ith_row_objid, "Start Time", dist_string);
	if (strcmp (dist_string, "None") == 0)
		{
		job->start_time = OPC_DBL_INFINITY;
		}
	else
		{
		tmp_dist_handle = oms_dist_load_from_string (dist_string);
		job->start_time = oms_dist_nonnegative_outcome (tmp_dist_handle);
		oms_dist_destroy (tmp_dist_handle);	
		}	
	
	/* Get the duration, following similar proceedure	*/
	op_ima_obj_attr_get (ith_row_objid, "Duration", dist_string);
	if (strcmp (dist_string, "EOS") == 0)
		{
		job->end_time = SERVERC_END_TIME_END_OF_SIM;
		}
	else
		{
		tmp_dist_handle = oms_dist_load_from_string (dist_string);
		duration = oms_dist_nonnegative_outcome (tmp_dist_handle);
		oms_dist_destroy (tmp_dist_handle);
	
		/* Set the end time of the job	*/
		job->end_time = job->start_time + duration;
		}
	
	/* Read the transaction rate and the number of transactions	*/
	op_ima_obj_attr_get (ith_row_objid, "Transaction Rate", tps_string);
	op_ima_obj_attr_get (ith_row_objid, "Number of Transactions", num_trans_string);
	
	/* Identify the job type configure	*/
	if (strcmp (num_trans_string, "None") == 0)
		{
		/* Inactive job	*/
		job->inactive_job = OPC_TRUE;
		job->once_only = OPC_FALSE;
		job->interarrival = OPC_NIL;
		job->num_instances = SERVERC_INSTANCES_NONE;
		}
	else if (strcmp (num_trans_string, "Once Only") == 0)
		{
		/* Job to be started once at start time	*/		
		job->once_only = OPC_TRUE;
		job->inactive_job = OPC_FALSE;
		job->interarrival = OPC_NIL;
		job->num_instances = 1;
		}
	else if ((strcmp (tps_string, "None") == 0) || (strcmp (tps_string, "Not Used") == 0))
		{
		/* Job to be started only by applications	*/
		job->inactive_job = OPC_FALSE;
		job->once_only = OPC_FALSE;
		job->interarrival = OPC_NIL;
		
		/* Identify the number of instances			*/
		job->num_instances = server_mgr_identify_num_instances (num_trans_string);
		}
	else
		{
		/* Set the interarrival distribution and number of transactions	*/
		job->inactive_job = OPC_FALSE;
		job->once_only = OPC_FALSE;

		/* Parse the TPS distribution str, and obtain dist string expected by oms_dist api	*/
		tmp_dist_str = 	oms_tps_ia_oms_dist_str_get (tps_string);
		
		job->interarrival = OPC_NIL;		
		if (tmp_dist_str != OPC_NIL)
			{
			job->interarrival = oms_dist_load_from_string (tmp_dist_str);
			op_prg_mem_free (tmp_dist_str);
			}
		
		/* Identify the number of instances			*/
		job->num_instances = server_mgr_identify_num_instances (num_trans_string);
		}
	
	FOUT;
	}

static int
server_mgr_identify_num_instances (const char * num_trans_string)
	{
	OmsT_Dist_Handle	tmp_dist_handle;
	int 				num_instances = 0;
	
	/** Check if unlimited, else draw a random number of the requested distribution	**/
	FIN (server_mgr_identify_num_instances (num_trans_string));
	
	if (strcmp (num_trans_string, "Unlimited") == 0)
		{
		num_instances = SERVERC_INSTANCES_UNLIMITED;
		}
	else
		{
		tmp_dist_handle = oms_dist_load_from_string (num_trans_string);
		num_instances = (int) oms_dist_nonnegative_outcome (tmp_dist_handle);
		oms_dist_destroy (tmp_dist_handle);
		}
	
	FRET (num_instances);
	}
		
			
static void
server_mgr_parse_disk_io (ServerT_Job *	job, Objid disk_table)
	{
	Objid       disk_access_params_objid = OPC_OBJID_INVALID;

	FIN (server_mgr_parse_disk_io (job, disk_table))
	
	/* Find out which disks are being accessed for reading */
	op_ima_obj_attr_get (disk_table, "Storage Read Access Distribution", &disk_access_params_objid);
	job->read_partn_distributions = server_mgr_parse_storage_distribution (disk_access_params_objid,
																&(job->num_read_partn_distributions));
	/* Find out which disks are being accessed for writing */
	op_ima_obj_attr_get (disk_table, "Storage Write Access Distribution", &disk_access_params_objid);
	job->write_partn_distributions = server_mgr_parse_storage_distribution (disk_access_params_objid,
																&(job->num_write_partn_distributions));
	
	if (job->num_read_partn_distributions == 0)
		{
		/* This is the same as write case */
		if (job->num_write_partn_distributions != 0)
			{
			job->read_partn_distributions = job->write_partn_distributions;
			job->num_read_partn_distributions = job->num_write_partn_distributions;
			}
		}
	
	if (job->num_write_partn_distributions == 0)
		{
		/* This is the same as read case */
		if (job->num_read_partn_distributions != 0)
			{
			job->write_partn_distributions = job->read_partn_distributions;
			job->num_write_partn_distributions = job->num_read_partn_distributions;
			}
		}
	
	FOUT;
	}


static ServerT_Storage_Usage **
server_mgr_parse_storage_distribution (Objid storage_table_objid, int *num_storage)
	{
	int							count;
	Objid						row_objid;
	int 						partn_i;
	ServerT_Storage_Usage **	distribution;
	ServerT_Storage_Usage *		storage_usage_ptr;
	List *						partns_lptr;
	char						name [256];
	double						access_weight;
	double						total_weight;

	FIN (server_mgr_parse_storage_distribution (storage_table_objid, num_storage));
	
	/* initialize 	*/
	partns_lptr = op_prg_list_create ();
	distribution = OPC_NIL;	
	total_weight = 0.0;
	
	/* Pass #1: Step through the table rows, and identify qualifying partitions */
	count = op_topo_child_count (storage_table_objid, OPC_OBJTYPE_GENERIC);
	for (partn_i = 0; partn_i < count; partn_i++)
		{
		row_objid = op_topo_child (storage_table_objid, OPC_OBJTYPE_GENERIC, partn_i);
		
		op_ima_obj_attr_get (row_objid, "Access Weight", &access_weight);
		
		if (access_weight > 0)
			{
			/* Only the storage partitions with access positive access	*/
			/* weights are added to the partitions list.				*/
			storage_usage_ptr = (ServerT_Storage_Usage *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Storage_Usage));
			storage_usage_ptr->ratio = access_weight;
		
			op_ima_obj_attr_get (row_objid, "Storage Partition Name", name);
			storage_usage_ptr->storage_name = (char *) prg_cmo_alloc (cmo_handle, (strlen (name)+1) * sizeof (char));
			strcpy (storage_usage_ptr->storage_name, name);
		
			storage_usage_ptr->storage_index = -1; /* set in server_disk	*/
		
			op_prg_list_insert (partns_lptr, storage_usage_ptr, OPC_LISTPOS_TAIL);

			/* Add all the weights, used to calculate the ratio later 	*/
			total_weight += storage_usage_ptr->ratio;			
			}
		}
	
	/* Pass #2: Calculate the access ratio for selected partitions		*/
	count = op_prg_list_size (partns_lptr);
	if (count > 0)
		{
		distribution = (ServerT_Storage_Usage **)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Storage_Usage *) * count);
		}

	/* Convert access weights into percentages */
	total_weight /= 100.0;
	for (partn_i = 0; partn_i < count; partn_i++)
		{
		storage_usage_ptr = (ServerT_Storage_Usage *) op_prg_list_remove (partns_lptr, OPC_LISTPOS_HEAD);
		if (storage_usage_ptr != OPC_NIL)
			{
			storage_usage_ptr->ratio /= total_weight;
			}
		distribution [partn_i] = storage_usage_ptr;
		}
	
	/* The temporary list at this point is empty, free memory	*/
	op_prg_mem_free (partns_lptr);
	
	/* Return the number of storage partitions in the array 	*/
	*num_storage = count;
	
	/* and a pointer to the array								*/
	FRET (distribution);
	}

static void				
server_mgr_local_storage_subsystem_parse (Objid adv_server_config_objid)
	{
	Objid						local_storage_objid;
	Objid						ith_row_objid;
	Objid						interface_config_objid;
	int							count;
	int							partn_i;
	
	/** Procedure to parse the "Local Storage Subsystem" of the server node	**/
	FIN (server_mgr_local_storage_subsystem_parse (adv_server_config_objid));
	
	op_ima_obj_attr_get (adv_server_config_objid, "Local Storage Subsystem", 
														&local_storage_objid);
	
	/* Initialize the count */
	number_disks = 0;	
	number_interfaces = 0;
	
	disks_list = op_prg_list_create ();
	ifaces_list = op_prg_list_create ();
	local_storage_subsystems = OPC_NIL;

	count = op_topo_child_count (local_storage_objid, OPC_OBJTYPE_GENERIC);
	
	if (count == 0)
		{
		/* No Local Storage Subsystems defined. This could be a valid configuration	*/
		/* when only measured/remote storage partitions are configured				*/
		FOUT;
		}
	else if (count > 1)
		{
		/* This condition will not occur, since the row properties is set to 1 */
		server_mgr_error ("More than one Local Storage Subsystems defined.", 
							"Report error to OPNET Technical Support", "");
		}
	
	local_storage_subsystems = (ServerT_Local_Storage *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Local_Storage));
	
	/* the checks above guarantee that count is 1 */
	for (partn_i = 0; partn_i < count; partn_i++)
		{
		ith_row_objid = op_topo_child (local_storage_objid, OPC_OBJTYPE_GENERIC, partn_i);
		
		/* get the maximum physical I/O for the interfaces to be defined	*/
		op_ima_obj_attr_get (ith_row_objid, "Maximum Physical I/O", 
									&(local_storage_subsystems->maximum_physical_io));
		
		/* get the interfaces that use the above defined maximum physical io	*/
		op_ima_obj_attr_get (ith_row_objid, "Interface Configuration", 
														&interface_config_objid);
		
		local_storage_subsystems->disk_ifaces = OPC_NIL;
		local_storage_subsystems->num_disk_ifaces = 0;
		server_mgr_specs_parse_interfaces (interface_config_objid, local_storage_subsystems);
		}	
	
	FOUT;
	}

#if 0
static int				
server_mgr_find_job_index (const char* job_name)
	{
	int					job_i;
	int					index = -1;
	ServerT_Job*	job_ptr;
	
	/** finds the index of the job 'job_name' if it is in the 'job_list', else returns -1	**/
	FIN (server_mgr_find_job_index (job_name));
	
	for (job_i = 0; job_i < op_prg_list_size (job_list); job_i++)
		{
		job_ptr = (ServerT_Job *) op_prg_list_access (job_list, job_i);
		if (strcmp (job_ptr->job_name, job_name) == 0)
			{
			/* job exists */
			index = job_ptr->index;
			break;
			}
		}
	
	FRET (index);
	}
#endif

static void				
server_mgr_order_replication_information (ServerT_Storage_Partition_Description *storage_partn_ptr, 
																			List *rep_info_list)
	{
	int											num_rep_infos;
	int											rep_i;
	int											rw_no_wait_idx = 0;
	int											rw_wait_idx = 0;
	int											wr_no_wait_idx = 0;
	int											wr_wait_idx = 0;
	int											sim_no_wait_idx = 0;
	int											sim_wait_idx = 0;
	ServerT_Replication_Partition_Info*			rep_info;
	char										debug_str [256];
	
	/** The replication information has been parsed from the "Replication" attribute	**/
	/** and is in the "rep_info_list". Allocate the appropriate <Rep Method - Await		**/
	/** Completion> arrays and assign the individual replication information 			**/
	FIN (server_mgr_order_replication_information (storage_partn_ptr, rep_info_list));
	
	/* allocate the array for Replicate Write, don't await completion	*/
	if (storage_partn_ptr->replication_info->num_rep_write_no_wait > 0)
		storage_partn_ptr->replication_info->rep_write_no_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_rep_write_no_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->rep_write_no_wait = OPC_NIL;
	
	/* allocate the array for Replicate Write, Await completion	*/
	if (storage_partn_ptr->replication_info->num_rep_write_wait > 0)
		storage_partn_ptr->replication_info->rep_write_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_rep_write_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->rep_write_wait = OPC_NIL;

	/* allocate the array for Write Replicate, don't await completion	*/
	if (storage_partn_ptr->replication_info->num_write_rep_no_wait > 0)
		storage_partn_ptr->replication_info->write_rep_no_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_write_rep_no_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->write_rep_no_wait = OPC_NIL;
	
	
	/* allocate the array for Write Replicate, Await completion	*/
	if (storage_partn_ptr->replication_info->num_write_rep_wait > 0)
		storage_partn_ptr->replication_info->write_rep_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_write_rep_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->write_rep_wait = OPC_NIL;

	/* allocate the array for Simultaneous, don't await completion	*/
	if (storage_partn_ptr->replication_info->num_simultaneous_no_wait > 0)
		storage_partn_ptr->replication_info->simultaneous_no_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_simultaneous_no_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->simultaneous_no_wait = OPC_NIL;
	
	/* allocate the array for Simultaneous, Await completion	*/
	if (storage_partn_ptr->replication_info->num_simultaneous_wait > 0)
		storage_partn_ptr->replication_info->simultaneous_wait = (ServerT_Replication_Partition_Info **)
			prg_cmo_alloc (cmo_handle, storage_partn_ptr->replication_info->num_simultaneous_wait * 
											sizeof (ServerT_Replication_Partition_Info *));
	else
		storage_partn_ptr->replication_info->simultaneous_wait = OPC_NIL;

	num_rep_infos = op_prg_list_size (rep_info_list);
	for (rep_i = 0; rep_i < num_rep_infos; rep_i++)
		{
		rep_info = (ServerT_Replication_Partition_Info *) op_prg_list_remove (rep_info_list, OPC_LISTPOS_HEAD);
		
		/* Assign the replication information of appropriate "Replication Method - Await Completion" array	*/
		switch (rep_info->rep_method)
			{
			case ServerC_Write_Replicate:
				if (rep_info->await_completion == OPC_TRUE)
					{
					/* Write-Replicate, Await Completion	*/
					storage_partn_ptr->replication_info->write_rep_wait [wr_wait_idx++] = rep_info;
					}
				else
					{
					/* Write-Replicate, Don't await Completion	*/
					storage_partn_ptr->replication_info->write_rep_no_wait [wr_no_wait_idx++] = rep_info;
					}
				break;
				
			case ServerC_Replicate_Write:
				if (rep_info->await_completion == OPC_TRUE)
					{
					/* Replicate-Write, Await Completion	*/
					storage_partn_ptr->replication_info->rep_write_wait [rw_wait_idx++] = rep_info;;
					}
				else
					{
					/* Replicate-Write, don't await Completion	*/
					storage_partn_ptr->replication_info->rep_write_no_wait [rw_no_wait_idx++] = rep_info;
					}
				break;
				
			case ServerC_Replication_Simultaneous:
				if (rep_info->await_completion == OPC_TRUE)
					{
					/* Simultaneous, Await Completion	*/
					storage_partn_ptr->replication_info->simultaneous_wait [sim_wait_idx++] = rep_info;
					}
				else
					{
					/* Simultaneous, don't await Completion	*/
					storage_partn_ptr->replication_info->simultaneous_no_wait [sim_no_wait_idx++] = rep_info;
					}
				break;
			} /* end of switch (rep_info->rep_method)	*/
		}
	
	/* All the list elements have been remove, free the list	*/
	op_prg_mem_free (rep_info_list);
	
	/* sanity check */
	if (wr_wait_idx != storage_partn_ptr->replication_info->num_write_rep_wait)
		{
		sprintf (debug_str, "Error counts do not match wr_wait_idx (%d) != num_write_rep_wait (%d)\n", 
			wr_wait_idx, storage_partn_ptr->replication_info->num_write_rep_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	else if (wr_no_wait_idx != storage_partn_ptr->replication_info->num_write_rep_no_wait)
		{
		sprintf (debug_str, "Error counts do not match wr_no_wait_idx (%d) != num_write_rep_no_wait (%d)\n", 
			wr_no_wait_idx, storage_partn_ptr->replication_info->num_write_rep_no_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	else if (rw_wait_idx != storage_partn_ptr->replication_info->num_rep_write_wait)
		{
		sprintf (debug_str, "Error counts do not match rw_wait_idx (%d) != num_rep_write_wait (%d)\n", 
			rw_wait_idx, storage_partn_ptr->replication_info->num_rep_write_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	else if (rw_no_wait_idx != storage_partn_ptr->replication_info->num_rep_write_no_wait)
		{
		sprintf (debug_str, "Error counts do not match rw_no_wait_idx (%d) != num_rep_write_no_wait (%d)\n", 
			rw_no_wait_idx, storage_partn_ptr->replication_info->num_rep_write_no_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	else if (sim_wait_idx != storage_partn_ptr->replication_info->num_simultaneous_wait)
		{
		sprintf (debug_str, "Error counts do not match sim_wait_idx (%d) != num_simultaneous_wait (%d)\n", 
			sim_wait_idx, storage_partn_ptr->replication_info->num_simultaneous_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	else if (sim_no_wait_idx != storage_partn_ptr->replication_info->num_simultaneous_no_wait)
		{
		sprintf (debug_str, "Error counts do not match sim_no_wait_idx (%d) != num_simultaneous_no_wait (%d)\n", 
			sim_no_wait_idx, storage_partn_ptr->replication_info->num_simultaneous_no_wait);
		
		server_mgr_error ("Error in Replication parsing Count mismatch", debug_str, "Report error to OPNET Technical Support");
		}
	
	FOUT;
	}

static void				
server_mgr_replication_parse (Objid storage_partition_objid, 
							ServerT_Storage_Partition_Description *storage_partn_ptr)
	{
	Objid											replication_objid;
	Objid											ith_row_objid;
	int												num_rep_rows;
	int												rep_i;
	ServerT_Replication_Partition_Info*		rep_info;
	List*											rep_info_list;
	char											attr_string [512];
	
	/** Parse the replication compound attribute and order the individual	**/
	/** replication entries according their replication method and their	**/
	/** "Await Completion" attribute configuration.							**/
	FIN (server_mgr_replication_parse (storage_partition_objid, storage_partn_ptr));
	
	op_ima_obj_attr_get (storage_partition_objid, "Replication", &replication_objid);
	num_rep_rows = op_topo_child_count (replication_objid, OPC_OBJTYPE_GENERIC);
	
	/* Initailize the storage partition replication info, assume replication not requested	*/
	storage_partn_ptr->replication_info = OPC_NIL;
	
	if (num_rep_rows > 0)
		{
		/* Replication requested, allocate and initialize replication_info member	*/
		storage_partn_ptr->replication_info = 
							(ServerT_Replication *) prg_cmo_alloc (cmo_handle, sizeof (ServerT_Replication));
			
		storage_partn_ptr->replication_info->num_write_rep_wait = 0;
		storage_partn_ptr->replication_info->num_write_rep_no_wait = 0;
		storage_partn_ptr->replication_info->num_rep_write_wait = 0;
		storage_partn_ptr->replication_info->num_rep_write_no_wait = 0;
		storage_partn_ptr->replication_info->num_simultaneous_wait = 0;
		storage_partn_ptr->replication_info->num_simultaneous_no_wait = 0;
		
		/* create a list to temporarily hold individual replication information	*/
		rep_info_list = op_prg_list_create ();
	
		for (rep_i = 0; rep_i < num_rep_rows; rep_i++)
			{
			/* Allocate replication info for the current row	*/
			rep_info = (ServerT_Replication_Partition_Info *) 
						prg_cmo_alloc (cmo_handle, sizeof (ServerT_Replication_Partition_Info));

			/* Get a handle to the current row	*/
			ith_row_objid = op_topo_child (replication_objid, OPC_OBJTYPE_GENERIC, rep_i);			
	
			op_ima_obj_attr_get (ith_row_objid, "Remote Server", attr_string);
			rep_info->server_name = (char *)  prg_cmo_alloc (cmo_handle, 
														sizeof (char) *	(strlen (attr_string) + 1));
			strcpy (rep_info->server_name, attr_string);
	
			op_ima_obj_attr_get (ith_row_objid, "Remote Partition", attr_string);
			rep_info->partition_name = (char *)  prg_cmo_alloc (cmo_handle, 
														sizeof (char) * (strlen (attr_string) + 1));
			strcpy (rep_info->partition_name, attr_string);
	
			op_ima_obj_attr_get (ith_row_objid, "Remote Access Method", &(rep_info->access_method));
	
			op_ima_obj_attr_get (ith_row_objid, "Remote Access Transport Protocol", attr_string);
			rep_info->access_proto_name = (char *)  prg_cmo_alloc (cmo_handle, 
														sizeof (char) * (strlen (attr_string) + 1));
			strcpy (rep_info->access_proto_name, attr_string);
	
			/* op_ima_obj_attr_get (ith_row_objid, "Type of Service", &(rep_info->tos));	*/
			/* The ToS value is not being read, hence set it to ToS_Unspecified				*/
			rep_info->tos = OmsC_Qm_Tos_Unspecified;
	
			op_ima_obj_attr_get (ith_row_objid, "Replication Method", &(rep_info->rep_method));
	
			op_ima_obj_attr_get (ith_row_objid, "Await Completion", &(rep_info->await_completion));
			
			/* append it to the list	*/
			op_prg_list_insert (rep_info_list, rep_info, OPC_LISTPOS_TAIL);
			
			/* Increment the count of appropriate "Replication Method - Await Completion" category	*/
			switch (rep_info->rep_method)
				{
				case ServerC_Write_Replicate:
					if (rep_info->await_completion == OPC_TRUE)
						{
						/* Write-Replicate, Await Completion	*/
						storage_partn_ptr->replication_info->num_write_rep_wait += 1;
						}
					else
						{
						/* Write-Replicate, Don't await Completion	*/
						storage_partn_ptr->replication_info->num_write_rep_no_wait += 1;
						}
					break;
					
				case ServerC_Replicate_Write:
					if (rep_info->await_completion == OPC_TRUE)
						{
						/* Replicate-Write, Await Completion	*/
						storage_partn_ptr->replication_info->num_rep_write_wait += 1;
						}
					else
						{
						/* Replicate-Write, don't await Completion	*/
						storage_partn_ptr->replication_info->num_rep_write_no_wait += 1;
						}
					break;

				case ServerC_Replication_Simultaneous:
					if (rep_info->await_completion == OPC_TRUE)
						{
						/* Simultaneous, Await Completion	*/
						storage_partn_ptr->replication_info->num_simultaneous_wait += 1;
						}
					else
						{
						/* Simultaneous, don't await Completion	*/
						storage_partn_ptr->replication_info->num_simultaneous_no_wait += 1;
						}
					break;
				} /* end of switch (rep_info->rep_method)	*/
			} /* end for (rep_i = 0; rep_i < num_rep_rows; rep_i++) */
		
		/* The replication information now exists in the list, order the information 	*/
		server_mgr_order_replication_information (storage_partn_ptr, rep_info_list);
		
		} /* end if (num_rep_rows > 0) */
	
	
	FOUT;
	}


static void
server_mgr_local_storage_partition_parse (Objid storage_partition_objid, 
							ServerT_Storage_Partition_Description *storage_partn_ptr)
	{
	Objid			local_storage_objid;
	Objid			local_partition_compound;
	Objid			local_storage_partition_objid;
	Objid			disk_objid;
	int				count;
	int				disk_i;
	char			attr_string [512];
	char			msg [512];
	ServerT_Disk *	disk_ptr;
	double			io_delay = 1.0;
	
	/** current partition is configured as a Local Partition, parse  relevant attributes	**/
	FIN (server_mgr_local_storage_partition_parse (storage_partition_objid, storage_partn_ptr));
	
	op_ima_obj_attr_get (storage_partition_objid, "Direct Attached", &local_partition_compound);
	local_storage_partition_objid = op_topo_child (local_partition_compound, OPC_OBJTYPE_GENERIC, 0);
	
	/* read the list of disks that belong to this partition 	*/	
	op_ima_obj_attr_get (local_storage_partition_objid, "Disks", &local_storage_objid);
	count = op_topo_child_count (local_storage_objid, OPC_OBJTYPE_GENERIC);
	if (count == 0)
		{
		/* at least one disk should belong to a local partition 	*/
		sprintf (msg, "Local storage partition \"%s\" is configured without disks", 
																storage_partn_ptr->partition_name);		
		server_log_adv_server_config_error (msg);
		server_mgr_error (msg, "A local storage partition should have at least one disk",
								"Please refer to the Simulation Log messages for details");
		}
	
	storage_partn_ptr->local_storage = (ServerT_Storage_Partition_Local *)  prg_cmo_alloc (cmo_handle, 
														sizeof (ServerT_Storage_Partition_Local));
	storage_partn_ptr->local_storage->num_disks = count;
	storage_partn_ptr->local_storage->disks = (ServerT_Storage_Partition_Disk_Info *)  prg_cmo_alloc (cmo_handle, 
												count * sizeof (ServerT_Storage_Partition_Disk_Info));
	for (disk_i = 0; disk_i < count; disk_i++)
		{
		disk_objid = op_topo_child (local_storage_objid, OPC_OBJTYPE_GENERIC, disk_i);
		
		op_ima_obj_attr_get (disk_objid, "Disk Name", attr_string);
		/* check of a disk table entry exists for disk name in 'attr_string', and obtain its index	*/
		if ((disk_ptr = server_mgr_find_disk_in_list (attr_string)) == OPC_NIL)
			{
			/* disk not found */
			sprintf (msg, "Local partition \"%s\" is configured with an invalid disk \"%s\"",
												storage_partn_ptr->partition_name, attr_string);
			server_log_adv_server_config_error (msg);
			server_mgr_error (msg, 
				"Please refer to the Simulation Log messages for details", "");
			}
		
		storage_partn_ptr->local_storage->disks [disk_i].disk_name = (char *)  prg_cmo_alloc (cmo_handle, 
																sizeof (char) * (strlen (attr_string) + 1));
		strcpy (storage_partn_ptr->local_storage->disks [disk_i].disk_name, attr_string);
		
		storage_partn_ptr->local_storage->disks [disk_i].disk_index = disk_ptr->index;
			
		/* Raid allocation will be useful once we support RAID fail overs, until then	*/
		/* the variable "raid_allocation" will not be used.								*/
		storage_partn_ptr->local_storage->disks [disk_i].raid_allocation = -1;
		}
	
	op_ima_obj_attr_get (local_storage_partition_objid, "RAID Configuration", 
										&(storage_partn_ptr->local_storage->raid_configuration));
	
	/* don't need this check, since we only allow valid values 	*/
	switch (storage_partn_ptr->local_storage->raid_configuration)
		{
		case ServerC_Disk_Raid_None:
		case ServerC_Disk_Raid_0:
		case ServerC_Disk_Raid_1:
		case ServerC_Disk_Raid_0plus1:
		case ServerC_Disk_Raid_5:
		case ServerC_Disk_Raid_5_Read_Verify:
			/* valid value */
			break;
		default:
			/* invalid value specified, report an error */
			sprintf (msg, "Local partition \"%s\" is configured with an invalid Raid Configuration.",
																storage_partn_ptr->partition_name);
			server_log_adv_server_config_error (msg);
			server_mgr_error (msg, "Please refer to the Simulation Log messages for details", "");
		}
	
	if (storage_partn_ptr->local_storage->raid_configuration == ServerC_Disk_Raid_None)
		{
		storage_partn_ptr->local_storage->raid_stripe_size = 0;
#if 0
		storage_partn_ptr->local_storage->raid_access_job_name = OPC_NIL;
#endif
		}
	else
		{
		op_ima_obj_attr_get (local_storage_partition_objid, "RAID Stripe Size", 
										&(storage_partn_ptr->local_storage->raid_stripe_size));
#if 0
		op_ima_obj_attr_get (local_storage_partition_objid, "RAID Implementation", 
										&(storage_partn_ptr->local_storage->raid_implementation));
		op_ima_obj_attr_get (local_storage_partition_objid, "RAID Access Job", attr_string);
	
	
		if (strcmp (attr_string, "None") == 0)
			{
			/* Job not specified */
			storage_partn_ptr->local_storage->raid_access_job_name = OPC_NIL;
			}
		else
			{
			/* check if the job name is valid */
			if (server_mgr_find_job_index (attr_string) == -1)
				{
				/* Specified Job name is not configured to run on this server	*/
				sprintf (msg, "Local partition \"%s\" is configured with an invalid Raid Access Job Name \"%s\"",
																storage_partn_ptr->partition_name, attr_string);
				server_log_adv_server_config_error (msg);
				server_mgr_error (msg, 
					"Please refer to the Simulation Log messages for details", "");
				}
			storage_partn_ptr->local_storage->raid_access_job_name = 
						(char *)  prg_cmo_alloc (cmo_handle, sizeof (char) * (strlen (attr_string) + 1));
			strcpy (storage_partn_ptr->local_storage->raid_access_job_name, attr_string);
			}
#endif
		}

	/* Obtain the I/O delay scaling factor */
	op_ima_obj_attr_get_dbl (local_storage_partition_objid, "I/O Delay Calibration", &io_delay);

	/* Since IO delay value is a double it is not appropriate to check for	*/
	/* the value being equal to -1.0										*/
	if (io_delay < -0.999 && io_delay > -1.001)
		{
		/* Use the value specified in the server wide configuration	*/
		storage_partn_ptr->local_storage->io_delay_scaling_factor = server_wide_calibration.m_io_delay_scaling_factor;
		}
	else if (io_delay < -1.999 && io_delay > -2.001)
		{
		storage_partn_ptr->local_storage->io_delay_scaling_factor = SERVERC_USE_JOB_DELAY_SCALING_FACTOR;
		}
	else if (io_delay >= 0.0)
		{
		/* Save the specified percentage as a scaling factor	*/
		storage_partn_ptr->local_storage->io_delay_scaling_factor = io_delay / 100.0;
		}
	else
		{
		/* by default, do not scale the value 	*/
		storage_partn_ptr->local_storage->io_delay_scaling_factor = 1.0;
		}	
	
	/* A measured access time may be defined even if this is a local	*/
	/* partition.  This is used by the calibration module.				*/
	if (op_ima_obj_attr_exists (storage_partition_objid, "Measured Access") == OPC_TRUE)
		{
		Objid measured_objid;
		Objid measured_compound_objid;
		char attr_string [512];
		
		op_ima_obj_attr_get (storage_partition_objid, "Measured Access", &measured_compound_objid);
		measured_objid = op_topo_child (measured_compound_objid, OPC_OBJTYPE_GENERIC, 0);
	
		op_ima_obj_attr_get (measured_objid, "Access Time", attr_string);
	
		storage_partn_ptr->local_storage->access_dist = oms_dist_load_from_string (attr_string);	
		}
	else
		{
		storage_partn_ptr->local_storage->access_dist = PRGC_NIL;
		}
	
	FOUT;
	}
			
static void
server_mgr_measured_storage_partition_parse (Objid storage_partition_objid, 
							ServerT_Storage_Partition_Description *storage_partn_ptr)
	{
	Objid		msrd_partition_compound;
	Objid		msrd_storage_partition_objid;
	char		attr_string [512];

	/** current partition is configured as a Measured Partition, parse  relevant attributes	**/
	FIN (server_mgr_measured_storage_partition_parse (storage_partition_objid, storage_partn_ptr));
	
	op_ima_obj_attr_get (storage_partition_objid, "Measured Access", &msrd_partition_compound);
	msrd_storage_partition_objid = op_topo_child (msrd_partition_compound, OPC_OBJTYPE_GENERIC, 0);

	storage_partn_ptr->measured = (ServerT_Storage_Partition_Measured *) 
										 prg_cmo_alloc (cmo_handle, sizeof (ServerT_Storage_Partition_Measured));
	
	op_ima_obj_attr_get (msrd_storage_partition_objid, "Access Time", attr_string);
	
	storage_partn_ptr->measured->access_time_dist = oms_dist_load_from_string (attr_string);
	
	op_ima_obj_attr_get (msrd_storage_partition_objid, "Transfer Rate", 
													&(storage_partn_ptr->measured->transfer_rate));
	FOUT;
	}
			
static void
server_mgr_remote_storage_partition_parse (Objid storage_partition_objid, 
							ServerT_Storage_Partition_Description *storage_partn_ptr)
	{
	Objid		remote_partition_compound;
	Objid		remote_storage_partition_objid;
	char		attr_string [512];
	
	/** current partition is configured as a Remote Partition, parse  relevant attributes	**/
	FIN (server_mgr_remote_storage_partition_parse (storage_partition_objid, storage_partn_ptr));
	
	op_ima_obj_attr_get (storage_partition_objid, "Remote Access", &remote_partition_compound);
	remote_storage_partition_objid = op_topo_child (remote_partition_compound, OPC_OBJTYPE_GENERIC, 0);

	storage_partn_ptr->remote_storage = (ServerT_Storage_Partition_Remote *) 
											 prg_cmo_alloc (cmo_handle, sizeof (ServerT_Storage_Partition_Remote));
	
	op_ima_obj_attr_get (remote_storage_partition_objid, "Remote Server", attr_string);
	storage_partn_ptr->remote_storage->server_name = (char *)  prg_cmo_alloc (cmo_handle, sizeof (char) *
																		(strlen (attr_string) + 1));
	strcpy (storage_partn_ptr->remote_storage->server_name, attr_string);
	
	op_ima_obj_attr_get (remote_storage_partition_objid, "Remote Server Partition", attr_string);
	storage_partn_ptr->remote_storage->partition_name = (char *)  prg_cmo_alloc (cmo_handle, sizeof (char) *
																		(strlen (attr_string) + 1));
	strcpy (storage_partn_ptr->remote_storage->partition_name, attr_string);
	
	op_ima_obj_attr_get (remote_storage_partition_objid, "Remote Access Method", 
												&(storage_partn_ptr->remote_storage->access_method));
	
	op_ima_obj_attr_get (remote_storage_partition_objid, "Remote Access Transport Protocol", attr_string);
	storage_partn_ptr->remote_storage->access_proto_name = (char *)  prg_cmo_alloc (cmo_handle, sizeof (char) *
																	(strlen (attr_string) + 1));
	strcpy (storage_partn_ptr->remote_storage->access_proto_name, attr_string);
	
	if (storage_partn_ptr->remote_storage->access_method == ServerC_RSA_Method_FC)
		{		
		if (strcmp (storage_partn_ptr->remote_storage->access_proto_name, "tcp") == 0 ||
			strcmp (storage_partn_ptr->remote_storage->access_proto_name, "udp") == 0)
			{
			/* If the access method is FC, only FC or DDP can be used as the transport protocol	*/
			server_log_invalid_remote_access_transport (storage_partn_ptr->partition_name, 
											storage_partn_ptr->remote_storage->access_method, 
											storage_partn_ptr->remote_storage->access_proto_name);
			
			server_mgr_error (storage_partn_ptr->partition_name, 
					"Remote partition is configured with an invalid Remote Access Transport Protocol.", 
					"Please refer to the Simulation Log messages for details");
			}
		}
	
	/* op_ima_obj_attr_get (remote_storage_partition_objid, "Type of Service", &(storage_partn_ptr->remote_storage->tos)); */
	/* The ToS value is not being read, hence set it to ToS_Unspecified				*/
	storage_partn_ptr->remote_storage->tos = OmsC_Qm_Tos_Unspecified;
	
	
	FOUT;
	}

static void				
server_mgr_storage_partitions_parse (Objid adv_server_config_objid)
	{
	Objid       storage_partitions_objid  	= OPC_OBJID_INVALID;
    Objid       ith_row_objid    			= OPC_OBJID_INVALID;
	char		msg_string [512];
	char		attr_string [512];
	int			partn_i;
	int			partn_j;
	
	/** Procedure to parse the "Storage Partitions" compound attribute **/
	FIN (server_mgr_storage_partitions_parse (adv_server_config_objid));
	
	/* Get a handle to the CPU Partitions specification 	*/
	op_ima_obj_attr_get (adv_server_config_objid, "Storage Partitions", &storage_partitions_objid);
	
	number_storage_partitions = op_topo_child_count (storage_partitions_objid, OPC_OBJTYPE_GENERIC);
	
	if (number_storage_partitions == 0)
		{
		/* No storage partitions defined, this partition is allowed only if the Job definitions	*/
		/* do not have any Disk I/O and do not have any page faults								*/
		storage_partitions = OPC_NIL;
		FOUT;
		}
	
	storage_partitions = (ServerT_Storage_Partition_Description *)  prg_cmo_alloc (cmo_handle, 
						sizeof (ServerT_Storage_Partition_Description) * number_storage_partitions);
	
	for (partn_i = 0; partn_i < number_storage_partitions; partn_i++)
		{		
		/* Each row of this attribute characterizes a CPU partition 	*/
		ith_row_objid = op_topo_child (storage_partitions_objid, OPC_OBJTYPE_GENERIC, partn_i);
		
		/* Each Partition is identified by a unique Partition Name */
		op_ima_obj_attr_get (ith_row_objid, "Name", attr_string);
		
		/* Check if Partition name is unique */
		for (partn_j = 0; partn_j < partn_i; partn_j++)
			{
			if (strcmp (attr_string, storage_partitions [partn_j].partition_name) == 0)
				{
				/* Name not unique, print error log and exit 	*/
				sprintf (msg_string, 
					"Storage Partition Name \"%s\" defined more than once.", attr_string);
				server_log_adv_server_config_error (msg_string);
				
				server_mgr_error (msg_string, "Please refer to the Simulation Log messages for details", OPC_NIL);
				}
			}

		storage_partitions [partn_i].partition_index = partn_i;
		storage_partitions [partn_i].partition_name = (char *)  prg_cmo_alloc (cmo_handle, 
																sizeof (char) * (strlen (attr_string) + 1));
		strcpy (storage_partitions [partn_i].partition_name, attr_string);
		
		/* Each storage partition can be configured to cache writes	*/
		op_ima_obj_attr_get (ith_row_objid, "Write Caching", &(storage_partitions [partn_i].write_caching));
		
		/* read the replication compound attribute	*/
		server_mgr_replication_parse (ith_row_objid, &(storage_partitions [partn_i]));

		/* Initialize the pointer that are allocated according to the Partition Type */
		storage_partitions [partn_i].local_storage = OPC_NIL;
		storage_partitions [partn_i].measured =  OPC_NIL;
		storage_partitions [partn_i].remote_storage = OPC_NIL;
		storage_partitions [partn_i].num_operations = 0;
		storage_partitions [partn_i].total_io_response_time = 0;

		/* Each storage partition can be one of three types: Local, Measured or Remote	*/
		op_ima_obj_attr_get (ith_row_objid, "Partition Type", &(storage_partitions [partn_i].partition_type));
		
		switch (storage_partitions [partn_i].partition_type)
			{
			case ServerC_Storage_Partition_Local:
				server_mgr_local_storage_partition_parse (ith_row_objid, &(storage_partitions [partn_i]));
				break;
			
			case ServerC_Storage_Partition_Measured:
				server_mgr_measured_storage_partition_parse (ith_row_objid, &(storage_partitions [partn_i]));
				break;
			
			case ServerC_Storage_Partition_Remote:
				server_mgr_remote_storage_partition_parse (ith_row_objid, &(storage_partitions [partn_i]));
				break;
			
			default:
			/* Partition type has to one of Local/Measured/Remote */
			server_mgr_error ("Invalid Partition Type for Storage Partition", storage_partitions [partn_i].partition_name, 
								"Please refer to the Simulation Log messages for details");	
			}
		}
	
	FOUT;
	}

static void
server_mgr_specs_parse_interfaces (Objid iface_params_objid, ServerT_Local_Storage* local_storage_ptr)
	{
	Objid       				interface_channels_objid  	= OPC_OBJID_INVALID;
    Objid       				ith_row_objid    			= OPC_OBJID_INVALID;
	char						iface_name [256];
	ServerT_Disk_Interface*	iface_ptr;
	ServerT_Disk_Interface*	lookup_iface_ptr;
	int							iface_i;
	int							interfaces;
	char						msg [512];

	/** Procedure to parse the specifications of the resource 	**/
	/** that this module characterizes. 						**/
	FIN (server_mgr_specs_parse_interfaces (iface_params_objid, local_storage_ptr));

	/* Each row of the table represents a disk interface. Find out 	*/
	/* how many there are.											*/
	interfaces = op_topo_child_count (iface_params_objid, OPC_OBJTYPE_GENERIC);
	
	local_storage_ptr->num_disk_ifaces = interfaces;
	if (interfaces > 0)
		{
		local_storage_ptr->disk_ifaces = (ServerT_Disk_Interface **)  prg_cmo_alloc (cmo_handle, 
												sizeof (ServerT_Disk_Interface *) * interfaces);
		}
	
	/* Process each interface in turn	*/
	for (iface_i = 0; iface_i < interfaces; iface_i++)
		{
		
		iface_ptr = (ServerT_Disk_Interface *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Disk_Interface));
		iface_ptr->index = number_interfaces;
		number_interfaces++;
		
		/* Get the interface information */
		ith_row_objid = op_topo_child (iface_params_objid, OPC_OBJTYPE_GENERIC, iface_i);
				
		/* What's the name ? */
		op_ima_obj_attr_get (ith_row_objid, "Interface Name", iface_name);
		iface_ptr->name = (char *) prg_cmo_alloc (cmo_handle, (strlen (iface_name) + 1) * sizeof (char));
		strcpy (iface_ptr->name, iface_name);

		/*== Interface ==*/
		/* Get a handle to the interface specifications	*/
		op_ima_obj_attr_get (ith_row_objid, "Interface Type", iface_name);
		lookup_iface_ptr = server_lookup_disk_interface_type (iface_name);
		if (lookup_iface_ptr == OPC_NIL)
			{
			/* fatal error! */
			/* produce an error and exit */
			server_log_disk_config ("Interface Description", iface_name);
			server_mgr_error ("Interface Description is Undefined",
						iface_name,
						"Please refer to the simulation log messages for details");
			}
		
		iface_ptr->transfer_rate = lookup_iface_ptr->transfer_rate;
		iface_ptr->SSA = lookup_iface_ptr->SSA;
		
		/* What's the cache hit ratio ? */
		op_ima_obj_attr_get (ith_row_objid, "Cache Hit Percentage", &(iface_ptr->cache_hit_ratio));
		
		/* A interface channel can have multiple channnels (aka Disk Configurations) 		*/
		/* Each Disk Configuration can have multiple Disks defined	hence a list of lists	*/
		iface_ptr->iface_channels = OPC_NIL;
		iface_ptr->num_iface_channels = 0;

		/*== Disk ==*/
		/* Get a handle to the interface channels specifications	*/
		op_ima_obj_attr_get (ith_row_objid, "Interface Channels", &interface_channels_objid);
		server_mgr_interface_channels_parse (interface_channels_objid, local_storage_ptr, iface_ptr);
		
		/* A SSA interface can be configured with only one interface channel, since internally	*/
		/* a SSA interface has 2 channels for reading and 2 channels for writing.				*/
		if (iface_ptr->SSA && iface_ptr->num_iface_channels != 1)
			{
			sprintf (msg, "SSA Interface \"%s\" is configured with more than one interface channel", 
																						iface_ptr->name);
			server_log_adv_server_config_error (msg);
			server_mgr_error (msg, "Please refer to the Simulation Log messages for details", "");
			}
		
		
		iface_ptr->local_storage_subsystem = local_storage_ptr;
		
		local_storage_ptr->disk_ifaces [iface_i] = iface_ptr;

		op_prg_list_insert (ifaces_list, iface_ptr, OPC_LISTPOS_TAIL);
		}

	/* Done parsing	*/
	FOUT;
	}

static void
server_mgr_interface_channels_parse (Objid interface_channels_objid, 
									ServerT_Local_Storage* local_storage_ptr, 
									ServerT_Disk_Interface* iface_ptr)
	{
	Objid			ith_row_objid		= OPC_OBJID_INVALID;
	Objid			disk_params_objid	= OPC_OBJID_INVALID;
	int				chan_i;
	int				count;
	
	/** Parse the Interface channels attribute, a interface is made up of multiple interface 	**/
	/** channels. Each interface channel has a number of disks attached to it, the attached		**/
	/** disks contend for using the interface channel.											**/
	FIN (server_mgr_interface_channels_parse (interface_channels_objid, local_storage_ptr, iface_ptr));	
	
	count = op_topo_child_count (interface_channels_objid, OPC_OBJTYPE_GENERIC);
	iface_ptr->num_iface_channels = count;
	if (count > 0)
		{
		iface_ptr->iface_channels = (ServerT_Disk_Interface_Channel *)  prg_cmo_alloc (cmo_handle, 
														sizeof (ServerT_Disk_Interface_Channel) * count);
		}
	
	for (chan_i = 0; chan_i < count; chan_i++)
		{
		ith_row_objid = op_topo_child (interface_channels_objid, OPC_OBJTYPE_GENERIC, chan_i);
		
		iface_ptr->iface_channels [chan_i].index = chan_i;
		op_ima_obj_attr_get (ith_row_objid, "Disk Configuration", &disk_params_objid);
		server_mgr_specs_parse_disks (disk_params_objid, local_storage_ptr, iface_ptr, 
															&(iface_ptr->iface_channels [chan_i]));		
		
		}

	FOUT;
	}	

static ServerT_Disk*
server_mgr_find_disk_in_list (char *disk_name)
	{
	ServerT_Disk_Table_Entry*	disk_table_ptr;
	ServerT_Disk* 				disk_ptr = OPC_NIL;
	int								disk_i;
	
	/** Search if the disk with name 'disk_name' already exists in the disks_list	**/
	/** If it does return the ServerT_Disk* pointer asscociated with the 		**/
	/** ServerT_Disk_Table_Entry entry											**/
	FIN (server_mgr_find_disk_in_list (disk_name));
	
	for (disk_i = 0; disk_i < op_prg_list_size (disks_list); disk_i++)
		{
		disk_table_ptr = (ServerT_Disk_Table_Entry *) op_prg_list_access (disks_list, disk_i);
		if (strcmp (disk_name, disk_table_ptr->disk->name) == 0)
			{
			/* entry for the disk with name 'disk_name' exists	*/
			disk_ptr = disk_table_ptr->disk;
			break;
			}
		}
	
	FRET (disk_ptr);
	}

static void
server_mgr_specs_parse_disks (Objid disk_params_objid, ServerT_Local_Storage* local_storage_ptr, 
					ServerT_Disk_Interface* iface_ptr, ServerT_Disk_Interface_Channel *iface_channel)
	{
    Objid       					ith_row_objid			= OPC_OBJID_INVALID;
	char							disk_name [256];
	int								disk_i;
	int								count;
	ServerT_Disk**				disks_on_channel;
	ServerT_Disk*				disk_ptr;
	ServerT_Disk*				lookup_disk_ptr;
	ServerT_Disk_Table_Entry*	disk_table_ptr;
	char 							msg [512];

	/** Procedure to parse a disk configuration (aka Interface channel) 	**/
	FIN (server_mgr_specs_parse_disks (disk_params_objid, local_storage_ptr, iface_ptr, iface_channel));

	/* Create a list to hold all the Disks configured in the interface channel being processed */
	disks_on_channel = OPC_NIL;
		
	/* The row count will be either 0 (Undefined) or > 0 */
	count = op_topo_child_count (disk_params_objid, OPC_OBJTYPE_GENERIC);
	if (count > 0)
		{
		disks_on_channel = (ServerT_Disk **)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Disk *) * count);
		}
	
	for (disk_i = 0; disk_i < count; disk_i++)
		{
    	ith_row_objid = op_topo_child (disk_params_objid, OPC_OBJTYPE_GENERIC, disk_i);
		
		/* What's the drive name ? */
		op_ima_obj_attr_get (ith_row_objid, "Disk Name", disk_name);
		
		/* with RAID being promoted to the storage partition level,	*/
		/* the disk names have to be unique 						*/
		disk_ptr = server_mgr_find_disk_in_list (disk_name);
		if (disk_ptr != OPC_NIL)
			{
			/* Disk entry name disk name already exists, disk names have to be unique	*/
			sprintf (msg, "Disk name (%s) not unique.", disk_name);
			server_log_adv_server_config_error (msg);			
			server_mgr_error (msg, "Please refer to the Simulation Log messages for details", "");
			}
		
		disk_ptr = (ServerT_Disk *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Disk));
		disk_ptr->index = number_disks;
		number_disks += 1;
			
		disk_ptr->name = (char *) prg_cmo_alloc (cmo_handle, (strlen (disk_name) + 1) * sizeof (char));
		strcpy (disk_ptr->name, disk_name);
		
		/* Parse the physical properties of the drive */
		/* Get a handle to the interface specifications	*/
		op_ima_obj_attr_get (ith_row_objid, "Disk Type", disk_name);
		lookup_disk_ptr = server_lookup_disk_type (disk_name);
		if (lookup_disk_ptr == OPC_NIL)
			{
			/* fatal error! */
			/* produce an error and exit */
			server_log_disk_config ("Disk Description", disk_name);
			server_mgr_error ("Disk Description is Undefined", disk_name, 
								"Please refer to the Simulation Log messages for details");
			}
		
		disk_ptr->average_seek = lookup_disk_ptr->average_seek;
		disk_ptr->maximum_seek = lookup_disk_ptr->maximum_seek;
		disk_ptr->average_latency = lookup_disk_ptr->average_latency;
		disk_ptr->maximum_latency = lookup_disk_ptr->maximum_latency;
		disk_ptr->transfer_rate = lookup_disk_ptr->transfer_rate;
		disk_ptr->num_cylinders = lookup_disk_ptr->num_cylinders;
		disk_ptr->num_heads = lookup_disk_ptr->num_heads;
		disk_ptr->capacity = lookup_disk_ptr->capacity;
		

		/* Cache hit ratio */
		op_ima_obj_attr_get (ith_row_objid, "Cache Hit Percentage", &(disk_ptr->cache_hit_ratio) );
		
		/* Add to the list of disks, attached to the current interface channel */
		disks_on_channel [disk_i] = disk_ptr;
			
		/* Add to the disk table */
		disk_table_ptr = (ServerT_Disk_Table_Entry *)  prg_cmo_alloc (cmo_handle, sizeof (ServerT_Disk_Table_Entry));
		disk_table_ptr->local_storage_subsystem = local_storage_ptr;
		disk_table_ptr->iface = iface_ptr;
		disk_table_ptr->iface_channel_index = iface_channel->index;
		disk_table_ptr->disk  = disk_ptr;
			
		op_prg_list_insert (disks_list, disk_table_ptr, OPC_LISTPOS_TAIL);
		}
	
	iface_channel->disks_on_channel = disks_on_channel;
	iface_channel->num_disks_on_channel = count;

	/* Done parsing	*/
	FOUT;
	}

static void
server_mgr_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** Prints an error message and exit simulation.	**/
	FIN (server_mgr_error (msg1, msg2, msg3));
	
	op_sim_end ("Error in Specialized Server Model (SSM) in server_mgr process model:", msg1, msg2, msg3);
	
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
	void server_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_server_mgr_init (int * init_block_ptr);
	void _op_server_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_server_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_server_mgr_alloc (VosT_Obtype, int);
	void _op_server_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
server_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (server_mgr ());

		{


		FSM_ENTER_NO_VARS ("server_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (register) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "register", state0_enter_exec, "server_mgr [register enter execs]")
				FSM_PROFILE_SECTION_IN ("server_mgr [register enter execs]", state0_enter_exec)
				{
				/** This state is the first stage in the process 			**/
				/** initialization. This and other processes used by the    **/
				/** server model parse their own specs, make them 			**/
				/**	available to the other processes using oms_pr_attr_set	**/
				/** and complete their initialization in the next state		**/
				/**	where they now have access to the other processes 		**/
				/**	information.											**/
				/**															**/
				/**	For a good overview of this process model, read the 	**/
				/**	comments at the start of the function block.			**/
				
				trace_job_manager = op_prg_odb_ltrace_active ("job_mgr");
				if (trace_job_manager)
					{
					op_prg_odb_print_major ("SERVER_MGR: register\n", OPC_NIL);
					}
				
				/* Read the job information, since we're responsible for publishing it. */
				server_mgr_sv_init ();
				
				/* Register ourselves, and make the job description table available to	*/
				/* those who need it.													*/
				server_mgr_register ();
				
				/* Spawn whatever child processes necessary */
				server_mgr_process_spawn ();
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"server_mgr")


			/** state (register) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "register", "server_mgr [register exit execs]")


			/** state (register) transition processing **/
			FSM_TRANSIT_MISSING ("register")
				/*---------------------------------------------------------*/



			/** state (server_config) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (1, "server_config", "server_mgr [server_config enter execs]")
				FSM_PROFILE_SECTION_IN ("server_mgr [server_config enter execs]", state1_enter_exec)
				{
				/** Before this process can initialize itself, the global   **/
				/** data from the server definitions object must be 		**/
				/** available. This empty state allows that to happen.		**/
				/**															**/
				/**	For a good overview of this process model, read the 	**/
				/**	comments at the start of the function block.			**/
				
				/* Register the categorized memory	*/
				cmo_handle = prg_cmo_define ("Server_mgr dynamic memory");
				
				/* Also initialize the server support functions	*/
				Server_Support_init ();
				
				trace_job_manager = op_prg_odb_ltrace_active ("job_mgr");
				if (trace_job_manager)
					{
					op_prg_odb_print_major ("SERVER_MGR: server_config\n", OPC_NIL);
					}
				
				/* Initialize logging functions */
				server_log_support_init ();
				
				/* This module acts as the simple cpu (always) and advanced	*/
				/* server (if so configured). Hence create and invoke an 	*/
				/* instance of the simple cpu process model.				*/
				simple_cpu_pro_handle = op_pro_create ("oms_simple_cpu", OPC_NIL);
				op_pro_invoke (simple_cpu_pro_handle, OPC_NIL);
				
				/* We give up control to allow other processes to register 	*/
				/* before continuing.										*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"server_mgr")


			/** state (server_config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "server_config", "server_mgr [server_config exit execs]")
				FSM_PROFILE_SECTION_IN ("server_mgr [server_config exit execs]", state1_exit_exec)
				{
				/* Cache system values */
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				sim_time = op_sim_time ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (server_config) transition processing **/
			FSM_TRANSIT_ONLY ((REGISTERED), 0, state0_enter_exec, ;, server_config, "REGISTERED", "", "server_config", "register", "tr_76", "server_mgr [server_config -> register : REGISTERED / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"server_mgr")
		}
	}




void
_op_server_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_server_mgr_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Print the attribute values that have been parsed		*/
		/* and the resulting structures that have been created	*/
		server_mgr_print_advanced_server_configuration ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_server_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_server_mgr_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_server_mgr_svar function. */
#undef my_mod_id
#undef my_node_id
#undef my_prohandle
#undef my_pro_id
#undef my_proc_model_name
#undef my_proc_reg_handle
#undef simple_cpu_pro_handle
#undef compatibility_mode
#undef job_list
#undef job_count
#undef generator_object
#undef intrpt_type
#undef intrpt_code
#undef trace_job_manager
#undef sim_time
#undef server_type_ptr
#undef server_wide_calibration
#undef max_block_size
#undef number_disks
#undef disks_list
#undef number_interfaces
#undef ifaces_list
#undef server_info_ptr
#undef cpu_partitions
#undef number_cpu_partitions
#undef local_storage_subsystems
#undef number_storage_partitions
#undef storage_partitions
#undef jobs_on_this_server
#undef number_jobs
#undef ifaces_on_this_server
#undef disks_on_this_server
#undef cmo_handle
#undef mainframe_pro_hndl
#undef server_calibrate_parameters

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_server_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_server_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (server_mgr)",
		sizeof (server_mgr_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_server_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	server_mgr_state * ptr;
	FIN_MT (_op_server_mgr_alloc (obtype))

	ptr = (server_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "server_mgr [server_config enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_server_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	server_mgr_state		*prs_ptr;

	FIN_MT (_op_server_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (server_mgr_state *)gen_ptr;

	if (strcmp ("my_mod_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_mod_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("my_proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_proc_model_name);
		FOUT
		}
	if (strcmp ("my_proc_reg_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_proc_reg_handle);
		FOUT
		}
	if (strcmp ("simple_cpu_pro_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->simple_cpu_pro_handle);
		FOUT
		}
	if (strcmp ("compatibility_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->compatibility_mode);
		FOUT
		}
	if (strcmp ("job_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->job_list);
		FOUT
		}
	if (strcmp ("job_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->job_count);
		FOUT
		}
	if (strcmp ("generator_object" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->generator_object);
		FOUT
		}
	if (strcmp ("intrpt_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_type);
		FOUT
		}
	if (strcmp ("intrpt_code" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_code);
		FOUT
		}
	if (strcmp ("trace_job_manager" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trace_job_manager);
		FOUT
		}
	if (strcmp ("sim_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sim_time);
		FOUT
		}
	if (strcmp ("server_type_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_type_ptr);
		FOUT
		}
	if (strcmp ("server_wide_calibration" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_wide_calibration);
		FOUT
		}
	if (strcmp ("max_block_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_block_size);
		FOUT
		}
	if (strcmp ("number_disks" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_disks);
		FOUT
		}
	if (strcmp ("disks_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->disks_list);
		FOUT
		}
	if (strcmp ("number_interfaces" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_interfaces);
		FOUT
		}
	if (strcmp ("ifaces_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ifaces_list);
		FOUT
		}
	if (strcmp ("server_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_info_ptr);
		FOUT
		}
	if (strcmp ("cpu_partitions" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cpu_partitions);
		FOUT
		}
	if (strcmp ("number_cpu_partitions" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_cpu_partitions);
		FOUT
		}
	if (strcmp ("local_storage_subsystems" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_storage_subsystems);
		FOUT
		}
	if (strcmp ("number_storage_partitions" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_storage_partitions);
		FOUT
		}
	if (strcmp ("storage_partitions" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->storage_partitions);
		FOUT
		}
	if (strcmp ("jobs_on_this_server" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->jobs_on_this_server);
		FOUT
		}
	if (strcmp ("number_jobs" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->number_jobs);
		FOUT
		}
	if (strcmp ("ifaces_on_this_server" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ifaces_on_this_server);
		FOUT
		}
	if (strcmp ("disks_on_this_server" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->disks_on_this_server);
		FOUT
		}
	if (strcmp ("cmo_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cmo_handle);
		FOUT
		}
	if (strcmp ("mainframe_pro_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mainframe_pro_hndl);
		FOUT
		}
	if (strcmp ("server_calibrate_parameters" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_calibrate_parameters);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

