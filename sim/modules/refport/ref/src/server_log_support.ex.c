/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/servers/server_log_support.ex.c (42574 bytes, 1359 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* server_log_support.ex.c				*/
/* Server support package to log error  */
/* and information messages.			*/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Include directives	*/
#include <stdlib.h>
#include <string.h>
#include <opnet.h>

#include "server_log_support.h"

/* Log handles for model configuration messages */
static Log_Handle	server_config_missing_server_error_loghandle;
static Log_Handle	server_config_missing_benchmark_error_loghandle;
static Log_Handle	server_config_unspecified_benchmark_error_loghandle;
static Log_Handle	server_config_disk_access_error_loghandle;
static Log_Handle	server_config_disk_error_loghandle;
static Log_Handle	server_config_raid_group_error_loghandle;
static Log_Handle	server_config_job_error_loghandle;
static Log_Handle	server_config_definition_error_loghandle;
static Log_Handle	server_config_adv_server_error_loghandle;

/* Log handles for lower level problems. These should be rare */
static Log_Handle	server_low_level_missing_process_error_loghandle;
static Log_Handle	server_low_level_disk_error_loghandle;
static Log_Handle	server_low_level_zero_interarrival_loghandle;
static Log_Handle	server_low_level_missing_argmem_loghandle;
static Log_Handle	server_low_level_missing_attribute_loghandle;
static Log_Handle   server_low_level_measured_io_error_loghandle;
static Log_Handle   server_low_level_remote_io_error_loghandle;
static Log_Handle   server_low_level_job_handle_errors_loghandle;

/** Initialization **/
	
void
server_log_support_init (void)
	{
	static Boolean		server_log_handles_initialized = OPC_FALSE;
	int					server_conf_log_limit = 25;
	
	/** This function initializes Log_Handle global vars. and as		**/
	/** a result sets up <Category, Class, Subclass> tuple instances 	**/
	/** that will be used to output messages to the simulation log		**/
	/** by the server_ process models									**/
	FIN (server_log_support_init (void));
	
	if (server_log_handles_initialized == OPC_FALSE)
		{
		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis		*/
		if (op_ima_sim_attr_exists (SERVERC_CONF_LOG_LIMIT))
			op_ima_sim_attr_get (OPC_IMA_INTEGER, SERVERC_CONF_LOG_LIMIT, &server_conf_log_limit);
		
		/* Initialize the log handle placeholders */
		server_config_missing_server_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Undefined_Server", server_conf_log_limit);
		server_config_missing_benchmark_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Undefined_Job_Class", server_conf_log_limit);
		server_config_unspecified_benchmark_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Target != Measured", server_conf_log_limit);
		server_config_disk_access_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Disk_Access", server_conf_log_limit);
		server_config_disk_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Disk_Definition", server_conf_log_limit);
		server_config_raid_group_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Raid", server_conf_log_limit);
		server_config_job_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Job_Definition", server_conf_log_limit);
		server_config_definition_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Attribute_Definition", server_conf_log_limit);
		server_config_adv_server_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Server", "Advanced_Server_Configuration", server_conf_log_limit);
		server_low_level_missing_process_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Missing_Child_Process", server_conf_log_limit);
		server_low_level_disk_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Disk", server_conf_log_limit);
		server_low_level_zero_interarrival_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Job_Interarrival", server_conf_log_limit);
		server_low_level_missing_argmem_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Missing_Information", server_conf_log_limit);
		server_low_level_missing_attribute_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Missing_Attribute", server_conf_log_limit);
		server_low_level_measured_io_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Invalid_Event_Handle", server_conf_log_limit);
		server_low_level_remote_io_error_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Remote Storage Access", server_conf_log_limit);
		server_low_level_job_handle_errors_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Server", "Instance_Internal", server_conf_log_limit);
			
		/* Set flag to indicate that log handles have been initialized */
		server_log_handles_initialized = OPC_TRUE;
		}
	
	FOUT;
	}

/** CPU configuration errors **/

void
server_log_cfgerr_no_server_type (const char *server_name_ptr)
	{

	/** This error occurs when the server type doesn't exist in **/
	/** the server config object								**/
	FIN (server_log_cfgerr_no_server_type (server_name_ptr));
	
	op_prg_log_entry_write (
		server_config_missing_server_error_loghandle,
		"ERROR(S):\n"
		" Server definition with server type\n"
		" \"%s\"\n"
	   	" has not been defined\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Configuration is incomplete\n"
		" 2. The server definition was removed after the\n"
		"    server was defined.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure a definition server type \"%s\"\n"
		"    exists in the server definition dialog\n"
		" 2. If you are not using the Advanced Server model features,\n"
		"    please set the \"Server: Modeling Method\" attribute to\n"
		"    \"Simple CPU\"\n"
		"\n",
		server_name_ptr,
		server_name_ptr);
	
	FOUT;
	}

void	
server_log_cfgerr_measured_not_target (
	const char * measured_server_name, const char * target_server_name)
	{
	FIN (server_log_cfgerr_measured_not_target (measured_server_name, target_server_name));
	
	op_prg_log_entry_write (
		server_config_unspecified_benchmark_error_loghandle,
		"ERROR(S):\n"
		" Target server type \"%s\" is different from the measured server type\n"
		" \"%s\".\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" Measured server type \"%s\" uses the unspecified benchmark\n"
		" \"Target System = Measured System\", hence cannot be used for\n"
		" cross platform server study.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. If you are interested in \"what-if\" study on the same server, then set\n"
		"    the target server type to be same as the measured server type\n"
		" 2. Specify the benchmark ratings for the measured server (SPEC CPU2000 benchmarks\n"
		"    for the server on which you collected the server data can be obtained from\n"
		"    http://www.spec.org)\n"
		" 3. Change the measured server type to one of the predefined server types with\n"
	    "    with SPEC CPU2000 benchmarks\n"		
		"\n", 
		target_server_name, measured_server_name, measured_server_name);
			
	FOUT;
	}

void
server_log_cfgerr_no_benchmark_type (const char *job_class_name_ptr,
	const char *measured_name_ptr, const char *target_name_ptr)
	{

	/** This error occurs when the server type doesn't support	**/
	/** the named benchmark, or when it's supported on only one	**/
	/** of the measured and target systems						**/
	FIN (server_log_cfgerr_no_benchmark_type (job_class_name_ptr, measured_name_ptr, target_name_ptr));
	
	op_prg_log_entry_write (
		server_config_missing_benchmark_error_loghandle,
		"ERROR(S):\n"
		" No job class of type \"%s\"\n"
		" is defined in the server configuration object\n"
		" for servers of type \"%s\"\n"
		" and \"%s\"\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The job class is defined for only one of\n"
		"    the server types. The class must be defined\n"
		"    for both the measured and target systems\n"
		" 2. The job classes provided by the servers was\n"
		"    changed after the workload was defined, and\n"
		"    no longer exists\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure a definition for \"%s\" exists for\n"
		"    the measured and target systems\n"
		" 2. Use a different job class ensuring that the\n"
		"    same job class exists on both \"%s\"\n"
		"    and \"%s\"\n"
		"\n",
		job_class_name_ptr,
		measured_name_ptr,
		target_name_ptr,
		job_class_name_ptr,
		measured_name_ptr,
		target_name_ptr);
	
	FOUT;
	}

void
server_log_attr_server_name (void)
	{

	/** This error occurs when the server definition is  	**/
	/** missing a name 										**/
	FIN (server_log_attr_server_name (void));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" A server definition is missing a name. It will be\n"
		" ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the server configuration\n"
		"\n");
	
	FOUT;
	}

