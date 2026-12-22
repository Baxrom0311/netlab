/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_routing_convergence.ex.c (40111 bytes, 1074 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* OPNET Model Support package  */
/* Support package for routing 	*/
/* convergence statistics.      */

/****************************************/
/* 		Copyright (C) 1986-2008		*/
/*       by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/
#include <oms_routing_convergence.h>
#include <oms_tan.h>
#include <oms_ot_support.h>

/* Set the start of convergence interval    */
/* to this macro when outside a convergence */
/* cycle. 									*/
#define CONVERGENCE_REACHED				-1.0
#define NO_PARENT_HANDLE	   			OPC_NIL
#define NO_PARENT_KEY				    OPC_OBJID_INVALID

#define  OT_FILE_START_CONVERGENCE 		-1.0
#define  OT_FILE_CONVERGENCE_REASON 	-2.0

/* The hash keys used in the convergence objects' hashes    */
/* are based on the node object id of routers and the objid */
/* of the top subnet, i.e. 0. We will be hiding this imple- */
/* -mentation detail from the clients of routing convergence*/
typedef Objid OmsT_Hash_Key;  

/* Type of actions involving access to an OT file */
typedef enum
	{
	OmsC_OT_Table_Input_Access_Query = 0, 
	OmsC_OT_Table_Input_Access_Block, 
	OmsC_OT_Table_Input_Access_Open
	} OmsT_OT_Table_Input_Access_Action; 

typedef struct OmsT_Convg_Stathandle
	{
	/* TRUE, if statistic is selected 	*/
	/* No values written to shandle,  	*/
	/* if 'used' == FALSE. 		   		*/		
	Boolean		used;    
	Stathandle  shandle;  
	} OmsT_Convg_Stathandle; 

/* The structure describing an instance of routing convergence */
/* monitoring in a router. */
struct OmsT_Generic_Convergence_Object
	{
	/* Start of the current convergence cycle */
	double	start_convg_time;  

    /* Note there is no need for maintaining an "end_convg_time" since we will   */
	/* find out via op_sim_time() what that time is, before writing to the stat  */
	/* handle. */
	
	/* Wait for this timer's expiry before declaring convergence.*/
	Evhandle	pending_tau_intrpt_evhandle; 

    /* Array of convergence statistics. The indices into*/
	/* this array are defined by symbolic macros above.	*/	
	OmsT_Convg_Stathandle convergence_stat_handle [OmsC_Max_Stat_Index]; 
	
	/* Remember the pointer to the statistic next in	*/
	/* hierarchy, e.g. network level. 					*/	
	OmsT_Convergence_Handle	parent_handle; 
	
#if defined (OPD_PARALLEL)
	/* Spinlock for serializing access to shared routing tables in the parallel kernel */
	PrgT_Mt_Spinlock		spinlock;
#endif

	/* Keep the name of the router or of the subnet 	*/
	/* handy for reporting in OT file.					*/
	char*	context_name; 
	}; 

/* Global variable to define the convergence definition timer.   */
/* Note that our definition of convergence is based on waiting   */
/* for a time interval in which no further signs of convergence  */
/* occur before we declare the element in question has converged.*/
static double OmsI_Convergence_Timer = 5.0; 
 
/* Global hash tables corresponding to each protocol whose  */
/* convergence will be recorded. 							*/
static PrgT_String_Hash_Table* OmsI_Routing_Convg_Ospf_Hash_Table_Ptr; 

static PrgT_String_Hash_Table* OmsI_Routing_Convg_RIP_Hash_Table_Ptr; 

static PrgT_String_Hash_Table* OmsI_Routing_Convg_IP_Hash_Table_Ptr; 

static PrgT_String_Hash_Table* OmsI_Routing_Convg_EIGRP_Hash_Table_Ptr;

static PrgT_String_Hash_Table* OmsI_Routing_Convg_BGP_Hash_Table_Ptr;

PrgT_String_Hash_Table* OmsI_Routing_Convg_PIMSM_Hash_Table_Ptr;

static PrgT_String_Hash_Table* OmsI_Routing_Convg_IKE_Hash_Table_Ptr;

static PrgT_String_Hash_Table* OmsI_Routing_Convg_GDC_Hash_Table_Ptr;

static PrgT_String_Hash_Table* OmsI_Routing_Convg_HAIPE_LEPT_Hash_Table_Ptr;

static PrgT_String_Hash_Table* OmsI_Routing_Convg_HAIPE_PEPT_Hash_Table_Ptr;

PrgT_String_Hash_Table* OmsI_Routing_Convg_Custom_Hash_Table_Ptr;

/* These arrays hold the names of columns in the OT table */
/* recording routing convergence events. 				  */
static int    oms_routing_convg_table_column_number = 6; 
static const char* oms_routing_convg_table_column_names [] = {"Start Time", "Start Node", "End Time", "End Node", 
														"Duration", "Details"};

/****** Internally callable prototypes ******/

/* Function to insert in a convergence hash a convergence object */
static void 
oms_routing_convg_object_store (PrgT_String_Hash_Table* hash_table_ptr, 
	OmsT_Hash_Key key, void* description_handle, OmsT_Generic_Convergence_Object* gco_ptr); 

/* Function to retrieve for the purpose of updating a convergence statistic */
static OmsT_Generic_Convergence_Object* 
oms_routing_convg_object_access (PrgT_String_Hash_Table* hash_table_ptr, 
	OmsT_Hash_Key key, void* description_handle); 

/* Function to initiate a convergence object. */
static void 
oms_routing_convg_object_init (OmsT_Generic_Convergence_Object* gco_ptr, 
	PrgT_String_Hash_Table* hash_table_ptr,	OmsT_Convg_Stathandle* convg_stat_handle_array,
	Objid context_objid, OmsT_Hash_Key parent_key, void* description_handle);

static PrgT_String_Hash_Table*
oms_routing_convergence_hash_init (OmsT_Convergence_Object_Type convg_obj_type);

static void oms_routing_convg_ot_file_notify (OmsT_Generic_Convergence_Object* gco_ptr, double time, 
	char* context_name, char* reason, double duration);

static void oms_routing_convg_stathandles_from_statnames_get (OmsT_Stat_Names_Set convg_stat_names,
	OmsT_Convg_Stathandle* sh_array, int statistic_scope, int dim_stat_index, void* description_handle);

static Boolean oms_routing_convg_ot_table_input_accept (OmsT_Generic_Convergence_Object* gco_ptr, 
	OmsT_OT_Table_Input_Access_Action action);

static OmaT_Ot_Table* 
oms_routing_convg_ot_table_get (OmsT_Generic_Convergence_Object* gco_ptr);
	
static OmaT_Ot_Table* 
oms_routing_convg_main_ot_table_get (void);

/* Callback functions		*/
#if defined (__cplusplus)
extern "C" {
#endif

static void	oms_routing_convergence_timer_expiry (void* gco_ptr, int convg_obj_type);
static void oms_routing_convg_ot_file_close (void* table_ptr, int dummy_code); 

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/****** Externally callable functions ******/

DLLEXPORT OmsT_Convergence_Handle
oms_routing_convergence_register (OmsT_Convergence_Object_Type convg_obj_type, 
   Objid router_objid, void* description_handle, OmsT_Stat_Names_Set convg_stat_names,
   OmsT_Stat_Names_Set parent_convg_stat_names, int dim_stat_index)
   {
   static  Boolean					convg_definition_timer_read = OPC_FALSE;
   PrgT_String_Hash_Table* 			hash_table_ptr = OPC_NIL;
   OmsT_Generic_Convergence_Object* gco_ptr; 
   OmsT_Generic_Convergence_Object* parent_gco_ptr; 
   OmsT_Hash_Key 					key; 
   OmsT_Convergence_Handle			ret_handle; 
   
   OmsT_Convg_Stathandle			convg_stat_handle_array [OmsC_Max_Stat_Index];
   OmsT_Convg_Stathandle			parent_convg_stat_handle_array [OmsC_Max_Stat_Index];

   /* Returns the key in the hash for the inserted convergence object  -     */
   /* the client context will preserve this key in order to steer subsequent */
   /* relevant network events to the right convergence object in the hash.   */
   FIN(oms_routing_convergence_register (convg_obj_type, router_objid, description_handle, convg_stat_handle, dim_stat_index));

   /* Read in the value of the convergence definition  */
   /* timer from a global attribute. Do this only once.*/           
   if (convg_definition_timer_read == OPC_FALSE)
	   {
	   if (op_ima_sim_attr_exists ("Routing Activity Idle Timer"))
		   {
		   op_ima_sim_attr_get (OPC_IMA_DOUBLE, "Routing Activity Idle Timer", 
			   &OmsI_Convergence_Timer); 
		   }
	   
	   convg_definition_timer_read = OPC_TRUE; 
	   }
   
   
   /* Make sure the appropriate hash is created now, if not done previously */
   hash_table_ptr = oms_routing_convergence_hash_init (convg_obj_type); 
   
   /* Typecast the node objid of the router   */
   /* registering for convergence into the    */
   /* hash key type. Although the hash key    */
   /* type is typedef-ed to Objid, this       */
   /* extra level allows for more flexibility */
   /* should we add more convergence stats    */
   /* to the existing hierarchy, thus making  */
   /* it necessary to enhance the hash key.   */
   key = (OmsT_Hash_Key) router_objid; 
   
   /* Check if the convergence object has not */
   /* been already inserted into the hash by  */
   /* another process running on this router. */
   gco_ptr = oms_routing_convg_object_access (hash_table_ptr, key, description_handle);
   
   if (gco_ptr != OPC_NIL)
	   {
	   ret_handle = (OmsT_Convergence_Handle) gco_ptr; 
	   
	   /* Since the convergence object to be inserted */
	   /* is already in the hash, nothing left to do. */
	   FRET (ret_handle); 
	   }

   /* Prepare stathandles for local convergence statistics */
   oms_routing_convg_stathandles_from_statnames_get (convg_stat_names, 
	   convg_stat_handle_array, OPC_STAT_LOCAL, dim_stat_index, description_handle);
   
   /* Prepare stathandles for global convergence statistics */
   oms_routing_convg_stathandles_from_statnames_get (parent_convg_stat_names,
	   parent_convg_stat_handle_array, OPC_STAT_GLOBAL, dim_stat_index, description_handle); 
   
   /* Before allocating a new convergence object  */
   /* we need to check if the corresponding local */
   /* convergence stats are being collected. If   */
   /* these statistics are not collected, then it */
   /* does not make sense to even allocate a new  */
   /* convergence object. 						  */

   /* If one of the local convergence statistics is collected, then  */
   /* create a convergence object corresponding to these statistics. */
   if ((convg_stat_handle_array [OmsC_Convg_Time_Stat].used == OPC_TRUE)
	   || (convg_stat_handle_array [OmsC_Convg_Activity_Stat].used == OPC_TRUE))
	   {
	   /* Allocate a new convergence object */
	   gco_ptr = (OmsT_Generic_Convergence_Object*) op_prg_mem_alloc (sizeof
		   (OmsT_Generic_Convergence_Object));
   
	   /* Initialize the new convergence object.       */
	   /* Assume that there is only one hierarchically */
	   /* superior statistic for any router level stat */
	   /* namely the network level statistic - its key */
	   /* will be the top subnet's id, namely 0.       */
	   oms_routing_convg_object_init (gco_ptr, hash_table_ptr, convg_stat_handle_array, router_objid, 
		   (OmsT_Hash_Key) 0, description_handle); 
   
	   /* Insert the new convergence object       */
	   oms_routing_convg_object_store (hash_table_ptr, key, description_handle, gco_ptr);
	   
	   /* Insert the convergence object containing the hierarchically        */
	   /* superior convergence statistic (e.g. network level statistic)      */
 
	   /* First, check if the hierarchically superior stat is not already in */
	   parent_gco_ptr = (OmsT_Generic_Convergence_Object*) gco_ptr->parent_handle; 

	   if (parent_gco_ptr == OPC_NIL)
		   {   
		   /* Allocate the parent convergence object */
		   parent_gco_ptr = (OmsT_Generic_Convergence_Object*) op_prg_mem_alloc (sizeof
			   (OmsT_Generic_Convergence_Object));
	   
		   /* Initialize the parent convergence object    */
		   /* Since we only have two levels of statistics */
		   /* hierarchy, the parent convergence object    */
		   /* has no parent of its own. 				  */
		   oms_routing_convg_object_init (parent_gco_ptr, hash_table_ptr, parent_convg_stat_handle_array, 0,
			   NO_PARENT_KEY, description_handle);
	   
		   /* Insert the parent convergence object */
		   oms_routing_convg_object_store (hash_table_ptr, 0, description_handle, parent_gco_ptr);
	   
		   /* Update the parent handle of this object */
		   gco_ptr->parent_handle = (OmsT_Convergence_Handle) parent_gco_ptr; 
		   }
	   
	   ret_handle = (OmsT_Convergence_Handle) gco_ptr; 
    
	   FRET (ret_handle); 
	   } 
  
   /* Local convergence statistics are not collected */
   /* Check if the global statistics are collected.  */
   if ((parent_convg_stat_handle_array [OmsC_Convg_Time_Stat].used == OPC_TRUE)
	   || (parent_convg_stat_handle_array [OmsC_Convg_Activity_Stat].used == OPC_TRUE))
	   {
	   parent_gco_ptr = oms_routing_convg_object_access (hash_table_ptr, 0, description_handle); 
	   
	   if (parent_gco_ptr == OPC_NIL)
		   {
		   /* Insert the parent generic convergence object */
		   /* in the hash for the first time now.          */
		   /* Allocate the parent convergence object */
		   parent_gco_ptr = (OmsT_Generic_Convergence_Object*) op_prg_mem_alloc (sizeof
			   (OmsT_Generic_Convergence_Object));
	   
		   /* Initialize the parent convergence object    */
		   /* Since we only have two levels of statistics */
		   /* hierarchy, the parent convergence object    */
		   /* has no parent of its own. 				  */
		   oms_routing_convg_object_init (parent_gco_ptr, hash_table_ptr, parent_convg_stat_handle_array, 0,
			   NO_PARENT_KEY, description_handle);
	   
		   /* Insert the parent convergence object */
		   oms_routing_convg_object_store (hash_table_ptr, 0, description_handle, parent_gco_ptr);
		   }

	   /* Return the handle to the parent, as if it were a local statistic handle */
	   ret_handle = (OmsT_Convergence_Handle) parent_gco_ptr; 
	   
	   FRET (ret_handle); 
	   }
   
   /* If neither local nor global convergence stats are collected, */
   /* then we will return to the client context a NIL handle.      */
   /* When the client context will pass this NIL handle to trigger */
   /* an event, the event_trigger function will automatically exit */
   /* without doing any work. */
   
   ret_handle = (OmsT_Convergence_Handle) OPC_NIL; 
   FRET (ret_handle); 
   }
	

DLLEXPORT OmsT_Convergence_Status
oms_routing_convergence_status_check (OmsT_Convergence_Handle handle)
	{
	OmsT_Generic_Convergence_Object* gco_ptr = OPC_NIL;

	/* Returns TRUE, if the handle belongs to a convergence object */
	/* that has currently no convergence activity (i.e. is in a    */
	/* converged state) - in such a case, a new convergence cycle  */
	/* is to be triggered and thus a reason of convergence string  */
	/* is needed. Otherwise, returns FALSE. */
	FIN (oms_routing_convergence_status_check (handle));
	
	/* Convert the handle to a convergence object pointer */
	gco_ptr = (OmsT_Generic_Convergence_Object*) handle; 
	
	if ((gco_ptr != OPC_NIL) && (gco_ptr->start_convg_time == CONVERGENCE_REACHED))
		{
		FRET (OmsC_Convergence_Reached);
		}
	
	FRET (OmsC_Convergence_In_Progress); 
	}
	
DLLEXPORT void  
oms_routing_convergence_event_trigger (OmsT_Convergence_Object_Type convg_obj_type, 
	OmsT_Convergence_Handle gco_ptr, double time, void* reason_handle)
	{
	char*							 reason_string = OPC_NIL; 
	char							 tmp_str [256]; 
	Objid							 source_node_objid; 
	double							 current_time; 
	
	/* Function used to signal to the appropriate convergence   */
	/* object any convergence-related signs that may affect the */
	/* convergence object's status. */	
	FIN (oms_routing_convergence_event_trigger ()); 
		
	if (gco_ptr == OPC_NIL)
		{
		/* The convergence object cannot be retrieved */
		/* - nothing left to do. 					  */
		
		/* No beginning of a new convergence cycle, */
		/* so no convergence reason is needed.      */
		FOUT; 
		}
	
	current_time = op_sim_time();

	/* Serialize parallel kernel access to shared tables */
	prg_mt_spinlock_acquire (&gco_ptr->spinlock);
	
	if (op_prg_odb_ltrace_active ("convergence"))
		{
		char	msg [256];
		sprintf (msg, "Convergence Trigger received at <%f> from context <%s>", current_time, gco_ptr->context_name);
		op_prg_odb_print_major (msg, OPC_NIL);
		}

	if (gco_ptr->start_convg_time == CONVERGENCE_REACHED)
		{
		/* Router not in the middle of a convergence */
		/* cycle - start convergence cycle now.      */
		
		/* Only IP forwarding table convergence cycles */
		/* will be logged in the OT file. */
		if (convg_obj_type == OmsC_IP_Forwarding_Table)
			{
			/* Notify OT file about the reason of convergence */
			reason_string = (char *) reason_handle; 
			
			/* Build a context string, containing the name of the */
			/* node from which a convergence event was triggered. */
			if (gco_ptr->parent_handle == NO_PARENT_HANDLE)
				{
				/* It is possible that the convergence event is  */
				/* triggered from a router context, even though  */
				/* a handle to the top-subnet convergence object */
				/* is used. Since a top-subnet convergnce object */
				/* does not have the router's name, find the     */
				/* latter by tracking the source of the current  */
				/* interrupt. */
				source_node_objid = op_topo_parent (op_id_self ()); 
				oms_tan_hname_get (source_node_objid, tmp_str); 
				}
			else
				{
				strcpy (tmp_str, gco_ptr->context_name); 
				}
				
			/* Notify OT file for start of convergence */
			oms_routing_convg_ot_file_notify (gco_ptr, current_time, tmp_str/*gco_ptr->context_name*/, 
				reason_string, OT_FILE_START_CONVERGENCE);
			}
		
		/* As a sanity check make sure no previous interrupt */
		/* left scheduled. This should not happen since an   */
		/* interrupt will be scheduled iff the convergence   */
		/* object is undergoing a convergence cycle. 		 */
		if (op_ev_valid (gco_ptr->pending_tau_intrpt_evhandle))
			{
			op_ev_cancel (gco_ptr->pending_tau_intrpt_evhandle); 
			}
		
		/* Schedule a tau-timer (also called convergence definition  */
		/* timer). This criterion of deciding that convergence has   */
		/* been achieved is based on no sign of convergence activity */
		/* occuring for this convergence object for a time tau.      */
		/* Our value for tau is kept in 'OmsI_Convergence_Timer'.    */		
		if (time + OmsI_Convergence_Timer > current_time)
			{
			/* When OSPF sim efficiency is enabled, since no calc is */
			/* scheduled for the OSPF table in that case, and since  */
			/* our trigger is tied to calc times, we may receive a   */
			/* a stale time for this procedure interrupt. Check for  */
			/* validity of the scheduled time */
			gco_ptr->pending_tau_intrpt_evhandle = op_intrpt_schedule_call (
				time + OmsI_Convergence_Timer, convg_obj_type, 
				oms_routing_convergence_timer_expiry, gco_ptr);
			}
		else
			{
			gco_ptr->pending_tau_intrpt_evhandle = op_intrpt_schedule_call (
				current_time + OmsI_Convergence_Timer, convg_obj_type, 
				oms_routing_convergence_timer_expiry, gco_ptr);
			}
		
		/* Mark the current time as the start of a convergence cycle */
		gco_ptr->start_convg_time = current_time;		
		}
	else
		{
		/* Router in the middle of a convergence cycle */
		/* - reschedule the tau interrupt.             */

		/* Cancel the pending interrupt first */
		if (op_ev_pending (gco_ptr->pending_tau_intrpt_evhandle))
			{
			if (op_ev_time (gco_ptr->pending_tau_intrpt_evhandle) < time + OmsI_Convergence_Timer)
				{
				op_ev_cancel (gco_ptr->pending_tau_intrpt_evhandle);
				}
			else
				{
				/* Do not replace a later-occuring interrupt with a sooner-occuring interrupt */
				
				/* No new convergence cycle has begun */
				prg_mt_spinlock_release (&gco_ptr->spinlock);
				FOUT; 
				}
			}
		
		/* Schedule a new procedure interrupt */
		gco_ptr->pending_tau_intrpt_evhandle = op_intrpt_schedule_call (
			time + OmsI_Convergence_Timer, convg_obj_type, 
			oms_routing_convergence_timer_expiry, gco_ptr);
		}

	prg_mt_spinlock_release (&gco_ptr->spinlock);
	
	if (gco_ptr->parent_handle != NO_PARENT_HANDLE)
		{
		/* Recursively inform the hierarchically superior statistic */
		/* (if any) of this sign of convergence. */
		oms_routing_convergence_event_trigger (convg_obj_type, gco_ptr->parent_handle, time, OPC_NIL);
		}
	
	FOUT; 
	}
	   
static void
oms_routing_convergence_timer_expiry (void* gco_ptr, int convg_obj_type)
	{
	OmsT_Generic_Convergence_Object* actual_gco_ptr; 
	OmsT_Convg_Stathandle			 convg_stat_handle; 
	Objid		source_node_objid; 
	double		current_convg_duration = -1.0; 	
	double		current_time = -1.0; 
	char		temp_str [OMSC_HNAME_MAX_LEN]; 
	
	/* Scheduled as procedure interrupt for the */
	/* expiry of a convergence definition timer.*/
	FIN (oms_routing_convergence_timer_expiry()); 
	
	/* Avoid the possibility that the pointer to the convergence 		 */
	/* object has become stale since scheduling this procedure interrupt */
	if (gco_ptr == OPC_NIL)
		{
		FOUT;
		}
	
	actual_gco_ptr = (OmsT_Generic_Convergence_Object *) gco_ptr; 
	
	current_time = op_sim_time(); 

	/* Serialize parallel kernel access to shared tables */
	prg_mt_spinlock_acquire (&actual_gco_ptr->spinlock);
	
	/* Compute the duration of the convergence interval just closed */
	current_convg_duration = current_time - 
			OmsI_Convergence_Timer - actual_gco_ptr->start_convg_time;
	
	/* End of network convergence cycle is signaled by the IP common route table statistic */
	if ((convg_obj_type == OmsC_IP_Forwarding_Table) && 
		(actual_gco_ptr->parent_handle == NO_PARENT_HANDLE))
		{
		/* Write the context name to report */
		source_node_objid = op_topo_parent (op_id_self ()); 
		
		oms_tan_hname_get (source_node_objid, temp_str); 
		
		oms_routing_convg_ot_file_notify (actual_gco_ptr, 
			current_time - OmsI_Convergence_Timer, temp_str, 
			OPC_NIL, current_convg_duration); 
		}
	
	/* Since no sign of convergence activity has been seen for "a while",  */
	/* we conclude that convergence has been achieved "a while" ago.	   */
	/* "A while" means OmsI_Convergence_Timer seconds. 					   */

	/* We need to write two statistics: the convergence time  */
	/* statistic and the convergence activity statistic.      */
	
	/* The convergence time statistic needs one point */
	/* written at the time convergence occured.       */
	convg_stat_handle = actual_gco_ptr->convergence_stat_handle [OmsC_Convg_Time_Stat]; 
	if (convg_stat_handle.used == OPC_TRUE)
		{
		/* Write to stat, only if stat was selected by user */
		op_stat_write_t (convg_stat_handle.shandle, current_convg_duration, 
			current_time - OmsI_Convergence_Timer);

		if (op_prg_odb_ltrace_active ("convergence"))
			{
			char	msg [256];
			sprintf (msg, "Convergence duration for <%s> is <%f>", actual_gco_ptr->context_name, current_convg_duration);
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		}
	
	/* The convergence activity statistic needs two   */
	/* points written: one for the beginning of the   */
	/* convergence activity interval and one for the  */
	/* end of the convergence activity interval.      */
	convg_stat_handle = actual_gco_ptr->convergence_stat_handle [OmsC_Convg_Activity_Stat]; 
	if (convg_stat_handle.used == OPC_TRUE)
		{
		/* Write to stat, only if stat was selected by user */
		op_stat_write_t (convg_stat_handle.shandle,  1.0, actual_gco_ptr->start_convg_time);
		op_stat_write_t (convg_stat_handle.shandle, 0.0, current_time - OmsI_Convergence_Timer);  
		}
	
	/* Set the members of the convergence object in such a way as to */
	/* indicate that the object is no longer in a convergence cycle. */
	actual_gco_ptr->start_convg_time =  CONVERGENCE_REACHED;
	
	prg_mt_spinlock_release (&actual_gco_ptr->spinlock);
	
	FOUT; 
	}


/****** Internally callable procedures ******/

static void
oms_routing_convg_ot_file_close (void* table_ptr, int PRG_ARG_UNUSED (dummy_code))
	{
	/* Schedule this function to close the OT file at endsim */
	FIN (oms_routing_convg_ot_file_close); 

	Oma_Ot_Table_Destroy ((OmaT_Ot_Table*) table_ptr);
	
	Oms_Ot_File_Close (); 
	
	FOUT; 
	}

static OmaT_Ot_Table*
oms_routing_convg_main_ot_table_get (void)
	{
	OmaT_Ot_Writer*					ot_writer_ptr = OPC_NIL;
	OmaT_Ot_Template* 				ot_routing_convergence_template_ptr = OPC_NIL;  				
	OmaT_Ot_Table* 					ret_table_ptr; 	
	char							table_name [128]; 

	/* This function should be called only once to return a */
	/* OT table pointer to be used for subsequent writing.  */ 
	FIN (oms_routing_convg_main_ot_table_get()); 

	/* Get a handle to the OT file - there is only one */
	/* OT file at all times. */
	ot_writer_ptr = Oms_Ot_File_Open (); 
   
	if (ot_writer_ptr == OPC_NIL)
		{
		/* Nothing to do */
		FRET (OPC_NIL); 
		}
	
	/* Get the template for this table */
	ot_routing_convergence_template_ptr = Oms_Ot_Template_Create (oms_routing_convg_table_column_names, 
			oms_routing_convg_table_column_number); 
	
	/* Name the table */
	sprintf (table_name, "Performance.Routing Convergence Report"); 
	
	/* Create the table */
	ret_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr, OmaC_Table_Type_Global, "", "", 
		table_name, ot_routing_convergence_template_ptr); 	

	/* Inform the OT API that this client will close the file at end of simulation	*/
	Oms_Ot_EndSim_Close ();
	
	FRET (ret_table_ptr); 
	}

static OmaT_Ot_Table*
oms_routing_convg_ot_table_get (OmsT_Generic_Convergence_Object* gco_ptr)
	{
	static OmaT_Ot_Table*   ot_routing_convg_table_ptr = OPC_NIL; 
	static Boolean			ot_table_created = OPC_FALSE;
	
	/* Given a convergence object, this function returns an OT table handle */
	/* for the OT table accepting input from the convergence object.        */
	
	/* In the current implementation, there is only one OT table. Therefore */
	/* we need to keep only one instance of this table for all the calls to */
	/* this function. However, by specifying a generic convergence object   */
	/* in the prototype, we envisage this function be modified in the future*/
	/* to address the existence of several OT tables, each connected with   */
	/* one or several convergence objects that have input access to the OT  */
	/* table. In such case, the body of the function can be easily modified */
	/* while the propotype can remain unchanged. 							*/	
	FIN (oms_routing_convg_ot_table_get (gco_ptr)); 
	
	if (!ot_table_created)
		{
		ot_routing_convg_table_ptr = oms_routing_convg_main_ot_table_get (); 
		
		/* Schedule OT file closing at endsim */
		op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, 
			oms_routing_convg_ot_file_close, ot_routing_convg_table_ptr); 
		
		ot_table_created = OPC_TRUE;
		}
	
	FRET (ot_routing_convg_table_ptr); 
	}


static Boolean 
oms_routing_convg_ot_table_input_accept (OmsT_Generic_Convergence_Object* gco_ptr, 
	OmsT_OT_Table_Input_Access_Action action)
	{
	static Boolean			is_access_open = OPC_TRUE; 
	
	/* Given a convergence object pointer, this function will affect the      */
	/* the OT table accepting input from this convergence object as follows:  */
	
	/* 1. if the action is to block input access to the OT Table, it will     */
	/* simply turn on a flag indicating that the OT Table has a convergence   */
	/* cycle pending and thus is not accepting any new start-of-convergence   */
	/* triggers. Return value is not significant in this case. 				  */
	
	/* 2. if the action is to re-open input access to the OT Table, it will   */
	/* simply turn off a flag indicating that the OT Table just finished a    */
	/* a convergence cycle and thus is accepting new start-of-convergence     */
	/* triggers. Return value is not significant in this case. 				  */
	
	/* 3. if the action is to query the status of the flag controlling input  */
	/* access to the OT Table, it will just return this flag. 				  */
	
	/* Note that in the current implementation, we keep only one flag for all */
	/* calls to this function. That is because in the current implementation  */
	/* there is only one OT table corresponding to the IP Forwarding Table    */
	/* global convergence statistic. If in the future, we extend the hierarchy*/
	/* of statistics and with that, the hierarchy of OT files, we may choose  */
	/* to keep the OT file handles on a per-convergence object basis (hence   */
	/* the argument of type generic convergence object pointer, not used yet) */
	/* and to modify the body of this function without changing its prototype.*/
	
	FIN (oms_routing_convg_ot_table_input_accept (gco_ptr)); 

	if (action == OmsC_OT_Table_Input_Access_Query)
		{
		FRET (is_access_open); 
		}
	else if (action == OmsC_OT_Table_Input_Access_Block)
		{
		is_access_open = OPC_FALSE; 
		}
	else if (action == OmsC_OT_Table_Input_Access_Open)
		{
		is_access_open = OPC_TRUE; 
		}
		
	FRET (OPC_FALSE); 
	}


static void
oms_routing_convg_ot_file_notify (OmsT_Generic_Convergence_Object* gco_ptr, double time, char* context_name, 
	char* reason, double duration)
	{
	OmaT_Ot_Table*		    ot_routing_convg_table_ptr = OPC_NIL; 	
	char					tmp_str [256]; 
	
	/* This function is called in 2 different situations: */
	
	/* 1. in order to signal the start of a convergence interval  */
	/* which also means the start of a row in the OT report. The  */
	/* "duration" will be the constant OT_FILE_START_CONVERGENCE. */
	/* A "reason" string will be also passed detailing the reason */
	/* for starting this convergence cycle. 					  */
	
	/* 2. in order to signal the end of a convergence interval,   */
	/* which also means the end of a row in the OT report. The    */
	/* "duration" will be a double >=0, equal to the duration of  */
	/* the convergence cycle being closed. 						  */

	FIN (oms_routing_convg_ot_file_notify (gco_ptr, time, context_name, reason, duration)); 
	
	/* Get the OT table */
	ot_routing_convg_table_ptr = oms_routing_convg_ot_table_get (gco_ptr); 
	
	if (ot_routing_convg_table_ptr == OPC_NIL)
	    FOUT; 
	
	if (duration == OT_FILE_START_CONVERGENCE)
		{
		/* Allow a new local context which is starting to converge */
		/* to have an impact on the OT file, only if there is no   */
		/* convergence interval being currently logged in the OT.  */
		if (oms_routing_convg_ot_table_input_accept (gco_ptr, OmsC_OT_Table_Input_Access_Query) == OPC_TRUE)
			{
			/* Block further start-of-convergence access to this OT table */
			/* until after an end-of-convergence event is received.       */
			oms_routing_convg_ot_table_input_accept (gco_ptr, OmsC_OT_Table_Input_Access_Block); 
		
			/* Write the Start Time cell */
			sprintf (tmp_str, "%f", time); 
					
			Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr,
				oms_routing_convg_table_column_names [0], tmp_str); 
		
			/* Write the starting Node cell */
			Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr,
				oms_routing_convg_table_column_names [1], context_name);
			
			/* Write the Reason cell */
			if (reason != OPC_NIL)
				{
				Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr, 
					oms_routing_convg_table_column_names [5], reason);
				}
			}
		}
	else 
		{
		/* Re-open access to the OT table for start-of-convergence events. */
		oms_routing_convg_ot_table_input_accept (gco_ptr, OmsC_OT_Table_Input_Access_Open);
		
		/* Write the End Time cell */
		sprintf (tmp_str, "%f", time); 
		Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr,
			oms_routing_convg_table_column_names [2], tmp_str); 
		
		/* Write the end Node cell */ 
		Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr,
			oms_routing_convg_table_column_names [3], context_name);
				
		/* Write the Duration cell */
		sprintf(tmp_str, "%f", duration); 
		Oma_Ot_Table_Cell_Value_Set (ot_routing_convg_table_ptr,
			oms_routing_convg_table_column_names [4], tmp_str);
		
		/* Write out a row */
		Oma_Ot_Table_Row_Write (ot_routing_convg_table_ptr); 
		}
		
	FOUT; 
	}
	

