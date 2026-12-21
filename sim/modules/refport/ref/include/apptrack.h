/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/apptrack.h (5266 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of applications/apptrack_support.ex.c (component 2).
 */

/****************************************/
/*       Copyright (c)  2005-2008       */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250        */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/

#ifndef _apptrack_h_
#define _apptrack_h_
/* MODIFICATION HISTORY														*/
/*  3 Feb 05 JCS	Added another flavor of apptrack_init ().				*/
/*  4 Feb 05 JCS	Added ApptrackT_Profile_Info and support functions.		*/
/*  9 Feb 05 JCS	Changed arg. to apptrack_pk_type_info_get ().			*/

/***** Include files *****/
#include <opnet.h>
#include <atc.h>
#include <oms_data_def.h>
#include <oms_qm.h>
#include <oms_dist_support.h>
#include <oms_resource_defs.h>
#include <asm_server_api.h>
#include <gna_ace_api.h>
#include <gna_support.h>
#include <oms_dim_stat_support.h>
#include <oms_tan.h>

#if defined (__cplusplus)
extern "C" {
#endif

/** AptrackT_Ace_Clsvr_Cli_Info: Used for passing argmem when 	**/
/** gna_ace_task_cli is invoked by gna_clsvr_mgr          		**/ 
/** Note: app_instance_id_ptr is a new data memeber				**/
typedef struct
   {
   GnaT_Ace_Conn_Info*             conn_info_ptr;                /* Info of the connection to operate on       */
   OmsT_Resource_Handle            cpu_resource_handle;          /* Handle to the CPU for modeling contention  */
   AsmT_Server_Job_Table_Handle    job_table_handle;             /* Handle to the Advanced Server Model        */ 
   char*                           stat_annotation_str;          /* Annotation for the ACE stats               */
   List*                           ports_in_use_lptr;            /* List of ports in use for passive conns     */
   GnaT_Ace_Tier_Job_Info*         job_info_ptr;                 /* Advanced Server Model Job Information      */
   GnaT_Ace_Contention_Model       contention_model;             /* Simple or Advanced Contention Model        */
   GnaT_Trace_File_Type            trace_file_type;              /* ACE or AED                                 */
   OpT_Int32*					   app_instance_id_ptr;			 /* Application instance id ptr */
   Boolean            			   pyscript_exists;              /* ACE/simple AED or complex AED              */
   PrgT_Bin_Hash_Table**		   active_oms_jobs_htbl_pptr;	 /* Table of active OMS Resource job handles  	*/		
   PrgT_Bin_Hash_Table**		   active_server_jobs_htbl_pptr; /* Table of active Adv Server job handles  	*/	
   int*							   job_htbl_next_key_ptr;		 /* Integer key to the jobs hash tables		*/	
  
   } ApptrackT_Ace_Clsvr_Cli_Info;

typedef enum 
	{
	ApptrackC_Kp_Create,
	ApptrackC_Kp_Destroy,
	ApptrackC_Kp_Instance_Register,
	ApptrackC_Kp_Instance_Create,
	ApptrackC_Kp_Pk_Tag,
	ApptrackC_Kp_Pk_Reception_Record,
	ApptrackC_Kp_Instance_Complete,
	ApptrackC_Kp_Tx_Enqueue,
	ApptrackC_Kp_Rp_Proc_Disable,
	ApptrackC_Kp_Rx_Record,
	ApptrackC_Kp_Type_Name_Get,
	ApptrackC_Kp_Pk_Type_Info_Get,
	ApptrackC_Kp_Invalid
	} ApptrackT_Kp_Type;

/** Structure used to hold the apptrack parameters and state for			**/
/** each node-profile pair.													**/
/** The first 4 fields are set by parsing the compound attribute, and the	**/
/** others are initialized to zero.											**/
/** If max_applications is zero, then the feature is disabled.				**/
typedef struct _ApptrackT_Profile_Info
	{
	double	start_time;						/* Only apps started between	 */
	double	end_time;						/* These times are instrumented. */
	int		track_every_nth;				/* 1st time is always tracked.	 */
	int		max_applications;				/* Track only this many apps.	 */
											/* zero disables the feature.	 */
	int		current_application_count;		/* Incremented for each app.	 */
	int		num_applications_instrumented;	/* Count of number apps			 */
											/* which were instrumented.		 */
	} ApptrackT_Profile_Info;

void apptrack_init_core (Boolean self_destruct);
OpT_Int32 apptrack_app_type_id_get (const char* app_type);
OpT_Int32 apptrack_instance_create (const char* app_type, const char* app_name);
void apptrack_pk_tag (Packet* pkptr, OpT_uInt32 app_instance_id);
Compcode apptrack_pk_type_info_get (Packet* pkptr, int* num_types, OpT_uInt32 ** type_array);
void apptrack_pk_reception_record (Packet* pkptr);
void apptrack_instance_complete (OpT_uInt32 app_instance_id);
char* apptrack_type_name_get (OpT_uInt32 type_code);
void apptrack_tx_enqueue_flag (Packet* pkptr);
void apptrack_rx_processing_disable (Objid rx_objid);
void apptrack_rx_record (Packet* pkptr);
void apptrack_destroy (void* DUMMY_PTR , int DUMMY_VALUE );

ApptrackT_Profile_Info*
apptrack_profile_attr_parse (Objid app_dly_tracking_objid);

Boolean
apptrack_new_application_start (ApptrackT_Profile_Info* profile_info_ptr);

Compcode
apptrack_profile_info_insert (const char* profile_name, Objid node_objid,
	ApptrackT_Profile_Info* profile_info_ptr);

/* Used to get the state.  If OPC_NIL is returned, then the apptrack feature */
/* is turned off.															 */
ApptrackT_Profile_Info*
apptrack_profile_info_access (const char* profile_name, Objid node_objid);


#define	apptrack_init()	apptrack_init_core(OPC_TRUE)

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _apptrack_h_	*/