void
server_log_attr_server_redefinition (const char *server_name_ptr)
	{

	/** This error occurs when the server type is redefined	**/
	FIN (server_log_attr_server_redefinition (*server_name_ptr));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The server \"%s\" has already been defined. The\n"
		" new definition will be ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the server configuration.\n"
		" 2. Remove duplicate server definitions.\n"
		"\n",
		server_name_ptr);
	
	FOUT;
	}

void
server_log_job_config (const char *job_name_ptr)
	{

	/** This error occurs when the job specified in the server 	**/
	/** is not defined in the server config object				**/
	FIN (server_log_job_config (job_name_ptr));
	
	op_prg_log_entry_write (
		server_config_job_error_loghandle,
		"ERROR(S):\n"
		" The job \"%s\" is undefined.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The definition of \"%s\" isn't defined in the server\n"
		"    configuration object.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure \"%s\" has an entry in the server configuration object\n"
		" 2. Reserved job \"remote_access\" is automatically create on all\n"
		"    server objects whose \"Server: Modeling Method\" attribute is\n"
		"    set to \"Detailed Server\". If any such server objects exist\n"
		"    there should be a \"Server Definitions\" object in the network.\n"
		"\n",
		job_name_ptr,
		job_name_ptr,
		job_name_ptr);
	
	FOUT;
	}

void
server_log_attr_job_name (void)
	{

	/** This error occurs when a job definition is missing its name	**/
	FIN (server_log_attr_job_name (void));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" A job definition is missing a name. It will be\n"
		" ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the job definition configuration\n"
		"\n");
	
	FOUT;
	}