static void
oms_routing_convg_object_store (PrgT_String_Hash_Table* hash_table_ptr, 
	OmsT_Hash_Key key, void* description_handle, OmsT_Generic_Convergence_Object* gco_ptr)
	{
	void*   dummy_ptr; 
	char	hash_key [64]; 
	char*	description_str;
	
	/* Function to insert in a convergence hash a convergence object.          */
	/* Assume the convergence object has been allocated by the client context. */
	FIN (oms_routing_convg_object_store(hash_table_ptr, router_objid, description_handle, gco_ptr)); 

	/* Convert the description to a string.			*/
	description_str = (char *) description_handle;
	
	/* The PrgT_String_Hash_Table type only accepts */
	/* strings as keys. This insertion function will*/
	/* hide this detail from the clients using the  */
	/* hash tables, allowing them to use a generic  */
	/* key type OmsT_Hash_Key instead of a string. 	*/
	if (description_str == OPC_NIL)
		sprintf (hash_key, "%d", key);
	else
		sprintf (hash_key, "%d:%s", key, description_str);
	
	prg_string_hash_table_item_insert (hash_table_ptr, hash_key, (void*) gco_ptr, 
		&dummy_ptr); 
	
	FOUT; 
	}

static OmsT_Generic_Convergence_Object* 
oms_routing_convg_object_access (PrgT_String_Hash_Table* hash_table_ptr, 
	OmsT_Hash_Key key, void* description_handle)
	{
	char	hash_key [64]; 
	char*	description_str;
	OmsT_Generic_Convergence_Object* ret_ptr  = OPC_NIL; 
	
	/* Function to retrieve for the purpose of updating a convergence object */
	FIN (oms_routing_convg_object_access (hash_table_ptr, key, description_handle)); 
	
	if (key == NO_PARENT_KEY)
		FRET (OPC_NIL);

	/* Convert the description to a string.			*/
	description_str = (char *) description_handle;
	
	/* The PrgT_String_Hash_Table type only accepts */
	/* strings as keys. This access function will   */
	/* hide this detail from the clients using the  */
	/* hash tables, allowing them to use a generic  */
	/* key type OmsT_Hash_Key instead of a string.	*/
	if (description_str == OPC_NIL)
		sprintf (hash_key, "%d", key); 
	else
		sprintf (hash_key, "%d:%s", key, description_str);
	
	if (hash_table_ptr != OPC_NIL)
		{
		ret_ptr = (OmsT_Generic_Convergence_Object*) prg_string_hash_table_item_get (hash_table_ptr, 
			hash_key);
		}
	
	FRET (ret_ptr); 
	}

