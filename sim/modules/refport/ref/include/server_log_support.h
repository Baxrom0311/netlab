/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_log_support.h (4569 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of servers/server_mgr.pr.c.
 */
/* server_log_support.h 				*/						       
/* Server support package to log error  */
/* and information messages.			*/

/****************************************/
/*  	Copyright (c) 1987-2008 		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_SERVER_LOG_SUPPORT_H_INCLUDED_
#define _SERVER_LOG_SUPPORT_H_INCLUDED_

#include "server_support.h"

#if defined (__cplusplus)
extern "C" {
#endif


/* A simulation attribute which can be used to limit the number of messages printed */
#define SERVERC_CONF_LOG_LIMIT	"server_config_log_limit"

/* The log must be initialized before used */
void	server_log_support_init (void);

/* Operating System Configuration errors */
void	server_log_attr_OS_name (void);
void 	server_log_attr_OS_redefinition (const char* osname);
void 	server_log_attr_server_OS_name (const char* server_type_name_ptr, const char* osname);

/* Advanced Server Configuration errors */
/* this function is used for reporting most of the errors related to 	*/
/* the "Advanced Server Configuration" compound attribute.		 		*/
void	server_log_adv_server_config_error (const char* error_msg);
void	server_log_cfgerr_no_os_definition (const char* partn_name, const char *osname);
void	server_log_cfgerr_no_default_partition (void);
void	server_log_cfgerr_incompatible_os (int cpu);
void	server_log_cfgerr_no_cpu_assigned (const char* partn_name, const char* job_name);
void	server_log_invalid_cpu_range (const char* error_msg, const char* partn_name);
void	server_log_local_partition_null (const char* partn_name);
void	server_log_invalid_storage_partition (const char* partn_name);
void	server_log_invalid_remote_access_transport (const char* partn_name, 
								ServerT_RSA_Method access_type, const char* proto_name);

/* CPU Configuration errors */
void	server_log_cfgerr_no_server_type (const char* server_type_name_ptr);
void	server_log_cfgerr_no_benchmark_type (const char* job_class_name_ptr,
			const char *measured_name_ptr, const char* target_name_ptr);
void	server_log_cfgerr_measured_not_target (
			const char * measured_server_name, const char * target_server_name);
void	server_log_attr_server_name (void);
void	server_log_attr_server_redefinition (const char* server_name_ptr);
void	server_log_job_config (const char* job_name_ptr);
void	server_log_attr_job_name (void);
void	server_log_attr_job_redefinition (const char* job_name_ptr);

/* Disk Configuration errors */
void	server_log_disk_config (const char* attribute_name_ptr, const char *attribute_value_ptr);
void	server_log_disk_access (const char* disk_name_ptr);
void	server_log_raid_group_count (const char *raid_name_ptr, const char *raid_type_ptr,
			int raid_min, int raid_increment, int raid_actual);
void	server_log_unknown_raid (void);
void	server_log_disk_queue_error (void);
void	server_log_undefined_partition_distribution (const char *operation_name_ptr,
			const char *job_name_ptr);
void	server_log_attr_disk_name (void);
void	server_log_attr_disk_redefinition (const char *disk_name_ptr);
void	server_log_attr_disk_max_seek (const char *disk_name_ptr, double max_seek, double average_seek);
void	server_log_attr_disk_max_latency (const char *disk_name_ptr, 
			int rpm, double max_latency, double average_latency);
void	server_log_attr_interface_name (void);
void	server_log_attr_interface_redefinition (const char *interface_name_ptr);
void	server_log_remote_io_aborted (const char *remote_server, const char *remote_partition, 
																		ServerT_Disk_Operation op);
	
/* Low-level errors which indicate internal model problems */
void	server_log_missing_process (const char *process_name_ptr);
void	server_log_zero_interarrival (void);
void	server_log_missing_argmem (void);
void	server_log_missing_attribute (const char *attribute_name_ptr);
void    server_log_measured_io_error (const char *err_msg);
void	server_log_rsa_cannot_find_app_module (const char *partn_name);
void	server_log_unexpected_ici_rsa_complete (const char *ici_format_str);
void	server_log_rsa_complete_event_to_wrong_process (int indented_pro_id, int delivered_pro_id);
void	server_log_count_negative (const char *job_name);
void	server_log_internal_server_dispatch_error (const char *msg, const char *job_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif				/* _SERVER_LOG_SUPPORT_H_INCLUDED_	*/