void
server_log_attr_job_redefinition (const char *job_name_ptr)
	{
	static int	msg_logged = OPC_FALSE;

	/** This error occurs when the job is redefined, that is,  	**/
	/** two or more job definitions in the server config object	**/
	/** have been assigned the same name.						**/
	FIN (server_log_attr_job_redefinition (*job_name_ptr));
	
	if (msg_logged == OPC_TRUE)
		FOUT;

	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The job \"%s\" has already been defined. The\n"
		" new definition will be ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		" 2. Multiple Server Configuration objects exist in the project with the same definitions.\n"
		"    In such a case, only the first occurrence will be considered.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the job configuration.\n"
		" 2. Remove duplicate job definitions.\n"
		" 3. Remove duplicate Sever Configuration objects, if they were placed in the\n"
		"    project inadvertently.\n"
		"\n"
		"There may be other duplicate job definitions, this message will not be\n"
		"repeated for each one of them.\n",
		job_name_ptr);
	
	/* Don't log any more messages	*/
	msg_logged = OPC_TRUE;
	
	FOUT;
	}


/** Disk Configuration errors **/

void
server_log_disk_config (const char *attribute_name_ptr, const char *attribute_value_ptr)
	{

	/** This error occurs when the a disk drive or a disk interface **/
	/** definition doesn't exist in the server config object		**/
	FIN (server_log_disk_config (*attribute_name_ptr, *attribute_value_ptr));
	
	op_prg_log_entry_write (
		server_config_disk_error_loghandle,
		"ERROR(S):\n"
		" The \"%s\" for \"%s\" is undefined.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The definition of \"%s\" isn't defined in the server\n"
		"    configuration object.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure that there is a Server Definitions object in the network\n"
		" 2. Ensure \"%s\" has an entry for \"%s\" in\n"
		"    the Server Definitions object\n"
		" 3. If you are not using the Specialized Server model (SSM) features,\n"
		"    please set the \"Server: Modeling Method\" attribute to\n"
		"    \"Simple CPU\"\n"
		"\n",
		attribute_name_ptr,
		attribute_value_ptr,
		attribute_value_ptr,
		attribute_name_ptr,
		attribute_value_ptr);
	
	FOUT;
	}

void
server_log_disk_access (const char *disk_name_ptr)
	{

	/** This error occurs when the undefined disk is referenced **/
	FIN (server_log_disk_access (*disk_name_ptr));
	
	op_prg_log_entry_write (
		server_config_disk_access_error_loghandle,
		"ERROR(S):\n"
		" Attempted to access an undefined disk \"%s\". All \n"
		" storage partitions accessing local storage are required to\n"
		" have that devices storage characteristics specified\n"
		" in the 'Local Storage Subsystem' attribute\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Disk configuration changed without updating\n"
		"    'Storage Partitions' table\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the job is accessing the correct disk\n"
		" 2. Ensure the disk devices information is in the\n"
		"    'Local Storage Subsystem' attribute definition\n"
		"\n",
		disk_name_ptr);
	
	FOUT;
	}

void
server_log_raid_group_count (const char *raid_name_ptr, const char *raid_type_ptr,
	int raid_min, int raid_increment, int raid_actual)
	{
	/** This error occurs when the a raid storage partition is configured with 	**/
	/** incorrect number of disks 												**/
	FIN (server_log_raid_group_count (raid_name_ptr, raid_type_ptr, raid_min, raid_increment, raid_actual));
	
	op_prg_log_entry_write (
		server_config_raid_group_error_loghandle,
		"ERROR(S):\n"
		" The number of disks for RAID storage partition \"%s\" is\n"
		" incorrect. A RAID array of type %s requires a\n"
		" minimum of %d disks in %d disk increments. You have\n"
		" %d disks defined for your array\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The RAID type is incorrect\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the RAID type is set correctly\n"
		" 2. Add or remove drives to the RAID storage partition. \n"
		"    This is done by adding disk drives to the storage partition \"%s\".\n"
		"\n",
		raid_name_ptr,
		raid_type_ptr,
		raid_min,
		raid_increment,
		raid_actual,
		raid_name_ptr);
	
	FOUT;
	}

void
server_log_unknown_raid (void)
	{

	/** This error occurs when the RAID storage partition is configured 	**/
	/** with an unknown RAID configuration type.							**/
	FIN (server_log_unknown_raid (void));
	
	op_prg_log_entry_write (
		server_config_raid_group_error_loghandle,
		"ERROR(S):\n"
		" An unknown RAID type was specified on a local storage partition\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The RAID type is incorrect\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the RAID type is set correctly\n"
		"\n");
	
	FOUT;
	}

void
server_log_disk_queue_error (void)
	{

	/** Internal server_disk model error 	**/
	FIN (erver_log_disk_queue_error (void));
	
	op_prg_log_entry_write (
		server_low_level_disk_error_loghandle,
		"ERROR(S):\n"
		" A disk operation was waiting on the wrong disk queue\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Unknown\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Contact the OPNET Technical Support\n"
		"\n");
	
	FOUT;
	}