static void
oms_routing_convg_object_init (OmsT_Generic_Convergence_Object* gco_ptr, PrgT_String_Hash_Table* hash_table_ptr,
	OmsT_Convg_Stathandle* convg_stat_handle_array, Objid context_objid, OmsT_Hash_Key parent_key, void* description_handle)
	{
	char							context_name_str [OMSC_HNAME_MAX_LEN]; 
	
	/* Initialize a previously allocated convergence object */
	FIN (oms_routing_convg_object_init (gco_ptr, hash_table_ptr, convg_stat_handle_array, context_objid, parent_key));
	
	gco_ptr->start_convg_time = CONVERGENCE_REACHED; 

	/*gco_ptr->pending_tau_intrpt_evhandle = OPC_INTRPT_INVALID; */
	
	gco_ptr->convergence_stat_handle [OmsC_Convg_Time_Stat] = convg_stat_handle_array [OmsC_Convg_Time_Stat]; 
	gco_ptr->convergence_stat_handle [OmsC_Convg_Activity_Stat] = convg_stat_handle_array [OmsC_Convg_Activity_Stat]; 
	
	/* Each generic convergence object points to a parent. The latter is another    */
	/* generic convergence object which manages the immediately superior stats in   */
	/* in the convergence hierarchy, e.g. if this is router level stats, the parent */
	/* would be network level stats. */
	gco_ptr->parent_handle = oms_routing_convg_object_access (hash_table_ptr, parent_key, description_handle);
	
	/* Derive a context name (i.e. router name or subnet name) from the context objid. */
	oms_tan_hname_get (context_objid, context_name_str); 
	gco_ptr->context_name = (char *) op_prg_mem_alloc (strlen (context_name_str) + 1); 
	strcpy (gco_ptr->context_name, context_name_str);
	
#if defined (OPD_PARALLEL)
	gco_ptr->spinlock = PRGC_MT_SPINLOCK_INIT;
#endif
	
	FOUT; 
	}