void
server_log_undefined_partition_distribution (const char *operation_name_ptr, const char *job_name_ptr)
	{

	/** This error occurs when no partition is specified for an IO operation 	**/
	FIN (server_log_undefined_partition_distribution (*operation_name_ptr, *job_name_ptr));
	
	op_prg_log_entry_write (
		server_config_disk_access_error_loghandle,
		"ERROR(S):\n"
		" An attempt was made to perform a %s operation by\n"
		" the job \"%s\" for which no storage partition was specified. \n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. No %s storage partition access distribution was defined for this job\n"
		" 2. All storage partitions listed in the access distribution table have\n"
	   	"    an access weight of 0.0\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Define a %s storage partition access distribution for this job\n"
		" 2. At least one storage partition listed in the access distribution table\n"
	   	"    must have an access weight greater than 0\n"
		"\n",
		operation_name_ptr,
		job_name_ptr,
		operation_name_ptr,
		operation_name_ptr);
	
	FOUT;
	}

void
server_log_attr_disk_name (void)
	{

	/** This error occurs when a disk drive definition is missing a name	**/
	FIN (server_log_attr_disk_name (void));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" A disk drive definition is missing a name. It will be\n"
		" ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the disk configuration\n"
		"\n");
	
	FOUT;
	}

void
server_log_attr_disk_redefinition (const char *disk_name_ptr)
	{
	static int	msg_logged = OPC_FALSE;

	/** This error occurs if two disk types have been assigned the same name	**/
	FIN (server_log_attr_disk_redefinition (*disk_name_ptr));
	
	if (msg_logged == OPC_TRUE)
		FOUT;

	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The disk \"%s\" has already been defined. The\n"
		" new definition will be ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		" 2. Multiple Server Configuration objects exist in the project with the same definitions.\n"
		"    In such a case, only the first occurrence will be considered.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the disk configuration.\n"
		" 2. Remove duplicate disk definitions.\n"
		" 3. Remove duplicate Sever Configuration objects, if they were placed in the\n"
		"    project inadvertently.\n"
		"\n"
		"There may be other duplicate disk definitions, this message will not be\n"
		"repeated for each one of them.\n",
		disk_name_ptr);
	
	/* Don't log any more messages	*/
	msg_logged = OPC_TRUE;
	
	FOUT;
	}

void
server_log_attr_disk_max_seek (const char *disk_name_ptr, double max_seek, double average_seek)
	{

	/* The maximum seek time of the disk is less than its average seek time	**/
	FIN (server_log_attr_disk_max_seek (*disk_name_ptr, max_seek, average_seek));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The disk \"%s\" has a maximum seek time defined as %f.\n"
		" This must exceed the average seek time of %f to prevent\n"
		" an infinite loop condition.\n"
		"\n"
		" This drive definition will be ignored\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the disk configuration.\n"
		" 2. Correct the average and maximum seek time values\n"
		"\n",
		disk_name_ptr,
		max_seek,
		average_seek);
	
	FOUT;
	}

void
server_log_attr_disk_max_latency (const char *disk_name_ptr, 
	int rpm, double max_latency, double average_latency)
	{

	/** The maximum latency calculated from the spindle speed is less than average latency	**/
	FIN (server_log_attr_disk_max_latency (*disk_name_ptr, int rpm, max_latency, average_latency));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The disk \"%s\" has a maximum latency time defined as %f (%d RPM).\n"
		" This must exceed the average latency time of %f to prevent\n"
		" an infinite loop condition.\n"
		"\n"
		" This drive definition will be ignored\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the disk configuration.\n"
		" 2. Correct the average latency and spindle speed values\n"
		"\n",
		disk_name_ptr,
		max_latency,
		rpm,
		average_latency);
	
	FOUT;
	}

void
server_log_attr_interface_name (void)
	{

	FIN (server_log_attr_interface_name (void));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" A disk interface definition is missing a name. It will be\n"
		" ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the interface configuration\n"
		"\n");
	
	FOUT;
	}

void
server_log_attr_interface_redefinition (const char *interface_name_ptr)
	{
	static int	msg_logged = OPC_FALSE;

	FIN (server_log_attr_interface_redefinition (*interface_name_ptr));
	
	if (msg_logged == OPC_TRUE)
		FOUT;

	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The interface \"%s\" has already been defined. The\n"
		" new definition will be ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		" 2. Multiple Server Configuration objects exist in the project with the same definitions.\n"
		"    In such a case, only the first occurrence will be considered.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the interface configuration.\n"
		" 2. Remove duplicate interface definitions.\n"
		" 3. Remove duplicate Sever Configuration objects, if they were placed in the\n"
		"    project inadvertently.\n"
		"\n"
		"There may be other duplicate disk interface definitions, this message will not be\n"
		"repeated for each one of them.\n",
		interface_name_ptr);
	
	/* Don't log any more messages	*/
	msg_logged = OPC_TRUE;
	
	FOUT;
	}

/* Operating System Configuration errors */
void    
server_log_attr_OS_name (void)
	{

	/** This error occurs when the Operating System name is not **/
	/** specifed in a Operating System Definition in the		**/
	/** server config object									**/
	FIN (server_log_attr_OS_name (void));
	
	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" An Operating System Definition is missing a name. It will be\n"
		" ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the Operating System definition.\n"
		"\n");
	
	FOUT;
	}

void    
server_log_attr_OS_redefinition (const char *osname)
	{
	static int	msg_logged = OPC_FALSE;

	/** This error occurs when an Operating System is defined	**/
	/** multiple times in the server config object				**/
	FIN (server_log_attr_OS_redefinition (osname));
	
	if (msg_logged == OPC_TRUE)
		FOUT;

	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"ERROR(S):\n"
		" The Operating System \"%s\" has already been defined. The\n"
		" new definition will be ignored.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incomplete configuration.\n"
		" 2. Multiple Server Configuration objects exist in the project with the same definitions.\n"
		"    In such a case, only the first occurrence will be considered.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Complete the Operating System Definitions.\n"
		" 2. Remove duplicate Operating System definitions.\n"
		" 3. Remove duplicate Sever Configuration objects, if they were placed in the\n"
		"    project inadvertently.\n"
		"\n"
		"There may be other duplicate operating system definitions, this message will not be\n"
		"repeated for each one of them.\n",
		osname);
	
	/* Don't log any more messages	*/
	msg_logged = OPC_TRUE;
	
	FOUT;
	}

void    
server_log_attr_server_OS_name (const char *server_type_name_ptr, const char* osname)
	{
	/** This error occurs when an invalid operating system is configured	**/
	/** as the "Default Operating System" of a server type definition.		**/
	FIN (server_log_attr_server_OS_name (server_type_name_ptr, osname));

	op_prg_log_entry_write (
		server_config_definition_error_loghandle,
		"WARNING(S):\n"
		" The Server Type \"%s\" refers to an undefined default operating system.\n\n"
		" This server definition is being ignored. Simulation will not be affected, if\n"
	   	" this server definition is not used in the network model.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Operating System \"%s\" may not have been defined in the\n"
		"    \"Operating System Definitions\" attribute.\n"
		" 2. Operating System \"%s\" is not correctly defined in the\n"
		"    \"Operating System Definitions\" attribute.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Define the operating system in the Operating System Definitions.\n"
		" 2. Complete the server type definition.\n"
		"\n",
		server_type_name_ptr, osname, osname);

	FOUT;
	}

void    
server_log_adv_server_config_error (const char *error_msg)
	{
	/** Reports all errors related to Advanced Server Configuration compound attribute	**/
	FIN (server_log_adv_server_config_error (error_msg));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"%s\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incorrect definition of the Advanced Server Configuration compound attribute on server nodes.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1.  At least one CPU partition (the Default) has to be defined.\n"
		" 2.  CPU Partition names should be Unique.\n"
		" 3.  A default CPU Partition has to be defined (identified by name \"Default\").\n"
		" 4.  Job should be bound to a CPU Partition defined in the \"CPU Partitions\" attribute.\n"
		" 5.  Each CPU Partition definition should have at least one entry in the \"CPU List\"\n"
		"     attribute.\n"
		" 6.  Each Storage Partition that has been defined as type \"Local\" must be configured\n"
		"     with at least one disk in its \"Direct Attached\" compound attribute.\n"
		" 7.  Each disk configured for a local storage partition must be defined in\n"
		"     the \"Local Storage Subsystem\" compound attribute.\n"
		" 8.  RAID Configuration on a Local Storage partition should be one of:\n"
		"     \"None\"\n"
		"     \"RAID 0\"\n"
		"     \"RAID 1\"\n"
		"     \"RAID 0+1\"\n"
		"     \"RAID 5\"\n"
		"     \"RAID 5 (Read Verify)\"\n"
		" 9.  A SSA Interface has to have one and only one interface channel defined.\n"
		" 10. Each disk configured in the \"Local Storage Subsystem\" compound attribute\n"
		"     has to have unique disk name.\n"
		" 11. If you are not using the Advanced Server model features,\n"
		"     please set the \"Server: Modeling Method\" attribute to\n"
		"     \"Simple CPU\"\n"
		"\n",
		error_msg);

	FOUT;
	}