static PrgT_String_Hash_Table*
oms_routing_convergence_hash_init (OmsT_Convergence_Object_Type convg_obj_type)
	{
	/* Creates and initializes (if necessary) the hash corresponding to the */
	/* convergence type passed as parameter. Returns a pointer to the hash. */
	FIN (oms_routing_convergence_init (convg_obj_type)); 
	
	switch (convg_obj_type)
	   {
	   case OmsC_Protocol_Custom:
	   		{
			if (OmsI_Routing_Convg_Custom_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_Custom_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_Custom_Hash_Table_Ptr);
			}
			
		case OmsC_Protocol_HAIPE_PEPT:
	   		{
			if (OmsI_Routing_Convg_HAIPE_PEPT_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_HAIPE_PEPT_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_HAIPE_PEPT_Hash_Table_Ptr);
			}
			
		case OmsC_Protocol_HAIPE_LEPT:
	   		{
			if (OmsI_Routing_Convg_HAIPE_LEPT_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_HAIPE_LEPT_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_HAIPE_LEPT_Hash_Table_Ptr);
			}
			
		case OmsC_Protocol_GDC:
	   		{
			if (OmsI_Routing_Convg_GDC_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_GDC_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_GDC_Hash_Table_Ptr);
			}

		case OmsC_Protocol_IKE:
	   		{
			if (OmsI_Routing_Convg_IKE_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_IKE_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_IKE_Hash_Table_Ptr);
			}
			
		case OmsC_Protocol_PIMSM:
	   		{
			if (OmsI_Routing_Convg_PIMSM_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_PIMSM_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_PIMSM_Hash_Table_Ptr);
			}

	   case OmsC_Protocol_RIP:
	   		{
			if (OmsI_Routing_Convg_RIP_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_RIP_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_RIP_Hash_Table_Ptr);
			}
	   	   
	   case OmsC_Protocol_BGP:
	   		{
			if (OmsI_Routing_Convg_BGP_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_BGP_Hash_Table_Ptr = prg_string_hash_table_create (100, 64); 
			
			FRET (OmsI_Routing_Convg_BGP_Hash_Table_Ptr); 
			}

	   case OmsC_Protocol_OSPF:
	   		{
			if (OmsI_Routing_Convg_Ospf_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_Ospf_Hash_Table_Ptr = prg_string_hash_table_create (100, 64); 
			
			FRET (OmsI_Routing_Convg_Ospf_Hash_Table_Ptr);
			}
			
	   case OmsC_Protocol_EIGRP:
	   		{
			if (OmsI_Routing_Convg_EIGRP_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_EIGRP_Hash_Table_Ptr = prg_string_hash_table_create (100, 64); 
			
			FRET (OmsI_Routing_Convg_EIGRP_Hash_Table_Ptr);
			}
			
	   case OmsC_IP_Forwarding_Table:	
	   		{
			if (OmsI_Routing_Convg_IP_Hash_Table_Ptr == OPC_NIL)
				OmsI_Routing_Convg_IP_Hash_Table_Ptr = prg_string_hash_table_create (100, 64);
			
			FRET (OmsI_Routing_Convg_IP_Hash_Table_Ptr);
			}
	   }

	FRET (OPC_NIL); 
	}


static void
oms_routing_convg_stathandles_from_statnames_get (OmsT_Stat_Names_Set convg_stat_names,
	OmsT_Convg_Stathandle* sh_array, int statistic_scope, int dim_stat_index, void* description_handle)
	{
	OmsT_Convg_Stathandle			convg_stat_handle; 
	
	/* Given the convergence statistics' names, this function will */
	/* fill in apropriately the array of stathandles sh_array.     */
	/* The statistic_scope can be either OPC_STAT_GLOBAL or _LOCAL */
	FIN (oms_routing_convg_stathandles_from_statnames_get (convg_stat_names, sh_array)); 
	
	/* First, check the statistic reporting duration of convergence intervals */ 

	/* The client context will supply a statistic name for each convergence  */
	/* statistic. However, if the client context does not have all the       */
	/* statistics declared, it may supply an empty string for the stat name. */
	if (strcmp(convg_stat_names [OmsC_Convg_Time_Stat],"") != 0)
		{
	    convg_stat_handle.shandle = 
			op_stat_reg (convg_stat_names [OmsC_Convg_Time_Stat], dim_stat_index,  (SimT_Stat_Scope) statistic_scope); 
		convg_stat_handle.used = op_stat_valid (convg_stat_handle.shandle); 

		if ((dim_stat_index != OPC_STAT_INDEX_NONE) && (description_handle != OPC_NIL))
			op_stat_annotate (convg_stat_handle.shandle, ((char *) description_handle));
		}
	
	sh_array [OmsC_Convg_Time_Stat] = convg_stat_handle; 
	
	/* Second, check the statistic reporting intervals of convergence activity */
	if (strcmp(convg_stat_names [OmsC_Convg_Activity_Stat],"") != 0)
		{
	    convg_stat_handle.shandle = 
			op_stat_reg (convg_stat_names [OmsC_Convg_Activity_Stat], dim_stat_index, (SimT_Stat_Scope) statistic_scope); 
		convg_stat_handle.used = op_stat_valid (convg_stat_handle.shandle); 	
		/* Set the initial convergence activity level to 0 */
		if (convg_stat_handle.used == OPC_TRUE)
			{
			op_stat_write (convg_stat_handle.shandle, 0.0);
			}

		if ((dim_stat_index != OPC_STAT_INDEX_NONE) && (description_handle != OPC_NIL))
			op_stat_annotate (convg_stat_handle.shandle, ((char *) description_handle));
		}
	
	sh_array [OmsC_Convg_Activity_Stat] = convg_stat_handle; 

	FOUT; 
	}