void    
server_log_cfgerr_no_os_definition (const char *partn_name, const char *osname)
	{
	/** Incorrect OS specified for the CPU Partition definition **/
	FIN (server_log_cfgerr_no_os_definition (partn_name, osname));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"OS \"%s\" specified for CPU Partition \"%s\", is not defined in the Server_Config object\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incorrect definition of the Advanced Server Configuration compound attribute on server nodes.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Include the definition for %s in the \"Operating System Definitions\" attribute\n"
		"    of the Server_Config object.\n"
		"\n",
		osname, partn_name, osname);

	FOUT;
	}

void
server_log_measured_io_error (const char *err_msg)
	{
	/** The event handle carried in the measured IO queue does not 	**/
	/** match with the current measured IO completion event.		**/
	FIN (server_log_measured_io_error (err_msg));
	
	op_prg_log_entry_write (
		server_low_level_measured_io_error_loghandle,
		"ERROR(S):\n"
		"%s\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Internal error: event incorrectly identified as a Measured IO Completion event\n"
		" 2. Internal error: possible data corruption\n"
		"\n"
		"SUGGESTIONS:\n"
		" Contact OPNET Technical Support\n"
		"\n",
		err_msg);

	FOUT;
	}



/* Log messages related to remote storage partitions - configuration error	*/
void	
server_log_invalid_remote_access_transport (const char* partn_name, 
					ServerT_RSA_Method access_method, const char* proto_name)
	{
	
	/** The Remote Access Method attribute of a remote partition identifies	**/
	/** which transport protocol can be used to access the remote server	**/
	FIN (server_log_invalid_remote_access_transport (partn_name, access_type, proto_name));
	
	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		" Remote partition \"%s\" was configured with remote access method\n"
		" \"%s\" cannot use \"%s\" transport protocol\n"	
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The Remote Access Method was changed without updating\n"
		"    the Remote Access Transport Protocol\n"
		"\n"
		"SUGGESTIONS:\n"
		" Update the Remote Access Transport Protocol, the following are\n"
		" valid combinations:\n"	
		"  1. Remote Access Method: iSCSI\n"
		"     Transport Protocol allowed: TCP, FC, DDP, UDP\n"
		"  2. Remote Access Method: FC\n"
		"     Transport Protocol allowed: FC, DDP\n"
		"\n",
		partn_name, ((access_method == ServerC_RSA_Method_FC)? "FC" : "iSCSI"),
		proto_name);
	
	FOUT;
	}

/* Log messages related to remote storage partitions - Run time internal errors	*/

void	
server_log_rsa_cannot_find_app_module (const char *partn_name)
	{
	/** This error occurs when an attempt is made to access a remote 	**/
	/** storage partition, however the application module cannot be		**/
	/** located on that node model.										**/
	FIN (server_log_rsa_cannot_find_app_module (partn_name));

	op_prg_log_entry_write (
		server_low_level_remote_io_error_loghandle,
		"ERROR(S):\n"
		" An attempt was made to access storage partition \"%s\"\n"
		" which is of type REMOTE. The remote storage access request\n"
		" is handled by the \"application\" module (identified by the\n"
		" \"model\" attribute of the processor being set to \"gna_clsvr_mgr\".\n"
		" Such a module was not found on this node's node model.\n"	
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The node model is a custom model and the application module\n"
		"    does not belong to the model.\n"	
		"\n"
		"SUGGESTIONS:\n"
		" 1. Use a advanced server node model that has an application module\n"
		"\n",
		partn_name);
	
	FOUT;
	}

void	
server_log_remote_io_aborted (const char *remote_server, const char *remote_partition, 
																		ServerT_Disk_Operation op)
	{
	static Boolean		log_written = OPC_FALSE;
	
	/** This is a warning to indicate that a remote IO operation was aborted	**/
	FIN (server_log_remote_io_aborted (remote_server, remote_partition, op));
	
	if (log_written == OPC_FALSE)
		{
		op_prg_log_entry_write (
			server_low_level_remote_io_error_loghandle,
			"Warning(S):\n"
			" Remote \"%s\" operation to access \"%s\" partition of\n"
			" \"%s\" server was aborted. Continuing with next\n"
			" step of the job.\n"	
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. The remote storage access client could not open a transport\n"	
			"    connection with the remote storage server\n"	
			" 2. Link/Node failure resulting in connectivity being disrupted\n"		
			" 3. Remote server could not handle request\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. Make sure that remote storage client is using the same transport\n"
			"    protocol as that used by the remote storage server\n"
			" 2. If the cause of the error is loss of connectivity then this\n"	
			"    is the expected behavior.\n"
			"\n"
			"This message will not be repeated.\n"
			"\n",
			((op == ServerC_Disk_Operation_Read) || (op == ServerC_Disk_Operation_Page_Read)) ? "read" : "write",
			remote_partition, remote_server);	
		
		/* Don't write any more messages	*/
		log_written = OPC_TRUE;
		}
		
	FOUT;
	}

void	
server_log_unexpected_ici_rsa_complete (const char *ici_format_str)
	{
	/** This error occurs when an invalid ICI is associated with a remote IO completion event	**/
	FIN (server_log_unexpected_ici_rsa_complete (ici_format_str));

	op_prg_log_entry_write (
		server_low_level_remote_io_error_loghandle,
		"Internal ERROR(S):\n"
		" Invalid ICI of format \"%s\" was associated with remote IO\n"
		" completion event.\n"	
		"\n"
		"SUGGESTIONS:\n"
		" Contact OPNET Technical Support.\n"
		"\n",
		ici_format_str);
	
	FOUT;
	}

void	
server_log_rsa_complete_event_to_wrong_process (int indented_pro_id, int delivered_pro_id)
	{
	/** This error occurs when a remote IO completion event is delivered to a invalid process	**/
	FIN (server_log_rsa_complete_event_to_wrong_process (indented_pro_id, delivered_pro_id));

	op_prg_log_entry_write (
		server_low_level_remote_io_error_loghandle,
		"Internal ERROR(S):\n"
		" Remote IO completion event was delivered to process id %d\n"	
		" However the intended receiver was process id %d.\n"	
		"\n"
		"SUGGESTIONS:\n"
		" Contact OPNET Technical Support.\n"
		"\n",
		delivered_pro_id, indented_pro_id);

	FOUT;
	}

void
server_log_invalid_storage_partition (const char* partn_name)
	{
	/** Storage Partition with name 'partn_name' not defined in the 	**/
	/** Storage Partitions attribute.									**/
	FIN (server_log_invalid_storage_partition (partn_name));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"Storage Partition (\"%s\") not defined.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Storage Partition (\"%s\") not defined in the Storage Partitions attribute.\n"
		" 2. Invalid Storage Partition (\"%s\") specified in the Read/Write/Paging\n"
		"    storage access distribution.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Include the definition for \"%s\" in the \"Storage Partitions\" attribute\n"
		"    of the server node\n"
		" 2. Specify a storage partition that has been already defined.\n"
		"\n",
		partn_name, partn_name, partn_name, partn_name);

	FOUT;
	}

void
server_log_local_partition_null (const char* partn_name)
	{
	/** Partition type is set to 'Local' however local_storage is set to null	**/
	/** error in parsing information or data not parsed yet.					**/
	FIN (server_log_local_partition_null (partn_name));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"Storage Partition (\"%s\") Type set to \"Local\", \n"
		"however the local partition information could not be accessed.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incorrect storage partitions' configuration\n"
		" 2. Internal error: data being accessed before it is parsed.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Check the storage partitions' configuration\n"
		"\n",
		partn_name);

	FOUT;
	}

void    
server_log_invalid_cpu_range (const char *error_msg, const char* partn_name)
	{
	/** Reports all errors related to CPU List specification of a CPU Partition	**/
	FIN (server_log_invalid_cpu_range (error_msg));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"%s\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Incorrect CPU List specification for CPU Partition \"%s\".\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. If you want to assign all unassigned CPUs to a CPU Partition, both \"Start CPU\"\n"
		"    and \"End CPU\" should be set to \"All Unassigned\"\n"
		" 2. Value of both \"Start CPU\" and \"End CPU\" should be <= [num_cpus - 1]\n"
		"\n",
		error_msg, partn_name);

	FOUT;
	}
	
void   
server_log_cfgerr_no_default_partition (void)
	{
	/** Every server has to have a Default CPU partition definition.	**/
	FIN (server_log_cfgerr_no_default_partition ());

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"Default CPU Partition has not been defined\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Default CPU Partition (identified by partition name \"Default\") has not been defined\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Include a Default CPU Partition definition in the node's \n"
		"    \"Server: Advanced Server Configuration -> CPU Partitions\" compound attribute\n"
		"\n");

	FOUT;
	}

void
server_log_cfgerr_incompatible_os (int cpu)
	{
	/** Every CPU has to have the same time slice, no matter how many OSes are running on it	**/
	FIN (server_log_cfgerr_incompatible_os (cpu));

	op_prg_log_entry_write (
		server_config_adv_server_error_loghandle,
		"ERROR(S):\n"
		"CPU \"%d\" is configured to run two or more Operating Systems with different\n"
		"timeslices.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. CPU \"%d\" is shared by multiple CPU Partitions, and these partitions are running\n"
		"    Operating Systems with differing timeslices.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. All the partitions that share CPU \"%d\" should have Operating Systems with the\n"
		"    same timeslice. Timeslice is configured in the \"Operating System Definition\"\n"
		"    attribute of the Server_Config object.\n"
		" 2. If you did not intend to share the CPU, check the CPU Partition definition for\n"
		"    for overlapping CPU indices.\n"
		"\n",
		cpu, cpu, cpu);

	FOUT;
	}

void
server_log_cfgerr_no_cpu_assigned (const char* partn_name, const char* job_name)
	{
	static Boolean		log_written = OPC_FALSE;

	/** atleast one CPU should be assigned to every CPU partition which has a Job bound to it 	**/
	FIN (server_log_cfgerr_no_cpu_assigned (partn_name, job_name));

	if (log_written == OPC_FALSE)
		{
		op_prg_log_entry_write (
			server_config_adv_server_error_loghandle,
			"WARNING(S):\n"
			"Job \"%s\" is bound to CPU Partition \"%s\", which does not have any CPUs assigned to it.\n"
			"This job will not be processed since it has no CPUs to run on. You will notice that job queue\n"
			"of the CPU Partition \"%s\" to keep on increasing.\n"
			"\n"
			"If this is the expected behavior then you can ignore this message.\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. Incorrect job to CPU Partition assignment.\n"
			" 2. Incorrect CPU Partition configuration.\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. Bind the job \"%s\" to a CPU Partition with at least one CPU\n"
			" 2. Update the CPU Partition \"%s\" definition to include at least one CPU\n"
			"\n"
			"This message will not be repeated.\n"
			"\n",
			job_name, partn_name, partn_name, job_name, partn_name);
		
		/* Don't write any more messages	*/
		log_written = OPC_TRUE;
		}

	FOUT;
	}


/** Low level errors which indicate internal model problems **/

void
server_log_missing_process (const char *process_name_ptr)
	{

	/** This error indicates a more fundamental problem in		**/
	/** model usage and should never occur.						**/
	FIN (server_log_missing_process (*process_name_ptr));
	
	op_prg_log_entry_write (
		server_low_level_missing_process_error_loghandle,
		"ERROR(S):\n"
		" Process discovery from the process registry failed\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Attempted to access process \"%s\" before it\n"
		"    initialized\n"
		" 2. Multiple instances of the child process were\n"
		"    created on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the process was created on this node\n"
		" 2. Ensure the process has registered before attempting\n"
		"    discovery\n"
		" 3. Ensure only one child instance was created\n"
		"\n",
		process_name_ptr);
	
	FOUT;
	}

void
server_log_zero_interarrival (void)
	{

	FIN (server_log_zero_interarrival (void));
	
	op_prg_log_entry_write (
		server_low_level_zero_interarrival_loghandle,
		"ERROR(S):\n"
		" A job has a zero interarrival time, possibly creating\n"
		" an infinite loop.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. A distribution has been specified which converges to zero.\n"
		" 2. An incorrect distribution was supplied\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. If this isn't a standalone application, set the interarrival\n"
		"    time to 'None'\n"
		" 2. Ensure you've specified a distribution which doesn't converge\n"
		"    to zero.\n"
		"\n");
	
	FOUT;
	}

void
server_log_missing_argmem (void)
	{

	FIN (server_log_missing_argmem (void));
	
	op_prg_log_entry_write (
		server_low_level_missing_argmem_loghandle,
		"ERROR(S):\n"
		" Information expected from the parent process wasn't received.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The child is being spawned from a customized process.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the required information is passed to the child process.\n"
		"\n");
	
	FOUT;
	}

void
server_log_missing_attribute (const char *attribute_name_ptr)
	{

	FIN (server_log_missing_attribute (*attribute_name_ptr));
	
	op_prg_log_entry_write (
		server_low_level_missing_attribute_loghandle,
		"ERROR(S):\n"
		" Process was unable to find the attribute \"%s\".\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. A customized process model removed or renamed a required attribute.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Ensure the required attribute is defined.\n"
		"\n",
		attribute_name_ptr);
	
	FOUT;
	}

void
server_log_count_negative (const char *job_name)
	{
	
	FIN (server_log_count_negative (job_name));
	
	op_prg_log_entry_write (
		server_low_level_job_handle_errors_loghandle,
		"ERROR(S):\n"
		" Internal error, caused by either the count of cached writes\n"
		" or count of replications for job \"%s\" is negative\n"	
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Unexpected sequence of events.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Please report the problem to OPNET Technical Support.\n"
		"\n",
		job_name);
	
	FOUT;	
	}	

void	
server_log_internal_server_dispatch_error (const char *msg, const char *job_name)
	{
	FIN (server_log_internal_server_dispatch_error (msg, job_name));
	
	op_prg_log_entry_write (
		server_low_level_job_handle_errors_loghandle,
		"ERROR(S):\n"
		" Internal error while processing an instance of job \"%s\"\n"
		" Message: %s\n"	
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Unexpected sequence of events.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Please report the problem to OPNET Technical Support.\n"
		"\n",
		job_name, msg);

	FOUT;
	}
